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
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307
 * USA
 */

/*
 * Glk interface for Magnetic Scrolls 2.4.0
 * ----------------------------------------
 *
 * This file and the other glk_*.c ones are the Glk porting layer for the
 * Magnetic Scrolls interpreter.  They define the Glk arguments list
 * structure, the entry points for the Glk library framework to use, and
 * all platform-abstracted I/O to link to Glk's I/O.
 *
 * The following items are omitted from this Glk port:
 *
 *  o Glk tries to assert control over _all_ file I/O.  It's just too
 *    disruptive to add it to existing code, so for now, the Magnetic
 *    Scrolls interpreter is still dependent on stdio and the like.
 *
 */

#include "glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Module variables, miscellaneous other stuff                        */
/*---------------------------------------------------------------------*/

/* Glk Magnetic Scrolls port version number. */
const glui32 GMS_PORT_VERSION = 0x00010601;

/* The Glk windows, the streams and the options; see glk_internal.h. */
struct gms_windows gms_window = { NULL, NULL, NULL, NULL, NULL, NULL, NULL };
struct gms_streams gms_stream = { NULL, NULL, NULL };
struct gms_options gms_option = {
  .graphics = TRUE, .gamma = GAMMA_NORMAL, .animation = TRUE,
  .prompt = TRUE, .abbreviations = TRUE, .commands = TRUE,
  .compass = TRUE, .items = FALSE, .items_tall = FALSE, .map = FALSE
};

/* The map tables, the item icons and the picture hotspots, as the loader
   gave them; see loaders/tables.c. */
struct gms_loaded_tables gms_tables = { NULL, 0, NULL, 0 };

/* Magnetic Scrolls standard input prompt string. */
static const char * const GMS_INPUT_PROMPT = ">";

/*---------------------------------------------------------------------*/
/*  Glk port utility functions                                         */
/*---------------------------------------------------------------------*/

/*
 * gms_window_resize()
 *
 * Give a window a new size, by its arrangement in the pair window that
 * holds it: method and size are as for glk_window_open(), and key is the
 * window the size is that of.
 */
void
gms_window_resize (winid_t window, glui32 method, glui32 size, winid_t key)
{
  glk_window_set_arrangement (glk_window_get_parent (window), method, size,
                              key);
}


/*
 * gms_window_close()
 *
 * Close a window, if open, and forget it.
 */
void
gms_window_close (winid_t *window)
{
  if (*window)
    {
      glk_window_close (*window, NULL);
      *window = NULL;
    }
}


/*
 * gms_fatal()
 *
 * Fatal error handler.  The function returns, expecting the caller to
 * abort() or otherwise handle the error.
 */
void
gms_fatal (const char *string)
{
  /*
   * If the failure happens too early for us to have a window, print
   * the message to stderr.
   */
  if (!gms_window.main)
    {
      fprintf (stderr, "\n\nINTERNAL ERROR: %s\n", string);

      fprintf (stderr, "\nPlease record the details of this error, try to"
                       " note down everything you did to cause it, and email"
                       " this information to simon_baldwin@yahoo.com.\n\n");
      return;
    }

  /* Cancel all possible pending window input events. */
  glk_cancel_line_event (gms_window.main, NULL);
  glk_cancel_char_event (gms_window.main);
  if (gms_window.hint_menu)
    {
      glk_cancel_char_event (gms_window.hint_menu);
      gms_window_close (&gms_window.hint_menu);
    }
  if (gms_window.hint_text)
    {
      glk_cancel_char_event (gms_window.hint_text);
      gms_window_close (&gms_window.hint_text);
    }

  /* Print a message indicating the error. */
  glk_set_window (gms_window.main);
  glk_set_style (style_Normal);
  glk_put_string ("\n\nINTERNAL ERROR: ");
  glk_put_string ((char *) string);

  glk_put_string ("\n\nPlease record the details of this error, try to"
                  " note down everything you did to cause it, and email"
                  " this information to simon_baldwin@yahoo.com.\n\n");
}


/*
 * gms_malloc()
 * gms_calloc()
 * gms_realloc()
 *
 * Non-failing malloc, calloc and realloc; call gms_fatal and exit if memory
 * allocation fails.
 */
void *
gms_malloc (size_t size)
{
  void *pointer;

  pointer = malloc (size);
  if (!pointer)
    {
      gms_fatal ("GLK: Out of system memory");
      glk_exit ();
    }

  return pointer;
}

