/* vi: set ts=2 shiftwidth=2 expandtab:
 *
 * Copyright (C) 2002-2006  Simon Baldwin, simon_baldwin@yahoo.com
 * Mac portions Copyright (C) 2002  Ben Hines
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of version 2 of the GNU General Public License
 * as published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301
 * USA
 */

/*
 * os_glk_hyphen.c -- Page analysis: which line-end hyphens belong
 * to their words and survive the joining of the two lines.
 */

#include "os_glk_internal.h"


/*
 * gagt_mark_kept_hyphens()
 *
 * Phase 10 -- keep the hyphens that belong to the words.
 *
 * A line ending in a hyphen that is joined to the next line loses the
 * hyphen, so that "Impul-" and "sively" display as "Impulsively".  Games
 * also break hyphenated compounds at their own hyphens, though: "well-" and
 * "cut", "dwarf-" and "folk".  Decide, from the halves either side of the
 * line break, which hyphens are part of the word.
 *
 * The shape of the break settles the clear cases: more hyphens on either
 * side ("hack-and-" and "slash", "black-" and "and-white"), a letter on its
 * own, a capital or something other than a letter after the break, a number
 * or an adverb before it.  Nothing short of a dictionary tells "sword-blows"
 * from "paintbrush", though, so the rest is a table of "left|right" pairs,
 * in lower case, where "*" matches any half, as in UnQuill.  The pairs come
 * from the games' own texts.  A left half too short to be a word, "un-" and
 * "covered", joins whatever the table says.
 */

/* Pairs that keep the hyphen. */
static const char *const GAGT_HYPHEN_KEEPS[] = {
  /* Prefixes. */
  "well|*", "self|*", "half|*", "ill|*", "ultra|*",
  /* Participles and other ends of compounds. */
  "*|looking", "*|shaped", "*|sized", "*|covered", "*|studded",
  "*|coloured", "*|colored", "*|encrusted", "*|crusted", "*|filled",
  "*|sounding", "*|headed", "*|headedness", "*|haired", "*|handed",
  "*|legged", "*|drawn", "*|built", "*|constructed", "*|made", "*|worn",
  "*|tipped", "*|dependent", "*|contaminated", "*|activated", "*|pressed",
  "*|shouldered", "*|sided", "*|friendly", "*|class", "*|old", "*|like",
  "*|eyed", "*|faced", "*|free", "*|proof", "*|style", "*|related",
  "*|based", "*|owned", "*|minded", "*|hearted", "*|born", "*|bound",
  "*|cut", "*|chilling", "*|dwelling", "*|infliction", "*|blooded",
  "*|burnished", "*|stuffed", "*|developed", "*|moistened", "*|wired",
  "*|destroying",
  /* Compounds seen in games. */
  "air|tight", "alpha|test", "bone|dry", "boredom|creator", "chit|chat",
  "clever|cloggs", "dead|end", "deep|sleep", "dwarf|folk", "ever|present",
  "farm|team", "flat|screen", "full|scale", "high|capacity",
  "high|profile", "hind|feet", "industrial|agricultural",
  "inter|dimensional", "lawn|mower", "long|lost", "man|eater",
  "mid|channel", "much|despised", "nerve|pinches", "non|registered",
  "open|air", "picture|window", "pull|out", "puppy|wuppykins", "red|brown",
  "red|hot", "rock|candy", "space|time", "squeaky|clean", "stick|insect",
  "strike|anywhere", "suede|smooth", "sword|blows", "tank|killer",
  "top|secret", "washed|out",
  NULL
};

/*
 * Numbers that start a compound: "five-minute", "hundred-dollar".  The tens
 * are found by their ending, and "ten" starts too many words to be here.
 */
static const char *const GAGT_HYPHEN_NUMBERS[] = {
  "one", "two", "three", "four", "five", "six", "seven", "eight", "nine",
  "hundred", "thousand", NULL
};

/* Word endings, never the second half of a compound. */
static const char *const GAGT_HYPHEN_SUFFIXES[] = {
  "ing", "ings", "ed", "er", "ers", "es", "s", "ly", "ness", "ment",
  "ments", "tion", "tions", "sion", "sions", "ful", "less", "able", "ible",
  "ance", "ence", "ity", "ous", "ously", "ive", "al", "ally", "ist", "ists",
  "ism", "ish", "ise", "ize", "age", "dom", "ship", "ward", "wards", "ture",
  "ary", "ure", "teen", "ties", "self",
  NULL
};

/* The compass words that make up compound directions. */
static const char *const GAGT_HYPHEN_COMPASS[] = {
  "north", "south", "east", "west", NULL
};

/* Does left|right match a table entry, with "*" matching any half? */
static int
gagt_hyphen_listed (const char *const table[],
                    const char *left, const char *right)
{
  int index;

  for (index = 0; table[index]; index++)
    {
      const char *entry, *bar;
      size_t length;

      entry = table[index];
      bar = strchr (entry, '|');
      length = bar - entry;

      if (((length == 1 && entry[0] == '*')
           || (strlen (left) == length && strncmp (entry, left, length) == 0))
          && (strcmp (bar + 1, "*") == 0 || strcmp (bar + 1, right) == 0))
        return TRUE;
    }

  return FALSE;
}

