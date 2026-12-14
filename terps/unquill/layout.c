/* layout.c: a screen's rows, and what each is. The text captured from a
 * description or a message (cap.raw) is laid out as the screen's rows
 * (screen_layout), which are told apart here: text, pictures drawn in
 * colour, drop caps, framed initials, pages coloured from edge to edge.
 * screen.c prints them as these say. Nothing here prints.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <ctype.h>
#include <stdlib.h>

#include "unquill.h"
#include "chars.h"
#include "glyphs.h"
#include "layout.h"
#include "screen.h"
#include "settings.h"

/* A cell's colours as shown, from its attribute (cap.attr): the one place
 * that knows what the byte means on each machine.
 *
 * On the Spectrum it is FBPPPIII: flash (here, inverse), bright, paper and
 * ink. On the CPC, PPPIII as pens 0 to 3; the pens' colours are the INKs
 * (glyphs.c), and bits 6 and 7 are never set. On the C64, the ink in the
 * low nybble and bit 7 for reverse; the paper is the screen's
 * (c64_paper). Inverse, or reverse, swaps ink and paper. */
struct cell_look cell_look(uchar attr)
{
    struct cell_look look;
    uchar t;

    look.bright = attr >> 6 & 1;
    if (arch == ARCH_C64)
    {
	look.ink = attr & 0x0F;
	look.paper = c64_paper();
	look.bright = 0;
    }
    else
    {
	look.ink = attr & 7;
	look.paper = attr >> 3 & 7;
    }
    if (attr >> 7)
    {
	t = look.ink;
	look.ink = look.paper;
	look.paper = t;
    }
    return look;
}

/* Whether a cell has a paper of its own: the paper it shows is another
 * colour than the screen's (`plain`). Brightness doesn't count: Sub Sunk
 * prints its text on bright white, on a screen of white. Nor does ink: a
 * graphic on the screen's paper is drawn in the text colour, which shows on
 * any theme, where its own ink might not. On the C64, only a reversed cell
 * has a paper of its own: its ink (Yellow Peril's title box, yellow). */
int cell_coloured(uchar attr, uchar plain)
{
    return cell_look(attr).paper != cell_look(plain).paper;
}

/* Whether a cell's ink, as shown, is not the text's: Sub Sunk's torn map
 * piece is yellow teeth, INVERSE, on the white paper. */
static int cell_inked(uchar attr, uchar plain)
{
    return cell_look(attr).ink != cell_look(plain).ink;
}

/* Whether a graphic is a line or a shading printed as text, as frames are
 * drawn: in a coloured ink it is still part of a frame of text (Diamond's
 * yellow menu box), not of a picture. */
static int frame_glyph(uchar ch)
{
    glui32 u = glyph_uni(ch);

    return (u >= 0x2500 && u < 0x2580) || u == 0x2592;
}

/* Whether a row is a picture drawn in colours: graphics and spaces, some of
 * them on coloured paper or in a coloured ink. Letters on the plain colours
 * keep a row text, so that it can still be read (The Boggit's credits, Bored
 * of the Rings' runes). Coloured letters among at least twice as many
 * coloured graphics are a label painted in the picture (Sub Sunk's "COLD
 * ROOM" sign, the "N" on its map), unless VoiceOver is on: then the row is
 * printed cell by cell, its letters as text. Punctuation on the plain
 * colours is drawn with the picture: Sub Sunk's rooms are walled with "/"
 * and "|" between rows of graphics, and printed as text those rows were a
 * different width from the rest. Lines and shading in a coloured ink are a
 * frame, not a picture (frame_glyph). */
