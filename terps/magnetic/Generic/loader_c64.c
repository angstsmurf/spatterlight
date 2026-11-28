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

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "loader_internal.h"

#define D64_SIZE 174848
#define D64_SIZE_WITH_ERRORS (D64_SIZE + 683)
#define SECTOR 256
#define MAX_FILES 64
#define PIC_SLOTS 32

struct c64_game
{
	const char *title, *ifid;
	char word[5];          /* at 0x1EB of every side */
	type8 version, sides;
	type32 undo_pc;
	type32 protection;     /* where in the .mag file to patch; 0 = none */
	type8 patch[2], patch_size;
	/* For each picture number, which of the disk's pictures it is,
	   counted in the order of the file list; -1 = none. */
	signed char order[PIC_SLOTS];
};

static const struct c64_game c64_games[] = {
	{ "The Pawn", "MAGNETIC-1", "PAWN", 0, 2, 0x3FB0, 0x3DE6, { 0x4E, 0x71 }, 2,
	  { 4, 26, 13, 23, 0, 8, 29, 5, 18, 19, 3, 9, 12, 11, 16, 22,
	    17, 21, 28, 6, 27, 25, 24, 2, 1, 20, 14, 7, 15, 10, -1, -1 } },
	{ "The Guild of Thieves", "MAGNETIC-2", "SWAG", 1, 2, 0x6CAC, 0x6C52, { 0x4E, 0x71 }, 2,
	  { 9, 17, 20, 0, 26, 19, 11, 12, 4, 5, 2, 13, 14, 8, 6, 1,
	    15, 16, 3, 24, 21, 28, 22, 25, 18, 23, 7, 10, 27, -1, -1, -1 } },
	{ "Jinxter", "MAGNETIC-3", "ARSE", 2, 2, 0x488C, 0x4310, { 0x4E, 0x71 }, 2,
	  { 4, 0, 5, 6, 7, -1, 8, 1, 9, 10, 11, 12, 13, 14, 15, 16,
	    17, 2, 3, 27, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 26, 26 } },
	{ "Corruption", "MAGNETIC-4", "COKE", 3, 2, 0x4336, 0, { 0, 0 }, 0,
	  { 24, 8, 9, 25, 10, 13, 15, 16, 17, 1, 18, 23, 21, 6, 5, 4,
	    12, 14, 2, 3, 11, 20, 7, 22, 19, 0, -1, -1, -1, -1, -1, -1 } },
	{ "Fish!", "MAGNETIC-5", "GLUG", 3, 2, 0x3F72, 0x3A6C, { 0x4E, 0x71 }, 2,
	  { 3, 21, 8, 11, 18, 16, 17, 4, 2, 5, 1, 6, 9, 10, 14, 20,
	    22, 24, 25, 0, 15, 23, 7, 19, 13, 12, 26, -1, -1, -1, -1, -1 } },
	{ "Myth", "MAGNETIC-6", "GODS", 3, 1, 0x3940, 0x3080, { 0x60, 0 }, 1,
	  { 0, 1, 2, 3, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
	    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 } },
};
#define C64_GAME_COUNT (sizeof(c64_games) / sizeof(c64_games[0]))

/* Disk images */

static const struct c64_game *game_of_image(const type8 *image)
{
	size_t i;

	if (image[0] != 'M' || image[1] != 'S')
		return 0;
	for (i = 0; i < C64_GAME_COUNT; i++)
		if (!memcmp(image + 0x1EB, c64_games[i].word, 4))
			return &c64_games[i];
	return 0;
}

/* Reads a disk side of one of the games. Returns a malloc'ed image of
   D64_SIZE bytes, or 0. */
