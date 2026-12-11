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

/* Interpreter-level UNDO.
 *
 * The Quill database itself has no notion of undo, so this is provided by the
 * interpreter as a convenience, in the same spirit as the Scott and Taylor
 * interpreters in this tree. The complete mutable game state is small (the 37
 * flags and the object-position table, plus a few runtime variables that
 * later games can change on the fly), so we keep a bounded stack of snapshots
 * and let "#undo" walk back through it one move at a time.
 *
 * A snapshot is captured once per real command prompt, immediately before the
 * player's line is read, mirroring the state shown to the player.
 *
 * It keeps more than a save file: every object position, and what PAUSE
 * and INK change (the capacity, the "also see" message, the save file's
 * identity byte, the font, the CPC's inks). A SAVE or RAMSAVE keeps only
 * what the runner's does (pack_state), and a restart starts them all
 * afresh (initgame). */

#include <string.h>

#include "unquill.h"
#include "colours.h"
#include "font.h"
#include "play.h"

#define MAX_UNDOS 64

typedef struct UndoState {
    uchar flags[NFLAGS];
    uchar objpos[NOBJPOS];
    uchar maxcar1;
    uchar alsosee;
    uchar fileid;
    ushort chars;		/* the font: PAUSE 7 or 8 */
    uchar inks[4];		/* the CPC's: INK */
} UndoState;

/* A ring of the last MAX_UNDOS snapshots: undo_count of them, the newest
 * just before undo_next. */
static UndoState undos[MAX_UNDOS];
static int undo_next = 0;
static int undo_count = 0;
static int just_undid = 0;		/* suppress the snapshot after an undo */

/* The newest snapshot. */
static const UndoState *undo_newest(void)
{
    return &undos[(undo_next + MAX_UNDOS - 1) % MAX_UNDOS];
}

/* The game state, extras included, into a snapshot and back. A new extra
 * goes in both, in initgame (playgame.c), which starts it afresh, and in
 * pack_state (savefile.c) if a save file keeps it. */
static void capture_undo(UndoState *s)
{
    memcpy(s->flags,  flags,  NFLAGS);
    memcpy(s->objpos, objpos, NOBJPOS);
    s->maxcar1 = maxcar1;
    s->alsosee = alsosee;
    s->fileid  = fileid;
    s->chars   = zx_chars;
    memcpy(s->inks, cpc_inks, sizeof cpc_inks);
}

static void apply_undo(const UndoState *s)
{
    memcpy(flags,  s->flags,  NFLAGS);
    memcpy(objpos, s->objpos, NOBJPOS);
    maxcar1 = s->maxcar1;
    alsosee = s->alsosee;
    fileid  = s->fileid;
    font_set_chars(s->chars);
    memcpy(cpc_inks, s->inks, sizeof cpc_inks);
}

/* Push the current state onto the undo ring, overwriting the oldest once it
 * is full. Called once per prompt; skipped on the turn immediately following
 * an undo so that a second "#undo" steps back a further move rather than
 * re-saving. */
void save_undo(void)
{
    if (just_undid)
    {
	just_undid = 0;
	return;
    }

    capture_undo(&undos[undo_next]);
    undo_next = (undo_next + 1) % MAX_UNDOS;
    if (undo_count < MAX_UNDOS)
	undo_count++;
}

/* Restore the state from before the previous command. Returns 1 if a move was
 * undone (caller should redescribe), 0 if there was nothing to undo. */
int restore_undo(void)
{
	/* The newest snapshot is the one taken at this prompt (the live state);
	 * the one before it is the state to roll back to. */
    if (undo_count < 2)
    {
	glk_printf("\nYou can't undo any further.\n");
	return 0;
    }

    undo_next = (undo_next + MAX_UNDOS - 1) % MAX_UNDOS;
    undo_count--;

    apply_undo(undo_newest());
    just_undid = 1;
    glk_printf("\nMove undone.\n");
    return 1;
}

/* Undo the move that ended the game, at the end-of-game prompt. No
 * snapshot was taken for the fatal move, so the newest already holds the
 * state before it: restore it in place, and keep it for the next turn.
 * Returns 0 if there is nothing to undo. */
int undo_fatal_move(void)
{
    if (!undo_count)
    {
	glk_printf("There is nothing to undo.\n");
	return 0;
    }
    apply_undo(undo_newest());
    just_undid = 1;
    glk_printf("Move undone.\n");
    return 1;
}

/* Discard the entire undo history. Called when a genuinely new game begins (a
 * first launch, a "play again" after the end, or a game-driven RESTART) so
 * that undo never reaches back into a previous life. The undo-after-death
 * resume path deliberately does *not* call this. */
void undo_reset(void)
{
    undo_next = 0;
    undo_count = 0;
    just_undid = 0;
}