int row_coloured(const screen_row *row, uchar plain)
{
    int i, coloured = 0, letters = 0, graphics = 0;

    for (i = 0; i < row->n; i++)
    {
	int c = cell_coloured(row->attrs[i], plain);

	if (row->cells[i] < 256 && row->cells[i] != ' ')
	{
	    if (!c && ispunct(row->cells[i]) && !voiceover())
		continue;	/* a line drawn with "/" and "|" (Sub Sunk) */
	    if (!c || voiceover())
		return 0;
	    letters++;
	}
	else if (row->cells[i] >= 256
		 && (c || (cell_inked(row->attrs[i], plain)
			   && !frame_glyph((uchar)(row->cells[i] - 256)))))
	{
	    graphics++;
	    c = 1;
	}
	if (c)
	    coloured = 1;
    }
    return coloured && letters * 2 <= graphics;
}

/* The last cell of a picture in a row's first `n` cells, or -1: the end of
 * a run of coloured cells that starts with a graphic. Coloured text not
 * joined to one stays text (Bored of the Rings' "* Part 3 *"). */
int row_picture_end(const screen_row *row, int n, uchar plain)
{
    int i, run = 0, last = -1;

    for (i = 0; i < n; i++)
	if (!cell_coloured(row->attrs[i], plain))
	    run = 0;
	else if (run || row->cells[i] >= 256)
	{
	    run = 1;
	    last = i;
	}
    return last;
}

/* Whether cell i of a row is drawn as a picture of the cell, a picture
 * ending at cell `last` (row_picture_end). A graphic with a paper of its
 * own is, and so is every coloured cell up to the last cell of a picture
 * beside the text (Sub Sunk's locker room), and every graphic up to it,
 * those on the screen's paper too, as part of the picture. Its coloured
 * letters are too, unless VoiceOver is on. A space in the screen's paper is
 * left as text is, on the window's background (inside Hampstead's frame). */
int cell_in_picture(const screen_row *row, int i, int last, uchar plain)
{
    int coloured = cell_coloured(row->attrs[i], plain);

    if (row->cells[i] >= 256)
	return coloured || i <= last;
    return coloured && i <= last && (row->cells[i] == ' ' || !voiceover());
}

/* Whether a row is nothing but spaces, in whatever paper. */
int row_blank(const screen_row *row)
{
    int i;

    for (i = 0; i < row->n; i++)
	if (row->cells[i] != ' ')
	    return 0;
    return 1;
}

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

int row_has_coloured_graphic(const screen_row *row, uchar plain)
{
    int i;

    for (i = 0; i < row->n; i++)
	if (row->cells[i] >= 256 && cell_coloured(row->attrs[i], plain))
	    return 1;
    return 0;
}

/* Add an empty row; 0 if out of memory. */
static int screen_row_open(screen_row **rows, int *nrows)
{
    screen_row *nr = realloc(*rows, sizeof **rows * (size_t)(*nrows + 1));

    if (!nr)
	return 0;
    *rows = nr;
    nr[*nrows].n = 0;
    nr[*nrows].fed = 0;
    (*nrows)++;
    return 1;
}

/* End a row at column `col`, its trailing spaces dropped, unless they show
 * a colour (which only a row drawn as a picture does). */
static void screen_row_close(screen_row *row, int col, uchar plain)
{
    row->n = col;
    while (row->n > 0 && row->cells[row->n - 1] == ' '
	   && !cell_coloured(row->attrs[row->n - 1], plain))
	row->n--;
}

/* A drop cap: the row starts (after spaces) with a graphic, and the next row
 * holds nothing but one graphic right under it, the rest of the letter. The
 * column of the top half, or -1. */
int screen_dropcap(const screen_row *row, const screen_row *next)
{
    int c = 0, i;

    while (c < row->n && row->cells[c] == ' ')
	c++;
    if (c >= row->n || row->cells[c] < 256 || next->n != c + 1
	|| next->cells[c] < 256)
	return -1;
    for (i = 0; i < c; i++)
	if (next->cells[i] != ' ')
	    return -1;
    return c;
}

