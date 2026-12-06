/* output.c: printing a character (opch32, opgfx), the padding tracker
 * that turns a row padded with spaces into a line end, the raw log, and
 * holding back the letters after a row's end until words.c says whether
 * they finish the word before it. Probing is in probe.c.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "chars.h"
#include "charset.h"
#include "font.h"
#include "glyphs.h"
#include "output.h"
#include "parts.h"
#include "probe.h"
#include "runner.h"
#include "screen.h"
#include "words.h"

/* What opch32() last printed: a space, and how many line feeds in a row. */
static int op_space = 0;
int op_linefeed = 0;

/* A text that starts at column 0 by xpos but goes on from text already on
 * the row: its leading space separates the two, so it is printed. Set by
 * oneitem(), cleared by the next character. */
static int op_keep_space = 0;

struct column op_column_save(void)
{
    struct column c = { xpos, op_space, op_linefeed, op_keep_space };

    return c;
}

void op_column_restore(struct column c)
{
    xpos = c.xpos;
    op_space = c.space;
    op_linefeed = c.linefeed;
    op_keep_space = c.keep_space;
}

void op_at_line_start(void)
{
    xpos = 0;
    op_space = 0;
    op_linefeed = 1;
}

void op_at_column(int col)
{
    xpos = (char)col;
    op_space = op_linefeed = 0;
}

void op_text_from_column_0(void)
{
    op_keep_space = xpos != 0;
    xpos = 0;
}

/* --- Lines a description ends with spaces ------------------------------ *
 * A game may lay its text out by hand, padding a line out to the screen's
 * edge with spaces where it wants the next to start on a line of its own.
 * Blizzard Pass on the C64 lays out its introduction this way, and puts each
 * location's exits on a line of their own. While a description is captured,
 * such a row is noted, and the space it folds into in cap.text.buf becomes a line
 * end once the next row's first word is known: when the row ends a sentence,
 * or when that word and a space would have fitted in the padding with a
 * column to spare. Padding that only keeps a word whole leaves no room for
 * the next one, and a short word that only just fits is often a miscount:
 * The Big Sleaze's "a door led out" is padded with three spaces before "to
 * Velma's desk". The CPC's games pad every row by hand, as their runner does
 * not wrap words, and often a column or two short: Lords of Magic's "and
 * SOUTH" is padded with four spaces before "to a small stream". There only
 * a row that ends a sentence ends the line. It takes three spaces or more:
 * two are often only those after a full stop. A row of nothing but spaces
 * between text leaves a blank line. A row that is more than half full and
 * goes on with a word in lower case, not after a colon, goes on with the
 * sentence and doesn't end the line: most games pad a row before the word
 * that would have reached its end only roughly (Mindbender's "You are
 * wearing a uniform" / "and carry a coin", Kontrabant 2's "Sume su opasne,
 * hladne" / "i tamne..."). One less than half full is laid out by hand, as
 * Dodo and Damn's buttons are, a row each. */

static int pad_row_spaces = 0;	/* the current row's trailing spaces */
static int pad_row_text = 0;	/* whether it has anything else */
static char pad_row_last = 0;	/* its last character but a space */
static long pad_at = -1;	/* the space in cap.text.buf the noted row folded into */
static int pad_spaces = 0;	/* that row's padding */
static int pad_blank = 0;	/* a row of spaces after it */
static char pad_last = 0;	/* that row's last character but a space */
static int pad_word = 0;	/* the next word's length so far */
static char pad_first = 0;	/* its first character */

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
    if (at >= cap.text.len || cap.text.buf[at] != ' ')
	return;
    if (!ends_sentence(pad_last))
    {
	if (!pad_blank && (!word_would_fit(pad_word, pad_spaces)
			   || arch == ARCH_CPC))
	    return;
	if (pad_last != ':' && pad_first >= 'a' && pad_first <= 'z'
	    && pad_spaces < SCREEN_COLS / 2)
	    return;	/* the sentence goes on */
    }
    cap.text.buf[at] = '\n';
    if (pad_blank)
    {
	sb_putc(&cap.text, '\n');	/* grow cap.text.buf by one, and open a gap at `at` */
	memmove(cap.text.buf + at + 1, cap.text.buf + at, cap.text.len - 1 - at);
    }
}

/* A character reached cap.text.buf's row at column `col`; `wrapped` if it filled
 * the row. */
static void pad_track(char ch, int col, int wrapped)
{
    if (!cap.on || ch == 8)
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
	{
	    if (!pad_word++)
		pad_first = ch;
	}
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
	else if (cap.text.len && cap.text.buf[cap.text.len - 1] == ' ')
	{
	    pad_at = (long)cap.text.len - 1;
	    pad_blank = 1;
	    pad_word = 0;
	}
    }
    else if (pad_row_spaces >= 3 && cap.text.len && cap.text.buf[cap.text.len - 1] == ' ')
    {
	pad_at = (long)cap.text.len - 1;
	pad_spaces = pad_row_spaces;
	pad_last = pad_row_last;
	pad_blank = 0;
	pad_word = 0;
    }
    pad_row_spaces = pad_row_text = 0;
}

