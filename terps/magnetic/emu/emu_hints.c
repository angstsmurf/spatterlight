/*
 * emu_hints.c -- the hints of the Magnetic Windows games: reading the hint
 * file, and showing the hints as text where the front end has no other way.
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

#include "emu_internal.h"

#define MAX_HINTS 260
#define MAX_HCONTENTS 30000

/* Read by magtest too. */
struct ms_hint* hints = 0;
static type8* hint_contents = 0;
static const type8s no_hints[] = "[Hints are not available.]\n";

/* Reads a MaHt hint file into hints[] and hint_contents. */
void init_hints(struct ms_stream *hnt)
{
	type8 header3[4], buf[8];
	type16 i, j, blkcnt, elcnt, ntype, elsize, conidx;

	if (ms_stream_read(hnt, header3, 4) != 4 || read_l(header3) != 0x4D614874)
		return;

	/* Allocate memory for hints */
	hints = malloc(MAX_HINTS * sizeof(struct ms_hint));
	hint_contents = malloc(MAX_HCONTENTS);
	if ((hints == 0) || (hint_contents == 0))
	{
		if (hints)
			free(hints);
		if (hint_contents)
			free(hint_contents);
		hints = 0;
		hint_contents = 0;
		return;
	}

	/* Read number of blocks */
	ms_stream_read(hnt, buf, 2);
	blkcnt = read_w2(buf);
#ifdef LOGHNT
	out2("Blocks: %d\n",blkcnt);
#endif
	conidx = 0;
	for (i = 0; i < blkcnt && i < MAX_HINTS; i++)
	{
#ifdef LOGHNT
		out2("\nBlock No. %d\n",i);
#endif
		/* Read number of elements */
		ms_stream_read(hnt, buf, 2);
		elcnt = read_w2(buf);
#ifdef LOGHNT
		out2("Elements: %d\n",elcnt);
#endif
		hints[i].elcount = elcnt;

		/* Read node type */
		ms_stream_read(hnt, buf, 2);
		ntype = read_w2(buf);
#ifdef LOGHNT
		if (ntype == 1)
			out2("Type: Node\n");
		else
			out2("Type: Leaf\n");
#endif
		hints[i].nodetype = ntype;
		hints[i].content = hint_contents+conidx;
#ifdef LOGHNT
		out2("Elements:\n");
#endif
		for (j = 0; j < elcnt; j++)
		{
			ms_stream_read(hnt, buf, 2);
			elsize = read_w2(buf);
			if (elsize == 0 || (type32)conidx + elsize > MAX_HCONTENTS)
			{
				/* Corrupt or oversized hint data: drop the hints. */
				free(hints);
				free(hint_contents);
				hints = 0;
				hint_contents = 0;
				return;
			}
			ms_stream_read(hnt, hint_contents+conidx, elsize);
			hint_contents[conidx+elsize-1] = '\0';
#ifdef LOGHNT
			out2("%s\n",hint_contents+conidx);
#endif
			conidx += elsize;
		}

		/* Do we need a jump table? */
		if (ntype == 1)
		{
#ifdef LOGHNT
			out2("Jump to block:\n");
#endif
			for (j = 0; j < elcnt; j++)
			{
				ms_stream_read(hnt, buf, 2);
				if (j < MAX_HITEMS)
					hints[i].links[j] = read_w2(buf);
#ifdef LOGHNT
				out2("%d\n",hints[i].links[j]);
#endif
			}
		}

		/* Read the parent block */
		ms_stream_read(hnt, buf, 2);
		hints[i].parent = read_w2(buf);
#ifdef LOGHNT
		out2("Parent: %d\n",hints[i].parent);
#endif
	}
}

/* Frees the hints (see ms_freemem()). */
void hints_free(void)
{
	if (hints)
		free(hints);
	if (hint_contents)
		free(hint_contents);
	hints = 0;
	hint_contents = 0;
}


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
		return -1; /* New game loaded, abort hints */

	c2 = ms_getchar(0);
	if (c2 == 1)
		return -1;

	/* Get and discard any remaining characters */
	c3 = c2;
	while (c3 != '\n')
	{
		c3 = ms_getchar(0);
		if (c3 == 1)
			return -1;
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
			return -2; /* End hints */
		case 'n':
			return -3; /* Next hint */
		case 'p':
			return -4; /* Show parent hint list */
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

		case 1: /* folders */
			output_text("Hint categories:\n");
			for (i = 0, j = 0; i < hint->elcount; i++)
			{
				output_number(i+1);
				output_text(". ");
				j += output_text(hint->content+j)+1;
				ms_putchar('\n');
			}
			output_text("Enter hint category number, ");
			if (hint->parent != 0xffff)
				output_text("P for the parent hint menu, ");
			output_text("or E to end hints.\n");

			input = hint_input();
			switch (input)
			{
			case -1: /* A new game is being loaded */
				return 1;
			case -2: /* End hints */
				return 1;
			case -4: /* Show parent hint list */
				if (hint->parent != 0xffff)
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

		case 2: /* hints */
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
				case -1: /* A new game is being loaded */
					return 1;
				case -2: /* End hints */
					return 1;
				case -3:
					i++;
					break;
				case -4: /* Show parent hint list */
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
