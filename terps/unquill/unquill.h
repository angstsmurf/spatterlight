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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include <stdarg.h>
#include <time.h>
#include <unistd.h>

#include "glk.h"
#include "glkstart.h"
#include "randomness.h"

typedef unsigned char uchar;     /* for brevity */
typedef unsigned short ushort;   /* -- ditto -- */

__attribute__((noreturn, format(printf, 1, 2)))
void die(const char *fmt, ...);	/* a fatal error */
__attribute__((noreturn)) void quit_game(void);	/* every way out */
__attribute__((format(printf, 1, 2)))
void glk_printf(const char *fmt, ...);
/* A diagnostic, on stderr: what the loader made of a file. */
__attribute__((format(printf, 1, 2)))
void note(const char *fmt, ...);
void myreadline(char *buf, int cap);
int getch(void);
char yesno(void);		/* 'Y' or 'N' */
extern unsigned long input_count;	/* commands and answers (input.c) */

uchar zmem(ushort);
ushort zword(ushort);
void clrscr(void);
void oneitem(ushort,uchar);
void opch32(char);
void op_flush(void);		/* output.c: what opch32 holds back */
void raw_log(char ch);		/* see UNQUILL_RAWLOG (output.c) */
void raw_log_mark(const char *what);	/* see UNQUILL_RAWLOG (output.c) */
void opgfx(uchar);		/* graphics character 128-164, inline */
void op_pad_row(void);		/* spaces to the row's end */
int glyph_drawable(uchar);	/* whether draw_glyph() can draw it */
int font_glyph(uchar);		/* the graphic a font symbol is, or 0 */
uchar glyph_letter(uchar);	/* the accented letter a graphic draws, or 0 */
uchar font_letter(uchar);	/* the accented letter or quote a font symbol draws, or 0 */
void select_font(int);		/* PAUSE 7 or 8 */
void font_init(void);		/* find the game's fonts, after loading */
void font_restart(void);	/* the font the game starts in */
void font_pack_state(uchar *state);	/* the font and capacity a save keeps */
void font_unpack_state(const uchar *state);
void charset_detect(void);	/* KOI-7? a lower-case vocabulary? */
glui32 char_uni(uchar);		/* the character a byte of text is */
/* An em dash, for a hyphen at a row's end that is one: a byte no game's
 * text prints (its codes from 0x80 are graphics). */
#define EM_DASH 0x97
#define EM_DASH_STR "\x97"
uchar uni_char(glui32);		/* the byte a typed character is, or '?' */
extern char koi7, vocab_lower;
int draw_glyph(uchar);		/* its picture; 0 if it can't be drawn */
int draw_glyph_cell(uchar);	/* the same, one Preformatted cell wide */
int draw_dropcap(uchar, uchar);	/* two of them stacked, hanging down */
void opattr(uchar code, uchar value);	/* a PRINTed colour code */
void put_ch(char);
void put_line_break(void);
void put_str(const char *);
void status_begin(void);
void status_end(void);
void status_bar(void (*print)(void), int col);	/* a line drawn at the top */
extern winid_t statuswin;		/* the status window (screen.c) */
void draw_location_graphic(uchar loc);	/* illustrator.c */
void pic_relayout(void);		/* illustrator.c */
int  picture_render(uchar loc, uchar *scr);	/* illustrator.c */
void unquill_load(void);			/* unquill.c */
void open_main_window(void);		/* mainwin, or quit */
extern winid_t mainwin;			/* the game's window (unquill.c) */
void fix_known_games(ushort zxptr);	/* gamefix.c */
void wedge_reset(void);
void wedge_file(const char *name, int part, const uchar *prg, long len);
int wedge_loaded(void);		/* wedge.c: Time Thief's text wedge */
int wedge_note(void);
int wedge_room(void);
void wedge_objects(void);
int wedge_inventory(void);
int part_save(const uchar *buf, unsigned len);	/* parts.c */
int part_load(uchar *buf, unsigned len, char *from, size_t cap);
int part_kept(void);
char *next_part_file(void);	/* the next part, once this one has ended */
char *part_skipped(int *part);
char *first_part(void);		/* back to it, once the last has ended */
char **part_files(int *count);	/* every part's file, in order */
void part_text(char ch);	/* the text a part ends with */
int part_named(void);		/* the part it says to load */
enum {				/* what save_origin_read() returns */
    SAVED_UNKNOWN,		/* the file does not say */
    SAVED_HERE,			/* in this part, any release of it */
    SAVED_ELSEWHERE		/* in another part or game */
};
void save_origin_write(strid_t str);
int save_origin_read(strid_t str, char *from, size_t cap);
glui32 pic_flash_interval(void);	/* illustrator.c */
void pic_flash_advance(glui32 ms);	/* illustrator.c */
void do_pause(glui32 millisecs);
void beep(uchar pitch, uchar duration);	/* BEEP (input.c) */
#ifdef SPATTERLIGHT
void win_beep_spectrum(int pitch, int duration);
#endif

/* The player's settings (settings.c). */
int setting_graphics(void);	/* pictures are on */
int setting_delays(void);	/* pauses are on */
int setting_slowdraw(void);	/* draw pictures slowly, as the original */

