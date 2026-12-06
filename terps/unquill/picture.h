/* picture.h: the location pictures on screen (picwin.c). The engines
 * that draw them have their own headers: illustrator.h, strumpf.h and
 * vises.h.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_PICTURE_H
#define UNQUILL_PICTURE_H

#include "unquill.h"

#define PIC_W 256	/* the Spectrum's plot area: 256 x 176 */
#define PIC_H 176

void draw_location_graphic(uchar loc);
void pic_relayout(void);	/* the window changed */
int  picture_render(uchar loc, uchar *scr);	/* into a Spectrum screen */
glui32 pic_flash_interval(void);
void pic_flash_advance(glui32 ms);

#endif /* UNQUILL_PICTURE_H */
