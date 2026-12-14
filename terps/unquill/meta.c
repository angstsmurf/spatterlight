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

/* What the interpreter answers itself, before a line reaches the game's
 * parser: the meta-commands (#undo, #save, ...), the old *F and *O
 * diagnostics, and the prompt after the game ends. */

#include <ctype.h>

#include "unquill.h"
#include "colours.h"
#include "input.h"
#include "partflow.h"
#include "play.h"
#include "savefile.h"
#include "screen.h"

/* Case-insensitively match word (which must be lower-case) at the front of
 * line; return the position just past it on success, or NULL. */
static const char *match_word(const char *line, const char *word)
{
    while (*word)
    {
	if (tolower((uchar)*line) != *word) return NULL;
	line++;
	word++;
    }
    return line;
}

/* The interpreter-level meta-commands. These are recognised during play by
 * meta_command() below and acted on before the turn counter advances and before
 * the game's own parser runs, so they never count as a turn or clash with a
 * game's vocabulary. */
enum { META_NONE, META_UNDO, META_RESTORE, META_SAVE,
       META_RESTART, META_QUIT, META_TRANSCRIPT, META_HELP, META_PART,
       META_COLOURS };

static int meta_number;	/* the number after #part, or 0 */
static int meta_switch;	/* after #colours: 1 on, 0 off, -1 neither */

/* Each meta-command word, the action it maps to and its line in the #help
 * listing. A word with no help line is another name for the one before it,
 * and the listing shows it in brackets. */
static const struct { const char *name; int id; const char *help; } meta_words[] = {
    { "undo",       META_UNDO,       "undo the last move" },
    { "save",       META_SAVE,       "save your position to a file" },
    { "restore",    META_RESTORE,    "restore a saved position" },
    { "restart",    META_RESTART,    "start the game again from the beginning" },
    { "quit",       META_QUIT,       "stop playing" },
    { "part",       META_PART,       "start another part of the game" },
    { "transcript", META_TRANSCRIPT, "start/stop recording a transcript" },
    { "script",     META_TRANSCRIPT, NULL },
#ifdef UNQUILL_ZCOLORS
    { "colours",    META_COLOURS,    "on/off: text in the game's own colours" },
    { "colors",     META_COLOURS,    NULL },
#endif
    { "help",       META_HELP,       "show this list" },
    { "commands",   META_HELP,       NULL },
};
#define NMETA (sizeof meta_words / sizeof meta_words[0])

/* If line is an interpreter meta-command, return its META_* id, else
 * META_NONE. Leading and trailing whitespace is ignored and the match is
 * case-insensitive. During play the '#' prefix is required, so a command can
 * never clash with a word in the game's own vocabulary; at the end-of-game
 * prompt (allow_bare) the game's parser is not involved, and a plain "undo"
 * is accepted too. */
static int meta_command(const char *line, int allow_bare)
{
    size_t k;

    while (*line == ' ' || *line == '\t') line++;
    if (*line == '#') line++;
    else if (!allow_bare) return META_NONE;

    for (k = 0; k < NMETA; k++)
    {
	const char *rest = match_word(line, meta_words[k].name);
	if (!rest) continue;
	while (*rest == ' ' || *rest == '\t'
	       || *rest == '\r' || *rest == '\n') rest++;
	if (meta_words[k].id == META_PART)
	{
	    meta_number = 0;
	    while (isdigit((uchar)*rest) && meta_number < 100)
		meta_number = 10 * meta_number + *rest++ - '0';
	    while (isspace((uchar)*rest)) rest++;
	}
	if (meta_words[k].id == META_COLOURS)
	{
	    const char *on = match_word(rest, "on");
	    const char *off = match_word(rest, "off");

	    meta_switch = -1;
	    if (on && (*on == '\0' || isspace((uchar)*on)))
		meta_switch = 1, rest = on;
	    else if (off && (*off == '\0' || isspace((uchar)*off)))
		meta_switch = 0, rest = off;
	    while (isspace((uchar)*rest)) rest++;
	}
	if (*rest == '\0') return meta_words[k].id;
    }
    return META_NONE;
}

