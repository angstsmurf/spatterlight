/*
 * loader_mw.c -- load the MS-DOS Magnetic Windows games from their resource
 * files: Wonderland and the Magnetic Scrolls Collection Volume 1.
 *
 * A game is a set of files named after numbers: ONE, TWO.RSC, THREE.RSC ...
 * for Wonderland, CONE.RSC, CTWO.RSC ... for Corruption, with F for Fish!,
 * G for Guild of Thieves and S for the Collection's shell. Joined in order
 * they form one address space. Its first four bytes hold the offset of the
 * directory: a count, then one 18-byte entry per resource:
 *
 *   +0  u16  unknown
 *   +2  u32  offset
 *   +6  u32  length
 *   +10 6    name, NUL padded
 *   +16 u16  type: 4 = data, 6 = picture, 7 = picture decoding tree
 *
 * All numbers are little-endian. The game's code, text, text index and
 * dictionary are type 4 resources. They become a .mag file as XtractMW
 * (David Kinder, Stefan Jokisch and Niclas Karlsson) builds it. The hint
 * resources helpee and helpxt become a MaHt file as HintLink (Stefan Meier)
 * builds it.
 *
 * Pictures are Huffman coded chunky pixels and are converted to the planar
 * MaP2 records the emulator reads. Each picture comes in up to three
 * versions: lowercase names are the VGA pictures, an all-uppercase name is
 * the still version of an animated picture, and a capitalised name is the
 * EGA version, which is left out.
 */

#include <ctype.h>
#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "loader_internal.h"
#include "amiga_disk.h"
#include "st_disk.h"

/* The emulator's read_l2(): two little-endian words, high word first. */
static void add_l2(struct ldr_buf *b, type32 v)
{
	ldr_buf_add_le16(b, v >> 16);
	ldr_buf_add_le16(b, v & 0xffff);
}

/* Resource sets */

static const char *const number_names[] = {
	"ONE", "TWO", "THREE", "FOUR", "FIVE", "SIX", "SEVEN", "EIGHT", "NINE"
};
#define NUMBER_COUNT (sizeof(number_names) / sizeof(number_names[0]))

struct rsc_entry
{
	char name[7];
	type32 offset, length;
	type16 type;
};

struct rset
{
	type8 *data;
	type32 size;
	struct rsc_entry *entries;
	type32 count;
};

static void rset_free(struct rset *r)
{
	free(r->data);
	free(r->entries);
	memset(r, 0, sizeof(*r));
}

/* Splits a file name of the form [prefix]NUMBER[.RSC] into the prefix
   (upper case, at most one letter) and the number word's index. */
static int parse_set_name(const char *base, char *prefix, int *number)
{
	char up[32];
	size_t len = strlen(base), i;

	if (len >= sizeof(up))
		return 0;
	for (i = 0; i <= len; i++)
		up[i] = (char)toupper((unsigned char)base[i]);
	if (len > 4 && !strcmp(up + len - 4, ".RSC"))
		up[len -= 4] = 0;
	for (i = 0; i < NUMBER_COUNT; i++)
	{
		size_t n = strlen(number_names[i]);

		if (len >= n && len <= n + 1 && !strcmp(up + len - n, number_names[i]))
		{
			if (len > n && !isalpha((unsigned char)up[0]))
				return 0;
			memcpy(prefix, up, len - n);
			prefix[len - n] = 0;
			*number = (int)i;
			return 1;
		}
	}
	return 0;
}

/* BOOT.RSC and USER.RSC are the program's own resources, outside the
   numbered sets: one of each beside Wonderland's set, and one BOOT.RSC
   for the three games of the Collection. They stand for the game, or the
   first game, in their folder. */
static int is_program_resource(const char *base)
{
	static const char *const names[2] = { "BOOT.RSC", "USER.RSC" };
	size_t i, j;

	for (i = 0; i < 2; i++)
	{
		for (j = 0; base[j] && toupper((unsigned char)base[j]) == names[i][j]; j++)
			;
		if (!base[j] && !names[i][j])
			return 1;
	}
	return 0;
}

static int mw_name_matches(const char *path)
{
	char prefix[8];
	int number;
	const char *base = ldr_base_name(path);

	return parse_set_name(base, prefix, &number) || is_program_resource(base);
}

/* Finds the file in dir that is number in the set named by prefix,
   ignoring case. Returns a malloc'ed path or 0. */
static char *find_member(const char *dir, const char *prefix, int number)
{
	DIR *d;
	struct dirent *de;
	char *path = 0;

	if (!(d = opendir(dir)))
		return 0;
	while (!path && (de = readdir(d)))
	{
		char p[8];
		int n;

		if (parse_set_name(de->d_name, p, &n) && n == number && !strcmp(p, prefix))
		{
			size_t len = strlen(dir) + strlen(de->d_name) + 2;

			if ((path = malloc(len)))
				snprintf(path, len, "%s/%s", dir, de->d_name);
		}
	}
	closedir(d);
	return path;
}

/* Joins the files of a set and reads its directory. */
static int rset_parse(struct ldr_buf *b, struct rset *r);

static int rset_load(const char *dir, const char *prefix, struct rset *r,
	char *err, size_t err_size)
{
	struct ldr_buf b = {0, 0, 0, 0};
	int number, found = 0;

	memset(r, 0, sizeof(*r));
	for (number = 0; number < (int)NUMBER_COUNT; number++)
	{
		char *path = find_member(dir, prefix, number);

		if (!path)
		{
			if (found)
				break;
			continue;
		}
		if (!ldr_append_file(&b, path))
		{
			ldr_set_error(err, err_size, "Can't read %s", path);
			free(path);
			ldr_buf_free(&b);
			return 0;
		}
		free(path);
		found++;
	}
	if (b.len < 6)
	{
		ldr_set_error(err, err_size, "No resource files %sONE, %sTWO.RSC ... found",
			prefix, prefix);
		ldr_buf_free(&b);
		return 0;
	}

	if (!rset_parse(&b, r))
	{
		ldr_set_error(err, err_size, "Bad resource directory (are all the %s*.RSC files present?)",
			prefix);
		return 0;
	}
	return 1;
}

/* Makes a set of the joined files in b, which it takes over. */
static int rset_parse(struct ldr_buf *b, struct rset *r)
{
	type32 i, dir_offset;

	memset(r, 0, sizeof(*r));
	if (b->failed || b->len < 6 || (dir_offset = le32(b->p)) > b->len - 2 ||
		(b->len - dir_offset - 2) / 18 < le16(b->p + dir_offset))
	{
		ldr_buf_free(b);
		return 0;
	}
	r->data = b->p;
	r->size = b->len;
	r->count = le16(b->p + dir_offset);
	if (!(r->entries = calloc(r->count ? r->count : 1, sizeof(struct rsc_entry))))
	{
		rset_free(r);
		return 0;
	}
	for (i = 0; i < r->count; i++)
	{
		const type8 *e = r->data + dir_offset + 2 + 18 * i;
		struct rsc_entry *en = &r->entries[i];

		en->offset = le32(e + 2);
		en->length = le32(e + 6);
		memcpy(en->name, e + 10, 6);
		en->name[6] = 0;
		en->type = (type16)le16(e + 16);
		if (en->offset > r->size || en->length > r->size - en->offset)
			en->length = 0, en->type = 0; /* outside the files: ignore */
	}
	return 1;
}

