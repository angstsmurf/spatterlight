/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  detect_game.c
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 *
 *  Created by Petter Sjölund on 2022-01-10.
 */

#include <stdlib.h>

#include "scott.h"
#include "scott_display.h"

#include "common_file_utils.h"
#include "detect_game.h"
#include "dos_images.h"
#include "game_dispatch.h"
#include "scott_game_info.h"
#include "scottfree_loader.h"

#include "scott_apple2detect.h"
#include "scott_atari8detect.h"
#include "scott_c64detect.h"
#include "ti99_4a_loader.h"
#include "zxdetect.h"

#include "scott_parser.h"

/* Size of system_messages[], the raw message strings read from the game
   file. Not to be confused with MAX_SYSMESS (scott_sysmess.h), the size
   of sys[], which is indexed by SysMessageType. */
#define NUM_SYSTEM_MESSAGES 60

const char *game_file = NULL;
char *DirPath = "."; /* Directory containing the game file */

uint8_t *entire_file; /* Raw game file loaded into memory */
size_t file_length;
int file_baseline_offset = 0; /* Byte offset adjustment for files with extra data prepended */

const char *system_messages[NUM_SYSTEM_MESSAGES];

char *title_screen = NULL;
uint8_t *ZXLoadingScreen = NULL; /* ZX Spectrum SCREEN$ shown as a title image, or NULL */

void ReplaceLoadedFile(uint8_t *data, size_t length)
{
    if (data != entire_file)
        free(entire_file);
    entire_file = data;
    file_length = length;
}

void FreeLoadedFile(void)
{
    ReplaceLoadedFile(NULL, 0);
}

/* Convert a file offset to a pointer into the loaded file buffer.
   Returns NULL if the offset is out of range. */
uint8_t *SeekToPos(int offset)
{
    if (offset < 0 || (size_t)offset > file_length || entire_file == NULL)
        return NULL;
    return entire_file + offset;
}

/* Seek to a game data section if its position is specified (not FOLLOWS).
   Applies the file_baseline_offset adjustment. Returns 0 on seek failure. */
int SeekIfNeeded(int expected_start, size_t *offset, uint8_t **ptr)
{
    if (expected_start != FOLLOWS) {
        *offset = expected_start + file_baseline_offset;
        *ptr = SeekToPos(*offset);
        if (*ptr == 0)
            return 0;
    }
    return 1;
}

/* The format detectors, in the order DetectGame tries them. Each works
   on the loaded file and may replace it. */
static GameIDType DetectC64File(const char *file_name)
{
    return DetectC64(&entire_file, &file_length, file_name);
}

static GameIDType DetectAtari8File(const char *file_name)
{
    (void)file_name;
    return DetectAtari8(&entire_file, &file_length);
}

static GameIDType DetectApple2File(const char *file_name)
{
    (void)file_name;
    return DetectApple2(&entire_file, &file_length);
}

static GameIDType DetectTI994AFile(const char *file_name)
{
    (void)file_name;
    return DetectTI994A();
}

static GameIDType DetectZXSpectrumFile(const char *file_name)
{
    (void)file_name;
    return DetectZXSpectrum();
}

static GameIDType (*const detectors[])(const char *file_name) = {
    DetectTI994AFile,
    DetectC64File,
    DetectAtari8File,
    DetectApple2File,
    DetectZXSpectrumFile,
};

/* Check if the loaded game is a Mysterious Adventures title. Returns its
   subtype flags, or 0 if it is not one.
   Checks the current Game pointer first, then falls back to matching header
   values against the game database (for .dat plaintext format). */
/* Games without an entry in games[], the plain-text and US databases, are
   described by this empty one */
static const GameInfo no_game_info = { 0 };

void UseGameInfo(const GameInfo *info)
{
    Game = info;
    Played.id = info->gameID;
    Played.type = info->type;
    Played.subtype = info->subtype;
    Played.number_of_pictures = info->number_of_pictures;
}

