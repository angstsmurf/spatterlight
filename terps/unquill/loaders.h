/* loaders.h: what the loaders of each medium share (load.c, load_tape.c,
 * load_disk.c, load_c64.c, loadscreen.c). Not for the rest of UnQuill,
 * which has load.h.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_LOADERS_H
#define UNQUILL_LOADERS_H

#include "zxfind.h"

/* The most parts a tape or disk is taken to hold. */
#define TAPE_PARTS_MAX ZX_TAPE_PARTS_MAX

/* Of a database's header, the counts and the addresses of the tables. Two
 * copies of one part have it alike (King Kong Quest, whose copies differ in
 * a byte further on); two parts don't. */
#define DB_HEADER_LEN	26

/* The C64 database's header, where load_c64.c moves it. */
#define C64_HEADER	0x804

/* A tape or disk may hold a game in parts (Bugsy, Wolfman) or several
 * games (Time and Space): each database is a part, and tape_part is the one
 * played. */
struct parts
{
    uchar headers[TAPE_PARTS_MAX][DB_HEADER_LEN];
    uchar *img;		/* the memory of the part to play */
    int wanted, found;
    uchar arch;		/* and the machine it is for */
    ushort mem_base, mem_size;
};

void parts_begin(struct parts *p);

/* Count the game now in zxmemory, whose database header is at `header`,
 * as a part if it has not been seen before. Returns 1 if it is the one
 * to play, as far as is known: the first, until the wanted one turns up. */
int parts_add(struct parts *p, size_t header);

/* Lay down the part to play, if there is any. */
void parts_end(struct parts *p, const char *medium);

/* Say what was loaded, unless load_quiet is set. */
void say(const char *s);

/* Of a tape or disk with several parts, say which one this is. */
void tell_part(void);

/* The whole game file, which the caller frees; `kind` names its format for
 * the error message. */
uchar *read_whole_file(const char *kind, long *len);

/* Hand a 64K RAM image to the interpreter: a Spectrum's from 0x5C00 up, as
 * a .sna, or a CPC's, as a CPCEMU snapshot. */
void zx_take(const uchar *img);
void cpc_take(const uchar *img);

/* The CPC game found on a tape or a disk, as a part (a cpc_found_fn). */
int cpc_found(void *ctx, const uchar *img);

/* Keep a copy of the SCREEN$ at `screen` (ZX_SCREEN_SIZE bytes) as the
 * loading screen, in place of any kept before. */
void loadscreen_keep(const uchar *screen);

/* The loaders of each medium. */
void load_zx_tape(int tap);	/* load_tape.c */
void load_cdt(void);
void load_dsk(void);		/* load_disk.c */
void load_mgt(void);
void load_trd(void);
void load_t64(void);		/* load_c64.c */
void load_d64(void);

#endif
