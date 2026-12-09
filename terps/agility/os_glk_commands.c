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
 * os_glk_commands.c -- "glk ..." command escapes, and expansion of single-letter abbreviations.
 */

#include "os_glk_internal.h"

/* Glk AGiliTy port version number. */
static const glui32 GAGT_PORT_VERSION = 0x00010701;


/*---------------------------------------------------------------------*/
/*  Glk command escape functions                                       */
/*---------------------------------------------------------------------*/

/*
 * gagt_choice_t
 * gagt_setting_t
 * gagt_command_setting()
 *
 * The settings commands (script, inputlog, readlog, abbreviations, fonts,
 * delays, replacements, statusline, commands) all read the same way.
 *
 * A setting names its subject ("Glk transcript"), the verb that goes with
 * it ("is" or "are"), and its values, each with up to two other words the
 * user may type for it.  An on/off setting prints its value bare; a mode
 * prints it quoted, and is reported "set to" it.  Only the first `listed'
 * values are offered in the usage line.  get() returns the current value;
 * set() changes it and returns TRUE, or prints why it could not and
 * returns FALSE.
 */
typedef struct {
  const char *name;
  const char *alias1, *alias2;
  int value;
} gagt_choice_t;

typedef struct {
  const char *subject;
  const char *usage_subject;   /* Subject of "... can be", if different */
  const char *verb;
  int is_mode;
  const gagt_choice_t *choices;
  int listed;
  int (*get) (void);
  int (*set) (int value);
} gagt_setting_t;

static const gagt_choice_t GAGT_ON_OFF[] = {
  {"on", NULL, NULL, TRUE}, {"off", NULL, NULL, FALSE}, {NULL, NULL, NULL, 0}
};

static int
gagt_choice_matches (const gagt_choice_t *choice, const char *argument)
{
  return strcasecmp (argument, choice->name) == 0
         || (choice->alias1 && strcasecmp (argument, choice->alias1) == 0)
         || (choice->alias2 && strcasecmp (argument, choice->alias2) == 0);
}

static void
gagt_setting_report (const gagt_setting_t *setting,
                     const char *state, const char *name)
{
  gagt_normal_string (setting->subject);
  gagt_normal_char (' ');
  gagt_normal_string (setting->verb);
  gagt_normal_string (state);
  if (setting->is_mode)
    gagt_normal_char ('\'');
  gagt_normal_string (name);
  if (setting->is_mode)
    gagt_normal_char ('\'');
  gagt_normal_string (".\n");
}

static void
gagt_command_setting (const gagt_setting_t *setting, const char *argument)
{
  const gagt_choice_t *choice;
  int current, index;
  assert (argument);

  current = setting->get ();

  if (strlen (argument) == 0)
    {
      for (choice = setting->choices; choice->name; choice++)
        {
          if (choice->value == current)
            break;
        }
      if (!choice->name)
        {
          gagt_fatal ("GLK: Invalid setting value encountered");
          gagt_exit ();
        }
      gagt_setting_report (setting,
                           setting->is_mode ? " set to " : " ", choice->name);
      return;
    }

  for (choice = setting->choices; choice->name; choice++)
    {
      if (gagt_choice_matches (choice, argument))
        break;
    }

  if (!choice->name)
    {
      gagt_normal_string (setting->usage_subject
                          ? setting->usage_subject : setting->subject);
      gagt_normal_string (" can be ");
      for (index = 0; index < setting->listed; index++)
        {
          if (index > 0)
            gagt_normal_string (index == setting->listed - 1 ? ", or " : ", ");
          gagt_standout_string (setting->choices[index].name);
        }
      gagt_normal_string (".\n");
    }
  else if (current == choice->value)
    gagt_setting_report (setting, " already ", choice->name);
  else if (setting->set (choice->value))
    gagt_setting_report (setting, " now ", choice->name);
}


