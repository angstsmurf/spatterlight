/*
 * loader_cpc.c -- the Amstrad CPC and Spectrum +3 releases, from .dsk
 * disk images.
 *
 * The games came on two disk sides in the CPC's own CP/M-like format.
 * Their files are named as on MS-DOS, a prefix and a number: PAWN0 to
 * PAWN4, GUILD0 to GUILD7, JINX, CORR, FILE (Fish!).
 *
 *   The Pawn                      later games
 *   1  game code, packed          1  first part of the code, scrambled
 *   2  second strings, packed     2  second string section
 *   3  first string section       3  first string section
 *   4  pictures, after an index   4  picture index
 *                                 5  pictures
 *                                 6  second part of the code, scrambled
 *                                 7  more pictures
 *                                 8  dictionary, scrambled (not in Guild)
 *
 * File 0 is the interpreter. The Pawn, The Guild of Thieves and Jinxter
 * have been tried; for the others there were no disks to test with.
 *
 * The Spectrum +3 releases are in the same kind of image, one disk a
 * game, with the same file names and no pictures: 1 is the code, 2 the
 * second string section and 4 the dictionary, all packed like The Pawn's
 * code above, and 3 the first string section. The Pawn's file 4 and file
 * 5 of the others are not used. The Pawn, Jinxter, Corruption and Fish!
 * have been tried.
 *
 * What the files are, the scrambling and the picture format are from
 * dMagnetic 0.36 (loader_dsk.c, gfx1loader.c), Copyright 2023,
 * dettus@dettus.net, under this licence:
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
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "loader_internal.h"

/* Games */

struct cpc_game
{
	const char *title, *ifid, *prefix;
	type8 version;
	/* Where undo snapshots are taken and where the question about a word
	   of the documentation is asked. The code differs from that of every
	   other release, so both are found by what the code looks like there:
	   hex digits, ?? for any byte. Snapshots are taken 42 bytes past
	   the first pattern, or at undo_at where there is one. Corruption
	   and Fish! are untested on the CPC. */
	const char *undo_pc;
	const char *protection;
	type8 protection_at; /* offset of the two bytes to patch out */
	const char *undo_at;
};

static const struct cpc_game cpc_games[] = {
	{ "The Pawn", "MAGNETIC-1", "PAWN", 0,
	  "ffb2397cffff", "0c40????6cf2a406aadf7fff", 6, 0 },
	{ "The Guild of Thieves", "MAGNETIC-2", "GUILD", 1,
	  "a4003e??f3??303c0003", "a8e7fffe41ec????a406aadf7fff", 8, 0 },
	{ "Jinxter", "MAGNETIC-3", "JINX", 2,
	  0, "a8e7fffe41ec????a406aadf7fff", 8,
	  "a400????f7bff1fba62c" },
	{ "Corruption", "MAGNETIC-4", "CORR", 3,
	  "62400c4100146308", 0, 0, 0 },
	{ "Fish!", "MAGNETIC-5", "FILE", 3,
	  0, "a8e7fffe41ec????a406aadf7fff", 8,
	  "294f????a400????f7bef1fba62c" },
};
#define CPC_GAME_COUNT (sizeof(cpc_games) / sizeof(cpc_games[0]))

/* The Pawn's code is one file; this much of it is data that changes
   during play. */
#define PAWN_UNDO_SIZE 0x3C00

/* Disk images */

#define MAX_IMAGE_SIZE 0x100000
#define SECTOR 512
#define BLOCK 1024
#define DIR_ENTRIES 64
#define DIR_ENTRY 32
#define MAX_TRACK_SECTORS 29
#define MAX_DISKS 4
#define FILE_NUMBERS 9

struct cpc_disk
{
	char *path;
	type8 *image;
	type32 size;
	type32 *sector;      /* offsets of the sectors, in the order of their
	                        numbers, from the first of the directory on */
	type32 sector_count;
	int spectrum;        /* a Spectrum +3 disk */
};

