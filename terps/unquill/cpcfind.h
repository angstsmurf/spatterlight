/* cpcfind.h: finding a Quill database on an Amstrad CPC tape or disk.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef CPCFIND_H
#define CPCFIND_H

#include <stddef.h>
#include <stdint.h>

/* Every CPC database is at this address. */
#define CPC_DB 0x1BD1

/* Whether a Quill database is self-consistent when the buffer `buf`
 * (`len` bytes, its signature at offset `sigoff`) is at address `base`,
 * read with the early (late 0) or the later (late 1) header. */
int zx_quill_consistent(const uint8_t *buf, size_t len, size_t sigoff,
			unsigned base, int late);

/* Whether the CPC RAM image `img` (64K) has a database at CPC_DB. */
int cpc_db_fits(const uint8_t *img);

/* Whether the runner in `buf` sets a pen's ink with one operand (the pen
 * being 1): Wolfman's. The others' INK takes the pen and the colour. */
int cpc_has_ink_pen(const uint8_t *buf, size_t len);

/* Whether the 128 bytes at h are an AMSDOS file header. */
int amsdos_header(const uint8_t *h);

/* Copy `len` bytes to `at` in a 64K image, cut at its top. */
void img_put(uint8_t *img, unsigned at, const uint8_t *data, size_t len);

/* Called with each 64K CPC image found with a database at CPC_DB. Returns
 * nonzero to stop the search there. */
typedef int (*cpc_found_fn)(void *ctx, const uint8_t *img);

/* Called with a disk's file that is no AMSDOS binary file: `data` holds
 * the `n` bytes read, of a file of `size`, and `img` is a cleared 64K
 * image to use. Returns nonzero if the file holds a game. If `data` is
 * NULL, `img` already holds the Spectrum memory several files of a +3 disk
 * make (Zenobi's 128K build: see cpcfind.c), to be checked for a game. */
typedef int (*cpc_other_fn)(void *ctx, uint8_t *img, const uint8_t *data,
			    size_t n, size_t size);

/* Search a .cdt tape image for CPC games, calling `found` with each.
 * Returns how many times it was called, or -1 if this is no TZX file. */
int cpc_cdt_find(const uint8_t *raw, size_t len, cpc_found_fn found,
		 void *ctx);

/* Search a CPC or +3 .dsk disk image's files for games: an AMSDOS binary
 * file is tried as a CPC game, and any other file is handed to `other`
 * (which may be NULL). If none holds a game and it is a CPC disk, its
 * sectors are searched. Returns the games found, or -1 if this is no disk
 * image. */
int cpc_dsk_find(const uint8_t *raw, size_t len, cpc_found_fn found,
		 cpc_other_fn other, void *ctx);

/* Whether a .cdt tape or .dsk disk image holds a CPC Quill game that
 * UnQuill plays. */
int cpc_file_has_quill(const uint8_t *file, size_t len);

/* Build in `img` (64K) what a TR-DOS disk image's BASIC boot reads with
 * the ROM and unpacks (CDINEUSU.TRD; see cpcfind.c). Returns 1 if it
 * recognised the boot and its unpacker, else 0. */
int trd_boot_image(const uint8_t *raw, size_t len, uint8_t *img);

#endif
