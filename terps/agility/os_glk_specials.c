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
  const int line_count;
  const char * const compare[GAGT_SPECIAL_MATCH_MAX + 1];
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
static gagt_special_t GAGT_SPECIALS[] = {

  /* Initial screen AGT game type line. */
  {1,
   {"[Created with Malmberg and Welch's Adventure Game Toolkit]"},
   "|ECreated with Malmberg and Welch's Adventure Game Toolkit|N\n"},

  /* Normal version of initial interpreter information block. */
  {4,
   {"This game is being executed by",
    "AGiliTy: The (Mostly) Universal AGT Interpreter  version 1.1.2",
    "Copyright (C) 1996-99,2001 by Robert Masenten",
    "Glk version"},
   "This game is being executed by:\n\n"
   "    |SAGiliTy, The (Mostly) Universal AGT Interpreter, Version 1.1.2|N\n"
   "    |ECopyright (C) 1996-1999,2001 by Robert Masenten|N\n"
   "    |EGlk version|N\n"},

  /* AGiliTy "information" screen header block. */
  {5,
   {"AGiliTy",
    "The (Mostly) Universal AGT Interpreter, version 1.1.2",
    "Copyright (C) 1996-1999,2001 by Robert Masenten",
    "[Glk version]",
    "-----------------------------------------------------------"},
   "|SAGiliTy, The (Mostly) Universal AGT Interpreter, Version 1.1.2|N\n"
   "|ECopyright (C) 1996-1999,2001 by Robert Masenten|N\n"
   "|EGlk version|N\n"},

  /* "HIT ANY KEY" message, usually displayed after a game's introduction. */
  {1,
   {"--- HIT ANY KEY ---"},
  "|E[Press any key...]|N"},

  /* Alternative, shrunken version of initial interpreter information block. */
  {2,
   {"Being run by AGiliTy  version 1.1.2, Copyright (C) 1996-99,2001"
      " Robert Masenten",
    "Glk version"},
   "This game is being executed by:\n\n"
   "    |SAGiliTy, The (Mostly) Universal AGT Interpreter, Version 1.1.2|N\n"
   "    |ECopyright (C) 1996-1999,2001 by Robert Masenten|N\n"
   "    |EGlk version|N\n"},

  /* Alternative, minimal version of initial interpreter information block. */
  {1,
   {"Being run by AGiliTy  version 1.1.2, Copyright (C) 1996-99,2001"
      " Robert Masenten"},
   "This game is being executed by:\n\n"
   "    |SAGiliTy, The (Mostly) Universal AGT Interpreter, Version 1.1.2|N\n"
   "    |ECopyright (C) 1996-1999,2001 by Robert Masenten|N\n"
   "    |EGlk version|N\n"},

  /* Lengthy version of the "Created with..." message. */
  {2,
   {"This game was created with Malmberg and Welch's Adventure Game Toolkit;"
      " it is",
    "being executed by"},
   "|ECreated with Malmberg and Welch's Adventure Game Toolkit|N\n"},

  /* Three-line version of initial interpreter information block. */
  {3,
   {"AGiliTy: The (Mostly) Universal AGT Interpreter  version 1.1.2",
    "Copyright (C) 1996-99,2001 by Robert Masenten",
    "Glk version"},
   "This game is being executed by:\n\n"
   "    |SAGiliTy, The (Mostly) Universal AGT Interpreter, Version 1.1.2|N\n"
   "    |ECopyright (C) 1996-1999,2001 by Robert Masenten|N\n"
   "    |EGlk version|N\n"},

  /*
   * Assorted special verb output messages, with the extra icky quality that
   * we have to spot messages that wrap because we forced screen_width to 80.
   */
  {2,
   {"[Now in BRIEF mode (room descriptions will only be printed"
      " when they are entered",
    "the first time)]"},
   "|E[Now in BRIEF mode: Room descriptions will only be printed"
   " when rooms are entered for the first time.]|N\n"},

  {2,
   {"[Now in VERBOSE mode (room descriptions will be printed"
      " every time you enter a",
    "room)]"},
   "|E[Now in VERBOSE mode: Room descriptions will be printed"
   " every time you enter a room.]|N\n"},

  {1,
   {"[LISTEXIT mode on: room exits will be listed.]"},
   "|E[LISTEXIT mode on: Room exits will be listed.]|N\n"},

  {1,
   {"[LISTEXIT mode off: room exits will not be listed.]"},
   "|E[LISTEXIT mode off: Room exits will not be listed.]|N\n"},

  /* End of table sentinel entry.  Do not delete. */
  {0, {NULL}, NULL}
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
  /* If the line counts match, compare line by line. */
  if (special->line_count == gagt_get_paragraph_line_count (paragraph))
    {
      gagt_lineref_t line;
      int index, is_match;

      is_match = TRUE;
      for (index = 0, line = gagt_get_first_paragraph_line (paragraph);
           index < special->line_count && line;
           index++, line = gagt_get_next_paragraph_line (line))
        {
          if (!gagt_compare_special_line (special->compare[index], line))
            {
              is_match = FALSE;
              break;
            }
        }

      return is_match;
    }

  /* Line count mismatch; return FALSE. */
  return FALSE;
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
  static int is_verified = FALSE;

  /*
   * Verify special paragraphs table contents.  This checks that each entry
   * ends with a NULL comparison, has a replacement, and that the line count
   * matches.
   */
  if (!is_verified)
    {
      gagt_specialref_t special;

      for (special = GAGT_SPECIALS; special->replace; special++)
        {
          int line_count, index;

          line_count = 0;
          for (index = 0; special->compare[index]; index++)
            line_count++;

          assert (special->line_count == line_count);
          assert (special->replace);
          assert (!special->compare[GAGT_SPECIAL_MATCH_MAX]);
        }

      is_verified = TRUE;
    }

  /*
   * Search all paragraphs for special matches, if enabled.  When a special
   * match is found, mark the paragraph with a pointer to the matching entry.
   */
  if (gagt_replacement_enabled)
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
          glk_put_buffer_uni((glui32 *) string + marker, index - marker);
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
              gagt_exit ();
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
  if (marker < length)
    glk_put_buffer_uni ((glui32 *) string + marker, length - marker);

  free (string);
  return set_style;
}
