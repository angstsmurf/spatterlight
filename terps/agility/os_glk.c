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
 * Glk interface for AGiliTy 1.1.1.1
 * -------------------------------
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


/*---------------------------------------------------------------------*/
/*  Module variables                                                   */
/*---------------------------------------------------------------------*/

/*
 * The state the parts of the port share; os_glk_internal.h says what each
 * one is.
 */
winid_t gagt_main_window = NULL,
        gagt_status_window = NULL;

int gagt_title_in_grid = FALSE;
int gagt_title_animating = FALSE;

strid_t gagt_transcript_stream = NULL,
        gagt_inputlog_stream = NULL;
strid_t gagt_readlog_stream = NULL;

gagt_font_mode_t gagt_font_mode = FONT_AUTOMATIC;
gagt_delay_mode_t gagt_delay_mode = DELAY_SHORT;
int gagt_replacement_enabled = TRUE,
    gagt_extended_status_enabled = FALSE,
    gagt_abbreviations_enabled = TRUE,
    gagt_commands_enabled = TRUE;

/*---------------------------------------------------------------------*/
/*  Workrounds for bugs in core AGiliTy.                               */
/*---------------------------------------------------------------------*/

/*
 * gagt_workround_menus()
 *
 * Somewhere in AGiliTy's menu handling stuff is a condition that sets up
 * an eventual NULL dereference in rstrncpy(), called from num_name_func().
 * For some reason, perhaps memory overruns, perhaps something else, it
 * happens after a few turns have been made through agt_menu().  Replacing
 * agt_menu() won't avoid it.
 *
 * However, the menu stuff isn't too useful, or attractive, in a game, so one
 * solution is to simply disable it.  While not possible to do this directly,
 * there is a sneaky way, using our carnal knowledge of core AGiliTy.  In
 * runverb.c, there is code to prevent menu mode from being turned on where
 * verbmenu is NULL.  Verbmenu is set up in agil.c on loading the game, but,
 * crucially, is set up before agil.c calls start_interface().  So... here
 * we can free it, set it to NULL, set menu_mode to 0 (it probably is already)
 * and AGiliTy behaves as if the game prevents menu mode.
 *
 * Still needed (checked 2026-12-08 under ASan with a game that has a .VOC
 * file): menu_cmd() in parser.c hands exec() parse records whose noun and
 * adj fields are never set, and num_name_func() indexes dict[] with them;
 * with that fixed, a noun menu entry for a global or flag noun reaches
 * genvisible() as D_NOUN with a negative number and stops in fatal().
 */
static void
gagt_workround_menus (void)
{
  free (verbmenu);
  verbmenu = NULL;

  menu_mode = 0;
}


/*
 * gagt_workround_fileexist()
 *
 * This function verifies that the game file can be opened, in effect second-
 * guessing run_game().
 *
 * AGiliTy's fileexist() has in it either a bug, or a misfeature.  It always
 * passes a nofix value of 1 into try_open_file(), which defeats the code to
 * retry with both upper and lower cased filenames.  So here we have to go
 * round the houses, with readopen()/readclose().  (Still so: filename.c's
 * fileexist() passes nofix=1.)
 */
static int
gagt_workround_fileexist (fc_type fc, filetype ft)
{
  genfile file;
  char *errstr;

  errstr = NULL;
  file = readopen (fc, ft, &errstr);
  free (errstr);

  if (file)
    {
      readclose (file);
      return TRUE;
    }
  return FALSE;
}


/*---------------------------------------------------------------------*/
/*  I/O interface start and stop functions.                            */
/*---------------------------------------------------------------------*/

/* AGiliTy font_status values that indicate what font may be used. */
enum {
  GAGT_FIXED_REQUIRED = 1, GAGT_PROPORTIONAL_OKAY = 2
};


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
    case GAGT_FIXED_REQUIRED:
      gagt_font_mode = FONT_FIXED_WIDTH;
      break;

    case GAGT_PROPORTIONAL_OKAY:
      gagt_font_mode = FONT_PROPORTIONAL;
      break;

    default:
      break;
    }

  gagt_workround_menus ();

  gagt_debug ("start_interface", "fc=%p", fc);
}

void
close_interface (void)
{
  if (filevalid (scriptfile, fSCR))
    close_pfile (scriptfile, 0);

  gagt_debug ("close_interface", "");
}