void *
gms_calloc (size_t count, size_t size)
{
  void *pointer;

  pointer = calloc (count, size);
  if (!pointer)
    {
      gms_fatal ("GLK: Out of system memory");
      glk_exit ();
    }

  return pointer;
}

static void *
gms_realloc (void *ptr, size_t size)
{
  void *pointer;

  pointer = realloc (ptr, size);
  if (!pointer)
    {
      gms_fatal ("GLK: Out of system memory");
      glk_exit ();
    }

  return pointer;
}


/*
 * gms_strncasecmp()
 * gms_strcasecmp()
 *
 * Strncasecmp and strcasecmp are not ANSI functions, so here are local
 * definitions to do the same jobs.
 */
int
gms_strncasecmp (const char *s1, const char *s2, size_t n)
{
  size_t index;

  for (index = 0; index < n; index++)
    {
      int diff;

      diff = glk_char_to_lower (s1[index]) - glk_char_to_lower (s2[index]);
      if (diff < 0 || diff > 0)
        return diff < 0 ? -1 : 1;
    }

  return 0;
}

int
gms_strcasecmp (const char *s1, const char *s2)
{
  size_t s1len, s2len;
  int result;

  s1len = strlen (s1);
  s2len = strlen (s2);

  result = gms_strncasecmp (s1, s2, s1len < s2len ? s1len : s2len);
  if (result < 0 || result > 0)
    return result;
  else
    return s1len < s2len ? -1 : s1len > s2len ? 1 : 0;
}


/*---------------------------------------------------------------------*/
/*  Glk port stub graphics functions                                   */
/*---------------------------------------------------------------------*/

/*
 * If we're working with a very stripped down, old, or lazy Glk library
 * that neither offers Glk graphics nor graphics stubs functions, here
 * we define our own stubs, to avoid link-time errors.
 */


/*
 * ms_openwindow()
 *
 * The player asked the game for one of the Magnetic Windows windows.  There
 * is a compass, and one items window for both the things carried and the
 * things in the room, and a map if the game has one; asking for one turns it
 * on or off.
 */
type8
ms_openwindow (type8 window)
{
  const char *message;

  if (window == MS_WINDOW_COMPASS && gms_window.status)
    {
      gms_option.compass = !gms_option.compass;
      gms_compass_arrange ();

      message = gms_option.compass ? "[The compass is now on.]\n"
                                    : "[The compass is now off.]\n";
    }
  else if ((window == MS_WINDOW_INVENTORY || window == MS_WINDOW_ROOM)
           && gms_items_possible ())
    {
      gms_option.items = !gms_option.items;
      gms_items_arrange ();

      message = gms_option.items ? "[The items window is now on.]\n"
                                  : "[The items window is now off.]\n";
    }
  else if (window == MS_WINDOW_MAP && gms_map_possible ())
    {
      gms_option.map = !gms_option.map;
      gms_map_arrange ();

      message = gms_option.map ? "[The map is now on.]\n"
                                : "[The map is now off.]\n";
    }
  else
    return 0;

  for (; *message; message++)
    ms_putchar (*message);
  return 1;
}


/*
 * gms_redraw_all()
 * gms_timer_all()
 *
 * What every wait for an event does on an Arrange or Redraw event (redraw
 * the windows that depend on their size), and on a Timer event (the
 * background picture and map updates).  The map only blinks during line
 * input, so gms_map_timeout() does nothing at other times.
 */
void
gms_redraw_all (void)
{
  gms_status_redraw ();
  gms_hint_redraw ();
  gms_graphics_paint ();
  gms_items_fit ();
  gms_items_update ();
  gms_map_update (TRUE);
}

static void
gms_timer_all (void)
{
  gms_graphics_timeout ();
  gms_map_timeout ();
}

/*
 * The map blinks the outline of the player's room while a line is read, so
 * it wants timer events too, but slower ones; see glk_internal.h.
 */
const glui32 GMS_MAP_BLINK_TIMEOUT = 500;
struct gms_timers gms_timer = {
  .interval = 0, .map_blinking = FALSE, .map_blink_on = TRUE,
  .map_blink_elapsed = 0
};

/*
 * gms_timer_arrange()
 *
 * Ask Glk for the timer events that the picture updates and the map need
 * between them: the fast ones while a picture is being painted or
 * animated, else the slow ones while the map blinks, else none.
 */
