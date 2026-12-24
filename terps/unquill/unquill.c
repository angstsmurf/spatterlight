/* unquill.c: UnQuill's start. It reads the command line
 * (glkunix_startup_code), loads the game file and finds its database
 * (load_database, parse_header), and hands over to run_game (partflow.c).
 * Here too are die(), note(), glk_printf(), dec32(), env_log(), the
 * machines' names, open_main_window(), the transcript toggle, the -i
 * report of each part that test/findcheck.sh compares, and zmem()/zword(),
 * the reads of the game's memory.
 *
 * UnQuill began in 1996 as John Elliott's disassembler of Quill games;
 * see unquill.h for the copyright and licence. His notes on the database
 * follow, as he wrote them, but for the parts that no longer hold.

Format of the Quill database:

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

* Strings are terminated with 0xFF (0 after decoding) rather than 0xE0
(0x1F).
* No Spectrum colour codes in strings; the CPC's own (pens, paper,
inverse, 0x14 to end a row) are described at expch_cpc() in text.c.

Commodore 64 differences:

* Strings are terminated with 0xFF (0 after decoding) rather than 0xE0
(0x1F).
* No Spectrum colour codes in strings.

On every machine find_database() (load.c) looks for the database; it is not
at a fixed address.
*/

#include <getopt.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "capture.h"
#include "charset.h"
#include "colours.h"
#include "decompressz80.h"
#include "dump.h"
#include "font.h"
#include "glkstart.h"
#include "glyphs.h"
#include "load.h"
#include "output.h"
#include "partflow.h"
#include "quillhdr.h"
#include "runner.h"
#include "savefile.h"
#include "screen.h"
#include "text.h"
#include "vises.h"
#include "wedge.h"
#include "words.h"
#include "zxfind.h"

/* The file load_database has read and not yet told the player of, or NULL:
 * it waits for the database's colours, and die() tells if none is found. */
static const struct loaded *untold = NULL;

static void tell_loaded(void)
{
    const struct loaded *game = untold;

    untold = NULL;
    if (game)
	loaded_tell(game);
}

__attribute__((noreturn)) void die(const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    tell_loaded();
    glk_put_string("\n\n*** Fatal Error ***\n\n");
    glk_put_string(buf);
    quit_game();
}

static void script_close(void);

/* Leave the interpreter. Every way out comes here, so that anything to be
 * done first (closing a transcript) has one place to go. */
__attribute__((noreturn)) void quit_game(void)
{
    script_close();
    glk_exit();
}

void note(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
}

void glk_printf(const char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    colour_plain();
    glk_put_string(buf);
}

static const struct { const char *name, *tag; } arches[] = {
    [ARCH_SPECTRUM] = { "Spectrum", "zx" },
    [ARCH_CPC] = { "CPC", "cpc" },
    [ARCH_C64] = { "C64", "c64" },
};

const char *arch_name(int a)
{
    return a >= 0 && a < (int)(sizeof arches / sizeof arches[0])
	   ? arches[a].name : "?";
}

const char *arch_tag(int a)
{
    return a >= 0 && a < (int)(sizeof arches / sizeof arches[0])
	   ? arches[a].tag : "?";
}

FILE *env_log(struct env_log *log)
{
    if (!log->tried)
    {
	const char *path = getenv(log->var);

	log->tried = 1;
	if (path)
	    log->file = fopen(path, log->mode);
    }
    return log->file;
}

/* Ask the player for a file and open it, for usage (a fileusage_*) and
 * mode (a filemode_*). NULL if they cancelled, which sets *cancelled, or
 * if it could not be opened. */
strid_t open_by_prompt(glui32 usage, glui32 mode, int *cancelled)
{
    frefid_t fref = glk_fileref_create_by_prompt(usage, mode, 0);
    strid_t str;

    *cancelled = !fref;
    if (!fref)
	return NULL;
    str = glk_stream_open_file(fref, mode, 0);
    glk_fileref_destroy(fref);
    return str;
}

/* --- Transcript (scripting) --------------------------------------------- *
 * The "#transcript" meta-command toggles a running transcript of the session.
 * We use mainwin's echo stream: while it is set, the Glk library copies
 * everything printed to the window — and the echo of every command the player
 * types — to the stream, which is all a transcript needs. mainwin is opened
 * once (before the play loop) and never replaced during play, so the echo
 * stream survives "play again" and undo-after-death without re-attaching. */
static strid_t scriptstr = NULL;

/* Stop the transcript if one is running: detach it from mainwin, then
 * close it, so that what it holds is written out. */
