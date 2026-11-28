/*
 * loader_apple2.c -- the Apple II releases, from .woz and .nib disk images.
 *
 * The disks have no directory: the program knows where everything is,
 * and so does the table here. Which game and which side a disk is, is
 * told by the volume number in its sector headers, which only these two
 * kinds of image keep. The code is scrambled in blocks of 256 bytes the
 * way the Commodore 64 release's is.
 *
 * The Pawn and The Guild of Thieves are played from their first disk
 * side alone, without pictures. Jinxter and Corruption need two sides.
 * Corruption has pictures, some of them on a third side, and gets them
 * if that side is there too. Jinxter has none: its two sides hold
 * nothing but the program and the story.
 *
 * Where things are on the disks, how they are packed and the volume
 * numbers are from dMagnetic 0.36 (loader_appleii.c), Copyright 2023,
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

#define TRACKS 35
#define SECTORS 16
#define SECTOR 256
#define DISK_SIZE (TRACKS * SECTORS * SECTOR)
#define NIB_TRACK 6656
#define NIB_SIZE (TRACKS * NIB_TRACK)
#define MAX_IMAGE_SIZE 0x400000
#define MAX_DISKS 3

/* Games */

/* A run of sectors: where it starts, the length of what it holds, and
   whether it is scrambled and has its zeros packed. */
struct section
{
	int track, sector, disk;
	type32 length;
	type8 scrambled, packed;
};

struct apple_game
{
	const char *title, *ifid;
	type8 version;
	type8 volume; /* of the first side; the next has the next number */
	type8 disks;  /* sides needed */
	type8 extra;  /* further sides, which have only pictures */
	struct section code, code2;
	type32 code2_pivot;
	struct section string1, string2, dict;
	/* Where undo snapshots are taken and where the question about a word
	   of the documentation is asked, as patterns: see loader_cpc.c. */
	const char *undo_pc;
	const char *protection;
	type8 protection_at;
};

static const struct apple_game apple_games[] = {
	{ "The Pawn", "MAGNETIC-1", 0, 0x68, 1, 0,
	  { 0x04, 0x0, 0, 0x10000, 1, 0 }, { 0, 0, 0, 0, 0, 0 }, 0,
	  { 0x12, 0x0, 0, 0xC000, 0, 0 }, { 0x1E, 0x0, 0, 0xB00, 0, 0 }, { 0, 0, 0, 0, 0, 0 },
	  "ffb2397cffff", "0c40????6cf2a406aadf7fff", 6 },
	{ "The Guild of Thieves", "MAGNETIC-2", 1, 0x69, 1, 0,
	  { 0x03, 0x9, 0, 0x10000, 1, 1 }, { 0, 0, 0, 0, 0, 0 }, 0,
	  { 0x12, 0xB, 0, 0xF100, 0, 0 }, { 0x21, 0xC, 0, 0xE00, 0, 0 }, { 0, 0, 0, 0, 0, 0 },
	  "a4003e??f3??303c0003", "a8e7fffe41ec????a406aadf7fff", 8 },
	{ "Jinxter", "MAGNETIC-3", 2, 0x70, 2, 0,
	  { 0x08, 0x2, 0, 0x3300, 1, 1 }, { 0x00, 0x0, 1, 0xCD00, 1, 0 }, 7,
	  { 0x0C, 0xC, 1, 57344, 0, 0 }, { 0x1A, 0xC, 1, 24832, 0, 0 }, { 0x06, 0x0, 0, 8704, 1, 0 },
	  "2f??700010186710b06c", "a8e7fffe41ec????a406aadf7fff", 8 },
	{ "Corruption", "MAGNETIC-4", 3, 0x72, 2, 1,
	  { 0x04, 0x0, 0, 0x4200, 1, 0 }, { 0x00, 0x0, 1, 0xBE00, 1, 0 }, 2,
	  { 0x0B, 0xE, 1, 57344, 0, 0 }, { 0x19, 0xE, 1, 37120, 0, 0 }, { 0x08, 0x2, 0, 7680, 1, 0 },
	  "62400c4100146308", 0, 0 },
};
#define APPLE_GAME_COUNT (sizeof(apple_games) / sizeof(apple_games[0]))

