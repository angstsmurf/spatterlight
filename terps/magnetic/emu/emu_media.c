/*
 * emu_media.c -- the pictures, animations and music of a game: reading the
 * graphics and sound files, and ms_extract(), ms_animate() and the rest.
 *
 * See emu.c for the authors and the licence:
 * Copyright (C) 1997-2023  Niclas Karlsson
 *
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 *
 *     This program is distributed in the hope that it will be useful,
 *     but WITHOUT ANY WARRANTY; without even the implied warranty of
 *     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *     GNU General Public License for more details.
 *
 *     You should have received a copy of the GNU General Public License
 *     along with this program; if not, write to the Free Software
 *     Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA 02111, USA.
 */

#include <ctype.h>
#include "emu_internal.h"

/* Two little-endian words, the high word first. */
static type32 read_l2(const type8 *ptr)
{
	return le16(ptr) << 16 | le16(ptr + 2);
}

/* Room for an MS-DOS picture (640x400), the largest there is */
#define MAX_PICTURE_SIZE 0x40000
#define MAX_MUSIC_SIZE	 0x4E20

/* The pictures: version 1 (a MaPi file of numbered pictures) or 2 (a
   Magnetic Windows MaP2 file of named pictures with animations), and the
   graphics file, which stays open while the game runs. */
static struct media_gfx
{
	type8 ver;
	type8 *buf;	/* the picture last extracted */
	struct ms_stream stream;
} gfx;

/* Version 1: the file after its header, its length, and the palettes of
   the lines of the picture last extracted, if it has them: see
   ms_line_palettes(). */
static struct media_gfx1
{
	type8 *data;
	type32 size;
	type16 *line_palettes;
	type8 line_palettes_valid;
	type16 line_palettes_top;
} gfx1;

/* Version 2: the header (16 bytes for each picture), the picture last
   extracted and its name. */
static struct media_gfx2
{
	type8 *hdr;
	type16 hsize;
	type8 *buf;
	const char *name;
} gfx2;

struct picture
{
	type8 * data;
	type32 data_size;
	type16 width;
	type16 height;
	type16 wbytes;
	type16 plane_step;
	type8 * mask;
};

struct lookup
{
	type16s flag;
	type16s count;
};

#define MAX_POSITIONS 20
#define MAX_ANIMS 200
#define MAX_FRAMES 20

/* The animation of the version 2 picture last extracted. */
static struct media_anim
{
	struct picture frame_table[MAX_ANIMS];
	type16 pos_table_size;
	type16 pos_table_count[MAX_POSITIONS];
	struct ms_position pos_table[MAX_POSITIONS][MAX_ANIMS];
	type8 *command_table;
	type16s command_index;
	struct lookup table[MAX_POSITIONS];
	type16s pos_table_index;
	type16s pos_table_max;
	struct ms_position pos_array[MAX_FRAMES];
	type8 repeat;
	type16 v4_id, next_table;
} anim;

/* No animation; ms_extract2() sets one up. */
static void anim_reset(void)
{
	memset(&anim, 0, sizeof(anim));
	anim.pos_table_index = -1;
	anim.pos_table_max = -1;
	anim.next_table = 1;
}

/* The music: the sound file, which stays open, its header and the tune
   last extracted. */
static struct media_snd
{
	struct ms_stream stream;
	type8 *buf, *hdr;
	type16 hsize;
} snd;

/* A MaPi file: reads the rest of it, the pictures, into memory and closes
   it. Returns MS_INIT_GRAPHICS, or MS_INIT_TEXT if it can't, when the file
   is closed too. */