static const struct rsc_entry *rset_find(const struct rset *r, const char *name, type16 type)
{
	type32 i;

	for (i = 0; i < r->count; i++)
		if (r->entries[i].type == type && !strcmp(r->entries[i].name, name))
			return &r->entries[i];
	return 0;
}

/* Games */

struct mw_game
{
	const char *title, *ifid;
	const char *code, *text, *index, *dict;
	type32 code_size, text_size, index_size, dict_size;
	type32 string_split, undo_size, undo_pc;
	type32 protection; /* offset in code of the password check, or 0 */
};

/* From XtractMW. */
static const struct mw_game mw_games[] = {
	{ "Wonderland", "MAGNETIC-7", "code", "text", "index", "wtab",
	  0x1523C, 0x13C2C, 0x103A, 0x2FA0, 0x10000, 0x3900, 0x75F2, 0x6778 },
	{ "Corruption", "MAGNETIC-4", "ccode", "ctext", "cindex", "cwtab",
	  0x12560, 0x161C3, 0xF4C, 0x1D88, 0x10000, 0x2500, 0x6624, 0 },
	{ "The Guild of Thieves", "MAGNETIC-2", "gcode", "gtext", "gindex", "gwtab",
	  0x107F8, 0xF394, 0xDA0, 0x2070, 0xE000, 0x3400, 0x6528, 0 },
	{ "Fish!", "MAGNETIC-5", "fcode", "ftext", "findex", "fwtab",
	  0x124C4, 0x14E17, 0xE48, 0x2098, 0x10000, 0x2A00, 0x583A, 0 },
};
#define MW_GAME_COUNT (sizeof(mw_games) / sizeof(mw_games[0]))

static const struct rsc_entry *find_sized(const struct rset *r, const char *name, type32 size)
{
	const struct rsc_entry *e = rset_find(r, name, 4);

	return (e && e->length == size) ? e : 0;
}

static const struct mw_game *identify(const struct rset *r, const struct rsc_entry **parts)
{
	type32 i;

	for (i = 0; i < MW_GAME_COUNT; i++)
	{
		const struct mw_game *g = &mw_games[i];

		parts[0] = find_sized(r, g->code, g->code_size);
		parts[1] = find_sized(r, g->text, g->text_size);
		parts[2] = find_sized(r, g->index, g->index_size);
		parts[3] = find_sized(r, g->dict, g->dict_size);
		if (parts[0] && parts[1] && parts[2] && parts[3])
			return g;
	}
	return 0;
}

/* The .mag layout: header, code, text (split in two string sections at
   string_split, the second continuing into the index, whose start is the
   decoding table), dictionary. */
static int build_mag(const struct rset *r, const struct mw_game *g,
	const struct rsc_entry **parts, struct ldr_buf *out)
{
	type8 header[42];
	type32 code_start, prot;

	memset(header, 0, sizeof(header));
	put_be32(header + 0, 0x4D615363); /* MaSc */
	put_be32(header + 4, 42 + g->code_size + g->text_size + g->index_size + g->dict_size);
	put_be32(header + 8, 42);
	header[13] = 4;
	put_be32(header + 14, g->code_size);
	put_be32(header + 18, g->string_split);
	put_be32(header + 22, g->text_size + g->index_size - g->string_split);
	put_be32(header + 26, g->dict_size);
	put_be32(header + 30, g->text_size);
	put_be32(header + 34, g->undo_size);
	put_be32(header + 38, g->undo_pc);

	ldr_buf_add(out, header, 42);
	code_start = out->len;
	ldr_buf_add(out, r->data + parts[0]->offset, g->code_size);
	ldr_buf_add(out, r->data + parts[1]->offset, g->text_size);
	ldr_buf_add(out, r->data + parts[2]->offset, g->index_size);
	ldr_buf_add(out, r->data + parts[3]->offset, g->dict_size);
	if (out->failed)
		return 0;

	/* Skip the password check by returning from it straight away (rts),
	   if the code there is what XtractMW expects. */
	prot = g->protection;
	if (prot && prot + 1 < g->code_size &&
		out->p[code_start + prot] == 0xA6 && out->p[code_start + prot + 1] == 0x2C)
	{
		out->p[code_start + prot] = 0x4E;
		out->p[code_start + prot + 1] = 0x75;
	}
	return 1;
}

/* Pictures */

#define TREE_SIZE 609

/* Decodes w * h pixels of Huffman/RLE data into px. The tree has
   termination bits for the left and right branches at 0 and 0x120, and
   branch values at 0x20 and 0x140; 0x240 holds the escape symbol that
   starts a run. Each symbol is two pixels, low nibble first. Every row
   is then XORed with the one above. */
static void decode_pixels(const type8 *tree, type32 w, type32 h,
	const type8 *bits, type32 size, type8 *px)
{
	type32 total = w * h, i = 0, j = 0, rep = 1;
	type8 esc = tree[0x240], byte = 0, idx = 0;
	unsigned mask = 0;
	int state = 0;

	memset(px, 0, total);
	while ((i < size || mask) && j < total)
	{
		type8 right, term, br;

		if (!mask)
		{
			mask = 0x80;
			byte = bits[i++];
		}
		right = (type8)(byte & mask);
		mask >>= 1;
		term = (type8)(tree[(right ? 0x120 : 0) + idx / 8] & (0x80 >> (idx % 8)));
		br = tree[(right ? 0x140 : 0x20) + idx];
		if (!term)
		{
			idx = br;
			continue;
		}
		idx = 0;
		if (state == 0)
		{
			if (br == esc)
				state = 1;
			else
				rep = 1;
		}
		else if (state == 1)
		{
			if (br == 0xff)
			{
				br = esc;
				rep = 1;
				state = 0;
			}
			else
			{
				rep = br + 4u;
				state = 2;
			}
		}
		else
			state = 0;
		if (state == 0)
		{
			while (rep && j < total)
			{
				px[j++] = br & 15;
				if (j % w)
					px[j++] = br >> 4;
				rep--;
			}
		}
	}
	for (j = w; j < total; j++)
		px[j] ^= px[j - w];
}

