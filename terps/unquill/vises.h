/* vises.h - the picture engine of De Vises Sten (vises.c) */

#ifndef VISES_H
#define VISES_H

#include "unquill.h"

#define VISES_PIC_H 96	/* the pictures fill the top 12 character rows */

int vises_detect(void);			/* the game has the engine */
int vises_render(int pic, uchar *scr);	/* draw picture `pic` into a 6912-byte
					   Spectrum screen; 0 if there is none */
void vises_reset(void);			/* forget the engine's state */

#endif
