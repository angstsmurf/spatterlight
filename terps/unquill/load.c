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
#include "cpcfind.h"

#include "../common_utils/dsk_image.h"

#include "load.h"

/* A ZX Spectrum loading screen (SCREEN$) is a 6912-byte dump of the display
 * file: 6144 bytes of bitmap followed by 768 bytes of colour attributes (one
 * byte per 8x8 cell). When we load a .z80 snapshot we keep a copy here so it
 * can be shown as a title image before the game starts. NULL when absent.
 * The format geometry (ZX_SCREEN_SIZE, ZX_BITMAP_SIZE, ZX_SCREEN_WIDTH/HEIGHT,
 * ZX_SCREEN_COLS) and the decode helpers come from decompressz80.h. */
static uchar *zxloadscreen = NULL;

/* The loading screen kept from the last file loaded, or NULL. */
const uchar *loaded_screen(void)
{
    return zxloadscreen;
}

/* Say what was loaded, unless load_quiet is set. */
static void say(const char *s)
{
    if (!load_quiet)
	glk_put_string((char *)s);
}

/* The most parts a tape or disk is taken to hold. */
#define TAPE_PARTS_MAX 16

/* Of a tape or disk with several parts, say which one this is. */
static void tell_part(void)
{
    if (tape_parts > 1 && !load_quiet)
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

    say(".z80 snapshot loaded.\n");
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
    char ram_pause;	/* and its PAUSE 255/254 (cpc_ram_pause) */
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
    p->ram_pause = cpc_ram_pause;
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
	cpc_ram_pause = p->ram_pause;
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

#define LOADER_LOADS_MAX 16

/* How often a BASIC program (len bytes, its variables from vars) says
 * LOAD ... CODE. Fills want[] with the address each LOAD ... CODE or
 * LOAD ... SCREEN$ gives, in the order they come, or -1 where a CODE has
 * none and the block goes where its header says; *nwant is how many. */
static int basic_code_loads(const uchar *prog, size_t len, size_t vars,
			    long *want, int *nwant)
{
    size_t at = 0, end, i;
    int n = 0;

    *nwant = 0;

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
	    else if (c == 0xAA && load)	/* SCREEN$ */
	    {
		if (*nwant < LOADER_LOADS_MAX)
		    want[(*nwant)++] = 0x4000;
		load = 0;
	    }
	    else if (c == 0xAF && load)	/* CODE */
	    {
		long addr = -1;
		size_t k = i + 1;

		while (k < end && prog[k] == ' ')
		    k++;
		if (k < end && prog[k] >= '0' && prog[k] <= '9')
		    for (addr = 0; k < end && prog[k] >= '0' && prog[k] <= '9'; k++)
			addr = addr * 10 + (prog[k] - '0');
		if (addr > 0xFFFF)
		    addr = -1;
		if (*nwant < LOADER_LOADS_MAX)
		    want[(*nwant)++] = addr;
		n++;
		load = 0;
	    }
	}
	at = end;
    }
    return n;
}

/* A tape gives no system variables, so a loader that points CHARS at a font
 * of its own, POKE 23606,lo and POKE 23607,hi (24 Horas: 96 and 233; 99Y
 * only the high byte, 200), has the pokes noted in chars[0] (low) and
 * chars[1] (high), for the image once the game's own loader is known: as
 * numbers written out, which is how they are. */
