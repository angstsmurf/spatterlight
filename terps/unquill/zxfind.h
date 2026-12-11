/* zxfind.h: finding a Quill database in Spectrum memory, tapes and disks.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef ZXFIND_H
#define ZXFIND_H

#include <stddef.h>
#include <stdint.h>

/* --- Spectrum system variables -------------------------------------------- */

#define ZX_CHARS  23606		/* 0x5C36: the font's address, less 256 */
#define ZX_VARS   23627		/* 0x5C4B: where BASIC's variables start */
#define ZX_PROG   23635		/* 0x5C53: where the BASIC program starts */
#define ZX_UDG    23675		/* 0x5C7B: the user-defined graphics */
#define ZX_ATTR_P 23693		/* 0x5C8D: the permanent colours */

/* Point CHARS in the 64K `img` at `chars`. */
void zx_set_chars(uint8_t *img, unsigned chars);

/* --- The database --------------------------------------------------------- */

/* Whether the 12 bytes at p are the Quill database signature: the game's
 * starting colours. */
int zx_signature(const uint8_t *p);

/* Whether a signature is anywhere in the `len` bytes at p. */
int zx_holds_signature(const uint8_t *p, size_t len);

/* The address of the Quill signature in the Spectrum memory `mem`, a whole
 * 64K image, from 0x5C00 up, or 0. */
uint16_t zx_find_signature(const uint8_t *mem);

/* Whether the colours at `sig` in the 64K `mem` are PAW's runner's, not
 * the Quill's: they are followed by the start and end of its fonts. */
int zx_is_paw(const uint8_t *mem, unsigned sig);

/* Whether the 64K `mem` holds a Quill database, not a PAW one, that fits
 * the RAM from 0x5C00 as zx_db_fits() checks. */
int zx_image_has_quill(const uint8_t *mem);

/* Whether a Quill database is self-consistent when the buffer `buf`
 * (`len` bytes, its signature at offset `sigoff`) is at address `base`,
 * read with the early (late 0) or the later (late 1) header. */
int zx_quill_consistent(const uint8_t *buf, size_t len, size_t sigoff,
			unsigned base, int late);

/* Whether it is so with either header. */
int zx_db_fits(const uint8_t *buf, size_t len, size_t sigoff, unsigned base);

/* How many of the location, object and message texts start just after
 * another's end, the database being placed as zx_quill_consistent() takes
 * it, which it must have passed. */
int zx_text_starts(const uint8_t *buf, size_t len, size_t sigoff,
		   unsigned base, int late);

/* Copy `len` bytes to `at` in a 64K image, cut at its top. */
void img_put(uint8_t *img, unsigned at, const uint8_t *data, size_t len);

/* --- Tapes ---------------------------------------------------------------- */

/* A data block of a .tzx (or a CPC's .cdt): 0x10 standard, 0x11 turbo or
 * 0x14 pure data. `params` is what comes after the id (a turbo block's
 * timings: pilot, sync 1, sync 2, zero and one bit pulses, in T states). */
struct tzx_block
{
    uint8_t id;
    const uint8_t *params, *data;
    size_t dlen;
};

/* The next data block of the TZX file `raw` from *pos, which is left past
 * it; the other blocks are passed over. Returns 0 at the end, or at a
 * block it does not know or one that runs past the end. */
int tzx_next(const uint8_t *raw, size_t len, size_t *pos, struct tzx_block *b);

/* The next data block of a .tap (`tap` 1) or .tzx tape from *pos, which is
 * left past it. Returns 0 at the end of the tape, or at a block it does
 * not know. */
int zx_tape_block(const uint8_t *raw, size_t filelen, int tap, size_t *pos,
		  const uint8_t **data, size_t *dlen);

/* Whether a block is a standard tape header. */
int zx_tape_header(const uint8_t *data, size_t dlen);

