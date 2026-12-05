/* load.c: reading a game file into zxmemory.
 *
 * The .sna, .z80, .tzx, .T64 and .D64 loaders, the Quill signature scan, the
 * test for an early database layout, and the Spectrum loading screen.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include "unquill.h"
#include <sys/stat.h>
#include <strings.h>

#include "decompressz80.h"
#include "zx_title.h"   /* shared ZX loading-screen title renderer */

/* The C64 programs on .T64 tapes and .D64 disks are unpacked and searched
 * in c64find.c; c64diskimage reads the disks. */
#include "../c64diskimage/c64diskimage.h"
#include "c64find.h"

#include "../common_utils/dsk_image.h"

#include "load.h"

/* A ZX Spectrum loading screen (SCREEN$) is a 6912-byte dump of the display
 * file: 6144 bytes of bitmap followed by 768 bytes of colour attributes (one
 * byte per 8x8 cell). When we load a .z80 snapshot we keep a copy here so it
 * can be shown as a title image before the game starts. NULL when absent.
 * The format geometry (ZX_SCREEN_SIZE, ZX_BITMAP_SIZE, ZX_SCREEN_WIDTH/HEIGHT,
 * ZX_SCREEN_COLS) and the decode helpers come from decompressz80.h. */
static uchar *zxloadscreen = NULL;

/* The most parts a tape or disk is taken to hold. */
#define TAPE_PARTS_MAX 16

/* Of a tape or disk with several parts, say which one this is. */
static void tell_part(void)
{
    if (tape_parts > 1)
	glk_printf("[This is part %d of the %d on the %s. \"#part\" and a number"
		   " starts another.]\n",
		   tape_part, tape_parts, parts_medium);
}

/* The whole game file, which the caller frees; `kind` names its format for
 * the error message. */
static uchar *read_whole_file(const char *kind, long *len)
{
    struct stat st;
    uchar *raw;

    if (fstat(fileno(infile), &st) != 0)
	die("Cannot read %s file '%s'.", kind, inname);
    raw = malloc(st.st_size ? (size_t)st.st_size : 1);
    if (!raw || fread(raw, (size_t)st.st_size, 1, infile) != 1)
	die("Cannot read %s file '%s'.", kind, inname);
    *len = (long)st.st_size;
    return raw;
}

/* Load a .z80 snapshot (the common Spectrum emulator format, which the
 * plain .SNA reader below cannot handle because it is usually compressed).
 * We decompress the whole 48K image with the shared decompressz80 library
 * and copy the part the Quill engine cares about (0x5C00 upwards) into
 * zxmemory, exactly as the .SNA path does. */
static void load_z80(void)
{
    long filelen;
    uchar *raw = read_whole_file(".z80", &filelen);
    uchar *uncompressed;
    size_t len;

    len = (size_t)filelen;
    uncompressed = DecompressZ80(raw, &len);
    free(raw);

    /* DecompressZ80 returns the RAM image starting at 0x4000 (0xC000 bytes
     * for a 48K snapshot, more for 128K). We need everything from 0x5C00. */
    if (!uncompressed || len < (size_t)((mem_base - 0x4000) + mem_size))
    {
	free(uncompressed);
	die("'%s' is not a usable Spectrum .z80 snapshot.", inname);
    }

    memcpy(zxmemory, uncompressed + (mem_base - 0x4000), mem_size);

    /* Keep the SCREEN$ (display file at 0x4000, i.e. the first 6912 bytes of
     * the decompressed image) so it can be shown as a loading-screen title. */
    zxloadscreen = malloc(ZX_SCREEN_SIZE);
    if (zxloadscreen)
	memcpy(zxloadscreen, uncompressed, ZX_SCREEN_SIZE);

    free(uncompressed);

    glk_put_string(".z80 snapshot loaded.\n");
}

/* --- ZX Spectrum loading-screen (SCREEN$) display ----------------------- *
 * The scaled/centred drawing and the slow reveal live in the shared ZXTitle
 * renderer (zx_title.h); here we just set up the window, hand it the captured
 * SCREEN$ with unquill's palette, and tear the window down afterward. */

/* If a usable loading screen was captured from the snapshot, show it in a
 * graphics window and wait for a keypress before starting the game. Replaces
 * mainwin for the duration and opens a fresh text window afterwards. */
void show_zx_loadscreen(void)
{
    winid_t zx_gw, keywin;
    int slow = 0;

    if (!zxloadscreen)
	return;
#ifdef SPATTERLIGHT
    if (!gli_enable_graphics)
    {
	free(zxloadscreen);
	zxloadscreen = NULL;
	return;
    }
#endif
    if (!glk_gestalt(gestalt_Graphics, 0) || ZXScreenIsBlackOnWhite(zxloadscreen))
    {
	free(zxloadscreen);
	zxloadscreen = NULL;
	return;
    }

    if (mainwin)
    {
	glk_window_close(mainwin, NULL);
	mainwin = NULL;
    }

    zx_gw = glk_window_open(0, 0, 0, wintype_Graphics, 0);
    if (zx_gw)
    {
	glk_window_set_background_color(zx_gw, 0x000000);
	glk_window_clear(zx_gw);

	/* Graphics windows can take key input directly on some libraries;
	 * otherwise borrow a one-line text window below for the keypress. */
	if (glk_gestalt(gestalt_GraphicsCharInput, 0))
	{
	    keywin = zx_gw;
	}
	else
	{
	    keywin = glk_window_open(zx_gw, winmethod_Below | winmethod_Fixed, 1,
				     wintype_TextBuffer, 0);
	    if (!keywin)
		keywin = zx_gw;
	}

#ifdef SPATTERLIGHT
	/* Revealed slowly only when both slow drawing and delays are on */
	slow = gli_slowdraw && gli_sa_delays;
#endif
	/* unquill uses the authentic ZX RGB palette and sits the picture a
	 * little above centre (vcentre divisor 3); a NULL order reveals it
	 * linearly, top to bottom, as a real Spectrum loaded from tape. */
	ZXTitle title = { zx_gw, ZXPalette, 3, 0, 0, 0 };
	ZXTitleShow(&title, zxloadscreen, keywin, slow, NULL, 0);

	if (keywin != zx_gw)
	    glk_window_close(keywin, NULL);
	glk_window_close(zx_gw, NULL);
	zx_gw = NULL;
    }

    /* Back to a fresh text window for the game itself. */
    mainwin = glk_window_open(0, 0, 0, wintype_TextBuffer, 0);
    if (!mainwin)
    {
	fprintf(stderr, "could not create glk window!\n");
	exit(1);
    }
    glk_set_window(mainwin);

    free(zxloadscreen);
    zxloadscreen = NULL;
}

/* --- C64 .T64 (crunched Quill tape image) loading ---------------------- *
 * A .T64 holds crunched, self-extracting C64 programs. c64find.c unpacks
 * one with the shared unp64 library and finds the Quill database; here the image is shifted so its header sits at 0x804 (where the
 * running C64 Quill engine keeps it, and where our C64 reader expects it).
 * The decompressed image's pointer tables already contain final runtime
 * addresses, so the game's own startup copy-up is reproduced by the shift. */

/* Unpack a C64 program (`len` bytes, its 2-byte load address in front)
 * and, if a Quill database turns up in it, lay it down as C64 memory with
 * the database at 0x804. Returns 0, changing nothing, if none does. */
static int c64_load_prg(const uchar *prg, long len)
{
    long addr, shift, moved;
    uchar *img = c64_find_quill(prg, len, &shift, &moved);

    if (!img)
	return 0;

    /* Lay the image down as C64 memory, shifted so the database is at 0x804. */
    arch     = ARCH_C64;
    mem_base = 0;
    mem_size = 0xFFFF;   /* mem_size is 16-bit; covers all RAM we touch (<0xD000) */
    dbver    = 5;
    memset(zxmemory, 0, sizeof(zxmemory));
    for (addr = 0x800; addr < 0x10000; addr++)
    {
	long si = addr - shift;
	if (si >= 0 && si < 0x10000)
	    zxmemory[addr] = img[si];
    }
    if (moved >= 0)
	memcpy(zxmemory + 0x800, img + moved, 0x100);
    free(img);
    return 1;
}

/* A tape or disk may hold a game in parts (Bugsy, Wolfman) or several
 * games (Time and Space): each database is a part, and tape_part is the one
 * played. */

/* Of a database's header, the counts and the addresses of the tables. Two
 * copies of one part have it alike (King Kong Quest, whose copies differ in
 * a byte further on); two parts don't. */
#define DB_HEADER_LEN	26

struct parts
{
    uchar headers[TAPE_PARTS_MAX][DB_HEADER_LEN];
    uchar *img;		/* the memory of the part to play */
    int wanted, found;
    uchar arch;		/* and the machine it is for */
    char ink_pen;	/* its runner's INK, on the CPC (cpc_ink_pen) */
    char runner_inks;	/* and where its inks start (cpc_runner_inks) */
    ushort mem_base, mem_size;
};

static void parts_begin(struct parts *p)
{
    p->img = malloc(sizeof(zxmemory));
    if (!p->img)
	die("Out of memory loading '%s'.", inname);
    p->wanted = tape_part < 1 ? 1 : tape_part;
    p->found = 0;
}

/* Count the game now in zxmemory, whose database header is at `header` in
 * it, as a part if it has not been seen before. Returns 1 if it is the one
 * to play, as far as is known: the first, until the wanted one turns up. */
static int parts_add(struct parts *p, size_t header)
{
    int k;

    if (p->found >= TAPE_PARTS_MAX || header > sizeof(zxmemory) - DB_HEADER_LEN)
	return 0;
    for (k = 0; k < p->found; k++)
	if (!memcmp(p->headers[k], zxmemory + header, DB_HEADER_LEN))
	    return 0;	/* a copy */
    memcpy(p->headers[p->found], zxmemory + header, DB_HEADER_LEN);
    if (++p->found != 1 && p->found != p->wanted)
	return 0;
    memcpy(p->img, zxmemory, sizeof(zxmemory));
    p->arch = arch;
    p->ink_pen = cpc_ink_pen;
    p->runner_inks = cpc_runner_inks;
    p->mem_base = mem_base;
    p->mem_size = mem_size;
    return 1;
}

/* Lay down the part to play, if there is any. */
static void parts_end(struct parts *p, const char *medium)
{
    if (p->found)
    {
	memcpy(zxmemory, p->img, sizeof(zxmemory));
	arch = p->arch;
	cpc_ink_pen = p->ink_pen;
	cpc_runner_inks = p->runner_inks;
	mem_base = p->mem_base;
	mem_size = p->mem_size;
	tape_parts = p->found;
	tape_part = p->wanted > p->found ? 1 : p->wanted;
	parts_medium = medium;
    }
    free(p->img);
}

/* The C64 database's header. */
#define C64_HEADER	0x804

/* Count the program `prg` (which may be NULL) as a part if it holds a
 * database. Returns 1 if it is the one to play, as parts_add() does. */
