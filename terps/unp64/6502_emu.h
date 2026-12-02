/* Code from Exomizer, as changed for UNP64.
 *
 * Copyright (c) 2002 - 2023 Magnus Lind
 * Modifications for UNP64: iAN CooG and Petter Sjölund
 * Based on code adapted to ScummVM by Avijeet Maurya
 *
 * Distributed under the zlib License by kind permission of the original
 * authors Magnus Lind and iAN CooG. The notice is in the file LICENSE in
 * this directory (terps/unp64), which has to go wherever this file goes.
 */

#ifndef UNP64_6502_EMU_H
#define UNP64_6502_EMU_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct CpuCtx {
	/* Counted only to give the raster register something to return; nothing
	 * is timed by it. */
	uint32_t _cycles;
	uint16_t _pc;
	uint8_t *_mem;
	uint8_t _sp;
	uint8_t _flags;
	uint8_t _a;
	uint8_t _x;
	uint8_t _y;

	/* What the I/O chips read back as, for as long as one unp64() call
	 * lasts (the layers of a nested packer see one continuous machine). */
	int _d011[2];  /* VIC $D011 as last written, and the raster line in $D012 */
	int _retfire;  /* CIA1 $DC00: joystick 2, fire toggles on every read */
	int _retspace; /* CIA1 $DC01: keyboard, space toggles on every read */
	/* Reads of the raster registers so far. While none happens, the cycle
	 * count can't change what the program does (unp64.c's loop check). */
	uint32_t _rasterReads;
} CpuCtx;

/* A CPU at power-on, as far as unp64 cares: all zero but the two input
 * ports, which read back as nothing pressed. */
static inline void resetCpu(CpuCtx *r) {
	const CpuCtx zero = {0};
	*r = zero;
	r->_retfire = 0xff;
	r->_retspace = 0xff;
}

/* Run one instruction. True if the emulation has to stop: an opcode that is
 * not implemented, or BRK. */
bool nextInst(CpuCtx *r);

#ifdef __cplusplus
}
#endif

#endif
