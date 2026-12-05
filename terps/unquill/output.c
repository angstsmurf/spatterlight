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

/* A text that starts at column 0 by xpos but goes on from text already on
 * the row: its leading space separates the two, so it is printed. Set by
 * oneitem(), cleared by the next character. */
int op_keep_space = 0;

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
    int keep = op_keep_space;
    uchar attr = cap.attr;

    probing = 1;
    probe_letters = 0;
    probe_glyph_run = 0;
    probe_last_glyph = 0;
    print(n);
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
    if (pad_last != '.' && pad_last != '!' && pad_last != '?')
    {
	if (!pad_blank && (pad_word + 2 > pad_spaces || arch == ARCH_CPC))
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
	    fprintf(log, "# %d %d\n", SCREEN_COLS, runner_wraps);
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

/* Output a character of the game's text. The text is reflowed: repeated
 * spaces and line feeds are dropped, as is a space at the start of a line, but
 * xpos still counts the screen's columns, so that a line the Spectrum wrapped
 * ends in a space and the padding tracker sees each row. */
/* --- Words a game runs across the row's end ----------------------------- *
 * A word that ends at the last column has a space added after it, as the
 * game went on from the next row: The Quill's runner does not wrap words,
 * and most games are laid out so that rows end between words. Some run a
 * word on across the row's end anyway, where the screen showed it broken:
 * Castle Thade Revisited's "possibl" / "e 250", Soap Land's "wa" / "lls".
 * Nothing in a game tells the two apart (a word that ends a row runs into
 * the next in its text just as a broken one does), so the broken words found
 * in the walkthroughs (test/wrapcheck.py) are listed here, broken where the
 * row's end breaks them, and get no space. Only splits that can't be two
 * words: not "a" / "cross". */
static const char *const edge_words[] = {
    "After|wards", "ALON|E", "amon|g", "anticlock|wise", "ar|chitecture",
    "a|ppears", "a|htchoo", "bonde|d", "bott|le", "brigh|t", "bu|t", "b|e",
    "b|egin", "b|loodshot", "ca|n", "c|an", "cours|e",
    "cr|unching", "c|ontrol", "c|onverts", "c|reature", "decorat|ed",
    "directi|ons", "DO|WN", "DU|STY", "d|ark", "d|rops", "Ea|st", "ed|ge",
    "em|pty", "EN|TER", "en|d", "en|ters", "ex|istent", "exten|ds",
    "E|XITS", "fa|mily", "fa|r", "forbidd|en", "f|eet", "f|ootpath",
    "giv|e", "GL|UG", "guardia|ns", "honeymoo|n", "h|elp", "in|flate", "I|S", "K|ITCHEN",
    "korrid|oren", "leavin|g", "lette|rs", "looki|ng", "l|ittle", "me|ter",
    "M|ethyl", "m|agical", "M|ARKED", "M|ortimer", "mo|torbike", "m|otor",
    "nee|d", "Nor|th", "nor|th", "nort|hwest", "numeric|al", "N|EXT", "N|O",
    "n|ow", "ob|scene", "o|f", "o|r", "o|ut", "OUTS|IDE", "ou|r",
    "over|powering", "pictur|e", "platfor|m", "possibl|e", "practicall|y",
    "runni|ng", "ru|ptured", "r|eporters", "r|esonate", "sa|id", "sco|re",
    "senti|ero", "sh|aking", "sit|s", "sma|ll", "sta|re", "Sto|ne", "sw|ord",
    "s|urrounded", "TH|E", "th|e", "ti|cking", "to|wards", "T|oday",
    "T|URN", "t|o", "t|owards", "up|wards", "u|p", "v|ast", "wal|ls",
    "wa|lls", "Wh|at", "W|hen", "wo|rks", "w|ith", "w|olf", "yo|u",
    "y|our",
};

static char edge_left[SCREEN_COLS_MAX];	/* the word so far on the row */
static int edge_left_len = 0;
static char edge_word_end[SCREEN_COLS_MAX];	/* the one that ended it */
static int edge_word_end_len = 0;
static char edge_held[16];	/* letters after the row's end, held back */
static int edge_held_len = 0;
static int edge_holding = 0;	/* holding them, the space undecided */

static int is_letter(char ch)
{
    return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
}

/* Whether left is the first part of a word listed, broken where the row
 * ends, and if right is given, right the rest of it. */
static int edge_word(const char *left, int llen, const char *right, int rlen)
{
    for (size_t i = 0; i < sizeof edge_words / sizeof *edge_words; i++)
    {
	const char *w = edge_words[i], *bar = strchr(w, '|');

	if (bar - w != llen || strncmp(w, left, llen))
	    continue;
	if (!right || ((int)strlen(bar + 1) == rlen
		       && !strncmp(bar + 1, right, rlen)))
	    return 1;
    }
    return 0;
}

/* Print what was held back: the space, unless the letters after the row's
 * end finish the word listed, and then the letters. */
void op_flush(void)
{
    if (!edge_holding)
	return;
    edge_holding = 0;
    if (!edge_word(edge_word_end, edge_word_end_len, edge_held,
		   edge_held_len))
	put_ch(' ');
    for (int i = 0; i < edge_held_len; i++)
	put_ch(edge_held[i]);
    edge_held_len = 0;
}

static void op_put(char ch)
{
    if (edge_holding)
	edge_held[edge_held_len++] = ch;
    else
	put_ch(ch);
}

void opch32(char ch)
{
    int space = op_space;
    int linefeed = op_linefeed;
    int col = xpos;

    if (probing)
    {
	if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z')
	    || (uchar)ch >= 0xC0)
	    probe_letters = 1;
	probe_last_glyph = 0;
	return;
    }
    if (cap.on)
	sb_putc(&cap.raw, ch);
    part_text(ch);
    raw_log(ch);
    if (edge_holding && (!is_letter(ch)
			 || edge_held_len == (int)sizeof edge_held))
	op_flush();

    /* inhibit multiple spaces and linefeeds and spaces at the beginning of a
     * line. A backspace only moves the cursor left, onto a character the
     * next one overwrites: the space in the early games' "I \b can also
     * see", or the colon Bajke's runner prints after the day; here, where
     * nothing printed can be taken back, it prints nothing. */
    if (!(space && ch == ' ') && !(linefeed && ch == '\n')
	&& !(xpos == 0 && ch == ' ' && !op_keep_space
	     && (!runner_wraps || linefeed))
	&& ch != 8)
	op_put(ch);
    op_keep_space = 0;

    /* the word so far on the row, for the row's end */
    if (!is_letter(ch) || xpos == 0)
	edge_left_len = 0;
    if (is_letter(ch) && edge_left_len < SCREEN_COLS_MAX)
	edge_left[edge_left_len++] = ch;

    /* count spaces; a backspace leaves the count alone */
    if (ch == ' ')
	space = 1;
    else if (ch != 8)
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
	if (xpos)
	    xpos--;
    }

    /* autowrap ... in the original output  */
    else if (xpos == SCREEN_COLS - 1)
    {
	/* ended line directly after a word, so we need an extra space,
	 * unless the runner would have moved the word down whole: then
	 * the row's end says nothing, as the text was not laid out
	 * for it */
	if (!space && !runner_wraps)
	{
	    if (is_letter(ch)
		&& edge_word(edge_left, edge_left_len, NULL, 0))
	    {
		memcpy(edge_word_end, edge_left, edge_left_len);
		edge_word_end_len = edge_left_len;
		edge_holding = 1;	/* until the word ends */
	    }
	    else
		put_ch(' ');
	}
	xpos = 0;
	pad_track(ch, col, !runner_wraps);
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
