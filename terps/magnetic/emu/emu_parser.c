/*
 * emu_parser.c -- the game's calls to the interpreter (line A), the
 * dictionary lookup and the command packets of Magnetic Windows games
 *
 * See emu.c for the authors and the licence.
 */

#include "emu_internal.h"

static const char not_supported[] = "[This function is not supported.]\n";

/* The dictionary byte at addr: in the dictionary the loader kept apart
   from the code, or else in the code. */
static type8 *dict_at(type32 addr)
{
	if (!emu_game.dict)
		return effective(addr);
	if (addr >= emu_game.dict_length)
		ms_fatal("Outside the dictionary");
	return &emu_game.dict[addr];
}

/* [30e4] in Jinxter, ~540 lines of 6510 spaghetti-code */
/* The mother of all bugs, but hey - no gotos used :-) */

/* The registers dict_lookup works on:
     A6  input_pos     the next character of the input
     A5  word_start    the start of the input word being looked up (on
                       entry, the dictionary table: dtab)
     A2  out_pos       where the next match goes (4 bytes each)
     D1  adj_invalid   set when an adjective doesn't fit the object
     D0  apostrophe    0x200 + the letter after an apostrophe, or 0 */
#define input_pos() read_reg(REG_A6, SIZE_WORD)
#define set_input_pos(v) write_reg(REG_A6, SIZE_WORD, v)
#define word_start() read_reg(REG_A5, SIZE_WORD)
#define set_word_start(v) write_reg(REG_A5, SIZE_WORD, v)
#define out_pos() read_reg(REG_A2, SIZE_WORD)
#define set_out_pos(v) write_reg(REG_A2, SIZE_WORD, v)
#define adj_invalid() read_reg(REG_D1, SIZE_BYTE)
#define set_adj_invalid(v) write_reg(REG_D1, SIZE_BYTE, v)
#define set_apostrophe(v) write_reg(REG_D0, SIZE_WORD, v)

/* The first pass: every word of the dictionary from A3 that matches the
   input word at A5, written at A2 as flag, bank and word number (4 bytes
   each), ending with 0xffff.  Returns the longest match's length. */
static type8 dict_match_words(void)
{
	type16 doff, bank, word;
	type8 c, c2, c3, flag, matchlen, longest;
	type8 restart_word = 0, accept = 0;

	doff = (type16)read_reg(REG_A3, SIZE_WORD);	/* lookup offset <L1C> */
	bank = (type16)read_reg(REG_D6, SIZE_BYTE);	/* l2d */
	flag = 0;		/* l2c */
	word = 0;		/* l26 */
	matchlen = 0;		/* l2e */
	longest = 0;		/* 30e2 */
	set_apostrophe(0);	/* apostroph */

	while ((c = dict_at(doff)[0]) != DICT_NO_WORD)
	{
		if (c >= 0x80)
		{
			if (c == DICT_SECTION_END)
			{
				flag = matchlen = 0;
				word = 0;
				set_input_pos(word_start());
				bank++;
				doff++;
				continue;
			}
			c3 = c;
			c &= 0x5f;
			c2 = effective(input_pos())[0] & 0x5f;
			if (c2 == c)
			{
				set_input_pos(input_pos() + 1);
				c = effective(input_pos())[0];
				if ((!c) || (c == 0x20) || (c == 0x27) || (!emu_game.version && (matchlen > 6)))
				{
					if (c == 0x27)
					{
						set_input_pos(input_pos() + 1);
						set_apostrophe(0x200 + effective(input_pos())[0]);
					}
					if ((emu_game.version < 4) || (c3 != 0xa0))
						accept = 1;
				}
				else
					restart_word = 1;
			}
			else if (!emu_game.version && matchlen > 6 && !c2)
				accept = 1;
			else
				restart_word = 1;
		}
		else
		{
			c &= 0x5f;
			c2 = effective(input_pos())[0] & 0x5f;
			if ((c2 == c && c) || (emu_game.version && !c2 && (c == 0x5f)))
			{
				if (emu_game.version && !c2 && (c == 0x5f))
					flag = 0x80;
				matchlen++;
				set_input_pos(input_pos() + 1);
				doff++;
			}
			else if (!emu_game.version && matchlen > 6 && !c2)
				accept = 1;
			else
				restart_word = 1;
		}
		if (accept)
		{
			effective(out_pos())[0] = (emu_game.version) ? flag : 0;
			effective(out_pos())[1] = (type8)bank;
			write_w(effective(out_pos() + 2), word);
			set_out_pos(out_pos() + 4);
			if (matchlen >= longest)
				longest = matchlen;
			restart_word = 1;
			accept = 0;
		}
		if (restart_word)
		{
			set_input_pos(word_start());
			flag = matchlen = 0;
			word++;
			while (dict_at(doff++)[0] < 0x80);
			restart_word = 0;
		}
	}
	write_w(effective(out_pos()), 0xffff);
	return longest;
}

