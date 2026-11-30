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
 * This module contains the the Glk porting layer for the Magnetic
 * Scrolls interpreter.  It defines the Glk arguments list structure,
 * the entry points for the Glk library framework to use, and all
 * platform-abstracted I/O to link to Glk's I/O.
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

/*
 * We use a maximum of five Glk windows, one for status, one for pictures,
 * two for hints, and one for everything else.  The status and pictures
 * windows may be NULL, depending on user selections and the capabilities
 * of the Glk library.  The hints windows will normally be NULL, except
 * when in the hints subsystem.
 */
winid_t gms_main_window = NULL,
               gms_status_window = NULL,
               gms_graphics_window = NULL,
               gms_hint_menu_window = NULL,
               gms_hint_text_window = NULL;

/*
 * Transcript stream and input log.  These are NULL if there is no current
 * collection of these strings.
 */
strid_t gms_transcript_stream = NULL,
               gms_inputlog_stream = NULL;

/* Input read log stream, for reading back an input log. */
strid_t gms_readlog_stream = NULL;

/* Note about whether graphics is possible, or not. */
int gms_graphics_possible = TRUE;

/* Options that may be turned off or set by command line flags. */
int gms_graphics_enabled = TRUE;
enum gms_gamma gms_gamma_mode = GAMMA_NORMAL;
int gms_animation_enabled = TRUE,
           gms_prompt_enabled = TRUE,
           gms_abbreviations_enabled = TRUE,
           gms_commands_enabled = TRUE;

/* Magnetic Scrolls standard input prompt string. */
static const char * const GMS_INPUT_PROMPT = ">";

/* Forward declaration of event wait function. */


/*---------------------------------------------------------------------*/
/*  Glk port utility functions                                         */
/*---------------------------------------------------------------------*/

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
  if (!gms_main_window)
    {
      fprintf (stderr, "\n\nINTERNAL ERROR: %s\n", string);

      fprintf (stderr, "\nPlease record the details of this error, try to"
                       " note down everything you did to cause it, and email"
                       " this information to simon_baldwin@yahoo.com.\n\n");
      return;
    }

  /* Cancel all possible pending window input events. */
  glk_cancel_line_event (gms_main_window, NULL);
  glk_cancel_char_event (gms_main_window);
  if (gms_hint_menu_window)
    {
      glk_cancel_char_event (gms_hint_menu_window);
      glk_window_close (gms_hint_menu_window, NULL);
    }
  if (gms_hint_text_window)
    {
      glk_cancel_char_event (gms_hint_text_window);
      glk_window_close (gms_hint_text_window, NULL);
    }

  /* Print a message indicating the error. */
  glk_set_window (gms_main_window);
  glk_set_style (style_Normal);
  glk_put_string ("\n\nINTERNAL ERROR: ");
  glk_put_string ((char *) string);

  glk_put_string ("\n\nPlease record the details of this error, try to"
                  " note down everything you did to cause it, and email"
                  " this information to simon_baldwin@yahoo.com.\n\n");
}


/*
 * gms_malloc()
 * gms_realloc()
 *
 * Non-failing malloc and realloc; call gms_fatal and exit if memory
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
#ifndef GLK_MODULE_IMAGE
static glui32
glk_image_draw (winid_t win, glui32 image, glsi32 val1, glsi32 val2)
{
  return FALSE;
}
static glui32
glk_image_draw_scaled (winid_t win, glui32 image, glsi32 val1, glsi32 val2,
                       glui32 width, glui32 height)
{
  return FALSE;
}
static glui32
glk_image_get_info (glui32 image, glui32 * width, glui32 * height)
{
  return FALSE;
}
static void
glk_window_flow_break (winid_t win)
{
}
static void
glk_window_erase_rect (winid_t win, glsi32 left, glsi32 top,
                       glui32 width, glui32 height)
{
}
static void
glk_window_fill_rect (winid_t win, glui32 color, glsi32 left, glsi32 top,
                      glui32 width, glui32 height)
{
}
static void
glk_window_set_background_color (winid_t win, glui32 color)
{
}
#endif


/*---------------------------------------------------------------------*/
/*  Glk port CRC functions                                             */
/*---------------------------------------------------------------------*/

/* CRC table initialization polynomial. */
static const glui32 GMS_CRC_POLYNOMIAL = 0xedb88320;


/*
 * gms_get_buffer_crc()
 *
 * Return the CRC of the bytes in buffer[0..length-1].
 *
 * This algorithm is taken from the PNG specification, version 1.0.
 */
glui32
gms_get_buffer_crc (const void *void_buffer, size_t length)
{
  static int is_initialized = FALSE;
  static glui32 crc_table[UCHAR_MAX + 1];

  const char *buffer = (const char *) void_buffer;
  glui32 crc;
  size_t index;

  /* Build the static CRC lookup table on first call. */
  if (!is_initialized)
    {
      for (index = 0; index < UCHAR_MAX + 1; index++)
        {
          int bit;

          crc = (glui32) index;
          for (bit = 0; bit < CHAR_BIT; bit++)
            crc = crc & 1 ? GMS_CRC_POLYNOMIAL ^ (crc >> 1) : crc >> 1;

          crc_table[index] = crc;
        }

      is_initialized = TRUE;

      /* CRC lookup table self-test, after is_initialized set -- recursion. */
      assert (gms_get_buffer_crc ("123456789", 9) == 0xcbf43926);
    }

  /*
   * Start with all ones in the crc, then update using table entries.  Xor
   * with all ones again, finally, before returning.
   */
  crc = 0xffffffff;
  for (index = 0; index < length; index++)
    crc = crc_table[(crc ^ buffer[index]) & UCHAR_MAX] ^ (crc >> CHAR_BIT);
  return crc ^ 0xffffffff;
}


/*---------------------------------------------------------------------*/
/*  Glk port game identification data and identification functions     */
/*---------------------------------------------------------------------*/

/*
 * The game's name, suitable for printing out on a status line, or other
 * location where game information is relevant.  Set on game startup, by
 * identifying the game from its text file header.
 */
static const char *gms_gameid_game_name = NULL;


/*
 * The following game database is built from Generic/games.txt, and is used
 * to identify the game being run.  Magnetic Scrolls games don't generally
 * supply a status line, so this data can be used instead.
 */
typedef const struct {
  const type32 undo_size;   /* Header word at offset 0x22 */
  const type32 undo_pc;     /* Header word at offset 0x26 */
  const char * const name;  /* Game title and platform */
} gms_game_table_t;
typedef gms_game_table_t *gms_game_tableref_t;