/* A walk over a tape's blocks, which knows each data block's header. */
struct zx_tape_walk
{
    const uint8_t *raw;
    size_t len, pos;
    int tap;
    int prog;		/* PROGRAM headers so far: the program, from 1 */
    int type;		/* the header's type (0 PROGRAM, 3 CODE), or -1 */
    uint16_t addr;	/* its load address (param 1) */
    size_t vars;	/* a PROGRAM's length without variables (param 2) */
    const uint8_t *data;	/* the block, from its flag byte */
    size_t dlen;
    const uint8_t *payload;	/* a data block without flag and checksum */
    size_t paylen;
};

enum
{
    ZX_TAPE_END,	/* no more blocks */
    ZX_TAPE_SHORT,	/* a block of less than two bytes */
    ZX_TAPE_HEADER,	/* a standard header: type, addr, vars */
    ZX_TAPE_DATA	/* any other block; type and addr are its header's */
};

/* Start a walk over the .tap (`tap` 1) or .tzx tape `raw`. */
void zx_tape_walk_begin(struct zx_tape_walk *w, const uint8_t *raw,
			size_t len, int tap);

/* The next block, one of the ZX_TAPE_ kinds. */
int zx_tape_next(struct zx_tape_walk *w);

/* Where The Quill's own "save database" puts a game's source, for loading
 * back into the editor; "save adventure" saves from 25000 or so. */
#define QUILL_EDITOR_DB 26931

/* The most LOAD ... CODEs of a BASIC loader that are noted. */
#define ZX_LOADS_MAX 16

/* How often a BASIC program (len bytes, its variables from vars) says
 * LOAD ... CODE; want[] gets the address of each LOAD ... CODE or SCREEN$,
 * -1 where it gives none, and *nwant how many. */
int zx_basic_code_loads(const uint8_t *prog, size_t len, size_t vars,
			long *want, int *nwant);

/* The POKEs of CHARS (ZX_CHARS and the byte after) a BASIC program makes: chars[0] the
 * low byte, chars[1] the high, each left alone if it makes none. */
void zx_basic_chars(const uint8_t *prog, size_t len, size_t vars,
		    int chars[2]);

/* Whether CHARS as `chars` would point at a font in the 64K `img`. */
int zx_font_fits(const uint8_t *img, unsigned chars);

/* The font that machine code in the `len` bytes at `code` points CHARS
 * at, if one is there in the 64K `img`, else 0. */
unsigned zx_code_chars(const uint8_t *code, size_t len, const uint8_t *img);

/* Point CHARS in `img` at the font its code would, unless it is at one. */
void zx_image_chars(uint8_t *img);

/* Set CHARS in a snapshot that has the ROM's, as the BASIC loader still
 * in it would, if that points at a font. */
void zx_snapshot_chars(uint8_t *img);

/* The most parts a tape or disk is taken to hold. */
#define ZX_TAPE_PARTS_MAX 16

/* The parts of a tape, each a program that loads a database unlike those
 * before it: start[] gets the number of each part's program, from 1, up
 * to ZX_TAPE_PARTS_MAX of them. Returns how many there are. */
int zx_tape_parts(const uint8_t *raw, size_t filelen, int tap, int *start);

/* What a tape holds besides the game: its parts, and the first block the
 * size of a screen (in the tape's own bytes), or NULL. */
struct zx_tape_game
{
    int parts;
    const uint8_t *screen;
};

/* Put together in the 64K `img` the memory a Spectrum holds once the tape
 * `raw` (`tap`: a .tap) has loaded part `part` (see zxfind.c). Returns 1
 * if that holds a database, 0 if not, -1 if out of memory. */
int zx_tape_image(const uint8_t *raw, size_t len, int tap, int part,
		  uint8_t *img, struct zx_tape_game *game);

/* Place headerless code blocks, `codelen` bytes, in the 64K `img` where
 * the database in them fits. Returns 0 if it fits nowhere. */
int zx_place_code(uint8_t *img, const uint8_t *codebuf, size_t codelen);

