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
 * gagt_prompt_fileref()
 *
 * Ask the user for a file through Glk's prompt (a file selection dialog in
 * Spatterlight and Gargoyle).  NULL if there is none, or if it is to be
 * read and does not exist.
 */
frefid_t
gagt_prompt_fileref (glui32 usage, glui32 fmode)
{
  frefid_t fileref;

  fileref = glk_fileref_create_by_prompt (usage, fmode, 0);
  if (fileref && fmode == filemode_Read
      && !glk_fileref_does_file_exist (fileref))
    {
      glk_fileref_destroy (fileref);
      return NULL;
    }
  return fileref;
}


/*
 * get_user_file()
 *
 * Get a file name from the user for the given AGT file type, and open it
 * with fopen(): the interpreter reads and writes its files through stdio,
 * not through Glk streams.
 */
genfile
get_user_file (int type)
{
  /* What the prompt and fopen() want for each type. */
  static const struct {
    glui32 usage, fmode;
    const char *fopen_mode;
  } kinds[] = {
    [AGT_SCRIPT]    = {fileusage_Transcript, filemode_Write, "w"},
    [AGT_SAVE]      = {fileusage_SavedGame, filemode_Write, "wb"},
    [AGT_RESTORE]   = {fileusage_SavedGame, filemode_Read, "rb"},
    [AGT_LOG_READ]  = {fileusage_InputRecord, filemode_Read, "r"},
    [AGT_LOG_WRITE] = {fileusage_InputRecord, filemode_Write, "w"}
  };
  frefid_t fileref;
  genfile retfile = NULL;

  gagt_output_flush ();

  if (type < 0 || type >= (int) (sizeof (kinds) / sizeof (kinds[0])))
    gagt_fatal ("GLK: Unknown file type encountered");

  fileref = gagt_prompt_fileref (kinds[type].usage, kinds[type].fmode);
  if (fileref)
    {
      retfile = fopen (glkunix_fileref_get_filename (fileref),
                       kinds[type].fopen_mode);
      glk_fileref_destroy (fileref);
    }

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


/* The named file as a Glk stream; NULL if it can't be opened, or is to be
   read and does not exist. */
static strid_t
gagt_named_stream (const char *name, glui32 fmode)
{
  frefid_t fref;
  strid_t str = NULL;

  fref = glk_fileref_create_by_name (fileusage_SavedGame
                                     | fileusage_BinaryMode, (char *) name, 0);
  if (!fref)
    return NULL;
  if (fmode != filemode_Read || glk_fileref_does_file_exist (fref))
    str = glk_stream_open_file (fref, fmode, 0);
  glk_fileref_destroy (fref);
  return str;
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
  strid_t str;

  str = gagt_named_stream (name, filemode_Write);
  if (!str)
    return FALSE;
  glk_put_buffer_stream (str, (char *) data, (glui32) len);
  glk_stream_close (str, NULL);
  return TRUE;
}

char *
agt_read_named_file (const char *name, long *len)
{
  strid_t str;
  char *buf = NULL, chunk[4096];
  long n = 0, cap = 0;
  glui32 got;

  str = gagt_named_stream (name, filemode_Read);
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
