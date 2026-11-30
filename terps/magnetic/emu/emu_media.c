/*
 * emu_media.c -- the pictures, animations and music of a game: reading the
 * graphics and sound files, and ms_extract(), ms_animate() and the rest.
 *
 * Split out of emu.c; see emu.c for the authors and the licence:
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

/* Room for an MS-DOS picture (640x400), the largest there is */
#define MAX_PICTURE_SIZE 0x40000
#define MAX_MUSIC_SIZE	 0x4E20

/* The graphics and sound files, which stay open while the game runs. */
static struct ms_stream gfx_stream = {0, 0, 0, 0, 0};
static struct ms_stream snd_stream = {0, 0, 0, 0, 0};

/* gfx_ver, gfx_data, gfx2_hdr and gfx2_hsize are read by magtest too. */
type8 gfx_ver = 0, *gfx_data = 0;
static type8 *gfx_buf = 0;
/* The length of a MaPi file, and the palettes of the lines of the picture
   last extracted, if it has them: see ms_line_palettes(). */
static type32 gfx1_size = 0;
static type16 *line_palettes = 0;
static type8 line_palettes_valid = 0;
static type16 line_palettes_top = 0;
type8 *gfx2_hdr = 0;
static type8 *gfx2_buf = 0;
static type8s *gfx2_name = 0;
type16 gfx2_hsize = 0;
static type8 *snd_buf = 0, *snd_hdr = 0;
static type16 snd_hsize = 0;

static type16 gfxtable = 0, table_dist = 0;
static type16 v4_id = 0, next_table = 1;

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

static struct picture anim_frame_table[MAX_ANIMS];
static type16 pos_table_size = 0;
static type16 pos_table_count[MAX_POSITIONS];
static struct ms_position pos_table[MAX_POSITIONS][MAX_ANIMS];
static type8 * command_table = 0;
static type16s command_index = -1;
static struct lookup anim_table[MAX_POSITIONS];
static type16s pos_table_index = -1;
static type16s pos_table_max = -1;
static struct ms_position pos_array[MAX_FRAMES];
static type8 anim_repeat = 0;

static type8 init_gfx1(type8* header)
{
	if (!(gfx_buf = malloc(MAX_PICTURE_SIZE)))
	{
		ms_stream_close(&gfx_stream);
		return 1;
	}
	if (!(gfx_data = malloc(read_l(header + 4) - 8)))
	{
		free(gfx_buf);
		ms_stream_close(&gfx_stream);
		gfx_buf = 0;
		return 1;
	}
	if (ms_stream_read(&gfx_stream, gfx_data, read_l(header + 4) - 8) != read_l(header + 4) - 8)
	{
		free(gfx_data);
		free(gfx_buf);
		ms_stream_close(&gfx_stream);
		gfx_data = gfx_buf = 0;
		return 1;
	}

	ms_stream_close(&gfx_stream);

	gfx1_size = read_l(header + 4);
	gfx_ver = 1;
	return 2;
}

static type8 init_gfx2(type8* header)
{
	if (!(gfx_buf = malloc(MAX_PICTURE_SIZE)))
	{
		ms_stream_close(&gfx_stream);
		return 1;
	}

	gfx2_hsize = read_w(header + 4);
	if (!(gfx2_hdr = malloc(gfx2_hsize)))
	{
		free(gfx_buf);
		ms_stream_close(&gfx_stream);
		gfx_buf = 0;
		return 1;
	}

	if (ms_stream_seek(&gfx_stream, 6) != 0 ||
		ms_stream_read(&gfx_stream, gfx2_hdr, gfx2_hsize) != gfx2_hsize)
	{
		free(gfx_buf);
		free(gfx2_hdr);
		ms_stream_close(&gfx_stream);
		gfx_buf = 0;
		gfx2_hdr = 0;
		return 1;
	}

	gfx_ver = 2;
	return 2;
}

