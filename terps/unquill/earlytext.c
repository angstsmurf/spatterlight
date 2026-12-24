/* earlytext.c: the text packers of two early games' own runners, whose
 * texts are letters and the numbers of entries in a dictionary of words
 * (runner.dict): Fortress of Keler's and Firelance's.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <string.h>

#include "unquill.h"
#include "chars.h"
#include "earlytext.h"
#include "runner.h"
#include "text.h"

/* Fortress of Keler's entries end in a 0. */
void keler_entry(uchar n)
{
    ushort d = runner.dict;
    uchar c;

    while (n--)
	while (zmem(d++))
	    ;
    while ((c = zmem(d++)) != 0)
	text_char(c);
}

/* Firelance's routine toggles the case of the first letter of a text and
 * of each sentence. */
static uchar lance_capital;

void lance_start(void)
{
    lance_capital = 0x20;
}

static void lance_char(uchar c)
{
    if (is_letter((char)c))
    {
	c ^= lance_capital;
	lance_capital = 0;
    }
    text_char(c);
    if (c == '.' || c == '!' || c == '?')
	lance_capital = 0x20;
}

/* Firelance's dictionary entry n: its entries have bit 7 set on their last
 * character. */
static void lance_entry(uchar n)
{
    ushort d = runner.dict;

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
void lance_code(uchar cch, ushort addr)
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
