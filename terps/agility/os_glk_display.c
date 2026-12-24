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
 * os_glk_display.c -- Output of the analysed page buffer to the main window, agt_clrscr,
 * and the plain message functions the rest of the port uses.
 */

#include "os_glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port output functions                                          */
/*---------------------------------------------------------------------*/

/*
 * Flag for if the user entered "help" as their last input, or if hints have
 * been silenced as a result of already using a Glk command.
 */
static int gagt_help_requested = FALSE,
           gagt_help_hints_silenced = FALSE;

/*
 * gagt_display_register_help_request()
 * gagt_display_silence_help_hints()
 * gagt_display_provide_help_hint()
 *
 * Register a request for help, and print a note of how to get Glk command
 * help from the interpreter unless silenced.
 */
void
gagt_display_register_help_request (void)
{
  gagt_help_requested = TRUE;
}

void
gagt_display_silence_help_hints (void)
{
  gagt_help_hints_silenced = TRUE;
}


static glui32
gagt_display_provide_help_hint (glui32 current_style)
{
  if (gagt_help_requested && !gagt_help_hints_silenced)
    {
      gagt_styled_string(style_Emphasized, "[Try 'glk help' for help on special interpreter"
                      " commands]\n");

      gagt_help_requested = FALSE;
      return style_Emphasized;
    }

  return current_style;
}


/*
 * gagt_put_run()
 *
 * Send string[start..end) to Glk in the current style, if it is not empty.
 * The page display and the special paragraphs both collect a run of
 * characters this way until the style changes.
 */
void
gagt_put_run (const glui32 *string, int start, int end)
{
  if (end > start)
    glk_put_buffer_uni ((glui32 *) string + start, end - start);
}


/*
 * gagt_display_text_element()
 *
 * Display an element of a buffer string using matching packed attributes.
 * The currently set Glk style is supplied, and the function returns the
 * new currently set Glk style.
 *
 * The function handles a flag to coerce fixed width font.
 */
static glui32
gagt_display_text_element (const glui32 *string,
                           const unsigned char *attributes,
                           int length, glui32 current_style, int fixed_width)
{
  int marker, index, set_packed;
  glui32 set_style;
  assert (glk_stream_get_current ());

  set_style = current_style;
  set_packed = -1;

  /*
   * Iterate each character in the line range.  We actually delay output
   * until we see a change in style; that way, we can send a buffer of
   * characters to Glk, rather than sending them just one at a time.
   */
  marker = 0;
  for (index = 0; index < length; index++)
    {
      gagt_attrset_t attribute_set;
      glui32 style;
      assert (attributes && string);

      /* Nothing changes within a run of the same attributes. */
      if (index > 0 && attributes[index] == attributes[index - 1])
        continue;

      /*
       * Unpack the AGT font attributes for this character, and add fixed
       * width font coercion.
       */
      gagt_unpack_attributes (attributes[index], &attribute_set);
      attribute_set.fixed |= fixed_width;

      /*
       * Decide on any applicable new Glk text styling.  If it's different
       * to the current style, output the delayed characters, and update
       * Glk's style setting.
       */
      style = gagt_select_style (&attribute_set);
      if (style != set_style
          || (gagt_colours_enabled && attributes[index] != set_packed))
        {
          gagt_put_run (string, marker, index);
          marker = index;
          glk_set_style (style);
          set_style = style;
          set_packed = attributes[index];
          gagt_colour_text (attributes[index]);
        }
    }

  /* Output any remaining delayed characters. */
  gagt_put_run (string, marker, length);

  return set_style;
}


/*
 * gagt_display_line()
 *
 * Display a page buffer line, starting in the current Glk style, and
 * returning the new current Glk style.
 *
 * The flags force fixed width font, skip over indentation and trailing
 * line whitespace, and trim hyphens (if skipping trailing whitespace).
 */
enum {
  LINE_FIXED_WIDTH = 1 << 0,
  LINE_SKIP_INDENT = 1 << 1,
  LINE_SKIP_OUTDENT = 1 << 2,
  LINE_TRIM_HYPHEN = 1 << 3
};

