/*
 * emu_text.c -- the game's text: decoding strings and writing characters
 *
 * See emu.c for the authors and the licence.
 */

#include <ctype.h>

#include "emu_internal.h"

static type8 lastchar = 0;
static const type8s undo_ok[] = "\n[Previous turn undone.]";
static const type8s undo_fail[] = "\n[You can't \"undo\" what hasn't been done!]";

/* Forget the last character written, as for a new game. */
void char_out_reset(void)
{
	lastchar = 0;
}

/* [35c4] */

void char_out(type8 c)
{
	static type8 big = 0, period = 0, pipe = 0;

	if (c == 0xff)
	{
		big = 1;
		return;
	}
	c &= 0x7f;
	if (read_reg(REG_D3, SIZE_BYTE))
	{
		if (c == 0x5f || c == 0x40)
			c = 0x20;
		if (emu_game.version >= 4)
			item_name_char(c);
		if ((c >= 'a') && (c <= 'z'))
			c &= 0xdf;
		if (emu_game.version < 4)
			ms_statuschar(c);
		return;
	}
	if (c == 0x5e)
		c = 0x0a;
	if (c == 0x40)
	{
		if (read_reg(REG_D2, SIZE_BYTE))
			return;
		else
			c = 0x73;
	}
	if (emu_game.version < 3 && c == 0x7e)
	{
		lastchar = 0x7e;
		c = 0x0a;
	}
	if (((c > 0x40) && (c < 0x5b)) || ((c > 0x60) && (c < 0x7b)))
	{
		if (big)
		{
			c &= 0xdf;
			big = 0;
		}
		if (period)
			char_out(0x20);
	}
	period = 0;
	if (emu_game.version < 4)
	{
		if ((c == 0x2e) || (c == 0x3f) || (c == 0x21) || (c == 0x0a))
			big = 1;
		else if (c == 0x22)
			big = 0;
	}
	else
	{
		if ((c == 0x20) && (lastchar == 0x0a))
			return;
		if ((c == 0x2e) || (c == 0x3f) || (c == 0x21) || (c == 0x0a))
			big = 1;
		else if (c == 0x22)
			big = 0;
	}
	if (((c == 0x20) || (c == 0x0a)) && (c == lastchar))
		return;
	if (emu_game.version < 3)
	{
		if (pipe)
		{
			pipe = 0;
			return;
		}
		if (c == 0x7c)
		{
			pipe = 1;
			return;
		}
	}
	else
	{
		if (c == 0x7e)
		{
			c = 0x0a;
			if (lastchar != 0x0a)
				char_out(0x0a);
		}
	}
	lastchar = c;
	if (c == 0x5f)
		c = 0x20;
	if ((c == 0x2e) || (c == 0x2c) || (c == 0x3b) || (c == 0x3a) || (c == 0x21) || (c == 0x3f))
		period = 1;
	ms_putchar(c);
}


void write_string(void)
{
	static type32 offset_bak;
	static type8 mask_bak;
	type8 c, b, mask;
	type16 ptr;
	type32 offset;

	if (!emu_cpu.cflag)
	{
		/* new string */
		ptr = (type16)read_reg(REG_D0, SIZE_WORD);
		if (!ptr)
			offset = 0;
		else
		{
			offset = read_w(&emu_game.decode_table[0x100 + 2 * ptr]);
			if (read_w(&emu_game.decode_table[0x100]))
			{
				if (ptr >= read_w(&emu_game.decode_table[0x100]))
					offset += emu_game.string_size;
			}
		}
		mask = 1;
	}
	else
	{
		offset = offset_bak;
		mask = mask_bak;
	}
	do
	{
		c = 0;
		while (c < 0x80)
		{
			if (offset >= emu_game.string_size)
				b = emu_game.string2[offset - emu_game.string_size];
			else
			{
				if (offset >= MAX_STRING_SIZE)
					b = emu_game.string3[offset - MAX_STRING_SIZE];
				else
					b = emu_game.string[offset];
			}
			if (b & mask)
				c = emu_game.decode_table[0x80 + c];
			else
				c = emu_game.decode_table[c];
			mask <<= 1;
			if (!mask)
			{
				mask = 1;
				offset++;
			}
		}
		c &= 0x7f;
		if (c && ((c != 0x40) || (lastchar != 0x20)))
			char_out(c);
	}
	while (c && ((c != 0x40) || (lastchar != 0x20)));
	emu_cpu.cflag = c ? 0xff : 0;
	if (c)
	{
		if (emu_game.version == 5)
		{
			/* The Amiga and Atari ST interpreters read one more
			   character before they stop. */
			c = 0;
			while (c < 0x80)
			{
				if (offset >= emu_game.string_size)
					b = emu_game.string2[offset - emu_game.string_size];
				else if (offset >= MAX_STRING_SIZE)
					b = emu_game.string3[offset - MAX_STRING_SIZE];
				else
					b = emu_game.string[offset];
				c = emu_game.decode_table[(b & mask) ? 0x80 + c : c];
				mask <<= 1;
				if (!mask)
				{
					mask = 1;
					offset++;
				}
			}
		}
		offset_bak = offset;
		mask_bak = mask;
	}
}

/* Say whether an undo was done. */
void undo_report(type8 done)
{
	output_text(done ? undo_ok : undo_fail);
}

void output_number(type16 number)
{
	type16 tens = number / 10;

	if (tens > 0)
		ms_putchar('0'+tens);
	number -= (tens*10);
	ms_putchar('0'+number);
}

type16 output_text(const type8* text)
{
	type16 i;

	for (i = 0; text[i] != 0; i++)
		ms_putchar(text[i]);
	return i;
}
