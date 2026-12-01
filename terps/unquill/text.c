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


/* The text at addr, stored complemented, up to its terminator: 0x1F on the
 * Spectrum, 0 on the CPC and C64. */
static void print_text_at(ushort addr)
{
    uchar term = arch == ARCH_SPECTRUM ? 0x1F : 0;
    uchar cch;

    expch_reset();
    while ((cch = 0xFF - zmem(addr++)) != term)
	expch(cch, &addr);
}

/* Text number item from a table of pointers to texts. */
void oneitem(ushort table, uchar item)
{
    xpos = 0;
    print_text_at(zword(table + 2 * item));
}

/* A system message. Early Spectrum games have no table of pointers to them:
 * they follow each other from sysbase. */
void sysmess(uchar sysno)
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


static void expdict(uchar cch, ushort *n)
{
	ushort d=dict;

 	if (dbver > 0) /* Early games aren't compressed & have no dictionary */
	{
		cch -= 164;
		while (cch)
       		if (zmem(d++) > 0x7f) cch--;

      /* d=address of expansion text */

		while (zmem(d) < 0x80) expch (zmem(d++) & 0x7F,n);
	        expch (zmem(d) & 0x7F,n);
	}
}



void expch_c64(uchar cch, ushort *n)
{
    (void)n;	/* no dictionary: the signature is expch's */
    if (cch >= 'A' && cch <= 'Z') cch = tolower(cch);
    cch &= 0x7F;
    
    if ((cch > 31) && (cch < 127)) opch32(cch);
    else if (cch > 126)  opch32('?');
    else if (cch == 8)   opch32(8);
    else if (cch == 0x0D) opch32('\n');
    else if (cch == 127) { glk_put_string("(c)"); ++xpos; }
}



void expch_cpc(uchar cch, ushort *n)
{
    (void)n;	/* no dictionary: the signature is expch's */
    if      ((cch > 31) && (cch < 127)) opch32(cch);
    /*	else if (cch > 164)  expdict(cch, n); */
    else if (cch == 127) { glk_put_string("(c)"); ++xpos; }
    else if (cch > 126)  opch32('?');
    else if (cch == 9)   return;
    else if (cch == 0x0D) opch32('\n');
    else if (cch == 0x14) opch32('\n');
    else if (cch < 31)    opch32('?');
}



/* A colour code (INK to OVER) or TAB waiting for its value, which, as the
 * Spectrum's PRINT takes it, is the next character printed, from the text or
 * from a dictionary entry: The Big Sleaze's entry 0xFB is a whole INK 3, and
 * the "T" after it in a message is a letter. TAB takes two, the column and
 * one that is ignored. */
static uchar pend_code = 0, pend_left = 0, pend_value = 0;

void expch_reset(void)
{
    pend_code = pend_left = 0;
}

void expch(uchar cch, ushort *n)
{
    ushort tbsp;
    
    if (pend_left && arch == ARCH_SPECTRUM)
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
    if (arch == ARCH_CPC)
    {
	expch_cpc(cch, n);
	return;
    }
    if (arch == ARCH_C64)
    {
	expch_c64(cch, n);
	return;
    }
    
    if      (cch == 96)  opch32((char)0xA3);	/* the Spectrum's pound sign */
    else if ((cch > 31) && (cch < 127) && font_glyph(cch))
	opgfx((uchar)font_glyph(cch));	/* a graphic in the game's font */
    else if ((cch > 31) && (cch < 127)) opch32(cch);
    else if (cch > 164)  expdict(cch, n);
    else if (cch == 127) opch32((char)0xA9);	/* its copyright sign */
    else if (cch > 127)  opgfx(cch);	/* block graphics and UDGs */
    else if (cch == 6)
    {
	for (opch32(' ');(xpos%16);opch32(' '));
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
