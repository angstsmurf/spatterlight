/*
 * loader_archimedes.c -- the Acorn Archimedes releases, from .adf images
 * of their 800K ADFS floppy disks.
 *
 * A game is a directory of numbered files with a letter before the
 * number: 6 is the code, 7 the dictionary, 8 the second string section
 * and 9 the first, 10 or 11 the pictures. All but 9 and 10 are packed the way
 * the MS-DOS release's files are. The pictures are those of the Amiga
 * and Atari ST, one after the other, each behind 48 bytes that give its
 * colours to the Archimedes; that header is all there is to tell where
 * a picture starts.
 *
 * Fish! and Corruption were tried. The Pawn, The Guild of Thieves and
 * Jinxter were not, as there were no disks of them to test with.
 *
 * Which file is which, the order of Jinxter's pictures and how a
 * picture is found are from dMagnetic 0.36 (loader_archimedes.c),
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
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "loader_internal.h"

#define DISK_SIZE 819200
#define MIN_IMAGE_SIZE 0x1000
#define DIR_SIZE 0x800
#define DIR_ENTRY 26
#define MAX_DEPTH 5
#define MAP_START 0x40 /* of the allocation bits in the new map */
#define MAP_END 0x400
#define FILE_CODE 6
#define FILE_DICT 7
#define FILE_STRING2 8
#define FILE_STRING1 9
#define FILE_PICTURES 10
#define FILE_NUMBERS 12
#define PICTURE_HEADER 48
#define SLOTS 32

/* Games */

struct arc_game
{
	const char *title, *ifid;
	const char *directory; /* the name of the one the files are in */
	type8 version;
	type32 undo_size;
	/* Where undo snapshots are taken and where the question about a word
	   of the documentation is asked, as patterns: see loader_cpc.c. */
	const char *undo_pc;
	const char *protection;
	type8 protection_at;
	/* The slot of each picture of the file, if they aren't in order. */
	type8 order[SLOTS];
};

static const struct arc_game arc_games[] = {
	{ "The Pawn", "MAGNETIC-1", "Pawn", 0, 0x3600,
	  "ffb2397cffff", "0c40????6cf2a406aadf7fff", 6, { 0 } },
	{ "The Guild of Thieves", "MAGNETIC-2", "GUILD", 1, 0x5000,
	  "a4003e??f3??303c0003", "a8e7fffe41ec????a406aadf7fff", 8, { 0 } },
	{ "Jinxter", "MAGNETIC-3", "Jinxter", 2, 0x2C00,
	  "2f1e700010186710b06c", "a8e7fffe41ec????a406aadf7fff", 8,
	  { 16, 21, 22, 11, 0, 6, 3, 15, 24, 7, 12, 13, 1, 28, 26, 17,
	    23, 9, 4, 18, 25, 20, 10, 8, 19, 14, 2 } },
	{ "Corruption", "MAGNETIC-4", "Corruption", 3, 0x2100,
	  "62400c4100146308", 0, 0, { 0 } },
	{ "Fish!", "MAGNETIC-5", "Fish!", 3, 0x2300,
	  "6608f055225f225f", "a8e7fffe41ec????a406aadf7fff", 8, { 0 } },
};
#define ARC_GAME_COUNT (sizeof(arc_games) / sizeof(arc_games[0]))

/* The disk */

struct arc_file
{
	type32 indicator, length;
};

struct arc_disk
{
	struct ldr_buf image;
	int new_map;       /* E format; otherwise the address is the indicator */
	type32 sector, id_bits, bytes_per_bit;
	const struct arc_game *game;
	struct arc_file files[FILE_NUMBERS];
	int truncated;     /* a file of the game ends past the image */
};

static int map_bit(const struct arc_disk *d, type32 bit)
{
	return d->image.p[bit >> 3] >> (bit & 7) & 1;
}

/* Appends length bytes of the object with an indicator. With the old map
   that is where it is, in units of 256 bytes. With the new one the top
   16 bits are an id and the object is the pieces of the map that begin
   with it, in order; a piece is the id, zeros and a one, and a bit of
   the map is so many bytes of the disk. If the low byte isn't 0, the
   object shares its piece with others and starts that many sectors in,
   less one. What lies past the end of a cut off image is read as zeros.
   Returns 0 if the object isn't on the disk. */
