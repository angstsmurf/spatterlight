/*
 * loader_msdos.c -- load the original MS-DOS releases of the Magnetic
 * Scrolls games: The Pawn, The Guild of Thieves, Jinxter, Corruption,
 * Fish! and Myth.
 *
 * A game is a set of files with a common prefix and a number: PAWN1 to
 * PAWN4, GUILD1 ..., JINX0 ..., CORR0 ..., FILE0 ... (Fish! and Myth), plus
 * the pictures in DISK1.PIX and DISK2.PIX.
 *
 *   0  dictionary, packed (not in The Pawn and Guild)
 *   1  game code, packed
 *   2  second string section
 *   3  first string section
 *   4  picture index: 32 little-endian offsets into DISK1.PIX, then 32
 *      into DISK2.PIX. -1 marks a picture that is not in that file.
 *      Picture 30 is the cover, which the program shows before the game
 *      until a key is pressed; the game never asks for it.
 *
 * The story becomes a .mag file as XtractPC (Niclas Karlsson and David
 * Kinder) builds it, with its password protection and Jinxter patches
 * applied.
 *
 * The pictures were drawn for EGA's 640x350 mode in 16 colours picked
 * from 64. They are stored as "stipples", pairs of pixels side by side,
 * and are twice as wide and high as the Amiga pictures. The picture
 * decoder follows dMagnetic's (gfxloader_gfx3):
 *
 *   Copyright 2023, dettus@dettus.net
 *
 *   Redistribution and use in source and binary forms, with or without
 *   modification, are permitted provided that the following conditions are
 *   met:
 *
 *   1. Redistributions of source code must retain the above copyright
 *   notice, this list of conditions and the following disclaimer.
 *
 *   2. Redistributions in binary form must reproduce the above copyright
 *   notice, this list of conditions and the following disclaimer in the
 *   documentation and/or other materials provided with the distribution.
 *
 *   THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS
 *   IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED
 *   TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 *   PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 *   HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 *   SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 *   LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 *   DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 *   THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 *   (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 *   OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 * The emulator only reads Amiga pictures (a MaPi file), so each decoded
 * picture is packed again in that format.
 */

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "loader_internal.h"

/* Games, from XtractPC */

/* A patch is applied only if the bytes it replaces are old[], unless
   unchecked is set: that is for the copies that weren't at hand. */
struct dos_patch
{
	type32 offset; /* in the .mag file; 0 = none */
	type8 count;
	type8 old[2], bytes[2];
	type8 unchecked;
};

#define NO_PATCH { 0, 0, { 0, 0 }, { 0, 0 }, 0 }

struct dos_game
{
	const char *title, *ifid, *prefix;
	char header_file;      /* which file starts with header[] */
	type8 header[8];
	type8 version;
	type32 undo_size, undo_pc;
	struct dos_patch protection, fix;
};

