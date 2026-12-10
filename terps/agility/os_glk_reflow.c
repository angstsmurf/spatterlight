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
 * os_glk_reflow.c -- Page analysis: dividing the page buffer into paragraphs, assigning
 * font hints to lines, and the special paragraphs the port replaces.
 */

#include "os_glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port paragraphing functions and data                           */
/*---------------------------------------------------------------------*/

/* Magic number used to ensure a pointer points to a paragraph. */
static const unsigned int GAGT_PARAGRAPH_MAGIC = 0xb9a2297b;


/*
 * A doubly-linked list of paragraphs, with a tail pointer to facilitate
 * adding entries at the end.
 */
static gagt_paragraphref_t gagt_paragraphs_head = NULL,
                           gagt_paragraphs_tail = NULL;

/*
 * gagt_paragraphs_delete()
 *
 * Delete paragraphs held in the list.  This function doesn't delete the
 * page buffer lines, just the paragraphs describing the page.
 */
void
gagt_paragraphs_delete (void)
{
  gagt_paragraphref_t paragraph, next_paragraph;

  for (paragraph = gagt_paragraphs_head; paragraph; paragraph = next_paragraph)
    {
      assert (paragraph->magic == GAGT_PARAGRAPH_MAGIC);
      next_paragraph = paragraph->next;

      memset (paragraph, 0, sizeof (*paragraph));
      free (paragraph);
    }

  gagt_paragraphs_head = gagt_paragraphs_tail = NULL;
}


/*
 * gagt_find_paragraph_start()
 *
 * Find and return the next non-blank line in the page buffer, given a start
 * point.  Returns NULL if there are no more blank lines.
 */
static gagt_lineref_t
gagt_find_paragraph_start (const gagt_lineref_t begin)
{
  gagt_lineref_t line, match;

  /*
   * Advance line to the beginning of the next paragraph, stopping on the
   * first non-blank line, or at the end of the page buffer.
   */
  match = NULL;
  for (line = begin; line; line = gagt_get_next_page_line (line))
    {
      if (!line->is_blank)
        {
          match = line;
          break;
        }
    }

  return match;
}


/*
 * gagt_find_block_end()
 * gagt_find_blank_line_block_end()
 *
 * Find and return the apparent end of a paragraph from the page buffer,
 * given a start point, and an indentation reference.  The end is either
 * the point where indentation returns to the reference indentation, or
 * the next blank line.
 *
 * Indentation reference can be -1, indicating that only the next blank
 * line will end the paragraph.  Indentation references less than 1 are
 * also ignored.
 */
static gagt_lineref_t
gagt_find_block_end (const gagt_lineref_t begin, int indent)
{
  gagt_lineref_t line, match;

  /*
   * Initialize the match to be the start of the block, then advance line
   * until we hit a blank line or the end of the page buffer.  At this point,
   * match contains the last line checked.
   */
  match = begin;
  for (line = begin; line; line = gagt_get_next_page_line (line))
    {
      /*
       * Found if we reach a blank line, or when given an indentation to
       * check for, we find it.
       */
      if (line->is_blank || (indent > 0 && line->indent == indent))
        break;

      match = line;
    }

  return match;
}

static gagt_lineref_t
gagt_find_blank_line_block_end (const gagt_lineref_t begin)
{
  return gagt_find_block_end (begin, -1);
}


/*
 * gagt_find_paragraph_end()
 *
 * Find and return the apparent end of a paragraph from the page buffer,
 * given a start point.  The function attempts to recognize paragraphs by
 * the "shape" of indentation.
 */
