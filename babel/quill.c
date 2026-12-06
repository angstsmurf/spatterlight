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
#include "../terps/unquill/c64find.h"
#include "../terps/unquill/cpcfind.h"
#include "../terps/unquill/zxfind.h"

enum { ARCH_SPECTRUM = 'S', ARCH_CPC = 'C', ARCH_C64 = '6' };

/* Decode one Z80-snapshot memory block (ED ED run-length encoding) from
 * in[0..inlen) into out[0..outsize), zero-padding any shortfall. Same decoder
 * as babel's level9 module, faithful to Paul David Doherty's l9cut. */
static void z80_decode_block(const unsigned char *in, int32 inlen,
                             unsigned char *out, int32 outsize)
{
    int32 x = 0, y = 0;
    while (x < inlen && y < outsize) {
        if (in[x] != 237) { out[y++] = in[x]; x++; }
        else if (x+1 >= inlen) { out[y++] = in[x]; x++; }
        else if (in[x+1] != 237) {
            out[y++] = 237;
            if (y < outsize) out[y++] = in[x+1];
            x += 2;
        } else {
            if (x+3 >= inlen) break;
            int count = in[x+2];
            unsigned char val = in[x+3];
            while (count-- > 0 && y < outsize) out[y++] = val;
            x += 4;
        }
    }
    while (y < outsize) out[y++] = 0;
}

/* For a v2/v3 Z80 snapshot, walk the page list starting at `pos` and decode the
 * 16K page whose page-type byte equals `wanted` into out[0..16384). */
static int z80_find_page(const unsigned char *sf, int32 extent, int32 pos,
                         int wanted, unsigned char *out)
{
    while (pos + 3 <= extent) {
        int32 len = sf[pos] | (sf[pos+1] << 8);
        int type = sf[pos+2];
        int32 data = pos + 3;
        if (type == wanted) {
            if (len == 0xffff) {
                int32 n = extent - data; if (n > 16384) n = 16384;
                if (n > 0) memcpy(out, sf+data, n);
            } else {
                int32 n = len; if (n > extent - data) n = extent - data;
                z80_decode_block(sf+data, n, out, 16384);
            }
            return 1;
        }
        if (len == 0xffff) len = 16384;
        pos = data + len;
    }
    return 0;
}

/* If 'sf' is a Z80 Spectrum snapshot, rebuild the visible 48K memory image
 * (0x4000-0xffff) into a freshly malloc'd 49152-byte buffer so the Quill
 * colour-table scan can see through Z80 compression. Returns NULL when the
 * buffer is not a recognisable Z80 snapshot. Mirrors babel's level9 module. */
static unsigned char *z80_to_image(const unsigned char *sf, int32 extent, int32 *out_len)
{
    unsigned char *img;
    if (extent < 34) return NULL;

    if ((sf[6] | (sf[7] << 8)) != 0) {
        /* v1.45: a single 48K block follows the 30-byte header */
        int flags = sf[12];
        if (flags == 255) flags = 1;
        if ((img = malloc(49152)) == NULL) return NULL;
        if (flags & 0x20) {
            /* compressed up to the trailing 00 ED ED 00 end marker */
            int32 inlen = extent - 34;
            if (inlen < 0) { free(img); return NULL; }
            z80_decode_block(sf+30, inlen, img, 49152);
        } else {
            int32 inlen = extent - 30;
            if (inlen > 49152) inlen = 49152;
            memcpy(img, sf+30, inlen);
            if (inlen < 49152) memset(img+inlen, 0, 49152-inlen);
        }
        *out_len = 49152;
        return img;
    }

    /* v2/v3: extra header length distinguishes the sub-version */
    {
        int xhlen = sf[30] | (sf[31] << 8);
        int32 seekseed;
        int firsttype, pages[3], k;
        if (xhlen == 23) seekseed = 55;                 /* v2.01 */
        else if (xhlen == 54 || xhlen == 55) seekseed = 86; /* v3.0x */
        else return NULL;
        if (seekseed + 3 > extent) return NULL;
        firsttype = sf[seekseed+2];
        if (firsttype == 4) {       /* 48K snapshot: pages 5-1-2 */
            pages[0]=8; pages[1]=4; pages[2]=5;
        } else if (firsttype == 3) {/* 128K snapshot: banks 5-2-0 */
            pages[0]=8; pages[1]=5; pages[2]=3;
        } else return NULL;
        if ((img = malloc(49152)) == NULL) return NULL;
        memset(img, 0, 49152);
        for (k = 0; k < 3; k++)
            z80_find_page(sf, extent, seekseed, pages[k], img + k*16384);
        *out_len = 49152;
        return img;
    }
}

