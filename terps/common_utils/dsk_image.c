/* dsk_image.c
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your option)
 * any later version. */

/* Amstrad CPC and Spectrum +3 disk images: see dsk_image.h.
 *
 * An image is a header of 0x100 bytes, then the tracks, each a header of
 * 0x100 bytes ("Track-Info") with a list of its sectors, followed by their
 * data. A plain image gives one length for all tracks and sectors; an
 * extended one a length for each. */

#include <stdlib.h>
#include <string.h>

#include "dsk_image.h"

#define HEADER 0x100
#define TRACK_HEADER 0x100
#define SECTOR_LIST 0x18
#define SECTOR_INFO 8
#define FILLER 0xE5
#define EXTENDED_MAX_TRACKS (HEADER - 0x34) /* a length byte for each */

int dsk_open(struct dsk_image *d, const void *data, size_t len)
{
    const uint8_t *p = data;

    if (len < HEADER || (memcmp(p, "MV - CPC", 8) && memcmp(p, "EXTENDED", 8)))
        return 0;
    d->data = p;
    d->len = len;
    d->extended = p[0] == 'E';
    d->cylinders = p[0x30];
    d->sides = p[0x31] ? p[0x31] : 1;
    return 1;
}

int dsk_track_count(const struct dsk_image *d)
{
    int n = d->cylinders * d->sides;

    return d->extended && n > EXTENDED_MAX_TRACKS ? EXTENDED_MAX_TRACKS : n;
}

static size_t track_length(const struct dsk_image *d, int n)
{
    if (d->extended)
        return (size_t)d->data[0x34 + n] << 8;
    return (size_t)(d->data[0x32] | d->data[0x33] << 8);
}

int dsk_track(const struct dsk_image *d, int n, struct dsk_track *t)
{
    size_t at = HEADER, pos;
    const uint8_t *head;
    int i, j, count;

    t->size_code = 0;
    t->count = 0;
    if (n < 0 || n >= dsk_track_count(d))
        return -1;
    for (i = 0; i < n; i++)
        at += track_length(d, i);
    if (!track_length(d, n))
        return 0;
    if (at > d->len || d->len - at < TRACK_HEADER
        || memcmp(d->data + at, "Track-Info", 10))
        return -1;
    head = d->data + at;
    count = head[0x15];
    if (count > DSK_MAX_TRACK_SECTORS)
        count = DSK_MAX_TRACK_SECTORS;
    t->size_code = head[0x14];
    pos = at + TRACK_HEADER;
    for (i = 0; i < count; i++)
    {
        const uint8_t *info = head + SECTOR_LIST + SECTOR_INFO * i;
        struct dsk_sector s;
        size_t stored;

        s.id = info[2];
        s.nominal = (size_t)128 << (info[3] & 7);
        stored = d->extended ? (size_t)(info[6] | info[7] << 8)
                             : (size_t)128 << (head[0x14] & 7);
        s.data = NULL;
        s.size = 0;
        if (stored && pos <= d->len && stored <= d->len - pos)
        {
            s.data = d->data + pos;
            s.size = stored;
        }
        pos += stored;
        for (j = i; j > 0 && t->sector[j - 1].id > s.id; j--)
            t->sector[j] = t->sector[j - 1];
        t->sector[j] = s;
    }
    t->count = count;
    return 1;
}

const uint8_t *dsk_find_sector(const struct dsk_image *d, int cylinder, int side,
    int id, size_t *size)
{
    struct dsk_track t;
    int i;

    if (cylinder < 0 || cylinder >= d->cylinders || side < 0 || side >= d->sides
        || dsk_track(d, cylinder * d->sides + side, &t) != 1)
        return NULL;
    for (i = 0; i < t.count; i++)
        if (t.sector[i].id == id)
        {
            *size = t.sector[i].size;
            return t.sector[i].data;
        }
    return NULL;
}

/* The bytes a sector takes in a flat image. */
static size_t flat_size(const struct dsk_sector *s, size_t per_sector)
{
    if (per_sector)
        return per_sector;
    return s->data ? s->size : s->nominal;
}

uint8_t *dsk_flatten(const struct dsk_image *d, size_t per_sector, size_t *len)
{
    struct dsk_track t;
    size_t total = 0, at = 0;
    uint8_t *out;
    int n, i;

    for (n = 0; n < dsk_track_count(d); n++)
    {
        dsk_track(d, n, &t);
        for (i = 0; i < t.count; i++)
            total += flat_size(&t.sector[i], per_sector);
    }
    if (!(out = malloc(total ? total : 1)))
        return NULL;
    for (n = 0; n < dsk_track_count(d); n++)
    {
        dsk_track(d, n, &t);
        for (i = 0; i < t.count; i++)
        {
            size_t size = flat_size(&t.sector[i], per_sector);
            size_t have = t.sector[i].size < size ? t.sector[i].size : size;

            if (have)
                memcpy(out + at, t.sector[i].data, have);
            memset(out + at + have, FILLER, size - have);
            at += size;
        }
    }
    *len = total;
    return out;
}

