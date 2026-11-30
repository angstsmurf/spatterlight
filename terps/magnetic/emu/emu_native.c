/*
 * emu_native.c -- Magnetic Windows games in 68000 machine code (version 5)
 *
 * Split out of emu.c; see emu_internal.h.
 */

#include "emu_internal.h"

/* Where the record of an object or a room is in memory, or 0. Records are
   14 bytes each. A game that is a program for the Amiga or the Atari ST
   has its table where native_find_properties() found it. */
type32 native_properties;

/* Where a version 5 game, native 68000 code, has its dictionary: it isn't
   in a file of its own but among the program's data. 0 if not found; see
   native_find_dictionary(). */
type32 native_dictionary;

/* The processor of a game in 68000 machine code, and its registers for
   undo are in struct undo_cpu. */
struct m68k native_cpu;
static type8 native_started;
type8 native_amiga; /* see native_amiga_call() */

static int native_amiga_setup(void);

/*
 * Magnetic Windows on the Amiga and the Atari ST.
 *
 * There the game is not the subset of 68000 code that the rest of this
 * file interprets but an ordinary program for the machine's processor
 * (m68k.c runs it), and it doesn't reach its interpreter through line A
 * opcodes. Instead it is called with a pointer to a block on the stack.
 * The block starts with the addresses of thirteen functions of the
 * interpreter, which the game calls with every register saved; arguments
 * and results are passed in the rest of the block:
 *
 *   0x34 long  address of a line buffer or a command packet
 *   0x38 long  kind of request read; which side window is out of date
 *   0x3c long  address  \
 *   0x40 long  length    > of memory to save, load or read again
 *   0x44 long  offset in the code, for reading again
 *   0x48 long  seed for the random numbers, set before the game starts
 *   0x4c long  message number
 *   0x50 byte  0xff to go on with the last message; set to 0xff if the
 *              message stopped at " @"
 *   0x51 byte  result of saving or loading: 0 done, 0xff failed
 *   0x53 byte  character to print
 *   0x54 byte  not 0 to leave out the plural "s" that "@" stands for
 *   0x55 byte  where the output goes
 *   0x56, 0x57 bytes  flags, see native_call()
 *
 * This was read from the Amiga interpreter of the Magnetic Scrolls
 * Collection (the file "game"). Here the functions are single line A
 * opcodes, placed below the game, which the hook catches.
 *
 * Wonderland is older and knows only the first eleven functions, so
 * everything after them is 8 bytes nearer the start of its block: its
 * line buffer is at 0x2c and its seed at 0x40. native_shift is that
 * distance, and native_block() is the block's address less it, so that
 * the offsets above hold for both.
 */

#define NATIVE_BLOCK	0x400	/* the block */
#define NATIVE_STUBS	0x500	/* the functions: an opcode and rts each */
#define NATIVE_STACK	0xF000	/* top of the stack */
#define NATIVE_CALLS	13

static type32 native_shift;

/* Where the offsets of the Collection's block are counted from. */
static type8 *native_block(void)
{
	return emu_game.code + NATIVE_BLOCK - native_shift;
}

static type32 native_long(type32 offset)
{
	return read_l(native_block() + offset);
}

/* Which block the game expects is told from where it fetches the seed as
   it starts: `movea.l -$6fe4(a4),a0` / `move.l $48(a0),...`, or $40 in
   Wonderland. */
static void native_find_shift(void)
{
	static const type8 fetch[] = {0x20, 0x6c, 0x90, 0x1c, 0x29, 0x68, 0x00};
	type32 i;

	native_shift = 0;
	for (i = NATIVE_BASE; i + 8 <= emu_game.mem_size - NATIVE_SPARE; i += 2)
	{
		if (memcmp(emu_game.code + i, fetch, sizeof(fetch)) == 0)
		{
			if (emu_game.code[i + 7] == 0x40)
				native_shift = 8;
			return;
		}
	}
}

