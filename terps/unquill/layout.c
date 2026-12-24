/* layout.c: what a screen's rows (rows.c) are: text that runs on, pictures
 * drawn in colour, drop caps, framed initials, pages coloured from edge to
 * edge. screen.c prints them as these say. Nothing here prints.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <ctype.h>

#include "unquill.h"
#include "chars.h"
#include "glyphs.h"
#include "layout.h"
#include "rows.h"
#include "settings.h"

/* Whether the rows are a page the game colours from edge to edge, such as
 * Twelve Days' title on green: every cell is in one paper of the game's
 * own, and three rows or more have text. Its rows of spaces are blank rows
 * of the page. Otherwise they are a picture: the red bars of Africa
 * Gardens' sign, above and below its words. */
int rows_page(const screen_row *rows, int nrows, uchar plain)
{
    int r, i, text = 0, paper = -1;

    for (r = 0; r < nrows; r++)
    {
	for (i = 0; i < rows[r].n; i++)
	{
	    if (!cell_coloured(rows[r].attrs[i], plain)
		|| (paper >= 0 && cell_look(rows[r].attrs[i]).paper != paper))
		return 0;
	    paper = cell_look(rows[r].attrs[i]).paper;
	}
	text += !row_blank(&rows[r]);
    }
    return text >= 3;
}

/* A drop cap: the row starts (after spaces) with a graphic, and the next row
 * holds nothing but one graphic right under it, the rest of the letter. The
 * column of the top half, or -1. */
int row_dropcap(const screen_row *row, const screen_row *next)
{
    int c = row_lead_from(row, row->n, 0);

    if (c >= row->n || !cell_is_graphic(row->cells[c]) || next->n != c + 1
	|| !cell_is_graphic(next->cells[c]))
	return -1;
    return row_lead_from(next, c, 0) == c ? c : -1;
}

/* Whether row r has text, and the spaces before it if so, as *lead. */
static int row_text_at(const screen_row *rows, int nrows, int r, int *lead)
{
    if (r < 0 || r >= nrows || row_text_len(&rows[r]) == 0)
	return 0;
    *lead = row_lead(&rows[r]);
    return 1;
}

/* Whether a row is filled: the next row's first word, and a space, would
 * not have fitted after its text, so the text was wrapped there. A list of
 * short lines, or a sign's, leaves room for it. */
static int row_filled(const screen_row *row, const screen_row *next)
{
    int word = row_first_word(next, row_text_len(next), row_lead(next));

    return !word_would_fit(word, SCREEN_COLS - row_text_len(row));
}

/* Whether a row starts as an item of a menu does, with a number or a
 * graphic for a bullet (Four Minutes to Midnight's "[2]STRIKES/MAIN
 * SITINGS"), or is no text at all: one long word, a row of one character
 * (Randy Warner's ground, rows of "o"). */
static int row_item(const screen_row *row)
{
    int n = row_text_len(row), lead = row_lead(row), i;

    if (lead >= n)
	return 0;
    if (cell_is_graphic(row->cells[lead])
	|| (row->cells[lead] >= '0' && row->cells[lead] <= '9'))
	return 1;
    for (i = lead; i < n; i++)
	if (row->cells[i] == ' ')
	    return 0;
    return n - lead > SCREEN_COLS / 2;
}

/* Whether a sentence ends in a row: a word ends with a full stop, or with
 * "!" or "?". */
static int row_ends_sentence(const screen_row *row)
{
    int n = row_text_len(row), i;

    for (i = 1; i < n; i++)
	if (ends_sentence(row->cells[i]) && row->cells[i - 1] != ' '
	    && (i + 1 == n || row->cells[i + 1] == ' '))
	    return 1;
    return 0;
}

/* Whether rows from..to-1 run on as text: rows are filled, no fewer of them
 * than stop short in mid sentence (a narrow column, as Evil Realm's
 * justified one, is laid out), no two in a row are items, and a sentence
 * ends in them. A title page's long lines
 * fill their rows too, with no sentence in them (Sub Sunk's "BY PETER
 * TORRANCE & COLIN LIDDLE" over 'WRITTEN USING"THE QUILL"DATABASE'). */