static int c64_add_part(struct parts *p, const uchar *prg, long len)
{
    return prg && c64_load_prg(prg, len) && parts_add(p, C64_HEADER);
}

/* Each program on the tape is unpacked and searched. */
static void load_t64(void)
{
    long filelen;
    uchar *raw = read_whole_file(".t64", &filelen);
    struct parts parts;
    int count, i, programs = 0;

    if (filelen < 96 || memcmp(raw, "C64", 3) != 0)
	die("'%s' is not a C64 .t64 tape image.", inname);

    parts_begin(&parts);
    count = c64_t64_entries(raw, filelen);
    for (i = 0; i < count; i++)
    {
	long prglen;
	uchar *prg = c64_t64_program(raw, filelen, i, &prglen);

	programs += prg != NULL;
	c64_add_part(&parts, prg, prg ? prglen : 0);
	free(prg);
    }
    free(raw);
    parts_end(&parts, "tape");
    if (!programs)
	die("Bad file record in '%s'.", inname);
    if (!parts.found)
	die("No C64 Quill database found in '%s'.", inname);
    fprintf(stderr, ".t64 C64 Quill game loaded.\n");
    tell_part();
}

/* --- C64 .D64 (1541 disk image) loading -------------------------------- *
 * c64diskimage reads the disk. Each PRG file, in the order of the
 * directory, is unpacked and searched as a program on a .T64 is. Some
 * disks keep the database as the Quill saved it, loaded at 0x800 by a
 * loader of their own (Aussie Adventure, Staff of Power). */

/* A file name from the directory, made printable. PETSCII: shifted capitals
 * as capitals; codes some loaders put in front of a name to tell files
 * apart are left out. */
static void petscii_name(char *name)
{
    char *p = name, *q = name;

    for (; *p; p++)
    {
	uchar c = (uchar)*p;
	if (c >= 0xC1 && c <= 0xDA)
	    c -= 0x80;
	if (c >= 0x20 && c < 0x7F)
	    *q++ = (char)c;
    }
    *q = 0;
}

static void load_d64(void)
{
    long filelen;
    uchar *raw = read_whole_file(".d64", &filelen);
    DiskImage *di = di_create_from_data(raw, (size_t)filelen);
    struct parts parts;
    char **names;
    int count, i, k, taken = 0;

    if (!di)
	die("'%s' is not a C64 disk image.", inname);
    parts_begin(&parts);
    names = di_get_all_file_names(di, &count);
    for (i = 0; i < count; i++)
    {
	size_t len;
	int type;
	uchar *prg = di_read_file_number(di, i, &len, &type);

	if (c64_add_part(&parts, type == 2 ? prg : NULL, (long)len))
	    taken = i;
	free(prg);
    }
    parts_end(&parts, "disk");
    for (i = 0; parts.found && i < count; i++)
    {
	/* Time Thief's text wedge: its files for the part (wedge.c) */
	size_t len;
	int type;
	uchar *prg;
	char name[32];

	snprintf(name, sizeof name, "%s", names[i]);
	petscii_name(name);
	if (strncmp(name, "TEXT.", 5) && strncmp(name, "DATA.", 5)
	    && strncmp(name, "POINTERS.", 9) && strncmp(name, "ADVWEDGE.", 9))
	    continue;
	prg = di_read_file_number(di, i, &len, &type);
	if (type == 2)
	    wedge_file(name, tape_part, prg, (long)len);
	free(prg);
    }
    if (parts.found)
    {
	petscii_name(names[taken]);
	fprintf(stderr, ".d64 C64 Quill game loaded from \"%s\".\n",
		names[taken]);
    }
    for (k = 0; k < count; k++)
	free(names[k]);
    free(names);
    di_free(di);
    free(raw);
    if (!parts.found)
	die("No C64 Quill database found in '%s'.", inname);
    tell_part();
}

/* Whether the 12 bytes at p are the Quill database signature: the game's
 * starting colours, as the Spectrum's control codes INK, PAPER, FLASH,
 * BRIGHT, INVERSE and OVER (0x10 to 0x15), each followed by its value. The
 * values must be ones the Spectrum accepts, so that a table that only counts
 * upwards through those numbers is not taken for one: A Shadow on Glass, a
 * Graphic Adventure Creator game, has 0x10 0x10 0x11 0x11 ... */
static int zx_signature(const uchar *p)
{
    int k;

    for (k = 0; k < 6; k++)
	if (p[2 * k] != 0x10 + k)
	    return 0;
    return p[1] <= 9 && p[3] <= 9	/* INK, PAPER: 0-9 */
	   && (p[5] <= 1 || p[5] == 8)	/* FLASH, BRIGHT: 0, 1 or 8 */
	   && (p[7] <= 1 || p[7] == 8)
	   && p[9] <= 1 && p[11] <= 1;	/* INVERSE, OVER: 0 or 1 */
}

/* The address of the Quill signature in Spectrum memory from 0x5C00 up, or
 * 0. `mem` holds the memory from address `base`: 0 for a whole 64K image,
 * mem_base for zxmemory. */
static ushort find_signature(const uchar *mem, ushort base)
{
    ushort n, at;
    for (n = 0x5C00; n < 0xFFF5; n++)
	if (zx_signature(mem + (n - base)))
	    return n;
    /* None: the early runner prints the colours with LD BC,12; LD DE,sig;
     * CALL. Bajke's Slovenian release has longer system messages than its
     * Croatian one, and they run over the colours up to the header's extra
     * byte; the runner still points there (0x6775), and so does this. */
    for (n = 0x5C00; n < 0x7000; n++)
    {
	const uchar *p = mem + (n - base);

	if (p[0] != 0x01 || p[1] != 0x0C || p[2] != 0x00 || p[3] != 0x11 || p[6] != 0xCD)
	    continue;
	at = (ushort)(p[4] | p[5] << 8);
	if (at > n && at < 0xFF00)
	    return at;
    }
    return 0;
}

/* Test whether a Quill database is self-consistent when the buffer 'buf'
 * (length 'len', signature at byte offset 'sigoff') is loaded at absolute
 * address 'base', interpreted with the early (late=0) or later (late=1) header
 * layout. The header stores absolute addresses for its tables, so only the
 * correct base makes every table pointer -- and every word-sized entry within
 * the location, object, message and connection tables -- fall inside the loaded
 * image. Returns 1 when all those pointers are in range. */
static int zx_quill_consistent(const uchar *buf, size_t len, size_t sigoff,
			       unsigned base, int late)
{
    unsigned end = base + (unsigned)len;
    size_t   zp  = sigoff + 13 + (late ? 1 : 0);   /* buffer offset of zxptr */
    unsigned nobj, nloc, nmsg, i;
    unsigned resptab, proctab, objtab, loctab, msgtab, conntab, vocab;

#define W16(o)   ((unsigned)buf[(o)] | ((unsigned)buf[(o)+1] << 8))
#define INIMG(a) ((unsigned)(a) >= base && (unsigned)(a) < end)

    if (sigoff + 34 >= len) return 0;              /* header must fit in buffer */

    nobj = buf[sigoff + 14];
    nloc = buf[sigoff + 15];
    nmsg = buf[sigoff + 16];
    if (!nobj || !nloc || !nmsg) return 0;

    resptab = W16(zp + 4);
    proctab = W16(zp + 6);
    objtab  = W16(zp + 8);
    loctab  = W16(zp + 10);
    msgtab  = W16(zp + 12);
    conntab = W16(zp + 14 + (late ? 2 : 0));
    vocab   = late ? W16(zp + 18) : W16(zp + 16);

    /* The header pointers, and the full extent of each word-pointer table,
     * must lie within the loaded image. */
    if (!INIMG(resptab) || !INIMG(proctab) || !INIMG(vocab))   return 0;
    if (!INIMG(objtab)  || !INIMG(objtab  + 2*nobj))           return 0;
    if (!INIMG(loctab)  || !INIMG(loctab  + 2*nloc))           return 0;
    if (!INIMG(msgtab)  || !INIMG(msgtab  + 2*nmsg))           return 0;
    if (!INIMG(conntab) || !INIMG(conntab + 2*nloc))           return 0;

    /* Each entry of those tables is itself a pointer into the image. */
    for (i = 0; i < nloc; i++) if (!INIMG(W16(loctab  - base + 2*i))) return 0;
    for (i = 0; i < nobj; i++) if (!INIMG(W16(objtab  - base + 2*i))) return 0;
    for (i = 0; i < nmsg; i++) if (!INIMG(W16(msgtab  - base + 2*i))) return 0;
    for (i = 0; i < nloc; i++) if (!INIMG(W16(conntab - base + 2*i))) return 0;

    return 1;

#undef W16
#undef INIMG
}

/* How many of the location, object and message texts start just after a
 * text's terminator (0x1F, stored complemented) when the database in `buf`
 * is placed at `base`, as zx_quill_consistent() takes it, which it must
 * have passed. */
static int zx_text_starts(const uchar *buf, size_t len, size_t sigoff,
			  unsigned base, int late)
{
    size_t zp = sigoff + 13 + (late ? 1 : 0);
    unsigned count[3], table[3], i, k, at;
    int score = 0;

#define W16(o)   ((unsigned)buf[(o)] | ((unsigned)buf[(o)+1] << 8))
    count[0] = buf[sigoff + 14];	/* objects */
    count[1] = buf[sigoff + 15];	/* locations */
    count[2] = buf[sigoff + 16];	/* messages */
    table[0] = W16(zp + 8);
    table[1] = W16(zp + 10);
    table[2] = W16(zp + 12);
    for (k = 0; k < 3; k++)
	for (i = 0; i < count[k]; i++)
	{
	    at = W16(table[k] - base + 2 * i) - base;
	    if (at > 0 && at < len && buf[at - 1] == 0xFF - 0x1F)
		score++;
	}
#undef W16
    return score;
}

/* Reconstruct a Spectrum RAM image from the code blocks of a custom-loader tape
 * (one whose game data rides in headerless blocks, so the standard-header pass
 * placed nothing). The blocks are concatenated in tape order, then located by
 * trying each base from the top of RAM downward and accepting the first at
 * which the Quill database's own table pointers are self-consistent
 * (zx_quill_consistent). Returns 1 and copies the blocks into the absolute 64K
 * image 'img' on success. */
