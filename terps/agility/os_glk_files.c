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
gagt_get_user_file (glui32 usage, glui32 fmode, const char *fdtype,
                    filetype ft)
{
  frefid_t fileref;
  genfile retfile;
  assert (fdtype);

  /* Try to get a Glk file reference with these attributes. */
  fileref = glk_fileref_create_by_prompt (usage, fmode, 0);
  if (!fileref)
    return badfile (ft);

  /*
   * Reject the file reference if we're expecting to read from it,
   * and the referenced file doesn't exist.
   */
  if (fmode == filemode_Read && !glk_fileref_does_file_exist (fileref))
    {
      glk_fileref_destroy (fileref);
      return badfile (ft);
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
  filetype ft = fNONE;
  char *fdtype;
  genfile retfile;

  gagt_output_flush ();

  /* Map AGiliTy type to Glk usage and filemode. */
  switch (type)
    {
    case AGT_SCRIPT:
      ft = fSCR;
      usage = fileusage_Transcript;
      fmode = filemode_Write;
      break;

    case AGT_SAVE:
      ft = fSAV;
      usage = fileusage_SavedGame;
      fmode = filemode_Write;
      break;

    case AGT_RESTORE:
      ft = fSAV;
      usage = fileusage_SavedGame;
      fmode = filemode_Read;
      break;

    case AGT_LOG_READ:
      ft = fLOG;
      usage = fileusage_InputRecord;
      fmode = filemode_Read;
      break;

    case AGT_LOG_WRITE:
      ft = fLOG;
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
  retfile = gagt_get_user_file (usage, fmode, fdtype, ft);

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


/*
 * agt_write_named_file()
 * agt_read_named_file()
 *
 * A binary file by name in the Glk work folder, without a dialog: written
 * whole, or read whole into an rmalloc'd buffer (NULL if there is none).
 * Klaustrophobia keeps its part file here (klaus.c).
 */
rbool
agt_write_named_file (const char *name, const char *data, long len)
{
  frefid_t fref;
  strid_t str;

  fref = glk_fileref_create_by_name (fileusage_SavedGame
                                     | fileusage_BinaryMode, (char *) name, 0);
  if (!fref)
    return FALSE;
  str = glk_stream_open_file (fref, filemode_Write, 0);
  glk_fileref_destroy (fref);
  if (!str)
    return FALSE;
  glk_put_buffer_stream (str, (char *) data, (glui32) len);
  glk_stream_close (str, NULL);
  return TRUE;
}

char *
agt_read_named_file (const char *name, long *len)
{
  frefid_t fref;
  strid_t str;
  char *buf = NULL, chunk[4096];
  long n = 0, cap = 0;
  glui32 got;

  fref = glk_fileref_create_by_name (fileusage_SavedGame
                                     | fileusage_BinaryMode, (char *) name, 0);
  if (!fref)
    return NULL;
  if (!glk_fileref_does_file_exist (fref))
    {
      glk_fileref_destroy (fref);
      return NULL;
    }
  str = glk_stream_open_file (fref, filemode_Read, 0);
  glk_fileref_destroy (fref);
  if (!str)
    return NULL;
  while ((got = glk_get_buffer_stream (str, chunk, sizeof chunk)) > 0)
    {
      if (n + (long) got > cap)
        {
          cap = (n + got) * 2;
          buf = rrealloc (buf, cap);
        }
      memcpy (buf + n, chunk, got);
      n += got;
    }
  glk_stream_close (str, NULL);
  *len = n;
  return buf;
}
