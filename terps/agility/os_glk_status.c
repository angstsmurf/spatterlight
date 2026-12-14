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
 * os_glk_status.c -- The status line: buffering what the interpreter prints there, and
 * showing it in the status window or, without one, in the main window.
 */

#include "os_glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port status line functions                                     */
/*---------------------------------------------------------------------*/

/*
 * Buffered copy of the latest status line passed in by the interpreter.
 * Buffering it means it's readily available to print for Glk libraries
 * that don't support separate windows.  We also need a copy of the last
 * status buffer printed for non-windowing Glk libraries, for comparison.
 */
static glui32 *gagt_status_buffer = NULL,
            *gagt_status_buffer_printed = NULL;

/*
 * Indication that we are in mid-delay.  The delay is silent, and can look
 * kind of confusing, so to try to make it less so, we'll have the status
 * window show something about it.
 */
static int gagt_inside_delay = FALSE;


/*
 * agt_statline()
 *
 * This function is called from our call to print_statline().  Here we'll
 * convert the string and buffer in an allocated area for later use.
 */
void
agt_statline (const char *cp_string)
{
  assert (cp_string);

  free (gagt_status_buffer);
  gagt_status_buffer = gagt_malloc ((strlen (cp_string) + 1) * sizeof(glui32));
  gagt_cp_to_uni ((const unsigned char *)cp_string, (glui32 *)gagt_status_buffer);

  gagt_debug ("agt_statline", "string='%s'", cp_string);
}


/*
 * gagt_status_normal_height()
 * gagt_status_set_height()
 *
 * The status grid's height outside the title screen: two lines with the
 * extended status display, one without.  gagt_status_set_height() fixes the
 * grid at the given number of rows; it does nothing without a status window.
 */
glui32
gagt_status_normal_height (void)
{
  return gagt_extended_status_enabled ? 2 : 1;
}

void
gagt_status_set_height (glui32 rows)
{
  if (gagt_status_window)
    glk_window_set_arrangement (glk_window_get_parent (gagt_status_window),
                                winmethod_Above | winmethod_Fixed,
                                rows, NULL);
}


/*
 * gagt_status_blank_row()
 *
 * Fill a status row with reverse-video spaces, leaving the cursor at its
 * start and the status window current.
 */
static void
gagt_status_blank_row (glui32 width, glui32 row)
{
  glui32 index;

  glk_window_move_cursor (gagt_status_window, 0, row);
  glk_set_window (gagt_status_window);
  if (gagt_colours_enabled)
    {
      /* The status line's own colours, not reversed. */
      glk_set_style (style_Normal);
      gagt_colour_status ();
    }
  else
    glk_set_style (style_User1);
  for (index = 0; index < width; index++)
    glk_put_char (' ');
  glk_window_move_cursor (gagt_status_window, 0, row);
}


/*
 * gagt_status_update_extended()
 *
 * Helper for gagt_status_update() and gagt_status_in_delay().  This function
 * displays the second line of any extended status display, giving a list of
 * exits from the compass rose, and if in an AGT delay, a waiting indicator.
 */
static void
gagt_status_update_extended (void)
{
  glui32 width, height;
  assert (gagt_status_window);

  glk_window_get_size (gagt_status_window, &width, &height);
  if (height > 1)
    {
      static const char waiting[] = "Waiting... ";
      int exit;

      /* Clear the second status line only. */
      gagt_status_blank_row (width, 1);

      /*
       * Check bits in the compass rose, and print out exit names from
       * the exitname[] array.
       */
      glk_put_string ("  Exits: ");
      for (exit = 0; exit < (int) (sizeof (exitname) / sizeof (exitname[0])); exit++)
        {
          if (compass_rose & (1 << exit))
            {
              glk_put_string ((char *) exitname[exit]);
              glk_put_char (' ');
            }
        }

      /* If the delay flag is set, print a waiting indicator at the right. */
      if (gagt_inside_delay)
        {
          glk_window_move_cursor (gagt_status_window,
                                  width - strlen (waiting), 1);
          glk_put_string ((char *) waiting);
        }

      glk_set_window (gagt_main_window);
    }
}

static glsi32 strcmp_uni(const glui32 *s1, const glui32 *s2)
{
  /* Compares the terminators too, so "ABC" and "ABCD" differ. */
  for (; *s1 == *s2; s1++, s2++)
    if (*s1 == 0)
      return 0;
  return *s1 > *s2 ? 1 : -1;
}


/*
 * gagt_status_update()
 *
 *
 * This function calls print_statline() to prompt the interpreter into calling
 * our agt_statline(), then if we have a status window, displays the status
 * string, and calls gagt_status_update_extended() if necessary to handle the
 * second status line.  If we don't see a call to our agt_statline, we output
 * a default status string.
 */
