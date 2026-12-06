/* accents.c: accented letters and quotation marks told from 8x8 glyphs.
 *
 * The Spectrum has no accented letters, so a game in Swedish (De Vises Sten,
 * Herrgården) draws å, ä and ö as UDGs: a letter of its font with marks above
 * it, the letter at its own height (Herrgården's ä is the ROM's a with two
 * dots over it), or, where a capital fills the cell, with one of its rows
 * that repeats the next left out to make room (De Vises Sten's Ä). Such a
 * glyph is printed as the Latin-1 letter, which reads and wraps as text.
 *
 * These are functions of the glyph and the letters it may be drawn over,
 * with no state: font.c gives them the game's glyphs, and
 * test/accentcheck.c the glyphs the walkthroughs met.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <string.h>

#include "accents.h"
#include "zx_rom_font.h"

/* The marks: two blobs side by side, a diaeresis; one small blob or a
 * closed loop, a ring; a slope, an acute or grave accent; a peak, a
 * circumflex; a flat bar, any accent (24 Horas draws á, ã and â alike so);
 * a tail below the letter, a cedilla. */
enum { MARK_NONE, MARK_DIAERESIS, MARK_RING, MARK_ACUTE, MARK_GRAVE,
       MARK_CIRCUMFLEX, MARK_BAR, MARK_CEDILLA };

/* The pixels set in rows 0 to `n` - 1, as 8-connected blobs; at most 3
 * counted. */
static int mark_blobs(const uchar *rows, int n)
{
    uchar seen[8] = { 0 };
    int stack[64], sp, blobs = 0, r, c;

    for (r = 0; r < n; r++)
	for (c = 0; c < 8; c++)
	{
	    if (!(rows[r] & (0x80 >> c)) || (seen[r] & (0x80 >> c)))
		continue;
	    if (++blobs > 2)
		return blobs;
	    sp = 0;
	    seen[r] |= 0x80 >> c;
	    stack[sp++] = r * 8 + c;
	    while (sp)
	    {
		int p = stack[--sp], dr, dc;

		for (dr = -1; dr <= 1; dr++)
		    for (dc = -1; dc <= 1; dc++)
		    {
			int rr = p / 8 + dr, cc = p % 8 + dc;

			if (rr < 0 || rr >= n || cc < 0 || cc > 7
			    || !(rows[rr] & (0x80 >> cc))
			    || (seen[rr] & (0x80 >> cc)))
			    continue;
			seen[rr] |= 0x80 >> cc;
			stack[sp++] = rr * 8 + cc;
		    }
	    }
	}
    return blobs;
}

/* The leftmost and rightmost pixel of a row. */
static int row_left(uchar b) { int c = 0; while (!(b & (0x80 >> c))) c++; return c; }
static int row_right(uchar b) { int c = 7; while (!(b & (0x80 >> c))) c--; return c; }

/* The mark drawn in rows 0 to `n` - 1. */
static int mark_kind(const uchar *rows, int n)
{
    int top = 0, bottom = n - 1, r, blobs, hole = 0;

    while (top < n && !rows[top])
	top++;
    while (bottom >= top && !rows[bottom])
	bottom--;
    if (top > bottom)
	return MARK_NONE;
    for (r = top; r <= bottom; r++)
	if (!rows[r])
	    return MARK_NONE;		/* two marks, one above the other */
    blobs = mark_blobs(rows, n);
    if (blobs == 2)
	return MARK_DIAERESIS;
    if (blobs != 1)
	return MARK_NONE;
    for (r = top; r <= bottom; r++)
	if (row_right(rows[r]) - row_left(rows[r]) + 1
	    > __builtin_popcount(rows[r]))
	    hole = 1;
    if (top == bottom)		/* a dot, or a bar over the letter */
	return row_right(rows[top]) - row_left(rows[top]) < 3 ? MARK_RING
	       : hole || bottom == n - 1 ? MARK_NONE	/* a 0 is no U */
	       : MARK_BAR;
    if (hole && rows[top] == rows[bottom] && bottom - top >= 2)
	return MARK_RING;	/* a loop */
    if (bottom - top == 1 && hole && __builtin_popcount(rows[top]) <= 2
	&& row_left(rows[top]) > row_left(rows[bottom])
	&& row_right(rows[top]) < row_right(rows[bottom]))
	return MARK_CIRCUMFLEX;
    if (hole)
	return MARK_NONE;
    for (r = top; r < bottom; r++)
	if (row_left(rows[r]) <= row_left(rows[r + 1]))
	    break;
    if (r == bottom)
	return MARK_ACUTE;	/* rising to the right */
    for (r = top; r < bottom; r++)
	if (row_left(rows[r]) >= row_left(rows[r + 1]))
	    break;
    return r == bottom ? MARK_GRAVE : MARK_NONE;
}

/* The Latin-1 letters: for each of ACCENT_BASES, in its order, the code of
 * the letter with each mark. A bar is taken as an acute, the accent
 * Portuguese writes most: 24 Horas's barred a, e and o are á, é and ó in
 * more of its words than ã, ê or õ. */
