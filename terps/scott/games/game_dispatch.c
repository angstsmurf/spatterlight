/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  game_dispatch.c
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 *
 *  The places where the interpreter core hands over to the code of one
 *  game: setup after loading, opcodes, the room picture, the timer
 *  animations, winning and the parsed command.
 */

#include <string.h>


#include "scott.h"

#include "bsd.h"

#include "sagadraw.h"
#include "scott_display.h"
#include "scott_game_info.h"

#include "adventureland.h"
#include "closeups.h"
#include "game_dispatch.h"
#include "gremlins.h"
#include "hulk.h"
#include "robin_of_sherwood.h"
#include "seas_of_blood.h"
#include "secret_mission.h"
#include "sysmess_maps.h"
#include "us_display.h"

#include "rtpi_graphics.h"

/* Savage Island: the bear on the beach has a picture of its own */
#define SAVAGE_BEAR_ITEM 20
#define SAVAGE_BEACH_ROOM 8
#define SAVAGE_BEAR_IMAGE 9
/* Elsewhere it is this one; the database gives it the wrong one */
#define SAVAGE_BEAR_ELSEWHERE_IMAGE 13
/* Both parts begin in room 30 */
#define SAVAGE_START_ROOM 30
/* Part 2 on the C64: the picture the database gets wrong for room 30 */
#define SAVAGE2_C64_START_ROOM_IMAGE 20

/* Robin of Sherwood: REST, a synonym of WAIT */
#define SHERWOOD_REST_VERB 56
/* German Gremlins: FALLEN, as a noun */
#define GERMAN_FALLEN_NOUN 123

/* The message layout of the ZX Spectrum Adventureland, which Secret Mission
   shares */
static void MapAdventurelandSysMessages(void)
{
    int src = MapSysRange(PLAY_AGAIN, ON_A_SCALE_THAT_RATES, 2);
    src = MapSysRange(OK, YOU_HAVENT_GOT_IT, src);
    MapSysRange(YOU_DONT_SEE_IT, RESUME_A_SAVED_GAME, src);
}

/* The message layout of the games that have no case of their own in
   GameSetup(). The C64 ones are mapped by their loader. */
static void MapStandardSysMessages(void)
{
    if (Played.subtype & C64)
        return;
    if (Played.subtype & MYSTERIOUS) {
        int src = MapSysRange(PLAY_AGAIN, YOU_HAVENT_GOT_IT, 2);
        src = MapSysRange(YOU_DONT_SEE_IT, WHAT_NOW, src);
        MapSysRange(LIGHT_HAS_RUN_OUT, RESUME_A_SAVED_GAME, src);
        sys[ITEM_DELIMITER] = " - ";
        sys[MESSAGE_DELIMITER] = "\n";
        sys[YOU_SEE] = "\nThings I can see:\n";
    } else {
        MapSysRange(PLAY_AGAIN, RESUME_A_SAVED_GAME, 2);
    }
}

/* Picture assignments that the Secret Mission database gets wrong */
static void PatchSecretMissionImages(void)
{
    enum {
        ITEM_TAPE_RECORDER = 3,
        TAPE_RECORDER_IMAGE = 23,
        ROOM_BRIEFING_ROOM = 2,
        BRIEFING_ROOM_IMAGE = 0,
    };
    Items[ITEM_TAPE_RECORDER].Image = TAPE_RECORDER_IMAGE;
    /* The recorder's picture goes with the briefing room's (the low bits of
       Flag, IMAGE_INDEX_MASK) */
    Items[ITEM_TAPE_RECORDER].Flag = 128 | ROOM_BRIEFING_ROOM;
    Rooms[ROOM_BRIEFING_ROOM].Image = BRIEFING_ROOM_IMAGE;
}

/* The bear's picture, which the Savage Island part 1 databases get wrong */
static void PatchSavageIslandBearImage(void)
{
    Items[SAVAGE_BEAR_ITEM].Image = SAVAGE_BEAR_ELSEWHERE_IMAGE;
}

/* Set up the system messages, extra data, image patches and graphics of a
   detected Adventure International UK / Brian Howarth or C64 game. */
