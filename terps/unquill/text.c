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

/* Two early Spectrum games compress their text, each with a print routine
 * of its own in place of the runner's loop at 0x67B5. In both a byte with
 * bit 7 set is an entry of a dictionary, number code & 0x7F, stored plain
 * after that routine. */
enum { PACK_NONE, PACK_KELER, PACK_FIRELANCE };
static char early_pack;
static ushort early_dict;
char runner_wraps;		/* Firelance's does not split words */

/* Where an early Spectrum runner loads the address of each system message,
 * with LD HL,addr, or 0 if this one does not. */
#define EARLY_SYSMESS 29
static const ushort early_sys_site[EARLY_SYSMESS] = {
    0x6272, 0x62AE, 0x631D, 0x6324, 0x632B, 0x6332, 0x6354, 0x63C4,
    0x63CE, 0x64EC, 0x6520, 0x6536, 0x653F, 0x6553, 0x6562, 0x6578,
    0x6581, 0x65D5, 0x65E8, 0x6603, 0x6636, 0x663F, 0x6644, 0x664D,
    0x6656, 0x6681, 0x6693, 0x683E, 0x68D3
};
/* Die Strumpfovi's runner, which draws pictures and lists what is carried
 * in a panel of its own, is the same code moved about, less the messages
 * of the inventory, QUIT, the turns, PAUSE and wearing. Its "I'm not
 * wearing it", "my hands are full" and "I'm already wearing it" sites load
 * addresses its pictures have since taken over. Those are 0: none. */
static const ushort strumpf_sys_site[EARLY_SYSMESS] = {
    0x621D, 0x62E4, 0x634C, 0x6353, 0x635A, 0x6361, 0x6382, 0x63F1,
    0x63FB, 0,      0,      0,      0,      0x6588, 0,      0x65A2,
    0,      0,      0,      0x6616, 0,      0,      0x6668, 0x6671,
    0x667A, 0x66A5, 0,      0x6870, 0
};
static const ushort *early_sys_sites;

static int runner_has(ushort addr, const uchar *code, size_t len)
{
    while (len--)
	if (zmem(addr++) != *code++)
	    return 0;
    return 1;
}

void early_text_init(void)
{
    /* Fortress of Keler: LD A,(HL); CPL; CP 0x1F; JR Z; INC HL; JP 0x6D84,
     * and there PUSH HL; BIT 7,A; JR Z; AND 0x7F; LD HL,dictionary. */
    static const uchar keler[] = {
	0x7E, 0x2F, 0xFE, 0x1F, 0x28, 0x04, 0x23, 0xC3, 0x84, 0x6D };
    static const uchar keler_dict[] = {
	0xE5, 0xCB, 0x7F, 0x28, 0x1A, 0xE6, 0x7F, 0x21 };
    /* Firelance: PUSH BC; PUSH DE; CALL 0x6D29; POP DE; POP BC, and at
     * 0x6D3B PUSH HL; LD A,(HL); CPL; BIT 7,A; JR Z; LD DE,dictionary. */
    static const uchar lance[] = {
	0xC5, 0xD5, 0xCD, 0x29, 0x6D, 0xD1, 0xC1 };
    static const uchar lance_dict[] = {
	0xE5, 0x7E, 0x2F, 0xCB, 0x7F, 0x28, 0x44, 0x11 };

    if (runner_has(0x67B5, keler, sizeof keler)
	&& runner_has(0x6D84, keler_dict, sizeof keler_dict))
    {
	early_pack = PACK_KELER;
	early_dict = zword(0x6D84 + sizeof keler_dict);
    }
    else if (runner_has(0x67B5, lance, sizeof lance)
	&& runner_has(0x6D3B, lance_dict, sizeof lance_dict))
    {
	early_pack = PACK_FIRELANCE;
	runner_wraps = 1;
	early_dict = zword(0x6D3B + sizeof lance_dict);
    }
    early_sys_sites = NULL;
    if (zmem(early_sys_site[0]) == 0x21
	&& zword(early_sys_site[0] + 1) == sysbase)
	early_sys_sites = early_sys_site;
    else if (zmem(strumpf_sys_site[0]) == 0x21
	&& zword(strumpf_sys_site[0] + 1) == sysbase)
	early_sys_sites = strumpf_sys_site;
}

/* Fortress of Keler's entries end in a 0. */
static void keler_entry(uchar n)
{
    ushort d = early_dict;
    uchar c;

    while (n--)
	while (zmem(d++))
	    ;
    while ((c = zmem(d++)) != 0)
	expch(c);
}

/* Firelance's entries have bit 7 set on their last character. Its routine
 * toggles the case of the first letter of a text and of each sentence. */
static uchar lance_capital;

static void lance_char(uchar c)
{
    uchar lower = c | 0x20;

    if (lower >= 'a' && lower <= 'z')
    {
	c ^= lance_capital;
	lance_capital = 0;
    }
    expch(c);
    if (c == '.' || c == '!' || c == '?')
	lance_capital = 0x20;
}