static void free_disk(struct cpc_disk *d)
{
	free(d->path);
	free(d->image);
	free(d->sector);
	memset(d, 0, sizeof(*d));
}

/* Finds the sectors of a disk image, plain or "extended": a 256 byte
   header, then the tracks, each a 256 byte header with a list of its
   sectors followed by their data. */
static int map_sectors(struct cpc_disk *d)
{
	const type8 *image = d->image;
	int extended = !memcmp(image, "EXTENDED", 8);
	type32 tracks, pos = 0x100, t, reserved = 0;

	if (!extended && memcmp(image, "MV - CPC", 8))
		return 0;
	tracks = (type32)image[0x30] * image[0x31];
	if (!tracks || tracks > 0x100 - 0x34 ||
		!(d->sector = calloc(tracks * MAX_TRACK_SECTORS, sizeof(type32))))
		return 0;
	for (t = 0; t < tracks; t++)
	{
		type32 size = extended ? image[0x34 + t] * 0x100u : le16(image + 0x32);
		const type8 *head = image + pos;
		type8 order[MAX_TRACK_SECTORS];
		type32 at[MAX_TRACK_SECTORS];
		type32 count, i, j, next = pos + 0x100;

		if (!size)
			continue;
		if (pos + 0x100 > d->size || memcmp(head, "Track-Info", 10))
			return 0;
		count = head[0x15];
		if (head[0x14] != 2 || count > MAX_TRACK_SECTORS)
			return 0;
		for (i = 0; i < count; i++)
		{
			/* An extended image gives each sector's stored length. */
			type32 stored = extended ? le16(head + 0x18 + 8 * i + 6) : SECTOR;

			at[i] = next;
			next += stored;
			if (stored < SECTOR || next > d->size)
				return 0;
			for (j = i; j > 0 && head[0x18 + 8 * order[j - 1] + 2] > head[0x18 + 8 * i + 2]; j--)
				order[j] = order[j - 1];
			order[j] = (type8)i;
		}
		/* A CPC data disk has sectors C1 to C9 and starts with its
		   directory; a system disk has 41 to 49 and two tracks before
		   it. A Spectrum +3 disk has 1 to 9; its first sector says how
		   it is laid out, and only the layout the games came on (one
		   track before the directory, blocks of 1024 bytes, 64
		   directory entries) is read. */
		if (t == 0 && count)
		{
			type8 first = head[0x18 + 8 * order[0] + 2];
			const type8 *spec = image + at[order[0]];

			if (first == 0x41)
				reserved = 2 * count;
			else if (first == 0x01 && spec[3] == count && spec[4] == 2 &&
				spec[5] == 1 && spec[6] == 3 && spec[7] == 2)
			{
				reserved = count;
				d->spectrum = 1;
			}
			else if (first != 0xC1)
				return 0;
		}
		for (i = 0; i < count; i++)
		{
			if (reserved)
				reserved--;
			else
				d->sector[d->sector_count++] = at[order[i]];
		}
		pos += size;
	}
	return d->sector_count >= DIR_ENTRIES * DIR_ENTRY / SECTOR;
}

/* Returns directory entry n, or 0 if it isn't a file. */
static const type8 *dir_entry(const struct cpc_disk *d, type32 n)
{
	const type8 *e = d->image + d->sector[n * DIR_ENTRY / SECTOR] + n * DIR_ENTRY % SECTOR;

	return e[0] == 0 ? e : 0;
}

/* If the entry is a numbered file of the game, returns its number, else
   -1. */
static int file_number(const type8 *e, const struct cpc_game *g)
{
	size_t n = strlen(g->prefix), i;
	int digit;

	for (i = 0; i < 11; i++)
	{
		char c = (char)(e[1 + i] & 0x7F);

		if (i < n ? c != g->prefix[i] : i > n && c != ' ')
			return -1;
	}
	digit = (e[1 + n] & 0x7F) - '0';
	return digit >= 0 && digit < FILE_NUMBERS ? digit : -1;
}

