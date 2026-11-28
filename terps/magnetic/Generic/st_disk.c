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

/* IPF images.

   The file is a row of records, each with a four letter name, its length
   and a checksum, all big-endian. An IMGE record describes one track and
   names a DATA record by a key; the DATA record is followed by the
   track's data: a descriptor of 32 bytes for each block of the track
   (here a block is a sector), and then for each block a list of elements.
   An element is a byte with a type in its low five bits and in the high
   three the size of the count that follows, then the count, then that
   much data. Type 1 is sync words as they are on the disk, in MFM; type 2
   is data bytes, decoded; 3 is gap, 4 raw MFM and 5 weak bits, which have
   no data. The count is in bits if the block's flags say so. */

#define IPF_HEADER 12
#define IPF_SYNC 0x4489 /* an A1 with a missing clock bit: the mark */

static type32 be32(const type8 *p)
{
	return (be16(p) << 16) | be16(p + 2);
}

struct ipf_reader
{
	st_disk_sector_visitor visit;
	void *context;
	int track, side;
	int after_mark; /* the last thing was a sync mark */
	int collecting; /* 1: an address mark's bytes, 2: a sector's */
	int have_id, stopped;
	type32 wanted, got;
	type8 id[4];
	type8 data[1024];
};

static void ipf_break(struct ipf_reader *r)
{
	r->after_mark = 0;
	r->collecting = 0;
}

static void ipf_byte(struct ipf_reader *r, type8 byte)
{
	if (r->collecting)
	{
		r->data[r->got++] = byte;
		if (r->got < r->wanted)
			return;
		if (r->collecting == 1)
		{
			memcpy(r->id, r->data, 4);
			r->have_id = 1;
		}
		else
		{
			r->have_id = 0;
			if (!r->visit(r->context, r->track, r->side, r->id, r->data, r->wanted))
				r->stopped = 1;
		}
		r->collecting = 0;
	}
	else if (r->after_mark)
	{
		r->after_mark = 0;
		r->got = 0;
		if (byte == 0xFE)
		{
			r->collecting = 1;
			r->wanted = 4;
		}
		else if ((byte == 0xFB || byte == 0xF8) && r->have_id)
		{
			r->collecting = 2;
			r->wanted = 128u << (r->id[3] & 3);
		}
	}
}

/* Goes through the elements of a track's blocks. */
static void ipf_track(struct ipf_reader *r, const type8 *extra, type32 length,
	type32 blocks)
{
	type32 block, at, count, i;
	int type, width, in_bits;

	ipf_break(r);
	r->have_id = 0;
	for (block = 0; block < blocks && !r->stopped; block++)
	{
		if (block * 32 + 32 > length)
			return;
		in_bits = be32(extra + block * 32 + 20) & 4;
		at = be32(extra + block * 32 + 28);
		while (at < length && extra[at] && !r->stopped)
		{
			type = extra[at] & 31;
			width = extra[at] >> 5;
			at++;
			if (width > 4 || (type32)width > length - at)
				return;
			for (count = 0; width; width--)
				count = count << 8 | extra[at++];
			if (in_bits)
				count = count / 8 + (count % 8 != 0);
			if (type == 5)
			{
				ipf_break(r);
				continue;
			}
			if (count > length - at)
				return;
			if (type == 1)
				for (i = 0; i + 1 < count; i += 2)
				{
					ipf_break(r);
					r->after_mark = be16(extra + at + i) == IPF_SYNC;
				}
			else if (type == 2)
				for (i = 0; i < count; i++)
					ipf_byte(r, extra[at + i]);
			else
				ipf_break(r);
			at += count;
		}
	}
}

/* Steps to the next record. Gives its name's place, and for a DATA record
   the data after it. Returns 0 at the end or if the record doesn't fit. */
static int ipf_record(const type8 *ipf, size_t size, size_t *pos,
	const type8 **record, type32 *extra)
{
	type32 length;

	if (size - *pos < IPF_HEADER)
		return 0;
	*record = ipf + *pos;
	length = be32(*record + 4);
	if (length < IPF_HEADER || length > size - *pos)
		return 0;
	*pos += length;
	*extra = 0;
	if (!memcmp(*record, "DATA", 4))
	{
		if (length < IPF_HEADER + 16 || be32(*record + IPF_HEADER) > size - *pos)
			return 0;
		*extra = be32(*record + IPF_HEADER);
		*pos += *extra;
	}
	return 1;
}

