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
 * os_glk_specials.c -- The interpreter paragraphs the port spots on
 * the page and displays in its own wording and styles.
 */

#include "os_glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port special paragraph functions and data                      */
/*---------------------------------------------------------------------*/

/*
 * It's helpful to handle some AGiliTy interpreter output specially, to im-
 * prove the look of the text where Glk fonts and styles are available.  We
 * build a table of paragraphs the interpreter can come out with, and the
 * replacement text we'll use when we see this paragraph.  Note that matches
 * are made after factoring out indentation, and replacement lines do not
 * automatically print with a newline.  All clear, then?  Here's the table
 * entry definition.
 */
enum { GAGT_SPECIAL_MATCH_MAX = 5 };

typedef const struct gagt_special_s
{
  const char * const compare[GAGT_SPECIAL_MATCH_MAX + 1]; /* NULL at end */
  const char * const replace;
} gagt_special_t;

/*
 * Table of special AGiliTy interpreter strings and paragraphs -- where one
 * appears in game output, we'll print out its replacement instead.  Be
 * warned; these strings are VERY specific to AGiliTy 1.1.2, and are extre-
 * mely likely to change with any future interpreter releases.  They also
 * omit initializers with abandon, expecting the compiler to default these
 * to NULL/zero.  Replacement strings embed style encoding as |x, where x is
 * E(mphasized), S(ubheader), or N(ormal) for convenience.
 */
/* The interpreter's name, copyright and version, each line indented by the
   string given; and the replacement for each form of the interpreter
   information block. */
#define GAGT_ABOUT(indent) \
  indent "|SAGiliTy, The (Mostly) Universal AGT Interpreter, Version 1.1.2|N\n" \
  indent "|ECopyright (C) 1996-1999,2001 by Robert Masenten|N\n" \
  indent "|EGlk version|N\n"
#define GAGT_EXECUTED_BY \
  "This game is being executed by:\n\n" GAGT_ABOUT ("    ")

static gagt_special_t GAGT_SPECIALS[] = {

  /* Initial screen AGT game type line. */
  {{"[Created with Malmberg and Welch's Adventure Game Toolkit]"},
   "|ECreated with Malmberg and Welch's Adventure Game Toolkit|N\n"},

  /* Normal version of initial interpreter information block. */
  {{"This game is being executed by",
    "AGiliTy: The (Mostly) Universal AGT Interpreter  version 1.1.2",
    "Copyright (C) 1996-99,2001 by Robert Masenten",
    "Glk version"},
   GAGT_EXECUTED_BY},

  /* AGiliTy "information" screen header block. */
  {{"AGiliTy",
    "The (Mostly) Universal AGT Interpreter, version 1.1.2",
    "Copyright (C) 1996-1999,2001 by Robert Masenten",
    "[Glk version]",
    "-----------------------------------------------------------"},
   GAGT_ABOUT ("")},

  /* "HIT ANY KEY" message, usually displayed after a game's introduction. */
  {{GAGT_WAIT_PROMPT},
  "|E[Press any key...]|N"},

  /* Alternative, shrunken version of initial interpreter information block. */
  {{"Being run by AGiliTy  version 1.1.2, Copyright (C) 1996-99,2001"
      " Robert Masenten",
    "Glk version"},
   GAGT_EXECUTED_BY},

  /* Alternative, minimal version of initial interpreter information block. */
  {{"Being run by AGiliTy  version 1.1.2, Copyright (C) 1996-99,2001"
      " Robert Masenten"},
   GAGT_EXECUTED_BY},

  /* Lengthy version of the "Created with..." message. */
  {{"This game was created with Malmberg and Welch's Adventure Game Toolkit;"
      " it is",
    "being executed by"},
   "|ECreated with Malmberg and Welch's Adventure Game Toolkit|N\n"},

  /* Three-line version of initial interpreter information block. */
  {{"AGiliTy: The (Mostly) Universal AGT Interpreter  version 1.1.2",
    "Copyright (C) 1996-99,2001 by Robert Masenten",
    "Glk version"},
   GAGT_EXECUTED_BY},

  /*
   * Assorted special verb output messages, with the extra icky quality that
   * we have to spot messages that wrap because we forced screen_width to 80.
   */
  {{"[Now in BRIEF mode (room descriptions will only be printed"
      " when they are entered",
    "the first time)]"},
   "|E[Now in BRIEF mode: Room descriptions will only be printed"
   " when rooms are entered for the first time.]|N\n"},

  {{"[Now in VERBOSE mode (room descriptions will be printed"
      " every time you enter a",
    "room)]"},
   "|E[Now in VERBOSE mode: Room descriptions will be printed"
   " every time you enter a room.]|N\n"},

  {{"[LISTEXIT mode on: room exits will be listed.]"},
   "|E[LISTEXIT mode on: Room exits will be listed.]|N\n"},

  {{"[LISTEXIT mode off: room exits will not be listed.]"},
   "|E[LISTEXIT mode off: Room exits will not be listed.]|N\n"},

  /* End of table sentinel entry.  Do not delete. */
  {{NULL}, NULL}
};


