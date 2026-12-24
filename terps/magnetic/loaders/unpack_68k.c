/*
 * unpack_68k.c -- the three ways the programs of loader_68k.c are packed:
 * Huffman coded (the ST's Corruption, Fish! and Guild), the Mac's Pawn,
 * and Pack-Ice.
 */

#include <stdlib.h>
#include <string.h>

#include "loader_internal.h"
#include "loader_68k.h"

/* The program of that disk is Huffman coded: the number of the tree's
   root, the length of what comes out, a tree of 256 nodes, the bits. A
   node is two words, where to go for a 1 and for a 0: a node's number,
   or a byte with 0x100 added. The code of Jinxter's last byte ends a bit
   past the end of the file, where the ST reads whatever is behind it;
   up to a byte of zeros is read there, which gives the byte the cracked
   copy has. Frees what it is given. */
#define TREE_NODES 256
#define PAST_END 8

/* No program is larger than this unpacked. */
#define MAX_UNPACKED 0x100000

type8 *unpack_68k_program(type8 *packed, type32 *length)
{
	const type8 *tree = packed + 6, *bits = tree + 4 * TREE_NODES;
	type32 size = *length, out_size, at = 0, bit = 0, node;
	type8 *out = 0;

	if (size > 6 + 4 * TREE_NODES && (out_size = be32(packed + 2)) <= MAX_UNPACKED &&
		(out = malloc(out_size ? out_size : 1)))
	{
		size = (size - 6 - 4 * TREE_NODES) * 8;
		while (at < out_size)
		{
			for (node = be16(packed); node < TREE_NODES && bit < size + PAST_END; bit++)
				node = be16(tree + 4 * node +
					(bit < size && bits[bit / 8] & (0x80 >> bit % 8) ? 0 : 2)) & 0x1FF;
			if (node < TREE_NODES)
				break;
			out[at++] = (type8)node;
		}
		if (at < out_size)
		{
			free(out);
			out = 0;
		}
		*length = out_size;
	}
	free(packed);
	return out;
}

/* The Pawn's program for the Macintosh is packed by code at its start.
   After that code: a count of bytes, the size of two tables, the tables,
   that many bytes of bits, and the rest of the program as it is. A bit
   picks a table, the one for a 1 first, and the table gives the next
   place in it or, below 0x80, six bits. Four of those make three bytes,
   the fourth holding the top two bits of each. That gives the program's
   first 64K. Frees what it is given. */
#define PM_START 0x118       /* where the count is, and where the program
                                is unpacked to */
#define PM_FIRST 0x10000     /* how much of the program is packed */
#define PM_REST 0xF001       /* how much the code copies after that, more
                                than the file has */

type8 *unpack_68k_mac(type8 *packed, type32 *length)
{
	type32 size = *length, count, nodes, i, at = 0, node = 0;
	const type8 *ones, *zeros, *bits;
	type8 six[4], *out = 0;
	int bit, k = 0;

	if (size > PM_START + 6)
	{
		count = be32(packed + PM_START);
		nodes = be16(packed + PM_START + 4);
		ones = packed + PM_START + 6;
		zeros = ones + nodes;
		bits = zeros + nodes;
		/* A place in a table is below 0x80, which may be past its end. */
		if (nodes <= 0x80 && count < size &&
			PM_START + 6 + 2 * 0x80 + count <= size &&
			(out = calloc(1, PM_FIRST + PM_REST)))
		{
			for (i = 0; i < count; i++)
				for (bit = 7; bit >= 0 && at < PM_FIRST; bit--)
				{
					node = (bits[i] >> bit & 1 ? ones : zeros)[node];
					if (node < 0x80)
					{
						six[k++] = (type8)node;
						node = 0;
						if (k == 4)
						{
							out[at++] = six[0] | (six[3] & 0x30) << 2;
							out[at++] = six[1] | (six[3] & 0x0C) << 4;
							out[at++] = six[2] | (six[3] & 0x03) << 6;
							k = 0;
						}
					}
					else
						node &= 0x7F;
				}
			/* The last byte comes from an unfinished four, whose
			   missing part is whatever was in memory: taken as 0. */
			if (k > 0 && at < PM_FIRST)
				out[at++] = six[0];
			size -= (type32)(bits + count - packed);
			if (at < PM_FIRST)
			{
				free(out);
				out = 0;
			}
			else
				memcpy(out + PM_FIRST, bits + count, size < PM_REST ? size : PM_REST);
			*length = PM_FIRST + PM_REST;
		}
	}
	free(packed);
	return out;
}

