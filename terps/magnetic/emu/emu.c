/****************************************************************************\
*
* Magnetic - Magnetic Scrolls Interpreter.
*
* Written by Niclas Karlsson <nkarlsso@abo.fi>,
*            David Kinder <davidk@davidkinder.co.uk>,
*            Stefan Meier <Stefan.Meier@if-legends.org> and
*            Paul David Doherty <pdd@if-legends.org>
*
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
*
* The version history is in HISTORY.md.
*
\****************************************************************************/

#include <stdarg.h>
#include "emu_internal.h"

struct emu_cpu emu_cpu;
struct emu_game emu_game;

/* The instruction being run: its two bytes, the fields decoded from them
   (see set_info()), and its operands (see get_arg() and set_arg1()). */
static struct
{
	type8 byte1, byte2;
	type8 regnr, admode, opsize;
	type8 *arg1, *arg2;	/* where the operands are */
	type8 is_reversible;	/* arg1 is in the game's memory, */
	type32 arg1i;		/* at this address */
	type8 tmparg[4];	/* for an operand that is in neither memory nor
				   a register */
} ins;

static type32 rseed = 0;


#ifdef EMU_LOGGING
#ifndef LOG_FILE
#error LOG_FILE must be defined to be the name of the log file.
#endif

static FILE *dbg_log;

void log_open(void)
{
	if (!dbg_log)
		dbg_log = fopen(LOG_FILE, "wt");
}

void out(char *format,...)
{
	va_list a;

	va_start(a, format);
	vfprintf(dbg_log, format, a);
	va_end(a);
}

void out2(char *format,...)
{
	va_list a;

	va_start(a, format);
	vfprintf(dbg_log, format, a);
	va_end(a);
	fflush(dbg_log);
}
#endif

/* Convert virtual pointer to effective pointer */
type8 *effective(type32 ptr)
{
	if ((emu_game.version < 4) && (emu_game.mem_size == 0x10000))
		return &(emu_game.code[ptr & 0xffff]);
	if (ptr >= emu_game.mem_size)
		ms_fatal("Outside memory experience");
	return &(emu_game.code[ptr]);
}

/* Standard rand - for equal cross-platform behaviour */

void ms_seed(type32 seed)
{
#if defined(SPATTERLIGHT)
	rseed = spatterlight_rseed(seed);
#else
	rseed = seed;
#endif
}

type32 rand_emu(void)
{
	rseed = 1103515245L * rseed + 12345L;
	return rseed & 0x7fffffffL;
}

/* A0F7's random byte: the two low bytes of a number added. */
type8 rand_byte(void)
{
	type32 r = rand_emu();

	return (type8)(r + (r >> 8));
}

/* A0F6's random number from 0 to n - 1, or 0 if n is 0. */
type32 rand_below(type32 n)
{
	return rand_emu() % (n ? n : 1);
}


type8 ms_is_running(void)
{
	return emu_cpu.running;
}

type8 ms_is_magwin(void)
{
	/* Version 4 or 5, but for the version 5 games that are releases from
	   before Magnetic Windows, run as the machine's own program: see
	   native_amiga_call(). */
	return (emu_game.version >= 4 && !native_amiga) ? 1 : 0;
}

void ms_stop(void)
{
	emu_cpu.running = 0;
}


/* Clears the registers and flags, points the stack at the top of memory
   and the program counter at the start of the code, as at the start of a
   game. */
void reset_cpu(void)
{
	type32 i;

	for (i = 0; i < 8; i++)
		emu_cpu.dreg[i] = emu_cpu.areg[i] = 0;
	write_reg(REG_A7, SIZE_LONG, 0xfffe);	/* Stack-pointer, -2 due to MS-DOS segments */
	emu_cpu.pc = 0;
	emu_cpu.zflag = emu_cpu.nflag = emu_cpu.cflag = emu_cpu.vflag = 0;
	emu_cpu.i_count = 0;
	emu_cpu.running = 1;
	if (emu_game.version == 5)
		native_reset();
}



void ms_status(void)
{
	int j;

	fprintf(stderr, "D0:");
	for (j = 0; j < 8; j++)
		fprintf(stderr, " %8.8lx", (long) read_reg(j, SIZE_LONG));
	fprintf(stderr, "\nA0:");
	for (j = 0; j < 8; j++)
		fprintf(stderr, " %8.8lx", (long) read_reg(REG_A0 + j, SIZE_LONG));
	fprintf(stderr, "\nPC=%5.5lx ZCNV=%d%d%d%d - %ld instructions\n",
		(long) emu_cpu.pc, emu_cpu.zflag & 1, emu_cpu.cflag & 1, emu_cpu.nflag & 1, emu_cpu.vflag & 1, (long) emu_cpu.i_count);
}

type32 ms_count(void)
{
	return emu_cpu.i_count;
}

/* align register pointer for word/byte accesses */

static type8 *reg_align(type8 * ptr, type8 size)
{
	if (size == SIZE_WORD)
		ptr += 2;
	if (size == SIZE_BYTE)
		ptr += 3;
	return ptr;
}

type32 read_reg(int i, int s)
{
	type8 *ptr;

	if (i > 15)
		ms_fatal("invalid register in read_reg");
	if (i < 8)
		ptr = (type8 *) & emu_cpu.dreg[i];
	else
		ptr = (type8 *) & emu_cpu.areg[i - 8];

	switch (s)
	{
	case SIZE_BYTE:
		return reg_align(ptr, SIZE_BYTE)[0];
	case SIZE_WORD:
		return read_w(reg_align(ptr, SIZE_WORD));
	default:
		return read_l(ptr);
	}
}