/* Version 1 on: replace each match in bank 0x0b, a synonym, by the bank
   and word its entry in the table at dtab gives. */
static void dict_resolve_synonyms(type16 output, type16 dtab)
{
	type16 tmp16;
	type8 c;

	while ((c = effective(output)[1]) != 0xff)
	{
		if (c == 0x0b)
		{
			tmp16 = read_w(dict_at(dtab + read_w(effective(output + 2)) * 2));
			effective(output)[1] = tmp16 & 0x1f;
			write_w(effective(output + 2), (type16)(tmp16 >> 5));
		}
		output += 4;
	}
}

/* Keep the matches at output whose object (bank 6) takes the adjectives
   given at A1, from the lists at A0; A2 ends up past the last kept.
   Returns the matches' flags or'ed together. */
static type8 dict_filter_adjectives(type16 output)
{
	type16 word, output2, tmp16, i, obj_adj, adjlist, adjlist_bak, bank;
	type8 c, c2, flag, flag2;

/* l22 = output2,     l1e = adjlist, l20 = obj_adj, l26 = word, l2f = c2 */
/* l1c = adjlist_bak, 333C = i,      l2d = bank,    l2c = flag, l30e3 = flag2 */

	adjlist = (type16)read_reg(REG_A0, SIZE_WORD);	/* adjlist <L1E> */
	write_reg(REG_D1, SIZE_WORD, 0);	/* D1.W=0  [32B5] */
	flag2 = 0;
	output2 = output;
	while ((bank = effective(output2)[1]) != 0xff)
	{
		obj_adj = (type16)read_reg(REG_A1, SIZE_WORD);	/* A1.W - obj_adj, ie. adjs for this word */
		set_adj_invalid(0);	/* D1.B=0 */
		flag = effective(output2)[0];	/* flag */
		word = read_w(effective(output2 + 2));	/* wordnumber */
		output2 += 4;	/* next match */
		if ((read_w(effective(obj_adj))) && (bank == 6))
		{
			/* Any adjectives? */
			if ((i = word) != 0)
			{
				/* Find list of valid adjs */
				do
				{
					while (effective(adjlist++)[0]);
				}
				while (--i > 0);
			}
			adjlist_bak = adjlist;
			do
			{
				adjlist = adjlist_bak;
				c2 = effective(obj_adj)[1];	/* given adjective */
				if ((tmp16 = read_w(effective(obj_adj))) != 0)
				{
					obj_adj += 2;
					while ((c = effective(adjlist++)[0]) && (c - 3 != c2));
					if (c - 3 != c2)
						set_adj_invalid(1);	/* invalid adjective */
				}
			}
			while (tmp16 && !adj_invalid());
			adjlist = (type16)read_reg(REG_A0, SIZE_WORD);
		}
		if (!adj_invalid())
		{
			/* invalid_flag */
			flag2 |= flag;
			effective(output)[0] = flag2;
			effective(output)[1] = (type8)bank;
			write_w(effective(output + 2), word);
			output += 4;
		}
	}
	set_out_pos(output);
	return flag2;
}

/* A0FF: look up the input word at A6 in the dictionary at A3, writing the
   matches at A2. */
