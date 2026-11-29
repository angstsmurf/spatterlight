/*
 * loader_atari8.c -- the Atari 8-bit releases, from .atr disk images.
 *
 * The Pawn, The Guild of Thieves and Jinxter came out for the Atari XL
 * and XE on two disk sides of 1040 sectors each. The disks have no
 * directory to speak of: the program knows where everything is, and so
 * does the table here. The code is scrambled in blocks of 256 bytes the
 * way the Commodore 64 release's is.
 *
 * All three have been tried.
 *
 * Where things are on the disks, the scrambling and the picture format
 * are from dMagnetic 0.36 (loader_atarixl.c, loader_common.c,
 * gfx1loader.c), Copyright 2023, dettus@dettus.net, under this licence:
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

#define ATR_SIZE 133136
#define BLOCK 256
#define PIC_SLOTS 32
#define TABLE_PICTURES 30
#define DICT_SIZE 8704

/* Offsets into the disk images, with one of these to say which disk. */
#define D1 0x40000u
#define D2 0x80000u
#define OFFSET_MASK 0x3FFFFu

struct atari_game
{
	const char *title, *ifid;
	type8 version;
	type32 code1, code2, string1, string2, dict;
	type32 string2_size; /* if known; else it runs to the end of the disk */
	/* Where undo snapshots are taken and where the question about a word
	   of the documentation is asked, as patterns: see loader_cpc.c. Those
	   of The Guild of Thieves and Jinxter are guesses. */
	const char *undo_pc;
	const char *protection;
	type8 protection_at;
	type32 pictures[TABLE_PICTURES];
};

static const struct atari_game atari_games[] = {
	{ "The Pawn", "MAGNETIC-1", 0,
	  D1 | 0x3990, 0, D1 | 0x11310, D1 | 0x1C710, 0, 0xA83,
	  "ffb2397cffff", "0c40????6cf2a406aadf7fff", 6,
	  { D2 | 0x00010, D2 | 0x00A90, D2 | 0x01A10, D2 | 0x02410,
	    D2 | 0x1D190, D2 | 0x03310, D2 | 0x04110, D2 | 0x04A10,
	    D2 | 0x05210, D2 | 0x05890, D2 | 0x1F910, D2 | 0x06390,
	    D2 | 0x11310, D2 | 0x11F10, D2 | 0x12E90, D2 | 0x13990,
	    D2 | 0x14190, D2 | 0x14F90, D2 | 0x15790, D2 | 0x1EF10,
	    D2 | 0x06F90, D2 | 0x16510, D2 | 0x17010, D2 | 0x1DD90,
	    D2 | 0x1E510, D2 | 0x18010, D2 | 0x18690, D2 | 0x18F90,
	    D2 | 0x19E10, D2 | 0x1A610 } },
	{ "The Guild of Thieves", "MAGNETIC-2", 1,
	  D1 | 0x3890, D2 | 0x10, D2 | 0xC010, D2 | 0x1B110, 0, 0,
	  "a4003e??f3??303c0003", "a8e7fffe41ec????a406aadf7fff", 8,
	  { D1 | 0x1B310, D1 | 0x09690, D1 | 0x14210, D2 | 0x1BE90,
	    D1 | 0x11D90, D1 | 0x08990, D1 | 0x10090, D1 | 0x17490,
	    D1 | 0x11110, D1 | 0x08190, D2 | 0x1E010, D1 | 0x0D610,
	    D1 | 0x0ED10, D1 | 0x18490, D1 | 0x1F710, D2 | 0x1D190,
	    D1 | 0x0C690, D1 | 0x0E010, D1 | 0x1EA10, D1 | 0x16C90,
	    D1 | 0x0AA10, D1 | 0x15910, D1 | 0x0CC10, D1 | 0x09F90,
	    D1 | 0x0BA10, D1 | 0x19210, D1 | 0x1A810, D1 | 0x12B90,
	    D1 | 0x14D90, 0 } },
	{ "Jinxter", "MAGNETIC-3", 2,
	  D1 | 0x3790, D2 | 0x10, D2 | 0xC710, D2 | 0x1A710, D1 | 0x6490, 0,
	  "2f??700010186710b06c", "a8e7fffe41ec????a406aadf7fff", 8,
	  { D1 | 0x08690, D1 | 0x09990, D1 | 0x0A690, D1 | 0x0B390,
	    D1 | 0x0C490, 0, 0, D1 | 0x0D890,
	    D1 | 0x0E690, 0, D1 | 0x0F210, D1 | 0x10090,
	    D1 | 0x10F10, D1 | 0x11D10, D1 | 0x12C10, D1 | 0x13910,
	    D1 | 0x14590, D1 | 0x15290, D1 | 0x15D10, 0,
	    D1 | 0x16D90, D1 | 0x17F90, D1 | 0x18810, D1 | 0x19590,
	    D1 | 0x1A410, D1 | 0x1B190, D1 | 0x1C510, 0,
	    D1 | 0x1CE90, 0 } },
};
#define ATARI_GAME_COUNT (sizeof(atari_games) / sizeof(atari_games[0]))