void write_reg(int i, int s, type32 val)
{
	type8 *ptr;

	if (i > 15)
		ms_fatal("invalid register in write_reg");
	if (i < 8)
		ptr = (type8 *) & emu_cpu.dreg[i];
	else
		ptr = (type8 *) & emu_cpu.areg[i - 8];

	switch (s)
	{
	case SIZE_BYTE:
		reg_align(ptr, SIZE_BYTE)[0] = (type8)val;
		break;
	case SIZE_WORD:
		write_w(reg_align(ptr, SIZE_WORD), (type16)val);
		break;
	default:
		write_l(ptr, val);
		break;
	}
}

/* extract addressing mode information [1c6f] */

static void set_info(type8 b)
{
	ins.regnr = (type8)(b & 0x07);
	ins.admode = (type8)((b >> 3) & 0x07);
	ins.opsize = (type8)(b >> 6);
}

/* read a word and increase pc */

static void read_word(void)
{
	type8 *epc;

	epc = effective(emu_cpu.pc);
	ins.byte1 = epc[0];
	ins.byte2 = epc[1];
	emu_cpu.pc += 2;
}

/* get addressing mode and set arg1 [1c84] */

static void set_arg1(void)
{
	type8 tmp[2], l1c;

	ins.is_reversible = 1;
	switch (ins.admode)
	{
	case 0:
		ins.arg1 = reg_align((type8 *) & emu_cpu.dreg[ins.regnr], ins.opsize);	/* Dx */
		ins.is_reversible = 0;
		LOG((" d%.1d", ins.regnr));
		break;
	case 1:
		ins.arg1 = reg_align((type8 *) & emu_cpu.areg[ins.regnr], ins.opsize);	/* Ax */
		ins.is_reversible = 0;
		LOG((" a%.1d", ins.regnr));
		break;
	case 2:
		ins.arg1i = read_reg(REG_A0 + ins.regnr, SIZE_LONG);		/* (Ax) */
		LOG((" (a%.1d)", ins.regnr));
		break;
	case 3:
		ins.arg1i = read_reg(REG_A0 + ins.regnr, SIZE_LONG);		/* (Ax)+ */
		write_reg(REG_A0 + ins.regnr, SIZE_LONG, read_reg(REG_A0 + ins.regnr, SIZE_LONG) + (1 << ins.opsize));
		LOG((" (a%.1d)+", ins.regnr));
		break;
	case 4:
		write_reg(REG_A0 + ins.regnr, SIZE_LONG, read_reg(REG_A0 + ins.regnr, SIZE_LONG) - (1 << ins.opsize));
		ins.arg1i = read_reg(REG_A0 + ins.regnr, SIZE_LONG);		/* -(Ax) */
		LOG((" -(a%.1d)", ins.regnr));
		break;
	case 5:
		{
			type16s i = (type16s) read_w(effective(emu_cpu.pc));
			ins.arg1i = read_reg(REG_A0 + ins.regnr, SIZE_LONG) + i;
			emu_cpu.pc += 2;	/* offset.w(Ax) */
			LOG((" %X(a%.1d)", i, ins.regnr));
		}
		break;
	case 6:
		tmp[0] = ins.byte1;
		tmp[1] = ins.byte2;
		read_word();	/* offset.b(Ax, Dx/Ax) [1d1c] */
		LOG((" %.2X(a%.1d,", (int) ins.byte2, ins.regnr));
		ins.arg1i = read_reg(ins.regnr + 8, SIZE_LONG) + (type8s) ins.byte2;
		LOG(((ins.byte1 >> 4) > 8 ? "a%.1d" : "d%.1d",
			(ins.byte1 >> 4) > 8 ? (ins.byte1 >> 4) - 8 : ins.byte1 >> 4));
		if (ins.byte1 & 0x08)
		{
			LOG((".l)"));
			ins.arg1i += (type32s) read_reg(ins.byte1 >> 4, SIZE_LONG);
		}
		else
		{
			LOG((".w)"));
			ins.arg1i += (type16s) read_reg(ins.byte1 >> 4, SIZE_WORD);
		}
		ins.byte1 = tmp[0];
		ins.byte2 = tmp[1];
		break;
	case 7:		/* specials */
		switch (ins.regnr)
		{
		case 0:
			ins.arg1i = read_w(effective(emu_cpu.pc));	/* $xxxx.W */
			emu_cpu.pc += 2;
			LOG((" %.4X.w", ins.arg1i));
			break;
		case 1:
			ins.arg1i = read_l(effective(emu_cpu.pc));	/* $xxxx */
			emu_cpu.pc += 4;
			LOG((" %.4X", ins.arg1i));
			break;
		case 2:
			ins.arg1i = (type16s) read_w(effective(emu_cpu.pc)) + emu_cpu.pc;	/* $xxxx(PC) */
			emu_cpu.pc += 2;
			LOG((" %.4X(pc)", ins.arg1i));
			break;
		case 3:
			l1c = effective(emu_cpu.pc)[0];		/* $xx(PC,A/Dx) */
			LOG((" ???2"));
			if (l1c & 0x08)
				ins.arg1i = emu_cpu.pc + (type32s) read_reg(l1c >> 4, SIZE_LONG);
			else
				ins.arg1i = emu_cpu.pc + (type16s) read_reg(l1c >> 4, SIZE_WORD);
			l1c = effective(emu_cpu.pc)[1];
			emu_cpu.pc += 2;
			ins.arg1i += (type8s) l1c;
			break;
		case 4:
			ins.arg1i = emu_cpu.pc;	/* #$xxxx */
			if (ins.opsize == SIZE_BYTE)
				ins.arg1i += 1;
			emu_cpu.pc += 2;
			if (ins.opsize == SIZE_LONG)
				emu_cpu.pc += 2;
			LOG((" #%.4X", ins.arg1i));
			break;
		default:	/* the 68000 has no others */
			ms_fatal("no such addressing mode");
		}
		break;
	}
	if (ins.is_reversible)
		ins.arg1 = effective(ins.arg1i);
}