/*
 * gagt_command_script()
 *
 * Turn game output scripting (logging) on and off.
 *
 * The engine has its own transcript and input logs, and both pairs work
 * at once:
 *
 *   SCRIPT/UNSCRIPT  (interface.c script()) writes the game's text and the
 *                    player's input to scriptfile, in the game's IBM cp 437,
 *                    through textputs().  "glk script" instead echoes the
 *                    main window to a Glk stream, so it sees exactly what
 *                    the window got, in Unicode, status line excluded.
 *   LOG/REPLAY       (logon(), replay()) work in agt_readline() and
 *                    agt_getchar(), above this port, so they record or
 *                    replay every line, including those from a "glk
 *                    readlog".  "glk inputlog" and "glk readlog" work in
 *                    agt_input() and agt_getkey(): they record lines after
 *                    abbreviation expansion, and never glk commands.
 *
 * On Spatterlight, saving the scrollback and running a command script
 * (CommandScriptHandler) cover most of this from the application; the
 * glk commands remain for Gargoyle and other Glk libraries.
 */
static int
gagt_script_get (void)
{
  return gagt_transcript_stream != NULL;
}

static int
gagt_script_set (int value)
{
  frefid_t fileref;

  if (!value)
    {
      glk_stream_close (gagt_transcript_stream, NULL);
      gagt_transcript_stream = NULL;
      glk_window_set_echo_stream (gagt_main_window, NULL);
      return TRUE;
    }

  fileref = glk_fileref_create_by_prompt (fileusage_Transcript
                                          | fileusage_TextMode,
                                          filemode_WriteAppend, 0);
  if (fileref)
    {
      gagt_transcript_stream = glk_stream_open_file_uni (fileref,
                                                     filemode_WriteAppend, 0);
      glk_fileref_destroy (fileref);
    }
  if (!gagt_transcript_stream)
    {
      gagt_standout_string ("Glk transcript failed.\n");
      return FALSE;
    }

  glk_window_set_echo_stream (gagt_main_window, gagt_transcript_stream);
  return TRUE;
}

static void
gagt_command_script (const char *argument)
{
  static const gagt_setting_t setting = {
    "Glk transcript", NULL, "is", FALSE, GAGT_ON_OFF, 2,
    gagt_script_get, gagt_script_set
  };
  gagt_command_setting (&setting, argument);
}


/*
 * gagt_command_inputlog()
 *
 * Turn game input logging on and off.
 */
static int
gagt_inputlog_get (void)
{
  return gagt_inputlog_stream != NULL;
}

static int
gagt_inputlog_set (int value)
{
  frefid_t fileref;

  if (!value)
    {
      glk_stream_close (gagt_inputlog_stream, NULL);
      gagt_inputlog_stream = NULL;
      return TRUE;
    }

  fileref = glk_fileref_create_by_prompt (fileusage_InputRecord
                                          | fileusage_BinaryMode,
                                          filemode_WriteAppend, 0);
  if (fileref)
    {
      gagt_inputlog_stream = glk_stream_open_file (fileref,
                                                   filemode_WriteAppend, 0);
      glk_fileref_destroy (fileref);
    }
  if (!gagt_inputlog_stream)
    {
      gagt_standout_string ("Glk input logging failed.\n");
      return FALSE;
    }
  return TRUE;
}

static void
gagt_command_inputlog (const char *argument)
{
  static const gagt_setting_t setting = {
    "Glk input logging", NULL, "is", FALSE, GAGT_ON_OFF, 2,
    gagt_inputlog_get, gagt_inputlog_set
  };
  gagt_command_setting (&setting, argument);
}


/*
 * gagt_command_readlog()
 *
 * Set the game input log, to read input from a file.
 */
static int
gagt_readlog_get (void)
{
  return gagt_readlog_stream != NULL;
}

