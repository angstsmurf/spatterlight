/* picture.h: the location pictures on screen (picwin.c). The engines
 * that draw them are in illustrator.c, strumpf.c, vises.c and eurorun.c.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_PICTURE_H
#define UNQUILL_PICTURE_H

#include "unquill.h"

#define PIC_W 256	/* the Spectrum's plot area: 256 x 176 */
#define PIC_H 176

/* An engine draws location `loc`'s picture into `scr`, a ZX_SCREEN_SIZE
 * display file, and sets *paper to the paper the picture starts on;
 * render() returns 0 if the location has no picture (a `framed` engine
 * may return 1 with its frame alone). The picture fills
 * the top `height` pixel rows, or with height 0 as deep as it shows
 * anything (see pic_draw_h). A `framed` engine draws a frame that stays on
 * screen at a location without a picture. */
struct picture_engine
{
    int (*detect)(void);	/* the game draws its pictures this way */
    int (*render)(uchar loc, uchar *scr, int *paper);
    int height;
    int framed;
    int (*off)(void);		/* the game has turned its pictures off;
				 * NULL if it can't */
};
extern const struct picture_engine vises_engine, strumpf_engine,
    eurorun_engine, illustrator_engine;

void draw_location_graphic(uchar loc);
void pic_relayout(void);	/* the window changed */
int  picture_render(uchar loc, uchar *scr);	/* into a Spectrum screen */
glui32 pic_flash_interval(void);
void pic_flash_advance(glui32 ms);

#endif /* UNQUILL_PICTURE_H */
