/* glyphs.c: graphics characters, drop capitals and coloured cells as
 * inline pictures, written as TIFFs.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "unquill.h"
#include "c64_font.h"
#include "cpc_font.h"
#include "font.h"
#include "glyphs.h"
#include "layout.h"
#include "runner.h"
#include "screen.h"
#include "settings.h"
#include "zx_title.h"	/* ZXPalette */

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

/* The eight rows of a graphics character's glyph: a block graphic, a UDG,
 * or a symbol the game's font draws as a graphic. */
static void glyph_rows(uchar ch, uchar rows[8])
{
    int r;

    if (arch == ARCH_CPC)
    {
	memcpy(rows, cpc_font + (ch - 0x20) * 8, 8);
	return;
    }
    if (arch == ARCH_C64)
    {
	memcpy(rows, c64_font + (ch - C64_GLYPH + 0x40) * 8, 8);
	return;
    }
    if (ch < 144)
    {
	/* Block graphics: bit 0 top right, 1 top left, 2 bottom right,
	 * 3 bottom left. */
	int b = ch - 128;
	uchar top = (b & 2 ? 0xF0 : 0) | (b & 1 ? 0x0F : 0);
	uchar bottom = (b & 8 ? 0xF0 : 0) | (b & 4 ? 0x0F : 0);
	for (r = 0; r < 8; r++)
	    rows[r] = r < 4 ? top : bottom;
	return;
    }
    if (ch >= FONT_GLYPH)
    {
	font_rows((uchar)font_symbols[ch - FONT_GLYPH], rows);
	return;
    }
    for (r = 0; r < 8; r++)
	rows[r] = zmem(udgbase + (ch - 144) * 8 + r);
}

/* --- Graphics characters as Unicode characters ------------------------ *
 * A graphic whose glyph is exactly a shape Unicode has a character for is
 * printed as that character, in the text's own font, so that a frame of
 * them in Preformatted text keeps its columns: Diamond's box is drawn with
 * UDGs of lines along a cell's edges, and pictures each one cell wide don't
 * quite add up to the font's columns (their width is whole points).
 *
 * The shapes: the quarters of a cell (the Spectrum's block graphics, U+2580
 * on), a checkerboard (▒), and lines one or two pixels thick, across or
 * down the cell or meeting in it, as the box-drawing characters. A line
 * along an edge of the cell is taken as one through its middle: the box is
 * the same box, half a cell in. */

#define ARM_L 1
#define ARM_R 2
#define ARM_U 4
#define ARM_D 8

/* The glyph of lines through row `r` and column `c` (counting from the left),
 * `t` pixels thick, with the given arms. */
static void line_rows(int arms, int r, int c, int t, uchar rows[8])
{
    int y, x;

    memset(rows, 0, 8);
    for (y = 0; y < 8; y++)
	for (x = 0; x < 8; x++)
	{
	    int in_row = y >= r && y < r + t, in_col = x >= c && x < c + t;
	    int on = (in_row && (((arms & ARM_L) && x < c + t)
				 || ((arms & ARM_R) && x >= c)))
		  || (in_col && (((arms & ARM_U) && y < r + t)
				 || ((arms & ARM_D) && y >= r)));
	    if (on)
		rows[y] |= (uchar)(0x80 >> x);
	}
}

