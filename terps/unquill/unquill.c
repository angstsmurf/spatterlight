/* Pull Quill data from a .SNA file.  *
* Output to stdout.                  */

/* Format of the Quill database:

Somewhere in memory (6D04h for vanilla Quill with no Illustrator/Patch/Press)
there is a colour definition table:

DEFB	10h,ink,11h,paper,12h,flash,13h,bright,14h,inverse,15h,over
DEFB	border

We use this as a magic number to find the Quill database in memory. After
the colour table is a table of values:

DEFB	no. of objects player can carry at once
DEFB	no. of objects
DEFB	no. of locations
DEFB	no. of messages

then a table of pointers:

DEFW	rsptab	;Response table
DEFW	protab	;Process table
DEFW	objtop	;Top of object descriptions
DEFW	loctop	;Top of locations.
DEFW	msgtop	;Top of messages.
**
DEFW	conntab	;Table of connections.
DEFW	voctab	;Table of words.
DEFW	oloctab	;Table of object inital locations.
DEFW	free	;[Early] Start of free memory
;[Late]  Word/object mapping
DEFW	freeend	;End of free memory
DEFS	3	;?
DEFB	80h,dict ;Expansion dictionary (for compressed games).
;Dictionary is stored in ASCII, high bit set on last
;letter of each word.
rsptab:	...		     ;response	- both stored as: DB verb, noun
protab: ...          ;process                     DW address-of-handler
;                               terminated by verb 0.
Handler format is:
DB conditions...0FFh
DB actions......0FFh
objtab:	...		;objects	- all are stored with all bytes
objtop:	DEFW	objtab        complemented to deter casual hackers.
DEFW    object1
DEFW    object2 etc.
loctab:	...		;locations       Texts are terminated with 0E0h
loctop:	DEFW    loctab           (ie 1Fh after decoding).
DEFW    locno1
DEFW    locno2 etc.
msgtab:	...		;messages
msgtop:	DEFW    msgtab
DEFW    mess1
DEFW    mess2 etc.
conntab: ...    ;connections    - stored as DB WORD,ROOM,WORD,ROOM...
each entry is terminated with 0FFh.

voctab: ...		;vocabulary     - stored as DB 'word',number - the
word is complemented to deter hackers.
Table terminated with a word entry all
five bytes of which are 0 before
decoding.
oloctab: ...    ;initial locations of objects. 0FCh => not created
0FDh => worn
0FEh => carried
0FFh => end of table

In later games (those made with Illustrator?), there is an extra byte 
(the number of system messages) after the number of messages, and at 
the label ** the following word is inserted:

DEFW    systab  ;Points to word pointing to table of system
;messages.
systab: DEFW    sysm0
DEFW    sysm1 etc.

The address of the user-defined graphics is stored at 23675. In "Early" games,
the system messages are at UDGs+168.

CPC differences:

* I don't know where the UDGs are.
* Strings are terminated with 0xFF (0 after decoding) rather than 0xE0 
(0x1F).
* No Spectrum colour codes in strings. Instead, the 
code 0x14 means "newline" and 0x09 means "toggle reverse video".
There are other CPC colour codes in the range 0x01-0x0A, but I don't
know their meaning.
* I have assumed that the database always starts at 0x1BD1, which it does 
in the snapshots I have examined.

Commodore 64 differences:

* I don't know where the UDGs are.
* Strings are terminated with 0xFF (0 after decoding) rather than 0xE0 
(0x1F).
* No Spectrum colour codes in strings. 
* I have assumed that the database always starts at 0x0804, which it does 
in the snapshots I have examined.


*/


#define MAINMODULE
#include "unquill.h"    /* Function prototypes */

#include <setjmp.h>
#include <sys/stat.h>
#include <getopt.h>
#include <strings.h>

#include "decompressz80.h"
#include "zx_title.h"   /* shared ZX loading-screen title renderer */

/* unp64 (terps/unp64) C interface: decompress a crunched C64 program image.
 * Used to unpack the self-extracting program inside a .T64 tape image. */
#include "../unp64/unp64_interface.h"

extern glui32 gli_determinism;
#ifdef SPATTERLIGHT
extern int gli_enable_graphics;
extern int gli_slowdraw;
extern int gli_sa_delays;
extern int gli_voiceover_on;	/* VoiceOver is running */
#endif

static ushort ucptr;

/* A ZX Spectrum loading screen (SCREEN$) is a 6912-byte dump of the display
 * file: 6144 bytes of bitmap followed by 768 bytes of colour attributes (one
 * byte per 8x8 cell). When we load a .z80 snapshot we keep a copy here so it
 * can be shown as a title image before the game starts. NULL when absent.
 * The format geometry (ZX_SCREEN_SIZE, ZX_BITMAP_SIZE, ZX_SCREEN_WIDTH/HEIGHT,
 * ZX_SCREEN_COLS) and the decode helpers come from decompressz80.h. */
static uchar *zxloadscreen = NULL;

__attribute__((noreturn)) void die(char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    va_end(ap);
    glk_put_string("\n\n*** Fatal Error ***\n\n");
    glk_put_string(buf);
    glk_exit();
}

void glk_printf(char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    va_end(ap);
    glk_put_string(buf);
}

/* --- Transcript (scripting) --------------------------------------------- *
 * The "#transcript" meta-command toggles a running transcript of the session.
 * We use mainwin's echo stream: while it is set, the Glk library copies
 * everything printed to the window — and the echo of every command the player
 * types — to the stream, which is all a transcript needs. mainwin is opened
 * once (before the play loop) and never replaced during play, so the echo
 * stream survives "play again" and undo-after-death without re-attaching. */
static strid_t scriptstr = NULL;

void script_toggle(void)
{
    frefid_t fref;

    if (scriptstr)		/* currently scripting: stop */
    {
	/* Printed before detaching so it lands in the transcript itself. */
	glk_put_string("\n[Transcript stopped.]\n");
	glk_window_set_echo_stream(mainwin, NULL);
	glk_stream_close(scriptstr, NULL);
	scriptstr = NULL;
	return;
    }

    fref = glk_fileref_create_by_prompt(fileusage_Transcript | fileusage_TextMode,
					filemode_Write, 0);
    if (!fref)			/* user cancelled the file prompt */
	return;
    scriptstr = glk_stream_open_file(fref, filemode_Write, 0);
    glk_fileref_destroy(fref);
    if (!scriptstr)
    {
	glk_put_string("\n[Could not start a transcript.]\n");
	return;
    }
    glk_window_set_echo_stream(mainwin, scriptstr);
    /* Printed after attaching so the transcript opens with this marker. */
    glk_put_string("\n[Transcript started.]\n");
}

/* The only command-line argument is the filename. */
glkunix_argumentlist_t glkunix_arguments[] = {
    { "-r", glkunix_arg_ValueFollows, "-r: Restore a save file." },
    { "-l", glkunix_arg_NoValue, "-l: Attempt to interpret as a 'later' type Quill file." },
    { "", glkunix_arg_ValueFollows, "filename: The game file to load." },
    { NULL, glkunix_arg_End, NULL }
};

void usage(char *title)
{
    fprintf(stderr,"UnQuill v" VERSION ". Play .SNA snapshots of Quill adventure games.\n");
    fprintf(stderr,"Usage: %s [-l] [-r file.sav] game\n", title);
    fprintf(stderr,"    -l           -- Attempt to interpret as a 'later' type Quill file.\n");
    fprintf(stderr,"    -r file.sav  -- restore a saved game\n");
    exit(1);
}

int glkunix_startup_code(glkunix_startup_t *data)
{
//    char *restorefile;
    int c;

#ifdef SPATTERLIGHT
    /* Identify ourselves so save/work files land in "UnQuill Files" rather
     * than the "(null) Files" fallback a default "Unknown" program name
     * produces (see glkimp fileref.m gFolderMap). */
    garglk_set_program_name("UnQuill");
#endif


    while ((c = getopt(data->argc, data->argv, "lr:")) != -1)
    {
	switch (c)
	{
	    case 'l': dbver = 10; break;
	    case 'r':
//            restorefile = optarg;
            break;
	    default: usage(data->argv[0]); break;
	}
    }
    
    if (data->argc == optind)
	usage(data->argv[0]);
    
    inname = data->argv[optind];
    
    if ((infile = fopen(inname,"rb")) == NULL)
    {
	fprintf(stderr, "Cannot open file '%s'\n", inname);
	return FALSE;
    }
    
    return TRUE;
}

static jmp_buf myenv;

/* Load a .z80 snapshot (the common Spectrum emulator format, which the
 * plain .SNA reader below cannot handle because it is usually compressed).
 * We decompress the whole 48K image with the shared decompressz80 library
 * and copy the part the Quill engine cares about (0x5C00 upwards) into
 * zxmemory, exactly as the .SNA path does. */
static void load_z80(void)
{
    long filelen;
    uchar *raw;
    uchar *uncompressed;
    size_t len;

    {
        struct stat st;
        if (fstat(fileno(infile), &st) != 0)
            die("Cannot read .z80 file '%s'.", inname);
        filelen = st.st_size;
    }

    raw = malloc(filelen);
    if (!raw || fread(raw, filelen, 1, infile) != 1)
    {
	die("Cannot read .z80 file '%s'.", inname);
    }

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
static void show_zx_loadscreen(void)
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

/* The Illustrator location graphics (vector picture decoding and the Glk
 * graphics-window plumbing) live in illustrator.c. draw_location_graphic() and
 * pic_relayout() are declared in unquill.h; statuswin (defined with the status
 * window code below) is shared with that file. */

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

/* Decode the C64 Quill text record at image offset idx (bytes complemented,
 * terminated by the byte that decodes to zero) and return the percentage of
 * printable characters in [0,100], or -1 if it never terminates / is out of
 * range. */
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
	cch &= 0x7F;
	if (cch == ' ' || (cch >= 9 && cch <= 13) || (cch >= 32 && cch < 127))
	    good++;
	len++;
    }
    return -1;
}

/* Scan a decompressed C64 image for the Quill database header. The header is
 * not necessarily at 0x804 in the freshly-decompressed image (the game copies
 * itself up at runtime), so we find the offset H whose header decodes valid
 * system messages and locations, and return the shift S = 0x804 - H that puts
 * the database at 0x804. Returns 1 and sets *shift on success. */