/* Gilsoft's Professional Adventure Writer (PAW), the Quill's successor, shares
 * the Quill-style colour-control byte run that the scans here key on, so a PAW
 * image can be misclaimed as Quill (and then crashes UnQuill, which only reads
 * Quill databases). A PAW *development* snapshot carries the PAW editor's menu
 * text verbatim, and these phrases are unique to PAW: the Quill has no adverbs
 * and no high/low-priority condition tables. (Shipped PAW games tokenise their
 * text and carry no such plain marker, so this only rejects editor snapshots
 * like "A Shadow on Glass".) Scanning for any one of these is enough; they
 * never occur in a genuine Quill game. */
static int buffer_is_paw(const unsigned char *buf, int32 extent)
{
    static const char *const markers[] = {
        "priority condition",   /* "High/Low priority conditions" */
        "EDIT ADVERBS",
    };
    size_t m;
    for (m = 0; m < sizeof markers / sizeof markers[0]; m++) {
        int32 ml = (int32)strlen(markers[m]);
        int32 i;
        for (i = 0; i + ml <= extent; i++)
            if (buf[i] == (unsigned char)markers[m][0] &&
                !memcmp(buf + i, markers[m], ml))
                return 1;
    }
    return 0;
}

/* A genuine Quill database, located 13 bytes after the colour-definition table,
 * holds six core table pointers — responses, process, objects, locations,
 * messages and connections, at zxptr+4,+6,+8,+10,+12,+14 — and none of them can
 * be null (every Quill game has all six tables). Some non-Quill snapshots match
 * the loose colour-table pattern by coincidence but yield a "header" with null
 * core pointers, and UnQuill then crashes following them ("Invalid address").
 * Reject those. `buf` maps Spectrum address `a` to buf[a - base]; the six words
 * are non-null pointers in both the early and later Quill database formats, so
 * this check is independent of which the game uses. */
static int quill_header_plausible(const unsigned char *buf, int32 buflen,
                                  int32 base, int32 zxptr)
{
    int off;
    for (off = 4; off <= 14; off += 2) {
        int32 i = zxptr + off - base;
        if (i < 0 || i + 1 >= buflen)
            return 0;
        if ((buf[i] | (buf[i+1] << 8)) == 0)
            return 0;
    }
    return 1;
}

/* Whether the 12 bytes at p are the Quill colour-definition table: the
 * Spectrum's control codes INK, PAPER, FLASH, BRIGHT, INVERSE and OVER (0x10
 * to 0x15), each followed by a value the Spectrum accepts, as UnQuill's
 * zx_signature() checks. A table that only counts upwards through those
 * numbers (0x10 0x10 0x11 0x11 ...) is no Quill game's: Pripad II, Bukapao,
 * Ayforia Kingdom and Mrazik '88 have one. */
static int sig_at(const unsigned char *p)
{
    int k;

    for (k = 0; k < 6; k++)
        if (p[2 * k] != 0x10 + k)
            return 0;
    return p[1] <= 9 && p[3] <= 9
           && (p[5] <= 1 || p[5] == 8) && (p[7] <= 1 || p[7] == 8)
           && p[9] <= 1 && p[11] <= 1;
}

/* Whether the colour table at `sig` is PAW's: its runner has the colours
 * too, followed by the start and end of its fonts, 0x944E and one or more
 * 0x300-byte fonts on (UnQuill's find_database tells them apart so). */
static int sig_is_paw(const unsigned char *sig, int32 avail)
{
    unsigned start, end;

    if (avail < 23)
        return 0;
    start = sig[19] | (sig[20] << 8);
    end = sig[21] | (sig[22] << 8);
    return start == 0x944E && end > start && (end - start) % 0x300 == 0;
}

/* Scan a decoded 48K Spectrum image (base address 0x4000) for the Quill
 * colour-definition table, then confirm a plausible database header follows
 * (skipping coincidental colour-table matches). */
