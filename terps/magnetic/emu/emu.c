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
static type16 fl_sub, fl_tab, fl_size, fp_tab;
static type8 lastchar = 0;
static type8 quick_flag = 0;

static const type8s undo_ok[] = "\n[Previous turn undone.]";
static const type8s undo_fail[] = "\n[You can't \"undo\" what hasn't been done!]";
static const type8s not_supported[] = "[This function is not supported.]\n";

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
static type8 *effective(type32 ptr)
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

static type32 pop(void)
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
		tmp += fp_tab;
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

static void do_line_a(void)
{
	type8 l1c;
	type8s *str;
	type16 ptr, ptr2, tmp16;
	type32 tmp32;

#ifdef LOGGFX
/*
	if (((byte2-0xdd) == 4) || ((byte2-0xdd) == 13))
		out2("--> %d\n",byte2-0xdd);
	else
		out2("LINE A %d\n",byte2-0xdd);
 */
#endif
	if ((byte2 < 0xdd) || (emu_game.version < 4 && byte2 < 0xe4) || (emu_game.version < 2 && byte2 < 0xed))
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
		switch (byte2 - 0xdd)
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
			emu_cpu.zflag = (byte2 == 0xe5) ? 0xff : 0;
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
				fl_sub = (type16)read_reg(REG_A3, SIZE_WORD);
			if (emu_game.version > 1)
			{
				fl_tab = (type16)read_reg(REG_A5, SIZE_WORD);
				fl_size = (type16)read_reg(REG_D7, SIZE_WORD) + 1;
				/* A3 [routine], A5 [table] and D7 [table-size] */
			}
			if (emu_game.version > 2)
			{
				fp_tab = (type16)read_reg(REG_A6, SIZE_WORD);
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
		do_line_a();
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
			emu_cpu.pc = fl_sub;
		}
		else
		{
			/* programmable shortcuts from table */
			LOG(("LINK: %.2X,%.2X", byte1, byte2));
			ptr = (byte1 & 7) << 8 | byte2;
			if (ptr >= fl_size)
			{
				if ((byte1 & 8) == 0)
					push(emu_cpu.pc);
				ptr = byte1 << 8 | byte2 | 0x0800;
				ptr = fl_tab + 2 * (ptr ^ 0xffff);
				emu_cpu.pc = (type32) ptr + (type16s) read_w(effective(ptr));
			}
			else
			{
				push(emu_cpu.pc);
				emu_cpu.pc = fl_sub;
			}
		}
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
}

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
	switch (byte1 >> 4)
	{
	case 0x0:
		ops_00_0f();
		break;
	case 0x1:
		ops_10_1f();
		break;
	case 0x2:
		ops_20_2f();
		break;
	case 0x3:
		ops_30_3f();
		break;
	case 0x4:
		ops_40_4f();
		break;
	case 0x5:
		ops_50_5f();
		break;
	case 0x6:
		ops_60_6f();
		break;
	case 0x7:
		ops_70_7f();
		break;
	case 0x8:
		ops_80_8f();
		break;
	case 0x9:
		ops_90_9f();
		break;
	case 0xa:
		ops_a0_af();
		break;
	case 0xb:
		ops_b0_bf();
		break;
	case 0xc:
		ops_c0_cf();
		break;
	case 0xd:
		ops_d0_df();
		break;
	case 0xe:
		ops_e0_ef();
		break;
	case 0xf:
		ops_f0_ff();
		break;
	}
#ifdef LOGEMU
	fprintf(dbg_log, "\n");
#endif
	return emu_cpu.running;
}
