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
#include "colours.h"
#include "font.h"
#include "glyphs.h"
#include "output.h"
#include "parts.h"
#include "probe.h"
#include "runner.h"
#include "screen.h"
#include "settings.h"
#include "words.h"

/* What opch32() last printed, and what it holds back. The padding (pad)
 * and the row's end (edge) have structs of their own, below. */
static struct {
    int space;		/* the last character was a space */
    int linefeed;	/* how many line feeds in a row it last printed */
    /* A text that starts at column 0 by xpos but goes on from text already
     * on the row: its leading space separates the two, so it is printed.
     * Set by oneitem(), cleared by the next character. */
    int keep_space;
    /* A space printed outside a captured description, held back until the
     * next character: a backspace and a letter may take it back. */
    int space_held;

    char prev, prev2, prev3;	/* the last three characters, for a backspace */
    int back_over_space;	/* a backspace after a word and a space */

    /* The letters of the word being printed, across rows. */
    char word[SCREEN_COLS_MAX];
    int word_len;
    int word_compound;	/* after a hyphen: "skull-and" */
    int word_double;	/* after "--" */
} op;

int op_linefeeds(void)
{
    return op.linefeed;
}

struct column op_column_save(void)
{
    struct column c = { xpos, op.space, op.linefeed, op.keep_space };

    return c;
}

void op_column_restore(struct column c)
{
    xpos = c.xpos;
    op.space = c.space;
    op.linefeed = c.linefeed;
    op.keep_space = c.keep_space;
}

void op_at_line_start(void)
{
    xpos = 0;
    op.space = 0;
    op.linefeed = 1;
}

void op_at_column(int col)
{
    xpos = (char)col;
    op.space = op.linefeed = 0;
}