static glui32
gagt_display_line (const gagt_lineref_t line, glui32 current_style,
                   int flags)
{
  int start, length;
  glui32 set_style;

  /*
   * Check the skip indent flag to find the first character to display, and
   * the count of characters to display.
   */
  start = 0;
  length = line->buffer.length;
  if (flags & LINE_SKIP_INDENT)
    {
      start += line->indent;
      length -= line->indent;
    }

  /* Adjust length for skipping outdent and trimming hyphens. */
  if (flags & LINE_SKIP_OUTDENT)
    {
      length -= line->outdent;
      if ((flags & LINE_TRIM_HYPHEN) && line->is_hyphenated && !line->keeps_hyphen)
        length--;
    }

  /* Display this line segment. */
  set_style = gagt_display_text_element (line->buffer.data + start,
                                         line->buffer.attributes + start,
                                         length, current_style,
                                         (flags & LINE_FIXED_WIDTH) != 0);

  return set_style;
}


/*
 * gagt_display_hinted_line()
 *
 * Display a page buffer line, starting in the current Glk style, and
 * returning the new current Glk style.  The function uses the font hints
 * from the line, and receives the font hint of the prior line.
 */
static glui32
gagt_display_hinted_line (const gagt_lineref_t line, glui32 current_style,
                          gagt_font_hint_t prior_hint)
{
  glui32 style;

  style = current_style;
  switch (line->font_hint)
    {
    case HINT_FIXED_WIDTH:
      /* Force fixed width font on the line. */
      style = gagt_display_line (line, style, LINE_FIXED_WIDTH);

      glk_put_char ('\n');
      break;

    case HINT_PROPORTIONAL:
      /*
       * Permit proportional font, and suppress outdent.  Suppress indent
       * too if this line follows a line that suppressed newline, or is the
       * first line in the paragraph.  For all cases, trim the hyphen from
       * hyphenated lines.
       */
      style = gagt_display_line (line, style,
                                 LINE_SKIP_OUTDENT | LINE_TRIM_HYPHEN
                                 | (prior_hint == HINT_PROPORTIONAL
                                    || prior_hint == HINT_NONE
                                    ? LINE_SKIP_INDENT : 0));

      /*
       * Where the line is not hyphenated, output a space in place of newline.
       * This lets paragraph text to flow to the full display width.
       */
      if (!line->is_hyphenated)
        glk_put_char (' ');
      break;

    case HINT_PROPORTIONAL_NEWLINE:
    case HINT_PROPORTIONAL_NEWLINE_STANDOUT:
      /*
       * As above, permit proportional font, suppress outdent, and suppress
       * indent too under certain conditions; in this case, only when the
       * prior line suppressed newline.
       */
      style = gagt_display_line (line, style,
                                 LINE_SKIP_OUTDENT
                                 | (prior_hint == HINT_PROPORTIONAL
                                    ? LINE_SKIP_INDENT : 0));

      glk_put_char ('\n');
      break;

    case HINT_NONE:
      gagt_fatal ("GLK: Page buffer line with no font hint");

    default:
      gagt_fatal ("GLK: Invalid font hint encountered");
    }

  return style;
}


/*
 * gagt_display_tail()
 *
 * The end of gagt_display_auto() and gagt_display_manual(): output any help
 * hint, and the unterminated line left in the line buffer.
 */
static void
gagt_display_tail (glui32 style, int fixed_width)
{
  const gagt_string_t *current = gagt_get_current_buffer ();
  style = gagt_display_provide_help_hint (style);
  gagt_display_text_element (current->data, current->attributes,
                             current->length, style, fixed_width);
}


/*
 * gagt_display_auto()
 *
 * Display buffered output text to the Glk main window using a bunch of
 * occasionally rather dodgy heuristics to try to automatically set a suitable
 * font for the way the text is structured, while replacing special paragraphs
 * with altered text.
 */
