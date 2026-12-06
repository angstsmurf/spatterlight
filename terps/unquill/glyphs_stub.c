/* glyphs_stub.c: the glyph pictures where there are none, without
 * SPATTERLIGHT (glyphs.c): nothing is drawn, and the text has its
 * characters instead.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include "unquill.h"
#include "glyphs.h"
#include "screen.h"

#ifndef SPATTERLIGHT

int draw_colour_cells(const screen_row *rows, int nrows, int col,
		      int ncols, uchar plain, int solid)
{
    (void)solid;
    (void)rows;
    (void)nrows;
    (void)col;
    (void)ncols;
    (void)plain;
    return 0;
}

int draw_colour_margin(const screen_row *rows, int nrows, int col,
		       int ncols, uchar plain)
{
    (void)rows;
    (void)nrows;
    (void)col;
    (void)ncols;
    (void)plain;
    return 0;
}

int glyph_drawable(uchar ch)
{
    (void)ch;
    return 0;
}

void glyph_font_changed(void)
{
}

void glyphs_forget(void)
{
}

int draw_glyph(uchar ch)
{
    (void)ch;
    return 0;
}

int draw_glyph_cell(uchar ch)
{
    (void)ch;
    return 0;
}

int draw_dropcap(uchar top, uchar bottom)
{
    (void)top;
    (void)bottom;
    return 0;
}


#endif