/* With UNQUILL_RAWLOG set to a file's path, every character of the game's
 * text as the game prints it, before it is reflowed, goes to that file, a
 * line each: the column it is printed at (xpos) and the character's code
 * point. test/wrapcheck.py compares it with the transcript, to find what
 * the reflowing got wrong. */
static FILE *raw_log_file(void)
{
    static FILE *log;
    static int tried;

    if (!tried)
    {
	const char *path = getenv("UNQUILL_RAWLOG");

	tried = 1;
	if (path)
	    log = fopen(path, "w");
	if (log)
	    fprintf(log, "# %d %d\n", SCREEN_COLS, runner.wraps);
    }
    return log;
}

void raw_log(char ch)
{
    FILE *log = raw_log_file();

    if (log)
	fprintf(log, "%d %lu\n", xpos, (unsigned long)char_uni((uchar)ch));
}

/* Note in the log what became of the text since the last mark: "begin"
 * where a description's capture starts, "screen" if it was printed laid out
 * as the screen (row by row, not reflowed). */
void raw_log_mark(const char *what)
{
    FILE *log = raw_log_file();

    if (log)
	fprintf(log, "# %s\n", what);
}

/* --- Holding a row's end ------------------------------------------------ *
 * The word before a row's end and the letters after it, held back until
 * words.c says whether they are one word (op_flush). */
static char edge_left[SCREEN_COLS_MAX];	/* the word so far on the row */
static int edge_left_len = 0;
static char edge_word_end[SCREEN_COLS_MAX];	/* the one that ended it */
static int edge_word_end_len = 0;
static char edge_left_before = 0;	/* the character before edge_left */
static char edge_word_before = 0;	/* and before edge_word_end */
static char edge_held[32];	/* letters after the row's end, held back */
static int edge_held_len = 0;
static int edge_holding = 0;	/* holding them, the space undecided */
/* and a hyphen before them, undecided: 1 at the row's end, 2 a column
 * before it, if a space at the end comes next */
static int edge_hyphen = 0;
static int edge_compound = 0;	/* a hyphen came before the word too */
static char edge_next = 0;	/* what ended the letters held */
static int edge_swallowed = 0;	/* a hyphen starting the next row left out */
static int edge_spaces = 0;	/* spaces left out after the hyphen */
static int edge_double = 0;	/* "--" came before the word */

/* A space printed outside a captured description, held back until the
 * next character: a backspace and a letter may take it back (opch32). */
static int op_space_held = 0;

/* Print the hyphen held at the row's end, as edge_hyphen and what came
 * after it say, and leave it decided. */
static void edge_flush_hyphen(void)
{
    if (edge_hyphen == 2)
	put_ch('-');		/* not at the row's end after all */
    else if (!edge_held_len && edge_swallowed && edge_next == '-')
    {
	put_ch(EM_DASH);	/* "out-" "---UM." */
	put_ch(' ');
	put_ch('-');
    }
    else if (!edge_held_len && edge_swallowed)
	put_ch('-');		/* Bimbles's "ZX-" "-80" */
    else if (!edge_held_len && (!edge_next || edge_next == '\n'))
    {
	put_ch('-');		/* the line's end: Moron's "-U-D-" */
	put_ch(' ');
    }
    else if (!edge_held_len)
	put_ch(EM_DASH);	/* a dash: "watch-" "11.45pm" */
    else if (edge_swallowed && edge_double)
    {
	put_ch('-');		/* "OPTIONS--SEARCH-" "-WAIT" */
	put_ch('-');
    }
    else
	for (const char *j = hyphen_join(edge_word_end, edge_word_end_len,
					 edge_held, edge_held_len,
					 edge_compound | (edge_next == '-') << 1);
	     *j; j++)
	    put_ch(*j);
    edge_swallowed = 0;
    edge_spaces = 0;
    edge_hyphen = 0;
}

/* Print what was held back: a space; or the space at the row's end, unless
 * the letters after it finish the word listed, and then the letters. */
void op_flush(void)
{
    if (op_space_held)
    {
	op_space_held = 0;
	put_ch(' ');
    }
    if (!edge_holding)
	return;
    edge_holding = 0;
    if (edge_hyphen)
	edge_flush_hyphen();
    else if (!edge_joins(edge_word_end, edge_word_end_len, edge_held,
			 edge_held_len, edge_word_before, edge_next))
	put_ch(' ');
    edge_next = 0;
    for (int i = 0; i < edge_held_len; i++)
	put_ch(edge_held[i]);
    edge_held_len = 0;
}

