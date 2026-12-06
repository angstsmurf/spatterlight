/* load.h: reading a game file into zxmemory (load.c and the loaders of each
 * medium, which share loaders.h).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_LOAD_H
#define UNQUILL_LOAD_H

#include "unquill.h"

/* Read the game file into zxmemory, by its extension: .z80, .tzx, .tap,
 * .cdt, .dsk, .mgt, .trd, .t64, .d64, or else a .sna, CPCEMU or VICE
 * snapshot. Sets arch, mem_base and mem_size,
 * and dbver where the format decides it. */
void load_game_file(void);

/* Set while a file is loaded only to count its parts (partflow.c), so that
 * load_game_file() says nothing. */
extern int load_quiet;

/* List the formats load_game_file() knows, one to a line, for usage(). */
void list_formats(FILE *f);

/* The database header's address. On the Spectrum this also decides whether
 * the database is an early one, unless -l already said. */
ushort find_database(void);

/* Show the loading screen the game file had, if any, and wait for a key
 * (loadscreen.c). */
void show_zx_loadscreen(void);

/* That screen, or NULL. */
const uchar *loaded_screen(void);

/* Fix what is wrong in the games that need it, by their database at
 * zxptr (gamefix.c, gamefixes.c): before parse_header() reads it. */
void fix_known_games(ushort zxptr);

#endif
