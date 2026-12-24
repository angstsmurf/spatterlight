/* glyphs.c: graphics characters and drop capitals as inline pictures, with
 * SPATTERLIGHT (coloured cells are cellpics.c's); glyphs_stub.c is what
 * there is without it.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "colours.h"
#include "font.h"
#include "glyphs.h"
#include "picfile.h"
#include "screen.h"
#include "settings.h"

#ifdef SPATTERLIGHT

/* --- Graphics characters as inline pictures ----------------------------- *
 * The Spectrum prints 128-143 as the ROM's block graphics, quarters of a
 * cell, and 144-164 as user-defined graphics: 8x8 glyphs the game defines,
 * eight bytes each from udgbase (the UDG system variable, or the database), top
 * row first, bit 7 leftmost. The Boggit writes its authors' logo and the
 * first letters of their names with them.
 *
 * Glk draws pictures from files, so each glyph is written as a TIFF, the
 * first time it is wanted, to the end of one temporary file that is kept for
 * the session, and drawn inline in the text: the set pixels in the text's
 * colour, the rest transparent, a square as tall as the font is big. */

#define GLYPH_FIRST   128
#define GLYPH_COUNT   128	/* the Spectrum's to 208, the C64's to 191, the CPC's to 255 */
#define GLYPH_SCALE   8			/* picture pixels per Spectrum pixel */

/* The glyphs made so far, in each of the last few text colours they were
 * wanted in: in colour mode a game's graphics come in several inks, and a
 * picture for each is kept, not made again at each change. A colour new
 * to the set takes the place of the oldest. */
#define GLYPH_INKS 8
static glui32 glyph_images[GLYPH_INKS][GLYPH_COUNT];	/* 0: not written yet */
static glui32 glyph_colours[GLYPH_INKS] = {
    0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
    0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF
};
static int glyph_ink = 0, glyph_ink_next = 0;	/* in use; to go next */
#define glyph_image glyph_images[glyph_ink]

/* Drop caps: two glyphs, one above the other, as one picture; when it is
 * full, the oldest goes. */
#define DROPCAP_MAX 16
static struct { uchar top, bottom; glui32 colour, image; } dropcaps[DROPCAP_MAX];
static int ndropcaps = 0, dropcap_next = 0;

/* Make `nrows` rows of glyph pixels (8 for a glyph, 16 for a drop cap)
 * into a picture: the set pixels in `colour`, the rest transparent.
 * Returns its number, or 0. */
static glui32 glyph_picture(const uchar *rows, int nrows, glui32 colour)
{
    uchar *rgba = calloc((size_t)8 * nrows, 4), *px = rgba;
    glui32 image;
    int x, y;

    if (!rgba)
	return 0;
    for (y = 0; y < nrows; y++)
	for (x = 0; x < 8; x++, px += 4)
	    if (rows[y] & (0x80 >> x))
		put_rgba(px, colour);
    image = picture_add(rgba, 8, (unsigned)nrows, GLYPH_SCALE);
    free(rgba);
    return image;
}

int glyph_drawable(uchar ch)
{
    if (ch < GLYPH_FIRST	/* GLYPH_COUNT takes the rest */
	|| !mainwin || !glk_gestalt(gestalt_DrawImage, wintype_TextBuffer))
	return 0;
    if (arch == ARCH_CPC)
	return 1;
    if (arch == ARCH_C64)
	return ch < C64_GLYPH + 0x40;
    return ch < UDG_GLYPH || (ch >= FONT_GLYPH && ch < FONT_GLYPH + FONT_SYMBOL_COUNT)
	|| udgbase >= 0x5C00;
}

/* The font's symbols are drawn again after PAUSE 7 or 8. */
void glyph_font_changed(void)
{
    int i, k;

    for (k = 0; k < GLYPH_INKS; k++)
	for (i = FONT_GLYPH - GLYPH_FIRST; i < GLYPH_COUNT; i++)
	    glyph_images[k][i] = 0;
    ndropcaps = dropcap_next = 0;
}

/* A new game file: its font and UDGs may differ. */
void glyphs_forget(void)
{
    memset(glyph_images, 0, sizeof(glyph_images));
    ndropcaps = dropcap_next = 0;
}

/* The glyphs are made in `style`'s text colour, or in colour mode the ink
 * the text is in, and made again in a colour they haven't been made in (a
 * theme switch). Returns the colour. */