static type8 init_snd(type8* header)
{
	if (!(snd_buf = malloc(MAX_MUSIC_SIZE)))
	{
		ms_stream_close(&snd_stream);
		return 1;
	}

	snd_hsize = read_w(header + 4);
	if (!(snd_hdr = malloc(snd_hsize)))
	{
		free(snd_buf);
		ms_stream_close(&snd_stream);
		snd_buf = 0;
		return 1;
	}

	if (ms_stream_seek(&snd_stream, 6) != 0 ||
		ms_stream_read(&snd_stream, snd_hdr, snd_hsize) != snd_hsize)
	{
		free(snd_buf);
		free(snd_hdr);
		ms_stream_close(&snd_stream);
		snd_buf = 0;
		snd_hdr = 0;
		return 1;
	}

	return 2;
}

/* Takes over the sound file (see ms_init_streams()), and reads its header
   if it is one. */
void media_open_snd(struct ms_stream *snd)
{
	type8 header2[8];

	if (!ms_stream_is_open(snd))
		return;
	snd_stream = *snd;
	memset(snd, 0, sizeof(*snd));
	if (ms_stream_read(&snd_stream, header2, 8) != 8)
		ms_stream_close(&snd_stream);
	else if (read_l(header2) == 0x4D615364) /* MaSd */
	{
		init_snd(header2);
#ifdef LOGSND
		out2("Sound file loaded.\n");
#endif
	}
}

/* Takes over the graphics file (see ms_init_streams()), and reads its
   header if it is one of the kind the game uses. Returns 2 if the game has
   pictures, otherwise 1. */
type8 media_open_gfx(struct ms_stream *gfx)
{
	type8 header2[8];

	if (!ms_stream_is_open(gfx))
		return 1;
	gfx_stream = *gfx;
	memset(gfx, 0, sizeof(*gfx));
	if (ms_stream_read(&gfx_stream, header2, 8) != 8)
	{
		ms_stream_close(&gfx_stream);
		return 1;
	}

	if (!ms_is_magwin() && read_l(header2) == 0x4D615069) /* MaPi */
		return init_gfx1(header2);
	else if (ms_is_magwin() && read_l(header2) == 0x4D615032) /* MaP2 */
		return init_gfx2(header2);
	ms_stream_close(&gfx_stream);
	return 1;
}

type8 media_have_pictures(void)
{
	return (type8)(gfx_buf != 0);
}

/* Frees the pictures and music of the game (see ms_freemem()). */
void media_free(void)
{
	if (gfx_data)
		free(gfx_data);
	if (gfx_buf)
		free(gfx_buf);
	if (gfx2_hdr)
		free(gfx2_hdr);
	if (gfx2_buf)
		free(gfx2_buf);
	ms_stream_close(&gfx_stream);
	gfx_data = gfx_buf = gfx2_hdr = gfx2_buf = 0;
	free(line_palettes);
	line_palettes = 0;
	line_palettes_valid = 0;
	gfx1_size = 0;
	gfx2_name = 0;
	gfx_ver = 0;
	gfxtable = table_dist = 0;
	pos_table_size = 0;
	command_index = 0;
	anim_repeat = 0;
	pos_table_index = -1;
	pos_table_max = -1;
	if (snd_hdr)
		free(snd_hdr);
	if (snd_buf)
		free(snd_buf);
	snd_hdr = 0;
	snd_hsize = 0;
	snd_buf = 0;
	ms_stream_close(&snd_stream);
}