static type8 init_gfx1(const type8 *header)
{
	type32 size = read_l(header + 4) - 8;

	gfx1.data = 0;
	if (!(gfx.buf = malloc(MAX_PICTURE_SIZE)) || !(gfx1.data = malloc(size)) ||
		ms_stream_read(&gfx.stream, gfx1.data, size) != size)
	{
		free(gfx1.data);
		free(gfx.buf);
		gfx1.data = gfx.buf = 0;
		ms_stream_close(&gfx.stream);
		return MS_INIT_TEXT;
	}
	ms_stream_close(&gfx.stream);
	gfx1.size = size + 8;
	gfx.ver = 1;
	return MS_INIT_GRAPHICS;
}

/* A MaP2 or MaSd file, which stays open: reads its index, whose size is
   the word at 4 and which starts at 6, into *hdr, and makes room in *buf
   for what is extracted. Returns MS_INIT_GRAPHICS, or MS_INIT_TEXT if it
   can't, when the file is closed. */
static type8 init_indexed(struct ms_stream *stream, const type8 *header,
	type8 **buf, type32 buf_size, type8 **hdr, type16 *hsize)
{
	*hsize = read_w(header + 4);
	*hdr = 0;
	if (!(*buf = malloc(buf_size)) || !(*hdr = malloc(*hsize)) ||
		ms_stream_seek(stream, 6) != 0 ||
		ms_stream_read(stream, *hdr, *hsize) != *hsize)
	{
		free(*buf);
		free(*hdr);
		*buf = *hdr = 0;
		ms_stream_close(stream);
		return MS_INIT_TEXT;
	}
	return MS_INIT_GRAPHICS;
}

/* Takes over the sound file (see ms_init_streams()), and reads its header
   if it is one. */
void media_open_snd(struct ms_stream *file)
{
	type8 header2[8];

	if (!ms_stream_is_open(file))
		return;
	snd.stream = *file;
	memset(file, 0, sizeof(*file));
	if (ms_stream_read(&snd.stream, header2, 8) != 8)
		ms_stream_close(&snd.stream);
	else if (read_l(header2) == MS_FOURCC('M', 'a', 'S', 'd'))
	{
		init_indexed(&snd.stream, header2, &snd.buf, MAX_MUSIC_SIZE, &snd.hdr, &snd.hsize);
		LOG_SND(("Sound file loaded.\n"));
	}
}

/* Takes over the graphics file (see ms_init_streams()), and reads its
   header if it is one of the kind the game uses. Returns MS_INIT_GRAPHICS if the
   game has pictures, otherwise MS_INIT_TEXT. */
type8 media_open_gfx(struct ms_stream *file)
{
	type8 header2[8];

	if (!ms_stream_is_open(file))
		return MS_INIT_TEXT;
	gfx.stream = *file;
	memset(file, 0, sizeof(*file));
	if (ms_stream_read(&gfx.stream, header2, 8) != 8)
	{
		ms_stream_close(&gfx.stream);
		return MS_INIT_TEXT;
	}

	if (!ms_is_magwin() && read_l(header2) == MS_FOURCC('M', 'a', 'P', 'i'))
		return init_gfx1(header2);
	else if (ms_is_magwin() && read_l(header2) == MS_FOURCC('M', 'a', 'P', '2'))
	{
		if (init_indexed(&gfx.stream, header2, &gfx.buf, MAX_PICTURE_SIZE, &gfx2.hdr, &gfx2.hsize) != MS_INIT_GRAPHICS)
			return MS_INIT_TEXT;
		gfx.ver = 2;
		return MS_INIT_GRAPHICS;
	}
	ms_stream_close(&gfx.stream);
	return MS_INIT_TEXT;
}

/* For test/magtest.c's --gfxcheck: the kind of pictures there are (0
   none, 1 MaPi, 2 MaP2), how many, and a version 2 picture's name. */
type8 media_picture_version(void)
{
	return gfx.ver;
}

/*
 * A MaPi file has up to 32 numbered pictures. Unused slots at the end
 * hold 0 or junk, and ms_extract1 doesn't check them, so the count stops
 * at the first offset that isn't larger than the one before.
 */
