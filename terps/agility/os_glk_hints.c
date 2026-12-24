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
 * What makes a table of a paragraph: a run of the same punctuation mark, a
 * run of spaces inside a line, or lines with what may be a leader.  Marks
 * that end sentences come in runs in ordinary text too, so they need a
 * longer one.
 */
enum {
  GAGT_PUNCTUATION_RUN = 4,
  GAGT_SENTENCE_MARK_RUN = 8,
  GAGT_SPACE_RUN = 4,
  GAGT_MIN_LEADERS = 2
};

/* The widest run of spaces taken for a gap between two sentences. */
enum { GAGT_SENTENCE_GAP = 7 };

/* The fewest marks that draw a rule. */
enum { GAGT_RULE_MARKS = 4 };

/* The fewest lines that are taken for wrapped prose beside a rule. */
enum { GAGT_MIN_PROSE_LINES = 2 };

/*
 * How much deeper than the first line a centred line is indented, and how
 * close to equal its two margins are.
 */
enum { GAGT_CENTRED_INDENT = 8 };

/* A paragraph's first line is indented by less than this. */
enum { GAGT_FIRST_LINE_INDENT = 8 };

/* The fewest short lines that make a list, and their least indentation. */
enum { GAGT_MIN_LIST_LINES = 2, GAGT_MIN_LIST_INDENT = 2 };

/* The screen widths that a line is short under, and long over. */
static int
gagt_short_width (void)
{
  return screen_width / 2;
}

static int
gagt_long_width (void)
{
  return screen_width * 3 / 4;
}


/*
 * gagt_is_sentence_mark()
 * gagt_is_closing_mark()
 *
 * Is the character one that ends a sentence, or one that may follow it?
 */
static int
gagt_is_sentence_mark (glui32 character)
{
  return character == '.' || character == '!' || character == '?';
}

static int
gagt_is_closing_mark (glui32 character)
{
  return character == '"' || character == '\'' || character == ')';
}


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
  return line->real_length < gagt_short_width ();
}

static int
gagt_line_is_long (const gagt_lineref_t line)
{
  return line->real_length > gagt_long_width ();
}


/*
 * gagt_line_edge()
 *
 * The column after the last character of a line that isn't a space.  Its
 * text runs from its indent to here.
 */
static int
gagt_line_edge (const gagt_lineref_t line)
{
  return line->indent + line->real_length;
}


/*
 * gagt_find_standout()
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
gagt_find_standout (const gagt_lineref_t line)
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
       index < gagt_line_edge (line); index++)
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
 * gagt_raise_font_hint()
 * gagt_keep_newline()
 *
 * Helpers for assigning font hints.  The hints are declared in order of
 * strength, and a line's hint is only ever raised, so the passes below can
 * set one without looking at what earlier passes found.  Keeping a line's
 * newline also notes whether the line stands out.
 */
static void
gagt_raise_font_hint (gagt_lineref_t line, gagt_font_hint_t font_hint)
{
  if (line->font_hint < font_hint)
    line->font_hint = font_hint;
}

static void
gagt_keep_newline (gagt_lineref_t line)
{
  gagt_raise_font_hint (line, line->is_standout
                              ? HINT_PROPORTIONAL_NEWLINE_STANDOUT
                              : HINT_PROPORTIONAL_NEWLINE);
}


/*
 * gagt_first_word_length()
 * gagt_next_word_fits()
 * gagt_line_is_nearly_filled()
 * gagt_line_is_filled()
 *
 * The length of a line's first word, whether the next line's would have
 * fitted on a line within width, the width the text was wrapped to, and
 * whether the line was filled, that is, it wouldn't.  The break after a filled line
 * is where the text ran out of room, not one that the author chose.
 *
 * A list of short entries has a widest one too, and a drawing has a line
 * that reaches furthest right.  So the text must have been wrapped to
 * over three fifths of the screen width, and the line must reach over
 * three quarters of the way to it, with text that is a third of a screen
 * long, longer than its indentation, and doesn't end in a box's side.
 * That much alone makes it nearly filled.
 */
static int
gagt_first_word_length (const gagt_lineref_t line)
{
  int length;

  for (length = 0; length < line->real_length
       && !gagt_uni_isspace (line->buffer.data[line->indent + length]);
       length++)
    ;
  return length;
}

static int
gagt_next_word_fits (const gagt_lineref_t line,
                     const gagt_lineref_t next_line, int width)
{
  return gagt_line_edge (line) + 1
         + gagt_first_word_length (next_line) <= width;
}

static int
gagt_line_is_nearly_filled (const gagt_lineref_t line, int width)
{
  return width * 5 > screen_width * 3
         && gagt_line_edge (line) * 4 > width * 3
         && line->real_length * 3 >= screen_width
         && line->real_length > line->indent
         && !gagt_uni_is_box_drawing (line->buffer.data
                                      [gagt_line_edge (line) - 1]);
}

