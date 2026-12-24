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
 */
enum { GMS_STATBUFFER_LENGTH = 1024 };
static char gms_status_buffer[GMS_STATBUFFER_LENGTH];
static int gms_status_length = 0;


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
                                    : "Glk Magnetic version "
                                      GMS_INTERPRETER_VERSION);
        }

      gms_compass_draw (width, height);

      glk_set_window (gms_window.main);
    }
}


/*
 * gms_status_notify()
 *
 * Front end function for updating status: updates the status window, if
 * there is one.
 */
void
gms_status_notify (void)
{
  if (gms_window.status)
    gms_status_update ();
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
      /*
       * Rearrange the status window to the arrangement it has: Xglk then
       * repaints it, which it otherwise fails to do on resize and arrange
       * events.  It is harmless elsewhere.
       */
      gms_window_resize (gms_window.status, winmethod_Above | winmethod_Fixed,
                         gms_compass_status_rows (), NULL);

      gms_status_update ();
    }
}
