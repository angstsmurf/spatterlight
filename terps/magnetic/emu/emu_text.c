/*
 * emu_text.c -- the game's text: decoding strings and writing characters
 *
 * See emu.c for the authors and the licence.
 */

#include "emu_internal.h"

/* What char_out() and write_string() keep between calls. */
struct text_state
{
	type8 lastchar;	/* the last character written */
	type8 big;	/* the next letter is a capital */
	type8 period;	/* after punctuation, a letter gets a space first */
	type8 space;	/* the last thing written was a space inside a line */
	type8 joined;	/* the last thing written was a full stop, moved left
			   over such a space */
	type8 pipe;	/* before version 3, '|' drops the next character */
	type32 offset;	/* where an unfinished string goes on */
	type8 mask;
};
static struct text_state text_state;

static const char undo_ok[] = "\n[Previous turn undone.]";
static const char undo_fail[] = "\n[You can't \"undo\" what hasn't been done!]";

/* Forget everything about the text written so far, as for a new game. */
void char_out_reset(void)
{
	static const struct text_state no_text;

	text_state = no_text;
}

/* A character for the status line, or in later games for the name of
   an item, in capitals. */
static void status_char_out(type8 c)
{
	if (c == '_' || c == '@')
		c = ' ';
	if (emu_game.version >= 4)
		item_name_char(c);
	if ((c >= 'a') && (c <= 'z'))
		c &= 0xdf;
	if (emu_game.version < 4)
		ms_statuschar(c);
}

/* Writes a character of the story. The games leave a space before some
   punctuation ("Here comes Bertie Bream , clearly ready"), which is taken
   back here. An ellipsis or a number like .5 keeps its space, which shows
   only at the character after the full stop: then the space is put back.
   The space is in the games' strings (" ,clearly ready"). The Atari ST
   releases of Fish! and Jinxter print the same lines without it. */
static void story_char_out(type8 c, type8 before)
{
	type8 joined = 0;

	if (text_state.space && (c == ',' || c == ';' || c == '.' || c == '!'))
	{
		ms_putchar('\b');
		joined = c == '.';
	}
	else if (text_state.joined && (c == '.' || (c >= '0' && c <= '9')))
	{
		ms_putchar('\b');
		ms_putchar(' ');
		ms_putchar('.');
	}
	text_state.joined = joined;
	/* The dots of ". . ." stay apart. */
	text_state.space = c == ' ' && before != '\n' && before != '.';
	ms_putchar(c);
}

/* [35c4] */

void char_out(type8 c, int channel, int no_plural)
{
	type8 before;

	if (c == 0xff)
	{
		text_state.big = 1;
		return;
	}
	c &= 0x7f;
	if (channel)
	{
		status_char_out(c);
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
	/* Later games drop a space at the start of a line. */
	if (emu_game.version >= 4 && c == ' ' && text_state.lastchar == '\n')
		return;
	if ((c == '.') || (c == '?') || (c == '!') || (c == '\n'))
		text_state.big = 1;
	else if (c == '"')
		text_state.big = 0;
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
	before = text_state.lastchar;
	text_state.lastchar = c;
	if (c == '_')
		c = ' ';
	if ((c == '.') || (c == ',') || (c == ';') || (c == ':') || (c == '!') || (c == '?'))
		text_state.period = 1;
	story_char_out(c, before);
}


/* Decodes the character at offset and bit mask in the strings, moving on
   past it. The decoding table is a tree of 7-bit nodes: a set bit takes
   the second half; a node of 0x80 or more is a character. */
static type8 decode_char(type32 *offset, type8 *mask)
{
	type8 c = 0;

	while (c < 0x80)
	{
		type8 b = emu_game.strings[*offset];

		c = emu_game.decode_table[(b & *mask) ? 0x80 + c : c];
		*mask <<= 1;
		if (!*mask)
		{
			*mask = 1;
			(*offset)++;
		}
	}
	return c & 0x7f;
}

void write_string(int channel, int no_plural)
{
	type8 c, mask;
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
		c = decode_char(&offset, &mask);
		if (c && ((c != 0x40) || (text_state.lastchar != 0x20)))
			char_out(c, channel, no_plural);
	}
	while (c && ((c != 0x40) || (text_state.lastchar != 0x20)));
	emu_cpu.cflag = c ? 0xff : 0;
	if (c)
	{
		/* The Amiga and Atari ST interpreters read one more character
		   before they stop. */
		if (emu_game.version == 5)
			decode_char(&offset, &mask);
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

	text_state.space = text_state.joined = 0;
	if (tens > 0)
		ms_putchar('0'+tens);
	number -= (tens*10);
	ms_putchar('0'+number);
}

type16 output_text(const char *text)
{
	type16 i;

	text_state.space = text_state.joined = 0;
	for (i = 0; text[i] != 0; i++)
		ms_putchar((type8)text[i]);
	return i;
}