static int tzx_rebuild_custom(uchar *img, uchar *codebuf, size_t codelen)
{
    size_t   sigoff;
    unsigned base, top, best = 0;
    int      late, best_score = -1;

    if (codelen < 16 || codelen > 0xC000) return 0;  /* must fit RAM at 0x4000+ */

    /* Find the Quill signature within the concatenated code image. */
    for (sigoff = 0; sigoff + 11 < codelen; sigoff++)
	if (zx_signature(codebuf + sigoff))
	    break;
    if (sigoff + 11 >= codelen)
    {
	/* No signature, but a block of the whole 48K is the memory from
	 * 0x4000, where the runner may still point at it (Bajke_Sl.tzx; see
	 * find_signature()). */
	if (codelen != 0xC000)
	    return 0;
	memcpy(img + 0x4000, codebuf, codelen);
	return find_signature(img, 0) != 0;
    }

    /* Of the self-consistent placements, from the highest base that keeps
     * the image inside the 64K address space downward, take the one where
     * most texts start just after another's terminator: COLOSSAL.TAP's block
     * is consistent three bytes too high as well, where the table entries
     * land in the middle of the texts. */
    top = (unsigned)(0x10000 - codelen);
    for (base = top; base >= 0x4000; base--)
	for (late = 1; late >= 0; late--)
	    if (zx_quill_consistent(codebuf, codelen, sigoff, base, late))
	    {
		int score = zx_text_starts(codebuf, codelen, sigoff, base, late);
		if (score > best_score)
		{
		    best_score = score;
		    best = base;
		}
	    }
    if (best_score < 0)
	return 0;
    memcpy(img + best, codebuf, codelen);
    return 1;
}

/* The next data block of a tape from *pos, which is left past it. A .tap
 * holds only the blocks, each len(2) + data; a .tzx has an id before each.
 * Returns 0 at the end of the tape, or at a block it does not know. */
static int tape_block(uchar *raw, size_t filelen, int tap, size_t *pos,
		      uchar **data, size_t *dlen)
{
    size_t p = *pos;

    while (p < filelen)
    {
	uchar id = tap ? 0 : raw[p++];

	switch (id)
	{
	case 0: /* a .tap block */
	    if (p + 2 > filelen) return 0;
	    *dlen = raw[p] | ((size_t)raw[p+1] << 8);
	    *data = raw + p + 2;
	    p += 2 + *dlen;
	    break;
	case 0x10: /* Standard Speed Data Block: pause(2) + len(2) + data */
	    if (p + 4 > filelen) return 0;
	    *dlen = raw[p+2] | ((size_t)raw[p+3] << 8);
	    *data = raw + p + 4;
	    p += 4 + *dlen;
	    break;
	case 0x11: /* Turbo Speed Data Block: 15 params + len(3) + data */
	    if (p + 18 > filelen) return 0;
	    *dlen = raw[p+15] | ((size_t)raw[p+16] << 8) | ((size_t)raw[p+17] << 16);
	    *data = raw + p + 18;
	    p += 18 + *dlen;
	    break;
	case 0x14: /* Pure Data Block: 7 params + len(3) + data */
	    if (p + 10 > filelen) return 0;
	    *dlen = raw[p+7] | ((size_t)raw[p+8] << 8) | ((size_t)raw[p+9] << 16);
	    *data = raw + p + 10;
	    p += 10 + *dlen;
	    /* A byte or two between a header and its block is part of the
	     * loader's signal, not a block (Beatle Quest). */
	    if (*dlen <= 2) continue;
	    break;
	case 0x12: p += 4;                           continue; /* Pure Tone */
	case 0x13: if (p < filelen) p += 1 + 2 * (size_t)raw[p]; continue; /* Pulses */
	case 0x20: p += 2;                           continue; /* Pause */
	case 0x21: if (p < filelen) p += 1 + raw[p]; continue; /* Group Start */
	case 0x22:                                   continue; /* Group End */
	case 0x24: p += 2;                           continue; /* Loop Start */
	case 0x25:                                   continue; /* Loop End */
	case 0x2A: p += 4;                           continue; /* Stop if 48K mode */
	case 0x2B: p += 5;                           continue; /* Set Signal Level */
	case 0x30: if (p < filelen) p += 1 + raw[p]; continue; /* Text Description */
	case 0x31: if (p + 1 < filelen) p += 2 + raw[p+1]; continue; /* Message */
	case 0x32: /* Archive Info: len(2) + data */
	    if (p + 1 < filelen) { size_t l = raw[p] | ((size_t)raw[p+1] << 8); p += 2 + l; }
	    continue;
	case 0x33: /* Hardware Type: count + count*3 bytes */
	    if (p < filelen) p += 1 + (size_t)raw[p] * 3;
	    continue;
	case 0x35: /* Custom Info Block: id(16) + len(4) + data */
	    if (p + 20 <= filelen) {
		size_t l = raw[p+16] | ((size_t)raw[p+17] << 8) |
			   ((size_t)raw[p+18] << 16) | ((size_t)raw[p+19] << 24);
		p += 20 + l;
	    }
	    continue;
	default:
	    return 0; /* unknown block type: stop walking */
	}

	if (p > filelen) return 0;
	*pos = p;
	return 1;
    }
    return 0;
}

/* Whether a block is a standard header: flag 0x00, type(1), name(10),
 * datalen(2), param1/load address(2), param2(2), checksum(1). Some tapes
 * have a stray byte after the checksum (Crystal Quest from Pocket Money),
 * which the ROM does not read. Bajke's game is a headerless block with flag
 * 0 too, the 48K from 0x4000. */
static int tape_header(const uchar *data, size_t dlen)
{
    uchar sum = 0;
    size_t i;

    if (dlen < 19 || data[0] != 0x00)
	return 0;
    if (dlen == 19)
	return 1;
    if (dlen != 20 || data[1] > 3)
	return 0;
    for (i = 0; i < 19; i++)
	sum ^= data[i];
    return sum == 0;
}

/* How often a BASIC program (len bytes, its variables from vars) says
 * LOAD ... CODE. */
static int basic_code_loads(const uchar *prog, size_t len, size_t vars)
{
    size_t at = 0, end, i;
    int n = 0;

    if (vars < len)
	len = vars;
    while (at + 4 <= len)
    {
	int quoted = 0, load = 0;

	end = at + 4 + (prog[at+2] | ((size_t)prog[at+3] << 8));
	if (end > len)
	    end = len;
	for (i = at + 4; i < end; i++)
	{
	    uchar c = prog[i];

	    if (c == '"')
		quoted = !quoted;
	    if (quoted)
		continue;
	    if (c == 0x0E)		/* a number's binary form */
		i += 5;
	    else if (c == 0xEA)		/* REM */
		break;
	    else if (c == 0xEF)		/* LOAD */
		load = 1;
	    else if (c == ':')
		load = 0;
	    else if (c == 0xAF && load)	/* CODE */
	    {
		n++;
		load = 0;
	    }
	}
	at = end;
    }
    return n;
}

static int holds_signature(const uchar *p, size_t len)
{
    size_t i;

    for (i = 0; i + 12 < len; i++)
	if (zx_signature(p + i))
	    return 1;
    return 0;
}

/* Where The Quill's own "save database" puts a game's source, for loading
 * back into the editor; "save adventure" saves from 25000 or so. */
#define QUILL_EDITOR_DB 26931

/* A tape may hold the parts of a game one after another, each with its own
 * BASIC loader: Future Zoo, Magus, Don't Panic. A part starts with each
 * program that loads a database unlike those before it; the same one twice
 * is a safety copy. Programs are numbered from 1. Fills start[] with the
 * program of each part and returns how many there are. */
static int scan_tape_parts(uchar *raw, size_t filelen, int tap, int *start)
{
    const uchar *seen[TAPE_PARTS_MAX];
    size_t seenlen[TAPE_PARTS_MAX], pos = tap ? 0 : 10, dlen;
    uchar *data;
    int prog = 0, header = -1, n = 0, i;
    ushort addr = 0;

    while (tape_block(raw, filelen, tap, &pos, &data, &dlen))
    {
	if (dlen < 2)
	    header = -1;
	else if (tape_header(data, dlen))
	{
	    header = data[1];
	    addr = data[14] | ((ushort)data[15] << 8);
	    if (header == 0)
		prog++;
	}
	else
	{
	    const uchar *p = data + 1;
	    size_t len = dlen - 2;

	    if (header != 0 && n < TAPE_PARTS_MAX
		&& (!n || start[n-1] != prog)
		&& !(header == 3 && addr == QUILL_EDITOR_DB)
		&& holds_signature(p, len))
	    {
		for (i = 0; i < n; i++)
		    if (seenlen[i] == len && !memcmp(seen[i], p, len))
			break;
		if (i == n)
		{
		    seen[n] = p;
		    seenlen[n] = len;
		    start[n++] = prog;
		}
	    }
	    header = -1;
	}
    }
    return n;
}

/* Load a ZX Spectrum .tzx or .tap tape image (`tap`: a .tap, the blocks
 * with no block ids). Standard-loader games carry each CODE
 * block behind a tape header giving its load address; those are copied straight
 * into place, reconstructing the RAM image a real machine would hold after all
 * LOAD "" CODE calls. Custom turbo-loader games (e.g. Bugsy) instead store the
 * game as headerless blocks with a non-standard flag byte and no load address;
 * when the standard pass yields no Quill database, we fall back to
 * tzx_rebuild_custom, which self-locates the concatenated code blocks. A
 * loading screen (a ~6912-byte block) is captured into zxloadscreen.
 *
 * Of a tape with several parts, tape_part is loaded: the tape is read up to
 * the next part's program, so what the earlier parts left in memory is there
 * as it would be after loading them all. */
/* Lumpsoft's protection (The Key to Time, the Sentient tape): the loader
 * at 0xFB00 times the tones that end the tape for a key byte, XORs the
 * 9744 bytes from 0x7D00 with it, and jumps to the runner. That timing is
 * the ROM's and the tape's, so here each key is tried in turn: the one
 * that starts the most texts just after another's end is taken. */
static void zx_lumpsoft(uchar *img)
{
    static const uchar code[] = {	/* LD DE,from; LD BC,count; ... */
	0x11, 0x00, 0x00, 0x01, 0x00, 0x00, 0x1A, 0xAE, 0x12, 0x13, 0x0D,
	0x20, 0xF9, 0x10, 0xF7, 0xC9 };
    static const uchar run[] = { 0xDD, 0xE5, 0xF5, 0xC5, 0xD5, 0xE5,
	0x3E, 0x01, 0xD3, 0xFE };	/* at 0xFB00 */
    unsigned from, len, i, key, sig, best_key = 0;
    int best = 0;
    uchar *copy;

    if (memcmp(img + 0xFB00, run, sizeof run) || img[0xFBB7] != 0x11
	|| memcmp(img + 0xFBB7 + 3, code + 3, 1)
	|| memcmp(img + 0xFBB7 + 6, code + 6, sizeof code - 6))
	return;
    from = img[0xFBB8] | img[0xFBB9] << 8;
    /* The inner loop runs C times first, then 256 times for each of B - 1. */
    len = (img[0xFBBB] ? img[0xFBBB] : 256)
	+ 256 * (unsigned)((img[0xFBBC] ? img[0xFBBC] : 256) - 1);
    if (from < 0x5C00 || from + len > 0xFB00)
	return;
    copy = malloc(len);
    if (!copy)
	return;
    memcpy(copy, img + from, len);
    for (key = 0; key < 256; key++)
    {
	int late, n;

	for (i = 0; i < len; i++)
	    img[from + i] = copy[i] ^ key;
	sig = find_signature(img, 0);
	for (late = 0; sig && late < 2; late++)
	    if (zx_quill_consistent(img, 0x10000, sig, 0, late)
		&& (n = zx_text_starts(img, 0x10000, sig, 0, late)) > best)
	    {
		best = n;
		best_key = key;
	    }
    }
    for (i = 0; i < len; i++)
	img[from + i] = copy[i] ^ best_key;
    free(copy);
}

