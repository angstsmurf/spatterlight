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
 * Glk interface for AGiliTy
 * -------------------------
 *
 * This module contains the the Glk porting layer for AGiliTy.  It
 * defines the Glk arguments list structure, the entry points for the
 * Glk library framework to use, and all platform-abstracted I/O to
 * link to Glk's I/O.
 *
 * The following items are omitted from this Glk port:
 *
 *  o Calls to glk_tick().  The Glk documentation states that the
 *    interpreter should call glk_tick() every opcode or so.  This is
 *    intrusive to code (it goes outside of this module), and since
 *    most Glk libraries do precisely nothing in glk_tick(), there is
 *    little motivation to add it.
 *
 *  o Glk tries to assert control over _all_ file I/O.  It's just too
 *    disruptive to add it to existing code, so for now, the AGiliTy
 *    interpreter is still dependent on stdio and the like.
 */

#include "os_glk_internal.h"
#include "filename.h"


/*---------------------------------------------------------------------*/
/*  Module variables                                                   */
/*---------------------------------------------------------------------*/

/*
 * The state the parts of the port share; os_glk_internal.h says what each
 * one is.
 */
winid_t gagt_main_window = NULL,
        gagt_status_window = NULL;

strid_t gagt_transcript_stream = NULL,
        gagt_inputlog_stream = NULL;
strid_t gagt_readlog_stream = NULL;

gagt_settings_t gagt_settings = {
  .font_mode = FONT_AUTOMATIC,
  .delay_mode = DELAY_SHORT,
  .replacements = TRUE,
  .extended_status = FALSE,
  .abbreviations = TRUE,
  .commands = TRUE,
  .colours = FALSE
};

/*---------------------------------------------------------------------*/
/*  I/O interface start and stop functions.                            */
/*---------------------------------------------------------------------*/

/*
 * start_interface()
 * close_interface()
 *
 * Startup and shutdown callout points.  The start function for Glk looks
 * at the value of font_status that the game sets, to see if it has a strong
 * view of the font to use.  If it does, then we'll reflect that in the
 * module's font contol, perhaps overriding any command line options that the
 * user has passed in.
 */
void
start_interface (fc_type fc)
{
  switch (font_status)
    {
    case FONT_STATUS_FIXED:
      gagt_settings.font_mode = FONT_FIXED_WIDTH;
      break;

    case FONT_STATUS_ANY:
      gagt_settings.font_mode = FONT_PROPORTIONAL;
      break;

    default:
      break;
    }

  gagt_debug ("start_interface", "fc=%p", fc);
}

/* Forget the pictures and songs: the next game, or the next part of this
   one, has its own. */
static void
gagt_media_reset (void)
{
  gagt_pictures_reset ();
  gagt_music_reset ();
}

void
close_interface (void)
{
  if (scriptfile)
    close_pfile (scriptfile, AGT_SCRIPT);
  gagt_media_reset ();

  gagt_debug ("close_interface", "");
}


/*---------------------------------------------------------------------*/
/*  Miscellaneous Glk port startup and options functions               */
/*---------------------------------------------------------------------*/

/* Default screen height and width. */
static const int GAGT_DEFAULT_SCREEN_WIDTH = 80,
                 GAGT_DEFAULT_SCREEN_HEIGHT = 25;


/*
 * agt_option()
 *
 * Platform-specific setup and options handling.  AGiliTy defines the
 * arguments and options as:
 *
 *   If setflag is 0, then the option was prefixed with NO_. Return 1 if
 *   the option is recognized.
 *
 * The Glk port has no options file handling, so none of this is
 * implemented here.
 */
rbool
agt_option (int optnum, char *optstr[], rbool setflag)
{
  gagt_debug ("agt_option", "optnum=%d, optstr=%s, setflag=%d",
              optnum, optstr[0], setflag);
  return 0;
}