type16 media_picture_count(void)
{
	type16 pic;
	type32 prev = 0;

	if (gfx.ver == 2)
		return (type16)((gfx2.hsize + 15) / 16);
	if (gfx.ver != 1)
		return 0;
	for (pic = 0; pic < 32; pic++)
	{
		type32 off = read_l(gfx1.data + 4 * pic);

		if (off <= prev || (pic < 31 && read_l(gfx1.data + 4 * pic + 4) <= off))
			break;
		prev = off;
	}
	return pic;
}

void media_picture_name(type16 pic, char name[9])
{
	memcpy(name, gfx2.hdr + 16 * pic, 8);
	name[8] = 0;
}

type8 media_have_pictures(void)
{
	return (type8)(gfx.buf != 0);
}

/* Frees the pictures and music of the game (see ms_freemem()). */
void media_free(void)
{
	static const struct media_gfx gfx_none;
	static const struct media_gfx1 gfx1_none;
	static const struct media_gfx2 gfx2_none;
	static const struct media_snd snd_none;

	free(gfx.buf);
	ms_stream_close(&gfx.stream);
	gfx = gfx_none;
	free(gfx1.data);
	free(gfx1.line_palettes);
	gfx1 = gfx1_none;
	free(gfx2.hdr);
	free(gfx2.buf);
	gfx2 = gfx2_none;
	anim_reset();
	free(snd.hdr);
	free(snd.buf);
	ms_stream_close(&snd.stream);
	snd = snd_none;
}

static type8 is_blank(type16 line, type16 width)
{
	type32s i;

	for (i = line * width; i < (line + 1) * width; i++)
		if (gfx.buf[i])
			return 0;
	return 1;
}

/* Decodes the Huffman/RLE bitstream into palette-indexed pixels in
   gfx.buf. Walk the Huffman tree bit by bit: a 1-bit follows the left
   child (tree[2*node]), a 0-bit follows the right child (tree[2*node+1]).
   Leaf nodes have bit 7 set (>= 0x80). Leaf values >= 0x10 encode a run
   length (repeat current color), values < 0x10 set a new color index with
   an implicit count of 1. */
static void huffman_pixels(const type8 *tree, type8 tree_root,
	const type8 *bitstream, type32 pixel_count)
{
	type8 bit_position = 7, color_index = 0, tree_node, leaf_value;
	type16 remaining_runs = 0;
	type32 pixel_index, byte_offset = 0;

	for (pixel_index = 0; pixel_index < pixel_count; pixel_index++, remaining_runs--)
	{
		if (!remaining_runs)
		{
			tree_node = tree_root;
			while (tree_node < 0x80)
			{
				if (bitstream[byte_offset] & (1 << bit_position))
					tree_node = tree[2 * tree_node];
				else
					tree_node = tree[2 * tree_node + 1];
				if (!bit_position)
					byte_offset++;
				bit_position = (type8)(bit_position ? bit_position - 1 : 7);
			}
			leaf_value = tree_node & 0x7f;
			if (leaf_value >= 0x10)
				remaining_runs = leaf_value - 0x10;
			else
			{
				color_index = (type8)leaf_value;
				remaining_runs = 1;
			}
		}
		gfx.buf[pixel_index] = color_index;
	}
}

/* Keeps the palettes for the lines, if the picture of datasize bytes at
   pic_buffer ends with them. */
static void read_line_palettes(const type8 *pic_buffer, type32 datasize,
	type16 height)
{
	const type8 *from;
	type16 *to;
	type32 i;

	if (datasize < 0x42 + 32 * (type32)height + 4 ||
		memcmp(pic_buffer + datasize - 4, "LPal", 4))
		return;
	from = pic_buffer + datasize - 4 - 32 * height;
	if (!(to = realloc(gfx1.line_palettes, 32 * height)))
		return;
	gfx1.line_palettes = to;
	for (i = 0; i < 16 * (type32)height; i++)
		gfx1.line_palettes[i] = read_w(from + 2 * i);
	gfx1.line_palettes_valid = 1;
}

