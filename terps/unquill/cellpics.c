/* cellpics.c: rows of the screen with colours in them, drawn as pictures of
 * their cells, with SPATTERLIGHT; glyphs_stub.c is what stands in for it
 * without.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>

#include "unquill.h"
#include "colours.h"
#include "font.h"
#include "glyphs.h"
#include "rows.h"
#include "picfile.h"

#ifdef SPATTERLIGHT

#define COLOUR_SCALE 4		/* picture pixels per Spectrum pixel */

/* The cells of one picture, as draw_colour_cells is given them. */
struct cell_rect
{
    const screen_row *rows;
    int nrows, col, ncols;
    uchar plain;		/* the screen's own colours */
    int solid;
};

/* The pictures made so far, by the cells they show (`hash`) and by their
 * pixels (`pixels`): cells that look the same, such as a run of one
 * graphic in different rows of a picture, share one picture. When it is
 * full the oldest goes. Without that, a room drawn after the memo filled
 * wrote all its pictures again every time it was shown: the glyph file
 * grew to 100 MB, and the test harness ran out of picture numbers. */
#define COLOUR_MEMO 1024
static struct { unsigned long long hash, pixels; glui32 image; }
    colour_memo[COLOUR_MEMO];
static int ncolour_memo = 0, colour_memo_next = 0;

/* FNV-1a, 64 bits where unquill.h's is 32: a memo hit is taken at its word,
 * so two pictures must never share a hash. Each `value` gets all of its
 * bytes, so fields cannot trade off against each other: with
 * hash * 33 + value, a row of 39 cells ending in A came out as one of 40
 * ending in a space, and Sub Sunk's galley read "THE G LLEY". */
#define MEMO_BASIS 0xCBF29CE484222325ULL
static unsigned long long memo_mix(unsigned long long hash, unsigned value)
{
    int i;

    for (i = 0; i < 4; i++)
    {
	hash ^= (value >> (8 * i)) & 0xFF;
	hash *= 0x100000001B3ULL;
    }
    return hash;
}

static void colour_memo_add(unsigned long long hash, unsigned long long pixels,
			    glui32 image)
{
    colour_memo[colour_memo_next].hash = hash;
    colour_memo[colour_memo_next].pixels = pixels;
    colour_memo[colour_memo_next].image = image;
    colour_memo_next = (colour_memo_next + 1) % COLOUR_MEMO;
    if (ncolour_memo < COLOUR_MEMO)
	ncolour_memo++;
}

/* Draw the cells into `rgba`, W1 pixels wide at 1x, zeroed: each in its
 * ink and paper, except that cells on the plain paper outside the coloured
 * columns are left clear, their ink `text`'s colour. With `solid`, the
 * columns from the first coloured one to the last are all picture. */
static void colour_cells_pixels(const struct cell_rect *rect, glui32 text,
				uchar *rgba, unsigned W1)
{
    const screen_row *rows = rect->rows;
    const int nrows = rect->nrows, col = rect->col, ncols = rect->ncols;
    const uchar plain = rect->plain;
    int r, c, x, y;
    glui32 plain_ink, plain_paper;
    int first = SCREEN_COLS, last = -1;	/* the columns with colour */

    /* Shown as the screen shows them: a field no colour code named is in
     * the runner's starting colours, not ATTR_P's (Loony Bin's frame, on a
     * tape's black on black). Which cells have colour is the layout's,
     * from the attrs as they are. */
    cell_colours(shown_attr((uchar)(plain & ~ATTR_INVERSE), 0), &plain_ink,
		 &plain_paper);
    if (rect->solid && nrows == 1 && ncols == 1)
    {
	first = col;	/* a single cell is all picture */
	last = col;
    }
    else if (rect->solid)
	for (r = 0; r < nrows; r++)
	    for (c = 0; c < rows[r].n; c++)
		if (cell_coloured(rows[r].attrs[c], plain))
		{
		    if (first > c)
			first = c;
		    if (last < c)
			last = c;
		}
    for (r = 0; r < nrows; r++)
    {
	for (c = col; c < col + ncols && (c < rows[r].n || c <= last); c++)
	{
	    /* past the row's end, the paper it was cleared to */
	    unsigned short cell = c < rows[r].n ? rows[r].cells[c] : ' ';
	    uchar attr = c < rows[r].n
		? shown_attr(rows[r].attrs[c], rows[r].named[c])
		: shown_attr(plain, 0), glyph[8];
	    glui32 ink, paper;
	    int clear;

	    cell_colours(attr, &ink, &paper);
	    clear = paper == plain_paper && (c < first || c > last);
	    if (clear)
		ink = text;		/* as a graphic in plain text is */
	    if (cell_is_graphic(cell))
		glyph_rows(cell_glyph(cell), glyph);
	    else
		char_rows(cell, glyph);
	    for (y = 0; y < 8; y++)
		for (x = 0; x < 8; x++)
		{
		    uchar *px = rgba + 4 * ((size_t)(r * 8 + y) * W1
					    + (c - col) * 8 + x);
		    int set = glyph[y] & (0x80 >> x);

		    if (set || !clear)
			put_rgba(px, set ? ink : paper);
		}
	}
    }
}

/* The image of the W1 by H1 pixels at `rgba`, each a COLOUR_SCALE square:
 * one the memo has with the same pixels, else a new one written out.
 * *pixels is the pixels' hash. 0 if it cannot be written. */