/* The game makes its own random numbers, from the seed in the block. The
   games in the subset of 68000 code ask the interpreter for them instead,
   with the opcodes A0F6 and A0F7, and so does this game once its two
   routines are replaced by an opcode each: the same game with the same
   seed and commands then goes the same way whichever release it is played
   from, which is what makes one script of commands test them all.

   There are three routines. In the other releases they are

     first:   rts                    stirs the seed: nothing to do
     second:  A0F7 / asl.w #8,d0 / A0F7 / rts     a random word in D0
     third:   A0F6 / rts             D1 = a number from 0 to D1 - 1

   The routines are found by the third one, which is the same in every
   game: it calls the second and scales the number to the range in D1.

     move.w d0,-(sp) / bsr.s second / mulu d0,d1 / swap d1 /
     andi.w #$ff,d1 / move.w (sp)+,d0 / rts

   The first is the code before the second that takes the address of the
   same variables. */
#define NATIVE_RANDOM_WORD	0xA0FE
#define NATIVE_RANDOM_RANGE	0xA0FF

static type8 native_random_patched;

static void native_patch_random(void)
{
	static const type8 range[] = {0xc2, 0xc0, 0x48, 0x41, 0x02, 0x41,
		0x00, 0xff, 0x30, 0x1f, 0x4e, 0x75};
	type32 i, j, word, variables;

	native_random_patched = 0;
	for (i = NATIVE_BASE; i + 16 <= emu_game.mem_size - NATIVE_SPARE; i += 2)
	{
		if (read_w(emu_game.code + i) != 0x3f00 || emu_game.code[i + 2] != 0x61 ||
			!(emu_game.code[i + 3] & 0x80) || (emu_game.code[i + 3] & 1) ||
			memcmp(emu_game.code + i + 4, range, sizeof(range)))
			continue;
		word = i + 4 - (0x100 - emu_game.code[i + 3]);
		/* The first routine begins by saving registers. */
		if (word < NATIVE_BASE || read_w(emu_game.code + word) != 0x48e7)
			continue;
		if (read_w(emu_game.code + word + 4) != 0x4dfa) /* lea variables(pc),a6 */
			continue;
		variables = word + 6 + read_w(emu_game.code + word + 6);
		for (j = word - 2; j >= NATIVE_BASE && j + 0x80 > word; j -= 2)
			if (read_w(emu_game.code + j) == 0x4dfa &&
				j + 2 + read_w(emu_game.code + j + 2) == variables)
				break;
		if (j < NATIVE_BASE || j + 0x80 <= word)
			continue;
		write_w(emu_game.code + j, 0x4E75);
		write_w(emu_game.code + word, NATIVE_RANDOM_WORD);
		write_w(emu_game.code + word + 2, 0x4E75);
		write_w(emu_game.code + i, NATIVE_RANDOM_RANGE);
		write_w(emu_game.code + i + 2, 0x4E75);
		native_random_patched = 1;
		return;
	}
}

/* The Atari ST release asks for a word from the manual a few moves into
   the game; the Amiga release is the same code with the question taken
   out. This takes it out the same way, as the loaders do for the other
   releases that ask. The routine is

     tst.b asked(a4) / bne.s done / movem.l d0-d7/a0-a6,-(sp) /
     bsr check / tst.b d1 / bne.s right / lea place(a4),a0 /
     bsr.s print / bsr ask / right: st asked(a4) / ...

   and the Amiga one has nops from the first bsr up to the st. */
