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
  char *command, abbreviation;
  const char *expansion;
  gagt_abbreviationref_t entry;
  assert (buffer);

  /* Ignore anything that isn't a single letter command. */
  command = buffer + strspn (buffer, "\t ");
  if (!(strlen (command) == 1
        || (strlen (command) > 1 && isspace (command[1]))))
    return;

  /* Scan the abbreviations table for a match. */
  abbreviation = glk_char_to_lower ((unsigned char) command[0]);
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
      if (strlen (buffer) + strlen (expansion) - 1 >= size)
        return;

      memmove (command + strlen (expansion) - 1, command, strlen (command) + 1);
      memcpy (command, expansion, strlen (expansion));

      gagt_standout_string ("[");
      gagt_standout_char (abbreviation);
      gagt_standout_string (" -> ");
      gagt_standout_string (expansion);
      gagt_standout_string ("]\n");
    }
}


/*
 * agt_input()
 *
 * Read a line from the keyboard, allocating space for it using malloc.
 * AGiliTy defines the following for the in_type argument:
 *
 *   in_type: 0=command, 1=number, 2=question, 3=userstr, 4=filename,
 *               5=RESTART,RESTORE,UNDO,QUIT
 *   Negative values are for internal use by the interface (i.e. this module)
 *   and so are free to be defined by the porter.
 *
 * Since it's unclear what use we can make of this information in Glk,
 * for the moment the argument is ignored.  It seems that no-one else
 * uses it, either.
 */
