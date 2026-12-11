/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  scott_database.c
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 *
 *  The game database in memory: the header, rooms, items, actions,
 *  messages and dictionary that the four loaders fill in, how they are
 *  allocated and freed, and the look-ups by dictionary word.
 */

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "bsd.h"
#include "scott.h"

#include "scott_database.h"

/* Core game data — populated by LoadDatabase or the SAGA loaders */
Header GameHeader;
Item *Items = NULL;
Room *Rooms = NULL;
const char **Verbs = NULL;
const char **Nouns = NULL;
char DatabasePlaceholder[] = ".";
const char **Messages = NULL;
Action *Actions = NULL;

/* Copy parsed header values into the global GameHeader (leaving its Unknown
   field alone) and refill the light source. */
void SetGameHeader(const Header *h)
{
    GameHeader.NumItems = h->NumItems;
    GameHeader.NumActions = h->NumActions;
    GameHeader.NumWords = h->NumWords;
    GameHeader.WordLength = h->WordLength;
    GameHeader.NumRooms = h->NumRooms;
    GameHeader.MaxCarry = h->MaxCarry;
    GameHeader.PlayerRoom = h->PlayerRoom;
    GameHeader.Treasures = h->Treasures;
    GameHeader.LightTime = h->LightTime;
    LightRefill = h->LightTime;
    LiveState.player_room = h->PlayerRoom;
    LiveState.light_time = h->LightTime;
    GameHeader.NumMessages = h->NumMessages;
    GameHeader.TreasureRoom = h->TreasureRoom;
}

void AllocateGameData(void)
{
    /* The lamp is item LIGHT_SOURCE (9) by convention, and the engine reads
       Items[LIGHT_SOURCE] every turn for the lamp timer without consulting
       NumItems. Every real Scott database has at least ten items, but a
       malformed one need not, and the read would then be out of bounds. Always
       allocate through LIGHT_SOURCE so it reads back as a destroyed item. */
    int num_items = GameHeader.NumItems + 1;
    if (num_items < LIGHT_SOURCE + 1)
        num_items = LIGHT_SOURCE + 1;

    /* Zero-initialise: the engine treats an unset Room.Text / Item.Image /
       Item.Flag as "absent" (e.g. Look()'s `if (!r->Text) return;`), so any
       field a particular loader doesn't fill must read back as NULL/0 rather
       than as heap garbage. */
    Items = MemCalloc(sizeof(Item) * num_items);
    Actions = MemCalloc(sizeof(Action) * (GameHeader.NumActions + 1));
    Verbs = MemCalloc(sizeof(char *) * (GameHeader.NumWords + 2));
    Nouns = MemCalloc(sizeof(char *) * (GameHeader.NumWords + 2));
    Rooms = MemCalloc(sizeof(Room) * (GameHeader.NumRooms + 1));
    Messages = MemCalloc(sizeof(char *) * (GameHeader.NumMessages + 1));
}

/* Free a database string, unless it is unset (a database that failed to
   load halfway will have NULL strings in its arrays) or the shared "."
   placeholder. */
static void FreeDatabaseString(char *string)
{
    if (string != NULL && string != DatabasePlaceholder)
        free(string);
}

/* Free entries 0..last of a string array, then the array itself. The
   arrays are const for the parser, which only reads them; the loaders
   allocated the strings, so the cast is the one place that owns them. */
static void FreeStringArray(const char **array, int last)
{
    if (array == NULL)
        return;
    for (int i = 0; i <= last; i++)
        FreeDatabaseString((char *)array[i]);
    free(array);
}

/* Free all dynamically allocated game data arrays (actions, items, rooms,
   dictionary, messages). Frees individual string elements that aren't
   the shared "." placeholder, then frees the arrays and NULLs them. */
void FreeDatabase(void)
{
    if (Actions != NULL)
        free(Actions);
    if (Items != NULL) {
        for (int i = 0; i <= GameHeader.NumItems; i++)
            FreeDatabaseString(Items[i].Text);
        free(Items);
    }
    if (Rooms != NULL) {
        for (int i = 0; i <= GameHeader.NumRooms; i++)
            FreeDatabaseString(Rooms[i].Text);
        free(Rooms);
    }
    FreeStringArray(Nouns, GameHeader.NumWords);
    FreeStringArray(Verbs, GameHeader.NumWords);
    FreeStringArray(Messages, GameHeader.NumMessages);

    Items = NULL;
    Actions = NULL;
    Verbs = NULL;
    Nouns = NULL;
    Rooms = NULL;
    Messages = NULL;
}

void ReplaceWord(const char **slot, const char *word)
{
    FreeDatabaseString((char *)*slot);
    *slot = word;
}