/* The Pawn's code is one piece; this much of it is data that changes
   during play. */
#define PAWN_UNDO_SIZE 0x3C00

/* Undoes the scrambling of a block, which depends on the block's number:
   the bytes are in reverse order, those before the pivot are XORed with
   it and those after it with the plain byte pivot + 1 places before
   them. */
static void descramble(const type8 *in, type8 *out, type32 number)
{
	type32 pivot = number % 8, i;

	for (i = 0; i < BLOCK; i++)
		out[i] = in[BLOCK - 1 - i];
	for (i = 0; i < pivot; i++)
		out[i] ^= out[pivot];
	for (i = pivot + 1; i < BLOCK; i++)
		out[i] ^= out[i - (1 + pivot)];
}

/* Pictures */

#define ATARI_WIDTH 160
#define ATARI_HEIGHT 152
#define ATARI_BYTES (ATARI_WIDTH / 4 * ATARI_HEIGHT)

/* The darkest and brightest shade of each of the Atari's 16 hues, 10
   bits each of red, green and blue. */
static const type32 atari_hues[16][2] = {
	{ 0x00000000, 0x3E6F9BE6 }, { 0x10420000, 0x3FFFFEAA },
	{ 0x11419010, 0x3FFE6AAE }, { 0x1751F030, 0x3FFDAB42 },
	{ 0x12817000, 0x3FFCAB7A }, { 0x124000D8, 0x3FFCAB7A },
	{ 0x120031B1, 0x39AB6BFF }, { 0x0141E205, 0x336D3BFF },
	{ 0x02C071E5, 0x34ED1BFF }, { 0x07429169, 0x302EBBFF },
	{ 0x0004B165, 0x31EF6BFF }, { 0x00048000, 0x336FFF36 },
	{ 0x05840000, 0x2F2FFE69 }, { 0x0B035000, 0x3CAFFEAE },
	{ 0x1183A024, 0x3F6F3AFA }, { 0x1001A008, 0x3FFDAA59 },
};

/* An Atari colour, hue in the high and brightness in the low four bits,
   as 0x0RGB of 3 bits each. */
static type16 atari_colour(type8 c)
{
	type16 rgb = 0;
	int shift;

	for (shift = 20; shift >= 0; shift -= 10)
	{
		type32 dark = atari_hues[c >> 4][0] >> shift & 0x3FF;
		type32 bright = atari_hues[c >> 4][1] >> shift & 0x3FF;

		rgb = (type16)(rgb << 4 | (dark + (bright - dark) * (c & 15) / 16) >> 7);
	}
	return rgb;
}

/* Decodes a picture of 160 x 152 pixels in four colours, drawn twice as
   wide.

   It is a bit stream read through a tree: a size byte, then pairs of
   branches (taken on 1 and on 0), one more than the size says; a branch
   with bit 7 set leads to another pair, any other is six bits of data.
   Four of those make three bytes, the fourth having the top two bits of
   the others. The bytes are 16 colours, of which the first four are
   used and at least 12 are black; then, if the tree's size is 0x3E, a
   count and that many codes, where code n repeats the last byte n times;
   then the pixels, four to a byte. With such codes every pixel is also
   XORed with the one two rows above it. */
