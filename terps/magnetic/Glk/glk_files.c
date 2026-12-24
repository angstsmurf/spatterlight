/*
 * glk_files.c -- saving and restoring, the names of a game's files, and
 * the files made into Glk resources.
 *
 * See glk.c for the authors and the licence.
 */

#include "glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port file functions                                            */
/*---------------------------------------------------------------------*/

/* Success and fail return codes from file functions. */
static const type8 GMS_FILE_SUCCESS = 0,
                   GMS_FILE_ERROR = 1;


/*
 * gms_open_prompted_stream()
 *
 * Ask the player for a file and open it.  A file to be read must exist.
 * Returns NULL if the player cancels or the file can't be opened.
 */
strid_t
gms_open_prompted_stream (glui32 usage, glui32 mode)
{
  frefid_t fileref;
  strid_t stream;

  fileref = glk_fileref_create_by_prompt (usage, mode, 0);
  if (!fileref)
    return NULL;

  if (mode == filemode_Read && !glk_fileref_does_file_exist (fileref))
    {
      glk_fileref_destroy (fileref);
      return NULL;
    }

  stream = glk_stream_open_file (fileref, mode, 0);
  glk_fileref_destroy (fileref);
  return stream;
}


/*
 * ms_save_file ()
 * ms_load_file ()
 *
 * Save the current game state to a file, and load a game state.
 */
type8
ms_save_file (const char *name, type8 * ptr, type16 size)
{
  assert (ptr);

  /* Flush any pending buffered output. */
  gms_output_flush ();

  /* If there is no name, use Glk to prompt for one, and save. */
  if (!name)
    {
      strid_t stream;

      stream = gms_open_prompted_stream (fileusage_SavedGame, filemode_Write);
      if (!stream)
        return GMS_FILE_ERROR;

      /* Write game state. */
      glk_put_buffer_stream (stream, (char *)ptr, size);

      glk_stream_close (stream, NULL);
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
ms_load_file (const char *name, type8 * ptr, type16 size)
{
  assert (ptr);

  /* Flush any pending buffered output. */
  gms_output_flush ();

  /* If there is no name, use Glk to prompt for one, and load. */
  if (!name)
    {
      strid_t stream;

      stream = gms_open_prompted_stream (fileusage_SavedGame, filemode_Read);
      if (!stream)
        return GMS_FILE_ERROR;

      /* Restore saved game data. */
      if (glk_get_buffer_stream (stream, (char *)ptr, size) != size)
        {
          glk_stream_close (stream, NULL);
          return GMS_FILE_ERROR;
        }

      glk_stream_close (stream, NULL);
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
/*  Glk port resources made from memory                                */
/*---------------------------------------------------------------------*/

#if defined (GMS_MEMORY_RESOURCES)

/*
 * gms_resource_append()
 *
 * Make a Glk resource (a picture or a sound, by usage) of a file in memory,
 * given as its head and the rest, and return it, or 0.  Spatterlight takes
 * resources from files, so there the two go to the end of the temporary
 * file at path, which is made, from pattern, the first time; nothing is
 * copied, as a title tune runs to megabytes.  Gargoyle takes the file from
 * memory, in one piece.
 */
#if defined (SPATTERLIGHT)

glui32
gms_resource_append (glui32 usage, char *path, size_t path_size,
                     const char *pattern,
                     const type8 *head, glui32 head_length,
                     const type8 *rest, glui32 rest_length)
{
  long start;
  int written;
  FILE *stream;

  if (!path[0])
    {
      const char *folder;
      int descriptor;

      /* glkimp's session folder, which goes when the interpreter exits */
      gettempdir ();
      folder = tempdir;
      if (!folder[0])
        folder = getenv ("TMPDIR");
      if (!folder || !folder[0])
        folder = "/tmp";
      snprintf (path, path_size, "%s%s%s", folder,
                folder[strlen (folder) - 1] == '/' ? "" : "/", pattern);
      descriptor = mkstemps (path, 4);
      if (descriptor < 0)
        {
          path[0] = '\0';
          return 0;
        }
      close (descriptor);
    }

  stream = fopen (path, "ab");
  if (!stream)
    return 0;
  fseek (stream, 0, SEEK_END);
  start = ftell (stream);
  written = start >= 0
            && fwrite (head, 1, head_length, stream) == head_length
            && (rest_length == 0
                || fwrite (rest, 1, rest_length, stream) == rest_length);
  if (fclose (stream) != 0 || !written)
    return 0;
  return gli_add_resource_from_path (usage, path, (glui32) start,
                                     head_length + rest_length);
}

#else

glui32
gms_resource_append (glui32 usage, char *path, size_t path_size,
                     const char *pattern,
                     const type8 *head, glui32 head_length,
                     const type8 *rest, glui32 rest_length)
{
  type8 *data;
  glui32 resource;

  (void) path;
  (void) path_size;
  (void) pattern;
  if (rest_length == 0)
    return garglk_add_resource_from_memory (usage, head, head_length);

  data = malloc (head_length + rest_length);
  if (!data)
    return 0;
  memcpy (data, head, head_length);
  memcpy (data + head_length, rest, rest_length);
  resource = garglk_add_resource_from_memory (usage, data,
                                              head_length + rest_length);
  free (data);
  return resource;
}

#endif

#endif


/*---------------------------------------------------------------------*/
/*  Glk port game file names                                           */
/*---------------------------------------------------------------------*/

/*
 * gms_find_sibling()
 *
 * Return the path of base with the extension ext (".XXX", in capitals)
 * added, or with it in lower case if there is none with it in capitals,
 * or NULL if there is neither.  The caller frees it.
 */
static char *
gms_find_sibling (const char *base, const char *ext)
{
  size_t length = strlen (base), ext_length = strlen (ext), index;
  char *path = gms_malloc (length + ext_length + 1);
  int lower;

  memcpy (path, base, length);
  for (lower = 0; lower < 2; lower++)
    {
      FILE *stream;

      for (index = 0; index <= ext_length; index++)
        path[length + index] = lower ? (char) tolower ((unsigned char) ext[index])
                                     : ext[index];
      stream = fopen (path, "rb");
      if (stream)
        {
          fclose (stream);
          return path;
        }
    }

  free (path);
  return NULL;
}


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
void
gms_establish_filenames (char *name, char **text, char **graphics, char **hints)
{
  char *base;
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

  /*
   * Without a usable game text file, don't look for the graphics or hints
   * files; either of those may be missing.
   */
  *text = gms_find_sibling (base, ".MAG");
  *graphics = *text ? gms_find_sibling (base, ".GFX") : NULL;
  *hints = *text ? gms_find_sibling (base, ".HNT") : NULL;

  free (base);
}


/*
 * gms_sound_filename()
 *
 * Return the path of the music file that goes with a game file, X.SND or
 * X.snd beside X.MAG, or NULL if there is none.  The caller frees it.
 */
char *
gms_sound_filename (const char *text_file)
{
  size_t length = strlen (text_file);
  char *base, *sound_file;

  if (length < 4 || text_file[length - 4] != '.')
    return NULL;

  base = gms_malloc (length - 3);
  memcpy (base, text_file, length - 4);
  base[length - 4] = '\0';
  sound_file = gms_find_sibling (base, ".SND");
  free (base);
  return sound_file;
}