static int
gagt_readlog_set (int value)
{
  frefid_t fileref;

  if (!value)
    {
      glk_stream_close (gagt_readlog_stream, NULL);
      gagt_readlog_stream = NULL;
      return TRUE;
    }

  fileref = glk_fileref_create_by_prompt (fileusage_InputRecord
                                          | fileusage_BinaryMode,
                                          filemode_Read, 0);
  if (fileref)
    {
      if (glk_fileref_does_file_exist (fileref))
        gagt_readlog_stream = glk_stream_open_file (fileref, filemode_Read, 0);
      glk_fileref_destroy (fileref);
    }
  if (!gagt_readlog_stream)
    {
      gagt_standout_string ("Glk read log failed.\n");
      return FALSE;
    }
  return TRUE;
}

static void
gagt_command_readlog (const char *argument)
{
  static const gagt_setting_t setting = {
    "Glk read log", NULL, "is", FALSE, GAGT_ON_OFF, 2,
    gagt_readlog_get, gagt_readlog_set
  };
  gagt_command_setting (&setting, argument);
}


/*
 * gagt_command_abbreviations()
 *
 * Turn abbreviation expansions on and off.
 */
static int
gagt_abbreviations_get (void)
{
  return gagt_abbreviations_enabled;
}

static int
gagt_abbreviations_set (int value)
{
  gagt_abbreviations_enabled = value;
  return TRUE;
}

static void
gagt_command_abbreviations (const char *argument)
{
  static const gagt_setting_t setting = {
    "Glk abbreviation expansions", NULL, "are", FALSE, GAGT_ON_OFF, 2,
    gagt_abbreviations_get, gagt_abbreviations_set
  };
  gagt_command_setting (&setting, argument);
}


/*
 * gagt_command_fonts()
 *
 * Set the value for gagt_font_mode depending on the argument from the
 * user's command escape.
 *
 * Despite our best efforts, font control may still be wrong in some games.
 * This command gives us a chance to correct that.
 */
static int
gagt_fonts_get (void)
{
  return gagt_font_mode;
}

static int
gagt_fonts_set (int value)
{
  gagt_font_mode = (gagt_font_mode_t) value;
  return TRUE;
}

static void
gagt_command_fonts (const char *argument)
{
  /* The usage line avoids mentioning the debug setting. */
  static const gagt_choice_t choices[] = {
    {"fixed", NULL, NULL, FONT_FIXED_WIDTH},
    {"proportional", "variable", NULL, FONT_PROPORTIONAL},
    {"automatic", "auto", NULL, FONT_AUTOMATIC},
    {"debug", NULL, NULL, FONT_DEBUG},
    {NULL, NULL, NULL, 0}
  };
  static const gagt_setting_t setting = {
    "Glk font control", NULL, "is", TRUE, choices, 3,
    gagt_fonts_get, gagt_fonts_set
  };
  gagt_command_setting (&setting, argument);
}


/*
 * gagt_command_delays()
 *
 * Set a value for gagt_delay_mode depending on the argument from
 * the user's command escape.
 */
static int
gagt_delays_get (void)
{
  return gagt_delay_mode;
}

static int
gagt_delays_set (int value)
{
  gagt_delay_mode = (gagt_delay_mode_t) value;
  return TRUE;
}

static void
gagt_command_delays (const char *argument)
{
  static const gagt_choice_t choices[] = {
    {"full", "on", NULL, DELAY_FULL},
    {"short", "half", NULL, DELAY_SHORT},
    {"none", "off", NULL, DELAY_OFF},
    {NULL, NULL, NULL, 0}
  };
  static const gagt_setting_t setting = {
    "Glk delay mode", NULL, "is", TRUE, choices, 3,
    gagt_delays_get, gagt_delays_set
  };

  if (!glk_gestalt (gestalt_Timer, 0))
    {
      gagt_normal_string ("Glk delays are not available.\n");
      return;
    }
  gagt_command_setting (&setting, argument);
}


/*
 * gagt_command_replacements()
 *
 * Turn Glk special paragraph replacement on and off.
 */
static int
gagt_replacements_get (void)
{
  return gagt_replacement_enabled;
}

static int
gagt_replacements_set (int value)
{
  gagt_replacement_enabled = value;
  return TRUE;
}