static glui32 rows_uni(const uchar rows[8])
{
    /* By arms: L 1, R 2, U 4, D 8. */
    static const glui32 box[16] = {
	0, 0, 0, 0x2500, 0, 0x2518, 0x2514, 0x2534,
	0, 0x2510, 0x250C, 0x252C, 0x2502, 0x2524, 0x251C, 0x253C };
    /* By quarters: top left 1, top right 2, bottom left 4, bottom right 8. */
    static const glui32 quarter[16] = {
	' ', 0x2598, 0x259D, 0x2580, 0x2596, 0x258C, 0x259E, 0x259B,
	0x2597, 0x259A, 0x2590, 0x259C, 0x2584, 0x2599, 0x259F, 0x2588 };
    static const int arm_sets[] = { 3, 12, 10, 9, 6, 5, 14, 13, 11, 7, 15 };
    uchar want[8];
    int r, c, t, k, q = 0;

    for (r = 0; r < 8; r++)
	if (rows[r] != rows[r < 4 ? 0 : 4])
	    break;
    if (r == 8)
    {
	for (k = 0; k < 2; k++)
	{
	    uchar half = rows[k * 4];
	    if (half != 0 && half != 0xF0 && half != 0x0F && half != 0xFF)
		break;
	    q |= ((half & 0xF0) ? 1 : 0) << (k * 2);
	    q |= ((half & 0x0F) ? 2 : 0) << (k * 2);
	}
	if (k == 2)
	    return quarter[q];
    }
    for (r = 0; r < 8; r++)
	if (rows[r] != ((r & 1) ? rows[1] : rows[0]))
	    break;
    if (r == 8 && ((rows[0] == 0xAA && rows[1] == 0x55)
		   || (rows[0] == 0x55 && rows[1] == 0xAA)))
	return 0x2592;	/* ▒ */
    for (k = 0; k < (int)(sizeof arm_sets / sizeof arm_sets[0]); k++)
	for (t = 1; t <= 2; t++)
	    for (r = 0; r + t <= 8; r++)
		for (c = 0; c + t <= 8; c++)
		{
		    line_rows(arm_sets[k], r, c, t, want);
		    if (!memcmp(want, rows, 8))
			return box[arm_sets[k]];
		}
    return 0;
}

/* The character a graphics character's glyph is, or 0. */
glui32 glyph_uni(uchar ch)
{
    uchar rows[8];

    if (ch < 128 || (arch == ARCH_C64 && ch >= C64_GLYPH + 0x40)
	|| (arch == ARCH_SPECTRUM && ch >= 144 && ch < FONT_GLYPH
	    && udgbase < 0x5C00)
	|| (arch == ARCH_SPECTRUM && ch >= FONT_GLYPH + FONT_SYMBOL_COUNT))
	return 0;
    glyph_rows(ch, rows);
    return rows_uni(rows);
}

#ifdef SPATTERLIGHT

#include "gi_blorb.h"

#define GLYPH_FIRST   128
#define GLYPH_COUNT   128	/* the Spectrum's to 173, the C64's to 191, the CPC's to 255 */
#define GLYPH_SCALE   8			/* picture pixels per Spectrum pixel */
#define GLYPH_SIDE    (8 * GLYPH_SCALE)

static char   glyph_path[1024];
static glui32 glyph_image[GLYPH_COUNT];	/* 0: not written yet */
static glui32 glyph_colour = 0xFFFFFFFF;	/* the text colour they were made in */

/* Drop caps: two glyphs, one above the other, as one picture. */
#define DROPCAP_MAX 16
static struct { uchar top, bottom; glui32 image; } dropcaps[DROPCAP_MAX];
static int ndropcaps = 0;

static void put16(uchar *p, unsigned v) { p[0] = v & 0xFF; p[1] = v >> 8; }
static void put32(uchar *p, glui32 v)
{
    put16(p, v & 0xFFFF);
    put16(p + 2, v >> 16);
}

/* Append a `width` by `height` RGBA picture to the temporary file as an
 * uncompressed TIFF. Returns where it starts and its length, or 0. */
