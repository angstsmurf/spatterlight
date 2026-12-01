/* output.c: printing a character (opch32, opgfx), the padding tracker
 * that turns a row padded with spaces into a line end, and probing what
 * a text would print.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include "unquill.h"
#include "display.h"

/* What opch32() last printed: a space, and how many line feeds in a row. */
int op_space = 0;
int op_linefeed = 0;

/* While probing, opch32() and opgfx() print nothing and only note whether a
 * letter went by, and whether two graphics characters came one after the
 * other. */
static int probing = 0;
static int probe_letters = 0;
int probe_glyph_run = 0;
static int probe_last_glyph = 0;

/* Run `print` on `n` printing nothing, with the output state as it was
 * afterwards, to see what it would print. */
void probe(void (*print)(uchar), uchar n)
{
    int x = xpos, space = op_space, linefeed = op_linefeed;
    uchar attr = cap_attr;

    probing = 1;
    probe_letters = 0;
    probe_glyph_run = 0;
    probe_last_glyph = 0;
    print(n);
    probing = 0;
    xpos = x;
    op_space = space;
    op_linefeed = linefeed;
    cap_attr = attr;
}

/* Whether system message `n` has any letters. The Boggit's "press any key"
 * is cyan spaces and a flashing block graphic in the last column: a cursor
 * the Spectrum wiped when the key came, which here would stay in the story
 * as a stray block. Like Quengle, such a marker is left out; one with words
 * is printed. Only the Spectrum's text is probed (the CPC's prints its
 * copyright sign directly), elsewhere this says yes. */
int sysmess_has_letters(uchar n)
{
    if (arch != ARCH_SPECTRUM)
	return 1;
    probe(sysmess, n);
    return probe_letters;
}

/* --- Lines a description ends with spaces ------------------------------ *
 * A game may lay its text out by hand, padding a line out to the screen's
 * edge with spaces where it wants the next to start on a line of its own.
 * Blizzard Pass on the C64 lays out its introduction this way, and puts each
 * location's exits on a line of their own. While a description is captured,
 * such a row is noted, and the space it folds into in capbuf becomes a line
 * end once the next row's first word is known: when the row ends a sentence,
 * or when that word and a space would have fitted in the padding with a
 * column to spare. Padding that only keeps a word whole leaves no room for
 * the next one, and a short word that only just fits is often a miscount:
 * The Big Sleaze's "a door led out" is padded with three spaces before "to
 * Velma's desk". It takes three spaces or more: two are often only those
 * after a full stop. A row of nothing but spaces between text leaves a blank
 * line. */

static int pad_row_spaces = 0;	/* the current row's trailing spaces */
static int pad_row_text = 0;	/* whether it has anything else */
static char pad_row_last = 0;	/* its last character but a space */
static long pad_at = -1;	/* the space in capbuf the noted row folded into */
static int pad_spaces = 0;	/* that row's padding */
static int pad_blank = 0;	/* a row of spaces after it */
static char pad_last = 0;	/* that row's last character but a space */
static int pad_word = 0;	/* the next word's length so far */

void pad_reset(void)
{
    pad_row_spaces = pad_row_text = 0;
    pad_at = -1;
}

/* The word after a noted row is known: end the line there, or not. */
static void pad_resolve(void)
{
    size_t at = (size_t)pad_at;

    pad_at = -1;
    if (at >= caplen || capbuf[at] != ' ')
	return;
    if (!pad_blank && pad_word + 2 > pad_spaces
	&& pad_last != '.' && pad_last != '!' && pad_last != '?')
	return;
    capbuf[at] = '\n';
    if (pad_blank)
    {
	cap_putc('\n');	/* grow capbuf by one, and open a gap at `at` */
	memmove(capbuf + at + 1, capbuf + at, caplen - 1 - at);
    }
}

/* A character reached capbuf's row at column `col`; `wrapped` if it filled
 * the row. */
