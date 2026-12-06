/* quill.c  Treaty of Babel module for Quill files
 * 2006 By Tor Andersson from UnQuill,
 * UnQuill is copyright 1996-2002 by John Elliott.
 * GPL license.
 *
 *      CPC .SNA (used by CPCEMU)  and  Commodore  .S64	(used  by
 *      VICE).	spconv	(1)  can be used to convert many Spectrum
 *      snapshot formats to .SNA; I'm not aware of equivalent  CPC
 *      or C64 tools. Note that spconv v1.08 or later is needed to
 *      convert the most recent format of .Z80 snapshots.
 *
 * This file depends on treaty_builder.h
 */

#define FORMAT quill
#define HOME_PAGE "http://ifarchive.org/if-archive/programming/quill/"
#define FORMAT_EXT ".quill,.sna,.s64,.z80,.t64,.d64,.tzx,.tap,.mgt,.trd,.cdt,.dsk"
#define NO_METADATA
#define NO_COVER

#include "treaty_builder.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "md5.h"
#include "../terps/decompressz80/decompressz80.h"
#include "../terps/unquill/c64find.h"
#include "../terps/unquill/cpcfind.h"
#include "../terps/unquill/zxfind.h"

/* Unpacking a C64 program runs its unpacker on an emulated 6502, which can
 * take a quarter of a second, and babel claims a file again for every
 * selector it is asked: the format, then the IFID, which asks again. The
 * last answer is kept, for the file whose MD5 it was, in each thread, as
 * Spatterlight identifies files on more than one. */
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define QUILL_THREAD_LOCAL _Thread_local
#else
#define QUILL_THREAD_LOCAL __thread
#endif

static QUILL_THREAD_LOCAL struct {
    int valid, is_quill;
    int32 extent;
    md5_byte_t digest[16];
} c64_last;

static int c64_is_quill(const unsigned char *file, int32 extent)
{
    md5_state_t state;
    md5_byte_t digest[16];

    md5_init(&state);
    md5_append(&state, file, extent);
    md5_finish(&state, digest);
    if (c64_last.valid && c64_last.extent == extent &&
	!memcmp(c64_last.digest, digest, 16))
	return c64_last.is_quill;
    c64_last.is_quill = c64_file_has_quill(file, (size_t)extent);
    c64_last.extent = extent;
    memcpy(c64_last.digest, digest, 16);
    c64_last.valid = 1;
    return c64_last.is_quill;
}

/* Whether the file holds a Quill game UnQuill plays, found as UnQuill
 * finds it (zxfind.c, cpcfind.c, c64find.c). The format is told by the
 * file's contents, as Babel is not given its name. */
static int32 claim_story_file(void *storyvp, int32 extent)
{
    const unsigned char *file = storyvp;
    size_t len = (size_t)extent;

    if (extent < 20)
	return INVALID_STORY_FILE_RV;

    /* A Spectrum or CPC tape (a .cdt is a TZX file too), or a CPC or +3
     * disk. */
    if (!memcmp(file, "ZXTape!\x1a", 8) || !memcmp(file, "MV - CPC", 8)
	|| !memcmp(file, "EXTENDED", 8))
	return zx_file_has_quill(file, len) || cpc_file_has_quill(file, len)
	    ? VALID_STORY_FILE_RV : INVALID_STORY_FILE_RV;

    /* A C64 .t64 tape or .d64 disk holds a crunched program; the Quill
     * database only appears once it is unpacked. */
    if (((extent >= 96 && !memcmp(file, "C64", 3)) ||
	 extent == 174848 || extent == 175531 ||
	 extent == 196608 || extent == 197376) &&
	c64_is_quill(file, extent))
	return VALID_STORY_FILE_RV;

    /* A CPCEMU or VICE snapshot, the database where the runner keeps it. */
    if (!memcmp(file, "MV - SNA", 8))
	return extent >= 0x1C00 + 0xA500
	    ? VALID_STORY_FILE_RV : INVALID_STORY_FILE_RV;
    if (!memcmp(file, "VICE Snapshot File\032", 19))
	return extent >= 0x874 + 0xA500
	    ? VALID_STORY_FILE_RV : INVALID_STORY_FILE_RV;

    /* A Spectrum .tap, .mgt or .trd, or a .sna. */
    if (zx_file_has_quill(file, len))
	return VALID_STORY_FILE_RV;

    /* A .z80, which has no signature to tell it by. */
    {
	size_t n = len;
	unsigned char *ram = DecompressZ80(file, &n);
	unsigned char *mem = ram ? calloc(1, 0x10000) : NULL;
	int ok = 0;

	if (mem)
	{
	    memcpy(mem + 0x4000, ram, 0xC000);
	    ok = zx_image_has_quill(mem);
	}
	free(mem);
	free(ram);
	if (ok)
	    return VALID_STORY_FILE_RV;
    }
    return INVALID_STORY_FILE_RV;
}

static int32 get_story_file_IFID(void *storyvp, int32 extent, char *output, int32 output_extent)
{
    ASSERT_OUTPUT_SIZE(7);
    if (claim_story_file(storyvp, extent) == VALID_STORY_FILE_RV)
    {
	memcpy(output, "QUILL-", sizeof("QUILL-"));
	return INCOMPLETE_REPLY_RV;
    }
    return INVALID_STORY_FILE_RV;
}