/* A disk belongs to a game if it has two or more of its numbered files. */
static const struct cpc_game *game_of_disk(const struct cpc_disk *d)
{
	size_t g;
	type32 i;

	for (g = 0; g < CPC_GAME_COUNT; g++)
	{
		unsigned found = 0;

		for (i = 0; i < DIR_ENTRIES; i++)
		{
			const type8 *e = dir_entry(d, i);
			int number = e ? file_number(e, &cpc_games[g]) : -1;

			if (number >= 0)
				found |= 1u << number;
		}
		if (found & (found - 1))
			return &cpc_games[g];
	}
	return 0;
}

/* Reads a disk of one of the games. */
static int read_disk(const char *path, struct cpc_disk *d, const struct cpc_game **game)
{
	struct ldr_buf b = {0, 0, 0, 0};
	FILE *f;
	long size;

	memset(d, 0, sizeof(*d));
	if (!ldr_has_extension(path, "dsk") || !(f = fopen(path, "rb")))
		return 0;
	fseek(f, 0, SEEK_END);
	size = ftell(f);
	fclose(f);
	if (size < 0x200 || size > MAX_IMAGE_SIZE || !ldr_append_file(&b, path) || b.len < 0x200)
	{
		ldr_buf_free(&b);
		return 0;
	}
	d->image = b.p;
	d->size = b.len;
	if (!map_sectors(d) || !(*game = game_of_disk(d)) || !(d->path = strdup(path)))
	{
		free_disk(d);
		return 0;
	}
	return 1;
}

struct cpc_set
{
	const struct cpc_game *game;
	struct cpc_disk disk[MAX_DISKS]; /* the one asked for, then the rest */
	int disks;
	const char *first_path;          /* of the disk whose name comes first */
};

static void free_set(struct cpc_set *s)
{
	int i;

	for (i = 0; i < s->disks; i++)
		free_disk(&s->disk[i]);
	memset(s, 0, sizeof(*s));
}

/* Finds the disks of the game path belongs to: path is a .dsk file or a
   folder with one. The other disks are the images of the same game in
   the same folder, those with a name like the first one's before the
   rest. Returns 0 if there is no game. */
static int find_disks(const char *path, struct cpc_set *s)
{
	char *dir, **list = 0;
	size_t count, i;
	int is_dir, fit, k;

	memset(s, 0, sizeof(*s));
	if (!(dir = ldr_folder_of(path, &is_dir)))
		return 0;
	count = ldr_list_files(dir, "dsk", &list);
	free(dir);
	if (is_dir)
	{
		for (i = 0; i < count && !s->disks; i++)
			s->disks = read_disk(list[i], &s->disk[0], &s->game);
	}
	else
		s->disks = read_disk(path, &s->disk[0], &s->game);
	for (fit = 2; fit >= 1 && s->disks; fit--)
		for (i = 0; i < count && s->disks < MAX_DISKS; i++)
		{
			const char *name = ldr_base_name(s->disk[0].path), *other = ldr_base_name(list[i]);
			struct cpc_disk *d = &s->disk[s->disks];
			const struct cpc_game *game;
			int same = 0;

			if (!strcmp(name, other) || ldr_name_fit(name, other) != fit ||
				!read_disk(list[i], d, &game))
				continue;
			for (k = 0; k < s->disks; k++)
				same |= d->size == s->disk[k].size &&
					!memcmp(d->image, s->disk[k].image, d->size);
			if (game != s->game || same || d->spectrum != s->disk[0].spectrum)
				free_disk(d);
			else
				s->disks++;
		}
	ldr_free_list(list, count);
	for (k = 0; k < s->disks; k++)
		if (!s->first_path ||
			strcasecmp(ldr_base_name(s->disk[k].path), ldr_base_name(s->first_path)) < 0)
			s->first_path = s->disk[k].path;
	return s->disks > 0;
}