static gagt_lineref_t
gagt_find_paragraph_end (const gagt_lineref_t first_line)
{
  gagt_lineref_t second_line;

  /*
   * If the start line is the last line in the buffer, or if the next line
   * is a blank line, return the start line as also being the end of the
   * paragraph.
   */
  second_line = gagt_get_next_page_line (first_line);
  if (!second_line || second_line->is_blank)
    {
      return first_line;
    }

  /*
   * Time to look at line indentations...
   *
   * If either line is grossly indented, forget about trying to infer
   * anything from this, and just break the paragraph on the next blank line.
   */
  if (first_line->indent > screen_width / 4
      || second_line->indent > screen_width / 4)
    {
      return gagt_find_blank_line_block_end (second_line);
    }

  /*
   * If the first line is indented more than the second, end the paragraph
   * on a blank line, or on a return in indentation to the level of the
   * first line.  Here we're looking for paragraphs with the shape
   *
   *     aksjdj jfkasjd fjkasjd ajksdj fkaj djf akjsd fkjas dfs
   * kasjdlkfjkj fj aksd jfjkasj dlkfja skjdk flaks dlf jalksdf
   * ksjdf kjs kdf lasjd fkjalks jdfkjasjd flkjasl djfkasjfdkl
   */
  else if (first_line->indent > second_line->indent)
    {
      return gagt_find_block_end (second_line, first_line->indent);
    }

  /*
   * If the second line is more indented than the first, this may indicate
   * a title line, followed by normal indented paragraphing.  In this case,
   * use the second line indentation as the reference, and begin searching
   * at the next line.  This finds
   *
   * ksjdkfjask ksadf
   *     kajskd fksjkfj jfkj jfkslaj fksjlfj jkjskjlfa j fjksal
   * sjkkdjf sj fkjkajkdlfj lsjak dfjk djkfjskl dklf alks dfll
   * fjksja jkj dksja kjdk kaj dskfj aksjdf aksjd kfjaks fjks
   *
   * and
   *
   * asdfj kjsdf kjs
   *     akjsdkj fkjs kdjfa lskjdl fjalsj dlfjksj kdj fjkd jlsjd
   *     jalksj jfk slj lkfjsa lkjd lfjlaks dlfkjals djkj alsjd
   *     kj jfksj fjksjl alkjs dlkjf lakjsd fkjas ldkj flkja fsd
   */
  else if (second_line->indent > first_line->indent)
    {
      gagt_lineref_t third_line;

      /*
       * See if we have a third buffer line to look at.  If we don't, or if
       * we do but it's blank, the paragraph ends here.
       */
      third_line = gagt_get_next_page_line (second_line);
      if (!third_line || third_line->is_blank)
        {
          return second_line;
        }

      /* As above, give up on gross indentation. */
      if (second_line->indent > screen_width / 4
          || third_line->indent > screen_width / 4)
        {
          return gagt_find_blank_line_block_end (third_line);
        }

      /*
       * If the second line indentation exceeds the third, this is probably
       * a paragraph with a title line.  In this case, end the paragraph on
       * a return to the indentation of the second line.  If not, just find
       * the next blank line.
       */
      else if (second_line->indent > third_line->indent)
        {
          return gagt_find_block_end (third_line, second_line->indent);
        }
      else
        {
          return gagt_find_blank_line_block_end (third_line);
        }
    }

  /*
   * Otherwise, the first and second line indentations are the same, so
   * break only on the next empty line.  This finds the simple
   *
   * ksd kjal jdljf lakjsd lkj lakjsdl jfla jsldj lfaksdj fksj
   * lskjd fja kjsdlk fjlakjs ldkjfksj lkjdf kjalskjd fkjklal
   * skjd fkaj djfkjs dkfjal sjdlkfj alksjdf lkajs ldkjf alljjf
   */
  else
    {
      assert (second_line->indent == first_line->indent);
      return gagt_find_blank_line_block_end (second_line);
    }
}


/*
 * gagt_line_is_wait_prompt()
 *
 * True for wait_return()'s "--- HIT ANY KEY ---" line.  It follows the
 * text before it with no blank line, typically a game's introduction, so
 * the paragraph finder would make it the last line of that paragraph; and
 * as it is indented, the paragraph would then look like an indented list,
 * keeping every hard line break of the introduction.  It is a paragraph
 * of its own (and a special one, replaced by "[Press any key...]").
 */
static int
gagt_line_is_wait_prompt (const gagt_lineref_t line)
{
  static const char prompt[] = "--- HIT ANY KEY ---";

  return line->real_length == sizeof prompt - 1
         && gagt_strncasecmpuni (line->buffer.data + line->indent,
                                 prompt, sizeof prompt - 1) == 0;
}


/*
 * gagt_paragraph_page()
 *
 * This function breaks the page buffer into what appear to be paragraphs,
 * based on observations of indentation and blank separator lines.
 */
void
gagt_paragraph_page (void)
{
  gagt_lineref_t start;

  assert (!gagt_paragraphs_head && !gagt_paragraphs_tail);

  /* Find the start of the first paragraph. */
  start = gagt_find_paragraph_start (gagt_get_first_page_line ());
  while (start)
    {
      gagt_paragraphref_t paragraph;
      gagt_lineref_t end, line;

      /* Create a new paragraph entry. */
      paragraph = gagt_malloc (sizeof (*paragraph));
      paragraph->magic = GAGT_PARAGRAPH_MAGIC;
      paragraph->first_line = start;
      paragraph->special = NULL;
      paragraph->line_count = 1;
      paragraph->id = gagt_paragraphs_tail ? gagt_paragraphs_tail->id + 1 : 0;

      /* Add to the list, creating a new list if necessary. */
      paragraph->next = NULL;
      paragraph->prior = gagt_paragraphs_tail;
      if (gagt_paragraphs_head && gagt_paragraphs_tail)
        gagt_paragraphs_tail->next = paragraph;
      else
        gagt_paragraphs_head = paragraph;
      gagt_paragraphs_tail = paragraph;

      /* From the start, identify the paragraph end. */
      end = gagt_find_paragraph_end (start);

      /* wait_return()'s prompt is a paragraph of its own. */
      if (gagt_line_is_wait_prompt (start))
        end = start;
      else
        {
          for (line = start; line != end; line = gagt_get_next_page_line (line))
            {
              if (gagt_line_is_wait_prompt (gagt_get_next_page_line (line)))
                {
                  end = line;
                  break;
                }
            }
        }

      /*
       * Set paragraph in each line identified as part of this paragraph,
       * and increment the paragraph's line count.
       */
      for (line = start;
           line != end; line = gagt_get_next_page_line (line))
        {
          line->paragraph = paragraph;
          paragraph->line_count++;
        }
      if (end)
        end->paragraph = paragraph;

      /*
       * If there's another line, look for the next paragraph there,
       * otherwise we're done.
       */
      line = gagt_get_next_page_line (end);
      if (line)
        start = gagt_find_paragraph_start (line);
      else
        start = NULL;
    }
}