void
gms_timer_arrange (void)
{
  glui32 interval = gms_graphics_timer_interval ();

  if (!interval && gms_timer.map_blinking)
    interval = GMS_MAP_BLINK_TIMEOUT;
  if (interval != gms_timer.interval)
    {
      glk_request_timer_events (interval);
      gms_timer.interval = interval;
    }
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
/*
 * A click that is a request to the game and not a command, such as on the
 * player's own room on the map, still has to answer the game's read of a
 * line, but should leave no trace: no empty line is echoed, and the game's
 * answer, a blank line and its prompt, is dropped (see gms_buffer_input()),
 * so the prompt already on the screen stays.  What was typed at it is held
 * here and given back to the next line read.
 */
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
  return gms_compass_is_shown () && gms_compass_links_possible ();
}

static int
gms_items_clickable (void)
{
  return gms_window.items && gms_compass_links_possible ();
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

/* Longer than any command a click types */
#define GMS_CLICK_COMMAND_SIZE 80

static int gms_quiet_request = FALSE;
static char gms_held_input[256] = "";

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

      switch (event.type)
        {
        case evtype_Arrange:
        case evtype_Redraw:
          gms_redraw_all ();
          break;

        case evtype_Timer:
          gms_timer_all ();
          break;

        case evtype_MouseInput:
        case evtype_Hyperlink:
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
          break;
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
/*  Glk port output functions                                          */
/*---------------------------------------------------------------------*/

/*
 * Flag for if the user entered "help" as their last input, or if hints have
 * been silenced as a result of already using a Glk command.
 */
static int gms_help_requested = FALSE,
           gms_help_hints_silenced = FALSE;

/*
 * Output buffer.  We receive characters one at a time, and it's a bit
 * more efficient for everyone if we buffer them, and output a complete
 * string on a flush call.
 */
static char *gms_output_buffer = NULL;
static int gms_output_allocation = 0,
           gms_output_length = 0;

/*
 * Flag to indicate if the last buffer flushed looked like it ended in a
 * ">" prompt.
 */
static int gms_output_prompt = FALSE;


/*
 * gms_output_register_help_request()
 * gms_output_silence_help_hints()
 * gms_output_provide_help_hint()
 *
 * Register a request for help, and print a note of how to get Glk command
 * help from the interpreter unless silenced.
 */
static void
gms_output_register_help_request (void)
{
  gms_help_requested = TRUE;
}

static void
gms_output_silence_help_hints (void)
{
  gms_help_hints_silenced = TRUE;
}

static void
gms_output_provide_help_hint (void)
{
  if (gms_help_requested && !gms_help_hints_silenced)
    {
      glk_set_style (style_Emphasized);
      glk_put_string ("[Try 'glk help' for help on special interpreter"
                      " commands]\n");

      gms_help_requested = FALSE;
      glk_set_style (style_Normal);
    }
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

  result = gms_output_prompt;
  gms_output_prompt = FALSE;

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

  gms_output_prompt = FALSE;

  /*
   * Search for a prompt across any last unterminated buffered line; a prompt
   * is any non-space character on that line.
   */
  for (index = gms_output_length - 1;
       index >= 0 && gms_output_buffer[index] != '\n'; index--)
    {
      if (gms_output_buffer[index] != ' ')
        {
          gms_output_prompt = TRUE;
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
  free (gms_output_buffer);
  gms_output_buffer = NULL;
  gms_output_allocation = gms_output_length = 0;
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

  if (gms_output_length > 0)
    {
      /*
       * See if the game issued a standard prompt, then print the buffer to
       * the main window.  If providing a help hint, position that before
       * the game's prompt (if any).
       */
      gms_detect_game_prompt ();
      glk_set_style (style_Normal);

      if (gms_output_prompt)
        {
          int index;

          for (index = gms_output_length - 1;
               index >= 0 && gms_output_buffer[index] != '\n'; )
            index--;

          glk_put_buffer (gms_output_buffer, index + 1);
          gms_output_provide_help_hint ();
          glk_put_buffer (gms_output_buffer + index + 1,
                          gms_output_length - index - 1);
        }
      else
        {
          glk_put_buffer (gms_output_buffer, gms_output_length);
          gms_output_provide_help_hint ();
        }

      gms_output_delete ();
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
  assert (gms_output_length <= gms_output_allocation);

  /*
   * See if the character is a backspace.  Magnetic Scrolls games can send
   * backspace characters to the display.  We'll need to handle such
   * characters specially, by taking the last character out of the buffer.
   */
  if (c == '\b')
    {
      if (gms_output_length > 0)
        gms_output_length--;

      return;
    }

  /* Grow the output buffer if necessary, then add the character. */
  for (bytes = gms_output_allocation; bytes < gms_output_length + 1; )
    bytes = bytes == 0 ? 1 : bytes << 1;

  if (bytes > gms_output_allocation)
    {
      gms_output_buffer = gms_realloc (gms_output_buffer, bytes);
      gms_output_allocation = bytes;
    }

  gms_output_buffer[gms_output_length++] = c;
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

static void
gms_header_string (const char *message)
{
  gms_styled_string (style_Header, message);
}

static void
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
  glk_exit ();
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


/*---------------------------------------------------------------------*/
/*  Glk port input functions                                           */
/*---------------------------------------------------------------------*/

/*
 * Input buffer allocated for reading input lines.  The buffer is filled
 * from either an input log, if one is currently being read, or from Glk
 * line input.  We also need an "undo" notification flag.
 */
enum { GMS_INPUTBUFFER_LENGTH = 256 };
static char gms_input_buffer[GMS_INPUTBUFFER_LENGTH];
static int gms_input_length = 0,
           gms_input_cursor = 0,
           gms_undo_notification = FALSE;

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
gms_expand_abbreviations (char *buffer, int size)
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
 * gms_drop_quiet_prompt()
 *
 * After a quiet request the game's blank line and prompt are dropped, so
 * that the prompt it answered stays; anything more it says is printed.
 */
static void
gms_drop_quiet_prompt (void)
{
  int index, prompts = 0;

  gms_quiet_request = FALSE;
  for (index = 0; index < gms_output_length; index++)
    {
      char c = gms_output_buffer[index];

      if (c == '>')
        prompts++;
      else if (c != ' ' && c != '\n')
        break;
    }
  if (index == gms_output_length && prompts <= 1)
    {
      gms_output_delete ();
      gms_output_prompt = TRUE;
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
                               gms_input_buffer, sizeof (gms_input_buffer));
  if (chars > 0)
    {
      glk_set_style (style_Input);
      glk_put_buffer (gms_input_buffer, chars);
      glk_set_style (style_Normal);

      gms_input_length = chars;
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
      glk_put_string_stream (gms_stream.inputlog, gms_input_buffer);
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
  gms_input_buffer[0] = '\n';
  gms_input_length = 1;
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

  command = gms_input_buffer + strspn (gms_input_buffer, "\t ");
  if (command[0] == '\'')
    {
      memmove (command, command + 1, strlen (command));
      return FALSE;
    }

  if (gms_option.abbreviations)
    gms_expand_abbreviations (gms_input_buffer, sizeof (gms_input_buffer));

  if (!gms_option.commands)
    return FALSE;

  if (gms_is_help_request (gms_input_buffer))
    gms_output_register_help_request ();

  if (gms_command_escape (gms_input_buffer, &gms_undo_notification))
    {
      gms_output_silence_help_hints ();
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
    gms_drop_quiet_prompt ();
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

  gms_read_line (gms_input_buffer, sizeof (gms_input_buffer));

  /* An "undo" is logged, and the game sees an empty line. */
  if (gms_command_undo_special (gms_input_buffer))
    {
      gms_log_input ();
      gms_empty_input ();
      gms_undo_notification = TRUE;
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
  gms_input_buffer[strlen (gms_input_buffer) + 1] = '\0';
  gms_input_buffer[strlen (gms_input_buffer)] = '\n';

  /* Note how many characters are buffered after all of the above. */
  gms_input_length = strlen (gms_input_buffer);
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
  if (gms_input_cursor == gms_input_length)
    {
      /*
       * Try to read in more data, and rewind buffer cursor.  As well as
       * reading input, this may set an undo notification.
       */
      gms_buffer_input ();
      gms_input_cursor = 0;

      if (gms_undo_notification)
        {
          /*
           * Clear the undo notification, and discard buffered input (usually
           * just the '\n' placed there when the undo command was recognized).
           */
          gms_undo_notification = FALSE;
          gms_input_length = 0;

          /*
           * Return the special 0, or a blank line if no undo is allowed at
           * this point.
           */
          return trans ? 0 : '\n';
        }
    }

  /* Return the next character from the input buffer. */
  assert (gms_input_cursor < gms_input_length);
  return gms_input_buffer[gms_input_cursor++];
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


/*---------------------------------------------------------------------*/
/*  Glk port event functions                                           */
/*---------------------------------------------------------------------*/

/*
 * gms_event_wait()
 *
 * Process Glk events until one of the expected type arrives.  Return
 * the event of that type.
 */
void
gms_event_wait (glui32 wait_type, event_t * event)
{
  assert (event);

  do
    {
      glk_select (event);

      switch (event->type)
        {
        case evtype_Arrange:
        case evtype_Redraw:
          gms_redraw_all ();
          break;

        case evtype_Timer:
          gms_timer_all ();
          break;

#if defined (GMS_MUSIC)
        case evtype_SoundNotify:
          gms_title_music_notify (event);
          break;
#endif
        }
    }
  while (event->type != wait_type);
}


/*---------------------------------------------------------------------*/
/*  main() and options parsing                                         */
/*---------------------------------------------------------------------*/

/*
 * The following values need to be passed between the startup_code and main
 * functions.
 */
static char *gms_gamefile = NULL,      /* Name of game file. */
            *gms_game_message = NULL;  /* Error message. */


/*
 * gms_startup_code()
 * gms_main()
 *
 * Together, these functions take the place of the original main().  The
 * first one is called from glkunix_startup_code(), to parse and generally
 * handle options.  The second is called from glk_main(), and does the real
 * work of running the game.
 */
/*
 * Reads the value of the option at *argv_index, which must be followed by
 * the value and then the game file, and steps over it.  Sets *value to the
 * number, or to 0 if it isn't a whole number from min to max (the option
 * is then ignored).  Returns FALSE if there is no value before the game
 * file.
 */
static int
gms_number_option (int argc, char *argv[], int *argv_index,
                   long min, long max, long *value)
{
  char *endptr;
  long number;

  if (*argv_index + 1 >= argc - 1)
    return FALSE;
  number = strtol (argv[++*argv_index], &endptr, 10);
  *value = number >= min && number <= max && *endptr == '\0' ? number : 0;
  return TRUE;
}

/* The flags that turn an option off; -ng, for gamma, is not a flag. */
static const struct {
  const char *flag;
  int *option;
} GMS_OFF_FLAGS[] = {
  {"-nc", &gms_option.commands},
  {"-na", &gms_option.abbreviations},
  {"-np", &gms_option.graphics},
  {"-nx", &gms_option.animation},
  {"-ne", &gms_option.prompt},
};

/* Returns whether argument is one of the -nX flags, and acts on it. */
static int
gms_off_flag (const char *argument)
{
  size_t i;

  if (strcmp (argument, "-ng") == 0)
    {
      gms_option.gamma = GAMMA_OFF;
      return TRUE;
    }
  for (i = 0; i < sizeof (GMS_OFF_FLAGS) / sizeof (GMS_OFF_FLAGS[0]); i++)
    {
      if (strcmp (argument, GMS_OFF_FLAGS[i].flag) == 0)
        {
          *GMS_OFF_FLAGS[i].option = FALSE;
          return TRUE;
        }
    }
  return FALSE;
}

static int
gms_startup_code (int argc, char *argv[])
{
  int argv_index;
  long value;

  /* Handle command line arguments. */
  for (argv_index = 1;
       argv_index < argc && argv[argv_index][0] == '-'; argv_index++)
    {
      if (gms_off_flag (argv[argv_index]))
        continue;
      if (strcmp (argv[argv_index], "-sc") == 0)
        {
          if (!gms_number_option (argc, argv, &argv_index, 1, 8, &value))
            return FALSE;
          if (value)
            {
              gms_graphics.pixel = value;
              gms_graphics.pixel_user_set = TRUE;
            }
          continue;
        }
      if (strcmp (argv[argv_index], "-gp") == 0)
        {
          if (!gms_number_option (argc, argv, &argv_index, 1, 100, &value))
            return FALSE;
          if (value)
            gms_graphics.proportion = value;
          continue;
        }
      if (strcmp (argv[argv_index], "-gx") == 0)
        {
          if (!gms_number_option (argc, argv, &argv_index, 1, 65535, &value))
            return FALSE;
          if (value)
            gms_graphics.height_pixels = value;
          continue;
        }
      return FALSE;
    }

  /*
   * Get the name of the game file.  Since we need this in our call from
   * glk_main, we need to keep it in a module static variable.  If the game
   * file name is omitted, then here we'll set the pointer to NULL, and
   * complain about it later in main.  Passing the message string around
   * like this is a nuisance...
   */
  if (argv_index == argc - 1)
    {
      char *slash;

      gms_gamefile = argv[argv_index];
      gms_game_message = NULL;
      /* The story's name is the file's: after the last '/', or failing
         that the last backslash. */
      slash = strrchr (gms_gamefile, '/');
      if (!slash)
        slash = strrchr (gms_gamefile, '\\');
      if (slash)
        garglk_set_story_name (slash + 1);
    }
  else
    {
      gms_gamefile = NULL;
      if (argv_index < argc - 1)
        gms_game_message = "More than one game file was given"
                           " on the command line.";
      else
        gms_game_message = "No game file was given on the command line.";
    }

  /* All startup options were handled successfully. */
  return TRUE;
}

/* The files of a game that isn't in its original form: the text, and the
   graphics and hints files, which may be NULL. */
struct gms_game_files {
  char *text, *graphics, *hints;
};


/*
 * gms_open_main_window()
 *
 * Check the sizes of the interpreter's types, and open the main window and
 * make its stream current.
 */
static void
gms_open_main_window (void)
{
  /* Ensure Magnetic Scrolls internal types have the right sizes. */
  if (!(sizeof (type8) == 1 && sizeof (type8s) == 1
        && sizeof (type16) == 2 && sizeof (type16s) == 2
        && sizeof (type32) == 4 && sizeof (type32s) == 4))
    {
      gms_fatal ("GLK: Types sized incorrectly, recompilation is needed");
      glk_exit ();
    }

  /* Create the main Glk window, and set its stream as current. */
  gms_window.main = glk_window_open (0, 0, 0, wintype_TextBuffer, 0);
  if (!gms_window.main)
    {
      gms_fatal ("GLK: Can't open main window");
      glk_exit ();
    }
  glk_window_clear (gms_window.main);
  glk_set_window (gms_window.main);
  glk_set_style (style_Normal);
}


/*
 * gms_startup_error()
 *
 * Say why the game can't be started, and exit.  With a name, the message is
 * what goes before it and after what goes after it, and an error number
 * that isn't 0 is told after them.
 */
static void
gms_startup_error (const char *message, const char *name, const char *after,
                   int error)
{
  gms_header_string ("Glk Magnetic Error\n\n");
  gms_normal_string (message);
  if (name)
    {
      gms_normal_string (name);
      gms_normal_string (after);
      if (error != 0)
        {
          gms_normal_string (": ");
          gms_normal_string (strerror (error));
        }
    }
  gms_normal_char ('\n');
  glk_exit ();
}


/*
 * gms_find_game()
 *
 * Find the game the player asked for.  A game in its original form, such
 * as the resource files of a Magnetic Windows game, is converted in memory
 * into original, and the function returns TRUE.  Anything else is a .mag
 * file, with optional .gfx and .hnt files next to it, whose names it sets
 * in files.  Exits if there is no game.
 */
static int
gms_find_game (struct ms_loaded_game *original, struct gms_game_files *files)
{
  /* If there's a problem with the game file, complain now. */
  if (!gms_gamefile)
    {
      assert (gms_game_message);
      gms_startup_error (gms_game_message, NULL, NULL, 0);
    }

  if (ms_original_name_matches (gms_gamefile))
    {
      char message[256];

      if (!ms_load_original (gms_gamefile, original,
                             message, sizeof (message)))
        gms_startup_error (message, NULL, NULL, 0);
      return TRUE;
    }

  /*
   * Given the basic game name, try to come up with usable text, graphics,
   * and hints filenames.  The graphics and hints files may be null, but the
   * text file may not.
   */
  errno = 0;
  gms_establish_filenames (gms_gamefile,
                           &files->text, &files->graphics, &files->hints);
  if (!files->text)
    {
      assert (!files->graphics && !files->hints);
      gms_startup_error ("Can't find or open game '", gms_gamefile,
                         "[.mag|.MAG]'", errno);
    }
  return FALSE;
}


/*
 * gms_load_game()
 *
 * Find the game, open the status window, and load the game into the
 * interpreter.  Returns what ms_init() does: MS_INIT_GRAPHICS if the game
 * and its pictures were loaded, MS_INIT_TEXT if the pictures were not.  Takes the title the game
 * doesn't show itself into title and tune.  Exits if the game can't be
 * loaded.
 */
static int
gms_load_game (struct gms_game_files *files, struct ms_title_screen *title,
               struct ms_title_tune *tune)
{
  struct ms_loaded_game original;
  int is_original, status, error;

  memset (&original, 0, sizeof (original));
  is_original = gms_find_game (&original, files);

  /* Set the possibility of pictures depending on graphics file. */
  if (files->graphics || original.gfx)
    {
      /*
       * Check Glk library capabilities, and note pictures are impossible if
       * the library can't offer both graphics and timers.  We need timers to
       * create the background "thread" for picture updates.
       */
      gms_graphics.possible = glk_gestalt (gestalt_Graphics, 0)
                              && glk_gestalt (gestalt_Timer, 0);
    }
  else
    gms_graphics.possible = FALSE;


  /*
   * If pictures are impossible, clear pictures enabled flag.  That is, act
   * as if -np was given on the command line, even though it may not have
   * been.  If pictures are impossible, they can never be enabled.
   */
  if (!gms_graphics.possible)
    gms_option.graphics = FALSE;

  /* Try to create a one-line status window.  We can live without it. */
  glk_stylehint_set (wintype_TextGrid, style_User1, stylehint_ReverseColor, 1);
  gms_window.status = glk_window_open (gms_window.main,
                                       winmethod_Above | winmethod_Fixed,
                                       1, wintype_TextGrid, 0);

  /* Seed the random number generator. */
  ms_seed (time (NULL));

  /*
   * Load the game.  If no graphics are possible, then passing the NULL to
   * ms_init() runs a game without graphics.
   */
  errno = 0;
  if (is_original)
    {
      status = ms_init_mem (original.mag, original.mag_size,
                            gms_graphics.possible ? original.gfx : NULL,
                            original.gfx_size,
                            original.hnt, original.hnt_size,
                            original.snd, original.snd_size);
      error = errno;

      /* ms_init_mem() copied what it keeps; the header is all we need. */
      if (status != MS_INIT_FAILED && original.mag_size >= MS_MAG_HEADER_SIZE)
        gms_gameid_identify_header (original.mag);
      gms_tables.map = original.map;
      gms_tables.map_size = original.map_size;
      gms_tables.hotspots = original.hot;
      gms_tables.hotspots_size = original.hot_size;
      original.hot = NULL;
      original.map = NULL;
      /* The title, and the disk the title music is on, are kept until the
         title is over. */
      *title = original.title_screen;
      *tune = original.title_tune;
      original.title_screen.rgb = NULL;
      original.title_tune.disk = NULL;
      ms_free_loaded_game (&original);
    }
  else
    {
      char *sound_file = gms_sound_filename (files->text);

      assert (!gms_graphics.possible || files->graphics);
      status = ms_init (files->text,
                        gms_graphics.possible ? files->graphics : NULL,
                        files->hints, sound_file);
      error = errno;
      free (sound_file);
    }

  /* Look for a complete failure to load the game. */
  if (status == MS_INIT_FAILED)
    {
      gms_window_close (&gms_window.status);
      ms_freemem ();
      gms_startup_error ("Can't load game '", gms_gamefile, "'", error);
    }

  /* Try to identify the game from its text file header. */
  if (!is_original)
    gms_gameid_identify_game (files->text);
  return status;
}


/*
 * gms_print_banner()
 *
 * Print a short banner, and say if the pictures couldn't be loaded.
 */
static void
gms_print_banner (int load_status)
{
  gms_header_string ("\nMagnetic Scrolls Interpreter, version "
                     GMS_INTERPRETER_VERSION "\n");
  gms_banner_string ("Written by Niclas Karlsson\n"
                     "Glk interface by Simon Baldwin\n\n");

  /* Look for failure to load just game graphics. */
  if (gms_graphics.possible && load_status == MS_INIT_TEXT)
    {
      /*
       * Output a warning if graphics failed, but the main game text
       * initialized okay.
       */
      gms_standout_string ("Error: Unable to open graphics file\n"
                           "Continuing without pictures...\n\n");

      gms_graphics.possible = FALSE;
    }
}


/*
 * gms_close_stream()
 *
 * Close a stream if it is open, and forget it.
 */
static void
gms_close_stream (strid_t *stream)
{
  if (*stream)
    {
      glk_stream_close (*stream, NULL);
      *stream = NULL;
    }
}


/*
 * gms_shutdown()
 *
 * Tidy up after the game has ended.
 */
static void
gms_shutdown (struct gms_game_files *files)
{
  /* Handle any updated status and pending buffered output. */
  gms_status_notify ();
  gms_output_flush ();

  /* Turn off any background graphics "thread". */
  gms_graphics_stop ();

  /* Free interpreter allocated memory. */
  ms_freemem ();

  /*
   * Free any temporary memory that may have been used by graphics and hints.
   */
  gms_graphics_cleanup ();
  gms_hints_cleanup ();

  /* Close any open transcript, input log, and/or read log. */
  gms_close_stream (&gms_stream.transcript);
  gms_close_stream (&gms_stream.inputlog);
  gms_close_stream (&gms_stream.readlog);

  /* Free the text file path, and any graphics/hints file path. */
  free (files->text);
  free (files->graphics);
  free (files->hints);
}


/*
 * gms_main()
 *
 * Load the game, show its title, run it, and tidy up.
 */
static void
gms_main (void)
{
  struct gms_game_files files;
  struct ms_title_screen title;
  struct ms_title_tune title_tune;
  int load_status, is_running;

  memset (&files, 0, sizeof (files));
  memset (&title, 0, sizeof (title));
  memset (&title_tune, 0, sizeof (title_tune));

  gms_open_main_window ();
  load_status = gms_load_game (&files, &title, &title_tune);
  gms_print_banner (load_status);

  /* Show a title picture that the game doesn't show itself. */
  gms_show_titles (&title, &title_tune);
  free (title.rgb);
  free (title_tune.disk);

  /* Run the game opcodes -- ms_rungame() returns FALSE on game end. */
  do
    {
      is_running = ms_rungame ();
      glk_tick ();
    }
  while (is_running);

  gms_shutdown (&files);
}


/*---------------------------------------------------------------------*/
/*  Linkage between Glk entry/exit calls and the Magnetic interpreter  */
/*---------------------------------------------------------------------*/

/*
 * Safety flags, to ensure we always get startup before main, and that
 * we only get a call to main once.
 */
static int gms_startup_called = FALSE,
           gms_main_called = FALSE;

/*
 * glk_main()
 *
 * Main entry point for Glk.  Here, all startup is done, and we call our
 * function to run the game.
 */
void
glk_main (void)
{
  assert (gms_startup_called && !gms_main_called);
  gms_main_called = TRUE;

  /* Call the interpreter main function. */
  gms_main ();
}


/*---------------------------------------------------------------------*/
/*  Glk linkage relevant only to the UNIX platform                     */
/*---------------------------------------------------------------------*/
#ifdef MAGNETIC_GLKUNIX

#include "glkstart.h"

/*
 * Glk arguments for UNIX versions of the Glk interpreter.
 */
glkunix_argumentlist_t glkunix_arguments[] = {
  {(char *) "-nc", glkunix_arg_NoValue,
   (char *) "-nc        No local handling for Glk special commands"},
  {(char *) "-na", glkunix_arg_NoValue,
   (char *) "-na        Turn off abbreviation expansions"},
  {(char *) "-np", glkunix_arg_NoValue,
   (char *) "-np        Turn off pictures"},
  {(char *) "-ng", glkunix_arg_NoValue,
   (char *) "-ng        Turn off automatic gamma correction on pictures"},
  {(char *) "-nx", glkunix_arg_NoValue,
   (char *) "-nx        Turn off picture animations"},
  {(char *) "-ne", glkunix_arg_NoValue,
   (char *) "-ne        Turn off additional interpreter prompt"},
  {(char *) "-sc", glkunix_arg_ValueFollows,
   (char *) "-sc        Scale pictures by integer value (1-8)"},
  {(char *) "-gp", glkunix_arg_ValueFollows,
   (char *) "-gp        Percentage of the window for pictures (1-100)"},
  {(char *) "-gx", glkunix_arg_ValueFollows,
   (char *) "-gx        Height of the picture window in pixels"},
  {(char *) "", glkunix_arg_ValueCanFollow,
   (char *) "filename   game to run"},
  {NULL, glkunix_arg_End, NULL}
};


/*
 * glkunix_startup_code()
 *
 * Startup entry point for UNIX versions of Glk interpreter.  Glk will
 * call glkunix_startup_code() to pass in arguments.  On startup, we call
 * our function to parse arguments and generally set stuff up.
 */
int
glkunix_startup_code (glkunix_startup_t * data)
{
  assert (!gms_startup_called);
  gms_startup_called = TRUE;

  garglk_set_program_name("Magnetic 2.3");
  garglk_set_program_info(
      "Magnetic 2.3 by Niclas Karlsson, David Kinder,\n"
      "Stefan Meier, and Paul David Doherty.\n"
      "Glk port by Simon Baldwin.\n"
      "Gargoyle tweaks by Tor Andersson.\n");

  return gms_startup_code (data->argc, data->argv);
}
#endif /* MAGNETIC_GLKUNIX */

#ifdef SPATTERLIGHT

type32 spatterlight_rseed(type32 seed)
{
    if (gli_determinism)
      return 1234;
    else
      return seed;
}

#endif
