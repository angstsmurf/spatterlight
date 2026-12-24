/*
 * emu_hints.c -- the hints of the Magnetic Windows games: reading the hint
 * file, and showing the hints as text where the front end has no other way.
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

#include "emu_internal.h"

#define MAX_HINTS 260
#define MAX_HCONTENTS 30000
#define NO_PARENT 0xffff

/* The kinds of block */
enum { HINT_FOLDER = 1, HINT_HINTS = 2 };

/* Read by magtest too. */
struct ms_hint* hints = 0;
static char *hint_contents = 0;
static const char no_hints[] = "[Hints are not available.]\n";

/* Reads a word of the hint file. Returns 0 at the end of the file. */
static int read_hint_word(struct ms_stream *hnt, type16 *value)
{
	type8 buf[2];

	if (stream_read(hnt, buf, 2) != 2)
		return 0;
	*value = read_w2(buf);
	return 1;
}

/* Reads a block: how many lines it has and its kind, the lines, for a
   folder the block that each opens, and the folder it is in. The text goes
   in hint_contents from *used on. Returns 0 if the block is damaged or
   there is no room for it. A folder's lines after the first MAX_HITEMS are
   dropped. */
static int read_hint_block(struct ms_stream *hnt, struct ms_hint *hint, type32 *used)
{
	type16 i, count, size, link;

	if (!read_hint_word(hnt, &count) || !read_hint_word(hnt, &hint->nodetype) ||
		(hint->nodetype != HINT_FOLDER && hint->nodetype != HINT_HINTS))
		return 0;
	LOG_HNT(("Type: %s\nElements: %d\n",
		hint->nodetype == HINT_FOLDER ? "Node" : "Leaf", count));
	hint->elcount = count;
	hint->content = hint_contents + *used;
	for (i = 0; i < count; i++)
	{
		char *line = hint_contents + *used;

		if (!read_hint_word(hnt, &size) || size == 0 || *used + size > MAX_HCONTENTS ||
			stream_read(hnt, line, size) != size)
			return 0;
		line[size - 1] = '\0';
		LOG_HNT(("%s\n", line));
		*used += size;
	}

	if (hint->nodetype == HINT_FOLDER)
	{
		LOG_HNT(("Jump to block:\n"));
		for (i = 0; i < count; i++)
		{
			if (!read_hint_word(hnt, &link))
				return 0;
			LOG_HNT(("%d\n", link));
			if (i < MAX_HITEMS)
				hint->links[i] = link;
		}
		if (count > MAX_HITEMS)
		{
			LOG_HNT(("Only the first %d are kept\n", MAX_HITEMS));
			hint->elcount = MAX_HITEMS;
		}
	}

	if (!read_hint_word(hnt, &hint->parent))
		return 0;
	LOG_HNT(("Parent: %d\n", hint->parent));
	return 1;
}

/* Whether the blocks read are a tree: the first has no parent, and what a
   folder opens has that folder as its parent. Showing the hints follows
   the links without looking for a way out of the array or round in it. */
static int hints_are_a_tree(type16 count)
{
	type16 i, j;

	if (hints[0].parent != NO_PARENT)
		return 0;
	for (i = 0; i < count; i++)
	{
		if (hints[i].nodetype != HINT_FOLDER)
			continue;
		for (j = 0; j < hints[i].elcount; j++)
		{
			if (hints[i].links[j] >= count || hints[hints[i].links[j]].parent != i)
				return 0;
		}
	}
	return 1;
}

/* Reads a MaHt hint file into hints[] and hint_contents. A damaged one
   gives no hints. */
void init_hints(struct ms_stream *hnt)
{
	type8 magic[4];
	type16 i, count;
	type32 used = 0;

	if (stream_read(hnt, magic, 4) != 4 || read_l(magic) != MS_FOURCC('M', 'a', 'H', 't'))
		return;

	hints = calloc(MAX_HINTS, sizeof(struct ms_hint));
	hint_contents = malloc(MAX_HCONTENTS);
	if (!hints || !hint_contents || !read_hint_word(hnt, &count) ||
		count == 0 || count > MAX_HINTS)
		goto fail;
	LOG_HNT(("Blocks: %d\n", count));
	for (i = 0; i < count; i++)
	{
		LOG_HNT(("\nBlock No. %d\n", i));
		if (!read_hint_block(hnt, &hints[i], &used))
			goto fail;
	}
	if (hints_are_a_tree(count))
		return;

fail:
	LOG_HNT(("The hint file is damaged, or too large\n"));
	hints_free();
}

