/*
 * st_disk.h -- read files from an Atari ST floppy disk image.
 *
 * An ST floppy is a FAT12 volume, as on MS-DOS. This reads the plain
 * sector images (.st) and unpacks the Magic Shadow Archiver ones (.msa).
 * The image is only read, never changed, and stays the caller's.
 */

#ifndef MAGNETIC_ST_DISK_H
#define MAGNETIC_ST_DISK_H

#include <stddef.h>

#include "defs.h"

/* If the data is an .msa image, returns its sectors in a malloc'ed buffer
   and their length; else, or if it is damaged, 0. */
type8 *st_disk_unpack_msa(const type8 *data, size_t size, size_t *length);

/* Returns 1 if the image has a boot sector that describes a FAT12 volume
   that fits in it. */
int st_disk_valid(const type8 *image, size_t size);

/* Calls visit() for every entry of a folder; path is "" for the root, and
   parts are separated by '/'. Names are given in upper case as on the
   disk, "NAME.EXT", and compared without regard to case. visit() returns 0
   to stop early. Returns 0 if there is no such folder. */
typedef int (*st_disk_visitor)(void *context, const char *name,
	int is_folder, type32 size);
int st_disk_list(const type8 *image, size_t size, const char *path,
	st_disk_visitor visit, void *context);

/* Reads a file. Returns a malloc'ed buffer and its length, or 0 if the
   file isn't there or the disk is damaged. */
type8 *st_disk_read(const type8 *image, size_t size, const char *path,
	type32 *length);

#endif