static void
gagt_display_auto (void)
{
  gagt_paragraphref_t paragraph;
  glui32 style;

  style = style_Normal;
  glk_set_style (style);
  gagt_colour_plain ();

  /* Handle each paragraph. */
  for (paragraph = gagt_get_first_paragraph ();
       paragraph; paragraph = gagt_get_next_paragraph (paragraph))
    {
      /* If a special paragraph, output replacement text instead. */
      if (paragraph->special)
        {
          style = gagt_display_special (paragraph->special, style);
          glk_put_char ('\n');
        }
      else
        {
          gagt_lineref_t line;
          gagt_font_hint_t prior_hint;

          /* Get the first line of the paragraph. */
          line = gagt_get_first_paragraph_line (paragraph);

          /*
           * Output a blank line where the first line of the first paragraph
           * is standout; this sets it apart from the prompt.
           */
          if (paragraph == gagt_get_first_paragraph ()
              && line == gagt_get_first_paragraph_line (paragraph))
            {
              if (line->font_hint == HINT_PROPORTIONAL_NEWLINE_STANDOUT)
                glk_put_char ('\n');
            }

          /* Handle each line of the paragraph. */
          prior_hint = HINT_NONE;
          for (; line; line = gagt_get_next_paragraph_line (line))
            {
              /*
               * Print this line according to its font hint, noting any change
               * of style and the line's font hint for use next iteration as
               * the prior hint.
               */
              style = gagt_display_hinted_line (line, style, prior_hint);
              prior_hint = line->font_hint;
            }
 
          /*
           * Output the newline for the end of the paragraph, unless the
           * next paragraph follows it without a blank line.
           */
          if (!paragraph->runs_on)
            glk_put_char ('\n');
        }
    }

  /* If no paragraphs at all, but a current buffer, output a newline. */
  if (!gagt_get_first_paragraph () && gagt_get_current_buffer ()->length > 0)
    glk_put_char ('\n');

  gagt_display_tail (style, FALSE);
}


/*
 * gagt_display_manual()
 *
 * Display buffered output text in the Glk main window, with either a fixed
 * width or a proportional font.
 */
static void
gagt_display_manual (int fixed_width)
{
  gagt_lineref_t line;
  glui32 style;

  style = style_Normal;
  glk_set_style (style);
  gagt_colour_plain ();

  for (line = gagt_get_first_page_line ();
       line; line = gagt_get_next_page_line (line))
    {
      gagt_paragraphref_t paragraph;

      paragraph = line->paragraph;

      /*
       * If this is a special paragraph, display the replacement text on
       * its first line and ignore remaining special lines.  Otherwise,
       * display the page buffer line using either fixed or proportional
       * font, as requested.
       */
      if (paragraph && paragraph->special)
        {
          if (gagt_get_first_paragraph_line (paragraph) == line)
            style = gagt_display_special (paragraph->special, style);
        }
      else
        {
          style = gagt_display_line (line, style,
                                     fixed_width ? LINE_FIXED_WIDTH : 0);
          glk_put_char ('\n');
        }
    }

  gagt_display_tail (style, fixed_width);
}


/*
 * gagt_display_debug()
 *
 * Display the analyzed page buffer in a form that shows all of its gory
 * detail.
 */
static void
gagt_display_debug (void)
{
  const gagt_string_t *current = gagt_get_current_buffer ();
  gagt_lineref_t line;
  char buffer[256];

  glk_set_style (style_Preformatted);
  for (line = gagt_get_first_page_line ();
       line; line = gagt_get_next_page_line (line))
    {
      gagt_paragraphref_t paragraph;

      paragraph = line->paragraph;
      snprintf (buffer, sizeof(buffer),
                "%2d:%2d->%2d A=%-3d L=%-2d I=%-2d O=%-2d R=%-2d %c%c| ",
                paragraph ? paragraph->id + 1 : 0,
                paragraph ? paragraph->line_count : 0,
                paragraph && paragraph->special
                   ? gagt_special_number (paragraph->special) : 0,
                line->buffer.allocation, line->buffer.length,
                line->indent, line->outdent,
                line->real_length,
                line->is_hyphenated ? 'h' : '_',
                line->is_blank ? 'b' :
                  line->font_hint == HINT_PROPORTIONAL ? 'P' :
                  line->font_hint == HINT_PROPORTIONAL_NEWLINE ? 'N' :
                  line->font_hint == HINT_PROPORTIONAL_NEWLINE_STANDOUT ? 'S' :
                  line->font_hint == HINT_FIXED_WIDTH ? 'F' : '_');
      glk_put_string (buffer);

      glk_put_buffer_uni (line->buffer.data, line->buffer.length);
      glk_put_char ('\n');
    }

  if (current->length > 0)
    {
      snprintf (buffer, sizeof(buffer),
                "__,__->__ A=%-3d L=%-2d I=__ O=__ R=__ %s| ",
                current->allocation, current->length,
                gagt_help_requested ? "HR" : "__");
      glk_put_string (buffer);

      glk_put_buffer_uni (current->data, current->length);
    }

  gagt_help_requested = FALSE;
}