static void dict_lookup(void)
{
	type16 dtab, output, tmp16;
	type8 c, longest, flag2;

/*
   dtab=A5.W                    ;dict_table offset <L22>
   output=output_bak=A2.W       ;output <L24>
   A5.W=A6.W                    ;input word
   doff=A3.W                    ;lookup offset (doff) <L1C>
   adjlist=A0.W ;adjlist <L1E>
 */

	dtab = (type16)word_start();	/* used by version>0 */
	output = (type16)out_pos();
	set_word_start(input_pos());

	longest = dict_match_words();
	if (emu_game.version)
		dict_resolve_synonyms(output, dtab);
	flag2 = dict_filter_adjectives(output);

	if (flag2 & 0x80)
	{
		tmp16 = output;
		output -= 4;
		do
		{
			output += 4;
			c = effective(output)[0];
		}
		while (!(c & 0x80));
		write_l(effective(tmp16), read_l(effective(output)) & 0x7fffffff);
		write_reg(REG_A2, SIZE_LONG, tmp16 + 4);
		if (longest > 1)
		{
			set_word_start(word_start() + longest - 2);
		}
	}
	set_input_pos(word_start() + 1);
}

#undef input_pos
#undef set_input_pos
#undef word_start
#undef set_word_start
#undef out_pos
#undef set_out_pos
#undef adj_invalid
#undef set_adj_invalid
#undef set_apostrophe

/* A0=findproperties(D0) [2b86], properties_ptr=[2b78] A0FE */

static void do_findprop(void)
{
	type16 tmp;

	if ((emu_game.version > 2) && ((read_reg(REG_D0, SIZE_WORD) & 0x3fff) > emu_game.fp_size))
	{
		tmp = (type16)(((emu_game.fp_size - (read_reg(REG_D0, SIZE_WORD) & 0x3fff)) ^ 0xffff) << 1);
		tmp += emu_game.fp_tab;
		tmp = read_w(effective(tmp));
	}
	else
	{
		if (emu_game.version < 2)
			write_reg(REG_D0, SIZE_LONG, read_reg(REG_D0, SIZE_LONG) & 0x7fff);
		else
			write_reg(REG_D0, SIZE_WORD, read_reg(REG_D0, SIZE_WORD) & 0x7fff);
		tmp = (type16)read_reg(REG_D0, SIZE_WORD);
	}
	tmp &= 0x3fff;
	write_reg(REG_A0, SIZE_LONG, tmp * OBJECT_RECORD_SIZE + emu_game.properties);
}

/* A0E1: read a line from the keyboard to (A1), with the status in D1 (0
   for a line, else the kind of request; see game_request()). */
static void line_a_read_line(void)
{
	type8 l1c, code;
	type8 *str;
	type16 tmp16, length;
	type32 tmp32;

	tmp32 = read_reg(REG_A1, SIZE_LONG);
	str = effective(tmp32);
	{
		/* First the questions about the item lists and the picture */
		type8 data[16], kind;

		if ((kind = game_request(data, &tmp16)) != 0)
		{
			if (tmp16)
				memcpy(str, data, tmp16);
			write_reg(REG_A1, SIZE_LONG, tmp32 + tmp16);
			write_reg(REG_D1, SIZE_LONG, kind);
			return;
		}
	}
	ms_flush();
	rand_emu();
	tmp16 = 0;
	do
	{
		l1c = ms_getchar(1);
		if (request_pending())
			break;
		if (!l1c)
		{
			l1c = ms_undo();
			undo_report(l1c != 0);
			if (!l1c)
			{
				tmp16 = 0;
				str[tmp16++] = '\n';
				l1c = '\n';
				output_text("\n>");
			}
			else
			{
				ms_putchar('\n');
				return;
			}
		}
		else
		{
			if (l1c == 1)
				return;
			str[tmp16++] = l1c;
			LOG_GFX(("%c",l1c));
		}
	}
	while (l1c != '\n' && tmp16 < 256);
	if ((code = take_request(str, &length)) != 0)
	{
		/* As the original interpreters do it: the data goes to
		   (A1) with its last byte cleared, A1 is moved past it
		   and D1 has the kind of request, where 0 is a line. */
		if (length)
			str[length - 1] = 0;
		write_reg(REG_A1, SIZE_LONG, tmp32 + length);
		write_reg(REG_D1, SIZE_LONG, code);
		return;
	}
	write_reg(REG_A1, SIZE_LONG, tmp32 + tmp16 - 1);
	if (tmp16 != 256 && tmp16 != 1)
		write_reg(REG_D1, SIZE_WORD, 0);
	else
		write_reg(REG_D1, SIZE_WORD, 1);
}