void GameSetup(GameIDType detectedGame)
{
    /* Copy ZX Spectrum style system messages as a base, then apply
       game-specific overrides below. The direction words before
       PLAY_AGAIN are copied for the Hulk only, below. */
    for (int i = PLAY_AGAIN; i < MAX_SYSMESS && sysdict_zx[i] != NULL; i++) {
        sys[i] = sysdict_zx[i];
    }

    /* Game-specific post-load setup: load extra data (Robin of Sherwood
       forest images, Seas of Blood combat tables), fix image assignments, and
       map system_messages[] indices to the sys[] slots the engine uses.
       Every case is complete in itself: none falls through to the next. */
    switch (detectedGame) {
    case ROBIN_OF_SHERWOOD:
        LoadExtraSherwoodData(0);
        break;
    case ROBIN_OF_SHERWOOD_C64:
        LoadExtraSherwoodData(1);
        break;
    case SEAS_OF_BLOOD:
        LoadExtraSeasOfBloodData(0);
        break;
    case SEAS_OF_BLOOD_C64:
        LoadExtraSeasOfBloodData(1);
        break;
    case CLAYMORGUE: {
        int src = MapSysRange(PLAY_AGAIN, ON_A_SCALE_THAT_RATES, 2);
        MapSysRange(OK, RESUME_A_SAVED_GAME, src);
        break;
    }
    case CLAYMORGUE_C64:
        Claymorgue64Sysmess();
        break;
    case SECRET_MISSION:
        PatchSecretMissionImages();
        MapAdventurelandSysMessages();
        break;
    case SECRET_MISSION_C64:
        PatchSecretMissionImages();
        SecretMission64Sysmess();
        break;
    case ADVENTURELAND:
        MapAdventurelandSysMessages();
        break;
    case ADVENTURELAND_C64:
        Adventureland64Sysmess();
        break;
    case SPIDERMAN_C64:
        Spiderman64Sysmess();
        break;
    case SPIDERMAN_ATARI8:
        SpidermanAtari8Sysmess();
        break;
    case SUPERGRAN:
        MapGremlinsSysMessages(2);
        break;
    case SUPERGRAN_C64:
        Supergran64Sysmess();
        break;
    case SAVAGE_ISLAND:
        PatchSavageIslandBearImage();
        MyLoc = SAVAGE_START_ROOM;
        MapGremlinsSysMessages(2);
        break;
    case SAVAGE_ISLAND2:
        MyLoc = SAVAGE_START_ROOM;
        MapGremlinsSysMessages(2);
        break;
    case SAVAGE_ISLAND_C64:
        PatchSavageIslandBearImage();
        Supergran64Sysmess();
        sys[IM_DEAD] = "I'm DEAD!! ";
        break;
    case SAVAGE_ISLAND2_C64:
        Rooms[SAVAGE_START_ROOM].Image = SAVAGE2_C64_START_ROOM_IMAGE;
        Supergran64Sysmess();
        sys[IM_DEAD] = "I'm DEAD!! ";
        break;
    case GREMLINS:
        MapGremlinsSysMessages(2);
        break;
    case GREMLINS_GERMAN:
        MapGremlinsSysMessages(2);
        LoadExtraGermanGremlinsData();
        break;
    case GREMLINS_GERMAN_C64:
        LoadExtraGermanGremlinsC64Data();
        break;
    case GREMLINS_SPANISH:
        LoadExtraSpanishGremlinsData();
        break;
    case GREMLINS_SPANISH_C64:
        LoadExtraSpanishGremlinsC64Data();
        break;
    case HULK:
    case HULK_C64:
        for (int i = NORTH; i < PLAY_AGAIN; i++) {
            sys[i] = sysdict_zx[i];
        }
        break;
    case PERSEUS_ITALIAN:
        MapStandardSysMessages();
        PerseusItalianSysmess();
        break;
    default:
        MapStandardSysMessages();
        break;
    }

    if ((Played.subtype & (MYSTERIOUS | C64)) == (MYSTERIOUS | C64)) {
        Mysterious64Sysmess();
        PatchMysterious64Dictionary();
    }

    /* If it is a C64 or a Mysterious Adventures game, we have set up the
       graphics already */
    if (!(Played.subtype & (C64 | MYSTERIOUS)) && Played.number_of_pictures > 0) {
        SagaGraphicsSetup(0);
    }
}

/* Run the game-specific opcode of the current game with the parameter p. */
void GameOpcode(int p)
{
    switch (BaseGame(CurrentGame)) {
    case SPIDERMAN:
        DrawBlack();
        break;
    case SECRET_MISSION:
        SecretAction(p);
        break;
    case ADVENTURELAND:
        AdventurelandAction(p);
        break;
    case SEAS_OF_BLOOD:
        BloodAction(p);
        break;
    case ROBIN_OF_SHERWOOD:
        SherwoodAction(p);
        break;
    case GREMLINS:
        GremlinsAction();
        break;
    default:
        break;
    }
}

