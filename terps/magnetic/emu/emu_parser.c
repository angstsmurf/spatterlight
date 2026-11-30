/*
 * emu_parser.c -- the game's calls to the interpreter (line A), the
 * dictionary lookup and the command packets of Magnetic Windows games
 *
 * Split out of emu.c; see emu_internal.h.
 */

#include <string.h>

#include "emu_internal.h"

static const type8s not_supported[] = "[This function is not supported.]\n";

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

static void dict_lookup(void)
{
	type16 dtab, doff, output, output_bak, bank, word, output2;
	type16 tmp16, i, obj_adj, adjlist, adjlist_bak;
	type8 c, c2, c3, flag, matchlen, longest, flag2;
	type8 restart_word = 0, accept = 0;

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
	doff = (type16)read_reg(REG_A3, SIZE_WORD);
	adjlist = (type16)read_reg(REG_A0, SIZE_WORD);

	bank = (type16)read_reg(REG_D6, SIZE_BYTE);	/* l2d */
	flag = 0;		/* l2c */
	word = 0;		/* l26 */
	matchlen = 0;		/* l2e */
	longest = 0;		/* 30e2 */
	set_apostrophe(0);	/* apostroph */

	while ((c = emu_game.separate_dict ? emu_game.dict[doff] : effective(doff)[0]) != 0x81)
	{
		if (c >= 0x80)
		{
			if (c == 0x82)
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
			if (emu_game.separate_dict)
				while (emu_game.dict[doff++] < 0x80);
			else
				while (effective(doff++)[0] < 0x80);
			restart_word = 0;
		}
	}
	write_w(effective(out_pos()), 0xffff);

	if (emu_game.version)
	{
		/* version > 0 */
		output_bak = output;	/* check synonyms */
		while ((c = effective(output)[1]) != 0xff)
		{
			if (c == 0x0b)
			{
				if (emu_game.separate_dict)
					tmp16 = read_w(&emu_game.dict[dtab + read_w(effective(output + 2)) * 2]);
				else
					tmp16 = read_w(effective(dtab + read_w(effective(output + 2)) * 2));
				effective(output)[1] = tmp16 & 0x1f;
				write_w(effective(output + 2), (type16)(tmp16 >> 5));
			}
			output += 4;
		}
		output = output_bak;
	}

/* l22 = output2,     l1e = adjlist, l20 = obj_adj, l26 = word, l2f = c2 */
/* l1c = adjlist_bak, 333C = i,      l2d = bank,    l2c = flag, l30e3 = flag2 */

	write_reg(REG_D1, SIZE_WORD, 0);	/* D1.W=0  [32B5] */
	flag2 = 0;
	output_bak = output;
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
	output = output_bak;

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
	write_reg(REG_A0, SIZE_LONG, tmp * 14 + emu_game.properties);
}

/* A0E1: read a line from the keyboard to (A1), with the status in D1 (0
   for a line, else the kind of request; see game_request()). */
static void line_a_read_line(void)
{
	type8 l1c;
	type8s *str;
	type16 tmp16;
	type32 tmp32;

	tmp32 = read_reg(REG_A1, SIZE_LONG);
	str = (type8s*)effective(tmp32);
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
		if (request_code)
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
#ifdef LOGGFX
			out2("%c",l1c);
#endif
		}
	}
	while (l1c != '\n' && tmp16 < 256);
	if (request_code)
	{
		/* As the original interpreters do it: the data goes to
		   (A1) with its last byte cleared, A1 is moved past it
		   and D1 has the kind of request, where 0 is a line. */
		if (request_length)
		{
			memcpy(str, request_data, request_length);
			str[request_length - 1] = 0;
		}
		write_reg(REG_A1, SIZE_LONG, tmp32 + request_length);
		write_reg(REG_D1, SIZE_LONG, request_code);
		request_code = 0;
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
			ptr += 0x0e;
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
		if (emu_game.dict)
			while (emu_game.dict[ptr++] < 0x80);
		else
			while (effective(ptr++)[0] < 0x80);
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
		if (emu_game.dict)
			while (emu_game.dict[ptr++] < 0x80);
		else
			while (effective(ptr++)[0] < 0x80);
		while (effective(ptr2++)[0]);
		write_reg(REG_D0, SIZE_WORD, read_reg(REG_D0, SIZE_WORD) - 1);
	}
	while (read_reg(REG_D0, SIZE_WORD));
	write_reg(REG_A0, SIZE_WORD, ptr);
	write_reg(REG_A1, SIZE_WORD, ptr2);
}

