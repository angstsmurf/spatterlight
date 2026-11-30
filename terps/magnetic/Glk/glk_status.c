/*
 * glk_status.c -- the status line.
 *
 * See glk.c for the authors and the licence.
 */

#include "glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port status line functions                                     */
/*---------------------------------------------------------------------*/

/*
 * The interpreter feeds us status line characters one at a time, with Tab
 * indicating right justify, and CR indicating the line is complete.  To get
 * this to fit with the Glk event and redraw model, here we'll buffer each
 * completed status line, so we have a stable string to output when needed.
 * It's also handy to have this buffer for Glk libraries that don't support
 * separate windows.
 */
enum { GMS_STATBUFFER_LENGTH = 1024 };
static char gms_status_buffer[GMS_STATBUFFER_LENGTH];
static int gms_status_length = 0;

/* Default width used for non-windowing Glk status lines. */
static const int GMS_DEFAULT_STATUS_WIDTH = 74;


/*
 * ms_statuschar()
 *
 * Receive one status character from the interpreter.  Characters are
 * buffered internally, and on CR, the buffer is copied to the main static
 * status buffer for use by the status line printing function.
 */
void
ms_statuschar (type8 c)
{
  static char buffer[GMS_STATBUFFER_LENGTH];
  static int length = 0;

  /*
   * If the status character is newline, transfer locally buffered data to
   * the common buffer, empty the local buffer; otherwise, if space permits,
   * buffer the character.
   */
  if (c == '\n')
    {
      memcpy (gms_status_buffer, buffer, length);
      gms_status_length = length;

      length = 0;
    }
  else
    {
      if (length < sizeof (buffer))
        buffer[length++] = c;
    }
}



/*
 * gms_status_update()
 *
 * Update the information in the status window with the current contents of
 * the completed status line buffer, or a default string if no completed
 * status line.
 */
static void
gms_status_update (void)
{
  glui32 width, height;
  assert (gms_window.status);

  glk_window_get_size (gms_window.status, &width, &height);
  if (height > 0)
    {
      glk_window_clear (gms_window.status);
      glk_window_move_cursor (gms_window.status, 0, 0);
      glk_set_window (gms_window.status);

      glk_set_style(style_User1);
      for (glui32 row = 0; row < height; row++) {
        glk_window_move_cursor (gms_window.status, 0, row);
        for (glui32 index = 0; index < width; index++) {
          glk_put_char (' ');
        }
      }
      glk_window_move_cursor (gms_window.status, 1, 0);

      if (gms_status_length > 0)
        {
          int index;

          /*
           * Output each character from the status line buffer.  If the
           * character is Tab, position the cursor to eleven characters shy
           * of the status window right.
           */
          for (index = 0; index < gms_status_length; index++)
            {
              if (gms_status_buffer[index] == '\t')
                glk_window_move_cursor (gms_window.status, width - 11, 0);
              else
                glk_put_char (gms_status_buffer[index]);
            }
        }
      else
        {
          const char *game_name;

          /*
           * We have no status line to display, so print the game's name, or
           * a standard message if unable to identify the game.  Having no
           * status line is common with Magnetic Windows games, which don't,
           * in general, seem to use one.
           */
          game_name = gms_gameid_get_game_name ();
          glk_put_string (game_name ? (char *) game_name
                                    : "Glk Magnetic version 2.4.0");
        }

      gms_compass_draw (width, height);

      glk_set_window (gms_window.main);
    }
}


/*
 * gms_status_print()
 *
 * Print the current contents of the completed status line buffer out in the
 * main window, if it has changed since the last call.  This is for non-
 * windowing Glk libraries.
 */
static void
gms_status_print (void)
{
  static char buffer[GMS_STATBUFFER_LENGTH];
  static int length = 0;

  int index, column;

  /*
   * Do nothing if there is no status line to print, or if the status
   * line hasn't changed since last printed.
   */
  if (gms_status_length == 0
      || (gms_status_length == length
          && strncmp (buffer, gms_status_buffer, length)) == 0)
    return;

  /* Set fixed width font to try to preserve status line formatting. */
  glk_set_style (style_Preformatted);

  /* Bracket, and output the status line buffer. */
  glk_put_string ("[ ");
  column = 1;
  for (index = 0; index < gms_status_length; index++)
    {
      /*
       * If the character is Tab, position the cursor to eleven characters
       * shy of the right edge.  In the absence of the real window dimensions,
       * we'll select 74 characters, which gives us a 78 character status
       * line; pretty standard.
       */
      if (gms_status_buffer[index] == '\t')
        {
          while (column <= GMS_DEFAULT_STATUS_WIDTH - 11)
            {
              glk_put_char (' ');
              column++;
            }
        }
      else
        {
          glk_put_char (gms_status_buffer[index]);
          column++;
        }
    }

  while (column <= GMS_DEFAULT_STATUS_WIDTH)
    {
      glk_put_char (' ');
      column++;
    }
  glk_put_string (" ]\n");

  /* Save the details of the printed status buffer. */
  memcpy (buffer, gms_status_buffer, gms_status_length);
  length = gms_status_length;
}


/*
 * gms_status_notify()
 *
 * Front end function for updating status.  Either updates the status window
 * or prints the status line to the main window.
 */
void
gms_status_notify (void)
{
  if (gms_window.status)
    gms_status_update ();
  else
    gms_status_print ();
}


/*
 * gms_status_redraw()
 *
 * Redraw the contents of any status window with the buffered status string.
 * This function should be called on the appropriate Glk window resize and
 * arrange events.
 */
void
gms_status_redraw (void)
{
  if (gms_window.status)
    {
      winid_t parent;

      /*
       * Rearrange the status window, without changing its actual arrangement
       * in any way.  This is a hack to work round incorrect window repainting
       * in Xglk; it forces a complete repaint of affected windows on Glk
       * window resize and arrange events, and works in part because Xglk
       * doesn't check for actual arrangement changes in any way before
       * invalidating its windows.  The hack should be harmless to Glk
       * libraries other than Xglk, moreover, we're careful to activate it
       * only on resize and arrange events.
       */
      parent = glk_window_get_parent (gms_window.status);
      glk_window_set_arrangement (parent,
                                  winmethod_Above | winmethod_Fixed,
                                  gms_compass_is_shown ()
                                  ? GMS_COMPASS_ROWS : 1, NULL);

      gms_status_update ();
    }
}