static int rows_run_on(const screen_row *rows, int from, int to)
{
    int k, n, filled = 0, sentence = 0, is_short = 0;

    for (k = from; k < to; k++)
    {
	sentence |= row_ends_sentence(&rows[k]);
	if (k + 1 == to)
	    break;
	if (row_item(&rows[k]) && row_item(&rows[k + 1]))
	    return 0;
	n = row_text_len(&rows[k]);
	if (row_filled(&rows[k], &rows[k + 1]))
	    filled++;
	else if (n && !ends_sentence(rows[k].cells[n - 1])
		 && rows[k].cells[n - 1] != ':' && rows[k].cells[n - 1] != '-')
	    is_short++;
    }
    return filled && filled >= is_short && sentence;
}

/* Whether row r is set in as running text is, not as a page is laid out:
 * by a few columns, and either
 *
 *   - alone among its neighbours, filled, with text nearer the left edge
 *     after it: a paragraph's first row (Doomlords' "  You're in a swamp, tufts of").
 *     One that ends the text, or a part of it, follows text at the left
 *     edge ("  Exits lead:- N W"). A row under one set in further is a
 *     sign's last line, not a paragraph (Matchmaker's "BOOTMAKER TO
 *     ROYALTY", under "BY APPOINTMENT");
 *   - one of several rows set in alike, one of which is filled: a text
 *     with a margin (The Black Tower's rooms, two columns in).
 *
 * Rows set in under a graphic are an item's under its bullet (The Fourth
 * Dimension's help) or the text beside a drawn initial (Ghoulies). */
static int row_indented(const screen_row *rows, int nrows, int r)
{
    int lead, other, from = r, to = r + 1, n, above, below;

    if (!row_text_at(rows, nrows, r, &lead) || lead < 1
	|| lead > PARAGRAPH_INDENT)
	return 0;
    while (row_text_at(rows, nrows, from - 1, &other) && other == lead)
	from--;
    while (row_text_at(rows, nrows, to, &other) && other == lead)
	to++;
    /* set in under a graphic, a bullet or a drawn initial, not as text */
    if (from > 0 && row_has_graphic(&rows[from - 1], 0, lead))
	return 0;
    /* or beside one (Paradise in Microdot's pictures at the right) */
    for (other = from; other < to; other++)
	if (row_has_graphic(&rows[other], 0, SCREEN_COLS))
	    return 0;
    if (to - from > 1)
	return rows_run_on(rows, from, to);
    above = row_text_at(rows, nrows, r - 1, &other) ? other : -1;
    below = row_text_at(rows, nrows, r + 1, &other) ? other : -1;
    if (above > PARAGRAPH_INDENT)
	return 0;
    /* a centred row that starts the text is its title */
    n = row_text_len(&rows[r]);
    if (above < 0 && lead > 1 && lead - (SCREEN_COLS - n) >= -1
	&& lead - (SCREEN_COLS - n) <= 1)
	return 0;
    if (below >= 0)
	return below < lead && row_filled(&rows[r], &rows[r + 1]);
    return above == 0;
}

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

/* The columns blank on each side of a row that is centred or set in. */
#define SET_IN 2

/* Whether a description, or a message, is laid out with spaces as a screen
 * of its own: rows of text with columns blank on both sides of them,
 * centred or set in. Blizzard Pass on the C64 pads every line of its title
 * page out to the 40 columns, centring most of them.
 *
 * Two such rows are enough in a description, where spaces in a paper of the
 * game's own count as text. */
int description_laid_out(const screen_row *rows, int nrows)
{
    int r, set = 0;

    for (r = 0; r < nrows; r++)
	if (rows[r].n > 0 && rows[r].n <= SCREEN_COLS - SET_IN
	    && row_lead_from(&rows[r], rows[r].n, 0) >= SET_IN)
	    set++;
    return set >= 2;
}