static type8 is_blank(type16 line, type16 width)
{
	type32s i;

	for (i = line * width; i < (line + 1) * width; i++)
		if (gfx_buf[i])
			return 0;
	return 1;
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

   Returns a pointer into gfx_buf containing the decompressed pixel data,
   offset past any leading blank scanlines. Returns 0 on failure.

   The picture's binary layout (at the offset found in gfx_data):
     +0x02: left edge       +0x04: right edge (width = right - left)
     +0x06: height
     +0x1C: 16-word palette (32 bytes)
     +0x3C: Huffman tree size (number of interior nodes)
     +0x42: Huffman decode table (tablesize * 2 bytes)
     After table: compressed bitstream data

   A picture may end with a palette for each of its lines, as height times
   16 words, followed by the four bytes "LPal". It is then drawn with those
   in place of the one at 0x1C; see ms_line_palettes(). */
type8 *ms_extract1(type8 pic, type16 * w, type16 * h, type16 * pal)
{
	type8 *tree, *bitstream, *pic_buffer;
	type8 bit_position, color_index, tree_node, leaf_value;
	type16 tree_root, remaining_runs;
	type32 pixel_index, byte_offset, datasize, pixel_count, pic_offset;
	type32 pic_end, i;

	/* Look up this picture's offset in the graphics data index table, and
	   where it ends: at the next one's, or at the end of the file */
	pic_offset = read_l(gfx_data + 4 * pic);
	pic_end = pic + 1 < 32 ? read_l(gfx_data + 4 * (pic + 1)) : 0;
	if (pic_end <= pic_offset || pic_end > gfx1_size)
		pic_end = gfx1_size;
	/* The whole graphics file is in memory: point into it.
	   The -8 accounts for the 8-byte "MaPi" file header. */
	pic_buffer = gfx_data + pic_offset - 8;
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
	bitstream = tree + tree_root * 2 + 2;
	pixel_count = h[0] * w[0];

	if (pixel_count > MAX_PICTURE_SIZE)
	{
		return 0;
	}

	/* Decode the Huffman/RLE bitstream into palette-indexed pixels.
	   Walk the Huffman tree bit by bit: a 1-bit follows the left child
	   (tree[2*node]), a 0-bit follows the right child
	   (tree[2*node+1]). Leaf nodes have bit 7 set (>= 0x80).
	   Leaf values >= 0x10 encode a run length (repeat current color),
	   values < 0x10 set a new color index with an implicit count of 1. */
	remaining_runs = 0;
	color_index = 0;
	bit_position = 7;
	byte_offset = 0;

	for (pixel_index = 0; pixel_index < pixel_count; pixel_index++, remaining_runs--)
	{
		if (!remaining_runs)
		{
			tree_node = (type8)tree_root;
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
		gfx_buf[pixel_index] = color_index;
	}

	/* Delta decode: XOR each pixel with the one directly above it.
	   The first scanline is stored literally. */
	for (pixel_index = w[0]; pixel_index < pixel_count; pixel_index++)
		gfx_buf[pixel_index] ^= gfx_buf[pixel_index - w[0]];

	/* Palettes for the lines, at the end */
	if (datasize >= 0x42 + 32 * (type32)h[0] + 4 &&
		!memcmp(pic_buffer + datasize - 4, "LPal", 4))
	{
		type8 *from = pic_buffer + datasize - 4 - 32 * h[0];
		type16 *to = realloc(line_palettes, 32 * h[0]);

		if (to)
		{
			line_palettes = to;
			for (i = 0; i < 16 * (type32)h[0]; i++)
				line_palettes[i] = read_w(from + 2 * i);
			line_palettes_valid = 1;
		}
	}

	/* Trim blank (all-zero) scanlines from the bottom and top of the
	   image, adjusting the height and returning a pointer past any
	   leading blank rows. */
	for (; h[0] > 0 && is_blank((type16)(h[0] - 1), w[0]); h[0]--);
	for (i = 0; h[0] > 0 && is_blank((type16)i, w[0]); h[0]--, i++);
	line_palettes_top = (type16)i;
	return gfx_buf + i * w[0];
}

static type16s find_name_in_header(type8s * name)
{
	type16s header_pos = 0;
	type8s pic_name[8];
	type8 i;

	for (i = 0; i < 8; i++)
		pic_name[i] = 0;
	strncpy(pic_name,name,6);

	while (header_pos < gfx2_hsize)
	{
		type8s* hname = (type8s*)(gfx2_hdr + header_pos);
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
	{
		ms_fatal("picture too large");
		return;
	}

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

			gfx_buf[yw + x] = (type8)value;
		}
	}
}

type8 *ms_extract2(type8s * name, type16 * w, type16 * h, type16 * pal, type8 * is_anim)
{
	struct picture main_pic;
	type32 offset = 0, length = 0, i;
	type16s header_pos;
	type8* anim_data;
	type32 j;

	if (is_anim != 0)
		*is_anim = 0;
	gfx2_name = name;

	pos_table_size = 0;

	header_pos = find_name_in_header(name);
	if (header_pos < 0)
		return 0;

	offset = read_l(gfx2_hdr + header_pos + 8);
	length = read_l(gfx2_hdr + header_pos + 12);

	if (offset != 0)
	{
		if (gfx2_buf)
		{
			free(gfx2_buf);
			gfx2_buf = 0;
		}

		gfx2_buf = malloc(length);
		if (!gfx2_buf)
			return 0;

		if (ms_stream_seek(&gfx_stream, offset) != 0)
		{
			free(gfx2_buf);
			gfx2_buf = 0;
			return 0;
		}

		if (ms_stream_read(&gfx_stream, gfx2_buf, length) != length)
		{
			free(gfx2_buf);
			gfx2_buf = 0;
			return 0;
		}

		for (i = 0; i < 16; i++)
			pal[i] = read_w2(gfx2_buf + 4 + (2 * i));

		main_pic.data = gfx2_buf + 48;
		main_pic.data_size = read_l2(gfx2_buf + 38);
		main_pic.width = read_w2(gfx2_buf + 42);
		main_pic.height = read_w2(gfx2_buf + 44);
		main_pic.wbytes = (type16)(main_pic.data_size / main_pic.height);
		main_pic.plane_step = (type16)(main_pic.wbytes / 4);
		main_pic.mask = (type8*)0;
		extract_frame(&main_pic);

		*w = main_pic.width;
		*h = main_pic.height;

		/* Check for an animation */
		anim_data = gfx2_buf + 48 + main_pic.data_size;
		if ((anim_data[0] != 0xD0) || (anim_data[1] != 0x5E))
		{
			type8 *current;
			type16 frame_count;
			type16 value1, value2;

			if (is_anim != 0)
				*is_anim = 1;

			current = anim_data + 6;
			frame_count = read_w2(anim_data + 2);
			if (frame_count > MAX_ANIMS)
			{
				ms_fatal("animation frame array too short");
				return 0;
			}

			/* Loop through each animation frame */
			for (i = 0; i < frame_count; i++)
			{
				anim_frame_table[i].data = current + 10;
				anim_frame_table[i].data_size = read_l2(current);
				anim_frame_table[i].width = read_w2(current + 4);
				anim_frame_table[i].height = read_w2(current + 6);
				anim_frame_table[i].wbytes = (type16)(anim_frame_table[i].data_size / anim_frame_table[i].height);
				anim_frame_table[i].plane_step = (type16)(anim_frame_table[i].wbytes / 4);
				anim_frame_table[i].mask = (type8*)0;

				current += anim_frame_table[i].data_size + 12;
				value1 = read_w2(current - 2);
				value2 = read_w2(current);

				/* Get the mask */
				if ((value1 == anim_frame_table[i].width) && (value2 == anim_frame_table[i].height))
				{
					type16 skip;

					anim_frame_table[i].mask = (type8*)(current + 4);
					skip = read_w2(current + 2);
					current += skip + 6;
				}
			}

			/* Get the positioning tables */
			pos_table_size = read_w2(current - 2);
			if (pos_table_size > MAX_POSITIONS)
			{
				ms_fatal("animation position array too short");
				return 0;
			}

#ifdef LOGGFX_EXT
			out2("POSITION TABLE DUMP\n");
#endif
			for (i = 0; i < pos_table_size; i++)
			{
				pos_table_count[i] = read_w2(current + 2);
				current += 4;

				if (pos_table_count[i] > MAX_ANIMS)
				{
					ms_fatal("animation position array too short");
					return 0;
				}

				for (j = 0; j < pos_table_count[i]; j++)
				{
					pos_table[i][j].x = read_w2(current);
					pos_table[i][j].y = read_w2(current + 2);
					pos_table[i][j].number = read_w2(current + 4) - 1;
					current += 8;
#ifdef LOGGFX_EXT
					out2("Position entry: Table: %d  Entry: %d  X: %d Y: %d Frame: %d\n",
						i,j,pos_table[i][j].x,pos_table[i][j].y,pos_table[i][j].number);
#endif
				}
			}

			/* Get the command sequence table */
			command_table = current + 2;

			for (i = 0; i < MAX_POSITIONS; i++)
			{
				anim_table[i].flag = -1;
				anim_table[i].count = -1;
			}
			command_index = 0;
			anim_repeat = 0;
			pos_table_index = -1;
			pos_table_max = -1;
		}
		return gfx_buf;
	}
	return 0;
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

	if (gfx_ver != 2 || !gfx2_hdr)
		return 0;
	for (pos = 0; pos + 16 <= gfx2_hsize; pos += 16)
	{
		type32 offset = read_l(gfx2_hdr + pos + 8);
		type32 length = read_l(gfx2_hdr + pos + 12);
		type8 size[4];
		type16 width;

		if (offset == 0 || length < 48)
			continue;
		if (ms_stream_seek(&gfx_stream, offset + 42) != 0 ||
			ms_stream_read(&gfx_stream, size, 4) != 4)
			continue;
		width = read_w2(size);
		if (width == 0 || width > 1024 || read_w2(size + 2) == 0)
			continue;
		for (i = 0; i < 5; i++)
		{
			if (tolower(gfx2_hdr[pos + i]) != "bank"[i])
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
	if (gfx_buf && gfx_ver == 2 && pic < emu_game.mem_size)
		return (const char *)(emu_game.code + pic);
	return 0;
}

const type16 *ms_line_palettes(void)
{
	if (!line_palettes_valid)
		return 0;
	return line_palettes + 16 * line_palettes_top;
}

type8 *ms_extract(type32 pic, type16 * w, type16 * h, type16 * pal, type8 * is_anim)
{
	if (is_anim)
		*is_anim = 0;
	line_palettes_valid = 0;

	if (gfx_buf)
	{
		switch (gfx_ver)
		{
		case 1:
			return ms_extract1((type8)pic,w,h,pal);
		case 2:
			return ms_extract2((type8s*)(emu_game.code + pic),w,h,pal,is_anim);
		}
	}
	return 0;
}

type8 ms_animate(struct ms_position ** positions, type16 * count)
{
	type8 got_anim = 0;
	type16 i, j, ttable;

	if ((gfx_buf == 0) || (gfx2_buf == 0) || (gfx_ver != 2))
		return 0;
	if ((pos_table_size == 0) || (command_index < 0))
		return 0;

	*count = 0;
	*positions = (struct ms_position*)0;

	while (got_anim == 0)
	{
		if (pos_table_max >= 0)
		{
			if (pos_table_index < pos_table_max)
			{
				for (i = 0; i < pos_table_size; i++)
				{
					if (anim_table[i].flag > -1)
					{
						if (*count >= MAX_FRAMES)
						{
							ms_fatal("returned animation array too short");
							return 0;
						}

						pos_array[*count] = pos_table[i][anim_table[i].flag];
#ifdef LOGGFX_EXT
						out2("Adding frame %d to buffer\n",pos_array[*count].number);
#endif
						(*count)++;

						if (anim_table[i].flag < (pos_table_count[i]-1))
							anim_table[i].flag++;
						if (anim_table[i].count > 0)
							anim_table[i].count--;
						else
							anim_table[i].flag = -1;
					}
				}
				if (*count > 0)
				{
					*positions = pos_array;
					got_anim = 1;
				}
				pos_table_index++;
			}
		}

		if (got_anim == 0)
		{
			type8 command = command_table[command_index];
			command_index++;

			pos_table_max = -1;
			pos_table_index = -1;

			switch (command)
			{
			case 0x00:
				command_index = -1;
				return 0;
			case 0x01:
#ifdef LOGGFX_EXT
				out2("Load Frame Table: %d  Start at: %d  Count: %d\n",
					command_table[command_index],command_table[command_index+1],
					command_table[command_index+2]);
#endif
				ttable = command_table[command_index];
				command_index++;

				if (ttable-1 >= MAX_POSITIONS)
				{
					ms_fatal("animation table too short");
					return 0;
				}

				anim_table[ttable-1].flag = (type16s)(command_table[command_index]-1);
				command_index++;
				anim_table[ttable-1].count = (type16s)(command_table[command_index]-1);
				command_index++;

				/* Workaround for Wonderland "catter" animation */
				if (v4_id == 0)
				{
					if (strcmp(gfx2_name,"catter") == 0)
					{
						if (command_index == 96)
							anim_table[ttable-1].count = 9;
						if (command_index == 108)
							anim_table[ttable-1].flag = -1;
						if (command_index == 156)
							anim_table[ttable-1].flag = -1;
					}
				}
				break;
			case 0x02:
#ifdef LOGGFX_EXT
				out2("Animate: %d\n", command_table[command_index]);
#endif
				pos_table_max = command_table[command_index];
				pos_table_index = 0;
				command_index++;
				break;
			case 0x03:
#ifdef LOGGFX_EXT
				out2("Stop/Repeat Param: %d\n", command_table[command_index]);
				command_index = -1;
				return 0;
#else
				if (v4_id == 0)
				{
					command_index = -1;
					return 0;
				}
				else
				{
					command_index = 0;
					anim_repeat = 1;
					pos_table_index = -1;
					pos_table_max = -1;
					for (j = 0; j < MAX_POSITIONS; j++)
					{
						anim_table[j].flag = -1;
						anim_table[j].count = -1;
					}
				}
				break;
#endif
			case 0x04:
#ifdef LOGGFX_EXT
				out2("Unknown Command: %d Prop1: %d  Prop2: %d WARNING:not parsed\n", command,
					command_table[command_index],command_table[command_index+1]);
#endif
				command_index += 3;
				return 0;
			case 0x05:
				ttable = next_table;
				command_index++;

				anim_table[ttable-1].flag = 0;
				anim_table[ttable-1].count = command_table[command_index];

				pos_table_max = command_table[command_index];
				pos_table_index = 0;
				command_index++;
				command_index++;
				next_table++;
				break;
			default:
				ms_fatal("unknown animation command");
				command_index = -1;
				return 0;
			}
		}
	}
#ifdef LOGGFX_EXT
	out2("ms_animate() returning %d frames\n",*count);
#endif
	return got_anim;
}

type8 * ms_get_anim_frame(type16s number, type16 * width, type16 * height, type8 ** mask)
{
	if (number >= 0)
	{
		extract_frame(anim_frame_table + number);
		*width = anim_frame_table[number].width;
		*height = anim_frame_table[number].height;
		*mask = anim_frame_table[number].mask;
		return gfx_buf;
	}
	return 0;
}

type8 ms_anim_is_repeating(void)
{
	return anim_repeat;
}

static type16s find_name_in_sndheader(type8s * name)
{
	type16s header_pos = 0;

	while (header_pos < snd_hsize)
	{
		type8s* hname = (type8s*)(snd_hdr + header_pos);
		if (strcmp(hname,name) == 0)
			return header_pos;
		header_pos += 18;
	}
	return -1;
}

type8 *sound_extract(type8s * name, type32 * length, type16 * tempo)
{
	type32 offset = 0;
	type16s header_pos = -1;

	if (header_pos < 0)
		header_pos = find_name_in_sndheader(name);
	if (header_pos < 0)
		return 0;

	*tempo = read_w(snd_hdr + header_pos + 8);
	offset = read_l(snd_hdr + header_pos + 10);
	*length = read_l(snd_hdr + header_pos + 14);

	if (offset != 0)
	{
		if (!snd_buf)
			return 0;
		if (ms_stream_seek(&snd_stream, offset) != 0)
			return 0;
		if (*length > MAX_MUSIC_SIZE ||
			ms_stream_read(&snd_stream, snd_buf, *length) != *length)
			return 0;
		return snd_buf;
	}
	return 0;
}
