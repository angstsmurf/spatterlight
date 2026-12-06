/* picture.h: the location pictures (illustrator.c); the De Vises
 * Sten engine has its own, vises.h.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_PICTURE_H
#define UNQUILL_PICTURE_H

#include "unquill.h"

void draw_location_graphic(uchar loc);
void pic_relayout(void);	/* the window changed */
int  picture_render(uchar loc, uchar *scr);	/* into a Spectrum screen */
glui32 pic_flash_interval(void);
void pic_flash_advance(glui32 ms);

#endif /* UNQUILL_PICTURE_H */
