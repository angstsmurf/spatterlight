/*
 * st_disk.c -- read files from an Atari ST floppy disk image.
 * See st_disk.h.
 */

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "st_disk.h"

static type32 le16(const type8 *p)
{
	return p[0] | (type32)p[1] << 8;
}

static type32 le32(const type8 *p)
{
	return le16(p) | le16(p + 2) << 16;
}

static type32 be16(const type8 *p)
{
	return (type32)p[0] << 8 | p[1];
}

/* An .msa file: the word 0x0E0F, sectors per track, sides - 1, first and
   last track, then every track of every side as a length word and its
   data. A track whose length is that of a whole track is stored as it is;
   a shorter one is packed, with 0xE5, a byte and a count word standing
   for a run of the byte. */
type8 *st_disk_unpack_msa(const type8 *data, size_t size, size_t *length)
{
	type32 sectors, sides, first, last, track_size, tracks, t;
	size_t pos = 10, out_pos = 0;
	type8 *out;

	if (size < 10 || be16(data) != 0x0E0F)
		return 0;
	sectors = be16(data + 2);
	sides = be16(data + 4) + 1;
	first = be16(data + 6);
	last = be16(data + 8);
	if (!sectors || sectors > 40 || sides > 2 || first != 0 || last < first || last > 90)
		return 0;
	track_size = sectors * 512;
	tracks = (last + 1) * sides;
	if (!(out = malloc((size_t)tracks * track_size)))
		return 0;
	for (t = 0; t < tracks; t++)
	{
		type32 packed, end;

		if (pos + 2 > size)
			break;
		packed = be16(data + pos);
		pos += 2;
		if (packed > size - pos || packed > track_size)
			break;
		if (packed == track_size)
		{
			memcpy(out + out_pos, data + pos, track_size);
			out_pos += track_size;
			pos += packed;
			continue;
		}
		end = (type32)out_pos + track_size;
		while (packed)
		{
			type8 c = data[pos++];
			type32 run = 1;

			packed--;
			if (c == 0xE5)
			{
				if (packed < 3)
					break;
				c = data[pos];
				run = be16(data + pos + 1);
				pos += 3;
				packed -= 3;
			}
			if (run > end - out_pos)
				break;
			memset(out + out_pos, c, run);
			out_pos += run;
		}
		if (packed || out_pos != end)
			break;
	}
	if (t != tracks)
	{
		free(out);
		return 0;
	}
	*length = out_pos;
	return out;
}

struct volume
{
	const type8 *image;
	const type8 *fat;
	type32 cluster_size; /* in bytes */
	type32 root, root_entries;
	type32 data;         /* offset of cluster 2 */
	type32 clusters;     /* highest cluster number + 1 */
};

static int open_volume(const type8 *image, size_t size, struct volume *v)
{
	type32 sector, per_cluster, reserved, fats, per_fat, total, root_size;

	if (size < 512)
		return 0;
	sector = le16(image + 11);
	per_cluster = image[13];
	reserved = le16(image + 14);
	fats = image[16];
	v->root_entries = le16(image + 17);
	total = le16(image + 19);
	per_fat = le16(image + 22);
	if (sector != 512 || !per_cluster || per_cluster > 16 || !reserved || !fats ||
		fats > 4 || !v->root_entries || !per_fat || !total ||
		(size_t)total * sector > size)
		return 0;
	root_size = (v->root_entries * 32 + sector - 1) / sector;
	v->root = (reserved + fats * per_fat) * sector;
	v->data = v->root + root_size * sector;
	if (v->data >= total * sector)
		return 0;
	v->image = image;
	v->fat = image + reserved * sector;
	v->cluster_size = per_cluster * sector;
	v->clusters = (total * sector - v->data) / v->cluster_size + 2;
	/* FAT12 only, and the table must have an entry for every cluster. */
	if (v->clusters > 0xFF0 || (v->clusters * 3 + 1) / 2 > per_fat * sector)
		return 0;
	return 1;
}

int st_disk_valid(const type8 *image, size_t size)
{
	struct volume v;

	return open_volume(image, size, &v);
}

static type32 next_cluster(const struct volume *v, type32 cluster)
{
	type32 pair = le16(v->fat + cluster * 3 / 2);

	return cluster & 1 ? pair >> 4 : pair & 0xFFF;
}

/* The contents of a chain of clusters: all of it if size is 0xFFFFFFFF (a
   folder), else that many bytes. Returns 0 if the chain is too short,
   loops or leaves the disk. */