static int tiff_write(const uchar *rgba, unsigned width, unsigned height,
		      glui32 *offset, glui32 *length)
{
    enum { ENTRIES = 11, IFD = 8, BPS = IFD + 2 + ENTRIES * 12 + 4,
	   PIXELS = BPS + 8 };
    const unsigned SIZE = PIXELS + width * height * 4;
    const unsigned tags[ENTRIES][3] = {	/* tag, type, value */
	{ 256, 3, width },		/* width */
	{ 257, 3, height },		/* height */
	{ 258, 3, BPS },		/* bits per sample: 4 SHORTs, at BPS */
	{ 259, 3, 1 },			/* no compression */
	{ 262, 3, 2 },			/* RGB */
	{ 273, 4, PIXELS },		/* the one strip */
	{ 277, 3, 4 },			/* samples per pixel */
	{ 278, 3, height },		/* rows per strip */
	{ 279, 4, width * height * 4 },
	{ 284, 3, 1 },			/* interleaved */
	{ 338, 3, 2 },			/* the fourth sample is alpha */
    };
    uchar *tiff, *e;
    FILE *stream;
    long start;
    int i;

    if (!glyph_path[0])
    {
	/* The file grows with every glyph drawn, to 100 MB in a long game,
	 * and is read again whenever a picture in it is shown, so it stays
	 * to the end. It goes in the Glk library's temp folder for the
	 * session, which glk_exit() removes (and the next session sweeps up
	 * after a crash). */
	const char *folder;
	int fd;

	gettempdir();
	folder = tempdir;
	if (!folder[0])
	    return 0;
	if (strlen(folder) + 32 > sizeof(glyph_path))
	    return 0;
	strcpy(glyph_path, folder);
	if (folder[strlen(folder) - 1] != '/')
	    strcat(glyph_path, "/");
	strcat(glyph_path, "unquillglyphsXXXXXX.tiff");
	fd = mkstemps(glyph_path, 5);
	if (fd < 0)
	{
	    glyph_path[0] = '\0';
	    return 0;
	}
	close(fd);
    }

    tiff = calloc(1, PIXELS);
    if (!tiff)
	return 0;
    tiff[0] = tiff[1] = 'I';		/* little-endian */
    put16(tiff + 2, 42);
    put32(tiff + 4, IFD);
    put16(tiff + IFD, ENTRIES);
    for (i = 0; i < ENTRIES; i++)
    {
	e = tiff + IFD + 2 + i * 12;
	put16(e, tags[i][0]);
	put16(e + 2, tags[i][1]);
	put32(e + 4, tags[i][0] == 258 ? 4 : 1);
	if (tags[i][1] == 3 && tags[i][0] != 258)
	    put16(e + 8, tags[i][2]);
	else
	    put32(e + 8, tags[i][2]);
    }
    for (i = 0; i < 4; i++)
	put16(tiff + BPS + 2 * i, 8);

    stream = fopen(glyph_path, "ab");
    if (!stream)
    {
	free(tiff);
	return 0;
    }
    fseek(stream, 0, SEEK_END);
    start = ftell(stream);
    i = start >= 0 && fwrite(tiff, 1, PIXELS, stream) == PIXELS
	&& fwrite(rgba, 4, (size_t)width * height, stream)
	       == (size_t)width * height;
    free(tiff);
    if (fclose(stream) != 0 || !i)
	return 0;
    *offset = (glui32)start;
    *length = SIZE;
    return 1;
}

/* Append `nrows` rows of glyph pixels (8 for a glyph, 16 for a drop cap) to
 * the temporary file as a TIFF: the set pixels in `colour`, the rest
 * transparent. Returns where it starts and its length, or 0. */
static int glyph_write(const uchar *rows, int nrows, glui32 colour,
		       glui32 *offset, glui32 *length)
{
    const unsigned height = (unsigned)nrows * GLYPH_SCALE;
    uchar *rgba = calloc((size_t)GLYPH_SIDE * height, 4), *px = rgba;
    int x, y, ok;

    if (!rgba)
	return 0;
    for (y = 0; y < (int)height; y++)
	for (x = 0; x < GLYPH_SIDE; x++, px += 4)
	    if (rows[y / GLYPH_SCALE] & (0x80 >> (x / GLYPH_SCALE)))
	    {
		px[0] = (colour >> 16) & 0xFF;
		px[1] = (colour >> 8) & 0xFF;
		px[2] = colour & 0xFF;
		px[3] = 0xFF;
	    }
    ok = tiff_write(rgba, GLYPH_SIDE, height, offset, length);
    free(rgba);
    return ok;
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
    return ch < 144 || (ch >= FONT_GLYPH && ch < FONT_GLYPH + FONT_SYMBOL_COUNT)
	|| udgbase >= 0x5C00;
}