static const struct dos_game dos_games[] = {
	{ "Corruption", "MAGNETIC-4", "CORR",
	  '0', { 0x7A, 0x02, 0x01, 0x05, 0x03, 0x04, 0x06, 0x08 },
	  3, 0x2100, 0x43A0, NO_PATCH, NO_PATCH },
	{ "Fish!", "MAGNETIC-5", "FILE",
	  '1', { 0x7E, 0x02, 0x01, 0x80, 0x03, 0x04, 0x05, 0x06 },
	  3, 0x2300, 0x3FA0, { 0x3A8E, 2, { 0xA4, 0x06 }, { 0x4E, 0x71 }, 0 }, NO_PATCH },
	{ "The Guild of Thieves", "MAGNETIC-2", "GUILD",
	  '1', { 0x7E, 0x02, 0x01, 0x05, 0x03, 0x04, 0x80, 0x06 },
	  1, 0x5000, 0x6D5C, { 0x6D02, 2, { 0xA4, 0x06 }, { 0x4E, 0x71 }, 0 }, NO_PATCH },
	/* Jinxter 1.05 and 1.10. The fix is for a crash when something is
	   thrown at a certain window. No copy of 1.10 was at hand to check
	   its patches. */
	{ "Jinxter", "MAGNETIC-3", "JINX",
	  '0', { 0x7A, 0x02, 0x01, 0x05, 0x03, 0x04, 0x06, 0x07 },
	  2, 0x2C00, 0x4A08, { 0x4484, 2, { 0xA4, 0x06 }, { 0x4E, 0x71 }, 0 },
	  { 0xD29E, 1, { 0x50, 0 }, { 0x58, 0 }, 0 } },
	{ "Jinxter", "MAGNETIC-3", "JINX",
	  '0', { 0x7A, 0x02, 0x01, 0x05, 0x03, 0x04, 0x06, 0x09 },
	  2, 0x2C00, 0x4A56, { 0x44CC, 2, { 0, 0 }, { 0x4E, 0x71 }, 1 },
	  { 0xD28A, 1, { 0, 0 }, { 0x58, 0 }, 1 } },
	/* No copy of Myth was at hand either. */
	{ "Myth", "MAGNETIC-6", "FILE",
	  '0', { 0x78, 0x02, 0x01, 0x05, 0x03, 0x04, 0x06, 0x07 },
	  3, 0x1500, 0x3A0A, { 0x314A, 1, { 0, 0 }, { 0x60, 0 }, 1 }, NO_PATCH },
	/* Fish! with repacked code, as in a cracked copy; its dictionary file
	   starts like Jinxter's. */
	{ "Fish!", "MAGNETIC-5", "FILE",
	  '0', { 0x7A, 0x02, 0x01, 0x05, 0x03, 0x04, 0x06, 0x07 },
	  3, 0x2300, 0x3FA0, { 0x3A8E, 2, { 0xA4, 0x06 }, { 0x4E, 0x71 }, 0 }, NO_PATCH },
	{ "The Pawn", "MAGNETIC-1", "PAWN",
	  '1', { 0x7E, 0x02, 0x01, 0x04, 0x03, 0x80, 0x05, 0x07 },
	  0, 0x3600, 0x4420, { 0x40F6, 2, { 0xA4, 0x06 }, { 0x4E, 0x71 }, 0 }, NO_PATCH },
};
#define DOS_GAME_COUNT (sizeof(dos_games) / sizeof(dos_games[0]))

/* Files */

#define PREFIX_MAX 16

/* Splits the name of a numbered game file into its prefix (upper case) and
   digit. Some copies have a dot at the end of these names. */
static int parse_story_name(const char *base, char *prefix, char *digit)
{
	size_t len = strlen(base), i;

	if (len && base[len - 1] == '.')
		len--;
	if (len < 2 || len > PREFIX_MAX || base[len - 1] < '0' || base[len - 1] > '5')
		return 0;
	for (i = 0; i < len - 1; i++)
	{
		if (!isalpha((unsigned char)base[i]))
			return 0;
		prefix[i] = (char)toupper((unsigned char)base[i]);
	}
	prefix[len - 1] = 0;
	*digit = base[len - 1];
	return 1;
}

static int is_pix_name(const char *base, char *digit)
{
	static const char pattern[] = "DISK#.PIX";
	size_t i;

	if (strlen(base) != sizeof(pattern) - 1)
		return 0;
	for (i = 0; pattern[i]; i++)
	{
		if (pattern[i] == '#')
		{
			if (base[i] != '1' && base[i] != '2')
				return 0;
			*digit = base[i];
		}
		else if (toupper((unsigned char)base[i]) != pattern[i])
			return 0;
	}
	return 1;
}

static int msdos_name_matches(const char *path)
{
	char prefix[PREFIX_MAX], digit, magic[4] = "";
	const char *base = ldr_base_name(path);
	FILE *f;

	if (is_pix_name(base, &digit))
		return 1;
	if (!parse_story_name(base, prefix, &digit))
		return 0;
	/* A .mag file may have a name like this too. */
	if ((f = fopen(path, "rb")))
	{
		if (fread(magic, 1, 4, f) != 4)
			magic[0] = 0;
		fclose(f);
	}
	return memcmp(magic, "MaSc", 4) != 0;
}

static char *join_path(const char *dir, const char *name)
{
	size_t len = strlen(dir) + strlen(name) + 2;
	char *path = malloc(len);

	if (path)
		snprintf(path, len, "%s/%s", dir, name);
	return path;
}

/* Finds a game file by prefix and digit, or a picture file (prefix 0),
   ignoring case. Returns a malloc'ed path or 0. */
static char *find_file(const char *dir, const char *prefix, char digit)
{
	DIR *d;
	struct dirent *de;
	char *path = 0;

	if (!(d = opendir(dir)))
		return 0;
	while (!path && (de = readdir(d)))
	{
		char p[PREFIX_MAX], n;

		if (prefix ? (parse_story_name(de->d_name, p, &n) && !strcmp(p, prefix))
		           : is_pix_name(de->d_name, &n))
			if (n == digit)
				path = join_path(dir, de->d_name);
	}
	closedir(d);
	return path;
}