static void
gagt_command_replacements (const char *argument)
{
  static const gagt_setting_t setting = {
    "Glk replacements", NULL, "are", FALSE, GAGT_ON_OFF, 2,
    gagt_replacements_get, gagt_replacements_set
  };
  gagt_command_setting (&setting, argument);
}


/*
 * gagt_command_statusline()
 *
 * Turn the extended status line on and off.
 */
static int
gagt_statusline_get (void)
{
  return gagt_extended_status_enabled;
}

static int
gagt_statusline_set (int value)
{
  /* Expand the status window to a second line, or shrink it to one. */
  glk_window_set_arrangement (glk_window_get_parent (gagt_status_window),
                              winmethod_Above | winmethod_Fixed,
                              value ? 2 : 1, NULL);
  gagt_extended_status_enabled = value;
  return TRUE;
}

static void
gagt_command_statusline (const char *argument)
{
  static const gagt_choice_t choices[] = {
    {"extended", "full", NULL, TRUE},
    {"short", "normal", NULL, FALSE},
    {NULL, NULL, NULL, 0}
  };
  static const gagt_setting_t setting = {
    "Glk status line mode", "Glk status line", "is", TRUE, choices, 2,
    gagt_statusline_get, gagt_statusline_set
  };

  if (!gagt_status_window)
    {
      gagt_normal_string ("Glk status window is not available.\n");
      return;
    }
  gagt_command_setting (&setting, argument);
}


/*
 * gagt_command_commands()
 *
 * Turn command escapes off.  Once off, there's no way to turn them back on.
 * Commands must be on already to enter this function.
 */
static int
gagt_commands_get (void)
{
  return gagt_commands_enabled;
}

static int
gagt_commands_set (int value)
{
  gagt_commands_enabled = value;
  return TRUE;
}

static void
gagt_command_commands (const char *argument)
{
  static const gagt_setting_t setting = {
    "Glk commands", NULL, "are", FALSE, GAGT_ON_OFF, 2,
    gagt_commands_get, gagt_commands_set
  };
  gagt_command_setting (&setting, argument);
}


/*
 * gagt_command_width()
 *
 * Print out the (approximate) display width, from status_width.  It's
 * approximate because the main window might include a scrollbar that
 * the status window doesn't have, may use a different size font, and so
 * on.  But the main window won't tell us a width at all - it always
 * returns zero.  If we don't happen to have a status window available
 * to us, there's not much we can say.
 *
 * Note that this function uses the interpreter variable status_width,
 * so it's important to keep this updated with the current window size at
 * all times.
 */
static void
gagt_command_width (const char *argument)
{
  char buffer[16];
  assert (argument);

  if (!gagt_status_window)
    {
      gagt_normal_string ("Glk's current display width is unknown.\n");
      return;
    }

  gagt_normal_string ("Glk's current display width is approximately ");
  snprintf (buffer, sizeof(buffer), "%d", status_width);
  gagt_normal_string (buffer);
  gagt_normal_string (status_width == 1 ? " character" : " characters");
  gagt_normal_string (".\n");
}


/*
 * gagt_command_print_version_number()
 * gagt_command_version()
 *
 * Print out the Glk library version number.
 */
static void
gagt_command_print_version_number (glui32 version)
{
  char buffer[64];

  snprintf (buffer, sizeof(buffer), "%u.%u.%u",
            version >> 16, (version >> 8) & 0xff, version & 0xff);
  gagt_normal_string (buffer);
}

static void
gagt_command_version (const char *argument)
{
  glui32 version;
  assert (argument);

  gagt_normal_string ("This is version ");
  gagt_command_print_version_number (GAGT_PORT_VERSION);
  gagt_normal_string (" of the Glk AGiliTy port.\n");

  version = glk_gestalt (gestalt_Version, 0);
  gagt_normal_string ("The Glk library version is ");
  gagt_command_print_version_number (version);
  gagt_normal_string (".\n");
}


/*
 * gagt_command_license()
 *
 * Print licensing terms.
 */