/*
 * agt_globalfile()
 *
 * Global options file handle handling.  For now, this is a stub, since
 * there is no .agilrc for this port.
 */
genfile
agt_globalfile (int fid)
{
  gagt_debug ("agt_globalfile", "fid=%d", fid);
  return NULL;
}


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


/*
 * init_interface()
 *
 * General initialization for the module; sets some variables, and creates
 * the Glk windows to work in.
 */
void
init_interface (void)
{
  /*
   * Begin with some default values for global variables that this module
   * is somehow responsible for.
   */
  script_on = center_on = par_fill_on = FALSE;
  scriptfile = NULL;
  debugfile = stderr;

  /*
   * Set up AGT-specific Glk styles.  This needs to be done before any Glk
   * window is opened.
   */
  gagt_init_user_styles ();

  /*
   * Create the main game window.  The main game window creation must succeed.
   * If it fails, we'll return, and the caller can detect this by looking
   * for a NULL main window.
   */
  gagt_main_window = glk_window_open (0, 0, 0, wintype_TextBuffer, 0);
  if (!gagt_main_window)
    return;

  glk_set_window (gagt_main_window);

  /*
   * Screen height is something we don't use.  Linux Xglk returns dimensions
   * of 0x0 for text buffer windows, so we can't measure the main window
   * height anyway.  But... the height does come into play in AGiliTy's
   * agil.c, when the interpreter is deciding how to output game titles, and
   * how much of its own subsequent verbiage to output.  This gives us a
   * problem, since this "verbiage" is stuff we look for and replace with
   * our own special text.  So... sigh, set 25, and try to cope in the
   * special text we've set up with all the variations that ensue.
   *
   * Screen width does get used, but so, so many games, and for that matter
   * the interpreter itself, assume 80 chars, so it's simplest just to set,
   * and keep, this, and put up with the minor odd effects (making it match
   * status_width, or making it something like MAX_INT to defeat the game's
   * own wrapping, gives a lot of odder effects, trust me on this one...).
   */
  screen_width = GAGT_DEFAULT_SCREEN_WIDTH;
  screen_height = GAGT_DEFAULT_SCREEN_HEIGHT;

  gagt_status_open ();

  agt_clrscr ();
  gagt_debug ("init_interface", "");
}


/*---------------------------------------------------------------------*/
/*  Replacements for AGiliTy main() and options parsing                */
/*---------------------------------------------------------------------*/

/* What gagt_startup_code() leaves for gagt_main(): the game file named on
   the command line, or else why there is none. */
static struct {
  char *gamefile;
  const char *problem;
} gagt_startup = { NULL, NULL };

/*
 * GAGT_OPTIONS
 *
 * The command line options, once: the option without its "-", its help
 * line, and what it sets.  This list builds both gagt_match_option() and
 * glkunix_arguments[] below.  Spatterlight passes no options; Gargoyle
 * and the CheapGlk test build can.
 */
