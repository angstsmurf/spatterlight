/* load.h: reading a game file into zxmemory (load.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_LOAD_H
#define UNQUILL_LOAD_H

void load_z80(void);		/* .z80 snapshot */
void load_tzx(void);		/* .tzx tape image */
void load_t64(void);		/* C64 .T64 tape image */
void show_zx_loadscreen(void);	/* the loading screen a .z80 or .tzx had */

/* Whether the 12 bytes at `p` are a Spectrum Quill database's colour table. */
int zx_signature(const uchar *p);

/* Whether a Spectrum database at `zxptr` reads as an early game. */
int early_layout_fits(ushort zxptr);

#endif