static int read_object(struct arc_disk *d, type32 indicator, type32 length, struct ldr_buf *out)
{
	type32 skip = 0, left = length, bit, id, k;

	if (!d->new_map)
	{
		type32 at = indicator << 8, have;

		if (at >= DISK_SIZE || length > DISK_SIZE - at)
			return 0;
		have = at >= d->image.len ? 0 : d->image.len - at;
		if (have > length)
			have = length;
		ldr_buf_add(out, d->image.p + at, have);
		ldr_buf_add_zeros(out, length - have);
		if (have < length)
			d->truncated = 1;
		return !out->failed;
	}
	if (indicator & 0xFF)
		skip = ((indicator & 0xFF) - 1) * d->sector;
	for (bit = MAP_START * 8; bit + d->id_bits < MAP_END * 8 && left;)
	{
		type32 start = bit, at, size;

		for (id = 0, k = 0; k < d->id_bits; k++)
			id |= (type32)map_bit(d, bit + k) << k;
		for (bit += d->id_bits; bit < MAP_END * 8 && !map_bit(d, bit); bit++)
			;
		bit++;
		if (id != indicator >> 8)
			continue;
		at = (start - MAP_START * 8) * d->bytes_per_bit;
		size = (bit - start) * d->bytes_per_bit;
		if (skip >= size)
		{
			skip -= size;
			continue;
		}
		at += skip;
		size -= skip;
		skip = 0;
		if (size > left)
			size = left;
		if (at >= d->image.len || size > d->image.len - at)
			return 0;
		ldr_buf_add(out, d->image.p + at, size);
		left -= size;
	}
	return !left && !out->failed;
}

/* Goes through a directory and those in it for one that has the files
   of a game and the name of one. An entry is a name of 10 characters,
   ended by a carriage return if it is shorter, load and execution
   addresses, the length, the indicator in three bytes and attributes,
   of which bit 3 is set for a directory. */
static void scan_directory(struct arc_disk *d, type32 indicator, const char *name, int depth)
{
	struct ldr_buf dir = {0, 0, 0, 0};
	struct arc_file files[FILE_NUMBERS];
	unsigned found = 0;
	type32 i;
	size_t g;

	memset(files, 0, sizeof(files));
	if (depth > MAX_DEPTH || !read_object(d, indicator, DIR_SIZE, &dir) ||
		(memcmp(dir.p + 1, "Hugo", 4) && memcmp(dir.p + 1, "Nick", 4)))
	{
		ldr_buf_free(&dir);
		return;
	}
	for (i = 5; i + DIR_ENTRY <= DIR_SIZE && dir.p[i] && !d->game; i += DIR_ENTRY)
	{
		const type8 *e = dir.p + i;
		char entry[11];
		type32 k, number = 0;

		for (k = 0; k < 10 && (e[k] & 0x7F) > ' '; k++)
			entry[k] = (char)(e[k] & 0x7F);
		entry[k] = 0;
		if (e[25] & 8)
		{
			scan_directory(d, e[22] | e[23] << 8 | (type32)e[24] << 16, entry, depth + 1);
			continue;
		}
		/* A letter and a number of one or two digits */
		if (k < 2 || k > 3 || entry[1] < '0' || entry[1] > '9' ||
			(k == 3 && (entry[2] < '0' || entry[2] > '9')))
			continue;
		number = (type32)atoi(entry + 1);
		if (number < FILE_NUMBERS)
		{
			files[number].indicator = e[22] | e[23] << 8 | (type32)e[24] << 16;
			files[number].length = le32(e + 18);
			found |= 1u << number;
		}
	}
	ldr_buf_free(&dir);
	if (d->game || (found & (1u << FILE_CODE | 1u << FILE_STRING2 | 1u << FILE_STRING1)) !=
		(1u << FILE_CODE | 1u << FILE_STRING2 | 1u << FILE_STRING1))
		return;
	for (g = 0; g < ARC_GAME_COUNT; g++)
		if (!strcasecmp(name, arc_games[g].directory) &&
			(arc_games[g].version == 0 || (found & 1u << FILE_DICT)))
		{
			d->game = &arc_games[g];
			memcpy(d->files, files, sizeof(files));
			return;
		}
}

/* Reads a disk image and finds the game on it. The new map, of the E
   format, begins with a record of the disk's shape and has "Nick"
   directories, the root's at 0x800; a disk with the old map and "Hugo"
   directories has its root at 0x400. Returns 0 if there is no game. */
