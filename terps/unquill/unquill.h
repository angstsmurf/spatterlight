/* UnQuill: Disassemble and play games written with the "Quill" adventure game system
    Copyright (C) 1996,1999	John Elliott
    Copyright (C) 2005,		Tor Andersson

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
*/

#ifndef UNQUILL_H
#define UNQUILL_H

#include <stdio.h>		/* FILE */
#include <stddef.h>		/* size_t */

#include "glk.h"

typedef unsigned char uchar;     /* for brevity */
typedef unsigned short ushort;   /* -- ditto -- */

/* Each module declares what it offers in a header of its own. This one
 * has the types, the memory, the globals, and the few that every module
 * uses (unquill.c).
 *
 * The environment variables UnQuill reads, each documented beside its
 * reader:
 *   UNQUILL_C64_SAVES     as -c: C64 games save in the C64's format
 *                         (unquill.c, savefile.c)
 *   UNQUILL_RAWLOG        a file to log the game's text to before it is
 *                         reflowed (output.c, for test/wrapcheck.py)
 *   UNQUILL_LAYOUTLOG     a file to log each screen laid out to (screen.c,
 *                         for test/layoutcheck)
 *   UNQUILL_ACCENTLOG     a file to add each new accented glyph to (font.c,
 *                         for test/accentcheck)
 * and those of the test build's Glk (cli_glk.c): UNQUILL_CLI_NOECHO,
 * UNQUILL_CLI_IMAGES and UNQUILL_CLI_PICTURES. */

__attribute__((noreturn, format(printf, 1, 2)))
void die(const char *fmt, ...);	/* a fatal error */
__attribute__((noreturn)) void quit_game(void);	/* every way out */
__attribute__((format(printf, 1, 2)))
void glk_printf(const char *fmt, ...);
/* A diagnostic, on stderr: what the loader made of a file. */
__attribute__((format(printf, 1, 2)))
void note(const char *fmt, ...);

uchar zmem(ushort);
ushort zword(ushort);

/* FNV-1a, 32 bits: the n bytes at p mixed into hash h, which starts at
 * FNV1A_BASIS. The fixes know a game by it (gamefix.c), a save its part
 * (parts.c), and findcheck the memory (unquill.c). */
#define FNV1A_BASIS 0x811C9DC5UL
static inline unsigned long fnv1a_byte(unsigned long h, uchar b)
{
    return ((h ^ b) * 0x01000193UL) & 0xFFFFFFFFUL;
}
static inline unsigned long fnv1a(unsigned long h, const uchar *p, size_t n)
{
    while (n--)
	h = fnv1a_byte(h, *p++);
    return h;
}
void dec32(ushort);		/* a number, printed by opch32() */

void unquill_load(void);	/* load the game, from the command line */
/* The game file in infile anew, with its loading screen (partflow.c) */
void reload_database(void);
void load_tape_part(int n);	/* part n of the game's tape or disk */
void open_main_window(void);	/* mainwin, or quit */
extern winid_t mainwin;		/* the game's window */
/* The log file named by the environment variable `var` */
struct env_log
{
    const char *var;		/* the variable */
    const char *mode;		/* fopen's mode: "w" or "a" */
    FILE *file;			/* the file, or NULL */
    int tried;			/* the variable has been read */
};
/* The log's file, opened the first time it is asked for; NULL if the
 * variable is not set or the file cannot be opened. */
FILE *env_log(struct env_log *log);
/* Ask for a file and open it; NULL if cancelled (*cancelled) or not opened */
strid_t open_by_prompt(glui32 usage, glui32 mode, int *cancelled);
/* "#transcript" meta-command: start/stop a transcript of the session */
void script_toggle(void);

/* The system messages printed by number, numbered alike in every game
 * unless it says "later". condact.c numbers those that early and later
 * games number apart (sysmess_id). */
enum {
    SYS_DARK = 0,		/* "Everything is dark" */
    SYS_ALSO_SEE = 1,		/* alsosee's first value */
    SYS_PROMPT = 2,		/* the first of the four prompts */
    SYS_NOT_UNDERSTOOD = 6,	/* an unknown verb */
    SYS_CANT_GO = 7,		/* a movement verb that leads nowhere */
    SYS_CANT = 8,		/* any other verb that does nothing */
    SYS_CARRYING = 9,		/* INVEN: "You have with you" */
    SYS_WORN = 10,		/* INVEN: " (worn)" */
    SYS_NOTHING = 11,		/* INVEN: "Nothing at all" */
    SYS_QUIT_SURE = 12,		/* QUIT */
    SYS_PLAY_AGAIN = 13,	/* the end of the game */
    SYS_BYE = 14,
    SYS_OK = 15,
    SYS_ANYKEY = 16,
    SYS_TURNS = 17,		/* TURNS: "You have taken " */
    SYS_TURN = 18,		/* TURNS: " turn" */
    SYS_TURN_S = 19,		/* later TURNS: "s" */
    SYS_TURN_END = 20,		/* later TURNS: "." */
    SYS_SCORE_END = 22,		/* later SCORE: " points." */
    SYS_EARLY_CURSOR = 28,	/* an early game's input cursor */
    /* The countdown runner's TURNS (clock_turns): */
    SYS_COUNTDOWN_TIME = 17,	/* "In " */
    SYS_COUNTDOWN_TURNS = 18,	/* " you have typed " */
    SYS_COUNTDOWN_SCORE = 19,	/* " commands, and scored " */
    SYS_COUNTDOWN_END = 29	/* " %.", which the usual runner has not */
};

