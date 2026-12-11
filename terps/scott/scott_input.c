/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  scott_input.c
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 *
 *  Single key presses: Enter after a picture, a yes or no answer, and the
 *  menu of a disk or tape with several games.
 */

#include <ctype.h>

#include "glk.h"

#include "scott.h"
#include "scott_display.h"
#include "scott_input.h"

/* Request a keypress (a Unicode one if unicode is set) in the main window
   and wait for it, passing any other events to Updates(). */
static glui32 GetKeyPress(int unicode)
{
    if (unicode)
        glk_request_char_event_uni(Bottom);
    else
        glk_request_char_event(Bottom);

    event_t ev;
    do {
        glk_select(&ev);
        if (ev.type != evtype_CharInput)
            Updates(ev);
    } while (ev.type != evtype_CharInput);

    return ev.val1;
}

/* Prompt for a yes/no response via single-character input.
   Uses the localized first characters of sys[YES] and sys[NO]. */
int YesOrNo(void)
{
    int result = 0;
    const char y = tolower((unsigned char)sys[YES][0]);
    const char n = tolower((unsigned char)sys[NO][0]);

    do {
        glui32 key = GetKeyPress(1);
        if ((glsi32)key > ' ') {
            glk_put_char_stream_uni(glk_window_get_stream(Bottom), key);
        }
        const char reply = key < 0x100 ? tolower((int)key) : 0;
        if (reply == y) {
            result = 1;
        } else if (reply == n) {
            result = 2;
        } else {
            Output("\n");
            Output(sys[ANSWER_YES_OR_NO]);
        }
    } while (result == 0);

    return (result == 1);
}

/* Present a numbered menu — an intro line followed by the given titles — for a
   compilation (disk or tape) that holds several games, and return the
   zero-based index the player chooses. Entries are keyed 1-9, then A.. for any
   beyond nine. Mirrors YesOrNo's single-character input handling, and clears
   the window afterwards so the game starts on a clean screen. */
int SelectGameFromMenu(const char *intro, const char **titles, int count)
{
    if (count <= 1)
        return 0;
    if (count > 35) /* 1-9 then A-Z */
        count = 35;

    if (intro != NULL) {
        Output(intro);
        Output("\n");
    }
    for (int i = 0; i < count; i++) {
        char label = (i < 9) ? (char)('1' + i) : (char)('A' + (i - 9));
        Display(Bottom, "\n%c. %s", label, titles[i]);
    }

    int choice = -1;
    do {
        glui32 c = GetKeyPress(1);
        int idx = -1;
        if (c >= '1' && c <= '9')
            idx = (int)(c - '1');
        else if (c >= 'A' && c <= 'Z')
            idx = (int)(c - 'A' + 9);
        else if (c >= 'a' && c <= 'z')
            idx = (int)(c - 'a' + 9);
        if (idx >= 0 && idx < count)
            choice = idx;
    } while (choice < 0);

    glk_window_clear(Bottom);
    return choice;
}

/* Wait for Enter, under a close-up or a picture, and have the room
   picture drawn again after it */
void HitEnter(void)
{
    while (GetKeyPress(0) != keycode_Return)
        ;
    EndCloseup();
}