/* Draw the room picture at the given step of DrawRoomImage() if the current
   game has its own way of doing it. Returns 1 if it did. */
int GameRoomImage(RoomImageStep step)
{
    GameIDType game = BaseGame(CurrentGame);
    if (step == ROOM_IMAGE_START) {
        if (game == ADVENTURELAND)
            AdventurelandDarkness();
        return 0;
    }
    if (step == ROOM_IMAGE_LIT) {
        if (game != GREMLINS)
            return 0;
        GremlinsLook();
        DrawRoomItemImages();
        GremlinsKeepBlenderFrame();
        return 1;
    }
    switch (game) {
    case SEAS_OF_BLOOD:
        SeasOfBloodRoomImage();
        return 1;
    case ROBIN_OF_SHERWOOD:
        RobinOfSherwoodLook();
        return 1;
    case HULK:
        HulkLook();
        return 1;
    default:
        break;
    }
    return 0;
}

/* Advance the timer animation of the current game, if it has one. Returns 1
   if it does. */
int GameTimer(void)
{
    switch (BaseGame(CurrentGame)) {
    case ROBIN_OF_SHERWOOD:
        UpdateRobinOfSherwoodAnimations();
        return 1;
    case GREMLINS:
        UpdateGremlinsAnimations();
        return 1;
    case SECRET_MISSION:
        UpdateSecretAnimations();
        return 1;
    default:
        return 0;
    }
}

/* Draw the picture of a dark room of a US game if the current game has its
   own. Returns 1 if it did. */
int GameDarkRoomImage(void)
{
    if (CurrentGame != RETURN_TO_PIRATES_ISLE)
        return 0;
    if (!DrawFuzzyRoom(MyLoc))
        ClearVDP();
    return 1;
}

/* The picture to draw for an item in the current room whose picture belongs
   to another room, or 0 for none. */
int GameItemImageElsewhere(int item)
{
    if (BaseGame(CurrentGame) == SAVAGE_ISLAND && item == SAVAGE_BEAR_ITEM && MyLoc == SAVAGE_BEACH_ROOM)
        return SAVAGE_BEAR_IMAGE;
    return 0;
}

/* Show the inventory if the current game has its own way of doing it.
   Returns 1 if it did. */
int GameInventory(void)
{
    if (BaseGame(CurrentGame) != SEAS_OF_BLOOD)
        return 0;
    AdventureSheet();
    return 1;
}

/* Run the draw-picture opcode with the parameter p if the current game has
   its own way of doing it. Returns 1 if it did. */
int GameDrawImageOpcode(int p)
{
    if (BaseGame(CurrentGame) != HULK)
        return 0;
    if (!ItIsDark())
        DrawHulkImage(p);
    return 1;
}

/* Called before the player moves to another room with GO */
void GameBeforeMove(void)
{
    /* Seas of Blood needs this to be able to flee back to the last room */
    if (BaseGame(CurrentGame) == SEAS_OF_BLOOD)
        SavedRoom = MyLoc;
}

/* Called when the player has stored every treasure, before the game ends */
void GameWon(void)
{
    if (CurrentGame == RETURN_TO_PIRATES_ISLE)
        ShowUSCloseup(RTPI_WIN_IMAGE, 0);
}

/* Rewrite a parsed command that the game's own dictionary gets wrong.
   verbword is the verb as it was typed. */
void GameFixCommand(Command *command, const char *verbword)
{
    /* ALLE FALLEN LASSEN in German Gremlins. The normal verb <-> noun
       switching gets confused, because the game lists FALLEN and LASSEN
       both as verbs and as nouns. */
    if ((CurrentGame == GREMLINS_GERMAN || CurrentGame == GREMLINS_GERMAN_C64)
        && command->verb == ExtraWord(ALL) && command->noun == GERMAN_FALLEN_NOUN) {
        command->verb = DROP;
        command->noun = ExtraWord(ALL);
    }

    /* RESTORE and RESTART in Robin of Sherwood, which would otherwise be
       understood as REST, a synonym of WAIT */
    if (BaseGame(CurrentGame) == ROBIN_OF_SHERWOOD && command->verb == SHERWOOD_REST_VERB) {
        if (xstrncasecmp(verbword, "restore", strlen("restore")) == 0)
            command->verb = ExtraWord(RESTORE);
        else if (xstrncasecmp(verbword, "restart", strlen("restart")) == 0)
            command->verb = ExtraWord(RESTART);
    }
}
