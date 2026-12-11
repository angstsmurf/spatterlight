/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  closeups.h
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 *
 *  The table of close-up pictures, shown when the player examines something.
 */

#ifndef closeups_h
#define closeups_h

#include "scott_defines.h"

/* How a close-up is shown. The games differ in the text around the
   prompt, and the original Adventureland shows nothing, and does not wait
   for a key, when pictures are switched off. */
enum {
    CLOSEUP_NEWLINE_BEFORE = 1, /* A newline before the "hit enter" prompt */
    CLOSEUP_NEWLINE_AFTER = 2, /* A newline after it */
    CLOSEUP_ONLY_WITH_GRAPHICS = 4, /* Nothing at all without pictures */
    CLOSEUP_THEN_LOOK = 8 /* Describe the room after the key press */
};

void ShowCloseupWith(int image, int how);
void WaitAfterCloseup(int how);
void ShowCloseup(int image);
void ShowUSCloseup(int image, int offset);
void SetCloseupVerb(int verb, int us_pictures);
void AddCloseup(int item, int noun, int image);
int HasCloseupTable(void);
int GetCloseup(int index, int *verb, int *item, int *noun, int *image);
void ShowCloseupOnExamine(int verb, int noun);
extern int closeups_without_graphics;
void AddExtraCloseups(GameIDType game);

#endif /* closeups_h */
