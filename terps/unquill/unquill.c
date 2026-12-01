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

#include "load.h"


static ushort ucptr;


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
