/* UnQuill: Disassemble games written with the "Quill" adventure game system
    Copyright (C) 1996-2000  John Elliott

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

/* The play loop: describing a location, the process and response tables,
 * and the parser. What the interpreter answers itself is in meta.c, the
 * undo ring in undo.c, SAVE and LOAD in savefile.c. */

#include <ctype.h>

#include "unquill.h"
#include "capture.h"
#include "charset.h"
#include "colours.h"
#include "eurorun.h"
#include "font.h"
#include "output.h"
#include "partflow.h"
#include "picture.h"
#include "play.h"
#include "probe.h"
#include "randomness.h"
#include "runner.h"
#include "screen.h"
#include "text.h"
#include "wedge.h"

static enum run_result doproc(ushort table, int run_all, uchar verb, uchar noun);
static uchar matchword(char **wordbeg);

void initgame(void)
{
    int    n;
    ushort obase;

    /* The extras later games change: undo.c's capture_undo and apply_undo
     * keep them all, and pack_state (savefile.c) what a save file holds. */
    alsosee = SYS_ALSO_SEE;
    font_restart();
    charset_detect();
    cpc_inks_reset();
    fileid  = 255;
    maxcar1 = maxcar;

    obase = postab; /* Object initial positions table */
    for (n = 0; n < NFLAGS - 1; n++)	/* not flag 36, as before */
	flags[n] = 0;

    clock_start();
    handoff_reset();

    /* Only the game's own objects count as carried: the table ends with
     * 0xFF, and what the copy reads past that is not objects (The Sea
     * Phantom has a stray 0xFE there at 225). */
    NUMCAR = 0;
    for (n = 0; n < NOBJPOS; n++)
    {
	objpos[n] = zmem(obase + n);
	if (n < nobj && objpos[n] == LOC_CARRIED) NUMCAR++;
    }
}

char present(uchar obj)
{
    return is_carried_or_worn(obj) || objpos[obj] == CURLOC;
}

/* Object 0 is the light source: with flag 0 set the player is in the dark
 * unless it is here. */
static int is_dark(void)
{
    return DARK && !present(0);
}

/* Draw the location's picture and print its description and the objects
 * there, as the Spectrum prints them. describe_begin()/describe_end() capture
 * the text in between and lay it out. Only done for a genuine re-describe
 * (movement, a DESC action, an undo or restore): draw_location_graphic
 * redraws the whole picture and replays its reveal. */
static void describe_location(void)
{
    if (wedge_note())	/* Time Thief's, as DESC does it */
	return;
    if (!is_dark() || eurorun_detect())	/* Eurorun draws it in the dark too */
	draw_location_graphic(CURLOC);

    describe_begin();
    if (is_dark())
    {
	sysmess(SYS_DARK);
	opch32('\n');
    }
    else
    {
	if (!wedge_room())
	{
	    oneitem(loctab, CURLOC);
	    opch32('\n');
	    if (eurorun_exits(CURLOC))	/* Eurorun's runner lists the exits */
		opch32('\n');
	}
	if (!wedge_loaded())	/* the wedge's come after the process table */
	    listat(CURLOC);
	put_ch('\n');
    }
    describe_end();
}

/* The countdown flags. 2-4 count the descriptions (3 those made in the
 * dark, 4 those made in the dark without the light source), and 5-10 the
 * turns (9 in the dark, 10 in the dark without the light source). The
 * turn counters go down after the process table runs, which Bugsy needs. */
static void tick_flags_on_describe(void)
{
    if (flags[2]) flags[2]--;
    if (DARK && flags[3]) flags[3]--;
    if (is_dark() && flags[4]) flags[4]--;
}

static void tick_flags_each_turn(void)
{
    int n;

    for (n = 5; n <= 8; n++)
	if (flags[n]) flags[n]--;
    if (DARK && flags[9]) flags[9]--;
    if (is_dark() && flags[10]) flags[10]--;
}

/* The system message of the prompt to print, picked at random as the
 * runner does (runner.c), or else from all four alike. */