/* Looks in dir for the files of a known game. only_prefix, if not 0,
   limits the search to that set.

   A game is known by its prefix and the first bytes of one of its packed
   files. Those bytes are the start of the unpacking table and several
   games share them, so the prefix has to match too. Some copies of The
   Pawn and Guild have their code unpacked instead; it starts with a LEA
   instruction. */
static const struct dos_game *find_game(const char *dir, const char *only_prefix)
{
	size_t i;

	for (i = 0; i < DOS_GAME_COUNT; i++)
	{
		const struct dos_game *g = &dos_games[i];
		type8 header[8];
		char *path;
		FILE *f;
		int found = 0;

		if ((only_prefix && strcmp(g->prefix, only_prefix)) ||
			!(path = find_file(dir, g->prefix, g->header_file)))
			continue;
		if ((f = fopen(path, "rb")))
		{
			found = fread(header, 1, 8, f) == 8 && (!memcmp(header, g->header, 8) ||
				(g->header_file == '1' && header[0] == 0x49 && header[1] == 0xFA));
			fclose(f);
		}
		free(path);
		if (found)
			return g;
	}
	return 0;
}

/* Works out which folder and file set path belongs to. Returns the game
   and a malloc'ed folder path, or 0. */
static const struct dos_game *resolve_game(const char *path, char **dir)
{
	const struct dos_game *g;
	char only[PREFIX_MAX], digit;
	const char *base = ldr_base_name(path);
	int is_dir, has_prefix;

	if (!(*dir = ldr_folder_of(path, &is_dir)))
		return 0;
	has_prefix = !is_dir && parse_story_name(base, only, &digit);
	if (!is_dir && !has_prefix && !is_pix_name(base, &digit))
		g = 0;
	else
		g = find_game(*dir, has_prefix ? only : 0);
	if (!g)
	{
		free(*dir);
		*dir = 0;
	}
	return g;
}

/* Story */

static void apply_patch(struct ldr_buf *mag, const struct dos_patch *patch)
{
	if (patch->offset && patch->offset + patch->count <= mag->len &&
		(patch->unchecked || !memcmp(mag->p + patch->offset, patch->old, patch->count)))
		memcpy(mag->p + patch->offset, patch->bytes, patch->count);
}

static int read_member(const char *dir, const char *prefix, char digit,
	struct ldr_buf *b, char *err, size_t err_size)
{
	char *path = find_file(dir, prefix, digit);
	int ok = path && ldr_append_file(b, path);

	if (!ok)
		ldr_set_error(err, err_size, "Can't read the game file %s%c", prefix, digit);
	free(path);
	return ok;
}

/* The .mag layout: header, code, string section 1 (file 3), string
   section 2 (file 2), dictionary. Strings past 64K of the first section
   count as part of the second. */
static int build_mag(const char *dir, const char *prefix, const struct dos_game *g,
	struct ldr_buf *mag, char *err, size_t err_size)
{
	struct ldr_buf packed = LDR_BUF_INIT;
	type32 code_size, string1_size, string2_size, dict_size = 0, start;
	struct ms_mag_header h = {0};
	int ok;

	ldr_buf_add_zeros(mag, MS_MAG_HEADER_SIZE);

	if (!read_member(dir, prefix, '1', &packed, err, err_size))
		return 0;
	ok = ldr_unpack(packed.p, packed.len, mag);
	ldr_buf_free(&packed);
	if (!ok)
	{
		ldr_set_error(err, err_size, "The game file %s1 is damaged", prefix);
		return 0;
	}
	code_size = mag->len - MS_MAG_HEADER_SIZE;

	start = mag->len;
	if (!read_member(dir, prefix, '3', mag, err, err_size))
		return 0;
	string1_size = mag->len - start;
	start = mag->len;
	if (!read_member(dir, prefix, '2', mag, err, err_size))
		return 0;
	string2_size = mag->len - start;

	if (g->version > 1)
	{
		start = mag->len;
		if (!read_member(dir, prefix, '0', &packed, err, err_size))
			return 0;
		ok = ldr_unpack(packed.p, packed.len, mag);
		ldr_buf_free(&packed);
		if (!ok)
		{
			ldr_set_error(err, err_size, "The game file %s0 is damaged", prefix);
			return 0;
		}
		dict_size = mag->len - start;
	}
	if (mag->failed)
	{
		ldr_set_error(err, err_size, "Out of memory");
		return 0;
	}

