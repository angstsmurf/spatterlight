/*
 * glk_input.c -- reading commands: typed lines, clicks, the input log.
 *
 * See glk.c for the authors and the licence.
 */

#include "glk_internal.h"


/* Magnetic Scrolls standard input prompt string. */
static const char * const GMS_INPUT_PROMPT = ">";


/*
 * The places a click can type a command while a line is read: the picture,
 * the map, the compass in the status window, and the items window.  Each
 * has a window, the kind of event a click there is, and what turns the
 * click into a command; see gms_click_picture() and the others.
 */
typedef struct {
  winid_t *window;
  glui32 event_type;        /* evtype_MouseInput or evtype_Hyperlink */
  int (*click) (const event_t *event, char *command, size_t size);
  int (*enabled) (void);
} gms_click_source_t;

/* Whether a source takes clicks for this line read */
static int
gms_map_clickable (void)
{
  return gms_window.map != NULL
         && glk_gestalt (gestalt_MouseInput, wintype_Graphics);
}

static int
gms_picture_clickable (void)
{
  return gms_tables.hotspots && gms_window.graphics
         && gms_graphics_are_displayed ()
         && glk_gestalt (gestalt_MouseInput, wintype_Graphics);
}

static int
gms_compass_clickable (void)
{
  return gms_compass_is_shown () && gms_links_possible (wintype_TextGrid);
}

static int
gms_items_clickable (void)
{
  return gms_window.items && gms_links_possible (wintype_TextBuffer);
}

static int
gms_click_picture_event (const event_t *event, char *command, size_t size)
{
  return gms_click_picture (event->val1, event->val2, command, size);
}

static int
gms_click_map_event (const event_t *event, char *command, size_t size)
{
  return gms_click_map (event->val1, event->val2, command, size);
}

static int
gms_click_compass_event (const event_t *event, char *command, size_t size)
{
  return gms_click_compass (event->val1, command, size);
}

static int
gms_click_item_event (const event_t *event, char *command, size_t size)
{
  return gms_click_item (event->val1, command, size);
}

static const gms_click_source_t GMS_CLICK_SOURCES[] = {
  { &gms_window.map, evtype_MouseInput, gms_click_map_event, gms_map_clickable },
  { &gms_window.graphics, evtype_MouseInput, gms_click_picture_event,
    gms_picture_clickable },
  { &gms_window.status, evtype_Hyperlink, gms_click_compass_event,
    gms_compass_clickable },
  { &gms_window.items, evtype_Hyperlink, gms_click_item_event,
    gms_items_clickable },
};
enum { GMS_CLICK_SOURCE_COUNT
         = sizeof (GMS_CLICK_SOURCES) / sizeof (GMS_CLICK_SOURCES[0]) };

/* Ask for, or stop asking for, the click events of a source. */
static void
gms_click_request (const gms_click_source_t *source)
{
  if (source->event_type == evtype_MouseInput)
    glk_request_mouse_event (*source->window);
  else
    glk_request_hyperlink_event (*source->window);
}

static void
gms_click_cancel (const gms_click_source_t *source)
{
  if (source->event_type == evtype_MouseInput)
    glk_cancel_mouse_event (*source->window);
  else
    glk_cancel_hyperlink_event (*source->window);
}

/* The longest line of input, with its newline and terminating NUL */
enum { GMS_INPUTBUFFER_LENGTH = 256 };

/* Longer than any command a click types */
#define GMS_CLICK_COMMAND_SIZE 80

/*
 * A click that is a request to the game and not a command, such as on the
 * player's own room on the map, still has to answer the game's read of a
 * line, but should leave no trace: no empty line is echoed, and the game's
 * answer, a blank line and its prompt, is dropped (see gms_buffer_input()),
 * so the prompt already on the screen stays.  What was typed at it is held
 * here and given back to the next line read.
 */
static int gms_quiet_request = FALSE;
static char gms_held_input[GMS_INPUTBUFFER_LENGTH] = "";

/*
 * Ends the line read after a click, leaving the click's command in buffer.
 * A click that types no command, while clicks are echoed, is a quiet
 * request: what was typed is held for the next line read.  Returns whether
 * the click is still one, and clears *echo for a quiet request.
 */