/* A message has to pass rows_set_in(), and there such spaces still end a row
 * blank: Twelve Days' title page is a message on green, every row padded
 * out to the edge. */
int message_laid_out(const screen_row *rows, int nrows)
{
    int r, text = 0, set = 0, chars = 0;

    for (r = 0; r < nrows; r++)
    {
	int n = row_text_len(&rows[r]), lead = row_lead(&rows[r]);

	if (!n)
	    continue;
	text++;
	chars += n - lead;
	if (lead >= SET_IN && n <= SCREEN_COLS - SET_IN)
	    set++;
    }
    return rows_set_in(text, set, chars);
}

/* How `row`, whose text goes on from column `skip`, joins the one before it,
 * as the padding tracker in output.c would have it: a line end if a line
 * feed ended `prev`, or it ends a sentence with three columns or more to
 * spare, or the row's first word and a space would have fitted in it with a
 * column to spare. A row set in runs on like any other, without its margin,
 * unless it is set in two columns further than the one before, as a
 * paragraph's first row is, or one centred, or it is set in beside a
 * graphic. */
enum row_join row_join(const screen_row *prev, const screen_row *row, int skip)
{
    int prev_n = row_text_len(prev), n = row_text_len(row);
    int lead = row_lead_from(row, n, skip), spare = SCREEN_COLS - prev_n;
    int word = row_first_word(row, n, lead);
    unsigned short last = prev->cells[prev_n - 1];

    if (lead >= row_lead(prev) + 2
	|| (lead > skip && row_has_graphic(row, 0, n)))
	word = 0;
    if (prev->fed || word_would_fit(word, spare)
	|| (spare >= 3 && ends_sentence(last)
	    && !(last == '.' && abbreviation(prev, prev_n))))
	return JOIN_LINE;
    return row_hyphen(prev, prev_n) ? JOIN_HYPHEN : JOIN_SPACE;
}

/* Whether the graphics in columns from to to - 1 of `row` are half of a
 * picture two rows tall that the row's text leads up to: there are letters
 * before them, and `other`, the row above or below, has graphics in just
 * those columns, two or more, and no letters. One graphic over another is
 * a list's bullets or a border, runs of different widths are a picture's
 * edge beside the text, and graphics that start a row are a drop cap or a
 * picture in the margin, which the text runs on from. */
static int graphics_paired(const screen_row *row, const screen_row *other,
			   int from, int to)
{
    int i, letters = 0;

    if (to - from < 2 || cell_graphic(other, from - 1)
	|| cell_graphic(other, to))
	return 0;
    for (i = from; i < to; i++)
	if (!cell_graphic(other, i))
	    return 0;
    for (i = 0; i < other->n; i++)
	if (!cell_is_graphic(other->cells[i]) && is_letter((char)other->cells[i]))
	    return 0;
    for (i = 0; i < from; i++)
	letters += !cell_is_graphic(row->cells[i]) && is_letter((char)row->cells[i]);
    return letters > 0;
}

/* Whether row r is text: not set in, unless as running text is
 * (row_indented), its graphics, if any, uncoloured and fewer than its
 * letters (Custerd's Quest's quotes round "Great"). Letters may be
 * coloured, as they print as plain text: Sub Sunk's on the C64 are reversed,
 * a grey panel under the room's picture. Graphics that are half of a
 * picture two rows tall (graphics_paired) have to stay over the other
 * half: Eurorun's "Cicirun by" has the top of its maker's badge after it,
 * and the bottom is on the next row. */
