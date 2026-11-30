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

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include "emu_internal.h"

struct emu_cpu emu_cpu;
struct emu_game emu_game;
struct emu_room emu_room;

/* The instruction being run: its two bytes after the opcode, the fields
   decoded from them, and its operands (see get_arg() and set_arg1()). */
static type8 byte1, byte2, regnr, admode, opsize;
static type8 *arg1, *arg2, is_reversible, tmparg[4] = {0, 0, 0, 0};
static type32 arg1i;

static type32 rseed = 0;
static type8 quick_flag = 0;


#if defined(LOGEMU) || defined(LOGGFX) || defined(LOGHNT)
FILE *dbg_log;
#ifndef LOG_FILE
#error LOG_FILE must be defined to be the name of the log file.
#endif
#endif

#if defined (SPATTERLIGHT)
type32 spatterlight_rseed(type32 seed);
#endif


#ifdef LOGEMU
void out(char *format,...)
{
	va_list a;

	va_start(a, format);
	vfprintf(dbg_log, format, a);
	va_end(a);
}
#endif
#if defined(LOGGFX) || defined(LOGHNT)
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
	{
		ms_fatal("Outside memory experience");
		return emu_game.code;
	}
	return &(emu_game.code[ptr]);
}

type32 read_l(type8 * ptr)
{
	return (type32) ((type32) ptr[0] << 24 | (type32) ptr[1] << 16 | (type32) ptr[2] << 8 | (type32) ptr[3]);
}

type16 read_w(type8 * ptr)
{
	return (type16) (ptr[0] << 8 | ptr[1]);
}

void write_l(type8 * ptr, type32 val)
{
	ptr[3] = (type8) val;
	val >>= 8;
	ptr[2] = (type8) val;
	val >>= 8;
	ptr[1] = (type8) val;
	val >>= 8;
	ptr[0] = (type8) val;
}

void write_w(type8 * ptr, type16 val)
{
	ptr[1] = (type8) val;
	val >>= 8;
	ptr[0] = (type8) val;
}

type32 read_l2(type8 * ptr)
{
	return ((type32) ptr[1] << 24 | (type32) ptr[0] << 16 | (type32) ptr[3] << 8 | (type32) ptr[2]);
}

