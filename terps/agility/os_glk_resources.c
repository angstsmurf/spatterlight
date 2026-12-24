/* vi: set ts=2 shiftwidth=2 expandtab:
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of version 2 of the GNU General Public License
 * as published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

/*
 * os_glk_resources.c -- files beside the game, and the temporary files
 * made from them, for Spatterlight.
 *
 * The Master's Edition pictures (os_glk_pictures.c) and songs
 * (os_glk_music.c) are found in the game's folder in any case, read
 * whole, converted, and handed to glkimp as files in its session folder,
 * which goes when the interpreter exits.
 */

#include "os_glk_internal.h"
#include "filename.h"

#ifdef SPATTERLIGHT

#include <strings.h>
#include <dirent.h>
#include <unistd.h>

/* The game's folder, as opendir() wants it; rmalloc'd. */
static char *
gagt_game_dir (void)
{
  char *folder = game_folder (hold_fc);
  size_t n = strlen (folder);

  if (n == 0)
    {
      rfree (folder);
      return rstrdup (".");
    }
  if (n > 1 && folder[n - 1] == '/')
    folder[n - 1] = '\0';
  return folder;
}

/*
 * gagt_find_game_file()
 *
 * Find a file in the game's folder whose name starts with name, in any
 * case, and whose rest rank() accepts: rank() returns -1 for a rest it
 * does not want, else a rank, lower better.  The first file of the best
 * rank wins.  Returns a malloc'd path, or NULL; *best, if not NULL, is
 * set to the winner's rank.
 */
char *
gagt_find_game_file (const char *name, int (*rank) (const char *rest),
                     int *best)
{
  char *folder;
  DIR *dir;
  struct dirent *entry;
  size_t namelen = strlen (name);
  int found = INT_MAX;
  char *path = NULL;

  folder = gagt_game_dir ();
  dir = opendir (folder);
  if (!dir)
    {
      rfree (folder);
      return NULL;
    }

  while ((entry = readdir (dir)) != NULL)
    {
      const char *leaf = entry->d_name;
      int r;

      if (strncasecmp (leaf, name, namelen) != 0)
        continue;
      r = rank (leaf + namelen);
      if (r >= 0 && r < found)
        {
          size_t n = strlen (folder) + strlen (leaf) + 2;

          free (path);
          path = gagt_malloc (n);
          snprintf (path, n, "%s/%s", folder, leaf);
          found = r;
        }
    }

  closedir (dir);
  rfree (folder);
  if (path && best)
    *best = found;
  return path;
}

/*
 * gagt_read_game_file()
 *
 * The whole of a file, if it is at most max bytes; rmalloc'd, so rfree()
 * it.  NULL if it cannot be read.
 */
unsigned char *
gagt_read_game_file (const char *path, long max, long *length)
{
  FILE *file;
  unsigned char *data;

  file = fopen (path, "rb");
  if (!file)
    return NULL;
  data = (unsigned char *) read_whole_file (file, max, length);
  fclose (file);
  return data;
}

/* Make a new, empty file in glkimp's session folder, named prefix, six
   random characters and suffix, and open it for writing.  Returns the
   descriptor, and the path in path[size]; -1 if it can't be made. */
static int
gagt_temp_resource_open (const char *prefix, const char *suffix,
                         char *path, size_t size)
{
  const char *folder;

  gettempdir ();
  folder = tempdir;
  if (!*folder)
    folder = getenv ("TMPDIR");
  if (!folder || !*folder)
    folder = "/tmp";
  snprintf (path, size, "%s%s%sXXXXXX%s", folder,
            folder[strlen (folder) - 1] == '/' ? "" : "/", prefix, suffix);
  return mkstemps (path, (int) strlen (suffix));
}

/*
 * gagt_temp_resource()
 *
 * Put the bytes in a file of their own in glkimp's session folder, named
 * from prefix and suffix, and hand it to glkimp as a picture or a sound
 * (usage): the app reads the file whenever it needs it again.  Returns the
 * resource number; 0 if it can't be done.
 */
glui32
gagt_temp_resource (glui32 usage, const char *prefix, const char *suffix,
                    const unsigned char *bytes, long length)
{
  char path[1024];
  int fd, written;

  fd = gagt_temp_resource_open (prefix, suffix, path, sizeof path);
  if (fd == -1)
    return 0;
  written = write (fd, bytes, (size_t) length) == length;
  if (close (fd) != 0 || !written)
    {
      unlink (path);
      return 0;
    }
  return gli_add_resource_from_path (usage, path, 0, (glui32) length);
}

/* The little-endian fields of the files read and made. */
int
gagt_get_le16 (const unsigned char *p)
{
  return p[0] | p[1] << 8;
}

void
gagt_put_le32 (unsigned char *p, glui32 value)
{
  p[0] = value & 0xff;
  p[1] = (value >> 8) & 0xff;
  p[2] = (value >> 16) & 0xff;
  p[3] = (value >> 24) & 0xff;
}

void
gagt_put_le16 (unsigned char *p, glui32 value)
{
  p[0] = value & 0xff;
  p[1] = (value >> 8) & 0xff;
}

#endif /* SPATTERLIGHT */