/* get addressing mode and set arg2 [1bc5] */

static void set_arg2_nosize(int use_dx, type8 b)
{
	if (use_dx)
		ins.arg2 = (type8 *) emu_cpu.dreg;
	else
		ins.arg2 = (type8 *) emu_cpu.areg;
	ins.arg2 += (b & 0x0e) << 1;
}

static void set_arg2(int use_dx, type8 b)
{
	set_arg2_nosize(use_dx, b);
	ins.arg2 = reg_align(ins.arg2, ins.opsize);
}

/* [1b9e] */

static void swap_args(void)
{
	type8 *tmp;

	tmp = ins.arg1;
	ins.arg1 = ins.arg2;
	ins.arg2 = tmp;
}

/* [1cdc] */

static void push(type32 c)
{
	write_reg(REG_A7, SIZE_LONG, read_reg(REG_A7, SIZE_LONG) - 4);
	write_l(effective(read_reg(REG_A7, SIZE_LONG)), c);
}

/* [1cd1] */

type32 pop(void)
{
	type32 c;

	c = read_l(effective(read_reg(REG_A7, SIZE_LONG)));
	write_reg(REG_A7, SIZE_LONG, read_reg(REG_A7, SIZE_LONG) + 4);
	return c;
}

/* check addressing mode and get argument [2e85] */

static void get_arg(void)
{
	LOG((" %.4X", emu_cpu.pc));
	set_info(ins.byte2);
	ins.arg2 = effective(emu_cpu.pc);
	emu_cpu.pc += 2;
	if (ins.opsize == SIZE_LONG)
		emu_cpu.pc += 2;
	if (ins.opsize == SIZE_BYTE)
		ins.arg2 += 1;
	set_arg1();
}

/*
 * The operand at ptr of the size opsize gives (SIZE_BYTE, SIZE_WORD or
 * SIZE_LONG), read and written as a number. Size 3 is not a size: it
 * reads as 0 and writes nothing, as the ladders of ifs these replace did.
 */

static type32 arg_read(const type8 *ptr, type8 size)
{
	switch (size)
	{
	case SIZE_BYTE:
		return ptr[0];
	case SIZE_WORD:
		return read_w(ptr);
	case SIZE_LONG:
		return read_l(ptr);
	}
	return 0;
}

static void arg_write(type8 *ptr, type8 size, type32 value)
{
	switch (size)
	{
	case SIZE_BYTE:
		ptr[0] = (type8)value;
		break;
	case SIZE_WORD:
		write_w(ptr, (type16)value);
		break;
	case SIZE_LONG:
		write_l(ptr, value);
		break;
	}
}

/* The operand read with its sign extended to 32 bits. */
static type32 arg_read_signed(const type8 *ptr, type8 size)
{
	switch (size)
	{
	case SIZE_BYTE:
		return (type32)(type32s)(type8s)ptr[0];
	case SIZE_WORD:
		return (type32)(type32s)(type16s)read_w(ptr);
	case SIZE_LONG:
		return read_l(ptr);
	}
	return 0;
}

static void set_flags(void)
{
	type32 value;

	emu_cpu.zflag = emu_cpu.nflag = 0;
	if (ins.opsize > SIZE_LONG)
		return;
	value = arg_read(ins.arg1, ins.opsize);
	if (value == 0)
		emu_cpu.zflag = 0xff;
	if (value >> ((8 << ins.opsize) - 1))
		emu_cpu.nflag = 0xff;
}

/* [263a] */

static int condition(type8 b)
{
	switch (b & 0x0f)
	{
	case 0:
		return 0xff;
	case 1:
		return 0x00;
	case 2:
		return (emu_cpu.zflag | emu_cpu.cflag) ^ 0xff;
	case 3:
		return (emu_cpu.zflag | emu_cpu.cflag);
	case 4:
		return emu_cpu.cflag ^ 0xff;
	case 5:
		return emu_cpu.cflag;
	case 6:
		return emu_cpu.zflag ^ 0xff;
	case 7:
		return emu_cpu.zflag;
	case 8:
		return emu_cpu.vflag ^ 0xff;
	case 9:
		return emu_cpu.vflag;
	case 10:
	case 12:
		return emu_cpu.nflag ^ 0xff;
	case 11:
	case 13:
		return emu_cpu.nflag;
	case 14:
		return (emu_cpu.zflag | emu_cpu.nflag) ^ 0xff;
	case 15:
		return (emu_cpu.zflag | emu_cpu.nflag);
	}
	return 0x00;
}

/* [26dc] */

static void branch(type8 b)
{
	if (b == 0)
		emu_cpu.pc += (type16s) read_w(effective(emu_cpu.pc));
	else
		emu_cpu.pc += (type8s) b;
	LOG((" %.4X", emu_cpu.pc));
}

/*
 * [2869] ADD and [2923] SUB. To an address register (address set: ADDA,
 * SUBA, ADDQ and SUBQ) they work on the whole register with the source's
 * sign extended and leave the flags.
 * The carry is tested after an add's write and before a sub's, on the
 * operands as they are then (they can be the same register).
 */