#define GAGT_OPTIONS(X) \
  X ("gf", "-gf        Force Glk to use only a fixed width font", \
     gagt_settings.font_mode = FONT_FIXED_WIDTH) \
  X ("gp", "-gp        Allow Glk to use only a proportional font", \
     gagt_settings.font_mode = FONT_PROPORTIONAL) \
  X ("ga", "-ga        Try to use a suitable Glk font automatically", \
     gagt_settings.font_mode = FONT_AUTOMATIC) \
  X ("gd", "-gd        Delay for the full period in Glk", \
     gagt_settings.delay_mode = DELAY_FULL) \
  X ("gh", "-gh        Delay for approximately half the period in Glk", \
     gagt_settings.delay_mode = DELAY_SHORT) \
  X ("gn", "-gn        Turn off all game delays in Glk", \
     gagt_settings.delay_mode = DELAY_OFF) \
  X ("gr", "-gr        Turn off Glk text replacement", \
     gagt_settings.replacements = FALSE) \
  X ("gx", "-gx        Turn off Glk abbreviation expansions", \
     gagt_settings.abbreviations = FALSE) \
  X ("gs", "-gs        Display a short status window in Glk", \
     gagt_settings.extended_status = FALSE) \
  X ("gl", "-gl        Display an extended status window in Glk", \
     gagt_settings.extended_status = TRUE) \
  X ("gc", "-gc        Turn off Glk command escapes in games", \
     gagt_settings.commands = FALSE) \
  X ("gD", "-gD        Turn on Glk port module debug tracing", \
     DEBUG_OUT = TRUE) \
  X ("1", "-1         IRUN Mode: Print messages in first person", \
     irun_mode = TRUE) \
  X ("d", "-d         Debug metacommand execution", \
     DEBUG_AGT_CMD = TRUE) \
  X ("t", "-t         Test mode", \
     BATCH_MODE = TRUE) \
  X ("c", "-c         Create test file", \
     make_test = TRUE) \
  X ("p", "-p         Debug parser", \
     debug_parse = TRUE) \
  X ("x", "-x         Debug verb execution loop", \
     DEBUG_EXEC_VERB = TRUE) \
  X ("a", "-a         Debug disambiguation system", \
     show_disambig = TRUE) \
  X ("s", "-s         Debug STANDARD message handler", \
     DEBUG_SMSG = TRUE)


/* Carry out the option rest begins with, and return its length; 0 if it is
   none of GAGT_OPTIONS. */
static size_t
gagt_match_option (const char *rest)
{
#define GAGT_TRY_OPTION(name, help, action)             \
  if (strncmp (rest, name, sizeof (name) - 1) == 0)     \
    {                                                   \
      action;                                           \
      return sizeof (name) - 1;                         \
    }
  GAGT_OPTIONS (GAGT_TRY_OPTION)
#undef GAGT_TRY_OPTION
  return 0;
}


/*
 * gagt_parse_option()
 *
 * Glk-ified version of AGiliTy's parse_options() function.  Options may be
 * run together after one "-", as in "-gfgn" or "-pd".  Returns FALSE for
 * an option that GAGT_OPTIONS does not list.
 *
 * Until 2026-12 "-gs" turned the extended status line on and "-gl" turned
 * it off, the reverse of their help lines and of the STATUS command.
 */
static int
gagt_parse_option (const char *option)
{
  const char *rest;
  assert (option);

  assert (option[0] == '-');
  for (rest = option + 1; *rest;)
    {
      size_t length = gagt_match_option (rest);

      if (length == 0)
        return FALSE;
      rest += length;
    }

  return TRUE;
}


/*
 * Complain that the game can't start, in the main window, and exit:
 * message, then any quoted file name, then any system error.
 */
static void
gagt_startup_error (const char *message, const char *file, const char *error)
{
  if (gagt_status_window)
    glk_window_close (gagt_status_window, NULL);
  gagt_header_string ("Glk AGiliTy Error\n\n");
  gagt_normal_string (message);
  if (file)
    {
      gagt_normal_string (file);
      gagt_normal_char ('\'');
    }
  if (error)
    {
      gagt_normal_string (": ");
      gagt_normal_string (error);
    }
  gagt_normal_char ('\n');
  gagt_exit ();
}


/* The game file's name, without its folder, for the window title. */
static void
gagt_set_story_name (const char *gamefile)
{
  const char *s;

  s = strrchr (gamefile, '/');
  if (!s)
    s = strrchr (gamefile, '\\');
  if (s)
    gagt_host_set_story_name (s + 1);
}


/*
 * gagt_startup_code()
 * gagt_main()
 *
 * Together, these functions take the place of the original AGiliTy main().
 * The first one is called from glkunix_startup_code(), to parse and
 * generally handle options.  The second is called from glk_main(), and
 * does the real work of running the game.
 */