static gms_game_table_t GMS_GAME_TABLE[] = {
  {0x2100, 0x427e, "Corruption v1.11 (Amstrad CPC)"},
  {0x2100, 0x43a0, "Corruption v1.11 (Archimedes)"},
  {0x2100, 0x43a0, "Corruption v1.11 (DOS)"},
  {0x2100, 0x4336, "Corruption v1.11 (Commodore 64)"},
  {0x2100, 0x4222, "Corruption v1.11 (Spectrum +3)"},
  {0x2100, 0x4350, "Corruption v1.12 (Archimedes)"},
  {0x2500, 0x6624, "Corruption v1.12 (DOS, Magnetic Windows)"},

  {0x2300, 0x3fa0, "Fish v1.02 (DOS)"},
  {0x2400, 0x4364, "Fish v1.03 (Spectrum +3)"},
  {0x2300, 0x3f72, "Fish v1.07 (Commodore 64)"},
  {0x2200, 0x3f9c, "Fish v1.08 (Archimedes)"},
  {0x2a00, 0x583a, "Fish v1.10 (DOS, Magnetic Windows)"},

  {0x5000, 0x6c30, "Guild v1.0 (Amstrad CPC)"},
  {0x5000, 0x6cac, "Guild v1.0 (Commodore 64)"},
  {0x5000, 0x6d5c, "Guild v1.1 (DOS)"},
  {0x3300, 0x698a, "Guild v1.3 (Archimedes)"},
  {0x3200, 0x6772, "Guild v1.3 (Spectrum +3)"},
  {0x3400, 0x6528, "Guild v1.3 (DOS, Magnetic Windows)"},

  {0x2b00, 0x488c, "Jinxter v1.05 (Commodore 64)"},
  {0x2c00, 0x4a08, "Jinxter v1.05 (DOS)"},
  {0x2c00, 0x487a, "Jinxter v1.05 (Spectrum +3)"},
  {0x2c00, 0x4a56, "Jinxter v1.10 (DOS)"},
  {0x2b00, 0x4924, "Jinxter v1.22 (Amstrad CPC)"},
  {0x2c00, 0x4960, "Jinxter v1.30 (Archimedes)"},

  {0x1600, 0x3940, "Myth v1.0 (Commodore 64)"},
  {0x1500, 0x3a0a, "Myth v1.0 (DOS)"},

  {0x3600, 0x42cc, "Pawn v2.3 (Amstrad CPC)"},
  {0x3600, 0x4420, "Pawn v2.3 (Archimedes)"},
  {0x3600, 0x3fb0, "Pawn v2.3 (Commodore 64)"},
  {0x3600, 0x4420, "Pawn v2.3 (DOS)"},
  {0x3900, 0x42e4, "Pawn v2.3 (Spectrum 128)"},
  {0x3900, 0x42f4, "Pawn v2.4 (Spectrum +3)"},

  {0x3900, 0x75f2, "Wonderland v1.21 (DOS, Magnetic Windows)"},
  {0x3900, 0x75f8, "Wonderland v1.27 (Archimedes)"},
  {0, 0, NULL}
};


/*
 * gms_gameid_lookup_game()
 *
 * Look up and return the game table entry given a game's undo size and
 * undo pc values.  Returns the entry, or NULL if not found.
 */
static gms_game_tableref_t
gms_gameid_lookup_game (type32 undo_size, type32 undo_pc)
{
  gms_game_tableref_t game;

  for (game = GMS_GAME_TABLE; game->name; game++)
    {
      if (game->undo_size == undo_size && game->undo_pc == undo_pc)
        break;
    }

  return game->name ? game : NULL;
}


/*
 * gms_gameid_read_uint32()
 *
 * Endian-safe unsigned 32 bit integer read from game text file.  Returns
 * 0 on error, a known unused table value.
 */
static type32
gms_gameid_read_uint32 (int offset, FILE *stream)
{
  unsigned char buffer[4];

  if (fseek (stream, offset, SEEK_SET) != 0)
    return 0;
  if (fread (buffer, 1, sizeof (buffer), stream) != sizeof (buffer))
    return 0;

  return buffer[0] << 24 | buffer[1] << 16 | buffer[2] << 8 | buffer[3];
}


/*
 * gms_gameid_identify_header()
 *
 * As gms_gameid_identify_game(), but from the first 42 bytes of the game
 * text, for games built in memory from original media.
 */
static void
gms_gameid_identify_header (const type8 *header)
{
  type32 undo_size, undo_pc;
  gms_game_tableref_t game;

  undo_size = (type32) header[0x22] << 24 | header[0x23] << 16
              | header[0x24] << 8 | header[0x25];
  undo_pc = (type32) header[0x26] << 24 | header[0x27] << 16
            | header[0x28] << 8 | header[0x29];
  game = gms_gameid_lookup_game (undo_size, undo_pc);
  gms_gameid_game_name = game ? game->name : NULL;
}


/*
 * gms_gameid_identify_game()
 *
 * Identify a game from its text file header, and cache the game's name for
 * later queries.  Sets the cache to NULL if not found.
 */
static void
gms_gameid_identify_game (const char *text_file)
{
  FILE *stream;
  assert (text_file);

  stream = fopen (text_file, "r");
  if (stream)
    {
      type32 undo_size, undo_pc;
      gms_game_tableref_t game;

      /* Read the game's signature undo size and undo pc values. */
      undo_size = gms_gameid_read_uint32 (0x22, stream);
      undo_pc = gms_gameid_read_uint32 (0x26, stream);
      fclose (stream);

      /* Search for these values in the table, and set game name if found. */
      game = gms_gameid_lookup_game (undo_size, undo_pc);
      gms_gameid_game_name = game ? game->name : NULL;
    }
  else
    gms_gameid_game_name = NULL;
}


/*
 * gms_gameid_get_game_name()
 *
 * Return the name of the game, or NULL if not identifiable.
 */