/* Supported architectures */
#define ARCH_SPECTRUM 0
#define ARCH_CPC      1
#define ARCH_C64      2

/* An architecture's name ("Spectrum"), or its tag in -i's report ("zx");
 * "?" for none of them (unquill.c). */
const char *arch_name(int a);
const char *arch_tag(int a);

/* --- Globals (defined in globals.c) -------------------------------------- */

/* The machine's 64K, each byte at its own address. Only what the loader
 * took is valid: the Spectrum's from 0x5C00 up, the CPC's from 0x1B00, or
 * the C64's whole 64K; the rest is zero. zmem() stops at anything else. */
extern uchar zxmemory[0x10000];
extern ushort mem_base;		/* the first address loaded */
extern ushort mem_size;		/* how many bytes were loaded */
#define MEM_END ((size_t)mem_base + mem_size)	/* and after the last */
extern char *inname;		/* the game file's name */
extern FILE *infile;		/* the game file */

/* The database header. */
extern char arch;		/* ARCH_SPECTRUM, ARCH_CPC or ARCH_C64 */

/* The screen's columns: 32 on the Spectrum, 40 on the C64 and the CPC. */
#define SCREEN_COLS_MAX 40
#define SCREEN_COLS (arch == ARCH_SPECTRUM ? 32 : 40)
extern char dbver;		/* which engine the database is for: */
enum {
    DB_EARLY = 0,		/* an early Spectrum game */
    DB_C64 = 5,			/* a C64 game, or numbered as one */
    DB_LATER = 10		/* a later Spectrum game, or CPC */
};
extern int early_counts[3];	/* an early game's objects, locations and
				 * messages, when its header does not hold
				 * them (Die Strumpfovi), or 0 */
extern ushort vocab, dict;	/* the vocabulary; the text compression
				 * dictionary (later games) */
extern ushort loctab, objtab, msgtab;	/* location, object and message texts */
extern uchar screen_colours;	/* Spectrum: the starting ink | paper << 3 */
extern ushort sysbase;		/* the system messages */
extern ushort udgbase;		/* Spectrum UDGs, 8 bytes each: */
#define UDG_GLYPH 144		/* the first one's code, */
#define DICT_CODE 165		/* and the one after the last, the first of
				 * the dictionary's entries, or a keyword */
extern ushort conntab;		/* the connections */
extern ushort postab;		/* where the objects start */
extern ushort objmap;		/* which word names each object */
extern ushort proctab, resptab;	/* the process and response tables */
extern uchar nobj, nloc, nmsg, nsys;	/* how many objects, locations,
				 * messages and system messages */
extern uchar maxcar;		/* how many objects the player can carry */

/* The game's state. */
#define NFLAGS    37		/* flags 0-36 */
#define NOBJPOS   256		/* object positions: one for each byte an
				 * operand can be, 255 too */
#define SAVE_OBJS 0xDB		/* the object positions a save keeps */
#define STATE_LEN (NFLAGS + SAVE_OBJS)	/* what a save or RAMSAVE keeps */
/* The flags, with the object positions straight after them, as the runners
 * keep them ($5B00 and $5B25 in an early Spectrum one). A flag number past 36
 * is an object's position: Firelance's LET 57 15 moves object 20. */
extern uchar flags[NFLAGS + NOBJPOS];
#define DARK   flags[0]		/* the location is dark (without object 0) */
#define NUMCAR flags[1]		/* how many objects are carried */
#define NOUN2  flags[25]	/* the third and fourth words, in a runner */
#define NOUN3  flags[26]	/* with runner.extra_nouns */
#define PAUSE_FN flags[28]	/* PAUSE's function, with pause_functions */
#define SCORE  flags[30]	/* the score SCORE prints */
#define TURNLO flags[31]	/* the turn count */
#define TURNHI flags[32]
#define VERB   flags[33]	/* this turn's words */
#define NOUN   flags[34]
#define CURLOC flags[35]	/* where the player is */
static inline unsigned turns(void) { return TURNLO + 256u * TURNHI; }
extern uchar *const objpos;	/* where each object is: flags + NFLAGS */
#define LOC_DESTROYED 252	/* object positions that are not locations */
#define LOC_WORN      253
#define LOC_CARRIED   254
#define is_carried_or_worn(obj) \
    (objpos[obj] == LOC_CARRIED || objpos[obj] == LOC_WORN)
extern uchar maxcar1;		/* the carrying capacity: later games can
				 * change it as they go */
extern uchar alsosee;		/* print "You can also see" */
extern uchar fileid;		/* the save file's identity byte */
extern uchar ramsave[STATE_LEN];	/* the RAMSAVE position */
extern uchar ramsaved;		/* whether there is one */
extern uchar estop;		/* an emergency stop: the game restarts */
extern char xpos;		/* the text's screen column */

#endif /* UNQUILL_H */
