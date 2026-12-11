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
 * os_glk_hints.c -- Page analysis: the font hint each line of a
 * paragraph gets, proportional or fixed width, run on or kept apart.
 */

#include "os_glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port page buffer analysis functions                            */
/*---------------------------------------------------------------------*/

/*
 * Threshold for consecutive punctuation/spaces before we decide that a line
 * is in fact part of a table, and a small selection of characters to apply
 * a somewhat larger threshold to when looking for punctuation (typically,
 * characters that appear together multiple times in non-table text).
 */
static const int GAGT_THRESHOLD = 4,
                 GAGT_COMMON_THRESHOLD = 8;
static const char * const GAGT_COMMON_PUNCTUATION = ".!?";

/*
 * gagt_line_is_short()
 * gagt_line_is_long()
 *
 * A line whose text, less indentation, takes under half the screen width,
 * and one that takes over three quarters of it.
 */
static int
gagt_line_is_short (const gagt_lineref_t line)
{
  return line->real_length < screen_width / 2;
}

static int
gagt_line_is_long (const gagt_lineref_t line)
{
  return line->real_length > screen_width * 3 / 4;
}


/*
 * gagt_line_is_standout()
 *
 * Return TRUE if a page buffer line appears to contain "standout" text.
 * This is one of:
 *    - a line where all characters have some form of AGT text attribute
 *      set (blinking, fixed width font, or emphasis),
 *    - a line where each alphabetical character is uppercase.
 * Box-drawing characters count as uppercase, so a frame or a rule line
 * stands out too.  Typically, this describes room and other miscellaneous
 * header lines.
 */
static int
gagt_line_is_standout (const gagt_lineref_t line)
{
  int index, all_formatted, upper_count, lower_count;

  /*
   * Look at the line, for cases where all characters in it have AGT font
   * attributes, and counting the upper and lower case characters.  Iterate
   * over only the significant characters in the string.
   */
  all_formatted = TRUE;
  upper_count = lower_count = 0;
  for (index = line->indent;
       index < line->buffer.length - line->outdent; index++)
    {
      gagt_attrset_t attribute_set;
      glui32 character;

      gagt_unpack_attributes (line->buffer.attributes[index], &attribute_set);
      character = line->buffer.data[index];

      /*
       * If no AGT attribute is set for this character, then not all of the
       * line is standout text.  In this case, reset the all_formatted flag.
       */
      if (!(attribute_set.blink
            || attribute_set.fixed || attribute_set.emphasis))
        all_formatted = FALSE;

      /* Count upper and lower case characters. */
      if (gagt_uni_islower (character))
        lower_count++;
      else if (gagt_uni_isupper (character)
               || gagt_uni_is_box_drawing (character))
        upper_count++;
    }

  /*
   * Consider standout if every character was formatted, or if the string
   * is all uppercase.
   */
  return all_formatted || (upper_count > 0 && lower_count == 0);
}


/*
 * gagt_set_font_hint_proportional()
 * gagt_set_font_hint_proportional_newline()
 * gagt_set_font_hint_fixed_width()
 *
 * Helpers for assigning font hints.  Font hints have strengths, and these
 * functions ensure that gagt_assign_paragraph_font_hints() only increases
 * strengths, and doesn't need to worry about checking before setting.  In
 * the case of newline, the function also adds standout to the font hint if
 * appropriate.
 */
static void
gagt_set_font_hint_proportional (gagt_lineref_t line)
{
  /* The only weaker hint than proportional is none. */
  if (line->font_hint == HINT_NONE)
    line->font_hint = HINT_PROPORTIONAL;
}

static void
gagt_set_font_hint_proportional_newline (gagt_lineref_t line)
{
  /*
   * Proportional and none are weaker than newline.  Because of the way we
   * set font hints, this function can't be called with a current line hint
   * of proportional newline.
   */
  if (line->font_hint == HINT_NONE || line->font_hint == HINT_PROPORTIONAL)
    {
      if (gagt_line_is_standout (line))
        line->font_hint = HINT_PROPORTIONAL_NEWLINE_STANDOUT;
      else
        line->font_hint = HINT_PROPORTIONAL_NEWLINE;
    }
}