int row_prose(const screen_row *rows, int nrows, int r, uchar plain)
{
    const screen_row *row = &rows[r];
    int i, n = row_text_len(row), letters = 0, graphics = 0;

    if (n >= SET_IN && row->cells[0] == ' ' && row->cells[1] == ' '
	&& !row_indented(rows, nrows, r))
	return 0;
    for (i = 0; i < n; i++)
	if (cell_is_graphic(row->cells[i]))
	{
	    if (cell_coloured(row->attrs[i], plain))
		return 0;
	    if (!cell_graphic(row, i - 1))	/* the first of a run */
	    {
		int to = i;

		while (cell_graphic(row, to))
		    to++;
		if ((r > 0 && graphics_paired(row, &rows[r - 1], i, to))
		    || (r + 1 < nrows && graphics_paired(row, &rows[r + 1], i, to)))
		    return 0;
	    }
	    graphics++;
	}
	else if (is_letter((char)row->cells[i]))
	    letters++;
    return graphics < letters;
}

/* Whether rows r and r + 1 hold a drop cap, which is drawn as a picture. */
int rows_dropcap(const screen_row *rows, int nrows, int r)
{
    return r >= 0 && r + 1 < nrows && row_dropcap(&rows[r], &rows[r + 1]) >= 0;
}

/* The first of the rows of text, and blank rows, that end the screen, after
 * its last picture or row set in; nrows if there are none. The Black
 * Jewel's living room follows the game's title, and Sub Sunk's rooms their
 * pictures. */
int layout_prose_start(const screen_row *rows, int nrows, uchar plain)
{
    int r = nrows, i;

    while (r > 0 && (rows[r - 1].n == 0 || row_prose(rows, nrows, r - 1, plain))
	   && !rows_dropcap(rows, nrows, r - 2) && !rows_dropcap(rows, nrows, r - 1))
	r--;
    for (i = r; i < nrows && rows[i].n == 0; i++)
	;
    return i < nrows ? r : nrows;	/* only blank rows: none */
}

/* A framed initial: a box of graphics at the start of row `r` and the rows
 * under it, `w` columns wide and `h` rows tall, its top and bottom rows all
 * graphics and its sides graphics, with what is inside them (a letter), and
 * no graphic right after it. De Vises Sten starts its opening and its prompts
 * with a letter in a frame three rows tall, the text set in beside it. */
enum { BOX_MIN_W = 2, BOX_MAX_W = 5, BOX_MIN_H = 3, BOX_MAX_H = 5 };

int span_box(const screen_row *rows, int nrows, int r, int *w, int *h)
{
    int width = 0, height, k, c;

    while (width < rows[r].n && cell_is_graphic(rows[r].cells[width]))
	width++;
    if (width < BOX_MIN_W || width > BOX_MAX_W)
	return 0;		/* an initial, not a frame round the screen */
    for (k = r + 1; k < nrows; k++)
    {
	const screen_row *row = &rows[k];

	if (row->n < width || !cell_is_graphic(row->cells[0])
	    || !cell_is_graphic(row->cells[width - 1])
	    || (row->n > width && cell_is_graphic(row->cells[width])))
	    return 0;
	for (c = 0; c < width && cell_is_graphic(row->cells[c]); c++)
	    ;
	if (c == width)
	    break;		/* the bottom */
    }
    height = k - r + 1;
    if (k >= nrows || height < BOX_MIN_H || height > BOX_MAX_H)
	return 0;
    *w = width;
    *h = height;
    return 1;
}

/* The graphics of a row in the columns before `limit`: their first and
 * last column and how many there are, and the first column of anything
 * else; 0 if it has a graphic at or past the limit, or one on a paper of
 * its own, or a character before or right after one of them. */
static int row_margin_art(const screen_row *row, int limit, uchar plain,
			  int *first, int *last, int *count, int *text)
{
    int i;

    *first = SCREEN_COLS;
    *last = -1;
    *count = 0;
    *text = row->n;
    for (i = 0; i < row->n; i++)
    {
	unsigned short cell = row->cells[i];

	if (cell_is_graphic(cell))
	{
	    if (i >= limit || *text < row->n
		|| cell_coloured(row->attrs[i], plain))
		return 0;
	    if (*first > i)
		*first = i;
	    *last = i;
	    (*count)++;
	}
	else if (cell != ' ' && *text == row->n)
	{
	    if (i == *last + 1 && *count)
		return 0;	/* a word with a graphic in it */
	    *text = i;
	}
    }
    return 1;
}

