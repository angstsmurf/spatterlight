/*
 * ms_bytes.h -- numbers as bytes, and comparing names, for the
 * loaders and the disk readers. The disk readers don't include
 * loader_internal.h, so these live here for both. Also the header of the
 * .mag story file, which the loaders write and the emulator and the Glk
 * front end read.
 */

#ifndef MAGNETIC_MS_BYTES_H
#define MAGNETIC_MS_BYTES_H

#include <stddef.h>

#include "defs.h"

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

static inline void put_le16(type8 *p, type32 v)
{
	p[0] = (type8)v;
	p[1] = (type8)(v >> 8);
}

static inline void put_le32(type8 *p, type32 v)
{
	put_le16(p, v);
	put_le16(p + 2, v >> 16);
}

static inline void put_be16(type8 *p, type32 v)
{
	p[0] = (type8)(v >> 8);
	p[1] = (type8)v;
}

static inline void put_be32(type8 *p, type32 v)
{
	p[0] = (type8)(v >> 24);
	p[1] = (type8)(v >> 16);
	p[2] = (type8)(v >> 8);
	p[3] = (type8)v;
}

/* A four-letter magic, such as "MaSc", as be32() reads it. */
#define MS_FOURCC(a, b, c, d) \
	((type32)(a) << 24 | (type32)(b) << 16 | (type32)(c) << 8 | (type32)(d))
#define MS_MAGIC_MAG MS_FOURCC('M', 'a', 'S', 'c')

/* The 42-byte header of a .mag story file: "MaSc", the size of the file,
   the size of the header (42), the version at byte 13, then the sizes in
   bytes of the code, the two string sections and the dictionary. decode
   is where the decoding table starts in the strings, undo_size how much of
   the code changes during play, and undo_pc the offset in the
   code, not in the file, at which the game saves its undo state, or 0; the
   last two together tell the games apart. */
enum { MS_MAG_HEADER_SIZE = 42 };

struct ms_mag_header
{
	type8 version;
	type32 total, code, string1, string2, dict, decode, undo_size, undo_pc;
};

/* Reads the header at p into h. Returns 1 if it starts with "MaSc" and
   gives its size as 42, 0 if not (when h is filled in all the same). */
static inline int ms_read_mag_header(const type8 *p, struct ms_mag_header *h)
{
	h->total = be32(p + 4);
	h->version = p[13];
	h->code = be32(p + 14);
	h->string1 = be32(p + 18);
	h->string2 = be32(p + 22);
	h->dict = be32(p + 26);
	h->decode = be32(p + 30);
	h->undo_size = be32(p + 34);
	h->undo_pc = be32(p + 38);
	return be32(p) == MS_MAGIC_MAG && be32(p + 8) == MS_MAG_HEADER_SIZE;
}

static inline void ms_put_mag_header(type8 *p, const struct ms_mag_header *h)
{
	int i;

	for (i = 0; i < MS_MAG_HEADER_SIZE; i++)
		p[i] = 0;
	put_be32(p + 0, MS_MAGIC_MAG);
	put_be32(p + 4, h->total);
	put_be32(p + 8, MS_MAG_HEADER_SIZE);
	p[13] = h->version;
	put_be32(p + 14, h->code);
	put_be32(p + 18, h->string1);
	put_be32(p + 22, h->string2);
	put_be32(p + 26, h->dict);
	put_be32(p + 30, h->decode);
	put_be32(p + 34, h->undo_size);
	put_be32(p + 38, h->undo_pc);
}

/* Whether the a_length bytes at a and the b_length bytes at b are the same
   name, ignoring the case of the ASCII letters. (The Amiga file systems
   fold more than that; amiga_disk.c has its own.) */
static inline int ms_same_name(const void *a, size_t a_length,
	const void *b, size_t b_length)
{
	const type8 *x = a, *y = b;
	size_t i;

	if (a_length != b_length)
		return 0;
	for (i = 0; i < a_length; i++)
	{
		type8 c = x[i], d = y[i];

		if (c >= 'A' && c <= 'Z')
			c += 'a' - 'A';
		if (d >= 'A' && d <= 'Z')
			d += 'a' - 'A';
		if (c != d)
			return 0;
	}
	return 1;
}

#endif
