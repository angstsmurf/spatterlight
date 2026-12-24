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

/* text.c: the game's texts, decoded and printed: a message, a location or
 * an object by its number, and each machine's character codes (expch_*),
 * with the colour codes, the dictionary of a compressed game and the early
 * runners' packed texts (earlytext.c) on the way. */

#include <ctype.h>
#include <string.h>

#include "unquill.h"
#include "capture.h"
#include "chars.h"
#include "charset.h"
#include "colours.h"
#include "earlytext.h"
#include "font.h"
#include "glyphs.h"
#include "output.h"
#include "runner.h"
#include "text.h"

/* How the game's text is encoded, chosen by text_init(): the decoder for
 * one character, and the character that ends a text. */
static void (*expch)(uchar);
static uchar text_term;

static void expch_reset(void);

/* One character of the game's text, through the decoder text_init() chose:
 * the early packers' entries (earlytext.c) come out through it. */
void text_char(uchar c)
{
    expch(c);
}

/* Whether a C64 character draws something, or a space (expch_c64). */
static int c64_printable(uchar c)
{
    return (c & 0x7F) >= 0x20 && (c & 0x7F) < 0x60;
}

/* Whether the C64 line end 0x8D at addr - 1 only wraps a row: The Witch and
 * The Cup end each row of their text with one, in mid-sentence too, and
 * many others some. It does when the word after it would have reached the
 * row's last column, which these games leave empty, and the row does not
 * end a sentence, as the padding tracker in output.c takes a padded row.
 * `last` is the printable character before it but a space, or 0. */
static int c64_row_wrap(ushort addr, uchar last)
{
    int used = (xpos == 0 && !op_linefeeds()) ? 40 : xpos, word = 0;
    uchar c;

    if (ends_sentence(last) || last == 0)
	return 0;
    while ((c = 0xFF - zmem(addr++)) != text_term && c != ' '
	   && c != 0x0D && c != 0x8D)
	if (c64_printable(c))
	    word++;
    return word && !word_would_fit(word, 40 - used);
}

/* The text at addr, stored complemented, up to its terminator or the end
 * of memory. A database can point a text at memory the game never loaded:
 * WEST from Land of the Purple Sea's windy path goes to location 170 of
 * 107, whose pointer lands in empty C64 RAM. The C64 runner prints
 * whatever that RAM holds (nothing, in VICE); here it is zeros up to the
 * end of memory, where the text ends. */
static void print_text_at(ushort addr)
{
    uchar cch, last = 0;

    expch_reset();
    /* Each text starts in the plain colours: the CPC runner sets its pens,
     * and the Spectrum's calls the ROM's TEMPS (0x0D4D) at every way into
     * its text printer (Sub Sunk's 0x679A, 0x67A2 and 0x67A6, Eddie Smith's
     * 0x68EA, 0x68EF and 0x68F4), so a colour code lasts to its text's end:
     * Eddie Smith's exits are inverse, the "I can also see" after them not. */
    if (arch == ARCH_CPC || arch == ARCH_SPECTRUM)
	attr_reset();
    lance_start();
    while (addr < MEM_END)
    {
	if ((cch = 0xFF - zmem(addr++)) == text_term)
	    break;
	if (arch == ARCH_C64 && cch == 0x8D && c64_row_wrap(addr, last))
	{
	    /* The rest of the row, as padding: not op_pad_row(), which hides
	     * it from probe(), for this ends a row of words, not a frame's. */
	    while (xpos)
		opch32(' ');
	    continue;
	}
	if (runner.pack == PACK_KELER && (cch & 0x80))
	    keler_entry(cch & 0x7F);
	else if (runner.pack == PACK_FIRELANCE)
	    lance_code(cch, addr);
	else
	    expch(cch);
	if (c64_printable(cch) && (cch & 0x7F) != ' ')	/* 0xA0 is a blank */
	    last = cch;
    }
}

/* Text number item from a table of pointers to texts. Its columns are
 * counted from 0, as the games lay their texts out, but a text that goes on
 * from one already on the row keeps its leading space: the worn object's
 * " (worn)" after the object's name. */