/* Extracts and decompresses a version 1-3 (MaPi format) picture.
   The image data uses Huffman-coded run-length encoding with vertical
   XOR delta obfuscation — the same scheme used by Infocom's V6 graphics
   (see bocfel/z6/decompress_amiga.cpp for a closely related implementation).

   Parameters:
     pic - picture number (index into the graphics offset table)
     w   - receives the image width in pixels
     h   - receives the image height in pixels (trimmed of blank rows)
     pal - receives the 16-entry RGB palette (each entry is a type16)

   Returns a pointer into gfx.buf containing the decompressed pixel data,
   offset past any leading blank scanlines. Returns 0 on failure.

   The picture's binary layout (at the offset found in gfx1.data):
     +0x02: left edge       +0x04: right edge (width = right - left)
     +0x06: height
     +0x1C: 16-word palette (32 bytes)
     +0x3C: Huffman tree size (number of interior nodes)
     +0x42: Huffman decode table (tablesize * 2 bytes)
     After table: compressed bitstream data

   A picture may end with a palette for each of its lines, as height times
   16 words, followed by the four bytes "LPal". It is then drawn with those
   in place of the one at 0x1C; see ms_line_palettes(). */
static type8 *ms_extract1(type8 pic, type16 * w, type16 * h, type16 * pal)
{
	type8 *tree, *pic_buffer;
	type16 tree_root;
	type32 pixel_index, datasize, pixel_count, pic_offset;
	type32 pic_end, i;

	/* Look up this picture's offset in the graphics data index table, and
	   where it ends: at the next one's, or at the end of the file */
	pic_offset = read_l(gfx1.data + 4 * pic);
	pic_end = pic + 1 < 32 ? read_l(gfx1.data + 4 * (pic + 1)) : 0;
	if (pic_end <= pic_offset || pic_end > gfx1.size)
		pic_end = gfx1.size;
	/* The whole graphics file is in memory: point into it.
	   The -8 accounts for the 8-byte "MaPi" file header. */
	pic_buffer = gfx1.data + pic_offset - 8;
	datasize = pic_end - pic_offset;

	/* Read the 16-entry palette from the picture header */
	for (i = 0; i < 16; i++)
		pal[i] = read_w(pic_buffer + 0x1c + 2 * i);
	w[0] = (type16)(read_w(pic_buffer + 4) - read_w(pic_buffer + 2));
	h[0] = read_w(pic_buffer + 6);

	/* Locate the Huffman decode table and the compressed bitstream that
	   follows it. Each interior node has two children (2 bytes each). */
	tree_root = read_w(pic_buffer + 0x3c);
	tree = pic_buffer + 0x42;
	pixel_count = h[0] * w[0];

	if (pixel_count > MAX_PICTURE_SIZE)
	{
		return 0;
	}

	huffman_pixels(tree, (type8)tree_root, tree + tree_root * 2 + 2, pixel_count);

	/* Delta decode: XOR each pixel with the one directly above it.
	   The first scanline is stored literally. */
	for (pixel_index = w[0]; pixel_index < pixel_count; pixel_index++)
		gfx.buf[pixel_index] ^= gfx.buf[pixel_index - w[0]];

	read_line_palettes(pic_buffer, datasize, h[0]);

	/* Trim blank (all-zero) scanlines from the bottom and top of the
	   image, adjusting the height and returning a pointer past any
	   leading blank rows. */
	for (; h[0] > 0 && is_blank((type16)(h[0] - 1), w[0]); h[0]--);
	for (i = 0; h[0] > 0 && is_blank((type16)i, w[0]); h[0]--, i++);
	gfx1.line_palettes_top = (type16)i;
	return gfx.buf + i * w[0];
}

