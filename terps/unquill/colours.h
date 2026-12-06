/* colours.h: the colours of the screen's cells (colours.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_COLOURS_H
#define UNQUILL_COLOURS_H

#include "unquill.h"

/* On the CPC, an attribute is the pen, 0-3, in bits 0-2 and the paper's pen
 * in bits 3-5, as the firmware's TXT SET PEN and TXT SET PAPER leave them:
 * its TXT INVERSE swaps the two, there and then. What a pen shows is its
 * ink, one of the 27 colours (cpc_inks), which INK changes. */
extern uchar cpc_inks[4];
void cpc_inks_reset(void);	/* the inks the runner starts with */
void cpc_set_ink(uchar pen, uchar colour);

/* A cell's ink and paper as shown, as 0xRRGGBB, reverse or inverse
 * swapping them. */
void cell_colours(uchar attr, glui32 *ink, glui32 *paper);

#endif /* UNQUILL_COLOURS_H */
