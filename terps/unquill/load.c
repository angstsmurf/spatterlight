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

/* unp64 (terps/unp64) C interface: decompress a crunched C64 program image.
 * Used to unpack the self-extracting program inside a .T64 tape image. */
#include "../unp64/unp64_interface.h"
#include "../c64diskimage/c64diskimage.h"

#include "load.h"

/* A ZX Spectrum loading screen (SCREEN$) is a 6912-byte dump of the display
 * file: 6144 bytes of bitmap followed by 768 bytes of colour attributes (one
 * byte per 8x8 cell). When we load a .z80 snapshot we keep a copy here so it
 * can be shown as a title image before the game starts. NULL when absent.
 * The format geometry (ZX_SCREEN_SIZE, ZX_BITMAP_SIZE, ZX_SCREEN_WIDTH/HEIGHT,
 * ZX_SCREEN_COLS) and the decode helpers come from decompressz80.h. */
static uchar *zxloadscreen = NULL;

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
 * A .T64 holds a crunched, self-extracting C64 program. We extract the first
 * file, decompress it with the shared unp64 library, then locate the Quill
 * database and shift the image so its header sits at 0x804 (where the running
 * C64 Quill engine keeps it, and where our C64 reader expects it). The
 * decompressed image's pointer tables already contain final runtime
 * addresses, so the game's own startup copy-up is reproduced by the shift. */

static long safe_word(uchar *img, long size, long idx)
{
    if (idx < 0 || idx + 1 >= size)
	return -1;
    return img[idx] | (img[idx + 1] << 8);
}

/* Whether a C64 text character is one a game would write: a printable
 * PETSCII character, a line end, or one of the codes for colour (0x05,
 * 0x1C, 0x1E, 0x1F, 0x81, 0x90, 0x95 to 0x9F), reverse (0x12, 0x92), case
 * (0x0E, 0x8E) and the cursor (0x11, 0x91, 0x1D, 0x9D, 0x13, 0x93, 0x14).
 * The Diplomat's Dilemma, Revenge of the Moon Goddess and many others colour
 * their words, and were taken for something else. */
static int c64_text_code(uchar cch)
{
    uchar c = cch & 0x7F;

    if (c >= 32 && c < 127)
	return 1;
    switch (cch)
    {
    case 0x05: case 0x0D: case 0x0E: case 0x11: case 0x12: case 0x13:
    case 0x14: case 0x1C: case 0x1D: case 0x1E: case 0x1F:
    case 0x81: case 0x8D: case 0x8E: case 0x90: case 0x91: case 0x92:
    case 0x93:
	return 1;
    default:
	return cch >= 0x95 && cch <= 0x9F;
    }
}

/* Decode the C64 Quill text record at image offset idx (bytes complemented,
 * terminated by the byte that decodes to zero) and return the percentage of
 * characters c64_text_code() takes, in [0,100], or -1 if it never
 * terminates / is out of range. */
static int c64_text_clean(uchar *img, long size, long idx)
{
    int len = 0, good = 0;
    if (idx < 0)
	return -1;
    while (idx < size && len < 1000)
    {
	uchar cch = (0xFF - img[idx++]) & 0xFF;
	if (cch == 0)
	    return len ? (good * 100 / len) : 100;
	if (c64_text_code(cch))
	    good++;
	len++;
    }
    return -1;
}

/* Whether a pointer in the database, at its runtime address, leads to a
 * text: past the header at 0x804. Scott Adams, Mysterious Adventures and
 * TaylorMade tapes have stretches that pass for a header but whose pointers
 * are all 0, and the bytes they then lead to can happen to decode. */
static int c64_text_ptr(long ptr)
{
    return ptr > 0x804 && ptr < 0x10000;
}

/* Whether the n pointers of a table at offset idx each point higher than
 * the one before. */
static int c64_ptrs_rise(uchar *img, long size, long idx, int n)
{
    long prev = -1, ptr;
    int i;

    for (i = 0; i < n; i++)
    {
	ptr = safe_word(img, size, idx + 2 * i);
	if (ptr <= prev)
	    return 0;
	prev = ptr;
    }
    return 1;
}