static int z80_image_is_quill(const unsigned char *img, int32 len)
{
    int n;
    for (n = 0x5C00; n < 0xFFF5; n++) {
        int o = n - 0x4000;
        if (o + 10 >= len) break;
        if (o + 11 < len && sig_at(img + o) &&
            quill_header_plausible(img, len, 0x4000, n + 13))
            return 1;
    }
    return 0;
}

/* Whether a block's data holds the Quill colour-definition table: 1 if it
 * does, 0 if not, and -1 if it holds PAW's, which makes the tape a PAW
 * game's whatever else it holds. */
static int block_is_quill(const unsigned char *data, int32 dlen)
{
    int32 n;
    int found = 0;

    for (n = 0; n + 11 < dlen; n++)
        if (sig_at(data + n))
        {
            if (sig_is_paw(data + n, dlen - n))
                return -1;
            found = 1;
        }
    return found;
}

/* Walk a TZX tape image and scan every standard/turbo speed data block for the
 * Quill colour-definition table. Commercial loaders often use non-standard flag
 * bytes (e.g. 0xC7) rather than the ROM standard 0xFF, so we scan all block
 * content. Metadata blocks are skipped by their known sizes. */
static int tzx_is_quill(const unsigned char *sf, int32 extent)
{
    int32 pos = 10; /* skip 10-byte TZX header */
    int found = 0;

    while (pos < extent) {
        int id = sf[pos++];
        int32 dlen = 0;
        const unsigned char *data = NULL;

        switch (id) {
        case 0x10: /* Standard Speed Data Block */
            if (pos + 4 > extent) return 0;
            dlen = sf[pos+2] | (sf[pos+3] << 8);
            data = sf + pos + 4;
            pos += 4 + dlen;
            break;
        case 0x11: /* Turbo Speed Data Block */
            if (pos + 18 > extent) return 0;
            dlen = sf[pos+15] | (sf[pos+16] << 8) | (sf[pos+17] << 16);
            data = sf + pos + 18;
            pos += 18 + dlen;
            break;
        case 0x20: pos += 2;                       continue;
        case 0x21: if (pos < extent) pos += 1 + sf[pos]; continue;
        case 0x22:                                 continue;
        case 0x24: pos += 2;                       continue;
        case 0x25:                                 continue;
        case 0x2A: pos += 4;                       continue;
        case 0x2B: pos += 5;                       continue;
        case 0x30: if (pos < extent) pos += 1 + sf[pos]; continue;
        case 0x31: if (pos + 1 < extent) pos += 2 + sf[pos+1]; continue;
        case 0x32: if (pos + 1 < extent) { int32 l = sf[pos] | (sf[pos+1]<<8); pos += 2 + l; } continue;
        case 0x33: if (pos < extent) pos += 1 + sf[pos] * 3; continue;
        case 0x35:
            if (pos + 20 <= extent) {
                uint32 l = sf[pos+16] | (sf[pos+17]<<8) | (sf[pos+18]<<16) | ((uint32)sf[pos+19]<<24);
                if (l > (uint32)(extent - pos - 20)) return 0;
                pos += 20 + l;
            }
            continue;
        case 0x12: pos += 4;                       continue;
        case 0x13: if (pos < extent) pos += 1 + 2 * sf[pos]; continue;
        case 0x14: /* Pure Data Block */
            if (pos + 10 > extent) return 0;
            dlen = sf[pos+7] | (sf[pos+8] << 8) | (sf[pos+9] << 16);
            data = sf + pos + 10;
            pos += 10 + dlen;
            break;
        default: return 0;
        }

        if (pos > extent || dlen < 2 || !data) { continue; }

        if (dlen >= 12) {
            int q = block_is_quill(data, dlen);

            if (q < 0)
                return 0;
            if (q)
                found = 1;
        }
    }
    return found;
}

/* A Spectrum .tap tape image: the blocks of a TZX file without the block
 * ids, each a 16-bit length and then that many bytes (flag, data,
 * checksum). It has no signature, so the blocks must cover the file
 * exactly before their data is scanned as tzx_is_quill scans a TZX's. */
