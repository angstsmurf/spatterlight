/* font.c: the game's own character set (PAUSE 7 and 8).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "accents.h"
#include "charset.h"
#include "font.h"
#include "glyphs.h"
#include "zxfind.h"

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
 * (font8 is 0 where a runner has the PAUSE 7 half alone), and at start-up,
 * before it calls the PAUSE 7 code, it writes another font
 * over font7 when a test on its database passes:
 *
 *   LD HL,(p)  INC HL  INC HL  INC HL  LD A,(HL)  CP v  JR Z,+15
 *   LD A,(q)   CP 2    JR NZ,+12  LD HL,font  LD (font7's operand),HL */

#include "zx_rom_font.h"

ushort zx_chars = ZXCHARS_ROM;	/* CHARS, as the game has set it */
static ushort zx_font7 = 0, zx_font8 = 0;	/* 0: no such code */
static ushort zx_chars_start = ZXCHARS_ROM;	/* as the game starts */
static ushort zx_font_var = 0;	/* where the runtime notes PAUSE 7 or 8 */

/* Whether the PAUSE 7/8 code is at a: LD HL,font7; LD (CHARS),HL; XOR A;
 * LD (var),A; RET; LD HL,font8; LD (CHARS),HL; LD A,FFh. */
static int pause_font_code_at(int a)
{
    return zmem(a) == 0x21 && zmem(a + 3) == 0x22 && zmem(a + 4) == 0x36
	&& zmem(a + 5) == 0x5C && zmem(a + 6) == 0xAF
	&& zmem(a + 7) == 0x32 && zmem(a + 10) == 0xC9
	&& zmem(a + 11) == 0x21 && zmem(a + 14) == 0x22
	&& zmem(a + 15) == 0x36 && zmem(a + 16) == 0x5C
	&& zmem(a + 17) == 0x3E && zmem(a + 18) == 0xFF;
}

/* Whether the PAUSE 7 half is at a alone, its font in RAM and its note in
 * the printer buffer: LD HL,font7; LD (CHARS),HL; XOR A; LD (5Bxxh),A;
 * RET. */
static int pause7_code_at(int a)
{
    return zmem(a) == 0x21 && zmem(a + 2) >= 0x5C && zmem(a + 3) == 0x22
	&& zmem(a + 4) == 0x36 && zmem(a + 5) == 0x5C
	&& zmem(a + 6) == 0xAF && zmem(a + 7) == 0x32
	&& zmem(a + 9) == 0x5B && zmem(a + 10) == 0xC9;
}

/* The address of the start-up code that may put another font in the place
 * of font7 in the PAUSE 7/8 code at a, or 0 if there is none. */
static int font_startup_code(int a)
{
    static const short code[] = {
	0x2A, -1, -1, 0x23, 0x23, 0x23, 0x7E, 0xFE, -1, 0x28, 0x0F,
	0x3A, -1, -1, 0xFE, 0x02, 0x20, 0x0C, 0x21, -1, -1, 0x22 };
    int i, k, n = sizeof code / sizeof code[0];

    for (i = 0x5C00; i < 0xFFD0; i++)
    {
	for (k = 0; k < n; k++)
	    if (code[k] >= 0 && zmem(i + k) != code[k])
		break;
	if (k == n && zword(i + n) == (ushort)(a + 1))
	    return i;
    }
    return 0;
}

