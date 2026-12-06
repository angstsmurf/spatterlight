/* font.c: the game's own character set (PAUSE 7 and 8).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <ctype.h>
#include <string.h>

#include "unquill.h"
#include "chars.h"
#include "font.h"
#include "glyphs.h"

/* --- The game's own character set -------------------------------------- *
 * A later Spectrum game may print in characters of its own. Its runtime
 * points CHARS (the system variable, 256 bytes before the character for
 * space) at a font at start-up, and PAUSE 7 and PAUSE 8 switch between that
 * and a second one. The Big Sleaze draws its diamonds and the DELTA 4 logo
 * with symbols redefined in such a font. A snapshot is often taken before the
 * runtime has set CHARS, so the runtime's own code says where the fonts are:
 *
 *   PAUSE 7:  LD HL,font7   LD (CHARS),HL  XOR A     LD (nn),A  RET
 *   PAUSE 8:  LD HL,font8   LD (CHARS),HL  LD A,FFh  LD (nn),A
 *
 * and at start-up, before it calls the PAUSE 7 code, it writes another font
 * over font7 when a test on its database passes:
 *
 *   LD HL,(p)  INC HL  INC HL  INC HL  LD A,(HL)  CP v  JR Z,+15
 *   LD A,(q)   CP 2    JR NZ,+12  LD HL,font  LD (font7's operand),HL */

#include "zx_rom_font.h"

ushort zx_chars = ZXCHARS_ROM;	/* CHARS, as the game has set it */
static ushort zx_font7 = 0, zx_font8 = 0;	/* 0: no such code */
static ushort zx_chars_start = ZXCHARS_ROM;	/* as the game starts */
static ushort zx_font_var = 0;	/* where the runtime notes PAUSE 7 or 8 */

/* Find the runtime's PAUSE 7 and 8 code and the font it starts in. */
void font_init(void)
{
    ushort a;
    int i;

    zx_font7 = zx_font8 = zx_font_var = 0;
    zx_chars_start = zx_chars = zword(23606);
    if (arch != ARCH_SPECTRUM)
	return;
    for (a = 0x5C00; a < 0xFFE0; a++)
	if (zmem(a) == 0x21 && zmem(a + 3) == 0x22 && zmem(a + 4) == 0x36
	    && zmem(a + 5) == 0x5C && zmem(a + 6) == 0xAF
	    && zmem(a + 7) == 0x32 && zmem(a + 10) == 0xC9
	    && zmem(a + 11) == 0x21 && zmem(a + 14) == 0x22
	    && zmem(a + 15) == 0x36 && zmem(a + 16) == 0x5C
	    && zmem(a + 17) == 0x3E && zmem(a + 18) == 0xFF)
	{
	    zx_font7 = zword(a + 1);
	    zx_font8 = zword(a + 12);
	    zx_font_var = zword(a + 8);
	    break;
	}
    if (!zx_font8)
	return;
    /* The start-up code that may put another font in font7's place. */
    for (i = 0x5C00; i < 0xFFD0; i++)
    {
	static const short code[] = {
	    0x2A, -1, -1, 0x23, 0x23, 0x23, 0x7E, 0xFE, -1, 0x28, 0x0F,
	    0x3A, -1, -1, 0xFE, 0x02, 0x20, 0x0C, 0x21, -1, -1, 0x22 };
	int k, n = sizeof code / sizeof code[0];

	for (k = 0; k < n; k++)
	    if (code[k] >= 0 && zmem(i + k) != code[k])
		break;
	if (k < n || zword(i + n) != (ushort)(a + 1))
	    continue;
	if (zmem(zword(i + 1) + 3) != zmem(i + 8) && zmem(zword(i + 12)) == 2)
	    zx_font7 = zword(i + 19);
	break;
    }
    zx_chars_start = zx_chars = zx_font7;
}

/* The game (re)starts in the font it starts in. */
void font_restart(void)
{
    if (zx_chars != zx_chars_start)
    {
	zx_chars = zx_chars_start;
	glyph_font_changed();
    }
}

/* Back to a font the game was in (an undo): CHARS as it was. */
void font_set_chars(ushort chars)
{
    if (chars != zx_chars)
    {
	zx_chars = chars;
	glyph_font_changed();
    }
}

/* PAUSE 7 (n = 7) or PAUSE 8: the font they choose. */
void select_font(int n)
{
    ushort chars = n == 7 ? zx_font7 : zx_font8;

    if (!chars || chars == zx_chars)
	return;
    zx_chars = chars;
    glyph_font_changed();
}

