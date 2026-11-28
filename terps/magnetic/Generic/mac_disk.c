/*
 * mac_disk.c -- read files from a Macintosh floppy disk image. See
 * mac_disk.h.
 *
 * Written from the description of HFS in Inside Macintosh: Files.
 */

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "mac_disk.h"

#define SECTOR 512
#define NODE 512
#define VOLUME_HEADER 1024 /* the master directory block's place */
#define DISK_COPY_HEADER 84
#define LEAF_NODE 0xFF
#define FILE_RECORD 2

static type32 be16(const type8 *p)
{
	return (type32)p[0] << 8 | p[1];
}

static type32 be32(const type8 *p)
{
	return be16(p) << 16 | be16(p + 2);
}

struct volume
{
	const type8 *image;     /* from the first sector of the volume */
	size_t size;
	type32 block_size;      /* of an allocation block */
	type32 first_block;     /* where they start, in bytes */
	const type8 *catalog;   /* the catalog file's three extents */
	type32 catalog_size;
};

static int open_volume(const type8 *image, size_t size, struct volume *v)
{
	const type8 *header;

	if (size >= DISK_COPY_HEADER + VOLUME_HEADER + SECTOR &&
		be16(image + VOLUME_HEADER) != 0x4244 &&
		be16(image + DISK_COPY_HEADER + VOLUME_HEADER) == 0x4244)
	{
		image += DISK_COPY_HEADER;
		size -= DISK_COPY_HEADER;
	}
	if (size < VOLUME_HEADER + SECTOR)
		return 0;
	header = image + VOLUME_HEADER;
	if (be16(header) != 0x4244) /* "BD" */
		return 0;
	v->image = image;
	v->size = size;
	v->block_size = be32(header + 20);
	v->first_block = be16(header + 28) * SECTOR;
	v->catalog_size = be32(header + 146);
	v->catalog = header + 150;
	return v->block_size && v->block_size % SECTOR == 0 &&
		v->block_size <= 0x10000 && v->first_block < size &&
		v->catalog_size >= NODE && v->catalog_size <= size;
}

/* Copies length bytes from offset at of a file with these extents (three
   pairs of first allocation block and count). Returns 0 if they are not in
   the extents or not in the image. */
static int read_fork(const struct volume *v, const type8 *extents, type32 at,
	type8 *to, type32 length)
{
	int i;

	for (i = 0; i < 3 && length; i++)
	{
		type32 bytes = be16(extents + 4 * i + 2) * v->block_size;
		size_t start = v->first_block + (size_t)be16(extents + 4 * i) * v->block_size;
		type32 n;

		if (at >= bytes)
		{
			at -= bytes;
			continue;
		}
		n = bytes - at < length ? bytes - at : length;
		if (start + at > v->size || n > v->size - start - at)
			return 0;
		memcpy(to, v->image + start + at, n);
		to += n;
		length -= n;
		at = 0;
	}
	return !length;
}

static int same_name(const type8 *name, type32 length, const char *other)
{
	type32 i;

	if (strlen(other) != length)
		return 0;
	for (i = 0; i < length; i++)
		if (tolower(name[i]) != tolower((unsigned char)other[i]))
			return 0;
	return 1;
}

/* Finds a file's record in the catalog: goes through the leaf nodes, which
   are chained, from the first one that the header node names. */
static int find_file(const struct volume *v, const char *name, type8 *record)
{
	type8 node[NODE];
	type32 number, visited = 0, count, i;

	if (!read_fork(v, v->catalog, 0, node, NODE))
		return 0;
	number = be32(node + 24);
	while (number && visited++ < v->catalog_size / NODE)
	{
		if (number >= v->catalog_size / NODE ||
			!read_fork(v, v->catalog, number * NODE, node, NODE) ||
			node[8] != LEAF_NODE)
			return 0;
		count = be16(node + 10);
		if (count > (NODE - 14) / 2)
			return 0;
		for (i = 0; i < count; i++)
		{
			type32 at = be16(node + NODE - 2 * (i + 1));
			type32 key, data;

			if (at < 14 || at + 8 > NODE)
				return 0;
			key = node[at];
			data = at + ((key + 2) & ~1u);
			if (key < 6 || node[at + 6] > key - 6 || data + 102 > NODE ||
				node[data] != FILE_RECORD)
				continue;
			if (same_name(node + at + 7, node[at + 6], name))
			{
				memcpy(record, node + data, 102);
				return 1;
			}
		}
		number = be32(node);
	}
	return 0;
}

int mac_disk_valid(const type8 *image, size_t size)
{
	struct volume v;
	type8 node[NODE];

	return open_volume(image, size, &v) && read_fork(&v, v.catalog, 0, node, NODE);
}

type8 *mac_disk_read(const type8 *image, size_t size, const char *name,
	type32 *length)
{
	struct volume v;
	type8 record[102], *data;

	if (!open_volume(image, size, &v) || !find_file(&v, name, record))
		return 0;
	*length = be32(record + 26);
	if (*length > size || !(data = malloc(*length ? *length : 1)))
		return 0;
	if (!read_fork(&v, record + 74, 0, data, *length))
	{
		free(data);
		return 0;
	}
	return data;
}