static void
gagt_set_font_hint_fixed_width (gagt_lineref_t line)
{
  /* Fixed width font is the strongest hint. */
  if (line->font_hint == HINT_NONE
      || line->font_hint == HINT_PROPORTIONAL
      || line->font_hint == HINT_PROPORTIONAL_NEWLINE
      || line->font_hint == HINT_PROPORTIONAL_NEWLINE_STANDOUT)
    line->font_hint = HINT_FIXED_WIDTH;
}


/*
 * gagt_punctuation_threshold()
 *
 * The length of a run of the punctuation character c that marks a table:
 * a larger one for punctuation that tends to come in runs in ordinary text.
 * Zero for characters that aren't punctuation.
 */
static int
gagt_punctuation_threshold (int c)
{
  static int is_initialized = FALSE;
  static int threshold[UCHAR_MAX + 1];

  /* On first call, set up the table on punctuation run thresholds. */
  if (!is_initialized)
    {
      int character;

      for (character = 0; character <= UCHAR_MAX; character++)
        {
          /*
           * Set the threshold, either a normal value, or a larger one for
           * punctuation characters that tend to have consecutive runs in
           * non-table text.
           */
          if (ispunct (character))
            {
              threshold[character] = strchr (GAGT_COMMON_PUNCTUATION, character)
                                     ? GAGT_COMMON_THRESHOLD : GAGT_THRESHOLD;
            }
        }

      is_initialized = TRUE;
    }

  return threshold[c];
}


/*
 * gagt_has_punctuation_run()
 *
 * Phase 2 -- try to identify paragraphs that are tables, based on
 *            looking for runs of punctuation.
 *
 * Search for any string that has a run of apparent line drawing or other
 * formatting characters in it.  If we find one, we'll consider the
 * paragraph to be a "table", that is, it has some quality that we might
 * destroy if we used a proportional font.
 *
 * This and gagt_has_space_run() look at the lines from first_line to
 * last_line, or to the end of the paragraph if last_line is NULL.
 */
static int
gagt_has_punctuation_run (gagt_lineref_t first_line, gagt_lineref_t last_line)
{
  gagt_lineref_t line;
  int is_table;

  is_table = FALSE;
  for (line = first_line;
       line && !is_table;
       line = line == last_line ? NULL : gagt_get_next_paragraph_line (line))
    {
      int index, counts[UCHAR_MAX + 1], total_counts;

      /*
       * Clear the initial counts.  Using memset() here is an order of
       * magnitude or two faster than a for-loop.  Also there's a total count
       * to detect when counts needs to be recleared, or is already clear.
       */
      memset (counts, 0, sizeof (counts));
      total_counts = 0;

      /*
       * Count consecutive punctuation in the line, excluding the indentation
       * and outdent.
       */
      for (index = line->indent;
           index < line->buffer.length - line->outdent && !is_table; index++)
        {
          glui32 character;
          character = line->buffer.data[index];

          /* Test this character for punctuation. */
          if (gagt_uni_ispunct (character))
            {
              /*
               * Increment the count for this character, and note that
               * counts are no longer empty, then compare against threshold.
               */
              counts[character]++;
              total_counts++;

              is_table = (counts[character]
                          >= gagt_punctuation_threshold (character));
            }
          else
            {
              /*
               * Re-clear all counts, again with memset() for speed, but only
               * if they need clearing.  As they often won't, this optimization
               * saves quite a bit of work.
               */
              if (total_counts > 0)
                {
                  memset (counts, 0, sizeof (counts));
                  total_counts = 0;
                }
            }
        }
    }

  return is_table;
}