static const char *
gms_gameid_get_game_name (void)
{
  return gms_gameid_game_name;
}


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
  assert (gms_status_window);

  glk_window_get_size (gms_status_window, &width, &height);
  if (height > 0)
    {
      glk_window_clear (gms_status_window);
      glk_window_move_cursor (gms_status_window, 0, 0);
      glk_set_window (gms_status_window);

#ifdef GARGLK
      glk_set_style(style_User1);
      for (glui32 row = 0; row < height; row++) {
        glk_window_move_cursor (gms_status_window, 0, row);
        for (glui32 index = 0; index < width; index++) {
          glk_put_char (' ');
        }
      }
      glk_window_move_cursor (gms_status_window, 1, 0);
#endif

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
                glk_window_move_cursor (gms_status_window, width - 11, 0);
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

      glk_set_window (gms_main_window);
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
static void
gms_status_notify (void)
{
  if (gms_status_window)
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
static void
gms_status_redraw (void)
{
  if (gms_status_window)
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
      parent = glk_window_get_parent (gms_status_window);
      glk_window_set_arrangement (parent,
                                  winmethod_Above | winmethod_Fixed,
                                  gms_compass_is_shown ()
                                  ? GMS_COMPASS_ROWS : 1, NULL);

      gms_status_update ();
    }
}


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

  if (window == MS_WINDOW_COMPASS && gms_status_window)
    {
      gms_compass_enabled = !gms_compass_enabled;
      gms_compass_arrange ();

      message = gms_compass_enabled ? "[The compass is now on.]\n"
                                    : "[The compass is now off.]\n";
    }
  else if ((window == MS_WINDOW_INVENTORY || window == MS_WINDOW_ROOM)
           && gms_items_possible ())
    {
      gms_items_enabled = !gms_items_enabled;
      gms_items_arrange ();

      message = gms_items_enabled ? "[The items window is now on.]\n"
                                  : "[The items window is now off.]\n";
    }
  else if (window == MS_WINDOW_MAP && gms_map_possible ())
    {
      gms_map_enabled = !gms_map_enabled;
      gms_map_arrange ();

      message = gms_map_enabled ? "[The map is now on.]\n"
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
static void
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
 * gms_read_line()
 *
 * Read a line from the main window into the buffer, which gets a
 * terminating NUL.  A click on the compass, on a name in the items window
 * or on something in the picture ends the input with the command for it instead, replacing anything typed.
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
static int gms_quiet_request = FALSE;
static char gms_held_input[256] = "";

static void
gms_read_line (char *buffer, size_t size)
{
  int mouse, links, items, echo;
  int mouse_requested = FALSE, link_requested = FALSE;
  int item_requested = FALSE, clicked = FALSE;
  int map = FALSE, map_requested = FALSE;
  event_t event;

  gms_items_arrange ();
  gms_items_update ();
  gms_map_arrange ();
  gms_map_update (FALSE);
  gms_map_blink (TRUE);

  mouse = gms_hotspots && gms_graphics_window
          && gms_graphics_are_displayed ()
          && glk_gestalt (gestalt_MouseInput, wintype_Graphics);
  links = gms_compass_is_shown () && gms_compass_links_possible ();
  items = gms_items_window && gms_compass_links_possible ();
  map = gms_map_window != NULL
        && glk_gestalt (gestalt_MouseInput, wintype_Graphics);
  echo = (mouse || links || items || map)
         && glk_gestalt (gestalt_LineInputEcho, 0);

  if (echo)
    glk_set_echo_line_event (gms_main_window, 0);
  snprintf (buffer, size, "%s", gms_held_input);
  gms_held_input[0] = '\0';
  glk_request_line_event (gms_main_window, buffer, size - 1, strlen (buffer));

  for (;;)
    {
      if (mouse && !mouse_requested)
        {
          glk_request_mouse_event (gms_graphics_window);
          mouse_requested = TRUE;
        }
      if (map && !map_requested)
        {
          glk_request_mouse_event (gms_map_window);
          map_requested = TRUE;
        }
      if (links && !link_requested)
        {
          glk_request_hyperlink_event (gms_status_window);
          link_requested = TRUE;
        }
      if (items && !item_requested)
        {
          glk_request_hyperlink_event (gms_items_window);
          item_requested = TRUE;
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
          if (event.win == gms_map_window && map)
            {
              map_requested = FALSE;
              clicked = gms_click_map (event.val1, event.val2, buffer, size);
            }
          else if (event.win == gms_graphics_window)
            {
              mouse_requested = FALSE;
              clicked = gms_click_picture (event.val1, event.val2,
                                           buffer, size);
            }
          break;

        case evtype_Hyperlink:
          if (event.win == gms_status_window)
            {
              link_requested = FALSE;
              clicked = gms_click_compass (event.val1, buffer, size);
            }
          else if (event.win == gms_items_window)
            {
              item_requested = FALSE;
              clicked = gms_click_item (event.val1, buffer, size);
            }
          break;
        }

      if (clicked || event.type == evtype_LineInput)
        break;
    }

  gms_map_blink (FALSE);

  if (clicked)
    {
      /*
       * Cancelling stores what was typed so far in the buffer, so the
       * command is built in a second one and copied over afterwards.
       */
      char command[80];
      event_t cancelled;

      snprintf (command, sizeof (command), "%s", buffer);
      glk_cancel_line_event (gms_main_window, &cancelled);
      if (!command[0] && echo)
        {
          size_t typed = cancelled.val1 < size - 1 ? cancelled.val1 : size - 1;

          if (typed >= sizeof (gms_held_input))
            typed = sizeof (gms_held_input) - 1;
          memcpy (gms_held_input, buffer, typed);
          gms_held_input[typed] = '\0';
          gms_quiet_request = TRUE;
          clicked = FALSE;
          echo = FALSE;
        }
      snprintf (buffer, size, "%s", command);
    }
  else
    {
      assert (event.val1 <= size - 1);
      buffer[event.val1] = '\0';
    }

  if (mouse_requested)
    glk_cancel_mouse_event (gms_graphics_window);
  if (map_requested)
    glk_cancel_mouse_event (gms_map_window);
  if (link_requested)
    glk_cancel_hyperlink_event (gms_status_window);
  if (item_requested)
    glk_cancel_hyperlink_event (gms_items_window);

  if (echo || clicked)
    {
      glk_set_style (style_Input);
      glk_put_string (buffer);
      glk_set_style (style_Normal);
      glk_put_char ('\n');
    }
  if (echo || gms_quiet_request)
    glk_set_echo_line_event (gms_main_window, 1);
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
static void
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
 * gms_standout_char()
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

static void
gms_standout_char (char c)
{
  gms_styled_char (style_Emphasized, c);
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
ms_fatal (type8s * string)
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
/*  Glk port music functions                                           */
/*---------------------------------------------------------------------*/

#if defined (SPATTERLIGHT)

/*
 * Wonderland has six tunes.  Each is a
 * MIDI file, and Glk plays sounds from files, so a tune is written, the
 * first time the game asks for it, to the end of one temporary file that
 * is kept for the session.
 *
 * A tune is played once.  Whether the original programs repeated it has
 * not been looked into.
 */
enum { GMS_MUSIC_CACHE = 16 };

static struct {
  type32 length, sum;
  glui32 sound;
} gms_music_cache[GMS_MUSIC_CACHE];
static int gms_music_count = 0;
static char gms_music_path[1024];
static schanid_t gms_music_channel = NULL;


/*
 * gms_music_write()
 *
 * Add a tune to the temporary file.  The MIDI file says nothing about how
 * fast it is to be played, so the tempo, in beats a minute, is put in as
 * the first event of the track.  Returns the place and the length of the
 * tune in the file, or FALSE.
 */
static int
gms_music_write (const type8 *midi_data, type32 length, type16 tempo,
                 glui32 *offset, glui32 *file_length)
{
  type8 header[22], event[7];
  type32 track, beat;
  size_t extra = 0;
  long start;
  FILE *stream;

  if (length < sizeof (header) || memcmp (midi_data, "MThd", 4) != 0
      || memcmp (midi_data + 14, "MTrk", 4) != 0)
    return FALSE;

  if (!gms_music_path[0])
    {
      const char *folder = getenv ("TMPDIR");
      int descriptor;

      if (!folder || !folder[0])
        folder = "/tmp";
      snprintf (gms_music_path, sizeof (gms_music_path),
                "%s%smagneticmusicXXXXXX.mid", folder,
                folder[strlen (folder) - 1] == '/' ? "" : "/");
      descriptor = mkstemps (gms_music_path, 4);
      if (descriptor < 0)
        {
          gms_music_path[0] = '\0';
          return FALSE;
        }
      close (descriptor);
    }

  memcpy (header, midi_data, sizeof (header));
  if (tempo > 0)
    {
      /* Set tempo: the length of a beat in microseconds. */
      beat = 60000000 / tempo;
      event[0] = 0x00;
      event[1] = 0xff;
      event[2] = 0x51;
      event[3] = 0x03;
      event[4] = (beat >> 16) & 0xff;
      event[5] = (beat >> 8) & 0xff;
      event[6] = beat & 0xff;
      extra = sizeof (event);

      track = ((type32) header[18] << 24 | (type32) header[19] << 16
               | (type32) header[20] << 8 | header[21]) + extra;
      header[18] = (track >> 24) & 0xff;
      header[19] = (track >> 16) & 0xff;
      header[20] = (track >> 8) & 0xff;
      header[21] = track & 0xff;
    }

  stream = fopen (gms_music_path, "ab");
  if (!stream)
    return FALSE;
  fseek (stream, 0, SEEK_END);
  start = ftell (stream);
  if (start < 0
      || fwrite (header, 1, sizeof (header), stream) != sizeof (header)
      || fwrite (event, 1, extra, stream) != extra
      || fwrite (midi_data + sizeof (header), 1, length - sizeof (header),
                 stream) != length - sizeof (header))
    {
      fclose (stream);
      return FALSE;
    }
  if (fclose (stream) != 0)
    return FALSE;

  *offset = (glui32) start;
  *file_length = length + (glui32) extra;
  return TRUE;
}


/*
 * gms_music_sound()
 *
 * Return the Glk sound for a tune, making it if this is the first time
 * the tune is asked for, or 0 if there is none to be had.
 */
static glui32
gms_music_sound (const type8 *midi_data, type32 length, type16 tempo)
{
  type32 sum = tempo, index;
  glui32 offset, file_length, sound;
  int entry;

  for (index = 0; index < length; index++)
    sum = sum * 31 + midi_data[index];

  for (entry = 0; entry < gms_music_count; entry++)
    {
      if (gms_music_cache[entry].length == length
          && gms_music_cache[entry].sum == sum)
        return gms_music_cache[entry].sound;
    }

  if (!gms_music_write (midi_data, length, tempo, &offset, &file_length))
    return 0;
  sound = gli_add_resource_from_path (giblorb_ID_Snd, gms_music_path,
                                      offset, file_length);
  if (sound != 0 && gms_music_count < GMS_MUSIC_CACHE)
    {
      gms_music_cache[gms_music_count].length = length;
      gms_music_cache[gms_music_count].sum = sum;
      gms_music_cache[gms_music_count].sound = sound;
      gms_music_count++;
    }
  return sound;
}


/*
 * The Amiga's title music: the tune that The Pawn, Jinxter, Corruption and
 * Fish! play while their title picture is up.  The loader makes a WAV file
 * of it, by running the program that played it.  The tunes have no end:
 * each plays up to some point and then goes back, not always to the start.
 * So the file is written out as two, one after the other: what comes
 * before the place the tune goes back to, played once, and the rest,
 * played round and round after it until the key is pressed.
 */
enum { GMS_TITLE_MUSIC_NOTIFY = 0x7469746c, GMS_WAV_HEADER = 44 };

static char gms_title_music_path[1024];
static glui32 gms_title_music_round = 0;
static int gms_title_music_playing = FALSE;


/*
 * gms_title_music_part()
 *
 * Write a part of the sound of a WAV file as a WAV file of its own, and
 * make a Glk sound of it.
 */
static glui32
gms_title_music_part (FILE *stream, const type8 *wav, type32 from, type32 to)
{
  type8 header[GMS_WAV_HEADER];
  type32 length = to - from, riff = length + GMS_WAV_HEADER - 8;
  long start = ftell (stream);
  int index;

  memcpy (header, wav, sizeof (header));
  for (index = 0; index < 4; index++)
    {
      header[4 + index] = (type8) (riff >> (8 * index));
      header[40 + index] = (type8) (length >> (8 * index));
    }
  if (start < 0 || fwrite (header, 1, sizeof (header), stream) != sizeof (header)
      || fwrite (wav + from, 1, length, stream) != length
      || fflush (stream) != 0)
    return 0;
  return gli_add_resource_from_path (giblorb_ID_Snd, gms_title_music_path,
                                     (glui32) start,
                                     length + GMS_WAV_HEADER);
}


/*
 * gms_title_music_wanted()
 *
 * Whether the game may have title music, and it can be played.
 */
static int
gms_title_music_wanted (const struct ms_loaded_game *game)
{
  return game && game->music_disk && glk_gestalt (gestalt_Sound, 0)
         && glk_gestalt (gestalt_Sound2, 0);
}


/*
 * gms_title_music_start()
 *
 * Start the title music of the game, if it has any.  Making it takes a
 * fraction of a second, longer in a build that isn't optimised.
 */
static void
gms_title_music_start (const struct ms_loaded_game *game)
{
  const char *folder = getenv ("TMPDIR");
  type32 length, repeat;
  type8 *wav;
  glui32 once = 0, round = 0;
  int descriptor;
  FILE *stream;

  if (!gms_title_music_wanted (game))
    return;
  wav = ms_title_music (game, &length, &repeat);
  if (!wav)
    return;
  if (length <= GMS_WAV_HEADER || (repeat != 0 && repeat < GMS_WAV_HEADER)
      || repeat >= length)
    {
      free (wav);
      return;
    }

  if (!folder || !folder[0])
    folder = "/tmp";
  snprintf (gms_title_music_path, sizeof (gms_title_music_path),
            "%s%smagnetictitleXXXXXX.wav", folder,
            folder[strlen (folder) - 1] == '/' ? "" : "/");
  descriptor = mkstemps (gms_title_music_path, 4);
  stream = descriptor < 0 ? NULL : fdopen (descriptor, "wb");
  if (!stream)
    {
      if (descriptor >= 0)
        close (descriptor);
      gms_title_music_path[0] = '\0';
      free (wav);
      return;
    }

  if (repeat == 0)
    once = gms_title_music_part (stream, wav, GMS_WAV_HEADER, length);
  else
    {
      if (repeat > GMS_WAV_HEADER)
        once = gms_title_music_part (stream, wav, GMS_WAV_HEADER, repeat);
      round = gms_title_music_part (stream, wav, repeat, length);
    }
  fclose (stream);
  free (wav);

  if (!gms_music_channel)
    gms_music_channel = glk_schannel_create (0);
  if (!gms_music_channel || (once == 0 && round == 0))
    return;
  gms_title_music_round = round;
  gms_title_music_playing = TRUE;
  if (once != 0)
    glk_schannel_play_ext (gms_music_channel, once, 1,
                           round != 0 ? GMS_TITLE_MUSIC_NOTIFY : 0);
  else
    glk_schannel_play_ext (gms_music_channel, round, (glui32) -1, 0);
}


/*
 * gms_title_music_notify()
 *
 * A sound has ended.  If it is the first part of the title music, go on
 * with the part that goes round.
 */
static void
gms_title_music_notify (const event_t *event)
{
  if (event->val2 == GMS_TITLE_MUSIC_NOTIFY && gms_title_music_playing
      && gms_title_music_round != 0)
    glk_schannel_play_ext (gms_music_channel, gms_title_music_round,
                           (glui32) -1, 0);
}


/*
 * gms_title_music_stop()
 *
 * Stop the title music and remove its file.
 */
static void
gms_title_music_stop (void)
{
  if (gms_title_music_playing)
    glk_schannel_stop (gms_music_channel);
  gms_title_music_playing = FALSE;
  gms_title_music_round = 0;
  if (gms_title_music_path[0])
    remove (gms_title_music_path);
  gms_title_music_path[0] = '\0';
}

#endif


/*
 * ms_playmusic()
 *
 * Play a tune, or with no tune stop the one that is playing.
 */
void ms_playmusic(type8 * midi_data, type32 length, type16 tempo)
{
#if defined (SPATTERLIGHT)
  glui32 sound;

  if (!glk_gestalt (gestalt_Sound, 0))
    return;

  if (!midi_data)
    {
      if (gms_music_channel)
        glk_schannel_stop (gms_music_channel);
      return;
    }

  sound = gms_music_sound (midi_data, length, tempo);
  if (sound == 0)
    return;
  if (!gms_music_channel)
    gms_music_channel = glk_schannel_create (0);
  if (gms_music_channel)
    glk_schannel_play (gms_music_channel, sound);
#endif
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

#ifndef GARGLK
      gms_standout_string ("[");
      gms_standout_char (abbreviation);
      gms_standout_string (" -> ");
      gms_standout_string (expansion);
      gms_standout_string ("]\n");
#endif
    }
}


/*
 * gms_buffer_input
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

  /*
   * After a quiet request the game's blank line and prompt are dropped, so
   * that the prompt it answered stays; anything more it says is printed.
   */
  if (gms_quiet_request)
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
  gms_output_flush ();

  /*
   * Magnetic Windows games tend not to issue a prompt after reading an empty
   * line of input.  This can make for a very blank looking screen.
   *
   * To slightly improve things, if it looks like we didn't get a prompt from
   * the game, do our own.
   */
  if (gms_prompt_enabled && !gms_game_prompted ())
    {
      gms_normal_char ('\n');
      gms_normal_string (GMS_INPUT_PROMPT);
    }

  /*
   * If we have an input log to read from, use that until it is exhausted.  On
   * end of file, close the stream and resume input from line requests.
   */
  if (gms_readlog_stream)
    {
      glui32 chars;

      /* Get the next line from the log stream. */
      chars = glk_get_line_stream (gms_readlog_stream,
                                   gms_input_buffer, sizeof (gms_input_buffer));
      if (chars > 0)
        {
          /* Echo the line just read in input style. */
          glk_set_style (style_Input);
          glk_put_buffer (gms_input_buffer, chars);
          glk_set_style (style_Normal);

          /* Note how many characters buffered, and return. */
          gms_input_length = chars;
          return;
        }

      /*
       * We're at the end of the log stream.  Close it, and then continue
       * on to request a line from Glk.
       */
      glk_stream_close (gms_readlog_stream, NULL);
      gms_readlog_stream = NULL;
    }

  /*
   * No input log being read, or we just hit the end of file on one.  Revert
   * to normal line input; start by getting a new line from Glk.
   */
  gms_read_line (gms_input_buffer, sizeof (gms_input_buffer));

  /* Special handling for "undo" commands. */
  if (gms_command_undo_special (gms_input_buffer))
    {
      /* Write the "undo" to any input log. */
      if (gms_inputlog_stream)
        {
          glk_put_string_stream (gms_inputlog_stream, gms_input_buffer);
          glk_put_char_stream (gms_inputlog_stream, '\n');
        }

      /* Overwrite buffer with an empty line if we saw "undo". */
      gms_input_buffer[0] = '\n';
      gms_input_length = 1;

      gms_undo_notification = TRUE;
      return;
    }

  /*
   * If neither abbreviations nor local commands are enabled, use the data
   * read above without further massaging.
   */
  if (gms_abbreviations_enabled || gms_commands_enabled)
    {
      char *command;

      /*
       * If the first non-space input character is a quote, bypass all
       * abbreviation expansion and local command recognition, and use the
       * unadulterated input, less introductory quote.
       */
      command = gms_input_buffer + strspn (gms_input_buffer, "\t ");
      if (command[0] == '\'')
        {
          /* Delete the quote with memmove(). */
          memmove (command, command + 1, strlen (command));
        }
      else
        {
          /* Check for, and expand, any abbreviated commands. */
          if (gms_abbreviations_enabled)
            {
              gms_expand_abbreviations (gms_input_buffer,
                                        sizeof (gms_input_buffer));
            }

          /*
           * Check for standalone "help", then for Glk port special commands;
           * suppress the interpreter's use of this input for Glk commands
           * by overwriting the line with a single newline character.
           */
          if (gms_commands_enabled)
            {
              int posn;

              posn = strspn (gms_input_buffer, "\t ");
              if (gms_strncasecmp (gms_input_buffer + posn,
                                   "help", strlen ("help"))== 0)
                {
                  if (strspn (gms_input_buffer + posn + strlen ("help"), "\t ")
                      == strlen (gms_input_buffer + posn + strlen ("help")))
                    {
                      gms_output_register_help_request ();
                    }
                }

              if (gms_command_escape (gms_input_buffer,
                                      &gms_undo_notification))
                {
                  gms_output_silence_help_hints ();
                  gms_input_buffer[0] = '\n';
                  gms_input_length = 1;
                  return;
                }
            }
        }
    }

  /*
   * If there is an input log active, log this input string to it.  Note that
   * by logging here we get any abbreviation expansions but we won't log glk
   * special commands, nor any input read from a current open input log.
   */
  if (gms_inputlog_stream)
    {
      glk_put_string_stream (gms_inputlog_stream, gms_input_buffer);
      glk_put_char_stream (gms_inputlog_stream, '\n');
    }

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
static int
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
      glk_request_char_event (gms_main_window);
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

#if defined (SPATTERLIGHT)
        case evtype_SoundNotify:
          gms_title_music_notify (event);
          break;
#endif
        }
    }
  while (event->type != wait_type);
}