static void lance_entry(uchar n)
{
    ushort d = early_dict;

    while (n--)
	while (!(zmem(d++) & 0x80))
	    ;
    do
	lance_char(zmem(d) & 0x7F);
    while (!(zmem(d++) & 0x80));
}

/* The character cch of a Firelance text, the next one being at addr. A space
 * follows an entry below 0xCE unless punctuation does; a dash with a space
 * after it counts as a word, and gets one. */
static void lance_code(uchar cch, ushort addr)
{
    uchar next;

    if (!(cch & 0x80))
    {
	lance_char(cch);
	return;
    }
    lance_entry(cch & 0x7F);
    if (cch >= 0xCE)
	return;
    next = 0xFF - zmem(addr);
    if (next == 0 || !strchr("\"'),;:-!.?", next)
	|| (next == '-' && (uchar)(0xFF - zmem(addr + 1)) == ' '))
	lance_char(' ');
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
    if (arch == ARCH_CPC)
	set_attr(plain_attr());	/* each text starts in the plain colours */
    lance_capital = 0x20;
    while (arch == ARCH_SPECTRUM || addr < mem_base + mem_size)
    {
	if ((cch = 0xFF - zmem(addr++)) == text_term)
	    break;
	if (arch == ARCH_C64 && cch == 0x8D && c64_row_wrap(addr, last))
	{
	    while (xpos)
		opch32(' ');	/* the rest of the row, as padding */
	    continue;
	}
	if (early_pack == PACK_KELER && (cch & 0x80))
	    keler_entry(cch & 0x7F);
	else if (early_pack == PACK_FIRELANCE)
	    lance_code(cch, addr);
	else
	    expch(cch);
	if ((cch & 0x7F) > 0x20 && (cch & 0x7F) < 0x60)
	    last = cch;
    }
}

/* Text number item from a table of pointers to texts. Its columns are
 * counted from 0, as the games lay their texts out, but a text that goes on
 * from one already on the row keeps its leading space: the worn object's
 * " (worn)" after the object's name. */
void oneitem(ushort table, uchar item)
{
    op_keep_space = xpos != 0;
    xpos = 0;
    print_text_at(zword(table + 2 * item));
}

/* A system message, as it is printed. Early Spectrum games have no table of
 * pointers to them: the runner has the address of each in its code, and
 * without that they follow each other from sysbase. sysmess() (screen.c)
 * lays one with a picture in it out as the screen. */
void sysmess_text(uchar sysno)
{
    ushort addr = sysbase;

    if (dbver > 0)
    {
	oneitem(sysbase, sysno);
	return;
    }
    if (early_sys_sites && sysno < EARLY_SYSMESS)
    {
	ushort site = early_sys_sites[sysno];

	if (!site)
	    return;
	if (zmem(site) == 0x21)
	{
	    print_text_at(zword(site + 1));
	    return;
	}
    }
    while (sysno--)
	while (0xFF - zmem(addr++) != 0x1F)
	    ;
    print_text_at(addr);
}


void clrscr(void)
{
    screen_flush();	/* shown, if only until it is cleared */
    glk_window_clear(mainwin);
}