static int
gms_read_line_clicked (char *buffer, size_t size, int *echo)
{
  /*
   * Cancelling stores what was typed so far in the buffer, so the
   * command is built in a second one and copied over afterwards.
   */
  char command[GMS_CLICK_COMMAND_SIZE];
  event_t cancelled;
  int clicked = TRUE;

  snprintf (command, sizeof (command), "%s", buffer);
  glk_cancel_line_event (gms_window.main, &cancelled);
  if (!command[0] && *echo)
    {
      size_t typed = cancelled.val1 < size - 1 ? cancelled.val1 : size - 1;

      if (typed >= sizeof (gms_held_input))
        typed = sizeof (gms_held_input) - 1;
      memcpy (gms_held_input, buffer, typed);
      gms_held_input[typed] = '\0';
      gms_quiet_request = TRUE;
      clicked = FALSE;
      *echo = FALSE;
    }
  snprintf (buffer, size, "%s", command);
  return clicked;
}

/* Writes the line read in the input style, as Glk would have echoed it. */
static void
gms_echo_line (const char *line)
{
  glk_set_style (style_Input);
  glk_put_string ((char *) line);
  glk_set_style (style_Normal);
  glk_put_char ('\n');
}


/*
 * gms_read_line()
 *
 * Read a line from the main window into the buffer, which gets a
 * terminating NUL.  A click on the compass, on a name in the items window
 * or on something in the picture ends the input with the command for it
 * instead, replacing anything typed.
 *
 * So that a clicked command shows at the prompt like a typed one, the
 * library's echo of the line is turned off and the line printed here, if
 * the library can do that; otherwise the command follows on a new line.
 */
static void
gms_read_line (char *buffer, size_t size)
{
  const gms_click_source_t *sources = GMS_CLICK_SOURCES;
  const int count = GMS_CLICK_SOURCE_COUNT;
  int enabled[GMS_CLICK_SOURCE_COUNT], requested[GMS_CLICK_SOURCE_COUNT];
  int index, echo = FALSE, clicked = FALSE;
  event_t event;

  gms_items_arrange ();
  gms_items_update ();
  gms_map_arrange ();
  gms_map_update (FALSE);
  gms_map_blink (TRUE);

  for (index = 0; index < count; index++)
    {
      enabled[index] = sources[index].enabled ();
      requested[index] = FALSE;
      echo |= enabled[index];
    }
  echo = echo && glk_gestalt (gestalt_LineInputEcho, 0);

  if (echo)
    glk_set_echo_line_event (gms_window.main, 0);
  snprintf (buffer, size, "%s", gms_held_input);
  gms_held_input[0] = '\0';
  glk_request_line_event (gms_window.main, buffer, size - 1, strlen (buffer));

  for (;;)
    {
      for (index = 0; index < count; index++)
        if (enabled[index] && !requested[index])
          {
            gms_click_request (&sources[index]);
            requested[index] = TRUE;
          }

      glk_select (&event);
      gms_event_dispatch (&event);

      if (event.type == evtype_MouseInput || event.type == evtype_Hyperlink)
        {
          for (index = 0; index < count; index++)
            {
              const gms_click_source_t *source = &sources[index];

              if (enabled[index] && source->event_type == event.type
                  && event.win == *source->window)
                {
                  requested[index] = FALSE;
                  clicked = source->click (&event, buffer, size);
                  break;
                }
            }
        }

      if (clicked || event.type == evtype_LineInput)
        break;
    }

  gms_map_blink (FALSE);

  if (clicked)
    clicked = gms_read_line_clicked (buffer, size, &echo);
  else
    {
      assert (event.val1 <= size - 1);
      buffer[event.val1] = '\0';
    }

  for (index = 0; index < count; index++)
    if (requested[index])
      gms_click_cancel (&sources[index]);

  if (echo || clicked)
    gms_echo_line (buffer);
  if (echo || gms_quiet_request)
    glk_set_echo_line_event (gms_window.main, 1);
}


/*---------------------------------------------------------------------*/
/*  Glk port input functions                                           */
/*---------------------------------------------------------------------*/

/*
 * Input buffer allocated for reading input lines.  The buffer is filled
 * from either an input log, if one is currently being read, or from Glk
 * line input.  We also need an "undo" notification flag.
 */
static struct {
  char text[GMS_INPUTBUFFER_LENGTH];
  int length, cursor;
  int undo;
} gms_input = { "", 0, 0, FALSE };