/* A0F9 [2a9e]: Z,D0 = Get_inventory_item(D0). */
static void line_a_inventory_item(void)
{
	type8 l1c;
	type16 ptr, ptr2, tmp16;

	emu_cpu.zflag = 0;
	ptr = (type16)read_reg(REG_D0, SIZE_WORD);
	do
	{
		write_reg(REG_D0, SIZE_WORD, ptr);
		do
		{
			do_findprop();
			ptr2 = (type16)read_reg(REG_A0, SIZE_WORD);	/* object properties */
			if ((effective(ptr2)[5]) & 1)
				break;	/* is_described or so */
			l1c = effective(ptr2)[6];	/* some_flags */
			tmp16 = read_w(effective(ptr2 + 8));	/* parent_object */
			if (!l1c)
			{
				/* ordinary object? */
				if (!tmp16)
					emu_cpu.zflag = 0xff;	/* return if parent()=player */
				break;	/* otherwise try next */
			}
			if (l1c & 0xcc)
				break;	/* skip worn, bodypart, room, hidden */
			if (tmp16 == 0)
			{
				/* return if parent()=player? */
				emu_cpu.zflag = 0xff;
				break;
			}
			write_reg(REG_D0, SIZE_WORD, tmp16);	/* else look at parent() */
		}
		while (1);
		ptr--;
	}
	while ((!emu_cpu.zflag) && ptr);
	write_reg(REG_D0, SIZE_WORD, ptr + 1);
}

/* A0FA [2b18]: search the 14-byte entries from A0, counting D3 up to D4,
   for one that starts with D2 (a byte, or with D5 a word of 14 bits). */
static void line_a_search_table(void)
{
	type8 l1c;
	type16 ptr;

	ptr = (type16)read_reg(REG_A0, SIZE_WORD);
	do
	{
		if (read_reg(REG_D5, SIZE_BYTE))
		{
			l1c = ((type32)((read_w(effective(ptr)) & 0x3fff)) == read_reg(REG_D2, SIZE_WORD));
		}
		else
		{
			l1c = (effective(ptr)[0] == read_reg(REG_D2, SIZE_BYTE));
		}
		if (read_reg(REG_D3, SIZE_WORD) == read_reg(REG_D4, SIZE_WORD))
		{
			emu_cpu.cflag = 0;
			write_reg(REG_A0, SIZE_WORD, ptr);
		}
		else
		{
			write_reg(REG_D3, SIZE_WORD, read_reg(REG_D3, SIZE_WORD) + 1);
			ptr += OBJECT_RECORD_SIZE;
			if (l1c)
			{
				emu_cpu.cflag = 0xff;
				write_reg(REG_A0, SIZE_WORD, ptr);
			}
		}
	}
	while ((!l1c) && (read_reg(REG_D3, SIZE_WORD) != read_reg(REG_D4, SIZE_WORD)));
}

/* A0FB [2bd1]: move A1 past D2 words of the dictionary. */
static void line_a_skip_words(void)
{
	type16 ptr;

	ptr = (type16)read_reg(REG_A1, SIZE_WORD);
	do
	{
		while (dict_at(ptr++)[0] < 0x80);
		write_reg(REG_D2, SIZE_WORD, read_reg(REG_D2, SIZE_WORD) - 1);
	}
	while (read_reg(REG_D2, SIZE_WORD));
	write_reg(REG_A1, SIZE_WORD, ptr);
}

/* A0FC [2c3b]: move A0 past D0 words of the dictionary, and A1 past as
   many strings. */
static void line_a_skip_word_pairs(void)
{
	type16 ptr, ptr2;

	ptr = (type16)read_reg(REG_A0, SIZE_WORD);
	ptr2 = (type16)read_reg(REG_A1, SIZE_WORD);
	do
	{
		while (dict_at(ptr++)[0] < 0x80);
		while (effective(ptr2++)[0]);
		write_reg(REG_D0, SIZE_WORD, read_reg(REG_D0, SIZE_WORD) - 1);
	}
	while (read_reg(REG_D0, SIZE_WORD));
	write_reg(REG_A0, SIZE_WORD, ptr);
	write_reg(REG_A1, SIZE_WORD, ptr2);
}