/*
 * gagt_has_space_run()
 *
 * Phase 3 -- try again to identify paragraphs that are tables, based
 *            this time on looking for runs of whitespace.
 *
 * If no evidence found so far, look again, this time searching for any
 * run of four or more spaces on the line (excluding any lead-in or
 * trailing spaces).
 */
static int
gagt_has_space_run (gagt_lineref_t first_line, gagt_lineref_t last_line)
{
  gagt_lineref_t line;
  int is_table;

  is_table = FALSE;
  for (line = first_line;
       line && !is_table;
       line = line == last_line ? NULL : gagt_get_next_paragraph_line (line))
    {
      int index, count;

      /*
       * Count consecutive spaces in the line, excluding the indentation
       * and outdent.
       */
      count = 0;
      for (index = line->indent;
           index < line->buffer.length - line->outdent && !is_table;
           index++)
        {
          glui32 character;
          character = line->buffer.data[index];

          if (gagt_uni_isspace (character))
            {
              count++;
              is_table = (count >= GAGT_THRESHOLD);
            }
          else
            count = 0;
        }
    }

  return is_table;
}


/*
 * gagt_is_indented_list()
 *
 * Phase 4.5 -- preserve line breaks in indented lists.
 *
 * If any remaining line is indented more deeply than the paragraph's
 * first line, then the paragraph isn't flowing prose; it's structured
 * output such as an inventory or other nested list.  AGT hard-wraps real
 * prose with uniform indentation, so a more deeply indented line is a
 * reliable signal of a list rather than a wrapped paragraph.
 *
 * Phase 5 below only keeps the newline significant for the single line
 * that returns to the first-line indentation after a nested block, so
 * sibling list items at the first-line indentation that follow such a
 * block get run together (for example the top-level inventory items
 * "sharp switchblade" and "two dollars" after a containing item's
 * contents).  Phase 8's "all lines short" safeguard doesn't rescue this
 * when a deeper line happens to be long.  So when this recognizes a list,
 * the caller honours every line's newline.
 */
static int
gagt_is_indented_list (gagt_lineref_t first_line)
{
  gagt_lineref_t line;
  int is_list;

  is_list = FALSE;
  for (line = gagt_get_next_paragraph_line (first_line);
       line; line = gagt_get_next_paragraph_line (line))
    {
      if (line->indent > first_line->indent)
        {
          is_list = TRUE;
          break;
        }
    }

  /*
   * Also a list: two or more short lines at the same indentation of two
   * or more spaces, then a line at a lower one, such as an inventory's
   * items followed by an unindented message ("The gladiator seems to be
   * getting angrier.").  Without this, Phase 8 runs the items together
   * once that message reaches half the screen width.  Indented prose has
   * long lines, so it doesn't match.
   */
  if (!is_list && first_line->indent >= 2)
    {
      int count;

      count = 0;
      for (line = first_line;
           line && line->indent == first_line->indent
           && gagt_line_is_short (line);
           line = gagt_get_next_paragraph_line (line))
        count++;

      if (count >= 2 && line && line->indent < first_line->indent)
        is_list = TRUE;
    }

  return is_list;
}


/*
 * gagt_hint_indented_lines()
 *
 * Phase 5 -- try to identify lists by a simple initial look at line
 *            indentations.
 *
 * Look through the paragraph for apparent lists, and decide for each
 * line whether it's appropriate to output a newline, and render
 * proportionally, or just render proportionally.
 *
 * After this loop, each line will have some form of font hint assigned
 * to it.
 */