static void script_close(void)
{
    if (!scriptstr)
	return;
    glk_window_set_echo_stream(mainwin, NULL);
    glk_stream_close(scriptstr, NULL);
    scriptstr = NULL;
}

void script_toggle(void)
{
    int cancelled;

    if (scriptstr)		/* currently scripting: stop */
    {
	/* Printed before detaching so it lands in the transcript itself. */
	glk_put_string("\n[Transcript stopped.]\n");
	script_close();
	return;
    }

    scriptstr = open_by_prompt(fileusage_Transcript | fileusage_TextMode,
			       filemode_Write, &cancelled);
    if (!scriptstr)
    {
	if (!cancelled)
	    glk_put_string("\n[Could not start a transcript.]\n");
	return;
    }
    glk_window_set_echo_stream(mainwin, scriptstr);
    /* Printed after attaching so the transcript opens with this marker. */
    glk_put_string("\n[Transcript started.]\n");
}

/* The options and the game file. usage() lists them from here, and
 * glkunix_startup_code's getopt string must match. */
glkunix_argumentlist_t glkunix_arguments[] = {
    { "-c", glkunix_arg_NoValue, "-c: A C64 game saves in its own runtime's format." },
    { "-i", glkunix_arg_NoValue, "-i: Print what the loader found in each part, and stop." },
    { "-l", glkunix_arg_NoValue, "-l: Read a Spectrum database as a later game's." },
    { "-p", glkunix_arg_NumberValue, "-p: Start at this part of a tape or disk that holds several." },
    { "-t", glkunix_arg_NoValue, "-t: Print the game's tables and texts, and stop." },
    { "", glkunix_arg_ValueFollows, "filename: The game file to load." },
    { NULL, glkunix_arg_End, NULL }
};

/* The database version the command line asked for (-l), which each part
 * of a game starts from. */
static char dbver_option = 0;

static int report_wanted = 0;	/* -i was given */
static int start_part = 1;	/* -p: the part to start at */

/* Say how to run UnQuill, from glkunix_arguments. The Glk library then
 * ends without a window. */
static int usage(const char *title)
{
    const glkunix_argumentlist_t *a;

    fprintf(stderr, "UnQuill plays Quill adventure games from these files:\n");
    list_formats(stderr);
    fprintf(stderr, "Usage: %s", title);
    for (a = glkunix_arguments; a->argtype != glkunix_arg_End; a++)
	if (*a->name)
	    fprintf(stderr, a->argtype == glkunix_arg_NumberValue
			    ? " [%s n]" : " [%s]", a->name);
    fprintf(stderr, " game\n");
    for (a = glkunix_arguments; a->argtype != glkunix_arg_End; a++)
	if (*a->name)
	    fprintf(stderr, "    %s\n", a->desc);
    return FALSE;
}

int glkunix_startup_code(glkunix_startup_t *data)
{
    int c;

#if defined(SPATTERLIGHT) || defined(GARGLK)
    /* Identify ourselves so save/work files land in "UnQuill Files" rather
     * than the "(null) Files" fallback a default "Unknown" program name
     * produces (see glkimp fileref.m gFolderMap). Gargoyle shows the name
     * in its window title and its about box. */
    garglk_set_program_name("UnQuill");
#endif
#ifdef GARGLK
    garglk_set_program_info("UnQuill by John Elliott\n"
			    "Glk port by Tor Andersson\n"
			    "Extended for Spatterlight\n");
#endif

    c64_saves = getenv("UNQUILL_C64_SAVES") != NULL;
    while ((c = getopt(data->argc, data->argv, "ciltp:")) != -1)
    {
	switch (c)
	{
	case 'c': c64_saves = 1; break;
	case 'i': report_wanted = 1; break;
	case 'l': dbver = dbver_option = DB_LATER; break;
	case 't': dump_wanted = 1; break;
	case 'p': start_part = atoi(optarg); break;
	default: return usage(data->argv[0]);
	}
    }

    if (data->argc == optind)
	return usage(data->argv[0]);

    inname = data->argv[optind];

#ifdef GARGLK
    {
	/* Gargoyle titles the window with the story name. */
	const char *base = strrchr(inname, '/');
	const char *bslash = strrchr(base ? base : inname, '\\');

	if (bslash)
	    base = bslash;
	garglk_set_story_name(base ? base + 1 : inname);
    }
#endif

    if ((infile = fopen(inname,"rb")) == NULL)
    {
	fprintf(stderr, "Cannot open file '%s'\n", inname);
	return FALSE;
    }

    return TRUE;
}

