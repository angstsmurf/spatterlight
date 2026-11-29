/*
 * loader_internal.h -- shared by the loaders behind loaders.h.
 */

#ifndef MAGNETIC_LOADER_INTERNAL_H
#define MAGNETIC_LOADER_INTERNAL_H

#include "loaders.h"

/* Growable byte buffer. Once an allocation fails, failed is set and
   further additions do nothing. */
struct ldr_buf
{
	type8 *p;
	type32 len, cap;
	int failed;
};

void ldr_buf_reserve(struct ldr_buf *b, type32 n);
void ldr_buf_add(struct ldr_buf *b, const void *data, type32 n);
void ldr_buf_add_zeros(struct ldr_buf *b, type32 n);
void ldr_buf_add_le16(struct ldr_buf *b, type32 v);
void ldr_buf_add_be16(struct ldr_buf *b, type32 v);
void ldr_buf_add_be32(struct ldr_buf *b, type32 v);
void ldr_buf_free(struct ldr_buf *b);

/* Appends the contents of a file. Returns 0 if it can't be read. */
int ldr_append_file(struct ldr_buf *b, const char *path);

/* Hands a built game over: mag, and gfx if have_gfx, else frees gfx. */
void ldr_set_game(struct ms_loaded_game *game, struct ldr_buf *mag, struct ldr_buf *gfx,
	int have_gfx, const char *title, const char *ifid);

void ldr_set_error(char *err, size_t err_size, const char *fmt, ...);
const char *ldr_base_name(const char *path);

/* The folder path is in: path itself if it is a folder. Returns a
   malloc'ed string and sets *is_dir, or returns 0 if path doesn't exist. */
char *ldr_folder_of(const char *path, int *is_dir);

static inline type32 le16(const type8 *p)
{
	return (type32)p[0] | ((type32)p[1] << 8);
}

static inline type32 le32(const type8 *p)
{
	return le16(p) | (le16(p + 2) << 16);
}

static inline type32 be16(const type8 *p)
{
	return ((type32)p[0] << 8) | p[1];
}

static inline type32 be32(const type8 *p)
{
	return (be16(p) << 16) | be16(p + 2);
}

static inline void put_be32(type8 *p, type32 v)
{
	p[0] = (type8)(v >> 24);
	p[1] = (type8)(v >> 16);
	p[2] = (type8)(v >> 8);
	p[3] = (type8)v;
}

/* Whether path ends with a dot and ext (lower case), ignoring case. */
int ldr_has_extension(const char *path, const char *ext);

/* Lists the files with an extension in a folder as malloc'ed paths,
   sorted by name. Returns how many. */
size_t ldr_list_files(const char *dir, const char *ext, char ***list);
void ldr_free_list(char **list, size_t count);

/* How well another file's name fits as a further disk of name: 2 for a
   name that differs in one character (PAWN0.D64, PAWN1.D64), else 1. */
int ldr_name_fit(const char *name, const char *other);

/* Reads bits from the top of each byte down. */
struct ldr_bit_reader
{
	const type8 *p, *end;
	type8 mask, byte;
};

/* Returns the next bit, or -1 at the end. */
static inline int ldr_next_bit(struct ldr_bit_reader *r)
{
	if (!(r->mask >>= 1))
	{
		if (r->p >= r->end)
			return -1;
		r->byte = *r->p++;
		r->mask = 0x80;
	}
	return (r->byte & r->mask) != 0;
}

/* Unpacks a packed game file: a table size, the table, a big-endian
   count of byte triplets, then a bit stream of six-bit symbols. A symbol
   is found by following the tree in the table from node 0, taking the
   second branch on a 0 bit, to a leaf (bit 7 set). Four symbols make
   three bytes, the fourth holding their top two bits. Code that starts
   with a LEA instruction is not packed and is copied. */
int ldr_unpack(const type8 *in, type32 in_len, struct ldr_buf *out);

/* A decoded picture, to be written as a MaPi record. */
struct ldr_picture
{
	type32 width, height; /* in pixels */
	type16 palette[16];   /* 0x0RGB, three bits each */
	type8 *pixels;        /* one byte each, 0-15 */
};

/* Appends a picture to a MaPi file being built; ldr_add_mapi_blank adds
   a single black pixel, for a picture number that has no picture (the
   emulator doesn't check). */
void ldr_add_mapi_picture(struct ldr_buf *out, const struct ldr_picture *pic);
void ldr_add_mapi_blank(struct ldr_buf *out);

/* Ends the picture just added with a palette for each of its lines:
   palettes is height times 16 big-endian words, 0x0RGB as in a picture's
   header. emu.c finds them by the four bytes "LPal" they are followed by
   at the very end of the picture (see ms_line_palettes()). */
void ldr_add_mapi_line_palettes(struct ldr_buf *out, const type8 *palettes,
	type32 height);

/* The 42-byte header of a .mag file ("MaSc"). Sizes are in bytes;
   decode is where the decoding table starts in the strings, undo_size how
   much of the code changes during play, and undo_pc the code offset (from
   the start of the file) at which the game saves its undo state, or 0. */
struct ldr_mag_header
{
	type8 version;
	type32 total, code, string1, string2, dict, decode, undo_size, undo_pc;
};

void ldr_put_mag_header(type8 *p, const struct ldr_mag_header *h);

/* The emulator only takes 64K in the first string section: whatever is
   past that is counted as the start of the second. */
void ldr_split_strings(type32 string1_size, type32 string2_size, type32 *string1,
	type32 *string2);

/* Finds the one place where the code matches a pattern of hex digits
   (lower case), ?? for any byte. Returns its offset, or 0 if there is
   none or more than one. */
type32 ldr_find_pattern(const type8 *code, type32 len, const char *pattern);

/* If pattern (which may be 0) is found once, turns the two bytes at
   offset at from it into a NOP: how the loaders take out the copy
   protection. */
void ldr_nop_pattern(type8 *code, type32 len, const char *pattern, type32 at);

/* Undoes the scrambling of a block of size bytes, which depends on the
   block's number: the bytes are in reverse order, those before the pivot
   (number % 8) are XORed with it and those after it with the plain byte
   pivot + 1 places before them. The Apple II, Atari 8-bit and C64
   releases use it with 256-byte sectors. */
void ldr_descramble(const type8 *in, type8 *out, type32 size, type32 number);

/*
 * One loader per kind of original media.
 *
 * name_matches: whether a file name could belong to this kind.
 * load, identify: as ms_load_original() and ms_identify_original(), but
 * they return -1, leaving err alone, when path (a file or a folder) holds
 * nothing of this kind, so that the next loader gets a try.
 */
struct ms_loader
{
	int (*name_matches)(const char *path);
	int (*load)(const char *path, struct ms_loaded_game *game,
		char *err, size_t err_size);
	int (*identify)(const char *path, char *ifid, size_t ifid_size,
		char *game_path, size_t game_path_size, const char **title);
};

extern const struct ms_loader ms_loader_mw;
extern const struct ms_loader ms_loader_mw_amiga;
extern const struct ms_loader ms_loader_msdos;
extern const struct ms_loader ms_loader_c64;
extern const struct ms_loader ms_loader_cpc;
extern const struct ms_loader ms_loader_atari8;
extern const struct ms_loader ms_loader_apple2;
extern const struct ms_loader ms_loader_archimedes;
extern const struct ms_loader ms_loader_amiga;

#endif