/* Frees the hints (see ms_freemem()). */
void hints_free(void)
{
	free(hints);
	free(hint_contents);
	hints = 0;
	hint_contents = 0;
}

/* Writes a number below 100. */
static void output_number(type16 number)
{
	if (number >= 10)
		ms_putchar('0' + number / 10);
	ms_putchar('0' + number % 10);
}

/* What hint_input() returns when it isn't a number typed. */
enum
{
	INPUT_NEW_GAME = -1,	/* one has been loaded: abort the hints */
	INPUT_END = -2,
	INPUT_NEXT = -3,	/* the next hint */
	INPUT_PARENT = -4	/* the parent hint list */
};

static type16s hint_input(void)
{
	type8 c1, c2, c3;

	output_text(">>");
	ms_flush();

	do
	{
		c1 = ms_getchar(0);
	}
	while (c1 == '\n');
	if (c1 == 1)
		return INPUT_NEW_GAME;

	c2 = ms_getchar(0);
	if (c2 == 1)
		return INPUT_NEW_GAME;

	/* Get and discard any remaining characters */
	c3 = c2;
	while (c3 != '\n')
	{
		c3 = ms_getchar(0);
		if (c3 == 1)
			return INPUT_NEW_GAME;
	}
	ms_putchar('\n');

	if ((c1 >= '0') && (c1 <= '9'))
	{
		type16 number = c1 - '0';
		if ((c2 >= '0') && (c2 <= '9'))
		{
			number *= 10;
			number += c2 - '0';
		}
		return number;
	}

	if ((c1 >= 'A') && (c1 <= 'Z'))
		c1 = 'a' + (c1 - 'A');
	if ((c1 >= 'a') && (c1 <= 'z'))
	{
		switch (c1)
		{
		case 'e':
			return INPUT_END;
		case 'n':
			return INPUT_NEXT;
		case 'p':
			return INPUT_PARENT;
		}
	}
	return 0;
}

static type16 show_hints_text(struct ms_hint* hint_list, type16 index)
{
	type16 i = 0, j = 0;
	type16s input;
	struct ms_hint* hint = hint_list+index;

	while (1)
	{
		switch (hint->nodetype)
		{

		case HINT_FOLDER:
			output_text("Hint categories:\n");
			for (i = 0, j = 0; i < hint->elcount; i++)
			{
				output_number(i+1);
				output_text(". ");
				j += output_text(hint->content+j)+1;
				ms_putchar('\n');
			}
			output_text("Enter hint category number, ");
			if (hint->parent != NO_PARENT)
				output_text("P for the parent hint menu, ");
			output_text("or E to end hints.\n");

			input = hint_input();
			switch (input)
			{
			case INPUT_NEW_GAME: /* A new game is being loaded */
				return 1;
			case INPUT_END: /* End hints */
				return 1;
			case INPUT_PARENT: /* Show parent hint list */
				if (hint->parent != NO_PARENT)
					return 0;
			default:
				if ((input > 0) && (input <= hint->elcount))
				{
					if (show_hints_text(hint_list,hint->links[input-1]) == 1)
						return 1;
				}
				break;
			}
			break;

		case HINT_HINTS:
			if (i < hint->elcount)
			{
				output_number(i+1);
				output_text(". ");
				j += output_text(hint->content+j)+1;

				if (i == hint->elcount-1)
				{
					output_text("\nNo more hints.\n");
					return 0; /* Last hint */
				}
				else
				{
					output_text("\nEnter N for the next hint, ");
					output_text("P for the parent hint menu, ");
					output_text("or E to end hints.\n");
				}

				input = hint_input();
				switch (input)
				{
				case INPUT_NEW_GAME: /* A new game is being loaded */
					return 1;
				case INPUT_END: /* End hints */
					return 1;
				case INPUT_NEXT:
					i++;
					break;
				case INPUT_PARENT: /* Show parent hint list */
					return 0;
				}
			}
			else
				return 0;
			break;
		}
	}
	return 0;
}

/* The game's Help/Hints window: the front end shows the hints if it can,
   or they are shown as text. */
void hints_show(void)
{
	if (hints != 0)
	{
		if (ms_showhints(hints) == 0)
			show_hints_text(hints,0);
	}
	else
		output_text(no_hints);
}