static void load_zx_tape(int tap)
{
    long filelen;
    uchar *raw = read_whole_file(tap ? ".tap" : ".tzx", &filelen);
    size_t pos;
    int pending_code = 0;     /* preceded by a standard CODE header        */
    int pending_basic = 0;    /* next data block is the BASIC loader        */
    ushort pending_addr = 0;
    uchar *img;               /* absolute 64K Spectrum image we assemble   */
    uchar *codebuf;
    size_t codelen = 0;
    uchar *moved = NULL;      /* a CODE block whose database is not where it loads */
    size_t movedlen = 0;
    size_t parts[16];         /* where each program's blocks start in codebuf */
    int nparts = 0;
    uchar *owner;             /* which program loaded each byte of img, from 1 */
    int curpart = 0;
    int partprog[TAPE_PARTS_MAX], stop = 0;
    size_t partcode = 0;      /* where the wanted part's blocks start */
    size_t loader_vars = 0;   /* length of the loader without variables */
    int loads = 0, ncode = 0; /* LOAD CODEs of the loader, blocks since */
    size_t dbat = 0, dbend = 0; /* where it put the database */
    size_t dlen;
    uchar *data;

    if (!tap && (filelen < 10 || memcmp(raw, "ZXTape!\x1a", 8) != 0))
	die("'%s' is not a ZX Spectrum TZX tape image.", inname);

    arch = ARCH_SPECTRUM;

    img = calloc(0x10000, 1);
    owner = calloc(0x10000, 1);
    /* Worst case the whole file is one code image; +2 guards the W16 reads. */
    codebuf = malloc((size_t)filelen + 2);
    if (!img || !owner || !codebuf) die("Out of memory loading '%s'.", inname);

    pos = tap ? 0 : 10; /* skip 10-byte TZX header */

    tape_parts = scan_tape_parts(raw, (size_t)filelen, tap, partprog);
    if (tape_parts < 1)
	tape_parts = 1;
    if (tape_part < 1 || tape_part > tape_parts)
	tape_part = 1;
    if (tape_part < tape_parts)
	stop = partprog[tape_part];

    while (tape_block(raw, (size_t)filelen, tap, &pos, &data, &dlen))
    {
	if (dlen < 2) { pending_code = 0; pending_basic = 0; continue; }

	if (tape_header(data, dlen))
	{
	    pending_code = pending_basic = 0;
	    if (data[1] == 0x03)                      /* type 3 = CODE    */
	    {
		pending_addr = data[14] | ((ushort)data[15] << 8);
		pending_code = 1;
	    }
	    else if (data[1] == 0x00)                 /* type 0 = PROGRAM */
	    {
		pending_basic = 1;                    /* its data is the loader */
		loader_vars = data[16] | ((size_t)data[17] << 8);
		if (curpart < 255)
		    curpart++;
		if (stop && curpart == stop)
		    break;	/* the next part starts here */
		if (tape_part > 1 && curpart == partprog[tape_part - 1])
		    partcode = codelen;
		loads = ncode = 0;
		dbat = dbend = 0;
		if (nparts < 16 && (!nparts || parts[nparts - 1] != codelen))
		    parts[nparts++] = codelen;
	    }
	}
	else
	{
	    uchar *payload = data + 1;   /* strip leading flag byte */
	    size_t paylen  = dlen - 2;   /* strip trailing checksum */

	    /* Capture the ZX loading screen (a ~6912-byte block; custom loaders
             * pad it slightly, so accept a small surplus). */
	    if (!zxloadscreen && paylen >= ZX_SCREEN_SIZE &&
		paylen <= ZX_SCREEN_SIZE + 0x40)
	    {
		zxloadscreen = malloc(ZX_SCREEN_SIZE);
		if (zxloadscreen)
		    memcpy(zxloadscreen, payload, ZX_SCREEN_SIZE);
	    }

	    if (pending_basic)
		loads = basic_code_loads(payload, paylen,
					 loader_vars);

	    /* The Quill's source database, saved after the game on its tape
	     * though the loader never asks for it (School II, The Envelope):
	     * it would land on top of the game. */
	    if (data[0] == 0xFF && pending_code && loads && ++ncode > loads
		&& pending_addr == QUILL_EDITOR_DB
		&& pending_addr >= dbat && pending_addr < dbend)
		;
	    else if (data[0] == 0xFF && pending_code) /* standard CODE data */
	    {
		size_t n = paylen, sigoff, k;
		if (n > (size_t)(0x10000 - pending_addr))
		    n = (size_t)(0x10000 - pending_addr);

		/* A tape may hold two versions of a game, each with its own
		 * loader: The Curse of Shaleth's alternate #2 has one with
		 * graphics and a shorter text-only one at the same address.
		 * Code from a later program that covers the database another
		 * program loaded clears what that program loaded, so the
		 * shorter version is not left with the longer one's tail. */
		sigoff = find_signature(img, 0);
		if (sigoff && sigoff >= pending_addr && sigoff < pending_addr + n
		    && owner[sigoff] && owner[sigoff] != curpart)
		{
		    uchar old = owner[sigoff];
		    for (k = 0; k < 0x10000; k++)
			if (owner[k] == old)
			    img[k] = owner[k] = 0;
		    moved = NULL;
		}
		memcpy(img + pending_addr, payload, n);
		memset(owner + pending_addr, curpart, n);
		if (holds_signature(payload, n))
		{
		    dbat = pending_addr;
		    dbend = pending_addr + n;
		}

		/* The loader may move it: Bugsy's .tap loads its code at
		 * 0x6057, but its database's pointers fit elsewhere. */
		for (sigoff = 0; sigoff + 12 < n; sigoff++)
		    if (zx_signature(payload + sigoff))
			break;
		if (sigoff + 12 < n && !moved
		    && !zx_quill_consistent(payload, n, sigoff, pending_addr, 1)
		    && !zx_quill_consistent(payload, n, sigoff, pending_addr, 0))
		{
		    moved = payload;
		    movedlen = n;
		}
	    }
	    else if (!pending_basic &&                /* skip the BASIC loader */
		     !(paylen >= ZX_SCREEN_SIZE && paylen <= ZX_SCREEN_SIZE + 0x40))
	    {
		/* A headerless / non-standard data block: stash it as a
                 * candidate piece of a custom-loader code image. */
		memcpy(codebuf + codelen, payload, paylen);
		codelen += paylen;
	    }
	    pending_code = pending_basic = 0;
	}
    }

    free(owner);
    zx_lumpsoft(img);
    /* Standard-loader game? The CODE blocks are already in place. Otherwise
     * rebuild from the gathered custom-loader code blocks. */
    if (moved)
    {
	memset(img, 0, 0x10000);
	if (!tzx_rebuild_custom(img, moved, movedlen))
	    memset(img, 0, 0x10000);
    }
    /* A later part in headerless blocks: its own come first. */
    if (!find_signature(img, 0) && partcode)
	tzx_rebuild_custom(img, codebuf + partcode, codelen - partcode);
    if (!find_signature(img, 0) && !tzx_rebuild_custom(img, codebuf, codelen))
    {
	/* A tape may hold several parts, each a program and its headerless
	 * blocks (Murder Off Miami's side 1): the first part that holds a
	 * database is the game. */
	int i;
	for (i = 0; i < nparts; i++)
	{
	    size_t end = i + 1 < nparts ? parts[i + 1] : codelen;
	    memset(img, 0, 0x10000);
	    if (end > parts[i] &&
		tzx_rebuild_custom(img, codebuf + parts[i], end - parts[i]))
		break;
	}
	if (i < nparts)
	    goto tzx_found;
	free(img);
	free(codebuf);
	free(raw);
	die("No Quill database found in '%s' (unsupported tape loader?).",
	    inname);
    }
tzx_found:

    /* Hand the RAM from 0x5C00 up to the interpreter, as a .sna does. */
    mem_base = 0x5C00;
    mem_size = 0xA400;
    memset(zxmemory, 0, sizeof(zxmemory));
    memcpy(zxmemory, img + mem_base, mem_size);

    free(img);
    free(codebuf);
    free(raw);
    glk_put_string(tap ? ".tap tape image loaded.\n" : ".tzx tape image loaded.\n");
    tell_part();
}

/* Whether a Spectrum database at `zxptr` reads as an early game: its table
 * pointers, and those of every location and message, all in RAM. A later
 * database read this way (its header has one byte more) points outside RAM
 * somewhere, which zmem() would otherwise find only once the game was being
 * played, after Very Big Cave had printed a screen of misread text. */

/* A byte or word of the snapshot, or -1 outside it (where zmem() would
 * stop the game). */
static int probe_byte(long addr)
{
    if (addr < mem_base || addr >= (long)mem_base + mem_size)
	return -1;
    return zxmemory[addr - mem_base];
}

static long probe_word(long addr)
{
    int lo = probe_byte(addr), hi = probe_byte(addr + 1);

    return (lo < 0 || hi < 0) ? -1 : lo + 256L * hi;
}

static int probe_in_ram(long addr)
{
    return addr >= mem_base && probe_byte(addr) >= 0;
}

static int early_layout_fits(ushort zxptr)
{
    long loc, msg;
    int n, i, ends = 0;
    int nloc_ = probe_byte(zxptr + 2), nmsg_ = probe_byte(zxptr + 3);

    if (nloc_ < 0 || nmsg_ < 0)
	return 0;
    for (i = 4; i <= 18; i += 2)
	if (!probe_in_ram(probe_word(zxptr + i)))
	    return 0;
    loc = probe_word(zxptr + 10);
    msg = probe_word(zxptr + 12);
    for (n = 0; n < nloc_; n++)
	if (!probe_in_ram(probe_word(loc + 2 * n)))
	    return 0;
    for (n = 0; n < nmsg_; n++)
	if (!probe_in_ram(probe_word(msg + 2 * n)))
	    return 0;
    /* Pointers into a 48K Spectrum's RAM are no proof: Timetrap's later
     * header, read one byte early, gives tables that point at addresses all
     * above 0x5C00. The texts follow one another, so most of them start just
     * after the 0x1F (stored as 0xE0) that ends the one before. */
    for (n = 1; n < nloc_; n++)
	ends += probe_byte(probe_word(loc + 2 * n) - 1) == 0xE0;
    for (n = 1; n < nmsg_; n++)
	ends += probe_byte(probe_word(msg + 2 * n) - 1) == 0xE0;
    return 2 * ends >= (nloc_ > 0 ? nloc_ - 1 : 0) + (nmsg_ > 0 ? nmsg_ - 1 : 0);
}

/* How many entries of a later Spectrum database's response and process
 * tables (header at `zxptr`) hold a byte that is no action, as dbver numbers
 * them, or -1 if a table runs outside the snapshot. Each entry is verb,
 * noun and a pointer to its conditions (CHANCE..LT take two operands from
 * 13 up, the rest one), 0xFF, its actions, 0xFF. */