static type16s find_name_in_header(const char *name)
{
	type16s header_pos = 0;
	char pic_name[8];
	type8 i;

	for (i = 0; i < 8; i++)
		pic_name[i] = 0;
	strncpy(pic_name,name,6);

	while (header_pos < gfx2.hsize)
	{
		const char *hname = (const char *)(gfx2.hdr + header_pos);
		if (strncmp(hname,pic_name,6) == 0)
			return header_pos;
		header_pos += 16;
	}
	return -1;
}

static void extract_frame(struct picture * pic)
{
	type32 i, x, y, bit_x, mask, ywb, yw, value, values[4];

	if (pic->width * pic->height > MAX_PICTURE_SIZE)
		ms_fatal("picture too large");

	for (y = 0; y < pic->height; y++)
	{
		ywb = y * pic->wbytes;
		yw = y * pic->width;

		for (x = 0; x < pic->width; x++)
		{
			if ((x % 8) == 0)
			{
				for (i = 0; i < 4; i++)
					values[i] = pic->data[ywb + (x / 8) + (pic->plane_step * i)];
			}

			bit_x = 7 - (x & 7);
			mask = 1 << bit_x;
			value = ((values[0] & mask) >> bit_x) << 0|
					((values[1] & mask) >> bit_x) << 1|
					((values[2] & mask) >> bit_x) << 2|
					((values[3] & mask) >> bit_x) << 3;
			value &= 15;

			gfx.buf[yw + x] = (type8)value;
		}
	}
}

/*
 * A picture of a MaP2 file, and each frame of its animation, starts with
 * the length of its data (4 bytes), its width and height, 2 bytes we
 * don't use, then the data.
 */
static void picture_at(struct picture *pic, type8 *p)
{
	pic->data = p + 10;
	pic->data_size = read_l2(p);
	pic->width = read_w2(p + 4);
	pic->height = read_w2(p + 6);
	pic->wbytes = (type16)(pic->data_size / pic->height);
	pic->plane_step = (type16)(pic->wbytes / 4);
	pic->mask = (type8*)0;
}

/* Reads length bytes at offset in the graphics file into gfx2.buf. */
static type8 read_picture2(type32 offset, type32 length)
{
	free(gfx2.buf);

	gfx2.buf = malloc(length);
	if (!gfx2.buf)
		return 0;

	if (ms_stream_seek(&gfx.stream, offset) != 0 ||
		ms_stream_read(&gfx.stream, gfx2.buf, length) != length)
	{
		free(gfx2.buf);
		gfx2.buf = 0;
		return 0;
	}
	return 1;
}

/*
 * Reads the animation that follows a picture: its frames, the tables of
 * where they go, and the commands that play them (see ms_animate()).
 * Stops with ms_fatal() if a table is longer than ours.
 */
static void read_animation(type8 *data)
{
	type8 *current;
	type16 frame_count;
	type16 value1, value2;
	type32 i, j;

	current = data + 6;
	frame_count = read_w2(data + 2);
	if (frame_count > MAX_ANIMS)
		ms_fatal("animation frame array too short");

	/* Loop through each animation frame */
	for (i = 0; i < frame_count; i++)
	{
		picture_at(&anim.frame_table[i], current);

		current += anim.frame_table[i].data_size + 12;
		value1 = read_w2(current - 2);
		value2 = read_w2(current);

		/* Get the mask */
		if ((value1 == anim.frame_table[i].width) && (value2 == anim.frame_table[i].height))
		{
			type16 skip;

			anim.frame_table[i].mask = (type8*)(current + 4);
			skip = read_w2(current + 2);
			current += skip + 6;
		}
	}

	/* Get the positioning tables */
	anim.pos_table_size = read_w2(current - 2);
	if (anim.pos_table_size > MAX_POSITIONS)
		ms_fatal("animation position array too short");

	LOG_GFX_EXT(("POSITION TABLE DUMP\n"));
	for (i = 0; i < anim.pos_table_size; i++)
	{
		anim.pos_table_count[i] = read_w2(current + 2);
		current += 4;

		if (anim.pos_table_count[i] > MAX_ANIMS)
			ms_fatal("animation position array too short");

		for (j = 0; j < anim.pos_table_count[i]; j++)
		{
			anim.pos_table[i][j].x = read_w2(current);
			anim.pos_table[i][j].y = read_w2(current + 2);
			anim.pos_table[i][j].number = read_w2(current + 4) - 1;
			current += 8;
			LOG_GFX_EXT(("Position entry: Table: %d  Entry: %d  X: %d Y: %d Frame: %d\n",
				i,j,anim.pos_table[i][j].x,anim.pos_table[i][j].y,anim.pos_table[i][j].number));
		}
	}

	/* Get the command sequence table */
	anim.command_table = current + 2;

	for (i = 0; i < MAX_POSITIONS; i++)
	{
		anim.table[i].flag = -1;
		anim.table[i].count = -1;
	}
	anim.command_index = 0;
	anim.repeat = 0;
	anim.pos_table_index = -1;
	anim.pos_table_max = -1;
}