void do_line_a(type8 call)
{
	type8 l1c;
	type8s *str;
	type16 ptr, ptr2, tmp16;
	type32 tmp32;

#ifdef LOGGFX
/*
	if (((call-0xdd) == 4) || ((call-0xdd) == 13))
		out2("--> %d\n",call-0xdd);
	else
		out2("LINE A %d\n",call-0xdd);
 */
#endif
	if ((call < 0xdd) || (emu_game.version < 4 && call < 0xe4) || (emu_game.version < 2 && call < 0xed))
	{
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
	else
		switch (call - 0xdd)
		{

		case 0:	/* A0DD - Won't probably be needed at all */
			break;

		case 1:	/* A0DE */
			write_reg(REG_D1, SIZE_BYTE, 1);	/* Should remove the manual check */
			break;

		case 2:	/* A0DF */
			command_packet((type32)read_reg(REG_A1, SIZE_LONG));
			break;

		case 3:	/* A0E0 */
			/* Magnetic Windows: d1 = 2 or 3 says that the carried items or
			   the room items window is out of date (d0 = the object that
			   moved). */
			if (emu_game.version == 4 && (read_reg(REG_D1, SIZE_LONG) == 2 || read_reg(REG_D1, SIZE_LONG) == 3))
			{
				item_stale |= (type8)(read_reg(REG_D1, SIZE_LONG) == 2 ? 1 : 2);
				ms_itemschanged((type8)(read_reg(REG_D1, SIZE_LONG) == 2 ?
					MS_WINDOW_INVENTORY : MS_WINDOW_ROOM));
			}
			break;

		case 4:	/* A0E1 Read from keyboard to (A1), status in D1 (0 for ok) */
			line_a_read_line();
			break;

		case 5:	/* A0E2 */
			/* printf("A0E2 stubbed\n"); */
			break;

		case 6:	/* A0E3 */
			if (read_reg(REG_D1, SIZE_LONG) == 0)
			{
				if ((emu_game.version < 4) || (read_reg(REG_D6, SIZE_LONG) == 0))
					ms_showpic(0, 0);
			}
			/* printf("\nMoves: %u\n",read_reg(REG_D0, SIZE_WORD)); */
			break;

		case 7:	/* A0E4 sp+=4, RTS */
			write_reg(REG_A7, SIZE_WORD, read_reg(REG_A7, SIZE_WORD) + 4);
			emu_cpu.pc = pop();
			break;

		case 8:	/* A0E5 set z, RTS */
		case 9:	/* A0E6 clear z, RTS */
			emu_cpu.pc = pop();
			emu_cpu.zflag = (call == 0xe5) ? 0xff : 0;
			break;

		case 10: /* A0E7 set z */
			emu_cpu.zflag = 0xff;
			break;

		case 11: /* A0E8 clear z */
			emu_cpu.zflag = 0;
			break;

		case 12: /* A0E9 [3083 - j] */
			ptr = (type16)read_reg(REG_A0, SIZE_WORD);
			ptr2 = (type16)read_reg(REG_A1, SIZE_WORD);
			do
			{
				l1c = emu_game.dict[ptr2++];
				effective(ptr++)[0] = l1c;
			}
			while ((l1c & 0x80) == 0);
			write_reg(REG_A0, SIZE_WORD, ptr);
			write_reg(REG_A1, SIZE_WORD, ptr2);
			break;

		case 13: /* A0EA A1=write_dictword(A1,D1=output_mode) */
			ptr = (type16)read_reg(REG_A1, SIZE_WORD);
			tmp32 = read_reg(REG_D3, SIZE_BYTE);
			write_reg(REG_D3, SIZE_BYTE, read_reg(REG_D1, SIZE_BYTE));
			do
			{
				l1c = emu_game.dict[ptr++];
				char_out(l1c);
			}
			while (l1c < 0x80);
			write_reg(REG_A1, SIZE_WORD, ptr);
			write_reg(REG_D3, SIZE_BYTE, tmp32);
			break;

		case 14: /* A0EB [3037 - j] */
			emu_game.dict[read_reg(REG_A1, SIZE_WORD)] = (type8)read_reg(REG_D1, SIZE_BYTE);
			break;

		case 15: /* A0EC */
			write_reg(REG_D1, SIZE_BYTE, emu_game.dict[read_reg(REG_A1, SIZE_WORD)]);
			break;

		case 16:
			ms_stop();	/* infinite loop A0ED */
			break;
		case 17:
			if (!ms_init(0, 0, 0, 0))
				ms_stop();	/* restart game ie. pc, sp etc. A0EE */
			break;
		case 18:	/* printer A0EF */
			break;
		case 19:
			ms_showpic(read_reg(REG_D0, SIZE_BYTE), (type8)read_reg(REG_D1, SIZE_BYTE));	/* Do_picture(D0) A0F0 */
			emu_room.picture_shown = 1;
			break;
		case 20:
			ptr = (type16)read_reg(REG_A1, SIZE_WORD);	/* A1=nth_string(A1,D0) A0F1 */
			tmp32 = read_reg(REG_D0, SIZE_WORD);
			while (tmp32-- > 0)
			{
				while (effective(ptr++)[0]);
			}
			write_reg(REG_A1, SIZE_WORD, ptr);
			break;

		case 21: /* [2a43] A0F2 */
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
				ptr -= 0x0e;
				write_reg(REG_D2, SIZE_WORD, read_reg(REG_D2, SIZE_WORD) - 1);
			}
			break;

		case 22:
			char_out((type8)read_reg(REG_D1, SIZE_BYTE));	/* A0F3 */
			break;

		case 23: /* D7=Save_(filename A0) D1 bytes starting from A1  A0F4 */
			str = (emu_game.version < 4) ? (type8s*)effective(read_reg(REG_A0, SIZE_WORD)) : 0;
			write_reg(REG_D7, SIZE_BYTE, ms_save_file(str, effective(read_reg(REG_A1, SIZE_WORD)),
				(type16)read_reg(REG_D1, SIZE_WORD)));
			break;

		case 24: /* D7=Load_(filename A0) D1 bytes starting from A1  A0F5 */
			str = (emu_game.version < 4) ? (type8s*)effective(read_reg(REG_A0, SIZE_WORD)) : 0;
			l1c = ms_load_file(str, effective(read_reg(REG_A1, SIZE_WORD)),
				(type16)read_reg(REG_D1, SIZE_WORD));
			if (!l1c)
				room_exits_clear();	/* they were of the game left */
			write_reg(REG_D7, SIZE_BYTE, l1c);
			item_stale = 3;
			break;

		case 25: /* D1=Random(0..D1-1) [3748] A0F6 */
			l1c = (type8)read_reg(REG_D1, SIZE_BYTE);
			write_reg(REG_D1, SIZE_WORD, rand_emu() % (l1c ? l1c : 1));
			break;

		case 26: /* D0=Random(0..255) [3742] A0F7 */
			tmp16 = (type16)rand_emu();
			write_reg(REG_D0, SIZE_BYTE, tmp16 + (tmp16 >> 8));
			break;

		case 27: /* write string [D0] [2999] A0F8 */
			write_string();
			break;

		case 28: /* Z,D0=Get_inventory_item(D0) [2a9e] A0F9 */
			line_a_inventory_item();
			break;

		case 29: /* [2b18] A0FA */
			line_a_search_table();
			break;

		case 30: /* [2bd1] A0FB */
			line_a_skip_words();
			break;

		case 31: /* [2c3b] A0FC */
			line_a_skip_word_pairs();
			break;

		case 32: /* Set properties pointer from A0 [2b7b] A0FD */
			emu_game.properties = (type16)read_reg(REG_A0, SIZE_WORD);
			if (emu_game.version > 0)
				emu_game.fl_sub = (type16)read_reg(REG_A3, SIZE_WORD);
			if (emu_game.version > 1)
			{
				emu_game.fl_tab = (type16)read_reg(REG_A5, SIZE_WORD);
				emu_game.fl_size = (type16)read_reg(REG_D7, SIZE_WORD) + 1;
				/* A3 [routine], A5 [table] and D7 [table-size] */
			}
			if (emu_game.version > 2)
			{
				emu_game.fp_tab = (type16)read_reg(REG_A6, SIZE_WORD);
				emu_game.fp_size = (type16)read_reg(REG_D6, SIZE_WORD);
			}
			break;

		case 33: /* A0FE */
			do_findprop();
			break;

		case 34: /* Dictionary_lookup A0FF */
			dict_lookup();
			break;
		}
}

