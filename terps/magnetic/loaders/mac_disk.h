/*
 * mac_disk.h -- read files from a Macintosh floppy disk image.
 *
 * The disk is an HFS volume, or an MFS one, as on the first 400K disks.
 * The image is the plain sectors, or the same behind the 84 bytes of a
 * Disk Copy 4.2 header. It is only read, never
 * changed, and stays the caller's.
 */

#ifndef MAGNETIC_MAC_DISK_H
#define MAGNETIC_MAC_DISK_H

#include <stddef.h>

#include "defs.h"

/* Returns 1 if the image has an HFS volume with a catalog that fits in
   it, or an MFS volume whose directory does. */
int mac_disk_valid(const type8 *image, size_t size);

/* Reads the data fork of the first file of that name, in whichever
   folder; names are compared without regard to case. Returns a malloc'ed
   buffer and its length, or 0 if the file isn't there, the disk is
   damaged, or, on HFS, the file is in more than three pieces. MFS has no
   folders. */
type8 *mac_disk_read(const type8 *image, size_t size, const char *name,
	type32 *length);

#endif