type8 *ms_extract2(const char *name, type16 * w, type16 * h, type16 * pal, type8 * is_anim)
{
	struct picture main_pic;
	type32 offset = 0, length = 0, i;
	type16s header_pos;
	type8* anim_data;

	if (is_anim != 0)
		*is_anim = 0;
	gfx2.name = name;

	anim.pos_table_size = 0;

	header_pos = find_name_in_header(name);
	if (header_pos < 0)
		return 0;

	offset = read_l(gfx2.hdr + header_pos + 8);
	length = read_l(gfx2.hdr + header_pos + 12);

	if (offset == 0 || !read_picture2(offset, length))
		return 0;

	for (i = 0; i < 16; i++)
		pal[i] = read_w2(gfx2.buf + 4 + (2 * i));

	picture_at(&main_pic, gfx2.buf + 38);
	extract_frame(&main_pic);

	*w = main_pic.width;
	*h = main_pic.height;

	/* Check for an animation */
	anim_data = gfx2.buf + 48 + main_pic.data_size;
	if ((anim_data[0] != 0xD0) || (anim_data[1] != 0x5E))
	{
		if (is_anim != 0)
			*is_anim = 1;
		read_animation(anim_data);
	}
	return gfx.buf;
}

/* The width that the pictures of a Magnetic Windows game are scaled for,
   read from the header of each picture; 0 for other games, or if none can
   be read. In Wonderland it is that of the picture of the first room, the
   river bank (262; most are narrower and a few wider, up to 289). The
   games of the Collection have nearly all their pictures at one width, 256
   or a few pixels more, and there it is that of the widest. */
type16 ms_picture_standard_width(void)
{
	type32 pos;
	type16 widest = 0;
	int i;

	if (gfx.ver != 2 || !gfx2.hdr)
		return 0;
	for (pos = 0; pos + 16 <= gfx2.hsize; pos += 16)
	{
		type32 offset = read_l(gfx2.hdr + pos + 8);
		type32 length = read_l(gfx2.hdr + pos + 12);
		type8 size[4];
		type16 width;

		if (offset == 0 || length < 48)
			continue;
		if (ms_stream_seek(&gfx.stream, offset + 42) != 0 ||
			ms_stream_read(&gfx.stream, size, 4) != 4)
			continue;
		width = read_w2(size);
		if (width == 0 || width > 1024 || read_w2(size + 2) == 0)
			continue;
		for (i = 0; i < 5; i++)
		{
			if (tolower(gfx2.hdr[pos + i]) != "bank"[i])
				break;
		}
		if (i == 5)
			return width;
		if (width > widest)
			widest = width;
	}
	return widest;
}

const char *ms_picture_name(type32 pic)
{
	if (gfx.buf && gfx.ver == 2 && pic < emu_game.mem_size)
		return (const char *)(emu_game.code + pic);
	return 0;
}