char *
agt_input (int in_type)
{
  event_t event;
  int length;
  char *buffer;

  /*
   * Update the current status line display, and flush any pending buffered
   * output.  Release any suspension of delays.
   */
  gagt_status_notify ();
  gagt_output_flush ();
  gagt_delay_resume ();

  /* Reset current x, as line input implies a newline. */
  curr_x = 0;

  /* Allocate a line input buffer, allowing 256 characters and a NUL. */
  length = GAGT_INPUTBUFFER_LENGTH + 1;
  buffer = gagt_malloc (length);

  /*
   * If we have an input log to read from, use that until it is exhausted.
   * On end of file, close the stream and resume input from line requests.
   */
  if (gagt_readlog_stream)
    {
      glui32 chars;

      /* Get the next line from the log stream. */
      chars = glk_get_line_stream (gagt_readlog_stream, buffer, length);
      if (chars > 0)
        {
          /* Echo the line just read in input style. */
          char *message = gagt_malloc(chars + 1);
          memcpy(message, buffer, chars);
          message[chars] = '\0';
          gagt_styled_string(style_Input, message);
          free(message);

          /*
           * Convert the string from Glk's ISO 8859 Latin-1 to IBM cp 437,
           * add to any script, and return it.
           */
          gagt_iso_to_cp ((unsigned char *)buffer, (unsigned char *)buffer);
          if (script_on)
            textputs (scriptfile, buffer);
          return buffer;
        }

      /*
       * We're at the end of the log stream.  Close it, and then continue
       * on to request a line from Glk.
       */
      glk_stream_close (gagt_readlog_stream, NULL);
      gagt_readlog_stream = NULL;
    }

  /* Set this up as a read buffer for the main window, and wait. */
  glk_request_line_event (gagt_main_window, buffer, length - 1, 0);
  gagt_event_wait (evtype_LineInput, &event);

  /* Terminate the input line with a NUL. */
  assert (event.val1 < length);
  buffer[event.val1] = '\0';

  /*
   * If neither abbreviations nor local commands are enabled, use the data
   * read above without further massaging.
   */
  if (gagt_abbreviations_enabled || gagt_commands_enabled)
    {
      char *command;

      /*
       * If the first non-space input character is a quote, bypass all
       * abbreviation expansion and local command recognition, and use the
       * unadulterated input, less introductory quote.
       */
      command = buffer + strspn (buffer, "\t ");
      if (command[0] == '\'')
        {
          /* Delete the quote with memmove(). */
          memmove (command, command + 1, strlen (command));
        }
      else
        {
          /* Check for, and expand, any abbreviated commands. */
          /* The Dutch runtime has its own abbreviations. */
          if (gagt_abbreviations_enabled && !dutch_agt)
            gagt_expand_abbreviations (buffer, length);

          /*
           * Check for standalone "help", then for Glk port special commands;
           * suppress the interpreter's use of this input for Glk commands.
           */
          if (gagt_commands_enabled)
            {
              int posn;

              posn = strspn (buffer, "\t ");
              if (gagt_strncasecmp (buffer + posn, "help", strlen ("help"))== 0)
                {
                  if (strspn (buffer + posn + strlen ("help"), "\t ")
                      == strlen (buffer + posn + strlen ("help")))
                    {
                      gagt_display_register_help_request ();
                    }
                }

              if (gagt_command_escape (buffer))
                {
                  gagt_display_silence_help_hints ();
                  buffer[0] = '\0';
                  return buffer;
                }
            }
        }
    }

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

  /*
   * Convert from Glk's ISO 8859 Latin-1 to IBM cp 437, and add to any script.
   */
  gagt_iso_to_cp ((unsigned char *)buffer, (unsigned char *)buffer);
  if (script_on) {
    textputs (scriptfile, buffer);
    textputs (scriptfile, "\n");
  }

  gagt_debug ("agt_input", "in_type=%d -> '%s'", in_type, buffer);
  return buffer;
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
  assert (glk_stream_get_current ());

  /*
   * Update the current status line display, and flush any pending buffered
   * output.  Release any suspension of delays.
   */
  gagt_status_notify ();
  gagt_output_flush ();
  gagt_delay_resume ();

  /* Reset current x, as echoed character input implies a newline. */
  curr_x = 0;

  /*
   * If we have an input log to read from, use that as above until it is
   * exhausted.  We take just the first character of a given line.
   */
  if (gagt_readlog_stream)
    {
      glui32 chars;
      char logbuffer[GAGT_INPUTBUFFER_LENGTH + 1];

      /* Get the next line from the log stream. */
      chars = glk_get_line_stream (gagt_readlog_stream,
                                   logbuffer, sizeof (logbuffer));
      if (chars > 0)
        {
          /* Take just the first character, adding a newline if necessary. */
          buffer[0] = logbuffer[0];
          buffer[1] = buffer[0] == '\n' ? '\0' : '\n';
          buffer[2] = '\0';

          /* Echo the character just read in input style. */
          gagt_styled_string(style_Input, buffer);

          /*
           * Convert from Glk's ISO 8859 Latin-1 to IBM cp 437, add to any
           * script, and return the character.
           */
          gagt_iso_to_cp ((unsigned char *)buffer, (unsigned char *)buffer);
          if (script_on)
            textputs (scriptfile, buffer);
          return buffer[0];
        }

      /*
       * We're at the end of the log stream.  Close it, and then continue
       * on to request a character from Glk.
       */
      glk_stream_close (gagt_readlog_stream, NULL);
      gagt_readlog_stream = NULL;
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
  buffer[0] = event.val1 == keycode_Return ? '\n' : event.val1;
  buffer[1] = buffer[0] == '\n' ? '\0' : '\n';
  buffer[2] = '\0';

  /* If there is an input log active, log this input string to it. */
  if (gagt_inputlog_stream)
    glk_put_string_stream (gagt_inputlog_stream, buffer);

  /*
   * No matter what echo_char says, as it happens, the output doesn't look
   * great if we don't write out the character, and also a newline (c.f.
   * the "Yes/No" confirmation of the QUIT command)...
   */
  gagt_styled_string(style_Input, buffer);

  /*
   * Convert from Glk's ISO 8859 Latin-1 to IBM cp 437, and add to any
   * script.
   */
  gagt_iso_to_cp ((unsigned char *)buffer, (unsigned char *)buffer);
  if (script_on)
    textputs (scriptfile, buffer);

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
