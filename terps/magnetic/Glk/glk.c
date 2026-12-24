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
   gave them; see loaders/records.c. */
struct gms_loaded_tables gms_tables = { NULL, 0, NULL, 0 };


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
 * Fatal error handler: say what went wrong and exit.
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
      glk_exit ();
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
  glk_exit ();
}


/*
 * gms_malloc()
 * gms_calloc()
 * gms_realloc()
 *
 * Non-failing malloc, calloc and realloc; call gms_fatal if memory
 * allocation fails.
 */
static void *
gms_allocated (void *pointer)
{
  if (!pointer)
    gms_fatal ("GLK: Out of system memory");

  return pointer;
}

void *
gms_malloc (size_t size)
{
  return gms_allocated (malloc (size));
}

void *
gms_calloc (size_t count, size_t size)
{
  return gms_allocated (calloc (count, size));
}

void *
gms_realloc (void *ptr, size_t size)
{
  return gms_allocated (realloc (ptr, size));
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


/*
 * gms_links_possible()
 *
 * Return TRUE if text in a window of the given type can be hyperlinks.
 */
int
gms_links_possible (glui32 wintype)
{
  return glk_gestalt (gestalt_Hyperlinks, 0)
         && glk_gestalt (gestalt_HyperlinkInput, wintype);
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


/*---------------------------------------------------------------------*/
/*  Glk port event functions                                           */
/*---------------------------------------------------------------------*/

/*
 * gms_event_dispatch()
 *
 * Do what an event asks of the front end itself, whatever it is waiting
 * for: draw the windows again, blink and animate, or go on with the music.
 */
void
gms_event_dispatch (const event_t *event)
{
  switch (event->type)
    {
    case evtype_Arrange:
    case evtype_Redraw:
      gms_redraw_all ();
      break;

    case evtype_Timer:
      gms_timer_all ();
      break;

#if defined (GMS_MEMORY_RESOURCES)
    case evtype_SoundNotify:
      gms_title_music_notify (event);
      break;
#endif
    }
}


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
      gms_event_dispatch (event);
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
 * Reads the value of the option at *argv_index, which must be followed by
 * the value and then the game file, and steps over it.  Sets *value to the
 * number, or to 0 if it isn't a whole number from 1 to max (the option
 * is then ignored).  Returns FALSE if there is no value before the game
 * file.
 */
static int
gms_number_option (int argc, char *argv[], int *argv_index,
                   long max, long *value)
{
  char *endptr;
  long number;

  if (*argv_index + 1 >= argc - 1)
    return FALSE;
  number = strtol (argv[++*argv_index], &endptr, 10);
  *value = number >= 1 && number <= max && *endptr == '\0' ? number : 0;
  return TRUE;
}

/* What the flags with a number set. */
static void
gms_set_pixel (long value)
{
  gms_graphics.pixel = value;
  gms_graphics.pixel_user_set = TRUE;
}

static void
gms_set_proportion (long value)
{
  gms_graphics.proportion = value;
}

static void
gms_set_height (long value)
{
  gms_graphics.height_pixels = value;
}

/*
 * The flags of the command line but -ng, for gamma.  One without a value
 * turns an option off; the others are followed by a number from 1 to max,
 * for set.  Glk is told of them all in glkunix_arguments, below.
 */
static const struct {
  const char *flag;
  int *option;
  long max;
  void (*set) (long value);
} GMS_FLAGS[] = {
  {"-nc", &gms_option.commands, 0, NULL},
  {"-na", &gms_option.abbreviations, 0, NULL},
  {"-np", &gms_option.graphics, 0, NULL},
  {"-nx", &gms_option.animation, 0, NULL},
  {"-ne", &gms_option.prompt, 0, NULL},
  {"-sc", NULL, 8, gms_set_pixel},
  {"-gp", NULL, 100, gms_set_proportion},
  {"-gx", NULL, 65535, gms_set_height}
};

/*
 * Acts on the flag at *argv_index, and steps over its value if it has one.
 * Returns FALSE if there is no such flag or its value is missing.
 */
static int
gms_startup_flag (int argc, char *argv[], int *argv_index)
{
  const char *argument = argv[*argv_index];
  size_t i;

  if (strcmp (argument, "-ng") == 0)
    {
      gms_option.gamma = GAMMA_OFF;
      return TRUE;
    }
  for (i = 0; i < sizeof (GMS_FLAGS) / sizeof (GMS_FLAGS[0]); i++)
    {
      long value;

      if (strcmp (argument, GMS_FLAGS[i].flag) != 0)
        continue;
      if (GMS_FLAGS[i].option)
        {
          *GMS_FLAGS[i].option = FALSE;
          return TRUE;
        }
      if (!gms_number_option (argc, argv, argv_index, GMS_FLAGS[i].max,
                              &value))
        return FALSE;
      if (value)
        GMS_FLAGS[i].set (value);
      return TRUE;
    }
  return FALSE;
}

/*
 * gms_startup_code()
 *
 * Handle the command line: the flags, and the name of the game file.  Called
 * from glkunix_startup_code(); gms_main(), called from glk_main(), does the
 * work of running the game.  Returns FALSE if a flag is wrong.
 */
static int
gms_startup_code (int argc, char *argv[])
{
  int argv_index;

  /* Handle command line arguments. */
  for (argv_index = 1;
       argv_index < argc && argv[argv_index][0] == '-'; argv_index++)
    {
      if (!gms_startup_flag (argc, argv, &argv_index))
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
    }

  /* Create the main Glk window, and set its stream as current. */
  gms_window.main = glk_window_open (0, 0, 0, wintype_TextBuffer, 0);
  if (!gms_window.main)
    {
      gms_fatal ("GLK: Can't open main window");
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
 * gms_init_original()
 *
 * Load a game that was in its original form into the interpreter, and take
 * over what else the loader found in it: the tables of the map and the
 * pictures, and the title, whose picture and the disk with its music are
 * kept until the title is over.  Returns what ms_init_mem() does, with its
 * errno.
 */
static int
gms_init_original (struct ms_loaded_game *original,
                   struct ms_title_screen *title, struct ms_title_tune *tune)
{
  int status, error;

  status = ms_init_mem (original->mag, original->mag_size,
                        gms_graphics.possible ? original->gfx : NULL,
                        original->gfx_size,
                        original->hnt, original->hnt_size,
                        original->snd, original->snd_size);
  error = errno;

  /* ms_init_mem() copied what it keeps; the header is all we need. */
  if (status != MS_INIT_FAILED && original->mag_size >= MS_MAG_HEADER_SIZE)
    gms_gameid_identify_header (original->mag);

  gms_tables.map = original->map;
  gms_tables.map_size = original->map_size;
  gms_tables.hotspots = original->hot;
  gms_tables.hotspots_size = original->hot_size;
  original->hot = NULL;
  original->map = NULL;
  *title = original->title_screen;
  *tune = original->title_tune;
  original->title_screen.rgb = NULL;
  original->title_tune.disk = NULL;
  ms_free_loaded_game (original);

  errno = error;
  return status;
}


/*
 * gms_load_game()
 *
 * Find the game, open the status window, and load the game into the
 * interpreter.  Returns what ms_init() does: MS_INIT_GRAPHICS if the game
 * and its pictures were loaded, MS_INIT_TEXT if the pictures were not.
 * Takes the title the game doesn't show itself into title and tune.  Exits
 * if the game can't be loaded.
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
      status = gms_init_original (&original, title, tune);
      error = errno;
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
 * glk_main()
 *
 * Main entry point for Glk.  Here, all startup is done, and we call our
 * function to run the game.
 */
void
glk_main (void)
{
  gms_main ();
}


/*---------------------------------------------------------------------*/
/*  Glk linkage relevant only to the UNIX platform                     */
/*---------------------------------------------------------------------*/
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
  garglk_set_program_name("Magnetic " GMS_INTERPRETER_VERSION);
  garglk_set_program_info(
      "Magnetic " GMS_INTERPRETER_VERSION " by Niclas Karlsson, David Kinder,\n"
      "Stefan Meier, and Paul David Doherty.\n"
      "Glk port by Simon Baldwin.\n"
      "Gargoyle tweaks by Tor Andersson.\n");

  return gms_startup_code (data->argc, data->argv);
}

#ifdef SPATTERLIGHT

type32 spatterlight_rseed(type32 seed)
{
    if (gli_determinism)
      return 1234;
    else
      return seed;
}

#endif
