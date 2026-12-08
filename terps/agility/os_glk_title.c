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
 * os_glk_title.c -- Delays (agt_delay), the title screen drawn in the status grid, and
 * box drawing (agt_makebox and friends).
 */

#include "os_glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port delay functions                                           */
/*---------------------------------------------------------------------*/

/* Number of milliseconds in a second (traditionally, 1000). */
static const int GAGT_MS_PER_SEC = 1000;

/*
 * Number of milliseconds to timeout.  Because of jitter in the way Glk
 * generates timeouts, it's worthwhile implementing a delay using a number
 * of shorter timeouts.  This minimizes inaccuracies in the actual delay.
 */
static const glui32 GAGT_DELAY_TIMEOUT = 50;

/* The character key that can be pressed to cancel, and suspend, delays. */
static const char GAGT_DELAY_SUSPEND = ' ';

/*
 * Flag to temporarily turn off all delays.  This is set when the user
 * cancels a delay with a keypress, and remains set until the next time
 * that AGiliTy requests user input.  This way, games that call agt_delay()
 * sequentially don't require multiple keypresses to jump out of delay
 * sections.
 */
static int gagt_delays_suspended = FALSE;


/*
 * gagt_delays_enabled()
 *
 * Return TRUE if game delays may be shown at all: Glk has timers, delays
 * are not turned off, and we are not in fast replay or batch mode.
 */
static int
gagt_delays_enabled (void)
{
  return glk_gestalt (gestalt_Timer, 0)
         && gagt_delay_mode != DELAY_OFF
         && !fast_replay && !BATCH_MODE;
}


/*
 * agt_delay()
 *
 * Delay for the specified number of seconds.  The delay can be canceled
 * by a user keypress.
 */
void
agt_delay (int seconds)
{
  glui32 milliseconds, delayed;
  int delay_completed;

  /*
   * Do nothing if delays are off, if a zero or negative delay was
   * specified, or if delays are currently temporarily suspended.
   */
  if (!gagt_delays_enabled ()
      || seconds <= 0 || gagt_delays_suspended)
    return;

  /* Flush any pending buffered output, and refresh status to show waiting. */
  gagt_output_flush ();
  gagt_status_in_delay (TRUE);

  /* Calculate the number of milliseconds to delay. */
  milliseconds = (seconds * GAGT_MS_PER_SEC)
                 / (gagt_delay_mode == DELAY_SHORT ? 2 : 1);

  /* Request timer events, and let a keypress cancel the delay. */
  glk_request_char_event (gagt_main_window);
  glk_request_timer_events (GAGT_DELAY_TIMEOUT);

  /*
   * Implement the delay using a sequence of shorter Glk timeouts, with an
   * option to cancel the delay with a keypress.
   */
  delay_completed = TRUE;
  for (delayed = 0; delayed < milliseconds; delayed += GAGT_DELAY_TIMEOUT)
    {
      event_t event;

      /* Wait for the next timeout, or a character. */
      gagt_event_wait_2 (evtype_CharInput, evtype_Timer, &event);
      if (event.type == evtype_CharInput)
        {
          /*
           * If suspend requested, stop the delay, and set the delay
           * suspension flag, and a note that the delay loop didn't complete.
           * Otherwise, reissue the character input request.
           */
          if (event.val1 == GAGT_DELAY_SUSPEND)
            {
              gagt_delays_suspended = TRUE;
              delay_completed = FALSE;
              break;
            }
          else
            glk_request_char_event (gagt_main_window);
        }
    }

  /* Cancel any pending character input, and timer events. */
  if (delay_completed)
    glk_cancel_char_event (gagt_main_window);
  glk_request_timer_events (0);

  /* Clear the waiting indicator. */
  gagt_status_in_delay (FALSE);

  gagt_debug ("agt_delay", "seconds=%d [%lu mS] -> %s", seconds, milliseconds,
              delay_completed ? "completed" : "canceled");
}


/*
 * gagt_delay_resume()
 *
 * Unsuspend delays.  This function should be called by agt_input() and
 * agt_getkey(), to re-enable delays when the interpreter next requests
 * user input.
 */
void
gagt_delay_resume (void)
{
  gagt_delays_suspended = FALSE;
}


/*
 * Per-line pause, in milliseconds, used to reveal the title screen one line
 * at a time, the way the original AGT runner does.  Kept short so the whole
 * title appears briskly; halved again in DELAY_SHORT mode.
 */
static const glui32 GAGT_TITLE_REVEAL_MS = 120;

