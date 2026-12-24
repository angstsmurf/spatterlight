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
 * os_glk_input.c -- Line and key input (agt_input, agt_getkey), input logs, and the Glk
 * event wait loop.
 */

#include "os_glk_internal.h"
#include "language.h"

static void gagt_event_wait (glui32 wait_type, event_t *event);


/*---------------------------------------------------------------------*/
/*  Glk port input functions                                           */
/*---------------------------------------------------------------------*/

/* Longest line we're going to buffer for input. */
enum { GAGT_INPUTBUFFER_LENGTH = 256 };

/* Table of single-character command abbreviations. */
typedef const struct
{
  const char abbreviation;       /* Abbreviation character. */
  const char * const expansion;  /* Expansion string. */
} gagt_abbreviation_t;
typedef gagt_abbreviation_t *gagt_abbreviationref_t;

static gagt_abbreviation_t GAGT_ABBREVIATIONS[] = {
  {'c', "close"},    {'g', "again"},  {'i', "inventory"},
  {'k', "attack"},   {'l', "look"},   {'p', "open"},
  {'q', "quit"},     {'r', "drop"},   {'t', "take"},
  {'x', "examine"},  {'y', "yes"},    {'z', "wait"},
  {'\0', NULL}
};


/*
 * gagt_expand_abbreviations()
 *
 * Expand a few common one-character abbreviations commonly found in other
 * game systems, but not always normal in AGT games.
 */
static void
gagt_expand_abbreviations (char *buffer, int size)
{
  char *typed, abbreviation;
  const char *expansion;
  gagt_abbreviationref_t entry;
  assert (buffer);

  /* Ignore anything that isn't a single letter command. */
  typed = buffer + strspn (buffer, "\t ");
  if (!(strlen (typed) == 1
        || (strlen (typed) > 1 && isspace (typed[1]))))
    return;

  /* Scan the abbreviations table for a match. */
  abbreviation = glk_char_to_lower ((unsigned char) typed[0]);
  expansion = NULL;
  for (entry = GAGT_ABBREVIATIONS; entry->expansion; entry++)
    {
      if (entry->abbreviation == abbreviation)
        {
          expansion = entry->expansion;
          break;
        }
    }

  /*
   * If a match found, check for a fit, then replace the character with the
   * expansion string.
   */
  if (expansion)
    {
      if (strlen (buffer) + strlen (expansion) - 1 >= (size_t) size)
        return;

      memmove (typed + strlen (expansion) - 1, typed, strlen (typed) + 1);
      memcpy (typed, expansion, strlen (expansion));

      gagt_standout_string ("[");
      gagt_standout_char (abbreviation);
      gagt_standout_string (" -> ");
      gagt_standout_string (expansion);
      gagt_standout_string ("]\n");
    }
}


/*
 * gagt_input_prologue()
 * gagt_readlog_next_line()
 * gagt_input_finish()
 *
 * The parts agt_input() and agt_getkey() share.  The prologue updates the
 * status line, flushes buffered output, releases any suspension of delays,
 * and resets curr_x, as input implies a newline.
 *
 * gagt_readlog_next_line() reads the next line of an open read log into
 * buffer, '\n' included, and returns its length; at the end of the log it
 * closes the stream and returns 0, so that input goes back to Glk.
 *
 * gagt_input_finish() converts what was read from Glk's ISO 8859 Latin-1
 * to IBM cp 437 and adds it to any script, with a newline if asked.
 */
static void
gagt_input_prologue (void)
{
  gagt_status_notify ();
  gagt_output_flush ();
  gagt_delay_resume ();
  curr_x = 0;
}

static glui32
gagt_readlog_next_line (char *buffer, glui32 length)
{
  glui32 chars;

  if (!gagt_readlog_stream)
    return 0;

  chars = glk_get_line_stream (gagt_readlog_stream, buffer, length);
  if (chars > 0)
    return chars;

  gagt_close_stream (&gagt_readlog_stream);
  return 0;
}

static void
gagt_input_finish (char *buffer, int add_newline)
{
  gagt_iso_to_cp ((unsigned char *)buffer, (unsigned char *)buffer);
  if (script_on)
    {
      textputs (scriptfile, buffer);
      if (add_newline)
        textputs (scriptfile, "\n");
    }
}


