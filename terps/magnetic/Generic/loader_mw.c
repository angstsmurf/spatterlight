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

static int mw_name_matches(const char *path)
{
	char prefix[8];
	int number;

	return parse_set_name(ldr_base_name(path), prefix, &number);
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
static int rset_load(const char *dir, const char *prefix, struct rset *r,
	char *err, size_t err_size)
{
	struct ldr_buf b = {0, 0, 0, 0};
	type32 i, dir_offset;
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

	dir_offset = le32(b.p);
	if (dir_offset > b.len - 2 || (b.len - dir_offset - 2) / 18 < le16(b.p + dir_offset))
	{
		ldr_set_error(err, err_size, "Bad resource directory (are all the %s*.RSC files present?)",
			prefix);
		ldr_buf_free(&b);
		return 0;
	}
	r->data = b.p;
	r->size = b.len;
	r->count = le16(b.p + dir_offset);
	if (!(r->entries = calloc(r->count ? r->count : 1, sizeof(struct rsc_entry))))
	{
		rset_free(r);
		ldr_set_error(err, err_size, "Out of memory");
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

/* Wonderland's map is a set of resources whose names begin with "map":
   tables and the 24x24 tiles of the rooms. They are passed on as they are,
   each behind its name and length as for the hotspots; see loaders.h. The
   Collection has tiles but no tables, and so no map. */
static void build_map(const struct rset *r, struct ldr_buf *out)
{
	type32 i;

	if (!rset_find(r, "maporg", 9))
		return;
	for (i = 0; i < r->count; i++)
	{
		const struct rsc_entry *e = &r->entries[i];
		type8 name[8];

		if (strncmp(e->name, "map", 3) || strlen(e->name) > 8 ||
			(e->type != 3 && e->type != 4 && e->type != 5 && e->type != 9))
			continue;
		memset(name, 0, sizeof(name));
		memcpy(name, e->name, strlen(e->name));
		ldr_buf_add(out, name, 8);
		ldr_buf_add_be32(out, e->length);
		ldr_buf_add(out, r->data + e->offset, e->length);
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
   there is none. */
static int prefix_for_folder(const char *dir, char *prefix, char *err, size_t err_size)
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
		result = prefix_for_folder(path, prefix, err, err_size);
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