void oneitem(ushort table, uchar item)
{
    op_text_from_column_0();
    print_text_at(zword(table + 2 * item));
}

/* A system message, as it is printed. Early Spectrum games have no table of
 * pointers to them: the runner has the address of each in its code, and
 * without that they follow each other from sysbase, each ending with 0x1F;
 * one past the end of memory is nothing, as print_text_at() has it.
 * sysmess() (screen.c) lays one with a picture in it out as the screen. */
void sysmess_text(uchar sysno)
{
    size_t addr = sysbase;

    if (dbver > DB_EARLY)
    {
	oneitem(sysbase, sysno);
	return;
    }
    if (runner.sys_sites
	&& (sysno < EARLY_SYSMESS || sysno == SYS_COUNTDOWN_END))
    {
	/* The countdown runner loads its "%." 15 bytes after message 19. */
	ushort site = sysno == SYS_COUNTDOWN_END
	    ? (ushort)(runner.sys_sites[SYS_COUNTDOWN_SCORE] + 15)
	    : runner.sys_sites[sysno];

	if (!site || (sysno == SYS_COUNTDOWN_END
		      && runner.clock != ZX_CLOCK_COUNTDOWN))
	    return;
	if (zmem(site) == 0x21)
	{
	    print_text_at(zword(site + 1));
	    return;
	}
    }
    for (; sysno; sysno--)
	while (addr < MEM_END && 0xFF - zmem((ushort)addr++) != 0x1F)
	    ;
    if (addr < MEM_END)
	print_text_at((ushort)addr);
}

/* Print the dictionary entry that code cch stands for. */
static void expdict(uchar cch)
{
    ushort d=dict;

    cch -= DICT_CODE - 1;
    while (cch)
	if (zmem(d++) > 0x7f) cch--;

    /* d=address of expansion text */

    while (zmem(d) < 0x80) expch(zmem(d++) & 0x7F);
    expch(zmem(d) & 0x7F);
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
 * and 0xDB-0xDF graphics (Yellow Peril's title box, Sub Sunk's pictures).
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
    else if (cch == 0x12) set_attr(cap.attr | ATTR_INVERSE);
    else if (cch == 0x92) set_attr(cap.attr & ~ATTR_INVERSE);
    else if (c64_printable(cch))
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
		set_attr((uchar)((cap.attr & ATTR_INVERSE) | i));
}

/* The CPC's symbols 0xA0-0xAF in Latin-1: ^ ´ ¨ £ © ¶ § ‘ ¼ ½ ¾ ± ÷ ¬ ¿ ¡.
 * Latin-1 has no opening quote, so 0xA7 is an apostrophe, which is what the
 * games close their quotes with: "‘The Nobody Inn'" (Danger! Adventurer at
 * Work!), "‘DANCES WITH BUNNY RABBITS'". */
static const uchar cpc_symbols[16] = {
    '^', 0xB4, 0xA8, 0xA3, 0xA9, 0xB6, 0xA7, '\'',
    0xBC, 0xBD, 0xBE, 0xB1, 0xF7, 0xAC, 0xBF, 0xA1
};

/* The CPC's text, as the runner's print routine (0x1981 in Lords of Magic)
 * takes it: 0x20 and up go to the screen as they are, 0x7F-0xFF being the
 * CPC's graphics and symbols, codes 0-4 set the pen (code - 1, so 0 is
 * pen 3), 5-8 the paper, and 9 swaps the two (TXT INVERSE).
 * 0x0D starts a new line, 0x14 clears the rest of the row and moves to the
 * next, which here pads the row with spaces as the C64's row ends are, for
 * The Big Sleaze breaks its lines by hand with it, in mid-sentence too, and
 * any other code below 0x20 moves the cursor left. A compressed game,
 * whose dictionary starts with the 0x80 that ends an empty entry, takes
 * codes above 164 as dictionary entries (The Big Sleaze's runner, 0x1742);
 * the others print them as graphics (Flook's title box). */