static int
gagt_startup_code (int argc, char *argv[])
{
  int argv_index;

  /* Make the mandatory call for initialization. */
  set_default_options ();

  /*
   * Enable the Tone(hz,ms) opcode.  PURE_TONE is the interface's "low-level
   * tone supported" capability flag (only ever set by the -tone CLI option in
   * the other ports); now that agt_tone() synthesises a square wave, advertise
   * support here.  sound_on is the runtime on/off toggle exposed to the player
   * as SOUND ON/OFF; default it on so tones play out of the box (the app gates
   * actual playback on the user's sound preference, theme.doSound).
   */
  PURE_TONE = 1;
  sound_on = 1;

  /* Handle command line arguments. */
  for (argv_index = 1;
       argv_index < argc && argv[argv_index][0] == '-'; argv_index++)
    {
      /*
       * Handle an option string coming after "-".  If the options parse
       * fails, return FALSE.
       */
      if (!gagt_parse_option (argv[argv_index]))
        return FALSE;
    }

  /*
   * Get the name of the game file.  There is no window yet to complain in,
   * so without exactly one, gagt_main() does that.
   */
  if (argv_index == argc - 1)
    {
      gagt_startup.gamefile = argv[argv_index];
      gagt_set_story_name (gagt_startup.gamefile);
    }
  else if (argv_index < argc - 1)
    gagt_startup.problem = "More than one game file was given"
                           " on the command line.";
  else
    gagt_startup.problem = "No game file was given on the command line.";

  /* All startup options were handled successfully. */
  return TRUE;
}

static void
gagt_main (void)
{
  fc_type fc;
  _Static_assert (sizeof (integer) >= 2 && sizeof (agt_ulong) >= 4,
                  "AGiliTy's own types are too small");
  assert (gagt_startup.gamefile || gagt_startup.problem);

  /*
   * init_interface() can fail if there is a problem creating the main
   * window.  As it doesn't return status, we have to detect this by checking
   * that gagt_main_window is not NULL.
   */
  init_interface ();
  if (!gagt_main_window)
    gagt_fatal ("GLK: Can't open main window");
  gagt_colour_clear (gagt_main_window, FALSE);
  glk_set_window (gagt_main_window);
  glk_set_style (style_Normal);

  /* If there's a problem with the game file, complain now. */
  if (gagt_startup.problem)
    gagt_startup_error (gagt_startup.problem, NULL, NULL);

  /*
   * Create a game file context, and try to ensure it will open successfully
   * in run_game().
   */
  fc = init_file_context (gagt_startup.gamefile, fDA1);
  errno = 0;
  if (!(fileexist (fc, fAGX) || fileexist (fc, fDA1)))
    gagt_startup_error ("Can't find or open game '", gagt_startup.gamefile,
                        errno != 0 ? strerror (errno) : NULL);

  /*
   * Run the game interpreter in AGiliTy.  run_game() releases the file
   * context, so we don't have to, don't want to, and shouldn't.
   */
  run_game (fc);

  /*
   * Handle any updated status, and flush all remaining buffered output;
   * this also frees all malloc'ed memory in the buffers.
   */
  gagt_status_notify ();
  gagt_output_flush ();

  /*
   * Free any temporary memory that may have been used by status line
   * functions.
   */
  gagt_status_cleanup ();

  /* Close any open transcript, input log, and/or read log. */
  gagt_close_stream (&gagt_transcript_stream);
  gagt_close_stream (&gagt_inputlog_stream);
  gagt_close_stream (&gagt_readlog_stream);
}


/*---------------------------------------------------------------------*/
/*  Linkage between Glk entry/exit calls and the AGiliTy interpreter   */
/*---------------------------------------------------------------------*/

/*
 * Safety flags, to ensure we always get startup before main, and that
 * we only get a call to main once.
 */
static int gagt_startup_called = FALSE,
           gagt_main_called = FALSE;

