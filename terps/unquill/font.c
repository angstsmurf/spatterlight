/* font.c: the game's own character set (PAUSE 7 and 8).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include "unquill.h"
#include "display.h"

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


/* Find the runtime's PAUSE 7 and 8 code and the font it starts in. */
void font_init(void)
{
    ushort a;
    int i;

    zx_font7 = zx_font8 = 0;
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

/* PAUSE 7 (n = 7) or PAUSE 8: the font they choose. */
void select_font(int n)
{
    ushort chars = n == 7 ? zx_font7 : zx_font8;

    if (!chars || chars == zx_chars)
	return;
    zx_chars = chars;
    glyph_font_changed();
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
 * are printed as, from FONT_GLYPH on: those the Spectrum's keyboard has only
 * in its extended mode, which text seldom wants and fonts redefine. */
const char font_symbols[FONT_SYMBOL_COUNT + 1] = "[\\]^_{|}~";

/* Whether the game's font draws `ch` as a graphic: one of those symbols, in
 * a font of the game's own, unlike the ROM's. The Big Sleaze draws the
 * halves of its diamonds with { and }, and the DELTA 4 logo with [\]^|~.
 * Returns the graphics code, or 0. */
int font_glyph(uchar ch)
{
    const char *p;
    uchar rows[8];

    if (arch != ARCH_SPECTRUM || zx_chars == ZXCHARS_ROM || ch < 33
	|| !(p = strchr(font_symbols, ch)))
	return 0;
    font_rows(ch, rows);
    return memcmp(rows, zx_rom_font + (ch - 32) * 8, 8)
	       ? FONT_GLYPH + (int)(p - font_symbols) : 0;
}
