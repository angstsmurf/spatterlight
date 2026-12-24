/* zxplot.h: how the ZX Spectrum's ROM plots a pixel and colours its cell.
 *
 * For the picture engines whose games draw with the ROM's PLOT and DRAW:
 * The Illustrator's (illustrator.c) and Eurorun's (eurorun.c). Coordinates
 * are PLOT's: y counts up from the bottom of the upper screen, 0 to 175,
 * and the caller sees to it that a point is on the screen, as the two games
 * do different things with one that isn't. The addresses are the ROM's.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_ZXPLOT_H
#define UNQUILL_ZXPLOT_H

#include "unquill.h"
#include "decompressz80.h"

#define ZX_PLOT_TOP 175		/* the highest y */

/* The bits of P_FLAG: how a pixel is plotted, and which colours are 9,
 * black or white against the other. */
enum { PF_OVER = 0x01, PF_INVERSE = 0x04, PF_INK_9 = 0x10, PF_PAPER_9 = 0x40 };

/* The colours drawn in, as the ROM's variables hold them: an attribute, the
 * bits of it that are a colour 8, which leaves the cell's own, and P_FLAG
 * (here only its bits for 9). */
struct zx_colours
{
    uchar attr_t, mask_t, p_flag;
};

/* 0x22AA, PIXEL-ADD: where the pixel (x, y) is in the screen `scr`. */
static inline uchar *zx_pixel_byte(uchar *scr, int x, int y)
{
    return scr + ZXBitmapOffset(ZX_PLOT_TOP - y, x >> 3);
}

static inline int zx_pixel(uchar *scr, int x, int y)	/* whether it is set */
{
    return (*zx_pixel_byte(scr, x, y) & (0x80 >> (x & 7))) != 0;
}

/* 0x0BDB, PO-ATTR: colour the cell of the pixel (x, y). */
static inline void zx_po_attr(uchar *scr, int x, int y,
			      const struct zx_colours *c)
{
    uchar *a = scr + ZX_BITMAP_SIZE
	+ ((ZX_PLOT_TOP - y) >> 3) * ZX_SCREEN_COLS + (x >> 3);
    uchar v = (uchar)((*a & c->mask_t) | (c->attr_t & ~c->mask_t));

    if (c->p_flag & PF_PAPER_9)
    {
	v &= 0xC7;
	if (!(v & 0x04))
	    v ^= 0x38;
    }
    if (c->p_flag & PF_INK_9)
    {
	v &= 0xF8;
	if (!(v & 0x20))
	    v ^= 0x07;
    }
    *a = v;
}

/* 0x22EC, in PLOT-SUB: plot the pixel (x, y). `mode` is PF_OVER to turn it
 * over, PF_INVERSE to clear it, or both to leave it alone, or 0 to set it.
 * Its cell is coloured whichever it is. */
static inline void zx_plot(uchar *scr, int x, int y, int mode,
			   const struct zx_colours *c)
{
    uchar *p = zx_pixel_byte(scr, x, y), bit = (uchar)(0x80 >> (x & 7));

    if (!(mode & PF_OVER))
	*p &= (uchar)~bit;
    if (!(mode & PF_INVERSE))
	*p ^= bit;
    zx_po_attr(scr, x, y, c);
}

#endif /* UNQUILL_ZXPLOT_H */
