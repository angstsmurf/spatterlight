/* loaders.h: what the loaders of each medium share (load.c, load_tape.c,
 * load_disk.c, load_c64.c, loadscreen.c). Not for the rest of UnQuill,
 * which has load.h.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_LOADERS_H
#define UNQUILL_LOADERS_H

#include "unquill.h"
#include "load.h"
#include "zxfind.h"
#include "c64find.h"

/* The memory a loader fills in: a machine's 64K. */
#define IMAGE_SIZE	0x10000

/* The most parts a tape or disk is taken to hold. */
#define TAPE_PARTS_MAX ZX_TAPE_PARTS_MAX

/* Of a database's header, the counts and the addresses of the tables. Two
 * copies of one part have it alike (King Kong Quest, whose copies differ in
 * a byte further on); two parts don't. */
#define DB_HEADER_LEN	26

/* A game file being read: by the loader for its format, into `game`. */
struct loading
{
    FILE *file;
    const char *name;
    int want;			/* the part wanted, from 1 */
    struct loaded *game;
};

/* A tape or disk may hold a game in parts (Bugsy, Wolfman) or several
 * games (Time and Space): each database is a part, and game->part is the
 * one played. */
struct parts
{
    uchar headers[TAPE_PARTS_MAX][DB_HEADER_LEN];
    struct loaded *game;	/* where the part to play goes */
    int wanted, found;
};

void parts_begin(struct parts *p, struct loading *ld);

/* Count the game in `img`, the memory of a machine (ARCH_) whose database
 * header is at `header`, as a part if it has not been seen before; if it
 * is the one to play, as far as is known (the first, until the wanted one
 * turns up), it becomes the game's. Returns 1 if it is. */
int parts_add(struct parts *p, int arch, const uchar *img, size_t header);

/* How many parts there were, and which one is played, of a `medium`
 * ("tape", "disk"): if there were any. */
void parts_end(struct parts *p, const char *medium);

/* Of the file being read: what to tell the player was loaded. */
void loaded_say(struct loaded *game, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));

/* The whole game file, which the caller frees; `kind` names its format for
 * the error message. */
uchar *read_whole_file(struct loading *ld, const char *kind, long *len);

/* Make the 64K RAM image of a machine (ARCH_) the game's: read as it would
 * be that machine's snapshot. */
void take_image(struct loaded *game, int arch, const uchar *img);

/* Keep a copy of the SCREEN$ at `screen` (ZX_SCREEN_SIZE bytes) as the
 * game's loading screen, unless it has one. */
void loaded_screen_keep(struct loaded *game, const uchar *screen);

/* The CPC game found on a tape or a disk, as a part (a cpc_found_fn). */
int cpc_found(void *ctx, const uchar *img);

/* Keep a copy of the SCREEN$ at `screen` (ZX_SCREEN_SIZE bytes) as the
 * loading screen, in place of any kept before; NULL: there is none. */
void loadscreen_keep(const uchar *screen);

/* The loaders of each medium. */
void load_tzx(struct loading *ld);	/* load_tape.c */
void load_tap(struct loading *ld);
void load_cdt(struct loading *ld);
void load_dsk(struct loading *ld);	/* load_disk.c */
void load_mgt(struct loading *ld);
void load_trd(struct loading *ld);
void load_t64(struct loading *ld);	/* load_c64.c */
void load_d64(struct loading *ld);

#endif