static void do_add_sub(type8 sub, type8 address)
{
	if (address)
	{
		type32 value = arg_read_signed(ins.arg2, ins.opsize);

		write_l(ins.arg1, sub ? read_l(ins.arg1) - value : read_l(ins.arg1) + value);
		return;
	}
	emu_cpu.cflag = 0;
	if (sub)
	{
		if (arg_read(ins.arg2, ins.opsize) > arg_read(ins.arg1, ins.opsize))
			emu_cpu.cflag = 0xff;
		arg_write(ins.arg1, ins.opsize, arg_read(ins.arg1, ins.opsize) - arg_read(ins.arg2, ins.opsize));
	}
	else
	{
		arg_write(ins.arg1, ins.opsize, arg_read(ins.arg1, ins.opsize) + arg_read(ins.arg2, ins.opsize));
		if (arg_read(ins.arg2, ins.opsize) > arg_read(ins.arg1, ins.opsize))
			emu_cpu.cflag = 0xff;
	}
	emu_cpu.vflag = 0;
	set_flags();
}

static void do_add(type8 adda)
{
	do_add_sub(0, adda);
}

static void do_sub(type8 suba)
{
	do_add_sub(1, suba);
}

/* [283b] EOR, [280d] AND, [27df] OR */

enum logic_op { LOGIC_EOR, LOGIC_AND, LOGIC_OR };

static type32 logic(enum logic_op op, type32 a, type32 b)
{
	return op == LOGIC_EOR ? a ^ b : op == LOGIC_AND ? a & b : a | b;
}

static void do_logic(enum logic_op op)
{
	type32 a = arg_read(ins.arg1, ins.opsize), b = arg_read(ins.arg2, ins.opsize);

	arg_write(ins.arg1, ins.opsize, logic(op, a, b));
	emu_cpu.cflag = emu_cpu.vflag = 0;
	set_flags();	/* [1c2b] */
}

/* [289f] */

static void do_cmp(void)
{
	type8 *tmp;

	tmp = ins.arg1;
	memcpy(ins.tmparg, ins.arg1, ins.opsize == SIZE_LONG ? 4 : ins.opsize ? 2 : 1);
	ins.arg1 = ins.tmparg;
	do_sub(0);
	ins.arg1 = tmp;
}

/* [2973] */

static void do_move(void)
{
	if (ins.admode == 1)
	{
		/* To Ax: a word fills the whole register, sign extended, and the
		   flags are left alone, in every game. The interpreters of the DOS
		   Pawn and Jinxter and the CPC Guild do the same. */
		write_reg(REG_A0 + ins.regnr, SIZE_LONG, arg_read_signed(ins.arg2, ins.opsize));
		return;
	}
	arg_write(ins.arg1, ins.opsize, arg_read(ins.arg2, ins.opsize));
	emu_cpu.cflag = emu_cpu.vflag = 0;
	set_flags();
}

static type8 do_btst(type8 a)
{
	a &= ins.admode ? 0x7 : 0x1f;
	while (ins.admode == 0 && a >= 8)
	{
		a -= 8;
		ins.arg1 -= 1;
	}
	emu_cpu.zflag = 0;
	if ((ins.arg1[0] & (1 << a)) == 0)
		emu_cpu.zflag = 0xff;
	return a;
}

/* bit operation entry point [307c] */

static void do_bop(type8 b, type8 a)
{
	LOG(("bop (%.2x,%.2x) ", (int) b, (int) a));
	b = b & 0xc0;
	a = do_btst(a);
	if (b == 0x00)
		LOG(("no bop???"));
	if (b == 0x40)
	{
		ins.arg1[0] ^= (1 << a);	/* bchg */
		LOG(("bchg"));
	}
	if (b == 0x80)
	{
		ins.arg1[0] &= ((1 << a) ^ 0xff);	/* bclr */
		LOG(("bclr"));
	}
	if (b == 0xc0)
	{
		ins.arg1[0] |= (1 << a);	/* bset */
		LOG(("bset"));
	}
}

static void check_btst(void)
{
	LOG(("btst"));
	set_info((type8)(ins.byte2 & 0x3f));
	set_arg1();
	set_arg2(1, ins.byte1);
	do_bop(ins.byte2, ins.arg2[0]);
}

static void check_lea(void)
{
	LOG(("lea"));
	if ((ins.byte2 & 0xc0) == 0xc0)
	{
		set_info(ins.byte2);
		ins.opsize = SIZE_LONG;
		set_arg1();
		set_arg2(0, ins.byte1);
		if (ins.is_reversible)
			write_l(ins.arg2, ins.arg1i);
		else
			ms_fatal("illegal addressing mode for LEA");
	}
	else
		ms_fatal("unimplemented instruction CHK");
}

/* [33cc] */

/* MOVEM: the mask has bit 0 for A7 to bit 15 for D0, and the registers
   go to memory as their bits come. */
static void check_movem(void)
{
	type16 mask, i;

	LOG(("movem"));
	set_info((type8)(ins.byte2 - 0x40));
	read_word();
	mask = (type16)(ins.byte1 << 8 | ins.byte2);
	for (i = 0; i < 16; i++)
	{
		if (mask & 1 << i)
		{
			set_arg1();
			arg_write(ins.arg1, ins.opsize, read_reg(REG_A7 - i, ins.opsize));
		}
	}
}

/* [3357] */

