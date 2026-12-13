/* runner.h: what the runner's code says of it (runner.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_RUNNER_H
#define UNQUILL_RUNNER_H

#include "unquill.h"

enum { PACK_NONE, PACK_KELER, PACK_FIRELANCE };
/* An early runner's clock in flags 27-29: Bajke's minutes, hours and day,
 * which a real second moves on a minute, and where it starts; or
 * Kontrabant 2's seconds, minutes and hours, which count down from 60 in
 * real time, and where its frame counter starts. */
enum { ZX_CLOCK_NONE, ZX_CLOCK_BAJKE, ZX_CLOCK_COUNTDOWN };
#define EARLY_SYSMESS 29	/* an early game's system messages */
struct cpc_runner {		/* the CPC runner's, below the database */
    char ink_pen;		/* INK has no pen operand */
    char inks;			/* it starts its inks from 0x1BCC */
    char ram_pause;		/* PAUSE 255/254 is RAMsave/RAMload */
};
struct runner {
    char pause_functions;	/* PAUSE extras: 1 by flag 28, 2 CPC 255/254 */
    char extra_nouns;		/* the 2nd and 3rd words go in flags 25-26 */
    char wraps;			/* its print routine wraps words */
    uchar clock, clock_hour, clock_day, clock_frames;	/* ZX_CLOCK_... */
    char pack;			/* an early runner's: PACK_... */
    ushort dict;		/* and the dictionary of its entries */
    const ushort *sys_sites;	/* where an early runner loads each system
				 * message's address (EARLY_SYSMESS), or NULL */
    uchar prompts;		/* how many prompts it picks from, or 0 */
    uchar prompt_below[3];	/* below each, out of 1-100, that prompt */
    struct cpc_runner cpc;
};
extern struct runner runner;
void runner_detect(ushort db);	/* after parse_header() */

#endif /* UNQUILL_RUNNER_H */