/* Whether a C64 Quill database header is at offset H of a decompressed
 * image, with the address of each byte of its tables being its offset
 * plus S: its system messages 1 to 4 and nearly all its locations decode
 * as text. Every game checked against its RAM in VICE has 35 system
 * messages; their carrying limits (Twilight Zone's is 100, Lifeboat's 255)
 * and numbers of locations and messages (The Gift has four and ten) vary
 * too much to check. */
static int c64_db_at(uchar *img, long size, long H, long S)
{
    uchar nloc = img[H + 2], nmsg = img[H + 3], nsys = img[H + 4];
    long loctop, sysbase;
    int i, total;

    if (!(nloc >= 1 && nmsg >= 1 && nsys == 35))
	return 0;
    loctop  = safe_word(img, size, H + 11);
    sysbase = safe_word(img, size, H + 15);
    if (loctop < 0x801 || safe_word(img, size, H + 13) < 0x801 ||
	sysbase < 0x801)
	return 0;

    /* The texts follow each other, so their pointers go up: in all 100
     * games checked in VICE, those to the system messages and to the
     * locations do. Spyplane's tape has a stretch that passes for a header
     * whose pointers are all one. */
    if (!c64_ptrs_rise(img, size, sysbase - S, nsys) ||
	!c64_ptrs_rise(img, size, loctop - S, nloc))
	return 0;

    /* System messages 1..4 are fixed Quill strings; they must decode.
     * They may be empty: The Miser blanks 2 to 4. */
    for (i = 1; i <= 4; i++)
    {
	long ptr = safe_word(img, size, (sysbase - S) + 2 * i);
	if (!c64_text_ptr(ptr) || c64_text_clean(img, size, ptr - S) < 90)
	    return 0;
    }

    /* Nearly all locations must decode cleanly (allow a few oddities). */
    total = 0;
    for (i = 0; i < nloc; i++)
    {
	long ptr = safe_word(img, size, (loctop - S) + 2 * i);
	if (c64_text_ptr(ptr) && c64_text_clean(img, size, ptr - S) >= 90)
	    total++;
    }
    return total >= nloc - nloc / 20;
}

/* Scan a decompressed C64 image for the Quill database header. The header is
 * not necessarily at 0x804 in the freshly-decompressed image (the game copies
 * itself up at runtime), so we find the offset H where c64_db_at() finds
 * one, and return the shift S = 0x804 - H that puts the database at 0x804.
 * Returns 1 and sets *shift on success.
 *
 * 0x804 itself is tried first. A program unpacked twice can come back as
 * the whole of memory, where the database is at 0x804 already, and the
 * screen at 0x400 below it, whose text can pass for a header. */
static int c64_find_db_shift(uchar *img, long size, long *shift)
{
    long H, n;
    for (n = 0; n <= 0x2000; n++)
    {
	H = n ? n - 1 : 0x804;
	if (n && H == 0x804)
	    continue;
	if (c64_db_at(img, size, H, 0x804 - H))
	{
	    *shift = 0x804 - H;
	    return 1;
	}
    }
    return 0;
}

/* A page of an unpacked program whose header, at its offset 4, has its
 * tables where they are: the game copies it down to 0x800 as it starts. The
 * Helm's does, from 0x8800, at 0x8700. The image is the program as unp64
 * gives it, its load address in front, so the address of offset i is i +
 * S, S being that address less 2. Returns 1 and sets *shift to S and *from
 * to the page's offset on success. */
static int c64_find_moved_page(uchar *img, long *shift, long *from)
{
    long S = (img[0] | (img[1] << 8)) - 2, page;

    for (page = 0x900; page < 0x10000; page += 0x100)
	if (page - S >= 0 && page - S + 0x100 <= 0x10000 &&
	    c64_db_at(img, 0x10000, page + 4 - S, S))
	{
	    *shift = S;
	    *from = page - S;
	    return 1;
	}
    return 0;
}