/* MOVEM from memory: the mask has bit 0 for D0 to bit 15 for A7. */
static void check_movem2(void)
{
	type16 mask, i;

	LOG(("movem (2)"));
	set_info((type8)(ins.byte2 - 0x40));
	read_word();
	mask = (type16)(ins.byte1 << 8 | ins.byte2);
	for (i = 0; i < 16; i++)
	{
		if (mask & 1 << i)
		{
			set_arg1();
			write_reg(REG_D0 + i, ins.opsize, arg_read(ins.arg1, ins.opsize));
		}
	}
}

/* The condition codes as the low bits of the CCR: C 1, V 2, Z 4, N 8. Each
   flag is 0 or 0xff. */
static type8 ccr_get(void)
{
	return (type8)((emu_cpu.cflag & 0x01) | (emu_cpu.vflag & 0x02) |
		(emu_cpu.zflag & 0x04) | (emu_cpu.nflag & 0x08));
}

static void ccr_set(type8 bits)
{
	emu_cpu.cflag = bits & 0x01 ? 0xff : 0;
	emu_cpu.vflag = bits & 0x02 ? 0xff : 0;
	emu_cpu.zflag = bits & 0x04 ? 0xff : 0;
	emu_cpu.nflag = bits & 0x08 ? 0xff : 0;
}

/* The instructions, in groups by the high four bits of the first byte of
   the opcode; each group's cases are on the high seven bits. */

/* 00-0F */

/* ORI, ANDI and EORI [27df], to the CCR (30D9) or to an operand. */
static void logic_immediate(enum logic_op op)
{
	static const char *const names[] = { "eor", "and", "or" };

	(void)names;
	if (ins.byte2 == 0x3c || ins.byte2 == 0x7c)
	{
		read_word();
		LOG(("%s_ccr #%.2x", names[op], ins.byte2));
		ccr_set((type8)logic(op, ccr_get(), ins.byte2));
	}
	else
	{
		LOG(("%s", names[op]));
		get_arg();
		do_logic(op);
	}
}

/* Odd values of byte1, and 0x0e, are BTST, BCHG, BCLR and BSET with the
   bit's number in a register: see check_btst(). */
static void ops_00_0f(void)
{
	type8 l1c;

	if (ins.byte1 & 1)
	{
		check_btst();
		return;
	}
	switch (ins.byte1)
	{
	case 0x00:
		logic_immediate(LOGIC_OR);
		break;

	case 0x02:
		logic_immediate(LOGIC_AND);
		break;

	case 0x04:
		/* SUB */
		LOG(("sub"));
		get_arg();
		do_sub(0);
		break;

	case 0x06:
		/* ADD */
		LOG(("addi"));
		get_arg();
		do_add(0);
		break;

	case 0x08:
		/* bit operations (immediate) */
		set_info((type8)(ins.byte2 & 0x3f));
		l1c = (effective(emu_cpu.pc))[1];
		emu_cpu.pc += 2;
		set_arg1();
		do_bop(ins.byte2, l1c);
		break;

	case 0x0a:
		logic_immediate(LOGIC_EOR);
		break;

	case 0x0c:
		/* CMP */
		LOG(("cmp"));
		get_arg();
		do_cmp();
		break;

	default:
		check_btst();
	}
}

/* 10-3F [32d1] [3327] MOVE.B, MOVE.L and MOVE.W: the size is in the high
   four bits of byte1 (1, 2, 3), set_info()'s in its bits 6-7. */
static void op_move(void)
{
	static const type8 size_bits[4] = { 0, 0x00, 0x80, 0x40 };
	type8 size = size_bits[ins.byte1 >> 4], l1c;

	LOG(("%s", size == 0x00 ? "move.b" : size == 0x80 ? "move.l" : "move.w"));
	set_info((type8)((ins.byte2 & 0x3f) | size));
	set_arg1();
	swap_args();
	l1c = (ins.byte1 >> 1 & 0x07) | (ins.byte2 >> 3 & 0x18) | (ins.byte1 << 5 & 0x20);
	set_info((type8)(l1c | size));
	set_arg1();
	do_move();
}

/* The operands of the two-operand instructions: arg1 is what byte2 gives and
   arg2 the data register of byte1, or the other way round if byte1 is
   even, so that arg1 is where the result goes. */
static void set_args_dx(void)
{
	set_info(ins.byte2);
	set_arg1();
	set_arg2(1, ins.byte1);
	if ((ins.byte1 & 0x01) == 0)
		swap_args();
}

/* The size of an instruction whose other operand is an address register:
   long if byte1 is odd, else word. */
static void set_info_ax(void)
{
	set_info((type8)(ins.byte2 & ((ins.byte1 & 0x01) ? 0xbf : 0x7f)));
}

/* ADD and SUB, by do_add() or do_sub() */
static void add_or_sub(void (*operation)(type8 address))
{
	if ((ins.byte2 & 0xc0) == 0xc0)
	{
		set_info_ax();
		set_arg1();
		set_arg2_nosize(0, ins.byte1);
		swap_args();
		operation(1);
	}
	else
	{
		set_args_dx();
		operation(0);
	}
}

/* EXG: the operands are the data (or address) registers of byte2 and
   byte1. */
static void op_exg(int dx2, int dx1)
{
	type32 tmp32;

	ins.opsize = SIZE_LONG;
	set_arg2(dx2, (type8)(ins.byte2 << 1));
	swap_args();
	set_arg2(dx1, ins.byte1);
	tmp32 = read_l(ins.arg1);
	write_l(ins.arg1, read_l(ins.arg2));
	write_l(ins.arg2, tmp32);
}