/* emulate an instruction [1b7e] */

/* A command packet from the game to its windows: at a1reg a length word,
   then the kind of packet and its data. */
void command_packet(type32 a1reg)
{
	type8 dtype;

	if (a1reg + 5 >= emu_game.mem_size)
		return;
	dtype = (emu_game.code+a1reg+2)[0];

	switch (dtype)
	{
	case 7: /* Picture */
#ifdef LOGGFX
		out2("PICTURE IS %s\n", emu_game.code + a1reg + 3);
#endif
		/* gfx mode = normal, df is not called if graphics are off */
		ms_showpic(a1reg + 3, 2);
		emu_room.picture_shown = 1;
		break;

	case 3: /* Exits: room, count, then pairs of direction and
	           the room it leads to */
		{
			type8 count = (emu_game.code+a1reg+4)[0];
			if (count > 2 * MS_DIR_COUNT)
				count = 2 * MS_DIR_COUNT;
			if (a1reg + 5 + 2 * (type32)count < emu_game.mem_size)
			{
				emu_room.exits_last.have = 1;
				emu_room.exits_last.room = (emu_game.code+a1reg+3)[0];
				emu_room.exits_last.count = count;
				memcpy(emu_room.exits_last.data, emu_game.code + a1reg + 5, 2 * (size_t)count + 1);
				/* A room entered that has a picture */
				if (emu_room.exits_last.room != emu_room.picture_room)
					emu_room.picture_wanted = (emu_game.code+a1reg+5)[2 * count] ? emu_room.exits_last.room : 0;
				emu_room.picture_room = emu_room.exits_last.room;
				room_exits_report(emu_game.code + a1reg + 5, count, emu_room.exits_last.room);
			}
			ms_exits(emu_game.code + a1reg + 5, count, (emu_game.code+a1reg+3)[0]);
		}
		break;

	case 1: /* A room's exits for the map, laid out as in 3 */
		{
			type8 count = (emu_game.code+a1reg+4)[0];
			if (count > 2 * MS_DIR_COUNT)
				count = 2 * MS_DIR_COUNT;
			if (a1reg + 5 + 2 * (type32)count < emu_game.mem_size)
				room_exits_report(emu_game.code + a1reg + 5, count, (emu_game.code+a1reg+3)[0]);
		}
		break;

	case 9: /* A list of things follows: how many */
		item_packet(1, 0, 0);
		break;

	case 8: /* A thing of the list: the object, then the name of its icon */
		item_packet(0, read_w(emu_game.code + a1reg + 4), emu_game.code + a1reg + 6);
		break;

	case 10: /* Open window commands */
		switch ((emu_game.code+a1reg+3)[0])
		{
		case 4: /* Help/Hints */
			hints_show();
			break;
		case 0: /* Carried items */
		case 1: /* Room items */
		case 2: /* Map */
		case 3: /* Compass */
			if (!ms_openwindow((emu_game.code+a1reg+3)[0]))
				output_text(not_supported);
			break;
		}
		break;

	case 13: /* Music */
		switch ((emu_game.code+a1reg+3)[0])
		{
		case 0: /* stop music */
			ms_playmusic(0,0,0);
			break;
		default: /* play music */
#ifdef LOGSND
			out2("MUSIC IS %s\n", emu_game.code + a1reg + 3);
#endif
			{
				type32 length = 0;
				type16 tempo = 0;
				type8* midi = sound_extract(emu_game.code + a1reg + 3,&length,&tempo);
				if (midi != NULL)
					ms_playmusic(midi,length,tempo);
			}
			break;
		}
		break;
	}
}