void op_text_from_column_0(void)
{
    op.keep_space = xpos != 0;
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

static struct {
    int row_spaces;	/* the current row's trailing spaces */
    int row_text;	/* whether it has anything else */
    char row_last;	/* its last character but a space */
    long at;		/* the space in cap.text.buf the noted row folded into */
    int spaces;		/* that row's padding */
    int blank;		/* a row of spaces after it */
    char last;		/* that row's last character but a space */
    int word;		/* the next word's length so far */
    char first;		/* its first character */
} pad = { .at = -1 };

void pad_reset(void)
{
    pad.row_spaces = pad.row_text = 0;
    pad.at = -1;
}

/* The word after a noted row is known: end the line there, or not. */
static void pad_resolve(void)
{
    size_t at = (size_t)pad.at;

    pad.at = -1;
    if (at >= cap.text.len || cap.text.buf[at] != ' ')
	return;
    if (!ends_sentence(pad.last))
    {
	if (!pad.blank && (!word_would_fit(pad.word, pad.spaces)
			   || arch == ARCH_CPC))
	    return;
	if (pad.last != ':' && pad.first >= 'a' && pad.first <= 'z'
	    && pad.spaces < SCREEN_COLS / 2)
	    return;	/* the sentence goes on */
    }
    cap.text.buf[at] = '\n';
    if (pad.blank)
	text_insert((size_t)at, '\n');	/* a blank line */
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
	pad.row_spaces = pad.row_text = 0;
    if (pad.at >= 0)
    {
	if (ch != ' ')
	{
	    if (!pad.word++)
		pad.first = ch;
	}
	else if (pad.word)
	    pad_resolve();
    }
    if (ch == ' ')
	pad.row_spaces++;
    else
    {
	pad.row_spaces = 0;
	pad.row_text = 1;
	pad.row_last = ch;
    }
    if (!wrapped)
	return;
    if (!pad.row_text)
    {
	if (pad.at >= 0)
	    pad.blank = 1;
	else if (cap.text.len && cap.text.buf[cap.text.len - 1] == ' ')
	{
	    pad.at = (long)cap.text.len - 1;
	    pad.blank = 1;
	    pad.word = 0;
	}
    }
    else if (pad.row_spaces >= 3 && cap.text.len && cap.text.buf[cap.text.len - 1] == ' ')
    {
	pad.at = (long)cap.text.len - 1;
	pad.spaces = pad.row_spaces;
	pad.last = pad.row_last;
	pad.blank = 0;
	pad.word = 0;
    }
    pad.row_spaces = pad.row_text = 0;
}

/* With UNQUILL_RAWLOG set to a file's path, every character of the game's
 * text as the game prints it, before it is reflowed, goes to that file, a
 * line each: the column it is printed at (xpos) and the character's code
 * point. test/wrapcheck.py compares it with the transcript, to find what
 * the reflowing got wrong. */
static FILE *raw_log_file(void)
{
    static struct env_log log = { .var = "UNQUILL_RAWLOG", .mode = "w" };
    int opening = !log.tried;

    if (env_log(&log) && opening)
	fprintf(log.file, "# %d %d\n", SCREEN_COLS, runner.wraps);
    return log.file;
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
static struct {
    char left[SCREEN_COLS_MAX];	/* the word so far on the row */
    int left_len;
    char word_end[SCREEN_COLS_MAX];	/* the one that ended it */
    int word_end_len;
    char left_before;	/* the character before left */
    char word_before;	/* and before word_end */
    char held[32];	/* letters after the row's end, held back */
    int held_len;
    int holding;	/* holding them, the space undecided */
    /* and a hyphen before them, undecided: 1 at the row's end, 2 before
     * it, if spaces come next up to the end */
    int hyphen;
    int far;		/* it was more than a column before the end */
    int pad;		/* the spaces after it */
    int compound;	/* a hyphen came before the word too */
    char next;		/* what ended the letters held */
    int swallowed;	/* a hyphen starting the next row left out */
    int spaces;		/* spaces left out after the hyphen */
    int double_dash;	/* "--" came before the word */
} edge;

/* Print the hyphen held at the row's end, as edge.hyphen and what came
 * after it say, and leave it decided. */
static void edge_flush_hyphen(void)
{
    if (edge.hyphen == 2)
    {
	put_ch('-');		/* not at the row's end after all */
	if (edge.pad && edge.next != '\n')
	    put_ch(' ');
    }
    else if (edge.far && !edge.swallowed
	     && (!edge.held_len || edge.held_len <= edge.pad))
    {
	/* no word goes on, or its letters would have fitted after it: the
	 * row was padded, which pad_track() could not note without the
	 * spaces */
	put_ch('-');
	if (edge.held_len || edge.next != '\n')
	{
	    put_ch(' ');
	    if (cap.on && edge.pad >= 3)
	    {
		pad.at = (long)cap.text.len - 1;
		pad.spaces = edge.pad;
		pad.last = '-';
		pad.blank = edge.spaces >= SCREEN_COLS;	/* a blank row */
		pad.word = edge.held_len;
		pad.first = edge.held[0];
	    }
	}
    }
    else if (!edge.held_len && edge.swallowed && edge.next == '-')
    {
	put_ch(EM_DASH);	/* "out-" "---UM." */
	put_ch(' ');
	put_ch('-');
    }
    else if (!edge.held_len && edge.swallowed)
	put_ch('-');		/* Bimbles's "ZX-" "-80" */
    else if (!edge.held_len && (!edge.next || edge.next == '\n'))
    {
	put_ch('-');		/* the line's end: Moron's "-U-D-" */
	put_ch(' ');
    }
    else if (!edge.held_len)
	put_ch(EM_DASH);	/* a dash: "watch-" "11.45pm" */
    else if (edge.swallowed && edge.double_dash)
    {
	put_ch('-');		/* "OPTIONS--SEARCH-" "-WAIT" */
	put_ch('-');
    }
    else
	for (const char *j = hyphen_join(edge.word_end, edge.word_end_len,
					 edge.held, edge.held_len,
					 edge.compound | (edge.next == '-') << 1);
	     *j; j++)
	    put_ch(*j);
    edge.swallowed = 0;
    edge.spaces = 0;
    edge.pad = 0;
    edge.far = 0;
    edge.hyphen = 0;
}

/* Print what was held back: a space; or the space at the row's end, unless
 * the letters after it finish the word listed, and then the letters. */
void op_flush(void)
{
    if (op.space_held)
    {
	op.space_held = 0;
	put_ch(' ');
    }
    if (!edge.holding)
	return;
    edge.holding = 0;
    if (edge.hyphen)
	edge_flush_hyphen();
    else if (!edge_joins(edge.word_end, edge.word_end_len, edge.held,
			 edge.held_len, edge.word_before, edge.next))
	put_ch(' ');
    edge.next = 0;
    for (int i = 0; i < edge.held_len; i++)
	put_ch(edge.held[i]);
    edge.held_len = 0;
}

static void op_put(char ch)
{
    if (edge.holding)
	edge.held[edge.held_len++] = ch;
    else if (ch == ' ' && !cap.on)
    {
	op_flush();
	op.space_held = 1;
    }
    else
	put_ch(ch);
}

/* A word broken with a hyphen at the row's end ("draw-" "bridge"), or
 * before it with only spaces after it (L'occhio del condor's "CON- "
 * "CLUSA", Dracula's "mount-   " "ains"), fewer than the letters that
 * follow: the hyphen is held back with the letters after it
 * (edge.hyphen), and a hyphen that starts the next row as well
 * ("majest-" "-ically") is left out, as are that space and spaces that
 * start the next row (Regno di Ghorr's "appiso- " "  lato"), or fill it
 * (Tower of Despair's "Sun-", a blank row, "Steel"). Whether `ch` is left
 * out so. */
static int edge_swallow(char ch)
{
    int swallow = edge.hyphen && !edge.held_len
	&& ((edge.hyphen == 1 && xpos == 0 && ch == '-')
	    || (edge.hyphen == 1 && ch == ' ' && edge.spaces < SCREEN_COLS)
	    || (edge.hyphen == 2 && ch == ' '
		&& (edge.far || xpos == SCREEN_COLS - 1)));

    if (swallow && edge.hyphen == 1 && ch == '-')
	edge.swallowed = 1;
    if (swallow && ch == ' ' && (edge.hyphen == 1 || !edge.far))
	edge.spaces++;	/* not those up to the row's end */
    if (swallow && edge.hyphen == 2)
    {
	edge.pad++;
	if (xpos == SCREEN_COLS - 1)
	    edge.hyphen = 1;
    }
    return swallow;
}

/* Print what is held at the row's end if `ch` ends the letters after it. */
static void edge_end_held(char ch, int swallow)
{
    if (edge.holding && !swallow
	&& (!(edge.hyphen ? is_word_char(ch) : is_letter(ch))
	    || edge.hyphen == 2
	    || edge.held_len == (int)sizeof edge.held))
    {
	edge.next = ch;
	op_flush();
    }
}

/* Whether `ch` is a hyphen after a word at the row's end or before it; if
 * so, hold it back with the word, until the next row's word ends. */
static int edge_hold_hyphen(char ch)
{
    if (ch != '-' || !op.word_len || runner.wraps || edge.holding)
	return 0;
    memcpy(edge.word_end, op.word, op.word_len);
    edge.word_end_len = op.word_len;
    edge.hyphen = xpos == SCREEN_COLS - 1 ? 1 : 2;
    edge.far = xpos < SCREEN_COLS - 2;
    edge.compound = op.word_compound;
    edge.double_dash = op.word_double;
    edge.holding = 1;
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

    if (op.back_over_space && ch != ' ' && ch != '\n' && ch != 8)
    {
	if (op.space_held)
	{
	    op.space_held = 0;
	    taken = 1;
	}
	else if (cap.on && !edge.holding && cap.text.len
		 && cap.text.buf[cap.text.len - 1] == ' '
		 && pad.at != (long)cap.text.len - 1)
	{
	    cap.text.len--;
	    taken = 1;
	}
    }
    op.back_over_space = ch == 8 && op.prev == ' ' && op.prev2 != ' '
	&& op.prev2 != '\n' && op.prev2 != 0;
    op.prev3 = op.prev2;
    op.prev2 = op.prev;
    op.prev = ch;
    return taken;
}

/* Note `ch` in the word being printed, and in the word so far on the row,
 * for the row's end. */
static void op_track_words(char ch)
{
    if (is_word_char(ch) && !op.word_len)
    {
	op.word_compound = op.prev2 == '-';
	op.word_double = op.prev2 == '-' && op.prev3 == '-';
    }
    if (is_word_char(ch) && op.word_len < SCREEN_COLS_MAX)
	op.word[op.word_len++] = ch;
    else if (ch != 8)
	op.word_len = 0;

    if (!is_letter(ch) || xpos == 0)
    {
	edge.left_len = 0;
	edge.left_before = is_letter(ch) ? op.prev2 : ch;
    }
    if (is_letter(ch) && edge.left_len < SCREEN_COLS_MAX)
	edge.left[edge.left_len++] = ch;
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
    if (is_letter(ch) && (!edge.holding
			  || edge_word(edge.left, edge.left_len, NULL, 0)))
    {
	memcpy(edge.word_end, edge.left, edge.left_len);
	edge.word_end_len = edge.left_len;
	edge.word_before = edge.left_before;
	edge.holding = 1;	/* until the word ends */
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
    int space = op.space;
    int linefeed = op.linefeed;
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
	&& !(xpos == 0 && ch == ' ' && !op.keep_space
	     && (!runner.wraps || linefeed))
	&& !hyphen_edge && !swallow && ch != 8)
	op_put(ch);
    op.keep_space = 0;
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
    op.space = space;
    op.linefeed = linefeed;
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
 * inline as a picture of its 8x8 glyph where pictures can go, else as the
 * line or block character it is (glyph_uni), as in Gargoyle, else as the
 * nearest ASCII (glyph_ascii). It takes a column as any character does. */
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
    if (edge.holding)
	edge.next = 1;	/* not the line's end: a hyphen held is a dash */
    if (!cap.on)
    {
	screen_flush();
	colour_text(cap.attr, cap.named);
    }
    if (cap.on && (glyph_drawable(ch) || glyph_uni(ch)))
    {
	text_putc(CAP_GLYPH);
	text_putc((char)ch);
	sb_putc(&cap.raw, CAP_GLYPH);
	sb_putc(&cap.raw, (char)ch);
	cap.glyphs = 1;
    }
    else if (cap.on || !draw_glyph(ch))
    {
	glui32 u = cap.on || voiceover() ? 0 : glyph_uni(ch);

	if (!u)
	{
	    opch32(glyph_ascii(ch));
	    return;
	}
	op_flush();
	glk_put_char_uni(u);
    }
    op.space = 0;
    op.linefeed = 0;
    if (xpos == SCREEN_COLS - 1)
    {
	put_ch(' ');	/* the line wraps here, as opch32() does it */
	xpos = 0;
    }
    else
	xpos++;
}