/* Four bitplanes per row, each padded to 16 pixels, as ms_extract2 wants. */
static void add_planar(struct ldr_buf *out, type32 w, type32 h, const type8 *px)
{
	type32 ps = ((w + 15) / 16) * 2, x, y, p;
	type8 *d;

	ldr_buf_reserve(out, ps * 4 * h);
	if (out->failed)
		return;
	d = out->p + out->len;
	memset(d, 0, ps * 4 * h);
	for (y = 0; y < h; y++)
		for (x = 0; x < w; x++)
		{
			type8 v = px[y * w + x];

			for (p = 0; p < 4; p++)
				if (v & (1 << p))
					d[y * ps * 4 + p * ps + x / 8] |= (type8)(0x80 >> (x & 7));
		}
	out->len += ps * 4 * h;
}

/* One bit per pixel, rows padded to 16 bits; a set bit is transparent. */
static void add_mask(struct ldr_buf *out, type32 w, type32 h, const type8 *px, type8 key)
{
	type32 mw = ((w - 1) / 8 + 2) & ~1u, x, y;
	type8 *d;

	ldr_buf_add_le16(out, w);
	ldr_buf_add_le16(out, h);
	ldr_buf_add_le16(out, mw * h);
	ldr_buf_reserve(out, mw * h);
	if (out->failed)
		return;
	d = out->p + out->len;
	memset(d, 0, mw * h);
	for (y = 0; y < h; y++)
		for (x = 0; x < w; x++)
			if (px[y * w + x] == key)
				d[y * mw + x / 8] |= (type8)(0x80 >> (x & 7));
	out->len += mw * h;
}

static type32 planar_size(type32 w, type32 h)
{
	return ((w + 15) / 16) * 2 * 4 * h;
}

/* Converts the animation data after a picture. MW frames are Huffman coded
   with a transparent colour index (16 or more if there is none); MaP2 frames
   are planar with an optional mask. The position tables and playback script
   after the last frame are the same in both. */
static int convert_animation(const type8 *tree, const type8 *tail, type32 tail_size,
	struct ldr_buf *out)
{
	type32 count, i, p = 4;
	type8 *px = 0;

	if (tail_size < 4)
		return 0;
	count = le16(tail + 2);
	ldr_buf_add(out, tail, 4);
	for (i = 0; i < count; i++)
	{
		type32 w, h, key, size, k;
		int has_key = 0;

		if (p + 8 > tail_size)
			goto fail;
		w = le16(tail + p);
		h = le16(tail + p + 2);
		key = le16(tail + p + 4);
		size = le16(tail + p + 6);
		if (!w || !h || p + 8 + size > tail_size)
			goto fail;
		if (!(px = malloc(w * h)))
			goto fail;
		decode_pixels(tree, w, h, tail + p + 8, size, px);
		p += 8 + size;

		ldr_buf_add_zeros(out, 2);
		add_l2(out, planar_size(w, h));
		ldr_buf_add_le16(out, w);
		ldr_buf_add_le16(out, h);
		ldr_buf_add_le16(out, 0);
		add_planar(out, w, h, px);
		if (key < 16)
			for (k = 0; k < w * h && !has_key; k++)
				has_key = (px[k] == key);
		if (has_key)
			add_mask(out, w, h, px, (type8)key);
		free(px);
		px = 0;
	}
	ldr_buf_add(out, tail + p, tail_size - p);
	return !out->failed;

fail:
	free(px);
	return 0;
}

/* Builds one MaP2 picture record from a type 6 resource. */
static int convert_picture(const type8 *tree, const type8 *rec, type32 len, struct ldr_buf *out)
{
	type32 w, h, size;
	type8 *px;
	const type8 *tail;
	type32 tail_size;
	int ok;

	if (len < 0x2c)
		return 0;
	w = le16(rec + 0x24);
	h = le16(rec + 0x26);
	size = le16(rec + 0x2a);
	if (!w || !h || 0x2c + size > len)
		return 0;
	if (!(px = malloc(w * h)))
		return 0;
	decode_pixels(tree, w, h, rec + 0x2c, size, px);

	ldr_buf_add(out, rec, 36); /* header and palette as they are */
	ldr_buf_add_zeros(out, 2);
	add_l2(out, planar_size(w, h));
	ldr_buf_add_le16(out, w);
	ldr_buf_add_le16(out, h);
	ldr_buf_add_le16(out, 0);
	add_planar(out, w, h, px);
	free(px);

	tail = rec + 0x2c + size;
	tail_size = len - 0x2c - size;
	if (tail_size >= 2 && tail[0] == 0xD0 && tail[1] == 0x5E)
		ldr_buf_add(out, tail, tail_size); /* no animation */
	else
	{
		ok = convert_animation(tree, tail, tail_size, out);
			if (!ok)
			return 0;
	}
	return !out->failed;
}

/* A capitalised name (upper case first letter, lower case after) is the
   EGA version of a picture. */
static int is_ega_name(const char *name)
{
	const char *s;

	if (!isupper((unsigned char)name[0]))
		return 0;
	for (s = name + 1; *s; s++)
		if (islower((unsigned char)*s))
			return 1;
	return 0;
}

static int build_gfx(const struct rset *r, struct ldr_buf *out)
{
	struct ldr_buf body = {0, 0, 0, 0};
	struct ldr_buf head = {0, 0, 0, 0};
	type32 i, count = 0, hsize;

	for (i = 0; i < r->count; i++)
	{
		const struct rsc_entry *e = &r->entries[i], *t;
		type8 name[8];
		type8 pos[8];
		type32 start = body.len;

		if (e->type != 6 || is_ega_name(e->name))
			continue;
		t = rset_find(r, e->name, 7);
		if (!t || t->length < TREE_SIZE)
			continue;
		if (!convert_picture(r->data + t->offset, r->data + e->offset, e->length, &body))
		{
			body.len = start; /* skip a picture we can't read */
			body.failed = 0;
			continue;
		}
		memset(name, 0, sizeof(name));
		memcpy(name, e->name, strlen(e->name));
		ldr_buf_add(&head, name, 8);
		put_be32(pos, start); /* relative to the body for now */
		put_be32(pos + 4, body.len - start);
		ldr_buf_add(&head, pos, 8);
		count++;
	}
	if (!count || head.failed || body.failed || count * 16 > 0xffff)
	{
		ldr_buf_free(&head);
		ldr_buf_free(&body);
		return 0;
	}

	hsize = count * 16;
	for (i = 0; i < count; i++)
		put_be32(head.p + 16 * i + 8, 6 + hsize + be32(head.p + 16 * i + 8));
	ldr_buf_add(out, "MaP2", 4);
	{
		type8 hs[2];

		hs[0] = (type8)(hsize >> 8);
		hs[1] = (type8)hsize;
		ldr_buf_add(out, hs, 2);
	}
	ldr_buf_add(out, head.p, head.len);
	ldr_buf_add(out, body.p, body.len);
	ldr_buf_free(&head);
	ldr_buf_free(&body);
	return !out->failed;
}

/* Hotspots */

/* Wonderland has a type 4 resource named after each picture that lists the
   things in it and where they are. They are passed on as they are; see
   loaders.h for the layout. */