static void native_patch_password(void)
{
	static const type8 ask[] = {0x4a, 0x01, 0x66, 0x0a, 0x41, 0xec};
	type32 i, j;

	for (i = NATIVE_BASE; i + 24 <= emu_game.mem_size - NATIVE_SPARE; i += 2)
	{
		if (read_l(emu_game.code + i) != 0x48e7fffe || read_w(emu_game.code + i + 4) != 0x6100 ||
			memcmp(emu_game.code + i + 8, ask, sizeof(ask)) ||
			read_w(emu_game.code + i + 16) != 0x610e || read_w(emu_game.code + i + 18) != 0x6100 ||
			read_w(emu_game.code + i + 22) != 0x50ec)
			continue;
		for (j = i + 4; j < i + 22; j += 2)
			write_w(emu_game.code + j, 0x4E71);
		return;
	}
	/* Wonderland asks once, when the score first passes 100:
	   `cmpi.w #100,score` / `bhi.b` over an `rts` / `tst.b asked` /
	   `bne.b` back to the rts / `st asked`. The cracked copies take out
	   the first branch, but restoring a game comes in after it, at the
	   `tst.b`, and asks if this game hasn't yet. So the `bne.b` becomes a
	   `bra.b`: neither way asks. */
	for (i = NATIVE_BASE; i + 20 <= emu_game.mem_size - NATIVE_SPARE; i += 2)
	{
		if (read_l(emu_game.code + i) == 0x0c6c0064 && read_l(emu_game.code + i + 6) == 0x62024e75 &&
			read_w(emu_game.code + i + 10) == 0x4a2c && read_w(emu_game.code + i + 14) == 0x66f8 &&
			read_w(emu_game.code + i + 16) == 0x50ec)
		{
			write_w(emu_game.code + i + 14, 0x60f8);
			return;
		}
	}
}

/* The table of object records is found from the routine that looks one
   up: `cmp.w #count,d0` ... `mulu.w #14,d0` / `lea table(a4),a0` /
   `adda.l d0,a0`, where a4 is 0x7000 past the start of the code. Guild in
   the Collection has no comparison, only the `andi.l #$3fff,d0` that goes
   before the multiplication, so there any number that fits counts. */
static void native_find_properties(void)
{
	type32 i, j;

	native_properties = 0;
	for (i = NATIVE_BASE + 32; i + 8 <= emu_game.mem_size - NATIVE_SPARE; i += 2)
	{
		if (read_l(emu_game.code + i) != 0xc0fc000e || read_w(emu_game.code + i + 4) != 0x41ec ||
			read_w(emu_game.code + i + 8) != 0xd1c0)
			continue;
		for (j = i - 4; j >= i - 32; j -= 2)
		{
			if (read_w(emu_game.code + j) == 0xb07c)
			{
				emu_game.fp_size = read_w(emu_game.code + j + 2);
				native_properties = NATIVE_BASE + 0x7000 +
					(type32)(type16s)read_w(emu_game.code + i + 6);
				return;
			}
		}
		if (read_l(emu_game.code + i - 6) == 0x02800000 && read_w(emu_game.code + i - 2) == 0x3fff)
		{
			emu_game.fp_size = 0x3fff;
			native_properties = NATIVE_BASE + 0x7000 +
				(type32)(type16s)read_w(emu_game.code + i + 6);
			return;
		}
	}
}

/* The dictionary, for the names of the rooms on the map (ms_item_name()),
   is found by its look: the longest run of the program's bytes that could
   all be in it, letters with or without bit 7 set (which ends a word),
   0x81 (no word) and 0x82 (end of a section), at least 1024 bytes long
   with at least 6 sections. In Wonderland (Amiga and ST) and the Amiga
   games of the Collection there is one such run, which starts with the
   first section, "THE A SOME AN FEW MOST THIS". */
static void native_find_dictionary(void)
{
	type32 i = NATIVE_BASE, end = emu_game.mem_size - NATIVE_SPARE, best = 0,
		best_length = 0;

	native_dictionary = 0;
	while (i < end)
	{
		type32 start = i, sections = 0;

		while (i < end && (((emu_game.code[i] & 0x7f) >= 0x20 && (emu_game.code[i] & 0x7f) < 0x7f) ||
			emu_game.code[i] == 0x81 || emu_game.code[i] == 0x82))
		{
			if (emu_game.code[i++] == 0x82)
				sections++;
		}
		if (i - start >= 1024 && sections >= 6 && i - start > best_length)
		{
			best = start;
			best_length = i - start;
		}
		if (i == start)
			i++;
	}
	native_dictionary = best;
}

/* Writes the block and the functions into memory. Done once, before the
   copy of memory for restarting is taken. */