const type16 *ms_line_palettes(void)
{
	if (!gfx1.line_palettes_valid)
		return 0;
	return gfx1.line_palettes + 16 * gfx1.line_palettes_top;
}

type8 *ms_extract(type32 pic, type16 * w, type16 * h, type16 * pal, type8 * is_anim)
{
	if (is_anim)
		*is_anim = 0;
	gfx1.line_palettes_valid = 0;

	if (gfx.buf)
	{
		switch (gfx.ver)
		{
		case 1:
			return ms_extract1((type8)pic,w,h,pal);
		case 2:
			return ms_extract2((const char *)(emu_game.code + pic),w,h,pal,is_anim);
		}
	}
	return 0;
}

/* Adds to anim.pos_array the next position of each table that is
   playing; ms_fatal() if there are more than it holds. */
static void anim_add_positions(type16 *count)
{
	type16 i;

	for (i = 0; i < anim.pos_table_size; i++)
	{
		if (anim.table[i].flag > -1)
		{
			if (*count >= MAX_FRAMES)
				ms_fatal("returned animation array too short");

			anim.pos_array[*count] = anim.pos_table[i][anim.table[i].flag];
			LOG_GFX_EXT(("Adding frame %d to buffer\n",anim.pos_array[*count].number));
			(*count)++;

			if (anim.table[i].flag < (anim.pos_table_count[i]-1))
				anim.table[i].flag++;
			if (anim.table[i].count > 0)
				anim.table[i].count--;
			else
				anim.table[i].flag = -1;
		}
	}
}

/* Command 1: start a table of positions at a frame, for a count of them. */
static void anim_load_table(void)
{
	type16 ttable;

	LOG_GFX_EXT(("Load Frame Table: %d  Start at: %d  Count: %d\n",
		anim.command_table[anim.command_index],anim.command_table[anim.command_index+1],
		anim.command_table[anim.command_index+2]));
	ttable = anim.command_table[anim.command_index];
	anim.command_index++;

	if (ttable-1 >= MAX_POSITIONS)
		ms_fatal("animation table too short");

	anim.table[ttable-1].flag = (type16s)(anim.command_table[anim.command_index]-1);
	anim.command_index++;
	anim.table[ttable-1].count = (type16s)(anim.command_table[anim.command_index]-1);
	anim.command_index++;

	/* Workaround for Wonderland "catter" animation */
	if (anim.v4_id == 0)
	{
		if (strcmp(gfx2.name,"catter") == 0)
		{
			if (anim.command_index == 96)
				anim.table[ttable-1].count = 9;
			if (anim.command_index == 108)
				anim.table[ttable-1].flag = -1;
			if (anim.command_index == 156)
				anim.table[ttable-1].flag = -1;
		}
	}
}

/* Command 3: the end, or with a v4_id (which nothing sets) go round again. */
static type8 anim_end(void)
{
	type16 j;

	LOG_GFX_EXT(("Stop/Repeat Param: %d\n", anim.command_table[anim.command_index]));
	if (anim.v4_id == 0)
	{
		anim.command_index = -1;
		return 0;
	}
	else
	{
		anim.command_index = 0;
		anim.repeat = 1;
		anim.pos_table_index = -1;
		anim.pos_table_max = -1;
		for (j = 0; j < MAX_POSITIONS; j++)
		{
			anim.table[j].flag = -1;
			anim.table[j].count = -1;
		}
	}
	return 1;
}

/* Command 5: start the next table, for a count of positions. */
static void anim_start_next_table(void)
{
	type16 ttable;

	ttable = anim.next_table;
	anim.command_index++;

	anim.table[ttable-1].flag = 0;
	anim.table[ttable-1].count = anim.command_table[anim.command_index];

	anim.pos_table_max = anim.command_table[anim.command_index];
	anim.pos_table_index = 0;
	anim.command_index++;
	anim.command_index++;
	anim.next_table++;
}

