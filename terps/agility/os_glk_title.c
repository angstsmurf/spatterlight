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
 * os_glk_title.c -- The title screens: saved and repainted in the status
 * grid, typed in or exploded there as the games' own runners did
 * (agt_titlebox).
 */

#include "os_glk_internal.h"


/*
 * gagt_title_shown_live()
 *
 * Return TRUE if a title the original runner animated should be animated
 * here too.  This requires the Spatterlight slow-draw/delays option
 * (gli_sa_delays) to be enabled, and delays that agt_delay() would show.
 * Titles the runner simply printed are left to the normal output, in the
 * main window, whatever this says.
 */
static int
gagt_title_shown_live (void)
{
  return gli_sa_delays && gagt_delays_enabled ();
}

/*
 * The title shown in the status grid window.
 *
 * lines, line_length and line_count are a saved copy of the title screen,
 * kept while the title occupies the grid so it can be repainted on resize
 * and redraw.  The box fields say where in those lines the box of a boxed
 * title (agt_titlebox()) is, so that it and its shadow can be painted in
 * their colours: the box's top left corner and its size, counting the
 * frame but not the shadow.  While in_grid is set, the title "owns" the
 * grid and the normal status line is suppressed; animating is set while it
 * is being drawn frame by frame, when a redraw must leave it alone.
 */
static struct {
  glui32 **lines;
  int *line_length;
  int line_count;

  int boxed;
  int box_left, box_top, box_width, box_height;
  glui32 box_fg, box_bg;

  int in_grid;
  int animating;
} gagt_title = { NULL, NULL, 0, FALSE, 0, 0, 0, 0, 0, 0, FALSE, FALSE };


/*
 * gagt_title_owns_grid()
 * gagt_title_is_animating()
 *
 * Whether the title occupies the status grid, and whether it is being
 * animated there.
 */
int
gagt_title_owns_grid (void)
{
  return gagt_title.in_grid;
}

int
gagt_title_is_animating (void)
{
  return gagt_title.animating;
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

  for (i = 0; i < gagt_title.line_length[row]; i++)
    if (gagt_title.lines[row][i] != ' ')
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

  for (row = 0; row < gagt_title.line_count; row++)
    free (gagt_title.lines[row]);
  free (gagt_title.lines);
  free (gagt_title.line_length);

  gagt_title.lines = NULL;
  gagt_title.line_length = NULL;
  gagt_title.line_count = 0;
  gagt_title.boxed = FALSE;
}

/*
 * gagt_title_alloc()
 *
 * Allocate the arrays for a saved title of count lines; the lines
 * themselves are allocated by the caller.
 */
static void
gagt_title_alloc (int count)
{
  gagt_title.lines = gagt_malloc (count * sizeof (*gagt_title.lines));
  gagt_title.line_length =
      gagt_malloc (count * sizeof (*gagt_title.line_length));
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

  gagt_title_alloc (count);

  row = 0;
  for (line = gagt_get_first_page_line (); line;
       line = gagt_get_next_page_line (line))
    {
      int len = line->buffer.length;

      gagt_title.lines[row] = gagt_malloc ((len > 0 ? len : 1)
                                           * sizeof (glui32));
      memcpy (gagt_title.lines[row], line->buffer.data,
              len * sizeof (glui32));
      gagt_title.line_length[row] = len;
      row++;
    }
  gagt_title.line_count = row;

  /* Trim trailing blank lines so the grid is sized to the visible title. */
  while (gagt_title.line_count > 0
         && gagt_title_line_is_blank (gagt_title.line_count - 1))
    {
      gagt_title.line_count--;
      free (gagt_title.lines[gagt_title.line_count]);
    }

  /* The title is now saved, so discard it from the output buffers. */
  gagt_output_delete ();
}

/*
 * The parts of a boxed title, for gagt_title_colour(): outside the box,
 * the box itself, and its shadow.
 */