/* A picture drawn in line graphics at the left of row `r` and the rows
 * under it, with text only to the right of it: 24 Horas's "24", sixteen
 * rows tall, its credits set beside it. Its rows each have graphics in the
 * same columns, at most a third of the screen across from `*col`, `*w`
 * wide, and the text after them; rows of spaces may come between. It is
 * four rows or more, with twice as many graphics as rows and text beside
 * two of them: a column of bullets in a list is not a picture. Like a
 * framed initial, it may run on into the rows planned as prose. */
enum { MARGIN_MIN_ROWS = 4, MARGIN_MIN_W = 2, MARGIN_MIN_TEXT = 2 };

static int span_margin_art(const screen_row *rows, int nrows, int r,
			     uchar plain, int *col, int *w, int *h)
{
    int limit = SCREEN_COLS / 3, end, k, lo, hi, beside, graphics, art;
    int first, last, count, text;

    for (;;)
    {
	lo = SCREEN_COLS;
	hi = -1;
	graphics = art = 0;
	for (end = k = r; k < nrows; k++)
	{
	    if (rows[k].n == 0 || row_blank(&rows[k]))
		continue;
	    if (!row_margin_art(&rows[k], limit, plain, &first, &last, &count,
				&text) || !count)
		break;
	    lo = first < lo ? first : lo;
	    hi = last > hi ? last : hi;
	    graphics += count;
	    art++;
	    end = k + 1;
	}
	if (end == r)
	    return 0;
	/* the text must clear every row's graphics: if not, end before it */
	for (k = r, beside = 0; k < end; k++)
	{
	    if (!row_margin_art(&rows[k], limit, plain, &first, &last, &count,
				&text))
		break;
	    if (text < rows[k].n && text <= hi + 1)
		break;
	    beside += text < rows[k].n;
	}
	if (k == end)
	    break;
	limit = hi;	/* the rows up to the one that is in the way */
	if (limit <= 0)
	    return 0;
    }
    if (art < MARGIN_MIN_ROWS || graphics < 2 * art
	|| beside < MARGIN_MIN_TEXT || hi - lo + 1 < MARGIN_MIN_W
	|| (r > 0 && row_has_graphic(&rows[r - 1], 0, SCREEN_COLS))
	|| (end < nrows && row_has_graphic(&rows[end], 0, SCREEN_COLS)))
	return 0;		/* part of a bigger picture (Gize's speaker) */
    *col = lo;
    *w = hi - lo + 1;
    *h = end - r;
    return 1;
}

/* How many of a row's cells are graphics. */
static int row_graphics(const screen_row *row)
{
    int i, n = 0;

    for (i = 0; i < row->n; i++)
	n += cell_graphic(row, i);
    return n;
}

/* Whether a row has a frame's sides: a graphic among its first three
 * columns and its last three, round 99Y's rounded corners. */
static int row_frame_sides(const screen_row *row)
{
    const int last = SCREEN_COLS - 1;

    return (cell_graphic(row, 0) || cell_graphic(row, 1)
	    || cell_graphic(row, 2))
	   && (cell_graphic(row, last) || cell_graphic(row, last - 1)
	       || cell_graphic(row, last - 2));
}

/* Whether a row's first and last cells are pieces of a picture with no
 * character of their own, as 99Y's rounded corners are. */
static int row_piece_corners(const screen_row *row)
{
    int i, ends[2] = { 0, SCREEN_COLS - 1 };

    for (i = 0; i < 2; i++)
	if (!cell_graphic(row, ends[i])
	    || glyph_uni(cell_glyph(row->cells[ends[i]])))
	    return 0;
    return 1;
}

