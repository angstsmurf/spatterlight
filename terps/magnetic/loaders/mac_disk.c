/*
 * mac_disk.c -- read files from a Macintosh floppy disk image. See
 * mac_disk.h.
 *
 * Written from the description of HFS in Inside Macintosh: Files, and
 * of MFS, the file system of the first 400K disks, in Inside Macintosh
 * volume II.
 */

#include <stdlib.h>
#include <string.h>

#include "mac_disk.h"
#include "ms_bytes.h"

#define SECTOR 512
#define NODE 512
#define HFS_FILE_RECORD 102 /* the size of a file's record in the catalog */
#define VOLUME_HEADER 1024 /* the master directory block's place */
#define DISK_COPY_HEADER 84
#define LEAF_NODE 0xFF
#define FILE_RECORD 2
#define HFS_SIGNATURE 0x4244 /* "BD" */
#define MFS_SIGNATURE 0xD2D7

/* Skips a Disk Copy 4.2 header: the volume's signature is behind it. */
static const type8 *skip_disk_copy(const type8 *image, size_t *size)
{
	type32 behind;

	if (*size >= DISK_COPY_HEADER + VOLUME_HEADER + SECTOR &&
		be16(image + VOLUME_HEADER) != HFS_SIGNATURE &&
		be16(image + VOLUME_HEADER) != MFS_SIGNATURE &&
		((behind = be16(image + DISK_COPY_HEADER + VOLUME_HEADER)) == HFS_SIGNATURE ||
		 behind == MFS_SIGNATURE))
	{
		*size -= DISK_COPY_HEADER;
		return image + DISK_COPY_HEADER;
	}
	return image;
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

	image = skip_disk_copy(image, &size);
	if (size < VOLUME_HEADER + SECTOR)
		return 0;
	header = image + VOLUME_HEADER;
	if (be16(header) != HFS_SIGNATURE)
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
			if (key < 6 || node[at + 6] > key - 6 || data + HFS_FILE_RECORD > NODE ||
				node[data] != FILE_RECORD)
				continue;
			if (ms_same_name(node + at + 7, node[at + 6], name, strlen(name)))
			{
				memcpy(record, node + data, HFS_FILE_RECORD);
				return 1;
			}
		}
		number = be32(node);
	}
	return 0;
}

/* MFS. The master directory block, where HFS has its own: the files'
   directory is a run of sectors with one entry after another, none across
   the end of a sector, and the allocation blocks of each file are chained
   in a map of 12-bit numbers that follows the block, one per block from
   block 2, each naming the next (1 for the last). */
struct mfs
{
	const type8 *image;
	size_t size;
	type32 directory, directory_sectors; /* in sectors */
	type32 blocks, block_size, first_block;
	const type8 *map;
};

#define MFS_ENTRY 50 /* the fixed part of a directory entry, before the
                        length of the name */

static int open_mfs(const type8 *image, size_t size, struct mfs *m)
{
	const type8 *header;

	image = skip_disk_copy(image, &size);
	if (size < VOLUME_HEADER + SECTOR)
		return 0;
	header = image + VOLUME_HEADER;
	if (be16(header) != MFS_SIGNATURE)
		return 0;
	m->image = image;
	m->size = size;
	m->directory = be16(header + 14);
	m->directory_sectors = be16(header + 16);
	m->blocks = be16(header + 18);
	m->block_size = be32(header + 20);
	m->first_block = be16(header + 28) * SECTOR;
	m->map = header + 64;
	return m->block_size && m->block_size % SECTOR == 0 &&
		m->block_size <= 0x10000 && m->first_block < size &&
		(m->directory + m->directory_sectors) * SECTOR <= size &&
		VOLUME_HEADER + 64 + (m->blocks * 3 + 1) / 2 <= size;
}

/* The block after this one in its file. */
static type32 mfs_next(const struct mfs *m, type32 block)
{
	type32 i = block - 2, at = i * 3 / 2;
	type32 both = (type32)m->map[at] << 8 | m->map[at + 1];

	return i & 1 ? both & 0xFFF : both >> 4;
}

static type8 *mfs_read(const struct mfs *m, const char *name, type32 *length)
{
	type32 sector, at;

	for (sector = m->directory; sector < m->directory + m->directory_sectors; sector++)
	{
		const type8 *s = m->image + sector * SECTOR;

		for (at = 0; at + MFS_ENTRY + 1 <= SECTOR && (s[at] & 0x80);
			 at = (at + MFS_ENTRY + 1 + s[at + MFS_ENTRY] + 1) & ~1u)
		{
			const type8 *e = s + at;
			type32 block = be16(e + 22), done = 0, steps = 0;
			type8 *data;

			if (at + MFS_ENTRY + 1 + e[MFS_ENTRY] > SECTOR)
				break;
			if (!ms_same_name(e + MFS_ENTRY + 1, e[MFS_ENTRY], name, strlen(name)))
				continue;
			*length = be32(e + 24);
			if (*length > m->size || !(data = malloc(*length ? *length : 1)))
				return 0;
			while (done < *length)
			{
				size_t from = m->first_block + (size_t)(block - 2) * m->block_size;
				type32 n = *length - done < m->block_size ? *length - done : m->block_size;

				if (block < 2 || block - 2 >= m->blocks || steps++ > m->blocks ||
					from + n > m->size)
				{
					free(data);
					return 0;
				}
				memcpy(data + done, m->image + from, n);
				done += n;
				block = mfs_next(m, block);
			}
			return data;
		}
	}
	return 0;
}

int mac_disk_valid(const type8 *image, size_t size)
{
	struct volume v;
	struct mfs m;
	type8 node[NODE];

	return (open_volume(image, size, &v) && read_fork(&v, v.catalog, 0, node, NODE)) ||
		open_mfs(image, size, &m);
}

type8 *mac_disk_read(const type8 *image, size_t size, const char *name,
	type32 *length)
{
	struct volume v;
	struct mfs m;
	type8 record[HFS_FILE_RECORD], *data;

	if (open_mfs(image, size, &m))
		return mfs_read(&m, name, length);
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
