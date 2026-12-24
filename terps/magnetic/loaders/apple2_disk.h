/*
 * apple2_disk.h -- decode an image of an Apple II floppy disk.
 *
 * Handles the two kinds of image that keep the sector headers: .woz (the
 * bits of each track, version 1 and 2) and .nib (the disk bytes of each
 * track). The image is only read, never changed, and stays the caller's.
 */

#ifndef MAGNETIC_APPLE2_DISK_H
#define MAGNETIC_APPLE2_DISK_H

#include "defs.h"

#define APPLE2_TRACKS 35
#define APPLE2_SECTORS 16
#define APPLE2_SECTOR 256
#define APPLE2_DISK_SIZE (APPLE2_TRACKS * APPLE2_SECTORS * APPLE2_SECTOR)
#define APPLE2_MAX_IMAGE_SIZE 0x400000 /* larger files aren't tried */

/* Decodes a disk image of size bytes into the APPLE2_DISK_SIZE bytes of
   its sectors, in the order the system counts them. Returns them,
   malloc'ed, and sets the volume number, or returns 0 if this isn't an
   image of a disk of 16 sector tracks or if sectors of its first tracks
   can't be read. */
type8 *apple2_disk_decode(const type8 *image, type32 size, int *volume);

#endif
