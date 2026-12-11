/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  scott_text.c
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 *
 *  The character encodings of the games: their text as Unicode for
 *  display, and typed Unicode folded to ASCII for the dictionary.
 */

#include <stdlib.h>
#include <string.h>

#include "common_defines.h"
#include "memory_allocation.h"
#include "scott.h"

#include "scott_text.h"

/* TI-99/4A repurposes ASCII form-feed (0x0C) for ö */
#define TI99_O_UMLAUT 12

/* Single-byte mapping for bytes >= 0x80. Default: map byte to same codepoint
   (Latin-1). Overrides below. */
static glui32 MapLatin1(unsigned char b)
{
    return (glui32)b;
}

typedef struct {
    unsigned char byte;
    glui32 codepoint;
} CharMapping;

/* Returns the codepoint b maps to in table, or b itself */
static glui32 MapWithTable(unsigned char b, const CharMapping *table, size_t count)
{
    for (size_t i = 0; i < count; i++)
        if (table[i].byte == b)
            return table[i].codepoint;
    return (glui32)b;
}

/* C64 PETSCII codes used by Spanish Gremlins */
static const CharMapping spanish_mapping[] = {
    { 0x83, 0x00BF }, /* ¿ */
    { 0x80, 0x00A1 }, /* ¡ */
    { 0x82, 0x00FC }, /* ü */
    { '{',  0x00E1 }, /* á */
    { '}',  0x00ED }, /* í */
    /* The C64 disk has this one í of its own, in "todavía" */
    { 0x92, 0x00ED }, /* í */
    { '|',  0x00F3 }, /* ó */
    { '~',  0x00F1 }, /* ñ */
    { 0x7f, 0x00E9 }, /* é */
    { 0x81, 0x00FA }, /* ú */
    /* The game has no 0x84 or 0x85; they are the é and ú of the messages
       added in games/gremlins.c */
    { 0x84, 0x00E9 }, /* é */
    { 0x85, 0x00FA }, /* ú */
};

/* TI-99/4A character codes */
static const CharMapping ti994a_mapping[] = {
    { '@',            0x00A9 }, /* © */
    { '}',            0x00FC }, /* ü */
    { TI99_O_UMLAUT,  0x00F6 }, /* ö */
    { '{',            0x00E4 }, /* ä */
};

/* Map C64 PETSCII codes to Unicode for Spanish Gremlins */
static glui32 MapSpanish(unsigned char b)
{
    return MapWithTable(b, spanish_mapping, sizeof(spanish_mapping) / sizeof(spanish_mapping[0]));
}

/* Map TI-99/4A character codes to Unicode */
static glui32 MapTI994A(unsigned char b)
{
    return MapWithTable(b, ti994a_mapping, sizeof(ti994a_mapping) / sizeof(ti994a_mapping[0]));
}

static int IsGerman(void)
{
    return (CurrentGame == GREMLINS_GERMAN || CurrentGame == GREMLINS_GERMAN_C64);
}

static int IsSpanish(void)
{
    return (CurrentGame == GREMLINS_SPANISH || CurrentGame == GREMLINS_SPANISH_C64);
}

/* Determine mapping function pointer based on CurrentGame */
typedef glui32(*map_fn)(unsigned char);

static map_fn SelectMapper(void)
{
    if (Game && IsSpanish())
        return MapSpanish;
    if (Game && CurrentGame == TI994A)
        return MapTI994A;
    /* default: Latin-1 */
    return MapLatin1;
}

/* German digraphs folded into umlauts. A digraph is left alone when it
   follows not_after (no 'ü' in 'Abenteuer'). */
static const struct {
    glui32 first, second, folded, not_after;
} german_digraphs[] = {
    { 'u', 'e', 0x00FC, 'e' }, /* ü */
    { 'U', 'E', 0x00DC, 0 },   /* Ü */
    { 'U', 'e', 0x00DC, 0 },   /* Ü */
    { 'o', 'e', 0x00F6, 0 },   /* ö */
    { 'a', 'e', 0x00E4, 0 },   /* ä */
};

/* The game text has ss for ß. It is an ß in these words, which the two
   letters before the ss are enough to tell from the others:

     au  außer, außerhalb, draußen
     ra  Straße
     ro  groß, große, Großer
     eu  scheußlicher
     ie  schießt
     ei  weiß, festgeschweißt, zusammengeschweißt

   None of the words that keep their ss (Wasser, Schlüssel, geschlossen,
   verlassen, gerissen, ...) has one of these pairs before it. The words that
   had an ß only before the spelling reform of 1996 (muss, passt, Ablass,
   Netzanschluss, misslungen, Verfasst) are left as they are. */
static int IsEszettPosition(const glui32 *in, size_t i)
{
    return i > 1 &&
        ((in[i - 2] == 'a' && in[i - 1] == 'u') ||
         (in[i - 2] == 'r' && in[i - 1] == 'a') ||
         (in[i - 2] == 'r' && in[i - 1] == 'o') ||
         (in[i - 2] == 'e' && in[i - 1] == 'u') ||
         (in[i - 2] == 'i' && in[i - 1] == 'e') ||
         (in[i - 2] == 'e' && in[i - 1] == 'i'));
}

/* Fold German digraph sequences into proper Unicode characters:
   ue→ü, oe→ö, ae→ä, ss→ß (contextual), and "→'. */
