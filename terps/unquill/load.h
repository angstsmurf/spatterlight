/* load.h: reading a game file, and making it the one played (load.c and
 * the loaders of each medium, which share loaders.h).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_LOAD_H
#define UNQUILL_LOAD_H

#include "unquill.h"

/* The most Time Thief wedge files (wedge.c) kept of a part: its four,
 * and room for a disk that has one twice. */
#define LOADED_WEDGES	8

/* A game file as read: the memory of the part wanted and what goes with
 * it, before anything of the interpreter's is changed. Counting the parts
 * of a file is reading it and looking at `parts` (partflow.c). */
struct loaded
{
    /* What was found. */
    uchar *img;			/* 64K: the machine's memory */
    char arch;			/* ARCH_ */
    char dbver;			/* DB_, or -1: find_database() decides */
    ushort mem_base, mem_size;	/* the part of img the game is read from */
    int parts, part;		/* how many the file holds; the one read */
    const char *medium;		/* "tape" or "disk": what holds them */
    uchar *screen;		/* the Spectrum loading screen, or NULL */
    struct
    {
	char name[32];
	uchar *prg;
	long len;
    } wedge[LOADED_WEDGES];	/* the part's wedge files, by name */
    int wedges;
    char said[128];		/* what to tell the player was loaded */
};

/* Read the game file `f`, named `name`, by its extension: .z80, .tzx,
 * .tap, .cdt, .dsk, .mgt, .trd, .t64, .d64, or else a .sna, CPCEMU or VICE
 * snapshot. Of a tape or disk with several parts, part `part` (from 1;
 * the first if there is no such part). Stops UnQuill (die) if it holds no
 * game. loaded_free() frees what it fills in. */
void load_file(struct loaded *game, FILE *f, const char *name, int part);

/* Make the game read the one played: zxmemory, arch, mem_base, mem_size,
 * dbver where the file decides it, tape_part(s), parts_medium, the loading
 * screen and the wedge files. */
void loaded_install(const struct loaded *game);

/* Tell the player what was loaded, and which part it is. */
void loaded_tell(const struct loaded *game);

void loaded_free(struct loaded *game);

/* List the formats load_file() knows, one to a line, for usage(). */
void list_formats(FILE *f);

/* The database header's address. On the Spectrum this also decides whether
 * the database is an early one, unless -l already said. */
ushort find_database(void);

/* Show the loading screen the game file had, if any, and wait for a key
 * (loadscreen.c). */
void show_zx_loadscreen(void);

/* That screen (ZX_SCREEN_SIZE bytes), or NULL. */
const uchar *loaded_screen(void);

/* Fix what is wrong in the games that need it, by their database at
 * zxptr (gamefix.c, gamefixes.c): before parse_header() reads it. */
void fix_known_games(ushort zxptr);

#endif