/* The font's symbols are drawn again after PAUSE 7 or 8. */
void glyph_font_changed(void)
{
    int i;

    for (i = FONT_GLYPH - GLYPH_FIRST; i < GLYPH_COUNT; i++)
	glyph_image[i] = 0;
    ndropcaps = 0;
}

/* A new game file: its font and UDGs may differ. */
void glyphs_forget(void)
{
    memset(glyph_image, 0, sizeof(glyph_image));
    ndropcaps = 0;
}

/* The glyphs are made in `style`'s text colour, and made again when that
 * changes (a theme switch). Returns the colour. */
static glui32 glyph_set_colour(glui32 style)
{
    glui32 colour = 0;

    if (!glk_style_measure(mainwin, style, stylehint_TextColor, &colour))
	colour = 0;
    if (colour != glyph_colour)
    {
	memset(glyph_image, 0, sizeof(glyph_image));
	ndropcaps = 0;
	glyph_colour = colour;
    }
    return colour;
}

/* The glyph in `style`'s text colour, `width` by `height`. */
static int draw_glyph_sized(uchar ch, glui32 style, glui32 width, glui32 height)
{
    glui32 colour, offset, length;
    uchar rows[8];
    int i = ch - GLYPH_FIRST;

    if (!glyph_drawable(ch))
	return 0;

    colour = glyph_set_colour(style);
    if (!glyph_image[i])
    {
	glyph_rows(ch, rows);
	if (!glyph_write(rows, 8, colour, &offset, &length))
	    return 0;
	glyph_image[i] = gli_add_resource_from_path(giblorb_ID_Pict, glyph_path,
						    offset, length);
	if (!glyph_image[i])
	    return 0;
    }

    return glk_image_draw_scaled(mainwin, glyph_image[i],
				 imagealign_InlineCenter, 0, width, height) != 0;
}

/* The point size of `style` in the buffer. */
static glui32 glyph_font_size(glui32 style)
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

/* In Preformatted text: one character cell wide, so the columns after it stay
 * in line, and as tall as the font is big. Spatterlight sets Preformatted in
 * the grid's font at the buffer's size, so a cell is the grid's cell scaled
 * by the two sizes; without a grid to measure, a typical monospaced advance
 * of 0.6 of the size. */
static void glyph_cell_size(double *width, double *height)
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
    glui32 colour, offset, length, image = 0;
    double width, height;
    uchar rows[16];
    int i;

    if (!glyph_drawable(top) || !glyph_drawable(bottom))
	return 0;
    colour = glyph_set_colour(style_Preformatted);
    for (i = 0; i < ndropcaps; i++)
	if (dropcaps[i].top == top && dropcaps[i].bottom == bottom)
	    image = dropcaps[i].image;
    if (!image)
    {
	glyph_rows(top, rows);
	glyph_rows(bottom, rows + 8);
	if (!glyph_write(rows, 16, colour, &offset, &length))
	    return 0;
	image = gli_add_resource_from_path(giblorb_ID_Pict, glyph_path,
					   offset, length);
	if (!image)
	    return 0;
	if (ndropcaps < DROPCAP_MAX)
	{
	    dropcaps[ndropcaps].top = top;
	    dropcaps[ndropcaps].bottom = bottom;
	    dropcaps[ndropcaps++].image = image;
	}
    }
    glyph_cell_size(&width, &height);
    return glk_image_draw_scaled(mainwin, image, imagealign_InlineDown, 0,
				 (glui32)(width + 0.5),
				 (glui32)(2 * height + 0.5)) != 0;
}