static int bad_action_entries(ushort zxptr)
{
    int t, bad = 0, n;
    long e, c, tab;

    for (t = 0; t < 2; t++)
    {
	tab = probe_word(zxptr + 1 + 4 + 2 * t);
	for (e = tab; ; e += 4)
	{
	    n = probe_byte(e);
	    if (n < 0)
		return -1;
	    if (n == 0)
		break;
	    c = probe_word(e + 2);
	    while ((n = probe_byte(c)) != 0xFF)
	    {
		if (n < 0)
		    return -1;
		c += 1 + (n >= 13 ? 2 : 1);
	    }
	    for (c++; (n = probe_byte(c)) != 0xFF; c += 1 + n)
	    {
		if (n < 0)
		    return -1;
		if ((n = act_operands((uchar)n)) < 0)
		{
		    bad++;
		    break;
		}
	    }
	}
    }
    return bad;
}

/* Whether every entry of both tables, as dbver numbers the actions, has only
 * known conditions (0 to 15) and actions, all of it in memory: a stricter
 * test than zx_quill_consistent(), for a database looked for anywhere. */
static int tables_sound(ushort zxptr)
{
    int t, n;
    long e, c;

    for (t = 0; t < 2; t++)
	for (e = probe_word(zxptr + 1 + 4 + 2 * t); ; e += 4)
	{
	    if ((n = probe_byte(e)) < 0)
		return 0;
	    if (n == 0)
		break;
	    for (c = probe_word(e + 2); (n = probe_byte(c)) != 0xFF;
		 c += 1 + (n >= 13 ? 2 : 1))
		if (n < 0 || n > 15)
		    return 0;
	    for (c++; (n = probe_byte(c)) != 0xFF; c += 1 + n)
		if (n < 0 || (n = act_operands((uchar)n)) < 0)
		    return 0;
	}
    return 1;
}

/* Out of every 100 characters of the first locations' texts of a later
 * database, how many a CPC prints as text (expch_cpc): letters and the
 * like, a new line, 0x14, and in a compressed game (its dictionary starting
 * with 0x80) the codes above 164 that stand for words. Code and other data
 * read as a database scores 0 on the tapes tried, the games 46 (Wolfman's
 * disk) to 100. */
static int text_score(ushort zxptr)
{
    int nloc = probe_byte(zxptr + 2), compressed = probe_byte(zxptr + 29) == 0x80;
    long loctab = probe_word(zxptr + 11), a;
    int i, k, c, good = 0, all = 0;

    for (i = 0; i < nloc && i < 10; i++)
	for (a = probe_word(loctab + 2 * i), k = 0; k < 400; k++, all++)
	{
	    if ((c = probe_byte(a + k)) < 0)
		return 0;
	    if ((c = 0xFF - c) == 0)
		break;
	    if ((c >= 0x20 && c < 0x7F) || c == 0x0D || c == 0x14
		|| (compressed && c > 164))
		good++;
	}
    return all < 20 ? 0 : good * 100 / all;
}

/* A later Spectrum database whose actions are numbered as the C64's are,
 * without AUTOG..AUTOR (BEEP is 32, not 36): the text version of Gilsoft's
 * The Hollow. Read as a later game, its LET flag,100 is action 100. */
static void pick_action_numbering(ushort zxptr)
{
    int later, middle;

    later = bad_action_entries(zxptr);
    if (later <= 0)
	return;
    dbver = 5;
    middle = bad_action_entries(zxptr);
    if (middle != 0)
	dbver = 10;
    else
	fprintf(stderr, "Actions numbered as on the C64.\n");
}

/* Every CPC database is at this address; see below. */
#define CPC_DB 0x1BD1

/* Whether buf holds a CPC runner's INK that sets pen 1 only, with one
 * operand: LD E,1; PUSH BC; LD C,A; LD B,A; LD A,E; CALL &BC32 (SCR SET INK),
 * PAPER being the same with LD E,0 (Wolfman, 0x13FB). The other CPC runners
 * read the pen from the database first, LD E,A; INC BC; LD A,(BC) (Sub Sunk,
 * Videoworld, Orb Quest), so their INK has two. */
static int has_ink_pen(const uchar *buf, size_t len)
{
    static const uchar sig[] = { 0x1E, 0x01, 0xC5, 0x4F, 0x47, 0x7B,
				 0xCD, 0x32, 0xBC };
    size_t i;

    for (i = 0; i + sizeof sig <= len; i++)
	if (!memcmp(buf + i, sig, sizeof sig))
	    return 1;
    return 0;
}

/* Whether buf holds a CPC runner that starts with the inks of pens 0-3 from
 * 0x1BCC-0x1BCF, just below the database, and the border from 0x1BD0:
 * LD BC,(0x1BCC); LD B,C; XOR A; CALL &BC32 (SCR SET INK), and so on for
 * pens 1-3 (Sub Sunk's, at 0x1754). Every CPC runner on the tapes and disks
 * does; a few tapes don't hold the runner. */
static int has_runner_inks(const uchar *buf, size_t len)
{
    static const uchar sig[] = { 0xED, 0x4B, 0xCC, 0x1B };
    size_t i;

    for (i = 0; i + sizeof sig <= len; i++)
	if (!memcmp(buf + i, sig, sizeof sig))
	    return 1;
    return 0;
}

/* What the CPC runner in buf, below the database, does with colours. */
static void cpc_runner(const uchar *buf, size_t len)
{
    cpc_ink_pen = (char)has_ink_pen(buf, len);
    cpc_runner_inks = (char)has_runner_inks(buf, len);
}

/* A .sna (Spectrum), CPCEMU (CPC) or VICE (C64) snapshot: memory from a
 * fixed place in the file. The screen and the printer buffer, which hold
 * nothing of the game's, are skipped. */
static void load_snapshot(void)
{
    char snapid[20];
    long seekpos = 0x1C1B;	/* the Spectrum's 0x5C00 in a .sna */

    if (fread(snapid, sizeof(snapid), 1, infile) != 1)
	die("Not in Spectrum, CPC or C64 snapshot format.");

    if (!memcmp(snapid, "MV - SNA", 9))
    {
	arch     = ARCH_CPC;
	seekpos  = 0x1C00;
	mem_base = 0x1B00;
	mem_size = 0xA500;
	dbver    = 10;	/* the CPC engine is the later Spectrum one */
	glk_put_string("CPC snapshot signature found.\n");
    }
    if (!memcmp(snapid, "VICE Snapshot File\032", 19))
    {
	arch     = ARCH_C64;
	seekpos  = 0x874;
	mem_base = 0x800;
	mem_size = 0xA500;
	dbver    = 5;	/* the C64 engine is between the two Spectrum ones */
	glk_put_string("C64 snapshot signature found.\n");
    }
    if (fseek(infile, seekpos, SEEK_SET)
	|| fread(zxmemory, mem_size, 1, infile) != 1)
	die("Cannot read '%s'.", inname);
    if (arch == ARCH_CPC)	/* the runner, from 0 at 0x100 */
    {
	uchar low[CPC_DB];

	if (fseek(infile, 0x100, SEEK_SET) == 0
	    && fread(low, sizeof low, 1, infile) == 1)
	    cpc_runner(low, sizeof low);
    }
}

/* --- Amstrad CPC tapes and disks, and Spectrum +3 disks ------------------ *
 * A CPC game is a binary file the runner loads below its database, which is
 * at 0x1BD1 in every one (the CPCEMU snapshots, and the files on tape and
 * disk: some load at 0x0898, the runner and the database, others at 0x0E48).
 * On a tape or a disk each such file is a part. */

/* Whether the CPC RAM image `img` (64K) has a database at CPC_DB. */
static int cpc_db_fits(const uchar *img)
{
    return zx_quill_consistent(img + 0x1B00, 0xA500, CPC_DB - 13 - 0x1B00,
			       0x1B00, 1);
}

/* Hand a CPC RAM image to the interpreter, as a CPCEMU snapshot does. */
static void cpc_take(const uchar *img)
{
    arch     = ARCH_CPC;
    mem_base = 0x1B00;
    mem_size = 0xA500;
    dbver    = 10;	/* the CPC engine is the later Spectrum one */
    memset(zxmemory, 0, sizeof(zxmemory));
    memcpy(zxmemory, img + mem_base, mem_size);
    cpc_runner(img, CPC_DB);
}

/* Hand a Spectrum RAM image to the interpreter from 0x5C00 up, as a .sna. */
static void zx_take(const uchar *img)
{
    arch     = ARCH_SPECTRUM;
    mem_base = 0x5C00;
    mem_size = 0xA400;
    memset(zxmemory, 0, sizeof(zxmemory));
    memcpy(zxmemory, img + mem_base, mem_size);
}

/* Copy `len` bytes to `at` in a 64K image, cut at its top. */
static void img_put(uchar *img, unsigned at, const uchar *data, size_t len)
{
    if (at >= 0x10000)
	return;
    if (len > 0x10000 - at)
	len = 0x10000 - at;
    memcpy(img + at, data, len);
}

/* Whether the 128 bytes at h are an AMSDOS file header: its first 67 bytes
 * sum to the word at 67. */
static int amsdos_header(const uchar *h)
{
    unsigned sum = 0;
    int i;

    for (i = 0; i < 67; i++)
	sum += h[i];
    return sum && (sum & 0xFFFF) == (unsigned)(h[67] | h[68] << 8);
}

/* A CPC tape (.cdt) is a TZX file of turbo blocks. A file is written in
 * records of up to 2K, each a header block (sync 0x2C: name, record number,
 * last-record flag, type, the record's length and address) and a data block
 * (sync 0x16: the record in 256-byte segments, each followed by a 2-byte
 * CRC). Each binary file's records are put in place in a RAM image; when its
 * last record is in, the image is tried. Each file that holds a database is
 * a part, but for a second copy of one (see parts_add).
 *
 * CRL's Rod Pike tapes load each part with a loader of their own (in the
 * file WOLFMAN n, run at 0xA80C, on Wolfman): 15 to 17 records of 0xA00
 * bytes with no header blocks and sync byte 0x00, put one after the other.
 * Wolfman's go from 0x0E10, the runner starting at 0x0E48; Dracula's parts
 * from 0x0708 and 0x055E. Such a run of records is kept apart, and when it
 * ends it is tried at each address that puts a database at CPC_DB. */
static void cdt_try_run(uchar *img, const uchar *run, unsigned *run_len,
			struct parts *parts)
{
    unsigned at, len;

    for (at = 0; *run_len && at < CPC_DB && at + *run_len > CPC_DB + 0x100;
	 at++)
    {
	len = *run_len < 0x10000u - at ? *run_len : 0x10000u - at;
	memset(img, 0, 0x10000);
	memcpy(img + at, run, len);
	if (cpc_db_fits(img))
	{
	    cpc_take(img);
	    parts_add(parts, CPC_DB - (size_t)mem_base);
	    break;
	}
    }
    *run_len = 0;
}