void native_setup(void)
{
	type32 i;

	native_properties = 0;
	native_find_dictionary();
	if (native_amiga_setup())
		return;
	native_find_shift();
	for (i = 0; i < NATIVE_CALLS - native_shift / 4; i++)
	{
		write_l(emu_game.code + NATIVE_BLOCK + 4 * i, NATIVE_STUBS + 4 * i);
		write_w(emu_game.code + NATIVE_STUBS + 4 * i, (type16)(0xA000 + i));
		write_w(emu_game.code + NATIVE_STUBS + 4 * i + 2, 0x4E75);
	}
	native_patch_random();
	native_patch_password();
	native_find_properties();
}

/* Reads a line for the game, or a request that takes a line's place: then
   kind isn't 0. The length counts the end of a line. Returns 0 if the game
   must stop where it is, with the call still to be made: either the
   interface wants to leave, or an undo has taken the game back to an
   earlier call of this. Without command the line is no command, a file's
   name for one: no turn starts there for an undo to come back to. */
static int native_get_line(type8 line[256], type32 *line_length, type32 *line_kind,
	int command)
{
	type32 length = 0, kind = 0;
	type8 c;

	if (command)
	{
		/* First the questions about the item lists and the picture */
		type16 size;

		if ((kind = game_request(line, &size)) != 0)
		{
			*line_length = size;
			*line_kind = kind;
			return 1;
		}
	}
	ms_flush();
	rand_emu();
	/* The state to come back to is that of the game about to ask for
	   the line before this one. */
	if (command)
		save_undo();
	for (;;)
	{
		c = ms_getchar(1);
		if (request_code)
			break;
		if (c == 1)
			return 0;
		if (c == 0)
		{
			if (command && ms_undo())
			{
				undo_report(1);
				output_text("\n>");
				return 0;
			}
			undo_report(0);
			output_text("\n>");
			length = 0;
			continue;
		}
		if (c == '\n')
			break;
		if (length < 255)
			line[length++] = c;
	}
	if (request_code)
	{
		kind = request_code;
		length = request_length;
		memcpy(line, request_data, length);
		request_code = 0;
	}
	else
		length++; /* the end of the line */
	*line_length = length;
	*line_kind = kind;
	return 1;
}

static int native_read_line(void)
{
	type8 line[256];
	type32 buffer = native_long(0x34), length, kind;

	if (!native_get_line(line, &length, &kind, 1))
		return 0;
	/* The data with its last byte cleared; the pointer is moved past it. */
	if (buffer >= emu_game.mem_size || length > emu_game.mem_size - buffer)
	{
		ms_fatal("Line buffer outside memory");
		return 1;
	}
	if (length)
	{
		memcpy(emu_game.code + buffer, line, length);
		emu_game.code[buffer + length - 1] = 0;
	}
	write_l(native_block() + 0x34, buffer + length);
	write_l(native_block() + 0x38, kind);
	return 1;
}

/* One of the thirteen functions. Returns 0 if the call is to be made
   again when the game next runs. */