/* Columns `col` to `col + ncols` of rows with colours in them, as the
 * Spectrum shows them: one picture of 8 by 8 pixel cells. A whole run of rows
 * is as wide as 32 Preformatted cells and as tall as the Spectrum's square
 * cells make it; a single cell in a row of text is drawn as a graphic is, one
 * Preformatted cell wide and as tall as the font is big. A cell in the
 * screen's own paper is left transparent and its ink drawn in the text colour,
 * so plain cells look like the text around them; a cell with a paper of its
 * own is drawn in its own colours throughout. With `solid`, so is every cell
 * between the first and last columns with colour in them: those in the
 * screen's paper are part of the picture (the white ends of Sub Sunk's
 * bunks). Letters
 * are drawn in the game's characters, from CHARS, or the ROM's. */
#define COLOUR_SCALE 4		/* picture pixels per Spectrum pixel */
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

/* FNV-1a over the bytes of `value`. Each field gets all of its bytes, so
 * fields cannot trade off against each other: with hash * 33 + value, a
 * row of 39 cells ending in A came out as one of 40 ending in a space,
 * and Sub Sunk's galley read "THE G LLEY". */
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

/* The eight rows of a letter, as PRINT draws it: from the character set
 * CHARS points 256 bytes before, the game's own if that is in RAM, else the
 * ROM's. The pound and copyright signs are back in their Spectrum codes. */
static void colour_letter_rows(unsigned short cell, uchar rows[8])
{
    int ch = cell == 0xA3 ? 96 : cell == 0xA9 ? 127 : cell;

    if (arch == ARCH_C64)
    {
	/* the C64's screen code: lower case letters 1-26, capitals as they
	 * are, and the pound sign 0x1C */
	ch = cell == 0xA3 ? 0x1C : cell >= 'a' && cell <= 'z' ? cell - 'a' + 1
	   : cell == '@' ? 0 : cell >= 0x5B && cell <= 0x5F ? cell - 0x40
	   : cell < 0x20 || cell > 0x5A ? 0x20 : cell;
	memcpy(rows, c64_font + ch * 8, 8);
	return;
    }
    memset(rows, 0, 8);
    if (ch < 32 || ch > 127)
	return;
    if (arch == ARCH_CPC)
    {
	/* the firmware's letters: the runner draws text in them */
	memcpy(rows, cpc_font + (cell - 0x20) * 8, 8);
	return;
    }
    font_rows((uchar)ch, rows);
}

/* The C64's colours, as VICE shows them (its "pepto" palette). */
static const glui32 C64Palette[16] = {
    0x000000, 0xFFFFFF, 0x68372B, 0x70A4B2, 0x6F3D86, 0x588D43, 0x352879,
    0xB8C76F, 0x6F4F25, 0x433900, 0x9A6759, 0x444444, 0x6C6C6C, 0x9AD284,
    0x6C5EB5, 0x959595
};

/* The CPC's 27 colours, as MAME shows them: firmware colour n is green
 * n / 9, red n / 3 % 3 and blue n % 3, each off, half (0x60) or full. */
static glui32 cpc_colour(uchar n)
{
    static const glui32 level[3] = { 0x00, 0x60, 0xFF };

    return level[n / 3 % 3] << 16 | level[n / 9] << 8 | level[n % 3];
}

/* The inks of pens 0-3: blue, bright yellow, bright cyan and bright red
 * are the firmware's own, for the runners that leave them. */
uchar cpc_inks[4] = { 1, 24, 20, 6 };

void cpc_inks_reset(void)
{
    static const uchar firmware[4] = { 1, 24, 20, 6 };
    int i;

    for (i = 0; i < 4; i++)
	cpc_inks[i] = firmware[i];
    if (arch == ARCH_CPC && runner.cpc.inks)
	for (i = 0; i < 4; i++)
	    cpc_set_ink((uchar)i, zmem((ushort)(0x1BCC + i)));
}

