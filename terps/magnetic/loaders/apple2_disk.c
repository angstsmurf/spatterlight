/*
 * apple2_disk.c -- decode an image of an Apple II floppy disk (.woz, .nib).
 * See apple2_disk.h.
 */

#include <stdlib.h>
#include <string.h>

#include "ms_bytes.h"
#include "apple2_disk.h"

#define NIB_TRACK 6656
#define NIB_SIZE (APPLE2_TRACKS * NIB_TRACK)

/* The 6 bit value of a disk byte from 0x96 on; 0xFF for one that never
   occurs. */
static const type8 six_bits[106] = {
	0x00, 0x01, 0xFF, 0xFF, 0x02, 0x03, 0xFF, 0x04, 0x05, 0x06, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
	0x07, 0x08, 0xFF, 0xFF, 0xFF, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0xFF, 0xFF, 0x0E, 0x0F, 0x10, 0x11,
	0x12, 0x13, 0xFF, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
	0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x1B, 0xFF, 0x1C, 0x1D, 0x1E, 0xFF, 0xFF, 0xFF, 0x1F, 0xFF, 0xFF,
	0x20, 0x21, 0xFF, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x29,
	0x2A, 0x2B, 0xFF, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0xFF, 0xFF, 0x33, 0x34, 0x35, 0x36,
	0x37, 0x38, 0xFF, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F,
};

/* Where the sector with each number in its header goes in the order the
   system counts them. */
static const type8 sector_order[APPLE2_SECTORS] = {
	0x0, 0x7, 0xE, 0x6, 0xD, 0x5, 0xC, 0x4, 0xB, 0x3, 0xA, 0x2, 0x9, 0x1, 0x8, 0xF
};

/* Decodes the sectors of a track from its disk bytes, which have the
   track's start repeated after its end so that no sector is cut in two.
   A sector is a header, D5 AA 96 and volume, track, sector and checksum
   in two bytes each, and its data, D5 AA AD and 342 bytes of six bits:
   the low two bits of every byte first, then the high six, each XORed
   with the one before, and a checksum. Returns a bit for each sector
   found. */
static unsigned decode_track(const type8 *nib, type32 len, type32 track, type8 *out, int *volume)
{
	unsigned found = 0;
	type32 i = 0, j;

	while (i + 3 + 8 <= len)
	{
		type8 header[4], low[86], value = 0, six, *sector;
		type32 d;

		if (nib[i] != 0xD5 || nib[i + 1] != 0xAA || nib[i + 2] != 0x96)
		{
			i++;
			continue;
		}
		i += 3;
		for (j = 0; j < 4; j++, i += 2)
			header[j] = (type8)((nib[i] << 1 | 1) & nib[i + 1]);
		if ((header[0] ^ header[1] ^ header[2] ^ header[3]) || header[1] != track ||
			header[2] >= APPLE2_SECTORS)
			continue;
		/* The data follows within a few bytes or not at all. */
		for (d = i; d < i + 32 && d + 3 + 343 <= len; d++)
			if (nib[d] == 0xD5 && nib[d + 1] == 0xAA && nib[d + 2] == 0xAD)
				break;
		if (d >= i + 32 || d + 3 + 343 > len)
			continue;
		d += 3;
		sector = out + APPLE2_SECTOR * sector_order[header[2]];
		for (j = 0; j < 86 + APPLE2_SECTOR + 1; j++)
		{
			if (nib[d + j] < 0x96 || (six = six_bits[nib[d + j] - 0x96]) == 0xFF)
				break;
			value ^= six;
			if (j < 86)
				low[j] = value;
			else if (j < 86 + APPLE2_SECTOR)
			{
				type32 n = j - 86;
				type8 bits = low[n % 86];

				sector[n] = (type8)(value << 2 | (bits & 1) << 1 | (bits >> 1 & 1));
				low[n % 86] >>= 2;
			}
		}
		if (j == 86 + APPLE2_SECTOR + 1 && value == 0)
		{
			found |= 1u << sector_order[header[2]];
			*volume = header[0];
			i = d + j;
		}
	}
	return found;
}