/*
 * gagt_get_first_paragraph()
 * gagt_get_next_paragraph()
 *
 * Iterator functions for the paragraphs list.
 */
gagt_paragraphref_t
gagt_get_first_paragraph (void)
{
  gagt_paragraphref_t paragraph;

  paragraph = gagt_paragraphs_head;
  assert (!paragraph || paragraph->magic == GAGT_PARAGRAPH_MAGIC);
  return paragraph;
}

gagt_paragraphref_t
gagt_get_next_paragraph (const gagt_paragraphref_t paragraph)
{
  gagt_paragraphref_t next_paragraph;
  assert (paragraph && paragraph->magic == GAGT_PARAGRAPH_MAGIC);

  next_paragraph = paragraph->next;
  assert (!next_paragraph || next_paragraph->magic == GAGT_PARAGRAPH_MAGIC);
  return next_paragraph;
}


/*
 * gagt_get_first_paragraph_line()
 * gagt_get_next_paragraph_line()
 * gagt_get_prior_paragraph_line()
 *
 * Iterator functions for the page buffer.  These functions implement a
 * paragraph-based view of the page buffer.
 *
 * The functions find the first line of a given paragraph; given a line,
 * the next line in the same paragraph, or NULL if line is the last para-
 * graph line (or the last line in the page buffer); and given a line,
 * the previous line in the same paragraph, or NULL if line is the first
 * paragraph line (or the first line in the page buffer).
 */
gagt_lineref_t
gagt_get_first_paragraph_line (const gagt_paragraphref_t paragraph)
{
  assert (paragraph && paragraph->magic == GAGT_PARAGRAPH_MAGIC);

  /* Return the first line for the requested paragraph. */
  return paragraph->first_line;
}

gagt_lineref_t
gagt_get_next_paragraph_line (const gagt_lineref_t line)
{
  gagt_lineref_t next_line;

  /* Get the next line; return it if the paragraph matches, else NULL. */
  next_line = gagt_get_next_page_line (line);
  if (next_line && next_line->paragraph == line->paragraph)
    return next_line;
  else
    return NULL;
}

static gagt_lineref_t
gagt_get_prior_paragraph_line (const gagt_lineref_t line)
{
  gagt_lineref_t prior_line;

  /* Get the previous line; return it if the paragraph matches, else NULL. */
  prior_line = gagt_get_prior_page_line (line);
  if (prior_line && prior_line->paragraph == line->paragraph)
    return prior_line;
  else
    return NULL;
}


/*
 * gagt_get_paragraph_line_count()
 *
 * Return the count of lines contained in the paragraph.
 */
static int
gagt_get_paragraph_line_count (const gagt_paragraphref_t paragraph)
{
  assert (paragraph && paragraph->magic == GAGT_PARAGRAPH_MAGIC);

  return paragraph->line_count;
}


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
 */
static int
gagt_has_punctuation_run (gagt_lineref_t first_line)
{
  gagt_lineref_t line;
  int is_table;

  is_table = FALSE;
  for (line = first_line;
       line && !is_table; line = gagt_get_next_paragraph_line (line))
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
gagt_has_space_run (gagt_lineref_t first_line)
{
  gagt_lineref_t line;
  int is_table;

  is_table = FALSE;
  for (line = first_line;
       line && !is_table; line = gagt_get_next_paragraph_line (line))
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
           && line->real_length < screen_width / 2;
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
      if (first_line->real_length < screen_width / 2
          && next_line->real_length > screen_width * 3 / 4)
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
          if (line->real_length >= screen_width / 2)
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

  /* Phases 2 and 3 -- is the paragraph a table? */
  is_table = gagt_has_punctuation_run (first_line)
             || gagt_has_space_run (first_line);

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
      || first_line->real_length < screen_width / 2)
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

static void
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