/*---------------------------------------------------------------------*/
/*  Miscellaneous Glk port startup and options functions               */
/*---------------------------------------------------------------------*/

/*
 * Default screen height and width, and also a default status width for
 * use with Glk libraries that don't support separate windows.
 */
static const int GAGT_DEFAULT_SCREEN_WIDTH = 80,
                 GAGT_DEFAULT_SCREEN_HEIGHT = 25,
                 GAGT_DEFAULT_STATUS_WIDTH = 76;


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
  return badfile (fCFG);
}


/*
 * init_interface()
 *
 * General initialization for the module; sets some variables, and creates
 * the Glk windows to work in.  Called from the AGiliTy main().
 */
void
init_interface (int argc, char *argv[])
{
  glui32 status_height;

  /*
   * Begin with some default values for global variables that this module
   * is somehow responsible for.
   */
  script_on = center_on = par_fill_on = FALSE;
  scriptfile = badfile (fSCR);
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

  /*
   * Set the main window to be the default window, for convenience.  We do
   * this again in glk_main() -- this call is here just in case this version
   * of init_interface() is ever called by AGiliTy's main.
   */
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

  /*
   * Create a status window, with one or two lines as selected by user
   * options or flags.  We can live without a status window if we have to.
   */
  status_height = gagt_extended_status_enabled ? 2 : 1;
  glk_stylehint_set (wintype_TextGrid, style_User1, stylehint_ReverseColor, 1);
  gagt_status_window = glk_window_open (gagt_main_window,
                                        winmethod_Above | winmethod_Fixed,
                                        status_height, wintype_TextGrid, 0);
  if (gagt_status_window)
    {
      /*
       * Call gagt_status_redraw() to set the interpreter's status_width
       * variable initial value.
       */
      gagt_status_redraw ();
    }
  else
    {
      /*
       * No status window, so set a suitable default status width.  In this
       * case, we're using a value four characters less than the set screen
       * width.  AGiliTy's status line code will fill to this width with
       * justified text, and we add two characters of bracketing when
       * displaying status lines for Glks that don't support separate windows,
       * making a total of 78 characters, which should be fairly standard.
       */
      status_width = GAGT_DEFAULT_STATUS_WIDTH;
    }

  agt_clrscr ();
  gagt_debug ("init_interface", "argc=%d, argv=%p", argc, argv);
}


/*---------------------------------------------------------------------*/
/*  Functions intercepted by link-time wrappers                        */
/*---------------------------------------------------------------------*/

/*
 * __wrap_toupper()
 * __wrap_tolower()
 *
 * Wrapper functions around toupper(), tolower(), and fatal().  The Linux
 * linker's --wrap option will convert calls to mumble() to __wrap_mumble()
 * if we give it the right options.  We'll use this feature to translate
 * all toupper() and tolower() calls in the interpreter code into calls to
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
/*  Replacements for AGiliTy main() and options parsing                */
/*---------------------------------------------------------------------*/

/* External declaration of interface.c's set default options function. */
extern void set_default_options (void);

/*
 * The following values need to be passed between the startup_code and main
 * functions.
 */
static int gagt_saved_argc = 0;         /* Recorded argc. */
static char **gagt_saved_argv = NULL,   /* Recorded argv. */
            *gagt_gamefile = NULL,      /* Name of game file. */
            *gagt_game_message = NULL;  /* Error message. */

/*
 * Flag to set if we want to test for a clean exit.  Without this it's a
 * touch tricky sometimes to corner AGiliTy into calling exit() for us; it
 * tends to require a broken game file.
 */
static int gagt_clean_exit_test = FALSE;


/*
 * gagt_parse_option()
 *
 * Glk-ified version of AGiliTy's parse_options() function.  In practice,
 * because Glk has got to them first, most options that come in here are
 * probably going to be single-character ones, since this is what we told
 * Glk in the arguments structure above.  The Glk font control and other
 * special tweaky flags will probably be the only multiple-character ones.
 */