static int
gagt_line_is_filled (const gagt_lineref_t line,
                     const gagt_lineref_t next_line, int width)
{
  return gagt_line_is_nearly_filled (line, width)
         && !gagt_next_word_fits (line, next_line, width);
}


/*
 * gagt_get_wrap_width()
 *
 * The width the paragraph's text was wrapped to: its widest line's edge.
 */
static int
gagt_get_wrap_width (gagt_lineref_t first_line)
{
  gagt_lineref_t line;
  int width;

  width = 0;
  for (line = first_line; line; line = gagt_get_next_paragraph_line (line))
    {
      if (gagt_line_edge (line) > width)
        width = gagt_line_edge (line);
    }

  return width;
}


/* Does the line end a sentence (or a quotation, or a parenthesis)? */
static int
gagt_line_ends_sentence (const gagt_lineref_t line)
{
  glui32 c;

  if (line->real_length == 0)
    return FALSE;
  c = line->buffer.data[line->indent + line->real_length - 1];
  return gagt_is_sentence_mark (c) || gagt_is_closing_mark (c) || c == ':';
}


/*
 * gagt_line_punctuation_evidence()
 *
 * Look for signs of a table in runs of punctuation.
 *
 * Search the line for a run of apparent line drawing or other formatting
 * characters.  A paragraph with one is a "table", that is, it has some
 * quality that we might destroy if we used a proportional font.
 *
 * A run of the punctuation that ends sentences is weaker evidence.  At a
 * line's start or end it is an ellipsis, however long, and says nothing.
 * With text on both sides it may be a table's leader, and the caller
 * takes it for one where a second line has one too.
 */
static gagt_evidence_t
gagt_line_punctuation_evidence (const gagt_lineref_t line)
{
  int index, start, end, counts[UCHAR_MAX + 1], total_counts;
  int run_start, is_common_run, has_leader;

  start = line->indent;
  end = gagt_line_edge (line);

  /*
   * Count consecutive punctuation in the line, excluding the indentation
   * and outdent.  The counts are cleared, with memset() for speed, only
   * when total_counts says that they need it.
   */
  memset (counts, 0, sizeof (counts));
  total_counts = 0;
  run_start = start;
  is_common_run = has_leader = FALSE;
  for (index = start; index < end; index++)
    {
      glui32 character;

      character = line->buffer.data[index];
      if (gagt_uni_ispunct (character))
        {
          if (total_counts == 0)
            run_start = index;
          counts[character]++;
          total_counts++;

          if (counts[character]
              >= (gagt_is_sentence_mark (character)
                  ? GAGT_SENTENCE_MARK_RUN : GAGT_PUNCTUATION_RUN))
            {
              if (!gagt_is_sentence_mark (character))
                return EVIDENCE_TABLE;
              is_common_run = TRUE;
            }
        }
      else if (total_counts > 0)
        {
          /*
           * The run ends here, before more of the line.  The line's first
           * character isn't a space, so a run that began after it has
           * text before it.
           */
          if (is_common_run && run_start > start)
            has_leader = TRUE;
          memset (counts, 0, sizeof (counts));
          total_counts = 0;
          is_common_run = FALSE;
        }
    }

  return has_leader ? EVIDENCE_LEADER : EVIDENCE_NONE;
}


/*
 * gagt_is_sentence_gap()
 *
 * Return TRUE if the run of count spaces ending just before index on the
 * line is a wide gap between two sentences, as some authors leave, such
 * as Sherwood's "your place.    The Sheriff": at most a few spaces more
 * than the threshold, after a sentence end and before a capital letter,
 * possibly with a quote or bracket on either side.  A table column is
 * usually wider, or isn't headed by a capitalised word after a full stop.
 */
static int
gagt_is_sentence_gap (const gagt_lineref_t line, int index, int count)
{
  const glui32 *data;
  int before, after;

  if (count > GAGT_SENTENCE_GAP)
    return FALSE;

  data = line->buffer.data;
  before = index - count - 1;
  if (before > line->indent && gagt_is_closing_mark (data[before]))
    before--;
  if (before < line->indent || !gagt_is_sentence_mark (data[before]))
    return FALSE;

  after = index;
  if (after < line->buffer.length - 1
      && (data[after] == '"' || data[after] == '\'' || data[after] == '('))
    after++;
  return gagt_uni_isupper (data[after]);
}


/*
 * gagt_is_hanging_gap()
 *
 * Return TRUE if the run of spaces ending just before index on the line
 * sets a bullet or a term apart from text that wraps onto the next line
 * under it, as in
 *
 *    *     Optional fonts (EGA and VGA monitors only) that can be changed to
 *          suit the needs of the game.  The Master's Edition comes with over
 *
 * The line reaches over three quarters of the way across the screen and
 * the next one begins in the column where the run ends.  A table's row
 * isn't wrapped, and the row after it begins at the margin.
 */