static int open_disk(const char *path, struct arc_disk *d)
{
	FILE *f;
	long size;

	memset(d, 0, sizeof(*d));
	if (!ldr_has_extension(path, "adf") || !(f = fopen(path, "rb")))
		return 0;
	fseek(f, 0, SEEK_END);
	size = ftell(f);
	fclose(f);
	if (size < MIN_IMAGE_SIZE || size > DISK_SIZE || !ldr_append_file(&d->image, path) ||
		d->image.len < MIN_IMAGE_SIZE)
		goto fail;
	if (!memcmp(d->image.p + 0x401, "Hugo", 4))
		scan_directory(d, 0x400 >> 8, "$", 0);
	else if (!memcmp(d->image.p + 0x801, "Nick", 4))
	{
		const type8 *p = d->image.p;

		/* One zone, which is all a floppy has. */
		if (p[4] < 8 || p[4] > 10 || p[8] < 9 || p[8] > 16 || p[9] > 12 || p[13] != 1)
			goto fail;
		d->new_map = 1;
		d->sector = 1u << p[4];
		d->id_bits = p[8];
		d->bytes_per_bit = 1u << p[9];
		scan_directory(d, le32(p + 16), "$", 0);
	}
	if (d->game)
		return 1;
fail:
	ldr_buf_free(&d->image);
	return 0;
}

/* Finds the game of path: an .adf file, or a folder with one. */
static int find_disk(const char *path, struct arc_disk *d)
{
	char *dir, **list = 0;
	size_t count, i;
	int is_dir, ok = 0;

	if (!(dir = ldr_folder_of(path, &is_dir)))
		return 0;
	if (!is_dir)
		ok = open_disk(path, d);
	else
	{
		count = ldr_list_files(dir, "adf", &list);
		for (i = 0; i < count && !ok; i++)
			ok = open_disk(list[i], d);
		ldr_free_list(list, count);
	}
	free(dir);
	return ok;
}

/* The story */

static int hex_digit(char c)
{
	return c <= '9' ? c - '0' : c - 'a' + 10;
}

/* Finds the one place where the code matches a pattern of hex digits,
   ?? for any byte. Returns its offset, or 0 if there is none or more
   than one. */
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

/* Appends a file of the game to the story, unpacking it if asked.
   Returns 0 if it can't be read. */
static int add_file(struct arc_disk *d, int number, int packed, struct ldr_buf *mag)
{
	struct ldr_buf raw = {0, 0, 0, 0};
	int ok;

	if (!d->files[number].length)
		return 0;
	ok = read_object(d, d->files[number].indicator, d->files[number].length, packed ? &raw : mag);
	if (ok && packed)
		ok = ldr_unpack(raw.p, raw.len, mag);
	ldr_buf_free(&raw);
	return ok && !mag->failed;
}

/* The .mag layout: header, code, string section 1, string section 2,
   dictionary. Strings past 64K of the first section count as part of
   the second. */
static int build_mag(struct arc_disk *d, struct ldr_buf *mag, char *err, size_t err_size)
{
	const struct arc_game *g = d->game;
	type32 code_size, string1_size, string2_size, dict_size = 0, start, found;
	int ok;

	ldr_buf_add_zeros(mag, 42);
	ok = add_file(d, FILE_CODE, 1, mag);
	code_size = mag->len - 42;
	ok = ok && code_size > g->undo_size && mag->p[42] == 0x49 && mag->p[43] == 0xFA;
	start = mag->len;
	ok = ok && add_file(d, FILE_STRING1, 0, mag);
	string1_size = mag->len - start;
	start = mag->len;
	ok = ok && add_file(d, FILE_STRING2, 1, mag);
	string2_size = mag->len - start;
	start = mag->len;
	if (ok && g->version)
		ok = add_file(d, FILE_DICT, 1, mag);
	dict_size = mag->len - start;
	if (!ok || mag->failed)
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
	put_be32(mag->p + 18, string1_size < 0x10000 ? string1_size : 0x10000);
	put_be32(mag->p + 22, string2_size + (string1_size < 0x10000 ? 0 : string1_size - 0x10000));
	put_be32(mag->p + 26, dict_size);
	put_be32(mag->p + 30, string1_size); /* start of the decoding table */
	put_be32(mag->p + 34, g->undo_size);
	if ((found = find_pattern(mag->p + 42, code_size, g->undo_pc)))
		put_be32(mag->p + 38, found + 42);
	if (g->protection && (found = find_pattern(mag->p + 42, code_size, g->protection)))
	{
		mag->p[42 + found + g->protection_at] = 0x4E; /* NOP */
		mag->p[42 + found + g->protection_at + 1] = 0x71;
	}
	return 1;
}

/* Pictures */

/* Whether a picture's Archimedes header begins at p: sixteen bytes that
   map its colours and sixteen colours, of which the first two are black
   and white; then the picture, which starts with its size. */