/*---------------------------------------------------------------------*/
/*  Glk port file functions                                            */
/*---------------------------------------------------------------------*/

/* Success and fail return codes from file functions. */
static const type8 GMS_FILE_SUCCESS = 0,
                   GMS_FILE_ERROR = 1;


/*
 * ms_save_file ()
 * ms_load_file ()
 *
 * Save the current game state to a file, and load a game state.
 */
type8
ms_save_file (type8s * name, type8 * ptr, type16 size)
{
  assert (ptr);

  /* Flush any pending buffered output. */
  gms_output_flush ();

  /* If there is no name, use Glk to prompt for one, and save. */
  if (!name)
    {
      frefid_t fileref;
      strid_t stream;

      fileref = glk_fileref_create_by_prompt (fileusage_SavedGame,
                                              filemode_Write, 0);
      if (!fileref)
        return GMS_FILE_ERROR;

      stream = glk_stream_open_file (fileref, filemode_Write, 0);
      if (!stream)
        {
          glk_fileref_destroy (fileref);
          return GMS_FILE_ERROR;
        }

      /* Write game state. */
#ifdef GARGLK
      glk_put_buffer_stream (stream, (char *)ptr, size);
#else
      glk_put_buffer_stream (stream, ptr, size);
#endif

      glk_stream_close (stream, NULL);
      glk_fileref_destroy (fileref);
    }

  else
    {
      FILE *stream;

      /*
       * If openable for read, assume the file already exists and confirm
       * overwrite.
       */
      stream = fopen (name, "r");
      if (stream)
        {
          fclose (stream);

          /*
           * Confirm overwrite, clearing the game prompted flag beforehand
           * so we're sure to issue a new prompt on the next line input.
           */
          gms_game_prompted ();
          if (!gms_confirm ("Overwrite existing file? [y/n] "))
            return GMS_FILE_ERROR;
        }

      /* Open output file directly.  There's no Glk way to achieve this. */
      stream = fopen (name, "wb");
      if (!stream)
        return GMS_FILE_ERROR;

      /* Write game state. */
      if (fwrite (ptr, 1, size, stream) != size)
        {
          fclose (stream);
          return GMS_FILE_ERROR;
        }

      fclose (stream);
    }

  return GMS_FILE_SUCCESS;
}