/* The Pawn's code is one piece; this much of it is data that changes
   during play. */
#define PAWN_UNDO_SIZE 0x3C00

/* Disk images */

/* The 6 bit value of a disk byte from 0x96 on; 0xFF for one that never
   occurs. */
static const type8 six_bits[106] = {
	0x00, 0x01, 0xFF, 0xFF, 0x02, 0x03, 0xFF, 0x04, 0x05, 0x06, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
	0x07, 0x08, 0xFF, 0xFF, 0xFF, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0xFF, 0xFF, 0x0E, 0x0F, 0x10, 0x11,
	0x12, 0x13, 0xFF, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
	0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x1B, 0xFF, 0x1C, 0x1D, 0x1E, 0xFF, 0xFF, 0xFF, 0x1F, 0xFF, 0xFF,
	0x20, 0x21, 0xFF, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x29,
	0x2A, 0x2B, 0xFF, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0xFF, 0xFF, 0x33, 0x34, 0x35, 0x36,
	0x37, 0x38, 0xFF, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F,
};

/* Where the sector with each number in its header goes in the order the
   system counts them. */
static const type8 sector_order[SECTORS] = {
	0x0, 0x7, 0xE, 0x6, 0xD, 0x5, 0xC, 0x4, 0xB, 0x3, 0xA, 0x2, 0x9, 0x1, 0x8, 0xF
};

/* Decodes the sectors of a track from its disk bytes, which have the
   track's start repeated after its end so that no sector is cut in two.
   A sector is a header, D5 AA 96 and volume, track, sector and checksum
   in two bytes each, and its data, D5 AA AD and 342 bytes of six bits:
   the low two bits of every byte first, then the high six, each XORed
   with the one before, and a checksum. Returns a bit for each sector
   found. */
static unsigned decode_track(const type8 *nib, type32 len, type32 track, type8 *out, int *volume)
{
	unsigned found = 0;
	type32 i = 0, j;

	while (i + 3 + 8 <= len)
	{
		type8 header[4], low[86], value = 0, six, *sector;
		type32 d;

		if (nib[i] != 0xD5 || nib[i + 1] != 0xAA || nib[i + 2] != 0x96)
		{
			i++;
			continue;
		}
		i += 3;
		for (j = 0; j < 4; j++, i += 2)
			header[j] = (type8)((nib[i] << 1 | 1) & nib[i + 1]);
		if ((header[0] ^ header[1] ^ header[2] ^ header[3]) || header[1] != track ||
			header[2] >= SECTORS)
			continue;
		/* The data follows within a few bytes or not at all. */
		for (d = i; d < i + 32 && d + 3 + 343 <= len; d++)
			if (nib[d] == 0xD5 && nib[d + 1] == 0xAA && nib[d + 2] == 0xAD)
				break;
		if (d >= i + 32 || d + 3 + 343 > len)
			continue;
		d += 3;
		sector = out + SECTOR * sector_order[header[2]];
		for (j = 0; j < 86 + SECTOR + 1; j++)
		{
			if (nib[d + j] < 0x96 || (six = six_bits[nib[d + j] - 0x96]) == 0xFF)
				break;
			value ^= six;
			if (j < 86)
				low[j] = value;
			else if (j < 86 + SECTOR)
			{
				type32 n = j - 86;
				type8 bits = low[n % 86];

				sector[n] = (type8)(value << 2 | (bits & 1) << 1 | (bits >> 1 & 1));
				low[n % 86] >>= 2;
			}
		}
		if (j == 86 + SECTOR + 1 && value == 0)
		{
			found |= 1u << sector_order[header[2]];
			*volume = header[0];
			i = d + j;
		}
	}
	return found;
}

/* Turns the bits of a track, as they pass the drive's head, into disk
   bytes: a byte is complete when its top bit is set. Goes twice around.
   Returns the number of bytes. */