static int tap_is_quill(const unsigned char *sf, int32 extent)
{
    int32 pos = 0;
    int found = 0;

    while (pos + 2 <= extent) {
        int32 len = sf[pos] | (sf[pos+1] << 8);

        if (len < 2 || pos + 2 + len > extent)
            return 0;
        pos += 2 + len;
    }
    if (pos != extent)
        return 0;
    for (pos = 0; pos < extent; pos += 2 + (sf[pos] | (sf[pos+1] << 8))) {
        int32 len = sf[pos] | (sf[pos+1] << 8);
        int q = len >= 12 ? block_is_quill(sf + pos + 2, len) : 0;

        if (q < 0 || (q && buffer_is_paw(sf + pos + 2, len)))
            return 0;
        if (q)
            found = 1;
    }
    return found;
}

/* An MGT (+D) disk image: Zenobi's Quill games are on them as 48K snapshots.
 * The directory is the first four tracks of side 0, two 256-byte entries to a
 * sector; the image holds the two sides' tracks of ten sectors in turn. A
 * file's sectors each end with the track (bit 7: side 1) and sector of the
 * next. */
static int mgt_is_quill(const unsigned char *sf)
{
    unsigned char *img;
    int n, found = 0;

    if ((img = malloc(49152)) == NULL) return 0;
    for (n = 0; n < 80 && !found; n++) {
        const unsigned char *e = sf + (n / 20) * 10240 + (n % 20) * 256;
        int track = e[13], sector = e[14], count = e[11] << 8 | e[12];
        int32 at = 0;

        if ((e[0] & 0x3F) != 5)     /* a 48K snapshot */
            continue;
        for (; count && at < 49152; count--) {
            const unsigned char *s;
            int32 take = 49152 - at < 510 ? 49152 - at : 510;

            if ((track & 0x7F) >= 80 || sector < 1 || sector > 10)
                break;
            s = sf + ((track & 0x7F) * 2 + (track >> 7)) * 5120
                + (sector - 1) * 512;
            memcpy(img + at, s, take);
            at += take;
            track = s[510];
            sector = s[511];
        }
        found = at == 49152 && z80_image_is_quill(img, at);
    }
    free(img);
    return found;
}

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

static int32 claim_story_file(void *storyvp, int32 extent)
{
    char *zxmemory = storyvp;
    int mem_base;          /* Minimum address loaded from snapshot     */
    int mem_size;          /* Size of memory loaded from snapshot      */
//    int mem_offset;        /* Load address of snapshot in physical RAM */
//    int zxptr;
    int n, seekpos;
    int found;
//    int dbver = 0;
    int arch;

#define zmem(addr) ( \
     (addr < mem_base || \
      (arch != ARCH_SPECTRUM && \
       (addr >= (mem_base + mem_size)))) ? -1 : zxmemory[addr - mem_base] )

     arch       = ARCH_SPECTRUM;
     seekpos    = 0x1C1B;	/* Number of bytes to skip in the file */
     mem_base   = 0x5C00;	/* First address loaded */
     mem_size   = 0xA400;	/* Number of bytes to load from it */