static int c64_find_db_shift(uchar *img, long size, long *shift)
{
    long H;
    for (H = 0; H < 0x2000; H++)
    {
	uchar car = img[H], nloc = img[H + 2], nmsg = img[H + 3], nsys = img[H + 4];
	long S = 0x804 - H;
	long loctop, msgtop, sysbase;
	int i, total, ok;

	if (!(car >= 1 && car <= 40 && nloc >= 8 && nmsg >= 8 &&
	      nsys >= 8 && nsys <= 64))
	    continue;
	loctop  = safe_word(img, size, H + 11);
	msgtop  = safe_word(img, size, H + 13);
	sysbase = safe_word(img, size, H + 15);
	if (loctop < 0x801 || msgtop < 0x801 || sysbase < 0x801)
	    continue;

	/* System messages 1..4 are fixed Quill strings; they must decode. */
	ok = 1;
	for (i = 1; i <= 4 && ok; i++)
	{
	    long ptr = safe_word(img, size, (sysbase - S) + 2 * i);
	    if (ptr < 0 || c64_text_clean(img, size, ptr - S) < 90)
		ok = 0;
	}
	if (!ok)
	    continue;

	/* Nearly all locations must decode cleanly (allow a few oddities). */
	total = 0;
	for (i = 0; i < nloc; i++)
	{
	    long ptr = safe_word(img, size, (loctop - S) + 2 * i);
	    if (ptr >= 0 && c64_text_clean(img, size, ptr - S) >= 90)
		total++;
	}
	if (total < nloc - nloc / 20)
	    continue;

	*shift = S;
	return 1;
    }
    return 0;
}