static void basic_chars(const uchar *prog, size_t len, size_t vars,
			int chars[2])
{
    size_t at = 0, end, i;

    if (vars < len)
	len = vars;
    while (at + 4 <= len)
    {
	end = at + 4 + (prog[at+2] | ((size_t)prog[at+3] << 8));
	if (end > len)
	    end = len;
	for (i = at + 4; i + 13 < end; i++)
	{
	    long addr = 0, v = 0;
	    size_t k = i + 1;

	    if (prog[i] == '"')
		while (++i < end && prog[i] != '"')
		    ;
	    if (i >= end || prog[i] == 0xEA)	/* REM */
		break;
	    if (prog[i] != 0xF4)		/* POKE */
		continue;
	    while (k < end && prog[k] >= '0' && prog[k] <= '9')
		addr = addr * 10 + (prog[k++] - '0');
	    if ((addr != 23606 && addr != 23607) || k + 6 >= end
		|| prog[k] != 0x0E)
		continue;
	    k += 6;
	    if (prog[k++] != ',' || k >= end || prog[k] < '0' || prog[k] > '9')
		continue;
	    while (k < end && prog[k] >= '0' && prog[k] <= '9')
		v = v * 10 + (prog[k++] - '0');
	    if (k < end && prog[k] == 0x0E && v < 256)
		chars[addr - 23606] = (int)v;
	}
	at = end;
    }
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

/* A block a loader in the BASIC program reads with the ROM's LD-BYTES, and
 * where it puts it. */
struct zx_stub { ushort addr, len; };
#define ZX_STUBS_MAX 8

/* The ROM loads a loader asks for in its machine code: LD IX,addr; LD
 * DE,length; LD A,0xFF; SCF, maybe a PUSH, then CALL or JP 0x0556. Gilsoft's
 * own tapes (The Crystal Frog, The Globe, Murder Hunt, Time of the End) hide
 * such loads in a REM and read the game as headerless blocks, the last of
 * them onto the registers it then pops. Returns how many it found. */
static int zx_loader_stubs(const uchar *p, size_t len, struct zx_stub *stub)
{
    size_t i, k;
    int n = 0;

    for (i = 0; i + 14 <= len && n < ZX_STUBS_MAX; i++)
    {
	if (p[i] != 0xDD || p[i+1] != 0x21 || p[i+4] != 0x11
	    || p[i+7] != 0x3E || p[i+8] != 0xFF || p[i+9] != 0x37)
	    continue;
	k = i + 10;
	if (p[k] == 0xC5 || p[k] == 0xD5 || p[k] == 0xE5)
	    k++;			/* PUSH: where LD-BYTES returns to */
	if (k + 3 > len || (p[k] != 0xCD && p[k] != 0xC3)
	    || p[k+1] != 0x56 || p[k+2] != 0x05)
	    continue;
	stub[n].addr = p[i+2] | (ushort)(p[i+3] << 8);
	stub[n].len = p[i+5] | (ushort)(p[i+6] << 8);
	if (stub[n].addr >= 0x4000 && stub[n].len)
	    n++;
    }
    return n;
}

/* A packer some tapes' CODE blocks unpack themselves with (Bugsy's and Star
 * Reporter's, from 1998's .tap files): the block copies a stub to 0x5BC6
 * and returns into it. The stub moves the packed data down, then unpacks it
 * backwards to the top of memory, as literals up to a marker byte and copies
 * of what it has already unpacked, and jumps to the unpacked code that undoes
 * a second, run-length coding, also backwards. Each is done here on the 64K
 * image, from the block at `at`, `n` bytes long. Returns 1 if it was done. */
static const uchar zx_packer_entry[] = {	/* LD HL,stub ... */
    0x21, 0x00, 0x00, 0x01, 0x34, 0x00, 0x11, 0xC6, 0x5B, 0xD5, 0xED, 0xB0,
    0xB7, 0xC9 };
static const uchar zx_packer_stub[] = {	/* LD DE,to; LD BC,count; LDIR ... */
    0x11, 0x00, 0x00, 0x01, 0x00, 0x00, 0xED, 0xB0, 0xEB, 0x11, 0x00, 0x00,
    0x2B, 0x7E, 0x1B, 0x12, 0xD6, 0x00, 0x20, 0xF8, 0x2B, 0xB6, 0x28, 0x14,
    0x2B, 0xE5, 0x6E, 0x4F, 0xE6, 0x07, 0x67, 0x23, 0x19, 0xA9, 0x0F, 0x0F,
    0x0F, 0xC6, 0x03, 0x4F, 0xED, 0xB8, 0x13, 0xE1, 0xED, 0x52, 0x19, 0x20,
    0xDB, 0xC3 };
static const uchar zx_packer_rle[] = {	/* ... LD HL,from; LD DE,to; LD BC,n */
    0x21, 0x00, 0x00, 0x11, 0xCC, 0x5B, 0x01, 0x12, 0x00, 0xD5, 0xED, 0xB0,
    0x21, 0x00, 0x00, 0x11, 0x00, 0x00, 0x01, 0x00, 0x00, 0xC9, 0x7E, 0x07,
    0xCB, 0x3F, 0x2B, 0xED, 0xA8, 0xE0, 0x3D, 0xCB, 0xBF, 0x28, 0xF3, 0x30,
    0xF6, 0x23, 0x18, 0xF3 };

/* Whether `len` bytes at p match `pat`, but for the bytes at the offsets
 * in `skip` (operands), which ends at a 0. */
static int zx_code_is(const uchar *p, const uchar *pat, size_t len,
		      const uchar *skip)
{
    size_t i;

    for (i = 0; i < len; i++)
	if (p[i] != pat[i] && !memchr(skip, (int)i, strlen((const char *)skip)))
	    return 0;
    return 1;
}

#define W(a) (img[(a)] | (unsigned)img[(a) + 1] << 8)

static int zx_unpack(uchar *img, unsigned at, size_t n)
{
    static const uchar entry_ops[] = { 1, 2, 0 };
    static const uchar stub_ops[] = { 1, 2, 4, 5, 10, 11, 17, 0 };
    static const uchar rle_ops[] = { 1, 2, 13, 14, 16, 17, 19, 20, 0 };
    unsigned stub, src, dst, cnt, hl, de, bc, rle, steps;
    uchar marker, a, c, run;

    if (n < sizeof zx_packer_entry || at + n > 0x10000
	|| !zx_code_is(img + at, zx_packer_entry, sizeof zx_packer_entry,
		       entry_ops))
	return 0;
    stub = W(at + 1);
    if (stub < at || stub + 0x34 + 2 > at + n
	|| !zx_code_is(img + stub, zx_packer_stub, sizeof zx_packer_stub,
		       stub_ops))
	return 0;
    src = stub + 0x34;		/* the packed data follows the stub */
    dst = W(stub + 1);
    cnt = W(stub + 4);
    de = W(stub + 10);		/* the top of the unpacked data */
    marker = img[stub + 17];
    rle = W(stub + sizeof zx_packer_stub);
    if (dst < 0x4000 || dst > src || src + cnt > 0x10000 || de <= dst + cnt)
	return 0;
    memmove(img + dst, img + src, cnt);

    /* Back from the end of the packed data, until the unpacked data meets
     * it. */
    hl = dst + cnt;
    for (steps = 0; steps < 0x20000; steps++)
    {
	if (hl <= 0x4000 || de <= 0x4000)
	    return 0;
	a = img[--hl];
	img[--de] = a;
	if (a != marker)
	    continue;
	a = img[--hl];
	if (a)		/* a copy; 0 is the marker byte itself */
	{
	    unsigned from = de + (img[--hl] | (unsigned)(a & 7) << 8) + 1;

	    c = (uchar)((a >> 3) + 3);
	    if (from >= 0x10000 || from < c || de < 0x4000 + c)
		return 0;
	    while (c--)
		img[de--] = img[from--];
	    de++;
	}
	if (hl == de)
	    break;
    }
    if (hl != de || rle + sizeof zx_packer_rle > 0x10000
	|| !zx_code_is(img + rle, zx_packer_rle, sizeof zx_packer_rle,
		       rle_ops))
	return 0;

    /* Runs: a count byte, its top bit saying whether the one byte below it
     * is repeated or that many bytes are copied. */
    hl = W(rle + 13);
    de = W(rle + 16);
    bc = W(rle + 19);
    while (bc)
    {
	c = img[hl];
	run = c & 0x80;
	c &= 0x7F;
	hl--;
	for (;;)
	{
	    if (hl < 0x4000 || de < 0x4000)
		return 0;
	    img[de--] = img[hl--];
	    if (!--bc)
		break;
	    c = (uchar)(c - 1) & 0x7F;
	    if (!c)
		break;
	    if (run)
		hl++;
	}
    }
    return 1;
}
#undef W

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
    long want[LOADER_LOADS_MAX]; /* where the loader's LOADs put their blocks */
    int nwant = 0, nloaded = 0;
    size_t dbat = 0, dbend = 0; /* where it put the database */
    size_t gdbat = 0, gdbend = 0; /* where the last database went */
    struct { const uchar *at; size_t len; ushort addr; int part; }
	held[16];              /* blocks kept off another program's database */
    int nheld = 0;
    size_t dlen;
    uchar *data;
    struct zx_stub stub[ZX_STUBS_MAX];
    int nstubs = 0, nextstub = 0;
    int chars[256][2];        /* each program's CHARS pokes, -1 if none */
    int charsby = 1;          /* the program that loaded the database */

    if (!tap && (filelen < 10 || memcmp(raw, "ZXTape!\x1a", 8) != 0))
	die("'%s' is not a ZX Spectrum TZX tape image.", inname);

    arch = ARCH_SPECTRUM;

    img = calloc(0x10000, 1);
    owner = calloc(0x10000, 1);
    /* Worst case the whole file is one code image; +2 guards the W16 reads. */
    codebuf = malloc((size_t)filelen + 2);
    if (!img || !owner || !codebuf) die("Out of memory loading '%s'.", inname);

    memset(chars, 0xFF, sizeof(chars));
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
		loads = ncode = nwant = nloaded = 0;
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
	    {
		loads = basic_code_loads(payload, paylen,
					 loader_vars, want, &nwant);
		basic_chars(payload, paylen, loader_vars, chars[curpart]);
		nstubs = zx_loader_stubs(payload, paylen, stub);
		nextstub = 0;
	    }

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
		int packed;

		/* LOAD "" CODE 60000 puts the block at 60000, whatever its
		 * header says: 24 Horas's font, saved from 31744, would land
		 * on the database's text. */
		if (nloaded < nwant && want[nloaded] >= 0
		    && want[nloaded] != 0x4000)
		    pending_addr = (ushort)want[nloaded];
		nloaded++;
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

		/* A program after the game's that is no game itself would
		 * land on its database: Bored of the Rings' side B goes on
		 * with Delta 4's tape magazine, whose code sits at 40000, or
		 * with CRL's QL ROM joke at 55000. Such a block is held back,
		 * and only put in place if its program then loads a database
		 * of its own. */
		if (gdbend && pending_addr < gdbend && pending_addr + n > gdbat
		    && owner[gdbat] && owner[gdbat] != curpart
		    && !holds_signature(payload, n))
		{
		    if (nheld < 16)
		    {
			held[nheld].at = payload;
			held[nheld].len = n;
			held[nheld].addr = pending_addr;
			held[nheld].part = curpart;
			nheld++;
		    }
		    pending_code = pending_basic = 0;
		    continue;
		}
		if (holds_signature(payload, n))
		{
		    int h;
		    for (h = 0; h < nheld; h++)
			if (held[h].part == curpart)
			{
			    memcpy(img + held[h].addr, held[h].at, held[h].len);
			    memset(owner + held[h].addr, curpart, held[h].len);
			}
		}
		memcpy(img + pending_addr, payload, n);
		memset(owner + pending_addr, curpart, n);
		packed = zx_unpack(img, pending_addr, n);
		if (holds_signature(payload, n))
		{
		    gdbat = dbat = pending_addr;
		    gdbend = dbend = pending_addr + n;
		}

		/* The loader may move it: Bugsy's .tap loads its code at
		 * 0x6057, but its database's pointers fit elsewhere. */
		for (sigoff = 0; sigoff + 12 < n; sigoff++)
		    if (zx_signature(payload + sigoff))
			break;
		if (sigoff + 12 < n && !moved && !packed
		    && !zx_quill_consistent(payload, n, sigoff, pending_addr, 1)
		    && !zx_quill_consistent(payload, n, sigoff, pending_addr, 0))
		{
		    moved = payload;
		    movedlen = n;
		}
	    }
	    else if (data[0] == 0xFF && !pending_basic && nextstub < nstubs
		     && paylen == stub[nextstub].len
		     && stub[nextstub].addr + paylen <= 0x10000)
	    {
		/* A block the loader's own code reads: where it says. */
		memcpy(img + stub[nextstub].addr, payload, paylen);
		memset(owner + stub[nextstub].addr, curpart, paylen);
		nextstub++;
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

    /* Only the game's own loader sets its font: Zepherus's part 2 loader
     * points CHARS at a font part 1 never sees. */
    {
	ushort at = find_signature(img, 0);
	if (at && owner[at])
	    charsby = owner[at];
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
    if (chars[charsby][0] >= 0)
	img[23606] = (uchar)chars[charsby][0];
    if (chars[charsby][1] >= 0)
	img[23607] = (uchar)chars[charsby][1];

    /* Hand the RAM from 0x5C00 up to the interpreter, as a .sna does. */
    mem_base = 0x5C00;
    mem_size = 0xA400;
    memset(zxmemory, 0, sizeof(zxmemory));
    memcpy(zxmemory, img + mem_base, mem_size);

    free(img);
    free(codebuf);
    free(raw);
    say(tap ? ".tap tape image loaded.\n" : ".tzx tape image loaded.\n");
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

static int early_layout_fits(ushort zxptr, int nloc_, int nmsg_)
{
    long loc, msg;
    int n, i, ends = 0;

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

/* The numbers of objects, locations and messages of an early database,
 * from where its tables are: each table of texts is followed by the first
 * text of the next, and the message table by the first connection list.
 * So it is in every early game; Die Strumpfovi's runner, which draws
 * pictures, keeps a variable and its picture table's address where the
 * header has the numbers. Returns 0 if they make no sense. */
static int early_derived_counts(ushort zxptr, int *nobj_, int *nloc_,
				int *nmsg_)
{
    long tab[4], next[3];
    int k, n[3];

    for (k = 0; k < 4; k++)
	tab[k] = probe_word(zxptr + 8 + 2 * k);	/* obj, loc, msg, conn */
    for (k = 0; k < 3; k++)
    {
	next[k] = probe_word(tab[k + 1]);
	if (tab[k] < 0 || next[k] <= tab[k] || (next[k] - tab[k]) % 2
	    || next[k] - tab[k] > 2 * 255)
	    return 0;
	n[k] = (int)(next[k] - tab[k]) / 2;
    }
    *nobj_ = n[0];
    *nloc_ = n[1];
    *nmsg_ = n[2];
    return 1;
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

/* Whether the CPC runner in buf has the later PAUSE, which looks at its
 * operand before the delay: CP FE; JP Z,ramload; JP NC,ramsave; then HALT
 * six times, DEC A, JR NZ (0x1423 in The Very Big Cave Adventure, whose
 * ramsave at 0x155C copies the 0x226 bytes of flags and objects from 0xA6AE
 * to 0xA93A, and ramload back, both then going on to DESC). St. Brides',
 * Delta 4's and Piranha's games of 1986-87 have it; the earlier runner's
 * PAUSE is the delay alone. */
static int has_ram_pause(const uchar *buf, size_t len)
{
    static const uchar delay[] = { 0x76, 0x76, 0x76, 0x76, 0x76, 0x76,
				   0x3D, 0x20, 0xF7 };
    size_t i;

    for (i = 0; i + 8 + sizeof delay <= len; i++)
	if (buf[i] == 0xFE && buf[i + 1] == 0xFE && buf[i + 2] == 0xCA
	    && buf[i + 5] == 0xD2 && !memcmp(buf + i + 8, delay, sizeof delay))
	    return 1;
    return 0;
}

/* What the CPC runner in buf, below the database, does with colours and
 * with PAUSE. */
static void cpc_runner(const uchar *buf, size_t len)
{
    cpc_ink_pen = (char)cpc_has_ink_pen(buf, len);
    cpc_runner_inks = (char)has_runner_inks(buf, len);
    cpc_ram_pause = (char)has_ram_pause(buf, len);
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
	say("CPC snapshot signature found.\n");
    }
    if (!memcmp(snapid, "VICE Snapshot File\032", 19))
    {
	arch     = ARCH_C64;
	seekpos  = 0x874;
	mem_base = 0x800;
	mem_size = 0xA500;
	dbver    = 5;	/* the C64 engine is between the two Spectrum ones */
	say("C64 snapshot signature found.\n");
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

/* The CPC game found on a tape or a disk, as a part. */
static int cpc_found(void *ctx, const uchar *img)
{
    cpc_take(img);
    parts_add(ctx, CPC_DB - (size_t)mem_base);
    return 0;
}

/* A CPC tape: see cpcfind.c. */
static void load_cdt(void)
{
    long filelen;
    uchar *raw = read_whole_file(".cdt", &filelen);
    struct parts parts;
    int n;

    parts_begin(&parts);
    n = cpc_cdt_find(raw, (size_t)filelen, cpc_found, &parts);
    free(raw);
    if (n < 0)
	die("'%s' is not a CPC .cdt tape image.", inname);
    if (!parts.found)
	die("No Quill database found in '%s' (unsupported tape loader?).", inname);
    parts_end(&parts, "tape");
    say(".cdt tape image loaded.\n");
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

/* A disk's file that is no AMSDOS binary file: a +3DOS CODE file is tried
 * as a Spectrum game, whose database must fit the file at its address, and
 * a file with no header as a headerless tape block: the Zenobi disks of
 * April 7th and others hold the game as such a file, beside banks for a
 * 128K runner, whose database points outside its file. */
static int dsk_other(void *ctx, uchar *img, const uchar *data, size_t n,
		     size_t size)
{
    if (!data)
    {
	/* Zenobi's 128K build, its database in the 48K from 0x4000. */
	ushort sig = find_signature(img, 0);

	if (sig < 0x4000
	    || (!zx_quill_consistent(img + 0x4000, 0xC000, sig - 0x4000,
				     0x4000, 1)
		&& !zx_quill_consistent(img + 0x4000, 0xC000, sig - 0x4000,
					0x4000, 0)))
	    return 0;
	zx_take(img);
    }
    else if (!memcmp(data, "PLUS3DOS\x1a", 9))
    {
	unsigned at = data[18] | data[19] << 8;
	size_t flen = (size_t)(data[16] | data[17] << 8);
	ushort sig;

	if (data[15] != 3 || flen > n - 128)
	    return 0;
	img_put(img, at, data + 128, flen);
	sig = find_signature(img, 0);
	if (!sig || sig < at
	    || (!zx_quill_consistent(img + at, flen, sig - at, at, 1)
		&& !zx_quill_consistent(img + at, flen, sig - at, at, 0)))
	    return 0;
	zx_take(img);
    }
    else if (size <= n && mf3_take(img, data, size))
	;
    else if (size <= n && (memset(img, 0, 0x10000),
	     tzx_rebuild_custom(img, (uchar *)data, size)))
	/* A file with no header, which the game's own loader reads to
	 * where it belongs: April 7th's APRILC. It is placed as a
	 * headerless tape block is. */
	zx_take(img);
    else
	return 0;
    parts_add(ctx, find_signature(img, 0) + 13u - mem_base);
    return 1;
}

/* A CPC or +3 disk: see cpcfind.c. */
static void load_dsk(void)
{
    long filelen;
    uchar *raw = read_whole_file(".dsk", &filelen);
    struct parts parts;
    int n;

    parts_begin(&parts);
    n = cpc_dsk_find(raw, (size_t)filelen, cpc_found, dsk_other, &parts);
    free(raw);
    if (n < 0)
	die("'%s' is not a CPC or +3 .dsk disk image.", inname);
    parts_end(&parts, "disk");
    if (!parts.found)
	die("No Quill database found in '%s'.", inname);
    say(".dsk disk image loaded.\n");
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
    say(".mgt disk image loaded.\n");
    tell_part();
}

/* --- TR-DOS (Beta Disk) disk images -------------------------------------- *
 * A .trd holds its tracks one after another, 16 sectors of 256 bytes each.
 * The catalogue is the first eight sectors: 16-byte entries of name (8),
 * type ('B' BASIC, 'C' code...), start address, length, sector count, and
 * the first sector and track. Each CODE file is put at its address, as the
 * BASIC loader would. If that finds no database, a BASIC boot that reads
 * the rest of the disk itself and unpacks it is followed, statically
 * (trd_boot_image() in cpcfind.c: CDINEUSU.TRD). */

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
    sig = find_signature(img, 0);
    if (!sig && trd_boot_image(raw, end, img))
	sig = find_signature(img, 0);
    free(raw);
    if (!sig || (!zx_quill_consistent(img + 0x5C00, 0xA400, sig - 0x5C00, 0x5C00, 1)
		 && !zx_quill_consistent(img + 0x5C00, 0xA400, sig - 0x5C00, 0x5C00, 0)))
	die("No Quill database found in '%s'.", inname);
    trd_set_chars(img);
    zx_take(img);
    free(img);
    say(".trd disk image loaded.\n");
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
	memset(early_counts, 0, sizeof early_counts);
	if (!dbver)
	{
	    ushort h = (ushort)(sig + 13);
	    int no, nl, nm;

	    if (early_layout_fits(h, probe_byte(h + 2), probe_byte(h + 3)))
		;
	    else if (arch == ARCH_SPECTRUM
		     && early_derived_counts(h, &no, &nl, &nm)
		     && early_layout_fits(h, nl, nm))
	    {
		early_counts[0] = no;
		early_counts[1] = nl;
		early_counts[2] = nm;
	    }
	    else
		dbver = 10;
	}
	if (dbver == 10)
	    pick_action_numbering((ushort)(sig + 13));
	return (ushort)(sig + 13);
    }
}