/*
 * gagt_title_reveal_wanted()
 *
 * Return TRUE if the title screen should be revealed line by line.  This
 * requires the Spatterlight slow-draw/delays option (gli_sa_delays) to be
 * enabled, and delays that agt_delay() would show.
 */
static int
gagt_title_reveal_wanted (void)
{
  return gli_sa_delays && gagt_delays_enabled ();
}

static int gagt_title_wait (glui32 milliseconds);

/*
 * gagt_title_delay()
 *
 * Pause for GAGT_TITLE_REVEAL_MS between title lines.  The return value is
 * TRUE if the pause ran to completion, or FALSE if the user pressed a key
 * to skip it.
 */
static int
gagt_title_delay (void)
{
  return gagt_title_wait (GAGT_TITLE_REVEAL_MS);
}

/*
 * Saved copy of the title screen lines, kept while the title occupies the
 * grid window so it can be repainted on resize/redraw.
 */
static glui32 **gagt_title_lines = NULL;
static int *gagt_title_line_length = NULL;
static int gagt_title_line_count = 0;

/*
 * gagt_title_is_frame_char()
 *
 * Return TRUE for the box-drawing characters that make up a title's frame
 * and borders, so they can be drawn before the text inside.  AGT titles are
 * undifferentiated ASCII art -- frame and text live in the same lines -- so
 * we separate them heuristically: these characters (and spaces) are "frame",
 * everything else is "content".
 */
static int
gagt_title_is_frame_char (glui32 c)
{
  /*
   * ASCII art frame characters, as seen when CP 437 is rendered as plain
   * ASCII (for example in the headless build).
   */
  if (c == '#' || c == '|' || c == '+' || c == '-'
      || c == '=' || c == '/' || c == '\\')
    return TRUE;

  /*
   * The Unicode Box Drawing block (U+2500..U+257F) and Block Elements
   * block (U+2580..U+259F, which includes the light/medium/dark shade
   * characters used for borders).  agt_puts() maps the CP 437 box-drawing
   * and shade characters to these, so in the Glk build the title's frame is
   * built from them rather than ASCII art.
   */
  if (c >= 0x2500 && c <= 0x259F)
    return TRUE;

  return FALSE;
}

/*
 * gagt_title_line_is_blank()
 *
 * Return TRUE if a saved title line contains only spaces.
 */
static int
gagt_title_line_is_blank (int row)
{
  int i;

  for (i = 0; i < gagt_title_line_length[row]; i++)
    if (gagt_title_lines[row][i] != ' ')
      return FALSE;
  return TRUE;
}

/*
 * gagt_title_free()
 *
 * Release the saved title lines.
 */
static void
gagt_title_free (void)
{
  int row;

  for (row = 0; row < gagt_title_line_count; row++)
    free (gagt_title_lines[row]);
  free (gagt_title_lines);
  free (gagt_title_line_length);

  gagt_title_lines = NULL;
  gagt_title_line_length = NULL;
  gagt_title_line_count = 0;
}

/*
 * gagt_title_capture()
 *
 * Copy the buffered title box from the page buffer into the saved title
 * lines, trimming trailing blank lines, then empty the output buffers so
 * the title isn't also shown in the main window.
 */
static void
gagt_title_capture (void)
{
  gagt_lineref_t line;
  int count, row;

  count = 0;
  for (line = gagt_get_first_page_line (); line;
       line = gagt_get_next_page_line (line))
    count++;

  gagt_title_lines = gagt_malloc (count * sizeof (*gagt_title_lines));
  gagt_title_line_length =
      gagt_malloc (count * sizeof (*gagt_title_line_length));

  row = 0;
  for (line = gagt_get_first_page_line (); line;
       line = gagt_get_next_page_line (line))
    {
      int len = line->buffer.length;

      gagt_title_lines[row] = gagt_malloc ((len > 0 ? len : 1)
                                           * sizeof (glui32));
      memcpy (gagt_title_lines[row], line->buffer.data,
              len * sizeof (glui32));
      gagt_title_line_length[row] = len;
      row++;
    }
  gagt_title_line_count = row;

  /* Trim trailing blank lines so the grid is sized to the visible title. */
  while (gagt_title_line_count > 0
         && gagt_title_line_is_blank (gagt_title_line_count - 1))
    {
      gagt_title_line_count--;
      free (gagt_title_lines[gagt_title_line_count]);
    }

  /* The title is now saved, so discard it from the output buffers. */
  gagt_output_delete ();
}