/* The Glk library's settings. */
extern glui32 gli_determinism;	/* deterministic, for tests */
#ifdef SPATTERLIGHT
extern int gli_enable_graphics;	/* pictures are on */
extern int gli_slowdraw;	/* draw pictures slowly, as the original */
extern int gli_sa_delays;	/* pauses are on */
extern int gli_voiceover_on;	/* VoiceOver is running */
extern float gcellw, gcellh;	/* the grid font's cell */
glui32 gli_add_resource_from_path(glui32 usage, const char *path,
				  glui32 offset, glui32 length);
extern char tempdir[];		/* the session's own temp folder, or "" */
void gettempdir(void);		/* make tempdir; it goes at glk_exit() */
#endif
void text_init(void);		/* choose the text decoder, after loading */

/* runner.c: what the runner's code says of it. */
enum { PACK_NONE, PACK_KELER, PACK_FIRELANCE };
/* An early runner's clock in flags 27-29: Bajke's minutes, hours and day,
 * which a real second moves on a minute, and where it starts; or
 * Kontrabant 2's seconds, minutes and hours, which count down from 60 in
 * real time, and where its frame counter starts. */
enum { ZX_CLOCK_NONE, ZX_CLOCK_BAJKE, ZX_CLOCK_COUNTDOWN };
#define EARLY_SYSMESS 29
struct cpc_runner {		/* the CPC runner's, below the database */
    char ink_pen;		/* INK has no pen operand */
    char inks;			/* it starts its inks from 0x1BCC */
    char ram_pause;		/* PAUSE 255/254 is RAMsave/RAMload */
};
struct runner {
    char pause_functions;	/* PAUSE extras: 1 by flag 28, 2 CPC 255/254 */
    char extra_nouns;		/* the 2nd and 3rd words go in flags 25-26 */
    char wraps;			/* its print routine wraps words */
    uchar clock, clock_hour, clock_day, clock_frames;	/* ZX_CLOCK_... */
    char pack;			/* an early runner's: PACK_... */
    ushort dict;		/* and the dictionary of its entries */
    const ushort *sys_sites;	/* where an early runner loads each system
				 * message's address (EARLY_SYSMESS), or NULL */
    struct cpc_runner cpc;
};
extern struct runner runner;
void runner_detect(ushort db);	/* after parse_header() */

char present(uchar);
void listat(uchar);
void initgame(void);
void playgame(void);
void sysmess(uchar);		/* one with a picture as the screen */
void sysmess_text(uchar);	/* a system message, as it is */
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
    SYS_EARLY_COUNT = 29	/* an early game's system messages */
};
int sysmess_has_letters(uchar);	/* 0: a marker of no words */
void message(uchar);		/* MESSAGE: one with a picture as the screen */
uchar condtrue(ushort);
ushort cond_end(ushort);	/* past the 0xFF ending the conditions */
uchar autobj(uchar);
/* What running an entry's actions (runact) or a whole table (doproc) says
 * the play loop does next. */
enum run_result {
    RUN_ON,			/* runact: go on to the next entry; doproc:
				 * no entry ran, the table fell off its end */
    RUN_DONE,			/* DONE, or what ends a turn the same way */
    RUN_DESC,			/* describe the location (DESC, LOAD, ...) */
    RUN_END			/* the game is over (END) */
};
enum run_result runact(ushort, uchar);
int act_operands(uchar);	/* -1: no action, as dbver numbers them */
const char *act_name(uchar);	/* its name, or NULL */
const char *cond_name(uchar);	/* a condition's name, or NULL */
void dump_tables(void);		/* dump.c: -t prints the game's tables */
extern int dump_wanted;		/* -t was given */
void dec32(ushort);
/* "#transcript" meta-command: start/stop a transcript of the session (unquill.c) */
void script_toggle(void);

/* Supported architectures */
#define ARCH_SPECTRUM 0
#define ARCH_CPC      1
#define ARCH_C64      2

/* --- Globals (defined in globals.c) -------------------------------------- */

/* The machine's 64K, each byte at its own address. Only what the loader
 * took is valid: the Spectrum's from 0x5C00 up, the CPC's from 0x1B00, or
 * the C64's whole 64K; the rest is zero. zmem() stops at anything else. */
extern uchar zxmemory[0x10000];
extern ushort mem_base;		/* the first address loaded */
extern ushort mem_size;		/* how many bytes were loaded */
#define MEM_END ((size_t)mem_base + mem_size)	/* and after the last */
extern int tape_part, tape_parts, part_wanted;
extern const char *parts_medium;
extern char *inname;		/* the game file's name */
extern FILE *infile;		/* the game file */

/* The database header. */
extern char arch;		/* ARCH_SPECTRUM, ARCH_CPC or ARCH_C64 */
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
extern ushort udgbase;		/* Spectrum UDGs (144-164), 8 bytes each */
extern ushort conntab;		/* the connections */
extern ushort postab;		/* where the objects start */
extern ushort objmap;		/* which word names each object */
extern ushort proctab, resptab;	/* the process and response tables */
extern uchar nobj, nloc, nmsg, nsys;	/* how many objects, locations,
				 * messages and system messages */
extern uchar maxcar;		/* how many objects the player can carry */

/* The game's state. */
#define NFLAGS    37		/* flags 0-36 */
#define NOBJPOS   255		/* object positions */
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