static void op_bsr(void)
{
	LOG(("bsr"));
	push(ins.byte2 == 0 ? emu_cpu.pc + 2 : emu_cpu.pc);
	branch(ins.byte2);
}

static void op_rts(void)
{
	LOG(("rts\n"));
	emu_cpu.pc = pop();
}

/* 40-4F various commands */
/* [3188] CLR */
static void op_clr(void)
{
	LOG(("clr"));
	set_info(ins.byte2);
	set_arg1();
	arg_write(ins.arg1, ins.opsize, 0);
	emu_cpu.nflag = emu_cpu.cflag = 0;
	emu_cpu.zflag = 0xff;
}

/* [31a0] MOVE to CCR */
static void op_move_ccr(void)
{
	LOG(("move_ccr"));
	set_info((type8)(ins.byte2 & 0x7f));
	set_arg1();
	ccr_set(ins.arg1[1]);
}

static void op_neg(void)
{
	LOG(("neg"));
	set_info(ins.byte2);
	set_arg1();
	arg_write(ins.arg1, ins.opsize, 0 - arg_read(ins.arg1, ins.opsize));
	emu_cpu.cflag = arg_read(ins.arg1, ins.opsize) ? 0xff : 0;
	emu_cpu.vflag = 0;
	set_flags();
}

static void op_not(void)
{
	LOG(("not"));
	set_info(ins.byte2);
	set_arg1();
	ins.tmparg[0] = ins.tmparg[1] = ins.tmparg[2] = ins.tmparg[3] = 0xff;
	ins.arg2 = ins.tmparg;
	do_logic(LOGIC_EOR);
}

/* 0x48: SWAP, EXT.W, EXT.L, PEA and MOVEM to memory */
static void op_48(void)
{
	type32 tmp32;

	if ((ins.byte2 & 0xf8) == 0x40)
	{
		LOG(("swap"));
		ins.opsize = SIZE_LONG;	/* SWAP */
		ins.admode = 0;
		ins.regnr = ins.byte2 & 0x07;
		set_arg1();
		tmp32 = read_w(ins.arg1);
		write_w(ins.arg1, read_w(ins.arg1 + 2));
		write_w(ins.arg1 + 2, (type16)tmp32);
		set_flags();
	}
	else if ((ins.byte2 & 0xf8) == 0x80)
	{
		LOG(("ext.w"));
		ins.opsize = SIZE_WORD;	/* EXT.W */
		ins.admode = 0;
		ins.regnr = ins.byte2 & 0x07;
		set_arg1();
		if (ins.arg1[1] > 0x7f)
			ins.arg1[0] = 0xff;
		else
			ins.arg1[0] = 0;
		set_flags();
	}
	else if ((ins.byte2 & 0xf8) == 0xc0)
	{
		LOG(("ext.l"));
		ins.opsize = SIZE_LONG;	/* EXT.L */
		ins.admode = 0;
		ins.regnr = ins.byte2 & 0x07;
		set_arg1();
		if (read_w(ins.arg1 + 2) > 0x7fff)
			write_w(ins.arg1, 0xffff);
		else
			write_w(ins.arg1, 0);
		set_flags();
	}
	else if ((ins.byte2 & 0xc0) == 0x40)
	{
		LOG(("pea"));
		set_info((type8)((ins.byte2 & 0x3f) | 0x80));	/* PEA */
		set_arg1();
		if (ins.is_reversible)
			push(ins.arg1i);
		else
			ms_fatal("illegal addressing mode for PEA");
	}
	else
	{
		check_movem();	/* MOVEM */
	}
}

/* [3219] TST */
static void op_tst(void)
{
	LOG(("tst"));
	set_info(ins.byte2);
	set_arg1();
	emu_cpu.cflag = emu_cpu.vflag = 0;
	set_flags();
}

/* [3290] 0x4E: RTS, NOP, JMP and JSR */
static void op_4e(void)
{
	if (ins.byte2 == 0x75)
	{
		op_rts();
	}
	else if (ins.byte2 == 0x71)
	{
		/* NOP */
		LOG(("nop"));
	}
	else if ((ins.byte2 & 0xc0) == 0xc0)
	{
		/* indir JMP */
		LOG(("jmp"));
		set_info((type8)(ins.byte2 | 0xc0));
		set_arg1();
		if (ins.is_reversible)
			emu_cpu.pc = ins.arg1i;
		else
			ms_fatal("illegal addressing mode for JMP");
	}
	else if ((ins.byte2 & 0xc0) == 0x80)
	{
		LOG(("jsr"));
		set_info((type8)(ins.byte2 | 0xc0));		/* indir JSR */
		set_arg1();
		push(emu_cpu.pc);
		if (ins.is_reversible)
			emu_cpu.pc = ins.arg1i;
		else
			ms_fatal("illegal addressing mode for JSR");
	}
	else
		ms_fatal("unimplemented instructions 0x4EXX");
}