void ReplaceItemText(Item *item, const char *text)
{
    char *old = item->Text;
    const char *autoget = item->AutoGet;
    size_t len = strlen(text) + 1;
    size_t extra = autoget ? strlen(autoget) + 1 : 0;
    char *buf = MemAlloc(len + extra);
    memcpy(buf, text, len);
    /* The slash and dot readers leave the auto-get word inside the text,
       so it goes into the new block, wherever it pointed */
    if (autoget) {
        memcpy(buf + len, autoget, extra);
        item->AutoGet = buf + len;
    }
    item->Text = buf;
    FreeDatabaseString(old);
}

/* The UK and US binary loaders use this to reject a header found in the
   wrong place. The games they load have 48-125 items, 150-347 actions,
   62-145 words, 20-93 rooms and 65-99 messages; these limits leave room
   around that. */
int HeaderIsPlausible(const Header *h)
{
    return h->NumItems >= 10 && h->NumItems <= 500
        && h->NumActions >= 100 && h->NumActions <= 500
        && h->NumWords >= 48 && h->NumWords <= 200
        && h->NumRooms >= 10 && h->NumRooms <= 100
        && h->NumMessages >= 10 && h->NumMessages <= 255;
}

/* Print parsed header values for debugging (only active when DEBUG_PRINT is
   set).
   h is the raw header[] array to dump first, or NULL. */
void PrintHeaderInfo(int *h, const Header *hdr)
{
#if (DEBUG_PRINT)
    uint16_t value;
    for (int i = 0; h != NULL && i < 13; i++) {
        value = h[i];
        debug_print("b $%X %d: ", 0x494d + 0x3FE5 + i * 2, i);
        debug_print("\t%d (%04x)\n", value, value);
    }

    debug_print("Number of items =\t%d\n", hdr->NumItems);
    debug_print("Number of actions =\t%d\n", hdr->NumActions);
    debug_print("Number of words =\t%d\n", hdr->NumWords);
    debug_print("Number of rooms =\t%d\n", hdr->NumRooms);
    debug_print("Max carried items =\t%d\n", hdr->MaxCarry);
    debug_print("Word length =\t%d\n", hdr->WordLength);
    debug_print("Number of messages =\t%d\n", hdr->NumMessages);
    debug_print("Player start location: %d\n", hdr->PlayerRoom);
    debug_print("Treasure room: %d\n", hdr->TreasureRoom);
    debug_print("Lightsource time left: %d\n", hdr->LightTime);
    debug_print("Number of treasures: %d\n", hdr->Treasures);
#else
    (void)h;
    (void)hdr;
#endif
}

/* The longest dictionary word the readers accept */
#define MAX_WORD_LENGTH 30

static void AddWordChar(char *word, int *length, char c)
{
    if (*length < MAX_WORD_LENGTH + 1)
        word[(*length)++] = c;
}

static void StoreWord(char *word, int index, int first_count,
    WordListOrder order)
{
    const char **first = (order == VERBS_FIRST) ? Verbs : Nouns;
    const char **second = (order == VERBS_FIRST) ? Nouns : Verbs;
    const char **list = first;
    if (index >= first_count) {
        list = second;
        index -= first_count;
    }
    if (index < GameHeader.NumWords + 2) {
        list[index] = word;
        debug_print("%s %d: \"%s\"\n",
            list == Verbs ? "Verb" : "Noun", index, word);
    } else {
        free(word);
    }
}

/* The dictionary is a stream of fixed-length words. A NUL at the start
   of a word is padding and is skipped. In a SYNONYM_STAR dictionary a
   '*' starts the word again, keeping the '*', and a space followed by
   anything other than a space is dropped. In the other two the first
   byte says whether this is a synonym, and the reader adds the '*'.

   The old readers stopped at a byte above 127, but compared it as a
   signed char, so the test never passed. Some dictionaries (the
   Spanish C64 Gremlins, for one) have such a byte in their first word,
   so the count alone says where the dictionary ends. */
