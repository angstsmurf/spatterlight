/* dsk_image.h
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your option)
 * any later version. */

/* Amstrad CPC and Spectrum +3 disk images (.dsk, "MV - CPC" and "EXTENDED"),
 * and the CP/M-like file system on them: AMSDOS and +3DOS. What a file is,
 * and which files make up a game, is for the caller.
 *
 * A reader builds one flat buffer of the disk's sectors, with dsk_flatten()
 * or dsk_cylinders(), points a cpm_volume at the directory in it and reads
 * the files from that. Needs only libc. */

#ifndef DSK_IMAGE_H
#define DSK_IMAGE_H

#include <stddef.h>
#include <stdint.h>

#define DSK_SECTOR 512
#define DSK_MAX_TRACK_SECTORS 29 /* as many as a track header lists */

#define CPM_BLOCK 1024
#define CPM_DIR_ENTRIES 64
#define CPM_DIR_ENTRY 32
#define CPM_DIR_SIZE (CPM_DIR_ENTRIES * CPM_DIR_ENTRY)

struct dsk_image
{
    const uint8_t *data; /* the whole image file, the caller's */
    size_t len;
    int extended;
    int cylinders, sides;
};

struct dsk_sector
{
    uint8_t id;
    const uint8_t *data; /* NULL if the image holds none of it */
    size_t size;         /* the bytes at data */
    size_t nominal;      /* the size the sector's own header gives */
};

struct dsk_track
{
    uint8_t size_code; /* of the track header: a sector is 128 << size_code */
    int count;
    struct dsk_sector sector[DSK_MAX_TRACK_SECTORS]; /* in order of ids */
};

/* Returns 1 if data is a .dsk image, and fills in d. */
int dsk_open(struct dsk_image *d, const void *data, size_t len);

/* The tracks of the image, numbered cylinder * sides + side. */
int dsk_track_count(const struct dsk_image *d);

/* Reads track n. Returns 1, or 0 if the track is not formatted, or -1 if
 * its header is missing or outside the image. t has no sectors then. */
int dsk_track(const struct dsk_image *d, int n, struct dsk_track *t);

/* The data of the sector with that id, of which *size bytes are in the
 * image, or NULL. */
const uint8_t *dsk_find_sector(const struct dsk_image *d, int cylinder, int side,
    int id, size_t *size);

/* All the sectors of the disk, track by track, those of a track in order of
 * their ids. With per_sector 0 a sector takes the bytes the image holds of
 * it, and else exactly per_sector bytes. What the image lacks reads as
 * 0xE5. Returns a malloc'ed buffer and its length, or NULL. */
uint8_t *dsk_flatten(const struct dsk_image *d, size_t per_sector, size_t *len);

/* The sectors with ids first_id to first_id + per_track - 1 of side 0, from
 * first_cylinder on, 512 bytes each; missing ones read as 0xE5. Returns a
 * malloc'ed buffer of at least CPM_DIR_SIZE bytes, and its length. */
uint8_t *dsk_cylinders(const struct dsk_image *d, int first_cylinder, int first_id,
    int per_track, size_t *len);

/* The layout told by the sector ids of the first track: *first_id is 0xC1
 * for a CPC data disk, 0x41 for a system disk and 0x01 for a Spectrum +3
 * one, and *directory is the cylinder the directory starts on (as a +3
 * disk's first sector says, usually 1). Returns 0 if it is none of these. */
int dsk_layout(const struct dsk_image *d, int *first_id, int *directory);

/* A file system: blocks of CPM_BLOCK bytes numbered from the start of the
 * directory, which fills the first two. */
struct cpm_volume
{
    const uint8_t *data;
    size_t len;
};

/* Directory entry n if it is part of a file (a user number of 0 to 15 and a
 * printable name), else NULL. Byte 0 is the user, 1 to 11 the name. */
const uint8_t *cpm_entry(const struct cpm_volume *v, int n);

/* The 11 characters of an entry's name, without the attribute bits, and a
 * terminating 0. */
void cpm_name(const uint8_t *entry, char name[12]);

/* Whether entry n is a file's first entry in the directory, so that going
 * through the entries finds every file once. */
int cpm_first_entry(const struct cpm_volume *v, int n);

/* The entries of the file that entry n belongs to (same user and name), in
 * order of their extent numbers, one for each number. Returns how many. */
int cpm_extents(const struct cpm_volume *v, int n,
    const uint8_t *extents[CPM_DIR_ENTRIES]);

int cpm_extent_number(const uint8_t *entry);

/* The length of an extent, from its count of 128 byte records. */
size_t cpm_extent_size(const uint8_t *entry);

/* Block number `block`, or NULL if it is 0 (no block) or outside the
 * volume. */
const uint8_t *cpm_block(const struct cpm_volume *v, unsigned block);

/* Reads the file that entry n belongs to into out, as whole blocks, as many
 * as fit in max bytes, leaving out those outside the volume. Returns the
 * bytes read. *record_size, if not NULL, gets the file's length by its
 * record counts, which may be less or more. */
size_t cpm_read(const struct cpm_volume *v, int n, uint8_t *out, size_t max,
    size_t *record_size);

#endif