static glui32 *FoldGermanSequences(const glui32 *in, size_t in_len,
                                     size_t *out_len)
{
    /* at most as large as input */
    glui32 *out = MemAlloc((in_len + 1) * sizeof(glui32));
    size_t write_pos = 0;
    for (size_t i = 0; i < in_len; ++i) {
        glui32 cp = in[i];
        /* Not a sequence, just a single character substitution. Also for
           the last character: the error messages are put together from
           pieces, one of which ends with the opening quotation mark. */
        if (cp == '"') {
            out[write_pos++] = 0x2019; /* ’ */
            continue;
        }
        if (i + 1 < in_len) {
            glui32 next = in[i + 1];
            int folded = 0;
            for (size_t d = 0; d < sizeof(german_digraphs) / sizeof(german_digraphs[0]); d++) {
                if (cp == german_digraphs[d].first && next == german_digraphs[d].second &&
                    !(german_digraphs[d].not_after && i > 0 && in[i - 1] == german_digraphs[d].not_after)) {
                    out[write_pos++] = german_digraphs[d].folded;
                    ++i;
                    folded = 1;
                    break;
                }
            }
            if (folded)
                continue;
            if (cp == 's' && next == 's' && IsEszettPosition(in, i)) {
                out[write_pos++] = 0x00DF; /* ß */
                ++i;
                continue;
            }
        }
        out[write_pos++] = cp;
    }
    out[write_pos] = 0;
    *out_len = write_pos;
    return out;
}

/* Convert a byte string to a NUL-terminated Unicode (glui32) string.
   Applies platform-specific character mapping (Latin-1, Spanish PETSCII,
   or TI-99/4A), normalizes line endings, and folds German digraphs
   for German Gremlins variants. */
glui32 *ToUnicode(const char *string)
{
    if (string == NULL)
        return NULL;

    size_t in_len = strlen(string);
    map_fn mapper = SelectMapper();

    size_t cap = in_len + 1;
    glui32 *tmp = MemAlloc(cap * sizeof(glui32));
    size_t out_len = 0;

    for (size_t i = 0; i < in_len; i++) {
        unsigned char b = (unsigned char)string[i];
        glui32 mapped = mapper(b);

        /* Normalize any carriage returns to line feeds */
        if (mapped == '\r')
            mapped = '\n';

        /* Special handling: We want the copyright symbol
           to be followed by a space in TI-99/4A games. */
        if (mapper == MapTI994A && mapped == 0x00A9 && out_len < cap) {
            tmp[out_len++] = mapped;
            mapped = ' ';
        }

        if (out_len + 1 >= cap) {
            cap = cap * 2 + 8;
            tmp = MemRealloc(tmp, cap * sizeof(glui32));
        }
        tmp[out_len++] = mapped;
    }

    if (out_len + 1 >= cap) {
        cap = out_len + 2;
        tmp = MemRealloc(tmp, cap * sizeof(glui32));
    }
    tmp[out_len] = 0;

    /* If the current game is German, do sequence folding */
    if (Game && IsGerman()) {
        size_t folded_len;
        glui32 *folded = FoldGermanSequences(tmp, out_len, &folded_len);
        free(tmp);
        tmp = folded;
        out_len = folded_len;
    }

    tmp = MemRealloc(tmp, (out_len + 1) * sizeof(glui32));
    return tmp;
}

/* ASCII spellings of the diacritical characters the games use */
static const struct {
    glui32 codepoint;
    const char *ascii;
} diacritic_spellings[] = {
    { 0xf6, "oe" }, /* ö */
    { 0xe4, "ae" }, /* ä */
    { 0xdf, "ss" }, /* ß */
    { 0xed, "i" },  /* í */
    { 0xe1, "a" },  /* á */
    { 0xf3, "o" },  /* ó */
    { 0xf1, "n" },  /* ñ */
    { 0xe9, "e" },  /* é */
};

/* Returns the ASCII spelling of diacritical character c, or NULL */
static const char *AsciiForDiacritic(glui32 c)
{
    for (size_t i = 0; i < sizeof(diacritic_spellings) / sizeof(diacritic_spellings[0]); i++)
        if (diacritic_spellings[i].codepoint == c)
            return diacritic_spellings[i].ascii;
    return NULL;
}

/* Convert a Unicode string back to ASCII for dictionary matching.
   Diacritical characters are replaced with their base-letter equivalents
   (ö→oe, ä→ae, ü→ue/u, ß→ss, á→a, etc.). Lone punctuation (.,;) is
   converted to "and" as a command delimiter. */
char *FromUnicode(const glui32 *unicode_string, int origlength)
{
    int destpos = 0;

    char *dest = MemAlloc(MAX_WORDLENGTH);
    for (int i = 0; i < origlength && destpos + 3 < MAX_WORDLENGTH; i++) {
        glui32 unichar = unicode_string[i];
        if (unichar == 0)
            break;
        const char *replacement = NULL;
        if ((unichar == '.' || unichar == ',' || unichar == ';') && origlength == 1)
            replacement = "and";
        else if (unichar == 0xfc) /* ü */
            replacement = IsGerman() ? "ue" : "u";
        else
            replacement = AsciiForDiacritic(unichar);

        if (replacement) {
            for (const char *r = replacement; *r; r++)
                dest[destpos++] = *r;
        } else {
            dest[destpos++] = (char)unichar;
        }
    }
    if (destpos == 0) {
        free(dest);
        return NULL;
    }
    dest = MemRealloc(dest, destpos + 1);
    dest[destpos] = 0;
    return dest;
}