/* Files */

/* Appends numbered file of the game from a disk. A file is one or more
   directory entries ("extents"), each with a count of 128 byte records
   and up to 16 block numbers; a block is two sectors. Returns 0 if the
   file isn't on the disk or is damaged. */
static int read_file_from(const struct cpc_disk *d, const struct cpc_game *g, int number,
	struct ldr_buf *out)
{
	type32 extent, start = out->len;

	for (extent = 0; extent < DIR_ENTRIES; extent++)
	{
		const type8 *e = 0;
		type32 i, bytes, block;

		for (i = 0; i < DIR_ENTRIES && !e; i++)
			if ((e = dir_entry(d, i)) &&
				(file_number(e, g) != number || (e[12] & 0x1Fu) + 32u * e[14] != extent))
				e = 0;
		if (!e)
			break;
		bytes = (e[15] > 128 ? 128u : e[15]) * 128;
		for (i = 0; bytes; i++, bytes -= block)
		{
			type32 sector = 2u * e[16 + i];

			block = bytes < BLOCK ? bytes : BLOCK;
			if (i >= 16 || !sector || sector + 1 >= d->sector_count)
			{
				out->len = start;
				return 0;
			}
			ldr_buf_add(out, d->image + d->sector[sector], block < SECTOR ? block : SECTOR);
			if (block > SECTOR)
				ldr_buf_add(out, d->image + d->sector[sector + 1], block - SECTOR);
		}
		if (e[15] < 128)
			break;
	}
	return out->len > start && !out->failed;
}

static int read_file(const struct cpc_set *s, int number, struct ldr_buf *out)
{
	int k;

	for (k = 0; k < s->disks; k++)
		if (read_file_from(&s->disk[k], s->game, number, out))
			return 1;
	return 0;
}

/* The story */

/* Each byte is XORed with one of a sequence that depends on where it
   starts. */
static void descramble(type8 *p, type32 len, type32 start)
{
	type32 value = start & 0xFFFF, i;

	for (i = 0; i < len; i++)
	{
		value = (value + (value << 8) + 0x29) & 0xFFFF;
		p[i] ^= (type8)(value ^ (value >> 8));
	}
}

static int hex_digit(char c)
{
	return c <= '9' ? c - '0' : c - 'a' + 10;
}

/* Finds the one place where the code matches a pattern. Returns its
   offset, or 0 if there is none or more than one. */
static type32 find_pattern(const type8 *code, type32 len, const char *pattern)
{
	type32 n = (type32)strlen(pattern) / 2, i, j, found = 0;

	for (i = 1; i + n <= len; i++)
	{
		for (j = 0; j < n; j++)
			if (pattern[2 * j] != '?' &&
				code[i + j] != hex_digit(pattern[2 * j]) * 16 + hex_digit(pattern[2 * j + 1]))
				break;
		if (j < n)
			continue;
		if (found)
			return 0;
		found = i;
	}
	return found;
}

/* Sets the address undo snapshots are taken at and takes out the
   question about the documentation. */
static void patch_mag(const struct cpc_game *g, struct ldr_buf *mag, type32 code_size)
{
	type8 *code = mag->p + 42;
	type32 at;

	if (g->undo_at && (at = find_pattern(code, code_size, g->undo_at)))
		put_be32(mag->p + 38, at);
	else if (g->undo_pc && (at = find_pattern(code, code_size, g->undo_pc)))
		put_be32(mag->p + 38, at + 42);
	if (g->protection && (at = find_pattern(code, code_size, g->protection)))
	{
		code[at + g->protection_at] = 0x4E; /* NOP */
		code[at + g->protection_at + 1] = 0x71;
	}
}