/* A frame round the screen's width at row `r`, drawn with pieces of a
 * picture: 99Y's title, the big "99" and the logo inside it among the
 * credits. Its top row is graphics across the screen, the rows under it
 * have graphics at both sides (row_frame_sides), and the last of these,
 * its bottom, is graphics at least half across; top and bottom have
 * corners with no character of their own (row_piece_corners). Inside are
 * words, and graphics with no character either: printed as text, those
 * would be pictures of a cell each, and the frame would not meet itself.
 * A frame with only text inside stays text, to be read (Anamagon's
 * Temple's rooms, framed in pieces), and so does any under VoiceOver.
 * Returns the row after its bottom, or r. */
static int span_frame_art(const screen_row *rows, int nrows, int r)
{
    int k, end, i, pieces = 0, letters = 0;

    if (voiceover() || rows[r].n < SCREEN_COLS
	|| row_graphics(&rows[r]) < SCREEN_COLS - 2
	|| !row_piece_corners(&rows[r]))
	return r;
    for (k = r + 1; k < nrows && row_frame_sides(&rows[k]); k++)
	;
    if (k - r < 4 || row_graphics(&rows[k - 1]) < SCREEN_COLS / 2
	|| !row_piece_corners(&rows[k - 1]))
	return r;		/* no bottom */
    for (end = r + 1; end < k - 1; end++)
	for (i = 2; i < rows[end].n && i < SCREEN_COLS - 2; i++)
	{
	    unsigned short cell = rows[end].cells[i];

	    if (cell_is_graphic(cell))
		pieces += !glyph_uni(cell_glyph(cell));
	    else
		letters += isalpha(cell) != 0;
	}
    return pieces >= 2 && letters >= 2 ? k : r;
}

/* The row after the paragraph round a framed initial `w` columns wide and
 * `h` rows tall at row r: the rows under it that are set in by its width
 * go on with the text beside it. */
static int span_box_end(const screen_row *rows, int nrows, int r, int w,
			  int h)
{
    int end = r + h;

    while (end < nrows && rows[end].n > w)
    {
	if (row_lead_from(&rows[end], w, 0) < w)
	    break;
	end++;
    }
    return end;
}

/* The row after the rows of text that run on from row r, among the rows
 * printed as the screen shows them; r if there are none. Fantasy's rooms
 * are text between two rows of graphics, and Diamond Trail's story stands
 * between its centred title and its credits. Such rows are text
 * (row_prose) with no graphics, two or more, and one of them is filled
 * (row_filled): rows that leave room for the next one's first word are a
 * list, or a sign. Rows beside a picture's rows stay as the screen shows
 * them, so that they meet (Hampstead's frame). */
static int span_text_end(const screen_row *rows, int nrows, int r,
			   int limit, uchar plain)
{
    int end;

    if (r > 0 && (row_has_coloured_graphic(&rows[r - 1], plain)
		  || rows_dropcap(rows, nrows, r - 1)))
	return r;
    for (end = r; end < limit && rows[end].n != 0
		  && row_prose(rows, nrows, end, plain)
		  && !rows_dropcap(rows, nrows, end); end++)
	if (row_has_graphic(&rows[end], 0, SCREEN_COLS))
	    return r;
    if (end - r < 2 || !rows_run_on(rows, r, end)
	|| (end < nrows && row_has_coloured_graphic(&rows[end], plain)))
	return r;
    return end;
}

/* How the screen's rows divide: rows of text at the start that run on as
 * text, before its first picture or row set in (Twelve Days' courtyard,
 * above a row of hearts drawn with its font), those at the end
 * (layout_prose_start), and between them the rows printed as the screen
 * shows them, spans of the kinds layout_span() gives. */
void layout_plan(const screen_row *rows, int nrows, uchar plain, int glyphs,
		 struct layout_plan *plan)
{
    int head, text = 0;

    plan->prose = layout_prose_start(rows, nrows, plain);
    plan->page = !glyphs && rows_page(rows, nrows, plain);
    for (head = 0; head < plan->prose
		   && (rows[head].n == 0 || row_prose(rows, nrows, head, plain))
		   && !rows_dropcap(rows, nrows, head); head++)
	text += rows[head].n != 0;
    while (head > 0 && rows[head - 1].n == 0)
	head--;
    plan->head = text && head < plan->prose ? head : 0;
}

