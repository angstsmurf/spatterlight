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
 * os_glk_commands.c -- "glk ..." command escapes.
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
 * values are offered in the usage line.
 *
 * The value lives in one of three places.  A file setting is on while its
 * stream is open.  A plain setting is an int variable.  Otherwise get()
 * returns the current value, and set() changes it and returns TRUE, or
 * prints why it could not and returns FALSE.
 */
typedef struct {
  const char *name;
  const char *alias1, *alias2;
  int value;
} gagt_choice_t;

/* A setting that is on while a file is open: the stream, how to ask for
   the file, and what to say if it can't be opened. */
typedef struct {
  strid_t *stream;
  glui32 usage, mode;
  int unicode;              /* Opened with glk_stream_open_file_uni */
  int echo;                 /* Echoes the main window */
  const char *failure;
} gagt_file_setting_t;

typedef struct {
  const char *subject;
  const char *usage_subject;   /* Subject of "... can be", if different */
  const char *verb;
  int is_mode;
  const gagt_choice_t *choices;
  int listed;
  const gagt_file_setting_t *file;     /* What it sets: a file, */
  int *variable;                       /*   or one of gagt_settings, */
  int (*set) (int value);              /*   through this if not NULL;
                                            FALSE if it can't be done */
  int (*available) (void);             /* If not always so, whether the
                                          library can do it, */
  const char *unavailable;             /*   and what to say if not */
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

/* Close the file, or ask for one and open it. */
static int
gagt_file_setting_set (const gagt_file_setting_t *file, int value)
{
  frefid_t fileref;

  if (!value)
    {
      gagt_close_stream (file->stream);
      if (file->echo)
        glk_window_set_echo_stream (gagt_main_window, NULL);
      return TRUE;
    }

  fileref = gagt_prompt_fileref (file->usage, file->mode);
  if (fileref)
    {
      *file->stream = file->unicode
                      ? glk_stream_open_file_uni (fileref, file->mode, 0)
                      : glk_stream_open_file (fileref, file->mode, 0);
      glk_fileref_destroy (fileref);
    }
  if (!*file->stream)
    {
      gagt_standout_string (file->failure);
      return FALSE;
    }

  if (file->echo)
    glk_window_set_echo_stream (gagt_main_window, *file->stream);
  return TRUE;
}

static int
gagt_setting_get (const gagt_setting_t *setting)
{
  return setting->file ? *setting->file->stream != NULL : *setting->variable;
}

static int
gagt_setting_set (const gagt_setting_t *setting, int value)
{
  if (setting->file)
    return gagt_file_setting_set (setting->file, value);
  if (setting->set)
    return setting->set (value);
  *setting->variable = value;
  return TRUE;
}

static void
gagt_command_setting (const gagt_setting_t *setting, const char *argument)
{
  const gagt_choice_t *choice;
  int current, index;
  assert (argument);

  if (setting->available && !setting->available ())
    {
      gagt_normal_string (setting->unavailable);
      return;
    }
  current = gagt_setting_get (setting);

  if (strlen (argument) == 0)
    {
      for (choice = setting->choices; choice->name; choice++)
        {
          if (choice->value == current)
            break;
        }
      if (!choice->name)
        gagt_fatal ("GLK: Invalid setting value encountered");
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
  else if (gagt_setting_set (setting, choice->value))
    gagt_setting_report (setting, " now ", choice->name);
}


/*
 * The file settings: script, inputlog and readlog.
 *
 * The engine has its own transcript and input logs, and both pairs work
 * at once:
 *
 *   SCRIPT/UNSCRIPT  (agil.c script()) writes the game's text and the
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
static const gagt_file_setting_t GAGT_SCRIPT_FILE = {
  &gagt_transcript_stream, fileusage_Transcript | fileusage_TextMode,
  filemode_WriteAppend, TRUE, TRUE, "Glk transcript failed.\n"
};
static const gagt_file_setting_t GAGT_INPUTLOG_FILE = {
  &gagt_inputlog_stream, fileusage_InputRecord | fileusage_BinaryMode,
  filemode_WriteAppend, FALSE, FALSE, "Glk input logging failed.\n"
};
static const gagt_file_setting_t GAGT_READLOG_FILE = {
  &gagt_readlog_stream, fileusage_InputRecord | fileusage_BinaryMode,
  filemode_Read, FALSE, FALSE, "Glk read log failed.\n"
};

static const gagt_setting_t GAGT_SCRIPT_SETTING = {
  .subject = "Glk transcript", .verb = "is", .choices = GAGT_ON_OFF, .listed = 2,
  .file = &GAGT_SCRIPT_FILE
};
static const gagt_setting_t GAGT_INPUTLOG_SETTING = {
  .subject = "Glk input logging", .verb = "is", .choices = GAGT_ON_OFF, .listed = 2,
  .file = &GAGT_INPUTLOG_FILE
};
static const gagt_setting_t GAGT_READLOG_SETTING = {
  .subject = "Glk read log", .verb = "is", .choices = GAGT_ON_OFF, .listed = 2,
  .file = &GAGT_READLOG_FILE
};


/* The plain on/off settings. */
static const gagt_setting_t GAGT_ABBREVIATIONS_SETTING = {
  .subject = "Glk abbreviation expansions", .verb = "are", .choices = GAGT_ON_OFF, .listed = 2,
  .variable = &gagt_settings.abbreviations
};

/* Special paragraph replacement. */
static const gagt_setting_t GAGT_REPLACEMENTS_SETTING = {
  .subject = "Glk replacements", .verb = "are", .choices = GAGT_ON_OFF, .listed = 2,
  .variable = &gagt_settings.replacements
};

/* Command escapes: once off, there's no way to turn them back on, as
   commands must be on already to get here. */
static const gagt_setting_t GAGT_COMMANDS_SETTING = {
  .subject = "Glk commands", .verb = "are", .choices = GAGT_ON_OFF, .listed = 2,
  .variable = &gagt_settings.commands
};

/* The game's own text colours, or the theme's. */
static const gagt_setting_t GAGT_COLOURS_SETTING = {
  .subject = "Game colours", .verb = "are", .choices = GAGT_ON_OFF, .listed = 2,
  .variable = &gagt_settings.colours, .set = gagt_colours_set
};


/*
 * The fonts setting.  Despite our best efforts, font control may still be
 * wrong in some games.  This command gives us a chance to correct that.
 * The usage line avoids mentioning the debug setting.
 */
static const gagt_choice_t GAGT_FONT_CHOICES[] = {
  {"fixed", NULL, NULL, FONT_FIXED_WIDTH},
  {"proportional", "variable", NULL, FONT_PROPORTIONAL},
  {"automatic", "auto", NULL, FONT_AUTOMATIC},
  {"debug", NULL, NULL, FONT_DEBUG},
  {NULL, NULL, NULL, 0}
};
static const gagt_setting_t GAGT_FONTS_SETTING = {
  .subject = "Glk font control", .verb = "is", .is_mode = TRUE,
  .choices = GAGT_FONT_CHOICES, .listed = 3,
  .variable = &gagt_settings.font_mode
};


/* The delays setting. */
static int
gagt_delays_available (void)
{
  return glk_gestalt (gestalt_Timer, 0) != 0;
}

static const gagt_choice_t GAGT_DELAY_CHOICES[] = {
  {"full", "on", NULL, DELAY_FULL},
  {"short", "half", NULL, DELAY_SHORT},
  {"none", "off", NULL, DELAY_OFF},
  {NULL, NULL, NULL, 0}
};
static const gagt_setting_t GAGT_DELAYS_SETTING = {
  .subject = "Glk delay mode", .verb = "is", .is_mode = TRUE,
  .choices = GAGT_DELAY_CHOICES, .listed = 3,
  .variable = &gagt_settings.delay_mode,
  .available = gagt_delays_available,
  .unavailable = "Glk delays are not available.\n"
};


/* The status line setting: one line, or two. */
static int
gagt_statusline_available (void)
{
  return gagt_status_window != NULL;
}

static int
gagt_statusline_set (int value)
{
  /* Expand the status window to a second line, or shrink it to one. */
  gagt_settings.extended_status = value;
  gagt_status_set_height (gagt_status_normal_height ());
  return TRUE;
}

static const gagt_choice_t GAGT_STATUSLINE_CHOICES[] = {
  {"extended", "full", NULL, TRUE},
  {"short", "normal", NULL, FALSE},
  {NULL, NULL, NULL, 0}
};
static const gagt_setting_t GAGT_STATUSLINE_SETTING = {
  .subject = "Glk status line mode", .usage_subject = "Glk status line",
  .verb = "is", .is_mode = TRUE,
  .choices = GAGT_STATUSLINE_CHOICES, .listed = 2,
  .variable = &gagt_settings.extended_status, .set = gagt_statusline_set,
  .available = gagt_statusline_available,
  .unavailable = "Glk status window is not available.\n"
};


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


/* What a Glk subcommand does with its argument, and in the summary. */
enum {
  GAGT_CMD_ARGUMENT = 1,    /* Takes an argument */
  GAGT_CMD_REPORTS = 2,     /* Without one, reports something for "glk summary" */
  GAGT_CMD_SETTING = GAGT_CMD_ARGUMENT | GAGT_CMD_REPORTS
};

/* Glk subcommands and handler functions. */
typedef const struct
{
  const char * const command;                     /* Glk subcommand. */
  void (* const handler) (const char *argument);  /* Subcommand handler, */
  const gagt_setting_t * const setting;           /*   or the setting. */
  const int flags;                                /* GAGT_CMD_... */
  const char * const help;  /* For glk help: {...} marks a command, shown
                               in the standout style. */
} gagt_command_t;
typedef gagt_command_t *gagt_commandref_t;

static void gagt_command_summary (const char *argument);
static void gagt_command_help (const char *argument);

static gagt_command_t GAGT_COMMAND_TABLE[] = {
  {"summary", gagt_command_summary, NULL, 0,
   "Prints a summary of all the current Glk AGiliTy settings.\n"},
  {"script", NULL, &GAGT_SCRIPT_SETTING, GAGT_CMD_SETTING,
   "Logs the game's output to a file.\n\nUse {glk script on} to begin "
   "logging game output, and {glk script off} to end it.  Glk AGiliTy will "
   "ask you for a file when you turn scripts on.\n"},
  {"inputlog", NULL, &GAGT_INPUTLOG_SETTING, GAGT_CMD_SETTING,
   "Records the commands you type into a game.\n\nUse {glk inputlog on}, "
   "to begin recording your commands, and {glk inputlog off} to turn off "
   "input logs.  You can play back recorded commands into a game with the "
   "{glk readlog} command.\n"},
  {"readlog", NULL, &GAGT_READLOG_SETTING, GAGT_CMD_SETTING,
   "Plays back commands recorded with {glk inputlog on}.\n\nUse {glk "
   "readlog on}.  Command play back stops at the end of the file.  You can "
   "also play back commands from a text file created using any standard "
   "editor.\n"},
  {"abbreviations", NULL, &GAGT_ABBREVIATIONS_SETTING, GAGT_CMD_SETTING,
   "Controls abbreviation expansion.\n\nGlk AGiliTy automatically expands "
   "several standard single letter abbreviations for you; for example, "
   "\"x\" becomes \"examine\".  Use {glk abbreviations on} to turn this "
   "feature on, and {glk abbreviations off} to turn it off.  While the "
   "feature is on, you can bypass abbreviation expansion for an individual "
   "game command by prefixing it with a single quote.\n"},
  {"fonts", NULL, &GAGT_FONTS_SETTING, GAGT_CMD_SETTING,
   "Controls the way Glk AGiliTy uses fonts.\n\nAGT games normally assume "
   "80x25 monospaced font displays.  Glk can often use proportional "
   "fonts.  To try to improve text display, Glk AGiliTy will attempt to "
   "automatically detect when game text can be displayed safely in a "
   "proportional font, and when fixed width fonts are required.  For some "
   "games, however, you may need to override it.  Use {glk fonts "
   "automatic}, {glk fonts proportional}, and {glk fonts fixed} to switch "
   "between Glk AGiliTy font modes.\n"},
  {"colours", NULL, &GAGT_COLOURS_SETTING, GAGT_CMD_SETTING,
   "Shows the game in its own colours.\n\nAGT games have their own colours "
   "for text, the player's input and the status line, as on a PC: "
   "normally cyan text on black, but a game can choose others.  Use {glk "
   "colours on} to show them, and {glk colours off} to go back to your "
   "own colours.  {glk colors} works too.\n"},
  {"delays", NULL, &GAGT_DELAYS_SETTING, GAGT_CMD_SETTING,
   "Shortens, or eliminates, AGT game delays.\n\nUse {glk delays full}, "
   "{glk delays short}, or {glk delays none}.  In Glk AGiliTy, you can "
   "also end an AGT game's delay early, by pressing Space while the game "
   "is delaying.\n"},
  {"width", gagt_command_width, NULL, GAGT_CMD_REPORTS,
   "Prints the screen width available for fixed font display.\n\nEven "
   "though Glk AGiliTy tries to handle issues surrounding proportional "
   "font displays for you automatically, some game elements may still need "
   "to display in fixed width fonts.  These elements will be happiest if "
   "the available screen width is at least 80 columns.\n"},
  {"replacements", NULL, &GAGT_REPLACEMENTS_SETTING, GAGT_CMD_SETTING,
   "Controls game text scanning and replacement.\n\nGlk AGiliTy can "
   "monitor the game's output, and replace a few selected standard "
   "messages with equivalents, printed using a style that stands out "
   "better in Glk displays.  Use {glk replacements on} to turn this "
   "feature on, and {glk replacements off} to turn it off.\n"},
  {"statusline", NULL, &GAGT_STATUSLINE_SETTING, GAGT_CMD_SETTING,
   "Controls the Glk AGiliTy status line display.\n\nUse {glk statusline "
   "extended} to display a full, two line status display, and {glk "
   "statusline short} for a single line status display.\n"},
  {"version", gagt_command_version, NULL, GAGT_CMD_REPORTS,
   "Prints the version numbers of the Glk library and the Glk AGiliTy "
   "port.\n"},
  {"commands", NULL, &GAGT_COMMANDS_SETTING, GAGT_CMD_SETTING,
   "Turn off Glk commands.\n\nUse {glk commands off} to disable all Glk "
   "commands, including this one.  Once turned off, there is no way to "
   "turn Glk commands back on while inside the game.\n"},
  {"license", gagt_command_license, NULL, 0,
   "Prints Glk AGiliTy's software license.\n"},
  {"help", gagt_command_help, NULL, GAGT_CMD_ARGUMENT, NULL},
  {NULL, NULL, NULL, 0, NULL}
};


static void
gagt_command_run (gagt_commandref_t entry, const char *argument)
{
  if (entry->setting)
    gagt_command_setting (entry->setting, argument);
  else
    entry->handler (argument);
}

/*
 * gagt_command_lookup()
 *
 * The table entry word stands for, as the whole command or an abbreviation
 * of it; NULL if none does, or if more than one does (then *ambiguous is
 * set).  "color" and "colors" stand for "colours".
 */
static gagt_commandref_t
gagt_command_lookup (const char *word, int *ambiguous)
{
  gagt_commandref_t entry, matched = NULL;
  int matches = 0;

  if (strlen (word) >= 5 && strncasecmp (word, "colors", strlen (word)) == 0)
    word = "colours";

  for (entry = GAGT_COMMAND_TABLE; entry->command; entry++)
    {
      if (strncasecmp (word, entry->command, strlen (word)) == 0)
        {
          matches++;
          matched = entry;
        }
    }
  *ambiguous = matches > 1;
  return matches == 1 ? matched : NULL;
}

/* "The Glk command <word> is not valid" (or ambiguous), and where to look. */
static void
gagt_command_unknown (const char *word, int ambiguous)
{
  gagt_normal_string ("The Glk command ");
  gagt_standout_string (word);
  gagt_normal_string (" is ");
  gagt_normal_string (ambiguous ? "ambiguous" : "not valid");
  gagt_normal_string (".  Try ");
  gagt_standout_string ("glk help");
  gagt_normal_string (" for more information.\n");
}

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

  /* An empty argument prompts each to print its current setting. */
  for (entry = GAGT_COMMAND_TABLE; entry->command; entry++)
    {
      if (entry->flags & GAGT_CMD_REPORTS)
        gagt_command_run (entry, "");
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
gagt_command_help (const char *topic)
{
  gagt_commandref_t entry, matched;
  int ambiguous;
  assert (topic);

  if (strlen (topic) == 0)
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

  matched = gagt_command_lookup (topic, &ambiguous);
  if (!matched)
    {
      gagt_command_unknown (topic, ambiguous);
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
 * gagt_next_word()
 *
 * The first word at *text, NUL-terminated there, with *text moved past it;
 * "" if there is none.
 */
static char *
gagt_next_word (char **text)
{
  char *word;

  word = *text + strspn (*text, "\t ");
  *text = word + strcspn (word, "\t ");
  if (**text != '\0')
    *(*text)++ = '\0';
  return word;
}


/*
 * gagt_command_dispatch()
 *
 * Run the Glk subcommand called name, or an unambiguous abbreviation of it;
 * without a name, "help".
 */
static void
gagt_command_dispatch (const char *name, const char *argument)
{
  gagt_commandref_t matched;
  int ambiguous;

  if (strlen (name) == 0)
    {
      gagt_command_help ("");
      return;
    }

  matched = gagt_command_lookup (name, &ambiguous);
  if (!matched)
    {
      gagt_command_unknown (name, ambiguous);
      return;
    }

  gagt_command_run (matched, argument);
  if (!(matched->flags & GAGT_CMD_ARGUMENT) && strlen (argument) > 0)
    {
      gagt_normal_string ("[The ");
      gagt_standout_string (matched->command);
      gagt_normal_string (" command ignores arguments.]\n");
    }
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
  static const char introducer[] = "glk";
  const size_t introducer_length = sizeof introducer - 1;
  char *copy, *rest, *name, *argument;
  assert (string);

  /* Not ours unless it begins with the introducer. */
  string += strspn (string, "\t ");
  if (strncasecmp (string, introducer, introducer_length) != 0)
    return FALSE;
  string += introducer_length;

  /* The subcommand and its argument; anything after them is ignored. */
  copy = gagt_malloc (strlen (string) + 1);
  strcpy (copy, string);
  rest = copy;
  name = gagt_next_word (&rest);
  argument = gagt_next_word (&rest);

  gagt_normal_char ('\n');
  gagt_command_dispatch (name, argument);

  free (copy);
  return TRUE;
}


/*
 * gagt_help_request()
 * gagt_help_silence()
 * gagt_help_take_request()
 * gagt_help_take_hint()
 *
 * Whether to tell the player about "glk help".  The input code notes when
 * the player asks the game for "help", and when a Glk command is used, after
 * which no more hints are needed.  The display code takes the request, which
 * is then forgotten; or the hint, if one is due.
 */
static int gagt_help_requested = FALSE,
           gagt_help_silenced = FALSE;

void
gagt_help_request (void)
{
  gagt_help_requested = TRUE;
}

void
gagt_help_silence (void)
{
  gagt_help_silenced = TRUE;
}

int
gagt_help_take_request (void)
{
  const int requested = gagt_help_requested;

  gagt_help_requested = FALSE;
  return requested;
}

int
gagt_help_take_hint (void)
{
  return !gagt_help_silenced && gagt_help_take_request ();
}
