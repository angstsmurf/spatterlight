/*
 * amiga_title.c -- the title pictures and title music of the Amiga
 * releases that loader_68k.c loads.
 */

#include <stdlib.h>
#include <string.h>

#include "amiga_disk.h"
#include "amiga_music.h"
#include "loader_internal.h"
#include "loader_68k.h"

/* The Amiga's titles
 *
 * The program the Amiga starts first (j1, c1, f1, the Guild's guild1, the
 * Pawn's Pawn16) shows a title while it loads the game: a picture of its
 * own (j2, c14, f2, guild2, Pawn26), named in the program after "Nu".
 * It is in hold-and-modify (HAM), six planes, interlaced, of lines 240
 * pixels wide (Fish!'s 320), each row of the file the six planes of a
 * line in turn. The Guild and the Pawn read the first 10 bytes of each
 * plane's row over by the next 30, so their left 80 pixels go unshown.
 *
 * Each line has a palette of its own, set by the copper: two lists in the
 * program, one for the even rows and one for the odd, each a WAIT for a
 * line of the display and then COLOR00 to COLOR15. A HAM pixel is one of
 * those colours, or the pixel to its left with its red, green or blue
 * changed; a line starts from its COLOR00.
 *
 * Where the lists and the rest are is read from the code that sets them
 * up, found by the LEA of the picture's name, since the cracked copies
 * have it in other places: 24 moves of plane pointers into the lists
 * (move.w d7,d16(a6)), the last into each list 0x12 bytes past its start
 * counted from the program's first hunk, at 0x1C in its file; the count
 * of rows less one (move.w #n,d6); and the bytes of a plane's row
 * (moveq #n,d1, then moveq #5,d7). The display starts at the line in the
 * DIWSTRT that the first list sets and ends at line 256, which leaves out
 * the last rows of some pictures. */

#define TITLE_DISPLAY_LINES 256

/* Finds the code that shows the title named name in the program front.
   Returns 0 if it isn't there. */
static int find_title_code(const type8 *front, type32 length,
	const char *name, type32 list[2], type32 *rows, type32 *row_bytes)
{
	size_t name_length = strlen(name);
	type32 at, name_at = 0, code, end, moves[24];
	type32 move_count = 0, found_rows = 0, found_bytes = 0;

	if (length < name_length + 3)
		return 0;
	for (at = 2; at + name_length < length && !name_at; at++)
		if (front[at - 2] == 'N' && front[at - 1] == 'u' &&
			!front[at + name_length] && ms_same_name(front + at, name_length, name, name_length))
			name_at = at;
	if (!name_at)
		return 0;
	for (code = 0; code + 4 <= length; code += 2)
		if (be16(front + code) == 0x41FA &&
			code + 2 + (type32)(int)(short)be16(front + code + 2) == name_at)
			break;
	if (code + 4 > length)
		return 0;
	end = code + 0x120 < length ? code + 0x120 : length;
	for (at = code; at + 4 <= end; at += 2)
	{
		type32 op = be16(front + at);

		if (op == 0x3D47 && move_count < 24)
			moves[move_count++] = be16(front + at + 2);
		else if (op == 0x3C3C && !found_rows)
			found_rows = be16(front + at + 2) + 1;
		else if ((op & 0xFF00) == 0x7200 && be16(front + at + 2) == 0x7E05 &&
			!found_bytes)
			found_bytes = op & 0xFF;
	}
	if (move_count < 24 || !found_rows || !found_bytes)
		return 0;
	list[0] = moves[23] + 0x1C - 0x12;
	list[1] = moves[11] + 0x1C - 0x12;
	*rows = found_rows;
	*row_bytes = found_bytes;
	return list[0] < length && list[1] < length;
}

/* Walks a copper list from at, filling in the 16 colours of each line of
   the display, 0x0RGB, until the list ends or goes back up the display. */
static void title_copper(const type8 *front, type32 length, type32 at,
	type16 palettes[TITLE_DISPLAY_LINES][16])
{
	type16 colours[16] = {0};
	char set[TITLE_DISPLAY_LINES] = {0};
	int line = -1, wait;

	for (; at + 4 <= length; at += 4)
	{
		type32 reg = be16(front + at), value = be16(front + at + 2);

		if (reg == 0xFFFF && value == 0xFFFE)
			break;
		if (reg & 1)
		{
			wait = reg >> 8;
			if (wait < line)
				break;
			if (line >= 0)
			{
				memcpy(palettes[line], colours, sizeof(colours));
				set[line] = 1;
			}
			line = wait;
		}
		else if (reg >= 0x180 && reg <= 0x19E)
			colours[(reg - 0x180) / 2] = value & 0xFFF;
	}
	if (line >= 0)
	{
		memcpy(palettes[line], colours, sizeof(colours));
		set[line] = 1;
	}
	/* A line without a WAIT of its own keeps the colours above it. */
	for (line = 1; line < TITLE_DISPLAY_LINES; line++)
		if (!set[line])
			memcpy(palettes[line], palettes[line - 1], sizeof(colours));
}