static int native_call(int number)
{
	type8 *block = native_block();
	type32 address = native_long(0x3c), length = native_long(0x40);
	type32 offset, d2 = read_reg(REG_D2, SIZE_LONG), d3 = read_reg(REG_D3, SIZE_LONG);
	type8 c, result;

	switch (number)
	{
	case 0:	/* Print a character */
	case 1:	/* Print a message */
		/* Output to 2 is collected for a window's title and 0xff is
		   thrown away; anything else is the text window. */
		write_reg(REG_D2, SIZE_BYTE, block[0x54]);
		write_reg(REG_D3, SIZE_BYTE, block[0x55] == 2 || block[0x55] == 0xff);
		if (number == 0 || native_long(0x4c) >= 0x800)
		{
			c = number ? block[0x4f] : block[0x53];
			/* 0x7f: the next letter is a capital */
			char_out((type8)((c & 0x7f) == 0x7f ? 0xff : c));
		}
		else
		{
			write_reg(REG_D0, SIZE_WORD, native_long(0x4c));
			emu_cpu.cflag = block[0x50] ? 0xff : 0;
			write_string();
			block[0x50] = emu_cpu.cflag;
		}
		write_reg(REG_D2, SIZE_LONG, d2);
		write_reg(REG_D3, SIZE_LONG, d3);
		break;

	case 2:	/* Load a saved game */
	case 3:	/* Save the game */
		length &= 0xffff;
		if (address >= emu_game.mem_size || length > emu_game.mem_size - address)
			result = 1;
		else if (number == 2)
		{
			result = ms_load_file(0, emu_game.code + address, (type16)length);
			if (!result)
				room_exits_clear();
			item_stale = 3;
		}
		else
			result = ms_save_file(0, emu_game.code + address, (type16)length);
		block[0x51] = result ? 0xff : 0;
		break;

	case 4:	/* Read part of the code again as it was at the start: the
		   games ask for this only to restart */
		offset = native_long(0x44);
		if (address < emu_game.mem_size && length <= emu_game.mem_size - address &&
			offset < emu_game.mem_size - NATIVE_BASE &&
			length <= emu_game.mem_size - NATIVE_BASE - offset)
			memcpy(emu_game.code + address, emu_game.restart + NATIVE_BASE + offset, length);
		room_exits_clear();
		break;

	case 5:	/* Quit */
		ms_flush();
		ms_stop();
		break;

	case 6:	/* Give the interpreter time: only asked for with 0x52 set */
		break;

	case 7:	/* Read a line */
		return native_read_line();

	case 8:	/* A side window is out of date */
		if (native_long(0x38) == 2 || native_long(0x38) == 3)
		{
			item_stale |= (type8)(native_long(0x38) == 2 ? 1 : 2);
			ms_itemschanged((type8)(native_long(0x38) == 2 ?
				MS_WINDOW_INVENTORY : MS_WINDOW_ROOM));
		}
		break;

	case 9:	/* Command packet */
		command_packet(native_long(0x34));
		break;

	case 10: /* Switch something of the interpreter's on or off, and say
	            how it is now: there is no such thing here */
		block[0x56] = 0;
		break;

	case 11: /* Two questions about the interpreter */
	case 12:
		block[0x57] = 0;
		break;
	}
	return 1;
}

/*
 * The Amiga and Atari ST releases from before Magnetic Windows
 * (loader_68k.c) are one program, the game and the machine's side of it
 * together, and have no block of functions. The loader has put opcodes
 * 0xA100 and up where the game calls for the machine, each followed by a
 * return, and a block at the program's start that says where the game
 * begins, where three of its variables are and whether the column counter
 * is a byte (the ST) or a word:
 *
 *   A100  print the character in d1. The game has done its own
 *         capitals and spacing by then, as char_out() does for the
 *         others. While the status flag is set the character belongs to
 *         the status line: the room, spaces up to a column the game
 *         compares with the column counter, the score and a new line
 *         (the Amiga) or spaces up to the screen's width (the ST).
 *         The counter is kept, and the spaces become the tab that the
 *         interface puts the score to the right with
 *   A101  read a line into the line buffer, end it with a zero and leave
 *         a1 past that
 *   A102  wait for a key and give it in d1: a line is read and its first
 *         character is the key
 *   A103  load d1 bytes at a1 from the file named at a0; d7 is 0 if that
 *         worked. A104 saves them. With a0 zero there is no name and the
 *         interface asks for one (the Mac)
 *   A105  show picture d0
 *   A106  the game is over
 *   A107  in place of the first word of the BSR to the game's line input
 *         where it reads a command: the call is made, and the line that
 *         A101 reads next is one that an undo can come back to
 */
#define NATIVE_AMIGA_MAGIC 0x4D53414F /* MSAO */

static type32 amiga_status_flag, amiga_column, amiga_line_buffer;
static type8 amiga_column_byte, amiga_status_open;
static type8 amiga_spaces, amiga_key, amiga_command;