static type32 bits_to_bytes(const type8 *bits, type32 bit_count, type8 *out, type32 out_size)
{
	type32 i, n = 0;
	type8 byte = 0;

	for (i = 0; i < 2 * bit_count && n < out_size; i++)
	{
		type32 at = i % bit_count;

		byte = (type8)(byte << 1 | (bits[at / 8] >> (7 - at % 8) & 1));
		if (byte & 0x80)
		{
			out[n++] = byte;
			byte = 0;
		}
	}
	return n;
}

/* Reads a disk image into the 143360 bytes of its sectors. Returns them
   and the volume number, or 0 if this isn't an image of a disk of 16
   sector tracks or if sectors of its first tracks can't be read. */
static type8 *read_image(const char *path, int *volume)
{
	struct ldr_buf b = {0, 0, 0, 0};
	type8 *disk = 0, *nib = 0;
	const type8 *tmap = 0, *trks = 0;
	type32 track, pos, trks_size = 0, tmap_size = 0;
	int woz = 0, ok = 1;
	FILE *f;
	long size;

	*volume = -1;
	if (!(ldr_has_extension(path, "woz") || ldr_has_extension(path, "nib")) ||
		!(f = fopen(path, "rb")))
		return 0;
	fseek(f, 0, SEEK_END);
	size = ftell(f);
	fclose(f);
	if (size < 0x200 || size > MAX_IMAGE_SIZE || !ldr_append_file(&b, path) || b.len < 0x200)
		goto fail;
	if (!memcmp(b.p, "WOZ1\xFF\n\r\n", 8) || !memcmp(b.p, "WOZ2\xFF\n\r\n", 8))
	{
		/* Chunks: a name, a length, the data. TMAP has, for every
		   quarter track, the number of its entry in TRKS. */
		woz = b.p[3] - '0';
		for (pos = 12; pos + 8 <= b.len;)
		{
			type32 length = le32(b.p + pos + 4);

			if (length > b.len - pos - 8)
				break;
			if (!memcmp(b.p + pos, "TMAP", 4))
			{
				tmap = b.p + pos + 8;
				tmap_size = length;
			}
			else if (!memcmp(b.p + pos, "TRKS", 4))
			{
				trks = b.p + pos + 8;
				trks_size = length;
			}
			pos += 8 + length;
		}
		if (!tmap || !trks || tmap_size < 4 * TRACKS)
			goto fail;
	}
	else if (b.len != NIB_SIZE)
		goto fail;
	if (!(disk = calloc(1, DISK_SIZE)) || !(nib = malloc(2 * NIB_TRACK + 0x400)))
		goto fail;
	for (track = 0; track < TRACKS && ok; track++)
	{
		type32 len = 0;
		unsigned found;

		if (!woz)
		{
			memcpy(nib, b.p + track * NIB_TRACK, NIB_TRACK);
			memcpy(nib + NIB_TRACK, nib, 0x400);
			len = NIB_TRACK + 0x400;
		}
		else if (tmap[4 * track] != 0xFF)
		{
			type32 entry = tmap[4 * track], bit_count, start;

			if (woz == 1)
			{
				/* 6646 bytes of bits, then the number used. */
				start = (type32)(trks - b.p) + entry * 6656;
				ok = (entry + 1) * 6656 <= trks_size;
				bit_count = ok ? le16(b.p + start + 6648) : 0;
				ok = ok && bit_count <= 6646 * 8;
			}
			else
			{
				/* Entries of a first block of 512 bytes, a number
				   of blocks and a number of bits. */
				ok = entry < 160 && trks_size >= 160 * 8;
				start = ok ? 512u * le16(trks + 8 * entry) : 0;
				bit_count = ok ? le32(trks + 8 * entry + 4) : 0;
				ok = ok && start < b.len && bit_count <= (b.len - start) * 8;
			}
			if (ok && bit_count)
				len = bits_to_bytes(b.p + start, bit_count, nib, 2 * NIB_TRACK + 0x400);
		}
		found = decode_track(nib, len, track, disk + track * SECTORS * SECTOR, volume);
		/* The games use whole tracks; a disk that hasn't got its
		   first ones isn't one of them. */
		if (track < 3 && found != 0xFFFF)
			ok = 0;
	}
	free(nib);
	ldr_buf_free(&b);
	if (ok && *volume >= 0)
		return disk;
	free(disk);
	return 0;
fail:
	free(disk);
	ldr_buf_free(&b);
	return 0;
}