/* The runtime notes the font in a byte of its own, 0 after PAUSE 7 and 255
 * after PAUSE 8, and after a LOAD it chooses the font by it. In the later
 * runtime that byte is the last but one of the 256 a position is saved as,
 * past any object a game has, and the last is how many objects can be
 * carried (PAUSE 11, 14 and 15 change it): The Devil's Hand saves 255 and 7
 * there. Without them the original, given a position UnQuill saved, came
 * back in the ROM's font, carrying nothing more. */
#define FONT_STATE_AT 254	/* in the saved state; the capacity is next */

static int font_in_state(void)
{
    return zx_font8 && zx_font_var == 0x5B00 + FONT_STATE_AT;
}

void font_pack_state(uchar *state)
{
    if (!font_in_state())
	return;
    state[FONT_STATE_AT] = zx_chars == zx_font8 ? 255 : 0;
    state[FONT_STATE_AT + 1] = maxcar1;
}

/* A position UnQuill saved before it wrote the two has 0 for both: it
 * leaves the font and the capacity as they are. */
void font_unpack_state(const uchar *state)
{
    if (!font_in_state()
	|| (!state[FONT_STATE_AT] && !state[FONT_STATE_AT + 1]))
	return;
    select_font(state[FONT_STATE_AT] == 255 ? 8 : 7);
    maxcar1 = state[FONT_STATE_AT + 1];
}

/* The eight rows of a character in the game's font. */
void font_rows(uchar ch, uchar rows[8])
{
    int r;

    for (r = 0; r < 8; r++)
	rows[r] = zx_chars + 256 >= 0x4000 && zx_chars + 256 + 0x300 <= 0x10000
		      ? zmem(zx_chars + ch * 8 + r) : zx_rom_font[(ch - 32) * 8 + r];
}

/* The symbols a font may make into graphics, and the graphics codes they
 * are printed as, from FONT_GLYPH on. The first FONT_EXTENDED are those the
 * Spectrum's keyboard has only in its extended mode, which text seldom wants
 * and fonts redefine. The rest are symbols text does use, so a font that
 * merely restyles them is common: see font_joined(). */
const char font_symbols[FONT_SYMBOL_COUNT + 1] = "[\\]^_{|}~#$&*+<=>@";
#define FONT_EXTENDED 9

/* Whether one of those other symbols is half of a picture: the font has
 * another of them, also unlike the ROM's, that meets it across the cells'
 * shared edge in three rows or more. Twelve Days draws a heart with # and $,
 * its left and right halves. A symbol that only reaches an edge, a wide
 * arrow, stays text. The rule is a guess from the shapes; font_known[] holds
 * the glyphs it guesses wrong. */
/* The glyphs font_joined() gets wrong, by its rule, with what they are on
 * the game's screen: a picture (1) or the symbol restyled (0). They are
 * told by the glyph itself, which every release of a game shares. */
static const struct {
    char ch;
    uchar rows[8];
    char picture;
} font_known[] = {
    /* Murder Hunt's wide asterisk, around "HIT A KEY TO CARRY ON": its arms
     * reach the corners and so meet the frame its font has for > */
    { '*', { 0x92, 0x54, 0x38, 0xFE, 0x38, 0x54, 0x92, 0x00 }, 0 },
};

static int font_joined(uchar ch, const uchar rows[8])
{
    const char *p;
    uchar other[8];
    int r, c, right, left;

    for (c = 0; c < (int)(sizeof font_known / sizeof font_known[0]); c++)
	if (font_known[c].ch == ch && !memcmp(font_known[c].rows, rows, 8))
	    return font_known[c].picture;
    for (p = font_symbols + FONT_EXTENDED; *p; p++)
    {
	if ((uchar)*p == ch)
	    continue;
	font_rows((uchar)*p, other);
	if (!memcmp(other, zx_rom_font + (*p - 32) * 8, 8))
	    continue;
	for (r = right = left = 0; r < 8; r++)
	{
	    /* next to each other: ch, then *p; and *p, then ch */
	    right += rows[r] & other[r] >> 7 & 1;
	    left += rows[r] >> 7 & other[r] & 1;
	}
	if (right >= 3 || left >= 3)
	    return 1;
    }
    return 0;
}

/* Whether the game's font draws `ch` as a graphic: one of those symbols, in
 * a font of the game's own, unlike the ROM's. The Big Sleaze draws the
 * halves of its diamonds with { and }, and the DELTA 4 logo with [\]^|~.
 * Returns the graphics code, or 0. */