static type8 *read_chain(const struct volume *v, type32 cluster, type32 size,
	type32 *length)
{
	type32 count = 0, c, done = 0;
	type8 *out;

	for (c = cluster; c >= 2 && c < v->clusters; c = next_cluster(v, c))
		if (++count > v->clusters)
			return 0;
	if (size == 0xFFFFFFFF)
		size = count * v->cluster_size;
	else if ((size + v->cluster_size - 1) / v->cluster_size > count)
		return 0;
	if (!(out = malloc(size ? size : 1)))
		return 0;
	for (c = cluster; done < size; c = next_cluster(v, c))
	{
		type32 part = size - done < v->cluster_size ? size - done : v->cluster_size;

		memcpy(out + done, v->image + v->data + (c - 2) * v->cluster_size, part);
		done += part;
	}
	*length = size;
	return out;
}

/* "NAME    EXT" to "NAME.EXT". */
static void entry_name(const type8 *entry, char *name)
{
	int i, n = 0;

	for (i = 0; i < 8 && entry[i] != ' '; i++)
		name[n++] = (char)entry[i];
	if (entry[8] != ' ')
	{
		name[n++] = '.';
		for (i = 8; i < 11 && entry[i] != ' '; i++)
			name[n++] = (char)entry[i];
	}
	name[n] = 0;
}

static int same_name(const char *a, const char *b, size_t b_length)
{
	size_t i;

	if (strlen(a) != b_length)
		return 0;
	for (i = 0; i < b_length; i++)
		if (toupper((unsigned char)a[i]) != toupper((unsigned char)b[i]))
			return 0;
	return 1;
}

/* Finds the entry called name in a folder's data. */
static const type8 *find_entry(const type8 *folder, type32 length,
	const char *name, size_t name_length)
{
	char found[13];
	type32 i;

	for (i = 0; i + 32 <= length && folder[i]; i += 32)
	{
		if (folder[i] == 0xE5 || (folder[i + 11] & 0x08))
			continue;
		entry_name(folder + i, found);
		if (same_name(found, name, name_length))
			return folder + i;
	}
	return 0;
}

/* The data of the folder at path, the root for "". *owned is set if the
   result must be freed. */
static const type8 *open_folder(const struct volume *v, const char *path,
	size_t path_length, type32 *length, type8 **owned)
{
	const type8 *folder = v->image + v->root;
	const char *end = path + path_length;

	*length = v->root_entries * 32;
	*owned = 0;
	while (path < end)
	{
		const char *slash = memchr(path, '/', (size_t)(end - path));
		size_t part = slash ? (size_t)(slash - path) : (size_t)(end - path);
		const type8 *entry = find_entry(folder, *length, path, part);
		type8 *next;

		if (!entry || !(entry[11] & 0x10) ||
			!(next = read_chain(v, le16(entry + 26), 0xFFFFFFFF, length)))
		{
			free(*owned);
			return 0;
		}
		free(*owned);
		folder = *owned = next;
		path += part + (slash ? 1 : 0);
	}
	return folder;
}

int st_disk_list(const type8 *image, size_t size, const char *path,
	st_disk_visitor visit, void *context)
{
	struct volume v;
	const type8 *folder;
	type8 *owned;
	type32 length, i;
	char name[13];

	if (!open_volume(image, size, &v) ||
		!(folder = open_folder(&v, path, strlen(path), &length, &owned)))
		return 0;
	for (i = 0; i + 32 <= length && folder[i]; i += 32)
	{
		if (folder[i] == 0xE5 || folder[i] == '.' || (folder[i + 11] & 0x08))
			continue;
		entry_name(folder + i, name);
		if (!visit(context, name, (folder[i + 11] & 0x10) != 0, le32(folder + i + 28)))
			break;
	}
	free(owned);
	return 1;
}

type8 *st_disk_read(const type8 *image, size_t size, const char *path,
	type32 *length)
{
	struct volume v;
	const char *name = strrchr(path, '/');
	const type8 *folder, *entry;
	type8 *owned, *data = 0;
	type32 folder_length;

	if (!open_volume(image, size, &v))
		return 0;
	if (!(folder = open_folder(&v, path, name ? (size_t)(name - path) : 0,
		&folder_length, &owned)))
		return 0;
	name = name ? name + 1 : path;
	entry = find_entry(folder, folder_length, name, strlen(name));
	if (entry && !(entry[11] & 0x10))
		data = read_chain(&v, le16(entry + 26), le32(entry + 28), length);
	free(owned);
	return data;
}