struct apple_set
{
	const struct apple_game *game;
	type8 *disk[MAX_DISKS];
	char *path[MAX_DISKS];
	const char *first_path; /* of the disk whose name comes first */
};

static void free_set(struct apple_set *s)
{
	int i;

	for (i = 0; i < MAX_DISKS; i++)
	{
		free(s->disk[i]);
		free(s->path[i]);
	}
	memset(s, 0, sizeof(*s));
}

/* Tells which game a disk with a volume number belongs to and which of
   its sides it is, from 0. Returns 0 if it is none, or a side that
   nothing is read from. */
static const struct apple_game *game_of_volume(int volume, int *side)
{
	size_t g;

	for (g = 0; g < APPLE_GAME_COUNT; g++)
		if (volume >= apple_games[g].volume && volume < apple_games[g].volume + apple_games[g].disks + apple_games[g].extra)
		{
			*side = volume - apple_games[g].volume;
			return &apple_games[g];
		}
	return 0;
}

/* Reads a disk into the set if it is a side of a game, the set's if it
   has one already, that the set hasn't got yet. */
static int add_disk(struct apple_set *s, const char *path)
{
	const struct apple_game *g;
	int volume, side = 0;
	type8 *disk = read_image(path, &volume);

	if (!disk || !(g = game_of_volume(volume, &side)) || (s->game && g != s->game) ||
		s->disk[side] || !(s->path[side] = strdup(path)))
	{
		free(disk);
		return 0;
	}
	s->game = g;
	s->disk[side] = disk;
	return 1;
}

/* Finds the disks of the game path belongs to: path is a .woz or .nib
   file or a folder with one. The other side is looked for in the same
   folder, among images with a name like the first one's before the
   rest. Returns 0 if there is no game. */
static int find_disks(const char *path, struct apple_set *s)
{
	static const char *const extensions[2] = { "woz", "nib" };
	char *dir, **list[2] = { 0, 0 };
	size_t count[2], i;
	int is_dir, fit, e, have = 0, side;

	memset(s, 0, sizeof(*s));
	if (!(dir = ldr_folder_of(path, &is_dir)))
		return 0;
	for (e = 0; e < 2; e++)
		count[e] = ldr_list_files(dir, extensions[e], &list[e]);
	free(dir);
	if (is_dir)
	{
		for (e = 0; e < 2; e++)
			for (i = 0; i < count[e] && !have; i++)
				have = add_disk(s, list[e][i]);
	}
	else
		have = add_disk(s, path);
	for (side = 0; have && side < MAX_DISKS; side++)
		if (s->path[side])
			s->first_path = s->path[side];
	for (fit = 2; fit >= 1 && have && have < s->game->disks + s->game->extra; fit--)
		for (e = 0; e < 2; e++)
			for (i = 0; i < count[e] && have < s->game->disks + s->game->extra; i++)
			{
				const char *name = ldr_base_name(s->first_path);
				const char *other = ldr_base_name(list[e][i]);

				if (strcmp(name, other) && ldr_name_fit(name, other) == fit)
					have += add_disk(s, list[e][i]);
			}
	for (e = 0; e < 2; e++)
		ldr_free_list(list[e], count[e]);
	for (side = 0; have && side < MAX_DISKS; side++)
		if (s->path[side] &&
			strcasecmp(ldr_base_name(s->path[side]), ldr_base_name(s->first_path)) < 0)
			s->first_path = s->path[side];
	return have > 0;
}

/* The story */