static void expdict(uchar cch)
{
    ushort d=dict;

    cch -= 164;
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
 * pen 3), 5-8 the paper, and 9 swaps the two (TXT INVERSE).
 * 0x0D starts a new line, 0x14 clears the rest of the row and moves to the
 * next, which here pads the row with spaces as the C64's row ends are, for
 * The Big Sleaze breaks its lines by hand with it, in mid-sentence too, and
 * any other code below 0x20 moves the cursor left. A compressed game,
 * whose dictionary starts with the 0x80 that ends an empty entry, takes
 * codes above 164 as dictionary entries (The Big Sleaze's runner, 0x1742);
 * the others print them as graphics (Flook's title box). */
/* The CPC's symbols 0xA0-0xAF in Latin-1: ^ ´ ¨ £ © ¶ § ‘ ¼ ½ ¾ ± ÷ ¬ ¿ ¡.
 * Latin-1 has no opening quote, so 0xA7 is an apostrophe, which is what the
 * games close their quotes with: "‘The Nobody Inn'" (Danger! Adventurer at
 * Work!), "‘DANCES WITH BUNNY RABBITS'". */
static const uchar cpc_symbols[16] = {
    '^', 0xB4, 0xA8, 0xA3, 0xA9, 0xB6, 0xA7, '\'',
    0xBC, 0xBD, 0xBE, 0xB1, 0xF7, 0xAC, 0xBF, 0xA1
};

static void expch_cpc(uchar cch)
{
    if      (cch > 164 && zmem(dict) == 0x80) expdict(cch);
    else if (cch >= 0xA0 && cch <= 0xAF) opch32((char)cpc_symbols[cch - 0xA0]);
    else if (cch >= 0x80) opgfx(cch);
    else if (cch == 0x7F) opch32('#');		/* a chequered block */
    else if (cch >= 0x20) opch32(cch);
    else if (cch <= 4)
	set_attr((uchar)((cap.attr & ~0x07) | ((cch + 3) & 3)));
    else if (cch <= 8)
	set_attr((uchar)((cap.attr & ~0x38) | (cch - 5) << 3));
    else if (cch == 9)
	set_attr((uchar)((cap.attr & 7) << 3 | (cap.attr >> 3 & 7)));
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

/* Whether the last character printed was a space: the ROM then gives a
 * keyword no space of its own before it (FLAGS bit 0). */
static uchar spaced = 0;

/* Which of INK (1) and PAPER (2) the text being printed has set itself. */
static uchar colours_set = 0;

/* Whether an unseen keyword has begun a run of filler. */
static uchar filling = 0;

static void expch_reset(void)
{
    pend_code = pend_left = 0;
    spaced = 0;
    colours_set = filling = 0;
}

/* Whether the Spectrum would print in an ink the colour of the paper, so that
 * nothing shows: Don't Panic and The Gates of Garralon fill out rows with
 * SCREEN$ and CHR$ 6 that can't be seen. A colour the text hasn't set itself
 * is the one the database gives the runner to start with (screen_colours):
 * the snapshot's own copy can't be read from most tapes, and outside a
 * captured description cap.attr is left over from earlier text. */
static int unseen(void)
{
    uchar ink = screen_colours & 7, paper = screen_colours >> 3 & 7;

    if (!colours_set || (colours_set != 3 && ink == paper))
	return 0;
    if (colours_set & 1)
	ink = cap.attr & 7;
    if (colours_set & 2)
	paper = cap.attr >> 3 & 7;
    return ink == paper;
}

/* Whether a Spectrum game's text is compressed: a later database whose
 * dictionary starts with the 0x80 that ends an empty entry. */
static int has_dictionary(void)
{
    return dbver > 0 && zmem(dict) == 0x80;
}

/* A character the Spectrum's ROM prints, in the game's font; an unseen one
 * other than a graphic prints as a blank. */
static void zx_char(uchar cch)
{
    uchar letter = font_letter(cch);

    if (letter)
	opch32(filling && unseen() ? ' ' : (char)letter);	/* an accented letter */
    else if (font_glyph(cch))
	opgfx((uchar)font_glyph(cch));	/* a graphic in the game's font */
    else
	opch32(filling && unseen() ? ' ' : cch);
    spaced = cch == ' ';
}

/* The BASIC keywords, codes 0xA5 on, which the runner of an uncompressed
 * game leaves to the ROM to print (Murder Hunt's, $6907): its TO, IN and AT
 * stand for the words. The spaces around one are those of the ROM's
 * PO-TABLE ($0C10). */
static void zx_keyword(uchar cch)
{
    static const char *const keyword[256 - 0xA5] = {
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
    int n = cch - 0xA5;
    const char *p = keyword[n];
    char last = 0;

    if (unseen())
	filling = 1;
    if (n >= 32 && *p >= 'A' && !spaced)
	zx_char(' ');
    while (*p)
	zx_char((uchar)(last = *p++));
    if (n >= 3 && (last == '$' || last >= 'A'))
	zx_char(' ');
}

static void expch_spectrum(uchar cch)
{
    ushort tbsp;
    int n;

    /* The runner expands a dictionary entry before the ROM prints any of
     * it, so a code's value can be an entry's first character: The Prince
     * of Tyndal's "You" is BRIGHT 1, INK, then the entry 6 "You". */
    if (pend_left && cch > 164 && has_dictionary())
    {
	expdict(cch);
	return;
    }
    if (pend_left)
    {
	if (pend_code != 0x17)
	{
	    opattr(pend_code, cch);	/* stored complemented, as text is */
	    if (cch < 8 && pend_code <= 0x11)
		colours_set |= pend_code == 0x10 ? 1 : 2;
	}
	else if (pend_left == 2)
	    pend_value = cch;
	else
	{
	    tbsp = pend_value & 0x1F;
	    if (xpos > tbsp) opch32('\n');
	    for (;tbsp>0;tbsp--) opch32(' ');
	    spaced = 1;
	}
	pend_left--;
	return;
    }
    if (cch > 164)
    {
	if (has_dictionary())
	    expdict(cch);
	else
	    zx_keyword(cch);
	return;
    }
    if (cch > 31)
	spaced = cch == ' ';
    if      (cch == 96 && !koi7) opch32((char)0xA3);	/* the pound sign */
    else if ((cch > 31) && (cch < 127)) zx_char(cch);
    else if (cch == 127) opch32((char)0xA9);	/* its copyright sign */
    else if (cch > 127)  opgfx(cch);	/* block graphics and UDGs */
    else if (cch == 6)
    {
	/* PRINT's comma: on to the next half of the row. The spaces are
	 * counted first, as opch32() leaves xpos alone while a message is
	 * only being measured (probe()). */
	for (n = 16 - xpos % 16; n > 0; n--)
	    opch32(' ');
	spaced = 1;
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
