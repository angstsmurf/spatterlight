/* charset.c: the character set the game writes in.
 *
 * Most games write Latin-1 (the Spectrum's pound sign and copyright sign
 * already turned into it by the text printers). Russian games write KOI-7:
 * the codes of the lower-case Latin letters stand for Cyrillic, ` for ю,
 * { | } ~ for ш э щ ч, and the game's font draws them so. Diamond's capitals
 * stay Latin, and its \ is ъ. A font is taken as KOI-7 when b, d, h, k and
 * l all lack the ascender Latin gives them (б д х к л have none).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <string.h>

#include "unquill.h"
#include "chars.h"
#include "charset.h"
#include "font.h"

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

    koi7 = arch == ARCH_SPECTRUM && font_starts_own()
	   && no_ascender('b') && no_ascender('d') && no_ascender('h')
	   && no_ascender('k') && no_ascender('l');
    koi7_backslash = koi7 && font_redefines('\\');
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
    switch (c)		/* the letters with a caron */
    {
    case C_CARON: return 0x10C;
    case C_CARON + 0x20: return 0x10D;
    case S_CARON: return 0x160;
    case S_CARON + 0x20: return 0x161;
    case Z_CARON: return 0x17D;
    case Z_CARON + 0x20: return 0x17E;
    }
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
    /* A letter with a caron typed is the plain letter: the game draws it
     * as a graphic, which its vocabulary cannot hold. */
    switch (u)
    {
    case 0x10C: return 'C';
    case 0x10D: return 'c';
    case 0x160: return 'S';
    case 0x161: return 's';
    case 0x17D: return 'Z';
    case 0x17E: return 'z';
    }
    return u < 0x100 ? (uchar)u : '?';
}