static int MysteriousSubtype(void)
{
    if ((Played.subtype & MYSTERIOUS) != 0)
        return Played.subtype;
    /* The .dat entries first: a database can have the same counts as the
       release it was not converted from (the Circus .dat carries the
       Spectrum data, and the C64 Circus has the same header) */
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; games[i].Title != NULL; i++) {
            if (!(games[i].subtype & MYSTERIOUS))
                continue;
            if (pass == 0 && games[i].gameID != SCOTTFREE)
                continue;
            if (games[i].number_of_items == GameHeader.NumItems &&
                games[i].number_of_actions == GameHeader.NumActions &&
                games[i].number_of_words == GameHeader.NumWords &&
                games[i].number_of_rooms == GameHeader.NumRooms &&
                games[i].max_carried == GameHeader.MaxCarry &&
                games[i].word_length == GameHeader.WordLength &&
                games[i].number_of_messages == GameHeader.NumMessages)
                return games[i].subtype;
        }
    }

    return 0;
}

/* Top-level game detection: try each supported format in order.

   1. ScottFree plaintext (LoadDatabase)
   2. TI-99/4A cartridge
   3. Commodore 64 (with optional decrunch)
   4. Atari 8-bit
   5. Apple II
   6. ZX Spectrum (.z80 snapshots, Parsec-compressed)

   Once the game is identified and loaded, configures system messages,
   graphics, and game-specific overrides (system message mappings,
   item/room image patches, parser language tables). */
GameIDType DetectGame(const char *file_name)
{
    FILE *f = fopen(file_name, "rb");
    if (f == NULL)
        Fatal("Cannot open game");

    file_length = GetFileLength(f);

    if (file_length > MAX_GAMEFILE_SIZE) {
        debug_print("File too large to be a valid game file (%zu bytes, max is %d)\n",
            file_length, MAX_GAMEFILE_SIZE);
        fclose(f);
        return UNKNOWN_GAME;
    }

    SetParserLanguage(PARSER_ENGLISH);

    UseGameInfo(&no_game_info);

    /* Try the ScottFree plaintext format first */
    GameIDType detectedGame = LoadDatabase(f);
    /* The DOS release of Hulk is a plain-text database with its
       pictures in files beside it. Without them it is played as text. */
    if (detectedGame == HULK_US && !LoadDOSImages())
        detectedGame = SCOTTFREE;

    size_t result = 0;
    if (detectedGame == UNKNOWN_GAME) {
        entire_file = MemAlloc(file_length);
        fseek(f, 0, SEEK_SET);
        result = fread(entire_file, 1, file_length, f);
    }
    fclose(f);

    if (detectedGame == UNKNOWN_GAME) { /* Not a ScottFree game: try each format in turn */
        if (result == 0)
            Fatal("File empty or read error!");

        for (size_t i = 0; i < sizeof detectors / sizeof detectors[0]
             && detectedGame == UNKNOWN_GAME; i++)
            detectedGame = detectors[i](file_name);

        if (detectedGame == UNKNOWN_GAME) {
            FreeLoadedFile();
            Game = NULL;
            return UNKNOWN_GAME;
        }
    }

    if (detectedGame == HULK_US || detectedGame == RETURN_TO_PIRATES_ISLE) {
        CurrentGame = detectedGame;
        Played.type = US_VARIANT;
    }

    if (detectedGame == SCOTTFREE || detectedGame == TI994A)
        CurrentGame = detectedGame;

    int mysterious = MysteriousSubtype();
    if (mysterious) {
        /* A plain-text .dat has no table entry of its own, so tell the
           interpreter what the header matched */
        Played.subtype |= mysterious;
        Options = Options | SCOTTLIGHT | PREHISTORIC_LAMP;
        ImageWidth = 255;
        ImageHeight = 95;
    }

    if (detectedGame == SCOTTFREE || detectedGame == TI994A || Played.type == US_VARIANT)
        return detectedGame;

    GameSetup(detectedGame);

    return detectedGame;
}