/* The line A calls, the nn of the instruction 0xA0nn.  Version 1 games
   have the calls from A0ED, versions 2 and 3 those from A0E4 and version
   4 all; a call a game's version doesn't have reads a key. */
enum
{
	LINE_A_FIRST = 0xdd,		/* A0DD, does nothing */
	LINE_A_MANUAL_CHECK = 0xde,	/* A0DE */
	LINE_A_COMMAND_PACKET = 0xdf,	/* A0DF */
	LINE_A_ITEMS_CHANGED = 0xe0,	/* A0E0 */
	LINE_A_READ_LINE = 0xe1,	/* A0E1 */
	LINE_A_E2 = 0xe2,		/* A0E2, stubbed */
	LINE_A_CLEAR_PICTURE = 0xe3,	/* A0E3 */
	LINE_A_FIRST_V2 = 0xe4,
	LINE_A_DROP_RETURN = 0xe4,	/* A0E4 sp+=4, RTS */
	LINE_A_RETURN_SET_Z = 0xe5,	/* A0E5 */
	LINE_A_RETURN_CLEAR_Z = 0xe6,	/* A0E6 */
	LINE_A_SET_Z = 0xe7,		/* A0E7 */
	LINE_A_CLEAR_Z = 0xe8,		/* A0E8 */
	LINE_A_COPY_DICT_WORD = 0xe9,	/* A0E9 [3083 - j] */
	LINE_A_PRINT_DICT_WORD = 0xea,	/* A0EA */
	LINE_A_DICT_WRITE = 0xeb,	/* A0EB [3037 - j] */
	LINE_A_DICT_READ = 0xec,	/* A0EC */
	LINE_A_FIRST_V1 = 0xed,
	LINE_A_STOP = 0xed,		/* A0ED, an infinite loop */
	LINE_A_RESTART = 0xee,		/* A0EE */
	LINE_A_PRINTER = 0xef,		/* A0EF */
	LINE_A_PICTURE = 0xf0,		/* A0F0 */
	LINE_A_NTH_STRING = 0xf1,	/* A0F1 */
	LINE_A_SCAN_OBJECTS = 0xf2,	/* A0F2 [2a43] */
	LINE_A_PRINT_CHAR = 0xf3,	/* A0F3 */
	LINE_A_SAVE = 0xf4,		/* A0F4 */
	LINE_A_LOAD = 0xf5,		/* A0F5 */
	LINE_A_RANDOM_BELOW = 0xf6,	/* A0F6 [3748] */
	LINE_A_RANDOM_BYTE = 0xf7,	/* A0F7 [3742] */
	LINE_A_PRINT_STRING = 0xf8,	/* A0F8 [2999] */
	LINE_A_INVENTORY_ITEM = 0xf9,	/* A0F9 [2a9e] */
	LINE_A_SEARCH_TABLE = 0xfa,	/* A0FA [2b18] */
	LINE_A_SKIP_WORDS = 0xfb,	/* A0FB [2bd1] */
	LINE_A_SKIP_WORD_PAIRS = 0xfc,	/* A0FC [2c3b] */
	LINE_A_SET_PROPERTIES = 0xfd,	/* A0FD [2b7b] */
	LINE_A_FINDPROP = 0xfe,		/* A0FE */
	LINE_A_DICT_LOOKUP = 0xff	/* A0FF */
};

/* A call the game's version doesn't have: D1 = a key, or '\n' after an
   UNDO that failed. */
static void line_a_get_key(void)
{
	type8 l1c;

	ms_flush();	/* flush output-buffer */
	rand_emu();	/* Increase game randomness */
	l1c = ms_getchar(1);	/* 0 means UNDO */
	if (l1c == 1)
		return;
	if (l1c)
		write_reg(REG_D1, SIZE_LONG, l1c);	/* d1=getkey() */
	else
	{
		l1c = ms_undo();
		undo_report(l1c != 0);
		if (!l1c)
			write_reg(REG_D1, SIZE_LONG, '\n');
	}
}

/* A0E9 [3083 - j]: copy the dictionary word at A1 to A0, moving both past
   it. */