static int
gagt_parse_option (const char *option)
{
  unsigned int index;
  assert (option);

  assert (option[0] == '-');
  for (index = 1; option[index]; index++)
    {
      switch (option[index])
        {
        case 'g':
          switch (option[++index])
            {
            case 'f':
              gagt_font_mode = FONT_FIXED_WIDTH;
              break;
            case 'p':
              gagt_font_mode = FONT_PROPORTIONAL;
              break;
            case 'a':
              gagt_font_mode = FONT_AUTOMATIC;
              break;
            case 'd':
              gagt_delay_mode = DELAY_FULL;
              break;
            case 'h':
              gagt_delay_mode = DELAY_SHORT;
              break;
            case 'n':
              gagt_delay_mode = DELAY_OFF;
              break;
            case 'r':
              gagt_replacement_enabled = FALSE;
              break;
            case 'x':
              gagt_abbreviations_enabled = FALSE;
              break;
            case 's':
              gagt_extended_status_enabled = TRUE;
              break;
            case 'l':
              gagt_extended_status_enabled = FALSE;
              break;
            case 'c':
              gagt_commands_enabled = FALSE;
              break;
            case 'D':
              DEBUG_OUT = TRUE;
              break;
            case '#':
              gagt_clean_exit_test = TRUE;
              break;
            default:
              return FALSE;
            }
          break;

        case 'p':
          debug_parse = TRUE;
          break;
        case 'a':
          DEBUG_DISAMBIG = TRUE;
          break;
        case 'd':
          DEBUG_AGT_CMD = TRUE;
          break;
        case 'x':
          DEBUG_EXEC_VERB = TRUE;
          break;
        case 's':
          DEBUG_SMSG = TRUE;
          break;
#ifdef MEM_INFO
        case 'M':
          DEBUG_MEM = TRUE;
          break;
#endif
        case 'm':
          descr_maxmem = 0;
          break;
        case 't':
          BATCH_MODE = TRUE;
          break;
        case 'c':
          make_test = TRUE;
          break;
        case '1':
          irun_mode = TRUE;
          break;
#ifdef OPEN_FILE_AS_TEXT
        case 'b':
          open_as_binary = TRUE;
          break;
#endif

        case '?':
        default:
          return FALSE;
        }
    }

  return TRUE;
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

  /*
   * Before doing anything else, stash argc and argv away for use by
   * gagt_main() below.
   */
  gagt_saved_argc = argc;
  gagt_saved_argv = argv;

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
   * Get the name of the game file.  Since we need this in our call from
   * glk_main, we need to keep it in a module static variable.  If the game
   * file name is omitted, then here we'll set the pointer to NULL, and
   * complain about it later in main.  Passing the message string around
   * like this is a nuisance...
   */
  if (argv_index == argc - 1)
    {
      gagt_gamefile = argv[argv_index];
      gagt_game_message = NULL;
#ifdef GARGLK
      char *s;
      s = strrchr(gagt_gamefile, '\\');
      if (s) garglk_set_story_name(s+1);
      s = strrchr(gagt_gamefile, '/');
      if (s) garglk_set_story_name(s+1);
#endif /* GARGLK */
    }
  else
    {
      gagt_gamefile = NULL;
      if (argv_index < argc - 1)
        gagt_game_message = "More than one game file was given"
                            " on the command line.";
      else
        gagt_game_message = "No game file was given on the command line.";
    }

  /* All startup options were handled successfully. */
  return TRUE;
}