/* Table of single-character command abbreviations. */
typedef const struct
{
  const char abbreviation;       /* Abbreviation character. */
  const char * const expansion;  /* Expansion string. */
} gms_abbreviation_t;
typedef gms_abbreviation_t *gms_abbreviationref_t;

static gms_abbreviation_t GMS_ABBREVIATIONS[] = {
  {'c', "close"},    {'g', "again"},  {'i', "inventory"},
  {'k', "attack"},   {'l', "look"},   {'p', "open"},
  {'q', "quit"},     {'r', "drop"},   {'t', "take"},
  {'x', "examine"},  {'y', "yes"},    {'z', "wait"},
  {'\0', NULL}
};


/*
 * gms_expand_abbreviations()
 *
 * Expand a few common one-character abbreviations commonly found in other
 * game systems, but not always normal in Magnetic Scrolls games.
 */
static void
gms_expand_abbreviations (char *buffer, size_t size)
{
  char *command, abbreviation;
  const char *expansion;
  gms_abbreviationref_t entry;
  assert (buffer);

  /* Ignore anything that isn't a single letter command. */
  command = buffer + strspn (buffer, "\t ");
  if (!(strlen (command) == 1
        || (strlen (command) > 1 && isspace (command[1]))))
    return;

  /* Scan the abbreviations table for a match. */
  abbreviation = glk_char_to_lower ((unsigned char) command[0]);
  expansion = NULL;
  for (entry = GMS_ABBREVIATIONS; entry->expansion; entry++)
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

    }
}


/*
 * gms_read_from_log()
 *
 * Read the next line of the input log being read, if any, and echo it in
 * input style. On end of file, close the stream so that input resumes from
 * line requests. Returns TRUE if a line was read.
 */
static int
gms_read_from_log (void)
{
  glui32 chars;

  if (!gms_stream.readlog)
    return FALSE;

  chars = glk_get_line_stream (gms_stream.readlog,
                               gms_input.text, sizeof (gms_input.text));
  if (chars > 0)
    {
      glk_set_style (style_Input);
      glk_put_buffer (gms_input.text, chars);
      glk_set_style (style_Normal);

      gms_input.length = chars;
      return TRUE;
    }

  glk_stream_close (gms_stream.readlog, NULL);
  gms_stream.readlog = NULL;
  return FALSE;
}


/*
 * gms_log_input()
 *
 * Write the line in the input buffer, which has no newline yet, to any
 * input log being written.
 */
static void
gms_log_input (void)
{
  if (gms_stream.inputlog)
    {
      glk_put_string_stream (gms_stream.inputlog, gms_input.text);
      glk_put_char_stream (gms_stream.inputlog, '\n');
    }
}


/*
 * gms_empty_input()
 *
 * Replace the line in the input buffer with an empty one, for input the
 * game is not to see.
 */
static void
gms_empty_input (void)
{
  gms_input.text[0] = '\n';
  gms_input.length = 1;
}


/*
 * gms_is_help_request()
 *
 * TRUE if the line is "help" on its own, ignoring case and spaces.
 */
static int
gms_is_help_request (const char *line)
{
  int posn;

  posn = strspn (line, "\t ");
  if (gms_strncasecmp (line + posn, "help", strlen ("help")) != 0)
    return FALSE;

  line += posn + strlen ("help");
  return strspn (line, "\t ") == strlen (line);
}


/*
 * gms_local_input()
 *
 * Abbreviations and Glk port commands in the line in the input buffer. A
 * first non-space character that is a quote turns both off for the line,
 * and is deleted. Otherwise abbreviations are expanded, a standalone "help"
 * is noted, and a Glk command is run. Returns TRUE if the line was a Glk
 * command, which the game is not to see.
 */
static int
gms_local_input (void)
{
  char *command;

  if (!gms_option.abbreviations && !gms_option.commands)
    return FALSE;

  command = gms_input.text + strspn (gms_input.text, "\t ");
  if (command[0] == '\'')
    {
      memmove (command, command + 1, strlen (command));
      return FALSE;
    }

  if (gms_option.abbreviations)
    gms_expand_abbreviations (gms_input.text, sizeof (gms_input.text));

  if (!gms_option.commands)
    return FALSE;

  if (gms_is_help_request (gms_input.text))
    gms_output_help_requested ();

  if (gms_command_escape (gms_input.text, &gms_input.undo))
    {
      gms_output_help_silence ();
      return TRUE;
    }
  return FALSE;
}