static void line_a_copy_dict_word(void)
{
	type8 l1c;
	type16 ptr, ptr2;

	ptr = (type16)read_reg(REG_A0, SIZE_WORD);
	ptr2 = (type16)read_reg(REG_A1, SIZE_WORD);
	do
	{
		l1c = dict_at(ptr2++)[0];
		effective(ptr++)[0] = l1c;
	}
	while ((l1c & 0x80) == 0);
	write_reg(REG_A0, SIZE_WORD, ptr);
	write_reg(REG_A1, SIZE_WORD, ptr2);
}

/* A0EA: A1 = write_dictword(A1, D1 = output channel). */
static void line_a_print_dict_word(void)
{
	type8 l1c;
	type16 ptr;

	ptr = (type16)read_reg(REG_A1, SIZE_WORD);
	do
	{
		l1c = dict_at(ptr++)[0];
		char_out(l1c, read_reg(REG_D1, SIZE_BYTE) != 0,
			read_reg(REG_D2, SIZE_BYTE) != 0);
	}
	while (l1c < 0x80);
	write_reg(REG_A1, SIZE_WORD, ptr);
}

/* A0F1: A1 = nth_string(A1, D0), moving A1 past D0 strings. */
static void line_a_nth_string(void)
{
	type16 ptr;
	type32 tmp32;

	ptr = (type16)read_reg(REG_A1, SIZE_WORD);
	tmp32 = read_reg(REG_D0, SIZE_WORD);
	while (tmp32-- > 0)
	{
		while (effective(ptr++)[0]);
	}
	write_reg(REG_A1, SIZE_WORD, ptr);
}

/* A0F2 [2a43]: from object D2 down, counting D2 down, set C at the first
   object with a word at +12 that has any of its low 14 bits set, or at
   object D4 & 0x7fff; clear C if none. */
static void line_a_scan_objects(void)
{
	type16 ptr;

	emu_cpu.cflag = 0;
	write_reg(REG_D0, SIZE_WORD, read_reg(REG_D2, SIZE_WORD));
	do_findprop();
	ptr = (type16)read_reg(REG_A0, SIZE_WORD);
	while (read_reg(REG_D2, SIZE_WORD) > 0)
	{
		if (read_w(effective(ptr + 12)) & 0x3fff)
		{
			emu_cpu.cflag = 0xff;
			break;
		}
		if (read_reg(REG_D2, SIZE_WORD) == (read_reg(REG_D4, SIZE_WORD) & 0x7fff))
		{
			emu_cpu.cflag = 0xff;
			break;
		}
		ptr -= OBJECT_RECORD_SIZE;
		write_reg(REG_D2, SIZE_WORD, read_reg(REG_D2, SIZE_WORD) - 1);
	}
}

/* A0FD [2b7b]: set the properties pointer from A0 and, as the version has
   them, the shortcut routine A3, its table A5 and the table's size D7,
   and the other table A6 with its size D6. */
static void line_a_set_properties(void)
{
	emu_game.properties = (type16)read_reg(REG_A0, SIZE_WORD);
	if (emu_game.version > 0)
		emu_game.fl_sub = (type16)read_reg(REG_A3, SIZE_WORD);
	if (emu_game.version > 1)
	{
		emu_game.fl_tab = (type16)read_reg(REG_A5, SIZE_WORD);
		emu_game.fl_size = (type16)read_reg(REG_D7, SIZE_WORD) + 1;
	}
	if (emu_game.version > 2)
	{
		emu_game.fp_tab = (type16)read_reg(REG_A6, SIZE_WORD);
		emu_game.fp_size = (type16)read_reg(REG_D6, SIZE_WORD);
	}
}

