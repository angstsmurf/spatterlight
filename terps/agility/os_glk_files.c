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
 * os_glk_files.c -- Replacements for interface.c's file functions: the file prompts
 * (get_user_file) and default file names.
 */

#include "os_glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Replacement interface.c functions                                  */
/*---------------------------------------------------------------------*/

/* Get_user_file() type codes. */
enum {
  AGT_SCRIPT = 0,
  AGT_SAVE = 1,
  AGT_RESTORE = 2,
  AGT_LOG_READ = 3,
  AGT_LOG_WRITE = 4
};

/* Longest acceptable filename. */
enum { GAGT_MAX_PATH = 1024 };



/*
 * gagt_get_user_file()
 *
 * Get a file name from the user through Glk's prompt (a file selection
 * dialog in Spatterlight and Gargoyle), and open it with fopen() in mode
 * fdtype: the interpreter reads and writes its files through stdio, not
 * through Glk streams.  Front-ended by get_user_file(), which converts the
 * AGT file type into Glk usage and filemode, and a mode for fopen().
 */
static genfile
gagt_get_user_file (glui32 usage, glui32 fmode, const char *fdtype)
{
  frefid_t fileref;
  genfile retfile;
  assert (fdtype);

  /* Try to get a Glk file reference with these attributes. */
  fileref = glk_fileref_create_by_prompt (usage, fmode, 0);
  if (!fileref)
    return badfile (fSAV);

  /*
   * Reject the file reference if we're expecting to read from it,
   * and the referenced file doesn't exist.
   */
  if (fmode == filemode_Read && !glk_fileref_does_file_exist (fileref))
    {
      glk_fileref_destroy (fileref);
      return badfile (fSAV);
    }

  retfile = fopen (glkunix_fileref_get_filename (fileref), fdtype);
  glk_fileref_destroy (fileref);
  return retfile;
}


/*
 * get_user_file()
 *
 * Get a file name from the user, and return the file stream structure.
 * This is a front-end to ANSI and non-ANSI variants of the function.
 */
genfile
get_user_file (int type)
{
  glui32 usage = 0, fmode = 0;
  char *fdtype;
  genfile retfile;

  gagt_output_flush ();

  /* Map AGiliTy type to Glk usage and filemode. */
  switch (type)
    {
    case AGT_SCRIPT:
      usage = fileusage_Transcript;
      fmode = filemode_Write;
      break;

    case AGT_SAVE:
      usage = fileusage_SavedGame;
      fmode = filemode_Write;
      break;

    case AGT_RESTORE:
      usage = fileusage_SavedGame;
      fmode = filemode_Read;
      break;

    case AGT_LOG_READ:
      usage = fileusage_InputRecord;
      fmode = filemode_Read;
      break;

    case AGT_LOG_WRITE:
      usage = fileusage_InputRecord;
      fmode = filemode_Write;
      break;

    default:
      gagt_fatal ("GLK: Unknown file type encountered");
      gagt_exit ();
    }

  /* From these, determine a mode type for the f[d]open() call. */
  if (fmode == filemode_Write)
    fdtype = usage == fileusage_SavedGame ? "wb" : "w";
  else
    fdtype = usage == fileusage_SavedGame ? "rb" : "r";

  /* Get a file stream from these using the appropriate function. */
  retfile = gagt_get_user_file (usage, fmode, fdtype);

  gagt_debug ("get_user_file", "type=%d -> %p", type, retfile);
  return retfile;
}


/*
 * set_default_filenames()
 *
 * Set defaults for last save, log, and script filenames.
 */
void
set_default_filenames (fc_type fc)
{
  /*
   * There is nothing to do in this function, since Glk has its own ideas on
   * default names for files obtained with a prompt.
   */
  gagt_debug ("set_default_filenames", "fc=%p", fc);
}