/* Where the runtime points the UDG system variable as it starts, or 0:
 * the first LD HL,udg; LD (UDG),HL or LD DE,udg; LD (UDG),DE in memory, the
 * runtime being loaded below its database and anything else. A snapshot
 * taken at a loader's title screen has the loader's UDGs in the variable
 * still: Jakten i Knäckebröhult's are three capitals, Ä Ö Å, where the
 * database has å ä ö Å Ä Ö. An early runtime may be built with its UDGs
 * elsewhere than the usual place: Eurorun's are at 0xF73A. */
static ushort runner_udg(void)
{
    int a;

    for (a = 0x5C00; a < 0xFFF8; a++)
	if ((zmem(a) == 0x21 && zmem(a + 3) == 0x22 && zword(a + 4) == ZX_UDG)
	    || (zmem(a) == 0x11 && zmem(a + 3) == 0xED && zmem(a + 4) == 0x53
		&& zword(a + 5) == ZX_UDG))
	    return zword(a + 1);
    return 0;
}

/* Read the database header at `zxptr` into the globals. */
static void parse_header(ushort zxptr)
{
    /* The UDGs: where the UDG system variable points, which the runtime sets
     * to the start of its database. A snapshot taken before that (Galaxias,
     * Robin of Sherlock, The Big Sleaze, Bored of the Rings parts 2 and 3) or
     * a tape (Bugsy) still has the ROM's default 0xFF58, a copy of its letters
     * A-U, or 0. A later database then starts 169 bytes before the signature,
     * with its UDGs, as Quengle reads them. An early one has its UDGs, then
     * its system messages, at a fixed place 0x3DE bytes before the header:
     * 0x6933 in each early game whose snapshot has the variable set (Sub Sunk,
     * Manor of Madness, Herrgard). Shore Leave's tape has 0 there. */
    udgbase = zword(ZX_UDG);
    if (arch == ARCH_SPECTRUM)
    {
	ushort set = runner_udg();

	if (set >= 0x5C00)
	    udgbase = set;
	else if (udgbase < 0x5C00 || udgbase == 0xFF58)
	    udgbase = dbver > DB_EARLY ? zxptr - 13 - 169 : zxptr - 0x3DE;
    }
    font_init();	/* the font it prints in */
    text_init();	/* how its text is encoded */

    const struct quill_header *h = quill_header(dbver > DB_EARLY);

    maxcar1 = maxcar = zmem(zxptr);	/* the carrying capacity */
    nobj = zmem(zxptr + h->nobj);
    nloc = zmem(zxptr + h->nloc);
    nmsg = zmem(zxptr + h->nmsg);
    if (dbver == DB_EARLY && early_counts[0])
    {
	nobj = early_counts[0];
	nloc = early_counts[1];
	nmsg = early_counts[2];
    }
    resptab = zword(zxptr + h->resptab);
    proctab = zword(zxptr + h->proctab);
    objtab  = zword(zxptr + h->objtab);
    loctab  = zword(zxptr + h->loctab);
    msgtab  = zword(zxptr + h->msgtab);
    conntab = zword(zxptr + h->conntab);
    vocab   = zword(zxptr + h->vocab);
    postab  = zword(zxptr + h->postab);
    if (dbver > DB_EARLY)
    {
	nsys    = zmem(zxptr + h->nsys);
	sysbase = zword(zxptr + h->sysbase);
	objmap  = zword(zxptr + h->objmap);
	dict    = zxptr + h->dict;
    }
    else	/* just after the UDGs, unless the runner says (runner_detect) */
	sysbase = udgbase + 168;
}

/* Read part `part` of the game file and its database; `quiet`: without
 * telling the player what was loaded. parts_now says which part it was. */
static void load_database(int part, int quiet)
{
    struct loaded game;
    ushort db;

    load_file(&game, infile, inname, part);
    loaded_install(&game);
    if (!quiet)
	untold = &game;
    db = find_database();
    if (arch == ARCH_SPECTRUM)	/* the signature's INK n, PAPER n */
	screen_colours = (uchar)((zmem(db - 12) & 7) | (zmem(db - 10) & 7) << 3);
    colour_game_start(db);	/* before anything is printed in them */
    attr_restart();
    tell_loaded();
    loaded_free(&game);
    fix_known_games(db);	/* repairs to broken databases */
    parse_header(db);
    runner_detect(db);	/* what the runner's code says */
    learn_words();	/* to join words broken at a row's end */
}

/* Load part parts_now.part of the file now in infile anew, ready to run. */
static void reset_part(int quiet)
{
    dbver = dbver_option;
    memset(zxmemory, 0, sizeof zxmemory);
    ramsaved = 0;		/* a RAMSAVE was the old part's */
    vises_reset();
    wedge_reset();
    glyphs_forget();
    load_database(parts_now.part, quiet);
}