/*
 * gagt_compare_special_line()
 * gagt_compare_special_paragraph()
 *
 * Helpers for gagt_find_equivalent_special().  Compare line data case-
 * insensitively, taking care to use lengths rather than relying on line
 * buffer data being NUL terminated (which it's not); and iterate a complete
 * special paragraph comparison.
 */
static int
gagt_compare_special_line (const char *compare, const gagt_lineref_t line)
{
  /*
   * Return true if the lengths match, and the real line data (excluding
   * indent and outdent) also matches, ignoring case.
   */
  return strlen (compare) == (size_t) line->real_length
         && gagt_strncasecmpuni (line->buffer.data + line->indent,
                              compare,
                              line->real_length) == 0;
}

static int
gagt_compare_special_paragraph (const gagt_specialref_t special,
                                const gagt_paragraphref_t paragraph)
{
  gagt_lineref_t line;
  int index;

  /* Compare line by line; both must end at the same time. */
  for (index = 0, line = gagt_get_first_paragraph_line (paragraph);
       special->compare[index] && line;
       index++, line = gagt_get_next_paragraph_line (line))
    {
      if (!gagt_compare_special_line (special->compare[index], line))
        return FALSE;
    }

  return !special->compare[index] && !line;
}


/*
 * gagt_find_equivalent_special()
 *
 * Given a paragraph, see if it matches any of the special ones set up in
 * our array.  Returns the special, or NULL if no match.
 */
static gagt_specialref_t
gagt_find_equivalent_special (gagt_paragraphref_t paragraph)
{
  gagt_specialref_t special, match;

  /* Check each special paragraph entry for a match against this paragraph. */
  match = NULL;
  for (special = GAGT_SPECIALS; special->replace; special++)
    {
      if (gagt_compare_special_paragraph (special, paragraph))
        {
          match = special;
          break;
        }
    }

  return match;
}


/*
 * gagt_mark_specials()
 *
 * Search for and mark any lines that match special paragraphs.
 */
void
gagt_mark_specials (void)
{
  /*
   * Search all paragraphs for special matches, if enabled.  When a special
   * match is found, mark the paragraph with a pointer to the matching entry.
   */
  if (gagt_settings.replacements)
    {
      gagt_paragraphref_t paragraph;

      for (paragraph = gagt_get_first_paragraph ();
           paragraph; paragraph = gagt_get_next_paragraph (paragraph))
        {
          paragraph->special = gagt_find_equivalent_special (paragraph);
        }
    }
}


/*
 * gagt_special_number()
 *
 * The 1-based position of a special paragraph in GAGT_SPECIALS, for the
 * paragraph debug output.
 */
int
gagt_special_number (const gagt_specialref_t special)
{
  return special - GAGT_SPECIALS + 1;
}


/*
 * gagt_display_special()
 *
 * Display the replacement text for the specified special table entry.  The
 * current Glk style in force is passed in; we return the Glk style in force
 * after we've done.
 */
glui32
gagt_display_special (const gagt_specialref_t special, glui32 current_style)
{
  glui32 set_style;
  int index, marker, length;
  glui32 *string;
  assert (special);

  /* Extract replacement string and length. */
  assert (special->replace);
  length = strlen (special->replace);
  string = gagt_malloc((length + 1) * sizeof(glui32));
  gagt_cp_to_uni((const unsigned char *)special->replace, string);

  set_style = current_style;

  /*
   * Iterate each character in replacement string, looking for style escapes,
   * and flushing delayed output when one is found.
   */
  marker = 0;
  for (index = 0; index < length; index++)
    {
      if (string[index] == '|')
        {
          glui32 style;

          /* Flush delayed output accumulated so far, excluding escape. */
          gagt_put_run (string, marker, index);
          marker = index + 2;

          /* Determine any new text style. */
          style = set_style;
          switch (string[++index])
            {
            case 'E':
              style = style_Emphasized;
              break;

            case 'S':
              style = style_Subheader;
              break;

            case 'N':
              style = style_Normal;
              break;

            default:
              gagt_fatal ("GLK: Invalid replacement style escape");
            }

          /* If style changed, update Glk's style setting. */
          if (style != set_style)
            {
              glk_set_style (style);
              set_style = style;
            }
        }
    }

  /* Output any remaining delayed characters. */
  gagt_put_run (string, marker, length);

  free (string);
  return set_style;
}