static void
gagt_hint_indented_lines (gagt_lineref_t first_line)
{
  gagt_lineref_t line;
  int in_list;

  in_list = FALSE;
  for (line = first_line;
       line; line = gagt_get_next_paragraph_line (line))
    {
      gagt_lineref_t next_line;

      next_line = gagt_get_next_paragraph_line (line);

      /*
       * Special last-iteration processing.  The newline is always output at
       * the end of a paragraph, so if there isn't a next line, then this
       * line is the last paragraph line.  Set its font hint appropriately,
       * and do no more for the line.
       */
      if (!next_line)
        {
          gagt_set_font_hint_proportional_newline (line);
          continue;
        }

      /*
       * If the next line's indentation is deeper that that of the first
       * line, this paragraph looks like it is trying to be some form of a
       * list.  In this case, make newline significant for the current line,
       * and set the in_list flag so we can delay the return to proportional
       * by one line.  On return to first line indentation, make newline
       * significant for the return line.
       */
      if (next_line->indent > first_line->indent)
        {
          gagt_set_font_hint_proportional_newline (line);
          in_list = TRUE;
        }
      else
        {
          if (in_list)
            gagt_set_font_hint_proportional_newline (line);
          else
            gagt_set_font_hint_proportional (line);
          in_list = FALSE;
        }
    }
}


/*
 * gagt_hint_standout_lines()
 *
 * Phase 6 -- look again for lines that look like they are supposed
 *            to stand out from their neighbors.
 *
 * Now rescan the paragraph, looking this time for lines that stand out
 * from their neighbours.  Make newline significant for each such line,
 * and the line above, if there is one.
 *
 * Here we split the loop on lines so that we avoid looking at the prior
 * line of the current first line -- because of "adjustments", it may not
 * be the real paragraph first line.
 *
 * So, deal with the current first line...
 */
static void
gagt_hint_standout_lines (gagt_lineref_t first_line)
{
  gagt_lineref_t line;

  if (gagt_line_is_standout (first_line))
    {
      /* Make newline significant for this line. */
      gagt_set_font_hint_proportional_newline (first_line);
    }

  /* ... then deal with the rest of the lines, looking for standouts. */
  for (line = gagt_get_next_paragraph_line (first_line);
       line; line = gagt_get_next_paragraph_line (line))
    {
      if (gagt_line_is_standout (line))
        {
          gagt_lineref_t prior_line;

          /* Make newline significant for this line. */
          gagt_set_font_hint_proportional_newline (line);

          /*
           * Make newline significant for the line above.  There will always
           * be one because we start the loop past the first line.
           */
          prior_line = gagt_get_prior_paragraph_line (line);
          gagt_set_font_hint_proportional_newline (prior_line);
        }
    }
}


/*
 * gagt_hint_title_line()
 *
 * Phase 7 -- special case short lines at the paragraph start.
 *
 * Make a special case of lines that begin a paragraph, and are short and
 * followed by a much longer line.  This should catch games which output
 * room titles above descriptions without using AGT fonts/bold/whatever.
 * Without this trap, room titles and their descriptions are run together.
 * This is more programmatic guesswork than heuristics.
 */
static void
gagt_hint_title_line (gagt_lineref_t first_line)
{
  if (gagt_get_next_paragraph_line (first_line))
    {
      gagt_lineref_t next_line;

      next_line = gagt_get_next_paragraph_line (first_line);

      /*
       * See if the first line is less than half width, and the second line
       * is more than three quarters width.  If it is, set newline as
       * significant for the first paragraph line.
       */
      if (gagt_line_is_short (first_line) && gagt_line_is_long (next_line))
        {
          gagt_set_font_hint_proportional_newline (first_line);
        }
    }
}


/*
 * gagt_hint_short_paragraph()
 *
 * Phase 8 -- special case paragraphs of only short lines.
 *
 * Make a special case out of paragraphs where all lines are short.  This
 * catches elements like indented addresses.
 */