/* Undoes the scrambling of a block, which depends on the block's number:
   the bytes are in reverse order, those before the pivot are XORed with
   it and those after it with the plain byte pivot + 1 places before
   them. */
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

/* Appends a section. A packed one starts with the number of bytes that
   are packed, in which a zero is followed by a count of the zeros it
   stands for; the sector in which they end has four bytes too many, and
   what follows is plain. If packed_size isn't 0, it gets the length of
   what was packed. Returns 0 if the section isn't on the disks. */
static int add_section(const struct apple_set *s, const struct section *sec, type32 pivot,
	struct ldr_buf *out, type32 *packed_size)
{
	type32 start = out->len, at = ((type32)sec->track * SECTORS + (type32)sec->sector) * SECTOR;
	type32 packed_left = 0, i;
	const type8 *disk = s->disk[sec->disk];
	type8 block[SECTOR], last = 0xFF;
	int packed = sec->packed, first = 1;

	if (!sec->length)
		return 1;
	if (!disk)
		return 0;
	while (out->len - start < sec->length && !out->failed)
	{
		int ended = 0;

		if (at + SECTOR > DISK_SIZE)
			return 0;
		if (sec->scrambled)
			descramble(disk + at, block, pivot++);
		else
			memcpy(block, disk + at, SECTOR);
		at += SECTOR;
		i = 0;
		if (first && packed)
		{
			packed_left = be16(block);
			i = 2;
		}
		first = 0;
		for (; i < SECTOR; i++)
		{
			if (packed && last == 0)
			{
				if (block[i] > 1)
					ldr_buf_add_zeros(out, block[i] - 1u);
			}
			else
				ldr_buf_add(out, block + i, 1);
			last = block[i];
			if (packed && --packed_left == 0)
			{
				packed = 0;
				ended = 1;
			}
		}
		if (ended)
		{
			out->len -= out->len - start < 4 ? out->len - start : 4;
			if (packed_size)
				*packed_size = out->len - start;
		}
	}
	if (out->len - start > sec->length)
		out->len = start + sec->length;
	return !out->failed;
}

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

/* The .mag layout: header, code, string section 1, string section 2,
   dictionary. The string sections are one run on the disk; the first
   part of the story's strings ends where the decoding table begins or,
   if that is in the second section, where the first section ends. */
