/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  scott_database.h
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 *
 *  The game database in memory, shared by the loaders and the engine.
 */

#ifndef scott_database_h
#define scott_database_h

#include "scott.h"

/* Copies parsed header values into GameHeader and refills the light source */
void SetGameHeader(const Header *h);
/* Allocates the database arrays from the counts in GameHeader */
void AllocateGameData(void);
void FreeDatabase(void);
/* The "." that stands for a missing string in the database arrays. It is
   never freed, so every placeholder must be this one and not a "." literal. */
extern char DatabasePlaceholder[];
/* Put a string in a Verbs[], Nouns[] or Messages[] slot, freeing the one
   the loader left there */
void ReplaceWord(const char **slot, const char *word);
/* Give an item a copy of text, freeing the text the loader left there. An
   auto-get word, which may point into the old text, is copied along. */
void ReplaceItemText(Item *item, const char *text);

/* Whether a parsed header could belong to a Scott Adams game */
int HeaderIsPlausible(const Header *h);

/* Print the raw header words h (or NULL) and the parsed header, when
   DEBUG_PRINT is on */
void PrintHeaderInfo(int *h, const Header *hdr);

/* The order of the two word lists in a dictionary */
typedef enum {
    VERBS_FIRST,
    NOUNS_FIRST
} WordListOrder;

/* How a dictionary marks a synonym: a '*' in the text, the case of the
   first letter (lower case starts a new word, as in the compressed and
   C64 dictionaries) or the high bit of the first byte (a new word, as
   in the localized ones). */
typedef enum {
    SYNONYM_STAR,
    SYNONYM_LOWER_CASE_IS_NEW,
    SYNONYM_HIGH_BIT_IS_NEW
} SynonymMarking;

/* Fill Verbs[] and Nouns[] from a dictionary of fixed-length words at
   ptr. Reads first_count words into the first list, then the rest of
   first_count + second_count + 1 into the second. Returns the position
   after the last word read, or NULL if word_length is unusable. */
uint8_t *ReadWordLists(uint8_t *ptr, const uint8_t *end, int word_length,
    int first_count, int second_count, WordListOrder order,
    SynonymMarking marking);

const char *MapSynonym(int noun);
int MatchUpItem(int noun, int loc);
void ParseItemSlashAutoGet(int index);

#endif /* scott_database_h */
