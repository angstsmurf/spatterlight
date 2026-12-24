/*
 * glk_output.c -- the game's text: buffering, styles, the prompt.
 *
 * See glk.c for the authors and the licence.
 */

#include "glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port output functions                                          */
/*---------------------------------------------------------------------*/

/*
 * The output.  The game gives characters one at a time; they are kept in
 * text, of which length are used and allocated there is room for, and
 * printed together by gms_output_flush().
 *   prompted  whether what was last printed looked like it ended in a ">"
 *       prompt.
 *   help_requested, help_silenced  whether the player entered "help" as the
 *       last input, and whether hints of "glk help" are silenced by having
 *       used a Glk command already.
 */
static struct {
  char *text;
  int allocated, length;
  int prompted;
  int help_requested, help_silenced;
} gms_output = { NULL, 0, 0, FALSE, FALSE, FALSE };


/*
 * gms_output_provide_help_hint()
 *
 * After a request for help, print a note of how to get Glk command help
 * from the interpreter unless silenced.
 */
static void
gms_output_provide_help_hint (void)
{
  if (gms_output.help_requested && !gms_output.help_silenced)
    {
      glk_set_style (style_Emphasized);
      glk_put_string ("[Try 'glk help' for help on special interpreter"
                      " commands]\n");

      gms_output.help_requested = FALSE;
      glk_set_style (style_Normal);
    }
}


/*
 * gms_output_help_requested()
 * gms_output_help_silence()
 *
 * Note that the player asked the game for help, and that they know of the
 * Glk commands, for gms_output_provide_help_hint().
 */
void
gms_output_help_requested (void)
{
  gms_output.help_requested = TRUE;
}

void
gms_output_help_silence (void)
{
  gms_output.help_silenced = TRUE;
}


/*
 * gms_game_prompted()
 *
 * Return TRUE if the last game output appears to have been a ">" prompt.
 * Once called, the flag is reset to FALSE, and requires more game output
 * to set it again.
 */
int
gms_game_prompted (void)
{
  int result;

  result = gms_output.prompted;
  gms_output.prompted = FALSE;

  return result;
}


/*
 * gms_detect_game_prompt()
 *
 * See if the last non-newline-terminated line in the output buffer seems
 * to be a prompt, and set the game prompted flag if it does, otherwise
 * clear it.
 */
static void
gms_detect_game_prompt (void)
{
  int index;

  gms_output.prompted = FALSE;

  /*
   * Search for a prompt across any last unterminated buffered line; a prompt
   * is any non-space character on that line.
   */
  for (index = gms_output.length - 1;
       index >= 0 && gms_output.text[index] != '\n'; index--)
    {
      if (gms_output.text[index] != ' ')
        {
          gms_output.prompted = TRUE;
          break;
        }
    }
}


/*
 * gms_output_delete()
 *
 * Delete all buffered output text.  Free all malloc'ed buffer memory, and
 * return the buffer variables to their initial values.
 */
static void
gms_output_delete (void)
{
  free (gms_output.text);
  gms_output.text = NULL;
  gms_output.allocated = gms_output.length = 0;
}


/*
 * gms_output_flush()
 *
 * Flush any buffered output text to the Glk main window, and clear the
 * buffer.
 */
void
gms_output_flush (void)
{
  assert (glk_stream_get_current ());

  if (gms_output.length > 0)
    {
      /*
       * See if the game issued a standard prompt, then print the buffer to
       * the main window.  If providing a help hint, position that before
       * the game's prompt (if any).
       */
      gms_detect_game_prompt ();
      glk_set_style (style_Normal);

      if (gms_output.prompted)
        {
          int index;

          for (index = gms_output.length - 1;
               index >= 0 && gms_output.text[index] != '\n'; )
            index--;

          glk_put_buffer (gms_output.text, index + 1);
          gms_output_provide_help_hint ();
          glk_put_buffer (gms_output.text + index + 1,
                          gms_output.length - index - 1);
        }
      else
        {
          glk_put_buffer (gms_output.text, gms_output.length);
          gms_output_provide_help_hint ();
        }

      gms_output_delete ();
    }
}


/*
 * gms_output_drop_prompt()
 *
 * After a quiet request the game's blank line and prompt are dropped, so
 * that the prompt it answered stays; anything more it says is printed.
 */
void
gms_output_drop_prompt (void)
{
  int index, prompts = 0;

  for (index = 0; index < gms_output.length; index++)
    {
      char c = gms_output.text[index];

      if (c == '>')
        prompts++;
      else if (c != ' ' && c != '\n')
        break;
    }
  if (index == gms_output.length && prompts <= 1)
    {
      gms_output_delete ();
      gms_output.prompted = TRUE;
    }
}


/*
 * ms_putchar()
 *
 * Buffer a character for eventual printing to the main window.
 */
void
ms_putchar (type8 c)
{
  int bytes;
  assert (gms_output.length <= gms_output.allocated);

  /*
   * See if the character is a backspace.  Magnetic Scrolls games can send
   * backspace characters to the display.  We'll need to handle such
   * characters specially, by taking the last character out of the buffer.
   */
  if (c == '\b')
    {
      if (gms_output.length > 0)
        gms_output.length--;

      return;
    }

  /* Grow the output buffer if necessary, then add the character. */
  for (bytes = gms_output.allocated; bytes < gms_output.length + 1; )
    bytes = bytes == 0 ? 1 : bytes << 1;

  if (bytes > gms_output.allocated)
    {
      gms_output.text = gms_realloc (gms_output.text, bytes);
      gms_output.allocated = bytes;
    }

  gms_output.text[gms_output.length++] = c;
}


/*
 * gms_styled_string()
 * gms_styled_char()
 * gms_standout_string()
 * gms_normal_string()
 * gms_normal_char()
 * gms_header_string()
 * gms_banner_string()
 *
 * Convenience functions to print strings in assorted styles.  A standout
 * string is one that hints that it's from the interpreter, not the game.
 */
static void
gms_styled_string (glui32 style, const char *message)
{
  assert (message);

  glk_set_style (style);
  glk_put_string ((char *) message);
  glk_set_style (style_Normal);
}

static void
gms_styled_char (glui32 style, char c)
{
  char buffer[2];

  buffer[0] = c;
  buffer[1] = '\0';
  gms_styled_string (style, buffer);
}

void
gms_standout_string (const char *message)
{
  gms_styled_string (style_Emphasized, message);
}

void
gms_normal_string (const char *message)
{
  gms_styled_string (style_Normal, message);
}

void
gms_normal_char (char c)
{
  gms_styled_char (style_Normal, c);
}

void
gms_header_string (const char *message)
{
  gms_styled_string (style_Header, message);
}

void
gms_banner_string (const char *message)
{
  gms_styled_string (style_Subheader, message);
}


/*
 * ms_fatal()
 *
 * Handle fatal interpreter error message.
 */
void
ms_fatal (const char *string)
{
  gms_status_notify ();
  gms_output_flush ();

  gms_fatal (string);
}


/*
 * ms_flush()
 *
 * Handle a core interpreter call to flush the output buffer.  Because Glk
 * only flushes its buffers and displays text on glk_select(), we can ignore
 * these calls as long as we call gms_output_flush() when reading line input.
 *
 * Taking ms_flush() at face value can cause game text to appear before status
 * line text where we are working with a non-windowing Glk, so it's best
 * ignored where we can.
 */
void
ms_flush (void)
{
}
