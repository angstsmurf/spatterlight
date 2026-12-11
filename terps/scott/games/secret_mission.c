/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  secret_mission.c
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 *
 *  The animations and special opcodes of Secret Mission.
 */

#include "sagagraphics.h"
#include "game_specific.h"
#include "scott.h"
#include "scott_meta.h"
#include "scott_actions.h"
#include "scott_display.h"
#include "secret_mission.h"

/* Secret Mission */
enum {
    ROOM_AFTER_EXPLOSION = 1, /* The blank room the bomb leaves */
    ROOM_VISITORS_ROOM = 13, /* Large white visitors room */
};

enum {
    ITEM_SECURITY_ID = 1, /* Picture of me stamped -security- */
    ITEM_VISITOR_ID = 7,
    ITEM_MAINTENANCE_ID = 8,
    ITEM_PROJECTOR = 21, /* Movie projector with film cartridge */
    ITEM_SABOTEUR_ID = 41, /* ... stamped -window maintenance- */
};

/* The film screen in the visitors room. screen_phase runs through these
   ranges: the screen rolls down, waits, flickers between white and black
   while the projector runs, and later rolls up again. 0 is no animation. */
enum {
    SCREEN_ROLL_DOWN = 1, /* 1-47: the height of the screen drawn so far */
    SCREEN_WAIT = 48, /* 48-69: ticks before the film starts */
    SCREEN_FLICKER_WHITE = 70, /* The film shows white next */
    SCREEN_FLICKER_BLACK = 71, /* The film shows black next */
    SCREEN_ROLL_UP = 100, /* 100-199: 100 + the height rolled up so far */
    SCREEN_ROLLED_UP = 200
};

static int screen_phase = 0;

void UpdateSecretAnimations(void)
{
    if (MyLoc != ROOM_VISITORS_ROOM || screen_phase == 0) {
        glk_request_timer_events(0);
        screen_phase = 0;
        return;
    }
    /* Roll down */
    if (screen_phase >= SCREEN_ROLL_DOWN && screen_phase < SCREEN_WAIT) {
        RectFill(113, 0, 102, screen_phase, WhiteColour());
        screen_phase++;
    }
    /* Wait, then flicker. This follows on in the same tick when the screen
       is all the way down. */
    if (screen_phase >= SCREEN_WAIT && screen_phase < SCREEN_ROLL_UP) {
        if (Items[ITEM_PROJECTOR].Location == 0) {
            /* Image 30 is a white square */
            DrawImage(30);
            glk_request_timer_events(0);
            screen_phase = 0;
        } else if (screen_phase >= SCREEN_FLICKER_WHITE) {
            if (screen_phase == SCREEN_FLICKER_WHITE) {
                DrawImage(30);
                screen_phase = SCREEN_FLICKER_BLACK;
            } else {
                DrawBlack();
                screen_phase = SCREEN_FLICKER_WHITE;
            }
        } else {
            screen_phase++;
        }
    }
    /* Roll up */
    if (screen_phase >= SCREEN_ROLL_UP && screen_phase < SCREEN_ROLLED_UP) {
        int height = screen_phase - SCREEN_ROLL_UP;
        if (height)
            RectFill(112, 48 - height, 104, height, 0);
        screen_phase++;
    }
}

void SecretAction(int p)
{
    int oldimage = 0;
    switch (p) {
    case 1: /* Bomb explodes */
        if (split_screen) {
            CloseTopWindow();
            MyLoc = ROOM_AFTER_EXPLOSION;
        }
        Rooms[ROOM_AFTER_EXPLOSION].Image = 25; /* BOOM */
        DrawImage(25);
        Delay(2);
        DrawImage(26);
        Rooms[ROOM_AFTER_EXPLOSION].Image = 26; /* Mushroom cloud */
        break;
    case 2: /* ID picture */
        DrawImage(24);
        if (IsPresent(ITEM_SECURITY_ID)) {
            DrawImage(27); /* "Security" label */
        } else if (IsPresent(ITEM_VISITOR_ID) && !IsPresent(ITEM_MAINTENANCE_ID) && !IsPresent(ITEM_SABOTEUR_ID)) {
            DrawImage(28); /* "Visitor" label */
        }
        showing_closeup = 1;
        Output(sys[HIT_ENTER]);
        HitEnter();
        break;
    case 3: /* Screen rolls down */
    case 4:
        oldimage = Rooms[ROOM_VISITORS_ROOM].Image;
        /* Image 30 is a white square */
        Rooms[ROOM_VISITORS_ROOM].Image = 30;
        DrawBlack();
        screen_phase = SCREEN_ROLL_DOWN;
        glk_request_timer_events(10);
        Output(sys[HIT_ENTER]);
        Output("\n");
        HitEnter();
        DrawImage(30);
        screen_phase = SCREEN_ROLL_UP;
        glk_request_timer_events(5);
        event_t ev;
        do {
            glk_select(&ev);
            Updates(ev);
        } while (screen_phase < SCREEN_ROLLED_UP);
        Rooms[ROOM_VISITORS_ROOM].Image = oldimage;
        screen_phase = 0;
        break;
    default:
        fprintf(stderr, "Secret Mission: Unsupported action parameter %d!\n", p);
        return;
    }
}
