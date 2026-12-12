/* eurorun.h: Eurorun's pictures and its list of exits (eurorun.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_EURORUN_H
#define UNQUILL_EURORUN_H

#include "unquill.h"

#define EURORUN_PIC_H 128	/* the pictures fill the top 16 rows */

int eurorun_detect(void);	/* the game draws its pictures this way */
int eurorun_off(void);		/* the game has turned its pictures off */
/* Draw location `loc`'s picture into `scr`, a ZX_SCREEN_SIZE Spectrum
 * screen, on paper 7 (*paper); 0 if it has none. */
int eurorun_render(uchar loc, uchar *scr, int *paper);
/* Print the list of location `loc`'s exits that the game's runner prints
 * after its text; whether it printed one. */
int eurorun_exits(uchar loc);

#endif /* UNQUILL_EURORUN_H */