/* How many pages the copy loop at img[i] moves, if it counts them: it
 * steps its STA's high byte (INC) and stops when that reaches a page (LDA,
 * CMP #). Subsunk's, at $C000, copies 7 pages from $C044 to $0801.
 * Yellow Peril's compares its LDA's, so is taken as moving the rest of the
 * program. Returns 0 if it does not count. */
static long c64_mover_pages(uchar *img, long len, long i)
{
    long load = img[0] | (img[1] << 8), hi = load - 2 + i + 5, j, k;

    for (j = i + 6; j + 3 <= len && j < i + 24; j++)
	if (img[j] == 0xEE && (img[j + 1] | (img[j + 2] << 8)) == hi)
	    for (k = j + 3; k + 5 <= len && k < j + 16; k++)
		if (img[k] == 0xAD && (img[k + 1] | (img[k + 2] << 8)) == hi
		    && img[k + 3] == 0xC9)
		    return img[k + 4] > 0x08 ? img[k + 4] - 0x08 : 0;
    return 0;
}

/* The program at img with `pages` pages from the copy loop at img[i]'s
 * source laid over it at 0x801, loaded at 0x801, written to `out`; returns
 * its length, or 0 if that changes nothing. */
static long c64_moved_block(uchar *img, long len, uchar *out, long i,
			    long pages)
{
    long load = img[0] | (img[1] << 8), src = img[i + 1] | (img[i + 2] << 8);
    long end = load + len - 2, n = pages * 0x100;
    uchar *m;

    if (end > 0x10000 || src + n > 0x10000 || src < 0x801 + n)
	return 0;
    if (end < 0x801 + n)
	end = 0x801 + n;
    m = calloc(0x10000, 1);
    if (!m)
	return 0;
    memcpy(m + load, img + 2, len - 2);
    if (!memcmp(m + 0x801, m + src, n))
    {
	free(m);
	return 0;
    }
    memmove(m + 0x801, m + src, n);
    out[0] = 0x01;
    out[1] = 0x08;
    memcpy(out + 2, m + 0x801, end - 0x801);
    free(m);
    return end - 0x801 + 2;
}

/* A program that a program unp64 gives (2-byte load address and data,
 * `len` bytes in all) moves down to 0x801 and runs: a loop that copies
 * page by page, LDA $hh00,X then STA $0801,X (or both with Y). A cracker's
 * intro in front of The Witch and The Cup copies $2700 up, Yellow Peril's
 * loader $4800 up and The Black Jewel's $3200 up, storing each byte to
 * the screen too, and each program is packed again. Writes what lies from
 * the first page copied up to the end, loaded at 0x801, to `out` and
 * returns its length, or 0. A loop that counts its pages moves only those,
 * onto the rest of the program, which is in place. */
static long c64_moved_program(uchar *img, long len, uchar *out)
{
    long load = img[0] | (img[1] << 8), i, from, pages, moved;

    for (i = 2; i + 6 <= len; i++)
    {
	if (!((img[i] == 0xBD && img[i + 3] == 0x9D)
	      || (img[i] == 0xB9 && img[i + 3] == 0x99))
	    || img[i + 4] != 0x01 || img[i + 5] != 0x08)
	    continue;
	if ((pages = c64_mover_pages(img, len, i)) > 0
	    && (moved = c64_moved_block(img, len, out, i, pages)) > 0)
	    return moved;
	if (img[i + 1] != 0x00)
	    continue;
	from = (img[i + 2] << 8) - load + 2;
	if (from < 2 || from >= len)
	    continue;
	if (len - from > 0x10000 - 0x801)
	    len = from + 0x10000 - 0x801;
	out[0] = 0x01;
	out[1] = 0x08;
	memcpy(out + 2, img + from, len - from);
	return len - from + 2;
    }
    return 0;
}

/* A BASIC program further up a program unp64 gives, packed with a SYS
 * stub of its own: a line linking to one further on in 0x08xx, with a SYS
 * and a number. The Colour of Magic's intro carries one at $1201, packed
 * twice more, whose line goes on "2085 HOTLINE". Writes the first such
 * program, loaded at 0x801, to `out` and returns its length, or 0. */