void do_line_a(type8 call)
{
	type8 l1c;
	const char *str;

	if ((call < LINE_A_FIRST) || (emu_game.version < 4 && call < LINE_A_FIRST_V2)
		|| (emu_game.version < 2 && call < LINE_A_FIRST_V1))
	{
		line_a_get_key();
		return;
	}
	switch (call)
	{
	case LINE_A_FIRST:	/* Won't probably be needed at all */
		break;

	case LINE_A_MANUAL_CHECK:
		write_reg(REG_D1, SIZE_BYTE, 1);	/* Should remove the manual check */
		break;

	case LINE_A_COMMAND_PACKET:
		command_packet((type32)read_reg(REG_A1, SIZE_LONG));
		break;

	case LINE_A_ITEMS_CHANGED:
		/* Magnetic Windows: d1 = 2 or 3 says that the carried items or
		   the room items window is out of date (d0 = the object that
		   moved). */
		if (emu_game.version == 4)
			items_changed(read_reg(REG_D1, SIZE_LONG));
		break;

	case LINE_A_READ_LINE:	/* Read from keyboard to (A1), status in D1 (0 for ok) */
		line_a_read_line();
		break;

	case LINE_A_E2:
		break;

	case LINE_A_CLEAR_PICTURE:
		if (read_reg(REG_D1, SIZE_LONG) == 0)
		{
			if ((emu_game.version < 4) || (read_reg(REG_D6, SIZE_LONG) == 0))
				ms_showpic(0, 0);
		}
		/* printf("\nMoves: %u\n",read_reg(REG_D0, SIZE_WORD)); */
		break;

	case LINE_A_DROP_RETURN:
		write_reg(REG_A7, SIZE_WORD, read_reg(REG_A7, SIZE_WORD) + 4);
		emu_cpu.pc = pop();
		break;

	case LINE_A_RETURN_SET_Z:
	case LINE_A_RETURN_CLEAR_Z:
		emu_cpu.pc = pop();
		emu_cpu.zflag = (call == LINE_A_RETURN_SET_Z) ? 0xff : 0;
		break;

	case LINE_A_SET_Z:
		emu_cpu.zflag = 0xff;
		break;

	case LINE_A_CLEAR_Z:
		emu_cpu.zflag = 0;
		break;

	case LINE_A_COPY_DICT_WORD:
		line_a_copy_dict_word();
		break;

	case LINE_A_PRINT_DICT_WORD:
		line_a_print_dict_word();
		break;

	case LINE_A_DICT_WRITE:
		dict_at(read_reg(REG_A1, SIZE_WORD))[0] = (type8)read_reg(REG_D1, SIZE_BYTE);
		break;

	case LINE_A_DICT_READ:
		write_reg(REG_D1, SIZE_BYTE, dict_at(read_reg(REG_A1, SIZE_WORD))[0]);
		break;

	case LINE_A_STOP:
		ms_stop();
		break;

	case LINE_A_RESTART:	/* restart game ie. pc, sp etc. */
		if (!ms_init(0, 0, 0, 0))
			ms_stop();
		break;

	case LINE_A_PRINTER:
		break;

	case LINE_A_PICTURE:	/* Do_picture(D0) */
		ms_showpic(read_reg(REG_D0, SIZE_BYTE), (type8)read_reg(REG_D1, SIZE_BYTE));
		emu_room.picture_shown = 1;
		break;

	case LINE_A_NTH_STRING:
		line_a_nth_string();
		break;

	case LINE_A_SCAN_OBJECTS:
		line_a_scan_objects();
		break;

	case LINE_A_PRINT_CHAR:
		char_out((type8)read_reg(REG_D1, SIZE_BYTE), read_reg(REG_D3, SIZE_BYTE) != 0,
			read_reg(REG_D2, SIZE_BYTE) != 0);
		break;

	case LINE_A_SAVE:	/* D7=Save_(filename A0) D1 bytes starting from A1 */
		str = (emu_game.version < 4) ? (const char *)effective(read_reg(REG_A0, SIZE_WORD)) : 0;
		write_reg(REG_D7, SIZE_BYTE, ms_save_file(str, effective(read_reg(REG_A1, SIZE_WORD)),
			(type16)read_reg(REG_D1, SIZE_WORD)));
		break;

	case LINE_A_LOAD:	/* D7=Load_(filename A0) D1 bytes starting from A1 */
		str = (emu_game.version < 4) ? (const char *)effective(read_reg(REG_A0, SIZE_WORD)) : 0;
		l1c = ms_load_file(str, effective(read_reg(REG_A1, SIZE_WORD)),
			(type16)read_reg(REG_D1, SIZE_WORD));
		after_load(l1c);
		write_reg(REG_D7, SIZE_BYTE, l1c);
		break;

	case LINE_A_RANDOM_BELOW:	/* D1=Random(0..D1-1) */
		write_reg(REG_D1, SIZE_WORD, rand_below(read_reg(REG_D1, SIZE_BYTE)));
		break;

	case LINE_A_RANDOM_BYTE:	/* D0=Random(0..255) */
		write_reg(REG_D0, SIZE_BYTE, rand_byte());
		break;

	case LINE_A_PRINT_STRING:	/* write string [D0] */
		write_string(read_reg(REG_D3, SIZE_BYTE) != 0, read_reg(REG_D2, SIZE_BYTE) != 0);
		break;

	case LINE_A_INVENTORY_ITEM:	/* Z,D0=Get_inventory_item(D0) */
		line_a_inventory_item();
		break;

	case LINE_A_SEARCH_TABLE:
		line_a_search_table();
		break;

	case LINE_A_SKIP_WORDS:
		line_a_skip_words();
		break;

	case LINE_A_SKIP_WORD_PAIRS:
		line_a_skip_word_pairs();
		break;

	case LINE_A_SET_PROPERTIES:
		line_a_set_properties();
		break;

	case LINE_A_FINDPROP:
		do_findprop();
		break;

	case LINE_A_DICT_LOOKUP:
		dict_lookup();
		break;
	}
}