enum { GAGT_TITLE_PLAIN, GAGT_TITLE_BOX, GAGT_TITLE_SHADOW };

/*
 * The shadow is light grey in the original, on a screen that is black
 * outside the box; here the window's own background shows through.
 */
static const glui32 GAGT_TITLE_SHADOW_COLOUR = 0xAAAAAA;

/*
 * gagt_title_part()
 *
 * Return which part of a boxed title the cell at row, column is in.
 */
static int
gagt_title_part (int row, int column)
{
  int right, bottom;

  if (!gagt_title.boxed)
    return GAGT_TITLE_PLAIN;

  right = gagt_title.box_left + gagt_title.box_width - 1;
  bottom = gagt_title.box_top + gagt_title.box_height - 1;

  if (row >= gagt_title.box_top && row <= bottom
      && column >= gagt_title.box_left && column <= right)
    return GAGT_TITLE_BOX;
  if (column == right + 1 && row > gagt_title.box_top && row <= bottom)
    return GAGT_TITLE_SHADOW;
  if (row == bottom + 1 && column > gagt_title.box_left && column <= right + 1)
    return GAGT_TITLE_SHADOW;
  return GAGT_TITLE_PLAIN;
}

/*
 * gagt_title_colour()
 *
 * Set the colours of a part of a boxed title for the grid output that
 * follows.
 */
static void
gagt_title_colour (int part)
{
  glui32 fg, bg;

  switch (part)
    {
    case GAGT_TITLE_BOX:
      gagt_host_title_colour (gagt_title.box_fg, gagt_title.box_bg);
      break;
    case GAGT_TITLE_SHADOW:
      gagt_colour_title (GAGT_TITLE_SHADOW_COLOUR, &fg, &bg);
      gagt_host_title_colour (fg, bg);
      break;
    default:
      gagt_colour_title (0, &fg, &bg);
      gagt_host_title_colour (fg, bg);
      break;
    }
  gagt_colour_forget ();
}

/*
 * gagt_title_paint()
 *
 * Draw the saved title into the grid window, all at once: at the end of
 * its animation, and to repaint it on resize/redraw.
 */