/* Search the `len` bytes at `flat` (a disk's sectors, or a tape's blocks,
 * one after the other) for a CPC database at every place. Each one found is
 * laid down with what comes before it so that it is at CPC_DB, and counted
 * as a part if its tables hold only known conditions and actions and its
 * locations read as text. */
static void cpc_search_raw(const uchar *flat, size_t len, uchar *img,
			   struct parts *parts)
{
    size_t p, lo = CPC_DB - 0x1B00, n, from;

    for (p = lo; p + 0x200 < len; p++)
    {
	n = len - (p - lo) < 0xA500 ? len - (p - lo) : 0xA500;
	if (!zx_quill_consistent(flat + p - lo, n, CPC_DB - 13 - 0x1B00,
				 0x1B00, 1))
	    continue;
	memset(img, 0, 0x10000);
	from = p > CPC_DB ? p - CPC_DB : 0;	/* offset of what goes in img */
	n = len - from < 0x10000 - (from + CPC_DB - p)
	    ? len - from : 0x10000 - (from + CPC_DB - p);
	memcpy(img + from + CPC_DB - p, flat + from, n);
	cpc_take(img);
	if (tables_sound(CPC_DB) && text_score(CPC_DB) >= 30)
	    parts_add(parts, CPC_DB - (size_t)mem_base);
    }
}

static void load_cdt(void)
{
    long filelen;
    uchar *raw = read_whole_file(".cdt", &filelen);
    uchar *img = calloc(0x10000, 1), *run = malloc(0x10000);
    uchar *all = malloc((size_t)filelen);	/* every data block's data */
    uchar *whole = malloc((size_t)filelen);	/* the same, as it is stored */
    size_t all_len = 0, whole_len = 0;
    size_t pos = 10, end = (size_t)filelen;
    unsigned rec_at = 0, rec_len = 0, run_len = 0;
    int rec_binary = 0, rec_last = 0, have_header = 0;
    struct parts parts;

    if (!img || !run || !all || !whole)
	die("Out of memory loading '%s'.", inname);
    if (filelen < 10 || memcmp(raw, "ZXTape!\x1a", 8) != 0)
	die("'%s' is not a CPC .cdt tape image.", inname);

    parts_begin(&parts);
    while (pos < end)
    {
	uchar id = raw[pos++];
	size_t dlen, skip, i;
	const uchar *data;

	switch (id)
	{
	case 0x10: skip = 4;  if (pos + 4 > end) goto done;
	    dlen = raw[pos + 2] | (size_t)raw[pos + 3] << 8; break;
	case 0x11: skip = 18; if (pos + 18 > end) goto done;
	    dlen = raw[pos + 15] | (size_t)raw[pos + 16] << 8 | (size_t)raw[pos + 17] << 16; break;
	case 0x14: skip = 10; if (pos + 10 > end) goto done;
	    dlen = raw[pos + 7] | (size_t)raw[pos + 8] << 8 | (size_t)raw[pos + 9] << 16; break;
	case 0x12: pos += 4; continue;	/* pure tone */
	case 0x13: if (pos < end) pos += 1 + 2 * (size_t)raw[pos]; continue;	/* pulses */
	case 0x15: if (pos + 8 > end) goto done;	/* direct recording */
	    pos += 8 + (raw[pos + 5] | (size_t)raw[pos + 6] << 8 | (size_t)raw[pos + 7] << 16);
	    continue;
	case 0x20: pos += 2; continue;	/* pause */
	case 0x21: case 0x30: if (pos < end) pos += 1 + raw[pos]; continue;	/* group, text */
	case 0x22: case 0x25: continue;	/* group end, loop end */
	case 0x24: pos += 2; continue;	/* loop start */
	case 0x2A: case 0x2B: case 0x19:	/* stop if 48K, signal level, generalized */
	    if (pos + 4 > end) goto done;
	    pos += 4 + (raw[pos] | (size_t)raw[pos + 1] << 8 | (size_t)raw[pos + 2] << 16
			| (size_t)raw[pos + 3] << 24);
	    continue;
	case 0x31: if (pos + 1 < end) pos += 2 + raw[pos + 1]; continue;	/* message */
	case 0x32: if (pos + 1 < end) pos += 2 + (raw[pos] | (size_t)raw[pos + 1] << 8); continue;
	case 0x33: if (pos < end) pos += 1 + 3 * (size_t)raw[pos]; continue;	/* hardware */
	case 0x35: if (pos + 20 > end) goto done;	/* custom info */
	    pos += 20 + (raw[pos + 16] | (size_t)raw[pos + 17] << 8 | (size_t)raw[pos + 18] << 16
			 | (size_t)raw[pos + 19] << 24);
	    continue;
	case 0x5A: pos += 9; continue;	/* glue */
	default: goto done;
	}
	data = raw + pos + skip;
	pos += skip + dlen;
	if (pos > end || dlen < 1)
	    goto done;
	if (data[0] != 0x2C)
	{
	    for (i = 0; 1 + i * 258 + 256 <= dlen; i++, all_len += 256)
		memcpy(all + all_len, data + 1 + i * 258, 256);
	    memcpy(whole + whole_len, data + 1, dlen - 1);
	    whole_len += dlen - 1;
	}

	if (data[0] == 0x00 && !have_header && dlen > 5)	/* no header */
	{
	    for (i = 0; 1 + i * 258 + 256 <= dlen - 4
			&& run_len + 256 <= 0x10000; i++, run_len += 256)
		memcpy(run + run_len, data + 1 + i * 258, 256);
	    continue;
	}
	if (run_len)
	    cdt_try_run(img, run, &run_len, &parts);

	if (data[0] == 0x2C && dlen >= 65)	/* a record's header */
	{
	    const uchar *h = data + 1;

	    rec_binary = (h[18] & 0x0E) == 2;
	    rec_last = h[17] != 0;
	    rec_len = h[19] | h[20] << 8;
	    rec_at = h[21] | h[22] << 8;
	    if (h[23])	/* a file's first record: a fresh image */
		memset(img, 0, 0x10000);
	    have_header = 1;
	}
	else if (data[0] == 0x16 && have_header)	/* its data */
	{
	    have_header = 0;
	    if (!rec_binary)
		continue;
	    for (i = 0; i * 256 < rec_len && 1 + i * 258 + 256 <= dlen; i++)
		img_put(img, rec_at + i * 256u, data + 1 + i * 258,
			rec_len - i * 256 < 256 ? rec_len - i * 256 : 256);
	    if (rec_last && cpc_db_fits(img))
	    {
		cpc_take(img);
		parts_add(&parts, CPC_DB - (size_t)mem_base);
	    }
	}
    }
done:
    cdt_try_run(img, run, &run_len, &parts);
    if (!parts.found)	/* a loader of its own */
	cpc_search_raw(all, all_len, img, &parts);
    if (!parts.found)	/* one that reads a block whole, without CRCs */
	cpc_search_raw(whole, whole_len, img, &parts);
    free(whole);
    free(all);
    free(run);
    free(img);
    free(raw);
    if (!parts.found)
	die("No Quill database found in '%s' (unsupported tape loader?).", inname);
    parts_end(&parts, "tape");
    glk_put_string(".cdt tape image loaded.\n");
    tell_part();
}

/* A game saved from memory with a Multiface 3, as on the disk of Corporal
 * Stone: a file with no header, the memory from 0x5FE0, in which a run of a
 * byte is its length (2 bytes), the byte, and 37 ED CB. The BASIC beside it
 * does CLEAR 24543 and reads it there. */
#define MF3_BASE 0x5FE0
#define MF3_MIN_RUNS 8

static int mf3_take(uchar *img, const uchar *data, size_t len)
{
    static const uchar mark[] = { 0x37, 0xED, 0xCB };
    size_t i, at = MF3_BASE;
    int runs = 0;
    ushort sig;

    for (i = 0; i < len && at < 0x10000; )
	if (len - i >= 6 && !memcmp(data + i + 3, mark, sizeof(mark)))
	{
	    size_t n = data[i] | (size_t)data[i + 1] << 8;

	    if (n > 0x10000 - at)
		n = 0x10000 - at;
	    memset(img + at, data[i + 2], n);
	    at += n;
	    i += 6;
	    runs++;
	}
	else
	    img[at++] = data[i++];
    if (runs < MF3_MIN_RUNS)
	return 0;
    sig = find_signature(img, 0);
    if (sig < MF3_BASE
	|| (!zx_quill_consistent(img + MF3_BASE, at - MF3_BASE,
				 sig - MF3_BASE, MF3_BASE, 1)
	    && !zx_quill_consistent(img + MF3_BASE, at - MF3_BASE,
				    sig - MF3_BASE, MF3_BASE, 0)))
	return 0;
    zx_take(img);
    return 1;
}

/* A disk's files, in the order of their first directory entries: each is
 * read whole, from its extents in order, and tried, and each game found is a
 * part (the +3 disk of Bugsy holds two). An AMSDOS binary file is
 * tried as a CPC game, a +3DOS CODE file as a Spectrum one, whose database
 * must fit the file at its address, and a file with no header as a
 * headerless tape block: the Zenobi disks of April 7th and others hold the
 * game as such a file, beside banks for a 128K runner, whose database
 * points outside its file. */
/* A game whose own loader reads it from sectors outside the file system
 * (CRL's Wolfman disk: PART1.BIN and the others are only loaders, the parts
 * being on tracks 14 to 39, sector ids 0x41 to 0x49, one after the other):
 * the whole disk is searched. */
static void dsk_search_raw(const struct dsk_image *disk, uchar *img,
			   struct parts *parts)
{
    size_t len;
    uchar *flat = dsk_flatten(disk, DSK_SECTOR, &len);

    if (flat)
	cpc_search_raw(flat, len, img, parts);
    free(flat);
}

/* A cracked game packed by a run-length packer (the Falcon Hacker crack of
 * Dracula): the file's exec address copies the unpacker to 0x0040 and runs
 * it there. It works down from the packed data's last byte and the game's
 * last, until the game's first: a byte other than the marker is itself;
 * the marker after a count and a byte (reading down) is the count of that
 * byte, and the marker after 2 is the marker. Unpacks into `img`, which
 * holds the file, and returns 1, if the code at `exec` is that unpacker.
 * 0xFF in the patterns matches any byte. */