static int
gagt_is_hanging_gap (const gagt_lineref_t line, int index)
{
  gagt_lineref_t next_line;

  next_line = gagt_get_next_paragraph_line (line);
  return next_line && next_line->indent == index
         && gagt_line_edge (line) > gagt_long_width ();
}


/*
 * gagt_find_space_run()
 *
 * Find the next run of spaces wide enough for a table's, from index on in
 * the line's text.  Return the index where the run ends, with its width in
 * count, or -1 if there are no more.  The last character of the text isn't
 * a space, so every run in it ends before one.
 */
static int
gagt_find_space_run (const gagt_lineref_t line, int index, int *count)
{
  int spaces;

  spaces = 0;
  for (; index < gagt_line_edge (line); index++)
    {
      if (gagt_uni_isspace (line->buffer.data[index]))
        spaces++;
      else
        {
          if (spaces >= GAGT_SPACE_RUN)
            {
              *count = spaces;
              return index;
            }
          spaces = 0;
        }
    }

  return -1;
}


/*
 * gagt_line_space_evidence()
 *
 * Look for signs of a table in runs of spaces.
 *
 * Search the line for a run of four or more spaces (excluding any lead-in
 * or trailing spaces, wide gaps between sentences, and the gap after a
 * bullet with a hanging indent).
 */
static gagt_evidence_t
gagt_line_space_evidence (const gagt_lineref_t line)
{
  int index, count;

  for (index = gagt_find_space_run (line, line->indent, &count);
       index >= 0; index = gagt_find_space_run (line, index, &count))
    {
      if (!gagt_is_sentence_gap (line, index, count)
          && !gagt_is_hanging_gap (line, index))
        return EVIDENCE_TABLE;
    }

  return EVIDENCE_NONE;
}


/*
 * gagt_examine_line()
 *
 * Fill in what the passes below ask about a line again and again: whether
 * it stands out, and the stronger of the two kinds of evidence on it.  The
 * evidence depends on the next line of the paragraph, so a line that a
 * split leaves as its paragraph's last has to be examined again.
 */
static void
gagt_examine_line (gagt_lineref_t line)
{
  line->is_standout = gagt_find_standout (line);
  line->evidence = gagt_line_punctuation_evidence (line);
  if (line->evidence != EVIDENCE_TABLE
      && gagt_line_space_evidence (line) == EVIDENCE_TABLE)
    line->evidence = EVIDENCE_TABLE;
}


/*
 * gagt_has_leaders()
 * gagt_is_table()
 *
 * Whether enough lines of the paragraph that begins at first_line have what
 * may be a leader, and whether the paragraph is a table: it has leaders, or
 * a line of it has a run that only a table has.
 */
static int
gagt_has_leaders (gagt_lineref_t first_line)
{
  gagt_lineref_t line;
  int leaders;

  leaders = 0;
  for (line = first_line; line; line = gagt_get_next_paragraph_line (line))
    {
      if (line->evidence == EVIDENCE_LEADER)
        leaders++;
    }

  return leaders >= GAGT_MIN_LEADERS;
}

static int
gagt_is_table (gagt_lineref_t first_line)
{
  gagt_lineref_t line;

  for (line = first_line; line; line = gagt_get_next_paragraph_line (line))
    {
      if (line->evidence == EVIDENCE_TABLE)
        return TRUE;
    }

  return gagt_has_leaders (first_line);
}


/*
 * gagt_line_is_rule()
 *
 * Return TRUE if the line is a rule: nothing but punctuation, box-drawing
 * characters and spaces, with enough of them to draw a line.
 */
static int
gagt_line_is_rule (const gagt_lineref_t line)
{
  int index, marks;

  marks = 0;
  for (index = line->indent;
       index < gagt_line_edge (line); index++)
    {
      glui32 character;

      character = line->buffer.data[index];
      if (gagt_uni_ispunct (character)
          || gagt_uni_is_box_drawing (character))
        marks++;
      else if (!gagt_uni_isspace (character))
        return FALSE;
    }

  return marks >= GAGT_RULE_MARKS;
}


/*
 * gagt_find_prose_end()
 *
 * Look for prose at the start of a table's lines from first_line to
 * last_line, which lie between two rules, or between a rule and an end of
 * the paragraph, or are the whole of it.  Return the last line of the
 * prose, or NULL if there is none to take out of the table.
 *
 * Prose is wrapped text: two lines or more, at least half of them long,
 * with no table's run on any of them.  If that is all of the lines, they
 * are in the table only for the rule beside them.  A heading over a rule
 * that underlines it isn't wrapped, and stays with its rule.
 *
 * If a line with a run follows, the lines above it are prose if they end
 * with a sentence, and the line with the run doesn't start as text does:
 * a drawing under a description of it, not one in the margin beside it.
 */
