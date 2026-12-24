/*
 * emu_native_amiga.c -- the machine's side of the Amiga and Atari ST
 * releases from before Magnetic Windows (version 5 by the .mag header)
 *
 * See emu.c for the authors and the licence.
 */

#include "emu_internal.h"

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
enum
{
	AMIGA_PRINT, AMIGA_READ_LINE, AMIGA_WAIT_KEY, AMIGA_LOAD, AMIGA_SAVE,
	AMIGA_PICTURE, AMIGA_QUIT, AMIGA_COMMAND
};

#define NATIVE_AMIGA_MAGIC MS_FOURCC('M', 'S', 'A', 'O')

type8 native_amiga;

static struct
{
	/* From the block: where the game's variables are in memory, and
	   whether the column is a byte */
	type32 status_flag, column, line_buffer;
	type8 column_byte;

	type8 status_open;	/* the status line has no new line yet */
	type8 spaces;		/* in the status line: none, one or more */
	type8 key;		/* the one amiga_wait_key() has to give */
	type8 command;		/* the next line read is a command (A107) */
} amiga;

/* Reads the block. Returns 0 if this isn't such a game. */
int native_amiga_setup(void)
{
	type8 *block = emu_game.code + NATIVE_BASE;
	type32 size = emu_game.mem_size - NATIVE_BASE - NATIVE_SPARE;

	native_amiga = 0;
	if (size < 0x400 || read_l(block) != NATIVE_AMIGA_MAGIC)
		return 0;
	amiga.status_flag = read_l(block + 12);
	amiga.column = read_l(block + 16);
	amiga.line_buffer = read_l(block + 20);
	amiga.column_byte = read_l(block + 24) == 1;
	if (read_l(block + 4) >= size || read_l(block + 8) >= size ||
		amiga.status_flag >= size || amiga.column >= size - 1 ||
		amiga.line_buffer >= size - 0x100)
		return 0;
	amiga.status_flag += NATIVE_BASE;
	amiga.column += NATIVE_BASE;
	amiga.line_buffer += NATIVE_BASE;
	native_amiga = 1;
	return 1;
}

/* The Atari ST's status line has no new line at its end: it is over when
   something else is printed or read. */
static void amiga_end_status(void)
{
	if (amiga.status_open)
		ms_statuschar('\n');
	amiga.status_open = 0;
}

/* A100: a character, for the status line while the game's flag says so
   (its spaces counted into one, or a tab for more), else the story. */
static void amiga_print(type8 c)
{
	if (emu_game.code[amiga.status_flag])
	{
		if (c >= ' ' && amiga.column_byte)
			emu_game.code[amiga.column]++;
		else if (c >= ' ')
			write_w(emu_game.code + amiga.column, (type16)(read_w(emu_game.code + amiga.column) + 1));
		if (c == ' ')
		{
			if (amiga.spaces < 2)
				amiga.spaces++;
			return;
		}
		if (amiga.spaces && c != '\n')
			ms_statuschar((type8)(amiga.spaces > 1 ? '\t' : ' '));
		amiga.spaces = 0;
		if (c >= ' ' || c == '\n')
		{
			ms_statuschar(c);
			amiga.status_open = c != '\n';
		}
		return;
	}
	amiga_end_status();
	if (c >= ' ' || c == '\n' || c == 8)
		ms_putchar(c);
}

/* A101: a line into the game's buffer, a1 moved past it. */
static int amiga_read_line(struct m68k *cpu)
{
	type8 line[256];
	type32 length, kind;

	amiga_end_status();
	if (!native_get_line(line, &length, &kind, amiga.command))
		return 0;
	amiga.command = 0;
	if (kind)
		length = 1; /* requests are for Magnetic Windows: empty line */
	memcpy(emu_game.code + amiga.line_buffer, line, length);
	emu_game.code[amiga.line_buffer + length - 1] = 0;
	cpu->a[1] = amiga.line_buffer + length;
	return 1;
}

/* A102: waits for return, and gives the first key typed before it. */
static int amiga_wait_key(struct m68k *cpu)
{
	type8 c;

	amiga_end_status();
	ms_flush();
	for (;;)
	{
		c = ms_getchar(1);
		if (c == 1)
			return 0;
		if (c == '\n')
			break;
		if (c && !amiga.key)
			amiga.key = c;
	}
	cpu->d[1] = (cpu->d[1] & 0xffffff00) | (amiga.key ? amiga.key : '\n');
	amiga.key = 0;
	return 1;
}

/* A103 loads and A104 saves: the file named at a0 (none if empty), the
   memory at a1, d1 bytes long. d7 is 0 if it worked. */
static void amiga_load_save(struct m68k *cpu, int load)
{
	type32 name = cpu->a[0], length = cpu->d[1] & 0xffff;
	const char *file = 0;
	type8 *memory = 0;

	if (name < emu_game.mem_size && memchr(emu_game.code + name, 0, emu_game.mem_size - name))
	{
		if (name && emu_game.code[name])
			file = (const char *)(emu_game.code + name);
		memory = native_range(cpu->a[1], length);
	}
	cpu->d[7] = game_file(load, file, memory, (type16)length) ? 0xffffffff : 0;
}

/* Returns 0 if the call is to be made again when the game next runs, -1
   if number isn't one. stop is set to 0 for the calls that come often and
   leave the game where it is. */
int native_amiga_call(struct m68k *cpu, int number, int *stop)
{
	*stop = number != AMIGA_PRINT && number != AMIGA_COMMAND;
	switch (number)
	{
	case AMIGA_PRINT:
		amiga_print((type8)(cpu->d[1] & 0x7f));
		break;

	case AMIGA_READ_LINE:
		return amiga_read_line(cpu);

	case AMIGA_WAIT_KEY:
		return amiga_wait_key(cpu);

	case AMIGA_LOAD:
	case AMIGA_SAVE:
		amiga_load_save(cpu, number == AMIGA_LOAD);
		break;

	case AMIGA_PICTURE:
		ms_showpic(cpu->d[0] & 0xffff, 1);
		break;

	case AMIGA_QUIT:
		ms_flush();
		ms_stop();
		break;

	case AMIGA_COMMAND:
		amiga.command = 1;
		cpu->a[7] -= 4;
		m68k_poke32(cpu, cpu->a[7], cpu->pc + 4);
		cpu->pc += (type32)(type16s)m68k_peek16(cpu, cpu->pc + 2);
		break;

	default:
		return -1;
	}
	return 1;
}

/* Starts the game: at the address the block gives, a4 and a6 at its
   variables and the stack at stack. */
void native_amiga_reset(type32 stack)
{
	native_cpu.a[7] = stack;
	native_cpu.pc = NATIVE_BASE + read_l(emu_game.code + NATIVE_BASE + 4);
	native_cpu.a[4] = native_cpu.a[6] = NATIVE_BASE + read_l(emu_game.code + NATIVE_BASE + 8);
	amiga.spaces = amiga.key = amiga.command = amiga.status_open = 0;
}