//     mem_offset = 0x3FE5;	/* Load address of snapshot in host system memory */

     if (extent < 20)
	 return INVALID_STORY_FILE_RV;

     /* TZX tape image: walk the block list and scan CODE data block payloads
      * for the Quill colour-definition table. A CPC tape (.cdt) is a TZX
      * file too, searched as UnQuill searches it. */
     if (extent >= 10 && !memcmp(zxmemory, "ZXTape!\x1a", 8))
         return tzx_is_quill((const unsigned char *)zxmemory, extent) ||
                cpc_file_has_quill((const unsigned char *)zxmemory, (size_t)extent)
                ? VALID_STORY_FILE_RV : INVALID_STORY_FILE_RV;

     /* A Spectrum .tap tape image: its blocks, which cover the file. */
     if (tap_is_quill((const unsigned char *)zxmemory, extent))
	 return VALID_STORY_FILE_RV;

     /* A CPC .dsk disk image, its files and then its sectors searched as
      * UnQuill searches them. */
     if ((!memcmp(zxmemory, "MV - CPC", 8) ||
	  !memcmp(zxmemory, "EXTENDED", 8)) &&
	 cpc_file_has_quill((const unsigned char *)zxmemory, (size_t)extent))
	 return VALID_STORY_FILE_RV;

     if (extent == 819200 &&
	 mgt_is_quill((const unsigned char *)zxmemory))
	 return VALID_STORY_FILE_RV;

     /* A TR-DOS disk whose BASIC boot reads and unpacks the game. */
     if (extent >= 9 * 256 && (unsigned char)zxmemory[8 * 256 + 0xE7] == 0x10)
     {
	 unsigned char *img = calloc(0x10000, 1);
	 int ok = img && trd_boot_image((const unsigned char *)zxmemory,
					(size_t)extent, img) &&
		  block_is_quill(img + 0x5C00, 0xA400) > 0;
	 free(img);
	 if (ok)
	     return VALID_STORY_FILE_RV;
     }

     /* A C64 .t64 tape or .d64 disk holds a crunched program; the Quill
      * database only appears once it is unpacked. */
     if (((extent >= 96 && !memcmp(zxmemory, "C64", 3)) ||
	  extent == 174848 || extent == 175531 ||
	  extent == 196608 || extent == 197376) &&
	 c64_is_quill((const unsigned char *)zxmemory, extent))
	 return VALID_STORY_FILE_RV;

     /* A compressed .z80 snapshot won't expose the Quill colour table in its
      * raw bytes (and is usually shorter than the .SNA length check below), so
      * decode the 48K image and scan that. */
     {
	 int32 dlen = 0;
	 unsigned char *img = z80_to_image((const unsigned char *)zxmemory, extent, &dlen);
	 if (img)
	 {
	     /* A PAW development snapshot can carry the Quill colour-table
	      * pattern by coincidence, and a PAW game its runner's; reject
	      * them before claiming it as Quill. */
	     int paw = buffer_is_paw(img, dlen) || block_is_quill(img, dlen) < 0;
	     int ok = !paw && z80_image_is_quill(img, dlen);
	     free(img);
	     if (paw)
		 return INVALID_STORY_FILE_RV;
	     if (ok)
		 return VALID_STORY_FILE_RV;
	 }
     }

     if (!memcmp(zxmemory + 0, "MV - SNA", 9))
     {
	 arch = ARCH_CPC;
	 seekpos    = 0x1C00;
	 mem_base   = 0x1B00;
	 mem_size   = 0xA500;
//	 mem_offset = -0x100;
//	 dbver = 10;	/* CPC engine is equivalent to the "later" Spectrum one. */
     }
     
     if (!memcmp(zxmemory, "VICE Snapshot File\032", 19))
     {
	 arch = ARCH_C64;
	 seekpos    =  0x874;
	 mem_base   =  0x800;
	 mem_size   = 0xA500;
//	 mem_offset =  -0x74;
//	 dbver = 5;	/* C64 engine is between the two Spectrum ones. */
     }
     
     if (extent < seekpos + mem_size)
	 return INVALID_STORY_FILE_RV;

     /* An uncompressed PAW snapshot exposes the editor text directly, and a
      * PAW game its runner's colour table; reject either before the (loose)
      * colour-table scan can misclaim it as Quill. */
     if (arch == ARCH_SPECTRUM &&
	 (buffer_is_paw((const unsigned char *)zxmemory, extent) ||
	  block_is_quill((const unsigned char *)zxmemory, extent) < 0))
	 return INVALID_STORY_FILE_RV;

     found = 0;
     
     switch (arch)
     {
	 case ARCH_SPECTRUM:
	     
	     /* I could _probably_ assume that the Spectrum database is 
	     * always at one location for "early" and another for "late"
	     * games. But this method is safer. */
	     
	     for (n = 0x5C00; n < 0xFFF5; n++)
	     {
		 if (n + 11 - mem_base < extent &&
		     sig_at((const unsigned char *)zxmemory + (n - mem_base)) &&
		     quill_header_plausible((const unsigned char *)zxmemory,
					    extent, mem_base, n + 13))
		 {
		     found = 1;
//		     zxptr = n + 13;
		     break;
		 }
	     }
	     break;
	     
	 case ARCH_CPC: 
	     found = 1;
//	     zxptr = 0x1BD1;	/* From guesswork: CPC Quill files always seem to start at 0x1BD1 */
	     break;
	     
	 case ARCH_C64: 
	     found = 1;
//	     zxptr = 0x804;	/* From guesswork: C64 Quill files always seem to start at 0x804 */
	     break;
     }
     
     if (found)
	 return VALID_STORY_FILE_RV;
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