static gagt_lineref_t
gagt_find_prose_end (gagt_lineref_t first_line, gagt_lineref_t last_line)
{
  gagt_lineref_t line, clean_end, evidence_line;
  int lines, long_lines;

  lines = long_lines = 0;
  clean_end = evidence_line = NULL;
  for (line = first_line; line; line = gagt_get_next_paragraph_line (line))
    {
      if (line->evidence != EVIDENCE_NONE)
        {
          evidence_line = line;
          break;
        }

      lines++;
      if (gagt_line_is_long (line))
        long_lines++;
      clean_end = line;
      if (line == last_line)
        break;
    }

  if (lines < GAGT_MIN_PROSE_LINES || long_lines * 2 < lines)
    return NULL;
  if (!evidence_line)
    return clean_end;

  if (gagt_line_ends_sentence (clean_end))
    {
      int index, count, gap;

      /* Find where the first wide gap of the line with the run begins. */
      index = gagt_find_space_run (evidence_line, evidence_line->indent,
                                   &count);
      gap = index < 0 ? gagt_line_edge (evidence_line) : index - count;

      if (gap - evidence_line->indent < gagt_short_width ())
        return clean_end;
    }

  return NULL;
}


/*
 * gagt_separate_prose_from_table()
 *
 * A rule above or below a block of text, or a sign or a drawing under a
 * description, makes a table of a paragraph that is mostly prose, such as
 * Lost in Space's introduction, three screens of it under an underlined
 * heading.  Split a paragraph that is a table into the prose and the
 * rest, so that each gets hints of its own.  No blank line is added.
 */
static void
gagt_split_before (gagt_lineref_t line)
{
  gagt_lineref_t prior_line;

  prior_line = gagt_get_prior_paragraph_line (line);
  gagt_split_paragraph (line);
  gagt_examine_line (prior_line);
}

static void
gagt_separate_prose_from_table (gagt_paragraphref_t paragraph)
{
  gagt_lineref_t line;

  line = gagt_get_first_paragraph_line (paragraph);
  if (line->in_list || !gagt_is_table (line))
    return;

  /*
   * Go through the stretches of lines between the rules.  A split leaves
   * the lines not yet looked at in one paragraph, the last, so the
   * paragraph iterators still take us through them.
   */
  while (line)
    {
      gagt_lineref_t end, rule_above, rule_below, prose_end;

      if (gagt_line_is_rule (line))
        {
          line = gagt_get_next_paragraph_line (line);
          continue;
        }

      rule_above = gagt_get_prior_paragraph_line (line);
      for (end = line;
           (rule_below = gagt_get_next_paragraph_line (end)) != NULL
           && !gagt_line_is_rule (rule_below); end = rule_below)
        ;

      prose_end = gagt_find_prose_end (line, end);
      if (prose_end)
        {
          gagt_lineref_t rest;

          rest = gagt_get_next_paragraph_line (prose_end);
          if (rule_above)
            gagt_split_before (line);
          if (rest)
            gagt_split_before (rest);
        }

      line = rule_below;
    }
}


/*
 * gagt_line_is_centred()
 *
 * Return TRUE if a line is indented far more deeply than the paragraph's
 * first line and sits in the middle of the screen or towards its right
 * edge without reaching it, as a line centred under prose does, such as
 * the exits line "[You can walk:  NE, SW]" under a room description, or a
 * signature.  A nested list item or a hanging indent is indented a few
 * spaces deeper, and either runs on to the right edge or leaves most of
 * the screen free to its right.
 */
static int
gagt_line_is_centred (const gagt_lineref_t line,
                      const gagt_lineref_t first_line)
{
  int right_margin;

  right_margin = screen_width - line->indent - line->real_length;
  return line->indent >= first_line->indent + GAGT_CENTRED_INDENT
         && right_margin >= GAGT_CENTRED_INDENT
         && right_margin <= line->indent + GAGT_CENTRED_INDENT;
}


/*
 * gagt_is_prose_around_centred()
 *
 * Return TRUE if every line of the paragraph that wraps onto a next line
 * is long, apart from the centred lines and the lines just above them:
 * hard-wrapped prose, rather than a list of short lines that happens to
 * have a centred line in it.
 */
static int
gagt_is_prose_around_centred (gagt_lineref_t first_line)
{
  gagt_lineref_t line, next_line;

  for (line = first_line; line; line = next_line)
    {
      next_line = gagt_get_next_paragraph_line (line);
      if (next_line
          && !gagt_line_is_centred (line, first_line)
          && !gagt_line_is_centred (next_line, first_line)
          && !gagt_line_is_long (line))
        return FALSE;
    }

  return TRUE;
}