static const uchar accented[ACCENT_BASE_COUNT][8] = {
    /*  none diaer ring acute grave circ  bar   cedil */
    { 0, 0xE4, 0xE5, 0xE1, 0xE0, 0xE2, 0xE1, 0    },	/* a */
    { 0, 0xF6, 0,    0xF3, 0xF2, 0xF4, 0xF3, 0    },	/* o */
    { 0, 0xEB, 0,    0xE9, 0xE8, 0xEA, 0xE9, 0    },	/* e */
    { 0, 0xFC, 0,    0xFA, 0xF9, 0xFB, 0xFA, 0    },	/* u */
    { 0, 0xFF, 0,    0xFD, 0,    0,    0xFD, 0    },	/* y */
    { 0, 0,    0,    0,    0,    0,    0,    0xE7 },	/* c */
    { 0, 0xC4, 0xC5, 0xC1, 0xC0, 0xC2, 0xC1, 0    },	/* A */
    { 0, 0xD6, 0,    0xD3, 0xD2, 0xD4, 0xD3, 0    },	/* O */
    { 0, 0xCB, 0,    0xC9, 0xC8, 0xCA, 0xC9, 0    },	/* E */
    { 0, 0xDC, 0,    0xDA, 0xD9, 0xDB, 0xDA, 0    },	/* U */
    { 0, 0,    0,    0,    0,    0,    0,    0xC7 },	/* C */
};

/* Whether `glyph` is `letter` with marks above it, and which. */
static int letter_marked(const uchar glyph[8], const uchar letter[8])
{
    int top = 0, bottom = 7, d, r;

    while (top < 8 && !letter[top])
	top++;
    while (bottom > top && !letter[bottom])
	bottom--;
    if (top > bottom)
	return MARK_NONE;
    for (r = bottom + 1; r < 8; r++)
	if (glyph[r])
	{
	    /* a tail below the letter as it is: a cedilla */
	    int k;

	    for (k = 0; k < top; k++)
		if (glyph[k])
		    return MARK_NONE;
	    return !memcmp(glyph + top, letter + top, (size_t)(bottom - top + 1))
		       ? MARK_CEDILLA : MARK_NONE;
	}
    /* the letter as it is */
    if (top > 0 && !memcmp(glyph + top, letter + top, (size_t)(bottom - top + 1)))
	return mark_kind(glyph, top);
    /* the letter less a row that repeats the one after it, moved down one */
    for (d = top; d < bottom; d++)
    {
	if (letter[d] != letter[d + 1])
	    continue;
	for (r = top; r <= bottom; r++)
	    if (r != d && glyph[r < d ? r + 1 : r] != letter[r])
		break;
	if (r > bottom)
	    return mark_kind(glyph, top + 1);
    }
    return MARK_NONE;
}

uchar accent_letter(const uchar glyph[8],
		    const uchar font[ACCENT_BASE_COUNT][8])
{
    int i, mark;

    for (i = 0; i < ACCENT_BASE_COUNT; i++)
    {
	uchar b = (uchar)ACCENT_BASES[i];

	mark = letter_marked(glyph, font[i]);
	if (!mark || !accented[i][mark])
	    mark = letter_marked(glyph, zx_rom_font + (b - 32) * 8);
	if (mark && accented[i][mark])
	    return accented[i][mark];
    }
    return 0;
}

/* A quotation mark: ink in the top four rows only, as one or two small
 * marks, each at most three pixels wide and at least two high (Fortress of
 * Keler's ~ is an opening double quote). */
uchar accent_quote(const uchar glyph[8])
{
    uchar seen[8] = {0};
    int marks = 0, r, c;

    for (r = 4; r < 8; r++)
	if (glyph[r])
	    return 0;
    for (r = 0; r < 4; r++)
	for (c = 0; c < 8; c++)
	{
	    int stack[32], n = 0, top = 8, bottom = -1, left = 8, right = -1;

	    if (!(glyph[r] & (0x80 >> c)) || (seen[r] & (0x80 >> c)))
		continue;
	    if (++marks > 2)
		return 0;
	    seen[r] |= (uchar)(0x80 >> c);
	    stack[n++] = r * 8 + c;
	    while (n)
	    {
		int at = stack[--n], y = at / 8, x = at % 8, dy, dx;

		if (y < top) top = y;
		if (y > bottom) bottom = y;
		if (x < left) left = x;
		if (x > right) right = x;
		for (dy = -1; dy <= 1; dy++)
		    for (dx = -1; dx <= 1; dx++)
		    {
			int ny = y + dy, nx = x + dx;

			if (ny < 0 || ny > 3 || nx < 0 || nx > 7
			    || !(glyph[ny] & (0x80 >> nx))
			    || (seen[ny] & (0x80 >> nx)))
			    continue;
			seen[ny] |= (uchar)(0x80 >> nx);
			stack[n++] = ny * 8 + nx;
		    }
	    }
	    if (right - left > 2 || bottom == top)
		return 0;
	}
    return marks == 2 ? '"' : marks == 1 ? '\'' : 0;
}