static int decode_picture(const type8 *data, type32 len, struct ldr_picture *pic)
{
	struct ldr_bit_reader r;
	type8 three[3], codes[256], *bytes, last = 0;
	type32 tree_size, node = 0, have = 0, colours = 0, black = 0, done = 0, i;
	type32 code_count = 0, codes_read = 0;
	int bit, state = 0, with_codes = 0;

	memset(pic, 0, sizeof(*pic));
	if (len < 4 || (tree_size = 2 * (data[0] + 1u)) + 1 > len || !(bytes = malloc(ATARI_BYTES)))
		return 0;
	r.p = data + 1 + tree_size;
	r.end = data + len;
	r.mask = 0;
	r.byte = 0;
	while (done < ATARI_BYTES && (bit = ldr_next_bit(&r)) >= 0)
	{
		type32 branch = data[1 + 2 * node + (bit == 0)];

		if (branch & 0x80)
		{
			node = branch & 0x7F;
			if (2 * node + 1 >= tree_size)
				break;
			continue;
		}
		node = 0;
		if (have < 3)
		{
			three[have++] = (type8)branch;
			continue;
		}
		have = 0;
		for (i = 0; i < 3 && done < ATARI_BYTES; i++)
		{
			type8 c = (type8)(three[i] | (branch << 2 & 0xC0));
			type32 repeat = 0, j;

			branch <<= 2;
			if (state == 0)
			{
				black += c == 0;
				pic->palette[colours++] = atari_colour(c);
				if (colours == 16)
					state = data[0] == 0x3E ? 1 : 2;
			}
			else if (state == 1 && !code_count)
			{
				if (c == 128 || c == 1)
					state = 2;
				else if (!(code_count = c))
					state = 2;
				with_codes = code_count != 0;
			}
			else if (state == 1)
			{
				codes[codes_read++] = c;
				if (codes_read == code_count)
					state = 2;
			}
			else
			{
				for (j = 0; j < codes_read; j++)
					if (c == codes[j])
						repeat = j + 1;
				if (!repeat)
				{
					last = c;
					repeat = 1;
				}
				while (repeat-- && done < ATARI_BYTES)
					bytes[done++] = last;
			}
		}
		if (colours == 16 && black < 12)
			break;
	}
	if (done < ATARI_BYTES || !(pic->pixels = malloc(8 * ATARI_BYTES)))
	{
		free(bytes);
		return 0;
	}
	for (i = 0; i < ATARI_BYTES; i++)
	{
		int shift;

		for (shift = 6; shift >= 0; shift -= 2)
		{
			type8 pixel = bytes[i] >> shift & 3;
			type32 at = 8 * i + (type32)(6 - shift);

			if (with_codes && i >= ATARI_WIDTH / 2)
				pixel ^= pic->pixels[at - 4 * ATARI_WIDTH];
			pic->pixels[at] = pic->pixels[at + 1] = pixel;
		}
	}
	free(bytes);
	pic->width = 2 * ATARI_WIDTH;
	pic->height = ATARI_HEIGHT;
	return 1;
}

/* Disk images */

struct atari_set
{
	const struct atari_game *game;
	type8 *disk[2];
	char *path[2];
	const char *first_path; /* of the disk whose name comes first */
};

static void free_set(struct atari_set *s)
{
	free(s->disk[0]);
	free(s->disk[1]);
	free(s->path[0]);
	free(s->path[1]);
	memset(s, 0, sizeof(*s));
}

static type8 *read_image(const char *path)
{
	struct ldr_buf b = {0, 0, 0, 0};
	FILE *f;
	long size;

	if (!ldr_has_extension(path, "atr") || !(f = fopen(path, "rb")))
		return 0;
	fseek(f, 0, SEEK_END);
	size = ftell(f);
	fclose(f);
	if (size != ATR_SIZE || !ldr_append_file(&b, path) || b.len != ATR_SIZE ||
		b.p[0] != 0x96 || b.p[1] != 0x02)
	{
		ldr_buf_free(&b);
		return 0;
	}
	return b.p;
}

/* The first disk of a game is known by its code, which begins with the
   same instruction in every game, after a length in the later ones. */
static const struct atari_game *game_of_first_disk(const type8 *image)
{
	type8 block[BLOCK];
	size_t g;

	for (g = 0; g < ATARI_GAME_COUNT; g++)
	{
		descramble(image + (atari_games[g].code1 & OFFSET_MASK), block, 0);
		if (!memcmp(block, "\x49\xFA\xFF\xFE", 4) || !memcmp(block + 2, "\x49\xFA\xFF\xFE", 4))
			return &atari_games[g];
	}
	return 0;
}

/* The second disk can only be told by its pictures, if it has any. */
static int is_second_disk(const type8 *image, const struct atari_game *g)
{
	struct ldr_picture pic;
	int i, ok;

	if (game_of_first_disk(image))
		return 0;
	for (i = 0; i < TABLE_PICTURES; i++)
		if (g->pictures[i] & D2)
		{
			type32 offset = g->pictures[i] & OFFSET_MASK;

			ok = decode_picture(image + offset, ATR_SIZE - offset, &pic);
			free(pic.pixels);
			return ok;
		}
	return 1;
}