/* Reads the block. Returns 0 if this isn't such a game. */
static int native_amiga_setup(void)
{
	type8 *block = emu_game.code + NATIVE_BASE;
	type32 size = emu_game.mem_size - NATIVE_BASE - NATIVE_SPARE;

	native_amiga = 0;
	if (size < 0x400 || read_l(block) != NATIVE_AMIGA_MAGIC)
		return 0;
	amiga_status_flag = read_l(block + 12);
	amiga_column = read_l(block + 16);
	amiga_line_buffer = read_l(block + 20);
	amiga_column_byte = read_l(block + 24) == 1;
	if (read_l(block + 4) >= size || read_l(block + 8) >= size ||
		amiga_status_flag >= size || amiga_column >= size - 1 ||
		amiga_line_buffer >= size - 0x100)
		return 0;
	amiga_status_flag += NATIVE_BASE;
	amiga_column += NATIVE_BASE;
	amiga_line_buffer += NATIVE_BASE;
	native_amiga = 1;
	/* Its random numbers come from here: see native_hook(). */
	native_random_patched = 1;
	return 1;
}

/* The Atari ST's status line has no new line at its end: it is over when
   something else is printed or read. */
static void amiga_end_status(void)
{
	if (amiga_status_open)
		ms_statuschar('\n');
	amiga_status_open = 0;
}

/* Returns 0 if the call is to be made again when the game next runs. */
static int native_amiga_call(struct m68k *cpu, int number)
{
	type8 line[256];
	type32 length, kind, name, address;
	type8 c, failed;

	switch (number)
	{
	case 0:
		c = (type8)(cpu->d[1] & 0x7f);
		if (emu_game.code[amiga_status_flag])
		{
			if (c >= ' ' && amiga_column_byte)
				emu_game.code[amiga_column]++;
			else if (c >= ' ')
				write_w(emu_game.code + amiga_column, (type16)(read_w(emu_game.code + amiga_column) + 1));
			if (c == ' ')
			{
				if (amiga_spaces < 2)
					amiga_spaces++;
				break;
			}
			if (amiga_spaces && c != '\n')
				ms_statuschar((type8)(amiga_spaces > 1 ? '\t' : ' '));
			amiga_spaces = 0;
			if (c >= ' ' || c == '\n')
			{
				ms_statuschar(c);
				amiga_status_open = c != '\n';
			}
			break;
		}
		amiga_end_status();
		if (c >= ' ' || c == '\n' || c == 8)
			ms_putchar(c);
		break;

	case 1:
		amiga_end_status();
		if (!native_get_line(line, &length, &kind, amiga_command))
			return 0;
		amiga_command = 0;
		if (kind)
			length = 1; /* a request for the Magnetic Windows games */
		memcpy(emu_game.code + amiga_line_buffer, line, length);
		emu_game.code[amiga_line_buffer + length - 1] = 0;
		cpu->a[1] = amiga_line_buffer + length;
		break;

	case 2:
		amiga_end_status();
		ms_flush();
		for (;;)
		{
			c = ms_getchar(1);
			if (c == 1)
				return 0;
			if (c == '\n')
				break;
			if (c && !amiga_key)
				amiga_key = c;
		}
		cpu->d[1] = (cpu->d[1] & 0xffffff00) | (amiga_key ? amiga_key : '\n');
		amiga_key = 0;
		break;

	case 3:
	case 4:
		name = cpu->a[0];
		address = cpu->a[1];
		length = cpu->d[1] & 0xffff;
		failed = 1;
		if (name < emu_game.mem_size && memchr(emu_game.code + name, 0, emu_game.mem_size - name) &&
			address < emu_game.mem_size && length <= emu_game.mem_size - address)
		{
			type8s *file = name && emu_game.code[name] ? (type8s *)(emu_game.code + name) : 0;

			if (number == 3)
			{
				failed = ms_load_file(file, emu_game.code + address, (type16)length);
				if (!failed)
					room_exits_clear();
				item_stale = 3;
			}
			else
				failed = ms_save_file(file, emu_game.code + address, (type16)length);
		}
		cpu->d[7] = failed ? 0xffffffff : 0;
		break;

	case 5:
		ms_showpic(cpu->d[0] & 0xffff, 1);
		break;

	case 6:
		ms_flush();
		ms_stop();
		break;

	case 7:
		amiga_command = 1;
		cpu->a[7] -= 4;
		m68k_poke32(cpu, cpu->a[7], cpu->pc + 4);
		cpu->pc += (type32)(type16s)m68k_peek16(cpu, cpu->pc + 2);
		break;

	default:
		return -1;
	}
	return 1;
}