type8
ms_load_file (type8s * name, type8 * ptr, type16 size)
{
  assert (ptr);

  /* Flush any pending buffered output. */
  gms_output_flush ();

  /* If there is no name, use Glk to prompt for one, and load. */
  if (!name)
    {
      frefid_t fileref;
      strid_t stream;

      fileref = glk_fileref_create_by_prompt (fileusage_SavedGame,
                                              filemode_Read, 0);
      if (!fileref)
        return GMS_FILE_ERROR;

      /*
       * Reject the file reference if we're expecting to read from it, and
       * the referenced file doesn't exist.
       */
      if (!glk_fileref_does_file_exist (fileref))
        {
          glk_fileref_destroy (fileref);
          return GMS_FILE_ERROR;
        }

      stream = glk_stream_open_file (fileref, filemode_Read, 0);
      if (!stream)
        {
          glk_fileref_destroy (fileref);
          return GMS_FILE_ERROR;
        }

      /* Restore saved game data. */
#ifdef GARGLK
      glk_get_buffer_stream (stream, (char *)ptr, size);
#else
      glk_get_buffer_stream (stream, ptr, size);
#endif

      glk_stream_close (stream, NULL);
      glk_fileref_destroy (fileref);
    }

  else
    {
      FILE *stream;

      /*
       * Open the input file directly.  As above, there's no Glk way to
       * achieve this.
       */
      stream = fopen (name, "rb");
      if (!stream)
        return GMS_FILE_ERROR;

      /* Restore saved game data. */
      if (fread (ptr, 1, size, stream) != size)
        {
          fclose (stream);
          return GMS_FILE_ERROR;
        }

      fclose (stream);
    }

  return GMS_FILE_SUCCESS;
}


/*---------------------------------------------------------------------*/
/*  Functions intercepted by link-time wrappers                        */
/*---------------------------------------------------------------------*/

/*
 * __wrap_toupper()
 * __wrap_tolower()
 *
 * Wrapper functions around toupper() and tolower().  The Linux linker's
 * --wrap option will convert calls to mumble() to __wrap_mumble() if we
 * give it the right options.  We'll use this feature to translate all
 * toupper() and tolower() calls in the interpreter code into calls to
 * Glk's versions of these functions.
 *
 * It's not critical that we do this.  If a linker, say a non-Linux one,
 * won't do --wrap, then just do without it.  It's unlikely that there
 * will be much noticeable difference.
 */
int
__wrap_toupper (int ch)
{
  unsigned char uch;

  uch = glk_char_to_upper ((unsigned char) ch);
  return (int) uch;
}