/* Appends a file of the game, unpacked if it is packed. */
static int add_file(const struct cpc_set *s, int number, int packed, struct ldr_buf *out)
{
	struct ldr_buf raw = {0, 0, 0, 0};
	int ok;

	if (!packed)
		return read_file(s, number, out);
	ok = read_file(s, number, &raw) && ldr_unpack(raw.p, raw.len, out);
	ldr_buf_free(&raw);
	return ok;
}

/* The Spectrum +3 story: all of one disk, the code in one piece. */
static int build_spectrum_mag(const struct cpc_set *s, struct ldr_buf *mag, char *err,
	size_t err_size)
{
	const struct cpc_game *g = s->game;
	type32 code_size, string1_size, string2_size, dict_size, start;
	int ok;

	ok = add_file(s, 1, 1, mag);
	code_size = mag->len - 42;
	start = mag->len;
	ok = ok && add_file(s, 3, 0, mag);
	string1_size = mag->len - start;
	start = mag->len;
	ok = ok && add_file(s, 2, 1, mag);
	string2_size = mag->len - start;
	start = mag->len;
	/* The Pawn keeps its dictionary in its code; its fourth file is
	   something else. */
	if (g->version > 1)
		ok = ok && add_file(s, 4, 1, mag);
	dict_size = mag->len - start;
	if (!ok || mag->failed || code_size < 4 || mag->p[42] != 0x49 || mag->p[43] != 0xFA)
	{
		ldr_set_error(err, err_size, mag->failed ? "Out of memory" :
			"The disk image of %s is damaged", g->title);
		return 0;
	}
	put_be32(mag->p + 0, 0x4D615363); /* MaSc */
	put_be32(mag->p + 4, mag->len);
	put_be32(mag->p + 8, 42);
	mag->p[13] = g->version;
	put_be32(mag->p + 14, code_size);
	/* As on the CPC, strings past 64K count as part of the second
	   section. */
	put_be32(mag->p + 18, string1_size < 0x10000 ? string1_size : 0x10000);
	put_be32(mag->p + 22, string1_size < 0x10000 ? string2_size :
		string1_size - 0x10000 + string2_size);
	put_be32(mag->p + 26, dict_size);
	put_be32(mag->p + 30, string1_size);
	put_be32(mag->p + 34, code_size);
	patch_mag(g, mag, code_size);
	return 1;
}

/* The .mag layout: header, code, string section 1, string section 2,
   dictionary. Strings past 64K of the first section count as part of the
   second, whose file starts with the decoding table. */