static void expch_cpc(uchar cch)
{
    if      (cch >= DICT_CODE && zmem(dict) == 0x80) expdict(cch);
    else if (cch >= 0xA0 && cch <= 0xAF) opch32((char)cpc_symbols[cch - 0xA0]);
    else if (cch >= 0x80) opgfx(cch);
    else if (cch == 0x7F) opch32('#');		/* a chequered block */
    else if (cch >= 0x20) opch32(cch);
    else if (cch <= 4)
	set_attr((uchar)((cap.attr & ~ATTR_INK) | ((cch + 3) & 3)));
    else if (cch <= 8)
	set_attr((uchar)((cap.attr & ~ATTR_PAPER) | (cch - 5) << 3));
    else if (cch == 9)
	set_attr(attr_make(attr_paper(cap.attr), attr_ink(cap.attr), 0, 0));
    else if (cch == 0x0D) opch32('\n');
    else if (cch == 0x14)
	op_pad_row();
    else opch32(8);
}

/* What the Spectrum's PRINT keeps between the characters of one text. */
static struct
{
    /* A colour code (INK to OVER) or TAB waiting for its value, which, as
     * the Spectrum's PRINT takes it, is the next character printed, from
     * the text or from a dictionary entry: The Big Sleaze's entry 0xFB is a
     * whole INK 3, and the "T" after it in a message is a letter. TAB takes
     * two, the column and one that is ignored. */
    uchar pend_code, pend_left, pend_value;

    /* Whether the last character printed was a space: the ROM then gives
     * a keyword no space of its own before it (FLAGS bit 0). */
    uchar spaced;

    /* Which of INK (1) and PAPER (2) the text being printed has set
     * itself. */
    uchar colours_set;

    /* Whether an unseen keyword has begun a run of filler. */
    uchar filling;
} zx;

static void expch_reset(void)
{
    memset(&zx, 0, sizeof zx);
}

/* Whether the Spectrum would print in an ink the colour of the paper, so that
 * nothing shows: Don't Panic and The Gates of Garralon fill out rows with
 * SCREEN$ and CHR$ 6 that can't be seen. A colour the text hasn't set itself
 * is the one the database gives the runner to start with (screen_colours):
 * the snapshot's own copy can't be read from most tapes, and outside a
 * captured description cap.attr is left over from earlier text. */
static int unseen(void)
{
    uchar ink = attr_ink(screen_colours), paper = attr_paper(screen_colours);

    if (!zx.colours_set || (zx.colours_set != 3 && ink == paper))
	return 0;
    if (zx.colours_set & 1)
	ink = attr_ink(cap.attr);
    if (zx.colours_set & 2)
	paper = attr_paper(cap.attr);
    return ink == paper;
}

/* Whether a Spectrum game's text is compressed: a later database whose
 * dictionary starts with the 0x80 that ends an empty entry. */
static int has_dictionary(void)
{
    return dbver > DB_EARLY && zmem(dict) == 0x80;
}

/* A character the Spectrum's ROM prints, in the game's font; an unseen one
 * other than a graphic prints as a blank. */
static void zx_char(uchar cch)
{
    uchar letter = font_letter(cch);

    if (letter)
	opch32(zx.filling && unseen() ? ' ' : (char)letter);	/* an accented letter */
    else if (font_glyph(cch))
	opgfx((uchar)font_glyph(cch));	/* a graphic in the game's font */
    else
	opch32(zx.filling && unseen() ? ' ' : cch);
    zx.spaced = cch == ' ';
}

/* The BASIC keywords, codes DICT_CODE on, which the runner of an uncompressed
 * game leaves to the ROM to print (Murder Hunt's, $6907): its TO, IN and AT
 * stand for the words. The spaces around one are those of the ROM's
 * PO-TABLE ($0C10). */