static uchar pick_prompt(void)
{
    uchar n = 0, r;

    if (!runner.prompts)
	return (uchar)(SYS_PROMPT + (erkyrath_random() & 3));
    r = (uchar)(1 + erkyrath_random() % 100);
    while (n + 1 < runner.prompts && r >= runner.prompt_below[n])
	n++;
    return (uchar)(SYS_PROMPT + n);
}

/* Print one of the prompts at random, and read the player's line. */
static void read_command(char *buf, int cap)
{
    /* The CPC's prompts start with a row of spaces, to move the cursor down
     * a row from a message left mid-row (Lords of Magic's "Don't understand
     * that"); a message starts at column 0 here, so it is ended now. */
    if (arch == ARCH_CPC && xpos)
	opch32('\n');
    sysmess(pick_prompt());
    opch32('\n');
    /* An early runner's cursor: an inverse space in Sub Sunk, "_" in
     * Bajke. The input line has its own. */
    if (dbver == DB_EARLY && sysmess_has_letters(SYS_EARLY_CURSOR))
	sysmess(SYS_EARLY_CURSOR);
    read_line(buf, cap);
    clock_tick();
}

/* Move the player if this location has a connection for verb. Any word can
 * be a direction: Quill does not insist that it is below 20. */
static int try_move(uchar verb)
{
    ushort conn = zword(2 * CURLOC + conntab);

    for (; zmem(conn) != 0xFF; conn += 2)
	if (zmem(conn) == verb)
	{
	    CURLOC = zmem(conn + 1);
	    return 1;
	}
    return 0;
}

/* Take a turn, and the words of the player's line for it: VERB, NOUN and,
 * in the runners that have them, the two nouns more. The noun is 0xFF if
 * there was none. Returns 0, leaving them alone, if no word was known. */
static int parse_command(char *line, uchar *verb, uchar *noun)
{
    char *p = line;

    TURNLO++;
    if (TURNLO == 0) TURNHI++;

    *verb = matchword(&p);
    if (*verb == 0xFF)
	return 0;
    VERB = *verb;
    NOUN = *noun = matchword(&p);
    if (runner.extra_nouns)	/* The Big Sleaze, Wolfman */
    {
	NOUN2 = matchword(&p);
	NOUN3 = matchword(&p);
    }
    return 1;
}

void playgame(void)
{
    uchar desc = 1, verb, noun;
    enum run_result r;
    char line[LINE_LEN];

    /* The undo stack is *not* cleared here. playgame() is re-entered to
     * resume the same game after an undo-after-death (see end_game_prompt),
     * and that path must keep its history. A genuinely new game clears it
     * via undo_reset() in the caller's play loop. */
    for (;;)
    {
	if (desc)
	{
	    describe_location();
	    tick_flags_on_describe();
	    desc = 0;
	}

	r = doproc(proctab, 1, 0xFF, 0xFF);	/* The Process Table */
	if (r == RUN_DESC)
	{
	    desc = 1;
	    continue;
	}
	if (r == RUN_END)
	    return;
	if (handoff_over())	/* the response table kept the position */
	    return;
	wedge_objects();

	tick_flags_each_turn();

	/* Snapshot the state shown to the player so that a later "#undo"
	 * can roll this move back. */
	save_undo();

	read_command(line, sizeof line - 1);
	switch (handle_meta(line, &desc))
	{
	case LINE_AGAIN:
	    continue;
	case LINE_LEAVE:
	    return;
	}

	if (!parse_command(line, &verb, &noun))
	{
	    sysmess(SYS_NOT_UNDERSTOOD);
	    opch32('\n');
	    continue;
	}

	/* The response table runs after the attempt to move. */
	if (try_move(verb))
	{
	    desc = 1;
	    continue;
	}
	r = doproc(resptab, 0, verb, noun);	/* The Response Table */
	if (r == RUN_DESC)
	    desc = 1;
	else if (r == RUN_END)
	    return;
	else if (r == RUN_ON)	/* "I can't do that/go that way" */
	{
	    sysmess(verb < 20 ? SYS_CANT_GO : SYS_CANT);
	    opch32('\n');
	}
    }
}

/* Whether the vocabulary entry at addr spells word, four characters padded
 * with spaces. Vocabulary is stored complemented. */
