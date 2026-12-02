/* UnQuill: Disassemble games written with the "Quill" adventure game system
    Copyright (C) 1996-2000  John Elliott

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
*/

#include "unquill.h"
#include "display.h"


/* How the game's text is encoded, chosen by text_init(): the decoder for
 * one character, and the character that ends a text. */
static void (*expch)(uchar);
static uchar text_term;

static void expch_reset(void);

/* Whether the C64 line end 0x8D at addr - 1 only wraps a row: The Witch and
 * The Cup end each row of their text with one, in mid-sentence too, and
 * many others some. It does when the word after it would have reached the
 * row's last column, which these games leave empty, and the row does not
 * end a sentence, as the padding tracker in output.c takes a padded row.
 * `last` is the printable character before it but a space, or 0. */
static int c64_row_wrap(ushort addr, uchar last)
{
    int used = (xpos == 0 && !op_linefeed) ? 40 : xpos, word = 0;
    uchar c;

    if (last == '.' || last == '!' || last == '?' || last == 0)
	return 0;
    while ((c = 0xFF - zmem(addr++)) != text_term && c != ' '
	   && c != 0x0D && c != 0x8D)
	if ((c & 0x7F) >= 0x20 && (c & 0x7F) < 0x60)
	    word++;
    return word && used + 1 + word >= 40;
}

/* The text at addr, stored complemented, up to its terminator. */
static void print_text_at(ushort addr)
{
    uchar cch, last = 0;

    expch_reset();
    while ((cch = 0xFF - zmem(addr++)) != text_term)
    {
	if (arch == ARCH_C64 && cch == 0x8D && c64_row_wrap(addr, last))
	{
	    while (xpos)
		opch32(' ');	/* the rest of the row, as padding */
	    continue;
	}
	expch(cch);
	if ((cch & 0x7F) > 0x20 && (cch & 0x7F) < 0x60)
	    last = cch;
    }
}

/* Text number item from a table of pointers to texts. */
void oneitem(ushort table, uchar item)
{
    xpos = 0;
    print_text_at(zword(table + 2 * item));
}

/* A system message, as it is printed. Early Spectrum games have no table of
 * pointers to them: they follow each other from sysbase. sysmess() (screen.c)
 * lays one with a picture in it out as the screen. */
void sysmess_text(uchar sysno)
{
    ushort addr = sysbase;

    if (dbver > 0)
    {
	oneitem(sysbase, sysno);
	return;
    }
    while (sysno--)
	while (0xFF - zmem(addr++) != 0x1F)
	    ;
    print_text_at(addr);
}


void clrscr(void)
{
    glk_window_clear(mainwin);
}


static void expdict(uchar cch)
{
    ushort d=dict;

    if (dbver > 0) /* Early games aren't compressed & have no dictionary */
    {
	cch -= 164;
	while (cch)
	    if (zmem(d++) > 0x7f) cch--;

	/* d=address of expansion text */

	while (zmem(d) < 0x80) expch(zmem(d++) & 0x7F);
	expch(zmem(d) & 0x7F);
    }
}



/* The C64's colour codes, in the order of the inks they set: black, white,
 * red, cyan, purple, green, blue, yellow, orange, brown, light red, dark
 * grey, grey, light green, light blue and light grey. */
static const uchar c64_colour_codes[16] = {
    0x90, 0x05, 0x1C, 0x9F, 0x9C, 0x1E, 0x1F, 0x9E,
    0x81, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0x9B
};

/* The C64's text is PETSCII, printed in the character set with lower case
 * letters, as Blizzard Pass's print routine ($9AE1) does it (checked in
 * VICE). A character masked with 0x7F is drawn if it is then 0x20-0x5F,
 * as the screen code it is less 0x40 for each of its top two bits: 0x41-0x5A
 * are the lower case letters, 0xC1-0xDA the capitals, and 0xA0-0xBF, 0xC0
 * and 0xDB-0xDF graphics (Yellow Peril's title box, Subsunk's pictures).
 * 0xA0 is a blank. The rest, 127 and 0xFF among them, draw nothing. Of the
 * control codes ($9B7C), 0x0D and 0x8D end the line, 0x9D moves the cursor
 * left, 0x12 and 0x92 turn reverse on and off, and the colour codes set the
 * ink. */
static void expch_c64(uchar cch)
{
    uchar c = cch & 0x7F, sc;
    int i;

    if (cch == 0x0D || cch == 0x8D) opch32('\n');
    else if (cch == 0x9D) opch32(8);
    else if (cch == 0x12) set_attr(cap.attr | 0x80);
    else if (cch == 0x92) set_attr(cap.attr & 0x7F);
    else if (c >= 0x20 && c < 0x60)
    {
	sc = (uchar)(cch - (cch & 0x80 ? 0x40 : 0) - (cch & 0x40 ? 0x40 : 0));
	if (sc == 0x60) opch32(' ');
	else if (sc == 0x40 || sc >= 0x5B) opgfx((uchar)(C64_GLYPH + sc - 0x40));
	else if (cch == 0x5C) opch32((char)0xA3);	/* the pound sign */
	else opch32(cch >= 'A' && cch <= 'Z' ? tolower(cch) : c);
    }
    else
	for (i = 0; i < 16; i++)
	    if (cch == c64_colour_codes[i])
		set_attr((uchar)((cap.attr & 0x80) | i));
}

