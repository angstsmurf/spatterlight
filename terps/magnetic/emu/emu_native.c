/*
 * emu_native.c -- Magnetic Windows games in 68000 machine code (version 5)
 *
 * See emu.c for the authors and the licence.
 */

#include "emu_internal.h"

/* 68000 opcodes the patches write. */
enum { OP_RTS = 0x4E75, OP_NOP = 0x4E71 };

/* The 68000 games keep their variables at a4, which points this far into
   the code. */
#define A4_OFFSET 0x7000

/* The processor of a game in 68000 machine code. Undo keeps its registers
   in struct undo_cpu. */
struct m68k native_cpu;

static struct
{
	type32 shift;		/* see below */
	type8 random_patched;	/* see native_patch_random() */
	type8 started;		/* the game has its seed and runs */
} native;

/*
 * Magnetic Windows on the Amiga and the Atari ST.
 *
 * There the game is not the subset of 68000 code that the rest of this
 * file interprets but an ordinary program for the machine's processor
 * (m68k.c runs it), and it doesn't reach its interpreter through line A
 * opcodes. Instead it is called with a pointer to a block on the stack.
 * The block starts with the addresses of thirteen functions of the
 * interpreter, which the game calls with every register saved; arguments
 * and results are passed in the rest of the block (enum native_arg).
 *
 * This was read from the Amiga interpreter of the Magnetic Scrolls
 * Collection (the file "game"). Here the functions are single line A
 * opcodes, placed below the game, which the hook catches.
 *
 * Wonderland is older and knows only the first eleven functions, so
 * everything after them is 8 bytes nearer the start of its block: its
 * line buffer is at 0x2c and its seed at 0x40. native.shift is that
 * distance, and native_block() is the block's address less it, so that
 * the offsets of enum native_arg hold for both.
 */

/* The arguments and results in the block. */
enum native_arg
{
	NB_BUFFER = 0x34,	/* long: address of a line buffer or a command packet */
	NB_KIND = 0x38,		/* long: kind of request read; which side window is
				   out of date */
	NB_ADDRESS = 0x3c,	/* long: address and */
	NB_LENGTH = 0x40,	/* long: length of memory to save, load or read again */
	NB_OFFSET = 0x44,	/* long: offset in the code, for reading again */
	NB_SEED = 0x48,		/* long: seed for the random numbers, set before
				   the game starts */
	NB_MESSAGE = 0x4c,	/* long: message number */
	NB_GO_ON = 0x50,	/* byte: 0xff to go on with the last message; set
				   to 0xff if the message stopped at " @" */
	NB_RESULT = 0x51,	/* byte: result of saving or loading: 0 done,
				   0xff failed */
	NB_CHAR = 0x53,		/* byte: character to print */
	NB_NO_PLURAL = 0x54,	/* byte: not 0 to leave out the plural "s" that
				   "@" stands for */
	NB_OUTPUT = 0x55,	/* byte: where the output goes */
	NB_SWITCH = 0x56,	/* byte: calls 10, 11 and 12 answer here and */
	NB_ANSWER = 0x57	/*       here; see native_call() */
};

#define NATIVE_BLOCK	0x400	/* the block */
#define NATIVE_STUBS	0x500	/* the functions: an opcode and rts each */
#define NATIVE_STACK	0xF000	/* top of the stack */

/* The functions, by their place in the block. */
enum
{
	CALL_PRINT_CHAR, CALL_PRINT_MESSAGE, CALL_LOAD, CALL_SAVE,
	CALL_REREAD,		/* read part of the code again */
	CALL_QUIT,
	CALL_IDLE,		/* give the interpreter time: only asked for
				   with byte 0x52 of the block set */
	CALL_READ_LINE,
	CALL_ITEMS_CHANGED,	/* a side window is out of date */
	CALL_PACKET,		/* command packet */
	CALL_SWITCH,		/* switch something of the interpreter's on or
				   off, and say how it is now */
	CALL_QUESTION_1, CALL_QUESTION_2, /* about the interpreter */
	NATIVE_CALLS
};

/* Where the offsets of the Collection's block are counted from. */
static type8 *native_block(void)
{
	return emu_game.code + NATIVE_BLOCK - native.shift;
}

static type32 native_long(type32 offset)
{
	return read_l(native_block() + offset);
}

/* The words of an instruction sequence to look for. The high half of each
   has the bits that can be anything. */
#define ANY	 0xffff0000	/* a word: an address or a number */
#define ANY_LOW	 0x00ff0000	/* or-ed with a word: its low byte */

/* The end of the program in memory. */
static type32 native_code_end(void)
{
	return emu_game.mem_size - NATIVE_SPARE;
}

/* The address of the first sequence of count words like pattern at from or
   later, or 0. */
