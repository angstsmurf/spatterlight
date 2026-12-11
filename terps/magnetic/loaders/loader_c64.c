/*
 * loader_c64.c -- the Commodore 64 releases, from .d64 disk images.
 *
 * The Pawn, The Guild of Thieves, Jinxter, Corruption and Fish! came on
 * two disk sides, Myth on one. Every side starts with "MS" and holds the
 * same list of files in sector 2 of track 1, not a CBM directory.
 *
 * What is where on the disks, the scrambling and the picture format are
 * from dMagnetic 0.36 (loader_d64.c, loader_common.c, gfx1loader.c),
 * Copyright 2023, dettus@dettus.net, under this licence:
 *
 *   Redistribution and use in source and binary forms, with or without
 *   modification, are permitted provided that the following conditions
 *   are met:
 *
 *   1. Redistributions of source code must retain the above copyright
 *   notice, this list of conditions and the following disclaimer.
 *
 *   2. Redistributions in binary form must reproduce the above copyright
 *   notice, this list of conditions and the following disclaimer in the
 *   documentation and/or other materials provided with the distribution.
 *
 *   THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 *   "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 *   LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 *   A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 *   HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 *   SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 *   LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 *   DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 *   THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 *   (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 *   OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 * The undo addresses, the fixes and the protection patches are those of
 * Xtract64 by Niclas Karlsson (xtract64.c).
 */

#include <stdlib.h>
#include <string.h>

#include "loader_internal.h"

#define D64_SIZE 174848
#define D64_SIZE_WITH_ERRORS (D64_SIZE + 683)
#define SECTOR 256
#define MAX_FILES 64

struct c64_game
{
	const char *title, *ifid;
	char word[5];          /* at 0x1EB of every side */
	type8 version, sides;
	type32 undo_pc;
	struct ldr_patch protection; /* of the .mag file */
	/* For each picture number, which of the disk's pictures it is,
	   counted in the order of the file list; -1 = none. */
	signed char order[LDR_MAPI_SLOTS];
};