/*
 * gagt_is_indented_list()
 *
 * Is the paragraph a list, whose line breaks are to be kept?
 *
 * If any remaining line is indented more deeply than the paragraph's
 * first line, then the paragraph isn't flowing prose; it's structured
 * output such as an inventory or other nested list.  AGT hard-wraps real
 * prose with uniform indentation, so a more deeply indented line is a
 * reliable signal of a list rather than a wrapped paragraph.  A centred
 * line doesn't count when the rest is hard-wrapped prose: prose with one
 * under it is still prose, and gagt_hint_indented_lines() keeps the centred line on a line
 * of its own.
 *
 * gagt_hint_indented_lines() only keeps the newline significant for the single line
 * that returns to the first-line indentation after a nested block, so
 * sibling list items at the first-line indentation that follow such a
 * block get run together (for example the top-level inventory items
 * "sharp switchblade" and "two dollars" after a containing item's
 * contents).  gagt_hint_short_paragraph() doesn't rescue this when a deeper line happens to be long.  So when this recognizes a list,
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
      if (line->indent > first_line->indent
          && (!gagt_line_is_centred (line, first_line)
              || !gagt_is_prose_around_centred (first_line)))
        {
          is_list = TRUE;
          break;
        }
    }

  /*
   * Also a list: two or more short lines at the same indentation of two
   * or more spaces, then a line at a lower one, such as an inventory's
   * items followed by an unindented message ("The gladiator seems to be
   * getting angrier.").  Without this, gagt_hint_short_paragraph() leaves
   * the items run together once that message reaches half the screen width.  Indented prose has
   * long lines, so it doesn't match.
   */
  if (!is_list && first_line->indent >= GAGT_MIN_LIST_INDENT)
    {
      int count;

      count = 0;
      for (line = first_line;
           line && line->indent == first_line->indent
           && gagt_line_is_short (line);
           line = gagt_get_next_paragraph_line (line))
        count++;

      if (count >= GAGT_MIN_LIST_LINES && line && line->indent < first_line->indent)
        is_list = TRUE;
    }

  return is_list;
}


/*
 * gagt_line_starts_item()
 *
 * Return TRUE if the line begins with a list item's marker: a dash, an
 * asterisk or a plus sign and a space, or a number or a single letter
 * with a full stop or a bracket after it, or in brackets.
 */
static int
gagt_line_starts_item (const gagt_lineref_t line)
{
  const glui32 *data;
  int length, index;

  data = line->buffer.data + line->indent;
  length = line->real_length;
  if (length < 2)
    return FALSE;

  if (data[0] == '-' || data[0] == '*' || data[0] == '+')
    return gagt_uni_isspace (data[1]);

  index = data[0] == '(' ? 1 : 0;
  if (index < length && data[index] < 128 && isdigit ((int) data[index]))
    {
      while (index < length && data[index] < 128
             && isdigit ((int) data[index]))
        index++;
    }
  else if (index < length - 1 && gagt_uni_isalpha (data[index]))
    index++;
  else
    return FALSE;

  return index < length
         && (data[index] == ')' || (data[0] != '(' && data[index] == '.'))
         && (index + 1 == length || gagt_uni_isspace (data[index + 1]));
}


/*
 * gagt_line_hangs_under()
 *
 * Return TRUE if next_line is indented to where a word begins on line, as
 * the lines of a hanging indent are under the item's first:
 *
 *    - Well, can you ?  Prove that you have kept in touch with your Aunt on
 *      a regular and recent basis ?
 *
 * The word may begin after a quotation mark or a bracket instead of a
 * space, as it does in speech whose lines are set in by the width of the
 * opening quote.  A line set in by one column under a dash or the like
 * hangs under it too, for want of care.
 */
static int
gagt_line_hangs_under (const gagt_lineref_t line,
                       const gagt_lineref_t next_line)
{
  const glui32 *data;
  int offset;

  offset = next_line->indent - line->indent;
  if (offset <= 0 || offset >= line->real_length)
    return FALSE;

  data = line->buffer.data + line->indent;
  if (offset == 1 && gagt_uni_ispunct (data[0]))
    return TRUE;
  return !gagt_uni_isspace (data[offset])
         && gagt_uni_isspace (data[offset - 1]);
}


