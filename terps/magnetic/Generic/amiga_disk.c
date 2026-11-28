/*
 * amiga_disk.c -- read files from an Amiga floppy disk image (.adf).
 *
 * The layout, in 512 byte blocks and big-endian longs:
 *
 *   Block 0 starts with "DOS" and a flags byte; bit 0 set means the fast
 *   file system. The root block sits in the middle of the disk.
 *
 *   The root block and every folder's header block hold a hash table of 72
 *   block numbers at offset 24. Each is the first of a chain of header
 *   blocks, linked through the long 16 from the end of the block.
 *
 *   From the end of a header block:
 *     -4    secondary type: 1 root, 2 folder, -3 file
 *     -8    file: the next extension block, or 0
 *     -16   the next header in the same hash chain
 *     -80   the name: a length byte and up to 30 characters
 *     -188  file: its length in bytes
 *     -204  file: its first data block; the 72 block numbers go down from
 *           here, and the long at offset 8 tells how many are used. An
 *           extension block continues the list in the same way.
 *
 *   A data block of the old file system begins with a header of 24 bytes
 *   with the number of data bytes at offset 12. Those of the fast file
 *   system are all data.
 */

#include <stdlib.h>
#include <string.h>

#include "amiga_disk.h"

#define BLOCK 512
#define HASH_SIZE 72
#define NAME_MAX_LEN 30

static type32 get32(const type8 *p)
{
	return ((type32)p[0] << 24) | ((type32)p[1] << 16)
		| ((type32)p[2] << 8) | p[3];
}

static const type8 *block(const type8 *image, size_t size, type32 n)
{
	if (n == 0 || (size_t)n >= size / BLOCK)
		return 0;
	return image + (size_t)n * BLOCK;
}

static const type8 *root_block(const type8 *image, size_t size)
{
	const type8 *b;

	if (!image || size < 4 * BLOCK || memcmp(image, "DOS", 3) != 0)
		return 0;
	b = block(image, size, (type32)(size / BLOCK / 2));
	if (!b || get32(b) != 2 || get32(b + BLOCK - 4) != 1)
		return 0;
	return b;
}

int amiga_disk_valid(const type8 *image, size_t size)
{
	return root_block(image, size) != 0;
}

/* Copies the name of a header block; returns its length. */
static size_t entry_name(const type8 *b, char *name)
{
	size_t n = b[BLOCK - 80];

	if (n > NAME_MAX_LEN)
		n = NAME_MAX_LEN;
	memcpy(name, b + BLOCK - 79, n);
	name[n] = 0;
	return n;
}

int amiga_disk_volume(const type8 *image, size_t size, char *name,
	size_t name_size)
{
	char buf[NAME_MAX_LEN + 1];
	const type8 *b = root_block(image, size);

	if (!b || !name_size)
		return 0;
	entry_name(b, buf);
	strncpy(name, buf, name_size - 1);
	name[name_size - 1] = 0;
	return 1;
}

static int upper(int c)
{
	c &= 0xff;
	if (c >= 'a' && c <= 'z')
		return c - 32;
	/* The international file systems fold the accented letters too */
	if (c >= 0xe0 && c <= 0xfe && c != 0xf7)
		return c - 32;
	return c;
}

static int same_name(const char *a, const char *b, size_t n)
{
	size_t i;

	if (strlen(a) != n)
		return 0;
	for (i = 0; i < n; i++)
		if (upper(a[i]) != upper(b[i]))
			return 0;
	return 1;
}

/* Finds an entry of a folder by name. The hash function differs between
   the kinds of file system, so every chain is walked instead; a floppy
   folder is small. */
static const type8 *find_entry(const type8 *image, size_t size,
	const type8 *dir, const char *name, size_t n)
{
	char buf[NAME_MAX_LEN + 1];
	int i, steps;

	for (i = 0; i < HASH_SIZE; i++)
	{
		type32 e = get32(dir + 24 + 4 * i);

		for (steps = 0; e && steps < 4096; steps++)
		{
			const type8 *b = block(image, size, e);

			if (!b)
				break;
			entry_name(b, buf);
			if (same_name(buf, name, n))
				return b;
			e = get32(b + BLOCK - 16);
		}
	}
	return 0;
}

/* Follows a path to the header block of a file or folder. */
static const type8 *find_path(const type8 *image, size_t size,
	const char *path)
{
	const type8 *b = root_block(image, size);

	while (b && *path)
	{
		size_t n = strcspn(path, "/");
		type32 kind = get32(b + BLOCK - 4);

		if (n)
		{
			if (kind != 1 && kind != 2)
				return 0;
			b = find_entry(image, size, b, path, n);
		}
		path += n;
		if (*path == '/')
			path++;
	}
	return b;
}

int amiga_disk_list(const type8 *image, size_t size, const char *path,
	amiga_disk_visitor visit, void *context)
{
	char name[NAME_MAX_LEN + 1];
	const type8 *dir = find_path(image, size, path ? path : "");
	type32 kind;
	int i, steps;

	if (!dir)
		return 0;
	kind = get32(dir + BLOCK - 4);
	if (kind != 1 && kind != 2)
		return 0;
	for (i = 0; i < HASH_SIZE; i++)
	{
		type32 e = get32(dir + 24 + 4 * i);

		for (steps = 0; e && steps < 4096; steps++)
		{
			const type8 *b = block(image, size, e);

			if (!b)
				break;
			kind = get32(b + BLOCK - 4);
			entry_name(b, name);
			if (kind == 2 || kind == 0xfffffffd)
			{
				if (!visit(context, name, kind == 2,
					kind == 2 ? 0 : get32(b + BLOCK - 188)))
					return 1;
			}
			e = get32(b + BLOCK - 16);
		}
	}
	return 1;
}

type8 *amiga_disk_read(const type8 *image, size_t size, const char *path,
	type32 *length)
{
	const type8 *b = find_path(image, size, path);
	int fast = image && size > 3 && (image[3] & 1);
	type32 total, done = 0;
	type8 *out;
	int steps;

	if (length)
		*length = 0;
	if (!b || get32(b + BLOCK - 4) != 0xfffffffd)
		return 0;
	total = get32(b + BLOCK - 188);
	if ((size_t)total > size)
		return 0;
	out = malloc(total ? total : 1);
	if (!out)
		return 0;

	for (steps = 0; b && done < total && steps < 4096; steps++)
	{
		type32 count = get32(b + 8), i;

		if (count > HASH_SIZE)
			break;
		for (i = 0; i < count && done < total; i++)
		{
			const type8 *d = block(image, size, get32(b + BLOCK - 204 - 4 * i));
			type32 n = BLOCK;

			if (!d)
				goto damaged;
			if (!fast)
			{
				n = get32(d + 12);
				if (n > BLOCK - 24)
					goto damaged;
				d += 24;
			}
			if (n > total - done)
				n = total - done;
			memcpy(out + done, d, n);
			done += n;
		}
		b = block(image, size, get32(b + BLOCK - 8));
	}
	if (done < total)
		goto damaged;
	if (length)
		*length = total;
	return out;

damaged:
	free(out);
	return 0;
}
