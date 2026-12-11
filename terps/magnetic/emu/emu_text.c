/*
 * emu_text.c -- the game's text: decoding strings and writing characters
 *
 * See emu.c for the authors and the licence.
 */

#include "emu_internal.h"

/* What char_out() and write_string() keep between calls. */
static struct
{
	type8 lastchar;	/* the last character written */
	type8 big;	/* the next letter is a capital */
	type8 period;	/* after punctuation, a letter gets a space first */
	type8 pipe;	/* before version 3, '|' drops the next character */
	type32 offset;	/* where an unfinished string goes on */
	type8 mask;
} text_state;

static const char undo_ok[] = "\n[Previous turn undone.]";
static const char undo_fail[] = "\n[You can't \"undo\" what hasn't been done!]";

/* Forget the last character written, as for a new game. */
void char_out_reset(void)
{
	text_state.lastchar = 0;
}

/* [35c4] */

void char_out(type8 c, int channel, int no_plural)
{
	if (c == 0xff)
	{
		text_state.big = 1;
		return;
	}
	c &= 0x7f;
	if (channel)
	{
		if (c == '_' || c == '@')
			c = ' ';
		if (emu_game.version >= 4)
			item_name_char(c);
		if ((c >= 'a') && (c <= 'z'))
			c &= 0xdf;
		if (emu_game.version < 4)
			ms_statuschar(c);
		return;
	}
	if (c == '^')
		c = '\n';
	if (c == '@')
	{
		if (no_plural)
			return;
		else
			c = 's';
	}
	if (emu_game.version < 3 && c == '~')
	{
		text_state.lastchar = '~';
		c = '\n';
	}
	if (((c >= 'A') && (c <= 'Z')) || ((c >= 'a') && (c <= 'z')))
	{
		if (text_state.big)
		{
			c &= 0xdf;
			text_state.big = 0;
		}
		if (text_state.period)
			char_out(' ', channel, no_plural);
	}
	text_state.period = 0;
	if (emu_game.version < 4)
	{
		if ((c == '.') || (c == '?') || (c == '!') || (c == '\n'))
			text_state.big = 1;
		else if (c == '"')
			text_state.big = 0;
	}
	else
	{
		if ((c == ' ') && (text_state.lastchar == '\n'))
			return;
		if ((c == '.') || (c == '?') || (c == '!') || (c == '\n'))
			text_state.big = 1;
		else if (c == '"')
			text_state.big = 0;
	}
	if (((c == ' ') || (c == '\n')) && (c == text_state.lastchar))
		return;
	if (emu_game.version < 3)
	{
		if (text_state.pipe)
		{
			text_state.pipe = 0;
			return;
		}
		if (c == '|')
		{
			text_state.pipe = 1;
			return;
		}
	}
	else
	{
		if (c == '~')
		{
			c = '\n';
			if (text_state.lastchar != '\n')
				char_out('\n', channel, no_plural);
		}
	}
	text_state.lastchar = c;
	if (c == '_')
		c = ' ';
	if ((c == '.') || (c == ',') || (c == ';') || (c == ':') || (c == '!') || (c == '?'))
		text_state.period = 1;
	ms_putchar(c);
}


void write_string(int channel, int no_plural)
{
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
		offset = text_state.offset;
		mask = text_state.mask;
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
		if (c && ((c != 0x40) || (text_state.lastchar != 0x20)))
			char_out(c, channel, no_plural);
	}
	while (c && ((c != 0x40) || (text_state.lastchar != 0x20)));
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
		text_state.offset = offset;
		text_state.mask = mask;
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

type16 output_text(const char *text)
{
	type16 i;

	for (i = 0; text[i] != 0; i++)
		ms_putchar((type8)text[i]);
	return i;
}