/*
 * gagt_output_flush()
 *
 * Flush any buffered output text to the Glk main window, and clear the
 * buffer ready for new output text.  The function concerns itself with
 * both the page buffer and any unterminated line in the line buffer.
 */
void
gagt_output_flush (void)
{
  /*
   * Run the analysis of page buffer contents.  This will fill in the
   * paragraph and font hints fields, any any applicable special pointer,
   * for every line held in the buffer.
   */
  gagt_paragraph_page ();
  gagt_mark_specials ();
  gagt_examine_page ();
  gagt_assign_font_hints ();

  /*
   * Select the appropriate display routine to use, and call it.  The display
   * routines present somewhat different output, and are responsible for
   * displaying both the page buffer _and_ any buffered current line text.
   */
  switch (gagt_font_mode)
    {
    case FONT_AUTOMATIC:
      gagt_display_auto ();
      break;

    case FONT_FIXED_WIDTH:
      gagt_display_manual (TRUE);
      break;

    case FONT_PROPORTIONAL:
      gagt_display_manual (FALSE);
      break;

    case FONT_DEBUG:
      gagt_display_debug ();
      break;

    default:
      gagt_fatal ("GLK: Invalid font mode encountered");
    }

  /* Empty the buffer, ready for new game strings. */
  gagt_paragraphs_delete ();
  gagt_output_delete ();
}


/*
 * agt_clrscr()
 *
 * Clear the main playing area window.  Although there may be little point
 * in flushing (rather than emptying) the buffers, nevertheless that is
 * what we do.
 */
void
agt_clrscr (void)
{
  if (!BATCH_MODE)
    {
      /*
       * If the title screen is showing in the grid window, this clear marks
       * the point where it is dismissed (the game, instructions, or info is
       * about to be shown), so collapse it back to the normal status line.
       */
      if (gagt_title_owns_grid ())
        gagt_title_collapse ();

      /* Update the apparent (virtual) window x position. */
      curr_x = 0;

      /* Flush any pending buffered output, and clear the main window. */
      gagt_output_flush ();
      gagt_colour_clear (gagt_main_window, FALSE);
      glk_set_window (gagt_main_window);

      /* Add a series of newlines to any script file. */
      if (script_on)
        textputs (scriptfile, "\n\n\n\n");

      gagt_debug ("agt_clrscr", "");
    }
}


/*
 * gagt_styled_string()
 * gagt_styled_char()
 * gagt_standout_string()
 * gagt_standout_char()
 * gagt_normal_string()
 * gagt_normal_char()
 * gagt_header_string()
 *
 * Convenience functions to print strings in assorted styles.  A standout
 * string is one that hints that it's from the interpreter, not the game.
 */
void
gagt_styled_string (glui32 style, const char *message)
{
  assert (message);

  glui32 length = strlen(message);
  if (length == 0)
    return;
  glui32 *unibuffer = gagt_malloc((length + 1) * sizeof(glui32));
  gagt_cp_to_uni((const unsigned char *)message, unibuffer);
  glk_set_style (style);
  if (style == style_Input)
    gagt_colour_input ();
  else
    gagt_colour_plain ();
  glk_put_string_uni (unibuffer);
  glk_set_style (style_Normal);
  gagt_colour_plain ();
  free(unibuffer);
}

static void
gagt_styled_char (glui32 style, char c)
{
  char buffer[2];

  buffer[0] = c;
  buffer[1] = '\0';
  gagt_styled_string (style, buffer);
}

void
gagt_standout_string (const char *message)
{
  gagt_styled_string (style_Emphasized, message);
}

void
gagt_standout_char (char c)
{
  gagt_styled_char (style_Emphasized, c);
}

void
gagt_normal_string (const char *message)
{
  gagt_styled_string (style_Normal, message);
}

void
gagt_normal_char (char c)
{
  gagt_styled_char (style_Normal, c);
}

void
gagt_header_string (const char *message)
{
  gagt_styled_string (style_Header, message);
}
