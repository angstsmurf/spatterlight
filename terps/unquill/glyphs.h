/* glyphs.h: graphics characters drawn as pictures, and the colours of
 * the screen's cells (glyphs.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_GLYPHS_H
#define UNQUILL_GLYPHS_H

#include "unquill.h"
#include "screen.h"

int glyph_drawable(uchar);	/* whether draw_glyph() can draw it */
int draw_glyph(uchar);		/* its picture; 0 if it can't be drawn */
int draw_glyph_cell(uchar);	/* the same, one Preformatted cell wide */
int draw_dropcap(uchar, uchar);	/* two of them stacked, hanging down */

/* On the CPC, an attribute is the pen, 0-3, in bits 0-2 and the paper's pen
 * in bits 3-5, as the firmware's TXT SET PEN and TXT SET PAPER leave them:
 * its TXT INVERSE swaps the two, there and then. What a pen shows is its
 * ink, one of the 27 colours (cpc_inks), which INK changes. */
extern uchar cpc_inks[4];
void cpc_inks_reset(void);	/* the inks the runner starts with */
void cpc_set_ink(uchar pen, uchar colour);

/* The C64's graphics characters, screen codes 0x40 to 0x7F of its character
 * set, are printed as graphics codes C64_GLYPH + the screen code - 0x40. */
#define C64_GLYPH 128
glui32 glyph_uni(uchar ch);	/* a graphic's glyph as a Unicode character, or 0 */
char glyph_ascii(uchar ch);	/* a graphic as a character, where it can't be drawn */

void glyph_font_changed(void);	/* forget the pictures made from the font */
void glyphs_forget(void);	/* forget all the glyph pictures: a new game */

/* Draw `ncols` cells from column `col` of `nrows` rows as one picture of
 * their colours; 0 if it can't be drawn. */
int draw_colour_cells(const screen_row *rows, int nrows, int col,
		      int ncols, uchar plain, int solid);
/* The same, as a picture in the left margin, `nrows` lines tall. */
int draw_colour_margin(const screen_row *rows, int nrows, int col,
		       int ncols, uchar plain);
#endif /* UNQUILL_GLYPHS_H */