static type8 *read_image(const char *path, const struct c64_game **game)
{
	struct ldr_buf b = {0, 0, 0, 0};
	FILE *f;
	long size;

	if (!ldr_has_extension(path, "d64") || !(f = fopen(path, "rb")))
		return 0;
	fseek(f, 0, SEEK_END);
	size = ftell(f);
	fclose(f);
	if ((size != D64_SIZE && size != D64_SIZE_WITH_ERRORS) ||
		!ldr_append_file(&b, path) || b.len < D64_SIZE || !(*game = game_of_image(b.p)))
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

/* Finds the disks of the game path belongs to: path is a .d64 file or a
   folder with one. Returns 0 if there is no game. */
static int find_disks(const char *path, struct c64_disks *d)
{
	const struct c64_game *other_game;
	char *dir, **list = 0;
	size_t count, i;
	int is_dir, best = 0;

	memset(d, 0, sizeof(*d));
	if (!(dir = ldr_folder_of(path, &is_dir)))
		return 0;
	count = ldr_list_files(dir, "d64", &list);
	free(dir);

	if (is_dir)
	{
		for (i = 0; i < count && !d->image[0]; i++)
			if ((d->image[0] = read_image(list[i], &d->game)))
				d->path[0] = strdup(list[i]);
	}
	else if ((d->image[0] = read_image(path, &d->game)))
		d->path[0] = strdup(path);
	if (!d->image[0] || !d->path[0])
	{
		ldr_free_list(list, count);
		free_disks(d);
		return 0;
	}

	/* The other side is a different disk of the same game, by
	   preference one with a name like this one's. */
	for (i = 0; i < count && d->game->sides > 1; i++)
	{
		const char *name = ldr_base_name(d->path[0]), *other = ldr_base_name(list[i]);
		int fit = ldr_name_fit(name, other);
		type8 *image;

		if (!strcmp(name, other) || fit <= best || !(image = read_image(list[i], &other_game)))
			continue;
		if (other_game != d->game || !memcmp(image, d->image[0], D64_SIZE))
		{
			free(image);
			continue;
		}
		free(d->image[1]);
		free(d->path[1]);
		d->image[1] = image;
		d->path[1] = strdup(list[i]);
		best = fit;
	}
	ldr_free_list(list, count);

	if (d->path[1] && strcasecmp(ldr_base_name(d->path[1]), ldr_base_name(d->path[0])) < 0)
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

/* Undoes the scrambling of a sector, which depends on the sector's
   number in its file: the bytes are in reverse order, those before the
   pivot are XORed with it and those after it with the plain byte
   pivot + 1 places before them. */
static void descramble(const type8 *in, type8 *out, type32 number)
{
	type32 pivot = number % 8, i;

	for (i = 0; i < SECTOR; i++)
		out[i] = in[SECTOR - 1 - i];
	for (i = 0; i < pivot; i++)
		out[i] ^= out[pivot];
	for (i = pivot + 1; i < SECTOR; i++)
		out[i] ^= out[i - (1 + pivot)];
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
	const struct c64_file *file = &files->file[number];
	type32 track = file->track, sector = file->sector, i;

	if (number >= files->count)
		return 0;
	for (i = 0; i < file->length; i++)
	{
		const type8 *data = sector_at(files->side[file->side], track, sector);
		type8 plain[SECTOR];

		if (!data)
			return 0;
		if (scramble_from >= 0)
		{
			descramble(data, plain, (type32)scramble_from + i);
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
			if (data[0] != 0x49 || data[1] != 0xFA)
			{
				descramble(data, plain, 0);
				if ((plain[0] != 0x49 || plain[1] != 0xFA) &&
					(plain[2] != 0x49 || plain[3] != 0xFA))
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
	struct ldr_buf packed = {0, 0, 0, 0};
	type32 code1_size, code_size, string1_size, string2_size, dict_size = 0, start;
	type32 decode, i;
	int ok;

	ldr_buf_add_zeros(mag, 42);

	ok = add_file(files, files->code, files->scrambled ? 0 : -1, &packed);
	if (ok && (packed.p[0] != 0x49 || packed.p[1] != 0xFA))
	{
		type32 end = be16(packed.p);

		if (end > packed.len)
			ok = 0;
		for (i = 2; ok && i < end; i++)
			if (packed.p[i])
				ldr_buf_add(mag, packed.p + i, 1);
			else if (++i < end)
				ldr_buf_add_zeros(mag, packed.p[i]);
		ldr_buf_add_zeros(mag, (SECTOR - (mag->len - 42) % SECTOR) % SECTOR);
	}
	else if (ok)
		ldr_buf_add(mag, packed.p, packed.len);
	ldr_buf_free(&packed);
	code1_size = mag->len - 42;

	ok = ok && add_file(files, 1,
		files->scrambled ? (long)files->file[files->code].length : -1, mag);
	code_size = mag->len - 42;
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
		ldr_set_error(err, err_size, mag->failed ? "Out of memory" :
			"The disk image of %s is damaged", g->title);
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

	put_be32(mag->p + 0, 0x4D615363); /* MaSc */
	put_be32(mag->p + 4, mag->len);
	put_be32(mag->p + 8, 42);
	mag->p[13] = g->version;
	put_be32(mag->p + 14, code_size);
	put_be32(mag->p + 18, string1_size);
	put_be32(mag->p + 22, string2_size);
	put_be32(mag->p + 26, dict_size);
	put_be32(mag->p + 30, decode);
	put_be32(mag->p + 34, code1_size);
	put_be32(mag->p + 38, g->undo_pc);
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
		pawn_e0 = 0x86, guild_a[2] = { 0x4B, 0xFE }, guild_b[4] = { 0x3F, 0x06, 0x4E, 0x71 },
		jinxter = 0x58;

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
		patch(mag, 0xD212, 0x50, &jinxter, 1);
	/* The question about a word of the documentation. */
	if (g->protection && g->protection + g->patch_size <= mag->len)
		memcpy(mag->p + g->protection, g->patch, g->patch_size);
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
static int decode_picture(const type8 *data, type32 len, int version, struct ldr_picture *pic)
{
	type8 buf[C64_MAX_DATA], table[256], three[3] = {0, 0, 0}, colour[4] = {0, 0, 0, 0};
	type8 last = 0, byte = 0;
	type32 expected = 0, done = 0, node = 0, pos, bits = 0, symbols = 0;
	type32 table_size = 0, table_count = 0, cell, i, j, colours;
	int format = 0, header = 1;

	if (!len || (pos = 1 + (data[0] + 1) * 2) >= len)
		return 0;
	memset(buf, 0, sizeof(buf));
	while (header || done < expected)
	{
		type8 branch;

		if (!bits)
		{
			if (pos >= len)
				return 0;
			byte = data[pos++];
			bits = 8;
		}
		if (2 * node + 2 >= len)
			return 0;
		branch = data[2 * node + (byte & 0x80 ? 1 : 2)];
		byte <<= 1;
		bits--;
		if (branch & 0x80)
		{
			node = branch & 0x7F;
			continue;
		}
		node = 0;
		if (symbols < 3)
		{
			three[symbols++] = branch;
			continue;
		}
		symbols = 0;
		for (i = 0; i < 3; i++)
			three[i] |= (branch << (2 + 2 * i)) & 0xC0;

		if (header)
		{
			header = 0;
			if (version == 0)
			{
				colour[0] = three[0] & 0xF;
				colour[3] = three[1] & 0xF;
				table_size = three[2];
				expected = C64_BITMAP + 64 + C64_CELLS;
			}
			else if ((format = three[0]) == 0)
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
			continue;
		}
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

	pic->width = 2 * C64_WIDTH;
	pic->height = C64_HEIGHT;
	if (!(pic->pixels = malloc(pic->width * pic->height)))
		return 0;
	for (i = 0; i < 16; i++)
	{
		type32 rgb = c64_palette[i];

		pic->palette[i] = (type16)
			(((((rgb >> 20) & 0x3FF) * 7 + 511) / 1023) << 8 |
			 ((((rgb >> 10) & 0x3FF) * 7 + 511) / 1023) << 4 |
			 (((rgb & 0x3FF) * 7 + 511) / 1023));
	}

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
static int build_gfx(const struct c64_disks *d, const struct c64_files *files,
	struct ldr_buf *out)
{
	type32 slot, i, pictures = 0;

	ldr_buf_add(out, "MaPi", 4);
	ldr_buf_add_zeros(out, 4 + 4 * (PIC_SLOTS + 1));
	for (slot = 0; slot < PIC_SLOTS && !out->failed; slot++)
	{
		struct ldr_buf data = {0, 0, 0, 0};
		struct ldr_picture pic;
		int which = d->game->order[slot], ok = 0;

		for (i = 0; i < files->count && which >= 0 && !ok; i++)
			if (is_picture(files, i) && which-- == 0)
			{
				add_file(files, i, -1, &data);
				ok = data.len && decode_picture(data.p, data.len, d->game->version, &pic);
			}
		ldr_buf_free(&data);
		put_be32(out->p + 8 + 4 * slot, out->len);
		if (ok)
		{
			ldr_add_mapi_picture(out, &pic);
			free(pic.pixels);
			pictures++;
		}
		else
			ldr_add_mapi_blank(out);
	}
	if (out->failed || !pictures)
		return 0;
	put_be32(out->p + 4, out->len);
	return 1;
}

/* Entry points */

static int c64_name_matches(const char *path)
{
	return ldr_has_extension(path, "d64");
}

static int c64_load(const char *path, struct ms_loaded_game *game,
	char *err, size_t err_size)
{
	struct ldr_buf mag = {0, 0, 0, 0}, gfx = {0, 0, 0, 0};
	struct c64_disks d;
	struct c64_files files;
	int ok;

	if (!find_disks(path, &d))
		return -1;
	if (d.game->sides > 1 && !d.image[1])
	{
		ldr_set_error(err, err_size, "Can't find the other disk of %s. Both disk images "
			"must be in the same folder", d.game->title);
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
		if (build_gfx(&d, &files, &gfx))
		{
			game->gfx = gfx.p;
			game->gfx_size = gfx.len;
		}
		else
			ldr_buf_free(&gfx);
		game->mag = mag.p;
		game->mag_size = mag.len;
		game->title = d.game->title;
		game->ifid = d.game->ifid;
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
	snprintf(ifid, ifid_size, "%s", d.game->ifid);
	snprintf(game_path, game_path_size, "%s", d.path[0]);
	if (title)
		*title = d.game->title;
	ok = strlen(d.game->ifid) < ifid_size && strlen(d.path[0]) < game_path_size;
	free_disks(&d);
	return ok;
}

const struct ms_loader ms_loader_c64 = { c64_name_matches, c64_load, c64_identify };