static void
gagt_status_update (void)
{
  glui32 width, height;
  assert (gagt_status_window);

  /* While the title screen owns the grid window, leave it untouched. */
  if (gagt_title_owns_grid ())
    return;

  glk_window_get_size (gagt_status_window, &width, &height);
  if (height > 0)
    {
      gagt_colour_clear (gagt_status_window, TRUE);
      gagt_status_blank_row (width, 0);

      /* Call print_statline() to refresh status line buffer contents. */
      print_statline ();

      /* See if we have a buffered status line available. */
      if (gagt_status_buffer)
        {
          glui32 print_width;

          /*
           * Print the basic buffered status string, truncating to the
           * current status window width if necessary, then try adding a
           * second line if extended status enabled.
           */
          print_width = width < gagt_strlen_uni (gagt_status_buffer)
                        ? width : gagt_strlen_uni (gagt_status_buffer);
          glk_put_buffer_uni (gagt_status_buffer, print_width);

          if (gagt_extended_status_enabled)
            gagt_status_update_extended ();
        }
      else
        {
          /*
           * We don't (yet) have a status line.  Perhaps we're at the
           * very start of a game.  Print a standard message.
           */
          glk_put_string ("Glk AGiliTy version 1.1.2");
        }

      glk_set_window (gagt_main_window);
    }
}


/*
 * gagt_status_print()
 *
 * Print the current contents of the completed status line buffer out in the
 * main window, if it has changed since the last call.  This is for non-
 * windowing Glk libraries.
 *
 * Like gagt_status_update(), this function calls print_statline() to prompt
 * the interpreter into calling our agt_statline(), then if we have a new
 * status line, it prints it.
 */
static void
gagt_status_print (void)
{
  /* Call print_statline() to refresh status line buffer contents. */
  print_statline ();

  /*
   * Do no more if there is no status line to print, or if the status
   * line hasn't changed since last printed.
   */
  if (!gagt_status_buffer
      || (gagt_status_buffer_printed
          && strcmp_uni (gagt_status_buffer, gagt_status_buffer_printed) == 0))
    return;

  /* Set fixed width font to try to preserve status line formatting. */
  glk_set_style (style_Preformatted);

  /*
   * Bracket, and output the status line buffer.  We don't need to put any
   * spacing after the opening bracket or before the closing one, because
   * AGiliTy puts leading/trailing spaces on its status lines.
   */
  glk_put_string ("[");
  glk_put_string_uni (gagt_status_buffer);
  glk_put_string ("]\n");

  /* Save the details of the printed status buffer. */
  free (gagt_status_buffer_printed);
  glui32 length = (gagt_strlen_uni (gagt_status_buffer) + 1) * sizeof(glui32);
  gagt_status_buffer_printed = gagt_malloc (length);
  memcpy(gagt_status_buffer_printed, gagt_status_buffer, length);
}


/*
 * gagt_status_notify()
 *
 * Front end function for updating status.  Either updates the status window
 * or prints the status line to the main window.
 *
 * Functions interested in updating the status line should call either this
 * function, or gagt_status_redraw(), and not print_statline().
 */
void
gagt_status_notify (void)
{
  if (!BATCH_MODE)
    {
      if (gagt_status_window)
        gagt_status_update ();
      else
        gagt_status_print ();
    }
}


/*
 * gagt_status_redraw()
 *
 * Redraw the contents of any status window with the buffered status string.
 * This function handles window sizing, and updates the interpreter with
 * status_width, so may, and should, be called on resize and arrange events.
 *
 * Functions interested in updating the status line should call either this
 * function, or gagt_status_notify(), and not print_statline().
 */
void
gagt_status_redraw (void)
{
  if (!BATCH_MODE)
    {
      if (gagt_status_window)
        {
          glui32 width, height;
          /*
           * Measure the status window, and update the interpreter's
           * status_width variable.
           */
          glk_window_get_size (gagt_status_window, &width, &height);
          status_width = width;

          /*
           * Rearrange the status window, without changing its actual
           * arrangement in any way.  This is a hack to work round
           * incorrect window repainting in Xglk; it forces a complete
           * repaint of affected windows on Glk window resize and
           * arrange events, and works in part because Xglk doesn't
           * check for actual arrangement changes in any way before
           * invalidating its windows.  The hack should be harmless to
           * Glk libraries other than Xglk, moreover, we're careful to
           * activate it only on resize and arrange events.
           */
          gagt_status_set_height (height);

          /*
           * If the title screen is occupying the grid, repaint it rather
           * than the status line.  During the initial animation we leave it
           * alone, so an arrange event (including the one from growing the
           * window) doesn't paint the whole title at once.
           */
          if (gagt_title_owns_grid ())
            {
              if (!gagt_title_is_animating ())
                gagt_title_paint ();
            }
          else
            gagt_status_update ();
        }
    }
}


/*
 * gagt_status_in_delay()
 *
 * Tells status line functions whether the game is delaying, or not.  This
 * function updates the extended status line, if present, automatically.
 */
void
gagt_status_in_delay (int inside_delay)
{
  if (!BATCH_MODE)
    {
      /* Save the new delay status flag. */
      gagt_inside_delay = inside_delay;

      /*
       * Update just the second line of the status window display, if
       * extended status is being displayed.
       */
      if (gagt_status_window && gagt_extended_status_enabled)
        gagt_status_update_extended ();
    }
}


/*
 * gagt_status_cleanup()
 *
 * Free memory resources allocated by status line functions.  Called on game
 * end.
 */
void
gagt_status_cleanup (void)
{
  free (gagt_status_buffer);
  gagt_status_buffer = NULL;

  free (gagt_status_buffer_printed);
  gagt_status_buffer_printed = NULL;
}