/* 40-4F: the instructions above by an even first byte; an odd one is LEA. */
static void ops_40_4f(void)
{
	if (ins.byte1 & 0x01)
	{
		check_lea();
		return;
	}
	switch (ins.byte1)
	{
	case 0x40:
		/* [31d5] */
		ms_fatal("unimplemented instructions NEGX and MOVE SR,xx");
		break;
	case 0x42:
		if ((ins.byte2 & 0xc0) == 0xc0)
			ms_fatal("unimplemented instruction MOVE CCR,xx");
		else
			op_clr();
		break;
	case 0x44:
		if ((ins.byte2 & 0xc0) == 0xc0)
			op_move_ccr();
		else
			op_neg();
		break;
	case 0x46:
		if ((ins.byte2 & 0xc0) == 0xc0)
			ms_fatal("unimplemented instruction MOVE xx,SR");
		else
			op_not();
		break;
	case 0x48:
		op_48();
		break;
	case 0x4a:
		if ((ins.byte2 & 0xc0) == 0xc0)
			ms_fatal("unimplemented instruction TAS");
		else
			op_tst();
		break;
	case 0x4c:
		check_movem2();		/* [3350] MOVEM.L (Ax)+,A/Dx */
		break;
	case 0x4e:
		op_4e();
		break;
	}
}

/* 50-5F [2ed5] ADDQ/SUBQ/Scc/DBcc */
static void ops_50_5f(void)
{
	type8 l1c, address;

	if ((ins.byte2 & 0xc0) == 0xc0)
	{
		set_info((type8)(ins.byte2 & 0x3f));
		set_arg1();
		if (ins.admode == 1)
		{
			/* DBcc */
			LOG(("dbcc"));
			if (condition(ins.byte1) == 0)
			{
				/* The counter is the low word of Dn, n as for An */
				ins.arg1 = reg_align((type8 *) &emu_cpu.dreg[ins.regnr], SIZE_WORD);
				write_w(ins.arg1, (type16)(read_w(ins.arg1) - 1));
				if (read_w(ins.arg1) != 0xffff)
					branch(0);
				else
					emu_cpu.pc += 2;
			}
			else
				emu_cpu.pc += 2;
		}
		else
		{
			/* Scc */
			LOG(("scc"));
			ins.arg1[0] = condition(ins.byte1) ? 0xff : 0;
		}
		return;
	}
	set_info(ins.byte2);
	set_arg1();
	address = (ins.admode == 1);
	if (address)
		ins.arg1 = (type8 *) &emu_cpu.areg[ins.regnr];	/* all of An */
	l1c = ins.byte1 >> 1 & 0x07;
	ins.tmparg[0] = ins.tmparg[1] = ins.tmparg[2] = 0;
	ins.tmparg[3] = l1c ? l1c : 8;
	ins.arg2 = reg_align(ins.tmparg, ins.opsize);
	if ((ins.byte1 & 0x01) == 1)
	{
		LOG(("subq #%.8X", arg_read_signed(ins.arg2, ins.opsize)));
		do_sub(address);	/* SUBQ */
	}
	else
	{
		LOG(("addq #%.8X", arg_read_signed(ins.arg2, ins.opsize)));
		do_add(address);	/* ADDQ */
	}
}

/* 60-6F [26ba] BRA, BSR, Bcc */
static void ops_60_6f(void)
{
	if (ins.byte1 == 0x61)
		op_bsr();
	else if (ins.byte1 == 0x60)
	{
		LOG(("bra"));
		if (ins.byte2 == 0xfe)
		{
			ms_flush();	/* flush stdout */
			ms_stop();	/* infinite loop - just exit */
		}
		branch(ins.byte2);
	}
	else if (condition(ins.byte1) == 0)
	{
		LOG(("beq.s"));
		if (ins.byte2 == 0)
			emu_cpu.pc += 2;
	}
	else
	{
		LOG(("bra"));
		branch(ins.byte2);
	}
}

/* 70-7F [260a] MOVEQ */
static void ops_70_7f(void)
{
	LOG(("moveq"));
	ins.arg1 = (type8 *) & emu_cpu.dreg[ins.byte1 >> 1 & 0x07];
	if (ins.byte2 > 127)
		emu_cpu.nflag = ins.arg1[0] = ins.arg1[1] = ins.arg1[2] = 0xff;
	else
		emu_cpu.nflag = ins.arg1[0] = ins.arg1[1] = ins.arg1[2] = 0;
	ins.arg1[3] = ins.byte2;
	emu_cpu.zflag = ins.byte2 ? 0 : 0xff;
}

/* 80-8F [2f36] OR */
static void ops_80_8f(void)
{
	if ((ins.byte2 & 0xc0) == 0xc0)
		ms_fatal("unimplemented instructions DIVS and DIVU");
	if (((ins.byte2 & 0xf0) == 0) && ((ins.byte1 & 0x01) != 0))
		ms_fatal("unimplemented instruction SBCD");
	LOG(("or?"));
	set_args_dx();
	do_logic(LOGIC_OR);
}

/* 90-9F [3005] SUB */
static void ops_90_9f(void)
{
	LOG(("sub"));
	add_or_sub(do_sub);
}

/* A0-AF various special commands [LINE_A] */
static void ops_a0_af(void)
{
	switch (ins.byte1 >> 1)
	{
	case 0x50: case 0x56: case 0x57:		/* [2521] */
		do_line_a(ins.byte2);
		LOG(("LINE_A A0%.2X", ins.byte2));
		break;

	case 0x51:
		op_rts();
		break;

	case 0x52:
		op_bsr();
		break;

	case 0x53:	/* TST [321d] */
		if ((ins.byte2 & 0xc0) == 0xc0)
			ms_fatal("unimplemented instructions LINE_A #$6C0-#$6FF");
		op_tst();
		break;

	case 0x54:
		check_movem();
		break;

	case 0x55:
		check_movem2();
		break;
	}
}

