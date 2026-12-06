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


#include "unquill.h"

#include <getopt.h>

#include <stdlib.h>
#include <string.h>

#include "display.h"
#include "load.h"
#include "vises.h"
#include "play.h"
#include "savefile.h"

__attribute__((noreturn)) void die(const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    glk_put_string("\n\n*** Fatal Error ***\n\n");
    glk_put_string(buf);
    quit_game();
}

/* Leave the interpreter. Every way out comes here, so that anything to be
 * done first (closing a transcript, say) has one place to go. */
__attribute__((noreturn)) void quit_game(void)
{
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

/* The arguments: the game file, and -l to read a Spectrum database as a
 * later game's. */
glkunix_argumentlist_t glkunix_arguments[] = {
    { "-c", glkunix_arg_NoValue, "-c: A C64 game saves in its own runtime's format." },
    { "-i", glkunix_arg_NoValue, "-i: Print what the loader found in each part, and stop." },
    { "-l", glkunix_arg_NoValue, "-l: Attempt to interpret as a 'later' type Quill file." },
    { "-p", glkunix_arg_NumberValue, "-p: Start at this part of a tape or disk that holds several." },
    { "-t", glkunix_arg_NoValue, "-t: Print the game's tables and texts, and stop." },
    { "", glkunix_arg_ValueFollows, "filename: The game file to load." },
    { NULL, glkunix_arg_End, NULL }
};

/* The database version the command line asked for (-l), which each part
 * of a game starts from. */
static char dbver_option = 0;

static int report_wanted = 0;	/* -i was given */

/* Say how to run UnQuill. The Glk library then ends without a window. */
static int usage(const char *title)
{
    fprintf(stderr, "UnQuill plays Quill adventure games from these files:\n");
    list_formats(stderr);
    fprintf(stderr, "Usage: %s [-c] [-i] [-l] [-t] [-p part] game\n", title);
    fprintf(stderr, "    -c  a C64 game saves in its own runtime's format\n");
    fprintf(stderr, "    -i  print what the loader found in each part, and stop\n");
    fprintf(stderr, "    -l  read a Spectrum database as a later game's\n");
    fprintf(stderr, "    -t  print the game's tables and texts, and stop\n");
    fprintf(stderr, "    -p  start at this part of a tape or disk that holds several\n");
    return FALSE;
}

int glkunix_startup_code(glkunix_startup_t *data)
{
    int c;

#ifdef SPATTERLIGHT
    /* Identify ourselves so save/work files land in "UnQuill Files" rather
     * than the "(null) Files" fallback a default "Unknown" program name
     * produces (see glkimp fileref.m gFolderMap). */
    garglk_set_program_name("UnQuill");
#endif


    c64_saves = getenv("UNQUILL_C64_SAVES") != NULL;
    while ((c = getopt(data->argc, data->argv, "ciltp:")) != -1)
    {
	switch (c)
	{
	case 'c': c64_saves = 1; break;
	case 'i': report_wanted = 1; break;
	case 'l': dbver = dbver_option = 10; break;
	case 't': dump_wanted = 1; break;
	case 'p': tape_part = atoi(optarg); break;
	default: return usage(data->argv[0]);
	}
    }

    if (data->argc == optind)
	return usage(data->argv[0]);

    inname = data->argv[optind];

    if ((infile = fopen(inname,"rb")) == NULL)
    {
	fprintf(stderr, "Cannot open file '%s'\n", inname);
	return FALSE;
    }

    return TRUE;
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
    udgbase = zword(23675);
    if (arch == ARCH_SPECTRUM && (udgbase < 0x5C00 || udgbase == 0xFF58))
	udgbase = dbver ? zxptr - 13 - 169 : zxptr - 0x3DE;
    font_init();	/* the font it prints in */
    text_init();	/* how its text is encoded */

    maxcar1 = maxcar = zmem(zxptr);	/* the carrying capacity */
    nobj = zmem(zxptr + 1);
    nloc = zmem(zxptr + 2);
    nmsg = zmem(zxptr + 3);
    if (!dbver && early_counts[0])
    {
	nobj = early_counts[0];
	nloc = early_counts[1];
	nmsg = early_counts[2];
    }
    if (dbver)
    {
	++zxptr;	/* a later header has one byte more */
	nsys  = zmem(zxptr + 3);
	vocab = zword(zxptr + 18);
	dict  = zxptr + 29;
    }
    else
	vocab = zword(zxptr + 16);

    resptab = zword(zxptr + 4);
    proctab = zword(zxptr + 6);
    objtab  = zword(zxptr + 8);
    loctab  = zword(zxptr + 10);
    msgtab  = zword(zxptr + 12);
    if (dbver)
	sysbase = zword(zxptr + 14);
    else	/* just after the UDGs, unless the runner says (runner_detect) */
	sysbase = udgbase + 168;
    conntab = zword(zxptr + 14 + (dbver ? 2 : 0));
    if (dbver)
	objmap = zword(zxptr + 22);
    postab  = zword(zxptr + 18 + (dbver ? 2 : 0));
}

/* Play games until the player quits. A game that ends asks whether to play
 * again; besides yes and no it takes "#undo", which goes back to the move
 * before the end and plays on, without starting again (and so without the
 * introduction). */
static int load_next_part(void);
static int load_wanted_part(void);
static int offer_next_part(void);

static void run_game(void)
{
    int again = 0;

    ramsaved = 0;
    for (;;)
    {
	/* A game played again after its end goes on with the random numbers,
	 * so the chances that come before any input do not repeat (The Magic
	 * Journey's start object). A part that is loaded starts them again. */
	if (!again)
	    set_erkyrath_random(gli_determinism ? 1234 : 0);
	again = 0;
	estop = 0;
	undo_reset();	/* a new game has no undo history */
	initgame();
	for (;;)
	{
	    playgame();
	    if (load_wanted_part())
		break;	/* another part of the tape starts */
	    if (estop)
		break;	/* an emergency stop: the game restarts */
	    if (load_next_part())
		break;	/* the next part starts, and loads the position */
	    if (tape_part < tape_parts)
	    {
		int answer = offer_next_part();

		if (answer == END_UNDO)
		    continue;
		if (answer == END_AGAIN)
		    break;	/* the next part starts */
	    }
	    sysmess(13);
	    opch32('\n');
	    switch (end_game_prompt())
	    {
	    case END_UNDO:
		continue;
	    case END_QUIT:
		sysmess(14);
		return;
	    default:
		again = 1;	/* END_AGAIN */
		break;
	    }
	    break;
	}
    }
}

/* Read the game file and its database. */
static void load_database(void)
{
    ushort db;

    load_game_file();
    db = find_database();
    if (arch == ARCH_SPECTRUM)	/* the signature's INK n, PAPER n */
	screen_colours = (uchar)((zmem(db - 12) & 7) | (zmem(db - 10) & 7) << 3);
    parse_header(db);
    runner_detect(db);	/* what the runner's code says */
    fix_known_games(db);	/* repairs to broken databases */
    learn_words();	/* to join words broken at a row's end */
}

/* Load the game anew, from the file now in infile, ready to run. */
static void reset_database(void)
{
    dbver = dbver_option;
    memset(zxmemory, 0, sizeof zxmemory);
    ramsaved = 0;		/* a RAMSAVE was the old part's */
    vises_reset();
    wedge_reset();
    glyphs_forget();
    load_database();
}

/* The same, with its loading screen. */
static void reload_database(void)
{
    reset_database();
    show_zx_loadscreen();
}

/* Start part n of the game's tape. */
static void load_tape_part(int n)
{
    tape_part = n;
    rewind(infile);
    reload_database();
}

/* Start the part #part asked for. Returns 0 if it asked for none. */
static int load_wanted_part(void)
{
    int n = part_wanted;

    if (!n)
	return 0;
    part_wanted = 0;
    glk_put_string("\n");
    load_tape_part(n);
    return 1;
}

/* A part has ended without keeping a position, and its tape holds another.
 * The game doesn't say whether it was won, so ask: END_AGAIN if the next
 * part has been loaded, END_QUIT if not, or END_UNDO. */
static int offer_next_part(void)
{
    int answer;

    glk_printf("\n[The %s holds part %d of %d next. Load it?] ",
	       parts_medium, tape_part + 1, tape_parts);
    answer = end_game_prompt();
    if (answer == END_AGAIN)
    {
	glk_put_string("\n");
	load_tape_part(tape_part + 1);
    }
    return answer;
}

/* Make the file next, to be freed, the game's, as part `part` of it: the
 * path it had is freed if *owned. Returns 0 if it can't be opened. */
static int open_part(char *next, int part, char **owned)
{
    const char *slash;
    FILE *f;

    if ((f = fopen(next, "rb")) == NULL)
    {
	free(next);
	return 0;
    }
    slash = strrchr(next, '/');
    glk_put_string("\n[The next part, ");
    glk_put_string((char *)(slash ? slash + 1 : next));
    glk_put_string(", is loaded.]\n\n");

    fclose(infile);
    infile = f;
    free(*owned);
    inname = *owned = next;
    tape_part = part;
    reload_database();
    return 1;
}

/* How many parts the file path holds, loading it in place of the game
 * without a word: the game is to be loaded again after. 0 if it can't be
 * opened. */
static int parts_in(char *path)
{
    FILE *f = fopen(path, "rb"), *was = infile;
    char *name = inname;

    if (!f)
	return 0;
    infile = f;
    inname = path;
    tape_part = 1;
    memset(zxmemory, 0, sizeof zxmemory);
    load_quiet = 1;
    load_game_file();
    load_quiet = 0;
    fclose(f);
    infile = was;
    inname = name;
    return tape_parts;
}

/* The file of the part the ending part named for the player to load next
 * (see part_named), to be freed, with the part's number on its tape or
 * disk in *part; NULL if it named none, named itself, or names one there
 * isn't. Robin of Sherlock's part 3 goes back to part 2, and its part 2
 * back to part 1, which the order of the parts wouldn't say; on the CPC's
 * tapes, side A holds parts 1 and 2, side B part 3. */
static char *named_part(int *part)
{
    char **files, *path = NULL;
    int n = part_named(), count = 0, i, before = 0, here, was = tape_part;

    if (n == 0)
	return NULL;
    files = part_files(&count);
    if (!files)
    {
	if (n == tape_part || n > tape_parts)
	    return NULL;
	*part = n;
	path = malloc(strlen(inname) + 1);
	if (path)
	    strcpy(path, inname);
	return path;
    }
    for (i = 0; i < count && !path; i++)
    {
	here = parts_in(files[i]);
	if (n <= before + here
	    && (strcmp(files[i], inname) || n - before != was))
	{
	    path = files[i];
	    files[i] = NULL;
	    *part = n - before;
	}
	before += here;
    }
    for (i = 0; i < count; i++)
	free(files[i]);
    free(files);
    if (!path)
    {
	/* the game, as it was */
	tape_part = was;
	load_quiet = 1;
	reset_database();
	load_quiet = 0;
    }
    return path;
}

/* When a part that kept its position for the next one has ended, start
 * the next part in its place: the one it named (see named_part), or else
 * the next on the same tape, or else the next
 * file, or else a part that was skipped, or else the first part, once (see
 * parts.c). Returns 0 if there is none. */
static int load_next_part(void)
{
    static char *owned = NULL;	/* inname, when it is ours */
    char *next;
    int part = 1;

    if (!part_kept())
	return 0;
    if ((next = named_part(&part)) != NULL)
    {
	if (!strcmp(next, inname))
	{
	    free(next);
	    glk_printf("\n[Part %d on the %s is loaded.]\n\n", part, parts_medium);
	    load_tape_part(part);
	    return 1;
	}
	return open_part(next, part, &owned);
    }
    if (tape_part < tape_parts)
    {
	glk_printf("\n[The next part on the %s is loaded.]\n\n", parts_medium);
	load_tape_part(tape_part + 1);
	return 1;
    }

    next = next_part_file();
    if (!next)
	next = part_skipped(&part);
    if (!next)
	next = first_part();
    if (!next)
	return 0;
    if (!strcmp(next, inname))
    {
	free(next);
	glk_printf("\n[Part %d on the %s is loaded.]\n\n", part, parts_medium);
	load_tape_part(part);
	return 1;
    }
    return open_part(next, part, &owned);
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
}

/* Open the main window and load the game, ready to run. */
void unquill_load(void)
{
    open_main_window();
    load_database();
}

/* FNV-1a of n bytes, continuing from h. */
static unsigned long fnv1a_more(unsigned long h, const uchar *p, size_t n)
{
    while (n--)
	h = ((h ^ *p++) * 16777619UL) & 0xFFFFFFFFUL;
    return h;
}

/* For -i: one line about each part of the game file, as the loader and
 * the database header leave it, for test/findcheck.sh to compare. The
 * memory is hashed from mem_base up. */
static void report_parts(void)
{
    static const char *archs[] = { "zx", "cpc", "c64" };
    int n, parts = tape_parts;
    size_t len;
    const uchar *scr;

    for (n = 1; n <= parts; n++)
    {
	if (n > 1)
	{
	    load_quiet = 1;
	    load_tape_part(n);
	}
	len = (size_t)mem_size;
	if ((size_t)mem_base + len > sizeof zxmemory)
	    len = sizeof zxmemory - mem_base;
	scr = loaded_screen();
	glk_printf("part %d/%d %s arch %s base %04x size %04x dbver %d\n",
		   tape_part, tape_parts, parts_medium,
		   arch >= 0 && arch < 3 ? archs[(int)arch] : "?",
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
		   " wraps %d clock %d %d %d %d koi7 %d lower %d wedge %d\n",
		   runner.pause_functions, runner.extra_nouns,
		   runner.cpc.ink_pen, runner.cpc.inks, runner.cpc.ram_pause,
		   runner.wraps, runner.clock, runner.clock_hour,
		   runner.clock_day, runner.clock_frames, koi7, vocab_lower,
		   wedge_loaded());
	glk_printf(" memory %08lx screen %08lx\n",
		   fnv1a_more(2166136261UL, zxmemory + mem_base, len),
		   scr ? fnv1a_more(2166136261UL, scr, 6912) : 0UL);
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

    /* Flush and close any open transcript before we leave. */
    if (scriptstr)
    {
	glk_window_set_echo_stream(mainwin, NULL);
	glk_stream_close(scriptstr, NULL);
	scriptstr = NULL;
    }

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

    sprintf(decbuf,"%d",v);
    i=0;
    while (decbuf[i]) opch32(decbuf[i++]);
}
