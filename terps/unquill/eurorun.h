/* eurorun.h: Eurorun's list of exits (eurorun.c). Its pictures are drawn
 * through picture.h.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_EURORUN_H
#define UNQUILL_EURORUN_H

#include "unquill.h"

int eurorun_detect(void);	/* the game is Eurorun, or has its runner */

/* Print the list of location `loc`'s exits that the game's runner prints
 * after its text; whether it printed one. */
int eurorun_exits(uchar loc);

#endif /* UNQUILL_EURORUN_H */