static void
gagt_hint_short_paragraph (gagt_lineref_t first_line)
{
  gagt_lineref_t line;

  if (gagt_get_next_paragraph_line (first_line))
    {
      int all_short;

      all_short = TRUE;
      for (line = first_line;
           line; line = gagt_get_next_paragraph_line (line))
        {
          /* Clear flag if this line isn't 'short'. */
          if (!gagt_line_is_short (line))
            {
              all_short = FALSE;
              break;
            }
        }

      /*
       * If all lines were short, mark the complete paragraph as having
       * significant newlines.
       */
      if (all_short)
        {
          for (line = first_line;
               line; line = gagt_get_next_paragraph_line (line))
            {
              gagt_set_font_hint_proportional_newline (line);
            }
        }
    }
}


/* Does the line end a sentence (or a quotation, or a parenthesis)? */
static int
gagt_line_ends_sentence (const gagt_lineref_t line)
{
  int c;

  if (line->real_length == 0)
    return FALSE;
  c = line->buffer.data[line->indent + line->real_length - 1];
  return c < 128 && strchr (".!?:\"')", c) != NULL;
}


/*
 * gagt_hint_indented_paragraph_starts()
 *
 * Phase 9 -- keep the breaks before indented paragraph starts.
 *
 * Text written as paragraphs whose first lines are indented, with no blank
 * lines between them, reaches here as one paragraph that begins on an
 * indented line, such as Elf Quest's dialogue:
 *
 *         "Ah, awake are we?  Wonderful.  You are just the type we need."
 *         You look back at him, confused.  "I don't understand..." you say to
 * him.  He hands you the mug, which contains, you now see, coffee, but it has a
 *
 * A line indented deeper than the paragraph's least indented lines starts
 * a new paragraph if the line before it ends a sentence; make newline
 * significant there.  Without a sentence end, the deeper line goes on from
 * the line before: a hanging indent, as in a numbered list item
 *
 *  (3) Obtain a parking sticker. You actually do own a car (I use the term
 *      loosely) and it's parked illegally, so find a sticker quickly.
 *
 * or one paragraph indented as a whole above a line at the left margin.
 */
static void
gagt_hint_indented_paragraph_starts (gagt_lineref_t first_line)
{
  gagt_lineref_t line, next_line;
  int body_indent;

  body_indent = first_line->indent;
  for (line = first_line; line; line = gagt_get_next_paragraph_line (line))
    {
      if (line->indent < body_indent)
        body_indent = line->indent;
    }

  if (first_line->indent <= body_indent)
    return;

  for (line = first_line; line; line = next_line)
    {
      next_line = gagt_get_next_paragraph_line (line);
      if (next_line && next_line->indent > body_indent
          && gagt_line_ends_sentence (line))
        gagt_set_font_hint_proportional_newline (line);
    }
}


/*
 * gagt_assign_paragraph_font_hints()
 *
 * For a given paragraph in the page buffer, this function looks at the text
 * style used, and assigns a font hint value to each line.  Font hints
 * indicate whether the line probably requires fixed width font, or may be
 * okay in variable width, and for lines that look like they might be okay
 * in variable width, whether the newline should probably be rendered at the
 * end of the line, or if it might be omitted.
 */