/* The same, telling the player, with its loading screen. */
void reload_database(void)
{
    reset_part(0);
    show_zx_loadscreen();
}

/* Start part n of the game's tape or disk. */
void load_tape_part(int n)
{
    parts_now.part = n;
    rewind(infile);
    reload_database();
}

winid_t mainwin = 0;

void open_main_window(void)
{
    mainwin = glk_window_open(0, 0, 0, wintype_TextBuffer, 0);
    if (!mainwin)
    {
	/* die() would print to no window. */
	fprintf(stderr, "UnQuill could not open its window.\n");
	quit_game();
    }
    glk_set_window(mainwin);
    colour_forget();
    if (colour_mode)
	colour_window_clear(mainwin);	/* reopened after a loading screen */
}

/* Open the main window and load the game, ready to run. */
void unquill_load(void)
{
    open_main_window();
    load_database(start_part, 0);
}

/* For -i: one line about each part of the game file, as the loader and
 * the database header leave it, for test/findcheck.sh to compare. The
 * memory is hashed from mem_base up. */
static void report_parts(void)
{
    int n, parts = parts_now.count;
    size_t len;
    const uchar *scr;

    for (n = 1; n <= parts; n++)
    {
	if (n > 1)
	{
	    /* as load_tape_part(n) would, without a word */
	    parts_now.part = n;
	    rewind(infile);
	    reset_part(1);
	    show_zx_loadscreen();
	}
	len = (size_t)mem_size;
	if ((size_t)mem_base + len > sizeof zxmemory)
	    len = sizeof zxmemory - mem_base;
	scr = loaded_screen();
	glk_printf("part %d/%d %s arch %s base %04x size %04x dbver %d\n",
		   parts_now.part, parts_now.count, parts_now.medium,
		   arch_tag(arch),
		   mem_base, mem_size, dbver);
	glk_printf(" header udg %04x sys %04x vocab %04x dict %04x"
		   " loc %04x obj %04x msg %04x conn %04x pos %04x map %04x"
		   " proc %04x resp %04x\n",
		   udgbase, sysbase, vocab, dict, loctab, objtab, msgtab,
		   conntab, postab, objmap, proctab, resptab);
	glk_printf(" counts obj %d loc %d msg %d sys %d carry %d"
		   " early %d %d %d colours %02x\n",
		   nobj, nloc, nmsg, nsys, maxcar, early_counts[0],
		   early_counts[1], early_counts[2], screen_colours);
	glk_printf(" runner pause %d nouns %d inkpen %d inks %d rampause %d"
		   " wraps %d clock %d %d %d %d koi7 %d lower %d wedge %d"
		   " prompts %d %d %d %d\n",
		   runner.pause_functions, runner.extra_nouns,
		   runner.cpc.ink_pen, runner.cpc.inks, runner.cpc.ram_pause,
		   runner.wraps, runner.clock, runner.clock_hour,
		   runner.clock_day, runner.clock_frames, koi7, vocab_lower,
		   wedge_loaded(), runner.prompts, runner.prompt_below[0],
		   runner.prompt_below[1], runner.prompt_below[2]);
	glk_printf(" memory %08lx screen %08lx\n",
		   fnv1a(FNV1A_BASIS, zxmemory + mem_base, len),
		   scr ? fnv1a(FNV1A_BASIS, scr, ZX_SCREEN_SIZE) : 0UL);
    }
}

void glk_main(void)
{
    unquill_load();
    if (report_wanted)
    {
	report_parts();
	quit_game();
    }
    if (dump_wanted)
    {
	dump_tables();
	quit_game();
    }
    show_zx_loadscreen();	/* a .z80's or .tzx's, if it had one */
    glk_put_string("\n");

    run_game();
    screen_flush();	/* and a space held back (op_flush) */

    script_close();	/* and any transcript, before we leave */

    glk_put_string("\n");
}

/* A byte of the game's memory. An address outside what was loaded means a
 * bad pointer in the database, or not a Quill game at all. */
uchar zmem(ushort addr)
{
    if (addr < mem_base || addr >= MEM_END)
	die("Invalid address %4.4x requested. Probably not a Quill game.", addr);
    return zxmemory[addr];
}

ushort zword(ushort addr)
{
    return (ushort)(zmem(addr) + (256 * zmem(addr + 1)));
}

void dec32(ushort v)
{
    char decbuf[6];
    int i;

    snprintf(decbuf, sizeof decbuf, "%d", v);
    i=0;
    while (decbuf[i]) opch32(decbuf[i++]);
}
