/*
 * loader_cpc.c -- the Amstrad CPC and Spectrum +3 releases, from .dsk
 * disk images.
 *
 * The games came on two disk sides in the CPC's own CP/M-like format.
 * Their files are named as on MS-DOS, a prefix and a number: PAWN0 to
 * PAWN4, GUILD0 to GUILD7, JINX, CORR, FILE (Fish! and Myth).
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
 * File P on the first side is the title, a whole screen in two colours,
 * packed as The Pawn's code is. The disk's own loader shows it while the
 * game loads.
 *
 * File 0 is the interpreter. The Pawn, The Guild of Thieves and Jinxter
 * have been tried; for the others there were no disks to test with.
 *
 * The Spectrum +3 releases are in the same kind of image, one disk a
 * game, with the same file names and no pictures: 1 is the code, 2 the
 * second string section and 4 the dictionary, all packed like The Pawn's
 * code above, and 3 the first string section. The Pawn's file 4 and file
 * 5 of the others are not used. The Guild of Thieves there is version
 * 1.3, built as Jinxter is (version 2, with a dictionary of its own). All
 * six games have been tried. Myth's files are named as Fish!'s; it is
 * told apart by its code.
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

#include <stdlib.h>
#include <string.h>

#include "loader_internal.h"
#include "../../common_utils/dsk_image.h"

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
	/* Myth's question about the membership number of the club it was
	   given to is skipped instead: the pattern starts with the branch
	   around it, which becomes a BRA. A disk is only taken for the game
	   if its code has the pattern. */
	const char *skip_question;
};

static const struct cpc_game cpc_games[] = {
	{ LDR_PAWN, "PAWN", 0,
	  LDR_UNDO_PAWN, LDR_PROTECTION_PAWN, 0, 0 },
	{ LDR_GUILD, "GUILD", 1,
	  LDR_UNDO_GUILD, LDR_PROTECTION,
	  "a400????f7bef1fba62c" /* Spectrum +3 */, 0 },
	{ LDR_JINXTER, "JINX", 2,
	  0, LDR_PROTECTION,
	  "a400????f7bff1fba62c", 0 },
	{ LDR_CORRUPTION, "CORR", 3,
	  LDR_UNDO_CORRUPTION, 0, 0, 0, 0 },
	/* Spectrum +3 only */
	{ LDR_MYTH, "FILE", 3,
	  0, 0, 0,
	  "294f????a400????f7bff19fa62c",
	  "??14a8e7fffea410aadf7fff" },
	{ LDR_FISH, "FILE", 3,
	  0, LDR_PROTECTION,
	  "294f????a400????f7bef1fba62c", 0 },
};

/* Disk images */

#define MAX_IMAGE_SIZE 0x100000
#define SECTOR DSK_SECTOR
#define MAX_DISKS 4
#define FILE_NUMBERS 9

struct cpc_disk
{
	char *path;
	type8 *image;
	type32 size;
	type8 *flat;         /* the sectors, track by track, in the order of
	                        their numbers */
	struct cpm_volume files; /* flat from the directory on */
	int spectrum;        /* a Spectrum +3 disk */
};

static void free_disk(struct cpc_disk *d)
{
	free(d->path);
	free(d->image);
	free(d->flat);
	memset(d, 0, sizeof(*d));
}

/* Reads the sectors of a disk image into d->flat and finds its directory.
   Every track must be whole, with sectors of 512 bytes. */