static glui32 colour_cells_resource(const uchar *rgba, unsigned W1,
				    unsigned H1, unsigned long long *pixels)
{
    const unsigned W = W1 * COLOUR_SCALE, H = H1 * COLOUR_SCALE;
    glui32 image = 0;
    unsigned long long h = memo_mix(memo_mix(MEMO_BASIS, W), H);
    unsigned x, y;
    size_t i;
    int r;

    for (y = 0; y < H1; y++)
	for (x = 0; x < W1; x++)
	{
	    i = 4 * ((size_t)y * W1 + x);
	    h = memo_mix(h, (unsigned)rgba[i] | rgba[i + 1] << 8
			    | rgba[i + 2] << 16 | (unsigned)rgba[i + 3] << 24);
	}
    *pixels = h;
    for (r = 0; r < ncolour_memo && !image; r++)
	if (colour_memo[r].pixels == h)
	    image = colour_memo[r].image;
    if (!image)
	image = picture_add(rgba, W1, H1, COLOUR_SCALE);
    return image;
}

/* The image of `rect`, in its colours: from the memo if these cells were
 * drawn before, else made (colour_cells_pixels, colour_cells_resource). 0 if
 * it cannot be drawn. */
static glui32 colour_cells_image(const struct cell_rect *rect)
{
    const screen_row *rows = rect->rows;
    const int nrows = rect->nrows, col = rect->col, ncols = rect->ncols;
    const unsigned W1 = (unsigned)ncols * 8, H1 = (unsigned)nrows * 8;
    int r, c;
    glui32 text, image = 0;
    unsigned long long hash = MEMO_BASIS, pixels;
    uchar *rgba;

    if (!mainwin
	|| !glk_gestalt(gestalt_DrawImage, wintype_TextBuffer))
	return 0;
    for (r = 0; r < nrows; r++)
	for (c = col; c < rows[r].n && c < col + ncols; c++)
	    if (cell_is_graphic(rows[r].cells[c])
		&& !glyph_drawable(cell_glyph(rows[r].cells[c])))
		return 0;

    text = glyph_set_colour(style_Preformatted);
    hash = memo_mix(hash, text);
    hash = memo_mix(memo_mix(hash, (unsigned)nrows), (unsigned)ncols);
    hash = memo_mix(hash, (unsigned)rect->solid);
    hash = memo_mix(hash, zx_chars);
    if (arch == ARCH_CPC)
	for (r = 0; r < 4; r++)
	    hash = memo_mix(hash, cpc_inks[r]);	/* INK changes what they show */
    for (r = 0; r < nrows; r++)
    {
	hash = memo_mix(hash, (unsigned)rows[r].n);
	for (c = col; c < rows[r].n && c < col + ncols; c++)
	{
	    hash = memo_mix(memo_mix(hash, rows[r].cells[c]), rows[r].attrs[c]);
	    hash = memo_mix(hash, rows[r].named[c]);	/* see shown_attr */
	}
    }
    for (r = 0; r < ncolour_memo; r++)
	if (colour_memo[r].hash == hash)
	    image = colour_memo[r].image;
    if (image)
	return image;

    rgba = calloc((size_t)W1 * H1, 4);
    if (!rgba)
	return 0;
    colour_cells_pixels(rect, text, rgba, W1);
    image = colour_cells_resource(rgba, W1, H1, &pixels);
    free(rgba);
    if (image)
	colour_memo_add(hash, pixels, image);
    return image;
}

/* Columns `col` to `col + ncols` of rows with colours in them, as the
 * Spectrum shows them: one picture of 8 by 8 pixel cells. A whole run of rows
 * is as wide as `ncols` Preformatted cells and as tall as the Spectrum's square
 * cells make it; a single cell in a row of text is drawn as a graphic is, one
 * Preformatted cell wide and as tall as the font is big. A cell in the
 * screen's own paper is left transparent and its ink drawn in the text colour,
 * so plain cells look like the text around them; a cell with a paper of its
 * own is drawn in its own colours throughout. With `solid`, so is every cell
 * between the first and last columns with colour in them: those in the
 * screen's paper are part of the picture (the white ends of Sub Sunk's
 * bunks). Letters are drawn in the game's characters, from CHARS, or the
 * ROM's. */
int draw_colour_cells(const screen_row *rows, int nrows, int col,
		      int ncols, uchar plain, int solid)
{
    const struct cell_rect rect = { rows, nrows, col, ncols, plain, solid };
    glui32 image = colour_cells_image(&rect);
    double cellw, cellh;

    if (!image)
	return 0;
    glyph_cell_size(&cellw, &cellh);
    if (nrows == 1 && ncols == 1)
	return glk_image_draw_scaled(mainwin, image, imagealign_InlineCenter, 0,
				     (glui32)(cellw + 0.5),
				     glyph_font_size(style_Preformatted)) != 0;
    cellw *= ncols;
    return glk_image_draw_scaled(mainwin, image, imagealign_InlineUp, 0,
				 (glui32)(cellw + 0.5),
				 (glui32)(cellw * nrows / ncols + 0.5)) != 0;
}

/* The same cells in the left margin, the text flowing round them: square
 * cells, `nrows` lines of text tall. De Vises Sten's framed initials. */
int draw_colour_margin(const screen_row *rows, int nrows, int col,
		       int ncols, uchar plain)
{
    const struct cell_rect rect = { rows, nrows, col, ncols, plain, 1 };
    glui32 image = colour_cells_image(&rect);
    double cellw, cellh;

    if (!image)
	return 0;
    glyph_cell_size(&cellw, &cellh);
    return glk_image_draw_scaled(mainwin, image, imagealign_MarginLeft, 0,
				 (glui32)(cellh * ncols + 0.5),
				 (glui32)(cellh * nrows + 0.5)) != 0;
}

#endif /* SPATTERLIGHT */