/* Lay `raw` (`len` bytes, as cap.raw holds them) out as the screen's rows,
 * the text in colours `plain` until a colour code, into *rowsp, and return
 * how many. Each cell keeps what codes named of its colours: `named` has
 * that for each CAP_ATTR in turn (cap.rnamed), or is NULL for none.
 * A row that fills the screen's columns ends there, and a line feed
 * straight after it ends nothing more (the cursor waits at the edge). */
int screen_layout(const char *raw, size_t len, const char *named,
		  uchar plain, screen_row **rowsp)
{
    screen_row *rows = NULL;
    int nrows = 0, col = 0, open = 0;
    uchar attr = plain, names = 0;
    size_t i;

    for (i = 0; i < len; i++)
    {
	uchar c = (uchar)raw[i];
	unsigned short cell;

	if (c == (uchar)CAP_ATTR && i + 1 < len)
	{
	    attr = (uchar)raw[++i];
	    names = named ? (uchar)*named++ : 0;
	    continue;
	}
	if (c == '\b')
	{
	    if (col > 0)
		col--;
	    continue;
	}
	if (c == '\n' || (open && col == SCREEN_COLS))
	{
	    /* the row ends: a line feed, or a character with the row full */
	    if (!open && !screen_row_open(&rows, &nrows))
		break;
	    screen_row_close(&rows[nrows - 1], col, plain);
	    rows[nrows - 1].fed = c == '\n';
	    open = 0;
	    col = 0;
	    if (c == '\n')
		continue;
	}
	if (c == (uchar)CAP_GLYPH && i + 1 < len)
	    cell = (unsigned short)(256 + (uchar)raw[++i]);
	else
	    cell = c;
	if (!open)
	{
	    if (!screen_row_open(&rows, &nrows))
		break;
	    open = 1;
	}
	rows[nrows - 1].attrs[col] = attr;
	rows[nrows - 1].named[col] = names;
	rows[nrows - 1].cells[col++] = cell;
    }
    if (open)
	screen_row_close(&rows[nrows - 1], col, plain);
    *rowsp = rows;
    return nrows;
}

/* A row's length without its trailing spaces, coloured or not. */
int row_text_len(const screen_row *row)
{
    int n = row->n;

    while (n > 0 && row->cells[n - 1] == ' ')
	n--;
    return n;
}