/*
 * TRUE while interpreter code is running, so that gagt_finalizer() can tell
 * the interpreter's calls to exit() from glk_exit()'s own.
 */
static int gagt_agility_running = FALSE;


/*
 * gagt_finalizer()
 *
 * atexit() handler.  The core interpreter calls exit() on a fatal error,
 * where the port would want glk_exit(); this shows the output still
 * buffered when it does.  gagt_exit() clears gagt_agility_running first,
 * so nothing happens here then, nor after a normal return from glk_main().
 */
static void
gagt_finalizer (void)
{
  /*
   * If interpreter code is still active, and we're not in a glk_select(),
   * the core interpreter code called exit().  Handle cleanup.
   */
  if (gagt_agility_running && !gagt_event_in_glk_select ())
    {
      /*
       * If we have a main window, try to update status (which may go to the
       * status window, or to the main window) and flush any pending buffered
       * output.
       */
      if (gagt_main_window)
        {
          gagt_status_notify ();
          gagt_output_flush ();
        }

      /*
       * Clear the flag to avoid recursion.  Gargoyle's and Spatterlight's
       * Glk libraries clean up after glk_main() themselves, so there is no
       * call to glk_exit() here.
       */
      gagt_agility_running = FALSE;
    }
}


/*
 * gagt_exit()
 *
 * Glk_exit() local wrapper: discards any buffered output, and keeps
 * gagt_finalizer() from acting.  Does not return.
 */
void
gagt_exit (void)
{
  assert (gagt_agility_running);

  /*
   * Clear the running flag to neutralize gagt_finalizer(), throw out any
   * buffered output data, and then call the real glk_exit().
   */
  gagt_agility_running = FALSE;
  gagt_output_delete ();
  glk_exit ();
}


/*
 * glk_main()
 *
 * Main entry point for Glk.  Here, all startup is done, and we call our
 * function to run the game.
 */
void
glk_main (void)
{
  assert (gagt_startup_called && !gagt_main_called);
  gagt_main_called = TRUE;

  /*
   * Set the running flag, have gagt_finalizer() called on exit, and call
   * the interpreter main function.  Clear the flag when it returns.
   */
  gagt_agility_running = TRUE;
  if (atexit (gagt_finalizer) != 0)
    gagt_fatal ("GLK: Failed to register finalizer");

  gagt_main ();
  gagt_agility_running = FALSE;
}


/*---------------------------------------------------------------------*/
/*  Glk linkage relevant only to the UNIX platform                     */
/*---------------------------------------------------------------------*/
#if defined(__unix) || defined(GARGLK)

#include "glkstart.h"

/*
 * Glk arguments for UNIX versions of the Glk interpreter.
 */
#define GAGT_GLKUNIX_ARGUMENT(name, help, action) \
  {(char *) "-" name, glkunix_arg_NoValue, (char *) help},

glkunix_argumentlist_t glkunix_arguments[] = {
  GAGT_OPTIONS (GAGT_GLKUNIX_ARGUMENT)
  {(char *) "", glkunix_arg_ValueCanFollow,
   (char *) "filename   game to run"},
  {NULL, glkunix_arg_End, NULL}
};

#undef GAGT_GLKUNIX_ARGUMENT


/*
 * glkunix_startup_code()
 *
 * Startup entry point for UNIX versions of Glk AGiliTy.  Glk will call
 * glkunix_startup_code() to pass in arguments.  On startup, we call our
 * function to parse arguments and generally set stuff up.
 */
int
glkunix_startup_code (glkunix_startup_t * data)
{
  assert (!gagt_startup_called);
  gagt_startup_called = TRUE;

  gagt_host_set_program ("Agility " GAGT_AGILITY_VERSION,
                         "AGiliTy " GAGT_AGILITY_VERSION
                         " by Robert Masenten\n"
                         "Glk port by Simon Baldwin\n");

  return gagt_startup_code (data->argc, data->argv);
}
#endif /* __unix || GARGLK */
