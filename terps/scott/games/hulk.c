/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  hulk.c
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 *
 *  Created by Petter Sjölund on 2022-01-18.
 */

#include <string.h>

#include "apple2draw.h"
#include "closeups.h"
#include "hulk.h"
#include "sagagraphics.h"
#include "scott.h"
#include "detect_game.h"
#include "scott_display.h"

/* The UK releases have the table of close-ups of the US ones in a shorter
   form: seven items followed by their nouns. The interpreter only looks at
   the six that have a picture (the seventh is the gas outlet), and compares
   the verb with a number in its code. Their pictures are 28 onwards.

   The table is not in the same place in every C64 file, so it is found by
   the 24 bytes in front of it, which are the same in all releases. */
void HulkReadCloseups(void)
{
    enum { ITEMS = 7, CLOSEUPS = 6, FIRST_PICTURE = 28, LOOK = 39 };
    static const uint8_t before[] = {
        0x14, 0x13, 0x0f, 0x00, 0x0e, 0x0e, 0x00, 0x00, 0x05, 0x00, 0x03, 0x08,
        0x09, 0x00, 0x09, 0x04, 0x04, 0x09, 0x0a, 0x01, 0x09, 0x00, 0x04, 0x04
    };

    if (entire_file == NULL)
        return;
    for (size_t i = 0; i + sizeof before + 2 * ITEMS <= file_length; i++) {
        if (memcmp(entire_file + i, before, sizeof before) != 0)
            continue;
        const uint8_t *items = entire_file + i + sizeof before;
        SetCloseupVerb(LOOK, 0);
        for (int j = 0; j < CLOSEUPS; j++)
            AddCloseup(items[j], items[ITEMS + j], FIRST_PICTURE + j);
        return;
    }
}

enum {
    ROOM_UNDERGROUND = 15, /* Small underground room */
    ITEM_BIO_GEM = 18,
    ITEM_DR_STRANGE = 26, /* Astral projection of Dr. Strange */
    ITEM_PLUGGED_OUTLET = 28,
};

void HulkLook(void)
{
    DrawImage(Rooms[MyLoc].Image);
    for (int ct = 0; ct <= GameHeader.NumItems; ct++) {
        int image = Items[ct].Image;
        if (Items[ct].Location == MyLoc && image != 255) {
            /* Don't draw bio gem in fuzzy area */
            if ((ct == ITEM_BIO_GEM && MyLoc != ROOM_UNDERGROUND) ||
                /* Don't draw Dr. Strange until outlet is plugged */
                (ct == ITEM_DR_STRANGE && Items[ITEM_PLUGGED_OUTLET].Location != MyLoc))
                continue;
            DrawImage(image);
        }
    }
}

void DrawHulkImage(int p)
{
    enum { FIRST_OPCODE = 81 };
    static const int closeups[] = {
        42, /* 81: Hulk looks into mirror */
        41, /* 82: Banner looks into mirror */
        36, /* 83: Chair breaks */
        37, /* 84: Banner becomes Hulk */
        34, /* 85: Hulk lifts dome */
        35, /* 86: Gas turns Hulk into Banner */
        38, /* 87: Victory: Chief Examiner and gems */
        39, /* 88: Hulk thinks about Nightmare */
        40, /* 89: Hulk digs */
    };
    int index = p - FIRST_OPCODE;
    if (index < 0 || index >= (int)(sizeof closeups / sizeof closeups[0])) {
        fprintf(stderr, "Unhandled image number %d!\n", p);
        return;
    }
    ShowCloseup(closeups[index]);
}