static int build_mag(const struct cpc_set *s, struct ldr_buf *mag, char *err, size_t err_size)
{
	const struct cpc_game *g = s->game;
	struct ldr_buf packed = {0, 0, 0, 0};
	type32 code_size, undo_size, string1_size, string2_size, dict_size = 0, start, i;
	int ok, missing = 0;

	ldr_buf_add_zeros(mag, 42);

	if (s->disk[0].spectrum)
		return build_spectrum_mag(s, mag, err, err_size);
	if (g->version == 0)
	{
		ok = (missing = !read_file(s, 1, &packed)) == 0 && ldr_unpack(packed.p, packed.len, mag);
		ldr_buf_free(&packed);
		undo_size = PAWN_UNDO_SIZE;
	}
	else
	{
		ok = (missing = !read_file(s, 1, mag)) == 0;
		undo_size = mag->len - 42;
		if (ok)
			descramble(mag->p + 42, undo_size, 0x1803);
		/* The second part has a sequence of its own for every 128
		   bytes. */
		start = mag->len;
		if (ok && (ok = (missing = !read_file(s, 6, mag)) == 0))
			for (i = start; i < mag->len; i += 128)
				descramble(mag->p + i, mag->len - i < 128 ? mag->len - i : 128,
					undo_size + (i - start));
	}
	code_size = mag->len - 42;
	ok = ok && code_size > undo_size && mag->p[42] == 0x49 && mag->p[43] == 0xFA;

	start = mag->len;
	ok = ok && (missing = !read_file(s, 3, mag)) == 0;
	string1_size = mag->len - start;
	start = mag->len;
	if (ok && g->version == 0)
	{
		ok = (missing = !read_file(s, 2, &packed)) == 0 && ldr_unpack(packed.p, packed.len, mag);
		ldr_buf_free(&packed);
	}
	else
		ok = ok && (missing = !read_file(s, 2, mag)) == 0;
	string2_size = mag->len - start;
	start = mag->len;
	if (ok && g->version > 1 && (ok = (missing = !read_file(s, 8, mag)) == 0))
	{
		dict_size = mag->len - start;
		descramble(mag->p + start, dict_size, 0x1803);
	}
	if (!ok || mag->failed)
	{
		ldr_set_error(err, err_size, mag->failed ? "Out of memory" :
			missing ? "Can't find the other disk of %s. Both disk images must be in "
			"the same folder" : "The disk image of %s is damaged", g->title);
		return 0;
	}

	put_be32(mag->p + 0, 0x4D615363); /* MaSc */
	put_be32(mag->p + 4, mag->len);
	put_be32(mag->p + 8, 42);
	mag->p[13] = g->version;
	put_be32(mag->p + 14, code_size);
	if (string1_size < 0x10000)
	{
		put_be32(mag->p + 18, string1_size);
		put_be32(mag->p + 22, string2_size);
	}
	else
	{
		put_be32(mag->p + 18, 0x10000);
		put_be32(mag->p + 22, string1_size - 0x10000 + string2_size);
	}
	put_be32(mag->p + 26, dict_size);
	put_be32(mag->p + 30, string1_size); /* start of the decoding table */
	put_be32(mag->p + 34, undo_size);
	patch_mag(g, mag, code_size);
	return 1;
}

/* Pictures */

#define PIC_SLOTS 32
#define CPC_WIDTH 160
#define CPC_HEIGHT 152
#define CPC_PIXELS (CPC_WIDTH * CPC_HEIGHT)

/* Decodes a mode 0 picture of 160 x 152 pixels, drawn twice as wide.

   It is a bit stream read through a tree: a size byte, then size + 1
   pairs of branches (taken on 1 and on 0), leaves having bit 7 set. The
   first two colours are black and white; the first 14 symbols are the
   others, each one of the CPC's 27: blue + 3 * red + 9 * green, of three
   levels each. After that a symbol below 16 is a pixel and a higher one,
   n, repeats the last pixel n - 16 times. Every pixel is then XORed with
   the one two rows above it. */
static int decode_picture(const type8 *data, type32 len, struct ldr_picture *pic)
{
	static const type8 levels[3] = { 0, 4, 7 };
	struct ldr_bit_reader r;
	type32 tree_size, node = 0, colours = 2, done = 0, i;
	type8 *pixels, last = 0;
	int bit;

	memset(pic, 0, sizeof(*pic));
	if (len < 4 || (tree_size = 2 * (data[0] + 1u)) + 1 > len ||
		!(pixels = malloc(2 * CPC_PIXELS)))
		return 0;
	pic->palette[1] = 0x777;
	r.p = data + 1 + tree_size;
	r.end = data + len;
	r.mask = 0;
	r.byte = 0;
	while (done < CPC_PIXELS && (bit = ldr_next_bit(&r)) >= 0)
	{
		type32 sym, repeat = 1;

		node = data[1 + 2 * node + (bit == 0)];
		if (node < 0x80)
		{
			if (2 * node + 1 >= tree_size)
				break;
			continue;
		}
		sym = node & 0x7F;
		node = 0;
		if (colours < 16)
		{
			if (sym >= 27)
				break;
			pic->palette[colours++] = (type16)(levels[sym / 3 % 3] << 8 |
				levels[sym / 9] << 4 | levels[sym % 3]);
			continue;
		}
		if (sym & 0x70)
			repeat = sym - 0x10;
		else
			last = (type8)sym;
		while (repeat-- && done < CPC_PIXELS)
			pixels[done++] = last;
	}
	if (done < CPC_PIXELS)
	{
		free(pixels);
		return 0;
	}
	for (i = 2 * CPC_WIDTH; i < CPC_PIXELS; i++)
		pixels[i] ^= pixels[i - 2 * CPC_WIDTH];
	for (i = CPC_PIXELS; i-- > 0;)
		pixels[2 * i] = pixels[2 * i + 1] = pixels[i];
	pic->width = 2 * CPC_WIDTH;
	pic->height = CPC_HEIGHT;
	pic->pixels = pixels;
	return 1;
}