int font_glyph(uchar ch)
{
    const char *p;
    uchar rows[8];

    if (char_uni(ch) != ch)
	return 0;	/* a letter of KOI-7, printed as text */
    if (arch != ARCH_SPECTRUM || zx_chars == ZXCHARS_ROM || ch < 33
	|| !(p = strchr(font_symbols, ch)))
	return 0;
    font_rows(ch, rows);
    if (!memcmp(rows, zx_rom_font + (ch - 32) * 8, 8)
	|| (p - font_symbols >= FONT_EXTENDED && !font_joined(ch, rows)))
	return 0;
    return FONT_GLYPH + (int)(p - font_symbols);
}

/* --- Accented letters ------------------------------------------------------ *
 * The Spectrum has no accented letters, so a game in Swedish (De Vises Sten,
 * Herrgården) draws å, ä and ö as UDGs: a letter of its font with marks above
 * it, the letter at its own height (Herrgården's ä is the ROM's a with two
 * dots over it), or, where a capital fills the cell, with one of its rows
 * that repeats the next left out to make room (De Vises Sten's Ä). Such a
 * glyph is printed as the Latin-1 letter, which reads and wraps as text. */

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

/* The Latin-1 letters: the base letter and, for each mark, its code. A bar
 * is taken as an acute, the accent Portuguese writes most: 24 Horas's
 * barred a, e and o are á, é and ó in more of its words than ã, ê or õ. */