/*
 * gagt_hint_list_lines()
 *
 * Keep the line breaks of an indented list, but for those where an entry
 * of it was wrapped.
 *
 * A list's entry may be longer than a line, and what the paragraph finder
 * gives us as one list may be several paragraphs of prose, told apart by
 * indentation alone.  So a line runs on into the next if it was filled,
 * or if it is as good as filled and stops in the middle of a sentence
 * that goes on in lower case, as text wrapped by hand to a ragged margin
 * does; and if the indentation says that the next line continues it:
 *
 *   - both have the same indentation, and the next one doesn't begin
 *     with a list item's marker;
 *   - the next line hangs under a word of this one, and the hanging
 *     indent goes on for a line more, or it ends there and this line
 *     doesn't end a sentence (after one, a lone indented line starts a
 *     paragraph; and the lines of a centred title, which may begin under
 *     each other's words, each have an indentation of their own);
 *   - this line is a paragraph's indented first line, the next one is
 *     back at the margin a few columns to the left, and the line before
 *     didn't run on into this one;
 *   - the next line is one column to the left, for want of care, and
 *     this line doesn't end a sentence.
 *
 * Every other line break is kept.
 */
static void
gagt_hint_list_lines (gagt_lineref_t first_line, int width)
{
  gagt_lineref_t line, next_line;
  int runs_on, prior_runs_on;

  prior_runs_on = FALSE;
  for (line = first_line; line; line = next_line)
    {
      next_line = gagt_get_next_paragraph_line (line);

      runs_on = FALSE;
      if (next_line
          && (gagt_line_is_filled (line, next_line, width)
              || (gagt_line_is_nearly_filled (line, width)
                  && !gagt_line_ends_sentence (line)
                  && gagt_uni_islower (next_line->buffer.data
                                       [next_line->indent]))))
        {
          if (next_line->indent == line->indent)
            runs_on = !gagt_line_starts_item (next_line);
          else if (next_line->indent > line->indent)
            {
              gagt_lineref_t third_line;

              third_line = gagt_get_next_paragraph_line (next_line);
              runs_on = gagt_line_hangs_under (line, next_line)
                        && ((third_line
                             && third_line->indent == next_line->indent)
                            || ((!third_line
                                 || third_line->indent <= line->indent)
                                && !gagt_line_ends_sentence (line)));
            }
          else
            runs_on = (!prior_runs_on
                       && line->indent - next_line->indent
                          < GAGT_FIRST_LINE_INDENT
                       && !line->is_standout)
                      || (line->indent - next_line->indent == 1
                          && !gagt_line_ends_sentence (line));
        }

      if (runs_on)
        gagt_raise_font_hint (line, HINT_PROPORTIONAL);
      else
        gagt_keep_newline (line);
      prior_runs_on = runs_on;
    }
}


/*
 * gagt_hint_indented_lines()
 *
 * Try to identify lists by a simple initial look at line indentations.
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
          gagt_keep_newline (line);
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
          gagt_keep_newline (line);
          in_list = TRUE;
        }
      else
        {
          if (in_list)
            gagt_keep_newline (line);
          else
            gagt_raise_font_hint (line, HINT_PROPORTIONAL);
          in_list = FALSE;
        }
    }
}


/* Does the line have a letter on it? */
static int
gagt_line_has_letters (const gagt_lineref_t line)
{
  int index;

  for (index = 0; index < line->real_length; index++)
    {
      if (gagt_uni_isalpha (line->buffer.data[line->indent + index]))
        return TRUE;
    }
  return FALSE;
}


/*
 * gagt_line_wraps_into()
 *
 * Return TRUE if the break between a line and the next is only where the
 * text was wrapped: the line was filled, in the middle of a sentence, and
 * the next one has its indentation.
 */
static int
gagt_line_wraps_into (const gagt_lineref_t line,
                      const gagt_lineref_t next_line, int width)
{
  return next_line && next_line->indent == line->indent
         && gagt_line_is_filled (line, next_line, width)
         && !gagt_line_ends_sentence (line);
}


/*
 * gagt_standout_wraps_into()
 *
 * Return TRUE if a line that stands out was only wrapped at the next line,
 * and that one goes on standing out, in words.
 */
static int
gagt_standout_wraps_into (const gagt_lineref_t line,
                          const gagt_lineref_t next_line, int width)
{
  return gagt_line_wraps_into (line, next_line, width)
         && next_line->is_standout
         && gagt_line_has_letters (next_line);
}


/*
 * gagt_hint_standout_lines()
 *
 * Look for lines that stand out from their neighbours, and for rules.  Make newline significant for
 * each such line, and the line above, if there is one.
 *
 * A sentence in capitals that is longer than a line stands out too, and
 * so do its neighbours, as in the Djinn's speech in Humongous Cave:
 *
 *   says in an incredibly deep bass voice.  "IT HAS BEEN THREE THOUSAND YEARS
 *   SINCE SOLOMON SEALED ME INTO THAT BOTTLE, AND I AM GRATEFUL THAT YOU HAVE
 *
 * So the break above a standout line isn't significant where the text
 * was only wrapped there.  Neither is the one below a long standout line
 * that the text was wrapped above, nor the one that the text was wrapped
 * at if the line below stands out as well.
 *
 * We avoid looking at the prior line of the current first line --
 * because of "adjustments", it may not be the real paragraph first line.
 */