/*
 * gagt_title_split_row()
 *
 * Find the row that ends the immediately-drawn header, so that the credits
 * below it can be revealed one at a time.  The original AGT runner draws the
 * box, the title, and the "Created by..." line at once, then prints the
 * credits incrementally; that "..." line is the conventional marker, so we
 * split on the first row whose text ends with "...".  Returns -1 if there is
 * no such row, in which case all interior text is revealed incrementally.
 */
static int
gagt_title_split_row (void)
{
  int row, i, dots, last;

  for (row = 0; row < gagt_title_line_count; row++)
    {
      /* Find the last non-frame, non-space character, counting a trailing
         run of dots as we go. */
      last = -1;
      dots = 0;
      for (i = 0; i < gagt_title_line_length[row]; i++)
        {
          glui32 c = gagt_title_lines[row][i];

          if (c == ' ' || gagt_title_is_frame_char (c))
            continue;
          last = i;
          dots = (c == '.') ? dots + 1 : 0;
        }

      if (last >= 0 && dots >= 3)
        return row;
    }

  return -1;
}

/*
 * gagt_title_paint()
 *
 * Draw the saved title into the grid window.  The frame, borders, and the
 * header text (down to and including the "Created by..." line) are drawn at
 * once; then the credit lines below are revealed one at a time, matching the
 * original AGT runner.  When animate is false the whole title is painted at
 * once, used to repaint on resize/redraw.  A keypress skips the remaining
 * pauses.
 */
void
gagt_title_paint (int animate)
{
  int row, i, suspended, split_row;

  /*
   * Rows up to and including split_row are drawn immediately (frame plus
   * header text); rows beyond it have their text revealed incrementally.
   * For a non-animated repaint, draw everything at once.
   */
  split_row = animate ? gagt_title_split_row () : gagt_title_line_count;

  glk_set_window (gagt_status_window);
  glk_window_clear (gagt_status_window);
  glk_set_style (style_Normal);

  suspended = FALSE;

  /*
   * Immediate pass: the box and borders everywhere, plus the header text on
   * rows up to and including split_row.  Interior cells below the header are
   * left blank for now.
   */
  for (row = 0; row < gagt_title_line_count; row++)
    {
      glk_window_move_cursor (gagt_status_window, 0, row);
      for (i = 0; i < gagt_title_line_length[row]; i++)
        {
          glui32 c = gagt_title_lines[row][i];

          if (gagt_title_is_frame_char (c)
              || (row <= split_row && c != ' '))
            glk_put_char_uni (c);
          else
            glk_put_char_uni (' ');
        }
    }

  /* Let the box and header appear before the credits start filling in. */
  if (animate && !suspended)
    suspended = !gagt_title_delay ();

  /* Incremental pass: reveal the credit text below the header, row by row. */
  for (row = split_row + 1; row < gagt_title_line_count; row++)
    {
      int drew_text = FALSE;

      for (i = 0; i < gagt_title_line_length[row]; i++)
        {
          glui32 c = gagt_title_lines[row][i];

          if (c != ' ' && !gagt_title_is_frame_char (c))
            {
              glk_window_move_cursor (gagt_status_window, i, row);
              glk_put_char_uni (c);
              drew_text = TRUE;
            }
        }

      if (animate && drew_text && !suspended)
        suspended = !gagt_title_delay ();
    }

  glk_set_window (gagt_main_window);
}

/*
 * The title of the 1997 re-release of Cosmoserve.  Its TTL file holds only
 * an empty box; the interpreter that came with the game, C_RUN.EXE, types
 * the title into it as if at a terminal, with a blinking underscore for a
 * cursor, and goes back to change "BBS-Addicted" into "BBS-Enslaved".
 *
 * These are that program's own steps, taken from its code: wait for the
 * given number of milliseconds (its Delay() arguments), then write the text
 * at a column and row counted from the top left corner of the box.  Each
 * step rewrites the whole of the line being typed.  read_ttl() has already
 * put the finished lines into the box, for when the typing isn't shown.
 */
typedef struct {
  int delay;          /* Milliseconds to wait before writing. */
  int column, row;    /* Where to write, relative to the box. */
  const char *text;
} gagt_title_step_t;

#include "os_glk_cosmos97.h"  /* GAGT_COSMOS97_TITLE */

/*
 * gagt_title_wait()
 *
 * Pause for the given number of milliseconds, halved in DELAY_SHORT mode.
 * Returns TRUE if the pause ran to completion, or FALSE if the user pressed
 * a key to skip it.
 */