static int native_hook(struct m68k *cpu, int vector)
{
	type32 number = (cpu->pc - NATIVE_STUBS) / 4;

	if (native_amiga && vector == M68K_LINE_A && (cpu->opcode & 0xff00) == 0xA100)
	{
		int done = native_amiga_call(cpu, cpu->opcode & 0xff);

		if (done >= 0)
		{
			if (done)
				cpu->pc += 2;
			/* As below, but not for every character. */
			if (cpu->opcode != 0xA100 && cpu->opcode != 0xA107)
				m68k_stop(cpu);
			return 1;
		}
	}
	if (!native_amiga && vector == M68K_LINE_A && cpu->pc >= NATIVE_STUBS &&
		number < NATIVE_CALLS && !(cpu->pc & 3))
	{
		if (native_call((int)number))
			cpu->pc += 2;
		/* Leave m68k_run(): the game may have ended, been replaced by
		   another or been taken back by an undo. */
		m68k_stop(cpu);
		return 1;
	}
	if (vector == M68K_LINE_A && native_random_patched &&
		cpu->pc >= NATIVE_BASE)
	{
		/* As A0F7 and A0F6 in ms_rungame() */
		if (cpu->opcode == NATIVE_RANDOM_WORD)
		{
			type32 high = rand_emu(), low;

			high = (high + (high >> 8)) & 0xff;
			low = rand_emu();
			low = (low + (low >> 8)) & 0xff;
			cpu->d[0] = (cpu->d[0] & 0xffff0000) | high << 8 | low;
			cpu->pc += 2;
			return 1;
		}
		if (cpu->opcode == NATIVE_RANDOM_RANGE)
		{
			type32 range = cpu->d[1] & 0xff;

			cpu->d[1] = (cpu->d[1] & 0xffff0000) |
				rand_emu() % (range ? range : 1);
			cpu->pc += 2;
			return 1;
		}
	}
	ms_fatal("The game's code went wrong");
	ms_stop();
	m68k_stop(cpu);
	return 1;
}

/* Starts the game from its beginning. */
void native_reset(void)
{
	m68k_init(&native_cpu, emu_game.code, emu_game.mem_size);
	native_cpu.hook = native_hook;
	/* Corruption asks for the exits of room 0 when the player leaves the
	   ambulance, and reads them from far outside its memory. */
	native_cpu.empty_reads = 1;
	/* The game is entered at its first byte with a return address, which
	   it throws away, and the address of the block on the stack. */
	native_cpu.a[7] = NATIVE_STACK - 8;
	write_l(emu_game.code + NATIVE_STACK - 8, NATIVE_STUBS + 4 * 5);
	write_l(emu_game.code + NATIVE_STACK - 4, NATIVE_BLOCK);
	native_cpu.pc = NATIVE_BASE;
	native_started = 0;
	if (native_amiga)
	{
		native_cpu.a[7] = NATIVE_STACK;
		native_cpu.pc = NATIVE_BASE + read_l(emu_game.code + NATIVE_BASE + 4);
		native_cpu.a[4] = native_cpu.a[6] = NATIVE_BASE + read_l(emu_game.code + NATIVE_BASE + 8);
		amiga_spaces = amiga_key = amiga_command = amiga_status_open = 0;
	}
}

type8 native_run(void)
{
	if (!native_started)
	{
		/* Not sooner: the interface may set the seed after ms_init().
		   A game that gets its random numbers from here makes no use
		   of it. */
		if (!native_random_patched)
			write_l(native_block() + 0x48, rand_emu());
		native_started = 1;
	}
	native_cpu.state = M68K_RUNNING;
	if (m68k_run(&native_cpu, 2000) == M68K_HALTED && emu_cpu.running)
	{
		ms_fatal("The game's code went wrong");
		ms_stop();
	}
	emu_cpu.i_count++;
	return emu_cpu.running;
}