static void
gagt_hint_standout_lines (gagt_lineref_t first_line, int width)
{
  gagt_lineref_t line, prior_line, next_line;

  prior_line = NULL;
  for (line = first_line; line; prior_line = line, line = next_line)
    {
      int wraps_above;

      next_line = gagt_get_next_paragraph_line (line);
      if (gagt_line_is_rule (line))
        {
          gagt_keep_newline (line);
          if (prior_line)
            gagt_keep_newline (prior_line);
          continue;
        }
      if (!line->is_standout)
        continue;

      wraps_above = prior_line
                    && gagt_line_wraps_into (prior_line, line, width);
      if (prior_line && !wraps_above)
        gagt_keep_newline (prior_line);

      if (!((wraps_above && next_line
             && next_line->indent == line->indent
             && gagt_line_is_long (line))
            || gagt_standout_wraps_into (line, next_line, width)))
        gagt_keep_newline (line);
    }
}


/*
 * gagt_hint_title_line()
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
  gagt_lineref_t next_line;

  next_line = gagt_get_next_paragraph_line (first_line);
  if (next_line
      && gagt_line_is_short (first_line) && gagt_line_is_long (next_line))
    gagt_keep_newline (first_line);
}


/*
 * gagt_hint_short_paragraph()
 *
 * Make a special case out of paragraphs where all lines are short.  This
 * catches elements like indented addresses.
 */
static void
gagt_hint_short_paragraph (gagt_lineref_t first_line)
{
  gagt_lineref_t line;

  for (line = first_line; line; line = gagt_get_next_paragraph_line (line))
    {
      if (!gagt_line_is_short (line))
        return;
    }

  for (line = first_line; line; line = gagt_get_next_paragraph_line (line))
    gagt_keep_newline (line);
}


/*
 * gagt_hint_indented_paragraph_starts()
 *
 * Keep the breaks before indented paragraph starts.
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
        gagt_keep_newline (line);
    }
}


/*
 * gagt_hint_short_sentence_ends()
 *
 * Keep the breaks after lines ended early.
 *
 * A line that ends a sentence, with room left on it for the next line's
 * first word, wasn't wrapped there: the text broke the line on purpose,
 * as between the messages Sherwood prints one after another in a fight
 *
 *   his blade and attacks you back.
 *   The Sheriff  attacks you with his long sword!   He is quite adept  at
 *
 * Make newline significant there.
 */
static void
gagt_hint_short_sentence_ends (gagt_lineref_t first_line, int width)
{
  gagt_lineref_t line, next_line;

  for (line = first_line; line; line = next_line)
    {
      next_line = gagt_get_next_paragraph_line (line);
      if (!next_line || line->font_hint != HINT_PROPORTIONAL
          || !gagt_line_ends_sentence (line))
        continue;

      if (gagt_next_word_fits (line, next_line, width))
        gagt_keep_newline (line);
    }
}


/*
 * gagt_hint_single_line_page()
 *
 * There is no point in attempting alignment of text in a one paragraph,
 * one line page.  This would be, for example, an error message from the
 * interpreter parser.  Set the line for proportional with newline, and
 * return TRUE.
 */
static int
gagt_hint_single_line_page (const gagt_paragraphref_t paragraph,
                            gagt_lineref_t first_line)
{
  if (gagt_get_first_paragraph () != paragraph
      || gagt_get_next_paragraph (paragraph)
      || gagt_get_next_paragraph_line (first_line))
    return FALSE;

  gagt_keep_newline (first_line);
  return TRUE;
}


/*
 * gagt_hint_list_tables()
 *
 * An object list is one entry to a line, so a line of it that looks like a
 * table row is a table of its own, such as a creature drawn as a rule
 * under the list.
 */
static void
gagt_hint_list_tables (gagt_lineref_t first_line)
{
  gagt_lineref_t line;
  int has_leaders;

  has_leaders = gagt_has_leaders (first_line);
  for (line = first_line; line; line = gagt_get_next_paragraph_line (line))
    {
      if (line->evidence == EVIDENCE_TABLE
          || (line->evidence == EVIDENCE_LEADER && has_leaders))
        gagt_raise_font_hint (line, HINT_FIXED_WIDTH);
    }
}


/*
 * gagt_hint_table()
 *
 * If the paragraph appears to be a table, and has more than just a single
 * line, mark all its lines as fixed font output, and return TRUE.
 */