/* Finds the two disks of the game path belongs to: path is an .atr file
   or a folder with one. The other disk is an image in the same folder,
   one with a name like the first one's if there is a choice. Returns 0
   if there is no game; if only one disk was found, the other is 0. */
static int find_disks(const char *path, struct atari_set *s)
{
	char *dir, **list = 0;
	size_t count, i;
	int is_dir, fit, have = -1, want;

	memset(s, 0, sizeof(*s));
	if (!(dir = ldr_folder_of(path, &is_dir)))
		return 0;
	count = ldr_list_files(dir, "atr", &list);
	free(dir);
	if (is_dir)
	{
		for (i = 0; i < count && !s->game; i++)
			if ((s->disk[0] = read_image(list[i])))
			{
				if ((s->game = game_of_first_disk(s->disk[0])))
					s->path[0] = strdup(list[i]);
				else
				{
					free(s->disk[0]);
					s->disk[0] = 0;
				}
			}
		have = s->game ? 0 : -1;
	}
	else
	{
		type8 *image = read_image(path);

		if (image && (s->game = game_of_first_disk(image)))
			have = 0;
		else if (image)
			have = 1;
		if (have >= 0)
		{
			s->disk[have] = image;
			s->path[have] = strdup(path);
		}
	}
	want = 1 - have;
	for (fit = 2; fit >= 1 && have >= 0 && !s->disk[want]; fit--)
		for (i = 0; i < count && !s->disk[want]; i++)
		{
			const struct atari_game *g;
			type8 *image;

			if (!s->path[have] ||
				!strcmp(ldr_base_name(s->path[have]), ldr_base_name(list[i])) ||
				ldr_name_fit(ldr_base_name(s->path[have]), ldr_base_name(list[i])) != fit ||
				!(image = read_image(list[i])))
				continue;
			g = game_of_first_disk(image);
			if (want == 0 ? g && is_second_disk(s->disk[1], g) : is_second_disk(image, s->game))
			{
				s->disk[want] = image;
				s->path[want] = strdup(list[i]);
				if (want == 0)
					s->game = g;
			}
			else
				free(image);
		}
	ldr_free_list(list, count);
	if (!s->game || !s->path[have] || (s->disk[want] && !s->path[want]))
	{
		free_set(s);
		return 0;
	}
	s->first_path = s->path[have];
	if (s->path[want] &&
		strcasecmp(ldr_base_name(s->path[want]), ldr_base_name(s->first_path)) < 0)
		s->first_path = s->path[want];
	return 1;
}