glui32 glyph_set_colour(glui32 style)
{
    glui32 colour = 0;
    int k;

    if (!colour_ink(&colour)
	&& !glk_style_measure(mainwin, style, stylehint_TextColor, &colour))
	colour = 0;
    for (k = 0; k < GLYPH_INKS; k++)
	if (glyph_colours[k] == colour)
	{
	    glyph_ink = k;
	    return colour;
	}
    glyph_ink = glyph_ink_next;
    glyph_ink_next = (glyph_ink_next + 1) % GLYPH_INKS;
    memset(glyph_image, 0, sizeof(glyph_image));
    glyph_colours[glyph_ink] = colour;
    return colour;
}

/* The glyph in `style`'s text colour, `width` by `height`. */
static int draw_glyph_sized(uchar ch, glui32 style, glui32 width, glui32 height)
{
    glui32 colour;
    uchar rows[8];
    int i = ch - GLYPH_FIRST;

    if (!glyph_drawable(ch))
	return 0;

    colour = glyph_set_colour(style);
    if (!glyph_image[i])
    {
	glyph_rows(ch, rows);
	glyph_image[i] = glyph_picture(rows, 8, colour);
	if (!glyph_image[i])
	    return 0;
    }

    return glk_image_draw_scaled(mainwin, glyph_image[i],
				 imagealign_InlineCenter, 0, width, height) != 0;
}

/* The point size of `style` in the buffer. */
glui32 glyph_font_size(glui32 style)
{
    glui32 size = 0;

    if (!glk_style_measure(mainwin, style, stylehint_Size, &size)
	|| size == 0 || size > 200)
	size = 14;
    return size;
}

/* In running text: a square as tall as the font is big. */
int draw_glyph(uchar ch)
{
    glui32 side = glyph_font_size(style_Normal);

    return draw_glyph_sized(ch, style_Normal, side, side);
}

/* The size of a graphic drawn in Preformatted text: one character cell wide,
 * so the columns after it stay in line, and as tall as the font is big.
 * Spatterlight sets Preformatted in the grid's font at the buffer's size, so
 * a cell is the grid's cell scaled by the two sizes; without a grid to
 * measure, a typical monospaced advance of 0.6 of the size. */
void glyph_cell_size(double *width, double *height)
{
    glui32 size = glyph_font_size(style_Preformatted), gridsize = 0;

    *width = size * 0.6;
    *height = size * 1.2;
    if (statuswin
	&& glk_style_measure(statuswin, style_Normal, stylehint_Size, &gridsize)
	&& gridsize > 0 && gridsize <= 200 && gcellw > 0 && gcellh > 0)
    {
	*width = gcellw * size / gridsize;
	*height = gcellh * size / gridsize;
    }
    if (*width < 1)
	*width = 1;
    if (*height < 1)
	*height = 1;
}

int draw_glyph_cell(uchar ch)
{
    double width, height;

    glyph_cell_size(&width, &height);
    return draw_glyph_sized(ch, style_Preformatted, (glui32)(width + 0.5),
			    glyph_font_size(style_Preformatted));
}

/* A drop cap: `top` over `bottom`, one cell wide and two rows tall, hanging
 * from the top of its line (InlineDown), which grows to hold it. */
int draw_dropcap(uchar top, uchar bottom)
{
    glui32 colour, image = 0;
    double width, height;
    uchar rows[16];
    int i;

    if (!glyph_drawable(top) || !glyph_drawable(bottom))
	return 0;
    colour = glyph_set_colour(style_Preformatted);
    for (i = 0; i < ndropcaps; i++)
	if (dropcaps[i].top == top && dropcaps[i].bottom == bottom
	    && dropcaps[i].colour == colour)
	    image = dropcaps[i].image;
    if (!image)
    {
	glyph_rows(top, rows);
	glyph_rows(bottom, rows + 8);
	image = glyph_picture(rows, 16, colour);
	if (!image)
	    return 0;
	dropcaps[dropcap_next].top = top;
	dropcaps[dropcap_next].bottom = bottom;
	dropcaps[dropcap_next].colour = colour;
	dropcaps[dropcap_next].image = image;
	dropcap_next = (dropcap_next + 1) % DROPCAP_MAX;
	if (ndropcaps < DROPCAP_MAX)
	    ndropcaps++;
    }
    glyph_cell_size(&width, &height);
    return glk_image_draw_scaled(mainwin, image, imagealign_InlineDown, 0,
				 (glui32)(width + 0.5),
				 (glui32)(2 * height + 0.5)) != 0;
}

#endif /* SPATTERLIGHT */