	h.version = g->version;
	h.total = mag->len;
	h.code = code_size;
	ldr_split_strings(string1_size, string2_size, &h.string1, &h.string2);
	h.dict = dict_size;
	h.decode = string1_size; /* start of the decoding table */
	h.undo_size = g->undo_size;
	h.undo_pc = g->undo_pc;
	ms_put_mag_header(mag->p, &h);

	apply_patch(mag, &g->protection);
	apply_patch(mag, &g->fix);
	return 1;
}

/* Pictures */

#define PIC_MAX_WIDTH 640
#define PIC_MAX_HEIGHT 400

/* EGA's four levels in the emulator's three bits */
static const type8 ega_levels[4] = { 0, 2, 5, 7 };

/* Decodes the picture at data. The outer layer is a bit stream read
   through a tree: a size byte, then pairs of branches (taken on 1 and on
   0), leaves having bit 7 set. Its seven-bit symbols are, in order:

     0x77
     the number of stipples, n
     width in stipples and height, 12 bits each as two symbols
     16 colours, 2 bits each of red, green, blue
     n left pixels and n right pixels, one for each stipple
     the picture: a symbol below n is a stipple; n says the next symbol
     is a stipple whatever its value; n + k repeats the last one k times.

   Each stipple is XORed with the one two rows above it. */
static int decode_picture(const type8 *data, type32 len, struct ldr_picture *pic)
{
	struct ldr_bit_reader r;
	type32 tree_size, node = 0, stipples = 0, state = 0, count = 0;
	type32 width = 0, height = 0, done = 0, total = 0, ring_pos = 0;
	type8 left[128], right[128], *ring = 0, last = 0;

	memset(pic, 0, sizeof(*pic));
	if (len < 4 || (tree_size = data[0]) + 3 > len)
		return 0;
	r.p = data + tree_size + 3;
	r.end = data + len;
	r.mask = 0;
	r.byte = 0;
	memset(left, 0, sizeof(left));
	memset(right, 0, sizeof(right));

	while (state < 7 || done < total)
	{
		int bit = ldr_next_bit(&r);
		type32 sym, repeat = 0;

		if (bit < 0)
			break;
		node = 2 * node + (bit == 0);
		if (node >= tree_size)
			break;
		node = data[1 + node];
		if (node < 0x80)
			continue;
		sym = node & 0x7F;
		node = 0;

		switch (state)
		{
		case 0:
			if (sym != 0x77)
				return 0;
			state = 1;
			break;
		case 1:
			stipples = sym;
			state = 2;
			break;
		case 2:
			width = (width << 6) | (sym & 0x3F);
			if (++count == 2)
				state = 3;
			break;
		case 3:
			height = (height << 6) | (sym & 0x3F);
			if (++count == 4)
			{
				if (!width || !height || width * 2 > PIC_MAX_WIDTH || height > PIC_MAX_HEIGHT)
					return 0;
				total = width * height;
				ring = calloc(width, 2);
				pic->pixels = calloc(total, 2);
				if (!ring || !pic->pixels)
				{
					free(ring);
					free(pic->pixels);
					pic->pixels = 0;
					return 0;
				}
				count = 0;
				state = 4;
			}
			break;
		case 4:
			pic->palette[count] = (type16)((ega_levels[(sym >> 4) & 3] << 8) |
				(ega_levels[(sym >> 2) & 3] << 4) | ega_levels[sym & 3]);
			if (++count == 16)
			{
				count = 0;
				state = stipples ? 5 : 7;
			}
			break;
		case 5:
			left[count] = (type8)(sym & 15);
			if (++count == stipples)
			{
				count = 0;
				state = 6;
			}
			break;
		case 6:
			right[count] = (type8)(sym & 15);
			if (++count == stipples)
				state = 7;
			break;
		case 7:
			if (sym < stipples)
			{
				last = (type8)sym;
				repeat = 1;
			}
			else if (sym == stipples)
				state = 8;
			else
				repeat = sym - stipples;
			break;
		case 8:
			last = (type8)sym;
			repeat = 1;
			state = 7;
			break;
		}
		for (; repeat && done < total; repeat--, done++)
		{
			type8 x = ring[ring_pos] ^= last;

			ring_pos = (ring_pos + 1) % (2 * width);
			pic->pixels[2 * done] = left[x];
			pic->pixels[2 * done + 1] = right[x];
		}
	}
	free(ring);
	if (state < 7)
	{
		free(pic->pixels);
		pic->pixels = 0;
		return 0;
	}
	pic->width = 2 * width;
	pic->height = height;
	return 1;
}