static void build_hotspots(const struct rset *r, struct ldr_buf *out)
{
	type32 i;

	for (i = 0; i < r->count; i++)
	{
		const struct rsc_entry *e = &r->entries[i];
		type8 name[8];

		if (e->type != 4 || is_ega_name(e->name) || !rset_find(r, e->name, 6))
			continue;
		memset(name, 0, sizeof(name));
		memcpy(name, e->name, strlen(e->name));
		ldr_buf_add(out, name, 8);
		ldr_buf_add_be32(out, e->length);
		ldr_buf_add(out, r->data + e->offset, e->length);
	}
}

/* Map */

/* The map is a set of resources: tables, and the tiles of the rooms, whose
   names begin with "map". They are passed on as they are, each behind its
   name and length as for the hotspots; see loaders.h.

   The icons of the things in the item windows go into the same buffer in
   the same way, whether there is a map or not. Their names are a letter,
   "c" and a number: "ic" in Wonderland, and in the Collection "fc", "gc"
   and "ac" for Fish!, The Guild of Thieves and Corruption. */
static void build_map_add(const struct rsc_entry *e, const char *as, const struct rset *r,
	struct ldr_buf *out)
{
	type8 name[8];

	memset(name, 0, sizeof(name));
	memcpy(name, as, strlen(as));
	ldr_buf_add(out, name, 8);
	ldr_buf_add_be32(out, e->length);
	ldr_buf_add(out, r->data + e->offset, e->length);
}

/* The tables of the map have a prefix of three letters that the program
   knows for each game: "map" in Wonderland, and in the Collection "ass" for
   Corruption, "fis" for Fish! and "gui" for The Guild of Thieves. They are
   passed on as map* whatever the game. The tiles are map<n> in all four. */
static void build_map(const struct rset *r, struct ldr_buf *out)
{
	static const char *const tables[] = {
		"org", "lev", "lca", "tok", "dat", "exi", "sir", "cdt", "cdr", "cdo", 0
	};
	char prefix[4] = "";
	type32 i;
	int j;

	for (i = 0; i < r->count && !prefix[0]; i++)
	{
		const struct rsc_entry *e = &r->entries[i];

		if (e->type == 9 && strlen(e->name) == 6 && !strcmp(e->name + 3, "org"))
			memcpy(prefix, e->name, 3);
	}

	for (i = 0; i < r->count; i++)
	{
		const struct rsc_entry *e = &r->entries[i];
		int is_map = prefix[0] && (e->type == 3 || e->type == 4 || e->type == 5 || e->type == 9);

		if (strlen(e->name) > 8)
			continue;
		if (is_map && strlen(e->name) == 6 && !strncmp(e->name, prefix, 3))
		{
			for (j = 0; tables[j]; j++)
			{
				if (!strcmp(e->name + 3, tables[j]))
				{
					char as[8];

					snprintf(as, sizeof(as), "map%s", tables[j]);
					build_map_add(e, as, r, out);
					break;
				}
			}
			if (tables[j])
				continue;
		}
		if (is_map && !strncmp(e->name, "map", 3))
			build_map_add(e, e->name, r, out);
		else if (e->type == 5 && e->name[0] >= 'a' && e->name[0] <= 'z' &&
			e->name[1] == 'c' && e->name[2] >= '0' && e->name[2] <= '9')
			build_map_add(e, e->name, r, out);
	}
}

/* Music */

/* The tunes are type 4 resources named "t-...", each a MIDI file of one
   track. Only Wonderland has any, six of them: Fish! in the Collection
   asks for "t-crt" in its courtroom, but no file of it holds the tune.
   They go into a MaSd file as SndLink builds it: "MaSd", the length of the table
   as a big-endian word, then for each tune its name in 8 bytes, a tempo
   in beats a minute, and the place and length of the MIDI file as
   big-endian longs.

   The files say nothing about tempo; the ones here are SndLink's, set by
   ear by Stefan Meier. Some of the MS-DOS resources run on past the end of
   the track, so the length is taken from the track's header. */
static type32 tune_length(const type8 *p, type32 length)
{
	type32 track;

	if (length < 22 || memcmp(p, "MThd", 4) || be32(p + 4) != 6 || memcmp(p + 14, "MTrk", 4))
		return 0;
	track = be32(p + 18);
	return track < length - 22 ? 22 + track : length;
}

static type32 tune_tempo(const char *name)
{
	static const struct { const char *name; type32 tempo; } tempos[] = {
		{ "t-mus", 180 }, { "t-cat", 95 }, { "t-croq", 120 },
		{ "t-crt", 100 }, { "t-pal", 120 }, { "t-madt", 120 }
	};
	size_t i;

	for (i = 0; i < sizeof(tempos) / sizeof(tempos[0]); i++)
		if (!strcmp(name, tempos[i].name))
			return tempos[i].tempo;
	return 120;
}

static int is_tune(const struct rset *r, const struct rsc_entry *e)
{
	return e->type == 4 && e->name[0] == 't' && e->name[1] == '-' &&
		tune_length(r->data + e->offset, e->length);
}

static void build_snd(const struct rset *r, struct ldr_buf *out)
{
	type32 i, count = 0, offset;

	for (i = 0; i < r->count; i++)
		count += is_tune(r, &r->entries[i]);
	if (!count || count > 0xffff / 18)
		return;
	ldr_buf_add(out, "MaSd", 4);
	ldr_buf_add_be16(out, 18 * count);
	offset = 6 + 18 * count;
	for (i = 0; i < r->count; i++)
	{
		const struct rsc_entry *e = &r->entries[i];
		type8 name[8];
		type32 length;

		if (!is_tune(r, e))
			continue;
		length = tune_length(r->data + e->offset, e->length);
		memset(name, 0, sizeof(name));
		memcpy(name, e->name, strlen(e->name));
		ldr_buf_add(out, name, 8);
		ldr_buf_add_be16(out, tune_tempo(e->name));
		ldr_buf_add_be32(out, offset);
		ldr_buf_add_be32(out, length);
		offset += length;
	}
	for (i = 0; i < r->count; i++)
	{
		const struct rsc_entry *e = &r->entries[i];

		if (is_tune(r, e))
			ldr_buf_add(out, r->data + e->offset,
				tune_length(r->data + e->offset, e->length));
	}
}

/* Hints: a MaHt file is "MaHt" followed by the helpee index with the
   helpxt strings put in place of their offsets, all little-endian:

     u16 block count, then per block:
       u16 element count n, u16 type (1 = folder, else leaf)
       n strings: u16 length, then the text
       for folders, n u16 links to child blocks
       u16 parent block */
static int build_hints(const type8 *idx, type32 idx_size, const type8 *txt, type32 txt_size,
	struct ldr_buf *out)
{
	type32 p = 2, blocks, i, j;