/* A block a loader's machine code reads with the ROM's LD-BYTES. */
struct zx_stub { uint16_t addr, len; };
#define ZX_STUBS_MAX 8

/* The LD-BYTES calls in a loader, up to ZX_STUBS_MAX. Returns how many. */
int zx_loader_stubs(const uint8_t *p, size_t len, struct zx_stub *stub);

/* The block a loader inverts before it runs it (LD HL,addr; LD BC,length;
 * a CPL loop), if any. Returns 1 if there is one. */
int zx_loader_inverts(const uint8_t *p, size_t len, struct zx_stub *block);

/* Undo the packer some tapes' CODE blocks unpack themselves with, the
 * block at `at`, `n` bytes, in the 64K `img`. Returns 1 if it did. */
int zx_unpack(uint8_t *img, unsigned at, size_t n);

/* Undo Lumpsoft's protection in the 64K `img`, if it is there. */
void zx_lumpsoft(uint8_t *img);

/* --- Disks ---------------------------------------------------------------- */

/* Unpack a headerless Multiface 3 save into the 64K `img`. Returns 1 if it
 * is one and a database fits in it. */
int zx_mf3_unpack(uint8_t *img, const uint8_t *data, size_t len);

struct cpm_volume;

/* If directory entry `n` of the +3 disk `vol` is NAME1 of Zenobi's 128K
 * build (see zxfind.c), put the 48K the game sees in `img` (64K) and
 * return 1, else 0. */
int zx_z128_image(const struct cpm_volume *vol, int n, uint8_t *img);

/* An MGT (+D, DISCiPLE) disk image: its size, and its directory. */
#define MGT_SIZE	(80 * 2 * 10 * 512)
#define MGT_ENTRIES	80
#define MGT_SNAP48	5
#define MGT_SCREEN	7
#define MGT_RAM		0xC000

/* Directory entry `n` of an MGT image. */
const uint8_t *zx_mgt_entry(const uint8_t *raw, int n);

/* Read the first `len` bytes of the file of directory entry `n` into `out`.
 * Returns 0 if the entry's sectors do not hold that much. */
int zx_mgt_file(const uint8_t *raw, int n, uint8_t *out, size_t len);

/* TR-DOS disk images: tracks of 16 sectors of 256 bytes, a catalogue of
 * 128 entries in the first eight sectors. */
#define TRD_SECTOR	256
#define TRD_ENTRIES	128

/* Build in `img` (64K) what a TR-DOS disk image's BASIC boot reads with
 * the ROM and unpacks (CDINEUSU.TRD; see zxfind.c). Returns 1 if it
 * recognised the boot and its unpacker, else 0. */
int trd_boot_image(const uint8_t *raw, size_t len, uint8_t *img);

/* Put the CODE files of a TR-DOS disk image in the 64K `img` where they
 * load, or failing that what its BASIC boot reads. Returns where the
 * database's signature is, if one fits there, else 0. */
uint16_t zx_trd_image(const uint8_t *raw, size_t len, uint8_t *img);

/* Whether a file of a +3 disk holds a game, put in the cleared 64K `img`:
 * `n` bytes of it read, of `size`. With `data` NULL, whether `img` (from
 * zx_z128_image) does. */
int zx_plus3_file(uint8_t *img, const uint8_t *data, size_t n, size_t size);

/* A 48K .sna: a 27-byte header and the RAM from 0x4000. */
#define ZX_SNA_HEADER	27
#define ZX_SNA_SIZE	(ZX_SNA_HEADER + 0xC000)

/* Whether a Spectrum .tzx or .tap tape, +3 .dsk, .mgt or .trd disk or
 * .sna snapshot holds a Quill game that UnQuill plays, not a PAW one. A
 * .z80 is left to the caller, to decode and hand to zx_image_has_quill. */
int zx_file_has_quill(const uint8_t *file, size_t len);

#endif