static int
gagt_title_wait (glui32 milliseconds)
{
  event_t event;

  if (gagt_delay_mode == DELAY_SHORT)
    milliseconds /= 2;
  if (milliseconds == 0)
    return TRUE;

  glk_request_char_event (gagt_main_window);
  glk_request_timer_events (milliseconds);
  gagt_event_wait_2 (evtype_CharInput, evtype_Timer, &event);
  glk_request_timer_events (0);

  if (event.type == evtype_CharInput)
    return FALSE;

  glk_cancel_char_event (gagt_main_window);
  return TRUE;
}

/*
 * gagt_title_type()
 *
 * Draw the saved title into the grid window by replaying the steps of a
 * typed title.  The cells the steps write to are blanked first, then each
 * step is written both to the grid and to the saved lines, so that a repaint
 * shows the title as far as it has been typed.  A keypress skips the rest
 * of the typing and shows the finished title.
 */
static void
gagt_title_type (const gagt_title_step_t *steps, int count)
{
  int top, left, step, i, skipped;

  /* Find the top left corner of the box in the saved lines. */
  for (top = 0; top < gagt_title_line_count; top++)
    if (!gagt_title_line_is_blank (top))
      break;
  if (top == gagt_title_line_count)
    return;
  for (left = 0; gagt_title_lines[top][left] == ' '; left++)
    ;

  /* Take the typed text back out of the box, and draw what remains. */
  for (step = 0; step < count; step++)
    {
      int row = top + steps[step].row;

      for (i = 0; steps[step].text[i] != '\0'; i++)
        {
          int column = left + steps[step].column + i;

          if (row < gagt_title_line_count
              && column < gagt_title_line_length[row])
            gagt_title_lines[row][column] = ' ';
        }
    }
  gagt_title_paint (FALSE);

  skipped = FALSE;
  for (step = 0; step < count; step++)
    {
      int row = top + steps[step].row;

      if (!skipped)
        skipped = !gagt_title_wait (steps[step].delay);

      if (row >= gagt_title_line_count)
        continue;

      if (!skipped)
        {
          glk_set_window (gagt_status_window);
          glk_window_move_cursor (gagt_status_window,
                                  left + steps[step].column, row);
        }
      for (i = 0; steps[step].text[i] != '\0'; i++)
        {
          int column = left + steps[step].column + i;

          if (column >= gagt_title_line_length[row])
            break;
          gagt_title_lines[row][column] = (unsigned char) steps[step].text[i];
          if (!skipped)
            glk_put_char (steps[step].text[i]);
        }
      if (!skipped)
        glk_set_window (gagt_main_window);
    }

  if (skipped)
    gagt_title_paint (FALSE);
}

/*
 * gagt_title_reveal_grid()
 *
 * Show the just-built title box in the status grid window: grow the grid to
 * the title's height, then draw it frame-first and fill in the text, or type
 * it in if it is a title the original interpreter typed.  The
 * grid is collapsed back to the normal status line later, by agt_clrscr(),
 * when the title is dismissed.
 */
static void
gagt_title_reveal_grid (void)
{
  gagt_title_capture ();

  if (gagt_title_line_count == 0)
    {
      gagt_title_free ();
      return;
    }

  gagt_title_in_grid = TRUE;

  /* Grow the status grid to hold the whole title. */
  glk_window_set_arrangement (glk_window_get_parent (gagt_status_window),
                              winmethod_Above | winmethod_Fixed,
                              gagt_title_line_count, NULL);

  gagt_title_animating = TRUE;
  if (title_anim == TITLE_COSMOS97)
    gagt_title_type (GAGT_COSMOS97_TITLE,
                     sizeof (GAGT_COSMOS97_TITLE)
                     / sizeof (GAGT_COSMOS97_TITLE[0]));
  else
    gagt_title_paint (TRUE);
  gagt_title_animating = FALSE;
}

/*
 * gagt_title_collapse()
 *
 * Dismiss a title shown in the grid: discard the saved lines, shrink the
 * grid back to the normal status line height, and restore the status line.
 */
void
gagt_title_collapse (void)
{
  gagt_title_in_grid = FALSE;
  gagt_title_free ();

  glk_window_clear (gagt_status_window);
  glk_window_set_arrangement (glk_window_get_parent (gagt_status_window),
                              winmethod_Above | winmethod_Fixed,
                              gagt_extended_status_enabled ? 2 : 1, NULL);

  gagt_status_redraw ();
}


/*---------------------------------------------------------------------*/
/*  Glk port box drawing functions                                     */
/*---------------------------------------------------------------------*/

/* Saved details of any current box dimensions and flags. */
static unsigned long gagt_box_flags = 0;
static int gagt_box_busy = FALSE,
           gagt_box_width = 0,
           gagt_box_height = 0,
           gagt_box_startx = 0;