/* Returns the place a table entry names, or 0. */
static const type8 *at(const struct atari_set *s, type32 where, type32 *left)
{
	const type8 *disk = where & D1 ? s->disk[0] : where & D2 ? s->disk[1] : 0;

	where &= OFFSET_MASK;
	if (!disk || where >= ATR_SIZE)
		return 0;
	*left = ATR_SIZE - where;
	return disk + where;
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

/* Appends blocks descrambled, numbered from *number on. Returns 0 if
   they aren't all on the disk. */
static int add_blocks(struct ldr_buf *out, const type8 *p, type32 left, type32 blocks,
	type32 *number)
{
	type8 block[BLOCK];

	if (!p || left / BLOCK < blocks)
		return 0;
	for (; blocks; blocks--, p += BLOCK)
	{
		descramble(p, block, (*number)++);
		ldr_buf_add(out, block, BLOCK);
	}
	return !out->failed;
}

/* The code. The Pawn's is one run of scrambled blocks up to the strings.
   In the later games it is in two parts. The first starts with its
   length and has its zeros packed: a zero is followed by a count of the
   zeros it stands for. The second fills the code up to 64K. */
static int add_code(const struct atari_set *s, struct ldr_buf *mag, type32 *undo_size)
{
	const struct atari_game *g = s->game;
	struct ldr_buf raw = {0, 0, 0, 0};
	type32 left = 0, number = 0, length, i, start = mag->len;
	const type8 *p = at(s, g->code1, &left);
	int ok;

	if (g->version == 0)
	{
		*undo_size = PAWN_UNDO_SIZE;
		return (g->string1 & ~OFFSET_MASK) == (g->code1 & ~OFFSET_MASK) &&
			add_blocks(mag, p, left, ((g->string1 - g->code1) & OFFSET_MASK) / BLOCK, &number);
	}
	ok = add_blocks(&raw, p, left, 1, &number);
	if (ok)
	{
		length = be16(raw.p);
		ok = add_blocks(&raw, p + BLOCK, left - BLOCK, length / BLOCK, &number);
		if (length % BLOCK)
			raw.len = length;
	}
	for (i = 2; ok && i < raw.len; i++)
	{
		if (raw.p[i - 1] == 0)
		{
			if (raw.p[i] > 1)
				ldr_buf_add_zeros(mag, raw.p[i] - 1u);
		}
		else
			ldr_buf_add(mag, raw.p + i, 1);
	}
	ldr_buf_free(&raw);
	*undo_size = mag->len - start;
	if (!ok || *undo_size >= 0x10000)
		return 0;
	p = at(s, g->code2, &left);
	return add_blocks(mag, p, left, (0x10000 - *undo_size + BLOCK - 1) / BLOCK, &number);
}

/* The .mag layout: header, code, string section 1, string section 2,
   dictionary. The sections are the two runs of strings on the disk: the
   emulator adds the length of the first to the offsets of the messages
   kept in the second. */
static int build_mag(const struct atari_set *s, struct ldr_buf *mag, char *err, size_t err_size)
{
	const struct atari_game *g = s->game;
	type32 code_size, undo_size = 0, strings_size, string1_size = 0, decode_at, dict_size = 0;
	type32 left = 0, left2 = 0, start, number = 0, i, found;
	const type8 *p, *p2;
	int ok;

	if (!s->disk[0] || !s->disk[1])
	{
		ldr_set_error(err, err_size, "Can't find the other disk of %s. Both disk images "
			"must be in the same folder", g->title);
		return 0;
	}
	ldr_buf_add_zeros(mag, 42);
	ok = add_code(s, mag, &undo_size);
	code_size = mag->len - 42;

	/* The first string section ends where the second begins. The
	   Pawn's second starts with the decoding table; in the later games
	   the table is found by its first bytes. */
	start = mag->len;
	p = at(s, g->string1, &left);
	p2 = at(s, g->string2, &left2);
	ok = ok && p && p2 && left > left2;
	if (ok)
	{
		string1_size = left - left2;
		ldr_buf_add(mag, p, string1_size);
		ldr_buf_add(mag, p2, g->string2_size && g->string2_size < left2 ? g->string2_size : left2);
	}
	strings_size = mag->len - start;
	decode_at = left - left2;
	if (ok && g->version > 0)
	{
		/* The table starts 01 02 03 xx 05. */
		const type8 *t = mag->p + start;

		for (i = 0, decode_at = 0; i + 5 <= strings_size && !decode_at; i++)
			if (t[i] == 1 && t[i + 1] == 2 && t[i + 2] == 3 && t[i + 4] == 5)
				decode_at = i;
	}
	if (ok && g->dict)
	{
		start = mag->len;
		ok = add_blocks(mag, at(s, g->dict, &left), left, DICT_SIZE / BLOCK, &number);
		dict_size = mag->len - start;
	}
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
	put_be32(mag->p + 18, string1_size);
	put_be32(mag->p + 22, strings_size - string1_size);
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

static int build_gfx(const struct atari_set *s, struct ldr_buf *out)
{
	type32 slot, pictures = 0;

	ldr_buf_add(out, "MaPi", 4);
	ldr_buf_add_zeros(out, 4 + 4 * (PIC_SLOTS + 1));
	for (slot = 0; slot < PIC_SLOTS && !out->failed; slot++)
	{
		struct ldr_picture pic;
		type32 left = 0;
		const type8 *p = slot < TABLE_PICTURES ? at(s, s->game->pictures[slot], &left) : 0;

		put_be32(out->p + 8 + 4 * slot, out->len);
		if (p && decode_picture(p, left, &pic))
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

static int atari_name_matches(const char *path)
{
	return ldr_has_extension(path, "atr");
}

static int atari_load(const char *path, struct ms_loaded_game *game,
	char *err, size_t err_size)
{
	struct ldr_buf mag = {0, 0, 0, 0}, gfx = {0, 0, 0, 0};
	struct atari_set s;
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
static int atari_identify(const char *path, char *ifid, size_t ifid_size,
	char *game_path, size_t game_path_size, const char **title)
{
	struct atari_set s;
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

const struct ms_loader ms_loader_atari8 = { atari_name_matches, atari_load, atari_identify };
