/* glyph_shapes.c: the shapes of the graphics characters, and the
 * characters that stand in for them: Unicode ones, or ASCII where a
 * graphic can't be drawn.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "c64_font.h"
#include "cpc_font.h"
#include "font.h"
#include "glyphs.h"

/* The eight rows of a graphics character's glyph: a block graphic, a UDG,
 * or a symbol the game's font draws as a graphic. */
void glyph_rows(uchar ch, uchar rows[8])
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
    if (ch < UDG_GLYPH)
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
	rows[r] = zmem(udgbase + (ch - UDG_GLYPH) * 8 + r);
}

/* The eight rows of a letter, as PRINT draws it: from the character set
 * CHARS points 256 bytes before, the game's own if that is in RAM, else the
 * ROM's. The pound and copyright signs are back in their Spectrum codes,
 * and an accented letter in the symbol or UDG it was printed with (99Y's
 * Å is its 1). */
void char_rows(unsigned short cell, uchar rows[8])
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
    if (arch == ARCH_SPECTRUM && cell >= 0xC0 && cell < 256)
    {
	/* an accented letter: the symbol or UDG that drew it */
	for (ch = 33; ch < 127; ch++)
	    if (font_letter((uchar)ch) == cell)
	    {
		font_rows((uchar)ch, rows);
		return;
	    }
	for (ch = UDG_GLYPH; ch < DICT_CODE; ch++)
	    if (glyph_letter((uchar)ch) == cell)
	    {
		glyph_rows((uchar)ch, rows);
		return;
	    }
	return;
    }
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

/* The glyphs of all the lines rows_uni() knows, as 64-bit keys (row 0 in
 * the top byte), sorted, each with its box-drawing character. Where two
 * sets of lines give the same glyph, the one found first by the order of
 * arm_sets, thickness, row and column is kept. Made on first use: matching
 * a glyph against each line drawn afresh took a third of a walkthrough's
 * time. */
struct line_glyph
{
    unsigned long long key;
    glui32 uni;
};

#define LINE_GLYPH_MAX (11 * (8 * 8 + 7 * 7))
static struct line_glyph line_glyphs[LINE_GLYPH_MAX];
static int line_glyph_count;

static unsigned long long rows_key(const uchar rows[8])
{
    unsigned long long key = 0;
    int r;

    for (r = 0; r < 8; r++)
	key = key << 8 | rows[r];
    return key;
}

static int line_glyph_cmp(const void *a, const void *b)
{
    unsigned long long x = ((const struct line_glyph *)a)->key;
    unsigned long long y = ((const struct line_glyph *)b)->key;

    return x < y ? -1 : x > y;
}

static void make_line_glyphs(void)
{
    /* By arms: L 1, R 2, U 4, D 8. */
    static const glui32 box[16] = {
	0, 0, 0, 0x2500, 0, 0x2518, 0x2514, 0x2534,
	0, 0x2510, 0x250C, 0x252C, 0x2502, 0x2524, 0x251C, 0x253C };
    static const int arm_sets[] = { 3, 12, 10, 9, 6, 5, 14, 13, 11, 7, 15 };
    uchar rows[8];
    int r, c, t, k, i, n = 0;

    for (k = 0; k < (int)(sizeof arm_sets / sizeof arm_sets[0]); k++)
	for (t = 1; t <= 2; t++)
	    for (r = 0; r + t <= 8; r++)
		for (c = 0; c + t <= 8; c++)
		{
		    unsigned long long key;

		    line_rows(arm_sets[k], r, c, t, rows);
		    key = rows_key(rows);
		    for (i = 0; i < n; i++)
			if (line_glyphs[i].key == key)
			    break;
		    if (i == n)
		    {
			line_glyphs[n].key = key;
			line_glyphs[n].uni = box[arm_sets[k]];
			n++;
		    }
		}
    qsort(line_glyphs, n, sizeof line_glyphs[0], line_glyph_cmp);
    line_glyph_count = n;
}

static glui32 rows_uni(const uchar rows[8])
{
    /* By quarters: top left 1, top right 2, bottom left 4, bottom right 8. */
    static const glui32 quarter[16] = {
	' ', 0x2598, 0x259D, 0x2580, 0x2596, 0x258C, 0x259E, 0x259B,
	0x2597, 0x259A, 0x2590, 0x259C, 0x2584, 0x2599, 0x259F, 0x2588 };
    struct line_glyph want, *found;
    int r, k, q = 0;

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
    if (!line_glyph_count)
	make_line_glyphs();
    want.key = rows_key(rows);
    found = bsearch(&want, line_glyphs, line_glyph_count, sizeof line_glyphs[0],
		    line_glyph_cmp);
    return found ? found->uni : 0;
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

/* A graphics character where it can't be drawn: the C64's lines and
 * corners as the nearest characters, which keep Yellow Peril's title box a
 * box, the CPC's likewise, its other graphics as '#', and the rest as
 * '?'. */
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
