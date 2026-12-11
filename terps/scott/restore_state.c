/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  restore_state.c
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 *
 *  Created by Petter Sjölund on 2022-01-10.
 */

#include <stdio.h>
#include <stdlib.h>

#include "restore_state.h"

#include "scott.h"
#include "scott_display.h"

#define MAX_UNDOS 100

SavedState *InitialState = NULL;
static SavedState *ramsave = NULL;
static SavedState *last_undo = NULL;
static SavedState *oldest_undo = NULL;

static int number_of_undos;

SavedState *SaveCurrentState(void)
{
    SavedState *s = (SavedState *)MemAlloc(sizeof(SavedState));
    s->state = LiveState;

    s->ItemLocations = MemAlloc(GameHeader.NumItems + 1);
    for (int ct = 0; ct <= GameHeader.NumItems; ct++)
        s->ItemLocations[ct] = Items[ct].Location;

    s->previousState = NULL;
    s->nextState = NULL;

    return s;
}

void FreeSavedState(SavedState *state)
{
    if (state == NULL)
        return;
    free(state->ItemLocations);
    free(state);
}

void RestoreState(SavedState *state)
{
    LiveState = state->state;

    for (int ct = 0; ct <= GameHeader.NumItems; ct++) {
        Items[ct].Location = state->ItemLocations[ct];
    }

    if (StopTime == 0)
        StopTime = 1;
    
    should_draw_image = 1;
}

void SaveUndo(void)
{
    if (last_undo == NULL) {
        last_undo = SaveCurrentState();
        oldest_undo = last_undo;
        number_of_undos = 1;
        return;
    }

    if (number_of_undos == 0)
        Fatal("Number of undos == 0 but last_undo != NULL!");

    last_undo->nextState = SaveCurrentState();
    struct SavedState *current = last_undo->nextState;
    current->previousState = last_undo;
    last_undo = current;
    if (number_of_undos == MAX_UNDOS) {
        struct SavedState *oldest = oldest_undo;
        oldest_undo = oldest_undo->nextState;
        oldest_undo->previousState = NULL;
        FreeSavedState(oldest);
    } else {
        number_of_undos++;
    }
}

void RestoreUndo(void)
{
    if (JustStarted) {
        Output(sys[CANT_UNDO_ON_FIRST_TURN]);
        return;
    }
    if (last_undo == NULL || last_undo->previousState == NULL) {
        Output(sys[NO_UNDO_STATES]);
        return;
    }
    SavedState *current = last_undo;
    last_undo = current->previousState;
    last_undo->nextState = NULL;
    if (last_undo->previousState == NULL)
        oldest_undo = last_undo;
    RestoreState(last_undo);
    Output(sys[MOVE_UNDONE]);
    FreeSavedState(current);
    number_of_undos--;
}

/* Free every undo state, the RAM save and the initial state */
void FreeAllSavedStates(void)
{
    SavedState *state = oldest_undo;
    while (state != NULL) {
        SavedState *next = state->nextState;
        FreeSavedState(state);
        state = next;
    }
    oldest_undo = last_undo = NULL;
    number_of_undos = 0;
    FreeSavedState(ramsave);
    ramsave = NULL;
    FreeSavedState(InitialState);
    InitialState = NULL;
}

void RamSave(void)
{
    FreeSavedState(ramsave);
    ramsave = SaveCurrentState();
    Output(sys[STATE_SAVED]);
}

void RamRestore(void)
{
    if (ramsave == NULL) {
        Output(sys[NO_SAVED_STATE]);
        return;
    }

    RestoreState(ramsave);
    Output(sys[STATE_RESTORED]);
    SaveUndo();
}

/* Write the snapshot s in the text save format: the counters and their
   saved rooms, one line of the other values, then the item locations */
void WriteSavedState(strid_t file, const SavedState *s)
{
    char buf[128];
    const GameState *g = &s->state;

    for (int ct = 0; ct < NUM_COUNTERS; ct++) {
        snprintf(buf, sizeof buf, "%d %d\n", g->counters[ct], g->room_saved[ct]);
        glk_put_string_stream(file, buf);
    }
    snprintf(buf, sizeof buf, "%lld %d %hd %d %d %hd %d\n",
        (long long)g->bit_flags, (int)((g->bit_flags >> DARKBIT) & 1),
        (short)g->player_room, g->current_counter,
        g->saved_room, (short)g->light_time, g->auto_inventory);
    glk_put_string_stream(file, buf);
    for (int ct = 0; ct <= GameHeader.NumItems; ct++) {
        snprintf(buf, sizeof buf, "%hd\n", (short)s->ItemLocations[ct]);
        glk_put_string_stream(file, buf);
    }
}

/* Read a saved game from an open stream into the snapshot s,
   validating every value against the current database limits.
   Returns 0 as soon as anything is missing or out of range. */
int ReadSavedState(strid_t file, SavedState *s)
{
    char buf[128];
    int ct;
    short lo;
    short DarkFlag, Loc, LightTime;

    for (ct = 0; ct < NUM_COUNTERS; ct++) {
        if (glk_get_line_stream(file, buf, sizeof buf) == 0
            || sscanf(buf, "%d %d", &s->state.counters[ct], &s->state.room_saved[ct]) != 2
            || s->state.room_saved[ct] < 0 || s->state.room_saved[ct] > GameHeader.NumRooms)
            return 0;
    }

    if (glk_get_line_stream(file, buf, sizeof buf) == 0)
        return 0;
    long long SavedBitFlags = 0;
    /* Older saves have no AutoInventory field, which then keeps the
       current value that s was created with */
    int result = sscanf(buf, "%lld %hd %hd %d %d %hd %d\n", &SavedBitFlags,
        &DarkFlag, &Loc, &s->state.current_counter, &s->state.saved_room, &LightTime,
        &s->state.auto_inventory);
    if ((result != 7 && result != 6) || Loc > GameHeader.NumRooms || Loc < 1
        || s->state.saved_room < 0 || s->state.saved_room > GameHeader.NumRooms)
        return 0;
    s->state.bit_flags = (uint64_t)SavedBitFlags;
    s->state.player_room = Loc;
    s->state.light_time = LightTime;

    /* DarkFlag is saved as a bit in BitFlags */
    if (DarkFlag)
        s->state.bit_flags |= (uint64_t)1 << DARKBIT;

    /* The TI-99/4A cartridge restores the saved bytes as they are (GPL
       >6981, a raw block LOAD) and never checks an item location against
       the room count. CAVE1 and CAVE2 depend on that: a CAVE1 save has
       items in rooms that the smaller CAVE2 database does not have. The
       player's own room is still checked above. */
    int max_item_room = CurrentGame == TI994A ? 255 : GameHeader.NumRooms;

    for (ct = 0; ct <= GameHeader.NumItems; ct++) {
        if (glk_get_line_stream(file, buf, sizeof buf) == 0
            || sscanf(buf, "%hd\n", &lo) != 1
            || lo < 0 || (lo > max_item_room && lo != CARRIED))
            return 0;
        s->ItemLocations[ct] = (unsigned char)lo;
    }

    /* There should be nothing left in the file */
    glui32 position = glk_stream_get_position(file);
    glk_stream_set_position(file, 0, seekmode_End);
    return glk_stream_get_position(file) == position;
}