/* Shows the Amiga's title in 0x00RRGGBB pixels, from the program front
   and the picture. Returns 0 if it can't. */
unsigned int *amiga_ham_title(const type8 *front, type32 front_length,
	const type8 *picture, type32 picture_length, const struct amiga_title *t,
	type16 *width, type16 *height)
{
	const char *name = strrchr(t->picture, '/');
	type16 (*palettes)[TITLE_DISPLAY_LINES][16];
	type32 list[2], rows, row_bytes, stride, at, x, y;
	unsigned int *rgb;
	int top = -1;

	if (!find_title_code(front, front_length, name ? name + 1 : t->picture,
		list, &rows, &row_bytes))
		return 0;
	for (at = list[1]; at + 4 <= front_length && at < list[1] + 200; at += 4)
		if (be16(front + at) == 0x8E)
		{
			top = be16(front + at + 2) >> 8;
			break;
		}
	if (top < 0 || top >= TITLE_DISPLAY_LINES)
		return 0;
	stride = 6 * (row_bytes + t->skip);
	if (rows > picture_length / stride)
		rows = picture_length / stride;
	if (rows > 2 * (type32)(TITLE_DISPLAY_LINES - top))
		rows = 2 * (TITLE_DISPLAY_LINES - top);
	if (!rows || !(palettes = calloc(2, sizeof(*palettes))))
		return 0;
	if (!(rgb = malloc(row_bytes * 8 * rows * sizeof(*rgb))))
	{
		free(palettes);
		return 0;
	}
	title_copper(front, front_length, list[0], palettes[0]);
	title_copper(front, front_length, list[1], palettes[1]);

	for (y = 0; y < rows; y++)
	{
		const type16 *colours = palettes[y & 1][top + y / 2];
		const type8 *row = picture + y * stride + t->skip;
		unsigned int *out = rgb + y * row_bytes * 8;
		type16 colour = colours[0];

		for (x = 0; x < row_bytes * 8; x++)
		{
			unsigned int pixel = 0, plane;

			for (plane = 0; plane < 6; plane++)
				if (row[plane * (row_bytes + t->skip) + x / 8] & (0x80 >> (x % 8)))
					pixel |= 1 << plane;
			switch (pixel >> 4)
			{
			case 0: colour = colours[pixel & 15]; break;
			case 1: colour = (colour & 0xFF0) | (pixel & 15); break;
			case 2: colour = (colour & 0x0FF) | ((pixel & 15) << 8); break;
			default: colour = (colour & 0xF0F) | ((pixel & 15) << 4); break;
			}
			out[x] = ((colour >> 8 & 15) * 0x11) << 16 |
				((colour >> 4 & 15) * 0x11) << 8 | (colour & 15) * 0x11;
		}
	}
	free(palettes);
	*width = (type16)(row_bytes * 8);
	*height = (type16)rows;
	return rgb;
}

type8 *ms_title_music(const struct ms_title_tune *tune, type32 *length,
	type32 *repeat)
{
	char folder[32];
	const char *name = tune->program, *slash;
	type8 *front, *music;
	type32 front_length;

	*length = *repeat = 0;
	if (!tune->disk || !name)
		return 0;
	front = amiga_disk_read(tune->disk, tune->disk_size, name,
		&front_length);
	/* A cracked disk may have the drawer's files in its root. */
	slash = strrchr(name, '/');
	if (!front && slash)
		front = amiga_disk_read(tune->disk, tune->disk_size,
			slash + 1, &front_length);
	if (!front)
		return 0;
	folder[0] = 0;
	if (slash && (size_t)(slash - name) < sizeof(folder))
	{
		memcpy(folder, name, (size_t)(slash - name));
		folder[slash - name] = 0;
	}
	music = amiga_title_music(tune->disk, tune->disk_size, folder,
		front, front_length, length, repeat);
	free(front);
	return music;
}