static void
gagt_command_license (const char *argument)
{
  assert (argument);

  gagt_normal_string ("This program is free software; you can redistribute it"
                      " and/or modify it under the terms of version 2 of the"
                      " GNU General Public License as published by the Free"
                      " Software Foundation.\n\n");

  gagt_normal_string ("This program is distributed in the hope that it will be"
                      " useful, but ");
  gagt_standout_string ("WITHOUT ANY WARRANTY");
  gagt_normal_string ("; without even the implied warranty of ");
  gagt_standout_string ("MERCHANTABILITY");
  gagt_normal_string (" or ");
  gagt_standout_string ("FITNESS FOR A PARTICULAR PURPOSE");
  gagt_normal_string (".  See the GNU General Public License for more"
                      " details.\n\n");

  gagt_normal_string ("You should have received a copy of the GNU General"
                      " Public License along with this program; if not, write"
                      " to the Free Software Foundation, Inc., 51 Franklin"
                      " Street, Fifth Floor, Boston, MA 02110-1301 USA\n\n");

  gagt_normal_string ("Please report any bugs, omissions, or misfeatures to ");
  gagt_standout_string ("simon_baldwin@yahoo.com");
  gagt_normal_string (".\n");
}


/* Glk subcommands and handler functions. */
typedef const struct
{
  const char * const command;                     /* Glk subcommand. */
  void (* const handler) (const char *argument);  /* Subcommand handler. */
  const int takes_argument;                       /* Argument flag. */
  const char * const help;  /* For glk help: {...} marks a command, shown
                               in the standout style. */
} gagt_command_t;
typedef gagt_command_t *gagt_commandref_t;

static void gagt_command_summary (const char *argument);
static void gagt_command_help (const char *argument);

static gagt_command_t GAGT_COMMAND_TABLE[] = {
  {"summary", gagt_command_summary, FALSE,
   "Prints a summary of all the current Glk AGiliTy settings.\n"},
  {"script", gagt_command_script, TRUE,
   "Logs the game's output to a file.\n\nUse {glk script on} to begin "
   "logging game output, and {glk script off} to end it.  Glk AGiliTy will "
   "ask you for a file when you turn scripts on.\n"},
  {"inputlog", gagt_command_inputlog, TRUE,
   "Records the commands you type into a game.\n\nUse {glk inputlog on}, "
   "to begin recording your commands, and {glk inputlog off} to turn off "
   "input logs.  You can play back recorded commands into a game with the "
   "{glk readlog} command.\n"},
  {"readlog", gagt_command_readlog, TRUE,
   "Plays back commands recorded with {glk inputlog on}.\n\nUse {glk "
   "readlog on}.  Command play back stops at the end of the file.  You can "
   "also play back commands from a text file created using any standard "
   "editor.\n"},
  {"abbreviations", gagt_command_abbreviations, TRUE,
   "Controls abbreviation expansion.\n\nGlk AGiliTy automatically expands "
   "several standard single letter abbreviations for you; for example, "
   "\"x\" becomes \"examine\".  Use {glk abbreviations on} to turn this "
   "feature on, and {glk abbreviations off} to turn it off.  While the "
   "feature is on, you can bypass abbreviation expansion for an individual "
   "game command by prefixing it with a single quote.\n"},
  {"fonts", gagt_command_fonts, TRUE,
   "Controls the way Glk AGiliTy uses fonts.\n\nAGT games normally assume "
   "80x25 monospaced font displays.  Glk can often use proportional "
   "fonts.  To try to improve text display, Glk AGiliTy will attempt to "
   "automatically detect when game text can be displayed safely in a "
   "proportional font, and when fixed width fonts are required.  For some "
   "games, however, you may need to override it.  Use {glk fonts "
   "automatic}, {glk fonts proportional}, and {glk fonts fixed} to switch "
   "between Glk AGiliTy font modes.\n"},
  {"delays", gagt_command_delays, TRUE,
   "Shortens, or eliminates, AGT game delays.\n\nUse {glk delays full}, "
   "{glk delays short}, or {glk delays none}.  In Glk AGiliTy, you can "
   "also end an AGT game's delay early, by pressing Space while the game "
   "is delaying.\n"},
  {"width", gagt_command_width, FALSE,
   "Prints the screen width available for fixed font display.\n\nEven "
   "though Glk AGiliTy tries to handle issues surrounding proportional "
   "font displays for you automatically, some game elements may still need "
   "to display in fixed width fonts.  These elements will be happiest if "
   "the available screen width is at least 80 columns.\n"},
  {"replacements", gagt_command_replacements, TRUE,
   "Controls game text scanning and replacement.\n\nGlk AGiliTy can "
   "monitor the game's output, and replace a few selected standard "
   "messages with equivalents, printed using a style that stands out "
   "better in Glk displays.  Use {glk replacements on} to turn this "
   "feature on, and {glk replacements off} to turn it off.\n"},
  {"statusline", gagt_command_statusline, TRUE,
   "Controls the Glk AGiliTy status line display.\n\nUse {glk statusline "
   "extended} to display a full, two line status display, and {glk "
   "statusline short} for a single line status display.\n"},
  {"version", gagt_command_version, FALSE,
   "Prints the version numbers of the Glk library and the Glk AGiliTy "
   "port.\n"},
  {"commands", gagt_command_commands, TRUE,
   "Turn off Glk commands.\n\nUse {glk commands off} to disable all Glk "
   "commands, including this one.  Once turned off, there is no way to "
   "turn Glk commands back on while inside the game.\n"},
  {"license", gagt_command_license, FALSE,
   "Prints Glk AGiliTy's software license.\n"},
  {"help", gagt_command_help, TRUE, NULL},
  {NULL, NULL, FALSE, NULL}
};