type16 read_w2(type8 * ptr)
{
	return (type16) (ptr[1] << 8 | ptr[0]);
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


type8 ms_is_running(void)
{
	return emu_cpu.running;
}

type8 ms_is_magwin(void)
{
	/* Not a version 5 game that is one of the earlier ones run from its
	   Amiga program: see native_amiga_call(). */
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



#ifdef LOGEMU
void log_status(void)
{
	int j;

	fprintf(dbg_log, "\nD0:");
	for (j = 0; j < 8; j++)
		fprintf(dbg_log, " %8.8x", read_reg(j, SIZE_LONG));
	fprintf(dbg_log, "\nA0:");
	for (j = 0; j < 8; j++)
		fprintf(dbg_log, " %8.8x", read_reg(REG_A0 + j, SIZE_LONG));
	fprintf(dbg_log, "\nPC=%5.5x (%8.8x) ZCNV=%d%d%d%d - %d instructions\n\n",
		emu_cpu.pc, emu_game.code, emu_cpu.zflag & 1, emu_cpu.cflag & 1, emu_cpu.nflag & 1, emu_cpu.vflag & 1, emu_cpu.i_count);
}
#endif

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
	if (size == 1)
		ptr += 2;
	if (size == 0)
		ptr += 3;
	return ptr;
}

type32 read_reg(int i, int s)
{
	type8 *ptr;

	if (i > 15)
	{
		ms_fatal("invalid register in read_reg");
		return 0;
	}
	if (i < 8)
		ptr = (type8 *) & emu_cpu.dreg[i];
	else
		ptr = (type8 *) & emu_cpu.areg[i - 8];

	switch (s)
	{
	case 0:
		return reg_align(ptr, 0)[0];
	case 1:
		return read_w(reg_align(ptr, 1));
	default:
		return read_l(ptr);
	}
}

void write_reg(int i, int s, type32 val)
{
	type8 *ptr;

	if (i > 15)
	{
		ms_fatal("invalid register in write_reg");
		return;
	}
	if (i < 8)
		ptr = (type8 *) & emu_cpu.dreg[i];
	else
		ptr = (type8 *) & emu_cpu.areg[i - 8];

	switch (s)
	{
	case 0:
		reg_align(ptr, 0)[0] = (type8)val;
		break;
	case 1:
		write_w(reg_align(ptr, 1), (type16)val);
		break;
	default:
		write_l(ptr, val);
		break;
	}
}

/* extract addressing mode information [1c6f] */

static void set_info(type8 b)
{
	regnr = (type8)(b & 0x07);
	admode = (type8)((b >> 3) & 0x07);
	opsize = (type8)(b >> 6);
}

/* read a word and increase pc */

static void read_word(void)
{
	type8 *epc;

	epc = effective(emu_cpu.pc);
	byte1 = epc[0];
	byte2 = epc[1];
	emu_cpu.pc += 2;
}

/* get addressing mode and set arg1 [1c84] */

static void set_arg1(void)
{
	type8 tmp[2], l1c;

	is_reversible = 1;
	switch (admode)
	{
	case 0:
		arg1 = reg_align((type8 *) & emu_cpu.dreg[regnr], opsize);	/* Dx */
		is_reversible = 0;
		LOG((" d%.1d", regnr));
		break;
	case 1:
		arg1 = reg_align((type8 *) & emu_cpu.areg[regnr], opsize);	/* Ax */
		is_reversible = 0;
		LOG((" a%.1d", regnr));
		break;
	case 2:
		arg1i = read_reg(REG_A0 + regnr, SIZE_LONG);		/* (Ax) */
		LOG((" (a%.1d)", regnr));
		break;
	case 3:
		arg1i = read_reg(REG_A0 + regnr, SIZE_LONG);		/* (Ax)+ */
		write_reg(REG_A0 + regnr, SIZE_LONG, read_reg(REG_A0 + regnr, SIZE_LONG) + (1 << opsize));
		LOG((" (a%.1d)+", regnr));
		break;
	case 4:
		write_reg(REG_A0 + regnr, SIZE_LONG, read_reg(REG_A0 + regnr, SIZE_LONG) - (1 << opsize));
		arg1i = read_reg(REG_A0 + regnr, SIZE_LONG);		/* -(Ax) */
		LOG((" -(a%.1d)", regnr));
		break;
	case 5:
		{
			type16s i = (type16s) read_w(effective(emu_cpu.pc));
			arg1i = read_reg(REG_A0 + regnr, SIZE_LONG) + i;
			emu_cpu.pc += 2;	/* offset.w(Ax) */
			LOG((" %X(a%.1d)", i, regnr));
		}
		break;
	case 6:
		tmp[0] = byte1;
		tmp[1] = byte2;
		read_word();	/* offset.b(Ax, Dx/Ax) [1d1c] */
		LOG((" %.2X(a%.1d,", (int) byte2, regnr));
		arg1i = read_reg(regnr + 8, SIZE_LONG) + (type8s) byte2;
#ifdef LOGEMU
		if ((byte1 >> 4) > 8)
			out("a%.1d", (byte1 >> 4) - 8);
		else
			out("d%.1d", byte1 >> 4);
#endif
		if (byte1 & 0x08)
		{
			LOG((".l)"));
			arg1i += (type32s) read_reg(byte1 >> 4, SIZE_LONG);
		}
		else
		{
			LOG((".w)"));
			arg1i += (type16s) read_reg(byte1 >> 4, SIZE_WORD);
		}
		byte1 = tmp[0];
		byte2 = tmp[1];
		break;
	case 7:		/* specials */
		switch (regnr)
		{
		case 0:
			arg1i = read_w(effective(emu_cpu.pc));	/* $xxxx.W */
			emu_cpu.pc += 2;
			LOG((" %.4X.w", arg1i));
			break;
		case 1:
			arg1i = read_l(effective(emu_cpu.pc));	/* $xxxx */
			emu_cpu.pc += 4;
			LOG((" %.4X", arg1i));
			break;
		case 2:
			arg1i = (type16s) read_w(effective(emu_cpu.pc)) + emu_cpu.pc;	/* $xxxx(PC) */
			emu_cpu.pc += 2;
			LOG((" %.4X(pc)", arg1i));
			break;
		case 3:
			l1c = effective(emu_cpu.pc)[0];		/* $xx(PC,A/Dx) */
			LOG((" ???2", arg1i));
			if (l1c & 0x08)
				arg1i = emu_cpu.pc + (type32s) read_reg(l1c >> 4, SIZE_LONG);
			else
				arg1i = emu_cpu.pc + (type16s) read_reg(l1c >> 4, SIZE_WORD);
			l1c = effective(emu_cpu.pc)[1];
			emu_cpu.pc += 2;
			arg1i += (type8s) l1c;
			break;
		case 4:
			arg1i = emu_cpu.pc;	/* #$xxxx */
			if (opsize == 0)
				arg1i += 1;
			emu_cpu.pc += 2;
			if (opsize == 2)
				emu_cpu.pc += 2;
			LOG((" #%.4X", arg1i));
			break;
		}
		break;
	}
	if (is_reversible)
		arg1 = effective(arg1i);
}

/* get addressing mode and set arg2 [1bc5] */

static void set_arg2_nosize(int use_dx, type8 b)
{
	if (use_dx)
		arg2 = (type8 *) emu_cpu.dreg;
	else
		arg2 = (type8 *) emu_cpu.areg;
	arg2 += (b & 0x0e) << 1;
}

static void set_arg2(int use_dx, type8 b)
{
	set_arg2_nosize(use_dx, b);
	arg2 = reg_align(arg2, opsize);
}

/* [1b9e] */

static void swap_args(void)
{
	type8 *tmp;

	tmp = arg1;
	arg1 = arg2;
	arg2 = tmp;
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
	set_info(byte2);
	arg2 = effective(emu_cpu.pc);
	emu_cpu.pc += 2;
	if (opsize == 2)
		emu_cpu.pc += 2;
	if (opsize == 0)
		arg2 += 1;
	set_arg1();
}

static void set_flags(void)
{
	type16 i;
	type32 j;

	emu_cpu.zflag = emu_cpu.nflag = 0;
	switch (opsize)
	{
	case 0:
		if (arg1[0] > 127)
			emu_cpu.nflag = 0xff;
		if (arg1[0] == 0)
			emu_cpu.zflag = 0xff;
		break;
	case 1:
		i = read_w(arg1);
		if (i == 0)
			emu_cpu.zflag = 0xff;
		if ((i >> 15) > 0)
			emu_cpu.nflag = 0xff;
		break;
	case 2:
		j = read_l(arg1);
		if (j == 0)
			emu_cpu.zflag = 0xff;
		if ((j >> 31) > 0)
			emu_cpu.nflag = 0xff;
		break;
	}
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

/* [2869] */

static void do_add(type8 adda)
{
	if (adda)
	{
		if (opsize == 0)
			write_l(arg1, read_l(arg1) + (type8s) arg2[0]);
		if (opsize == 1)
			write_l(arg1, read_l(arg1) + (type16s) read_w(arg2));
		if (opsize == 2)
			write_l(arg1, read_l(arg1) + (type32s) read_l(arg2));
	}
	else
	{
		emu_cpu.cflag = 0;
		if (opsize == 0)
		{
			arg1[0] += arg2[0];
			if (arg2[0] > arg1[0])
				emu_cpu.cflag = 0xff;
		}
		if (opsize == 1)
		{
			write_w(arg1, (type16)(read_w(arg1) + read_w(arg2)));
			if (read_w(arg2) > read_w(arg1))
				emu_cpu.cflag = 0xff;
		}
		if (opsize == 2)
		{
			write_l(arg1, read_l(arg1) + read_l(arg2));
			if (read_l(arg2) > read_l(arg1))
				emu_cpu.cflag = 0xff;
		}
		if (emu_game.version < 3 || !quick_flag)
		{
			/* Corruption onwards */
			emu_cpu.vflag = 0;
			set_flags();
		}
	}
}

/* [2923] */

static void do_sub(type8 suba)
{
	if (suba)
	{
		if (opsize == 0)
			write_l(arg1, read_l(arg1) - (type8s) arg2[0]);
		if (opsize == 1)
			write_l(arg1, read_l(arg1) - (type16s) read_w(arg2));
		if (opsize == 2)
			write_l(arg1, read_l(arg1) - (type32s) read_l(arg2));
	}
	else
	{
		emu_cpu.cflag = 0;
		if (opsize == 0)
		{
			if (arg2[0] > arg1[0])
				emu_cpu.cflag = 0xff;
			arg1[0] -= arg2[0];
		}
		if (opsize == 1)
		{
			if (read_w(arg2) > read_w(arg1))
				emu_cpu.cflag = 0xff;
			write_w(arg1, (type16)(read_w(arg1) - read_w(arg2)));
		}
		if (opsize == 2)
		{
			if (read_l(arg2) > read_l(arg1))
				emu_cpu.cflag = 0xff;
			write_l(arg1, read_l(arg1) - read_l(arg2));
		}
		if (emu_game.version < 3 || !quick_flag)
		{
			/* Corruption onwards */
			emu_cpu.vflag = 0;
			set_flags();
		}
	}
}

/* [283b] */

static void do_eor(void)
{
	if (opsize == 0)
		arg1[0] ^= arg2[0];
	if (opsize == 1)
		write_w(arg1, (type16)(read_w(arg1) ^ read_w(arg2)));
	if (opsize == 2)
		write_l(arg1, read_l(arg1) ^ read_l(arg2));
	emu_cpu.cflag = emu_cpu.vflag = 0;
	set_flags();
}

/* [280d] */

static void do_and(void)
{
	if (opsize == 0)
		arg1[0] &= arg2[0];
	if (opsize == 1)
		write_w(arg1, (type16)(read_w(arg1) & read_w(arg2)));
	if (opsize == 2)
		write_l(arg1, read_l(arg1) & read_l(arg2));
	emu_cpu.cflag = emu_cpu.vflag = 0;
	set_flags();
}

/* [27df] */

static void do_or(void)
{
	if (opsize == 0)
		arg1[0] |= arg2[0];
	if (opsize == 1)
		write_w(arg1, (type16)(read_w(arg1) | read_w(arg2)));
	if (opsize == 2)
		write_l(arg1, read_l(arg1) | read_l(arg2));
	emu_cpu.cflag = emu_cpu.vflag = 0;
	set_flags();	/* [1c2b] */
}

/* [289f] */

static void do_cmp(void)
{
	type8 *tmp;

	tmp = arg1;
	tmparg[0] = arg1[0];
	if (opsize != 0)
		tmparg[1] = arg1[1];
	if (opsize == 2)
	{
		tmparg[2] = arg1[2];
		tmparg[3] = arg1[3];
	}
	arg1 = tmparg;
	quick_flag = 0;
	do_sub(0);
	arg1 = tmp;
}

/* [2973] */

static void do_move(void)
{

	if (opsize == 0)
		arg1[0] = arg2[0];
	if (opsize == 1)
		write_w(arg1, read_w(arg2));
	if (opsize == 2)
		write_l(arg1, read_l(arg2));
	if (emu_game.version < 2 || admode != 1)
	{
		/* Jinxter: no flags if destination Ax */
		emu_cpu.cflag = emu_cpu.vflag = 0;
		set_flags();
	}
}

static type8 do_btst(type8 a)
{
	a &= admode ? 0x7 : 0x1f;
	while (admode == 0 && a >= 8)
	{
		a -= 8;
		arg1 -= 1;
	}
	emu_cpu.zflag = 0;
	if ((arg1[0] & (1 << a)) == 0)
		emu_cpu.zflag = 0xff;
	return a;
}

/* bit operation entry point [307c] */

static void do_bop(type8 b, type8 a)
{
	LOG(("bop (%.2x,%.2x) ", (int) b, (int) a));
	b = b & 0xc0;
	a = do_btst(a);
#ifdef LOGEMU
	if (b == 0x00)
		out("no bop???");
#endif
	if (b == 0x40)
	{
		arg1[0] ^= (1 << a);	/* bchg */
		LOG(("bchg"));
	}
	if (b == 0x80)
	{
		arg1[0] &= ((1 << a) ^ 0xff);	/* bclr */
		LOG(("bclr"));
	}
	if (b == 0xc0)
	{
		arg1[0] |= (1 << a);	/* bset */
		LOG(("bset"));
	}
}

static void check_btst(void)
{
	LOG(("btst"));
	set_info((type8)(byte2 & 0x3f));
	set_arg1();
	set_arg2(1, byte1);
	do_bop(byte2, arg2[0]);
}

static void check_lea(void)
{
	LOG(("lea"));
	if ((byte2 & 0xc0) == 0xc0)
	{
		set_info(byte2);
		opsize = 2;
		set_arg1();
		set_arg2(0, byte1);
		write_w(arg2, 0);
		if (is_reversible)
			write_l(arg2, arg1i);
		else
			ms_fatal("illegal addressing mode for LEA");
	}
	else
	{
		ms_fatal("unimplemented instruction CHK");
	}
}

/* [33cc] */

static void check_movem(void)
{
	type8 l1c;

	LOG(("movem"));
	set_info((type8)(byte2 - 0x40));
	read_word();
	for (l1c = 0; l1c < 8; l1c++)
	{
		if (byte2 & 1 << l1c)
		{
			set_arg1();
			if (opsize == 2)
				write_l(arg1, read_reg(REG_A7 - l1c, SIZE_LONG));
			if (opsize == 1)
				write_w(arg1, (type16)read_reg(REG_A7 - l1c, SIZE_WORD));
		}
	}
	for (l1c = 0; l1c < 8; l1c++)
	{
		if (byte1 & 1 << l1c)
		{
			set_arg1();
			if (opsize == 2)
				write_l(arg1, read_reg(REG_D7 - l1c, SIZE_LONG));
			if (opsize == 1)
				write_w(arg1, (type16)read_reg(REG_D7 - l1c, SIZE_WORD));
		}
	}
}

/* [3357] */

static void check_movem2(void)
{
	type8 l1c;

	LOG(("movem (2)"));
	set_info((type8)(byte2 - 0x40));
	read_word();
	for (l1c = 0; l1c < 8; l1c++)
	{
		if (byte2 & 1 << l1c)
		{
			set_arg1();
			if (opsize == 2)
				write_reg(l1c, SIZE_LONG, read_l(arg1));
			if (opsize == 1)
				write_reg(l1c, SIZE_WORD, read_w(arg1));
		}
	}
	for (l1c = 0; l1c < 8; l1c++)
	{
		if (byte1 & 1 << l1c)
		{
			set_arg1();
			if (opsize == 2)
				write_reg(REG_A0 + l1c, SIZE_LONG, read_l(arg1));
			if (opsize == 1)
				write_reg(REG_A0 + l1c, SIZE_WORD, read_w(arg1));
		}
	}
}

/* The instructions, in groups by the high four bits of the first byte of
   the opcode as the comments of upstream's single switch had them; each
   group's cases are on the high seven bits. */

/* 00-0F */
static void ops_00_0f(void)
{
	type8 l1c;

	switch (byte1 >> 1)
	{
	case 0x00:
		if (byte1 == 0x00)
		{
			if (byte2 == 0x3c || byte2 == 0x7c)
			{
				/* OR immediate to CCR (30D9) */
				read_word();
				LOG(("or_ccr #%.2x", byte2));
				if (byte2 & 0x01)
					emu_cpu.cflag = 0xff;
				if (byte2 & 0x02)
					emu_cpu.vflag = 0xff;
				if (byte2 & 0x04)
					emu_cpu.zflag = 0xff;
				if (byte2 & 0x08)
					emu_cpu.nflag = 0xff;
			}
			else
			{
				/* OR [27df] */
				LOG(("or"));
				get_arg();
				do_or();
			}
		}
		else
			check_btst();
		break;

	case 0x01:
		if (byte1 == 0x02)
		{
			if (byte2 == 0x3c || byte2 == 0x7c)
			{
				/* AND immediate to CCR */
				read_word();
				LOG(("and_ccr #%.2x", byte2));
				if (!(byte2 & 0x01))
					emu_cpu.cflag = 0;
				if (!(byte2 & 0x02))
					emu_cpu.vflag = 0;
				if (!(byte2 & 0x04))
					emu_cpu.zflag = 0;
				if (!(byte2 & 0x08))
					emu_cpu.nflag = 0;
			}
			else
			{
				/* AND */
				LOG(("and"));
				get_arg();
				do_and();
			}
		}
		else
			check_btst();
		break;

	case 0x02:
		if (byte1 == 0x04)
		{
			/* SUB */
			LOG(("sub"));
			get_arg();
			do_sub(0);
		}
		else
			check_btst();
		break;

	case 0x03:
		if (byte1 == 0x06)
		{
			/* ADD */
			LOG(("addi"));
			get_arg();
			do_add(0);
		}
		else
			check_btst();
		break;

	case 0x04:
		if (byte1 == 0x08)
		{
			/* bit operations (immediate) */
			set_info((type8)(byte2 & 0x3f));
			l1c = (effective(emu_cpu.pc))[1];
			emu_cpu.pc += 2;
			set_arg1();
			do_bop(byte2, l1c);
		}
		else
			check_btst();
		break;

	case 0x05:
		if (byte1 == 0x0a)
		{
			if (byte2 == 0x3c || byte2 == 0x7c)
			{
				/* EOR immediate to CCR */
				read_word();
				LOG(("eor_ccr #%.2X", byte2));
				if (byte2 & 0x01)
					emu_cpu.cflag ^= 0xff;
				if (byte2 & 0x02)
					emu_cpu.vflag ^= 0xff;
				if (byte2 & 0x04)
					emu_cpu.zflag ^= 0xff;
				if (byte2 & 0x08)
					emu_cpu.nflag ^= 0xff;
			}
			else
			{
				/* EOR */
				LOG(("eor"));
				get_arg();
				do_eor();
			}
		}
		else
			check_btst();
		break;

	case 0x06:
		if (byte1 == 0x0c)
		{
			/* CMP */
			LOG(("cmp"));
			get_arg();
			do_cmp();
		}
		else
			check_btst();
		break;

	case 0x07:
		check_btst();
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
}

/* 10-1F [3327] MOVE.B */
static void ops_10_1f(void)
{
	type8 l1c;

	switch (byte1 >> 1)
	{
	case 0x08: case 0x09: case 0x0a: case 0x0b:
	case 0x0c: case 0x0d: case 0x0e: case 0x0f:

		LOG(("move.b"));
		set_info((type8)(byte2 & 0x3f));
		set_arg1();
		swap_args();
		l1c = (byte1 >> 1 & 0x07) | (byte2 >> 3 & 0x18) | (byte1 << 5 & 0x20);
		set_info(l1c);
		set_arg1();
		do_move();
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
}

/* 20-2F [32d1] MOVE.L */
static void ops_20_2f(void)
{
	type8 l1c;

	switch (byte1 >> 1)
	{
	case 0x10: case 0x11: case 0x12: case 0x13:
	case 0x14: case 0x15: case 0x16: case 0x17:

		LOG(("move.l"));
		set_info((type8)((byte2 & 0x3f) | 0x80));
		set_arg1();
		swap_args();
		l1c = (byte1 >> 1 & 0x07) | (byte2 >> 3 & 0x18) | (byte1 << 5 & 0x20);
		set_info((type8)(l1c | 0x80));
		set_arg1();
		do_move();
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
}

/* 30-3F [3327] MOVE.W */
static void ops_30_3f(void)
{
	type8 l1c;

	switch (byte1 >> 1)
	{
	case 0x18: case 0x19: case 0x1a: case 0x1b:
	case 0x1c: case 0x1d: case 0x1e: case 0x1f:

		LOG(("move.w"));
		set_info((type8)((byte2 & 0x3f) | 0x40));
		set_arg1();
		swap_args();
		l1c = (byte1 >> 1 & 0x07) | (byte2 >> 3 & 0x18) | (byte1 << 5 & 0x20);
		set_info((type8)(l1c | 0x40));
		set_arg1();
		do_move();
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
}

/* 40-4F various commands */
static void ops_40_4f(void)
{
	type32 tmp32;

	switch (byte1 >> 1)
	{
	case 0x20:
		if (byte1 == 0x40)
		{
			/* [31d5] */
			ms_fatal("unimplemented instructions NEGX and MOVE SR,xx");
		}
		else
			check_lea();
		break;

	case 0x21:
		if (byte1 == 0x42)
		{
			/* [3188] */
			if ((byte2 & 0xc0) == 0xc0)
			{
				ms_fatal("unimplemented instruction MOVE CCR,xx");
			}
			else
			{
				/* CLR */
				LOG(("clr"));
				set_info(byte2);
				set_arg1();
				if (opsize == 0)
					arg1[0] = 0;
				if (opsize == 1)
					write_w(arg1, 0);
				if (opsize == 2)
					write_l(arg1, 0);
				emu_cpu.nflag = emu_cpu.cflag = 0;
				emu_cpu.zflag = 0xff;
			}
		}
		else
			check_lea();
		break;

	case 0x22:
		if (byte1 == 0x44)
		{
			/* [31a0] */
			if ((byte2 & 0xc0) == 0xc0)
			{
				/* MOVE to CCR */
				LOG(("move_ccr"));
				emu_cpu.zflag = emu_cpu.nflag = emu_cpu.cflag = emu_cpu.vflag = 0;
				set_info((type8)(byte2 & 0x7f));
				set_arg1();
				byte2 = arg1[1];
				if (byte2 & 0x01)
					emu_cpu.cflag = 0xff;
				if (byte2 & 0x02)
					emu_cpu.vflag = 0xff;
				if (byte2 & 0x04)
					emu_cpu.zflag = 0xff;
				if (byte2 & 0x08)
					emu_cpu.nflag = 0xff;
			}
			else
			{
				LOG(("neg"));
				set_info(byte2);	/* NEG */
				set_arg1();
				emu_cpu.cflag = 0xff;
				if (opsize == 0)
				{
					arg1[0] = (-arg1[0]);
					emu_cpu.cflag = arg1[0] ? 0xff : 0;
				}
				if (opsize == 1)
				{
					write_w(arg1, (type16)(-1 * read_w(arg1)));
					emu_cpu.cflag = read_w(arg1) ? 0xff : 0;
				}
				if (opsize == 2)
				{
					write_l(arg1, -1 * read_l(arg1));
					emu_cpu.cflag = read_l(arg1) ? 0xff : 0;
				}
				emu_cpu.vflag = 0;
				set_flags();
			}
		}
		else
			check_lea();
		break;

	case 0x23:
		if (byte1 == 0x46)
		{
			if ((byte2 & 0xc0) == 0xc0)
			{
				ms_fatal("unimplemented instruction MOVE xx,SR");
			}
			else
			{
				LOG(("not"));
				set_info(byte2);	/* NOT */
				set_arg1();
				tmparg[0] = tmparg[1] = tmparg[2] = tmparg[3] = 0xff;
				arg2 = tmparg;
				do_eor();
			}
		}
		else
			check_lea();
		break;

	case 0x24:
		if (byte1 == 0x48)
		{
			if ((byte2 & 0xf8) == 0x40)
			{
				LOG(("swap"));
				opsize = 2;	/* SWAP */
				admode = 0;
				regnr = byte2 & 0x07;
				set_arg1();
				tmp32 = read_w(arg1);
				write_w(arg1, read_w(arg1 + 2));
				write_w(arg1 + 2, (type16)tmp32);
				set_flags();
			}
			else if ((byte2 & 0xf8) == 0x80)
			{
				LOG(("ext.w"));
				opsize = 1;	/* EXT.W */
				admode = 0;
				regnr = byte2 & 0x07;
				set_arg1();
				if (arg1[1] > 0x7f)
					arg1[0] = 0xff;
				else
					arg1[0] = 0;
				set_flags();
			}
			else if ((byte2 & 0xf8) == 0xc0)
			{
				LOG(("ext.l"));
				opsize = 2;	/* EXT.L */
				admode = 0;
				regnr = byte2 & 0x07;
				set_arg1();
				if (read_w(arg1 + 2) > 0x7fff)
					write_w(arg1, 0xffff);
				else
					write_w(arg1, 0);
				set_flags();
			}
			else if ((byte2 & 0xc0) == 0x40)
			{
				LOG(("pea"));
				set_info((type8)((byte2 & 0x3f) | 0x80));	/* PEA */
				set_arg1();
				if (is_reversible)
					push(arg1i);
				else
					ms_fatal("illegal addressing mode for PEA");
			}
			else
			{
				check_movem();	/* MOVEM */
			}
		}
		else
			check_lea();
		break;

	case 0x25:
		if (byte1 == 0x4a)
		{
			/* [3219] TST */
			if ((byte2 & 0xc0) == 0xc0)
			{
				ms_fatal("unimplemented instruction TAS");
			}
			else
			{
				LOG(("tst"));
				set_info(byte2);
				set_arg1();
				emu_cpu.cflag = emu_cpu.vflag = 0;
				set_flags();
			}
		}
		else
			check_lea();
		break;

	case 0x26:
		if (byte1 == 0x4c)
			check_movem2();		/* [3350] MOVEM.L (Ax)+,A/Dx */
		else
			check_lea();	/* LEA */
		break;

	case 0x27:
		if (byte1 == 0x4e)
		{
			/* [3290] */
			if (byte2 == 0x75)
			{
				/* RTS */
				LOG(("rts\n"));
				emu_cpu.pc = pop();
			}
			else if (byte2 == 0x71)
			{
				/* NOP */
				LOG(("nop"));
			}
			else if ((byte2 & 0xc0) == 0xc0)
			{
				/* indir JMP */
				LOG(("jmp"));
				set_info((type8)(byte2 | 0xc0));
				set_arg1();
				if (is_reversible)
					emu_cpu.pc = arg1i;
				else
					ms_fatal("illegal addressing mode for JMP");
			}
			else if ((byte2 & 0xc0) == 0x80)
			{
				LOG(("jsr"));
				set_info((type8)(byte2 | 0xc0));		/* indir JSR */
				set_arg1();
				push(emu_cpu.pc);
				if (is_reversible)
					emu_cpu.pc = arg1i;
				else
					ms_fatal("illegal addressing mode for JSR");
			}
			else
			{
				ms_fatal("unimplemented instructions 0x4EXX");
			}
		}
		else
			check_lea();	/* LEA */
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
}

/* 50-5F [2ed5] ADDQ/SUBQ/Scc/DBcc */
static void ops_50_5f(void)
{
	type8 l1c;

	switch (byte1 >> 1)
	{
	case 0x28: case 0x29: case 0x2a: case 0x2b:
	case 0x2c: case 0x2d: case 0x2e: case 0x2f:

		if ((byte2 & 0xc0) == 0xc0)
		{
			set_info((type8)(byte2 & 0x3f));
			set_arg1();
			if (admode == 1)
			{
				/* DBcc */
				LOG(("dbcc"));
				if (condition(byte1) == 0)
				{
					arg1 = (arg1 - (type8 *) emu_cpu.areg) + (type8 *) emu_cpu.dreg - 1;
					write_w(arg1, (type16)(read_w(arg1) - 1));
					if (read_w(arg1) != 0xffff)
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
				arg1[0] = condition(byte1) ? 0xff : 0;
			}
		}
		else
		{
			set_info(byte2);
			set_arg1();
			quick_flag = (admode == 1) ? 0xff : 0;
			l1c = byte1 >> 1 & 0x07;
			tmparg[0] = tmparg[1] = tmparg[2] = 0;
			tmparg[3] = l1c ? l1c : 8;
			arg2 = reg_align(tmparg, opsize);
			{
#ifdef LOGEMU
				type32s outnum = 0;
				switch (opsize)
				{
				case 0:
					outnum = (type8s) arg2[0];
					break;
				case 1:
					outnum = (type16s) read_w(arg2);
					break;
				case 2:
					outnum = (type32s) read_l(arg2);
					break;
				}
#endif
				if ((byte1 & 0x01) == 1)
				{
					LOG(("subq #%.8X", outnum));
					do_sub(0);	/* SUBQ */
				}
				else
				{
					LOG(("addq #%.8X", outnum));
					do_add(0);	/* ADDQ */
				}
			}
		}
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
}

/* 60-6F [26ba] Bcc */
static void ops_60_6f(void)
{
	switch (byte1 >> 1)
	{
	case 0x30:
		if (byte1 == 0x61)
		{
			/* BRA, BSR */
			LOG(("bsr"));
			if (byte2 == 0)
				push(emu_cpu.pc + 2);
			else
				push(emu_cpu.pc);
		}
#ifdef LOGEMU
		else
			out("bra");
#endif
		if ((byte1 == 0x60) && (byte2 == 0xfe))
		{
			ms_flush();	/* flush stdout */
			ms_stop();	/* infinite loop - just exit */
		}
		branch(byte2);
		break;

	case 0x31: case 0x32: case 0x33: case 0x34:
	case 0x35: case 0x36: case 0x37:

		if (condition(byte1) == 0)
		{
			LOG(("beq.s"));
			if (byte2 == 0)
				emu_cpu.pc += 2;
		}
		else
		{
			LOG(("bra"));
			branch(byte2);
		}
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
}

/* 70-7F [260a] MOVEQ */
static void ops_70_7f(void)
{
	switch (byte1 >> 1)
	{
	case 0x38: case 0x39: case 0x3a: case 0x3b:
	case 0x3c: case 0x3d: case 0x3e: case 0x3f:

		LOG(("moveq"));
		arg1 = (type8 *) & emu_cpu.dreg[byte1 >> 1 & 0x07];
		if (byte2 > 127)
			emu_cpu.nflag = arg1[0] = arg1[1] = arg1[2] = 0xff;
		else
			emu_cpu.nflag = arg1[0] = arg1[1] = arg1[2] = 0;
		arg1[3] = byte2;
		emu_cpu.zflag = byte2 ? 0 : 0xff;
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
}

/* 80-8F [2f36] */
static void ops_80_8f(void)
{
	switch (byte1 >> 1)
	{
	case 0x40: case 0x41: case 0x42: case 0x43:
	case 0x44: case 0x45: case 0x46: case 0x47:

		if ((byte2 & 0xc0) == 0xc0)
		{
			ms_fatal("unimplemented instructions DIVS and DIVU");
		}
		else if (((byte2 & 0xf0) == 0) && ((byte1 & 0x01) != 0))
		{
			ms_fatal("unimplemented instruction SBCD");
		}
		else
		{
			LOG(("or?"));
			set_info(byte2);
			set_arg1();
			set_arg2(1, byte1);
			if ((byte1 & 0x01) == 0)
				swap_args();
			do_or();
		}
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
}

/* 90-9F [3005] SUB */
static void ops_90_9f(void)
{
	switch (byte1 >> 1)
	{
	case 0x48: case 0x49: case 0x4a: case 0x4b:
	case 0x4c: case 0x4d: case 0x4e: case 0x4f:

		LOG(("sub"));
		quick_flag = 0;
		if ((byte2 & 0xc0) == 0xc0)
		{
			if ((byte1 & 0x01) == 1)
				set_info((type8)(byte2 & 0xbf));
			else
				set_info((type8)(byte2 & 0x7f));
			set_arg1();
			set_arg2_nosize(0, byte1);
			swap_args();
			do_sub(1);
		}
		else
		{
			set_info(byte2);
			set_arg1();
			set_arg2(1, byte1);
			if ((byte1 & 0x01) == 0)
				swap_args();
			do_sub(0);
		}
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
}

/* A0-AF various special commands [LINE_A] */
static void ops_a0_af(void)
{
	switch (byte1 >> 1)
	{
	case 0x50: case 0x56: case 0x57:		/* [2521] */
		do_line_a(byte2);
		LOG(("LINE_A A0%.2X", byte2));
		break;

	case 0x51:
		LOG(("rts\n"));
		emu_cpu.pc = pop();	/* RTS */
		break;

	case 0x52:
		LOG(("bsr"));
		if (byte2 == 0)
			push(emu_cpu.pc + 2);	/* BSR */
		else
			push(emu_cpu.pc);
		branch(byte2);
		break;

	case 0x53:
		if ((byte2 & 0xc0) == 0xc0)
		{
			/* TST [321d] */
			ms_fatal("unimplemented instructions LINE_A #$6C0-#$6FF");
		}
		else
		{
			LOG(("tst"));
			set_info(byte2);
			set_arg1();
			emu_cpu.cflag = emu_cpu.vflag = 0;
			set_flags();
		}
		break;

	case 0x54:
		check_movem();
		break;

	case 0x55:
		check_movem2();
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
}

/* B0-BF [2fe4] */
static void ops_b0_bf(void)
{
	switch (byte1 >> 1)
	{
	case 0x58: case 0x59: case 0x5a: case 0x5b:
	case 0x5c: case 0x5d: case 0x5e: case 0x5f:

		if ((byte2 & 0xc0) == 0xc0)
		{
			LOG(("cmp"));
			if ((byte1 & 0x01) == 1)
				set_info((type8)(byte2 & 0xbf));
			else
				set_info((type8)(byte2 & 0x7f));
			set_arg1();
			set_arg2(0, byte1);
			swap_args();
			do_cmp();	/* CMP */
		}
		else
		{
			if ((byte1 & 0x01) == 0)
			{
				LOG(("cmp"));
				set_info(byte2);
				set_arg1();
				set_arg2(1, byte1);
				swap_args();
				do_cmp();	/* CMP */
			}
			else
			{
				LOG(("eor"));
				set_info(byte2);
				set_arg1();
				set_arg2(1, byte1);
				do_eor();	/* EOR */
			}
		}
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
}

/* C0-CF [2f52] EXG, AND */
static void ops_c0_cf(void)
{
	type32 tmp32;

	switch (byte1 >> 1)
	{
	case 0x60: case 0x61: case 0x62: case 0x63:
	case 0x64: case 0x65: case 0x66: case 0x67:

		if ((byte1 & 0x01) == 0)
		{
			if ((byte2 & 0xc0) == 0xc0)
			{
				ms_fatal("unimplemented instruction MULU");
			}
			else
			{
				/* AND */
				LOG(("and"));
				set_info(byte2);
				set_arg1();
				set_arg2(1, byte1);
				if ((byte1 & 0x01) == 0)
					swap_args();
				do_and();
			}
		}
		else
		{
			if ((byte2 & 0xf8) == 0x40)
			{
				LOG(("exg (dx)"));
				opsize = 2;	/* EXG Dx,Dx */
				set_arg2(1, (type8)(byte2 << 1));
				swap_args();
				set_arg2(1, byte1);
				tmp32 = read_l(arg1);
				write_l(arg1, read_l(arg2));
				write_l(arg2, tmp32);
			}
			else if ((byte2 & 0xf8) == 0x48)
			{
				opsize = 2;	/* EXG Ax,Ax */
				LOG(("exg (ax)"));
				set_arg2(0, (type8)(byte2 << 1));
				swap_args();
				set_arg2(0, byte1);
				tmp32 = read_l(arg1);
				write_l(arg1, read_l(arg2));
				write_l(arg2, tmp32);
			}
			else if ((byte2 & 0xf8) == 0x88)
			{
				opsize = 2;	/* EXG Dx,Ax */
				LOG(("exg (dx,ax)"));
				set_arg2(0, (type8)(byte2 << 1));
				swap_args();
				set_arg2(1, byte1);
				tmp32 = read_l(arg1);
				write_l(arg1, read_l(arg2));
				write_l(arg2, tmp32);
			}
			else
			{
				if ((byte2 & 0xc0) == 0xc0)
				{
					ms_fatal("unimplemented instruction MULS");
				}
				else
				{
					set_info(byte2);
					set_arg1();
					set_arg2(1, byte1);
					if ((byte1 & 0x01) == 0)
						swap_args();
					do_and();
				}
			}
		}
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
}

/* D0-DF [2fc8] ADD */
static void ops_d0_df(void)
{
	switch (byte1 >> 1)
	{
	case 0x68: case 0x69: case 0x6a: case 0x6b:
	case 0x6c: case 0x6d: case 0x6e: case 0x6f:

		LOG(("add"));
		quick_flag = 0;
		if ((byte2 & 0xc0) == 0xc0)
		{
			if ((byte1 & 0x01) == 1)
				set_info((type8)(byte2 & 0xbf));
			else
				set_info((type8)(byte2 & 0x7f));
			set_arg1();
			set_arg2_nosize(0, byte1);
			swap_args();
			do_add(1);
		}
		else
		{
			set_info(byte2);
			set_arg1();
			set_arg2(1, byte1);
			if ((byte1 & 0x01) == 0)
				swap_args();
			do_add(0);
		}
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
}

/* E0-EF [3479] LSR ASL ROR ROL */
static void ops_e0_ef(void)
{
	type8 l1c;

	switch (byte1 >> 1)
	{
	case 0x70: case 0x71: case 0x72: case 0x73:
	case 0x74: case 0x75: case 0x76: case 0x77:

		LOG(("lsr,asl,ror,rol"));
		if ((byte2 & 0xc0) == 0xc0)
		{
			set_info((type8)(byte2 & 0xbf));		/* OP Dx */
			set_arg1();
			l1c = 1;	/* steps=1 */
			byte2 = (byte1 >> 1) & 0x03;
		}
		else
		{
			set_info((type8)(byte2 & 0xc7));
			set_arg1();
			if ((byte2 & 0x20) == 0)
			{
				/* immediate */
				l1c = (byte1 >> 1) & 0x07;
				if (l1c == 0)
					l1c = 8;
			}
			else
			{
				l1c = (type8)read_reg(byte1 >> 1 & 0x07, SIZE_BYTE);
			}
			byte2 = (byte2 >> 3) & 0x03;
		}
		if ((byte1 & 0x01) == 0)
		{
			/* right */
			while (l1c-- > 0)
			{
				if (opsize == 0)
				{
					emu_cpu.cflag = arg1[0] & 0x01 ? 0xff : 0;
					arg1[0] >>= 1;
					if (emu_cpu.cflag && (byte2 == 3))
						arg1[0] |= 0x80;
				}
				if (opsize == 1)
				{
					emu_cpu.cflag = read_w(arg1) & 0x01 ? 0xff : 0;
					write_w(arg1, (type16)(read_w(arg1) >> 1));
					if (emu_cpu.cflag && (byte2 == 3))
						write_w(arg1, (type16)(read_w(arg1) | ((type16) 1 << 15)));
				}
				if (opsize == 2)
				{
					emu_cpu.cflag = read_l(arg1) & 0x01 ? 0xff : 0;
					write_l(arg1, read_l(arg1) >> 1);
					if (emu_cpu.cflag && (byte2 == 3))
						write_l(arg1, read_l(arg1) | ((type32) 1 << 31));
				}
			}
		}
		else
		{
			/* left */
			while (l1c-- > 0)
			{
				if (opsize == 0)
				{
					emu_cpu.cflag = arg1[0] & 0x80 ? 0xff : 0;	/* [3527] */
					arg1[0] <<= 1;
					if (emu_cpu.cflag && (byte2 == 3))
						arg1[0] |= 0x01;
				}
				if (opsize == 1)
				{
					emu_cpu.cflag = read_w(arg1) & ((type16) 1 << 15) ? 0xff : 0;
					write_w(arg1, (type16)(read_w(arg1) << 1));
					if (emu_cpu.cflag && (byte2 == 3))
						write_w(arg1, (type16)(read_w(arg1) | 0x01));
				}
				if (opsize == 2)
				{
					emu_cpu.cflag = read_l(arg1) & ((type32) 1 << 31) ? 0xff : 0;
					write_l(arg1, read_l(arg1) << 1);
					if (emu_cpu.cflag && (byte2 == 3))
						write_l(arg1, read_l(arg1) | 0x01);
				}
			}
		}
		set_flags();
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
}

/* F0-FF [24f3] LINE_F */
static void ops_f0_ff(void)
{
	type16 ptr;

	switch (byte1 >> 1)
	{
	case 0x78: case 0x79: case 0x7a: case 0x7b:
	case 0x7c: case 0x7d: case 0x7e: case 0x7f:

		if (emu_game.version == 0)
		{
			/* hardcoded jump */
			char_out((type8)read_reg(REG_D1, SIZE_BYTE));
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
			LOG(("LINK: %.2X,%.2X", byte1, byte2));
			ptr = (byte1 & 7) << 8 | byte2;
			if (ptr >= emu_game.fl_size)
			{
				if ((byte1 & 8) == 0)
					push(emu_cpu.pc);
				ptr = byte1 << 8 | byte2 | 0x0800;
				ptr = emu_game.fl_tab + 2 * (ptr ^ 0xffff);
				emu_cpu.pc = (type32) ptr + (type16s) read_w(effective(ptr));
			}
			else
			{
				push(emu_cpu.pc);
				emu_cpu.pc = emu_game.fl_sub;
			}
		}
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
}

/* The groups by the high four bits of the first byte. */
static void (*const ops[16])(void) =
{
	ops_00_0f, ops_10_1f, ops_20_2f, ops_30_3f,
	ops_40_4f, ops_50_5f, ops_60_6f, ops_70_7f,
	ops_80_8f, ops_90_9f, ops_a0_af, ops_b0_bf,
	ops_c0_cf, ops_d0_df, ops_e0_ef, ops_f0_ff
};

type8 ms_rungame(void)
{
#ifdef LOGEMU
	static int stat = 0;
#endif

	if (!emu_cpu.running)
		return emu_cpu.running;
	if (emu_game.version == 5)
		return native_run();
	if (emu_cpu.pc == emu_game.undo_pc)
		save_undo();

#ifdef LOGEMU
	if (emu_cpu.pc == 0x0000)
		stat = 0;
	if (stat)
	{
		log_status();
		fflush(dbg_log);
	}

	fprintf(dbg_log, "%.8X: ", emu_cpu.pc);
#endif
	emu_cpu.i_count++;
	read_word();
	ops[byte1 >> 4]();
#ifdef LOGEMU
	fprintf(dbg_log, "\n");
#endif
	return emu_cpu.running;
}