static long c64_embedded_basic(uchar *img, long len, uchar *out)
{
    long load = img[0] | (img[1] << 8), i, j;

    for (i = 0x900 - load + 2; i + 16 < len; i++)
    {
	if (i < 2 || img[i + 1] != 0x08 || img[i + 4] != 0x9E)
	    continue;
	for (j = i + 5; j < len && img[j] == ' '; j++)
	    ;
	if (j >= len || img[j] < '0' || img[j] > '9')
	    continue;
	while (j < len && j < i + 80 && img[j])
	    j++;
	if (j >= len || img[j] || (img[i] | (img[i + 1] << 8)) < 0x801 + (j + 1 - i))
	    continue;
	out[0] = 0x01;
	out[1] = 0x08;
	memcpy(out + 2, img + i, len - i);
	return len - i + 2;
    }
    return 0;
}

/* How many images of a program are searched: the program as it is on the
 * tape, each time it is unpacked, and a program found in one. */
#define C64_MAX_PASSES 8

/* Unpack a C64 program (`len` bytes, its 2-byte load address in front)
 * and, if a Quill database turns up in it, lay it down as C64 memory with
 * the database at 0x804. Returns 0, changing nothing, if none does. */
static int c64_load_prg(const uchar *prg, long len)
{
    long addr, shift, inlen, moved;
    uchar *img, *in;
    uchar *pass[C64_MAX_PASSES];
    int npass, i;
    size_t outlen = 0;

    /* A program may be packed more than once: Africa Gardens is unpacked
     * into another packed program, and The Witch, Yellow Peril and The
     * Black Jewel into one that moves another into place. Unpack until
     * unp64 recognises no more, then look for the database in the last
     * result first, and in the program as it is on the tape last:
     * Seaphant's is not packed. */
    if (len < 3)
	return 0;
    img = calloc(UNP64_OUTPUT_CAPACITY, 1);
    if (!img)
	die("Out of memory.");
    inlen = len < 0x10000 ? len : 0x10000;
    memcpy(img, prg, inlen);
    pass[0] = in = img;
    npass = 1;
    while (npass < C64_MAX_PASSES)
    {
	img = calloc(UNP64_OUTPUT_CAPACITY, 1);
	if (!img)
	    break;
	if (!unp64(in, inlen, img, &outlen, NULL)
	    && !(outlen = (size_t)c64_moved_program(in, inlen, img))
	    && !(outlen = (size_t)c64_embedded_basic(in, inlen, img)))
	{
	    free(img);
	    break;
	}
	pass[npass++] = in = img;
	inlen = (long)outlen;
    }

    /* A header in place in any pass comes before a moved page. */
    img = NULL;
    moved = -1;
    for (i = npass - 1; i >= 0 && !img; i--)
	if (c64_find_db_shift(pass[i], 0x10000, &shift))
	    img = pass[i];
    for (i = npass - 1; i >= 0 && !img; i--)
	if (c64_find_moved_page(pass[i], &shift, &moved))
	    img = pass[i];
    for (i = 0; i < npass; i++)
	if (pass[i] != img)
	    free(pass[i]);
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

static void load_t64(void)
{
    long filelen, dataoff, datalen;
    ushort start;
    uchar *raw = read_whole_file(".t64", &filelen), *prg;
    int i, entries, found;

    if (filelen < 96 || memcmp(raw, "C64", 3) != 0)
	die("'%s' is not a C64 .t64 tape image.", inname);

    /* First directory entry is at offset 64: load address at +2, file data
     * offset (32-bit) at +8. */
    start   = raw[64 + 2] | (raw[64 + 3] << 8);
    dataoff = raw[64 + 8] | (raw[64 + 9] << 8) |
	      ((long)raw[64 + 10] << 16) | ((long)raw[64 + 11] << 24);
    if (dataoff < 96 || dataoff >= filelen)
	die("Bad file record in '%s'.", inname);
    datalen = filelen - dataoff;

    /* The file runs up to the next one in the image, if any: The Colour of
     * Magic's tape holds its four parts, and unp64 takes what follows the
     * first for part of it. The entries' end addresses are often wrong. */
    entries = raw[34] | (raw[35] << 8);
    for (i = 1; i < entries && 64 + 32 * i + 32 <= filelen; i++)
    {
	uchar *e = raw + 64 + 32 * i;
	long off = e[8] | (e[9] << 8) | ((long)e[10] << 16) | ((long)e[11] << 24);
	if (e[0] && off > dataoff && off - dataoff < datalen)
	    datalen = off - dataoff;
    }

    /* Rebuild a .PRG (2-byte load address + data) for unp64. */
    prg = malloc(datalen + 2);
    if (!prg)
	die("Cannot read .t64 file '%s'.", inname);
    prg[0] = start & 0xFF;
    prg[1] = (start >> 8) & 0xFF;
    memcpy(prg + 2, raw + dataoff, datalen);
    free(raw);
    found = c64_load_prg(prg, datalen + 2);
    free(prg);
    if (!found)
	die("No C64 Quill database found in '%s'.", inname);
    fprintf(stderr, ".t64 C64 Quill game loaded.\n");
}

/* --- C64 .D64 (1541 disk image) loading -------------------------------- *
 * c64diskimage reads the disk. Each PRG file, in the order of the
 * directory, is unpacked and searched as the program on a .T64 is, and the
 * first with a database is played. A disk may hold a game in parts (Bugsy,
 * Wolfman) or two games (Time and Space): that is the first. Some keep the
 * database as the Quill saved it, loaded at 0x800 by a loader of their own
 * (Aussie Adventure, Staff of Power). */

static void load_d64(void)
{
    long filelen;
    uchar *raw = read_whole_file(".d64", &filelen);
    DiskImage *di = di_create_from_data(raw, (size_t)filelen);
    char **names;
    int count, i, k;

    if (!di)
	die("'%s' is not a C64 disk image.", inname);
    names = di_get_all_file_names(di, &count);
    for (i = 0; i < count; i++)
    {
	size_t len;
	int type, found;
	uchar *prg = di_read_file_number(di, i, &len, &type);

	found = prg && type == 2 && c64_load_prg(prg, (long)len);
	free(prg);
	if (found)
	{
	    /* PETSCII: shifted capitals as capitals; codes some loaders put
	     * in front of a name to tell files apart are left out. */
	    char *p = names[i], *q = names[i];
	    for (; *p; p++)
	    {
		uchar c = (uchar)*p;
		if (c >= 0xC1 && c <= 0xDA)
		    c -= 0x80;
		if (c >= 0x20 && c < 0x7F)
		    *q++ = (char)c;
	    }
	    *q = 0;
	    fprintf(stderr, ".d64 C64 Quill game loaded from \"%s\".\n", names[i]);
	    break;
	}
    }
    for (k = 0; k < count; k++)
	free(names[k]);
    free(names);
    di_free(di);
    free(raw);
    if (i == count)
	die("No C64 Quill database found in '%s'.", inname);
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

/* Load a ZX Spectrum .tzx or .tap tape image (`tap`: a .tap, the blocks
 * with no block ids). Standard-loader games carry each CODE
 * block behind a tape header giving its load address; those are copied straight
 * into place, reconstructing the RAM image a real machine would hold after all
 * LOAD "" CODE calls. Custom turbo-loader games (e.g. Bugsy) instead store the
 * game as headerless blocks with a non-standard flag byte and no load address;
 * when the standard pass yields no Quill database, we fall back to
 * tzx_rebuild_custom, which self-locates the concatenated code blocks. A
 * loading screen (a ~6912-byte block) is captured into zxloadscreen. */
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

    if (!tap && (filelen < 10 || memcmp(raw, "ZXTape!\x1a", 8) != 0))
	die("'%s' is not a ZX Spectrum TZX tape image.", inname);

    arch = ARCH_SPECTRUM;

    img = calloc(0x10000, 1);
    owner = calloc(0x10000, 1);
    /* Worst case the whole file is one code image; +2 guards the W16 reads. */
    codebuf = malloc((size_t)filelen + 2);
    if (!img || !owner || !codebuf) die("Out of memory loading '%s'.", inname);

    pos = tap ? 0 : 10; /* skip 10-byte TZX header */

    while (pos < (size_t)filelen)
    {
	uchar id = tap ? 0 : raw[pos++];
	size_t dlen = 0;
	uchar *data = NULL;

	switch (id)
	{
	case 0: /* a .tap holds only the blocks: len(2) + data */
	    if (pos + 2 > (size_t)filelen) goto tzx_done;
	    dlen = raw[pos] | ((size_t)raw[pos+1] << 8);
	    data = raw + pos + 2;
	    pos += 2 + dlen;
	    if (pos > (size_t)filelen) goto tzx_done;
	    break;
	case 0x10: /* Standard Speed Data Block: pause(2) + len(2) + data */
	    if (pos + 4 > (size_t)filelen) goto tzx_done;
	    dlen = raw[pos+2] | ((size_t)raw[pos+3] << 8);
	    data = raw + pos + 4;
	    pos += 4 + dlen;
	    if (pos > (size_t)filelen) goto tzx_done;
	    break;
	case 0x11: /* Turbo Speed Data Block: 15 params + len(3) + data */
	    if (pos + 18 > (size_t)filelen) goto tzx_done;
	    dlen = raw[pos+15] | ((size_t)raw[pos+16] << 8) | ((size_t)raw[pos+17] << 16);
	    data = raw + pos + 18;
	    pos += 18 + dlen;
	    if (pos > (size_t)filelen) goto tzx_done;
	    break;
	case 0x20: pos += 2;                           continue; /* Pause */
	case 0x21: if (pos < (size_t)filelen) pos += 1 + raw[pos]; continue; /* Group Start */
	case 0x22:                                     continue; /* Group End */
	case 0x24: pos += 2;                           continue; /* Loop Start */
	case 0x25:                                     continue; /* Loop End */
	case 0x2A: pos += 4;                           continue; /* Stop if 48K mode */
	case 0x2B: pos += 5;                           continue; /* Set Signal Level */
	case 0x30: if (pos < (size_t)filelen) pos += 1 + raw[pos]; continue; /* Text Description */
	case 0x31: if (pos + 1 < (size_t)filelen) pos += 2 + raw[pos+1]; continue; /* Message */
	case 0x32: /* Archive Info: len(2) + data */
	    if (pos + 1 < (size_t)filelen) { size_t l = raw[pos] | ((size_t)raw[pos+1] << 8); pos += 2 + l; }
	    continue;
	case 0x33: /* Hardware Type: count + count*3 bytes */
	    if (pos < (size_t)filelen) pos += 1 + (size_t)raw[pos] * 3;
	    continue;
	case 0x35: /* Custom Info Block: id(16) + len(4) + data */
	    if (pos + 20 <= (size_t)filelen) {
		size_t l = raw[pos+16] | ((size_t)raw[pos+17] << 8) |
			   ((size_t)raw[pos+18] << 16) | ((size_t)raw[pos+19] << 24);
		pos += 20 + l;
	    }
	    continue;
	default:
	    goto tzx_done; /* unknown block type: stop walking */
	}

	if (dlen < 2 || !data) { pending_code = 0; pending_basic = 0; continue; }

	/* flag 0x00 and 19 bytes = a standard header block. Bajke's game is a
	 * headerless block with flag 0 too, the 48K from 0x4000. */
	if (data[0] == 0x00 && dlen == 19)
	{
	    /* Standard Spectrum tape header: flag(1) + type(1) + name(10) +
             * datalen(2) + param1/load-addr(2) + param2(2) + checksum(1) = 19 bytes */
	    pending_code = pending_basic = 0;
	    if (dlen >= 19 && data[1] == 0x03)        /* type 3 = CODE    */
	    {
		pending_addr = data[14] | ((ushort)data[15] << 8);
		pending_code = 1;
	    }
	    else if (dlen >= 19 && data[1] == 0x00)   /* type 0 = PROGRAM */
	    {
		pending_basic = 1;                    /* its data is the loader */
		if (curpart < 255)
		    curpart++;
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

	    if (data[0] == 0xFF && pending_code)      /* standard CODE data */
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

tzx_done:
    free(owner);
    /* Standard-loader game? The CODE blocks are already in place. Otherwise
     * rebuild from the gathered custom-loader code blocks. */
    if (moved)
    {
	memset(img, 0, 0x10000);
	if (!tzx_rebuild_custom(img, moved, movedlen))
	    memset(img, 0, 0x10000);
    }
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
}

/* --- Amstrad CPC tapes and disks, and Spectrum +3 disks ------------------ *
 * A CPC game is a binary file the runner loads below its database, which is
 * at 0x1BD1 in every one (the CPCEMU snapshots, and the files on tape and
 * disk: some load at 0x0898, the runner and the database, others at 0x0E48).
 * The first file that has a database there is the game: on a disk or tape of
 * several parts, part 1. */

#define CPC_DB 0x1BD1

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
 * last record is in, the image is tried. */
static void load_cdt(void)
{
    long filelen;
    uchar *raw = read_whole_file(".cdt", &filelen);
    uchar *img = calloc(0x10000, 1);
    size_t pos = 10, end = (size_t)filelen;
    unsigned rec_at = 0, rec_len = 0;
    int rec_binary = 0, rec_last = 0, have_header = 0, found = 0;

    if (!img)
	die("Out of memory loading '%s'.", inname);
    if (filelen < 10 || memcmp(raw, "ZXTape!\x1a", 8) != 0)
	die("'%s' is not a CPC .cdt tape image.", inname);

    while (pos < end && !found)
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
		found = 1;
	}
    }
done:
    if (!found)
	die("No Quill database found in '%s' (unsupported tape loader?).", inname);
    cpc_take(img);
    free(img);
    free(raw);
    glk_put_string(".cdt tape image loaded.\n");
}

/* A disk image (.dsk), standard or extended CPCEMU: a sector by its track,
 * side and id, or NULL. */
static const uchar *dsk_sector(const uchar *raw, size_t len, int track,
			       int side, int id, size_t *size)
{
    int ext = !memcmp(raw, "EXTENDED", 8), sides = raw[0x31] ? raw[0x31] : 1;
    int tracks = raw[0x30], t, s, n;
    size_t off = 0x100, tsize;

    for (t = 0; t < tracks * sides; t++, off += tsize)
    {
	const uchar *ti = raw + off;
	size_t p;

	tsize = ext ? (size_t)raw[0x34 + t] << 8 : (size_t)(raw[0x32] | raw[0x33] << 8);
	if (!tsize)
	    continue;
	if (off + 0x100 > len || memcmp(ti, "Track-Info", 10))
	    return NULL;
	if (t != track * sides + side)
	    continue;
	n = ti[0x15];
	for (s = 0, p = off + 0x100; s < n && 0x18 + 8 * s + 8 <= 0x100; s++)
	{
	    const uchar *e = ti + 0x18 + 8 * s;
	    size_t ssize = ext ? (size_t)(e[6] | e[7] << 8) : (size_t)128 << (ti[0x14] & 7);

	    if (e[2] == id)
	    {
		if (p + 512 > len || ssize < 512)
		    return NULL;
		*size = 512;
		return raw + p;
	    }
	    p += ssize;
	}
	return NULL;
    }
    return NULL;
}

/* The 1K block `b` of an AMSDOS or +3DOS disk, 9 sectors of 512 bytes a
 * track from `first`, the directory's track. Missing sectors read as 0xE5. */
static void dsk_block(const uchar *raw, size_t len, int dirtrack, int first,
		      unsigned b, uchar *out)
{
    int k;

    for (k = 0; k < 2; k++)
    {
	unsigned ls = b * 2 + k;
	size_t size;
	const uchar *sec = dsk_sector(raw, len, dirtrack + (int)(ls / 9), 0,
				      first + (int)(ls % 9), &size);

	if (sec)
	    memcpy(out + 512 * k, sec, 512);
	else
	    memset(out + 512 * k, 0xE5, 512);
    }
}

/* A disk's files, in the order of their first directory entries: each is
 * read whole, from its extents in order, and tried. An AMSDOS binary file is
 * tried as a CPC game, a +3DOS CODE file as a Spectrum one, whose database
 * must fit the file at its address, and a file with no header as a
 * headerless tape block: the Zenobi disks of April 7th and others hold the
 * game as such a file, beside banks for a 128K runner, whose database
 * points outside its file. */
static void load_dsk(void)
{
    long filelen;
    uchar *raw = read_whole_file(".dsk", &filelen);
    size_t len = (size_t)filelen, size;
    uchar dir[2048], *img = calloc(0x10000, 1), *data = malloc(0x10000 + 0x400);
    const uchar *s0;
    int first = 0xC1, dirtrack = 0, i, j, x, found = 0;

    if (!img || !data)
	die("Out of memory loading '%s'.", inname);
    if (len < 0x100 || (memcmp(raw, "MV - CPC", 8) && memcmp(raw, "EXTENDED", 8)))
	die("'%s' is not a CPC or +3 .dsk disk image.", inname);

    /* The lowest sector id on track 0 tells the format: 0xC1 data (no
     * reserved tracks), 0x41 system (two), 0x01 +3 (as its boot sector
     * says, usually one). */
    for (first = 0x01; first <= 0xC1; first += 0x40)
	if ((s0 = dsk_sector(raw, len, 0, 0, first, &size)) != NULL)
	    break;
    if (first == 0x41)
	dirtrack = 2;
    else if (first == 0x01)
	dirtrack = s0 && s0[0] <= 3 && s0[5] ? s0[5] : 1;
    dsk_block(raw, len, dirtrack, first, 0, dir);
    dsk_block(raw, len, dirtrack, first, 1, dir + 1024);

    for (i = 0; i < 64 && !found; i++)
    {
	const uchar *e = dir + 32 * i;
	size_t n = 0, recs = 0;

	if (e[0] > 15)
	    continue;
	for (j = 0; j < i; j++)	/* tried with its first entry */
	    if (dir[32 * j] == e[0] && !memcmp(dir + 32 * j + 1, e + 1, 11))
		break;
	if (j < i)
	    continue;
	for (x = 0; x < 64 && n < 0x10000; x++)	/* its extents, in order */
	    for (j = 0; j < 64; j++)
	    {
		const uchar *f = dir + 32 * j;
		int k;

		if (f[0] != e[0] || memcmp(f + 1, e + 1, 11) || f[12] != x)
		    continue;
		recs += f[15];	/* its 128-byte records */
		for (k = 0; k < 16 && f[16 + k] && n + 1024 <= 0x10000 + 0x400; k++)
		{
		    dsk_block(raw, len, dirtrack, first, f[16 + k], data + n);
		    n += 1024;
		}
		break;
	    }
	if (n < 128)
	    continue;
	memset(img, 0, 0x10000);
	if (amsdos_header(data) && (data[18] & 0x0E) == 2)
	{
	    img_put(img, data[21] | data[22] << 8, data + 128,
		    (size_t)(data[64] | data[65] << 8));
	    if (cpc_db_fits(img))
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
	else if (recs * 128 <= n && tzx_rebuild_custom(img, data, recs * 128))
	{
	    /* A file with no header, which the game's own loader reads to
	     * where it belongs: April 7th's APRILC. It is placed as a
	     * headerless tape block is. */
	    zx_take(img);
	    found = 1;
	}
    }
    free(img);
    free(data);
    free(raw);
    if (!found)
	die("No Quill database found in '%s'.", inname);
    glk_put_string(".dsk disk image loaded.\n");
}

/* Whether `name` ends in `ext`, in any case. */
static int has_extension(const char *name, const char *ext)
{
    size_t n = strlen(name), e = strlen(ext);
    return n >= e && !strcasecmp(name + n - e, ext);
}

void load_game_file(void)
{
    /* A Spectrum's RAM from 0x5C00 up, unless the loader says otherwise. */
    arch     = ARCH_SPECTRUM;
    mem_base = 0x5C00;
    mem_size = 0xA400;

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
