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
#include "codescan.h"
#include "vises.h"

__attribute__((noreturn)) void die(char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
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
    fprintf(stderr, "UnQuill plays Quill adventure games from .sna, .z80, .tzx, .mgt,\n"
		    ".trd and .t64 files, and from CPCEMU and VICE snapshots.\n");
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

/* Where an early Spectrum runner keeps its system messages, from its own
 * code, or 0. The routine that prints one starts it with LD HL,sysbase
 * after a CP 0xFD; JR NC: 0x6273 in Sub Sunk, at 0x69DB, as the fixed place
 * gives it. Bajke's runner, translated, has its messages elsewhere (0x6B3B),
 * and plain: it complements them when the game starts, with LD HL,addr;
 * LD BC,len, then a loop of LD A,(HL); XOR 0xFF; LD (HL),A, at 0x5F27. A
 * tape holds them as they were saved, so that is done here, unless they
 * already end in the complemented 0x1F, as in a snapshot of a game that has
 * started. Die Strumpfovi's runner, which draws pictures, does other
 * things between the JR NC and the LD HL,sysbase (0x699C), at 0x621D. */
static ushort early_runner_sysbase(ushort zxptr)
{
    static const short print[] = {	/* CP 0xFD; JR NC,+0x11; */
	0xFE, 0xFD, 0x30, 0x11, 0x21, ANY, ANY };	/* LD HL,sysbase */
    static const short load[] = { 0x21, ANY, ANY, 0xCD };  /* LD HL,nn; CALL */
    static const short flip[] = {	/* LD HL,sysbase; LD BC,len */
	0x21, ANY, ANY, 0x01, ANY, ANY,
	0x7E, 0xEE, 0xFF, 0x77, 0x23, 0x0B,	/* LD A,(HL); XOR 0xFF; LD (HL),A; */
	0x78, 0xB1, 0x20, 0xF6 };		/* INC HL; DEC BC; LD A,B; OR C; JR NZ */
    ushort a, sysbase = 0, at, len, i;
    int plain = 0, flipped = 0;

    for (a = mem_base; a + 16 < zxptr && !sysbase; a++)
	if (code_at(zxmemory, mem_size, a - mem_base, print, PAT_LEN(print)))
	    sysbase = zword(a + 5);
    for (a = mem_base; a + 32 < zxptr && !sysbase; a++)
	if (code_at(zxmemory, mem_size, a - mem_base, print, 3))
	    for (at = a + 4; at < a + 20 && !sysbase; at++)
		if (code_at(zxmemory, mem_size, at - mem_base, load,
			    PAT_LEN(load)))
		    sysbase = zword(at + 1);
    if (!sysbase)
	return 0;
    for (a = mem_base; a + 16 < zxptr; a++)
	if (code_at(zxmemory, mem_size, a - mem_base, flip, PAT_LEN(flip))
	    && zword(a + 1) == sysbase)
	{
	    len = zword(a + 4);
	    if ((long)sysbase + len > (long)mem_base + mem_size)
		break;
	    for (i = 0; i < len; i++)
	    {
		plain += zmem(sysbase + i) == 0x1F;
		flipped += zmem(sysbase + i) == 0xFF - 0x1F;
	    }
	    if (plain > flipped)
		for (i = 0; i < len; i++)
		{
		    at = (ushort)(sysbase + i - mem_base);
		    zxmemory[at] ^= 0xFF;
		}
	    break;
	}
    return sysbase;
}

/* Whether an early runner keeps Kontrabant 2's clock. Its interrupt (IM 2,
 * through 0x5D22 to 0x6141) runs every frame:
 *
 *	LD IX,0x5B00 ; LD HL,frames ; DEC (HL) ; JR NZ,done ; LD (HL),50
 *	DEC (IX+0x1B) ; JR NZ,done ; LD (IX+0x1B),60
 *	DEC (IX+0x1C) ; JR NZ,done ; LD (IX+0x1C),60
 *	DEC (IX+0x1D)
 *
 * so flags 27-29 count down the seconds, minutes and hours from 60. The
 * game starts it with flags 27-29 at 60, then sets 26 and 27 to 1; the
 * frame counter starts at the byte the snapshot holds. The sign room lets
 * the player north only while the minutes read 31-44 ("open at a quarter,
 * shut at half"), and the vault door opens only in the first two hours. */
static int countdown_runner_clock(ushort zxptr)
{
    static const short tick[] = {
	0xDD, 0x21, 0x00, 0x5B, 0x21, ANY, ANY, 0x35, 0x20, ANY, 0x36, 0x32,
	0xDD, 0x35, 0x1B, 0x20, ANY, 0xDD, 0x36, 0x1B, 0x3C,
	0xDD, 0x35, 0x1C, 0x20, ANY, 0xDD, 0x36, 0x1C, 0x3C,
	0xDD, 0x35, 0x1D };
    ushort a;

    for (a = mem_base; a + PAT_LEN(tick) < zxptr; a++)
    {
	if (!code_at(zxmemory, mem_size, a - mem_base, tick, PAT_LEN(tick)))
	    continue;
	zx_clock = ZX_CLOCK_COUNTDOWN;
	zx_clock_frames = zmem(zword(a + 5));
	return 1;
    }
    return 0;
}

/* Whether an early Spectrum runner keeps a clock, and where it starts it.
 * Bajke's starts it at 0x5F38, with XOR A; LD B,hour; LD C,day, into flags
 * 27-29 (IX+0x1B-0x1D), and an interrupt every 50th frame (0x5F8D) moves
 * flag 27 on, carrying into 28 at 60 and into 29 after 23. Its game has day
 * and night: with the flags at 0 it starts in the dark at midnight. */
static void early_runner_clock(ushort zxptr)
{
    static const short start[] = {	/* XOR A; LD B,hour; LD C,day; */
	0xAF, 0x06, ANY, 0x0E, ANY,
	0xDD, 0x77, 0x1B, 0xDD, 0x70, 0x1C,	/* LD (IX+0x1B),A ... */
	0xDD, 0x71, 0x1D };
    static const short tick[] = {	/* LD HL,0x5B1B; LD A,60; INC (HL); */
	0x21, 0x1B, 0x5B, 0x3E, 0x3C, 0x34, 0xBE };	/* CP (HL) */
    ushort a, found = 0;

    zx_clock = ZX_CLOCK_NONE;
    if (countdown_runner_clock(zxptr))
	return;
    for (a = mem_base; a + 16 < zxptr; a++)
	if (code_at(zxmemory, mem_size, a - mem_base, tick, PAT_LEN(tick)))
	    found = 1;
    for (a = mem_base; found && a + 21 < zxptr; a++)
	if (code_at(zxmemory, mem_size, a - mem_base, start, PAT_LEN(start)))
	{
	    zx_clock = ZX_CLOCK_BAJKE;
	    zx_clock_hour = zmem(a + 2);
	    zx_clock_day = zmem(a + 4);
	    return;
	}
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
    else if (arch != ARCH_SPECTRUM || !(sysbase = early_runner_sysbase(zxptr)))
	sysbase = udgbase + 168;	/* just after the UDGs */
    if (!dbver && arch == ARCH_SPECTRUM)
    {
	early_runner_clock(zxptr);
	early_text_init();
    }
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
/* Whether the runner has the extra PAUSE functions (selected by flag 28):
 * later Spectrum runners do, with a dispatch that starts LD A,(5B1C); CP n
 * (Earthshock, The Big Sleaze). Plain runners, Brian the Bold's among them,
 * never read flag 28 and only pause, so a game there can keep its own
 * marker in flag 28. The C64 runner's PAUSE is a delay loop and nothing
 * else (I'm Innocent's self-playing ending keeps its step in flag 28), and
 * so is the CPC's: HALT six times, DEC A, JR NZ (0x138D, action 17 of the
 * table at 0x1580 in The Lost Phirious; the same bytes are in every CPC
 * Quill file of the corpus). Lost Phirious 2's GET ROBOT sets flag 28 to 1
 * before a PAUSE, and FIX ROBOT then needs it still 1. The later CPC runner's
 * PAUSE 255 and 254 are RAMsave and RAMload instead (cpc_ram_pause): 2. */
static char find_pause_functions(void)
{
    static const short patch[] = { 0x3A, 0x1C, 0x5B, 0xFE };  /* LD A,(0x5B1C); CP */

    if (arch == ARCH_CPC)
	return cpc_ram_pause ? 2 : 0;
    if (arch != ARCH_SPECTRUM)
	return 0;
    return (char)code_has(zxmemory, sizeof zxmemory, patch, PAT_LEN(patch));
}

/* Whether buf holds a parser that keeps the second and third words after
 * the verb in flags 25 and 26, as the runners of The Big Sleaze and Wolfman
 * do on all three machines. It starts by setting the noun and both flags to
 * 255: LD A,FF; LD (flags+34),A; LD (flags+25),A; LD (flags+26),A on the
 * Spectrum (0x6382 in The Big Sleaze, flags at 0x5B00) and the CPC (flags at
 * 0xA6AE), LDA #FF and three STAs on the C64 (flags at 0xCAB0). Then the
 * same word scanner as the noun's fills them in turn, skipping words that
 * are not in the vocabulary, and stops at the end of the line. */
static int has_extra_nouns(const uchar *buf, size_t len)
{
    static const short z80[] = {	/* LD A,0xFF; LD (nn),A three times */
	0x3E, 0xFF, 0x32, ANY, ANY, 0x32, ANY, ANY, 0x32, ANY, ANY };
    static const short m6502[] = {	/* LDA #0xFF; STA nn three times */
	0xA9, 0xFF, 0x8D, ANY, ANY, 0x8D, ANY, ANY, 0x8D, ANY, ANY };
    size_t i;

    for (i = 0; i + PAT_LEN(z80) <= len; i++)
    {
	ushort a = (ushort)le16(buf + i + 3);	/* the noun */

	if ((long)le16(buf + i + 6) != (long)a - 9
	    || (long)le16(buf + i + 9) != (long)a - 8)
	    continue;
	if (code_at(buf, len, i, z80, PAT_LEN(z80))
	    || code_at(buf, len, i, m6502, PAT_LEN(m6502)))
	    return 1;
    }
    return 0;
}

/* Whether the game's runner has that parser: in memory, or, as on a CPC
 * tape or disk, where the runner is a file of its own, in the game file. */
static char find_extra_nouns(void)
{
    long pos = ftell(infile), len;
    uchar *buf;
    char found = 0;

    if (has_extra_nouns(zxmemory, sizeof zxmemory))
	return 1;
    if (pos < 0 || fseek(infile, 0, SEEK_END) || (len = ftell(infile)) <= 0)
	return 0;
    if ((buf = malloc((size_t)len)) != NULL)
    {
	rewind(infile);
	if (fread(buf, 1, (size_t)len, infile) == (size_t)len)
	    found = (char)has_extra_nouns(buf, (size_t)len);
	free(buf);
    }
    fseek(infile, pos, SEEK_SET);
    return found;
}

static void load_database(void)
{
    ushort db;

    load_game_file();
    db = find_database();
    if (arch == ARCH_SPECTRUM)	/* the signature's INK n, PAPER n */
	screen_colours = (uchar)((zmem(db - 12) & 7) | (zmem(db - 10) & 7) << 3);
    parse_header(db);
    fix_known_games(db);	/* repairs to broken databases */
    pause_functions = find_pause_functions();
    extra_nouns = find_extra_nouns();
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

/* Open the main window and load the game, ready to run. */
void unquill_load(void)
{
    mainwin = glk_window_open(0, 0, 0, wintype_TextBuffer, 0);
    if (!mainwin)
    {
	fprintf(stderr, "could not create glk window!\n");
	glk_exit();
    }
    glk_set_window(mainwin);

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
 * memory is hashed by address, from mem_base, so that the line doesn't
 * depend on how zxmemory holds it. */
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
		   pause_functions, extra_nouns, cpc_ink_pen, cpc_runner_inks,
		   cpc_ram_pause, runner_wraps, zx_clock, zx_clock_hour,
		   zx_clock_day, zx_clock_frames, koi7, vocab_lower,
		   wedge_loaded());
	glk_printf(" memory %08lx screen %08lx\n",
		   fnv1a_more(2166136261UL, zxmemory, len),
		   scr ? fnv1a_more(2166136261UL, scr, 6912) : 0UL);
    }
}

void glk_main(void)
{
    unquill_load();
    if (report_wanted)
    {
	report_parts();
	glk_exit();
    }
    if (dump_wanted)
    {
	dump_tables();
	glk_exit();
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
    if (addr < mem_base || (arch != ARCH_SPECTRUM && addr >= mem_base + mem_size))
	die("Invalid address %4.4x requested. Probably not a Quill game.", addr);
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
