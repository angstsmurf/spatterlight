/*
 * glk_commands.c -- the "glk ..." escape commands.
 *
 * Split out of glk.c; see glk_internal.h.
 */

#include "glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk command escape functions                                       */
/*---------------------------------------------------------------------*/

/*
 * gms_command_undo()
 *
 * Stub function for the undo command.  The real work is to return the
 * undo code to the input functions.
 */
static void
gms_command_undo (const char *argument)
{
  assert (argument);
}


/*
 * gms_command_script()
 *
 * Turn game output scripting (logging) on and off.
 */
static void
gms_command_script (const char *argument)
{
  assert (argument);

  if (gms_strcasecmp (argument, "on") == 0)
    {
      frefid_t fileref;

      if (gms_transcript_stream)
        {
          gms_normal_string ("Glk transcript is already on.\n");
          return;
        }

      fileref = glk_fileref_create_by_prompt (fileusage_Transcript
                                              | fileusage_TextMode,
                                              filemode_WriteAppend, 0);
      if (!fileref)
        {
          gms_standout_string ("Glk transcript failed.\n");
          return;
        }

      gms_transcript_stream = glk_stream_open_file (fileref,
                                                     filemode_WriteAppend, 0);
      glk_fileref_destroy (fileref);
      if (!gms_transcript_stream)
        {
          gms_standout_string ("Glk transcript failed.\n");
          return;
        }

      glk_window_set_echo_stream (gms_main_window, gms_transcript_stream);

      gms_normal_string ("Glk transcript is now on.\n");
    }

  else if (gms_strcasecmp (argument, "off") == 0)
    {
      if (!gms_transcript_stream)
        {
          gms_normal_string ("Glk transcript is already off.\n");
          return;
        }

      glk_stream_close (gms_transcript_stream, NULL);
      gms_transcript_stream = NULL;

      glk_window_set_echo_stream (gms_main_window, NULL);

      gms_normal_string ("Glk transcript is now off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk transcript is ");
      gms_normal_string (gms_transcript_stream ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("Glk transcript can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_inputlog()
 *
 * Turn game input logging on and off.
 */
static void
gms_command_inputlog (const char *argument)
{
  assert (argument);

  if (gms_strcasecmp (argument, "on") == 0)
    {
      frefid_t fileref;

      if (gms_inputlog_stream)
        {
          gms_normal_string ("Glk input logging is already on.\n");
          return;
        }

      fileref = glk_fileref_create_by_prompt (fileusage_InputRecord
                                              | fileusage_BinaryMode,
                                              filemode_WriteAppend, 0);
      if (!fileref)
        {
          gms_standout_string ("Glk input logging failed.\n");
          return;
        }

      gms_inputlog_stream = glk_stream_open_file (fileref,
                                                   filemode_WriteAppend, 0);
      glk_fileref_destroy (fileref);
      if (!gms_inputlog_stream)
        {
          gms_standout_string ("Glk input logging failed.\n");
          return;
        }

      gms_normal_string ("Glk input logging is now on.\n");
    }

  else if (gms_strcasecmp (argument, "off") == 0)
    {
      if (!gms_inputlog_stream)
        {
          gms_normal_string ("Glk input logging is already off.\n");
          return;
        }

      glk_stream_close (gms_inputlog_stream, NULL);
      gms_inputlog_stream = NULL;

      gms_normal_string ("Glk input log is now off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk input logging is ");
      gms_normal_string (gms_inputlog_stream ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("Glk input logging can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_readlog()
 *
 * Set the game input log, to read input from a file.
 */
static void
gms_command_readlog (const char *argument)
{
  assert (argument);

  if (gms_strcasecmp (argument, "on") == 0)
    {
      frefid_t fileref;

      if (gms_readlog_stream)
        {
          gms_normal_string ("Glk read log is already on.\n");
          return;
        }

      fileref = glk_fileref_create_by_prompt (fileusage_InputRecord
                                              | fileusage_BinaryMode,
                                              filemode_Read, 0);
      if (!fileref)
        {
          gms_standout_string ("Glk read log failed.\n");
          return;
        }

      if (!glk_fileref_does_file_exist (fileref))
        {
          glk_fileref_destroy (fileref);
          gms_standout_string ("Glk read log failed.\n");
          return;
        }

      gms_readlog_stream = glk_stream_open_file (fileref, filemode_Read, 0);
      glk_fileref_destroy (fileref);
      if (!gms_readlog_stream)
        {
          gms_standout_string ("Glk read log failed.\n");
          return;
        }

      gms_normal_string ("Glk read log is now on.\n");
    }

  else if (gms_strcasecmp (argument, "off") == 0)
    {
      if (!gms_readlog_stream)
        {
          gms_normal_string ("Glk read log is already off.\n");
          return;
        }

      glk_stream_close (gms_readlog_stream, NULL);
      gms_readlog_stream = NULL;

      gms_normal_string ("Glk read log is now off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk read log is ");
      gms_normal_string (gms_readlog_stream ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("Glk read log can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_abbreviations()
 *
 * Turn abbreviation expansions on and off.
 */
static void
gms_command_abbreviations (const char *argument)
{
  assert (argument);

  if (gms_strcasecmp (argument, "on") == 0)
    {
      if (gms_abbreviations_enabled)
        {
          gms_normal_string ("Glk abbreviation expansions are already on.\n");
          return;
        }

      gms_abbreviations_enabled = TRUE;
      gms_normal_string ("Glk abbreviation expansions are now on.\n");
    }

  else if (gms_strcasecmp (argument, "off") == 0)
    {
      if (!gms_abbreviations_enabled)
        {
          gms_normal_string ("Glk abbreviation expansions are already off.\n");
          return;
        }

      gms_abbreviations_enabled = FALSE;
      gms_normal_string ("Glk abbreviation expansions are now off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk abbreviation expansions are ");
      gms_normal_string (gms_abbreviations_enabled ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("Glk abbreviation expansions can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_graphics()
 *
 * Enable or disable graphics more permanently than is done by the main
 * interpreter.  Also, print out a few brief details about the graphics
 * state of the program.
 */
static void
gms_command_graphics (const char *argument)
{
  assert (argument);

  if (!gms_graphics_possible)
    {
      gms_normal_string ("Glk graphics are not available.\n");
      return;
    }

  if (gms_strcasecmp (argument, "on") == 0)
    {
      if (gms_graphics_enabled)
        {
          gms_normal_string ("Glk graphics are already on.\n");
          return;
        }

      gms_graphics_enabled = TRUE;

      /* If a picture is loaded, call the restart function to repaint it. */
      if (gms_graphics_picture_is_available ())
        {
          if (!gms_graphics_open ())
            {
              gms_normal_string ("Glk graphics error.\n");
              return;
            }
          gms_graphics_restart ();
        }

      gms_normal_string ("Glk graphics are now on.\n");
    }

  else if (gms_strcasecmp (argument, "off") == 0)
    {
      if (!gms_graphics_enabled)
        {
          gms_normal_string ("Glk graphics are already off.\n");
          return;
        }

      /*
       * Set graphics to disabled, and stop any graphics processing.  Close
       * the graphics window.
       */
      gms_graphics_enabled = FALSE;
      gms_graphics_stop ();
      gms_graphics_close ();

      gms_normal_string ("Glk graphics are now off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk graphics are available,");
      gms_normal_string (gms_graphics_enabled
                         ? " and enabled.\n" : " but disabled.\n");

      if (gms_graphics_picture_is_available ())
        {
          int width, height, is_animated;

          if (gms_graphics_get_picture_details (&width, &height, &is_animated))
            {
              char buffer[16];

              gms_normal_string ("There is ");
              gms_normal_string (is_animated ? "an animated" : "a");
              gms_normal_string (" picture loaded, ");

              snprintf (buffer, sizeof(buffer), "%d", width);
              gms_normal_string (buffer);
              gms_normal_string (" by ");

              snprintf (buffer, sizeof(buffer), "%d", height);
              gms_normal_string (buffer);

              gms_normal_string (" pixels.\n");
            }
        }

      if (!gms_graphics_interpreter_enabled ())
        gms_normal_string ("Interpreter graphics are disabled.\n");

      if (gms_graphics_enabled && gms_graphics_are_displayed ())
        {
          int color_count, is_active;
          const char *gamma;

          if (gms_graphics_get_rendering_details (&gamma, &color_count,
                                                  &is_active))
            {
              char buffer[16];

              gms_normal_string ("Graphics are ");
              gms_normal_string (is_active ? "active, " : "displayed, ");

              snprintf (buffer, sizeof(buffer), "%d", color_count);
              gms_normal_string (buffer);
              gms_normal_string (" colours");

              if (gms_gamma_mode == GAMMA_OFF)
                gms_normal_string (", without gamma correction");
              else
                {
                  gms_normal_string (", with gamma ");
                  gms_normal_string (gamma);
                  gms_normal_string (" correction");
                }
              gms_normal_string (".\n");
            }
          else
            gms_normal_string ("Graphics are being displayed.\n");
        }

      if (gms_graphics_enabled && !gms_graphics_are_displayed ())
        gms_normal_string ("Graphics are not being displayed.\n");
    }

  else
    {
      gms_normal_string ("Glk graphics can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_gamma()
 *
 * Enable or disable picture gamma corrections.
 */
static void
gms_command_gamma (const char *argument)
{
  assert (argument);

  if (!gms_graphics_possible)
    {
      gms_normal_string ("Glk automatic gamma correction is not available.\n");
      return;
    }

  if (gms_strcasecmp (argument, "high") == 0)
    {
      if (gms_gamma_mode == GAMMA_HIGH)
        {
          gms_normal_string ("Glk automatic gamma correction mode is"
                             " already 'high'.\n");
          return;
        }

      gms_gamma_mode = GAMMA_HIGH;
      gms_graphics_restart ();

      gms_normal_string ("Glk automatic gamma correction mode is"
                         " now 'high'.\n");
    }

  else if (gms_strcasecmp (argument, "normal") == 0
           || gms_strcasecmp (argument, "on") == 0)
    {
      if (gms_gamma_mode == GAMMA_NORMAL)
        {
          gms_normal_string ("Glk automatic gamma correction mode is"
                             " already 'normal'.\n");
          return;
        }

      gms_gamma_mode = GAMMA_NORMAL;
      gms_graphics_restart ();

      gms_normal_string ("Glk automatic gamma correction mode is"
                         " now 'normal'.\n");
    }

  else if (gms_strcasecmp (argument, "none") == 0
           || gms_strcasecmp (argument, "off") == 0)
    {
      if (gms_gamma_mode == GAMMA_OFF)
        {
          gms_normal_string ("Glk automatic gamma correction mode is"
                             " already 'off'.\n");
          return;
        }

      gms_gamma_mode = GAMMA_OFF;
      gms_graphics_restart ();

      gms_normal_string ("Glk automatic gamma correction mode is"
                         " now 'off'.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk automatic gamma correction mode is '");
      switch (gms_gamma_mode)
        {
        case GAMMA_OFF:
          gms_normal_string ("off");
          break;
        case GAMMA_NORMAL:
          gms_normal_string ("normal");
          break;
        case GAMMA_HIGH:
          gms_normal_string ("high");
          break;
        }
      gms_normal_string ("'.\n");
    }

  else
    {
      gms_normal_string ("Glk automatic gamma correction mode can be ");
      gms_standout_string ("high");
      gms_normal_string (", ");
      gms_standout_string ("normal");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * Set while "glk summary" asks each command for its setting by giving it
 * an empty argument.  The compass, items and map commands otherwise take a missing
 * argument for "on".
 */
static int gms_summarising = FALSE;


/*
 * gms_command_compass()
 *
 * Show or hide the compass in the status window.  With no argument, show
 * it.
 */
static void
gms_command_compass (const char *argument)
{
  assert (argument);

  if (strlen (argument) == 0 && !gms_summarising)
    argument = "on";

  if (!gms_status_window)
    {
      gms_normal_string ("The Glk compass is not available.\n");
      return;
    }

  if (gms_strcasecmp (argument, "on") == 0
      || gms_strcasecmp (argument, "off") == 0)
    {
      int enable = gms_strcasecmp (argument, "on") == 0;

      if (gms_compass_enabled == enable)
        {
          gms_normal_string ("The Glk compass is already ");
          gms_normal_string (enable ? "on.\n" : "off.\n");
          return;
        }

      gms_compass_enabled = enable;
      gms_compass_arrange ();

      gms_normal_string ("The Glk compass is now ");
      gms_normal_string (enable ? "on.\n" : "off.\n");
      if (enable && !gms_compass_known)
        {
          gms_normal_string ("It appears once the game reports a room's"
                             " exits; only Wonderland and the Magnetic"
                             " Scrolls Collection games do.\n");
        }
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("The Glk compass is ");
      gms_normal_string (gms_compass_enabled ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("The Glk compass can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_items()
 *
 * Show or hide the items window.  With no argument, show it.
 */
static void
gms_command_items (const char *argument)
{
  assert (argument);

  if (strlen (argument) == 0 && !gms_summarising)
    argument = "on";

  if (!gms_items_possible ())
    {
      gms_normal_string ("The Glk items window is not available; only"
                         " Wonderland and the Magnetic Scrolls Collection"
                         " games have one.\n");
      return;
    }

  if (gms_strcasecmp (argument, "on") == 0
      || gms_strcasecmp (argument, "off") == 0)
    {
      int enable = gms_strcasecmp (argument, "on") == 0;

      if (gms_items_enabled == enable)
        {
          gms_normal_string ("The Glk items window is already ");
          gms_normal_string (enable ? "on.\n" : "off.\n");
          return;
        }

      gms_items_enabled = enable;
      gms_items_arrange ();

      gms_normal_string ("The Glk items window is now ");
      gms_normal_string (enable ? "on.\n" : "off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("The Glk items window is ");
      gms_normal_string (gms_items_enabled ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("The Glk items window can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_map()
 *
 * Show or hide the map.  With no argument, show it.
 */
static void
gms_command_map (const char *argument)
{
  assert (argument);

  if (strlen (argument) == 0 && !gms_summarising)
    argument = "on";

  if (!gms_map_possible ())
    {
      gms_normal_string ("The Glk map is not available; only Wonderland"
                         " and the games of the Magnetic Scrolls Collection"
                         " have one, and it needs graphics.\n");
      return;
    }

  if (gms_strcasecmp (argument, "on") == 0
      || gms_strcasecmp (argument, "off") == 0)
    {
      int enable = gms_strcasecmp (argument, "on") == 0;

      if (gms_map_enabled == enable)
        {
          gms_normal_string ("The Glk map is already ");
          gms_normal_string (enable ? "on.\n" : "off.\n");
          return;
        }

      gms_map_enabled = enable;
      gms_map_arrange ();

      gms_normal_string ("The Glk map is now ");
      gms_normal_string (enable ? "on.\n" : "off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("The Glk map is ");
      gms_normal_string (gms_map_enabled ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("The Glk map can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_animations()
 *
 * Enable or disable picture animations.
 */
static void
gms_command_animations (const char *argument)
{
  assert (argument);

  if (!gms_graphics_possible)
    {
      gms_normal_string ("Glk graphics animations are not available.\n");
      return;
    }

  if (gms_strcasecmp (argument, "on") == 0)
    {
      int is_animated;

      if (gms_animation_enabled)
        {
          gms_normal_string ("Glk graphics animations are already on.\n");
          return;
        }

      /*
       * Set animation to on, and restart graphics if the current picture
       * is animated; if it isn't, we can leave it displayed as is, since
       * changing animation mode doesn't affect this picture.
       */
      gms_animation_enabled = TRUE;
      if (gms_graphics_get_picture_details (NULL, NULL, &is_animated))
        {
          if (is_animated)
            gms_graphics_restart ();
        }

      gms_normal_string ("Glk graphics animations are now on.\n");
    }

  else if (gms_strcasecmp (argument, "off") == 0)
    {
      int is_animated;

      if (!gms_animation_enabled)
        {
          gms_normal_string ("Glk graphics animations are already off.\n");
          return;
        }

      gms_animation_enabled = FALSE;
      if (gms_graphics_get_picture_details (NULL, NULL, &is_animated))
        {
          if (is_animated)
            gms_graphics_restart ();
        }

      gms_normal_string ("Glk graphics animations are now off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk graphics animations are ");
      gms_normal_string (gms_animation_enabled ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("Glk graphics animations can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_prompts()
 *
 * Turn the extra "> " prompt output on and off.
 */
static void
gms_command_prompts (const char *argument)
{
  assert (argument);

  if (gms_strcasecmp (argument, "on") == 0)
    {
      if (gms_prompt_enabled)
        {
          gms_normal_string ("Glk extra prompts are already on.\n");
          return;
        }

      gms_prompt_enabled = TRUE;
      gms_normal_string ("Glk extra prompts are now on.\n");

      /* Check for a game prompt to clear the flag. */
      gms_game_prompted ();
    }

  else if (gms_strcasecmp (argument, "off") == 0)
    {
      if (!gms_prompt_enabled)
        {
          gms_normal_string ("Glk extra prompts are already off.\n");
          return;
        }

      gms_prompt_enabled = FALSE;
      gms_normal_string ("Glk extra prompts are now off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk extra prompts are ");
      gms_normal_string (gms_prompt_enabled ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("Glk extra prompts can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_print_version_number()
 * gms_command_version()
 *
 * Print out the Glk library version number.
 */
static void
gms_command_print_version_number (glui32 version)
{
  char buffer[64];

  snprintf (buffer, sizeof(buffer), "%lu.%lu.%lu",
#ifdef GARGLK
          (unsigned long) version >> 16,
          (unsigned long) (version >> 8) & 0xff,
          (unsigned long) version & 0xff);
#else
           version >> 16, (version >> 8) & 0xff, version & 0xff);
#endif
  gms_normal_string (buffer);
}

static void
gms_command_version (const char *argument)
{
  glui32 version;
  assert (argument);

  gms_normal_string ("This is version ");
  gms_command_print_version_number (GMS_PORT_VERSION);
  gms_normal_string (" of the Glk Magnetic port.\n");

  version = glk_gestalt (gestalt_Version, 0);
  gms_normal_string ("The Glk library version is ");
  gms_command_print_version_number (version);
  gms_normal_string (".\n");
}


/*
 * gms_command_commands()
 *
 * Turn command escapes off.  Once off, there's no way to turn them back on.
 * Commands must be on already to enter this function.
 */
static void
gms_command_commands (const char *argument)
{
  assert (argument);

  if (gms_strcasecmp (argument, "on") == 0)
    {
      gms_normal_string ("Glk commands are already on.\n");
    }

  else if (gms_strcasecmp (argument, "off") == 0)
    {
      gms_commands_enabled = FALSE;
      gms_normal_string ("Glk commands are now off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk commands are ");
      gms_normal_string (gms_commands_enabled ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("Glk commands can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_license()
 *
 * Print licensing terms.
 */
static void
gms_command_license (const char *argument)
{
  assert (argument);

  gms_normal_string ("This program is free software; you can redistribute it"
                      " and/or modify it under the terms of version 2 of the"
                      " GNU General Public License as published by the Free"
                      " Software Foundation.\n\n");

  gms_normal_string ("This program is distributed in the hope that it will be"
                      " useful, but ");
  gms_standout_string ("WITHOUT ANY WARRANTY");
  gms_normal_string ("; without even the implied warranty of ");
  gms_standout_string ("MERCHANTABILITY");
  gms_normal_string (" or ");
  gms_standout_string ("FITNESS FOR A PARTICULAR PURPOSE");
  gms_normal_string (".  See the GNU General Public License for more"
                      " details.\n\n");

  gms_normal_string ("You should have received a copy of the GNU General"
                      " Public License along with this program; if not, write"
                      " to the Free Software Foundation, Inc., 59 Temple"
                      " Place, Suite 330, Boston, MA  02111-1307 USA\n\n");

  gms_normal_string ("Please report any bugs, omissions, or misfeatures to ");
  gms_standout_string ("simon_baldwin@yahoo.com");
  gms_normal_string (".\n");
}


/* Glk subcommands and handler functions. */
typedef const struct
{
  const char * const command;                     /* Glk subcommand. */
  void (* const handler) (const char *argument);  /* Subcommand handler. */
  const int takes_argument;                       /* Argument flag. */
  const int undo_return;                          /* "Undo" return value. */
} gms_command_t;
typedef gms_command_t *gms_commandref_t;

static void gms_command_summary (const char *argument);
static void gms_command_help (const char *argument);

static gms_command_t GMS_COMMAND_TABLE[] = {
  {"summary",        gms_command_summary,        FALSE, FALSE},
  {"undo",           gms_command_undo,           FALSE, TRUE},
  {"script",         gms_command_script,         TRUE,  FALSE},
  {"inputlog",       gms_command_inputlog,       TRUE,  FALSE},
  {"readlog",        gms_command_readlog,        TRUE,  FALSE},
  {"abbreviations",  gms_command_abbreviations,  TRUE,  FALSE},
  {"graphics",       gms_command_graphics,       TRUE,  FALSE},
  {"gamma",          gms_command_gamma,          TRUE,  FALSE},
  {"animations",     gms_command_animations,     TRUE,  FALSE},
  {"compass",        gms_command_compass,        TRUE,  FALSE},
  {"items",          gms_command_items,          TRUE,  FALSE},
  {"map",            gms_command_map,            TRUE,  FALSE},
  {"prompts",        gms_command_prompts,        TRUE,  FALSE},
  {"version",        gms_command_version,        FALSE, FALSE},
  {"commands",       gms_command_commands,       TRUE,  FALSE},
  {"license",        gms_command_license,        FALSE, FALSE},
  {"help",           gms_command_help,           TRUE,  FALSE},
  {NULL, NULL, FALSE, FALSE}
};


/*
 * gms_command_summary()
 *
 * Report all current Glk settings.
 */
static void
gms_command_summary (const char *argument)
{
  gms_commandref_t entry;
  assert (argument);

  /*
   * Call handlers that have status to report with an empty argument,
   * prompting each to print its current setting.
   */
  for (entry = GMS_COMMAND_TABLE; entry->command; entry++)
    {
      if (entry->handler == gms_command_summary
            || entry->handler == gms_command_undo
            || entry->handler == gms_command_license
            || entry->handler == gms_command_help)
        continue;

      gms_summarising = TRUE;
      entry->handler ("");
      gms_summarising = FALSE;
    }
}


/*
 * gms_command_help()
 *
 * Document the available Glk commands.
 */
static void
gms_command_help (const char *command)
{
  gms_commandref_t entry, matched;
  assert (command);

  if (strlen (command) == 0)
    {
      gms_normal_string ("Glk commands are");
      for (entry = GMS_COMMAND_TABLE; entry->command; entry++)
        {
          gms_commandref_t next;

          next = entry + 1;
          gms_normal_string (next->command ? " " : " and ");
          gms_standout_string (entry->command);
          gms_normal_string (next->command ? "," : ".\n\n");
        }

      gms_normal_string ("Glk commands may be abbreviated, as long as"
                          " the abbreviation is unambiguous.  Use ");
      gms_standout_string ("glk help");
      gms_normal_string (" followed by a Glk command name for help on that"
                          " command.\n");
      return;
    }

  matched = NULL;
  for (entry = GMS_COMMAND_TABLE; entry->command; entry++)
    {
      if (gms_strncasecmp (command, entry->command, strlen (command)) == 0)
        {
          if (matched)
            {
              gms_normal_string ("The Glk command ");
              gms_standout_string (command);
              gms_normal_string (" is ambiguous.  Try ");
              gms_standout_string ("glk help");
              gms_normal_string (" for more information.\n");
              return;
            }
          matched = entry;
        }
    }
  if (!matched)
    {
      gms_normal_string ("The Glk command ");
      gms_standout_string (command);
      gms_normal_string (" is not valid.  Try ");
      gms_standout_string ("glk help");
      gms_normal_string (" for more information.\n");
      return;
    }

  if (matched->handler == gms_command_summary)
    {
      gms_normal_string ("Prints a summary of all the current Glk Magnetic"
                          " settings.\n");
    }

  else if (matched->handler == gms_command_undo)
    {
      gms_normal_string ("Undoes a single game turn; give it again to go"
                         " back further.\n\nEquivalent to the"
                         " standalone game 'undo' command.\n");
    }

  else if (matched->handler == gms_command_script)
    {
      gms_normal_string ("Logs the game's output to a file.\n\nUse ");
      gms_standout_string ("glk script on");
      gms_normal_string (" to begin logging game output, and ");
      gms_standout_string ("glk script off");
      gms_normal_string (" to end it.  Glk Magnetic will ask you for a file"
                          " when you turn scripts on.\n");
    }

  else if (matched->handler == gms_command_inputlog)
    {
      gms_normal_string ("Records the commands you type into a game.\n\nUse ");
      gms_standout_string ("glk inputlog on");
      gms_normal_string (", to begin recording your commands, and ");
      gms_standout_string ("glk inputlog off");
      gms_normal_string (" to turn off input logs.  You can play back"
                          " recorded commands into a game with the ");
      gms_standout_string ("glk readlog");
      gms_normal_string (" command.\n");
    }

  else if (matched->handler == gms_command_readlog)
    {
      gms_normal_string ("Plays back commands recorded with ");
      gms_standout_string ("glk inputlog on");
      gms_normal_string (".\n\nUse ");
      gms_standout_string ("glk readlog on");
      gms_normal_string (".  Command play back stops at the end of the"
                          " file.  You can also play back commands from a"
                          " text file created using any standard editor.\n");
    }

  else if (matched->handler == gms_command_abbreviations)
    {
      gms_normal_string ("Controls abbreviation expansion.\n\nGlk Magnetic"
                          " automatically expands several standard single"
                          " letter abbreviations for you; for example, \"x\""
                          " becomes \"examine\".  Use ");
      gms_standout_string ("glk abbreviations on");
      gms_normal_string (" to turn this feature on, and ");
      gms_standout_string ("glk abbreviations off");
      gms_normal_string (" to turn it off.  While the feature is on, you"
                          " can bypass abbreviation expansion for an"
                          " individual game command by prefixing it with a"
                          " single quote.\n");
    }

  else if (matched->handler == gms_command_graphics)
    {
      gms_normal_string ("Turns interpreter graphics on and off.\n\nUse ");
      gms_standout_string ("glk graphics on");
      gms_normal_string (" to enable interpreter graphics, and ");
      gms_standout_string ("glk graphics off");
      gms_normal_string (" to turn graphics off and close the graphics window."
                         "  This control works slightly differently to the"
                         " 'graphics' command in Magnetic Windows and Magnetic"
                         " Scrolls games themselves; the game's 'graphics'"
                         " command may disable new images, but leave old ones"
                         " displayed.  For graphics to be displayed, they"
                         " must be turned on in both the game and the"
                         " interpreter.\n");
    }

  else if (matched->handler == gms_command_gamma)
    {
      gms_normal_string ("Sets the level of automatic gamma correction applied"
                         " to game graphics.\n\nUse ");
      gms_standout_string ("glk gamma normal");
      gms_normal_string (" to set moderate automatic colour contrast"
                         " correction, ");
      gms_standout_string ("glk gamma high");
      gms_normal_string (" to set high automatic colour contrast correction,"
                         " or ");
      gms_standout_string ("glk gamma off");
      gms_normal_string (" to turn off all automatic gamma correction.\n");
    }

  else if (matched->handler == gms_command_items)
    {
      gms_normal_string ("Shows or hides the items window.\n\nUse ");
      gms_standout_string ("glk items on");
      gms_normal_string (", or just ");
      gms_standout_string ("glk items");
      gms_normal_string (", to list what you carry and wear and what is in"
                         " the room in a window at the right, or ");
      gms_standout_string ("glk items off");
      gms_normal_string (" to close it.  The game's own CARRIED and"
                         " ROOM_ITEMS commands do the same.  Only Wonderland"
                         " and the games of the Magnetic Scrolls Collection"
                         " have item lists.  Where the Glk library allows,"
                         " clicking a name examines the thing.\n");
    }

  else if (matched->handler == gms_command_map)
    {
      gms_normal_string ("Shows or hides the map.\n\nUse ");
      gms_standout_string ("glk map on");
      gms_normal_string (", or just ");
      gms_standout_string ("glk map");
      gms_normal_string (", to open a window at the right that draws the"
                         " rooms you have been to on the current level and"
                         " their exits, with a frame around the room you"
                         " are in and the names of the areas, or ");
      gms_standout_string ("glk map off");
      gms_normal_string (" to close it.  The game's own MAP command does"
                         " the same.  Only Wonderland and the games of the"
                         " Magnetic Scrolls Collection have a map.\n");
    }

  else if (matched->handler == gms_command_compass)
    {
      gms_normal_string ("Shows or hides the compass.\n\nUse ");
      gms_standout_string ("glk compass on");
      gms_normal_string (", or just ");
      gms_standout_string ("glk compass");
      gms_normal_string (", to show the exits of the current room at the"
                         " right of the status line, or ");
      gms_standout_string ("glk compass off");
      gms_normal_string (" to hide them.  Only Wonderland and the games of"
                         " the Magnetic Scrolls Collection report their"
                         " exits.  Where the Glk library allows, clicking a"
                         " direction goes that way.\n");
    }

  else if (matched->handler == gms_command_animations)
    {
      gms_normal_string ("Turns graphic animations on and off.\n\nUse ");
      gms_standout_string ("glk animation on");
      gms_normal_string (" to enable animations, or ");
      gms_standout_string ("glk animation off");
      gms_normal_string (" to turn animations off.  Not all game graphics are"
                         " animated, so this control works only on graphics"
                         " that are animated.  When animation is off, Glk"
                         " Magnetic displays only the static portions of a"
                         " game's pictures.\n");
    }

  else if (matched->handler == gms_command_prompts)
    {
      gms_normal_string ("Controls extra input prompting.\n\n"
                          "Glk Magnetic can issue a replacement '>' input"
                          " prompt if it detects that the game hasn't prompted"
                          " after, say, an empty input line.  Use ");
      gms_standout_string ("glk prompts on");
      gms_normal_string (" to turn this feature on, and ");
      gms_standout_string ("glk prompts off");
      gms_normal_string (" to turn it off.\n");
    }

  else if (matched->handler == gms_command_version)
    {
      gms_normal_string ("Prints the version numbers of the Glk library"
                          " and the Glk Magnetic port.\n");
    }

  else if (matched->handler == gms_command_commands)
    {
      gms_normal_string ("Turn off Glk commands.\n\nUse ");
      gms_standout_string ("glk commands off");
      gms_normal_string (" to disable all Glk commands, including this one."
                          "  Once turned off, there is no way to turn Glk"
                          " commands back on while inside the game.\n");
    }

  else if (matched->handler == gms_command_license)
    {
      gms_normal_string ("Prints Glk Magnetic's software license.\n");
    }

  else if (matched->handler == gms_command_help)
    gms_command_help ("");

  else
    gms_normal_string ("There is no help available on that Glk command."
                        "  Sorry.\n");
}


/*
 * gms_command_escape()
 *
 * This function is handed each input line.  If the line contains a specific
 * Glk port command, handle it and return TRUE, otherwise return FALSE.
 *
 * On unambiguous returns, it will also set the value for undo_command to the
 * table undo return value.
 */
int
gms_command_escape (const char *string, int *undo_command)
{
  int posn;
  char *string_copy, *command, *argument;
  assert (string && undo_command);

  /*
   * Return FALSE if the string doesn't begin with the Glk command escape
   * introducer.
   */
  posn = strspn (string, "\t ");
  if (gms_strncasecmp (string + posn, "glk", strlen ("glk")) != 0)
    return FALSE;

  /* Take a copy of the string, without any leading space or introducer. */
  size_t stringlength = strlen (string + posn) + 1 - strlen ("glk");
  string_copy = gms_malloc (stringlength);
  strncpy (string_copy, string + posn + strlen ("glk"), stringlength);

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
      gms_commandref_t entry, matched;
      int matches;

      /*
       * Search for the first unambiguous table command string matching
       * the command passed in.
       */
      matches = 0;
      matched = NULL;
      for (entry = GMS_COMMAND_TABLE; entry->command; entry++)
        {
          if (gms_strncasecmp (command, entry->command, strlen (command)) == 0)
            {
              matches++;
              matched = entry;
            }
        }

      /* If the match was unambiguous, call the command handler. */
      if (matches == 1)
        {
          if (!matched->undo_return)
            gms_normal_char ('\n');
          matched->handler (argument);

          if (!matched->takes_argument && strlen (argument) > 0)
            {
              gms_normal_string ("[The ");
              gms_standout_string (matched->command);
              gms_normal_string (" command ignores arguments.]\n");
            }

          *undo_command = matched->undo_return;
        }

      /* No match, or the command was ambiguous. */
      else
        {
          gms_normal_string ("\nThe Glk command ");
          gms_standout_string (command);
          gms_normal_string (" is ");
          gms_normal_string (matches == 0 ? "not valid" : "ambiguous");
          gms_normal_string (".  Try ");
          gms_standout_string ("glk help");
          gms_normal_string (" for more information.\n");
        }
    }
  else
    {
      gms_normal_char ('\n');
      gms_command_help ("");
    }

  /* The string contained a Glk command; return TRUE. */
  free (string_copy);
  return TRUE;
}


/*
 * gms_command_undo_special()
 *
 * This function makes a special case of the input line containing the single
 * word "undo", treating it as if it is "glk undo".  This makes life a bit
 * more convenient for the player, since it's the same behavior that most
 * other IF systems have.  It returns TRUE if "undo" found, FALSE otherwise.
 */
int
gms_command_undo_special (const char *string)
{
  int posn, end;
  assert (string);

  /* Find the start and end of the first string word. */
  posn = strspn (string, "\t ");
  end = posn + strcspn (string + posn, "\t ");

  /* See if string contains an "undo" request, with nothing following. */
  if (end - posn == strlen ("undo")
      && gms_strncasecmp (string + posn, "undo", end - posn) == 0)
    {
      posn = end + strspn (string + end, "\t ");
      if (string[posn] == '\0')
        return TRUE;
    }

  return FALSE;
}
