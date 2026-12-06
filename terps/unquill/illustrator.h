/* illustrator.h: The Illustrator's location pictures (illustrator.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_ILLUSTRATOR_H
#define UNQUILL_ILLUSTRATOR_H

#include "unquill.h"

/* Location `loc`'s picture drawn into `scr`, a 6912-byte Spectrum screen,
 * and the paper it starts on in *paper; 0, leaving `scr` alone, if it has
 * none. */
int ill_render_location(uchar loc, uchar *scr, int *paper);

#endif /* UNQUILL_ILLUSTRATOR_H */