static const struct c64_game c64_games[] = {
	{ LDR_PAWN, "PAWN", 0, 2, 0x3FB0,
	  { 0x3DE6, 2, { 0 }, { 0x4E, 0x71 }, 1 },
	  { 4, 26, 13, 23, 0, 8, 29, 5, 18, 19, 3, 9, 12, 11, 16, 22,
	    17, 21, 28, 6, 27, 25, 24, 2, 1, 20, 14, 7, 15, 10, -1, -1 } },
	{ LDR_GUILD, "SWAG", 1, 2, 0x6CAC,
	  { 0x6C52, 2, { 0 }, { 0x4E, 0x71 }, 1 },
	  { 9, 17, 20, 0, 26, 19, 11, 12, 4, 5, 2, 13, 14, 8, 6, 1,
	    15, 16, 3, 24, 21, 28, 22, 25, 18, 23, 7, 10, 27, -1, -1, -1 } },
	{ LDR_JINXTER, "ARSE", 2, 2, 0x488C,
	  { 0x4310, 2, { 0 }, { 0x4E, 0x71 }, 1 },
	  { 4, 0, 5, 6, 7, -1, 8, 1, 9, 10, 11, 12, 13, 14, 15, 16,
	    17, 2, 3, 27, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 26, 26 } },
	{ LDR_CORRUPTION, "COKE", 3, 2, 0x4336,
	  { 0, 0, { 0 }, { 0, 0 }, 1 },
	  { 24, 8, 9, 25, 10, 13, 15, 16, 17, 1, 18, 23, 21, 6, 5, 4,
	    12, 14, 2, 3, 11, 20, 7, 22, 19, 0, -1, -1, -1, -1, -1, -1 } },
	{ LDR_FISH, "GLUG", 3, 2, 0x3F72,
	  { 0x3A6C, 2, { 0 }, { 0x4E, 0x71 }, 1 },
	  { 3, 21, 8, 11, 18, 16, 17, 4, 2, 5, 1, 6, 9, 10, 14, 20,
	    22, 24, 25, 0, 15, 23, 7, 19, 13, 12, 26, -1, -1, -1, -1, -1 } },
	{ LDR_MYTH, "GODS", 3, 1, 0x3940,
	  { 0x3080, 1, { 0 }, { 0x60, 0 }, 1 },
	  { 0, 1, 2, 3, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
	    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
};

/* Disk images */

static const struct c64_game *game_of_image(const type8 *image)
{
	size_t i;

	if (image[0] != 'M' || image[1] != 'S')
		return 0;
	for (i = 0; i < LDR_COUNT(c64_games); i++)
		if (!memcmp(image + 0x1EB, c64_games[i].word, 4))
			return &c64_games[i];
	return 0;
}

/* Reads a disk side of one of the games. Returns a malloc'ed image of
   D64_SIZE bytes, or 0. */
static type8 *read_image(const char *path, const struct c64_game **game)
{
	struct ldr_buf b;

	if (!ldr_has_extension(path, "d64") ||
		!ldr_read_file(path, D64_SIZE, D64_SIZE_WITH_ERRORS, &b))
		return 0;
	if ((b.len != D64_SIZE && b.len != D64_SIZE_WITH_ERRORS) || !(*game = game_of_image(b.p)))
	{
		ldr_buf_free(&b);
		return 0;
	}
	return b.p;
}

struct c64_disks
{
	const struct c64_game *game;
	type8 *image[2]; /* the second is 0 if it is missing or not needed */
	char *path[2];   /* in the order of their names */
};

static void free_disks(struct c64_disks *d)
{
	int i;

	for (i = 0; i < 2; i++)
	{
		free(d->image[i]);
		free(d->path[i]);
	}
	memset(d, 0, sizeof(*d));
}

/* The callbacks of find_disks(). */
static int take_first(void *ctx, const char *path, int given)
{
	struct c64_disks *d = ctx;

	(void)given;
	if (!(d->image[0] = read_image(path, &d->game)))
		return 0;
	d->path[0] = strdup(path);
	return 1;
}

static int want_more(void *ctx)
{
	const struct c64_disks *d = ctx;

	return d->game->sides > 1 && !d->image[1];
}

/* The other side is a different disk of the same game. */
static void take_other(void *ctx, const char *path)
{
	struct c64_disks *d = ctx;
	const struct c64_game *other_game;
	type8 *image = read_image(path, &other_game);

	if (!image || other_game != d->game || !memcmp(image, d->image[0], D64_SIZE))
	{
		free(image);
		return;
	}
	d->image[1] = image;
	d->path[1] = strdup(path);
}

/* Finds the disks of the game path belongs to: path is a .d64 file or a
   folder with one. Returns 0 if there is no game. */
static int find_disks(const char *path, struct c64_disks *d)
{
	static const char *const extensions[] = { "d64", 0 };
	static const struct ldr_disk_search search =
		{ extensions, take_first, want_more, take_other };

	memset(d, 0, sizeof(*d));
	if (!ldr_find_disks(path, &search, d) || !d->path[0] ||
		(d->image[1] && !d->path[1]))
	{
		free_disks(d);
		return 0;
	}

	if (d->path[1] && ldr_first_name(d->path[0], d->path[1]) == d->path[1])
	{
		type8 *image = d->image[0];
		char *name = d->path[0];

		d->image[0] = d->image[1];
		d->path[0] = d->path[1];
		d->image[1] = image;
		d->path[1] = name;
	}
	return 1;
}

/* Sectors and files */

static const type8 track_sectors[40] = {
	21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21, 21,
	19, 19, 19, 19, 19, 19, 19,
	18, 18, 18, 18, 18, 18,
	17, 17, 17, 17, 17, 17, 17, 17, 17, 17
};

/* Returns the sector, or 0 if it is off the disk. Tracks count from 1. */
static const type8 *sector_at(const type8 *image, type32 track, type32 sector)
{
	type32 offset = sector * SECTOR, i;

	if (!image || track < 1 || track > 40)
		return 0;
	for (i = 1; i < track; i++)
		offset += track_sectors[i - 1] * SECTOR;
	return offset + SECTOR <= D64_SIZE ? image + offset : 0;
}

/* A file runs on through the sectors and tracks, around the directory
   track. */
static void next_sector(type32 *track, type32 *sector)
{
	if (*track < 1 || *track > 40 || ++*sector < track_sectors[*track - 1])
		return;
	*sector = 0;
	if (++*track == 18)
		++*track;
}

/* An entry of the file list: where it starts, its length in sectors and
   which sides have it: 0 for both, else 1 or 2. */
struct c64_file
{
	type8 track, sector, length, side;
};

struct c64_files
{
	struct c64_file file[MAX_FILES];
	type32 count;
	const type8 *side[4];  /* the image to read a file of each side from */
	type32 code;           /* which file is the first part of the code */
	int scrambled;         /* whether the code is */
};

/* Appends a file, descrambling it if scramble_from is not negative:
   that is the number its first sector counts as. */
static int add_file(const struct c64_files *files, type32 number, long scramble_from,
	struct ldr_buf *out)
{
	const struct c64_file *file;
	type32 track, sector, i;

	if (number >= files->count)
		return 0;
	file = &files->file[number];
	track = file->track;
	sector = file->sector;
	for (i = 0; i < file->length; i++)
	{
		const type8 *data = sector_at(files->side[file->side], track, sector);
		type8 plain[SECTOR];

		if (!data)
			return 0;
		if (scramble_from >= 0)
		{
			ldr_descramble(data, plain, SECTOR, (type32)scramble_from + i);
			data = plain;
		}
		ldr_buf_add(out, data, SECTOR);
		next_sector(&track, &sector);
	}
	return !out->failed;
}

/* Reads the file list and finds the code, which tells which image is
   which side: the first instruction of every game is 49 FA, and a
   scrambled file may be packed, with a length before the code. */
static int read_files(const struct c64_disks *d, struct c64_files *files)
{
	const type8 *list = d->image[0] + 2 * SECTOR;
	type32 i, k;

	memset(files, 0, sizeof(*files));
	for (i = 0; i < MAX_FILES; i++)
	{
		struct c64_file *file = &files->file[files->count];

		if (!list[4 * i + 2])
			continue;
		file->track = list[4 * i];
		file->sector = list[4 * i + 1];
		file->length = list[4 * i + 2];
		file->side = list[4 * i + 3] & 3;
		files->count++;
	}

	for (i = 0; i < files->count; i++)
		for (k = 0; k < 2; k++)
		{
			const struct c64_file *file = &files->file[i];
			const type8 *data = sector_at(d->image[k], file->track, file->sector);
			type8 plain[SECTOR];
			int scrambled = 0;

			if (!data)
				continue;
			if (!ldr_starts_with_lea(data))
			{
				ldr_descramble(data, plain, SECTOR, 0);
				if (!ldr_starts_with_lea(plain) && !ldr_starts_with_lea(plain + 2))
					continue;
				scrambled = 1;
			}
			files->code = i;
			files->scrambled = scrambled;
			files->side[0] = files->side[3] = d->image[0];
			if (file->side == 1 || file->side == 2)
			{
				files->side[file->side] = d->image[k];
				files->side[3 - file->side] = d->image[1 - k];
			}
			else
			{
				files->side[1] = d->image[0];
				files->side[2] = d->image[1];
			}
			return files->count > 4;
		}
	return 0;
}

/* The story */

/* The code is in two files. The first, the part that changes during
   play, may be packed: a big-endian length that includes itself, then
   bytes of which a zero is followed by the number of zeros it stands
   for. The second file is scrambled as if it continued the first. Files
   2 and 3 are the strings, plain, and the file after the first part of
   the code is the dictionary, scrambled. */
static int build_mag(const struct c64_disks *d, const struct c64_files *files,
	struct ldr_buf *mag, char *err, size_t err_size)
{
	const struct c64_game *g = d->game;
	struct ldr_buf packed = LDR_BUF_INIT;
	type32 code1_size, code_size, string1_size, string2_size, dict_size = 0, start;
	struct ms_mag_header h = {0};
	type32 decode, i;
	int ok;

	ldr_buf_add_zeros(mag, MS_MAG_HEADER_SIZE);

	ok = add_file(files, files->code, files->scrambled ? 0 : -1, &packed);
	if (ok && !ldr_starts_with_lea(packed.p))
	{
		type32 end = be16(packed.p);
		struct ldr_zero_runs zeros = {0};

		if (end > packed.len)
			ok = 0;
		for (i = 2; ok && i < end; i++)
			ldr_zero_runs_add(&zeros, mag, packed.p[i]);
		ldr_buf_add_zeros(mag, (SECTOR - (mag->len - MS_MAG_HEADER_SIZE) % SECTOR) % SECTOR);
	}
	else if (ok)
		ldr_buf_add(mag, packed.p, packed.len);
	ldr_buf_free(&packed);
	code1_size = mag->len - MS_MAG_HEADER_SIZE;

	ok = ok && add_file(files, 1,
		files->scrambled ? (long)files->file[files->code].length : -1, mag);
	code_size = mag->len - MS_MAG_HEADER_SIZE;
	start = mag->len;
	ok = ok && add_file(files, 2, -1, mag);
	string1_size = mag->len - start;
	ok = ok && add_file(files, 3, -1, mag);
	string2_size = mag->len - start - string1_size;
	if (ok && g->version > 1)
	{
		ok = add_file(files, files->code + 1, 0, mag);
		dict_size = mag->len - start - string1_size - string2_size;
	}
	if (!ok)
	{
		ldr_error_damaged(err, err_size, mag, g->title);
		return 0;
	}

	/* The decoding table of the strings starts the second string file in
	   The Pawn and The Guild of Thieves. Later it is the sector that
	   starts 01 02 03 after one that ends with zeros. */
	decode = string1_size;
	if (g->version > 1)
		for (i = SECTOR; i < string1_size + string2_size; i += SECTOR)
		{
			const type8 *p = mag->p + start + i;

			if (!p[-3] && !p[-2] && !p[-1] && p[0] == 1 && p[1] == 2 && p[2] == 3)
				decode = i;
		}

	h.version = g->version;
	h.total = mag->len;
	h.code = code_size;
	h.string1 = string1_size;
	h.string2 = string2_size;
	h.dict = dict_size;
	h.decode = decode;
	h.undo_size = code1_size;
	h.undo_pc = g->undo_pc;
	ms_put_mag_header(mag->p, &h);
	return 1;
}

static void patch(struct ldr_buf *mag, type32 offset, type8 expect, const type8 *bytes,
	type32 count)
{
	if (offset + count <= mag->len && mag->p[offset] == expect)
		memcpy(mag->p + offset, bytes, count);
}

/* Xtract64's repairs. */
static void fix_mag(const struct c64_game *g, struct ldr_buf *mag)
{
	static const type8 zero = 0, pawn_note[5] = { 0x68, 0x4B, 0x8B, 0xE0, 0x1E },
		pawn_e0 = 0x86, guild_a[2] = { 0x4B, 0xFE }, guild_b[4] = { 0x3F, 0x06, 0x4E, 0x71 };
	static const struct ldr_patch jinxter = { 0xD212, 1, { 0x50 }, { 0x58 }, 0 };

	if (g->version == 0)
	{
		/* Five corrupt bytes on the original disks garble Kronos' note. */
		patch(mag, 0x17928, 0x3F, pawn_note, 5);
		/* Four corrupt bytes of a widespread image. */
		if (mag->len > 0xF9E0 && mag->p[0x3628] == 0xFF)
		{
			patch(mag, 0x3628, 0xFF, &zero, 1);
			mag->p[0x3728] = 0;
			mag->p[0x3828] = 0;
			mag->p[0xF9E0] = pawn_e0;
		}
	}
	/* An image of The Guild of Thieves with eight changed bytes. */
	if (g->version == 1 && mag->len > 0xDB7D && mag->p[0xC042] == 0x29)
	{
		memcpy(mag->p + 0xC042, guild_a, 2);
		memcpy(mag->p + 0xDA08, guild_b, 4);
		memcpy(mag->p + 0xDB7C, guild_a, 2);
	}
	/* Jinxter crashes when something is thrown at a certain window. */
	if (g->version == 2)
		ldr_apply_patch(mag->p, mag->len, &jinxter);
	/* The question about a word of the documentation. */
	ldr_apply_patch(mag->p, mag->len, &g->protection);
}

/* Pictures */

#define C64_WIDTH 160
#define C64_HEIGHT 152
#define C64_BITMAP (C64_WIDTH * C64_HEIGHT / 4)
#define C64_CELLS (C64_BITMAP / 8)
#define C64_MAX_DATA (C64_BITMAP + 4 * C64_CELLS)

/* Red, green and blue of the C64's colours, 10 bits each */
static const type32 c64_palette[16] = {
	0x00000000, 0x3FFFFFFF, 0x205330E0, 0x1D5CEB22, 0x2393C25D, 0x159AC934,
	0x0B82C26D, 0x3B6F19C5, 0x239500A4, 0x15538000, 0x3126C5C5, 0x1284A128,
	0x1ED7B5ED, 0x2A5FFE7D, 0x1C16D7AE, 0x2CAB2ACA
};

/* Decodes a multicolour picture of 160 x 152 pixels, drawn twice as wide.

   The outer layer is a bit stream read through a tree: a size byte, then
   pairs of branches (taken on 1 and on 0), branches having bit 7 set.
   Every four of its six-bit symbols make three bytes, the fourth holding
   their top bits. The first three bytes are a header, the rest is the
   data, packed: after the bytes of a table, a byte found at place n of
   the table repeats the last byte n + 1 times.

   The data is a bitmap of 4 x 8 pixel cells, two bits a pixel, followed
   by the colours. Pixel values 1 and 2 have a colour each for every
   cell. In The Pawn the header gives the colours of 0 and 3 and the size
   of the table, and 64 unused bytes follow the bitmap. Later a header
   starting with 0 means 0 is black, colours for 3 follow the bitmap, a
   nibble for each cell, there is no table and the third byte is the
   first of the data; any other header gives the colour of 0 and the size
   of the table, and the colours for 3 are a byte for each cell. */
static int unpack_picture(const type8 *data, type32 len, int version,
	type8 buf[C64_MAX_DATA], type8 colour[4], int *format)
{
	struct ldr_bit_reader r;
	struct ldr_tree tree;
	type8 table[256], three[3], last = 0;
	type32 expected = 0, done = 0, table_size = 0, table_count = 0, i, j;

	if (!len || 1 + (data[0] + 1u) * 2 >= len)
		return 0;
	tree.nodes = data + 1;
	tree.size = (data[0] + 1u) * 2;
	tree.flags = LDR_TREE_BRANCH_HIGH;
	ldr_bits_at(&r, data + 1 + tree.size, data + len);
	memset(buf, 0, C64_MAX_DATA);

	/* The header */
	if (!ldr_tree_triple(&r, &tree, 0x7F, three))
		return 0;
	if (version == 0)
	{
		colour[0] = three[0] & 0xF;
		colour[3] = three[1] & 0xF;
		table_size = three[2];
		expected = C64_BITMAP + 64 + C64_CELLS;
	}
	else if ((*format = three[0]) == 0)
	{
		expected = C64_BITMAP + C64_CELLS / 2 + C64_CELLS;
		last = buf[done++] = three[2];
	}
	else
	{
		colour[0] = colour[3] = three[1] & 0xF;
		table_size = three[2];
		expected = C64_BITMAP + 2 * C64_CELLS;
	}

	/* The table, then the runs */
	while (done < expected)
	{
		if (!ldr_tree_triple(&r, &tree, 0x7F, three))
			return 0;
		for (i = 0; i < 3; i++)
		{
			type32 run = 0;

			if (table_count < table_size)
			{
				table[table_count++] = three[i];
				continue;
			}
			for (j = 0; j < table_count; j++)
				if (table[j] == three[i])
					run = j + 1;
			if (!run && done < expected)
				last = buf[done++] = three[i];
			while (run-- && done < expected)
				buf[done++] = last;
		}
	}
	return 1;
}

/* The C64's colours in the emulator's three bits a channel, rounded. */
static void c64_picture_palette(type16 palette[16])
{
	type32 i;

	for (i = 0; i < 16; i++)
	{
		type32 rgb = c64_palette[i];

		palette[i] = (type16)
			(((((rgb >> 20) & 0x3FF) * 7 + 511) / 1023) << 8 |
			 ((((rgb >> 10) & 0x3FF) * 7 + 511) / 1023) << 4 |
			 (((rgb & 0x3FF) * 7 + 511) / 1023));
	}
}

/* Draws the cells of the unpacked data into pic, whose colours for 0 and,
   in The Pawn and the format with a table, 3 are in colour. */
static void paint_cells(const type8 *buf, int version, int format, type8 colour[4],
	struct ldr_picture *pic)
{
	type32 cell, i, j, colours;

	colours = version == 0 ? C64_BITMAP + 64 :
		format == 0 ? C64_BITMAP + C64_CELLS / 2 : C64_BITMAP + C64_CELLS;
	for (cell = 0; cell < C64_CELLS; cell++)
	{
		type32 x = cell % (C64_WIDTH / 4) * 4, y = cell / (C64_WIDTH / 4) * 8;

		colour[1] = buf[colours + cell] >> 4;
		colour[2] = buf[colours + cell] & 0xF;
		if (version != 0 && format == 0)
			colour[3] = (cell & 1 ? buf[C64_BITMAP + cell / 2] : buf[C64_BITMAP + cell / 2] >> 4) & 0xF;
		else if (version != 0)
			colour[3] = buf[C64_BITMAP + cell] & 0xF;
		for (i = 0; i < 8; i++)
		{
			type8 row = buf[8 * cell + i], *p = pic->pixels + (y + i) * pic->width + 2 * x;

			for (j = 0; j < 4; j++, row <<= 2)
				p[2 * j] = p[2 * j + 1] = colour[row >> 6];
		}
	}
}

static int decode_picture(const type8 *data, type32 len, int version, struct ldr_picture *pic)
{
	type8 buf[C64_MAX_DATA], colour[4] = {0, 0, 0, 0};
	int format = 0;

	if (!unpack_picture(data, len, version, buf, colour, &format))
		return 0;
	pic->width = 2 * C64_WIDTH;
	pic->height = C64_HEIGHT;
	if (!(pic->pixels = malloc(pic->width * pic->height)))
		return 0;
	c64_picture_palette(pic->palette);
	paint_cells(buf, version, format, colour, pic);
	return 1;
}

/* A picture is a file that starts with a tree of 0x3D or 0x3E branches,
   the first two leading on. */
static int is_picture(const struct c64_files *files, type32 number)
{
	const struct c64_file *file = &files->file[number];
	const type8 *data = sector_at(files->side[file->side], file->track, file->sector);

	return (number == 0 || number > 4) && number != files->code && number != files->code + 1 && data &&
		(data[0] == 0x3D || data[0] == 0x3E) && data[1] == 0x82 && data[2] == 0x81;
}

/* Builds a MaPi file: see loader_msdos.c. */
struct gfx_context
{
	const struct c64_disks *d;
	const struct c64_files *files;
};

static int decode_slot(void *context, type32 slot, struct ldr_picture *pic)
{
	const struct gfx_context *c = context;
	struct ldr_buf data = LDR_BUF_INIT;
	int which = c->d->game->order[slot], ok = 0;
	type32 i;

	for (i = 0; i < c->files->count && which >= 0 && !ok; i++)
		if (is_picture(c->files, i) && which-- == 0)
		{
			add_file(c->files, i, -1, &data);
			ok = data.len && decode_picture(data.p, data.len, c->d->game->version, pic);
		}
	ldr_buf_free(&data);
	return ok;
}

static int build_gfx(const struct c64_disks *d, const struct c64_files *files,
	struct ldr_buf *out)
{
	struct gfx_context c;

	c.d = d;
	c.files = files;
	return ldr_build_mapi(out, decode_slot, &c);
}

/* Entry points */

static int c64_name_matches(const char *path)
{
	return ldr_has_extension(path, "d64");
}

static int c64_load(const char *path, struct ms_loaded_game *game,
	char *err, size_t err_size)
{
	struct ldr_buf mag = LDR_BUF_INIT, gfx = LDR_BUF_INIT;
	struct c64_disks d;
	struct c64_files files;
	int ok;

	if (!find_disks(path, &d))
		return -1;
	if (d.game->sides > 1 && !d.image[1])
	{
		ldr_error_other_disk(err, err_size, d.game->title);
		free_disks(&d);
		return 0;
	}
	if (!read_files(&d, &files))
	{
		ldr_set_error(err, err_size, "Can't find the game on the disk image of %s",
			d.game->title);
		free_disks(&d);
		return 0;
	}
	if ((ok = build_mag(&d, &files, &mag, err, err_size)))
	{
		fix_mag(d.game, &mag);
		ldr_set_game(game, &mag, &gfx, build_gfx(&d, &files, &gfx), d.game->title,
			d.game->ifid);
	}
	else
		ldr_buf_free(&mag);
	free_disks(&d);
	return ok;
}

/* The game file is the disk image whose name comes first. */
static int c64_identify(const char *path, char *ifid, size_t ifid_size,
	char *game_path, size_t game_path_size, const char **title)
{
	struct c64_disks d;
	int ok;

	if (!find_disks(path, &d))
		return -1;
	ok = ldr_report_identity(ifid, ifid_size, game_path, game_path_size, title,
		d.game->ifid, d.game->title, d.path[0]);
	free_disks(&d);
	return ok;
}

/* Myth is the one game on a single disk. */
static int c64_image(const type8 *data, size_t size, const char **ifid,
	const char **title)
{
	const struct c64_game *g;

	if ((size != D64_SIZE && size != D64_SIZE_WITH_ERRORS) ||
		!(g = game_of_image(data)) || g->sides != 1)
		return 0;
	*ifid = g->ifid;
	*title = g->title;
	return 1;
}

const struct ms_loader ms_loader_c64 = { c64_name_matches, c64_load, c64_identify, c64_image };
