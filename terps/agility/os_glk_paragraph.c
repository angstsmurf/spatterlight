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
 * os_glk_paragraph.c -- Page analysis: dividing the page buffer into
 * paragraphs, and iterating them and their lines.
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
 * gagt_line_is_far_indented()
 *
 * Is the line indented by more than a quarter of the screen width?  Lines
 * that far in say nothing about the shape of a paragraph.
 */
static int
gagt_line_is_far_indented (const gagt_lineref_t line)
{
  return line->indent > screen_width / 4;
}


/*
 * gagt_find_titled_paragraph_end()
 *
 * Helper for gagt_find_paragraph_end(), for a second line indented more
 * than the first.  This may indicate a title line, followed by normal
 * indented paragraphing.  In this case, use the second line indentation
 * as the reference, and begin searching at the next line.  This finds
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
static gagt_lineref_t
gagt_find_titled_paragraph_end (const gagt_lineref_t second_line)
{
  gagt_lineref_t third_line;

  /*
   * See if we have a third buffer line to look at.  If we don't, or if
   * we do but it's blank, the paragraph ends here.
   */
  third_line = gagt_get_next_page_line (second_line);
  if (!third_line || third_line->is_blank)
    return second_line;

  /* As in gagt_find_paragraph_end(), give up on gross indentation. */
  if (gagt_line_is_far_indented (second_line)
      || gagt_line_is_far_indented (third_line))
    return gagt_find_blank_line_block_end (third_line);

  /*
   * If the second line indentation exceeds the third, this is probably
   * a paragraph with a title line.  In this case, end the paragraph on
   * a return to the indentation of the second line.  If not, just find
   * the next blank line.
   */
  if (second_line->indent > third_line->indent)
    return gagt_find_block_end (third_line, second_line->indent);

  return gagt_find_blank_line_block_end (third_line);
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
  if (gagt_line_is_far_indented (first_line)
      || gagt_line_is_far_indented (second_line))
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

  /* A second line indented more than the first may follow a title. */
  else if (second_line->indent > first_line->indent)
    {
      return gagt_find_titled_paragraph_end (second_line);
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
  static const char prompt[] = GAGT_WAIT_PROMPT;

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
      paragraph->runs_on = FALSE;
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
              gagt_lineref_t next_line;

              next_line = gagt_get_next_page_line (line);
              if (gagt_line_is_wait_prompt (next_line))
                {
                  end = line;
                  break;
                }

              /*
               * An object list is a paragraph of its own, apart from the
               * text above and below it.
               */
              if (next_line->in_list != line->in_list)
                {
                  end = line;
                  paragraph->runs_on = TRUE;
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
 * gagt_split_paragraph()
 *
 * Make a paragraph of the given line and the lines after it in its
 * paragraph.  It follows what is left of the first one with no blank line
 * between them.  The line may not be its paragraph's first.
 */
void
gagt_split_paragraph (gagt_lineref_t first_line)
{
  gagt_paragraphref_t paragraph, split;
  gagt_lineref_t line;

  paragraph = first_line->paragraph;
  assert (paragraph && paragraph->magic == GAGT_PARAGRAPH_MAGIC);
  assert (paragraph->first_line != first_line);

  split = gagt_malloc (sizeof (*split));
  split->magic = GAGT_PARAGRAPH_MAGIC;
  split->first_line = first_line;
  split->special = NULL;
  split->line_count = 0;
  split->runs_on = paragraph->runs_on;
  split->id = paragraph->id;
  paragraph->runs_on = TRUE;

  /* Add to the list after the paragraph it is split from. */
  split->next = paragraph->next;
  split->prior = paragraph;
  if (paragraph->next)
    paragraph->next->prior = split;
  else
    gagt_paragraphs_tail = split;
  paragraph->next = split;

  for (line = first_line;
       line && line->paragraph == paragraph;
       line = gagt_get_next_page_line (line))
    {
      line->paragraph = split;
      split->line_count++;
      paragraph->line_count--;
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

gagt_lineref_t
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
int
gagt_get_paragraph_line_count (const gagt_paragraphref_t paragraph)
{
  assert (paragraph && paragraph->magic == GAGT_PARAGRAPH_MAGIC);

  return paragraph->line_count;
}