/*
 * gagt_input_preprocess()
 *
 * The port's own handling of a line just typed, when abbreviations or
 * local commands are enabled.  A line whose first non-space character is a
 * quote loses the quote and is used as it is.  Otherwise abbreviations are
 * expanded (not for the Dutch runtime, which has its own), a standalone
 * "help" is noted for the help hints, and a Glk port command is run.
 * Returns TRUE if the line was a port command; the caller then hands the
 * engine an empty line.
 */
static int
gagt_input_preprocess (char *buffer, int length)
{
  char *typed;

  if (!gagt_abbreviations_enabled && !gagt_commands_enabled)
    return FALSE;

  typed = buffer + strspn (buffer, "\t ");
  if (typed[0] == '\'')
    {
      /* Delete the quote with memmove(). */
      memmove (typed, typed + 1, strlen (typed));
      return FALSE;
    }

  if (gagt_abbreviations_enabled && lang->abbreviations)
    gagt_expand_abbreviations (buffer, length);

  if (gagt_commands_enabled)
    {
      const char *rest;

      typed = buffer + strspn (buffer, "\t ");
      if (strncasecmp (typed, "help", strlen ("help")) == 0)
        {
          rest = typed + strlen ("help");
          if (strspn (rest, "\t ") == strlen (rest))
            gagt_display_register_help_request ();
        }

      if (gagt_command_escape (buffer))
        {
          gagt_display_silence_help_hints ();
          buffer[0] = '\0';
          return TRUE;
        }
    }

  return FALSE;
}


/*
 * gagt_read_line()
 *
 * Read a line from the keyboard, allocating space for it using malloc.
 * in_type is an agt_input_kind (interp.h), and only used for the debug
 * trace.
 *
 * A line from a read log is used as it is: it was written by an input log
 * after abbreviation expansion and without glk commands, so it is not
 * expanded or checked for glk commands again, and it is not copied to an
 * input log open at the same time.  It keeps its '\n', as it always has.
 */
static char *
gagt_read_line (int in_type)
{
  event_t event;
  int length;
  char *buffer;
  glui32 chars;

  gagt_input_prologue ();

  /*
   * Allocate a line input buffer, allowing 256 characters and a NUL.  The
   * engine frees it with rfree(), so it comes from rmalloc().
   */
  length = GAGT_INPUTBUFFER_LENGTH + 1;
  buffer = rmalloc (length);

  /* If we have an input log to read from, use that until it is exhausted. */
  chars = gagt_readlog_next_line (buffer, length);
  if (chars > 0)
    {
      /* Echo the line just read in input style. */
      gagt_styled_string (style_Input, buffer);
      gagt_input_finish (buffer, FALSE);
      return buffer;
    }

  /* Set this up as a read buffer for the main window, and wait. */
  gagt_colour_input ();
  glk_request_line_event (gagt_main_window, buffer, length - 1, 0);
  gagt_event_wait (evtype_LineInput, &event);

  /* Terminate the input line with a NUL. */
  assert (event.val1 < (glui32) length);
  buffer[event.val1] = '\0';

  /* A Glk port command is neither logged nor seen by the engine. */
  if (gagt_input_preprocess (buffer, length))
    return buffer;

  /*
   * If there is an input log active, log this input string to it.  Note that
   * by logging here we get any abbreviation expansions but we won't log glk
   * special commands, nor any input read from a current open input log.
   */
  if (gagt_inputlog_stream)
    {
      glk_put_string_stream (gagt_inputlog_stream, buffer);
      glk_put_char_stream (gagt_inputlog_stream, '\n');
    }

  gagt_input_finish (buffer, TRUE);

  gagt_debug ("agt_input", "in_type=%d -> '%s'", in_type, buffer);
  return buffer;
}


/*
 * A hook for a host that wants commands of its own: given each command line
 * the player enters, it returns TRUE if it consumed the line, and agt_input()
 * then reads another.  NULL in the app; the walkthrough harness sets it.
 */
int (*gagt_input_filter) (const char *line) = NULL;

/*
 * agt_input()
 *
 * The engine's line input: gagt_read_line(), passing command lines (not
 * answers, numbers or names) through any gagt_input_filter first.
 */
char *
agt_input (int in_type)
{
  for (;;)
    {
      char *line;

      line = gagt_read_line (in_type);
      if (!gagt_input_filter || in_type != INPUT_COMMAND || line == NULL
          || !gagt_input_filter (line))
        return line;
      rfree (line);
    }
}


/*
 * gagt_key_string()
 *
 * The key and a newline, or just the newline if the key was Return.
 */
