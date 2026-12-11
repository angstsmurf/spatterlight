/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  seas_of_blood.c
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 *
 *  Implements game-specific features for "Seas of Blood" (Fighting Fantasy
 *  #16), a text adventure adaptation by Adventure Soft UK. This file handles:
 *    - The adventure sheet (player stats display)
 *    - The battle/combat system with animated dice rolling
 *    - Room image rendering with object overlays
 *    - Loading game-specific data (enemy tables, battle messages, images)
 *
 *  The battle system recreates the Fighting Fantasy dice combat: both sides
 *  roll 2d6 + strike skill. The loser takes 2 stamina damage. Ship combat
 *  ("boat battles") uses crew strength instead of personal stamina.
 *
 *  Created by Petter Sjölund on 2022-01-08.
 */

#include <limits.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "decompress_text.h"
#include "sysmess_maps.h"
#include "irmak.h"
#include "sagadraw.h"
#include "sagagraphics.h"
#include "seas_of_blood.h"
#include "scott.h"
#include "scott_database.h"
#include "detect_game.h"
#include "scott_input.h"
#include "scott_actions.h"
#include "scott_opcodes.h"
#include "scott_display.h"
#include "taylordraw.h"
#include "randomness.h"

/* Glk windows for the split-screen battle display:
   Two graphics windows for animated dice, plus a text grid for the player's
   stats. */
static winid_t LeftDiceWin, RightDiceWin, BattleRight;
static glui32 background_colour;
/* RGB colour of the dice, set by SetupBattleScreen() */
static glui32 dice_colour;

#define NUM_BATTLE_MESSAGES 32

/* Enemy lookup table: 4-byte entries (item index, strike, stamina, boatflag),
   terminated by 0xFF. Loaded from game data in LoadExtraSeasOfBloodData(). */
#define ENEMY_RECORD_SIZE 4
#define MAX_ENEMIES 31
#define ENEMY_TABLE_END_MARKER 0xff
/* With room for the end marker */
#define ENEMY_TABLE_SIZE (MAX_ENEMIES * ENEMY_RECORD_SIZE + 1)

/* Combat messages */
static const char *battle_messages[NUM_BATTLE_MESSAGES];
static uint8_t enemy_table[ENEMY_TABLE_SIZE];
static uint8_t *blood_image_data;

/* The game's counters and bit flags */
#define STAMINA_COUNTER 3
#define PROVISIONS_COUNTER 5
#define LOG_COUNTER 6
#define CREW_STRENGTH_COUNTER 7
/* Set when a battle is lost or run from, cleared when it is won */
#define BATTLE_LOST_FLAG 6

/* On the Banshee there is nowhere to run to */
#define ROOM_BANSHEE 1
/* Its picture gets PatchCryptImage() */
#define ROOM_CRYPT 13
/* The loose plank: some Spectrum versions have no text for it */
#define PLANK_ITEM 125

/* The player's skill and the crew's strike never change */
#define PLAYER_STRIKE 9
/* What the loser of a round loses */
#define DAMAGE_PER_LOSS 2

/* The battle messages come in groups of five, one group for each outcome,
   with the boat battle's groups 16 further on */
#define LOSS_MESSAGES 1
#define VICTORY_MESSAGES 6
#define DRAW_MESSAGES 11
#define MESSAGES_PER_GROUP 5
#define BOAT_MESSAGES_OFFSET 16

/* Battle outcome constants */

#define VICTORY 0
#define LOSS 1
#define DRAW 2
#define FLEE 3
#define BATTLE_ERROR 99

/* The battle display: the status window, PANEL_ROWS high, is split into a
   text panel for each side and a dice window for each die. In each panel:
   the dice on row 1 (sum from column 6), their numbers on row 2, the
   strike on row 4 and the stamina on row 5, values from column 11. */
#define PANEL_ROWS 7
#define PANEL_TEXT_COLUMN 2
#define PANEL_SUM_COLUMN 6
#define PANEL_VALUE_COLUMN 11
#define PANEL_DICE_ROW 1
#define PANEL_NUMBERS_ROW 2
#define PANEL_STRIKE_ROW 4
#define PANEL_STAMINA_ROW 5
/* The sum is cleared this far: the rest of the row is the player's "YOU" */
#define PANEL_SUM_WIDTH 10

/* The dice roll a step every DICE_STEP_MS. The enemy's stop by themselves
   after ENEMY_MIN_ROLLS steps and up to ENEMY_EXTRA_ROLLS more, then their
   result stays on the screen for RESULT_PAUSE_MS before ours roll. */
#define DICE_STEP_MS 60
#define RESULT_PAUSE_MS 1000
#define ENEMY_MIN_ROLLS 20
#define ENEMY_EXTRA_ROLLS 10

#define C64_DICE_COLOUR 0x2724c4
#define ZX_DICE_COLOUR 0xff0000
/* U+2680, the die face with one pip; the others follow it */
#define UNICODE_DIE_FACE_ONE 0x2680

/* Dice rendering parameters, computed from the available window size */
static glui32 dice_pixel_size, dice_x_offset, dice_y_offset;

/* The enemy in a battle. In a boat battle (boatflag) strike and stamina are
   those of the enemy ship and its crew. */
typedef struct {
    int strike;
    int stamina;
    int boatflag;
} Enemy;

static int GetEnemyStats(Enemy *enemy);
static void BattleLoop(Enemy *enemy);
static void SwapStaminaAndCrewStrength(void);
static void BloodBattle(void);

/* Displays the player's character sheet, mirroring the Fighting Fantasy
   adventure sheet format. Player skill and crew strike are fixed at 9. */
void AdventureSheet(void)
{
    glk_stream_set_current(glk_window_get_stream(Bottom));
    glk_set_style(style_Preformatted);
    Output("\nADVENTURE SHEET\n\n");
    Output("SKILL      :");
    OutputNumber(PLAYER_STRIKE);
    Output("      STAMINA      :");
    OutputNumber(Counters[STAMINA_COUNTER]);
    Output("\nLOG        :");
    OutputNumber(Counters[LOG_COUNTER]);
    if (Counters[LOG_COUNTER] < 10)
        Output("      PROVISIONS   :");
    else
        Output("     PROVISIONS   :"); /* one less space for 2-digit numbers */
    OutputNumber(Counters[PROVISIONS_COUNTER]);
    Output("\nCREW STRIKE:");
    OutputNumber(PLAYER_STRIKE);
    Output("      CREW STRENGTH:");
    OutputNumber(Counters[CREW_STRENGTH_COUNTER]);
    Output("\n\n * * * * * * * * * * * * * * * * * * * * *\n\n");
    ListInventory(0);
    Output("\n");
    glk_set_style(style_Normal);
}

/* Seas of Blood's action codes (opcode 89 with an argument) */
enum {
    BLOOD_NOTHING = 0,
    /* increment the log (tracking voyage progress) */
    BLOOD_ADVANCE_LOG = 1,
    /* initiate combat with an enemy at the current location */
    BLOOD_BATTLE = 2,
};

/* Handles Seas of Blood-specific action codes triggered by the game engine */
void BloodAction(int p)
{
    switch (p) {
    case BLOOD_NOTHING:
        break;
    case BLOOD_ADVANCE_LOG:
        Counters[LOG_COUNTER]++;
        break;
    case BLOOD_BATTLE:
        Look();
        /* Without split screen the room description ends with the line of
           stars, with no newline after it */
        Output(Top == Bottom ? "\nYou are attacked \n" : "You are attacked \n");
        Output("<HIT ENTER> \n");
        HitEnter();
        BloodBattle();
        break;
    default:
        fprintf(stderr, "Unhandled special action %d!\n", p);
        break;
    }
}

/* MARK: Image drawing */

/* Flag to track whether object images still need to be drawn on top of
   the room image. Set to 1 before drawing the room, cleared after objects
   are drawn. This allows the room drawing code to optionally call
   DrawObjectImages itself at a specific position. */
static int should_draw_object_images;

/* Draws images for all items present in the current room, overlaid on the
   room image. If x is -1, each item is drawn at its default position from
   the image table; otherwise all items are drawn at the specified (x, y). */
static void DrawObjectImages(uint8_t x, uint8_t y)
{
    int draw_at_default_pos = ((int)x == -1);
    for (int i = 0; i < GameHeader.NumItems; i++) {
        if ((Items[i].Flag & 127) == MyLoc && Items[i].Location == MyLoc) {
            if (draw_at_default_pos) {
                x = images[Items[i].Image].xoff;
                y = images[Items[i].Image].yoff;
            }
            DrawPictureAtPos(Items[i].Image, x, y, 1);
        }
    }
    should_draw_object_images = 0;
}

/* Remove ugly bright tiles behind sarcophagus
 (only visible with ZX Spectrum palette) */
static void PatchCryptImage(void)
{
    /* The cells in row 8 */
    static const int columns[] = { 9, 10, 17, 18 };
    for (size_t i = 0; i < sizeof columns / sizeof columns[0]; i++)
        imagebuffer[8 * IRMAK_IMGWIDTH + columns[i]][IRMAK_CELL_ATTR] &= ~BRIGHT_FLAG;
}

/* Renders the room image for the current location. The room background is
   drawn using the DrawTaylor() function (shared with the TaylorMade engine),
   then any item images are overlaid. Finally the completed image buffer is
   drawn using DrawIrmakPictureFromBuffer(). */
void SeasOfBloodRoomImage(void)
{
    OpenGraphicsWindow();
    should_draw_object_images = 1;
    ClearGraphMem();
    DrawTaylor(MyLoc, MyLoc);

    if (should_draw_object_images)
        DrawObjectImages(-1,-1);

    if (MyLoc == ROOM_CRYPT)
        PatchCryptImage();

    if (Graphics != NULL)
        DrawIrmakPictureFromBuffer();
}

/* MARK: Battles */

/* Printf-style helper that outputs formatted text to a specific Glk window.
   Used throughout the battle system to write to different panes. */
static void SOBPrint(winid_t w, const char *fmt, ...)
#ifdef __GNUC__
    __attribute__((__format__(__printf__, 2, 3)))
#endif
    ;

static void SOBPrint(winid_t w, const char *fmt, ...)
{
    va_list ap;
    char msg[2048];

    int size = sizeof msg;

    va_start(ap, fmt);
    vsnprintf(msg, size, fmt, ap);
    va_end(ap);

    glk_put_string_stream(glk_window_get_stream(w), msg);
}

/* Calculates the best pixel multiplier for rendering dice in the available
   graphics window space. Each die face is drawn on an 8x8 grid; the
   multiplier scales this up to fill the window while maintaining aspect ratio. */
static glui32 OptimalDicePixelSize(glui32 *width, glui32 *height)
{
    int ideal_width = 8;
    int ideal_height = 8;

    *width = ideal_width;
    *height = ideal_height;
    int multiplier = 1;
    glui32 graphwidth = 0, graphheight = 0;
    if (LeftDiceWin)
        glk_window_get_size(LeftDiceWin, &graphwidth, &graphheight);
    multiplier = graphheight / ideal_height;
    if ((glui32)(ideal_width * multiplier) > graphwidth)
        multiplier = graphwidth / ideal_width;

    if (multiplier < 2)
        multiplier = 2;

    multiplier = multiplier / 2;

    *width = ideal_width * multiplier;
    *height = ideal_height * multiplier;

    return multiplier;
}

/* Draws a box-drawing character border around a text grid window using
   Unicode box-drawing characters (heavy lines: U+250F, U+2501, etc.). */
static void DrawBorder(winid_t win)
{
    glui32 width, height;
    glk_stream_set_current(glk_window_get_stream(win));
    glk_window_get_size(win, &width, &height);
    /* Too small for a border (and the unsigned sizes below would wrap around) */
    if (width < 2 || height < 1)
        return;
    height--;
    width -= 2;
    glk_window_move_cursor(win, 0, 0);
    glk_put_char_uni(0x250F); /* Top left corner */
    for (glui32 i = 1; i < width; i++)
        glk_put_char_uni(0x2501); /* Top */
    glk_put_char_uni(0x2513); /* Top right corner */
    for (glui32 i = 1; i < height; i++) {
        glk_window_move_cursor(win, 0, i);
        glk_put_char_uni(0x2503);
        glk_window_move_cursor(win, width, i);
        glk_put_char_uni(0x2503);
    }
    glk_window_move_cursor(win, 0, height);
    glk_put_char_uni(0x2517);
    for (glui32 i = 1; i < width; i++)
        glk_put_char_uni(0x2501);
    glk_put_char_uni(0x251B);
}

/* Draws the stat labels in a battle panel. In personal combat, shows
   "SKILL" and "STAMINA"; in ship combat (boatflag), shows "STRIKE" and
   "CRW STR" instead. The player's panel also gets a "YOU" label. */
static void RedrawStaticText(winid_t win, int boatflag)
{
    glk_stream_set_current(glk_window_get_stream(win));
    glk_window_move_cursor(win, PANEL_TEXT_COLUMN, PANEL_STRIKE_ROW);

    if (boatflag) {
        glk_put_string("STRIKE  :\n");
        glk_window_move_cursor(win, PANEL_TEXT_COLUMN, PANEL_STAMINA_ROW);
        glk_put_string("CRW STR :");
    } else {
        glk_put_string("SKILL   :\n");
        glk_window_move_cursor(win, PANEL_TEXT_COLUMN, PANEL_STAMINA_ROW);
        glk_put_string("STAMINA :");
    }

    if (win == BattleRight) {
        glui32 width;
        glk_window_get_size(BattleRight, &width, 0);
        glk_window_move_cursor(BattleRight, width - 6, PANEL_DICE_ROW);
        glk_put_string("YOU");
    }
}

/* Redraws the entire battle UI: recalculates dice sizing, draws borders
   on both panels, and fills in the stat labels. */
static void RedrawBattleScreen(int boatflag)
{
    glui32 graphwidth = 0, graphheight = 0, optimal_width, optimal_height;

    if (LeftDiceWin)
        glk_window_get_size(LeftDiceWin, &graphwidth, &graphheight);

    dice_pixel_size = OptimalDicePixelSize(&optimal_width, &optimal_height);
    dice_x_offset = (graphwidth - optimal_width) / 2;
    dice_y_offset = (graphheight - optimal_height - dice_pixel_size) / 2;

    DrawBorder(Top);
    DrawBorder(BattleRight);

    RedrawStaticText(Top, boatflag);
    RedrawStaticText(BattleRight, boatflag);
}

static void CloseDiceWindows(void)
{
    if (LeftDiceWin)
        glk_window_close(LeftDiceWin, NULL);
    if (RightDiceWin)
        glk_window_close(RightDiceWin, NULL);
    LeftDiceWin = RightDiceWin = NULL;
}

/* Creates the split-screen battle layout by subdividing the Top window:
     Top (left text grid)   = enemy stats    | BattleRight (right text grid) = player stats
     LeftDiceWin (graphics) = enemy dice     | RightDiceWin (graphics)       = player dice
   Also sets dice colour based on the active palette (C64 blue vs Spectrum
   red). */
static void SetupBattleScreen(int boatflag)
{
    /* Without split screen there is no status window to subdivide (Top is
       the main text window), so open one for the duration of the battle.
       BloodBattle() closes it again. */
    if (Top == Bottom) {
        Top = glk_window_open(Bottom, winmethod_Above | winmethod_Fixed, PANEL_ROWS,
            wintype_TextGrid, GLK_STATUS_ROCK);
        if (Top == NULL)
            Top = Bottom;
    }
    winid_t parent = glk_window_get_parent(Top);
    glk_window_set_arrangement(parent, winmethod_Above | winmethod_Fixed, PANEL_ROWS, Top);

    glk_window_clear(Top);
    glk_window_clear(Bottom);
    BattleRight = glk_window_open(Top, winmethod_Right | winmethod_Proportional,
        50, wintype_TextGrid, 0);

    LeftDiceWin = glk_window_open(Top, winmethod_Right | winmethod_Proportional,
        30, wintype_Graphics, 0);
    RightDiceWin = glk_window_open(BattleRight, winmethod_Left | winmethod_Proportional, 30,
        wintype_Graphics, 0);

    /* Set the graphics window background to match
     * the top window background, best as we can,
     * and clear the window.
     */
    /* The dice windows are NULL if the Glk library has no graphics
       windows. The dice are then only shown as text in the panels. */
    if (LeftDiceWin && RightDiceWin
        && glk_style_measure(Top, style_Normal, stylehint_BackColor,
            &background_colour)) {
        glk_window_set_background_color(LeftDiceWin, background_colour);
        glk_window_set_background_color(RightDiceWin, background_colour);

        glk_window_clear(LeftDiceWin);
        glk_window_clear(RightDiceWin);
    }

    dice_colour = PaletteHasC64Colours() ? C64_DICE_COLOUR : ZX_DICE_COLOUR;

    RedrawBattleScreen(boatflag);
}

/* Main battle entry point. Looks up the enemy at the current location,
   sets up the battle UI, runs the combat loop, then tears down the
   battle windows and restores the normal game display. */
static void BloodBattle(void)
{
    Enemy enemy;
    if (GetEnemyStats(&enemy) == 0) {
        fprintf(stderr, "Seas of blood battle called with no enemy in location?\n");
        return;
    }
    SetupBattleScreen(enemy.boatflag);
    BattleLoop(&enemy);
    if (enemy.boatflag)
        SwapStaminaAndCrewStrength(); /* Restore stamina/crew strength to their original counters */
    CloseDiceWindows();
    glk_window_close(BattleRight, NULL);
    if (!split_screen && Top != Bottom) {
        glk_window_close(Top, NULL);
        Top = Bottom;
    }
    CloseGraphicsWindow();
    OpenGraphicsWindow();
    SeasOfBloodRoomImage();
}

/* Searches the enemy_table for an enemy item located in the current room.
   If boatflag is set, swaps stamina and crew strength counters so that
   combat damage applies to crew strength instead. Returns the enemy item
   index, or 0 if no enemy is found. */
static int GetEnemyStats(Enemy *enemy)
{
    for (int i = 0; i + ENEMY_RECORD_SIZE < ENEMY_TABLE_SIZE; i += ENEMY_RECORD_SIZE) {
        int item = enemy_table[i];
        if (item == ENEMY_TABLE_END_MARKER)
            break;
        if (item <= GameHeader.NumItems && Items[item].Location == MyLoc) {
            enemy->strike = enemy_table[i + 1];
            enemy->stamina = enemy_table[i + 2];
            enemy->boatflag = enemy_table[i + 3];
            if (enemy->boatflag) {
                SwapStaminaAndCrewStrength(); /* Switch stamina - crew strength */
            }

            return item;
        }
    }
    return 0;
}

/* Draws a filled rectangle in a dice graphics window, scaled by
   dice_pixel_size and offset by the centering offsets. */
static void DrawDiceRect(winid_t win, int32_t x, int32_t y, int32_t width, int32_t height,
    int32_t color)
{
    if (win == NULL)
        return;
    glk_window_fill_rect(win, color, x * dice_pixel_size + dice_x_offset,
        y * dice_pixel_size + dice_y_offset,
        width * dice_pixel_size, height * dice_pixel_size);
}

/* Renders a single die face (1-6) in a graphics window. The die body is
   drawn as two overlapping rectangles, then the pips are punched
   out in the background colour. The number parameter is 0-based (0=1 pip). */
static void DrawGraphicalDice(winid_t win, int number)
{
    /* The pips of each face, as x and y on the 8 x 8 grid */
    static const struct {
        int count;
        uint8_t xy[6][2];
    } faces[6] = {
        { 1, { { 4, 4 } } },
        { 2, { { 2, 6 }, { 6, 2 } } },
        { 3, { { 2, 6 }, { 4, 4 }, { 6, 2 } } },
        { 4, { { 2, 6 }, { 6, 2 }, { 2, 2 }, { 6, 6 } } },
        { 5, { { 2, 6 }, { 6, 2 }, { 2, 2 }, { 6, 6 }, { 4, 4 } } },
        { 6, { { 2, 6 }, { 6, 2 }, { 2, 2 }, { 2, 4 }, { 6, 4 }, { 6, 6 } } },
    };

    /* Die body: two overlapping rectangles */
    DrawDiceRect(win, 1, 2, 7, 5, dice_colour);
    DrawDiceRect(win, 2, 1, 5, 7, dice_colour);

    if (number < 0 || number > 5)
        return;
    for (int i = 0; i < faces[number].count; i++)
        DrawDiceRect(win, faces[number].xy[i][0], faces[number].xy[i][1], 1, 1,
            background_colour);
}

/* Updates both dice displays: clears the graphics windows, redraws the
   graphical dice faces, and prints Unicode dice characters (U+2680-U+2685)
   plus numeric values in the appropriate text panel. */
static void UpdateDice(int our_turn, int left_dice, int right_dice)
{
    left_dice--;
    right_dice--;
    if (LeftDiceWin)
        glk_window_clear(LeftDiceWin);
    if (RightDiceWin)
        glk_window_clear(RightDiceWin);

    dice_x_offset = dice_x_offset - dice_pixel_size;
    DrawGraphicalDice(LeftDiceWin, left_dice);
    dice_x_offset = dice_x_offset + dice_pixel_size;
    DrawGraphicalDice(RightDiceWin, right_dice);

    winid_t win = our_turn ? BattleRight : Top;

    glk_window_move_cursor(win, PANEL_TEXT_COLUMN, PANEL_DICE_ROW);

    glk_stream_set_current(glk_window_get_stream(win));

    glk_put_char_uni(UNICODE_DIE_FACE_ONE + left_dice);
    glk_put_char('+');
    glk_put_char_uni(UNICODE_DIE_FACE_ONE + right_dice);

    glk_window_move_cursor(win, PANEL_TEXT_COLUMN, PANEL_NUMBERS_ROW);
    SOBPrint(win, "%d %d", left_dice + 1, right_dice + 1);
}

/* Displays the combat total (dice + strike skill = sum) in the active panel. */
static void PrintSum(int our_turn, int sum, int strike)
{
    winid_t win = our_turn ? BattleRight : Top;
    glk_stream_set_current(glk_window_get_stream(win));

    glk_window_move_cursor(win, PANEL_SUM_COLUMN, PANEL_DICE_ROW);

    SOBPrint(win, "+ %d = %d", strike, sum);

    glk_stream_set_current(glk_window_get_stream(BattleRight));
    glk_window_move_cursor(BattleRight, PANEL_SUM_COLUMN, PANEL_DICE_ROW);
    SOBPrint(BattleRight, "+ %d = ", PLAYER_STRIKE);
}

/* Refreshes the strike/stamina (or crew strike/strength) values in a
   battle panel after damage is dealt. */
static void UpdateResult(int our_turn, int strike, int stamina, int boatflag)
{
    winid_t win = our_turn ? BattleRight : Top;
    glk_stream_set_current(glk_window_get_stream(win));

    glk_window_move_cursor(win, PANEL_TEXT_COLUMN, PANEL_STRIKE_ROW);

    if (boatflag) {
        SOBPrint(win, "STRIKE  : %d\n", strike);
        glk_window_move_cursor(win, PANEL_TEXT_COLUMN, PANEL_STAMINA_ROW);
        SOBPrint(win, "CRW STR : %d", stamina);
    } else {
        SOBPrint(win, "SKILL   : %d\n", strike);
        glk_window_move_cursor(win, PANEL_TEXT_COLUMN, PANEL_STAMINA_ROW);
        SOBPrint(win, "STAMINA : %d", stamina);
    }
}

/* Blanks a row of both battle panels from PANEL_VALUE_COLUMN, at most max_blanks
   columns of it and never the right border (column width - 2: in a narrow
   panel, more blanks would wrap onto the next row), then redraws the
   borders. */
static void ClearPanelRow(glui32 row, int max_blanks)
{
    winid_t panels[2] = { Top, BattleRight };
    for (int j = 0; j < 2; j++) {
        winid_t win = panels[j];
        glui32 width;
        glk_window_get_size(win, &width, 0);
        glk_stream_set_current(glk_window_get_stream(win));

        glk_window_move_cursor(win, PANEL_VALUE_COLUMN, row);
        for (int i = 0; i < max_blanks && PANEL_VALUE_COLUMN + i < (int)width - 2; i++)
            glk_put_string(" ");
        DrawBorder(win);
    }
}

/* Clears the dice sum in both battle panels */
static void ClearResult(void)
{
    ClearPanelRow(PANEL_DICE_ROW, PANEL_SUM_WIDTH);
}

/* Clears the stamina/crew strength value line in both panels before updating. */
static void ClearStamina(void)
{
    ClearPanelRow(PANEL_STAMINA_ROW, INT_MAX);
}

/* Handles window resize during combat. Tears down and rebuilds the entire
   battle UI, then restores the current stats and borders. */
static void RearrangeBattleDisplay(const Enemy *enemy)
{
    UpdateSettings();
    glk_cancel_char_event(Top);
    CloseGraphicsWindow();
    glk_window_close(BattleRight, NULL);
    CloseDiceWindows();
    SeasOfBloodRoomImage();
    SetupBattleScreen(enemy->boatflag);
    UpdateResult(0, enemy->strike, enemy->stamina, enemy->boatflag);
    UpdateResult(1, PLAYER_STRIKE, Counters[STAMINA_COUNTER], enemy->boatflag);
    DrawBorder(Top);
    DrawBorder(BattleRight);
    RedrawStaticText(Top, enemy->boatflag);
    RedrawStaticText(BattleRight, enemy->boatflag);
    glk_request_char_event(Top);
}

/* Runs one round of animated dice rolling for both combatants.

   The enemy's dice animate on a timer and stop automatically after a random
   number of rolls. The player then sees their dice animate and presses
   ENTER to stop them. The player may also press X to flee (land combat
   only, not on board the Banshee (ROOM_BANSHEE)).

   Returns VICTORY, LOSS, DRAW, or FLEE. */
static int RollDice(const Enemy *enemy)
{
    ClearResult();
    RedrawStaticText(BattleRight, enemy->boatflag);

    glk_request_timer_events(DICE_STEP_MS);
    int rolls = 0;
    int our_turn = 0;
    int left_dice = 1 + erkyrath_random() % 6;
    int right_dice = 1 + erkyrath_random() % 6;
    int our_result;
    int their_result = 0;
    int their_dice_stopped = 0;

    event_t event;
    int enemy_rolls = ENEMY_MIN_ROLLS + erkyrath_random() % ENEMY_EXTRA_ROLLS;
    glk_cancel_char_event(Top);
    glk_request_char_event(Top);

    glk_stream_set_current(glk_window_get_stream(Bottom));
    glk_put_string("Their throw");

    int delay = DICE_STEP_MS;

    while (1) {
        glk_select(&event);
        if (event.type == evtype_Timer) {
            if (their_dice_stopped) {
                glk_request_timer_events(DICE_STEP_MS);
                their_dice_stopped = 0;
                PrintSum(our_turn, their_result, enemy->strike);
                our_turn = 1;
                glk_cancel_char_event(Top);
                glk_stream_set_current(glk_window_get_stream(Bottom));
                SOBPrint(Bottom, "\n");
                glk_window_clear(Bottom);
                glk_put_string("Your throw\n<ENTER> to stop dice");
                if (!enemy->boatflag)
                    glk_put_string("    <X> to run");
                glk_request_char_event(Top);
            } else if (our_turn == 0) {
                glk_request_timer_events((glui32)delay);
            }

            rolls++;

            if (rolls & 1)
                left_dice = 1 + erkyrath_random() % 6;
            else
                right_dice = 1 + erkyrath_random() % 6;

            UpdateDice(our_turn, left_dice, right_dice);
            if (our_turn == 0 && rolls == enemy_rolls) {
                SOBPrint(Bottom, "\n");
                glk_window_clear(Bottom);
                their_result = left_dice + right_dice + enemy->strike;
                SOBPrint(Bottom, "Their result: %d + %d + %d = %d\n", left_dice,
                    right_dice, enemy->strike, their_result);
                glk_request_timer_events(RESULT_PAUSE_MS);
                their_dice_stopped = 1;
            }
        }

        if (event.type == evtype_CharInput) {
            if (our_turn && (event.val1 == keycode_Return)) {
                UpdateDice(our_turn, left_dice, right_dice);
                our_result = left_dice + right_dice + PLAYER_STRIKE;
                PrintSum(our_turn, our_result, PLAYER_STRIKE);
                SOBPrint(Bottom, "\nYour result: %d + %d + %d = %d\n", left_dice,
                         right_dice, PLAYER_STRIKE, our_result);
                if (their_result > our_result) {
                    return LOSS;
                } else if (our_result > their_result) {
                    return VICTORY;
                } else {
                    return DRAW;
                }
            } else if (MyLoc != ROOM_BANSHEE && (event.val1 == 'X' || event.val1 == 'x')) {
                MyLoc = SavedRoom;
                return FLEE;
            } else {
                glk_request_char_event(Top);
            }
        }
        if (event.type == evtype_Arrange) {
            RearrangeBattleDisplay(enemy);
        }
    }
    return BATTLE_ERROR;
}

/* Waits for the player to press ENTER during combat, while still handling
   window resize events to keep the battle display intact. */
static void BattleHitEnter(const Enemy *enemy)
{
    glk_request_char_event(Bottom);
    event_t ev;
    int result = 0;
    do {
        glk_select(&ev);
        if (ev.type == evtype_CharInput) {
            if (ev.val1 == keycode_Return) {
                result = 1;
            } else {
                glk_request_char_event(Bottom);
            }
        }

        if (ev.type == evtype_Arrange) {
            RearrangeBattleDisplay(enemy);
        }

    } while (result == 0);
    return;
}

/* Main combat loop. Repeats dice rounds until one side's stamina reaches 0,
   or the player flees. Each loss deals 2 stamina damage (DAMAGE_PER_LOSS).
   BATTLE_LOST_FLAG is the "battle lost" flag used by the game engine.
   Battle messages are organized in groups of 5, offset by 16 for boat combat:
     [1-5]  = player hit messages,   [17-21] = boat: player hit (LOSS_MESSAGES)
     [6-10] = enemy hit messages,    [22-26] = boat: enemy hit (VICTORY_MESSAGES)
     [11-15]= draw messages,         [27-31] = boat: draw (DRAW_MESSAGES) */
/* One of the five messages of a group, chosen at random */
static const char *BattleMessage(int group, int boatflag)
{
    return battle_messages[group + erkyrath_random() % MESSAGES_PER_GROUP
        + BOAT_MESSAGES_OFFSET * boatflag];
}

static void BattleLoop(Enemy *enemy)
{
    /* AUTOWIN is defined by the headless and scene test builds
       (Makefile.headless, test/pictures/Makefile), which cannot throw dice. */
#ifdef AUTOWIN
    glk_put_string("YOU HAVE WON!");
    ClearBitFlag(BATTLE_LOST_FLAG);
    return;
#endif
    UpdateResult(0, enemy->strike, enemy->stamina, enemy->boatflag);
    UpdateResult(1, PLAYER_STRIKE, Counters[STAMINA_COUNTER], enemy->boatflag);
    do {
        int result = RollDice(enemy);
        glk_cancel_char_event(Top);
        SOBPrint(Bottom, "\n");
        glk_window_clear(Bottom);
        ClearStamina();
        glk_stream_set_current(glk_window_get_stream(Bottom));
        if (result == LOSS) {
            /* Player takes 2 stamina (or crew strength) damage */
            Counters[STAMINA_COUNTER] -= DAMAGE_PER_LOSS;

            if (Counters[STAMINA_COUNTER] <= 0) {
                SOBPrint(Bottom, "%s",
                    enemy->boatflag ? "THE BANSHEE HAS BEEN SUNK!"
                             : "YOU HAVE BEEN KILLED!");
                Counters[STAMINA_COUNTER] = 0;
                SetBitFlag(BATTLE_LOST_FLAG);
                Counters[CREW_STRENGTH_COUNTER] = 0;
            } else {
                SOBPrint(Bottom, "%s", BattleMessage(LOSS_MESSAGES, enemy->boatflag));
            }
        } else if (result == VICTORY) {
            /* Enemy takes 2 stamina damage */
            enemy->stamina -= DAMAGE_PER_LOSS;
            if (enemy->stamina <= 0) {
                glk_put_string("YOU HAVE WON!");
                ClearBitFlag(BATTLE_LOST_FLAG);
                enemy->stamina = 0;
            } else {
                SOBPrint(Bottom, "%s", BattleMessage(VICTORY_MESSAGES, enemy->boatflag));
            }
        } else if (result == FLEE) {
            SetBitFlag(BATTLE_LOST_FLAG);
            MyLoc = SavedRoom;
            return;
        } else {
            /* Draw — no damage dealt */
            SOBPrint(Bottom, "%s", BattleMessage(DRAW_MESSAGES, enemy->boatflag));
        }

        if (Counters[STAMINA_COUNTER] > 0 && enemy->stamina > 0) {
            glk_put_string("\n\n<ENTER> to roll dice");
            if (!enemy->boatflag)
                glk_put_string("    <X> to run");
        }

        UpdateResult(0, enemy->strike, enemy->stamina, enemy->boatflag);
        UpdateResult(1, PLAYER_STRIKE, Counters[STAMINA_COUNTER], enemy->boatflag);

        BattleHitEnter(enemy);
        SOBPrint(Bottom, "\n\n");
        glk_window_clear(Bottom);

    } while (enemy->stamina > 0 && Counters[STAMINA_COUNTER] > 0);
}

/* Swaps Counters[STAMINA_COUNTER] (stamina) and Counters[CREW_STRENGTH_COUNTER] (crew strength) so that the
   battle system's damage to Counters[STAMINA_COUNTER] actually affects crew strength
   during ship combat. Called before and after ship battles. */
static void SwapStaminaAndCrewStrength(void)
{
    uint8_t temp = Counters[CREW_STRENGTH_COUNTER];
    Counters[CREW_STRENGTH_COUNTER] = Counters[STAMINA_COUNTER];
    Counters[STAMINA_COUNTER] = temp;
}

/* Map platform-specific system messages to the engine's canonical
   message keys. The C64 and Spectrum versions store these in different
   orders, so each needs its own mapping. */
static void MapBloodSysMessages(int c64)
{
    if (c64 == 1) {
        SysMessageType messagekey[] = {
            NORTH,
            SOUTH,
            EAST,
            WEST,
            UP,
            DOWN,
            EXITS,
            YOU_SEE,
            YOU_ARE,
            YOU_CANT_GO_THAT_WAY,
            OK,
            WHAT_NOW,
            HUH,
            YOU_HAVE_IT,
            YOU_HAVENT_GOT_IT,
            DROPPED,
            TAKEN,
            INVENTORY,
            YOU_DONT_SEE_IT,
            THATS_BEYOND_MY_POWER,
            DIRECTION,
            YOURE_CARRYING_TOO_MUCH,
            PLAY_AGAIN,
            RESUME_A_SAVED_GAME,
            YOU_CANT_DO_THAT_YET,
            I_DONT_UNDERSTAND,
            NOTHING
        };

        MAP_SYS_MESSAGES(messagekey, 0);
    } else {
        MapSysRange(I_DONT_UNDERSTAND, THATS_BEYOND_MY_POWER, 4);

        MapSysRange(YOU_ARE, HIT_ENTER, 13);

        sys[OK] = system_messages[2];
        sys[PLAY_AGAIN] = system_messages[3];
        sys[YOURE_CARRYING_TOO_MUCH] = system_messages[27];

        /*
         Some Spectrum versions are missing strings
         for the last object (the plank.)
         */
        ReplaceItemText(&Items[PLANK_ITEM], "A loose plank");
        Items[PLANK_ITEM].AutoGet = "PLAN";
    }
}

/* Dropping the helmet destroys it (OP_DESTROY_ITEM_2). If you wear then
   drop it, it works correctly (OP_DROP_ITEM: move to current room). This
   appears to be an original bug, so we patch the action table to use
   "move to room" instead. Action indices differ between the Spectrum and
   C64 versions. */
#define DROP_HELMET_ACTION_ZX 154
#define DROP_HELMET_ACTION_C64 156
/* The action's first pair of opcodes: destroy the helmet, then clear a flag.
   The patch makes it drop the helmet instead. */
#define DESTROY_HELMET (OP_DESTROY_ITEM_2 * VOCAB_MULTIPLIER + OP_CLEAR_FLAG)
#define DROP_HELMET (OP_DROP_ITEM * VOCAB_MULTIPLIER + OP_CLEAR_FLAG)

static void PatchDropHelmet(void)
{
    static const int actions[] = { DROP_HELMET_ACTION_ZX, DROP_HELMET_ACTION_C64 };
    for (size_t i = 0; i < sizeof actions / sizeof actions[0]; i++) {
        if (actions[i] <= GameHeader.NumActions
            && Actions[actions[i]].Opcode[0] == DESTROY_HELMET) {
            debug_print("Patching DROP HELMET!\n");
            Actions[actions[i]].Opcode[0] = DROP_HELMET;
            return;
        }
    }
}

/* Loads game-specific data that isn't part of the standard Scott Adams
   format: enemy stats, battle messages, object image data, and system
   messages. Data offsets differ between the C64 and ZX Spectrum versions. */
/* Where the data that is not in the Scott Adams format starts, from the
   file's baseline */
typedef struct {
    int enemy_table;
    int battle_messages;
    int object_images;
} BloodDataOffsets;

static const BloodDataOffsets zx_offsets = { 0x47b7, 0x71da, 0x3b10 };
static const BloodDataOffsets c64_offsets = { 0x3fee, 0x82f6, 0x5299 };

/* The object pictures are this long */
#define OBJECT_IMAGE_DATA_LENGTH 2010

void LoadExtraSeasOfBloodData(int c64)
{
    const uint8_t *end = entire_file + file_length;
    const BloodDataOffsets *offsets = (c64 == 1) ? &c64_offsets : &zx_offsets;

/* MARK: Enemy table */

    /* Without a table there are no enemies, and so no battles */
    memset(enemy_table, ENEMY_TABLE_END_MARKER, ENEMY_TABLE_SIZE);

    int offset = file_baseline_offset + offsets->enemy_table;
    uint8_t *ptr = SeekToPos(offset);
    for (int ct = 0; ptr != NULL && ct < ENEMY_TABLE_SIZE - 1 && ptr < end; ct++) {
        enemy_table[ct] = *(ptr++);
        if (enemy_table[ct] == ENEMY_TABLE_END_MARKER)
            break;
    }

/* MARK: Battle messages */

    /* 32 compressed text strings for combat flavour text, organized in
       groups of 5 for player-hit, enemy-hit, and draw outcomes (personal
       and ship variants). See BattleLoop() for indexing. */
    offset = file_baseline_offset + offsets->battle_messages;

    ptr = SeekToPos(offset);
    for (int i = 0; i < NUM_BATTLE_MESSAGES; i++) {
        battle_messages[i] = ptr ? DecompressText(&ptr, end) : "";
    }

/* MARK: Extra image data */

    /* Object sprite image data (2010 bytes) used by the TaylorDraw engine
       to render item images overlaid on room backgrounds. */
    offset = file_baseline_offset + offsets->object_images;

    int data_length = OBJECT_IMAGE_DATA_LENGTH;

    ptr = SeekToPos(offset);
    if (ptr != NULL && ptr + data_length <= end) {
        blood_image_data = MemAlloc(data_length);
        memcpy(blood_image_data, ptr, data_length);

        /* Initialize the TaylorDraw engine with the image data.
           The callback DrawObjectImages is invoked during room rendering. */
        taylor_draw_config config = {
            .data = blood_image_data,
            .end = blood_image_data + data_length,
            .flags = TAYLOR_OLDER,
            .draw_objects = DrawObjectImages,
        };
        InitTaylor(&config);
    }

/* MARK: System messages */

    MapBloodSysMessages(c64);
    PatchDropHelmet();
}