static void zx_keyword(uchar cch)
{
    static const char *const keyword[256 - DICT_CODE] = {
	"RND", "INKEY$", "PI", "FN", "POINT", "SCREEN$", "ATTR", "AT", "TAB",
	"VAL$", "CODE", "VAL", "LEN", "SIN", "COS", "TAN", "ASN", "ACS",
	"ATN", "LN", "EXP", "INT", "SQR", "SGN", "ABS", "PEEK", "IN", "USR",
	"STR$", "CHR$", "NOT", "BIN", "OR", "AND", "<=", ">=", "<>", "LINE",
	"THEN", "TO", "STEP", "DEF FN", "CAT", "FORMAT", "MOVE", "ERASE",
	"OPEN #", "CLOSE #", "MERGE", "VERIFY", "BEEP", "CIRCLE", "INK",
	"PAPER", "FLASH", "BRIGHT", "INVERSE", "OVER", "OUT", "LPRINT",
	"LLIST", "STOP", "READ", "DATA", "RESTORE", "NEW", "BORDER",
	"CONTINUE", "DIM", "REM", "FOR", "GO TO", "GO SUB", "INPUT", "LOAD",
	"LIST", "LET", "PAUSE", "NEXT", "POKE", "PRINT", "PLOT", "RUN",
	"SAVE", "RANDOMIZE", "IF", "CLS", "DRAW", "CLEAR", "RETURN", "COPY"
    };
    int n = cch - DICT_CODE;
    const char *p = keyword[n];
    char last = 0;

    if (unseen())
	zx.filling = 1;
    if (n >= 32 && *p >= 'A' && !zx.spaced)
	zx_char(' ');
    while (*p)
	zx_char((uchar)(last = *p++));
    if (n >= 3 && (last == '$' || last >= 'A'))
	zx_char(' ');
}

/* The value cch of the colour code or TAB waiting for one. */
static void zx_pending(uchar cch)
{
    ushort tbsp;

    if (zx.pend_code != ZX_TAB)
    {
	opattr(zx.pend_code, cch);	/* stored complemented, as text is */
	if (cch < 8 && zx.pend_code <= ZX_PAPER)
	    zx.colours_set |= zx.pend_code == ZX_INK ? 1 : 2;
    }
    else if (zx.pend_left == 2)
	zx.pend_value = cch;
    else
    {
	tbsp = zx.pend_value & 0x1F;
	if (xpos > tbsp) opch32('\n');
	for (;tbsp>0;tbsp--) opch32(' ');
	zx.spaced = 1;
    }
    zx.pend_left--;
}

static void expch_spectrum(uchar cch)
{
    int n;

    /* The runner expands a dictionary entry before the ROM prints any of
     * it, so a code's value can be an entry's first character: The Prince
     * of Tyndal's "You" is BRIGHT 1, INK, then the entry 6 "You". */
    if (zx.pend_left && cch >= DICT_CODE && has_dictionary())
    {
	expdict(cch);
	return;
    }
    if (zx.pend_left)
    {
	zx_pending(cch);
	return;
    }
    if (cch >= DICT_CODE)
    {
	if (has_dictionary())
	    expdict(cch);
	else
	    zx_keyword(cch);
	return;
    }
    if (cch > 31)
	zx.spaced = cch == ' ';
    if      (cch == 96 && !koi7) opch32((char)0xA3);	/* the pound sign */
    else if ((cch > 31) && (cch < 127)) zx_char(cch);
    else if (cch == 127) opch32((char)0xA9);	/* its copyright sign */
    else if (cch > 127)  opgfx(cch);	/* block graphics and UDGs */
    else if (cch == ZX_COMMA)
    {
	/* PRINT's comma: on to the next half of the row. The spaces are
	 * counted first, as each one printed moves xpos. */
	for (n = 16 - xpos % 16; n > 0; n--)
	    opch32(' ');
	zx.spaced = 1;
    }
    else if (cch == ZX_LEFT) opch32(8);
    else if (cch == ZX_ENTER) opch32('\n');
    else if (cch == ZX_TAB)
    {
	zx.pend_code = cch;	/* TAB: its column next */
	zx.pend_left = 2;
    }
    else if (cch >= ZX_INK && cch <= ZX_OVER)
    {
	zx.pend_code = cch;	/* INK, PAPER, FLASH, BRIGHT, INVERSE, OVER */
	zx.pend_left = 1;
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