static void pad_track(char ch, int col, int wrapped)
{
    if (!status_capture || ch == 8)
	return;
    if (ch == '\n')
    {
	pad_reset();		/* a line feed ends the line anyway */
	return;
    }
    if (col == 0)
	pad_row_spaces = pad_row_text = 0;
    if (pad_at >= 0)
    {
	if (ch != ' ')
	    pad_word++;
	else if (pad_word)
	    pad_resolve();
    }
    if (ch == ' ')
	pad_row_spaces++;
    else
    {
	pad_row_spaces = 0;
	pad_row_text = 1;
	pad_row_last = ch;
    }
    if (!wrapped)
	return;
    if (!pad_row_text)
    {
	if (pad_at >= 0)
	    pad_blank = 1;
	else if (caplen && capbuf[caplen - 1] == ' ')
	{
	    pad_at = (long)caplen - 1;
	    pad_blank = 1;
	    pad_word = 0;
	}
    }
    else if (pad_row_spaces >= 3 && caplen && capbuf[caplen - 1] == ' ')
    {
	pad_at = (long)caplen - 1;
	pad_spaces = pad_row_spaces;
	pad_last = pad_row_last;
	pad_blank = 0;
	pad_word = 0;
    }
    pad_row_spaces = pad_row_text = 0;
}

/* Output a character of the game's text. The text is reflowed: repeated
 * spaces and line feeds are dropped, as is a space at the start of a line, but
 * xpos still counts the screen's columns, so that a line the Spectrum wrapped
 * ends in a space and the padding tracker sees each row. */
void opch32(char ch)
{
#if 0 // original 32/40 column screen exact replica output
    glk_put_char(ch);
    if (ch == '\n') xpos = 0;
    else if (ch == 8) xpos--;
    else if (arch == ARCH_SPECTRUM && xpos == 31) opch32('\n');
    else if (arch != ARCH_SPECTRUM && xpos == 39) opch32('\n');
    else xpos++;
    
#else // reformatted ...
    
    int space = op_space;
    int linefeed = op_linefeed;
    int col = xpos;

    if (probing)
    {
	if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z'))
	    probe_letters = 1;
	probe_last_glyph = 0;
	return;
    }
    if (status_capture)
	raw_putc(ch);
    
    /* inhibit multiple spaces and linefeeds and spaces at the beginning of a line */
    if (!(space && ch == ' ') && !(linefeed && ch == '\n') && !(xpos == 0 && ch == ' '))
	put_ch(ch);
    
    /* count spaces */
    if (ch == ' ')
	space = 1;
    else
	space = 0;
    
    if (ch == '\n')
    {
	if (linefeed == 0)
	    put_ch('\n'); // an extra paragraph breaking space
	if (linefeed == 5)
	    put_ch('\n'); // a clear screen really ... just add some more space
	linefeed ++;
	xpos = 0;
    }
     
    else if (ch == 8)
    {
	xpos--;
    }
    
    /* autowrap ... in the original output  */
    else if ((arch == ARCH_SPECTRUM && xpos == 31) ||
	     (arch != ARCH_SPECTRUM && xpos == 39))
    {
	/* ended line directly after a word, so we need an extra space */
	if (!space)
	    put_ch(' ');
	xpos = 0;
	pad_track(ch, col, 1);
	col = -1;
    }
    
    else
    {
	linefeed = 0;
	xpos++;
    }
    if (col >= 0)
	pad_track(ch, col, 0);
    op_space = space;
    op_linefeed = linefeed;
    
#endif
}

/* Output a Spectrum graphics character: one of the ROM's block graphics
 * (128-143) or a user-defined graphic (144-164), drawn inline as a picture of
 * its 8x8 glyph where pictures can go, else a '?'. It takes a column as any
 * character does. */
void opgfx(uchar ch)
{
    if (probing)
    {
	if (glyph_drawable(ch))
	{
	    if (probe_last_glyph)
		probe_glyph_run = 1;
	    probe_last_glyph = 1;
	}
	return;
    }
    if (status_capture && glyph_drawable(ch))
    {
	cap_putc(CAP_GLYPH);
	cap_putc((char)ch);
	raw_putc(CAP_GLYPH);
	raw_putc((char)ch);
	cap_glyphs = 1;
    }
    else if (status_capture || !draw_glyph(ch))
    {
	opch32('?');
	return;
    }
    op_space = 0;
    op_linefeed = 0;
    if (xpos == 31)
    {
	put_ch(' ');	/* the line wraps here, as opch32() does it */
	xpos = 0;
    }
    else
	xpos++;
}
