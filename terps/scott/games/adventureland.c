/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  adventureland.c
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 *
 *  The special opcodes of Adventureland.
 */

#include "closeups.h"
#include "scott.h"
#include "scott_actions.h"
#include "scott_display.h"
#include "adventureland.h"

void AdventurelandDarkness(void)
{
    if ((Rooms[MyLoc].Image & 128) == 128)
        SetDark();
    else
        SetLight();
}

void AdventurelandAction(int p)
{
    static const int closeups[] = {
        36, /* 1: BOOM */
        34, /* 2: Genie */
        33, /* 3: Dragon */
        35, /* 4: White Ox */
    };
    if (p < 1 || p > (int)(sizeof closeups / sizeof closeups[0])) {
        fprintf(stderr, "Adventureland: Unsupported action parameter %d!\n", p);
        return;
    }
    ShowCloseupWith(closeups[p - 1], CLOSEUP_NEWLINE_BEFORE | CLOSEUP_ONLY_WITH_GRAPHICS);
}
