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
 * os_glk_util.c -- Utility functions: fatal errors, non-failing malloc, case-blind
 * string compares, debug output, and the two os_none.c leftovers
 * (agt_tone, agt_rand), and agt_deterministic.
 */

#include "os_glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port utility functions                                         */
/*---------------------------------------------------------------------*/

/*
 * gagt_fatal()
 *
 * Fatal error handler.  The function returns, expecting the caller to
 * abort() or otherwise handle the error.
 */
static const char *const GAGT_FATAL_PLEA =
  "Please record the details of this error, try to"
  " note down everything you did to cause it, and email"
  " this information to simon_baldwin@yahoo.com.\n\n";

void
gagt_fatal (const char *string)
{
  /*
   * If the failure happens too early for us to have a window, print
   * the message to stderr.
   */
  if (!gagt_main_window)
    {
      fprintf (stderr, "\n\nINTERNAL ERROR: %s\n\n%s", string,
               GAGT_FATAL_PLEA);
      return;
    }

  /* Cancel all possible pending window input events. */
  glk_cancel_line_event (gagt_main_window, NULL);
  glk_cancel_char_event (gagt_main_window);

  /* Print a message indicating the error. */
  glk_set_window (gagt_main_window);
  glk_set_style (style_Normal);
  glk_put_string ("\n\nINTERNAL ERROR: ");
  glk_put_string ((char *) string);
  glk_put_string ("\n\n");
  glk_put_string ((char *) GAGT_FATAL_PLEA);
}


/*
 * gagt_malloc()
 * gagt_realloc()
 *
 * Non-failing malloc and realloc; call gagt_fatal() and exit if memory
 * allocation fails.
 */
void *
gagt_malloc (size_t size)
{
  void *pointer;

  pointer = malloc (size);
  if (!pointer)
    {
      gagt_fatal ("GLK: Out of system memory");
      gagt_exit ();
    }

  return pointer;
}

/* Close *stream, if open, and set it to NULL. */
void
gagt_close_stream (strid_t *stream)
{
  if (*stream)
    {
      glk_stream_close (*stream, NULL);
      *stream = NULL;
    }
}

void *
gagt_realloc (void *ptr, size_t size)
{
  void *pointer;

  pointer = realloc (ptr, size);
  if (!pointer)
    {
      gagt_fatal ("GLK: Out of system memory");
      gagt_exit ();
    }

  return pointer;
}


/*
 * gagt_uni_isspace() ... gagt_uni_islower()
 *
 * <ctype.h> tests for a Unicode code point.  They answer for ASCII only
 * and are false above 0x7F, where the <ctype.h> functions are undefined
 * or depend on the locale.
 */
int
gagt_uni_isspace (glui32 c)
{
  return c < 0x80 && isspace ((int) c);
}

int
gagt_uni_isalpha (glui32 c)
{
  return c < 0x80 && isalpha ((int) c);
}

int
gagt_uni_ispunct (glui32 c)
{
  return c < 0x80 && ispunct ((int) c);
}

int
gagt_uni_isupper (glui32 c)
{
  return c < 0x80 && isupper ((int) c);
}

int
gagt_uni_islower (glui32 c)
{
  return c < 0x80 && islower ((int) c);
}

/*
 * gagt_uni_is_box_drawing()
 *
 * TRUE for the box-drawing, block and shade characters (U+2500 to U+259F)
 * that code page 437 games draw frames and rules with.
 */
int
gagt_uni_is_box_drawing (glui32 c)
{
  return c >= 0x2500 && c <= 0x259F;
}


/*
 * gagt_strlen_uni()
 *
 * strlen() for a zero-terminated UTF-32 string.
 */
glui32
gagt_strlen_uni (const glui32 *s)
{
  glui32 length = 0;
  while (*s++)
    length++;
  return length;
}


/*
 * gagt_strncasecmpuni()
 *
 * strncasecmp() for a Glk Unicode buffer against a char string, comparing
 * the low byte of each character with Glk's Latin-1 case folding.
 */
int
gagt_strncasecmpuni (const glui32 *s1, const char *s2, size_t n)
{
  size_t index;

  for (index = 0; index < n; index++)
  {
    int diff;

    char c = (char)(s1[index] & 0xff);

    diff = glk_char_to_lower (c) - glk_char_to_lower (s2[index]);
    if (diff < 0 || diff > 0)
      return diff < 0 ? -1 : 1;
  }

  return 0;
}

/*
 * gagt_debug()
 *
 * Handler for module debug output.  If no debug, it ignores the call,
 * otherwise it prints a debug message, prefixed by the function name.
 */
void
gagt_debug (const char *function, const char *format, ...)
{
  if (DEBUG_OUT)
    {
      fprintf (debugfile, "%s (", function);
      if (format && strlen (format) > 0)
        {
          va_list args;

          va_start (args, format);
          vfprintf (debugfile, format, args);
          va_end (args);
        }

      fprintf (debugfile, ")\n");
      fflush (debugfile);
    }
}


/*---------------------------------------------------------------------*/
/*  Functions not ported - functionally unchanged from os_none.c       */
/*---------------------------------------------------------------------*/

/*
 * agt_tone()
 *
 * Produce a hz-Hertz sound for ms milliseconds.  The Tone(hz,ms) opcode is
 * already gated engine-side by PURE_TONE && sound_on (token.c); the app gates
 * playback further on theme.doSound.  We reuse the same synthesised square-wave
 * BEEP path the ZX Spectrum tones ride.  This is non-blocking (the original DOS
 * agt_tone blocked for the duration), but consecutive Tone calls are chained
 * back-to-back by the app, which preserves AGT melodies.
 */
void
agt_tone (int hz, int ms)
{
  gagt_debug ("agt_tone", "hz=%d, ms=%d", hz, ms);
  win_beep_freq (hz, ms);
}


/*
 * agt_rand()
 *
 * Return random number from a to b inclusive.  All randomness now flows
 * through get_random() (random.c), which draws from the shared
 * erkyrath_random() generator and handles deterministic seeding; agt_rand()
 * remains only as the os-layer entry point declared by interp.h.
 */
int
agt_rand (int a, int b)
{
  int result = get_random (a, b);
  gagt_debug ("agt_rand", "a=%d, b=%d -> %d", a, b, result);
  return result;
}

/*
 * agt_deterministic()
 *
 * Whether the host is in its testing mode, when the game's random numbers
 * are to repeat from run to run (random.c seeds them the same).  Gargoyle
 * has no testing mode.
 */
rbool
agt_deterministic (void)
{
  return gli_determinism != 0;
}
