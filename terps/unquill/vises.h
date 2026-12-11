/* vises.h - the picture engine of De Vises Sten (vises.c) */

#ifndef VISES_H
#define VISES_H

#include "unquill.h"

#define VISES_PIC_H 96	/* the pictures fill the top 12 character rows */

int vises_detect(void);			/* the game has the engine */
/* Draw picture `pic` into `scr`, a ZX_SCREEN_SIZE Spectrum screen, on
 * paper 0 (*paper); 0 if there is none. */
int vises_render(uchar pic, uchar *scr, int *paper);
void vises_reset(void);			/* forget the engine's state */

#endif
