/*
 * amiga_disk.h -- read files from an Amiga floppy disk image (.adf).
 *
 * Handles the two AmigaDOS floppy file systems, the old (OFS) and the
 * fast (FFS) one, in their plain forms: no international mode tricks
 * beyond what the name lookup below does, no directory cache. The image
 * is only read, never changed, and stays the caller's.
 */

#ifndef MAGNETIC_AMIGA_DISK_H
#define MAGNETIC_AMIGA_DISK_H

#include <stddef.h>

#include "defs.h"

/* Returns 1 if the image is an AmigaDOS disk with a root block that makes
   sense. */
int amiga_disk_valid(const type8 *image, size_t size);

/* Calls visit() for every entry of a folder; path is "" for the root, and
   parts are separated by '/'. Names are compared without regard to case,
   as AmigaDOS does. visit() returns 0 to stop early. Returns 0 if there is
   no such folder. */
typedef int (*amiga_disk_visitor)(void *context, const char *name,
	int is_folder, type32 size);
int amiga_disk_list(const type8 *image, size_t size, const char *path,
	amiga_disk_visitor visit, void *context);

/* Reads a file. Returns a malloc'ed buffer and its length, or 0 if the
   file isn't there or the disk is damaged. */
type8 *amiga_disk_read(const type8 *image, size_t size, const char *path,
	type32 *length);

/* Reads a file of a game: a cracked disk may have the files of the game's
   drawer in its root, so that is where it looks if there is none at
   path. */
type8 *amiga_disk_read_game(const type8 *image, size_t size, const char *path,
	type32 *length);

#endif