/* Is word one of the table's words, or (with prefix) does it start with one? */
static int
gagt_hyphen_word_in (const char *const table[], const char *word, int prefix)
{
  int index;

  for (index = 0; table[index]; index++)
    {
      if (prefix ? strncmp (word, table[index], strlen (table[index])) == 0
                 : strcmp (word, table[index]) == 0)
        return TRUE;
    }

  return FALSE;
}


/*
 * Copy the length letters at data, lower cased, into half; return FALSE if
 * they do not fit.
 */
static int
gagt_hyphen_get_half (const glui32 *data, int length, char *half, int size)
{
  int index;

  if (length == 0 || length >= size)
    return FALSE;

  for (index = 0; index < length; index++)
    half[index] = tolower ((int) data[index]);
  half[length] = '\0';
  return TRUE;
}

/* Should the hyphen ending line stay when the line is joined to next_line? */
static int
gagt_line_keeps_hyphen (const gagt_lineref_t line,
                        const gagt_lineref_t next_line)
{
  char left[32], right[32];
  const char *left_end;
  const glui32 *data, *next_data;
  int hyphen, start, next_start, end, index;

  /* The left half: the letters before the hyphen. */
  data = line->buffer.data;
  hyphen = line->indent + line->real_length - 1;
  for (start = hyphen; start > line->indent; start--)
    {
      if (!gagt_uni_isalpha (data[start - 1]))
        break;
    }

  /* A compound that already has a hyphen, "hack-and-", keeps this one. */
  if (start > line->indent + 1 && data[start - 1] == '-'
      && gagt_uni_isalpha (data[start - 2]))
    return TRUE;

  /*
   * So does a letter on its own, "T-shirt" or "t-handle", but a lower case
   * vowel is the first syllable of a word: "a-" and "round".
   */
  if (hyphen - start == 1)
    return strchr ("aeiou", (int) data[start]) == NULL;

  /* The right half: the letters starting the next line. */
  next_data = next_line->buffer.data;
  next_start = next_line->indent;
  end = next_line->indent + next_line->real_length;
  for (index = next_start; index < end; index++)
    {
      if (!gagt_uni_isalpha (next_data[index]))
        break;
    }

  /*
   * A hyphen before something other than a letter is no word break:
   * "Pre-" and "1956".  Characters outside ASCII are left alone.
   */
  if (index == next_start)
    return next_start < end && next_data[next_start] < 128;

  /* More of a compound, "black-" and "and-white", keeps the hyphen too. */
  if (index + 1 < end && next_data[index] == '-'
      && gagt_uni_isalpha (next_data[index + 1]))
    return TRUE;

  if (!gagt_hyphen_get_half (data + start, hyphen - start,
                             left, sizeof (left))
      || !gagt_hyphen_get_half (next_data + next_start, index - next_start,
                                right, sizeof (right)))
    return FALSE;

  /* A capital after a lower case letter starts a word: "Anglo-Saxon". */
  if (gagt_uni_islower (data[hyphen - 1]) && gagt_uni_isupper (next_data[next_start]))
    return TRUE;

  /*
   * A word ending is no half of a compound, and neither is a left half too
   * short to be more than a prefix: "un-", "re-", "dis-".
   */
  if (gagt_hyphen_word_in (GAGT_HYPHEN_SUFFIXES, right, FALSE)
      || strlen (left) < 3 || strcmp (left, "dis") == 0)
    return FALSE;

  if (gagt_hyphen_listed (GAGT_HYPHEN_KEEPS, left, right))
    return TRUE;

  /* Compound directions: "north-east", "south-western". */
  if (gagt_hyphen_word_in (GAGT_HYPHEN_COMPASS, left, FALSE)
      && gagt_hyphen_word_in (GAGT_HYPHEN_COMPASS, right, TRUE))
    return TRUE;

  /*
   * An adverb before an adjective, "recently-built", "wickedly-dense", or
   * one of the tens before a unit: "forty-six".
   */
  left_end = left + strlen (left) - 2;
  if (strlen (left) >= 5
      && (strcmp (left_end, "ly") == 0 || strcmp (left_end, "ty") == 0))
    return TRUE;

  /* A number before what it counts: "five-minute", "three-piece". */
  if (gagt_hyphen_word_in (GAGT_HYPHEN_NUMBERS, left, FALSE)
      && strlen (right) >= 3)
    return TRUE;

  return FALSE;
}

void
gagt_mark_kept_hyphens (gagt_lineref_t first_line)
{
  gagt_lineref_t line, next_line;

  for (line = first_line; line; line = next_line)
    {
      next_line = gagt_get_next_paragraph_line (line);
      if (next_line && line->is_hyphenated
          && line->font_hint == HINT_PROPORTIONAL)
        line->keeps_hyphen = gagt_line_keeps_hyphen (line, next_line);
    }
}