static int map_sectors(struct cpc_disk *d)
{
	struct dsk_image disk;
	struct dsk_track track;
	type32 tracks, t, sectors = 0, reserved = 0;
	size_t length;

	if (!dsk_open(&disk, d->image, d->size))
		return 0;
	tracks = (type32)d->image[0x30] * d->image[0x31];
	if (!tracks || tracks > 0x100 - 0x34)
		return 0;
	for (t = 0; t < tracks; t++)
	{
		int i, got = dsk_track(&disk, (int)t, &track);

		if (!got)
			continue;
		if (got < 0 || track.size_code != 2)
			return 0;
		for (i = 0; i < track.count; i++)
			if (track.sector[i].size < SECTOR)
				return 0;
		/* A CPC data disk has sectors C1 to C9 and starts with its
		   directory; a system disk has 41 to 49 and two tracks before
		   it. A Spectrum +3 disk has 1 to 9; its first sector says how
		   it is laid out, and only the layout the games came on (one
		   track before the directory, blocks of 1024 bytes, 64
		   directory entries) is read. */
		if (t == 0 && track.count)
		{
			type8 first = track.sector[0].id;
			const type8 *spec = track.sector[0].data;
			type32 count = (type32)track.count;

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
		sectors += (type32)track.count;
	}
	if (sectors < reserved + CPM_DIR_SIZE / SECTOR ||
		!(d->flat = dsk_flatten(&disk, SECTOR, &length)))
		return 0;
	d->files.data = d->flat + reserved * SECTOR;
	d->files.len = length - reserved * SECTOR;
	return 1;
}

/* Returns directory entry n, or 0 if it isn't a file. */
static const type8 *dir_entry(const struct cpc_disk *d, type32 n)
{
	const type8 *e = cpm_entry(&d->files, (int)n);

	return e && e[0] == 0 ? e : 0;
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

static int read_file_from(const struct cpc_disk *d, const struct cpc_game *g, int number,
	struct ldr_buf *out);

/* Whether the code on a Spectrum +3 disk has the game's question to skip. */
static int has_question(const struct cpc_disk *d, const struct cpc_game *g)
{
	struct ldr_buf packed = LDR_BUF_INIT, code = LDR_BUF_INIT;
	int found = d->spectrum && read_file_from(d, g, 1, &packed) &&
		ldr_unpack(packed.p, packed.len, &code) &&
		ldr_find_pattern(code.p, code.len, g->skip_question);

	ldr_buf_free(&packed);
	ldr_buf_free(&code);
	return found;
}

/* A disk belongs to a game if it has two or more of its numbered files
   (and the question, for a game that has one to skip). */
static const struct cpc_game *game_of_disk(const struct cpc_disk *d)
{
	size_t g;
	type32 i;

	for (g = 0; g < LDR_COUNT(cpc_games); g++)
	{
		unsigned found = 0;

		for (i = 0; i < CPM_DIR_ENTRIES; i++)
		{
			const type8 *e = dir_entry(d, i);
			int number = e ? file_number(e, &cpc_games[g]) : -1;

			if (number >= 0)
				found |= 1u << number;
		}
		if ((found & (found - 1)) &&
			(!cpc_games[g].skip_question || has_question(d, &cpc_games[g])))
			return &cpc_games[g];
	}
	return 0;
}

/* Reads a disk of one of the games. */
static int read_disk(const char *path, struct cpc_disk *d, const struct cpc_game **game)
{
	struct ldr_buf b;

	memset(d, 0, sizeof(*d));
	if (!ldr_has_extension(path, "dsk") || !ldr_read_file(path, 0x200, MAX_IMAGE_SIZE, &b))
		return 0;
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

/* The callbacks of find_disks(). */
static int take_first(void *ctx, const char *path, int given)
{
	struct cpc_set *s = ctx;

	(void)given;
	s->disks = read_disk(path, &s->disk[0], &s->game);
	return s->disks;
}

static int want_more(void *ctx)
{
	const struct cpc_set *s = ctx;

	return s->disks < MAX_DISKS;
}

/* Another disk is an image of the same game, for the same machine, that
   is no copy of one the set has. */
static void take_other(void *ctx, const char *path)
{
	struct cpc_set *s = ctx;
	struct cpc_disk *d = &s->disk[s->disks];
	const struct cpc_game *game;
	int same = 0, k;

	if (!read_disk(path, d, &game))
		return;
	for (k = 0; k < s->disks; k++)
		same |= d->size == s->disk[k].size &&
			!memcmp(d->image, s->disk[k].image, d->size);
	if (game != s->game || same || d->spectrum != s->disk[0].spectrum)
		free_disk(d);
	else
		s->disks++;
}

/* Finds the disks of the game path belongs to: path is a .dsk file or a
   folder with one. The other disks are the images of the same game in
   the same folder, those with a name like the first one's before the
   rest. Returns 0 if there is no game. */
static int find_disks(const char *path, struct cpc_set *s)
{
	static const char *const extensions[] = { "dsk", 0 };
	static const struct ldr_disk_search search =
		{ extensions, take_first, want_more, take_other };
	int k;

	memset(s, 0, sizeof(*s));
	if (!ldr_find_disks(path, &search, s))
		return 0;
	for (k = 0; k < s->disks; k++)
		s->first_path = ldr_first_name(s->first_path, s->disk[k].path);
	return 1;
}

/* Files */

/* Appends the file that directory entry n belongs to. A file is one or
   more directory entries ("extents"), each with a count of 128 byte
   records and up to 16 block numbers. Returns 0 if the file is damaged. */
static int read_entry(const struct cpc_disk *d, type32 n, struct ldr_buf *out)
{
	const type8 *extents[CPM_DIR_ENTRIES];
	type32 start = out->len;
	int count = cpm_extents(&d->files, (int)n, extents), x;

	for (x = 0; x < count && cpm_extent_number(extents[x]) == x; x++)
	{
		const type8 *e = extents[x];
		type32 i, bytes, size;

		bytes = (type32)cpm_extent_size(e);
		for (i = 0; bytes; i++, bytes -= size)
		{
			const type8 *block = i < 16 ? cpm_block(&d->files, e[16 + i]) : 0;

			size = bytes < CPM_BLOCK ? bytes : CPM_BLOCK;
			if (!block)
			{
				out->len = start;
				return 0;
			}
			ldr_buf_add(out, block, size);
		}
		if (e[15] < 128)
			break;
	}
	return out->len > start && !out->failed;
}

/* Appends numbered file of the game from a disk. Returns 0 if the file
   isn't on the disk or is damaged. */
static int read_file_from(const struct cpc_disk *d, const struct cpc_game *g, int number,
	struct ldr_buf *out)
{
	type32 n;

	for (n = 0; n < CPM_DIR_ENTRIES; n++)
	{
		const type8 *e = dir_entry(d, n);

		if (e && file_number(e, g) == number)
			return read_entry(d, n, out);
	}
	return 0;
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

/* Writes the header, with the address undo snapshots are taken at, and
   takes out the question about the documentation. */
static void finish_mag(const struct cpc_game *g, struct ldr_buf *mag, struct ms_mag_header *h)
{
	type8 *code = mag->p + MS_MAG_HEADER_SIZE;
	type32 at;

	if (g->undo_at)
		h->undo_pc = ldr_find_pattern(code, h->code, g->undo_at);
	ldr_finish_mag(mag, h, h->undo_pc ? 0 : g->undo_pc, g->protection, g->protection_at);
	if (g->skip_question && (at = ldr_find_pattern(code, h->code, g->skip_question)))
		code[at] = 0x60;
}

/* Appends a file of the game, unpacked if it is packed. */
static int add_file(const struct cpc_set *s, int number, int packed, struct ldr_buf *out)
{
	struct ldr_buf raw = LDR_BUF_INIT;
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
	struct ms_mag_header h = {0};
	/* The Guild of Thieves is a later version here, built as Jinxter
	   is. */
	type8 version = g->version == 1 ? 2 : g->version;
	int ok;

	ok = add_file(s, 1, 1, mag);
	code_size = mag->len - MS_MAG_HEADER_SIZE;
	start = mag->len;
	ok = ok && add_file(s, 3, 0, mag);
	string1_size = mag->len - start;
	start = mag->len;
	ok = ok && add_file(s, 2, 1, mag);
	string2_size = mag->len - start;
	start = mag->len;
	/* The Pawn keeps its dictionary in its code; its fourth file is
	   something else. */
	if (version > 1)
		ok = ok && add_file(s, 4, 1, mag);
	dict_size = mag->len - start;
	if (!ok || mag->failed || code_size < 4 || !ldr_mag_code_starts_ok(mag))
	{
		ldr_error_damaged(err, err_size, mag, g->title);
		return 0;
	}
	h.version = version;
	h.total = mag->len;
	h.code = code_size;
	/* As on the CPC, strings past 64K count as part of the second
	   section. */
	ldr_split_strings(string1_size, string2_size, &h.string1, &h.string2);
	h.dict = dict_size;
	h.decode = string1_size;
	h.undo_size = code_size;
	finish_mag(g, mag, &h);
	return 1;
}

/* The .mag layout: header, code, string section 1, string section 2,
   dictionary. Strings past 64K of the first section count as part of the
   second, whose file starts with the decoding table. */
static int build_mag(const struct cpc_set *s, struct ldr_buf *mag, char *err, size_t err_size)
{
	const struct cpc_game *g = s->game;
	struct ldr_buf packed = LDR_BUF_INIT;
	type32 code_size, undo_size, string1_size, string2_size, dict_size = 0, start, i;
	struct ms_mag_header h = {0};
	int ok, missing = 0;

	ldr_buf_add_zeros(mag, MS_MAG_HEADER_SIZE);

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
		undo_size = mag->len - MS_MAG_HEADER_SIZE;
		if (ok)
			descramble(mag->p + MS_MAG_HEADER_SIZE, undo_size, 0x1803);
		/* The second part has a sequence of its own for every 128
		   bytes. */
		start = mag->len;
		if (ok && (ok = (missing = !read_file(s, 6, mag)) == 0))
			for (i = start; i < mag->len; i += 128)
				descramble(mag->p + i, mag->len - i < 128 ? mag->len - i : 128,
					undo_size + (i - start));
	}
	code_size = mag->len - MS_MAG_HEADER_SIZE;
	ok = ok && code_size > undo_size && ldr_mag_code_starts_ok(mag);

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
		if (missing && !mag->failed)
			ldr_error_other_disk(err, err_size, g->title);
		else
			ldr_error_damaged(err, err_size, mag, g->title);
		return 0;
	}

	h.version = g->version;
	h.total = mag->len;
	h.code = code_size;
	ldr_split_strings(string1_size, string2_size, &h.string1, &h.string2);
	h.dict = dict_size;
	h.decode = string1_size; /* start of the decoding table */
	h.undo_size = undo_size;
	finish_mag(g, mag, &h);
	return 1;
}

/* Pictures */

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
	struct ldr_tree tree;
	type32 colours = 2, done = 0, i;
	type8 *pixels, last = 0;
	int symbol;

	memset(pic, 0, sizeof(*pic));
	if (len < 4 || 2 * (data[0] + 1u) + 1 > len || !(pixels = malloc(2 * CPC_PIXELS)))
		return 0;
	tree.nodes = data + 1;
	tree.size = 2 * (data[0] + 1u);
	tree.flags = 0;
	pic->palette[1] = 0x777;
	ldr_bits_at(&r, data + 1 + tree.size, data + len);
	while (done < CPC_PIXELS && (symbol = ldr_tree_symbol(&r, &tree)) >= 0)
	{
		type32 sym = (type32)symbol, repeat = 1;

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
struct gfx_context
{
	struct ldr_buf file[3];
	type32 slots;
	int pawn;
};

static int decode_slot(void *context, type32 slot, struct ldr_picture *pic)
{
	const struct gfx_context *c = context;
	type32 offset;
	const struct ldr_buf *from;

	if (slot >= c->slots)
		return 0;
	offset = le32(c->file[0].p + 4 * slot);
	from = c->pawn ? &c->file[0] : offset >> 24 ? &c->file[1] : &c->file[2];
	offset &= 0xFFFFFF;
	return offset < from->len && decode_picture(from->p + offset, from->len - offset, pic);
}

static int build_gfx(const struct cpc_set *s, struct ldr_buf *out)
{
	struct gfx_context c = { {LDR_BUF_INIT, LDR_BUF_INIT, LDR_BUF_INIT}, 0, 0 };
	int ok;

	c.pawn = s->game->version == 0;
	if (!read_file(s, 4, &c.file[0]))
		return 0;
	if (!c.pawn)
	{
		read_file(s, 5, &c.file[1]);
		read_file(s, 7, &c.file[2]);
	}
	c.slots = c.pawn ? 29 : LDR_MAPI_SLOTS;
	if (c.file[0].len < 4 * c.slots)
		c.slots = 0;

	ok = ldr_build_mapi(out, decode_slot, &c);
	ldr_buf_free(&c.file[0]);
	ldr_buf_free(&c.file[1]);
	ldr_buf_free(&c.file[2]);
	return ok;
}

/* The title */

#define SCREEN_WIDTH 640
#define SCREEN_HEIGHT 200
#define SCREEN_SIZE 0x4000

/* Whether a pixel of a mode 2 screen is lit. The screen is laid out as
   the CPC's memory is: every eighth row follows the last in a block of
   2048 bytes. */
static int screen_pixel(const type8 *screen, type32 x, type32 y)
{
	return screen[(y & 7) * 0x800 + (y >> 3) * (SCREEN_WIDTH / 8) + (x >> 3)] >> (7 - (x & 7)) & 1;
}

/* Reads the title in file P, if a disk has one, without the black around
   it. A pixel is half as wide as it is high, and the struct's are as wide
   as two rows are high, so each row is there four times. */
static void read_title(const struct cpc_set *s, struct ms_title_screen *title)
{
	struct ldr_buf packed = LDR_BUF_INIT, screen = LDR_BUF_INIT;
	type32 left = SCREEN_WIDTH, right = 0, top = SCREEN_HEIGHT, bottom = 0;
	type32 n, x, y, width, height;
	int k;

	for (k = 0; k < s->disks && !packed.len; k++)
		for (n = 0; n < CPM_DIR_ENTRIES && !packed.len; n++)
		{
			const type8 *e = dir_entry(&s->disk[k], n);

			if (e && (e[1] & 0x7F) == 'P' && (e[2] & 0x7F) == ' ' &&
				(e[9] & 0x7F) == ' ')
				read_entry(&s->disk[k], n, &packed);
		}
	if (packed.len && ldr_unpack(packed.p, packed.len, &screen) && screen.len >= SCREEN_SIZE)
	{
		for (y = 0; y < SCREEN_HEIGHT; y++)
			for (x = 0; x < SCREEN_WIDTH; x++)
				if (screen_pixel(screen.p, x, y))
				{
					left = x < left ? x : left;
					right = x + 1 > right ? x + 1 : right;
					top = y < top ? y : top;
					bottom = y + 1;
				}
		if (right > left)
		{
			width = right - left;
			height = 4 * (bottom - top);
			title->rgb = malloc(sizeof(*title->rgb) * width * height);
			if (title->rgb)
			{
				title->width = (type16)width;
				title->height = (type16)height;
				for (y = 0; y < height; y++)
					for (x = 0; x < width; x++)
						title->rgb[y * width + x] =
							screen_pixel(screen.p, left + x, top + y / 4) ? 0xFFFFFF : 0;
			}
		}
	}
	ldr_buf_free(&packed);
	ldr_buf_free(&screen);
}

/* Entry points */

static int cpc_name_matches(const char *path)
{
	return ldr_has_extension(path, "dsk");
}

static int cpc_load(const char *path, struct ms_loaded_game *game,
	char *err, size_t err_size)
{
	struct ldr_buf mag = LDR_BUF_INIT, gfx = LDR_BUF_INIT;
	struct cpc_set s;
	int ok;

	if (!find_disks(path, &s))
		return -1;
	if ((ok = build_mag(&s, &mag, err, err_size)))
	{
		ldr_set_game(game, &mag, &gfx, !s.disk[0].spectrum && build_gfx(&s, &gfx), s.game->title, s.game->ifid);
		if (!s.disk[0].spectrum)
			read_title(&s, &game->title_screen);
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
	ok = ldr_report_identity(ifid, ifid_size, game_path, game_path_size, title,
		s.game->ifid, s.game->title, s.first_path);
	free_set(&s);
	return ok;
}

/* A game is played from one image if its story is all there: a
   Spectrum +3 disk, or a CPC one with both sides in the image. */
static int cpc_image(const type8 *data, size_t size, const char **ifid,
	const char **title)
{
	struct cpc_set s;
	struct ldr_buf mag = LDR_BUF_INIT;
	char err[1];
	int ok;

	memset(&s, 0, sizeof(s));
	if (size < 0x200 || size > MAX_IMAGE_SIZE || !(s.disk[0].image = malloc(size)))
		return 0;
	memcpy(s.disk[0].image, data, size);
	s.disk[0].size = (type32)size;
	s.disks = 1;
	ok = map_sectors(&s.disk[0]) && (s.game = game_of_disk(&s.disk[0])) &&
		build_mag(&s, &mag, err, sizeof(err));
	if (ok)
	{
		*ifid = s.game->ifid;
		*title = s.game->title;
	}
	ldr_buf_free(&mag);
	free_set(&s);
	return ok;
}

const struct ms_loader ms_loader_cpc = { cpc_name_matches, cpc_load, cpc_identify, cpc_image };