/* The CPC's text, as the runner's print routine (0x1981 in Lords of Magic)
 * takes it: 0x20 and up go to the screen as they are, 0x7F-0xFF being the
 * CPC's graphics and symbols, codes 0-4 set the pen (code - 1, so 0 is
 * pen 3), 5-8 the paper, and 9 toggles inverse; these print nothing here.
 * 0x0D starts a new line, 0x14 clears the rest of the row and moves to the
 * next, which here pads the row with spaces as the C64's row ends are, for
 * The Big Sleaze breaks its lines by hand with it, in mid-sentence too, and
 * any other code below 0x20 moves the cursor left. A compressed game,
 * whose dictionary starts with the 0x80 that ends an empty entry, takes
 * codes above 164 as dictionary entries (The Big Sleaze's runner, 0x1742);
 * the others print them as graphics (Flook's title box). */
static void expch_cpc(uchar cch)
{
    if      (cch > 164 && zmem(dict) == 0x80) expdict(cch);
    else if (cch == 0xA3) opch32((char)0xA3);	/* the pound sign */
    else if (cch == 0xA4) opch32((char)0xA9);	/* the copyright sign */
    else if (cch >= 0x80) opgfx(cch);
    else if (cch == 0x7F) opch32('#');		/* a chequered block */
    else if (cch >= 0x20) opch32(cch);
    else if (cch <= 9)   return;
    else if (cch == 0x0D) opch32('\n');
    else if (cch == 0x14)
	while (xpos)
	    opch32(' ');	/* the rest of the row, as padding */
    else opch32(8);
}

/* A colour code (INK to OVER) or TAB waiting for its value, which, as the
 * Spectrum's PRINT takes it, is the next character printed, from the text or
 * from a dictionary entry: The Big Sleaze's entry 0xFB is a whole INK 3, and
 * the "T" after it in a message is a letter. TAB takes two, the column and
 * one that is ignored. */
static uchar pend_code = 0, pend_left = 0, pend_value = 0;

static void expch_reset(void)
{
    pend_code = pend_left = 0;
}

static void expch_spectrum(uchar cch)
{
    ushort tbsp;
    int n;

    /* The runner expands a dictionary entry before the ROM prints any of
     * it, so a code's value can be an entry's first character: The Prince
     * of Tyndal's "You" is BRIGHT 1, INK, then the entry 6 "You". */
    if (pend_left && cch > 164 && dbver > 0)
    {
	expdict(cch);
	return;
    }
    if (pend_left)
    {
	if (pend_code != 0x17)
	    opattr(pend_code, cch);	/* stored complemented, as text is */
	else if (pend_left == 2)
	    pend_value = cch;
	else
	{
	    tbsp = pend_value & 0x1F;
	    if (xpos > tbsp) opch32('\n');
	    for (;tbsp>0;tbsp--) opch32(' ');
	}
	pend_left--;
	return;
    }
    if      (cch == 96)  opch32((char)0xA3);	/* the Spectrum's pound sign */
    else if ((cch > 31) && (cch < 127) && font_glyph(cch))
	opgfx((uchar)font_glyph(cch));	/* a graphic in the game's font */
    else if ((cch > 31) && (cch < 127)) opch32(cch);
    else if (cch > 164)  expdict(cch);
    else if (cch == 127) opch32((char)0xA9);	/* its copyright sign */
    else if (cch > 127)  opgfx(cch);	/* block graphics and UDGs */
    else if (cch == 6)
    {
	/* PRINT's comma: on to the next half of the row. The spaces are
	 * counted first, as opch32() leaves xpos alone while a message is
	 * only being measured (probe()). */
	for (n = 16 - xpos % 16; n > 0; n--)
	    opch32(' ');
    }
    else if (cch == 8)   opch32(8);
    else if (cch ==0x0D) opch32('\n');
    else if (cch == 0x17)
    {
	pend_code = cch;	/* TAB: its column next */
	pend_left = 2;
    }
    else if ((cch > 0x0F) && (cch<0x16))
    {
	pend_code = cch;	/* INK, PAPER, FLASH, BRIGHT, INVERSE, OVER */
	pend_left = 1;
    }
}

/* The Spectrum's texts end in 0x1F, the CPC's and the C64's in 0. */
void text_init(void)
{
    switch (arch)
    {
    case ARCH_CPC:
	expch = expch_cpc;
	text_term = 0;
	break;
    case ARCH_C64:
	expch = expch_c64;
	text_term = 0;
	break;
    default:
	expch = expch_spectrum;
	text_term = 0x1F;
	break;
    }
}