void
gagt_title_paint (void)
{
  int row, i, part;

  gagt_colour_clear (gagt_status_window, FALSE);
  glk_set_window (gagt_status_window);
  glk_set_style (style_Normal);

  for (row = 0; row < gagt_title.line_count; row++)
    {
      part = GAGT_TITLE_PLAIN;
      glk_window_move_cursor (gagt_status_window, 0, row);
      for (i = 0; i < gagt_title.line_length[row]; i++)
        {
          int here = gagt_title_part (row, i);

          if (here != part)
            {
              gagt_title_colour (here);
              part = here;
            }
          glk_put_char_uni (gagt_title.lines[row][i]);
        }
      if (part != GAGT_TITLE_PLAIN)
        gagt_title_colour (GAGT_TITLE_PLAIN);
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
 * Pause for the given number of milliseconds.  Unlike the game's own
 * delays, a title's are not halved in DELAY_SHORT mode, so that it is shown
 * at the speed of the original interpreter.  Returns TRUE if the pause ran
 * to completion, or FALSE if the user pressed a key to skip it.
 */
static int
gagt_title_wait (glui32 milliseconds)
{
  event_t event;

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
  for (top = 0; top < gagt_title.line_count; top++)
    if (!gagt_title_line_is_blank (top))
      break;
  if (top == gagt_title.line_count)
    return;
  for (left = 0; gagt_title.lines[top][left] == ' '; left++)
    ;

  /* Take the typed text back out of the box, and draw what remains. */
  for (step = 0; step < count; step++)
    {
      int row = top + steps[step].row;

      for (i = 0; steps[step].text[i] != '\0'; i++)
        {
          int column = left + steps[step].column + i;

          if (row < gagt_title.line_count
              && column < gagt_title.line_length[row])
            gagt_title.lines[row][column] = ' ';
        }
    }
  gagt_title_paint ();

  skipped = FALSE;
  for (step = 0; step < count; step++)
    {
      int row = top + steps[step].row;

      if (!skipped)
        skipped = !gagt_title_wait (steps[step].delay);

      if (row >= gagt_title.line_count)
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

          if (column >= gagt_title.line_length[row])
            break;
          gagt_title.lines[row][column] = (unsigned char) steps[step].text[i];
          if (!skipped)
            glk_put_char (steps[step].text[i]);
        }
      if (!skipped)
        glk_set_window (gagt_main_window);
    }

  if (skipped)
    gagt_title_paint ();
}

/*
 * gagt_title_show_grid()
 *
 * Grow the status grid to the saved title's height and take it over for
 * the title.  The grid is collapsed back to the normal status line later,
 * by agt_clrscr(), when the title is dismissed.
 */
static void
gagt_title_show_grid (void)
{
  gagt_title.in_grid = TRUE;
  gagt_status_set_height (gagt_title.line_count);
}

/*
 * The interpreters of Shades of Gray, RUN.EXE of 1993 and S_RUN.EXE of
 * 1997, show the title box with "Created by..." and nothing under it, then
 * print the authors' names into it one at a time, 1.25 seconds apart.
 */
static const glui32 GAGT_TITLE_CREDIT_MS = 1250;

/*
 * gagt_title_animate()
 *
 * Run an animation of the title in the grid, with redraws told to leave
 * the grid alone until it is done.
 */
static void
gagt_title_animate (void (*animation) (void))
{
  gagt_title.animating = TRUE;
  animation ();
  gagt_title.animating = FALSE;
}

/*
 * gagt_title_type_credits()
 *
 * The animation of gagt_title_type_grid(): Cosmoserve 97's title, or the
 * game's credits, typed in.
 */
static void
gagt_title_type_credits (void)
{
  gagt_title_step_t credits[MAX_TITLE_CREDITS];
  int i;

  if (title_anim == TITLE_COSMOS97)
    gagt_title_type (GAGT_COSMOS97_TITLE,
                     sizeof (GAGT_COSMOS97_TITLE)
                     / sizeof (GAGT_COSMOS97_TITLE[0]));
  else
    {
      for (i = 0; i < title_credits; i++)
        {
          credits[i].delay = GAGT_TITLE_CREDIT_MS;
          credits[i].column = title_credit[i].col;
          credits[i].row = title_credit[i].row;
          credits[i].text = title_credit[i].text;
        }
      gagt_title_type (credits, title_credits);
    }
}

/*
 * gagt_title_type_grid()
 *
 * Show the just-built title box in the status grid window, and fill it in
 * as the game's own interpreter did: type the title of Cosmoserve 97, or
 * print the names of the authors of Shades of Gray (title_credit[]).
 */
static void
gagt_title_type_grid (void)
{
  gagt_title_capture ();

  if (gagt_title.line_count == 0)
    {
      gagt_title_free ();
      return;
    }

  gagt_title_show_grid ();
  gagt_title_animate (gagt_title_type_credits);
}

/*
 * gagt_title_box_closed()
 *
 * Called by agt_endbox() for a title box.  The titles of Cosmoserve 97 and
 * Shades of Gray are filled in, in the status grid window, as their
 * interpreters did.  Other titles in a box were printed all at once (or
 * come here only when agt_titlebox() leaves them), so they are left for
 * the normal deferred flush.
 */
void
gagt_title_box_closed (void)
{
  if (title_anim != TITLE_STILL
      && gagt_status_window && gagt_title_shown_live ())
    gagt_title_type_grid ();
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
  gagt_title.in_grid = FALSE;
  gagt_title_free ();

  gagt_colour_clear (gagt_status_window, TRUE);
  glk_set_window (gagt_main_window);
  gagt_status_set_height (gagt_status_normal_height ());

  gagt_status_redraw ();
}


/*---------------------------------------------------------------------*/
/*  Glk port boxed title, as RUNF and MRUN draw it                     */
/*---------------------------------------------------------------------*/

/*
 * The runners of AGT 1.5F (RUNF, 1991) and of the Master's Edition (MRUN)
 * show the title in a box of their own: double rule top and bottom, single
 * at the sides, with a shadow below and to the right.  They draw the empty
 * frame growing out from the middle of the screen, two columns a side at a
 * time, about every 40 milliseconds, and then the text and shadow all at
 * once.  The classic runners (RUN, 1.35 to 1.7) print the title lines as
 * they are, with no animation; AGiliTy's own box (textbox()) shows those.
 *
 * The box is nine columns wider than the title's longest line, each line
 * centred in it as it stands (its own leading and trailing spaces count);
 * above the text is a blank row, and another for the COLORS line if the
 * title has one, and below it one more, after the lines of the file but the
 * last (read_ttl() and title_tail).  On the 80 column screen the box starts
 * (79 - width) / 2 columns in, and a row down if it is at most 12 rows tall.
 */
static const glui32 GAGT_TITLE_FRAME_MS = 40;

/* The box's frame, in the PC's code page 437 line drawing, and shadow. */
enum {
  GAGT_FRAME_TOP_LEFT = 0x2552,      /* CP437 0xD5 */
  GAGT_FRAME_TOP_RIGHT = 0x2555,     /* CP437 0xB8 */
  GAGT_FRAME_BOTTOM_LEFT = 0x2558,   /* CP437 0xD4 */
  GAGT_FRAME_BOTTOM_RIGHT = 0x255B,  /* CP437 0xBE */
  GAGT_FRAME_HORIZONTAL = 0x2550,    /* CP437 0xCD */
  GAGT_FRAME_VERTICAL = 0x2502,      /* CP437 0xB3 */
  GAGT_SHADOW_BOTTOM = 0x2580,       /* CP437 0xDF, upper half block */
  GAGT_SHADOW_RIGHT = 0x2588         /* CP437 0xDB, full block */
};

/*
 * The text colours of the PC: the COLORS line names them, and the box is in
 * its fourth (text) and fifth (background, one of the first eight) colours.
 * Without a COLORS line, the box is yellow on red.
 */
static const struct {
  const char *name;
  glui32 rgb;
} GAGT_TITLE_COLOURS[] = {
  {"BLACK", 0x000000}, {"BLUE", 0x0000AA}, {"GREEN", 0x00AA00},
  {"CYAN", 0x00AAAA}, {"RED", 0xAA0000}, {"MAGENTA", 0xAA00AA},
  {"BROWN", 0xAA5500}, {"LIGHTGRAY", 0xAAAAAA}, {"DARKGRAY", 0x555555},
  {"LIGHTBLUE", 0x5555FF}, {"LIGHTGREEN", 0x55FF55},
  {"LIGHTCYAN", 0x55FFFF}, {"LIGHTRED", 0xFF5555},
  {"LIGHTMAGENTA", 0xFF55FF}, {"YELLOW", 0xFFFF55}, {"WHITE", 0xFFFFFF}
};
enum { GAGT_TITLE_RED = 4, GAGT_TITLE_YELLOW = 14 };

/*
 * gagt_title_box_colours()
 *
 * Set the box's colours from the title's COLORS line, if it has one.  Like
 * the runners, stop at the first word that isn't a colour, keeping the
 * colours set so far.
 */
static void
gagt_title_box_colours (const char *colors)
{
  int fg = GAGT_TITLE_YELLOW, bg = GAGT_TITLE_RED, field;
  const char *word;

  for (field = 0, word = colors; field <= 5 && word; field++)
    {
      int length, colour = -1, i;

      while (*word == ' ' || *word == '\t')
        word++;
      for (length = 0; word[length] && word[length] != ' '
           && word[length] != '\t'; length++)
        ;
      if (length == 0)
        break;

      /* The first word is COLORS itself. */
      if (field > 0)
        {
          for (i = 0; i < (int) (sizeof (GAGT_TITLE_COLOURS)
                                 / sizeof (GAGT_TITLE_COLOURS[0])); i++)
            if ((int) strlen (GAGT_TITLE_COLOURS[i].name) == length
                && strncasecmp (word, GAGT_TITLE_COLOURS[i].name,
                                length) == 0)
              colour = i;
          if (colour < 0)
            break;
          if (field == 4)
            fg = colour;
          else if (field == 5)
            bg = colour % 8;
        }
      word += length;
    }

  gagt_title.box_fg = GAGT_TITLE_COLOURS[fg].rgb;
  gagt_title.box_bg = GAGT_TITLE_COLOURS[bg].rgb;
}

/*
 * gagt_title_text_length()
 *
 * Return the length of a title line as shown, leaving out AGT format codes.
 */
static int
gagt_title_text_length (const char *line)
{
  int length = 0;

  for (; *line; line++)
    if ((unsigned char) *line != FORMAT_CODE)
      length++;
  return length;
}

/*
 * gagt_title_put_line()
 *
 * Put a title line into the saved line at row, starting at column.
 */
static void
gagt_title_put_line (int row, int column, const char *line)
{
  unsigned char *text;
  glui32 *unicode;
  int i, length;

  text = gagt_malloc (strlen (line) + 1);
  for (length = 0; *line; line++)
    if ((unsigned char) *line != FORMAT_CODE)
      text[length++] = *line;
  text[length] = '\0';

  unicode = gagt_malloc ((length + 1) * sizeof (glui32));
  gagt_cp_to_uni (text, unicode);
  for (i = 0; i < length && column + i < gagt_title.line_length[row]; i++)
    gagt_title.lines[row][column + i] = unicode[i];

  free (unicode);
  free (text);
}

/*
 * gagt_title_frame_char()
 *
 * The character at a column and row of an empty frame with the given
 * corners (inclusive).
 */
static glui32
gagt_title_frame_char (int column, int row,
                       int left, int top, int right, int bottom)
{
  if (row == top)
    return column == left ? GAGT_FRAME_TOP_LEFT
           : column == right ? GAGT_FRAME_TOP_RIGHT : GAGT_FRAME_HORIZONTAL;
  if (row == bottom)
    return column == left ? GAGT_FRAME_BOTTOM_LEFT
           : column == right ? GAGT_FRAME_BOTTOM_RIGHT : GAGT_FRAME_HORIZONTAL;
  return (column == left || column == right) ? GAGT_FRAME_VERTICAL : ' ';
}

/*
 * gagt_title_draw_frame()
 *
 * Draw an empty frame in the box's colours into the grid, at the given
 * columns and rows (inclusive).
 */
static void
gagt_title_draw_frame (int left, int top, int right, int bottom)
{
  int row, column;

  glk_set_window (gagt_status_window);
  gagt_title_colour (GAGT_TITLE_BOX);
  for (row = top; row <= bottom; row++)
    {
      glk_window_move_cursor (gagt_status_window, left, row);
      for (column = left; column <= right; column++)
        glk_put_char_uni (gagt_title_frame_char (column, row,
                                                 left, top, right, bottom));
    }
  gagt_title_colour (GAGT_TITLE_PLAIN);
  glk_set_window (gagt_main_window);
}

/*
 * gagt_title_explode()
 *
 * Grow the box's empty frame out from its middle, then paint the finished
 * title.  A keypress skips to the finished title.
 */
static void
gagt_title_explode (void)
{
  int left = gagt_title.box_left, top = gagt_title.box_top,
      right = left + gagt_title.box_width - 1,
      bottom = top + gagt_title.box_height - 1,
      half = (gagt_title.box_width - 2) / 2,
      rise = (gagt_title.box_height - 2) / 2,
      frames, frame;

  /* The first frame is two or three columns wide, the last the full box. */
  frames = (half + 1) / 2 + 1;

  gagt_colour_clear (gagt_status_window, FALSE);
  glk_set_window (gagt_main_window);

  for (frame = 0; frame < frames; frame++)
    {
      /* Rows grow in step, to reach the full height with the last frame. */
      int grown = frames > 1 ? (2 * frame * rise + frames - 1)
                               / (2 * (frames - 1)) : rise;

      int frame_left = left + half - 2 * frame,
          frame_right = right - half + 2 * frame;

      gagt_title_draw_frame (frame_left > left ? frame_left : left,
                             top + rise - grown,
                             frame_right < right ? frame_right : right,
                             bottom - rise + grown);
      if (frame < frames - 1 && !gagt_title_wait (GAGT_TITLE_FRAME_MS))
        break;
    }

  gagt_title_paint ();
}

/*
 * agt_titlebox()
 *
 * Show the title as RUNF and MRUN do, in the status grid window, from the
 * lines of the title file (the first may be COLORS).  tail is read_ttl()'s
 * title_tail: the number of blank lines to show after the lines, or -1 to
 * leave out the last of them.  Returns FALSE, leaving the title to
 * textbox(), if animation is off or the box won't fit in the grid.
 */
rbool
agt_titlebox (char *title[], int tail)
{
  glui32 grid_width;
  int colors, first, last, above, maxlen, width, height, top, left, rows,
      row, i;

  if (!gagt_status_window || !gagt_title_shown_live ())
    return FALSE;

  colors = title[0] != NULL && strncasecmp (title[0], "COLORS", 6) == 0;
  first = colors ? 1 : 0;
  above = colors ? 2 : 1;       /* blank rows above the text */
  for (last = first; title[last] != NULL; last++)
    ;
  if (tail < 0)
    {
      if (last > first)
        last--;
      tail = 0;
    }

  maxlen = 0;
  for (i = first; i < last; i++)
    if (gagt_title_text_length (title[i]) > maxlen)
      maxlen = gagt_title_text_length (title[i]);

  width = maxlen + 9;
  height = 2 + above + (last - first) + tail + 1;
  glk_window_get_size (gagt_status_window, &grid_width, NULL);
  if ((glui32) width + 1 > grid_width)
    return FALSE;

  left = ((int) grid_width - 1 - width) / 2;
  top = height <= 12 ? 1 : 0;
  rows = top + height + 1;

  /* Build the finished title: box, text and shadow. */
  gagt_title_alloc (rows);
  for (row = 0; row < rows; row++)
    {
      int length = left + width + 1;

      gagt_title.lines[row] = gagt_malloc (length * sizeof (glui32));
      for (i = 0; i < length; i++)
        gagt_title.lines[row][i] = ' ';
      gagt_title.line_length[row] = length;
    }
  gagt_title.line_count = rows;

  for (row = top; row < top + height; row++)
    {
      for (i = left; i < left + width; i++)
        gagt_title.lines[row][i] =
            gagt_title_frame_char (i, row, left, top,
                                   left + width - 1, top + height - 1);
      if (row > top)
        gagt_title.lines[row][left + width] = GAGT_SHADOW_RIGHT;
    }
  for (i = left + 1; i <= left + width; i++)
    gagt_title.lines[top + height][i] = GAGT_SHADOW_BOTTOM;

  for (i = first; i < last; i++)
    gagt_title_put_line (top + 1 + above + i - first,
                         left + 1 + (width - 2
                                     - gagt_title_text_length (title[i])) / 2,
                         title[i]);

  gagt_title.boxed = TRUE;
  gagt_title.box_left = left;
  gagt_title.box_top = top;
  gagt_title.box_width = width;
  gagt_title.box_height = height;
  gagt_title_box_colours (colors ? title[0] : "");

  gagt_title_show_grid ();
  gagt_title_animate (gagt_title_explode);
  return TRUE;
}