static type32 native_find(type32 from, const type32 *pattern, type32 count)
{
	type32 i, j, end = native_code_end();

	for (i = from; i + 2 * count <= end; i += 2)
	{
		for (j = 0; j < count; j++)
			if ((read_w(emu_game.code + i + 2 * j) ^ pattern[j]) & ~(pattern[j] >> 16) & 0xffff)
				break;
		if (j == count)
			return i;
	}
	return 0;
}

#define NATIVE_FIND(from, pattern) \
	native_find(from, pattern, sizeof(pattern) / sizeof(pattern[0]))

/* Which block the game expects is told from where it fetches the seed as
   it starts: `movea.l -$6fe4(a4),a0` / `move.l $48(a0),...`, or $40 in
   Wonderland. */
static void native_find_shift(void)
{
	static const type32 fetch[] = {0x206c, 0x901c, 0x2968, 0x0000 | ANY_LOW};
	type32 i = NATIVE_FIND(NATIVE_BASE, fetch);

	native.shift = i && emu_game.code[i + 7] == 0x40 ? 8 : 0;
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

static void native_patch_random(void)
{
	/* The bsr.s goes back, by an even distance. */
	static const type32 range[] = {0x3f00, 0x6180 | 0x7e0000, 0xc2c0,
		0x4841, 0x0241, 0x00ff, 0x301f, 0x4e75};
	type32 i, j, word, variables;

	native.random_patched = 0;
	for (i = NATIVE_BASE; (i = NATIVE_FIND(i, range)) != 0; i += 2)
	{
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
		write_w(emu_game.code + j, OP_RTS);
		write_w(emu_game.code + word, NATIVE_RANDOM_WORD);
		write_w(emu_game.code + word + 2, OP_RTS);
		write_w(emu_game.code + i, NATIVE_RANDOM_RANGE);
		write_w(emu_game.code + i + 2, OP_RTS);
		native.random_patched = 1;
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
	static const type32 ask[] = {0x48e7, 0xfffe, 0x6100, ANY, 0x4a01,
		0x660a, 0x41ec, ANY, 0x610e, 0x6100, ANY, 0x50ec};
	/* Wonderland asks once, when the score first passes 100:
	   `cmpi.w #100,score` / `bhi.b` over an `rts` / `tst.b asked` /
	   `bne.b` back to the rts / `st asked`. The cracked copies take out
	   the first branch, but restoring a game comes in after it, at the
	   `tst.b`, and asks if this game hasn't yet. So the `bne.b` becomes a
	   `bra.b`: neither way asks. */
	static const type32 ask_once[] = {0x0c6c, 0x0064, ANY, 0x6202, 0x4e75,
		0x4a2c, ANY, 0x66f8, 0x50ec};
	type32 i, j;

	if ((i = NATIVE_FIND(NATIVE_BASE, ask)) != 0)
	{
		for (j = i + 4; j < i + 22; j += 2)
			write_w(emu_game.code + j, OP_NOP);
	}
	else if ((i = NATIVE_FIND(NATIVE_BASE, ask_once)) != 0)
		write_w(emu_game.code + i + 14, 0x60f8);
}

/* The table of object records is found from the routine that looks one
   up: `cmp.w #count,d0` ... `mulu.w #14,d0` / `lea table(a4),a0` /
   `adda.l d0,a0`, where a4 is 0x7000 past the start of the code. Guild in
   the Collection has no comparison, only the `andi.l #$3fff,d0` that goes
   before the multiplication, so there any number that fits counts. */
static void native_find_properties(void)
{
	static const type32 look_up[] = {0xc0fc, OBJECT_RECORD_SIZE, 0x41ec, ANY,
		0xd1c0};
	type32 i, j;

	for (i = NATIVE_BASE + 32; (i = NATIVE_FIND(i, look_up)) != 0; i += 2)
	{
		type16 count;

		for (j = i - 4; j >= i - 32 && read_w(emu_game.code + j) != 0xb07c; j -= 2)
			;
		if (j >= i - 32)
			count = read_w(emu_game.code + j + 2);
		else if (read_l(emu_game.code + i - 6) == 0x02800000 &&
			read_w(emu_game.code + i - 2) == OBJECT_NUMBER)
			count = OBJECT_NUMBER;
		else
			continue;
		emu_game.fp_size = count;
		emu_game.properties = NATIVE_BASE + A4_OFFSET +
			(type32)(type16s)read_w(emu_game.code + i + 6);
		return;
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
	type32 i = NATIVE_BASE, end = native_code_end(), best = 0,
		best_length = 0;

	while (i < end)
	{
		type32 start = i, sections = 0;

		while (i < end && (((emu_game.code[i] & 0x7f) >= 0x20 && (emu_game.code[i] & 0x7f) < 0x7f) ||
			emu_game.code[i] == DICT_NO_WORD || emu_game.code[i] == DICT_SECTION_END))
		{
			if (emu_game.code[i++] == DICT_SECTION_END)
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
	emu_game.native_dictionary = best;
}

/* Sets the game's "graphics on" flag, for graphics_on_at_start(). Its
   GRAPHICS command is "pea ...(pc); jsr print(a4); message number;
   lea flag(a4),a0; bsr ...; tst.b (a0); beq". */
void native_graphics_on(void)
{
	static const type32 command[] = {0x487a, ANY, 0x4eac, ANY, ANY, 0x41ec,
		ANY, 0x6100, ANY, 0x4a10, 0x6700 | ANY_LOW};
	type32 i, flag;

	if (native_amiga)
		return; /* it shows its pictures unasked */
	if (!(i = NATIVE_FIND(NATIVE_BASE, command)))
		return;
	flag = NATIVE_BASE + A4_OFFSET + (type32)(type16s)read_w(emu_game.code + i + 12);
	if (flag < native_code_end())
		emu_game.code[flag] = 0xff;
}

/* Writes the block and the functions into memory. Done once, before the
   copy of memory for restarting is taken. */
void native_setup(void)
{
	type32 i;

	native_find_dictionary();
	if (native_amiga_setup())
	{
		/* Its random numbers come from here: see native_hook(). */
		native.random_patched = 1;
		return;
	}
	native_find_shift();
	for (i = 0; i < NATIVE_CALLS - native.shift / 4; i++)
	{
		write_l(emu_game.code + NATIVE_BLOCK + 4 * i, NATIVE_STUBS + 4 * i);
		write_w(emu_game.code + NATIVE_STUBS + 4 * i, (type16)(0xA000 + i));
		write_w(emu_game.code + NATIVE_STUBS + 4 * i + 2, OP_RTS);
	}
	native_patch_random();
	native_patch_password();
	native_find_properties();
}

/* Reads a line for the game (emu_native_amiga.c's too), or a request that
   takes a line's place: then kind isn't 0. The length counts the end of a
   line. Returns 0 if the game must stop where it is, with the call still to
   be made: either the interface wants to leave, or an undo has taken the
   game back to an earlier call of this. Without command the line is no
   command, a file's name for one: no turn starts there for an undo to come
   back to. */
int native_get_line(type8 line[256], type32 *line_length, type32 *line_kind,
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
		if (request_pending())
			break;
		if (c == 1)
			return 0;
		if (c == 0)
		{
			if (command && undo_turn())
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
	if (request_pending())
	{
		type16 size;

		kind = take_request(line, &size);
		length = size;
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
	type32 buffer = native_long(NB_BUFFER), length, kind;

	if (!native_get_line(line, &length, &kind, 1))
		return 0;
	/* The data with its last byte cleared; the pointer is moved past it. */
	if (buffer >= emu_game.mem_size || length > emu_game.mem_size - buffer)
		ms_fatal("Line buffer outside memory");
	if (length)
	{
		memcpy(emu_game.code + buffer, line, length);
		emu_game.code[buffer + length - 1] = 0;
	}
	write_l(native_block() + NB_BUFFER, buffer + length);
	write_l(native_block() + NB_KIND, kind);
	return 1;
}

/* Call 0 prints a character. Call 1 (message set) prints a message by its
   number, or a character if the number is 0x800 or more. */
static void native_print(int message)
{
	type8 *block = native_block();
	/* Output to 2 is collected for a window's title and 0xff is
	   thrown away; anything else is the text window. */
	int channel = block[NB_OUTPUT] == 2 || block[NB_OUTPUT] == 0xff;
	int no_plural = block[NB_NO_PLURAL];
	type8 c;

	if (!message || native_long(NB_MESSAGE) >= 0x800)
	{
		c = message ? block[NB_MESSAGE + 3] : block[NB_CHAR];
		/* 0x7f: the next letter is a capital */
		char_out((type8)((c & 0x7f) == 0x7f ? 0xff : c), channel, no_plural);
	}
	else
	{
		write_reg(REG_D0, SIZE_WORD, native_long(NB_MESSAGE));
		emu_cpu.cflag = block[NB_GO_ON] ? 0xff : 0;
		write_string(channel, no_plural);
		block[NB_GO_ON] = emu_cpu.cflag;
	}
}

/* The length bytes of memory at an address the game gave, or 0 if they are
   not all in it. */
type8 *native_range(type32 address, type32 length)
{
	if (address >= emu_game.mem_size || length > emu_game.mem_size - address)
		return 0;
	return emu_game.code + address;
}

/* Calls 2 and 3: loads or saves the memory the block gives. */
static void native_load_save(int load)
{
	type32 length = native_long(NB_LENGTH) & 0xffff;
	type8 failed = game_file(load, 0, native_range(native_long(NB_ADDRESS), length), (type16)length);

	native_block()[NB_RESULT] = failed ? 0xff : 0;
}

/* Call 4: reads part of the code again as it was at the start. The games
   ask for this only to restart. */
static void native_reread(void)
{
	type32 length = native_long(NB_LENGTH), offset = native_long(NB_OFFSET);
	type8 *to = native_range(native_long(NB_ADDRESS), length);

	if (!to || offset >= emu_game.mem_size - NATIVE_BASE ||
		length > emu_game.mem_size - NATIVE_BASE - offset)
		ms_fatal("restart from outside the game");
	memcpy(to, emu_game.restart + NATIVE_BASE + offset, length);
	room_exits_clear();
}

/* One of the thirteen functions. Returns 0 if the call is to be made
   again when the game next runs. */
static int native_call(int number)
{
	type8 *block = native_block();

	switch (number)
	{
	case CALL_PRINT_CHAR:
	case CALL_PRINT_MESSAGE:
		native_print(number == CALL_PRINT_MESSAGE);
		break;

	case CALL_LOAD:
	case CALL_SAVE:
		native_load_save(number == CALL_LOAD);
		break;

	case CALL_REREAD:
		native_reread();
		break;

	case CALL_QUIT:
		ms_flush();
		ms_stop();
		break;

	case CALL_IDLE:
		break;

	case CALL_READ_LINE:
		return native_read_line();

	case CALL_ITEMS_CHANGED:
		items_changed(native_long(NB_KIND));
		break;

	case CALL_PACKET:
		command_packet(native_long(NB_BUFFER));
		break;

	case CALL_SWITCH: /* there is no such thing here */
		block[NB_SWITCH] = 0;
		break;

	case CALL_QUESTION_1:
	case CALL_QUESTION_2:
		block[NB_ANSWER] = 0;
		break;
	}
	return 1;
}

/* The opcodes native_patch_random() puts in, as A0F7 and A0F6 in
   do_line_a(). Returns 0 if the instruction isn't one. */
static int native_random(struct m68k *cpu)
{
	if (!native.random_patched || cpu->pc < NATIVE_BASE)
		return 0;
	if (cpu->opcode == NATIVE_RANDOM_WORD)
	{
		type32 high = rand_byte();

		cpu->d[0] = (cpu->d[0] & 0xffff0000) | high << 8 | rand_byte();
	}
	else if (cpu->opcode == NATIVE_RANDOM_RANGE)
		cpu->d[1] = (cpu->d[1] & 0xffff0000) | rand_below(cpu->d[1] & 0xff);
	else
		return 0;
	cpu->pc += 2;
	return 1;
}

/* A line A opcode of the game's calls for the machine. Returns 0 if it
   isn't one. */
static int native_machine_call(struct m68k *cpu)
{
	type32 number = (cpu->pc - NATIVE_STUBS) / 4;
	int done, stop = 1;

	if (native_amiga)
	{
		if ((cpu->opcode & 0xff00) != 0xA100)
			return 0;
		done = native_amiga_call(cpu, cpu->opcode & 0xff, &stop);
		if (done < 0)
			return 0;
	}
	else
	{
		if (cpu->pc < NATIVE_STUBS || number >= NATIVE_CALLS || (cpu->pc & 3))
			return 0;
		done = native_call((int)number);
	}
	if (done)
		cpu->pc += 2;
	/* Leave m68k_run(): the game may have ended, been replaced by another
	   or been taken back by an undo. */
	if (stop)
		m68k_stop(cpu);
	return 1;
}

static int native_hook(struct m68k *cpu, int vector)
{
	if (vector == M68K_LINE_A && (native_machine_call(cpu) || native_random(cpu)))
		return 1;
	ms_fatal("The game's code went wrong");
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
	write_l(emu_game.code + NATIVE_STACK - 8, NATIVE_STUBS + 4 * CALL_QUIT);
	write_l(emu_game.code + NATIVE_STACK - 4, NATIVE_BLOCK);
	native_cpu.pc = NATIVE_BASE;
	native.started = 0;
	if (native_amiga)
		native_amiga_reset(NATIVE_STACK);
}

type8 native_run(void)
{
	if (!native.started)
	{
		/* Not sooner: the interface may set the seed after ms_init().
		   A game that gets its random numbers from here makes no use
		   of it. */
		if (!native.random_patched)
			write_l(native_block() + NB_SEED, rand_emu());
		native.started = 1;
	}
	native_cpu.state = M68K_RUNNING;
	if (m68k_run(&native_cpu, 2000) == M68K_HALTED && emu_cpu.running)
		ms_fatal("The game's code went wrong");
	emu_cpu.i_count++;
	return emu_cpu.running;
}