	if (idx_size < 2)
		return 0;
	ldr_buf_add(out, "MaHt", 4);
	blocks = le16(idx);
	ldr_buf_add(out, idx, 2);
	for (i = 0; i < blocks; i++)
	{
		type32 n, type;

		if (p + 4 > idx_size)
			return 0;
		n = le16(idx + p);
		type = le16(idx + p + 2);
		ldr_buf_add(out, idx + p, 4);
		p += 4;
		for (j = 0; j < n; j++)
		{
			type32 off, len;

			if (p + 2 > idx_size)
				return 0;
			off = le16(idx + p);
			p += 2;
			if (off + 2 > txt_size)
				return 0;
			len = le16(txt + off);
			if (off + 2 + len > txt_size)
				return 0;
			ldr_buf_add(out, txt + off, 2 + len);
		}
		if (type == 1)
		{
			if (p + 2 * n > idx_size)
				return 0;
			ldr_buf_add(out, idx + p, 2 * n);
			p += 2 * n;
		}
		if (p + 2 > idx_size)
			return 0;
		ldr_buf_add(out, idx + p, 2);
		p += 2;
	}
	return !out->failed;
}

static int hints_from_set(const struct rset *r, struct ldr_buf *out)
{
	const struct rsc_entry *idx = rset_find(r, "helpee", 4);
	const struct rsc_entry *txt = rset_find(r, "helpxt", 4);

	if (!idx || !txt)
		return 0;
	if (build_hints(r->data + idx->offset, idx->length, r->data + txt->offset, txt->length, out))
		return 1;
	ldr_buf_free(out);
	return 0;
}

/* Entry points */

/* For a folder, picks the one set in it that holds a game. Returns -1 if
   there is none. With several, as in the Collection, it is an error,
   unless first is set: then it is the first on the program's menu, The
   Guild of Thieves (G), Corruption (C), Fish! (F). */
static int prefix_for_folder(const char *dir, char *prefix, int first,
	char *err, size_t err_size)
{
	DIR *d;
	struct dirent *de;
	char found[8][8];
	int count = 0, i;

	if (!(d = opendir(dir)))
		return -1;
	while ((de = readdir(d)) && count < 8)
	{
		char p[8];
		int n, dup = 0;

		/* The shell (S) of the Collection has no game of its own. */
		if (!parse_set_name(de->d_name, p, &n) || n != 1 || !strcmp(p, "S"))
			continue;
		for (i = 0; i < count; i++)
			dup |= !strcmp(found[i], p);
		if (!dup)
			strcpy(found[count++], p);
	}
	closedir(d);
	if (count == 1)
	{
		strcpy(prefix, found[0]);
		return 1;
	}
	if (!count)
		return -1;
	if (first)
	{
		static const char *const order[3] = { "G", "C", "F" };
		int k;

		for (k = 0; k < 3; k++)
			for (i = 0; i < count; i++)
				if (!strcmp(found[i], order[k]))
				{
					strcpy(prefix, found[i]);
					return 1;
				}
		strcpy(prefix, found[0]);
		return 1;
	}
	ldr_set_error(err, err_size, "%s holds more than one game; open one of its .RSC files", dir);
	return 0;
}

/* Works out the folder and set prefix that path belongs to. Returns 1 with
   a malloc'ed folder path in *dir, 0 with err set, or -1 if path is not
   part of a Magnetic Windows game. */
static int resolve_set(const char *path, char **dir, char *prefix, char *err, size_t err_size)
{
	int is_dir, number, result = 1;

	if (!(*dir = ldr_folder_of(path, &is_dir)))
		return -1;
	if (is_dir)
		result = prefix_for_folder(path, prefix, 0, err, err_size);
	else if (is_program_resource(ldr_base_name(path)))
		result = prefix_for_folder(*dir, prefix, 1, err, err_size);
	else if (!parse_set_name(ldr_base_name(path), prefix, &number))
		result = -1;
	if (result != 1)
	{
		free(*dir);
		*dir = 0;
	}
	return result;
}

static int mw_load(const char *path, struct ms_loaded_game *game,
	char *err, size_t err_size)
{
	struct rset r, shell;
	struct ldr_buf mag = {0, 0, 0, 0}, gfx = {0, 0, 0, 0}, hnt = {0, 0, 0, 0};
	struct ldr_buf hot = {0, 0, 0, 0}, map = {0, 0, 0, 0};
	struct ldr_buf snd = {0, 0, 0, 0};
	const struct rsc_entry *parts[4];
	const struct mw_game *g;
	char *dir, prefix[8];
	int result;

	if ((result = resolve_set(path, &dir, prefix, err, err_size)) != 1)
		return result;
	if (!rset_load(dir, prefix, &r, err, err_size))
	{
		free(dir);
		return 0;
	}
	if (!(g = identify(&r, parts)))
	{
		ldr_set_error(err, err_size, "Unknown Magnetic Windows game (resource set %s)",
			prefix[0] ? prefix : "without prefix");
		rset_free(&r);
		free(dir);
		return 0;
	}
	if (!build_mag(&r, g, parts, &mag))
	{
		ldr_set_error(err, err_size, "Out of memory");
		ldr_buf_free(&mag);
		rset_free(&r);
		free(dir);
		return 0;
	}
	build_gfx(&r, &gfx);
	build_hotspots(&r, &hot);
	build_map(&r, &map);
	build_snd(&r, &snd);

	/* The Collection keeps its hints in the shell. */
	if (!hints_from_set(&r, &hnt) && prefix[0] &&
		rset_load(dir, "S", &shell, 0, 0))
	{
		hints_from_set(&shell, &hnt);
		rset_free(&shell);
	}
	rset_free(&r);
	free(dir);

	game->mag = mag.p;
	game->mag_size = mag.len;
	if (!gfx.failed && gfx.len)
	{
		game->gfx = gfx.p;
		game->gfx_size = gfx.len;
	}
	else
		ldr_buf_free(&gfx);
	if (!hnt.failed && hnt.len)
	{
		game->hnt = hnt.p;
		game->hnt_size = hnt.len;
	}
	else
		ldr_buf_free(&hnt);
	if (!hot.failed && hot.len)
	{
		game->hot = hot.p;
		game->hot_size = hot.len;
	}
	else
		ldr_buf_free(&hot);
	if (!map.failed && map.len)
	{
		game->map = map.p;
		game->map_size = map.len;
	}
	else
		ldr_buf_free(&map);
	if (!snd.failed && snd.len)
	{
		game->snd = snd.p;
		game->snd_size = snd.len;
	}
	else
		ldr_buf_free(&snd);
	game->title = g->title;
	game->ifid = g->ifid;
	return 1;
}

static int mw_identify(const char *path, char *ifid, size_t ifid_size,
	char *game_path, size_t game_path_size, const char **title)
{
	struct rset r;
	const struct rsc_entry *parts[4];
	const struct mw_game *g;
	char *dir, *two, prefix[8];
	int ok = 0, result;

	if ((result = resolve_set(path, &dir, prefix, 0, 0)) != 1)
		return result;
	if (rset_load(dir, prefix, &r, 0, 0))
	{
		if ((g = identify(&r, parts)) && (two = find_member(dir, prefix, 1)))
		{
			snprintf(ifid, ifid_size, "%s", g->ifid);
			snprintf(game_path, game_path_size, "%s", two);
			if (title)
				*title = g->title;
			ok = strlen(g->ifid) < ifid_size && strlen(two) < game_path_size;
			free(two);
		}
		rset_free(&r);
	}
	free(dir);
	return ok;
}