static void
gagt_key_string (char key, char buffer[3])
{
  buffer[0] = key;
  buffer[1] = key == '\n' ? '\0' : '\n';
  buffer[2] = '\0';
}


/*
 * agt_getkey()
 *
 * Read a single character and return it.  AGiliTy defines the echo_char
 * argument as:
 *
 *   If echo_char=1, echo character. If 0, then the character is not
 *   required to be echoed (and ideally shouldn't be).
 *
 * However, I've found that not all other ports really do this, and in
 * practice it doesn't always look right.  So for Glk, the character is
 * always echoed to the main window.
 */
char
agt_getkey (rbool echo_char)
{
  event_t event;
  char buffer[3];
  char logbuffer[GAGT_INPUTBUFFER_LENGTH + 1];
  char key;
  assert (glk_stream_get_current ());

  gagt_input_prologue ();

  /*
   * If we have an input log to read from, use that as above until it is
   * exhausted.  We take just the first character of a given line, adding
   * a newline if necessary.
   */
  if (gagt_readlog_next_line (logbuffer, sizeof (logbuffer)) > 0)
    {
      gagt_key_string (logbuffer[0], buffer);

      /* Echo the character just read in input style. */
      gagt_styled_string (style_Input, buffer);
      gagt_input_finish (buffer, FALSE);
      return buffer[0];
    }

  /*
   * Request a single character from main window, and wait.  Ignore non-
   * ASCII codes that Glk returns for special function keys; we just want
   * one ASCII return value.  (Glk does treat Return as a special key,
   * though, and we want to pass that back as ASCII return.)
   */
  do
    {
      glk_request_char_event (gagt_main_window);
      gagt_event_wait (evtype_CharInput, &event);
    }
  while (event.val1 > UCHAR_MAX && event.val1 != keycode_Return);

  /*
   * Save the character into a short string buffer, converting Return
   * to newline, and adding a newline if not Return.
   */
  key = event.val1 == keycode_Return ? '\n' : (char) event.val1;
  gagt_key_string (key, buffer);

  /* If there is an input log active, log this input string to it. */
  if (gagt_inputlog_stream)
    glk_put_string_stream (gagt_inputlog_stream, buffer);

  /*
   * No matter what echo_char says, as it happens, the output doesn't look
   * great if we don't write out the character, and also a newline (c.f.
   * the "Yes/No" confirmation of the QUIT command)...
   */
  gagt_styled_string(style_Input, buffer);
  gagt_input_finish (buffer, FALSE);

  gagt_debug ("agt_getkey", "echo_char=%d -> '%c'",
               echo_char, buffer[0] == '\n' ? '$' : buffer[0]);
  return buffer[0];
}


/*---------------------------------------------------------------------*/
/*  Glk port event functions                                           */
/*---------------------------------------------------------------------*/

/*
 * We have some clever atexit() finalizer handling for exit() calls that
 * come from the core interpreter.  However, an exit() call could also come
 * from Glk; Xkill for example.  To tell the difference, we'll have the
 * event wait functions set a flag to indicate when glk_select() is active.
 */
static int gagt_in_glk_select = FALSE;

/*
 * gagt_event_wait_2()
 * gagt_event_wait()
 *
 * Process Glk events until one of the expected type, or types, arrives.
 * Return the event of that type.
 */
void
gagt_event_wait_2 (glui32 wait_type_1, glui32 wait_type_2, event_t * event)
{
  assert (event);

  do
    {
      gagt_in_glk_select = TRUE;
      glk_select (event);
      gagt_in_glk_select = FALSE;

      switch (event->type)
        {
        case evtype_Arrange:
        case evtype_Redraw:
          gagt_status_redraw ();
          gagt_pictures_redraw ();
          break;

        case evtype_SoundNotify:
          gagt_music_notify (event);
          break;
        }
    }
  while (!(event->type == wait_type_1 || event->type == wait_type_2));
}

static void
gagt_event_wait (glui32 wait_type, event_t * event)
{
  assert (event);
  gagt_event_wait_2 (wait_type, evtype_None, event);
}


/*
 * gagt_event_in_glk_select()
 *
 * Return TRUE if we're currently awaiting an event in glk_select().  Used
 * by the finalizer to distinguish interpreter and glk exit() calls.
 */
int
gagt_event_in_glk_select (void)
{
  return gagt_in_glk_select;
}