/*
 * Runs the next command of the animation. Returns 0 if ms_animate() is to
 * return 0: the animation has ended, or the command was 4, which is not
 * read. An unknown command is fatal.
 */
static type8 anim_command(void)
{
	type8 command = anim.command_table[anim.command_index];
	anim.command_index++;

	anim.pos_table_max = -1;
	anim.pos_table_index = -1;

	switch (command)
	{
	case 0x00:
		anim.command_index = -1;
		return 0;
	case 0x01:
		anim_load_table();
		return 1;
	case 0x02:
		LOG_GFX_EXT(("Animate: %d\n", anim.command_table[anim.command_index]));
		anim.pos_table_max = anim.command_table[anim.command_index];
		anim.pos_table_index = 0;
		anim.command_index++;
		return 1;
	case 0x03:
		return anim_end();
	case 0x04:
		LOG_GFX_EXT(("Unknown Command: %d Prop1: %d  Prop2: %d WARNING:not parsed\n", command,
			anim.command_table[anim.command_index],anim.command_table[anim.command_index+1]));
		anim.command_index += 3;
		return 0;
	case 0x05:
		anim_start_next_table();
		return 1;
	default:
		ms_fatal("unknown animation command");
	}
}

type8 ms_animate(struct ms_position ** positions, type16 * count)
{
	type8 got_anim = 0;

	if ((gfx.buf == 0) || (gfx2.buf == 0) || (gfx.ver != 2))
		return 0;
	if ((anim.pos_table_size == 0) || (anim.command_index < 0))
		return 0;

	*count = 0;
	*positions = (struct ms_position*)0;

	while (got_anim == 0)
	{
		if (anim.pos_table_max >= 0 && anim.pos_table_index < anim.pos_table_max)
		{
			anim_add_positions(count);
			if (*count > 0)
			{
				*positions = anim.pos_array;
				got_anim = 1;
			}
			anim.pos_table_index++;
		}

		if (got_anim == 0 && !anim_command())
			return 0;
	}
	LOG_GFX_EXT(("ms_animate() returning %d frames\n",*count));
	return got_anim;
}

type8 * ms_get_anim_frame(type16s number, type16 * width, type16 * height, type8 ** mask)
{
	if (number >= 0)
	{
		extract_frame(anim.frame_table + number);
		*width = anim.frame_table[number].width;
		*height = anim.frame_table[number].height;
		*mask = anim.frame_table[number].mask;
		return gfx.buf;
	}
	return 0;
}

type8 ms_anim_is_repeating(void)
{
	return anim.repeat;
}

static type16s find_name_in_sndheader(const char *name)
{
	type16s header_pos = 0;

	while (header_pos < snd.hsize)
	{
		const char *hname = (const char *)(snd.hdr + header_pos);
		if (strcmp(hname,name) == 0)
			return header_pos;
		header_pos += 18;
	}
	return -1;
}

static type8 *sound_extract(const char *name, type32 * length, type16 * tempo)
{
	type32 offset = 0;
	type16s header_pos = find_name_in_sndheader(name);

	if (header_pos < 0)
		return 0;

	*tempo = read_w(snd.hdr + header_pos + 8);
	offset = read_l(snd.hdr + header_pos + 10);
	*length = read_l(snd.hdr + header_pos + 14);

	if (offset != 0)
	{
		if (!snd.buf)
			return 0;
		if (ms_stream_seek(&snd.stream, offset) != 0)
			return 0;
		if (*length > MAX_MUSIC_SIZE ||
			ms_stream_read(&snd.stream, snd.buf, *length) != *length)
			return 0;
		return snd.buf;
	}
	return 0;
}

type8 ms_playtune(const char *name)
{
	type32 length = 0;
	type16 tempo = 0;
	type8 *midi = sound_extract(name, &length, &tempo);

	if (!midi)
		return 0;
	ms_playmusic(midi, length, tempo);
	return 1;
}