static void
gagt_assign_paragraph_font_hints (const gagt_paragraphref_t paragraph)
{
  gagt_lineref_t line, first_line;
  int is_table;
  assert (paragraph);

  /*
   * Note the first paragraph line.  This value is commonly used, and under
   * certain circumstances, it's also modified later on.
   */
  first_line = gagt_get_first_paragraph_line (paragraph);
  assert (first_line);

  /*
   * Phase 1 -- look for pages that consist of just one paragraph,
   *            itself consisting of only one line.
   *
   * There is no point in attempting alignment of text in a one paragraph,
   * one line page.  This would be, for example, an error message from the
   * interpreter parser.  In this case, set the line for proportional with
   * newline, and return immediately.
   */
  if (gagt_get_first_paragraph () == paragraph
      && !gagt_get_next_paragraph (paragraph)
      && !gagt_get_next_paragraph_line (first_line))
    {
      /*
       * Set the first paragraph line for proportional with a newline, and
       * return.
       */
      gagt_set_font_hint_proportional_newline (first_line);
      return;
    }

  /*
   * An object list is one entry to a line, so a line that looks like a
   * table row is a table of its own, such as a creature drawn as a rule
   * under the list.
   */
  if (first_line->in_list)
    {
      for (line = first_line;
           line; line = gagt_get_next_paragraph_line (line))
        {
          if (gagt_has_punctuation_run (line, line)
              || gagt_has_space_run (line, line))
            gagt_set_font_hint_fixed_width (line);
        }
    }

  /* Phases 2 and 3 -- is the paragraph a table? */
  is_table = !first_line->in_list
             && (gagt_has_punctuation_run (first_line, NULL)
                 || gagt_has_space_run (first_line, NULL));

  /*
   * If the paragraph appears to be a table, and if it consists of more than
   * just a single line, mark all lines as fixed font output and return.
   */
  if (is_table && gagt_get_next_paragraph_line (first_line))
    {
      for (line = first_line;
           line; line = gagt_get_next_paragraph_line (line))
        {
          gagt_set_font_hint_fixed_width (line);
        }

      /* Nothing more to do. */
      return;
    }

  /*
   * Phase 4 -- consider separating the first line from the rest of
   *            the paragraph.
   *
   * Not a table, so the choice is between proportional rendering with a
   * newline, and proportional rendering without...
   *
   * If the first paragraph line is standout or short, render it pro-
   * portionally with a newline, and don't consider it as a further part of
   * the paragraph.
   */
  if (gagt_line_is_standout (first_line)
      || gagt_line_is_short (first_line))
    {
      /* Set the first paragraph line for a newline. */
      gagt_set_font_hint_proportional_newline (first_line);

      /*
       * Disassociate this line from the rest of the paragraph by moving on
       * the value of the first_line variable.  If it turns out that there
       * is no next paragraph line, then we have a one-line paragraph, and
       * there's no more to do.
       */
      first_line = gagt_get_next_paragraph_line (first_line);
      if (!first_line)
        return;
    }

  /* Phase 4.5 -- an indented list keeps all of its line breaks. */
  if (gagt_is_indented_list (first_line))
    {
      for (line = first_line;
           line; line = gagt_get_next_paragraph_line (line))
        gagt_set_font_hint_proportional_newline (line);

      /* Nothing more to do. */
      return;
    }

  /* Phases 5 to 9 -- prose, with the newlines that look significant. */
  gagt_hint_indented_lines (first_line);
  gagt_hint_standout_lines (first_line);
  gagt_hint_title_line (first_line);
  gagt_hint_short_paragraph (first_line);
  gagt_hint_indented_paragraph_starts (first_line);
}


/*
 * gagt_assign_font_hints()
 *
 * 
 * Sets a font hint for each line of each page buffer paragraph that is not
 * a special paragraph.
 */
void
gagt_assign_font_hints (void)
{
  gagt_paragraphref_t paragraph;

  for (paragraph = gagt_get_first_paragraph ();
       paragraph; paragraph = gagt_get_next_paragraph (paragraph))
    {
      if (!paragraph->special)
        {
          gagt_lineref_t line;

          gagt_assign_paragraph_font_hints (paragraph);

          /*
           * An object list entry always starts on a line of its own, however
           * much the heuristics above took the paragraph for prose: a long
           * entry, such as one with "(in the refrigerator)" after it, is
           * otherwise run together with its neighbours.
           */
          for (line = gagt_get_first_paragraph_line (paragraph);
               line; line = gagt_get_next_paragraph_line (line))
            {
              gagt_lineref_t prior_line;

              prior_line = gagt_get_prior_paragraph_line (line);
              if (line->is_list_item && prior_line)
                gagt_set_font_hint_proportional_newline (prior_line);
            }

          gagt_mark_kept_hyphens (gagt_get_first_paragraph_line (paragraph));
        }
    }
}
