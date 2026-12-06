/* probe.c: running a text without printing it, to see what it would
 * print: whether it has letters, graphics characters one after another,
 * and rows set in as a page. opch32() and opgfx() hand each character
 * here while probe() runs; learn_words() (words.c) probes every text of
 * the game to learn its words.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include "unquill.h"
#include "display.h"

/* While probing, opch32() and opgfx() print nothing and only note whether a
 * letter went by, and whether two graphics characters came one after the
 * other. */
static int probing = 0;
static int probe_letters = 0;
int probe_glyph_run = 0;
static int probe_last_glyph = 0;
int probe_set_in = 0;		/* its rows are set in (rows_set_in) */
static int probe_rows = 0;	/* rows of text */
static int probe_set_rows = 0;	/* those set in from both sides */
static int probe_chars = 0;	/* the columns from each row's first character to its last */
static int probe_row_lead = 0;	/* the row's spaces before its text */
static int probe_row_end = 0;	/* the column after its last character */

/* Whether a text of `text` rows, `set` of them set in from both sides (two
 * spaces or more before the text, which ends two columns or more before the
 * edge), is laid out as a page: two such rows or more, half the rows at
 * least, and the rows short, two thirds of the screen's columns on average
 * (`chars` in all). A paragraph centred row by row has long rows, and reads
 * better as running text (The Hollow's instructions). */
int rows_set_in(int text, int set, int chars)
{
    return set >= 2 && set * 2 >= text && chars * 3 <= text * SCREEN_COLS * 2;
}

/* A character at column `col` of the text probed, a line feed, or one that
 * takes a column: the rows are counted for rows_set_in(). */
static void probe_row(char ch, int col)
{
    if (ch != '\n' && ch != ' ')
    {
	if (!probe_row_end)
	    probe_row_lead = col;
	probe_row_end = col + 1;
    }
    if (ch == '\n' || col == SCREEN_COLS - 1)
    {
	if (probe_row_end)
	{
	    probe_rows++;
	    probe_chars += probe_row_end - probe_row_lead;
	    if (probe_row_lead >= 2 && probe_row_end <= SCREEN_COLS - 2)
		probe_set_rows++;
	}
	probe_row_end = probe_row_lead = 0;
    }
}

/* Run `print` on `n` printing nothing, with the output state as it was
 * afterwards, to see what it would print. */
void probe(void (*print)(uchar), uchar n)
{
    int x = xpos, space = op_space, linefeed = op_linefeed;
    int keep = op_keep_space;
    uchar attr = cap.attr;

    probing = 1;
    probe_letters = 0;
    probe_glyph_run = 0;
    probe_last_glyph = 0;
    probe_rows = probe_set_rows = probe_chars = 0;
    probe_row_end = probe_row_lead = 0;
    print(n);
    probe_row('\n', xpos);	/* its last row */
    probe_set_in = rows_set_in(probe_rows, probe_set_rows, probe_chars);
    probing = 0;
    xpos = x;
    op_space = space;
    op_linefeed = linefeed;
    op_keep_space = keep;
    cap.attr = attr;
}

/* Whether system message `n` has any letters. The Boggit's "press any key"
 * is cyan spaces and a flashing block graphic in the last column: a cursor
 * the Spectrum wiped when the key came, which here would stay in the story
 * as a stray block. Like Quengle, such a marker is left out; one with words
 * is printed. Only the Spectrum's text is probed: elsewhere this says
 * yes. */
int sysmess_has_letters(uchar n)
{
    if (arch != ARCH_SPECTRUM)
	return 1;
    probe(sysmess_text, n);
    return probe_letters;
}

/* A character opch32() was given: while probing, its columns are counted,
 * to know where the rows end, and it is not printed. Returns whether it
 * was so taken. */
int probe_ch(char ch)
{
    if (!probing)
	return 0;
    learn_ch(ch);
    if (ch != 8)
	probe_row(ch, xpos);
    if (ch == '\n')
	xpos = 0;
    else if (ch == 8)
	xpos -= xpos > 0;
    else
	xpos = (xpos + 1) % SCREEN_COLS;
    if (is_word_char(ch))
	probe_letters = 1;
    probe_last_glyph = 0;
    return 1;
}

/* A graphics character opgfx() was given, likewise. */
int probe_gfx(uchar ch)
{
    if (!probing)
	return 0;
    if (glyph_drawable(ch))
    {
	if (probe_last_glyph)
	    probe_glyph_run = 1;
	probe_last_glyph = 1;
    }
    probe_row('#', xpos);
    xpos = (xpos + 1) % SCREEN_COLS;
    return 1;
}

int probe_glyph_mark(void)
{
    return probe_last_glyph;
}

void probe_glyph_restore(int mark)
{
    if (probing)
	probe_last_glyph = mark;
}