/* The picture each game's program shows before the game starts and waits
   for a key: the cover. The game never asks for it. */
#define TITLE_SLOT 30

/* Builds a MaPi file: "MaPi", the file size, an offset for each of the 32
   picture numbers and a zero, then the pictures. A number without a
   picture gets a single black pixel, since the emulator doesn't check.
   *has_title is set to whether TITLE_SLOT has a picture. */
static int build_gfx(const char *dir, const char *prefix, struct ldr_buf *out,
	int *has_title)
{
	struct ldr_buf index = LDR_BUF_INIT, disk[2] = {LDR_BUF_INIT, LDR_BUF_INIT};
	char *path;
	type32 slot, i, pictures = 0;
	int title_at_start = 1;

	*has_title = 0;

	if (!(path = find_file(dir, prefix, '4')) || !ldr_append_file(&index, path) ||
		index.len < LDR_MAPI_SLOTS * 8)
	{
		free(path);
		ldr_buf_free(&index);
		return 0;
	}
	free(path);
	for (i = 0; i < 2; i++)
		if ((path = find_file(dir, 0, (char)('1' + i))))
		{
			ldr_append_file(&disk[i], path);
			free(path);
		}

	/* The Guild of Thieves' title picture is the first one in
	   DISK1.PIX but has no index entry. */
	for (slot = 0; slot < LDR_MAPI_SLOTS; slot++)
		if (le32(index.p + 4 * slot) == 0)
			title_at_start = 0;

	ldr_mapi_begin(out);
	for (slot = 0; slot < LDR_MAPI_SLOTS && !out->failed; slot++)
	{
		struct ldr_picture pic;
		int ok = 0;

		/* A picture on both disks is the same on both. */
		for (i = 0; i < 2 && !ok; i++)
		{
			type32 offset = le32(index.p + 4 * (slot + LDR_MAPI_SLOTS * i));

			if (offset == 0xFFFFFFFF && slot == TITLE_SLOT && i == 0 && title_at_start &&
				le32(index.p + 4 * (slot + LDR_MAPI_SLOTS)) == 0xFFFFFFFF)
				offset = 0;
			if (offset < disk[i].len)
				ok = decode_picture(disk[i].p + offset, disk[i].len - offset, &pic);
		}
		ldr_mapi_slot(out, slot);
		if (ok)
		{
			ldr_add_mapi_picture(out, &pic);
			free(pic.pixels);
			pictures++;
			if (slot == TITLE_SLOT)
				*has_title = 1;
		}
		else
		{
			ldr_add_mapi_blank(out);
		}
	}
	ldr_buf_free(&index);
	ldr_buf_free(&disk[0]);
	ldr_buf_free(&disk[1]);
	return ldr_mapi_end(out, pictures);
}

/* Entry points */

static int msdos_load(const char *path, struct ms_loaded_game *game,
	char *err, size_t err_size)
{
	struct ldr_buf mag = LDR_BUF_INIT, gfx = LDR_BUF_INIT;
	const struct dos_game *g;
	char *dir;
	int has_title;

	if (!(g = resolve_game(path, &dir)))
		return -1;
	if (!build_mag(dir, g->prefix, g, &mag, err, err_size))
	{
		ldr_buf_free(&mag);
		free(dir);
		return 0;
	}
	ldr_set_game(game, &mag, &gfx, build_gfx(dir, g->prefix, &gfx, &has_title),
		g->title, g->ifid);
	free(dir);
	if (game->gfx && has_title)
	{
		game->title_screen.has_picture = 1;
		game->title_screen.picture = TITLE_SLOT;
	}
	return 1;
}

/* The game file is DISK1.PIX, as the only file of a set with a name
   particular to these games; without it, the code file. */
static int msdos_identify(const char *path, char *ifid, size_t ifid_size,
	char *game_path, size_t game_path_size, const char **title)
{
	const struct dos_game *g;
	char *dir, *file;
	int ok = 0;

	if (!(g = resolve_game(path, &dir)))
		return -1;
	if (!(file = find_file(dir, 0, '1')))
		file = find_file(dir, g->prefix, '1');
	if (file)
	{
		ok = ldr_report_identity(ifid, ifid_size, game_path, game_path_size, title,
			g->ifid, g->title, file);
		free(file);
	}
	free(dir);
	return ok;
}

const struct ms_loader ms_loader_msdos = { msdos_name_matches, msdos_load, msdos_identify, 0 };