static void op_put(char ch)
{
    if (edge_holding)
	edge_held[edge_held_len++] = ch;
    else if (ch == ' ' && !cap.on)
    {
	op_flush();
	op_space_held = 1;
    }
    else
	put_ch(ch);
}

/* The last two characters opch32() was given, for a backspace. */
static char op_prev = 0, op_prev2 = 0, op_prev3 = 0;
static int op_back_over_space = 0;

/* The letters of the word opch32() is printing, across rows. */
static char op_word[SCREEN_COLS_MAX];
static int op_word_len = 0;
static int op_word_compound = 0;	/* after a hyphen: "skull-and" */
static int op_word_double = 0;	/* after "--" */

/* A word broken with a hyphen at the row's end ("draw-" "bridge"), or a
 * column before it with a space after it (L'occhio del condor's "CON- "
 * "CLUSA"): the hyphen is held back with the letters after it
 * (edge_hyphen), and a hyphen that starts the next row as well
 * ("majest-" "-ically") is left out, as are that space and spaces that
 * start the next row (Regno di Ghorr's "appiso- " "  lato"), or fill it
 * (Tower of Despair's "Sun-", a blank row, "Steel"). Whether `ch` is left
 * out so. */
static int edge_swallow(char ch)
{
    int swallow = edge_hyphen && !edge_held_len
	&& ((edge_hyphen == 1 && xpos == 0 && ch == '-')
	    || (edge_hyphen == 1 && ch == ' ' && edge_spaces < SCREEN_COLS)
	    || (edge_hyphen == 2 && xpos == SCREEN_COLS - 1 && ch == ' '));

    if (swallow && edge_hyphen == 1 && ch == '-')
	edge_swallowed = 1;
    if (swallow && ch == ' ')
	edge_spaces++;
    if (swallow && edge_hyphen == 2)
	edge_hyphen = 1;
    return swallow;
}

/* Print what is held at the row's end if `ch` ends the letters after it. */
static void edge_end_held(char ch, int swallow)
{
    if (edge_holding && !swallow
	&& (!(edge_hyphen ? is_word_char(ch) : is_letter(ch))
	    || edge_held_len == (int)sizeof edge_held))
    {
	edge_next = ch;
	op_flush();
    }
}

/* Whether `ch` is a hyphen after a word at the row's end or a column before
 * it; if so, hold it back with the word, until the next row's word ends. */
static int edge_hold_hyphen(char ch)
{
    if (ch != '-' || !op_word_len || runner.wraps || edge_holding
	|| (xpos != SCREEN_COLS - 1 && xpos != SCREEN_COLS - 2))
	return 0;
    memcpy(edge_word_end, op_word, op_word_len);
    edge_word_end_len = op_word_len;
    edge_hyphen = xpos == SCREEN_COLS - 1 ? 1 : 2;
    edge_compound = op_word_compound;
    edge_double = op_word_double;
    edge_holding = 1;
    return 1;
}

/* A backspace after a word and one space, then a character that isn't a
 * space: on the screen that character overwrites the space. Muren's runner
 * prints "J \bag kan \xe4ven se:" (translated from the "I \b can also see"
 * of others, where the space comes back). Outside a captured description
 * the space is still held back (op_put). Returns 1 if `ch` takes the space
 * back, and notes `ch` for the next one. */
static int op_back_over(char ch)
{
    int taken = 0;

    if (op_back_over_space && ch != ' ' && ch != '\n' && ch != 8)
    {
	if (op_space_held)
	{
	    op_space_held = 0;
	    taken = 1;
	}
	else if (cap.on && !edge_holding && cap.text.len
		 && cap.text.buf[cap.text.len - 1] == ' '
		 && pad_at != (long)cap.text.len - 1)
	{
	    cap.text.len--;
	    taken = 1;
	}
    }
    op_back_over_space = ch == 8 && op_prev == ' ' && op_prev2 != ' '
	&& op_prev2 != '\n' && op_prev2 != 0;
    op_prev3 = op_prev2;
    op_prev2 = op_prev;
    op_prev = ch;
    return taken;
}

/* Note `ch` in the word being printed, and in the word so far on the row,
 * for the row's end. */
static void op_track_words(char ch)
{
    if (is_word_char(ch) && !op_word_len)
    {
	op_word_compound = op_prev2 == '-';
	op_word_double = op_prev2 == '-' && op_prev3 == '-';
    }
    if (is_word_char(ch) && op_word_len < SCREEN_COLS_MAX)
	op_word[op_word_len++] = ch;
    else if (ch != 8)
	op_word_len = 0;

    if (!is_letter(ch) || xpos == 0)
    {
	edge_left_len = 0;
	edge_left_before = is_letter(ch) ? op_prev2 : ch;
    }
    if (is_letter(ch) && edge_left_len < SCREEN_COLS_MAX)
	edge_left[edge_left_len++] = ch;
}