static int cpc_unrun(uchar *img, unsigned exec)
{
    static const uchar copier[] = {
	0xF3, 0x21, 0xFF, 0xFF, 0x11, 0x40, 0x00, 0x01, 0x00, 0x01, 0xD5,
	0xED, 0xB0, 0xC9
    };
    static const uchar unpacker[] = {
	0xDD, 0x21, 0xFF, 0xFF, 0x21, 0xFF, 0xFF, 0x11, 0xFF, 0xFF, 0xDD,
	0x7E, 0x00, 0xFE, 0xFF, 0x20, 0x22, 0xDD, 0x7E, 0xFF, 0xFE, 0x02,
	0x28, 0x14, 0xD5, 0x4F, 0x06, 0x00, 0x54, 0x5D, 0x1B, 0xDD, 0x7E,
	0xFE, 0x77, 0xED, 0xB8
    };
    unsigned code, i;
    long ix, hl, stop;
    uchar mark, *out;

    if (exec + sizeof copier > 0x10000)
	return 0;
    for (i = 0; i < sizeof copier; i++)
	if (copier[i] != 0xFF && img[exec + i] != copier[i])
	    return 0;
    code = img[exec + 2] | img[exec + 3] << 8;
    if (code + sizeof unpacker > 0x10000)
	return 0;
    for (i = 0; i < sizeof unpacker; i++)
	if (unpacker[i] != 0xFF && i != 19 && img[code + i] != unpacker[i])
	    return 0;
    if (img[code + 19] != 0xFF)	/* (ix-1): a real 0xFF in the code */
	return 0;
    ix = img[code + 2] | img[code + 3] << 8;
    hl = img[code + 5] | img[code + 6] << 8;
    stop = img[code + 8] | img[code + 9] << 8;
    mark = img[code + 14];
    if (!(out = malloc(0x10000)))
	return 0;
    memcpy(out, img, 0x10000);
    while (hl != stop)
    {
	if (ix < 2 || hl < stop)
	    break;
	if (img[ix] != mark)
	    out[hl--] = img[ix--];
	else if (img[ix - 1] == 2)
	{
	    out[hl--] = mark;
	    ix -= 2;
	}
	else
	{
	    unsigned n = img[ix - 1];

	    if (n == 0 || hl - (long)n < stop)
		break;
	    for (i = 0; i < n; i++)
		out[hl - i] = img[ix - 2];
	    hl -= n;
	    ix -= 3;
	}
    }
    if (hl == stop)
	memcpy(img, out, 0x10000);
    free(out);
    return hl == stop;
}

/* The packer of the Falcon Hacker crack's second Dracula part: the exec
 * address copies the unpacker to 0xB000 and runs it there. Its parameters
 * follow its code, at 0xB059: two marker bytes, then the packed data's
 * address, the address it is first copied down to and its length less one,
 * the game's start address, and the last bytes of the game and of the
 * packed data. Working down from the last, the two markers (reading down)
 * then a count and a byte are a run of that byte; anything else is itself.
 * Unpacks into `img` and returns 1 if the code at `exec` is that packer. */
static int cpc_unrun_b000(uchar *img, unsigned exec)
{
    static const uchar stub[] = {
	0xED, 0x5B, 0x7D, 0xBE, 0x1A, 0xF5, 0x21, 0xFF, 0xB0, 0x11, 0x40,
	0x00, 0x0E, 0x07, 0xCD, 0xCE, 0xBC, 0xF1, 0xED, 0x5B, 0x7D, 0xBE,
	0x12, 0x21, 0x00, 0x00, 0x11, 0x00, 0xB0, 0x01, 0x68, 0x00, 0xED,
	0xB0, 0xC3, 0x00, 0xB0
    };
    static const uchar code[] = {
	0x2A, 0x5B, 0xB0, 0xED, 0x5B, 0x5D, 0xB0, 0xED, 0x4B, 0x5F, 0xB0,
	0x03, 0xED, 0xB0, 0xDD, 0x2A, 0x63, 0xB0, 0x2A, 0x65, 0xB0, 0xED,
	0x5B, 0x59, 0xB0, 0xED, 0x4B, 0x5D, 0xB0, 0x7E, 0xBB, 0x28, 0x1E,
	0xDD, 0x77, 0x00, 0x2B, 0xDD, 0x2B, 0xF5, 0x7C, 0xB8, 0x20, 0x04,
	0x7D, 0xB9, 0x28, 0x03, 0xF1, 0x18, 0xEA, 0xF1, 0x3A, 0x67, 0xB0,
	0xB7, 0x20, 0x01, 0xC9, 0x2A, 0x61, 0xB0, 0xE9, 0x2B, 0x7E, 0xBA,
	0x28, 0x04, 0x23, 0x7E, 0x18, 0xD9, 0x2B, 0xC5, 0x46, 0x2B, 0x7E,
	0xDD, 0x77, 0x00, 0xDD, 0x2B, 0x10, 0xF9, 0xC1, 0xDD, 0x23, 0x18,
	0xCE
    };
    unsigned at, src, dst, n, ix, hl;
    uchar *p, m1, m2;
    uchar *out;

    if (exec + sizeof stub > 0x10000)
	return 0;
    for (n = 0; n < sizeof stub; n++)
	if (n != 24 && n != 25 && img[exec + n] != stub[n])
	    return 0;
    at = img[exec + 24] | img[exec + 25] << 8;
    if (at + 0x68 > 0x10000 || memcmp(img + at, code, sizeof code))
	return 0;
    p = img + at + 0x59;
    m1 = p[0];
    m2 = p[1];
    src = p[2] | p[3] << 8;
    dst = p[4] | p[5] << 8;
    n = (p[6] | p[7] << 8) + 1u;
    ix = p[10] | p[11] << 8;
    hl = p[12] | p[13] << 8;
    if (src + n > 0x10000 || dst + n > 0x10000 || hl <= dst || ix <= dst)
	return 0;
    if (!(out = malloc(0x10000)))
	return 0;
    memcpy(out, img, 0x10000);
    memmove(out + dst, img + src, n);
    /* Reads and writes are both downwards from separate pointers, so
     * unpacking in place in `out` is what the Z80 does. */
    for (;;)
    {
	uchar a = out[hl];

	if (a == m1 && hl > dst + 2 && out[hl - 1] == m2)
	{
	    unsigned run = out[hl - 2] ? out[hl - 2] : 256;

	    hl -= 3;
	    a = out[hl];
	    if (ix < run)
		break;
	    while (run--)
		out[ix--] = a;
	    ix++;
	    if (hl == dst)
		break;
	    continue;
	}
	out[ix--] = a;
	if (--hl == dst || ix == 0)
	    break;
    }
    if (hl == dst)
	memcpy(img, out, 0x10000);
    free(out);
    return hl == dst;
}

/* The packer of Mc Spe's French cracks (Marmelade, Rat Connection, Le
 * Manoir du Comte Frozarda), whose one file loads at 0x0040: the exec
 * address copies the unpacker to 0xBE80 and runs it there. It works down
 * from the packed data's last byte and the game's last until the game
 * reaches 0x0040: "XN", a byte and a count (reading up) are a run of that
 * byte; anything else is itself. Unpacks into `img` and returns 1 if the
 * code at `exec` is that packer. */
static int cpc_unrun_xn(uchar *img, unsigned exec)
{
    static const uchar stub[] = {
	0x21, 0x00, 0x00, 0x11, 0x80, 0xBE, 0x01, 0x80, 0x00, 0xED, 0xB0,
	0xC3, 0x80, 0xBE
    };
    static const uchar code[] = {
	0x21, 0xFF, 0xA6, 0xDD, 0x21, 0x9C, 0x9D, 0x01, 0x3F, 0x00, 0xDD,
	0x7E, 0xFD, 0xFE, 0x58, 0x28, 0x31, 0xDD, 0x7E, 0x00, 0x77, 0x2B,
	0xDD, 0x2B, 0xF5, 0x7C, 0xB8, 0x20, 0x04, 0x7D, 0xB9, 0x28, 0x03,
	0xF1, 0x18, 0xE6, 0xF1, 0xC3, 0x48, 0x0E, 0x11, 0x40, 0x00, 0x06,
	0x08, 0xCD, 0x77, 0xBC, 0xD5, 0xE5, 0xDD, 0xE1, 0xDD, 0x46, 0x1B,
	0xDD, 0x4E, 0x1A, 0xE1, 0xC5, 0xCD, 0x83, 0xBC, 0xC3, 0x7A, 0xBC,
	0xDD, 0x7E, 0xFE, 0xFE, 0x4E, 0x20, 0xC8, 0xC5, 0xDD, 0x46, 0x00,
	0xDD, 0x7E, 0xFF, 0x77, 0x2B, 0x10, 0xFC, 0xC1, 0xDD, 0x2B, 0xDD,
	0x2B, 0xDD, 0x2B, 0x18, 0xB9
    };
    unsigned i, at;
    long hl, ix, stop;
    uchar *out;

    if (exec + sizeof stub + sizeof code > 0x10000)
	return 0;
    for (i = 0; i < sizeof stub; i++)
	if (i != 1 && i != 2 && img[exec + i] != stub[i])
	    return 0;
    at = exec + sizeof stub;
    if ((unsigned)(img[exec + 1] | img[exec + 2] << 8) != at)
	return 0;
    for (i = 0; i < sizeof code; i++)
	if (!(i >= 1 && i <= 2) && !(i >= 5 && i <= 6) && !(i >= 8 && i <= 9)
	    && img[at + i] != code[i])
	    return 0;
    hl = img[at + 1] | img[at + 2] << 8;
    ix = img[at + 5] | img[at + 6] << 8;
    stop = img[at + 8] | img[at + 9] << 8;
    if (!(out = malloc(0x10000)))
	return 0;
    memcpy(out, img, 0x10000);
    while (hl > stop && ix >= 3)
    {
	if (img[ix - 3] == 'X' && img[ix - 2] == 'N')
	{
	    unsigned n = img[ix] ? img[ix] : 256;

	    for (i = 0; i < n && hl >= 0; i++)
		out[hl--] = img[ix - 1];
	    ix -= 4;
	}
	else
	    out[hl--] = img[ix--];
    }
    if (hl == stop)
	memcpy(img, out, 0x10000);
    free(out);
    return hl == stop;
}

