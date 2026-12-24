/*
 * loader_mw_media.c -- the pictures, hotspots, map, music and hints of the
 * Magnetic Windows games, made from their resource sets into the files the
 * emulator reads.
 *
 * Pictures are Huffman coded chunky pixels and are converted to the planar
 * MaP2 records the emulator reads. Each picture comes in up to three
 * versions: lowercase names are the VGA pictures, an all-uppercase name is
 * the still version of an animated picture, and a capitalised name is the
 * EGA version, which is left out.
 *
 * The hint resources helpee and helpxt become a MaHt file as HintLink
 * (Stefan Meier) builds it.
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "loader_mw.h"

/* The emulator's read_l2(): two little-endian words, high word first. */
static void add_l2(struct ldr_buf *b, type32 v)
{
	ldr_buf_add_le16(b, v >> 16);
	ldr_buf_add_le16(b, v & 0xffff);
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

/* Four bitplanes per row, each padded to 16 pixels, as media_extract_name() wants. */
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

static int mw_build_gfx(const struct rset *r, struct ldr_buf *out)
{
	struct ldr_buf body = LDR_BUF_INIT;
	struct ldr_buf head = LDR_BUF_INIT;
	type32 i, count = 0, hsize;

	for (i = 0; i < r->count; i++)
	{
		const struct rsc_entry *e = &r->entries[i], *t;
		type8 name[8];
		type8 pos[8];
		type32 start = body.len;

		if (e->type != 6 || is_ega_name(e->name))
			continue;
		t = mw_rset_find(r, e->name, 7);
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
	ldr_buf_add_be16(out, hsize);
	ldr_buf_add(out, head.p, head.len);
	ldr_buf_add(out, body.p, body.len);
	ldr_buf_free(&head);
	ldr_buf_free(&body);
	return !out->failed;
}

/* Adds a name as the records have it: 8 bytes, NUL padded. */
static void add_name(const char *name, struct ldr_buf *out)
{
	type8 padded[8] = { 0 };

	memcpy(padded, name, strlen(name));
	ldr_buf_add(out, padded, sizeof(padded));
}

/* Adds a resource to a buffer of the records that records.c reads: the
   name it goes by there, its length and its contents. */
static void add_record(const struct rsc_entry *e, const char *as, const struct rset *r,
	struct ldr_buf *out)
{
	add_name(as, out);
	ldr_buf_add_be32(out, e->length);
	ldr_buf_add(out, r->data + e->offset, e->length);
}

/* Hotspots */

/* Wonderland has a type 4 resource named after each picture that lists the
   things in it and where they are. They are passed on as they are; see
   records.c for the layout. */
static void mw_build_hotspots(const struct rset *r, struct ldr_buf *out)
{
	type32 i;

	for (i = 0; i < r->count; i++)
	{
		const struct rsc_entry *e = &r->entries[i];

		if (e->type != 4 || is_ega_name(e->name) || !mw_rset_find(r, e->name, 6))
			continue;
		add_record(e, e->name, r, out);
	}
}

/* Map */

/* The map is a set of resources: tables, and the tiles of the rooms, whose
   names begin with "map". They are passed on as they are, each behind its
   name and length as for the hotspots; see records.c.

   The icons of the things in the item windows go into the same buffer in
   the same way, whether there is a map or not. Their names are a letter,
   "c" and a number: "ic" in Wonderland, and in the Collection "fc", "gc"
   and "ac" for Fish!, The Guild of Thieves and Corruption. */
/* The tables of the map have a prefix of three letters that the program
   knows for each game: "map" in Wonderland, and in the Collection "ass" for
   Corruption, "fis" for Fish! and "gui" for The Guild of Thieves. They are
   passed on as map* whatever the game. The tiles are map<n> in all four. */
static void mw_build_map(const struct rset *r, struct ldr_buf *out)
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
					add_record(e, as, r, out);
					break;
				}
			}
			if (tables[j])
				continue;
		}
		if (is_map && !strncmp(e->name, "map", 3))
			add_record(e, e->name, r, out);
		else if (e->type == 5 && e->name[0] >= 'a' && e->name[0] <= 'z' &&
			e->name[1] == 'c' && e->name[2] >= '0' && e->name[2] <= '9')
			add_record(e, e->name, r, out);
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

	for (i = 0; i < LDR_COUNT(tempos); i++)
		if (!strcmp(name, tempos[i].name))
			return tempos[i].tempo;
	return 120;
}

static int is_tune(const struct rset *r, const struct rsc_entry *e)
{
	return e->type == 4 && e->name[0] == 't' && e->name[1] == '-' &&
		tune_length(r->data + e->offset, e->length);
}

static void mw_build_snd(const struct rset *r, struct ldr_buf *out)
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
		type32 length;

		if (!is_tune(r, e))
			continue;
		length = tune_length(r->data + e->offset, e->length);
		add_name(e->name, out);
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

static int mw_hints_from_set(const struct rset *r, struct ldr_buf *out)
{
	const struct rsc_entry *idx = mw_rset_find(r, "helpee", 4);
	const struct rsc_entry *txt = mw_rset_find(r, "helpxt", 4);

	if (!idx || !txt)
		return 0;
	if (build_hints(r->data + idx->offset, idx->length, r->data + txt->offset, txt->length, out))
		return 1;
	ldr_buf_free(out);
	return 0;
}

/* Hands a built file over to the game, or frees it if building failed
   or found nothing. */
static void mw_keep(struct ldr_buf *b, type8 **data, type32 *size)
{
	if (!b->failed && b->len)
	{
		*data = b->p;
		*size = b->len;
	}
	else
		ldr_buf_free(b);
}

/*
 * Builds the pictures, hotspots, map, hints and music of a game from its
 * resource set r, taking the map, hints and music from the shell set (if
 * there is one) when r has none, and hands them over to the game.
 */
void mw_build_all(const struct rset *r, const struct rset *shell,
	struct ms_loaded_game *game)
{
	struct ldr_buf gfx = LDR_BUF_INIT, hnt = LDR_BUF_INIT;
	struct ldr_buf hot = LDR_BUF_INIT, map = LDR_BUF_INIT;
	struct ldr_buf snd = LDR_BUF_INIT;

	mw_build_gfx(r, &gfx);
	mw_build_hotspots(r, &hot);
	mw_build_map(r, &map);
	if (!map.len && shell)
		mw_build_map(shell, &map);
	if (!mw_hints_from_set(r, &hnt) && shell)
		mw_hints_from_set(shell, &hnt);
	mw_build_snd(r, &snd);
	if (!snd.len && shell)
		mw_build_snd(shell, &snd);

	mw_keep(&gfx, &game->gfx, &game->gfx_size);
	mw_keep(&hnt, &game->hnt, &game->hnt_size);
	mw_keep(&hot, &game->hot, &game->hot_size);
	mw_keep(&map, &game->map, &game->map_size);
	mw_keep(&snd, &game->snd, &game->snd_size);
}