int
__wrap_tolower (int ch)
{
  unsigned char lch;

  lch = glk_char_to_lower ((unsigned char) ch);
  return (int) lch;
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
 * gms_establish_filenames()
 *
 * Given a game name, try to establish three filenames from it - the main game
 * text file, the (optional) graphics data file, and the (optional) hints
 * file.  Given an input "file" X, the function looks for X.MAG or X.mag for
 * game data, X.GFX or X.gfx for graphics, and X.HNT or X.hnt for hints.
 * If the input file already ends with .MAG, .GFX, or .HNT, the extension
 * is stripped first.
 *
 * The function returns NULL for filenames not available.  It's not fatal if
 * the graphics filename or hints filename is NULL, but it is if the main game
 * filename is NULL.  Filenames are malloc'ed, and need to be freed by the
 * caller.
 */
static void
gms_establish_filenames (char *name, char **text, char **graphics, char **hints)
{
  char *base, *text_file, *graphics_file, *hints_file;
  FILE *stream;
  assert (name && text && graphics && hints);

  /* Take a destroyable copy of the input filename. */
  base = gms_malloc (strlen (name) + 1);
  memcpy (base, name, strlen (name) + 1);

  /* If base has an extension .MAG, .GFX, or .HNT, remove it. */
  if (strlen (base) > strlen (".XXX"))
    {
      if (gms_strcasecmp (base + strlen (base) - strlen (".MAG"), ".MAG") == 0
       || gms_strcasecmp (base + strlen (base) - strlen (".GFX"), ".GFX") == 0
       || gms_strcasecmp (base + strlen (base) - strlen (".HNT"), ".HNT") == 0)
        base[strlen (base) - strlen (".XXX")] = '\0';
    }

  /* Allocate space for the return text file. */
  text_file = gms_malloc (strlen (base) + strlen (".MAG") + 1);

  /* Form a candidate text file, by adding a .MAG extension. */
  memcpy (text_file, base, strlen (base) + 1);
  strncat (text_file, ".MAG", 4);
  stream = fopen (text_file, "rb");
  if (!stream)
    {
      /* Retry, using a .mag extension instead. */
      memcpy (text_file, base, strlen (base) + 1);
      strncat (text_file, ".mag", 4);
      stream = fopen (text_file, "rb");
      if (!stream)
        {
          /*
           * No access to a usable game text file.  Return immediately,
           * without looking for any associated graphics or hints files.
           */
          *text = NULL;
          *graphics = NULL;
          *hints = NULL;

          free (text_file);
          free (base);
          return;
        }
    }
  if (stream)
    fclose (stream);

  /* Now allocate space for the return graphics file. */
  graphics_file = gms_malloc (strlen (base) + strlen (".GFX") + 1);

  /* As above, form a candidate graphics file, using a .GFX extension. */
  memcpy (graphics_file, base, strlen (base) + 1);
  strncat (graphics_file, ".GFX", 4);
  stream = fopen (graphics_file, "rb");
  if (!stream)
    {
      /* Retry, using a .gfx extension instead. */
      memcpy (graphics_file, base, strlen (base) + 1);
      strncat (graphics_file, ".gfx", 4);
      stream = fopen (graphics_file, "rb");
      if (!stream)
        {
          /*
           * No access to any graphics file.  In this case, free memory and
           * reset graphics file to NULL.
           */
          free (graphics_file);
          graphics_file = NULL;
        }
    }
  if (stream)
    fclose (stream);

  /* Now allocate space for the return hints file. */
  hints_file = gms_malloc (strlen (base) + strlen (".HNT") + 1);

  /* As above, form a candidate graphics file, using a .HNT extension. */
  memcpy (hints_file, base, strlen (base) + 1);
  strncat (hints_file, ".HNT", 4);
  stream = fopen (hints_file, "rb");
  if (!stream)
    {
      /* Retry, using a .hnt extension instead. */
      memcpy (hints_file, base, strlen (base) + 1);
      strncat (hints_file, ".hnt", 4);
      stream = fopen (hints_file, "rb");
      if (!stream)
        {
          /*
           * No access to any hints file.  In this case, free memory and
           * reset hints file to NULL.
           */
          free (hints_file);
          hints_file = NULL;
        }
    }
  if (stream)
    fclose (stream);

  /* Return the text file, and graphics and hints, which may be NULL. */
  *text = text_file;
  *graphics = graphics_file;
  *hints = hints_file;

  free (base);
}


/*
 * gms_sound_filename()
 *
 * Return the path of the music file that goes with a game file, X.SND or
 * X.snd beside X.MAG, or NULL if there is none.  The caller frees it.
 */
static char *
gms_sound_filename (const char *text_file)
{
  static const char *const EXTENSIONS[] = { ".SND", ".snd", NULL };
  size_t length = strlen (text_file);
  char *sound_file;
  int index;

  if (length < 4 || text_file[length - 4] != '.')
    return NULL;

  sound_file = gms_malloc (length + 1);
  for (index = 0; EXTENSIONS[index]; index++)
    {
      FILE *stream;

      memcpy (sound_file, text_file, length + 1);
      memcpy (sound_file + length - 4, EXTENSIONS[index], 4);
      stream = fopen (sound_file, "rb");
      if (stream)
        {
          fclose (stream);
          return sound_file;
        }
    }

  free (sound_file);
  return NULL;
}


/*
 * gms_startup_code()
 * gms_main()
 *
 * Together, these functions take the place of the original main().  The
 * first one is called from glkunix_startup_code(), to parse and generally
 * handle options.  The second is called from glk_main(), and does the real
 * work of running the game.
 */
static int
gms_startup_code (int argc, char *argv[])
{
  int argv_index;

  /* Handle command line arguments. */
  for (argv_index = 1;
       argv_index < argc && argv[argv_index][0] == '-'; argv_index++)
    {
      if (strcmp (argv[argv_index], "-nc") == 0)
        {
          gms_commands_enabled = FALSE;
          continue;
        }
      if (strcmp (argv[argv_index], "-na") == 0)
        {
          gms_abbreviations_enabled = FALSE;
          continue;
        }
      if (strcmp (argv[argv_index], "-np") == 0)
        {
          gms_graphics_enabled = FALSE;
          continue;
        }
      if (strcmp (argv[argv_index], "-ng") == 0)
        {
          gms_gamma_mode = GAMMA_OFF;
          continue;
        }
      if (strcmp (argv[argv_index], "-nx") == 0)
        {
          gms_animation_enabled = FALSE;
          continue;
        }
      if (strcmp (argv[argv_index], "-ne") == 0)
        {
          gms_prompt_enabled = FALSE;
          continue;
        }
#ifdef GARGLK
      if (strcmp (argv[argv_index], "-sc") == 0)
        {
          char *endptr;
          long scale = strtol(argv[++argv_index], &endptr, 10);
          if (scale >= 1 && scale <= 8 && *endptr == 0)
            {
              gms_graphics_pixel = scale;
              gms_graphics_pixel_user_set = TRUE;
            }
          continue;
        }
      if (strcmp (argv[argv_index], "-gp") == 0)
        {
          char *endptr;
          long proportion = strtol(argv[++argv_index], &endptr, 10);
          if (proportion >= 1 && proportion <= 100 && *endptr == 0)
            {
              gms_graphics_proportion = proportion;
            }
          continue;
        }
      if (strcmp (argv[argv_index], "-gx") == 0)
        {
          char *endptr;
          long pixels = strtol(argv[++argv_index], &endptr, 10);
          if (pixels > 0 && *endptr == 0)
            {
              gms_graphics_height_pixels = pixels;
            }
          continue;
        }
#endif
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
      gms_gamefile = argv[argv_index];
      gms_game_message = NULL;
#ifdef GARGLK
      char *s;
      s = strrchr(gms_gamefile, '\\');
      if (s)
        garglk_set_story_name(s+1);
      s = strrchr(gms_gamefile, '/');
      if (s)
        garglk_set_story_name(s+1);
#endif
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

/*
 * gms_show_title_picture()
 *
 * Show the title picture of a game that has one it doesn't show itself, as
 * Jinxter for the Atari ST, and wait for a key before the game starts.  The
 * game's own first picture replaces it.
 */
static void
gms_show_title_picture (type32 picture)
{
  event_t event;

  ms_showpic (picture, 2);
  if (!gms_graphics_are_displayed ())
    return;
  gms_normal_string ("[Press any key to begin.]\n");
  gms_output_flush ();
  glk_request_char_event (gms_main_window);
  gms_event_wait (evtype_CharInput, &event);
  glk_window_clear (gms_main_window);
}

/*
 * gms_title_rect()
 * gms_title_paint()
 *
 * Paint the title in gms_title_surface into the graphics window, sized as
 * a picture half as many rows high would be, its pairs of rows averaged
 * when the pixels are too small to show each.
 */
static void
gms_title_rect (void *context, unsigned int color, int x, int y,
                int width, int height)
{
  const int *offset = context;

  glk_window_fill_rect (gms_graphics_window, color, offset[0] + x,
                        offset[1] + y, width, height);
}

void
gms_title_paint (void)
{
  const rgbsurf_t *title = &gms_title_surface;
  type16 height = (type16) ((title->h + 1) / 2);
  int offset[2], pixel, x, y;
  rgbsurf_t scaled;

  if (!gms_graphics_window || !title->px)
    return;
  gms_graphics_position_picture (gms_graphics_window, gms_graphics_pixel,
                                 (type16) title->w, height,
                                 &offset[0], &offset[1]);
  pixel = gms_graphics_pixel;
  gms_graphics_clear_and_border (gms_graphics_window, offset[0], offset[1],
                                 pixel, (type16) title->w, height);

  scaled.w = title->w * pixel;
  scaled.h = height * pixel;
  scaled.px = malloc ((size_t) scaled.w * scaled.h * sizeof (*scaled.px));
  if (!scaled.px)
    return;
  for (y = 0; y < scaled.h; y++)
    {
      /* The rows of the title that this row of the window covers. */
      int first = 2 * y / pixel, last = (2 * y + 2) / pixel;
      unsigned int *out = scaled.px + (size_t) y * scaled.w;

      if (last <= first)
        last = first + 1;
      if (last > title->h)
        last = title->h;
      if (first >= last)
        first = last - 1;
      for (x = 0; x < title->w; x++)
        {
          unsigned int red = 0, green = 0, blue = 0, color;
          int row, count = last - first, repeat;

          for (row = first; row < last; row++)
            {
              unsigned int c = title->px[(size_t) row * title->w + x];

              red += c >> 16 & 0xff;
              green += c >> 8 & 0xff;
              blue += c & 0xff;
            }
          color = (red / count) << 16 | (green / count) << 8 | blue / count;
          for (repeat = 0; repeat < pixel; repeat++)
            out[x * pixel + repeat] = color;
        }
    }
  rgbsurf_send_rects (&scaled, NULL, gms_title_rect, offset);
  free (scaled.px);
}


/*
 * gms_show_title_image()
 *
 * Show a title that is no picture of the graphics file, as the Amiga's,
 * and wait for a key before the game starts.  Takes the pixels, and frees
 * them.  The title music, if music is the game the title came with and has
 * any, plays the while.
 */
static void
gms_show_title_image (unsigned int *rgb, type16 width, type16 height,
                      const struct ms_loaded_game *music)
{
  event_t event;

  if (!gms_graphics_open ())
    {
      free (rgb);
      return;
    }
  gms_title_surface.w = width;
  gms_title_surface.h = height;
  gms_title_surface.px = rgb;
  gms_title_paint ();
#if defined (SPATTERLIGHT)
  /* Making the music is a pause, so say what it is. Spatterlight shows
     what was printed when the interpreter looks for events: a poll does
     that and carries on. */
  if (gms_title_music_wanted (music))
    {
      gms_normal_string ("[Making the Amiga title music...]\n");
      gms_output_flush ();
      glk_select_poll (&event);
      if (event.type == evtype_Arrange || event.type == evtype_Redraw)
        gms_redraw_all ();
      gms_title_music_start (music);
    }
#endif
  gms_normal_string ("[Press any key to begin.]\n");
  gms_output_flush ();
  glk_request_char_event (gms_main_window);
  gms_event_wait (evtype_CharInput, &event);
#if defined (SPATTERLIGHT)
  gms_title_music_stop ();
#endif
  gms_title_surface.px = NULL;
  free (rgb);
  glk_window_clear (gms_main_window);

  /* The game opens the window again for its first picture. */
  if (!gms_graphics_picture_is_available ())
    gms_graphics_close ();
  else
    gms_graphics_restart ();
}

static void
gms_main (void)
{
  char *text_file = NULL, *graphics_file = NULL, *hints_file = NULL;
  int ms_init_status, is_running;
  struct ms_loaded_game original;
  int is_original = FALSE;
  int has_title_picture = FALSE;
  type32 title_picture = 0;
  unsigned int *title_rgb = NULL;
  type16 title_width = 0, title_height = 0;
  struct ms_loaded_game title_music;

  memset (&original, 0, sizeof (original));
  memset (&title_music, 0, sizeof (title_music));

  /* Ensure Magnetic Scrolls internal types have the right sizes. */
  if (!(sizeof (type8) == 1 && sizeof (type8s) == 1
        && sizeof (type16) == 2 && sizeof (type16s) == 2
        && sizeof (type32) == 4 && sizeof (type32s) == 4))
    {
      gms_fatal ("GLK: Types sized incorrectly, recompilation is needed");
      glk_exit ();
    }

  /* Create the main Glk window, and set its stream as current. */
  gms_main_window = glk_window_open (0, 0, 0, wintype_TextBuffer, 0);
  if (!gms_main_window)
    {
      gms_fatal ("GLK: Can't open main window");
      glk_exit ();
    }
  glk_window_clear (gms_main_window);
  glk_set_window (gms_main_window);
  glk_set_style (style_Normal);

  /* If there's a problem with the game file, complain now. */
  if (!gms_gamefile)
    {
      assert (gms_game_message);
      gms_header_string ("Glk Magnetic Error\n\n");
      gms_normal_string (gms_game_message);
      gms_normal_char ('\n');
      glk_exit ();
    }

  /*
   * A game in its original form, such as the resource files of a Magnetic
   * Windows game, is converted in memory.  Anything else is a .mag file,
   * with optional .gfx and .hnt files next to it.
   */
  if (ms_original_name_matches (gms_gamefile))
    {
      char message[256];

      if (!ms_load_original (gms_gamefile, &original,
                             message, sizeof (message)))
        {
          gms_header_string ("Glk Magnetic Error\n\n");
          gms_normal_string (message);
          gms_normal_char ('\n');
          glk_exit ();
        }
      is_original = TRUE;
    }

  /*
   * Given the basic game name, try to come up with usable text, graphics,
   * and hints filenames.  The graphics and hints files may be null, but the
   * text file may not.
   */
  errno = 0;
  if (!is_original)
    gms_establish_filenames (gms_gamefile,
                             &text_file, &graphics_file, &hints_file);
  if (!text_file && !is_original)
    {
      assert (!graphics_file && !hints_file);
      gms_header_string ("Glk Magnetic Error\n\n");
      gms_normal_string ("Can't find or open game '");
      gms_normal_string (gms_gamefile);
      gms_normal_string ("[.mag|.MAG]'");
      if (errno != 0)
        {
          gms_normal_string (": ");
          gms_normal_string (strerror (errno));
        }
      gms_normal_char ('\n');
      glk_exit ();
    }

  /* Set the possibility of pictures depending on graphics file. */
  if (graphics_file || original.gfx)
    {
      /*
       * Check Glk library capabilities, and note pictures are impossible if
       * the library can't offer both graphics and timers.  We need timers to
       * create the background "thread" for picture updates.
       */
      gms_graphics_possible = glk_gestalt (gestalt_Graphics, 0)
                              && glk_gestalt (gestalt_Timer, 0);
    }
  else
    gms_graphics_possible = FALSE;


  /*
   * If pictures are impossible, clear pictures enabled flag.  That is, act
   * as if -np was given on the command line, even though it may not have
   * been.  If pictures are impossible, they can never be enabled.
   */
  if (!gms_graphics_possible)
    gms_graphics_enabled = FALSE;

  /* Try to create a one-line status window.  We can live without it. */
#ifdef GARGLK
  glk_stylehint_set (wintype_TextGrid, style_User1, stylehint_ReverseColor, 1);
#endif
  gms_status_window = glk_window_open (gms_main_window,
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
      ms_init_status = ms_init_mem (original.mag, original.mag_size,
                                    gms_graphics_possible ? original.gfx : NULL,
                                    original.gfx_size,
                                    original.hnt, original.hnt_size,
                                    original.snd, original.snd_size);

      /* ms_init_mem() copied what it keeps; the header is all we need. */
      if (ms_init_status != 0 && original.mag_size >= 42)
        gms_gameid_identify_header (original.mag);
      gms_map = original.map;
      gms_map_size = original.map_size;
      gms_hotspots = original.hot;
      gms_hotspots_size = original.hot_size;
      original.hot = NULL;
      original.map = NULL;
      has_title_picture = original.has_title_picture;
      title_picture = original.title_picture;
      title_rgb = original.title_rgb;
      title_width = original.title_width;
      title_height = original.title_height;
      original.title_rgb = NULL;
      /* The disk the title music is on is kept until the title is over. */
      title_music.music_disk = original.music_disk;
      title_music.music_disk_size = original.music_disk_size;
      title_music.music_program = original.music_program;
      original.music_disk = NULL;
      ms_free_loaded_game (&original);
    }
  else
    {
      char *sound_file = gms_sound_filename (text_file);

      assert (!gms_graphics_possible || graphics_file);
      ms_init_status = ms_init (text_file,
                                gms_graphics_possible ? graphics_file : NULL,
                                hints_file, sound_file);
      free (sound_file);
    }

  /* Look for a complete failure to load the game. */
  if (ms_init_status == 0)
    {
      if (gms_status_window)
        glk_window_close (gms_status_window, NULL);
      gms_header_string ("Glk Magnetic Error\n\n");
      gms_normal_string ("Can't load game '");
      gms_normal_string (gms_gamefile);
      gms_normal_char ('\'');
      if (errno != 0)
        {
          gms_normal_string (": ");
          gms_normal_string (strerror (errno));
        }
      gms_normal_char ('\n');

      /*
       * Free the text file path, any graphics/hints file path, and
       * interpreter allocated memory.
       */
      free (text_file);
      free (graphics_file);
      free (hints_file);
      ms_freemem ();
      glk_exit ();
    }

  /* Try to identify the game from its text file header. */
  if (!is_original)
    gms_gameid_identify_game (text_file);

  /* Print out a short banner. */
  gms_header_string ("\nMagnetic Scrolls Interpreter, version 2.4.0\n");
  gms_banner_string ("Written by Niclas Karlsson\n"
                     "Glk interface by Simon Baldwin\n\n");

  /* Look for failure to load just game graphics. */
  if (gms_graphics_possible && ms_init_status == 1)
    {
      /*
       * Output a warning if graphics failed, but the main game text
       * initialized okay.
       */
      gms_standout_string ("Error: Unable to open graphics file\n"
                           "Continuing without pictures...\n\n");

      gms_graphics_possible = FALSE;
    }

  /* Show a title picture that the game doesn't show itself. */
  if (has_title_picture && gms_graphics_possible && gms_graphics_enabled)
    gms_show_title_picture (title_picture);
  if (title_rgb && gms_graphics_possible && gms_graphics_enabled)
    gms_show_title_image (title_rgb, title_width, title_height, &title_music);
  else
    free (title_rgb);
  ms_free_loaded_game (&title_music);

  /* Run the game opcodes -- ms_rungame() returns FALSE on game end. */
  do
    {
      is_running = ms_rungame ();
      glk_tick ();
    }
  while (is_running);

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
  if (gms_transcript_stream)
    {
      glk_stream_close (gms_transcript_stream, NULL);
      gms_transcript_stream = NULL;
    }
  if (gms_inputlog_stream)
    {
      glk_stream_close (gms_inputlog_stream, NULL);
      gms_inputlog_stream = NULL;
    }
  if (gms_readlog_stream)
    {
      glk_stream_close (gms_readlog_stream, NULL);
      gms_readlog_stream = NULL;
    }

  /* Free the text file path, and any graphics/hints file path. */
  free (text_file);
  free (graphics_file);
  free (hints_file);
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

#ifdef GARGLK
  garglk_set_program_name("Magnetic 2.3");
  garglk_set_program_info(
      "Magnetic 2.3 by Niclas Karlsson, David Kinder,\n"
      "Stefan Meier, and Paul David Doherty.\n"
      "Glk port by Simon Baldwin.\n"
      "Gargoyle tweaks by Tor Andersson.\n");
#endif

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

/*---------------------------------------------------------------------*/
/*  Glk linkage relevant only to the Mac platform                      */
/*---------------------------------------------------------------------*/
#ifndef GARGLK
#ifdef TARGET_OS_MAC

#include "macglk_startup.h"

static strid_t gms_mac_gamefile = NULL;
static short gms_savedVRefNum = 0;
static long gms_savedDirID = 0;


/*
 * gms_mac_whenselected()
 * gms_mac_whenbuiltin()
 * macglk_startup_code()
 *
 * Startup entry points for Mac versions of Glk interpreter.  Glk will call
 * macglk_startup_code() for details on what to do when the application is
 * selected.  On selection, an argv[] vector is built, and passed to the
 * normal interpreter startup code, after which, Glk will call glk_main().
 */
static Boolean
gms_mac_whenselected (FSSpec * file, OSType filetype)
{
  static char *argv[2];
  assert (!gms_startup_called);
  gms_startup_called = TRUE;

  /* Set the WD to where the file is, so later fopens work. */
  if (HGetVol (0, &gms_savedVRefNum, &gms_savedDirID) != 0)
    {
      gms_fatal ("GLK: HGetVol failed");
      return FALSE;
    }
  if (HSetVol (0, file->vRefNum, file->parID) != 0);
    {
      gms_fatal ("GLK: HSetVol failed");
      return FALSE;
    }

  /* Put a CString version of the PString name into argv[1]. */
  argv[1] = gms_malloc (file->name[0] + 1);
  BlockMoveData (file->name + 1, argv[1], file->name[0]);
  argv[1][file->name[0]] = '\0';
  argv[2] = NULL;

  return gms_startup_code (2, argv);
}

static Boolean
gms_mac_whenbuiltin (void)
{
  /* Not implemented yet. */
  return TRUE;
}

Boolean
macglk_startup_code (macglk_startup_t * data)
{
  static OSType gms_mac_gamefile_types[] = { 'MaSc' };

  data->startup_model = macglk_model_ChooseOrBuiltIn;
  data->app_creator = 'cAGL';
  data->gamefile_types = gms_mac_gamefile_types;
  data->num_gamefile_types = sizeof (gms_mac_gamefile_types)
                             / sizeof (*gms_mac_gamefile_types);
  data->savefile_type = 'BINA';
  data->datafile_type = 0x3f3f3f3f;
  data->gamefile = &gms_mac_gamefile;
  data->when_selected = gms_mac_whenselected;
  data->when_builtin = gms_mac_whenbuiltin;
  /* macglk_setprefs(); */
  return TRUE;
}
#endif /* TARGET_OS_MAC */
#endif