uint8_t *ReadWordLists(uint8_t *ptr, const uint8_t *end, int word_length,
    int first_count, int second_count, WordListOrder order,
    SynonymMarking marking)
{
    if (word_length < 1 || word_length > MAX_WORD_LENGTH)
        return NULL;

    for (int i = 0; i < GameHeader.NumWords + 2; i++) {
        Verbs[i] = DatabasePlaceholder;
        Nouns[i] = DatabasePlaceholder;
    }

    char word[MAX_WORD_LENGTH + 2];

    for (int wordnum = 0; wordnum <= first_count + second_count; wordnum++) {
        int length = 0;
        int restarts = 0;
        for (int i = 0; i < word_length; i++) {
            if (ptr >= end)
                return ptr;
            uint8_t c = *ptr++;

            if (marking == SYNONYM_LOWER_CASE_IS_NEW) {
                if (length == 0) {
                    if (c >= 'a' && c < 0x80)
                        c = toupper(c);
                    else if (c != '.' && c != 0)
                        AddWordChar(word, &length, '*');
                }
            } else if (marking == SYNONYM_HIGH_BIT_IS_NEW) {
                if (length == 0) {
                    if (c & 0x80)
                        c &= 0x7f;
                    else if (c != '.')
                        AddWordChar(word, &length, '*');
                }
            } else {
                if (c == 0 && length == 0) {
                    if (ptr >= end)
                        return ptr;
                    c = *ptr++;
                }
                if (c != ' ' && length > 0 && word[length - 1] == ' ') {
                    i--;
                    length--;
                }
                if (c == '*') {
                    length = 0;
                    i = -1;
                    if (++restarts > word_length)
                        break;
                }
            }
            AddWordChar(word, &length, (char)c);
        }
        word[length] = 0;

        StoreWord(MemStrndup(word, length), wordnum, first_count, order);
    }

    return ptr;
}

/* Map a noun index to its canonical (non-synonym) word.
   Synonyms in the dictionary are prefixed with '*' and share
   the word number of the preceding canonical entry. */
const char *MapSynonym(int noun)
{
    int n = 1;
    const char *lastword = ""; /* Last non synonym */
    while (n <= GameHeader.NumWords) {
        if (*Nouns[n] != '*')
            lastword = Nouns[n];
        if (n == noun)
            return (lastword);
        n++;
    }
    return (NULL);
}

/* Whether word is in the noun table as a word of its own, not as a synonym */
static int IsCanonicalNoun(const char *word)
{
    for (int n = 1; n <= GameHeader.NumWords; n++) {
        if (Nouns[n] && *Nouns[n] != '*' && xstrncasecmp(Nouns[n], word, GameHeader.WordLength) == 0)
            return 1;
    }
    return 0;
}

/* Find the item whose AutoGet word matches the given noun at a given location.
   Returns the item index, or -1 if no match. loc=0 matches any location. */
int MatchUpItem(int noun, int loc)
{
    const char *word = MapSynonym(noun);
    int ct = 0;

    if (word == NULL)
        word = Nouns[noun];

    while (ct <= GameHeader.NumItems) {
        if (Items[ct].AutoGet && (loc == 0 || Items[ct].Location == loc) && xstrncasecmp(Items[ct].AutoGet, word, GameHeader.WordLength) == 0)
            return (ct);
        ct++;
    }
    return (-1);
}

/* Extract the auto-get/drop word from an item description.
   Item text uses the format "description/WORD/" where WORD is the
   vocabulary word the engine uses for automatic GET/DROP commands.
   This splits the text at the first '/' (NUL-terminating the
   description) and points AutoGet at the word between the slashes.
   Sets AutoGet to NULL if no word is present or if the suffix is
   "//" or "[slash]*" (conventions meaning "no auto-get word"). */
void ParseItemSlashAutoGet(int index)
{
    char *word = strchr(Items[index].Text, '/');
    Items[index].AutoGet = NULL;
    if (word == NULL || strcmp(word, "//") == 0 || strcmp(word, "/*") == 0)
        return;
    /* NUL-terminate the description and advance past the '/' */
    *word++ = 0;
    /* Strip the trailing '/' from the word */
    char *trailingslash = strchr(word, '/');
    if (trailingslash != NULL)
        *trailingslash = 0;
    Items[index].AutoGet = word;

    /* Top Secret Adventure writes its Luger as "Luger/LUGER/GUN/": two
       words, of which only GUN is a noun of its own (LUGER is a synonym of
       it). The game was written for Bruce Hansen's TRS-80 driver (ADVENTURE
       1.00BH, 1981), which compares the canonical noun with the last word
       between slashes, so GUN is the one that counts there. Scott Adams'
       own interpreters use the first word instead (the Apple II SAGA one
       replaces a typed synonym with its canonical word and compares that
       with the text after the item's first slash), and none of them match
       a synonym: the Spectrum and C64 Arrow of Death part 1 will not pick
       up the Eagles Feathers, whose word FEAT is a synonym of EAGL. Taking
       the first canonical noun of several serves both. */
    if (trailingslash == NULL || Nouns == NULL || IsCanonicalNoun(word))
        return;
    char *next = trailingslash + 1;
    char *end;
    while ((end = strchr(next, '/')) != NULL) {
        *end = 0;
        if (IsCanonicalNoun(next)) {
            Items[index].AutoGet = next;
            return;
        }
        next = end + 1;
    }
}