/*
 * gagt_command_summary()
 *
 * Report all current Glk settings.
 */
static void
gagt_command_summary (const char *argument)
{
  gagt_commandref_t entry;
  assert (argument);

  /*
   * Call handlers that have status to report with an empty argument,
   * prompting each to print its current setting.
   */
  for (entry = GAGT_COMMAND_TABLE; entry->command; entry++)
    {
      if (entry->handler == gagt_command_summary
            || entry->handler == gagt_command_license
            || entry->handler == gagt_command_help)
        continue;

      entry->handler ("");
    }
}


/*
 * gagt_help_string()
 *
 * Print a command's help text, with each {...} in the standout style.
 */
static void
gagt_help_string (const char *text)
{
  char *copy, *p, *mark;

  copy = gagt_malloc (strlen (text) + 1);
  strcpy (copy, text);
  for (p = copy; *p; p = mark + 1)
    {
      mark = strchr (p, '{');
      if (!mark)
        {
          gagt_normal_string (p);
          break;
        }
      *mark = '\0';
      gagt_normal_string (p);
      p = mark + 1;
      mark = strchr (p, '}');
      assert (mark);
      *mark = '\0';
      gagt_standout_string (p);
    }
  free (copy);
}


/*
 * gagt_command_help()
 *
 * Document the available Glk commands.
 */
