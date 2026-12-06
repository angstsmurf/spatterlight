/* load.h: reading a game file into zxmemory (load.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_LOAD_H
#define UNQUILL_LOAD_H

/* Read the game file into zxmemory, by its extension: .z80, .tzx, .t64, or
 * else a .sna, CPCEMU or VICE snapshot. Sets arch, mem_base and mem_size,
 * and dbver where the format decides it. */
void load_game_file(void);

/* The database header's address. On the Spectrum this also decides whether
 * the database is an early one, unless -l already said. */
ushort find_database(void);

void show_zx_loadscreen(void);
const uchar *loaded_screen(void);	/* that screen, or NULL */	/* the loading screen a .z80 or .tzx had */

#endif