static void
gagt_main (void)
{
  fc_type fc;
  assert (gagt_saved_argc != 0 && gagt_saved_argv);

  /* Ensure AGiliTy internal types have the right sizes. */
  if (sizeof (integer) < 2 || sizeof (int32) < 4 || sizeof (uint32) < 4)
    {
      gagt_fatal ("GLK: Types sized incorrectly, recompilation is needed");
      gagt_exit ();
    }

  /*
   * Initialize the interface.  As it happens, init_interface() is in our
   * module here (above), and ignores argc and argv, but since the main() in
   * AGiliTy passes them, we'll do so here, just in case we ever want to go
   * back to using AGiliTy's main() function.
   *
   * init_interface() can fail if there is a problem creating the main
   * window.  As it doesn't return status, we have to detect this by checking
   * that gagt_main_window is not NULL.
   */
  init_interface (gagt_saved_argc, gagt_saved_argv);
  if (!gagt_main_window)
    {
      gagt_fatal ("GLK: Can't open main window");
      gagt_exit ();
    }
  glk_window_clear (gagt_main_window);
  glk_set_window (gagt_main_window);
  glk_set_style (style_Normal);

  /* If there's a problem with the game file, complain now. */
  if (!gagt_gamefile)
    {
      assert (gagt_game_message);
      if (gagt_status_window)
        glk_window_close (gagt_status_window, NULL);
      gagt_header_string ("Glk AGiliTy Error\n\n");
      gagt_normal_string (gagt_game_message);
      gagt_normal_char ('\n');
      gagt_exit ();
    }

  /*
   * Create a game file context, and try to ensure it will open successfully
   * in run_game().
   */
  fc = init_file_context (gagt_gamefile, fDA1);
  errno = 0;
  if (!(gagt_workround_fileexist (fc, fAGX)
        || gagt_workround_fileexist (fc, fDA1)))
    {
      if (gagt_status_window)
        glk_window_close (gagt_status_window, NULL);
      gagt_header_string ("Glk AGiliTy Error\n\n");
      gagt_normal_string ("Can't find or open game '");
      gagt_normal_string (gagt_gamefile);
      gagt_normal_char ('\'');
      if (errno != 0)
        {
          gagt_normal_string (": ");
          gagt_normal_string (strerror (errno));
        }
      gagt_normal_char ('\n');
      gagt_exit ();
    }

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
  if (gagt_transcript_stream)
    {
      glk_stream_close (gagt_transcript_stream, NULL);
      gagt_transcript_stream = NULL;
    }
  if (gagt_inputlog_stream)
    {
      glk_stream_close (gagt_inputlog_stream, NULL);
      gagt_inputlog_stream = NULL;
    }
  if (gagt_readlog_stream)
    {
      glk_stream_close (gagt_readlog_stream, NULL);
      gagt_readlog_stream = NULL;
    }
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
 * We try to catch calls to exit() from the interpreter, and redirect them
 * to glk_exit().  To help tell these calls from a call to exit() from
 * glk_exit() itself, we need to monitor when interpreter code is running,
 * and when not.
 */
static int gagt_agility_running = FALSE;


/*
 * gagt_finalizer()
 *
 * ANSI atexit() handler.  This is the first part of trying to catch and re-
 * direct the calls the core AGiliTy interpreter makes to exit() -- we really
 * want it to call glk_exit(), but it's hard to achieve.  There are three
 * basic approaches possible, and all have drawbacks:
 *
 *   o #define exit to gagt_something, and provide the gagt_something()
 *     function.  This type of macro definition is portable for the most
 *     part, but tramples the code badly, and messes up the build of the
 *     non-interpreter "support" binaries.
 *   o Use ld's --wrap to wrapper exit.  This only works with Linux's linker
 *     and so isn't at all portable.
 *   o Register an exit handler with atexit(), and try to cope in it after
 *     exit() has been called.
 *
 * Here we try the last of these.  The one sticky part of it is that in our
 * exit handler we'll want to call glk_exit(), which will in all likelihood
 * call exit().  And multiple calls to exit() from a program are "undefined".
 *
 * In practice, C runtimes tend to do one of three things: they treat the
 * exit() call from the exit handler as if it was a return; they recurse
 * indefinitely through the hander; or they do something ugly (abort, for
 * example).  The first of these is fine, ideal in fact, and seems to be the
 * Linux and SVR4 behavior.  The second we can avoid with a flag.  The last
 * is the problem case, seen only with SVR3 (and even then, it occurs only
 * on program exit, after everything's cleaned up, and for that matter only
 * on abnormal exit).
 *
 * Note that here we're not expecting to get a call to this routine, and if
 * we do, and interpreter code is still running, it's a sign that we need
 * to take actions we'd hoped not to have to take.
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
 * Glk_exit() local wrapper.  This is the second part of trying to catch
 * and redirect calls to exit().  Glk_finalizer() above needs to know that
 * we called glk_exit() already from here, so it doesn't try to do it again.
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
   * Register gagt_finalizer() with atexit() to cleanup on exit.  Note that
   * this module doesn't expect the atexit() handler to be called on all
   * forms of exit -- see comments in gagt_finalizer() for more.
   */
  if (atexit (gagt_finalizer) != 0)
    {
      gagt_fatal ("GLK: Failed to register finalizer");
      gagt_exit ();
    }

  /*
   * If we're testing for a clean exit, deliberately call exit() to see what
   * happens.  We're hoping for a clean process termination, but our exit
   * code explores "undefined" ANSI.  If we get something ugly, like a core
   * dump, we'll want to set GLK[AGIL]_CLEAN_EXIT.
   */
  if (gagt_clean_exit_test)
    {
      gagt_agility_running = TRUE;
      exit (0);
    }

  /*
   * The final part of trapping exit().  Set the running flag, and call the
   * interpreter main function.  Clear the flag when the main function returns.
   */
  gagt_agility_running = TRUE;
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
glkunix_argumentlist_t glkunix_arguments[] = {
  {(char *) "-gf", glkunix_arg_NoValue,
   (char *) "-gf        Force Glk to use only a fixed width font"},
  {(char *) "-gp", glkunix_arg_NoValue,
   (char *) "-gp        Allow Glk to use only a proportional font"},
  {(char *) "-ga", glkunix_arg_NoValue,
   (char *) "-ga        Try to use a suitable Glk font automatically"},
  {(char *) "-gd", glkunix_arg_NoValue,
   (char *) "-gd        Delay for the full period in Glk"},
  {(char *) "-gh", glkunix_arg_NoValue,
   (char *) "-gh        Delay for approximately half the period in Glk"},
  {(char *) "-gn", glkunix_arg_NoValue,
   (char *) "-gn        Turn off all game delays in Glk"},
  {(char *) "-gr", glkunix_arg_NoValue,
   (char *) "-gr        Turn off Glk text replacement"},
  {(char *) "-gx", glkunix_arg_NoValue,
   (char *) "-gx        Turn off Glk abbreviation expansions"},
  {(char *) "-gs", glkunix_arg_NoValue,
   (char *) "-gs        Display a short status window in Glk"},
  {(char *) "-gl", glkunix_arg_NoValue,
   (char *) "-gl        Display an extended status window in Glk"},
  {(char *) "-gc", glkunix_arg_NoValue,
   (char *) "-gc        Turn off Glk command escapes in games"},
  {(char *) "-gD", glkunix_arg_NoValue,
   (char *) "-gD        Turn on Glk port module debug tracing"},
  {(char *) "-g#", glkunix_arg_NoValue,
   (char *) "-g#        Test for clean exit (Glk module debugging only)"},
  {(char *) "-1", glkunix_arg_NoValue,
   (char *) "-1         IRUN Mode: Print messages in first person"},
  {(char *) "-d", glkunix_arg_NoValue,
   (char *) "-d         Debug metacommand execution"},
  {(char *) "-t", glkunix_arg_NoValue,
   (char *) "-t         Test mode"},
  {(char *) "-c", glkunix_arg_NoValue,
   (char *) "-c         Create test file"},
  {(char *) "-m", glkunix_arg_NoValue,
   (char *) "-m         Force descriptions to be loaded from disk"},
#ifdef OPEN_AS_TEXT
  {(char *) "-b", glkunix_arg_NoValue,
   (char *) "-b         Open data files as binary files"},
#endif
  {(char *) "-p", glkunix_arg_NoValue,
   (char *) "-p         Debug parser"},
  {(char *) "-x", glkunix_arg_NoValue,
   (char *) "-x         Debug verb execution loop"},
  {(char *) "-a", glkunix_arg_NoValue,
   (char *) "-a         Debug disambiguation system"},
  {(char *) "-s", glkunix_arg_NoValue,
   (char *) "-s         Debug STANDARD message handler"},
#ifdef MEM_INFO
  {(char *) "-M", glkunix_arg_NoValue,
   (char *) "-M         Debug memory allocation"},
#endif
  {(char *) "", glkunix_arg_ValueCanFollow,
   (char *) "filename   game to run"},
  {NULL, glkunix_arg_End, NULL}
};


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

#ifdef GARGLK
  garglk_set_program_name("Agility 1.1.1.1");
  garglk_set_program_info(
                  "AGiliTy 1.1.1.1 by Robert Masenten\n"
                  "Glk port by Simon Baldwin\n"
  );
#endif /* GARGLK */

  return gagt_startup_code (data->argc, data->argv);
}
#endif /* _unix */