/* The exits of a command packet at p (room, count, then pairs of
   direction and the room it leads to): their count, at most two for each
   direction. */
static type8 packet_exit_count(const type8 *p)
{
	return p[4] > 2 * MS_DIR_COUNT ? 2 * MS_DIR_COUNT : p[4];
}

/* Whether a packet at a1reg with count exits ends inside memory. */
static int packet_exits_fit(type32 a1reg, type8 count)
{
	return a1reg + 5 + 2 * (type32)count < emu_game.mem_size;
}

/* A command packet from the game to its windows: at a1reg a length word,
   then the kind of packet and its data. */
void command_packet(type32 a1reg)
{
	const type8 *p;
	type8 count;

	if (a1reg + 5 >= emu_game.mem_size)
		return;
	p = emu_game.code + a1reg;

	switch (p[2])
	{
	case 7: /* Picture */
		LOG_GFX(("PICTURE IS %s\n", p + 3));
		/* gfx mode = normal, df is not called if graphics are off */
		ms_showpic(a1reg + 3, 2);
		emu_room.picture_shown = 1;
		break;

	case 3: /* Exits: room, count, then pairs of direction and
	           the room it leads to */
		count = packet_exit_count(p);
		if (packet_exits_fit(a1reg, count))
		{
			emu_room.exits_last.have = 1;
			emu_room.exits_last.room = p[3];
			emu_room.exits_last.count = count;
			memcpy(emu_room.exits_last.data, p + 5, 2 * (size_t)count + 1);
			/* A room entered that has a picture */
			if (emu_room.exits_last.room != emu_room.picture_room)
				emu_room.picture_wanted = p[5 + 2 * count] ? emu_room.exits_last.room : 0;
			emu_room.picture_room = emu_room.exits_last.room;
			room_exits_report(p + 5, count, emu_room.exits_last.room);
		}
		ms_exits(p + 5, count, p[3]);
		break;

	case 1: /* A room's exits for the map, laid out as in 3 */
		count = packet_exit_count(p);
		if (packet_exits_fit(a1reg, count))
			room_exits_report(p + 5, count, p[3]);
		break;

	case 9: /* A list of things follows: how many */
		item_packet(1, 0, 0);
		break;

	case 8: /* A thing of the list: the object, then the name of its icon */
		item_packet(0, read_w(p + 4), p + 6);
		break;

	case 10: /* Open window commands */
		switch (p[3])
		{
		case 4: /* Help/Hints */
			hints_show();
			break;
		case 0: /* Carried items */
		case 1: /* Room items */
		case 2: /* Map */
		case 3: /* Compass */
			if (!ms_openwindow(p[3]))
				output_text(not_supported);
			break;
		}
		break;

	case 13: /* Music */
		switch (p[3])
		{
		case 0: /* stop music */
			ms_playmusic(0,0,0);
			break;
		default: /* play music */
			LOG_SND(("MUSIC IS %s\n", p + 3));
			ms_playtune((const char *)(p + 3));
			break;
		}
		break;
	}
}
