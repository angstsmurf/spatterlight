/*
 * disk_68k.c -- the files on the disks of the 68000 machines, the Amiga,
 * the Atari ST and the Mac, whatever kind of disk image they are on: the
 * image itself is read by amiga_disk.c, st_disk.c or mac_disk.c. Also a
 * game's files outside an image, and the ST disk that has a layout of its
 * own.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "loader_internal.h"
#include "amiga_disk.h"
#include "st_disk.h"
#include "mac_disk.h"
#include "loader_68k.h"

/* Disk images */

void ldr_disk_unpack_msa(struct ldr_buf *image)
{
	size_t length;
	type8 *sectors = st_disk_unpack_msa(image->p, image->len, &length);

	if (sectors)
	{
		ldr_buf_free(image);
		ldr_buf_add(image, sectors, length);
		free(sectors);
	}
}

int ldr_disk_valid(int machine, const struct ldr_buf *image)
{
	if (machine == LDR_MAC)
		return mac_disk_valid(image->p, image->len);
	if (machine == LDR_ATARI_ST)
		return st_disk_valid(image->p, image->len);
	return amiga_disk_valid(image->p, image->len);
}

type8 *ldr_disk_read(int machine, const struct ldr_buf *image, const char *name,
	type32 *length)
{
	if (machine == LDR_MAC)
		return mac_disk_read(image->p, image->len, name, length);
	if (machine == LDR_ATARI_ST)
		return st_disk_read(image->p, image->len, name, length);
	return amiga_disk_read(image->p, image->len, name, length);
}

int ldr_disk_list(int machine, const struct ldr_buf *image, const char *path,
	ldr_disk_visitor visit, void *context)
{
	if (machine == LDR_MAC)
		return 0;
	if (machine == LDR_ATARI_ST)
		return st_disk_list(image->p, image->len, path, visit, context);
	return amiga_disk_list(image->p, image->len, path, visit, context);
}

/* Loose files */

/* The Mac game may also be its files in a folder, not on a disk image.
   Then they are gathered in the buffer where the image would be: this
   mark, then for each file its name, a zero, its length and its
   contents. */
static const char loose_mark[8] = "MSLoose";

void m68k_loose_begin(struct ldr_buf *disk)
{
	ldr_buf_add(disk, loose_mark, sizeof(loose_mark));
}

/* Adds the file of that name in the folder, whatever its case. */
void m68k_loose_add(struct ldr_buf *disk, const char *dir, const char *name)
{
	const char *ext = strrchr(name, '.');
	char **list = 0;
	size_t count, i;
	struct stat info;

	count = ext ? ldr_list_files(dir, ext + 1, &list) : 0;
	for (i = 0; i < count; i++)
		if (ldr_same_name(ldr_base_name(list[i]), name) && !stat(list[i], &info) &&
			info.st_size <= LDR_MAX_DISK_SIZE)
		{
			type32 at;

			ldr_buf_add(disk, name, (type32)strlen(name) + 1);
			at = disk->len;
			ldr_buf_add_be32(disk, 0);
			if (!ldr_append_file(disk, list[i]))
				disk->failed = 1;
			if (!disk->failed)
				put_be32(disk->p + at, disk->len - at - 4);
			break;
		}
	ldr_free_list(list, count);
}

static type8 *loose_read(const struct ldr_buf *disk, const char *name, type32 *length)
{
	type32 at = sizeof(loose_mark);

	while (at < disk->len)
	{
		const char *file = (const char *)disk->p + at;
		type32 size;
		type8 *data;

		at += (type32)strlen(file) + 1;
		size = be32(disk->p + at);
		at += 4;
		if (ldr_same_name(file, name))
		{
			if (!(data = malloc(size ? size : 1)))
				return 0;
			memcpy(data, disk->p + at, size);
			*length = size;
			return data;
		}
		at += size;
	}
	return 0;
}

/* Corruption for the ST is not on a disk the ST's system can read. Track
   0 is: a small volume with a program that reads the rest. Tracks 79
   down to 1 of side 0 each have five sectors of 1024 bytes, numbered
   from the track's number plus 172, and together, in that order, they
   are one run of bytes. It starts with a table of 64 offsets into itself,
   as many as are in use and then -1: file n is what is between offset n
   and the next. The program on track 0 loads file 0 and starts it, and
   that loads the game, files 1 and 29. The rest are the pictures. */
#define OWN_TRACKS 79
#define OWN_SECTORS 5
#define OWN_SECTOR_SIZE 1024
#define OWN_FIRST_ID 172
#define OWN_SIZE (OWN_TRACKS * OWN_SECTORS * OWN_SECTOR_SIZE)
#define OWN_TABLE 64

struct own_disk
{
	type8 *bytes;
	type8 have[OWN_TRACKS * OWN_SECTORS];
};

static int own_disk_sector(void *context, int track, int side, const type8 *id,
	const type8 *data, size_t length)
{
	struct own_disk *t = context;
	int number = id[2] - (track + OWN_FIRST_ID);

	if (side == 0 && track >= 1 && track <= OWN_TRACKS && length == OWN_SECTOR_SIZE &&
		number >= 0 && number < OWN_SECTORS)
	{
		number += (OWN_TRACKS - track) * OWN_SECTORS;
		memcpy(t->bytes + number * OWN_SECTOR_SIZE, data, length);
		t->have[number] = 1;
	}
	return 1;
}

/* If the buffer holds an .ipf or .stx image of such a disk, puts its files
   there instead, as loose files named by their numbers, and returns 1. */
int m68k_own_disk_files(struct ldr_buf *disk)
{
	struct own_disk t;
	struct ldr_buf files;
	type32 n, from, to;
	char name[12];
	int complete;

	memset(&t, 0, sizeof(t));
	memset(&files, 0, sizeof(files));
	if (!(t.bytes = malloc(OWN_SIZE)))
		return 0;
	complete = st_disk_ipf_sectors(disk->p, disk->len, own_disk_sector, &t) ||
		st_disk_stx_sectors(disk->p, disk->len, own_disk_sector, &t);
	for (n = 0; n < OWN_TRACKS * OWN_SECTORS; n++)
		complete = complete && t.have[n];
	if (complete)
	{
		m68k_loose_begin(&files);
		for (n = 0; n + 1 < OWN_TABLE; n++)
		{
			from = be32(t.bytes + 4 * n);
			to = be32(t.bytes + 4 * n + 4);
			if (from < 4 * OWN_TABLE || from >= to || to > OWN_SIZE)
				break;
			snprintf(name, sizeof(name), "%u", (unsigned)n);
			ldr_buf_add(&files, name, (type32)strlen(name) + 1);
			ldr_buf_add_be32(&files, to - from);
			ldr_buf_add(&files, t.bytes + from, to - from);
		}
		complete = n > 0 && !files.failed;
	}
	free(t.bytes);
	if (!complete)
	{
		ldr_buf_free(&files);
		return 0;
	}
	ldr_buf_free(disk);
	*disk = files;
	return 1;
}

int m68k_is_loose(const type8 *data, size_t size)
{
	return size >= sizeof(loose_mark) && !memcmp(data, loose_mark, sizeof(loose_mark));
}

type8 *m68k_disk_read(const struct ldr_buf *disk, int machine, const char *name,
	type32 *length)
{
	if (machine == LDR_AMIGA)
		return amiga_disk_read_game(disk->p, disk->len, name, length);
	return m68k_is_loose(disk->p, disk->len) ? loose_read(disk, name, length) :
		ldr_disk_read(machine, disk, name, length);
}