/* Find the runtime's PAUSE 7 and 8 code and the font it starts in. */
void font_init(void)
{
    int a, i, found = 0, half = 0;

    zx_font7 = zx_font8 = zx_font_var = 0;
    zx_chars_start = zx_chars = zword(ZX_CHARS);
    if (arch != ARCH_SPECTRUM)
	return;
    /* A snapshot may hold a stale second copy of the PAUSE 7/8 code (the
     * Balrog games, Castle Eerie): the runner's own is the one its start-up
     * code writes to, and failing that the first. */
    for (a = 0x5C00; a < 0xFFE0; a++)
	if (pause_font_code_at(a))
	{
	    i = font_startup_code(a);
	    if (!found || i)
		found = a;
	    if (i)
		break;
	}
    /* Or a runner with the PAUSE 7 half alone: The Quest for the Holy
     * Something has a delay where the PAUSE 8 half was. */
    for (a = 0x5C00; !found && a < 0xFFE0; a++)
	if (pause7_code_at(a))
	    found = a, half = 1;
    if (!found)
	return;
    a = found;
    zx_font7 = zword(a + 1);
    zx_font8 = half ? 0 : zword(a + 12);
    zx_font_var = zword(a + 8);
    if (!half && !zx_font8)
	return;
    i = font_startup_code(a);
    if (i && zmem(zword(i + 1) + 3) != zmem(i + 8) && zmem(zword(i + 12)) == 2)
	zx_font7 = zword(i + 19);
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

/* Whether the game's font draws `ch` unlike the ROM's. */
int font_redefines(uchar ch)
{
    uchar rows[8];

    font_rows(ch, rows);
    return memcmp(rows, zx_rom_font + (ch - 32) * 8, 8) != 0;
}

/* Whether the game starts in a font of its own. */
int font_starts_own(void)
{
    return zx_chars_start != ZXCHARS_ROM;
}

/* The symbols a font may make into graphics, and the graphics codes they
 * are printed as, from FONT_GLYPH on. The first FONT_EXTENDED are those the
 * Spectrum's keyboard has only in its extended mode, which text seldom wants
 * and fonts redefine. Then symbols text does use, so a font that merely
 * restyles them is common: see font_joined(). Last the lowercase letters,
 * which only a font of pictures makes graphics: see font_pictures(). */
const char font_symbols[FONT_SYMBOL_COUNT + 1] =
    "[\\]^_{|}~#$&*+<=>@abcdefghijklmnopqrstuvwxyz";
#define FONT_EXTENDED 9
#define FONT_LETTERS 18		/* the lowercase letters: see font_pictures() */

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

/* Whether one of those other symbols is half of a picture: the font has
 * another of them, also unlike the ROM's, that meets it across the cells'
 * shared edge in three rows or more. Twelve Days draws a heart with # and $,
 * its left and right halves. A symbol that only reaches an edge, a wide
 * arrow, stays text. The rule is a guess from the shapes; font_known[] holds
 * the glyphs it guesses wrong. */
static int font_joined(uchar ch, const uchar rows[8])
{
    const char *p;
    uchar other[8];
    int r, c, right, left;

    for (c = 0; c < (int)(sizeof font_known / sizeof font_known[0]); c++)
	if (font_known[c].ch == ch && !memcmp(font_known[c].rows, rows, 8))
	    return font_known[c].picture;
    for (p = font_symbols + FONT_EXTENDED; p < font_symbols + FONT_LETTERS; p++)
    {
	if ((uchar)*p == ch)
	    continue;
	if (!font_redefines((uchar)*p))
	    continue;
	font_rows((uchar)*p, other);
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

/* Whether a lowercase letter with no ascender is drawn as a piece of a
 * picture: it reaches both sides of its cell, and its top row. A letter of
 * that height leaves the top row blank, however wide it is: Mythos's
 * italics reach both sides and the bottom. Small capitals reach the top,
 * but leave a side for the space between letters. */
static int font_piece(const uchar rows[8])
{
    uchar any = 0;
    int r;

    for (r = 0; r < 8; r++)
	any |= rows[r];
    return (any & 0x81) == 0x81 && rows[0];
}

/* Whether the game's font has drawn its lowercase letters as the pieces
 * of pictures: most of those with no ascender or descender are (font_piece).
 * 99Y's are the corners of its frames, the strokes of its big "99" and its
 * logo, and its text is in capitals: 9 of the 13. Every other font in the
 * corpus has at most one (Murder Hunt, Immortality Rules OK!). */
static int font_pictures(void)
{
    static const char plain_letters[] = "acemnorsuvwxz";
    static ushort chars;
    static int pictures;
    const char *p;
    uchar rows[8];
    int n = 0;

    if (chars == zx_chars)
	return pictures;
    for (p = plain_letters; *p; p++)
    {
	font_rows((uchar)*p, rows);
	n += font_redefines((uchar)*p) && font_piece(rows);
    }
    chars = zx_chars;
    pictures = n * 2 > (int)sizeof plain_letters - 1;
    return pictures;
}

/* Whether the game's font draws `ch` as a graphic: one of those symbols, in
 * a font of the game's own, unlike the ROM's. The Big Sleaze draws the
 * halves of its diamonds with { and }, and the DELTA 4 logo with [\]^|~;
 * 99Y draws its pictures with lowercase letters (font_pictures).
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
    if (!font_redefines(ch))
	return 0;
    font_rows(ch, rows);
    if (p - font_symbols >= FONT_LETTERS ? !font_pictures()
	: p - font_symbols >= FONT_EXTENDED && !font_joined(ch, rows))
	return 0;
    return FONT_GLYPH + (int)(p - font_symbols);
}

/* --- Accented letters ------------------------------------------------------ *
 * A glyph that draws an accented letter or a quotation mark (accents.c) is
 * printed as that character, which reads and wraps as text. */

/* With UNQUILL_ACCENTLOG set to a file, each glyph given to accents.c is
 * added to it as accentcheck (test/accentcheck.c) reads it: the glyph, the
 * game's ACCENT_BASES, and what accent_letter() and accent_quote() make of
 * it, in hex. */
static void accent_log(const uchar glyph[8],
		       const uchar font[ACCENT_BASE_COUNT][8])
{
    static struct env_log accents =
	{ .var = "UNQUILL_ACCENTLOG", .mode = "a" };
    static int logged;
    static unsigned long seen[4096];	/* hashes of what is logged */
    FILE *log = env_log(&accents);
    unsigned long h;
    int i, r;

    if (!log)
	return;
    h = fnv1a(fnv1a(FNV1A_BASIS, glyph, 8), font[0], sizeof font[0] * ACCENT_BASE_COUNT);
    for (i = 0; i < logged; i++)
	if (seen[i] == h)
	    return;
    if (logged < 4096)
	seen[logged++] = h;
    for (r = 0; r < 8; r++)
	fprintf(log, "%02x", glyph[r]);
    fputc(' ', log);
    for (i = 0; i < ACCENT_BASE_COUNT; i++)
	for (r = 0; r < 8; r++)
	    fprintf(log, "%02x", font[i][r]);
    fprintf(log, " %02x %02x\n", accent_letter(glyph, font),
	    accent_quote(glyph));
    fflush(log);
}

/* The Latin-1 letter `glyph` draws, from a letter of the game's font or of
 * the ROM's. */
static uchar glyph_accented(const uchar glyph[8])
{
    uchar font[ACCENT_BASE_COUNT][8];
    int i;

    for (i = 0; i < ACCENT_BASE_COUNT; i++)
	font_rows((uchar)ACCENT_BASES[i], font[i]);
    accent_log(glyph, font);
    return accent_letter(glyph, font);
}

/* The Latin-1 letter graphics character `ch` (a UDG, or a symbol the
 * game's font redefines) draws, or 0. */
uchar glyph_letter(uchar ch)
{
    uchar glyph[8];
    int r;

    if (arch != ARCH_SPECTRUM)
	return 0;
    if (ch >= FONT_GLYPH + FONT_LETTERS && ch < FONT_GLYPH + FONT_SYMBOL_COUNT)
	return 0;	/* a lowercase letter, drawn as a piece of a picture */
    if (ch >= FONT_GLYPH && ch < FONT_GLYPH + FONT_SYMBOL_COUNT)
	font_rows((uchar)font_symbols[ch - FONT_GLYPH], glyph);
    else if (ch >= 144 && ch < 165 && udgbase >= 0x4000)
	for (r = 0; r < 8; r++)
	    glyph[r] = zmem(udgbase + (ch - 144) * 8 + r);
    else
	return 0;
    return glyph_accented(glyph);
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
    if (!font_redefines(ch))
	return 0;
    font_rows(ch, glyph);
    letter = glyph_accented(glyph);
    /* a quote stays as written, though Robin Hood draws its ' double */
    return letter || ch == '"' || ch == '\'' ? letter : accent_quote(glyph);
}