static void load_t64(void)
{
    long filelen, dataoff, datalen, addr, shift;
    ushort start;
    uchar *raw, *prg, *img;
    size_t outlen = 0;

    {
	struct stat st;
	if (fstat(fileno(infile), &st) != 0)
	    die("Cannot read .t64 file '%s'.", inname);
	filelen = st.st_size;
    }

    raw = malloc(filelen);
    if (!raw || fread(raw, filelen, 1, infile) != 1)
	die("Cannot read .t64 file '%s'.", inname);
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

    /* Rebuild a .PRG (2-byte load address + data) for unp64. */
    prg = malloc(datalen + 2);
    if (!prg)
	die("Cannot read .t64 file '%s'.", inname);
    prg[0] = start & 0xFF;
    prg[1] = (start >> 8) & 0xFF;
    memcpy(prg + 2, raw + dataoff, datalen);
    free(raw);

    img = calloc(0x10000, 1);
    if (!img)
    {
	free(prg);
	die("Cannot read .t64 file '%s'.", inname);
    }
    if (!unp64(prg, datalen + 2, img, &outlen, NULL))
    {
	free(prg);
	free(img);
	die("Could not decompress the C64 program in '%s'.", inname);
    }
    free(prg);

    if (!c64_find_db_shift(img, 0x10000, &shift))
    {
	free(img);
	die("No C64 Quill database found in '%s'.", inname);
    }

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
    free(img);

    fprintf(stderr, ".t64 C64 Quill game loaded.\n");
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

/* Scan an absolute 64K Spectrum image for the Quill database signature.
 * Returns its address, or 0 if absent. Matches the search range used by the
 * main loader. */
static ushort zx_img_signature(const uchar *img)
{
    ushort n;
    for (n = 0x5C00; n < 0xFFF5; n++)
        if (zx_signature(img + n))
            return n;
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
    unsigned base, top;
    int      late;

    if (codelen < 16 || codelen > 0xC000) return 0;  /* must fit RAM at 0x4000+ */

    /* Find the Quill signature within the concatenated code image. */
    for (sigoff = 0; sigoff + 11 < codelen; sigoff++)
        if (zx_signature(codebuf + sigoff))
            break;
    if (sigoff + 11 >= codelen) return 0;            /* no database here */

    /* Highest base that still keeps the whole image inside the 64K address
     * space; walk downward and take the first self-consistent placement. */
    top = (unsigned)(0x10000 - codelen);
    for (base = top; base >= 0x4000; base--)
        for (late = 1; late >= 0; late--)
            if (zx_quill_consistent(codebuf, codelen, sigoff, base, late))
            {
                memcpy(img + base, codebuf, codelen);
                return 1;
            }
    return 0;
}

/* Load a ZX Spectrum .tzx tape image. Standard-loader games carry each CODE
 * block behind a tape header giving its load address; those are copied straight
 * into place, reconstructing the RAM image a real machine would hold after all
 * LOAD "" CODE calls. Custom turbo-loader games (e.g. Bugsy) instead store the
 * game as headerless blocks with a non-standard flag byte and no load address;
 * when the standard pass yields no Quill database, we fall back to
 * tzx_rebuild_custom, which self-locates the concatenated code blocks. A
 * loading screen (a ~6912-byte block) is captured into zxloadscreen. */
static void load_tzx(void)
{
    long filelen;
    uchar *raw;
    size_t pos;
    int pending_code = 0;     /* preceded by a standard CODE header        */
    int pending_basic = 0;    /* next data block is the BASIC loader        */
    ushort pending_addr = 0;
    uchar *img;               /* absolute 64K Spectrum image we assemble   */
    uchar *codebuf;
    size_t codelen = 0;

    {
        struct stat st;
        if (fstat(fileno(infile), &st) != 0)
            die("Cannot read .tzx file '%s'.", inname);
        filelen = st.st_size;
    }

    raw = malloc(filelen);
    if (!raw || fread(raw, filelen, 1, infile) != 1)
        die("Cannot read .tzx file '%s'.", inname);

    if (filelen < 10 || memcmp(raw, "ZXTape!\x1a", 8) != 0)
        die("'%s' is not a ZX Spectrum TZX tape image.", inname);

    arch = ARCH_SPECTRUM;

    img = calloc(0x10000, 1);
    /* Worst case the whole file is one code image; +2 guards the W16 reads. */
    codebuf = malloc((size_t)filelen + 2);
    if (!img || !codebuf) die("Out of memory loading '%s'.", inname);

    pos = 10; /* skip 10-byte TZX header */

    while (pos < (size_t)filelen)
    {
        uchar id = raw[pos++];
        size_t dlen = 0;
        uchar *data = NULL;

        switch (id)
        {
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

        if (data[0] == 0x00) /* flag 0x00 = standard header block */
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
                pending_basic = 1;                    /* its data is the loader */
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
                size_t n = paylen;
                if (n > (size_t)(0x10000 - pending_addr))
                    n = (size_t)(0x10000 - pending_addr);
                memcpy(img + pending_addr, payload, n);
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
    /* Standard-loader game? The CODE blocks are already in place. Otherwise
     * rebuild from the gathered custom-loader code blocks. */
    if (!zx_img_signature(img) && !tzx_rebuild_custom(img, codebuf, codelen))
    {
        free(img);
        free(codebuf);
        free(raw);
        die("No Quill database found in '%s' (unsupported tape loader?).",
            inname);
    }

    /* Hand the running RAM window (0x5C00..0xFFFF) to the interpreter exactly
     * as the .SNA path does, so the early/later database autodetection (which
     * relies on out-of-range reads below mem_base triggering a retry) works. */
    mem_base = 0x5C00;
    mem_size = 0xA400;
    memset(zxmemory, 0, sizeof(zxmemory));
    memcpy(zxmemory, img + mem_base, mem_size);

    free(img);
    free(codebuf);
    free(raw);
    glk_put_string(".tzx tape image loaded.\n");
}

/* Whether a Spectrum database at `zxptr` reads as an early game: its table
 * pointers, and those of every location and message, all in RAM. A later
 * database read this way (its header has one byte more) points below RAM
 * somewhere, which zmem() would otherwise find only once the game was being
 * played, after Very Big Cave had printed a screen of misread text. */
/* Whether a Spectrum database at `zxptr` reads as an early game: its table
 * pointers, and those of every location and message, all in RAM. A later
 * database read this way (its header has one byte more) points outside RAM
 * somewhere, which zmem() would otherwise find only once the game was being
 * played, after Very Big Cave had printed a screen of misread text. */

/* A byte or word of the snapshot, or -1 outside it (where zmem() would
 * longjmp). */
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
    int n, i, nloc_ = probe_byte(zxptr + 2), nmsg_ = probe_byte(zxptr + 3);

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
    return 1;
}

static void font_init(void);

void glk_main(void)
{
    ushort n, seekpos;
    ushort zxptr = 0;
    
    /* Set up GLK window. */
    
    mainwin = glk_window_open(0, 0, 0, wintype_TextBuffer, 0);
    if (!mainwin)
    {
	fprintf(stderr, "could not create glk window!\n");
	exit(1);
    }
    glk_set_window(mainwin);
    
    /* Load the snapshot. To save space, we ignore the printer
    buffer and the screen, which can contain nothing of value. */

    arch       = ARCH_SPECTRUM;
    seekpos    = 0x1C1B;	/* Number of bytes to skip in the file */
    mem_base   = 0x5C00;	/* First address loaded */
    mem_size   = 0xA400;	/* Number of bytes to load from it */
    mem_offset = 0x3FE5;	/* Load address of snapshot in host system memory */

    /* .z80 snapshots are a different (and usually compressed) format, so
    they get their own loader. Everything else is a raw .SNA-style dump. */
    {
	size_t namelen = strlen(inname);

	if (namelen >= 4 && !strcasecmp(inname + namelen - 4, ".z80"))
	{
	    load_z80();
	}
	else if (namelen >= 4 && !strcasecmp(inname + namelen - 4, ".t64"))
	{
	    load_t64();
	}
	else if (namelen >= 4 && !strcasecmp(inname + namelen - 4, ".tzx"))
	{
	    load_tzx();
	}
	else
	{
	    /* << v0.7: Check for CPC6128 format */

	    if (fread(snapid, sizeof(snapid), 1, infile) != 1)
	    {
		die("Not in Spectrum, CPC or C64 snapshot format.");
	    }

	    /* CPCEMU snapshot */
	    if (!memcmp(snapid, "MV - SNA", 9))
	    {
		arch = ARCH_CPC;

		seekpos    = 0x1C00;
		mem_base   = 0x1B00;
		mem_size   = 0xA500;
		mem_offset = -0x100;
		dbver = 10;	/* CPC engine is equivalent to the "later" Spectrum one. */

		glk_put_string("CPC snapshot signature found.\n");
	    }

	    /* VICE snapshot */
	    if (!memcmp(snapid, "VICE Snapshot File\032", 19))
	    {
		arch = ARCH_C64;

		seekpos    =  0x874;
		mem_base   =  0x800;
		mem_size   = 0xA500;
		mem_offset =  -0x74;
		dbver = 5;	/* C64 engine is between the two Spectrum ones. */

		glk_put_string("C64 snapshot signature found.\n");
	    }

	    /* >> v0.7 */

	    /* Skip screen/printer buffer/registers and load the rest */

	    if (fseek(infile,seekpos,SEEK_SET))
	    {
		perror(inname);
		exit(1);
	    }

	    /* Load file */

	    if (fread(zxmemory, mem_size, 1, infile) != 1)
	    {
		perror (inname);
		exit(1);
	    }
	}
    }
    
    /* .SNA read ok. Find a Quill signature */
    
    switch(arch)
    {
	case ARCH_SPECTRUM:
	    
	    /* I could _probably_ assume that the Spectrum database is 
	    * always at one location for "early" and another for "late"
	    * games. But this method is safer. */
	    
	    for (n = 0x5C00; n < 0xFFF5; n++)
	    {
		uchar sig[12];
		int k;

		for (k = 0; k < 12; k++)
		    sig[k] = zmem(n + k);
		if (zx_signature(sig))
		{
		    fprintf(stderr, "Quill signature found.\n");
		    found = 1;
		    zxptr = n + 13;
		    break;
		}
	    }
	    break;
	    
	case ARCH_CPC: 
	    found = 1;
	    zxptr = 0x1BD1;	/* From guesswork: CPC Quill files always seem to start at 0x1BD1 */
	    break;
	    
	case ARCH_C64: 
	    found = 1;
	    zxptr = 0x804;	/* From guesswork: C64 Quill files always seem to start at 0x804 */
	    break;
    }
    
    if (!found)
    {
	die("%s does not seem to be a valid Quill .SNA file. "
	    "If you know it is, you have found a bug.", inname);
    }
  
    
    if (arch == ARCH_SPECTRUM && !dbver && !early_layout_fits(zxptr))
	dbver = 10;

    /* If we later bomb on an invalid address, come back here and try with the -l option */
    if (setjmp(myenv))
    {
	if (dbver == 10)
	{
	    die("Invalid address requested.");
	}
	else
	{
	    fprintf(stderr, "Retrying as a later version game.\n");
	    dbver = 10;
	}
    }
        
    /* Setup memory and tables */
    
    /* The UDGs: where the UDG system variable points, which the runtime sets
     * to the start of its database. A snapshot taken before that (Galaxias,
     * Robin of Sherlock, The Big Sleaze, Bored of the Rings parts 2 and 3) or
     * a tape (Bugsy) still has the ROM's default 0xFF58, a copy of its letters
     * A-U, or 0. A later database then starts 169 bytes before the signature,
     * with its UDGs, as Quengle reads them. */
    udgbase = zword(23675);
    if (arch == ARCH_SPECTRUM && dbver && (udgbase < 0x5C00 || udgbase == 0xFF58))
	udgbase = zxptr - 13 - 169;
    font_init();	/* the font it prints in */

    ucptr   = zxptr;
    maxcar1 = maxcar = zmem (zxptr);	/* Player's carrying capacity */
    nobj             = zmem (zxptr +  1);	/* No. of objects */
    nloc             = zmem (zxptr +  2);	/* No. of locations */
    nmsg             = zmem (zxptr +  3);	/* No. of messages */
    if (dbver)
    {
	++zxptr;
	nsys     = zmem (zxptr +  3);	/* No. of system messages */
	vocab    = zword(zxptr + 18);	/* Words list */
	dict     = zxptr + 29;		/* Expansion dictionary */
    }
    else vocab = zword(zxptr + 16);
    
    resptab            = zword(zxptr +  4);
    proctab            = zword(zxptr +  6);
    objtab             = zword(zxptr +  8);
    loctab             = zword(zxptr + 10);
    msgtab             = zword(zxptr + 12);
    if (dbver) sysbase = zword(zxptr + 14);
    else       sysbase = udgbase + 168; /* Just after the UDGs */
    conntab            = zword(zxptr + 14 + ( dbver ? 2 : 0));
    if(dbver) objmap   = zword(zxptr + 22);
    postab             = zword(zxptr + 18 + ( dbver ? 2 : 0 ));

    /* Show the loading-screen picture (from a .z80 snapshot), if any, before
     * the game text starts. */
    show_zx_loadscreen();

    /* Run the game */

    glk_put_string("\n");
    
    outfile = stderr;
    running = 1;
   
    ramsave[0x100] = 0; /* No position RAMsaved */
    
    while (running)
    {
	estop = 0;
	if (!gli_determinism)
	    set_erkyrath_random(0);
	else
	    set_erkyrath_random(1234);
	oopt  = 'T';        /* Outputs in plain text */
	undo_reset();	/* a brand-new game has no undo history */
	initgame();	/* Initialise the game */
resume:
	playgame(zxptr); /* Play it */
	if (estop)
	{
	    estop=0;	/* Emergency stop operation, game restarts */
	    continue;   /* automatically */
	}
	sysmess(13);
	opch32('\n');
	/* The game's "would you like to play again?" message is the first prompt
	 * after death; besides yes/no it also accepts "#undo", which rolls back
	 * to the move before the game ended and resumes the same game without
	 * re-initialising (and so without replaying any intro). */
	switch (end_game_prompt())
	{
	case END_UNDO:
	    goto resume;
	case END_QUIT:
	    running = 0;
	    sysmess(14);
	    break;
	case END_AGAIN:
	default:
	    break;	/* loop round and start a fresh game */
	}
    }

    /* Flush and close any open transcript before we leave. */
    if (scriptstr)
    {
	glk_window_set_echo_stream(mainwin, NULL);
	glk_stream_close(scriptstr, NULL);
	scriptstr = NULL;
    }

    glk_put_string("\n");
}



/* All Spectrum memory accesses are routed through this procedure.
* If TINY is defined, this accesses the .sna file directly.
*/
uchar zmem(ushort addr)
{
    if (addr < mem_base || (arch != ARCH_SPECTRUM &&
			    (addr >= (mem_base + mem_size))))
    {
	/* On the Spectrum this is normally just the early-format (dbver 0)
	 * database probe overrunning; we longjmp back and retry as a later
	 * game, so stay silent here. The alarming diagnostic is only useful
	 * for the non-recoverable cases (other architectures, or a Spectrum
	 * game that has already failed the retry, handled at the setjmp). */
	if (arch != ARCH_SPECTRUM)
	{
	    glk_printf("\n\n*** Invalid address %4.4x requested ***\n\n", addr);
	    glk_put_string("Probably not a Quilled game.\n");
	    glk_exit();
	}
	longjmp(myenv, 1);
    }
    
    return zxmemory[addr - mem_base];
}



ushort zword(ushort addr)
{
    return (ushort)(zmem(addr) + (256 * zmem(addr + 1)));
}



void dec32(ushort v)
{
    char decbuf[6];
    int i;
    
    sprintf(decbuf,"%d",v);
    i=0;
    while (decbuf[i]) opch32(decbuf[i++]);
}


/* --- The location's description ------------------------------------------ *
 * The location description and the list of objects present are captured and
 * then printed in the main buffer, laid out as the Spectrum's screen when
 * they have graphics characters in them (status_end). */

/* A text grid kept at no height, to measure the grid font by. Shared with
 * illustrator.c, which splits this window's parent to place the picture
 * window above the whole text stack. */
winid_t statuswin = NULL;

/* While capturing, description output produced through put_ch()/put_str() (and
 * therefore through opch32(), oneitem() and listat()) is collected into capbuf
 * instead of being sent to a window, ready to be laid out. */
static int    status_capture = 0;
static char  *capbuf = NULL;
static size_t caplen = 0, capcap = 0;

/* A graphics character is kept in capbuf as CAP_GLYPH and its code: The
 * Boggit's opening screen, its location 0, has them. */
#define CAP_GLYPH '\x01'
static int    cap_glyphs = 0;

/* A colour code (INK, PAPER, BRIGHT, INVERSE) in the description is kept in
 * rawbuf as CAP_ATTR and the attribute it leaves PRINT using: ink in bits
 * 0-2, paper 3-5, bright 6 and inverse 7, as the Spectrum's attribute byte
 * but with inverse where flash goes. Flash and over are ignored. Sub Sunk
 * draws each location's picture with coloured spaces and graphics this way. */
#define CAP_ATTR '\x02'
static uchar  cap_attr = 0x38;

/* The same description as the characters reached opch32() and opgfx(),
 * before its spaces and line feeds were folded: such a description is laid
 * out on the Spectrum's 32 columns (The Boggit centres its lines with spaces
 * and PRINT-comma tabs and stacks glyphs into letters two rows tall), so it is
 * printed as that screen. */
static char  *rawbuf = NULL;
static size_t rawlen = 0, rawcap = 0;

static void cap_putc(char c)
{
    if (caplen + 1 >= capcap)
    {
	size_t ncap = capcap ? capcap * 2 : 256;
	char *nb = realloc(capbuf, ncap);
	if (!nb)
	    return;
	capbuf = nb;
	capcap = ncap;
    }
    capbuf[caplen++] = c;
}

/* Routed output primitives: when capturing, divert to capbuf; otherwise behave
 * exactly like the underlying Glk calls. opch32() and listat() use these so
 * that normal (non-description) output is unaffected. */
void put_ch(char c)
{
    if (status_capture)
	cap_putc(c);
    else
	glk_put_char(c);
}

void put_str(char *s)
{
    if (status_capture)
	while (*s)
	    cap_putc(*s++);
    else
	glk_put_string(s);
}

static void raw_putc(char c);

/* A line break of the interpreter's own, such as after each object listed:
 * a description laid out as the Spectrum's screen gets it too, where the game
 * starts each object on a line of its own (Sub Sunk's locker room). */
void put_line_break(void)
{
    if (status_capture)
	raw_putc('\n');
    put_ch('\n');
}

static void raw_putc(char c)
{
    if (rawlen + 1 >= rawcap)
    {
	size_t ncap = rawcap ? rawcap * 2 : 256;
	char *nb = realloc(rawbuf, ncap);
	if (!nb)
	    return;
	rawbuf = nb;
	rawcap = ncap;
    }
    rawbuf[rawlen++] = c;
}

/* The screen's own colours, ATTR_P as the snapshot left it, without flash:
 * those of text that no colour code has touched. */
static uchar plain_attr(void)
{
    return arch == ARCH_SPECTRUM ? (zmem(23693) & 0x7F) : 0x38;
}

void opattr(uchar code, uchar value)
{
    uchar a = cap_attr;

    switch (code)
    {
    case 0x10: if (value < 8) a = (uchar)((a & ~0x07) | value); break;
    case 0x11: if (value < 8) a = (uchar)((a & ~0x38) | value << 3); break;
    case 0x13: if (value < 2) a = (uchar)((a & ~0x40) | value << 6); break;
    case 0x14: if (value < 2) a = (uchar)((a & ~0x80) | value << 7); break;
    default: return;	/* flash, over, and 8 and 9 (transparent, contrast) */
    }
    if (a == cap_attr)
	return;
    cap_attr = a;
    if (status_capture)
    {
	raw_putc(CAP_ATTR);
	raw_putc((char)a);
    }
}

static void pad_reset(void);

void status_begin(void)
{
    pad_reset();
    caplen = 0;
    rawlen = 0;
    cap_glyphs = 0;
    cap_attr = plain_attr();
    status_capture = 1;
}

/* The screen's columns: 32 on the Spectrum, 40 on the C64 and the CPC. */
#define SCREEN_COLS_MAX 40
#define SCREEN_COLS (arch == ARCH_SPECTRUM ? 32 : 40)

typedef struct
{
    unsigned short cells[SCREEN_COLS_MAX];	/* < 256 a character, else 256 + a graphic */
    uchar attrs[SCREEN_COLS_MAX];		/* each cell's attribute, as cap_attr */
    int n;				/* its length, trailing spaces dropped */
} screen_row;

/* Whether a cell has a paper of its own: its paper, or with inverse its ink,
 * is another colour than the screen's paper. Brightness doesn't count: Sub
 * Sunk prints its text on bright white, on a screen of white. Nor does ink: a
 * graphic on the screen's paper is drawn in the text colour, which shows on
 * any theme, where its own ink might not. */
static int cell_coloured(uchar attr, uchar plain)
{
    return ((attr >> 7 & 1 ? attr : attr >> 3) & 7) != (plain >> 3 & 7);
}

/* Whether a cell's ink, as shown, is not the text's: Sub Sunk's torn map
 * piece is yellow teeth, INVERSE, on the white paper. */
static int cell_inked(uchar attr, uchar plain)
{
    return ((attr >> 7 & 1 ? attr >> 3 : attr) & 7) != (plain & 7);
}

static int voiceover(void);

/* Whether a row is a picture drawn in colours: graphics and spaces, some of
 * them on coloured paper or in a coloured ink. Letters on the plain colours
 * keep a row text, so that it can still be read (The Boggit's credits, Bored
 * of the Rings' runes). Coloured letters among at least twice as many
 * coloured graphics are a label painted in the picture (Sub Sunk's "COLD
 * ROOM" sign, the "N" on its map), unless VoiceOver is on: then the row is
 * printed cell by cell, its letters as text. */
static int row_coloured(const screen_row *row, uchar plain)
{
    int i, coloured = 0, letters = 0, graphics = 0;

    for (i = 0; i < row->n; i++)
    {
	int c = cell_coloured(row->attrs[i], plain);

	if (row->cells[i] < 256 && row->cells[i] != ' ')
	{
	    if (!c || voiceover())
		return 0;
	    letters++;
	}
	else if (row->cells[i] >= 256 && (c || cell_inked(row->attrs[i], plain)))
	{
	    graphics++;
	    c = 1;
	}
	if (c)
	    coloured = 1;
    }
    return coloured && letters * 2 <= graphics;
}

static int row_has_coloured_graphic(const screen_row *row, uchar plain)
{
    int i;

    for (i = 0; i < row->n; i++)
	if (row->cells[i] >= 256 && cell_coloured(row->attrs[i], plain))
	    return 1;
    return 0;
}

static int draw_colour_cells(const screen_row *rows, int nrows, int col,
			     int ncols, uchar plain, int solid);

/* Add an empty row; 0 if out of memory. */
static int screen_row_open(screen_row **rows, int *nrows)
{
    screen_row *nr = realloc(*rows, sizeof **rows * (size_t)(*nrows + 1));

    if (!nr)
	return 0;
    *rows = nr;
    nr[*nrows].n = 0;
    (*nrows)++;
    return 1;
}

/* End a row at column `col`, its trailing spaces dropped, unless they show
 * a colour (which only a row drawn as a picture does). */
static void screen_row_close(screen_row *row, int col, uchar plain)
{
    row->n = col;
    while (row->n > 0 && row->cells[row->n - 1] == ' '
	   && !cell_coloured(row->attrs[row->n - 1], plain))
	row->n--;
}

/* A drop cap: the row starts (after spaces) with a graphic, and the next row
 * holds nothing but one graphic right under it, the rest of the letter. The
 * column of the top half, or -1. */
static int screen_dropcap(const screen_row *row, const screen_row *next)
{
    int c = 0, i;

    while (c < row->n && row->cells[c] == ' ')
	c++;
    if (c >= row->n || row->cells[c] < 256 || next->n != c + 1
	|| next->cells[c] < 256)
	return -1;
    for (i = 0; i < c; i++)
	if (next->cells[i] != ' ')
	    return -1;
    return c;
}

/* Whether VoiceOver is running: then letters stay text, which it can read,
 * even inside a picture. */
static int voiceover(void)
{
#ifdef SPATTERLIGHT
    return gli_voiceover_on;
#else
    return 0;
#endif
}

/* Print a row; a drop cap at column `cap` has `bottom` as its lower half. A
 * graphic with a paper of its own is drawn in its colours, as a picture of
 * the cell. So is every coloured cell, and every graphic, up to the last
 * cell of a picture beside the text (Sub Sunk's locker room), the graphics
 * on the screen's paper too, as part of the picture, and its letters too,
 * unless VoiceOver is on. A space in the screen's
 * paper is left as text is, on the window's background (inside Hampstead's
 * frame). Letters, and spaces
 * outside pictures, stay text, without their colours. */
static void screen_row_print(const screen_row *row, int cap, uchar bottom,
			     uchar plain)
{
    int i, n = row->n, last = -1, run;

    while (n > 0 && row->cells[n - 1] == ' ')
	n--;			/* kept for their colour, which text hasn't */
    /* The picture's last cell: the end of a run of coloured cells that
     * starts with a graphic. Coloured text not joined to one stays text
     * (Bored of the Rings' "* Part 3 *"). */
    for (i = 0, run = 0; i < n; i++)
	if (!cell_coloured(row->attrs[i], plain))
	    run = 0;
	else if (run || row->cells[i] >= 256)
	{
	    run = 1;
	    last = i;
	}
    for (i = 0; i < n; i++)
    {
	unsigned short cell = row->cells[i];
	int coloured = cell_coloured(row->attrs[i], plain);

	if (i != cap
	    && (cell >= 256 ? coloured || i <= last
		: coloured && i <= last && (cell == ' ' || !voiceover()))
	    && draw_colour_cells(row, 1, i, 1, plain, i <= last))
	    ;
	else if (cell < 256)
	    glk_put_char((uchar)cell);
	else if (i == cap && draw_dropcap((uchar)(cell - 256), bottom))
	    ;
	else if (!draw_glyph_cell((uchar)(cell - 256)))
	    glk_put_char('?');
    }
    glk_put_char('\n');
}

/* Lay rawbuf out as the screen's rows, into *rowsp, and return how many.
 * A row that fills the screen's columns ends there, and a line feed
 * straight after it ends nothing more (the cursor waits at the edge). */
static int screen_layout(screen_row **rowsp, uchar plain)
{
    screen_row *rows = NULL;
    int nrows = 0, col = 0, open = 0;
    uchar attr = plain;
    size_t i;

    for (i = 0; i < rawlen; i++)
    {
	uchar c = (uchar)rawbuf[i];
	unsigned short cell;

	if (c == (uchar)CAP_ATTR && i + 1 < rawlen)
	{
	    attr = (uchar)rawbuf[++i];
	    continue;
	}
	if (c == '\b')
	{
	    if (col > 0)
		col--;
	    continue;
	}
	if (c == '\n' || (open && col == SCREEN_COLS))
	{
	    /* the row ends: a line feed, or a character with the row full */
	    if (!open && !screen_row_open(&rows, &nrows))
		break;
	    screen_row_close(&rows[nrows - 1], col, plain);
	    open = 0;
	    col = 0;
	    if (c == '\n')
		continue;
	}
	if (c == (uchar)CAP_GLYPH && i + 1 < rawlen)
	    cell = (unsigned short)(256 + (uchar)rawbuf[++i]);
	else
	    cell = c;
	if (!open)
	{
	    if (!screen_row_open(&rows, &nrows))
		break;
	    open = 1;
	}
	rows[nrows - 1].attrs[col] = attr;
	rows[nrows - 1].cells[col++] = cell;
    }
    if (open)
	screen_row_close(&rows[nrows - 1], col, plain);
    *rowsp = rows;
    return nrows;
}

/* Whether the description is laid out with spaces as a screen of its own:
 * two rows or more of text with columns blank on both sides of it, centred
 * or set in. Blizzard Pass on the C64 pads every line of its title page out
 * to the 40 columns, centring most of them. */
static int screen_laid_out(void)
{
    screen_row *rows = NULL;
    int nrows = screen_layout(&rows, plain_attr()), r, set = 0;

    for (r = 0; r < nrows; r++)
	if (rows[r].n > 0 && rows[r].n <= SCREEN_COLS - 2
	    && rows[r].cells[0] == ' ' && rows[r].cells[1] == ' ')
	    set++;
    free(rows);
    return set >= 2;
}

/* Print rawbuf as the screen's rows, in the Preformatted style. Blank rows
 * between text stay, one at most in a row; none lead or trail. A drop cap is
 * drawn as one picture hanging from its row, which grows to take the place
 * of the row of its lower half. */
static void status_print_screen(void)
{
    screen_row *rows = NULL;
    uchar plain = plain_attr();
    int nrows = screen_layout(&rows, plain), r, blanks = 0, printed = 0;

    glk_set_style(style_Preformatted);
    for (r = 0; r < nrows; r++)
    {
	int cap = -1;

	if (rows[r].n == 0)
	{
	    blanks = printed;
	    continue;
	}
	if (blanks)
	    glk_put_char('\n');
	blanks = 0;
	if (row_coloured(&rows[r], plain))
	{
	    /* A run of rows with colours in it is drawn as one picture, at
	     * the Spectrum's proportions, unless it goes on into the rows of
	     * text next to it (Hampstead's frame round its title): then each
	     * row is printed as those are, cell by cell, so that they meet. */
	    int end = r + 1;

	    while (end < nrows && row_coloured(&rows[end], plain))
		end++;
	    if (!(r > 0 && row_has_coloured_graphic(&rows[r - 1], plain))
		&& !(end < nrows && row_has_coloured_graphic(&rows[end], plain))
		&& draw_colour_cells(&rows[r], end - r, 0, SCREEN_COLS, plain, 1))
	    {
		glk_put_char('\n');
		r = end - 1;
		printed = 1;
		continue;
	    }
	}
	if (r + 1 < nrows)
	    cap = screen_dropcap(&rows[r], &rows[r + 1]);
	screen_row_print(&rows[r], cap,
			 cap >= 0 ? (uchar)(rows[r + 1].cells[cap] - 256) : 0,
			 plain);
	if (cap >= 0)
	    r++;		/* the drop cap's lower half is drawn */
	printed = 1;
    }
    glk_set_style(style_Normal);
    glk_put_char('\n');
    free(rows);
}

/* The location's description, captured between status_begin() and
 * status_end(), is printed in the buffer when the game describes the
 * location, as the screen shows it: one with graphics characters, or one laid
 * out with spaces (screen_laid_out), on the screen's 32 or 40 columns. A text grid can't show the pictures, so the grid is kept
 * at no height, only to measure the grid font that the graphics cells are
 * sized by (glyph_cell_size). */
void status_end(void)
{
    status_capture = 0;
    xpos = 0;		/* buffer output that follows starts at column 0 */

    if (!statuswin && mainwin)
	statuswin = glk_window_open(mainwin, winmethod_Above | winmethod_Fixed,
				    0, wintype_TextGrid, 0);
    if (!mainwin)
	return;
    glk_set_window(mainwin);
    if (cap_glyphs || screen_laid_out())
	status_print_screen();
    else if (capbuf && caplen)
    {
	/* Its line feeds at the end become one blank line, as after the
	 * game's other messages. */
	while (caplen && (capbuf[caplen - 1] == '\n' || capbuf[caplen - 1] == ' '))
	    caplen--;
	cap_putc('\0');
	glk_put_string(capbuf);
	glk_put_string("\n\n");
    }
}

/* --- The game's own character set -------------------------------------- *
 * A later Spectrum game may print in characters of its own. Its runtime
 * points CHARS (the system variable, 256 bytes before the character for
 * space) at a font at start-up, and PAUSE 7 and PAUSE 8 switch between that
 * and a second one. The Big Sleaze draws its diamonds and the DELTA 4 logo
 * with symbols redefined in such a font. A snapshot is often taken before the
 * runtime has set CHARS, so the runtime's own code says where the fonts are:
 *
 *   PAUSE 7:  LD HL,font7   LD (CHARS),HL  XOR A     LD (nn),A  RET
 *   PAUSE 8:  LD HL,font8   LD (CHARS),HL  LD A,FFh  LD (nn),A
 *
 * and at start-up, before it calls the PAUSE 7 code, it writes another font
 * over font7 when a test on its database passes:
 *
 *   LD HL,(p)  INC HL  INC HL  INC HL  LD A,(HL)  CP v  JR Z,+15
 *   LD A,(q)   CP 2    JR NZ,+12  LD HL,font  LD (font7's operand),HL */

#include "zx_rom_font.h"

#define ZXCHARS_ROM 0x3C00
static ushort zx_chars = ZXCHARS_ROM;	/* CHARS, as the game has set it */
static ushort zx_font7 = 0, zx_font8 = 0;	/* 0: no such code */
static ushort zx_chars_start = ZXCHARS_ROM;	/* as the game starts */

static void glyph_font_changed(void);

/* Find the runtime's PAUSE 7 and 8 code and the font it starts in. */
static void font_init(void)
{
    ushort a;
    int i;

    zx_font7 = zx_font8 = 0;
    zx_chars_start = zx_chars = zword(23606);
    if (arch != ARCH_SPECTRUM)
	return;
    for (a = 0x5C00; a < 0xFFE0; a++)
	if (zmem(a) == 0x21 && zmem(a + 3) == 0x22 && zmem(a + 4) == 0x36
	    && zmem(a + 5) == 0x5C && zmem(a + 6) == 0xAF
	    && zmem(a + 7) == 0x32 && zmem(a + 10) == 0xC9
	    && zmem(a + 11) == 0x21 && zmem(a + 14) == 0x22
	    && zmem(a + 15) == 0x36 && zmem(a + 16) == 0x5C
	    && zmem(a + 17) == 0x3E && zmem(a + 18) == 0xFF)
	{
	    zx_font7 = zword(a + 1);
	    zx_font8 = zword(a + 12);
	    break;
	}
    if (!zx_font8)
	return;
    /* The start-up code that may put another font in font7's place. */
    for (i = 0x5C00; i < 0xFFD0; i++)
    {
	static const short code[] = {
	    0x2A, -1, -1, 0x23, 0x23, 0x23, 0x7E, 0xFE, -1, 0x28, 0x0F,
	    0x3A, -1, -1, 0xFE, 0x02, 0x20, 0x0C, 0x21, -1, -1, 0x22 };
	int k, n = sizeof code / sizeof code[0];

	for (k = 0; k < n; k++)
	    if (code[k] >= 0 && zmem(i + k) != code[k])
		break;
	if (k < n || zword(i + n) != (ushort)(a + 1))
	    continue;
	if (zmem(zword(i + 1) + 3) != zmem(i + 8) && zmem(zword(i + 12)) == 2)
	    zx_font7 = zword(i + 19);
	break;
    }
    zx_chars_start = zx_chars = zx_font7;
}

/* The game (re)starts in the font it starts in. */
void font_restart(void)
{
    if (zx_chars != zx_chars_start)
    {
	zx_chars = zx_chars_start;
	glyph_font_changed();
    }
}

/* PAUSE 7 (n = 7) or PAUSE 8: the font they choose. */
void select_font(int n)
{
    ushort chars = n == 7 ? zx_font7 : zx_font8;

    if (!chars || chars == zx_chars)
	return;
    zx_chars = chars;
    glyph_font_changed();
}

/* The eight rows of a character in the game's font. */
static void font_rows(uchar ch, uchar rows[8])
{
    int r;

    for (r = 0; r < 8; r++)
	rows[r] = zx_chars + 256 >= 0x4000 && zx_chars + 256 + 0x300 <= 0x10000
	    ? zmem(zx_chars + ch * 8 + r) : zx_rom_font[(ch - 32) * 8 + r];
}

/* The symbols a font may make into graphics, and the graphics codes they
 * are printed as, from FONT_GLYPH on: those the Spectrum's keyboard has only
 * in its extended mode, which text seldom wants and fonts redefine. */
static const char font_symbols[] = "[\\]^_{|}~";
#define FONT_GLYPH 165

/* Whether the game's font draws `ch` as a graphic: one of those symbols, in
 * a font of the game's own, unlike the ROM's. The Big Sleaze draws the
 * halves of its diamonds with { and }, and the DELTA 4 logo with [\]^|~.
 * Returns the graphics code, or 0. */
int font_glyph(uchar ch)
{
    const char *p;
    uchar rows[8];

    if (arch != ARCH_SPECTRUM || zx_chars == ZXCHARS_ROM || ch < 33
	|| !(p = strchr(font_symbols, ch)))
	return 0;
    font_rows(ch, rows);
    return memcmp(rows, zx_rom_font + (ch - 32) * 8, 8)
	? FONT_GLYPH + (int)(p - font_symbols) : 0;
}

/* --- Graphics characters as inline pictures ----------------------------- *
 * The Spectrum prints 128-143 as the ROM's block graphics, quarters of a
 * cell, and 144-164 as user-defined graphics: 8x8 glyphs the game defines,
 * eight bytes each from udgbase (the UDG system variable, or the database), top
 * row first, bit 7 leftmost. The Boggit writes its authors' logo and the
 * first letters of their names with them.
 *
 * Glk draws pictures from files, so each glyph is written as a TIFF, the
 * first time it is wanted, to the end of one temporary file that is kept for
 * the session, and drawn inline in the text: the set pixels in the text's
 * colour, the rest transparent, a square as tall as the font is big. */

#ifdef SPATTERLIGHT

#include "gi_blorb.h"

glui32 gli_add_resource_from_path(glui32 usage, const char *path,
				  glui32 offset, glui32 length);
extern float gcellw, gcellh;	/* the grid font's cell (glkimp) */
int mkstemps(char *template, int suffixlen);	/* hidden by _POSIX_SOURCE */

#define GLYPH_FIRST   128
#define GLYPH_COUNT   (FONT_GLYPH + (int)sizeof font_symbols - 1 - GLYPH_FIRST)
#define GLYPH_SCALE   8			/* picture pixels per Spectrum pixel */
#define GLYPH_SIDE    (8 * GLYPH_SCALE)

static char   glyph_path[1024];
static glui32 glyph_image[GLYPH_COUNT];	/* 0: not written yet */
static glui32 glyph_colour = 0xFFFFFFFF;	/* the text colour they were made in */

/* Drop caps: two glyphs, one above the other, as one picture. */
#define DROPCAP_MAX 16
static struct { uchar top, bottom; glui32 image; } dropcaps[DROPCAP_MAX];
static int ndropcaps = 0;

/* The eight rows of a graphics character's glyph: a block graphic, a UDG,
 * or a symbol the game's font draws as a graphic. */
static void glyph_rows(uchar ch, uchar rows[8])
{
    int r;

    if (ch < 144)
    {
	/* Block graphics: bit 0 top right, 1 top left, 2 bottom right,
	 * 3 bottom left. */
	int b = ch - 128;
	uchar top = (b & 2 ? 0xF0 : 0) | (b & 1 ? 0x0F : 0);
	uchar bottom = (b & 8 ? 0xF0 : 0) | (b & 4 ? 0x0F : 0);
	for (r = 0; r < 8; r++)
	    rows[r] = r < 4 ? top : bottom;
	return;
    }
    if (ch >= FONT_GLYPH)
    {
	font_rows((uchar)font_symbols[ch - FONT_GLYPH], rows);
	return;
    }
    for (r = 0; r < 8; r++)
	rows[r] = zmem(udgbase + (ch - 144) * 8 + r);
}

static void put16(uchar *p, unsigned v) { p[0] = v & 0xFF; p[1] = v >> 8; }
static void put32(uchar *p, glui32 v)
{
    put16(p, v & 0xFFFF);
    put16(p + 2, v >> 16);
}

/* Append a `width` by `height` RGBA picture to the temporary file as an
 * uncompressed TIFF. Returns where it starts and its length, or 0. */
static int tiff_write(const uchar *rgba, unsigned width, unsigned height,
		      glui32 *offset, glui32 *length)
{
    enum { ENTRIES = 11, IFD = 8, BPS = IFD + 2 + ENTRIES * 12 + 4,
	   PIXELS = BPS + 8 };
    const unsigned SIZE = PIXELS + width * height * 4;
    const unsigned tags[ENTRIES][3] = {	/* tag, type, value */
	{ 256, 3, width },		/* width */
	{ 257, 3, height },		/* height */
	{ 258, 3, BPS },		/* bits per sample: 4 SHORTs, at BPS */
	{ 259, 3, 1 },			/* no compression */
	{ 262, 3, 2 },			/* RGB */
	{ 273, 4, PIXELS },		/* the one strip */
	{ 277, 3, 4 },			/* samples per pixel */
	{ 278, 3, height },		/* rows per strip */
	{ 279, 4, width * height * 4 },
	{ 284, 3, 1 },			/* interleaved */
	{ 338, 3, 2 },			/* the fourth sample is alpha */
    };
    uchar *tiff, *e;
    FILE *stream;
    long start;
    int i;

    if (!glyph_path[0])
    {
	const char *folder = getenv("TMPDIR");
	int fd;

	if (!folder || !folder[0])
	    folder = "/tmp";
	if (strlen(folder) + 32 > sizeof(glyph_path))
	    return 0;
	strcpy(glyph_path, folder);
	if (folder[strlen(folder) - 1] != '/')
	    strcat(glyph_path, "/");
	strcat(glyph_path, "unquillglyphsXXXXXX.tiff");
	fd = mkstemps(glyph_path, 5);
	if (fd < 0)
	{
	    glyph_path[0] = '\0';
	    return 0;
	}
	close(fd);
    }

    tiff = calloc(1, PIXELS);
    if (!tiff)
	return 0;
    tiff[0] = tiff[1] = 'I';		/* little-endian */
    put16(tiff + 2, 42);
    put32(tiff + 4, IFD);
    put16(tiff + IFD, ENTRIES);
    for (i = 0; i < ENTRIES; i++)
    {
	e = tiff + IFD + 2 + i * 12;
	put16(e, tags[i][0]);
	put16(e + 2, tags[i][1]);
	put32(e + 4, tags[i][0] == 258 ? 4 : 1);
	if (tags[i][1] == 3 && tags[i][0] != 258)
	    put16(e + 8, tags[i][2]);
	else
	    put32(e + 8, tags[i][2]);
    }
    for (i = 0; i < 4; i++)
	put16(tiff + BPS + 2 * i, 8);

    stream = fopen(glyph_path, "ab");
    if (!stream)
    {
	free(tiff);
	return 0;
    }
    fseek(stream, 0, SEEK_END);
    start = ftell(stream);
    i = start >= 0 && fwrite(tiff, 1, PIXELS, stream) == PIXELS
	&& fwrite(rgba, 4, (size_t)width * height, stream)
	   == (size_t)width * height;
    free(tiff);
    if (fclose(stream) != 0 || !i)
	return 0;
    *offset = (glui32)start;
    *length = SIZE;
    return 1;
}

/* Append `nrows` rows of glyph pixels (8 for a glyph, 16 for a drop cap) to
 * the temporary file as a TIFF: the set pixels in `colour`, the rest
 * transparent. Returns where it starts and its length, or 0. */
static int glyph_write(const uchar *rows, int nrows, glui32 colour,
		       glui32 *offset, glui32 *length)
{
    const unsigned height = (unsigned)nrows * GLYPH_SCALE;
    uchar *rgba = calloc((size_t)GLYPH_SIDE * height, 4), *px = rgba;
    int x, y, ok;

    if (!rgba)
	return 0;
    for (y = 0; y < (int)height; y++)
	for (x = 0; x < GLYPH_SIDE; x++, px += 4)
	    if (rows[y / GLYPH_SCALE] & (0x80 >> (x / GLYPH_SCALE)))
	    {
		px[0] = (colour >> 16) & 0xFF;
		px[1] = (colour >> 8) & 0xFF;
		px[2] = colour & 0xFF;
		px[3] = 0xFF;
	    }
    ok = tiff_write(rgba, GLYPH_SIDE, height, offset, length);
    free(rgba);
    return ok;
}

int glyph_drawable(uchar ch)
{
    if (arch != ARCH_SPECTRUM || ch < GLYPH_FIRST || ch >= GLYPH_FIRST + GLYPH_COUNT
	|| !mainwin || !glk_gestalt(gestalt_DrawImage, wintype_TextBuffer))
	return 0;
    return ch < 144 || ch >= FONT_GLYPH || udgbase >= 0x5C00;
}

/* The font's symbols are drawn again after PAUSE 7 or 8. */
static void glyph_font_changed(void)
{
    int i;

    for (i = FONT_GLYPH - GLYPH_FIRST; i < GLYPH_COUNT; i++)
	glyph_image[i] = 0;
    ndropcaps = 0;
}

/* The glyphs are made in `style`'s text colour, and made again when that
 * changes (a theme switch). Returns the colour. */
static glui32 glyph_set_colour(glui32 style)
{
    glui32 colour = 0;

    if (!glk_style_measure(mainwin, style, stylehint_TextColor, &colour))
	colour = 0;
    if (colour != glyph_colour)
    {
	memset(glyph_image, 0, sizeof(glyph_image));
	ndropcaps = 0;
	glyph_colour = colour;
    }
    return colour;
}

/* The glyph in `style`'s text colour, `width` by `height`. */
static int draw_glyph_sized(uchar ch, glui32 style, glui32 width, glui32 height)
{
    glui32 colour, offset, length;
    uchar rows[8];
    int i = ch - GLYPH_FIRST;

    if (!glyph_drawable(ch))
	return 0;

    colour = glyph_set_colour(style);
    if (!glyph_image[i])
    {
	glyph_rows(ch, rows);
	if (!glyph_write(rows, 8, colour, &offset, &length))
	    return 0;
	glyph_image[i] = gli_add_resource_from_path(giblorb_ID_Pict, glyph_path,
						    offset, length);
	if (!glyph_image[i])
	    return 0;
    }

    return glk_image_draw_scaled(mainwin, glyph_image[i],
				 imagealign_InlineCenter, 0, width, height) != 0;
}

/* The point size of `style` in the buffer. */
static glui32 glyph_font_size(glui32 style)
{
    glui32 size = 0;

    if (!glk_style_measure(mainwin, style, stylehint_Size, &size)
	|| size == 0 || size > 200)
	size = 14;
    return size;
}

/* In running text: a square as tall as the font is big. */
int draw_glyph(uchar ch)
{
    glui32 side = glyph_font_size(style_Normal);

    return draw_glyph_sized(ch, style_Normal, side, side);
}

/* In Preformatted text: one character cell wide, so the columns after it stay
 * in line, and as tall as the font is big. Spatterlight sets Preformatted in
 * the grid's font at the buffer's size, so a cell is the grid's cell scaled
 * by the two sizes; without a grid to measure, a typical monospaced advance
 * of 0.6 of the size. */
static void glyph_cell_size(double *width, double *height)
{
    glui32 size = glyph_font_size(style_Preformatted), gridsize = 0;

    *width = size * 0.6;
    *height = size * 1.2;
    if (statuswin
	&& glk_style_measure(statuswin, style_Normal, stylehint_Size, &gridsize)
	&& gridsize > 0 && gridsize <= 200 && gcellw > 0 && gcellh > 0)
    {
	*width = gcellw * size / gridsize;
	*height = gcellh * size / gridsize;
    }
    if (*width < 1)
	*width = 1;
    if (*height < 1)
	*height = 1;
}

int draw_glyph_cell(uchar ch)
{
    double width, height;

    glyph_cell_size(&width, &height);
    return draw_glyph_sized(ch, style_Preformatted, (glui32)(width + 0.5),
			    glyph_font_size(style_Preformatted));
}

/* A drop cap: `top` over `bottom`, one cell wide and two rows tall, hanging
 * from the top of its line (InlineDown), which grows to hold it. */
int draw_dropcap(uchar top, uchar bottom)
{
    glui32 colour, offset, length, image = 0;
    double width, height;
    uchar rows[16];
    int i;

    if (!glyph_drawable(top) || !glyph_drawable(bottom))
	return 0;
    colour = glyph_set_colour(style_Preformatted);
    for (i = 0; i < ndropcaps; i++)
	if (dropcaps[i].top == top && dropcaps[i].bottom == bottom)
	    image = dropcaps[i].image;
    if (!image)
    {
	glyph_rows(top, rows);
	glyph_rows(bottom, rows + 8);
	if (!glyph_write(rows, 16, colour, &offset, &length))
	    return 0;
	image = gli_add_resource_from_path(giblorb_ID_Pict, glyph_path,
					   offset, length);
	if (!image)
	    return 0;
	if (ndropcaps < DROPCAP_MAX)
	{
	    dropcaps[ndropcaps].top = top;
	    dropcaps[ndropcaps].bottom = bottom;
	    dropcaps[ndropcaps++].image = image;
	}
    }
    glyph_cell_size(&width, &height);
    return glk_image_draw_scaled(mainwin, image, imagealign_InlineDown, 0,
				 (glui32)(width + 0.5),
				 (glui32)(2 * height + 0.5)) != 0;
}

/* Columns `col` to `col + ncols` of rows with colours in them, as the
 * Spectrum shows them: one picture of 8 by 8 pixel cells. A whole run of rows
 * is as wide as 32 Preformatted cells and as tall as the Spectrum's square
 * cells make it; a single cell in a row of text is drawn as a graphic is, one
 * Preformatted cell wide and as tall as the font is big. A cell in the
 * screen's own paper is left transparent and its ink drawn in the text colour,
 * so plain cells look like the text around them; a cell with a paper of its
 * own is drawn in its own colours throughout. With `solid`, so is every cell
 * between the first and last columns with colour in them: those in the
 * screen's paper are part of the picture (the white ends of Sub Sunk's
 * bunks). Letters
 * are drawn in the game's characters, from CHARS, or the ROM's. */
#define COLOUR_SCALE 4		/* picture pixels per Spectrum pixel */
#define COLOUR_MEMO 256
static struct { unsigned long hash; glui32 image; } colour_memo[COLOUR_MEMO];
static int ncolour_memo = 0;

/* The eight rows of a letter, as PRINT draws it: from the character set
 * CHARS points 256 bytes before, the game's own if that is in RAM, else the
 * ROM's. The pound and copyright signs are back in their Spectrum codes. */
static void colour_letter_rows(unsigned short cell, uchar rows[8])
{
    int ch = cell == 0xA3 ? 96 : cell == 0xA9 ? 127 : cell;

    memset(rows, 0, 8);
    if (ch < 32 || ch > 127)
	return;
    font_rows((uchar)ch, rows);
}

static int draw_colour_cells(const screen_row *rows, int nrows, int col,
			     int ncols, uchar plain, int solid)
{
    const unsigned W = (unsigned)ncols * 8 * COLOUR_SCALE;
    const unsigned H = (unsigned)nrows * 8 * COLOUR_SCALE;
    int pb = plain >> 6 & 1, r, c, x, y;
    glui32 plain_paper = ZXPalette[(plain >> 3 & 7) + 8 * pb];
    glui32 text, offset, length, image = 0;
    unsigned long hash = 5381;
    double cellw, cellh;
    uchar *rgba;
    int first = SCREEN_COLS, last = -1;	/* the columns with colour */

    if (arch != ARCH_SPECTRUM || !mainwin
	|| !glk_gestalt(gestalt_DrawImage, wintype_TextBuffer))
	return 0;
    for (r = 0; r < nrows; r++)
	for (c = col; c < rows[r].n && c < col + ncols; c++)
	    if (rows[r].cells[c] >= 256
		&& !glyph_drawable((uchar)(rows[r].cells[c] - 256)))
		return 0;

    text = glyph_set_colour(style_Preformatted);
    hash = hash * 33 + text;
    hash = (hash * 33 + (unsigned)nrows) * 33 + (unsigned)ncols;
    hash = hash * 33 + (unsigned)solid;
    hash = hash * 33 + zx_chars;
    for (r = 0; r < nrows; r++)
    {
	hash = hash * 33 + (unsigned)rows[r].n;
	for (c = col; c < rows[r].n && c < col + ncols; c++)
	    hash = (hash * 33 + rows[r].cells[c]) * 33 + rows[r].attrs[c];
    }
    for (r = 0; r < ncolour_memo; r++)
	if (colour_memo[r].hash == hash)
	    image = colour_memo[r].image;

    if (!image)
    {
	rgba = calloc((size_t)W * H, 4);
	if (!rgba)
	    return 0;
	if (solid && nrows == 1 && ncols == 1)
	{
	    first = col;	/* a single cell is all picture */
	    last = col;
	}
	else if (solid)
	    for (r = 0; r < nrows; r++)
		for (c = 0; c < rows[r].n; c++)
		    if (cell_coloured(rows[r].attrs[c], plain))
		    {
			if (first > c)
			    first = c;
			if (last < c)
			    last = c;
		    }
	for (r = 0; r < nrows; r++)
	{
	    for (c = col; c < col + ncols && (c < rows[r].n || c <= last); c++)
	    {
		/* past the row's end, the paper it was cleared to */
		unsigned short cell = c < rows[r].n ? rows[r].cells[c] : ' ';
		uchar attr = c < rows[r].n ? rows[r].attrs[c] : plain, glyph[8];
		int b = attr >> 6 & 1, inv = attr >> 7 & 1;
		glui32 ink = ZXPalette[(attr & 7) + 8 * b];
		glui32 paper = ZXPalette[(attr >> 3 & 7) + 8 * b], t;
		int clear;

		if (inv)
		{
		    t = ink;
		    ink = paper;
		    paper = t;
		}
		clear = paper == plain_paper && (c < first || c > last);
		if (clear)
		    ink = text;		/* as a graphic in plain text is */
		if (cell >= 256)
		    glyph_rows((uchar)(cell - 256), glyph);
		else
		    colour_letter_rows(cell, glyph);
		for (y = 0; y < 8 * COLOUR_SCALE; y++)
		    for (x = 0; x < 8 * COLOUR_SCALE; x++)
		    {
			uchar *px = rgba + 4 * ((size_t)(r * 8 * COLOUR_SCALE + y) * W
						+ (c - col) * 8 * COLOUR_SCALE + x);
			int set = glyph[y / COLOUR_SCALE] & (0x80 >> (x / COLOUR_SCALE));
			glui32 colour = set ? ink : paper;

			if (!set && clear)
			    continue;
			px[0] = (colour >> 16) & 0xFF;
			px[1] = (colour >> 8) & 0xFF;
			px[2] = colour & 0xFF;
			px[3] = 0xFF;
		    }
	    }
	}
	r = tiff_write(rgba, W, H, &offset, &length);
	free(rgba);
	if (!r)
	    return 0;
	image = gli_add_resource_from_path(giblorb_ID_Pict, glyph_path,
					   offset, length);
	if (!image)
	    return 0;
	if (ncolour_memo < COLOUR_MEMO)
	{
	    colour_memo[ncolour_memo].hash = hash;
	    colour_memo[ncolour_memo++].image = image;
	}
    }

    glyph_cell_size(&cellw, &cellh);
    if (nrows == 1 && ncols == 1)
	return glk_image_draw_scaled(mainwin, image, imagealign_InlineCenter, 0,
				     (glui32)(cellw + 0.5),
				     glyph_font_size(style_Preformatted)) != 0;
    cellw *= ncols;
    return glk_image_draw_scaled(mainwin, image, imagealign_InlineUp, 0,
				 (glui32)(cellw + 0.5),
				 (glui32)(cellw * nrows / ncols + 0.5)) != 0;
}

#else

static int draw_colour_cells(const screen_row *rows, int nrows, int col,
			     int ncols, uchar plain, int solid)
{
    (void)solid;
    (void)rows;
    (void)nrows;
    (void)col;
    (void)ncols;
    (void)plain;
    return 0;
}

int glyph_drawable(uchar ch)
{
    (void)ch;
    return 0;
}

static void glyph_font_changed(void)
{
}

int draw_glyph(uchar ch)
{
    (void)ch;
    return 0;
}

int draw_glyph_cell(uchar ch)
{
    (void)ch;
    return 0;
}

int draw_dropcap(uchar top, uchar bottom)
{
    (void)top;
    (void)bottom;
    return 0;
}

#endif

/* What opch32() last printed: a space, and how many line feeds in a row. */
static int op_space = 0;
static int op_linefeed = 0;

/* While probing, opch32() and opgfx() print nothing and only note whether a
 * letter went by, and whether two graphics characters came one after the
 * other. */
static int probing = 0;
static int probe_letters = 0;
static int probe_glyph_run = 0, probe_last_glyph = 0;

/* Run `print` on `n` printing nothing, with the output state as it was
 * afterwards, to see what it would print. */
static void probe(void (*print)(uchar), uchar n)
{
    int x = xpos, space = op_space, linefeed = op_linefeed;
    uchar attr = cap_attr;

    probing = 1;
    probe_letters = 0;
    probe_glyph_run = 0;
    probe_last_glyph = 0;
    print(n);
    probing = 0;
    xpos = x;
    op_space = space;
    op_linefeed = linefeed;
    cap_attr = attr;
}

/* Whether system message `n` has any letters. The Boggit's "press any key"
 * is cyan spaces and a flashing block graphic in the last column: a cursor
 * the Spectrum wiped when the key came, which here would stay in the story
 * as a stray block. Like Quengle, such a marker is left out; one with words
 * is printed. Only the Spectrum's text is probed (the CPC's prints its
 * copyright sign directly), elsewhere this says yes. */
int sysmess_has_letters(uchar n)
{
    if (arch != ARCH_SPECTRUM)
	return 1;
    probe(sysmess, n);
    return probe_letters;
}

static void print_message(uchar n)
{
    oneitem(msgtab, n);
}

/* Print message `n`. One with a picture in it, two graphics characters side
 * by side, is laid out as the Spectrum's screen, as a description with
 * graphics is: Sub Sunk's map is rows of 16 graphics on yellow, each row
 * ended by the 32 columns, which as running text ran into one another. A
 * graphic on its own among letters, such as an accented letter, stays in the
 * running text. */
void message(uchar n)
{
    char *sraw = rawbuf, *scap = capbuf;
    size_t srawlen = rawlen, srawcap = rawcap, scaplen = caplen, scapcap = capcap;
    int sglyphs = cap_glyphs;
    uchar sattr = cap_attr;

    if (arch != ARCH_SPECTRUM || status_capture || !mainwin)
    {
	print_message(n);
	return;
    }
    probe(print_message, n);
    if (!probe_glyph_run)
    {
	print_message(n);
	return;
    }

    /* Capture it as a description is, in buffers of its own: the
     * description's are kept for laying it out again. */
    rawbuf = capbuf = NULL;
    rawlen = rawcap = caplen = capcap = 0;
    cap_glyphs = 0;
    cap_attr = plain_attr();
    status_capture = 1;
    print_message(n);
    status_capture = 0;

    if (cap_glyphs)
	status_print_screen();
    else if (capbuf)
    {
	cap_putc('\0');
	glk_put_string(capbuf);
    }
    free(rawbuf);
    free(capbuf);
    rawbuf = sraw;
    rawlen = srawlen;
    rawcap = srawcap;
    capbuf = scap;
    caplen = scaplen;
    capcap = scapcap;
    cap_glyphs = sglyphs;
    cap_attr = sattr;

    /* The screen's last row has ended its line. */
    xpos = 0;
    op_space = 0;
    op_linefeed = 1;
}

/* Output a character, assuming 32-column screen */
/* --- Lines a description ends with spaces ------------------------------ *
 * A game may lay its text out by hand, padding a line out to the screen's
 * edge with spaces where it wants the next to start on a line of its own.
 * Blizzard Pass on the C64 lays out its introduction this way, and puts each
 * location's exits on a line of their own. While a description is captured,
 * such a row is noted, and the space it folds into in capbuf becomes a line
 * end once the next row's first word is known: when the row ends a sentence,
 * or when that word and a space would have fitted in the padding with a
 * column to spare. Padding that only keeps a word whole leaves no room for
 * the next one, and a short word that only just fits is often a miscount:
 * The Big Sleaze's "a door led out" is padded with three spaces before "to
 * Velma's desk". It takes three spaces or more: two are often only those
 * after a full stop. A row of nothing but spaces between text leaves a blank
 * line. */

static int pad_row_spaces = 0;	/* the current row's trailing spaces */
static int pad_row_text = 0;	/* whether it has anything else */
static char pad_row_last = 0;	/* its last character but a space */
static long pad_at = -1;	/* the space in capbuf the noted row folded into */
static int pad_spaces = 0;	/* that row's padding */
static int pad_blank = 0;	/* a row of spaces after it */
static char pad_last = 0;	/* that row's last character but a space */
static int pad_word = 0;	/* the next word's length so far */

static void pad_reset(void)
{
    pad_row_spaces = pad_row_text = 0;
    pad_at = -1;
}

/* The word after a noted row is known: end the line there, or not. */
static void pad_resolve(void)
{
    size_t at = (size_t)pad_at;

    pad_at = -1;
    if (at >= caplen || capbuf[at] != ' ')
	return;
    if (!pad_blank && pad_word + 2 > pad_spaces
	&& pad_last != '.' && pad_last != '!' && pad_last != '?')
	return;
    capbuf[at] = '\n';
    if (pad_blank)
    {
	cap_putc('\n');	/* grow capbuf by one, and open a gap at `at` */
	memmove(capbuf + at + 1, capbuf + at, caplen - 1 - at);
    }
}

/* A character reached capbuf's row at column `col`; `wrapped` if it filled
 * the row. */
static void pad_track(char ch, int col, int wrapped)
{
    if (!status_capture || ch == 8)
	return;
    if (ch == '\n')
    {
	pad_reset();		/* a line feed ends the line anyway */
	return;
    }
    if (col == 0)
	pad_row_spaces = pad_row_text = 0;
    if (pad_at >= 0)
    {
	if (ch != ' ')
	    pad_word++;
	else if (pad_word)
	    pad_resolve();
    }
    if (ch == ' ')
	pad_row_spaces++;
    else
    {
	pad_row_spaces = 0;
	pad_row_text = 1;
	pad_row_last = ch;
    }
    if (!wrapped)
	return;
    if (!pad_row_text)
    {
	if (pad_at >= 0)
	    pad_blank = 1;
	else if (caplen && capbuf[caplen - 1] == ' ')
	{
	    pad_at = (long)caplen - 1;
	    pad_blank = 1;
	    pad_word = 0;
	}
    }
    else if (pad_row_spaces >= 3 && caplen && capbuf[caplen - 1] == ' ')
    {
	pad_at = (long)caplen - 1;
	pad_spaces = pad_row_spaces;
	pad_last = pad_row_last;
	pad_blank = 0;
	pad_word = 0;
    }
    pad_row_spaces = pad_row_text = 0;
}

void opch32(char ch)
{
#if 0 // original 32/40 column screen exact replica output
    glk_put_char(ch);
    if (ch == '\n') xpos = 0;
    else if (ch == 8) xpos--;
    else if (arch == ARCH_SPECTRUM && xpos == 31) opch32('\n');
    else if (arch != ARCH_SPECTRUM && xpos == 39) opch32('\n');
    else xpos++;
    
#else // reformatted ...
    
    int space = op_space;
    int linefeed = op_linefeed;
    int col = xpos;

    if (probing)
    {
	if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z'))
	    probe_letters = 1;
	probe_last_glyph = 0;
	return;
    }
    if (status_capture)
	raw_putc(ch);
    
    /* inhibit multiple spaces and linefeeds and spaces at the beginning of a line */
    if (!(space && ch == ' ') && !(linefeed && ch == '\n') && !(xpos == 0 && ch == ' '))
	put_ch(ch);
    
    /* count spaces */
    if (ch == ' ')
	space = 1;
    else
	space = 0;
    
    if (ch == '\n')
    {
	if (linefeed == 0)
	    put_ch('\n'); // an extra paragraph breaking space
	if (linefeed == 5)
	    put_ch('\n'); // a clear screen really ... just add some more space
	linefeed ++;
	xpos = 0;
    }
     
    else if (ch == 8)
    {
	xpos--;
    }
    
    /* autowrap ... in the original output  */
    else if ((arch == ARCH_SPECTRUM && xpos == 31) ||
	     (arch != ARCH_SPECTRUM && xpos == 39))
    {
	/* ended line directly after a word, so we need an extra space */
	if (!space)
	    put_ch(' ');
	xpos = 0;
	pad_track(ch, col, 1);
	col = -1;
    }
    
    else
    {
	linefeed = 0;
	xpos++;
    }
    if (col >= 0)
	pad_track(ch, col, 0);
    op_space = space;
    op_linefeed = linefeed;
    
#endif
}

/* Output a Spectrum graphics character: one of the ROM's block graphics
 * (128-143) or a user-defined graphic (144-164), drawn inline as a picture of
 * its 8x8 glyph where pictures can go, else a '?'. It takes a column as any
 * character does. */
void opgfx(uchar ch)
{
    if (probing)
    {
	if (glyph_drawable(ch))
	{
	    if (probe_last_glyph)
		probe_glyph_run = 1;
	    probe_last_glyph = 1;
	}
	return;
    }
    if (status_capture && glyph_drawable(ch))
    {
	cap_putc(CAP_GLYPH);
	cap_putc((char)ch);
	raw_putc(CAP_GLYPH);
	raw_putc((char)ch);
	cap_glyphs = 1;
    }
    else if (status_capture || !draw_glyph(ch))
    {
	opch32('?');
	return;
    }
    op_space = 0;
    op_linefeed = 0;
    if (xpos == 31)
    {
	put_ch(' ');	/* the line wraps here, as opch32() does it */
	xpos = 0;
    }
    else
	xpos++;
}

/* Counts the player's commands and yes/no answers, so loadgame() can tell
 * whether the player chose to do anything between two LOAD requests. A key
 * pressed only because the game asked for one to go on is not counted: Robin
 * of Sherlock part 2 asks for a key before each LOAD, and that key is no way
 * to say the player wants out. */
unsigned long input_count = 0;

/* Set once the player has pressed a key during a pause, to skip the rest of a
 * pause sequence (such as a long scripted intro) up to the next command
 * prompt. Reset by myreadline() at the start of each turn. */
static int skip_pauses = 0;

/* Pause for the given number of milliseconds, yielding to the Glk event loop
 * so the display keeps updating, instead of busy-waiting on the system clock.
 * Like the Delay() helper used by the Scott and Taylor interpreters it honours
 * the user's "delays" preference and libraries without timer support (such as
 * the stdio CLI harness) return at once; in addition a keypress cuts the pause
 * short and skips any remaining pauses until the next command is entered. */
void do_pause(glui32 millisecs)
{
    event_t ev;

    if (millisecs == 0 || skip_pauses)
	return;
#ifdef SPATTERLIGHT
    if (!gli_sa_delays)
	return;
#endif
    if (!glk_gestalt(gestalt_Timer, 0))
	return;

    /* The pause borrows the timer from a flashing picture, so it waits in
     * steps no longer than the flash interval and passes each one on. */
    glk_request_char_event(mainwin);
    while (millisecs > 0)
    {
	glui32 flash = pic_flash_interval();
	glui32 step = (flash && flash < millisecs) ? flash : millisecs;
	glk_request_timer_events(step);
	do {
	    glk_select(&ev);
	    if (ev.type == evtype_Arrange || ev.type == evtype_Redraw)
	    {
		pic_relayout();
	    }
	} while (ev.type != evtype_Timer && ev.type != evtype_CharInput);
	if (ev.type == evtype_CharInput)
	    break;
	pic_flash_advance(step);
	millisecs -= step;
    }
    glk_request_timer_events(pic_flash_interval());
    if (ev.type == evtype_CharInput)
    {
	skip_pauses = 1;	/* skip the rest of this pause sequence */
    }
    else
	glk_cancel_char_event(mainwin);
}

int getch(void)
{
    event_t event;

    glk_request_char_event(mainwin);

    while (1)
    {
	glk_select(&event);
	if (event.type == evtype_Arrange || event.type == evtype_Redraw)
	{
	    pic_relayout();
	}
	if (event.type == evtype_Timer)
	    pic_flash_advance(pic_flash_interval());
	if (event.type == evtype_CharInput)
	    break;
    }

    return event.val1;
}

void myreadline(char *buf, int cap)
{
    event_t ev;

    skip_pauses = 0;	/* a new turn re-enables scripted pauses */

    if (xpos == 0)
	glk_put_string("> ");

    glk_request_line_event(mainwin, buf, cap, 0);

    while (1)
    {
	glk_select(&ev);
	if (ev.type == evtype_Arrange || ev.type == evtype_Redraw)
	{
	    pic_relayout();
	}
	if (ev.type == evtype_Timer)
	    pic_flash_advance(pic_flash_interval());
	if (ev.type == evtype_LineInput)
	    break;
    }

    input_count++;

    /* The line we have received in commandbuf is not null-terminated */
    buf[ev.val1] = '\0';	/* i.e., the length */
}
