/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  restore_state.h
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 *
 *  Created by Petter Sjölund on 2022-01-10.
 */

#ifndef restore_state_h
#define restore_state_h

#include <stdint.h>

#include "glk.h"
#include "scott.h"

/* A snapshot of the game: the live state and the item locations, for
   undo, RAM save, restart and saved games */
typedef struct SavedState {
    GameState state;
    uint8_t *ItemLocations;
    struct SavedState *previousState;
    struct SavedState *nextState;
} SavedState;

extern SavedState *InitialState;

void SaveUndo(void);
void RestoreUndo(void);
void RamSave(void);
void RamRestore(void);
SavedState *SaveCurrentState(void);
void RestoreState(SavedState *state);
void FreeSavedState(SavedState *state);
void FreeAllSavedStates(void);

/* The text save format: write s to file, or read file into s. Reading
   checks every value against the database and returns 0 if anything is
   missing or out of range. */
void WriteSavedState(strid_t file, const SavedState *s);
int ReadSavedState(strid_t file, SavedState *s);

#endif /* restore_state_h */