static const struct { char base; uchar code[8]; } accented[] = {
    /*        none diaer ring acute grave circ  bar   cedil */
    { 'a', { 0, 0xE4, 0xE5, 0xE1, 0xE0, 0xE2, 0xE1, 0    } },
    { 'o', { 0, 0xF6, 0,    0xF3, 0xF2, 0xF4, 0xF3, 0    } },
    { 'e', { 0, 0xEB, 0,    0xE9, 0xE8, 0xEA, 0xE9, 0    } },
    { 'u', { 0, 0xFC, 0,    0xFA, 0xF9, 0xFB, 0xFA, 0    } },
    { 'y', { 0, 0xFF, 0,    0xFD, 0,    0,    0xFD, 0    } },
    { 'c', { 0, 0,    0,    0,    0,    0,    0,    0xE7 } },
    { 'A', { 0, 0xC4, 0xC5, 0xC1, 0xC0, 0xC2, 0xC1, 0    } },
    { 'O', { 0, 0xD6, 0,    0xD3, 0xD2, 0xD4, 0xD3, 0    } },
    { 'E', { 0, 0xCB, 0,    0xC9, 0xC8, 0xCA, 0xC9, 0    } },
    { 'U', { 0, 0xDC, 0,    0xDA, 0xD9, 0xDB, 0xDA, 0    } },
    { 'C', { 0, 0,    0,    0,    0,    0,    0,    0xC7 } },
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

/* The Latin-1 letter an 8x8 glyph draws, or 0. */
static uchar rows_letter(const uchar glyph[8])
{
    uchar letter[8];
    size_t i;
    int rom, mark;

    for (i = 0; i < sizeof accented / sizeof accented[0]; i++)
	for (rom = 0; rom < 2; rom++)
	{
	    uchar b = (uchar)accented[i].base;

	    if (rom)
		memcpy(letter, zx_rom_font + (b - 32) * 8, 8);
	    else
		font_rows(b, letter);
	    mark = letter_marked(glyph, letter);
	    if (mark && accented[i].code[mark])
		return accented[i].code[mark];
	}
    return 0;
}

/* The Latin-1 letter graphics character `ch` (a UDG, or a symbol the
 * game's font redefines) draws, or 0. */
uchar glyph_letter(uchar ch)
{
    uchar glyph[8];
    int r;

    if (arch != ARCH_SPECTRUM)
	return 0;
    if (ch >= FONT_GLYPH && ch < FONT_GLYPH + FONT_SYMBOL_COUNT)
	font_rows((uchar)font_symbols[ch - FONT_GLYPH], glyph);
    else if (ch >= 144 && ch < 165 && udgbase >= 0x4000)
	for (r = 0; r < 8; r++)
	    glyph[r] = zmem(udgbase + (ch - 144) * 8 + r);
    else
	return 0;
    return rows_letter(glyph);
}

/* The quotation mark a glyph draws, or 0: ink in the top four rows only, as
 * one or two small marks, each at most three pixels wide and at least two
 * high (Fortress of Keler's ~ is an opening double quote). */
static uchar rows_quote(const uchar glyph[8])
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

/* The accented letter or quotation mark a symbol or digit of the game's own
 * font draws, or 0: 24 Horas writes á as #, é as %, ó as $ and ç as *; 99Y
 * writes Å Ä Ö as 1 2 3 and Ü as ~; La Princesa á é ó ú as $ & _ ^;
 * Fortress of Keler quotes with ~, Impact's apostrophe is @. */
uchar font_letter(uchar ch)
{
    uchar glyph[8], letter;

    if (arch != ARCH_SPECTRUM || zx_chars == ZXCHARS_ROM || koi7
	|| ch < 33 || ch > 126 || isalpha(ch))
	return 0;
    font_rows(ch, glyph);
    if (!memcmp(glyph, zx_rom_font + (ch - 32) * 8, 8))
	return 0;
    letter = rows_letter(glyph);
    /* a quote stays as written, though Robin Hood draws its ' double */
    return letter || ch == '"' || ch == '\'' ? letter : rows_quote(glyph);
}

/* --- The character set the game writes in ------------------------------ *
 * Most games write Latin-1 (the Spectrum's pound sign and copyright sign
 * already turned into it by the text printers). Russian games write KOI-7:
 * the codes of the lower-case Latin letters stand for Cyrillic, ` for ю,
 * { | } ~ for ш э щ ч, and the game's font draws them so. Diamond's capitals
 * stay Latin, and its \ is ъ. A font is taken as KOI-7 when b, d, h, k and
 * l all lack the ascender Latin gives them (б д х к л have none). */

char koi7 = 0;		/* the game writes KOI-7 */
char vocab_lower = 0;	/* its vocabulary is in lower case */

static const unsigned short koi7_lower[31] = {
    0x44E, 0x430, 0x431, 0x446, 0x434, 0x435, 0x444, 0x433,	/* `abcdefg */
    0x445, 0x438, 0x439, 0x43A, 0x43B, 0x43C, 0x43D, 0x43E,	/* hijklmno */
    0x43F, 0x44F, 0x440, 0x441, 0x442, 0x443, 0x436, 0x432,	/* pqrstuvw */
    0x44C, 0x44B, 0x437, 0x448, 0x44D, 0x449, 0x447		/* xyz{|}~ */
};
static char koi7_backslash = 0;	/* \ is ъ */

static int no_ascender(uchar ch)
{
    uchar rows[8];

    font_rows(ch, rows);
    return !rows[0] && !rows[1] && (rows[2] || rows[3]);
}

/* Look at the font and the vocabulary the game starts with. */
void charset_detect(void)
{
    ushort e;
    int lower = 0, upper = 0, i;
    uchar rows[8];

    koi7 = arch == ARCH_SPECTRUM && zx_chars_start != ZXCHARS_ROM
	   && no_ascender('b') && no_ascender('d') && no_ascender('h')
	   && no_ascender('k') && no_ascender('l');
    koi7_backslash = 0;
    if (koi7)
    {
	font_rows('\\', rows);
	koi7_backslash = memcmp(rows, zx_rom_font + ('\\' - 32) * 8, 8) != 0;
    }
    if (vocab)
	for (e = vocab; zmem(e) && e < 0xFFF0; e += 5)
	    for (i = 0; i < 4; i++)
	    {
		uchar c = (uchar)((0xFF - zmem((ushort)(e + i))) & 0x7F);
		lower += c >= 'a' && c <= 'z';
		upper += c >= 'A' && c <= 'Z';
	    }
    vocab_lower = lower > upper;
}

/* The character a byte of the game's text stands for. */
glui32 char_uni(uchar c)
{
    if (koi7 && c >= 0x60 && c <= 0x7E)
	return koi7_lower[c - 0x60];
    if (koi7 && c == '\\' && koi7_backslash)
	return 0x44A;	/* ъ */
    if (c == EM_DASH)
	return 0x2014;
    return c;
}

/* The byte the game's text would write a typed character as, or '?'.
 * Cyrillic capitals are taken as the small letters KOI-7 has, and ё as е.
 * Latin letters typed stay as they are, the way the scripts spell Russian. */
uchar uni_char(glui32 u)
{
    int i;

    if (koi7)
    {
	if (u >= 0x410 && u <= 0x42F)
	    u += 0x20;
	else if (u == 0x401 || u == 0x451)
	    u = 0x435;
	if (u == 0x44A && koi7_backslash)
	    return '\\';
	for (i = 0; i < 31; i++)
	    if (koi7_lower[i] == u)
		return (uchar)(0x60 + i);
    }
    /* An accented letter typed is the symbol the game's font draws it with
     * (99Y's Ö is 3), in either case: its words may be in capitals. */
    if (u >= 0xC0 && u <= 0xFE && u != 0xD7 && u != 0xF7)
    {
	uchar c, other = (uchar)(u ^ 0x20);

	for (c = 33; c <= 126; c++)
	{
	    uchar l = font_letter(c);

	    if (l && (l == u || l == other))
		return c;
	}
    }
    return u < 0x100 ? (uchar)u : '?';
}