/* `ch`, not a space, reached the row's last column and the Spectrum wraps:
 * a line ended directly after a word needs a space, unless the runner would
 * have moved the word down whole: then the row's end says nothing, as the
 * text was not laid out for it. A letter's word is held back, as it may go
 * on at the next row's start. */
static void op_row_end(char ch)
{
    if (runner.wraps)
	return;
    if (is_letter(ch) && (!edge_holding
			  || edge_word(edge_left, edge_left_len, NULL, 0)))
    {
	memcpy(edge_word_end, edge_left, edge_left_len);
	edge_word_end_len = edge_left_len;
	edge_word_before = edge_left_before;
	edge_holding = 1;	/* until the word ends */
    }
    else
	put_ch(' ');
}

/* Output a character of the game's text. The text is reflowed: repeated
 * spaces and line feeds are dropped, as is a space at the start of a line,
 * but xpos still counts the screen's columns, so that a line the Spectrum
 * wrapped ends in a space and the padding tracker sees each row.
 *
 * A backspace only moves the cursor left, onto a character the next one
 * overwrites: the space in the early games' "I \b can also see", or the
 * colon Bajke's runner prints after the day; here, where nothing printed
 * can be taken back, it prints nothing. */
void opch32(char ch)
{
    int space = op_space;
    int linefeed = op_linefeed;
    int col = xpos;
    int hyphen_edge, swallow;

    if (probe_ch(ch))
	return;
    if (cap.on)
	sb_putc(&cap.raw, ch);
    part_text(ch);
    raw_log(ch);

    swallow = edge_swallow(ch);
    edge_end_held(ch, swallow);
    hyphen_edge = edge_hold_hyphen(ch);
    if (op_back_over(ch))
	space = 0;

    if (!(space && ch == ' ') && !(linefeed && ch == '\n')
	&& !(xpos == 0 && ch == ' ' && !op_keep_space
	     && (!runner.wraps || linefeed))
	&& !hyphen_edge && !swallow && ch != 8)
	op_put(ch);
    op_keep_space = 0;
    op_track_words(ch);

    /* a backspace leaves the count of spaces alone */
    if (ch == ' ')
	space = 1;
    else if (ch != 8)
	space = 0;

    if (ch == '\n')
    {
	if (linefeed == 0)
	    put_ch('\n');	/* an extra paragraph breaking space */
	if (linefeed == 5)
	    put_ch('\n');	/* a clear screen: some more space */
	linefeed++;
	xpos = 0;
    }
    else if (ch == 8)
    {
	if (xpos)
	    xpos--;
    }
    else if (xpos == SCREEN_COLS - 1)	/* the Spectrum wraps */
    {
	if (!hyphen_edge && !space)	/* a held hyphen waits for the next */
	    op_row_end(ch);
	xpos = 0;
	pad_track(ch, col, !runner.wraps);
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
}

/* The rest of the row, as padding. To probe(), graphics on either side of
 * it still come one after the other: the rows of a frame, each ended so
 * (Sub Sunk's last message on the CPC). */
void op_pad_row(void)
{
    int mark = probe_glyph_mark();

    while (xpos)
	opch32(' ');
    probe_glyph_restore(mark);
}

/* Output a graphics character: one of the Spectrum ROM's block graphics
 * (128-143), a user-defined graphic (144-164), or one of the C64's, drawn
 * inline as a picture of its 8x8 glyph where pictures can go, else as a
 * character (glyph_ascii). It takes a column as any
 * character does. */
void opgfx(uchar ch)
{
    uchar letter = glyph_letter(ch);

    if (letter)
    {
	opch32((char)letter);	/* an accented letter, as text */
	return;
    }
    if (probe_gfx(ch))
	return;
    if (edge_holding)
	edge_next = 1;	/* not the line's end: a hyphen held is a dash */
    if (!cap.on)
	screen_flush();
    if (cap.on && glyph_drawable(ch))
    {
	sb_putc(&cap.text, CAP_GLYPH);
	sb_putc(&cap.text, (char)ch);
	sb_putc(&cap.raw, CAP_GLYPH);
	sb_putc(&cap.raw, (char)ch);
	cap.glyphs = 1;
    }
    else if (cap.on || !draw_glyph(ch))
    {
	opch32(glyph_ascii(ch));
	return;
    }
    op_space = 0;
    op_linefeed = 0;
    if (xpos == SCREEN_COLS - 1)
    {
	put_ch(' ');	/* the line wraps here, as opch32() does it */
	xpos = 0;
    }
    else
	xpos++;
}