static int build_mag(const struct apple_set *s, struct ldr_buf *mag, char *err, size_t err_size)
{
	const struct apple_game *g = s->game;
	type32 code_size, undo_size = 0, strings, strings_size, decode_at = 0, dict_size, i, found;
	type32 split;
	int ok, side;

	for (side = 0; side < g->disks; side++)
		if (!s->disk[side])
		{
			ldr_set_error(err, err_size, "Can't find the other disk of %s. Both disk "
				"images must be in the same folder", g->title);
			return 0;
		}
	ldr_buf_add_zeros(mag, 42);
	ok = add_section(s, &g->code, 0, mag, &undo_size);
	if (g->version == 0)
		undo_size = PAWN_UNDO_SIZE;
	else if (g->code2.length)
		undo_size = mag->len - 42;
	ok = ok && add_section(s, &g->code2, g->code2_pivot, mag, 0);
	code_size = mag->len - 42;
	ok = ok && code_size > undo_size && undo_size &&
		mag->p[42] == 0x49 && mag->p[43] == 0xFA;

	strings = mag->len;
	ok = ok && add_section(s, &g->string1, 0, mag, 0) && add_section(s, &g->string2, 0, mag, 0);
	strings_size = mag->len - strings;
	/* The table starts 01 02 03 04 05 06, give or take two of them. */
	for (i = 0; ok && i + 6 <= strings_size && !decode_at; i++)
	{
		const type8 *t = mag->p + strings + i;

		if ((t[0] == 1) + (t[1] == 2) + (t[2] == 3) + (t[3] == 4) + (t[4] == 5) + (t[5] == 6) >= 4)
			decode_at = i;
	}
	dict_size = mag->len;
	ok = ok && decode_at && add_section(s, &g->dict, 0, mag, 0);
	dict_size = mag->len - dict_size;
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
	/* The table gives the places of the later strings from the end of
	   the first section: that is where the emulator must have the second
	   part begin. */
	split = decode_at < g->string1.length ? decode_at : g->string1.length;
	put_be32(mag->p + 18, split);
	put_be32(mag->p + 22, strings_size - split);
	put_be32(mag->p + 26, dict_size);
	put_be32(mag->p + 30, decode_at);
	put_be32(mag->p + 34, undo_size);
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

/* Only Corruption has them, in double high resolution: 140 by 160 pixels
   of the Apple's sixteen colours, shown twice as wide. Some are on the
   third disk side. */

#define PIC_COUNT 26
#define PIC_SLOTS 32
#define PIC_WIDTH 140
#define PIC_HEIGHT 160
#define SCREEN_SIZE 0x2000  /* of each half of the picture's memory */
#define PROGRAM_AT 0xA00    /* on the first side: the packed program */
#define DIRECTORY_AT 0x997  /* in the program: tracks, then sectors */
#define DIRECTORY_ENTRIES 31
#define DIRECTORY_FIRST 5   /* entries before the first picture's */

/* The colours of double high resolution, as 0x0RGB with three bits
   each. */
static const type16 apple_palette[16] = {
	0x000, 0x325, 0x043, 0x167, 0x330, 0x444, 0x172, 0x376,
	0x613, 0x727, 0x444, 0x657, 0x732, 0x746, 0x664, 0x777
};

/* Reads the list of where things are on the disks from the program on
   the first side. The program is packed four bits at a time: its length,
   a tree of 16 nodes, as the bytes to go to for a 1 bit and then those
   for a 0, and the bits. A node below 0x80 is four bits of the program.
   Returns 0 if it can't be read. */
static int read_directory(const struct apple_set *s, type8 *tracks, type8 *sectors)
{
	const type8 *disk = s->disk[0], *tree;
	type32 at = PROGRAM_AT + 2 + 32, out = 0, node = 0;
	const type32 end = (DIRECTORY_AT + 2 * DIRECTORY_ENTRIES) * 2;
	type8 mask = 0, byte = 0, value = 0;

	if (!disk)
		return 0;
	tree = disk + PROGRAM_AT + 2;
	while (out < end)
	{
		type8 branch;

		if (!mask)
		{
			if (at >= DISK_SIZE)
				return 0;
			mask = 0x80;
			byte = disk[at++];
		}
		branch = byte & mask ? tree[node] : tree[16 + node];
		mask >>= 1;
		if (branch & 0x80)
		{
			node = branch & 0xF;
			continue;
		}
		node = 0;
		value = (type8)(value << 4 | (branch & 0xF));
		if ((out & 1) && out / 2 >= DIRECTORY_AT)
		{
			type32 entry = out / 2 - DIRECTORY_AT;

			if (entry < DIRECTORY_ENTRIES)
				tracks[entry] = value;
			else
				sectors[entry - DIRECTORY_ENTRIES] = value;
		}
		out++;
	}
	return 1;
}

/* Decodes the picture that starts at a track and sector; the top two
   bits of the track tell the disk side. It is what goes into the screen
   memory, the auxiliary half and then the main one, packed: the size of
   a tree less two, the tree as pairs of nodes for a 1 bit and a 0 bit,
   and the bits, which fill both halves exactly. A node with its top bit set is a byte of seven bits;
   after a byte of 0 comes the number of zeros there are. Returns 0 if
   there is no picture. */
static int decode_picture(const struct apple_set *s, type8 track, type8 sector, struct ldr_picture *pic)
{
	const type8 *disk = s->disk[track & 0x80 ? 2 : track & 0x40 ? 1 : 0], *tree;
	type32 at = ((type32)(track & 0x1F) * SECTORS + sector) * SECTOR, out = 0, node = 0, nodes;
	type32 row, x, k;
	type8 *screen, mask = 0, byte = 0;
	int zero = 0;

	if (!disk || at + 3 >= DISK_SIZE)
		return 0;
	tree = disk + at + 1;
	nodes = disk[at] / 2u + 1;
	at += 1 + 2 * nodes;
	if (at >= DISK_SIZE)
		return 0;
	if (!(screen = calloc(2, SCREEN_SIZE)))
		return 0;
	while (out < 2 * SCREEN_SIZE)
	{
		type8 branch;

		if (!mask)
		{
			if (at >= DISK_SIZE)
				break;
			mask = 0x80;
			byte = disk[at++];
		}
		branch = tree[2 * node + (byte & mask ? 0 : 1)];
		mask >>= 1;
		if (!(branch & 0x80))
		{
			if (branch >= nodes)
				break;
			node = branch;
			continue;
		}
		node = 0;
		branch &= 0x7F;
		if (zero)
		{
			if (branch)
				out += branch - 1u; /* the first one is there already */
			zero = 0;
		}
		else
		{
			screen[out++] = branch;
			zero = !branch;
		}
	}
	pic->width = 2 * PIC_WIDTH;
	pic->height = PIC_HEIGHT;
	memcpy(pic->palette, apple_palette, sizeof(apple_palette));
	if (!(pic->pixels = malloc(2 * PIC_WIDTH * PIC_HEIGHT)))
	{
		free(screen);
		return 0;
	}
	/* Seven pixels are in four bytes of seven bits, the lowest bit first:
	   auxiliary, main, auxiliary and main. */
	for (row = 0; row < PIC_HEIGHT; row++)
	{
		const type8 *line = screen + (row & 7) * 0x400 + (row >> 3 & 7) * 0x80 + (row >> 6) * 40;
		type8 *pixels = pic->pixels + row * 2 * PIC_WIDTH;

		for (x = 0; x < 40; x += 2)
		{
			type32 bits = (type32)line[x] | (type32)line[SCREEN_SIZE + x] << 7 |
				(type32)line[x + 1] << 14 | (type32)line[SCREEN_SIZE + x + 1] << 21;

			for (k = 0; k < 7; k++, bits >>= 4)
			{
				*pixels++ = bits & 0xF;
				*pixels++ = bits & 0xF;
			}
		}
	}
	free(screen);
	return 1;
}

/* Builds the picture file: "MaPi", its size, the offsets of 32 pictures
   and the pictures. Returns 0 if there are none. */
static int build_gfx(const struct apple_set *s, struct ldr_buf *out)
{
	type8 tracks[DIRECTORY_ENTRIES], sectors[DIRECTORY_ENTRIES];
	type32 slot, pictures = 0;

	if (s->game->version != 3 || !read_directory(s, tracks, sectors))
		return 0;
	ldr_buf_add(out, "MaPi", 4);
	ldr_buf_add_zeros(out, 4 + 4 * (PIC_SLOTS + 1));
	for (slot = 0; slot < PIC_SLOTS && !out->failed; slot++)
	{
		struct ldr_picture pic;

		put_be32(out->p + 8 + 4 * slot, out->len);
		if (slot < PIC_COUNT && decode_picture(s, tracks[DIRECTORY_FIRST + slot],
			sectors[DIRECTORY_FIRST + slot], &pic))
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

static int apple_name_matches(const char *path)
{
	return ldr_has_extension(path, "woz") || ldr_has_extension(path, "nib");
}

static int apple_load(const char *path, struct ms_loaded_game *game,
	char *err, size_t err_size)
{
	struct ldr_buf mag = {0, 0, 0, 0}, gfx = {0, 0, 0, 0};
	struct apple_set s;
	int ok;

	if (!find_disks(path, &s))
		return -1;
	if ((ok = build_mag(&s, &mag, err, err_size)))
	{
		if (build_gfx(&s, &gfx))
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
static int apple_identify(const char *path, char *ifid, size_t ifid_size,
	char *game_path, size_t game_path_size, const char **title)
{
	struct apple_set s;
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

const struct ms_loader ms_loader_apple2 = { apple_name_matches, apple_load, apple_identify };