int st_disk_ipf_sectors(const type8 *ipf, size_t size,
	st_disk_sector_visitor visit, void *context)
{
	struct ipf_reader r;
	size_t pos = 0, image_pos;
	const type8 *record, *image;
	type32 extra, unused;

	if (size < IPF_HEADER || memcmp(ipf, "CAPS", 4))
		return 0;
	memset(&r, 0, sizeof(r));
	r.visit = visit;
	r.context = context;
	while (ipf_record(ipf, size, &pos, &record, &extra))
	{
		if (memcmp(record, "DATA", 4))
			continue;
		/* The track this is the data of: fields 0, 1, 10 and 13 of the
		   IMGE record are the track, the side, the number of blocks and
		   the key. */
		image_pos = 0;
		while (ipf_record(ipf, size, &image_pos, &image, &unused))
			if (!memcmp(image, "IMGE", 4) && be32(image + 4) >= IPF_HEADER + 56 &&
				be32(image + IPF_HEADER + 52) == be32(record + IPF_HEADER + 12))
			{
				r.track = (int)be32(image + IPF_HEADER);
				r.side = (int)be32(image + IPF_HEADER + 4);
				ipf_track(&r, ipf + pos - extra, extra, be32(image + IPF_HEADER + 40));
				break;
			}
		if (r.stopped)
			return 0;
	}
	return pos == size;
}

/* Pasti images.

   Little-endian. After a header of 16 bytes ("RSY", and the number of
   tracks in byte 10) comes a record for each track: 16 bytes with the
   record's length, the length of its mask of weak bits, the number of
   sectors, flags, and the track's number with the side in its top bit.
   If bit 0 of the flags is set, a descriptor of 16 bytes for each sector
   follows: where its contents are, counted from the end of the weak bit
   mask, then four bytes of timing, the address mark with its checksum,
   and the status the disk controller gave when it was read. Otherwise the
   track is plain sectors of 512 bytes, numbered from 1, and they follow
   the track's 16 bytes. */

#define STX_HEADER 16
#define STX_RECORD 16
#define STX_NO_DATA 0x18 /* status: record not found, or checksum error */

int st_disk_stx_sectors(const type8 *stx, size_t size,
	st_disk_sector_visitor visit, void *context)
{
	size_t pos = STX_HEADER;
	int tracks, n;

	if (size < STX_HEADER || memcmp(stx, "RSY", 4))
		return 0;
	for (tracks = stx[10]; tracks > 0; tracks--)
	{
		const type8 *record = stx + pos, *sector;
		type32 length, weak, count, flags, data, at, bytes;
		type8 id[4];

		if (size - pos < STX_RECORD)
			return 0;
		length = le32(record);
		weak = le32(record + 4);
		count = le16(record + 8);
		flags = le16(record + 10);
		if (length < STX_RECORD || length > size - pos)
			return 0;
		id[0] = record[14] & 0x7F;
		id[1] = record[14] >> 7;
		if (!(flags & 1))
		{
			if (count * 512 > length - STX_RECORD)
				return 0;
			for (n = 0; n < (int)count; n++)
			{
				id[2] = (type8)(n + 1);
				id[3] = 2;
				if (!visit(context, id[0], id[1], id, record + STX_RECORD + n * 512, 512))
					return 0;
			}
		}
		else
		{
			data = STX_RECORD + count * STX_RECORD;
			if (data > length || weak > length - data)
				return 0;
			data += weak;
			for (n = 0; n < (int)count; n++)
			{
				sector = record + STX_RECORD + n * STX_RECORD;
				at = le32(sector);
				bytes = (type32)128 << (sector[11] & 3);
				if (sector[14] & STX_NO_DATA)
					continue;
				if (at > length - data || bytes > length - data - at)
					return 0;
				if (!visit(context, id[0], id[1], sector + 8, record + data + at, bytes))
					return 0;
			}
		}
		pos += length;
	}
	return 1;
}
