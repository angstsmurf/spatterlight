/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  game_dispatch.h
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 *
 *  The places where the interpreter core hands over to the code of one
 *  game: setup after loading, opcodes, the room picture, the timer
 *  animations, winning and the parsed command. The core asks these instead
 *  of testing game IDs itself.
 */

#ifndef game_dispatch_h
#define game_dispatch_h

#include "scott_defines.h"
#include "scott_parser.h"

/* Set up the system messages, extra data, image patches and graphics of a
   detected Adventure International UK / Brian Howarth or C64 game. */
void GameSetup(GameIDType detectedGame);

/* Run the game-specific opcode of the current game with the parameter p. */
void GameOpcode(int p);

/* The steps of DrawRoomImage() where a game can take over */
typedef enum {
    /* Before the darkness test. Never returns 1. */
    ROOM_IMAGE_START,
    /* For a lit or dark room alike, in place of everything after the
       darkness test of a UK game */
    ROOM_IMAGE_WHOLE,
    /* In place of the room picture and the item pictures of a lit room */
    ROOM_IMAGE_LIT
} RoomImageStep;

/* Draw the room picture at the given step of DrawRoomImage() if the current
   game has its own way of doing it. Returns 1 if it did. */
int GameRoomImage(RoomImageStep step);

/* Draw the picture of a dark room of a US game if the current game has its
   own. Returns 1 if it did. */
int GameDarkRoomImage(void);

/* The picture to draw for an item in the current room whose picture belongs
   to another room, or 0 for none. */
int GameItemImageElsewhere(int item);

/* Show the inventory if the current game has its own way of doing it.
   Returns 1 if it did. */
int GameInventory(void);

/* Run the draw-picture opcode with the parameter p if the current game has
   its own way of doing it. Returns 1 if it did. */
int GameDrawImageOpcode(int p);

/* Called before the player moves to another room with GO */
void GameBeforeMove(void);

/* Called when the player has stored every treasure, before the game ends */
void GameWon(void);

/* Rewrite a parsed command that the game's own dictionary gets wrong.
   verbword is the verb as it was typed. */
void GameFixCommand(Command *command, const char *verbword);

/* Advance the timer animation of the current game, if it has one. Returns 1
   if it does. */
int GameTimer(void);

#endif /* game_dispatch_h */