const struct ms_loader ms_loader_mw = { mw_name_matches, mw_load, mw_identify };

/*
 * The Amiga and Atari ST releases of the Collection, as images of their
 * four disks: .adf for the Amiga, .st or .msa for the ST. The two have the
 * same files, on differently numbered disks.
 *
 * The resource sets are the same, with other names: a game's set is the
 * three files <name>.1 (the four bytes with the offset of the directory),
 * <name>.2 (the resources) and <name>.3 (the directory). The first and
 * the last are on disk One with the program, and the second is on a disk
 * of its own: guild.2 on Two, corr.2 on Three and fish.2 on Four (on the
 * ST fish.2 on Two, guild.2 on Three and corr.2 on Four). So the
 * disk with the .2 file stands for the game, and disk One must be in the
 * same folder. Disk One opens the first of the games whose disk is in its
 * folder, in the order of the program's menu: The Guild of Thieves,
 * Corruption, Fish!. The ST's Corruption disk had no room for the game's code
 * and index: they are in all.rsc on disk One, with the program's own
 * resources.
 *
 * There is no dictionary resource, and the code is not the interpreted
 * code of the MS-DOS release but a program for the 68000 with a GEMDOS
 * header (even on the Amiga), which is position independent. It becomes a
 * version 5 .mag file: the header as for version 4, then the program's text
 * and data segments and room for its bss, then text and index.
 *
 * The code of the two releases is the same but for the question about a
 * word from the manual, which the Amiga one has had taken out. emu.c
 * takes it out of the ST one.
 *
 * Wonderland (version 1.27) is on four disks too, on both machines. Its
 * set is called all and has five parts: all.1 (the four bytes) and all.5
 * (the directory) on disk One, and all.2, all.3 and all.4 on disks Two,
 * Three and Four. The game's text is in a second set, more1: more1.1 and
 * more1.3 on disk One and more1.2, of which each of the other disks has
 * a copy. The map's tables and tiles are in more1 as well, and the
 * hotspots of the pictures in all, as in the MS-DOS release; both come out
 * the same as there. Any of the four disks opens the game, and all four
 * must be in the same folder; when the folder holds several copies of a
 * disk, the one whose
 * name is most like that of the opened image is used. This game asks for
 * a word from the manual on both machines, once the score passes 100,
 * and emu.c takes that out as well.
 */

static const struct amiga_game
{
	const char *set;
	const struct mw_game *game;
} amiga_games[] = {
	{ "all", &mw_games[0] },
	{ "corr", &mw_games[1] },
	{ "guild", &mw_games[2] },
	{ "fish", &mw_games[3] },
};
#define AMIGA_GAME_COUNT (sizeof(amiga_games) / sizeof(amiga_games[0]))

#define ADF_SIZE 901120
#define MAX_DISK_SIZE 2000000

struct name_search
{
	const char *name;
	int found;
};

static int match_name(void *context, const char *name, int is_folder, type32 size)
{
	struct name_search *search = context;
	const char *a = name, *b = search->name;

	(void)size;
	while (*a && tolower((unsigned char)*a) == *b)
		a++, b++;
	if (!*a && !*b && !is_folder)
		search->found = 1;
	return !search->found;
}

static int disk_has_file(const struct ldr_buf *disk, const char *name)
{
	struct name_search search;

	search.name = name;
	search.found = 0;
	if (amiga_disk_valid(disk->p, disk->len))
		amiga_disk_list(disk->p, disk->len, "", match_name, &search);
	else
		st_disk_list(disk->p, disk->len, "", match_name, &search);
	return search.found;
}

static type8 *disk_read(const struct ldr_buf *disk, const char *name, type32 *length)
{
	if (amiga_disk_valid(disk->p, disk->len))
		return amiga_disk_read(disk->p, disk->len, name, length);
	return st_disk_read(disk->p, disk->len, name, length);
}

static int is_disk_name(const char *path)
{
	return ldr_has_extension(path, "adf") || ldr_has_extension(path, "st") ||
		ldr_has_extension(path, "msa");
}

/* Reads a disk image: an Amiga .adf, or an Atari ST .st or .msa. */
static int read_disk(const char *path, struct ldr_buf *disk)
{
	struct stat st;
	int ok = 0;

	memset(disk, 0, sizeof(*disk));
	if (!is_disk_name(path) || stat(path, &st) || st.st_size > MAX_DISK_SIZE ||
		!ldr_append_file(disk, path))
	{
		ldr_buf_free(disk);
		return 0;
	}
	if (ldr_has_extension(path, "adf"))
		ok = disk->len == ADF_SIZE && amiga_disk_valid(disk->p, disk->len);
	else
	{
		size_t length;
		type8 *sectors = st_disk_unpack_msa(disk->p, disk->len, &length);

		if (sectors)
		{
			ldr_buf_free(disk);
			memset(disk, 0, sizeof(*disk));
			ldr_buf_add(disk, sectors, length);
			free(sectors);
		}
		ok = !disk->failed && st_disk_valid(disk->p, disk->len);
	}
	if (!ok)
		ldr_buf_free(disk);
	return ok;
}

/* Which game the disk at path holds the resources of, or 0. The disk is
   left in *disk if there is one. Each of the four disks of Wonderland
   counts as the game; disk One of the Collection, which is shared by its
   three games, does not: see collection_game_disk(). */
static const struct amiga_game *amiga_game_of(const char *path, struct ldr_buf *disk)
{
	char name[16];
	size_t i;

	if (!read_disk(path, disk))
		return 0;
	for (i = 0; i < AMIGA_GAME_COUNT; i++)
	{
		snprintf(name, sizeof(name), "%s.2", amiga_games[i].set);
		if (disk_has_file(disk, name))
			return &amiga_games[i];
	}
	if (!disk_has_file(disk, "fish.3") && (disk_has_file(disk, "all.5") ||
		disk_has_file(disk, "all.3") || disk_has_file(disk, "all.4")))
		return &amiga_games[0];
	ldr_buf_free(disk);
	return 0;
}

static int add_disk_file(struct ldr_buf *out, const struct ldr_buf *disk,
	const char *set, int part)
{
	char name[16];
	type8 *data;
	type32 length;

	snprintf(name, sizeof(name), "%s.%d", set, part);
	if (!(data = disk_read(disk, name, &length)))
		return 0;
	ldr_buf_add(out, data, length);
	free(data);
	return 1;
}

