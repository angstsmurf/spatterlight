/* c64find.h: finding a Quill database in a C64 program, tape or disk.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef C64FIND_H
#define C64FIND_H

#include <stddef.h>
#include <stdint.h>

/* Where the C64 runner has the database: its header's first byte, as
 * find_database() gives it (the header is one byte longer than an early
 * Spectrum's). The loaders lay each game down so it is there. */
#define C64_DB		0x804

/* Unpack a C64 program (`len` bytes, its 2-byte load address in front) and
 * search it for a Quill database. Returns the 64K image holding it, which
 * the caller frees, with *shift the amount that puts the database at
 * C64_DB and *moved the offset of a page the game moves down to 0x800, or
 * -1. Returns NULL if no database turns up. */
uint8_t *c64_find_quill(const uint8_t *prg, long len, long *shift,
			long *moved);

/* Whether c64_find_quill() would find a database in the program. It stops
 * at the first image that holds one, so unpacks no further than it must. */
int c64_has_quill(const uint8_t *prg, long len);

/* The directory entries of a .T64 tape image that c64_t64_program() may be
 * asked for. At least 1, as some images give no count, or 0 if the file is
 * too short to hold one. */
int c64_t64_entries(const uint8_t *raw, long filelen);

/* The program of entry n (from 0) of a .T64 tape image, rebuilt as a .PRG:
 * its load address in front. The caller frees it. NULL if the entry is
 * empty or its file record is bad. */
uint8_t *c64_t64_program(const uint8_t *raw, long filelen, int n,
			 long *prglen);

/* Whether a .T64 tape image or a 35- or 40-track .D64 disk image holds a
 * Quill game that UnQuill plays: any program on the tape or the disk. */
int c64_file_has_quill(const uint8_t *file, size_t len);

#endif