static int
gagt_hint_table (gagt_lineref_t first_line)
{
  gagt_lineref_t line;

  if (!gagt_get_next_paragraph_line (first_line)
      || !gagt_is_table (first_line))
    return FALSE;

  for (line = first_line; line; line = gagt_get_next_paragraph_line (line))
    gagt_raise_font_hint (line, HINT_FIXED_WIDTH);
  return TRUE;
}


/*
 * gagt_hint_heading()
 *
 * If the first paragraph line is standout or short, render it pro-
 * portionally with a newline, and don't consider it as a further part of
 * the paragraph.  A standout line that was only wrapped at the next one is
 * no heading.  Return the first line of what is left, or NULL if that was
 * all of the paragraph.
 */
static gagt_lineref_t
gagt_hint_heading (gagt_lineref_t first_line)
{
  gagt_lineref_t next_line;

  next_line = gagt_get_next_paragraph_line (first_line);
  if (gagt_line_is_short (first_line)
      || (first_line->is_standout
          && !gagt_standout_wraps_into (first_line, next_line,
                                        gagt_get_wrap_width (first_line))))
    {
      gagt_keep_newline (first_line);
      return next_line;
    }

  return first_line;
}


/*
 * gagt_hint_list_items()
 *
 * An object list entry always starts on a line of its own, however much the
 * other passes took the paragraph for prose: a long entry, such as one with
 * "(in the refrigerator)" after it, is otherwise run together with its
 * neighbours.
 */
static void
gagt_hint_list_items (gagt_lineref_t first_line)
{
  gagt_lineref_t line, prior_line;

  prior_line = NULL;
  for (line = first_line;
       line; prior_line = line, line = gagt_get_next_paragraph_line (line))
    {
      if (line->is_list_item && prior_line)
        gagt_keep_newline (prior_line);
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
 *
 * The passes only raise a line's hint, so among those for prose the order
 * doesn't matter, except that gagt_hint_indented_lines() comes first, to
 * give every line a hint, and gagt_hint_short_sentence_ends() last, as it
 * looks at the lines that are still to run on.
 */
static void
gagt_assign_paragraph_font_hints (const gagt_paragraphref_t paragraph)
{
  gagt_lineref_t first_line;
  int width;
  assert (paragraph);

  first_line = gagt_get_first_paragraph_line (paragraph);
  assert (first_line);

  /* What needs no more looking at: a lone line, and a table. */
  if (gagt_hint_single_line_page (paragraph, first_line))
    return;
  if (first_line->in_list)
    gagt_hint_list_tables (first_line);
  else if (gagt_hint_table (first_line))
    return;

  /*
   * A heading comes off before the rest is judged, as it would pass for the
   * paragraph's indentation.  From here on, first_line and width are those
   * of the lines after it.
   */
  first_line = gagt_hint_heading (first_line);
  if (!first_line)
    return;
  width = gagt_get_wrap_width (first_line);

  /* An indented list keeps its line breaks, and isn't prose. */
  if (gagt_is_indented_list (first_line))
    {
      gagt_hint_list_lines (first_line, width);
      return;
    }

  /* Prose, with the newlines that look significant. */
  gagt_hint_indented_lines (first_line);
  gagt_hint_standout_lines (first_line, width);
  gagt_hint_title_line (first_line);
  gagt_hint_short_paragraph (first_line);
  gagt_hint_indented_paragraph_starts (first_line);
  gagt_hint_short_sentence_ends (first_line, width);
}


/*
 * gagt_examine_page()
 *
 * Fill in the facts about each line that the hints are based on, and take
 * the prose out of tables, which makes paragraphs of its own.  The special
 * paragraphs must have been marked, as they are matched, and displayed,
 * whole.
 */
void
gagt_examine_page (void)
{
  gagt_paragraphref_t paragraph, next_paragraph;
  gagt_lineref_t line;

  for (paragraph = gagt_get_first_paragraph ();
       paragraph; paragraph = next_paragraph)
    {
      /* The paragraphs that a split makes need no second look. */
      next_paragraph = gagt_get_next_paragraph (paragraph);
      if (paragraph->special)
        continue;

      for (line = gagt_get_first_paragraph_line (paragraph);
           line; line = gagt_get_next_paragraph_line (line))
        gagt_examine_line (line);
      gagt_separate_prose_from_table (paragraph);
    }
}


/*
 * gagt_assign_font_hints()
 *
 * Sets a font hint for each line of each page buffer paragraph that is not
 * a special paragraph, and then, as it depends on which lines are joined,
 * which line-end hyphens to keep.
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
          gagt_lineref_t first_line;

          first_line = gagt_get_first_paragraph_line (paragraph);
          gagt_assign_paragraph_font_hints (paragraph);
          gagt_hint_list_items (first_line);
          gagt_mark_kept_hyphens (first_line);
        }
    }
}