static int vocab_word_is(ushort addr, const char *word)
{
    int i;

    for (i = 0; i < 4; i++)
	if (((0xFF - zmem(addr + i)) & 0x7F) != (uchar)word[i])
	    return 0;
    return 1;
}

static int ends_word(char c)
{
    return c == '\0' || c == ' ' || c == '\n' || c == '\r';
}

/* Match a word of player input with the vocabulary table: the first word
 * from *wordbeg on that is in it, by its first four letters. Returns its
 * number and leaves *wordbeg after it, or 0xFF at the end of the line. As
 * Quill does, a run of spaces (or nothing at all) is looked up as a word of
 * four spaces. */
static uchar matchword(char **wordbeg)
{
    char *p = *wordbeg;
    char word[4];
    ushort entry;
    int i;

    for (;;)
    {
	/* The letters in the case of the vocabulary: Diamond's is in
	 * lower case, the KOI-7 letters for Cyrillic. */
	for (i = 0; i < 4; i++)
	    word[i] = ends_word(*p) ? ' '
		    : vocab_lower ? (char)tolower((uchar)*p++)
		    : (char)toupper((uchar)*p++);
	while (!ends_word(*p))
	    p++;
	for (entry = vocab; zmem(entry); entry += 5)
	    if (vocab_word_is(entry, word))
	    {
		*wordbeg = p;
		return zmem(entry + 4);
	    }
	if (*p != ' ')
	{
	    *wordbeg = p;
	    return 0xFF;
	}
	while (*p == ' ')
	    p++;
    }
}

void listat(uchar locno)
{
/* List items at location n */

    uchar any = 0, n;

    for (n=0; n<nobj; n++)
	if (objpos[n] == locno)
	{
	    if (any==0)
	    {
		any = 1;
		if (locno < LOC_WORN)	/* a location, not the player */
		{
		    sysmess(alsosee);
		    put_line_break();
		}
	    }
	    put_str("    ");
	    oneitem(objtab,n);
	    put_line_break();
	}
}

/* Does a table entry's word match the word typed? 0xFF in the entry (_)
 * matches any word, or none. 0xFF typed (no word) matches only that: a game
 * may give a real word the number 254 (Earthshock's COLLAR), so "no noun"
 * can't be stood in for by 254. */
static uchar word_match(uchar typed, uchar entry)
{
    return (uchar)(entry == 0xFF || entry == typed);
}

/* Set while the process table runs (running_process_table). */
static int in_process_table;

int running_process_table(void)
{
    return in_process_table;
}

/* Run a table: every entry if `run_all` (the process table), else those
 * whose words match, until one's actions say to stop. Each entry is four
 * bytes, the verb, the noun and the address of its conditions, and a
 * verb of 0 ends the table. RUN_ON if no entry's conditions held, and
 * RUN_DONE if some did and none stopped. */
static enum run_result doproc(ushort table, int run_all, uchar verb, uchar noun)
{
    enum run_result done = RUN_ON;
    int ran_any = 0;

    in_process_table = run_all;
    for (; zmem(table) && done == RUN_ON; table = (ushort)(table + 4))
    {
	uchar tverb = zmem(table), tnoun = zmem((ushort)(table + 1));
	ushort ccond = zword((ushort)(table + 2));

	if (!run_all && !(word_match(verb, tverb) && word_match(noun, tnoun)))
	    continue;
	if (condtrue(ccond))
	{
	    /* the actions follow the conditions */
	    done = runact(cond_end(ccond), noun);
	    ran_any = 1;
	}
    }
    in_process_table = 0;
    if (done == RUN_ON && ran_any)
	done = RUN_DONE;
    return done;
}

/* The object a noun names, for the AUTOx actions: 0xFF if none does, or
 * if the game is an early one, which has no object words. */
uchar autobj(uchar noun)
{
    uchar n;

    if (dbver == DB_EARLY) return 0xFF;
    if (noun == 0xFF) return 0xFF;	/* no noun */
    for (n = 0; n < nobj; n++) if (noun == zmem(objmap + n)) return n;
    return 0xFF;
}