/*
 * gagt_box_rule()
 * gagt_box_position()
 *
 * Draw a line at the top or bottom of a box, and position the cursor
 * with a box indent.
 */
static void
gagt_box_rule (int width)
{
  char *ruler;

  /* Write a +--...--+ ruler to delimit a box. */
  ruler = gagt_malloc (width + 2 + 1);
  memset (ruler + 1, '-', width);
  ruler[0] = ruler[width + 1] = '+';
  ruler[width + 2] = '\0';
  agt_puts (ruler);
  free (ruler);
}

static void
gagt_box_position (int indent)
{
  char *spaces;

  /* Write a newline before the indent. */
  agt_newline ();

  /* Write the indent to the start of box text. */
  spaces = gagt_malloc (indent + 1);
  memset (spaces, ' ', indent);
  spaces[indent] = '\0';
  agt_puts (spaces);
  free (spaces);
}


/*
 * agt_makebox()
 * agt_qnewline()
 * agt_endbox()
 *
 * Start a box of given width, height, and with given flags.  Write a new
 * line in the box.  And end the box.
 */
void
agt_makebox (int width, int height, unsigned long flags)
{
  assert (!gagt_box_busy);

  gagt_box_busy = TRUE;
  gagt_box_flags = flags;
  gagt_box_width = width;
  gagt_box_height = height;

  /* If no centering requested, set the indent to zero. */
  if (gagt_box_flags & TB_NOCENT)
    gagt_box_startx = 0;
  else
    {
      int centering_width;

      /*
       * Calculate the indent for centering, adding 4 characters for borders.
       * Here, since screen_width is artificial, we'll center off status_width
       * if it is less than screen width, otherwise we'll center by using
       * screen_width.  The reason for shrinking to screen_width is that if
       * we don't, we could drive curr_x to beyond screen_width with our box
       * indentations, and that confuses AGiliTy.
       */
      if (status_width < screen_width)
        centering_width = status_width;
      else
        centering_width = screen_width;
      if (gagt_box_flags & TB_BORDER)
        gagt_box_startx = (centering_width - gagt_box_width - 4) / 2;
      else
        gagt_box_startx = (centering_width - gagt_box_width) / 2;

      /* If the box turns out wider than the window, abandon centering. */
      if (gagt_box_startx < 0)
        gagt_box_startx = 0;
    }

  /*
   * When in a box, we'll coerce fixed width font by setting it in the AGT
   * font attributes.  This ensures that the box displays as accurately as
   * we're able to achieve.
   */
  gagt_coerce_fixed_font (TRUE);

  /* Position the cursor for the box, and if bordered, write the rule. */
  gagt_box_position (gagt_box_startx);
  if (gagt_box_flags & TB_BORDER)
    {
      gagt_box_rule (gagt_box_width + 2);
      gagt_box_position (gagt_box_startx);
      agt_puts ("| ");
    }

  gagt_debug ("agt_makebox", "width=%d, height=%d, flags=0x%lx",
              width, height, flags);
}

void
agt_qnewline (void)
{
  assert (gagt_box_busy);

  /* Write box characters for the current and next line. */
  if (gagt_box_flags & TB_BORDER)
    {
      agt_puts (" |");
      gagt_box_position (gagt_box_startx);
      agt_puts ("| ");
    }
  else
    gagt_box_position (gagt_box_startx);

  gagt_debug ("agt_qnewline", "");
}

void
agt_endbox (void)
{
  assert (gagt_box_busy);

  /* Finish off the current box. */
  if (gagt_box_flags & TB_BORDER)
    {
      agt_puts (" |");
      gagt_box_position (gagt_box_startx);
      gagt_box_rule (gagt_box_width + 2);
    }
  agt_newline ();

  /* An extra newline here improves the appearance. */
  agt_newline ();

  /* Back to allowing proportional font output again. */
  gagt_coerce_fixed_font (FALSE);

  /*
   * For the title box, show it in the status grid window, drawing the frame
   * and borders first and then filling in the text inside, matching the
   * original AGT runner.  This needs a status window to draw into; without
   * one we just leave the title for the normal deferred flush.
   */
  if ((gagt_box_flags & TB_TTL) && gagt_status_window
      && gagt_title_reveal_wanted ())
    gagt_title_reveal_grid ();

  gagt_box_busy = FALSE;
  gagt_box_flags = gagt_box_width = gagt_box_startx = 0;

  gagt_debug ("agt_endbox", "");
}