/* Print the list of available meta-commands (the #help command). */
static void print_meta_help(void)
{
    size_t k;

    glk_printf("\nInterpreter commands (type with the '#'):\n");
    for (k = 0; k < NMETA; k++)
    {
	if (!meta_words[k].help
	    || (meta_words[k].id == META_PART && parts_now.count < 2))
	    continue;
	glk_printf("  #%-10s %s", meta_words[k].name, meta_words[k].help);
	if (k + 1 < NMETA && !meta_words[k + 1].help)
	    glk_printf(" (#%s)", meta_words[k + 1].name);
	glk_printf("\n");
    }
}

/* Read a line of input. A line that starts with '*' is one of the old
 * diagnostics, which are answered and another line read: *F lists the
 * flags and *O the object positions. */
void read_line(char *buf, int cap)
{
    int n;

    myreadline(buf, cap);
    while (buf[0] == '*')
    {
	if (buf[1] == 'F')
	    for (n = 0; n < NFLAGS - 1; n++)
		glk_printf(" F%3.3d:%3.3d ", n, flags[n]);
	if (buf[1] == 'O')
	    for (n = 0; n < NOBJPOS; n++)
		glk_printf(" O%3.3d:%3.3d ", n, objpos[n]);
	myreadline(buf, cap);
    }
}

/* Act on an interpreter meta-command. None of these count as a turn.
 * #undo/#restore/#save redescribe the location like the game's own verbs;
 * the destructive #restart/#quit confirm first. */
int handle_meta(const char *line, uchar *desc)
{
    switch (meta_command(line, 0))
    {
    case META_UNDO:
	if (restore_undo()) *desc = 1;
	return LINE_AGAIN;
    case META_TRANSCRIPT:
	script_toggle();
	return LINE_AGAIN;
    case META_RESTORE:	/* synonym for the LOAD verb */
	loadgame();
	*desc = 1;
	return LINE_AGAIN;
    case META_SAVE:		/* synonym for the SAVE verb */
	savegame();
	*desc = 1;
	return LINE_AGAIN;
    case META_HELP:
	print_meta_help();
	return LINE_AGAIN;
    case META_COLOURS:
	if (meta_switch < 0 || meta_switch == colour_mode)
	    glk_printf("\nThe game's own colours are %s. (#colours %s)\n",
		       colour_mode ? "on" : "off", colour_mode ? "off" : "on");
	else
	{
	    /* The window is cleared to its new paper: describe again. */
	    colour_set_mode(meta_switch);
	    *desc = 1;
	}
	return LINE_AGAIN;
    case META_RESTART:
	glk_printf("\nRestart from the beginning? ");
	if (yesno() != 'Y') return LINE_AGAIN;
	estop = 1;	/* run_game restarts it (partflow.c's after_play) */
	return LINE_LEAVE;
    case META_PART:
	if (parts_now.count < 2)
	    glk_printf("\nThere is only one part here.\n");
	else if (meta_number < 1 || meta_number > parts_now.count)
	    glk_printf("\nThis is part %d of %d.\n", parts_now.part, parts_now.count);
	else
	{
	    glk_printf("\nStart part %d? ", meta_number);
	    if (yesno() != 'Y') return LINE_AGAIN;
	    parts_now.wanted = meta_number;
	    return LINE_LEAVE;
	}
	return LINE_AGAIN;
    case META_QUIT:
	glk_printf("\nStop playing this game? ");
	if (yesno() != 'Y') return LINE_AGAIN;
	return LINE_LEAVE;	/* -> "play again?" prompt */
    default:
	return LINE_PARSE;
    }
}

/* Handle the prompt shown after the game ends (death or victory), once the
 * game's own "would you like to play again?" message has been printed. Reads
 * a line and recognises three answers:
 *   - "#undo" / "undo": roll back to the move before the game ended and resume
 *     the same game (returns END_UNDO; the caller re-enters playgame without
 *     re-initialising; see undo_fatal_move).
 *   - yes: start a new game            (returns END_AGAIN)
 *   - no:  stop playing                (returns END_QUIT)
 * The game's *F / *O diagnostics work here too. */
int end_game_prompt(void)
{
    char line[LINE_LEN], *p;

    while (1)
    {
	read_line(line, sizeof line - 1);

	if (meta_command(line, 1) == META_UNDO)
	{
	    if (!undo_fatal_move())
		continue;
	    return END_UNDO;
	}

	p = line;
	while (*p == ' ' || *p == '\t')
	    p++;
	if (*p == 'y' || *p == 'Y')
	    return END_AGAIN;
	if (*p == 'n' || *p == 'N')
	    return END_QUIT;
	/* Anything else: ask again. */
    }
}