/* The Pawn has its pictures in file 4, after 29 little-endian offsets to
   them. In the later games file 4 is 32 such offsets, into file 5 if the
   top byte is set and else into file 7. */
static int build_gfx(const struct cpc_set *s, struct ldr_buf *out)
{
	struct ldr_buf file[3] = { {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0} };
	type32 slot, slots, pictures = 0;
	int pawn = s->game->version == 0;

	if (!read_file(s, 4, &file[0]))
		return 0;
	if (!pawn)
	{
		read_file(s, 5, &file[1]);
		read_file(s, 7, &file[2]);
	}
	slots = pawn ? 29 : PIC_SLOTS;
	if (file[0].len < 4 * slots)
		slots = 0;

	ldr_buf_add(out, "MaPi", 4);
	ldr_buf_add_zeros(out, 4 + 4 * (PIC_SLOTS + 1));
	for (slot = 0; slot < PIC_SLOTS && !out->failed; slot++)
	{
		struct ldr_picture pic;
		int ok = 0;

		if (slot < slots)
		{
			type32 offset = le32(file[0].p + 4 * slot);
			const struct ldr_buf *from = pawn ? &file[0] : offset >> 24 ? &file[1] : &file[2];

			offset &= 0xFFFFFF;
			ok = offset < from->len &&
				decode_picture(from->p + offset, from->len - offset, &pic);
		}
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
	ldr_buf_free(&file[0]);
	ldr_buf_free(&file[1]);
	ldr_buf_free(&file[2]);
	if (out->failed || !pictures)
		return 0;
	put_be32(out->p + 4, out->len);
	return 1;
}

/* Entry points */

static int cpc_name_matches(const char *path)
{
	return ldr_has_extension(path, "dsk");
}

static int cpc_load(const char *path, struct ms_loaded_game *game,
	char *err, size_t err_size)
{
	struct ldr_buf mag = {0, 0, 0, 0}, gfx = {0, 0, 0, 0};
	struct cpc_set s;
	int ok;

	if (!find_disks(path, &s))
		return -1;
	if ((ok = build_mag(&s, &mag, err, err_size)))
	{
		if (!s.disk[0].spectrum && build_gfx(&s, &gfx))
		{
			game->gfx = gfx.p;
			game->gfx_size = gfx.len;
		}
		else
			ldr_buf_free(&gfx);
		game->mag = mag.p;
		game->mag_size = mag.len;
		game->title = s.game->title;
		game->ifid = s.game->ifid;
	}
	else
		ldr_buf_free(&mag);
	free_set(&s);
	return ok;
}

/* The game file is the disk image whose name comes first. */
static int cpc_identify(const char *path, char *ifid, size_t ifid_size,
	char *game_path, size_t game_path_size, const char **title)
{
	struct cpc_set s;
	int ok;

	if (!find_disks(path, &s))
		return -1;
	snprintf(ifid, ifid_size, "%s", s.game->ifid);
	snprintf(game_path, game_path_size, "%s", s.first_path);
	if (title)
		*title = s.game->title;
	ok = strlen(s.game->ifid) < ifid_size && strlen(s.first_path) < game_path_size;
	free_set(&s);
	return ok;
}

const struct ms_loader ms_loader_cpc = { cpc_name_matches, cpc_load, cpc_identify };