/* The spaces before a row's text; its length if it has none. */
static int row_lead(const screen_row *row)
{
    int lead = 0, n = row_text_len(row);

    while (lead < n && row->cells[lead] == ' ')
	lead++;
    return lead;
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
    int n = row_text_len(next), lead = row_lead(next), word = lead;

    while (word < n && next->cells[word] != ' ')
	word++;
    return !word_would_fit(word - lead, SCREEN_COLS - row_text_len(row));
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
    if (row->cells[lead] >= 256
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
	if ((row->cells[i] == '.' || row->cells[i] == '!'
	     || row->cells[i] == '?')
	    && row->cells[i - 1] != ' '
	    && (i + 1 == n || row->cells[i + 1] == ' '))
	    return 1;
    return 0;
}

/* Whether rows from..to-1 run on as text: rows are filled, more of them
 * than stop short in mid sentence (a narrow column, as Evil Realm's
 * justified one, is laid out), no two in a row are items, and a sentence
 * ends in them. A title page's long lines
 * fill their rows too, with no sentence in them (Subsunk's "BY PETER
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
	else if (n && rows[k].cells[n - 1] != '.' && rows[k].cells[n - 1] != '!'
		 && rows[k].cells[n - 1] != '?' && rows[k].cells[n - 1] != ':'
		 && rows[k].cells[n - 1] != '-')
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
    if (from > 0)
	for (n = 0; n < lead && n < rows[from - 1].n; n++)
	    if (rows[from - 1].cells[n] >= 256)
		return 0;
    /* or beside one (Paradise in Microdot's pictures at the right) */
    for (other = from; other < to; other++)
	for (n = 0; n < rows[other].n; n++)
	    if (rows[other].cells[n] >= 256)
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

/* Whether the text captured is laid out with spaces as a screen of its own:
 * rows of text with columns blank on both sides of them, centred or set in.
 * Blizzard Pass on the C64 pads every line of its title page out to the 40
 * columns, centring most of them. Two such rows are enough in a description
 * (`loose`), where spaces in a paper of the game's own count as text. A
 * message has to pass rows_set_in(), and there such spaces still end a row
 * blank: Twelve Days' title page is a message on green, every row padded
 * out to the edge. */
int screen_laid_out(int loose)
{
    screen_row *rows = NULL;
    int nrows = screen_layout(cap.raw.buf, cap.raw.len, cap.rnamed.buf,
			      plain_attr(), &rows), r;
    int text = 0, set = 0, set_plain = 0, chars = 0;

    for (r = 0; r < nrows; r++)
    {
	int n = row_text_len(&rows[r]), lead = 0;

	if (rows[r].n > 0 && rows[r].n <= SCREEN_COLS - 2
	    && rows[r].cells[0] == ' ' && rows[r].cells[1] == ' ')
	    set_plain++;
	if (!n)
	    continue;
	while (rows[r].cells[lead] == ' ')
	    lead++;
	text++;
	chars += n - lead;
	if (lead < 2)
	    continue;
	if (n <= SCREEN_COLS - 2)
	    set++;
    }
    free(rows);
    return loose ? set_plain >= 2 : rows_set_in(text, set, chars);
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

/* Whether the row has a graphic in column i. */
static int row_graphic_at(const screen_row *row, int i)
{
    return i >= 0 && i < row->n && row->cells[i] >= 256;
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

    if (to - from < 2 || row_graphic_at(other, from - 1)
	|| row_graphic_at(other, to))
	return 0;
    for (i = from; i < to; i++)
	if (!row_graphic_at(other, i))
	    return 0;
    for (i = 0; i < other->n; i++)
	if (other->cells[i] < 256 && is_letter((char)other->cells[i]))
	    return 0;
    for (i = 0; i < from; i++)
	letters += row->cells[i] < 256 && is_letter((char)row->cells[i]);
    return letters > 0;
}

/* Whether row r is text: not set in, unless as running text is
 * (row_indented), its graphics, if any, uncoloured and fewer than its
 * letters (Custerd's Quest's quotes round "Great"). Letters may be
 * coloured, as they print as plain text: Subsunk's on the C64 are reversed,
 * a grey panel under the room's picture. Graphics that are half of a
 * picture two rows tall (graphics_paired) have to stay over the other
 * half: Eurorun's "Cicirun by" has the top of its maker's badge after it,
 * and the bottom is on the next row. */
int row_prose(const screen_row *rows, int nrows, int r, uchar plain)
{
    const screen_row *row = &rows[r];
    int i, n = row_text_len(row), letters = 0, graphics = 0;

    if (n >= 2 && row->cells[0] == ' ' && row->cells[1] == ' '
	&& !row_indented(rows, nrows, r))
	return 0;
    for (i = 0; i < n; i++)
	if (row->cells[i] >= 256)
	{
	    if (cell_coloured(row->attrs[i], plain))
		return 0;
	    if (!row_graphic_at(row, i - 1))	/* the first of a run */
	    {
		int to = i;

		while (row_graphic_at(row, to))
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
    return r >= 0 && r + 1 < nrows && screen_dropcap(&rows[r], &rows[r + 1]) >= 0;
}

/* The first of the rows of text, and blank rows, that end the screen, after
 * its last picture or row set in; nrows if there are none. The Black
 * Jewel's living room follows the game's title, and Subsunk's rooms their
 * pictures. */
int screen_prose_start(const screen_row *rows, int nrows, uchar plain)
{
    int r = nrows, i;

    while (r > 0 && (rows[r - 1].n == 0 || row_prose(rows, nrows, r - 1, plain))
	   && !rows_dropcap(rows, nrows, r - 2) && !rows_dropcap(rows, nrows, r - 1))
	r--;
    for (i = r; i < nrows && rows[i].n == 0; i++)
	;
    return i < nrows ? r : nrows;	/* only blank rows: none */
}

/* Whether a row's last `n` cells end in an abbreviation, such as De Vises
 * Sten's "f.d.", rather than a sentence: a full stop two cells before the
 * last. */
int abbreviation(const screen_row *row, int n)
{
    return n >= 3 && row->cells[n - 3] == '.';
}

/* Whether a row ends a word with a hyphen: it is held back, to be printed
 * as hyphen_join() says if the next row goes on with the word. */
int row_hyphen(const screen_row *row, int n)
{
    return n >= 2 && row->cells[n - 1] == '-' && row->cells[n - 2] < 256
	&& is_letter((char)row->cells[n - 2]);
}

/* The letters of a row's cells from `from` on, or back from `from`. */
int row_word(const screen_row *row, int n, int from, int back, char *w)
{
    int len = 0, i = from;

    while (i >= 0 && i < n && len < 39 && row->cells[i] < 256
	   && is_word_char((char)row->cells[i]))
    {
	w[len++] = (char)row->cells[i];
	i += back ? -1 : 1;
    }
    for (i = 0; back && i < len / 2; i++)
    {
	char t = w[i];

	w[i] = w[len - 1 - i];
	w[len - 1 - i] = t;
    }
    return len;
}

/* A framed initial: a box of graphics at the start of row `r` and the rows
 * under it, `w` columns wide and `h` rows tall, its top and bottom rows all
 * graphics and its sides graphics, with what is inside them (a letter), and
 * no graphic right after it. De Vises Sten starts its opening and its prompts
 * with a letter in a frame three rows tall, the text set in beside it. */
int screen_box(const screen_row *rows, int nrows, int r, int *w, int *h)
{
    int width = 0, k, c;

    while (width < rows[r].n && rows[r].cells[width] >= 256)
	width++;
    if (width < 2 || width > 5)
	return 0;		/* an initial, not a frame round the screen */
    for (k = r + 1; k < nrows; k++)
    {
	const screen_row *row = &rows[k];

	if (row->n < width || row->cells[0] < 256 || row->cells[width - 1] < 256
	    || (row->n > width && row->cells[width] >= 256))
	    return 0;
	for (c = 0; c < width && row->cells[c] >= 256; c++)
	    ;
	if (c == width)
	    break;		/* the bottom */
    }
    if (k >= nrows || k - r + 1 < 3 || k - r + 1 > 5)
	return 0;
    *w = width;
    *h = k - r + 1;
    return 1;
}

/* Whether a row has a graphic. */
static int row_has_graphic(const screen_row *row)
{
    int i;

    for (i = 0; i < row->n; i++)
	if (row->cells[i] >= 256)
	    return 1;
    return 0;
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

	if (cell >= 256)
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
static int screen_margin_art(const screen_row *rows, int nrows, int r,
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
    if (art < 4 || graphics < 2 * art || beside < 2 || hi - lo < 1
	|| (r > 0 && row_has_graphic(&rows[r - 1]))
	|| (end < nrows && row_has_graphic(&rows[end])))
	return 0;		/* part of a bigger picture (Gize's speaker) */
    *col = lo;
    *w = hi - lo + 1;
    *h = end - r;
    return 1;
}

/* Whether cell i of a row is a graphic. */
static int cell_graphic(const screen_row *row, int i)
{
    return i >= 0 && i < row->n && row->cells[i] >= 256;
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
	    || glyph_uni((uchar)(row->cells[ends[i]] - 256)))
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
static int screen_frame_art(const screen_row *rows, int nrows, int r)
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

	    if (cell >= 256)
		pieces += !glyph_uni((uchar)(cell - 256));
	    else
		letters += isalpha(cell) != 0;
	}
    return pieces >= 2 && letters >= 2 ? k : r;
}

/* The row after the paragraph round a framed initial `w` columns wide and
 * `h` rows tall at row r: the rows under it that are set in by its width
 * go on with the text beside it. */
static int screen_box_end(const screen_row *rows, int nrows, int r, int w,
			  int h)
{
    int end = r + h, c;

    while (end < nrows && rows[end].n > w)
    {
	for (c = 0; c < w && rows[end].cells[c] == ' '; c++)
	    ;
	if (c < w)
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
static int screen_text_end(const screen_row *rows, int nrows, int r,
			   int limit, uchar plain)
{
    int end, i;

    if (r > 0 && (row_has_coloured_graphic(&rows[r - 1], plain)
		  || rows_dropcap(rows, nrows, r - 1)))
	return r;
    for (end = r; end < limit && rows[end].n != 0
		  && row_prose(rows, nrows, end, plain)
		  && !rows_dropcap(rows, nrows, end); end++)
    {
	for (i = 0; i < rows[end].n; i++)
	    if (rows[end].cells[i] >= 256)
		return r;
    }
    if (end - r < 2 || !rows_run_on(rows, r, end)
	|| (end < nrows && row_has_coloured_graphic(&rows[end], plain)))
	return r;
    return end;
}

/* How the screen's rows divide: rows of text at the start that run on as
 * text, before its first picture or row set in (Twelve Days' courtyard,
 * above a row of hearts drawn with its font), those at the end
 * (screen_prose_start), and between them the rows printed as the screen
 * shows them, spans of the kinds screen_span() gives. */
void screen_plan(const screen_row *rows, int nrows, uchar plain, int glyphs,
		 struct screen_plan *plan)
{
    int head, text = 0;

    plan->prose = screen_prose_start(rows, nrows, plain);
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
 * A framed initial (screen_box) is drawn in the margin, with the rows beside
 * and under it as a paragraph round it. A run of rows with colours in it is
 * drawn as one picture, at the Spectrum's proportions, unless it goes on
 * into the rows of text next to it (Hampstead's frame round its title):
 * then each row is printed as those are, cell by cell, so that they meet.
 * A frame round the screen drawn with the pieces of a picture
 * (screen_frame_art) is one picture as well, the text inside it with it.
 * Rows of text that run on (screen_text_end), up to row `limit`, are
 * printed as running text.
 * A drop cap is drawn as one picture hanging from its row, which takes the
 * place of the row of its lower half. Any other row is printed as it is. */
void screen_span(const screen_row *rows, int nrows, uchar plain, int page,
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
    if (!(skip & 1u << ROWS_BOX) && screen_box(rows, nrows, r, &span->w, &span->h))
    {
	span->kind = ROWS_BOX;
	span->to = screen_box_end(rows, nrows, r, span->w, span->h);
	return;
    }
    if (!(skip & 1u << ROWS_MARGIN)
	&& screen_margin_art(rows, nrows, r, plain, &span->col, &span->w,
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
	&& (end = screen_frame_art(rows, nrows, r)) > r)
    {
	span->kind = ROWS_FRAME;
	span->to = end;
	return;
    }
    end = screen_text_end(rows, nrows, r, limit, plain);
    if (end > r)
    {
	span->kind = ROWS_PROSE;
	span->to = end;
	return;
    }
    if (r + 1 < nrows)
	span->cap = screen_dropcap(&rows[r], &rows[r + 1]);
    span->kind = span->cap >= 0 ? ROWS_DROPCAP : ROWS_PLAIN;
    span->to = span->cap >= 0 ? r + 2 : r + 1;
}

/* A kind's name, for the raw log and layoutcheck. */
const char *rows_kind_name(enum rows_kind kind)
{
    static const char *const names[] = {
	"blank", "box", "picture", "dropcap", "plain", "prose", "margin",
	"frame"
    };

    return (unsigned)kind < sizeof names / sizeof *names ? names[kind] : "?";
}