/* A set of one file. */
static int rset_from_disk(const struct ldr_buf *disk, const char *name, struct rset *r)
{
	struct ldr_buf b = {0, 0, 0, 0};
	type8 *data;
	type32 length;

	if (!(data = disk_read(disk, name, &length)))
		return 0;
	ldr_buf_add(&b, data, length);
	free(data);
	return rset_parse(&b, r);
}

/* A part of a game: from its own set or, failing that, from the program's
   (the Atari ST disks keep the code and index of Corruption there, for
   want of room on its own disk). size is 0 for any. */
static const type8 *game_part(const struct rset *r, const struct rset *shell,
	const char *name, type32 size, type32 *length)
{
	int i;

	for (i = 0; i < 2; i++)
	{
		const struct rset *set = i ? shell : r;
		const struct rsc_entry *e = set ? rset_find(set, name, 4) : 0;

		if (e && (!size || e->length == size))
		{
			*length = e->length;
			return set->data + e->offset;
		}
	}
	return 0;
}

/* The version 5 .mag: see above. */
static int build_native_mag(const struct rset *r, const struct rset *shell,
	const struct mw_game *g, struct ldr_buf *out, char *err, size_t err_size)
{
	type32 code_length = 0;
	const type8 *program = game_part(r, shell, g->code, 0, &code_length);
	type32 text_size = 0, index_size = 0;
	const type8 *text = game_part(r, shell, g->text, 0, &text_size);
	const type8 *index = game_part(r, shell, g->index, 0, &index_size);
	type8 header[42];
	type32 image, bss;

	if (!program || !text || !index || code_length < 0x1C ||
		text_size + index_size <= g->string_split)
	{
		ldr_set_error(err, err_size, "This is not the %s the loader knows", g->title);
		return 0;
	}
	image = be32(program + 2) + be32(program + 6);
	bss = be32(program + 10);
	/* It must be a program that needs no relocation. */
	if (be16(program) != 0x601A || image < be32(program + 2) ||
		image > code_length - 0x1C || bss > 0x100000 ||
		(be32(program + 14) <= code_length - 0x1C - image &&
		 code_length - 0x1C - image - be32(program + 14) >= 4 &&
		 be32(program + 0x1C + image + be32(program + 14)) != 0))
	{
		ldr_set_error(err, err_size, "The code of %s is not a program this can run", g->title);
		return 0;
	}

	memset(header, 0, sizeof(header));
	put_be32(header + 0, 0x4D615363); /* MaSc */
	put_be32(header + 4, 42 + image + bss + text_size + index_size);
	put_be32(header + 8, 42);
	header[13] = 5;
	put_be32(header + 14, image + bss);
	put_be32(header + 18, g->string_split);
	put_be32(header + 22, text_size + index_size - g->string_split);
	put_be32(header + 30, text_size);

	ldr_buf_add(out, header, 42);
	ldr_buf_add(out, program + 0x1C, image);
	ldr_buf_add_zeros(out, bss);
	ldr_buf_add(out, text, text_size);
	ldr_buf_add(out, index, index_size);
	if (out->failed)
	{
		ldr_set_error(err, err_size, "Out of memory");
		return 0;
	}
	return 1;
}

static void keep(struct ldr_buf *b, type8 **data, type32 *size)
{
	if (!b->failed && b->len)
	{
		*data = b->p;
		*size = b->len;
	}
	else
		ldr_buf_free(b);
}

/* How alike two file names are: the disks of one set are named the same
   but for the number. */
static size_t name_likeness(const char *a, const char *b)
{
	size_t la = strlen(a), lb = strlen(b), n = 0, m = 0;

	while (n < la && n < lb && a[n] == b[n])
		n++;
	while (m < la - n && m < lb - n && a[la - 1 - m] == b[lb - 1 - m])
		m++;
	return n + m;
}

/* Finds, among the disk images in the folder of path, one with each of
   the count files in names. If several have a file, takes the one whose
   name is most like path's, since a folder may hold more than one copy of
   a game. Returns 1 if all were found, with the disks in out; else they
   are freed. */
static int find_disks(const char *path, const char *const *names, int count,
	struct ldr_buf *out)
{
	static const char *const kinds[3] = { "adf", "st", "msa" };
	size_t best[4] = {0, 0, 0, 0}, files, i;
	int have[4] = {0, 0, 0, 0}, is_dir, kind, n, all = 1;
	char *dir = ldr_folder_of(path, &is_dir), **list = 0;
	const char *base = ldr_base_name(path);

	for (kind = 0; dir && kind < 3; kind++)
	{
		files = ldr_list_files(dir, kinds[kind], &list);
		for (i = 0; i < files; i++)
		{
			struct ldr_buf disk;
			size_t likeness = name_likeness(base, ldr_base_name(list[i])) + 1;
			int wanted = 0;

			for (n = 0; n < count; n++)
				if (likeness > best[n])
					wanted = 1;
			if (!wanted || !read_disk(list[i], &disk))
				continue;
			wanted = 0;
			for (n = 0; n < count; n++)
			{
				if (likeness <= best[n] || !disk_has_file(&disk, names[n]))
					continue;
				if (have[n])
					ldr_buf_free(&out[n]);
				memset(&out[n], 0, sizeof(out[n]));
				ldr_buf_add(&out[n], disk.p, disk.len);
				have[n] = !out[n].failed;
				best[n] = likeness;
			}
			ldr_buf_free(&disk);
		}
		ldr_free_list(list, files);
		list = 0;
	}
	free(dir);
	for (n = 0; n < count; n++)
		if (!have[n])
			all = 0;
	for (n = 0; n < count && !all; n++)
		if (have[n])
			ldr_buf_free(&out[n]);
	return all;
}

/* For disk One of the Collection, which has the program and belongs to
   all three games: the path of the disk of a game in the same folder, to
   be freed, or 0. It is that of the first game on the program's menu that
   is there, The Guild of Thieves, then Corruption, then Fish!; of several
   copies, the one named most like path. 0 as well if path is no such
   disk. */
static char *collection_game_disk(const char *path)
{
	static const char *const kinds[3] = { "adf", "st", "msa" };
	static const char *const wanted[3] = { "guild.2", "corr.2", "fish.2" };
	struct ldr_buf disk;
	char *found[3] = {0, 0, 0}, *dir, **list = 0, *result = 0;
	size_t best[3] = {0, 0, 0}, files, i;
	const char *base = ldr_base_name(path);
	int is_dir, kind, n;

	if (!read_disk(path, &disk))
		return 0;
	n = disk_has_file(&disk, "fish.3") && !disk_has_file(&disk, "fish.2") &&
		!disk_has_file(&disk, "guild.2") && !disk_has_file(&disk, "corr.2");
	ldr_buf_free(&disk);
	if (!n)
		return 0;

	dir = ldr_folder_of(path, &is_dir);
	for (kind = 0; dir && kind < 3; kind++)
	{
		files = ldr_list_files(dir, kinds[kind], &list);
		for (i = 0; i < files; i++)
		{
			size_t likeness = name_likeness(base, ldr_base_name(list[i])) + 1;

			if ((likeness <= best[0] && likeness <= best[1] && likeness <= best[2]) ||
				!read_disk(list[i], &disk))
				continue;
			for (n = 0; n < 3; n++)
			{
				char *copy;

				if (likeness <= best[n] || !disk_has_file(&disk, wanted[n]) ||
					!(copy = malloc(strlen(list[i]) + 1)))
					continue;
				strcpy(copy, list[i]);
				free(found[n]);
				found[n] = copy;
				best[n] = likeness;
			}
			ldr_buf_free(&disk);
		}
		ldr_free_list(list, files);
		list = 0;
	}
	free(dir);
	for (n = 0; n < 3; n++)
	{
		if (!result)
			result = found[n];
		else
			free(found[n]);
	}
	return result;
}