/* SCR SET INK: colours 27-31 are the hardware's spare codes, which show
 * white, purple, pastel yellow, blue and sea green. Pens above 3 don't
 * show in mode 1. */
void cpc_set_ink(uchar pen, uchar colour)
{
    static const uchar spare[5] = { 13, 7, 25, 1, 19 };

    colour &= 0x1F;
    if (pen < 4)
	cpc_inks[pen] = colour > 26 ? spare[colour - 27] : colour;
}

/* A cell's ink and paper as shown, reverse or inverse swapping them. */
static void cell_colours(uchar attr, glui32 *ink, glui32 *paper)
{
    struct cell_look look = cell_look(attr);

    if (arch == ARCH_C64)
    {
	*ink = C64Palette[look.ink];
	*paper = C64Palette[look.paper];
    }
    else if (arch == ARCH_CPC)
    {
	*ink = cpc_colour(cpc_inks[look.ink & 3]);
	*paper = cpc_colour(cpc_inks[look.paper & 3]);
    }
    else
    {
	*ink = ZXPalette[look.ink + 8 * look.bright];
	*paper = ZXPalette[look.paper + 8 * look.bright];
    }
}

static glui32 colour_cells_image(const screen_row *rows, int nrows, int col,
				 int ncols, uchar plain, int solid)
{
    const unsigned W = (unsigned)ncols * 8 * COLOUR_SCALE;
    const unsigned H = (unsigned)nrows * 8 * COLOUR_SCALE;
    int r, c, x, y;
    glui32 plain_ink, plain_paper;
    glui32 text, offset, length, image = 0;
    unsigned long long hash = 0xCBF29CE484222325ULL, pixels;
    size_t i;
    uchar *rgba;
    int first = SCREEN_COLS, last = -1;	/* the columns with colour */

    if (!mainwin
	|| !glk_gestalt(gestalt_DrawImage, wintype_TextBuffer))
	return 0;
    cell_colours((uchar)(plain & 0x7F), &plain_ink, &plain_paper);
    for (r = 0; r < nrows; r++)
	for (c = col; c < rows[r].n && c < col + ncols; c++)
	    if (rows[r].cells[c] >= 256
		&& !glyph_drawable((uchar)(rows[r].cells[c] - 256)))
		return 0;

    text = glyph_set_colour(style_Preformatted);
    hash = memo_mix(hash, text);
    hash = memo_mix(memo_mix(hash, (unsigned)nrows), (unsigned)ncols);
    hash = memo_mix(hash, (unsigned)solid);
    hash = memo_mix(hash, zx_chars);
    if (arch == ARCH_CPC)
	for (r = 0; r < 4; r++)
	    hash = memo_mix(hash, cpc_inks[r]);	/* INK changes what they show */
    for (r = 0; r < nrows; r++)
    {
	hash = memo_mix(hash, (unsigned)rows[r].n);
	for (c = col; c < rows[r].n && c < col + ncols; c++)
	    hash = memo_mix(memo_mix(hash, rows[r].cells[c]), rows[r].attrs[c]);
    }
    for (r = 0; r < ncolour_memo; r++)
	if (colour_memo[r].hash == hash)
	    image = colour_memo[r].image;

    if (!image)
    {
	rgba = calloc((size_t)W * H, 4);
	if (!rgba)
	    return 0;
	if (solid && nrows == 1 && ncols == 1)
	{
	    first = col;	/* a single cell is all picture */
	    last = col;
	}
	else if (solid)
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
		uchar attr = c < rows[r].n ? rows[r].attrs[c] : plain, glyph[8];
		glui32 ink, paper;
		int clear;

		cell_colours(attr, &ink, &paper);
		clear = paper == plain_paper && (c < first || c > last);
		if (clear)
		    ink = text;		/* as a graphic in plain text is */
		if (cell >= 256)
		    glyph_rows((uchar)(cell - 256), glyph);
		else
		    colour_letter_rows(cell, glyph);
		for (y = 0; y < 8 * COLOUR_SCALE; y++)
		    for (x = 0; x < 8 * COLOUR_SCALE; x++)
		    {
			uchar *px = rgba + 4 * ((size_t)(r * 8 * COLOUR_SCALE + y) * W
						+ (c - col) * 8 * COLOUR_SCALE + x);
			int set = glyph[y / COLOUR_SCALE] & (0x80 >> (x / COLOUR_SCALE));
			glui32 colour = set ? ink : paper;

			if (!set && clear)
			    continue;
			px[0] = (colour >> 16) & 0xFF;
			px[1] = (colour >> 8) & 0xFF;
			px[2] = colour & 0xFF;
			px[3] = 0xFF;
		    }
	    }
	}
	pixels = memo_mix(memo_mix(0xCBF29CE484222325ULL, W), H);
	for (i = 0; i < (size_t)W * H * 4; i += 4)
	    pixels = memo_mix(pixels, (unsigned)rgba[i] | rgba[i + 1] << 8
				      | rgba[i + 2] << 16 | (unsigned)rgba[i + 3] << 24);
	for (r = 0; r < ncolour_memo && !image; r++)
	    if (colour_memo[r].pixels == pixels)
		image = colour_memo[r].image;
	if (!image)
	{
	    r = tiff_write(rgba, W, H, &offset, &length);
	    if (r)
		image = gli_add_resource_from_path(giblorb_ID_Pict, glyph_path,
						   offset, length);
	}
	free(rgba);
	if (!image)
	    return 0;
	colour_memo_add(hash, pixels, image);
    }

    return image;
}