/* A cracked ST disk has its program packed with Pack-Ice: a program
   that unpacks what follows it, from the end backwards, over itself.
   What follows is bits, read a byte at a time, of runs of bytes as they
   are and of copies of what is already out; the tables for the lengths
   and distances are in the unpacking code. Frees what it is given. */
#define ICE_FIRST 0x1C6      /* where the packed bytes start */
#define ICE_DATA 0x232       /* what their length is counted from: where
                                the program is unpacked to */
#define ICE_RUNS 0x192       /* the end of the table of run lengths */
#define ICE_LENGTHS 0x1A6    /* the tables of copy lengths and distances */
#define ICE_DISTANCES 0x1B0

struct ice
{
	const type8 *p;
	type32 at, bits;
	int bad;
};

static type32 ice_byte(struct ice *s)
{
	if (s->at <= ICE_FIRST)
	{
		s->bad = 1;
		return 0;
	}
	return s->p[--s->at];
}

static type32 ice_bit(struct ice *s)
{
	type32 bit = s->bits >> 7, next;

	s->bits = (s->bits << 1) & 0xFF;
	if (!s->bits)
	{
		next = ice_byte(s);
		s->bits = ((next << 1) | bit) & 0xFF;
		bit = next >> 7;
	}
	return bit;
}

/* One bit more than the count: the code's loops are like that. */
static type32 ice_bits(struct ice *s, int count)
{
	type32 value = 0;

	for (; count >= 0; count--)
		value = (value << 1 | ice_bit(s)) & 0xFFFF;
	return value;
}

type8 *unpack_68k_ice(type8 *packed, type32 *length)
{
	type32 size = *length, in_size, out_size = 0, at, count, entry, from;
	type8 *out = 0;
	struct ice s;
	long distance;
	int pick, ok = 0;

	if (size > ICE_DATA && memcmp(packed + 0x1E, "Pack-Ice", 8) == 0 &&
		(in_size = be32(packed + 0x2E)) <= size - ICE_DATA &&
		(out_size = be32(packed + 0x36)) - 1 < MAX_UNPACKED && (out = malloc(out_size)))
	{
		s.p = packed;
		s.at = ICE_DATA + in_size;
		s.bad = 0;
		s.bits = ice_byte(&s);
		at = out_size;
		while (!s.bad)
		{
			if (ice_bit(&s))
			{
				count = 0;
				if (ice_bit(&s))
				{
					entry = ICE_RUNS;
					pick = 4;
					do
					{
						entry -= 4;
						count = ice_bits(&s, (int)be16(packed + entry + 2));
					}
					while (count == be16(packed + entry) && pick-- > 0);
					count += be32(packed + entry + 0x14);
				}
				if (++count > at)
					break;
				while (count--)
					out[--at] = (type8)ice_byte(&s);
			}
			if (!at)
			{
				ok = !s.bad;
				break;
			}
			for (pick = 3; ice_bit(&s) && pick-- > 0;)
				;
			count = 0;
			if (!(packed[ICE_LENGTHS + 1 + pick] & 0x80))
				count = ice_bits(&s, packed[ICE_LENGTHS + 1 + pick]);
			count += packed[ICE_LENGTHS + 6 + pick];
			if (!count)
				distance = ice_bit(&s) ? (long)ice_bits(&s, 8) + 0x3F
					: (long)ice_bits(&s, 5) - 1;
			else
			{
				for (pick = 1; ice_bit(&s) && pick-- > 0;)
					;
				distance = (long)ice_bits(&s, packed[ICE_DISTANCES + 1 + pick] & 0x7F);
				distance += (short)be16(packed + ICE_DISTANCES + 6 + 2 * pick);
				if (distance < 0)
					distance -= count;
			}
			count += 2;
			if (count > at || distance + (long)count < 1 ||
				distance + (long)count > (long)(out_size - at))
				break;
			from = at + count + (type32)distance;
			while (count--)
				out[--at] = out[--from];
		}
		if (!ok)
		{
			free(out);
			out = 0;
		}
		*length = out_size;
	}
	free(packed);
	return out;
}
