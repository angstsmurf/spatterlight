/* picfile.h: pictures made as a game is played, for Glk to draw
 * (picfile.c, with SPATTERLIGHT).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_PICFILE_H
#define UNQUILL_PICFILE_H

#include "unquill.h"

/* The number of a new picture, for glk_image_draw: `width` by `height` RGBA
 * pixels, each drawn as a `scale` by `scale` square. 0 if it can't be made. */
glui32 picture_add(const uchar *rgba, unsigned width, unsigned height,
		   unsigned scale);
void put_rgba(uchar *px, glui32 colour);	/* one pixel, opaque */

#endif /* UNQUILL_PICFILE_H */