static void
gagt_command_help (const char *command)
{
  gagt_commandref_t entry, matched;
  assert (command);

  if (strlen (command) == 0)
    {
      gagt_normal_string ("Glk commands are");
      for (entry = GAGT_COMMAND_TABLE; entry->command; entry++)
        {
          gagt_commandref_t next;

          next = entry + 1;
          gagt_normal_string (next->command ? " " : " and ");
          gagt_standout_string (entry->command);
          gagt_normal_string (next->command ? "," : ".\n\n");
        }

      gagt_normal_string ("Glk commands may be abbreviated, as long as"
                          " the abbreviation is unambiguous.  Use ");
      gagt_standout_string ("glk help");
      gagt_normal_string (" followed by a Glk command name for help on that"
                          " command.\n");
      return;
    }

  matched = NULL;
  for (entry = GAGT_COMMAND_TABLE; entry->command; entry++)
    {
      if (strncasecmp (command, entry->command, strlen (command)) == 0)
        {
          if (matched)
            {
              gagt_normal_string ("The Glk command ");
              gagt_standout_string (command);
              gagt_normal_string (" is ambiguous.  Try ");
              gagt_standout_string ("glk help");
              gagt_normal_string (" for more information.\n");
              return;
            }
          matched = entry;
        }
    }
  if (!matched)
    {
      gagt_normal_string ("The Glk command ");
      gagt_standout_string (command);
      gagt_normal_string (" is not valid.  Try ");
      gagt_standout_string ("glk help");
      gagt_normal_string (" for more information.\n");
      return;
    }

  if (matched->handler == gagt_command_help)
    gagt_command_help ("");
  else if (matched->help)
    gagt_help_string (matched->help);
  else
    gagt_normal_string ("There is no help available on that Glk command."
                        "  Sorry.\n");
}


/*
 * gagt_command_escape()
 *
 * This function is handed each input line.  If the line contains a specific
 * Glk port command, handle it and return TRUE, otherwise return FALSE.
 */
int
gagt_command_escape (const char *string)
{
  int posn;
  char *string_copy, *command, *argument;
  assert (string);

  /*
   * Return FALSE if the string doesn't begin with the Glk command escape
   * introducer.
   */
  posn = strspn (string, "\t ");
  if (strncasecmp (string + posn, "glk", strlen ("glk")) != 0)
    return FALSE;

  /* Take a copy of the string, without any leading space or introducer. */
  string_copy = gagt_malloc (strlen (string + posn) + 1 - strlen ("glk"));
  strncpy (string_copy, string + posn + strlen ("glk"),
           strlen (string + posn) + 1 - strlen ("glk"));

  /*
   * Find the subcommand; the first word in the string copy.  Find its end,
   * and ensure it terminates with a NUL.
   */
  posn = strspn (string_copy, "\t ");
  command = string_copy + posn;
  posn += strcspn (string_copy + posn, "\t ");
  if (string_copy[posn] != '\0')
    string_copy[posn++] = '\0';

  /*
   * Now find any argument data for the command, ensuring it too terminates
   * with a NUL.
   */
  posn += strspn (string_copy + posn, "\t ");
  argument = string_copy + posn;
  posn += strcspn (string_copy + posn, "\t ");
  string_copy[posn] = '\0';

  /*
   * Try to handle the command and argument as a Glk subcommand.  If it
   * doesn't run unambiguously, print command usage.  Treat an empty command
   * as "help".
   */
  if (strlen (command) > 0)
    {
      gagt_commandref_t entry, matched;
      int matches;

      /*
       * Search for the first unambiguous table command string matching
       * the command passed in.
       */
      matches = 0;
      matched = NULL;
      for (entry = GAGT_COMMAND_TABLE; entry->command; entry++)
        {
          if (strncasecmp (command, entry->command, strlen (command)) == 0)
            {
              matches++;
              matched = entry;
            }
        }

      /* If the match was unambiguous, call the command handler. */
      if (matches == 1)
        {
          gagt_normal_char ('\n');
          matched->handler (argument);

          if (!matched->takes_argument && strlen (argument) > 0)
            {
              gagt_normal_string ("[The ");
              gagt_standout_string (matched->command);
              gagt_normal_string (" command ignores arguments.]\n");
            }
        }

      /* No match, or the command was ambiguous. */
      else
        {
          gagt_normal_string ("\nThe Glk command ");
          gagt_standout_string (command);
          gagt_normal_string (" is ");
          gagt_normal_string (matches == 0 ? "not valid" : "ambiguous");
          gagt_normal_string (".  Try ");
          gagt_standout_string ("glk help");
          gagt_normal_string (" for more information.\n");
        }
    }
  else
    {
      gagt_normal_char ('\n');
      gagt_command_help ("");
    }

  /* The string contained a Glk command; return TRUE. */
  free (string_copy);
  return TRUE;
}