static int amiga_load(const char *path, struct ms_loaded_game *game,
	char *err, size_t err_size)
{
	struct ldr_buf disk, others[4], set = {0, 0, 0, 0}, more = {0, 0, 0, 0};
	struct ldr_buf mag = {0, 0, 0, 0}, gfx = {0, 0, 0, 0}, hnt = {0, 0, 0, 0};
	struct ldr_buf hot = {0, 0, 0, 0}, map = {0, 0, 0, 0};
	struct ldr_buf snd = {0, 0, 0, 0};
	const struct amiga_game *ag;
	const struct ldr_buf *one = &others[0], *two = &disk;
	struct rset r, shell;
	char name[16];
	const char *names[4];
	int have_shell, wonderland, count, i, ok;

	if (!(ag = amiga_game_of(path, &disk)))
	{
		/* The Collection's program disk on its own is no game. */
		if (read_disk(path, &disk))
		{
			int collection = disk_has_file(&disk, "fish.3");

			ldr_buf_free(&disk);
			if (collection)
			{
				/* It opens the first of the games in its folder. */
				char *other = collection_game_disk(path);

				if (other)
				{
					int result = amiga_load(other, game, err, err_size);

					free(other);
					return result;
				}
				ldr_set_error(err, err_size, "This is the program disk of the "
					"Magnetic Scrolls Collection. The image of the disk of a "
					"game, Two, Three or Four, must be in the same folder");
				return 0;
			}
		}
		return -1;
	}
	wonderland = ag->game == &mw_games[0];

	/* Disk One is the one with the set's directory. Wonderland's
	   resources go on over disks Three and Four, and the disk opened may
	   be any of the four, so disk Two is looked for as well. */
	if (wonderland)
	{
		names[0] = "all.5";
		names[1] = "all.3";
		names[2] = "all.4";
		names[3] = "all.2";
		count = 4;
		two = &others[3];
	}
	else
	{
		snprintf(name, sizeof(name), "%s.3", ag->set);
		names[0] = name;
		count = 1;
	}
	if (!find_disks(path, names, count, others))
	{
		ldr_buf_free(&disk);
		ldr_set_error(err, err_size, wonderland ?
			"The images of all four disks of Wonderland must be in the same folder" :
			"The image of disk One of the Magnetic Scrolls Collection must be "
			"in the same folder");
		return 0;
	}

	if (wonderland)
		ok = add_disk_file(&set, one, "all", 1) && add_disk_file(&set, two, "all", 2) &&
			add_disk_file(&set, &others[1], "all", 3) &&
			add_disk_file(&set, &others[2], "all", 4) &&
			add_disk_file(&set, one, "all", 5);
	else
		ok = add_disk_file(&set, one, ag->set, 1) && add_disk_file(&set, &disk, ag->set, 2) &&
			add_disk_file(&set, one, ag->set, 3);
	if (!ok || !rset_parse(&set, &r))
	{
		ldr_buf_free(&set);
		ldr_buf_free(&disk);
		for (i = 0; i < count; i++)
			ldr_buf_free(&others[i]);
		ldr_set_error(err, err_size, "Can't read the files of the set %s from the disks",
			ag->set);
		return 0;
	}

	/* The program's own resources: for Wonderland the set more1, which
	   has the game's text. */
	if (wonderland)
		have_shell = add_disk_file(&more, one, "more1", 1) &&
			add_disk_file(&more, two, "more1", 2) &&
			add_disk_file(&more, one, "more1", 3) && rset_parse(&more, &shell);
	else
		have_shell = rset_from_disk(one, "all.rsc", &shell);
	if (wonderland && !have_shell)
		ldr_buf_free(&more);
	ldr_buf_free(&disk);
	for (i = 0; i < count; i++)
		ldr_buf_free(&others[i]);

	if (!build_native_mag(&r, have_shell ? &shell : 0, ag->game, &mag, err, err_size))
	{
		ldr_buf_free(&mag);
		rset_free(&r);
		if (have_shell)
			rset_free(&shell);
		return 0;
	}
	build_gfx(&r, &gfx);
	build_hotspots(&r, &hot);
	/* Wonderland's map is with the program, in more1. */
	build_map(&r, &map);
	if (!map.len && have_shell)
		build_map(&shell, &map);
	/* The hints are with the program. */
	if (!hints_from_set(&r, &hnt) && have_shell)
		hints_from_set(&shell, &hnt);
	build_snd(&r, &snd);
	if (!snd.len && have_shell)
		build_snd(&shell, &snd);
	if (have_shell)
		rset_free(&shell);
	rset_free(&r);

	game->mag = mag.p;
	game->mag_size = mag.len;
	keep(&gfx, &game->gfx, &game->gfx_size);
	keep(&hnt, &game->hnt, &game->hnt_size);
	keep(&hot, &game->hot, &game->hot_size);
	keep(&map, &game->map, &game->map_size);
	keep(&snd, &game->snd, &game->snd_size);
	game->title = ag->game->title;
	game->ifid = ag->game->ifid;
	return 1;
}

static int amiga_identify(const char *path, char *ifid, size_t ifid_size,
	char *game_path, size_t game_path_size, const char **title)
{
	struct ldr_buf disk;
	const struct amiga_game *ag = amiga_game_of(path, &disk);

	if (!ag)
	{
		/* Disk One of the Collection stands for the first of its games:
		   the library gets that game, with its own disk as its file. */
		char *other = collection_game_disk(path);
		int result = -1;

		if (other)
		{
			result = amiga_identify(other, ifid, ifid_size, game_path,
				game_path_size, title);
			free(other);
		}
		return result;
	}
	ldr_buf_free(&disk);
	snprintf(ifid, ifid_size, "%s", ag->game->ifid);
	snprintf(game_path, game_path_size, "%s", path);
	if (title)
		*title = ag->game->title;
	return strlen(ag->game->ifid) < ifid_size && strlen(path) < game_path_size;
}

static int amiga_name_matches(const char *path)
{
	return is_disk_name(path);
}

const struct ms_loader ms_loader_mw_amiga = { amiga_name_matches, amiga_load, amiga_identify };