/* B0-BF [2fe4] CMP, EOR */
static void ops_b0_bf(void)
{
	if ((ins.byte2 & 0xc0) == 0xc0)
	{
		LOG(("cmp"));
		set_info_ax();
		set_arg1();
		set_arg2(0, ins.byte1);
		swap_args();
		do_cmp();
		return;
	}
	set_args_dx();
	if ((ins.byte1 & 0x01) == 0)
	{
		LOG(("cmp"));
		do_cmp();
	}
	else
	{
		LOG(("eor"));
		do_logic(LOGIC_EOR);
	}
}

/* C0-CF [2f52] EXG, AND */
static void ops_c0_cf(void)
{
	if ((ins.byte2 & 0xc0) == 0xc0)
		ms_fatal("unimplemented instructions MULU and MULS");
	if ((ins.byte1 & 0x01) && (ins.byte2 & 0xf8) == 0x40)
	{
		LOG(("exg (dx)"));
		op_exg(1, 1);
	}
	else if ((ins.byte1 & 0x01) && (ins.byte2 & 0xf8) == 0x48)
	{
		LOG(("exg (ax)"));
		op_exg(0, 0);
	}
	else if ((ins.byte1 & 0x01) && (ins.byte2 & 0xf8) == 0x88)
	{
		LOG(("exg (dx,ax)"));
		op_exg(0, 1);
	}
	else
	{
		LOG(("and"));
		set_args_dx();
		do_logic(LOGIC_AND);
	}
}

/* D0-DF [2fc8] ADD */
static void ops_d0_df(void)
{
	LOG(("add"));
	add_or_sub(do_add);
}

/*
 * Shift the operand steps times, left or right; with rotate, the bit
 * shifted out comes in at the other end. The carry is the last bit out.
 */
static void do_shift(type8 left, type8 rotate, type8 steps)
{
	type32 top, value;

	if (ins.opsize > SIZE_LONG)
		return;
	top = (type32)1 << ((8 << ins.opsize) - 1);
	while (steps-- > 0)
	{
		value = arg_read(ins.arg1, ins.opsize);
		if (left)
		{
			emu_cpu.cflag = value & top ? 0xff : 0;	/* [3527] */
			value <<= 1;
			if (emu_cpu.cflag && rotate)
				value |= 0x01;
		}
		else
		{
			emu_cpu.cflag = value & 0x01 ? 0xff : 0;
			value >>= 1;
			if (emu_cpu.cflag && rotate)
				value |= top;
		}
		arg_write(ins.arg1, ins.opsize, value);
	}
}

/* E0-EF [3479] LSR ASL ROR ROL */
static void ops_e0_ef(void)
{
	type8 steps, kind;	/* kind 3 is a rotate */

	LOG(("lsr,asl,ror,rol"));
	if ((ins.byte2 & 0xc0) == 0xc0)
	{
		set_info((type8)(ins.byte2 & 0xbf));		/* OP Dx */
		set_arg1();
		steps = 1;
		kind = (ins.byte1 >> 1) & 0x03;
	}
	else
	{
		set_info((type8)(ins.byte2 & 0xc7));
		set_arg1();
		if ((ins.byte2 & 0x20) == 0)
		{
			/* immediate */
			steps = (ins.byte1 >> 1) & 0x07;
			if (steps == 0)
				steps = 8;
		}
		else
			steps = (type8)read_reg(ins.byte1 >> 1 & 0x07, SIZE_BYTE);
		kind = (ins.byte2 >> 3) & 0x03;
	}
	do_shift(ins.byte1 & 0x01, kind == 3, steps);
	set_flags();
}

/* F0-FF [24f3] LINE_F */
static void ops_f0_ff(void)
{
	type16 ptr;

	if (emu_game.version == 0)
	{
		/* hardcoded jump */
		char_out((type8)read_reg(REG_D1, SIZE_BYTE), read_reg(REG_D3, SIZE_BYTE) != 0,
			read_reg(REG_D2, SIZE_BYTE) != 0);
	}
	else if (emu_game.version == 1)
	{
		/* single programmable shortcut */
		push(emu_cpu.pc);
		emu_cpu.pc = emu_game.fl_sub;
	}
	else
	{
		/* programmable shortcuts from table */
		LOG(("LINK: %.2X,%.2X", ins.byte1, ins.byte2));
		ptr = (ins.byte1 & 7) << 8 | ins.byte2;
		if (ptr >= emu_game.fl_size)
		{
			if ((ins.byte1 & 8) == 0)
				push(emu_cpu.pc);
			ptr = ins.byte1 << 8 | ins.byte2 | 0x0800;
			ptr = emu_game.fl_tab + 2 * (ptr ^ 0xffff);
			emu_cpu.pc = (type32) ptr + (type16s) read_w(effective(ptr));
		}
		else
		{
			push(emu_cpu.pc);
			emu_cpu.pc = emu_game.fl_sub;
		}
	}
}

/* The groups by the high four bits of the first byte. */
static void (*const ops[16])(void) =
{
	ops_00_0f, op_move, op_move, op_move,
	ops_40_4f, ops_50_5f, ops_60_6f, ops_70_7f,
	ops_80_8f, ops_90_9f, ops_a0_af, ops_b0_bf,
	ops_c0_cf, ops_d0_df, ops_e0_ef, ops_f0_ff
};

type8 ms_rungame(void)
{
	if (!emu_cpu.running)
		return emu_cpu.running;
	if (emu_game.version == 5)
		return native_run();
	if (emu_cpu.pc == emu_game.undo_pc)
		save_undo();

	LOG(("%.8X: ", emu_cpu.pc));
	emu_cpu.i_count++;
	read_word();
	ops[ins.byte1 >> 4]();
	LOG(("\n"));
	return emu_cpu.running;
}
