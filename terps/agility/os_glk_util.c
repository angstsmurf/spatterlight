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
 * os_glk_util.c -- Utility functions: fatal errors, non-failing malloc,
 * UTF-32 string helpers and debug output.
 */

#include "os_glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port utility functions                                         */
/*---------------------------------------------------------------------*/

/*
 * gagt_fatal()
 *
 * Fatal error handler.  Reports the error and exits; it does not return.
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
      gagt_exit ();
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
  gagt_exit ();
}


/*
 * gagt_malloc()
 * gagt_realloc()
 *
 * Non-failing malloc and realloc; call gagt_fatal() if memory
 * allocation fails.
 */
void *
gagt_malloc (size_t size)
{
  void *pointer;

  pointer = malloc (size);
  if (!pointer)
    gagt_fatal ("GLK: Out of system memory");

  return pointer;
}

void *
gagt_realloc (void *ptr, size_t size)
{
  void *pointer;

  pointer = realloc (ptr, size);
  if (!pointer)
    gagt_fatal ("GLK: Out of system memory");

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
 * gagt_strcmp_uni()
 *
 * strcmp() for zero-terminated UTF-32 strings.
 */
int
gagt_strcmp_uni (const glui32 *s1, const glui32 *s2)
{
  /* Compares the terminators too, so "ABC" and "ABCD" differ. */
  for (; *s1 == *s2; s1++, s2++)
    if (*s1 == 0)
      return 0;
  return *s1 > *s2 ? 1 : -1;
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