static void load_dsk(void)
{
    long filelen;
    uchar *raw = read_whole_file(".dsk", &filelen);
    size_t len = (size_t)filelen, vlen;
    uchar *img = calloc(0x10000, 1), *data = malloc(0x10000 + 0x400), *flat;
    struct dsk_image disk;
    struct cpm_volume vol;
    struct parts parts;
    int first, dirtrack, i;

    if (!img || !data)
	die("Out of memory loading '%s'.", inname);
    if (!dsk_open(&disk, raw, len))
	die("'%s' is not a CPC or +3 .dsk disk image.", inname);
    if (!dsk_layout(&disk, &first, &dirtrack))
	die("No Quill database found in '%s'.", inname);
    if (!(flat = dsk_cylinders(&disk, dirtrack, first, 9, &vlen)))
	die("Out of memory loading '%s'.", inname);
    vol.data = flat;
    vol.len = vlen;

    parts_begin(&parts);
    for (i = 0; i < CPM_DIR_ENTRIES; i++)
    {
	size_t n, size;
	int found = 0;

	if (!cpm_first_entry(&vol, i))	/* tried with its first entry */
	    continue;
	n = cpm_read(&vol, i, data, 0x10000 + 0x400, &size);
	if (n < 128)
	    continue;
	memset(img, 0, 0x10000);
	if (amsdos_header(data) && (data[18] & 0x0E) == 2)
	{
	    img_put(img, data[21] | data[22] << 8, data + 128,
		    (size_t)(data[64] | data[65] << 8));
	    if (cpc_db_fits(img)
		|| ((cpc_unrun(img, data[26] | data[27] << 8)
		     || cpc_unrun_b000(img, data[26] | data[27] << 8)
		     || cpc_unrun_xn(img, data[26] | data[27] << 8))
		    && cpc_db_fits(img)))
	    {
		cpc_take(img);
		found = 1;
	    }
	}
	else if (!memcmp(data, "PLUS3DOS\x1a", 9))
	{
	    unsigned at = data[18] | data[19] << 8;
	    size_t flen = (size_t)(data[16] | data[17] << 8);
	    ushort sig;

	    if (data[15] != 3 || flen > n - 128)
		continue;
	    img_put(img, at, data + 128, flen);
	    sig = find_signature(img, 0);
	    if (sig && sig >= at
		&& (zx_quill_consistent(img + at, flen, sig - at, at, 1)
		    || zx_quill_consistent(img + at, flen, sig - at, at, 0)))
	    {
		zx_take(img);
		found = 1;
	    }
	}
	else if (size <= n && mf3_take(img, data, size))
	    found = 1;
	else if (size <= n && (memset(img, 0, 0x10000),
		 tzx_rebuild_custom(img, data, size)))
	{
	    /* A file with no header, which the game's own loader reads to
	     * where it belongs: April 7th's APRILC. It is placed as a
	     * headerless tape block is. */
	    zx_take(img);
	    found = 1;
	}
	if (found)
	    parts_add(&parts, arch == ARCH_CPC ? CPC_DB - (size_t)mem_base
			      : find_signature(img, 0) + 13u - mem_base);
    }
    if (!parts.found && first != 0x01)	/* a CPC disk */
	dsk_search_raw(&disk, img, &parts);
    parts_end(&parts, "disk");
    free(flat);
    free(img);
    free(data);
    free(raw);
    if (!parts.found)
	die("No Quill database found in '%s'.", inname);
    glk_put_string(".dsk disk image loaded.\n");
    tell_part();
}

/* Whether `name` ends in `ext`, in any case. */
static int has_extension(const char *name, const char *ext)
{
    size_t n = strlen(name), e = strlen(ext);
    return n >= e && !strcasecmp(name + n - e, ext);
}

/* --- MGT (+D, DISCiPLE) disks -------------------------------------------- *
 * Zenobi sold games on +D disks as 48K snapshots, one for each part, which
 * the disk's loader picks between. The image holds its 80 tracks of ten
 * 512-byte sectors side by side: track 0 side 0, track 0 side 1, track 1...
 * The directory is the first four tracks of side 0, two 256-byte entries to
 * a sector: type, name, sector count (high byte first), first track (bit 7:
 * side 1) and sector. A file's sectors each end with the track and sector of
 * the next. A snapshot is the 48K from 0x4000 and nothing else; other files
 * start with a nine-byte header. */

#define MGT_SIZE	(80 * 2 * 10 * 512)
#define MGT_ENTRIES	80
#define MGT_SNAP48	5
#define MGT_SCREEN	7
#define MGT_RAM		0xC000

/* Read the first `len` bytes of the file of directory entry `n` into `out`.
 * Returns 0 if the entry's sectors do not hold that much. */
static int mgt_file(const uchar *raw, int n, uchar *out, size_t len)
{
    /* Entry n is in track n/20 of side 0, whose tracks are every other one. */
    const uchar *e = raw + (size_t)(n / 20) * 2 * 5120 + (n % 20) * 256;
    int track = e[13], sector = e[14], count;
    size_t at = 0;

    for (count = e[11] << 8 | e[12]; count && at < len; count--)
    {
	const uchar *s;
	size_t take = len - at < 510 ? len - at : 510;

	if ((track & 0x7F) >= 80 || sector < 1 || sector > 10)
	    return 0;
	s = raw + (size_t)((track & 0x7F) * 2 + (track >> 7)) * 5120
	    + (sector - 1) * 512;
	memcpy(out + at, s, take);
	at += take;
	track = s[510];
	sector = s[511];
    }
    return at == len;
}

static void load_mgt(void)
{
    long filelen;
    uchar *raw = read_whole_file(".mgt", &filelen);
    uchar *img, *snap;
    int n, found = 0, wanted;

    if (filelen != MGT_SIZE)
	die("'%s' is not an MGT disk image.", inname);
    img = calloc(0x10000, 1);
    snap = calloc(0x10000, 1);
    if (!img || !snap)
	die("Out of memory loading '%s'.", inname);

    /* The parts are the snapshots that hold a database, in directory order;
     * a snapshot of pictures alone (Bulbo) is none. */
    wanted = tape_part < 1 ? 1 : tape_part;
    for (n = 0; n < MGT_ENTRIES && found < TAPE_PARTS_MAX; n++)
    {
	int type = raw[(size_t)(n / 20) * 2 * 5120 + (n % 20) * 256] & 0x3F;

	if (type == MGT_SNAP48 && mgt_file(raw, n, snap + 0x4000, MGT_RAM)
	    && find_signature(snap, 0))
	{
	    if (++found == 1 || found == wanted)
		memcpy(img, snap, 0x10000);
	}
	else if (type == MGT_SCREEN && !zxloadscreen)
	{
	    uchar file[9 + ZX_SCREEN_SIZE];

	    if (mgt_file(raw, n, file, sizeof file)
		&& (zxloadscreen = malloc(ZX_SCREEN_SIZE)) != NULL)
		memcpy(zxloadscreen, file + 9, ZX_SCREEN_SIZE);
	}
    }
    free(snap);
    free(raw);
    if (!found)
	die("No Quill database found in '%s'.", inname);
    tape_parts = found;
    tape_part = wanted > found ? 1 : wanted;
    parts_medium = "disk";
    zx_take(img);
    free(img);
    glk_put_string(".mgt disk image loaded.\n");
    tell_part();
}

/* --- TR-DOS (Beta Disk) disk images -------------------------------------- *
 * A .trd holds its tracks one after another, 16 sectors of 256 bytes each.
 * The catalogue is the first eight sectors: 16-byte entries of name (8),
 * type ('B' BASIC, 'C' code...), start address, length, sector count, and
 * the first sector and track. Each CODE file is put at its address, as the
 * BASIC loader would; a game whose loader unpacks it from a BASIC file
 * (Ayforia Kingdom) has no database to find. */

#define TRD_SECTOR	256
#define TRD_ENTRIES	128

/* No system variables are loaded from a disk, so CHARS is set as the
 * runner's own start-up sets it, LD HL,nn; LD (CHARS),HL (Diamond, at its
 * entry 0x61A2, for its Cyrillic font), or else to the ROM's font. */
static void trd_set_chars(uchar *img)
{
    unsigned a, chars = 0x3C00;

    for (a = 0x5C00; a + 6 <= 0x10000; a++)
	if (img[a] == 0x21 && img[a + 3] == 0x22 && img[a + 4] == 0x36
	    && img[a + 5] == 0x5C)
	{
	    chars = img[a + 1] | img[a + 2] << 8;
	    break;
	}
    img[0x5C36] = chars & 0xFF;
    img[0x5C37] = chars >> 8;
}

static void load_trd(void)
{
    long filelen;
    uchar *raw = read_whole_file(".trd", &filelen);
    uchar *img = calloc(0x10000, 1);
    size_t end = (size_t)filelen;
    ushort sig;
    int n;

    if (!img)
	die("Out of memory loading '%s'.", inname);
    if (end < 9 * TRD_SECTOR || raw[8 * TRD_SECTOR + 0xE7] != 0x10)
	die("'%s' is not a TR-DOS disk image.", inname);
    for (n = 0; n < TRD_ENTRIES; n++)
    {
	const uchar *e = raw + n * 16;
	size_t at, len;

	if (e[0] == 0)
	    break;	/* the end of the catalogue */
	if (e[0] == 1 || e[8] != 'C')
	    continue;	/* deleted, or not code */
	at = (size_t)(e[15] * 16 + e[14]) * TRD_SECTOR;
	len = (size_t)(e[11] | e[12] << 8);
	if (at >= end)
	    continue;
	if (len > end - at)
	    len = end - at;
	img_put(img, e[9] | e[10] << 8, raw + at, len);
    }
    free(raw);
    sig = find_signature(img, 0);
    if (!sig || (!zx_quill_consistent(img + 0x5C00, 0xA400, sig - 0x5C00, 0x5C00, 1)
		 && !zx_quill_consistent(img + 0x5C00, 0xA400, sig - 0x5C00, 0x5C00, 0)))
	die("No Quill database found in '%s'.", inname);
    trd_set_chars(img);
    zx_take(img);
    free(img);
    glk_put_string(".trd disk image loaded.\n");
}

void load_game_file(void)
{
    /* A Spectrum's RAM from 0x5C00 up, unless the loader says otherwise. */
    arch     = ARCH_SPECTRUM;
    mem_base = 0x5C00;
    mem_size = 0xA400;
    tape_parts = 1;
    parts_medium = "tape";

    if (has_extension(inname, ".z80"))
	load_z80();
    else if (has_extension(inname, ".t64"))
	load_t64();
    else if (has_extension(inname, ".d64"))
	load_d64();
    else if (has_extension(inname, ".tzx"))
	load_zx_tape(0);
    else if (has_extension(inname, ".tap"))
	load_zx_tape(1);
    else if (has_extension(inname, ".cdt"))
	load_cdt();
    else if (has_extension(inname, ".dsk"))
	load_dsk();
    else if (has_extension(inname, ".mgt"))
	load_mgt();
    else if (has_extension(inname, ".trd"))
	load_trd();
    else
	load_snapshot();
}

ushort find_database(void)
{
    ushort sig;

    switch (arch)
    {
    case ARCH_CPC:
	return CPC_DB;
    case ARCH_C64:
	return 0x804;	/* load_t64() moves it there; a VICE snapshot has it there */
    default:
	sig = find_signature(zxmemory, mem_base);
	if (!sig)
	    die("%s does not seem to be a valid Quill .SNA file. "
		"If you know it is, you have found a bug.", inname);
	/* PAW's runner has colours too, followed by the start and end of its
	 * fonts, 0x944E and one or more 0x300-byte fonts on: Zenobi's
	 * re-releases of River Software's games are PAW games ("A PAWed
	 * game" in The Cup, one font, at 0x9437). So are El Cruzado (three
	 * fonts), and El Gato con Botas and La Ley del Mas Fuerte, 128K
	 * games whose colours are at 0xD437 (two). */
	if (probe_word(sig + 19) == 0x944E && probe_word(sig + 21) > 0x944E
	    && (probe_word(sig + 21) - 0x944E) % 0x300 == 0)
	    die("%s is a PAW game, which UnQuill does not play.", inname);
	fprintf(stderr, "Quill signature found.\n");
	/* The header follows the 12-byte signature and one more byte. */
	if (!dbver && !early_layout_fits((ushort)(sig + 13)))
	    dbver = 10;
	if (dbver == 10)
	    pick_action_numbering((ushort)(sig + 13));
	return (ushort)(sig + 13);
    }
}