/* Turns the bits of a track, as they pass the drive's head, into disk
   bytes: a byte is complete when its top bit is set. Goes twice around.
   Returns the number of bytes. */
static type32 bits_to_bytes(const type8 *bits, type32 bit_count, type8 *out, type32 out_size)
{
	type32 i, n = 0;
	type8 byte = 0;

	for (i = 0; i < 2 * bit_count && n < out_size; i++)
	{
		type32 at = i % bit_count;

		byte = (type8)(byte << 1 | (bits[at / 8] >> (7 - at % 8) & 1));
		if (byte & 0x80)
		{
			out[n++] = byte;
			byte = 0;
		}
	}
	return n;
}

type8 *apple2_disk_decode(const type8 *image, type32 size, int *volume)
{
	type8 *disk = 0, *nib = 0;
	const type8 *tmap = 0, *trks = 0;
	type32 track, pos, trks_size = 0, tmap_size = 0;
	int woz = 0, ok = 1;

	*volume = -1;
	if (size < 0x200 || size > APPLE2_MAX_IMAGE_SIZE)
		return 0;
	if (!memcmp(image, "WOZ1\xFF\n\r\n", 8) || !memcmp(image, "WOZ2\xFF\n\r\n", 8))
	{
		/* Chunks: a name, a length, the data. TMAP has, for every
		   quarter track, the number of its entry in TRKS. */
		woz = image[3] - '0';
		for (pos = 12; pos + 8 <= size;)
		{
			type32 length = le32(image + pos + 4);

			if (length > size - pos - 8)
				break;
			if (!memcmp(image + pos, "TMAP", 4))
			{
				tmap = image + pos + 8;
				tmap_size = length;
			}
			else if (!memcmp(image + pos, "TRKS", 4))
			{
				trks = image + pos + 8;
				trks_size = length;
			}
			pos += 8 + length;
		}
		if (!tmap || !trks || tmap_size < 4 * APPLE2_TRACKS)
			goto fail;
	}
	else if (size != NIB_SIZE)
		goto fail;
	if (!(disk = calloc(1, APPLE2_DISK_SIZE)) || !(nib = malloc(2 * NIB_TRACK + 0x400)))
		goto fail;
	for (track = 0; track < APPLE2_TRACKS && ok; track++)
	{
		type32 len = 0;
		unsigned found;

		if (!woz)
		{
			memcpy(nib, image + track * NIB_TRACK, NIB_TRACK);
			memcpy(nib + NIB_TRACK, nib, 0x400);
			len = NIB_TRACK + 0x400;
		}
		else if (tmap[4 * track] != 0xFF)
		{
			type32 entry = tmap[4 * track], bit_count, start;

			if (woz == 1)
			{
				/* 6646 bytes of bits, then the number used. */
				start = (type32)(trks - image) + entry * 6656;
				ok = (entry + 1) * 6656 <= trks_size;
				bit_count = ok ? le16(image + start + 6648) : 0;
				ok = ok && bit_count <= 6646 * 8;
			}
			else
			{
				/* Entries of a first block of 512 bytes, a number
				   of blocks and a number of bits. */
				ok = entry < 160 && trks_size >= 160 * 8;
				start = ok ? 512u * le16(trks + 8 * entry) : 0;
				bit_count = ok ? le32(trks + 8 * entry + 4) : 0;
				ok = ok && start < size && bit_count <= (size - start) * 8;
			}
			if (ok && bit_count)
				len = bits_to_bytes(image + start, bit_count, nib, 2 * NIB_TRACK + 0x400);
		}
		found = decode_track(nib, len, track, disk + track * APPLE2_SECTORS * APPLE2_SECTOR, volume);
		/* The games use whole tracks; a disk that hasn't got its
		   first ones isn't one of them. */
		if (track < 3 && found != 0xFFFF)
			ok = 0;
	}
	free(nib);
	if (ok && *volume >= 0)
		return disk;
	free(disk);
	return 0;
fail:
	free(disk);
	return 0;
}