static int picture_at(const type8 *p, type32 left)
{
	if (left < PICTURE_HEADER + 0x44 || memcmp(p + 0x10, "\0\0\x07\x77", 4))
		return 0;
	p += PICTURE_HEADER;
	return be16(p + 4) > be16(p + 2) && be16(p + 4) - be16(p + 2) <= 640 &&
		be16(p + 6) && be16(p + 6) <= 400 && be16(p + 0x3C) < 0x100;
}

/* Builds the picture file: "MaPi", its size, the offsets of 32 pictures
   and the pictures, in the order of their slots as the length of one is
   taken from where the next begins. Returns 0 if there are none. */
static int build_gfx(struct arc_disk *d, struct ldr_buf *out)
{
	const struct arc_game *g = d->game;
	struct ldr_buf file = {0, 0, 0, 0};
	type32 starts[SLOTS + 1], i, k, slot, count = 0;
	int number;

	/* File 10, or 11 in Corruption: the one that starts with a picture. */
	for (number = FILE_PICTURES; number < FILE_NUMBERS; number++)
	{
		file.len = 0;
		if (d->files[number].length &&
			read_object(d, d->files[number].indicator, d->files[number].length, &file) &&
			picture_at(file.p, file.len))
			break;
	}
	if (number == FILE_NUMBERS)
	{
		ldr_buf_free(&file);
		return 0;
	}
	/* A picture ends where the next one's header begins. */
	for (i = 0; i < file.len && count < SLOTS; i++)
		if (picture_at(file.p + i, file.len - i))
		{
			starts[count++] = i;
			i += PICTURE_HEADER + 0x44 - 1;
		}
	starts[count] = file.len;
	ldr_buf_add(out, "MaPi", 4);
	ldr_buf_add_zeros(out, 4 + 4 * SLOTS);
	for (slot = 0; slot < SLOTS && !out->failed; slot++)
	{
		for (k = 0; k < count && (g->order[1] ? g->order[k] : k) != slot; k++)
			;
		put_be32(out->p + 8 + 4 * slot, out->len);
		if (k < count)
			ldr_buf_add(out, file.p + starts[k] + PICTURE_HEADER,
				starts[k + 1] - starts[k] - PICTURE_HEADER);
	}
	ldr_buf_free(&file);
	if (out->failed)
		return 0;
	put_be32(out->p + 4, out->len);
	return 1;
}

/* Entry points */

static int arc_name_matches(const char *path)
{
	return ldr_has_extension(path, "adf");
}

static int arc_load(const char *path, struct ms_loaded_game *game,
	char *err, size_t err_size)
{
	struct ldr_buf mag = {0, 0, 0, 0}, gfx = {0, 0, 0, 0};
	struct arc_disk d;
	int ok;

	if (!find_disk(path, &d))
		return -1;
	if ((ok = build_mag(&d, &mag, err, err_size)))
	{
		game->mag = mag.p;
		game->mag_size = mag.len;
		game->title = d.game->title;
		game->ifid = d.game->ifid;
		if (build_gfx(&d, &gfx))
		{
			game->gfx = gfx.p;
			game->gfx_size = gfx.len;
		}
		else
			ldr_buf_free(&gfx);
	}
	else
		ldr_buf_free(&mag);
	ldr_buf_free(&d.image);
	return ok;
}

static int arc_identify(const char *path, char *ifid, size_t ifid_size,
	char *game_path, size_t game_path_size, const char **title)
{
	struct arc_disk d;
	char *dir, **list = 0;
	size_t count, i;
	int is_dir, ok = 0;

	/* The image itself, or the first one of a folder that has a game. */
	if (!(dir = ldr_folder_of(path, &is_dir)))
		return -1;
	if (!is_dir)
	{
		if ((ok = open_disk(path, &d)))
			snprintf(game_path, game_path_size, "%s", path);
	}
	else
	{
		count = ldr_list_files(dir, "adf", &list);
		for (i = 0; i < count && !ok; i++)
			if ((ok = open_disk(list[i], &d)))
				snprintf(game_path, game_path_size, "%s", list[i]);
		ldr_free_list(list, count);
	}
	free(dir);
	if (!ok)
		return -1;
	snprintf(ifid, ifid_size, "%s", d.game->ifid);
	if (title)
		*title = d.game->title;
	ok = strlen(d.game->ifid) < ifid_size && strlen(game_path) < game_path_size;
	ldr_buf_free(&d.image);
	return ok;
}

const struct ms_loader ms_loader_archimedes = { arc_name_matches, arc_load, arc_identify };