uint8_t *dsk_cylinders(const struct dsk_image *d, int first_cylinder, int first_id,
    int per_track, size_t *len)
{
    int cylinders = d->cylinders > first_cylinder ? d->cylinders - first_cylinder : 0;
    size_t total = (size_t)cylinders * (size_t)per_track * DSK_SECTOR;
    uint8_t *out;
    int c, s;

    if (total < CPM_DIR_SIZE)
        total = CPM_DIR_SIZE;
    if (!(out = malloc(total)))
        return NULL;
    memset(out, FILLER, total);
    for (c = 0; c < cylinders; c++)
        for (s = 0; s < per_track; s++)
        {
            size_t size, at = ((size_t)c * (size_t)per_track + (size_t)s) * DSK_SECTOR;
            const uint8_t *sector = dsk_find_sector(d, first_cylinder + c, 0,
                first_id + s, &size);

            if (sector && size >= DSK_SECTOR)
                memcpy(out + at, sector, DSK_SECTOR);
        }
    *len = total;
    return out;
}

int dsk_layout(const struct dsk_image *d, int *first_id, int *directory)
{
    static const uint8_t ids[] = { 0x01, 0x41, 0xC1 };
    size_t size, i;

    for (i = 0; i < sizeof(ids); i++)
    {
        const uint8_t *s = dsk_find_sector(d, 0, 0, ids[i], &size);

        if (!s || size < DSK_SECTOR)
            continue;
        *first_id = ids[i];
        if (ids[i] == 0x01)
            /* The +3 boot sector: format 0 to 3, reserved tracks at 5. */
            *directory = s[0] <= 3 && s[5] ? s[5] : 1;
        else
            *directory = ids[i] == 0x41 ? 2 : 0;
        return 1;
    }
    return 0;
}

const uint8_t *cpm_entry(const struct cpm_volume *v, int n)
{
    const uint8_t *e;
    int i;

    if (n < 0 || n >= CPM_DIR_ENTRIES || (size_t)(n + 1) * CPM_DIR_ENTRY > v->len)
        return NULL;
    e = v->data + n * CPM_DIR_ENTRY;
    if (e[0] > 15)
        return NULL;
    for (i = 1; i <= 11; i++)
        if ((e[i] & 0x7F) < 32)
            return NULL;
    return e;
}

void cpm_name(const uint8_t *entry, char name[12])
{
    int i;

    for (i = 0; i < 11; i++)
        name[i] = (char)(entry[1 + i] & 0x7F);
    name[11] = 0;
}

static int same_file(const uint8_t *a, const uint8_t *b)
{
    int i;

    if (a[0] != b[0])
        return 0;
    for (i = 1; i <= 11; i++)
        if ((a[i] ^ b[i]) & 0x7F)
            return 0;
    return 1;
}

int cpm_first_entry(const struct cpm_volume *v, int n)
{
    const uint8_t *e = cpm_entry(v, n);
    int i;

    if (!e)
        return 0;
    for (i = 0; i < n; i++)
    {
        const uint8_t *f = cpm_entry(v, i);

        if (f && same_file(e, f))
            return 0;
    }
    return 1;
}

int cpm_extent_number(const uint8_t *entry)
{
    return (entry[12] & 0x1F) + 32 * (entry[14] & 0x3F);
}

size_t cpm_extent_size(const uint8_t *entry)
{
    return (size_t)(entry[15] > 128 ? 128 : entry[15]) * 128;
}

int cpm_extents(const struct cpm_volume *v, int n,
    const uint8_t *extents[CPM_DIR_ENTRIES])
{
    const uint8_t *e = cpm_entry(v, n);
    int count = 0, i, j;

    if (!e)
        return 0;
    for (i = 0; i < CPM_DIR_ENTRIES; i++)
    {
        const uint8_t *f = cpm_entry(v, i);
        int number;

        if (!f || !same_file(e, f))
            continue;
        number = cpm_extent_number(f);
        for (j = 0; j < count && cpm_extent_number(extents[j]) < number; j++)
            ;
        if (j < count && cpm_extent_number(extents[j]) == number)
            continue;
        memmove(extents + j + 1, extents + j, (size_t)(count - j) * sizeof(*extents));
        extents[j] = f;
        count++;
    }
    return count;
}

const uint8_t *cpm_block(const struct cpm_volume *v, unsigned block)
{
    if (!block || ((size_t)block + 1) * CPM_BLOCK > v->len)
        return NULL;
    return v->data + (size_t)block * CPM_BLOCK;
}

size_t cpm_read(const struct cpm_volume *v, int n, uint8_t *out, size_t max,
    size_t *record_size)
{
    const uint8_t *extents[CPM_DIR_ENTRIES];
    int count = cpm_extents(v, n, extents), x, i;
    size_t read = 0, records = 0;

    for (x = 0; x < count; x++)
    {
        records += cpm_extent_size(extents[x]);
        for (i = 0; i < 16; i++)
        {
            const uint8_t *block = cpm_block(v, extents[x][16 + i]);

            if (block && max - read >= CPM_BLOCK)
            {
                memcpy(out + read, block, CPM_BLOCK);
                read += CPM_BLOCK;
            }
        }
    }
    if (record_size)
        *record_size = records;
    return read;
}