int draw_colour_cells(const screen_row *rows, int nrows, int col,
		      int ncols, uchar plain, int solid)
{
    glui32 image = colour_cells_image(rows, nrows, col, ncols, plain, solid);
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
    glui32 image = colour_cells_image(rows, nrows, col, ncols, plain, 1);
    double cellw, cellh;

    if (!image)
	return 0;
    glyph_cell_size(&cellw, &cellh);
    return glk_image_draw_scaled(mainwin, image, imagealign_MarginLeft, 0,
				 (glui32)(cellh * ncols + 0.5),
				 (glui32)(cellh * nrows + 0.5)) != 0;
}

#else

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

/* A graphics character where it can't be drawn: the C64's lines and
 * corners as the nearest characters, which keep Yellow Peril's title box a
 * box, the CPC's likewise, and the rest as '?'. */
char glyph_ascii(uchar ch)
{
    int sc = ch - C64_GLYPH + 0x40;

    if (arch == ARCH_CPC && ch >= 0x80 && ch < 0xA0)
    {
	int b = ch & 0x0F;

	if (ch < 0x90)
	    return b ? '#' : ' ';
	if ((b & 5) && (b & 10))
	    return '+';
	return b & 5 ? '|' : '-';
    }
    if (arch == ARCH_CPC)
	return '#';
    if (arch != ARCH_C64 || ch < C64_GLYPH || sc > 0x7F)
	return '?';
    switch (sc)
    {
    case 0x40: case 0x43: case 0x44: case 0x45: case 0x46: case 0x52:
    case 0x63: case 0x64: case 0x6F: case 0x77:
	return '-';
    case 0x42: case 0x47: case 0x48: case 0x54: case 0x59: case 0x5D:
    case 0x65: case 0x67: case 0x74:
	return '|';
    case 0x49: case 0x4A: case 0x4B: case 0x55: case 0x5B: case 0x6B:
    case 0x6D: case 0x6E: case 0x70: case 0x71: case 0x72: case 0x73:
    case 0x7D:
	return '+';
    default:
	return '#';
    }
}