/* What row r starts, as *span: the first of the kinds it can be, leaving
 * out those in `skip` (1 << kind each), which the printer could not draw.
 *
 * A row with nothing in it, or only spaces on a page (rows_page), is blank.
 * A framed initial (span_box) is drawn in the margin, with the rows beside
 * and under it as a paragraph round it. A picture at the left with text
 * beside it (span_margin_art) keeps that text beside it. A run of rows with
 * colours in it is
 * drawn as one picture, at the Spectrum's proportions, unless it goes on
 * into the rows of text next to it (Hampstead's frame round its title):
 * then each row is printed as those are, cell by cell, so that they meet.
 * A frame round the screen drawn with the pieces of a picture
 * (span_frame_art) is one picture as well, the text inside it with it.
 * Rows of text that run on (span_text_end), up to row `limit`, are
 * printed as running text.
 * A drop cap is drawn as one picture hanging from its row, which takes the
 * place of the row of its lower half. Any other row is printed as it is. */
void layout_span(const screen_row *rows, int nrows, uchar plain, int page,
		 int limit, int r, unsigned skip, struct rows_span *span)
{
    int end;

    span->from = r;
    span->to = r + 1;
    span->w = span->h = 0;
    span->cap = -1;
    span->col = 0;
    if (rows[r].n == 0 || (page && row_blank(&rows[r])))
    {
	span->kind = ROWS_BLANK;
	return;
    }
    if (!(skip & 1u << ROWS_BOX) && span_box(rows, nrows, r, &span->w, &span->h))
    {
	span->kind = ROWS_BOX;
	span->to = span_box_end(rows, nrows, r, span->w, span->h);
	return;
    }
    if (!(skip & 1u << ROWS_MARGIN)
	&& span_margin_art(rows, nrows, r, plain, &span->col, &span->w,
			     &span->h))
    {
	span->kind = ROWS_MARGIN;
	span->to = r + span->h;
	return;
    }
    if (!(skip & 1u << ROWS_PICTURE) && row_coloured(&rows[r], plain))
    {
	for (end = r + 1; end < nrows && row_coloured(&rows[end], plain); end++)
	    ;
	if (!(r > 0 && row_has_coloured_graphic(&rows[r - 1], plain))
	    && !(end < nrows && row_has_coloured_graphic(&rows[end], plain)))
	{
	    span->kind = ROWS_PICTURE;
	    span->to = end;
	    return;
	}
    }
    if (!(skip & 1u << ROWS_FRAME)
	&& (end = span_frame_art(rows, nrows, r)) > r)
    {
	span->kind = ROWS_FRAME;
	span->to = end;
	return;
    }
    end = span_text_end(rows, nrows, r, limit, plain);
    if (end > r)
    {
	span->kind = ROWS_PROSE;
	span->to = end;
	return;
    }
    if (r + 1 < nrows)
	span->cap = row_dropcap(&rows[r], &rows[r + 1]);
    span->kind = span->cap >= 0 ? ROWS_DROPCAP : ROWS_PLAIN;
    span->to = span->cap >= 0 ? r + 2 : r + 1;
}

/* Whether a span of a kind is drawn as a picture of its rows, which may run
 * on into those planned as prose. */
int rows_kind_is_art(enum rows_kind kind)
{
    return kind == ROWS_BOX || kind == ROWS_MARGIN || kind == ROWS_PICTURE
	|| kind == ROWS_FRAME;
}

/* A kind's name, for test/layoutcheck.c. */
const char *rows_kind_name(enum rows_kind kind)
{
    static const char *const names[] = {
	"blank", "box", "picture", "dropcap", "plain", "prose", "margin",
	"frame"
    };

    return (unsigned)kind < sizeof names / sizeof *names ? names[kind] : "?";
}