/*
 * gms_buffer_input()
 *
 * Read and buffer a line of input.  If there is an input log active, then
 * data is taken by reading this first.  Otherwise, the function gets a
 * line from Glk.
 *
 * It also makes special cases of some lines read from the user, either
 * handling commands inside them directly, or expanding abbreviations as
 * appropriate.  This is not reflected in the buffer, which is adjusted as
 * required before returning.
 */
static void
gms_buffer_input (void)
{
  /*
   * Update the current status line display, and flush any pending buffered
   * output.
   */
  gms_status_notify ();
  if (gms_quiet_request)
    {
      gms_quiet_request = FALSE;
      gms_output_drop_prompt ();
    }
  gms_output_flush ();

  /*
   * Magnetic Windows games tend not to issue a prompt after reading an empty
   * line of input.  This can make for a very blank looking screen.
   *
   * To slightly improve things, if it looks like we didn't get a prompt from
   * the game, do our own.
   */
  if (gms_option.prompt && !gms_game_prompted ())
    {
      gms_normal_char ('\n');
      gms_normal_string (GMS_INPUT_PROMPT);
    }

  /* An input log being read is used until it is exhausted. */
  if (gms_read_from_log ())
    return;

  gms_read_line (gms_input.text, sizeof (gms_input.text));

  /* An "undo" is logged, and the game sees an empty line. */
  if (gms_command_undo_special (gms_input.text))
    {
      gms_log_input ();
      gms_empty_input ();
      gms_input.undo = TRUE;
      return;
    }

  if (gms_local_input ())
    {
      gms_empty_input ();
      return;
    }

  /*
   * Log the line, with any abbreviations expanded; Glk commands and lines
   * read from an input log are not logged.
   */
  gms_log_input ();

  /*
   * Now append a newline to the buffer, since Glk line input doesn't provide
   * one, and in any case, abbreviation expansion may have edited the buffer
   * contents (and in particular, changed the length).
   */
  gms_input.text[strlen (gms_input.text) + 1] = '\0';
  gms_input.text[strlen (gms_input.text)] = '\n';

  /* Note how many characters are buffered after all of the above. */
  gms_input.length = strlen (gms_input.text);
}


/*
 * ms_getchar()
 *
 * Return the single next character to the interpreter.  This function
 * extracts characters from the input buffer until empty, when it then
 * tries to buffer more data.
 */
type8
ms_getchar (type8 trans)
{
  /* See if we are at the end of the input buffer. */
  if (gms_input.cursor == gms_input.length)
    {
      /*
       * Try to read in more data, and rewind buffer cursor.  As well as
       * reading input, this may set an undo notification.
       */
      gms_buffer_input ();
      gms_input.cursor = 0;

      if (gms_input.undo)
        {
          /*
           * Clear the undo notification, and discard buffered input (usually
           * just the '\n' placed there when the undo command was recognized).
           */
          gms_input.undo = FALSE;
          gms_input.length = 0;

          /*
           * Return the special 0, or a blank line if no undo is allowed at
           * this point.
           */
          return trans ? 0 : '\n';
        }
    }

  /* Return the next character from the input buffer. */
  assert (gms_input.cursor < gms_input.length);
  return gms_input.text[gms_input.cursor++];
}


/*
 * gms_confirm()
 *
 * Print a confirmation prompt, and read a single input character, taking
 * only [YyNn] input.  If the character is 'Y' or 'y', return TRUE.
 */
int
gms_confirm (const char *prompt)
{
  event_t event;
  unsigned char response;
  assert (prompt);

  /*
   * Print the confirmation prompt, in a style that hints that it's from the
   * interpreter, not the game.
   */
  gms_standout_string (prompt);

  /* Wait for a single 'Y' or 'N' character response. */
  response = ' ';
  do
    {
      glk_request_char_event (gms_window.main);
      gms_event_wait (evtype_CharInput, &event);

      if (event.val1 <= UCHAR_MAX)
        response = glk_char_to_upper (event.val1);
    }
  while (!(response == 'Y' || response == 'N'));

  /* Echo the confirmation response, and a blank line. */
  glk_set_style (style_Input);
  glk_put_string (response == 'Y' ? "Yes" : "No");
  glk_set_style (style_Normal);
  glk_put_string ("\n\n");

  return response == 'Y';
}
