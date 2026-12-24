/* rows.c: a screen's rows, and what is in one: the text captured from a
 * description or a message (cap.raw) laid out as the screen's rows of cells
 * (rows_lay_out), the colours a cell shows, and a row's words, spaces and
 * graphics. layout.c tells from these what the rows are.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <ctype.h>
#include <stdlib.h>

#include "unquill.h"
#include "capture.h"
#include "chars.h"
#include "colours.h"
#include "glyphs.h"
#include "rows.h"
#include "settings.h"

/* A cell's colours as shown, from its attribute (cap.attr): the one place
 * that knows what the byte means on each machine.
 *
 * On the Spectrum it is FBPPPIII: flash (here, inverse), bright, paper and
 * ink. On the CPC, PPPIII as pens 0 to 3; the pens' colours are the INKs
 * (colours.c), and bits 6 and 7 are never set. On the C64, the ink in the
 * low nybble and bit 7 for reverse; the paper is the screen's
 * (c64_paper). Inverse, or reverse, swaps ink and paper. */
struct cell_look cell_look(uchar attr)
{
    struct cell_look look;
    uchar t;

    look.bright = (attr & ATTR_BRIGHT) != 0;
    if (arch == ARCH_C64)
    {
	look.ink = attr & ATTR_C64_INK;
	look.paper = c64_paper();
	look.bright = 0;
    }
    else
    {
	look.ink = attr_ink(attr);
	look.paper = attr_paper(attr);
    }
    if (attr & ATTR_INVERSE)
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
 * and "|" between rows of graphics, and printed as text those rows would be
 * a different width from the rest. Lines and shading in a coloured ink are a
 * frame, not a picture (frame_glyph). */
int row_coloured(const screen_row *row, uchar plain)
{
    int i, coloured = 0, letters = 0, graphics = 0;

    for (i = 0; i < row->n; i++)
    {
	int c = cell_coloured(row->attrs[i], plain);

	if (!cell_is_graphic(row->cells[i]) && row->cells[i] != ' ')
	{
	    if (!c && ispunct(row->cells[i]) && !voiceover())
		continue;	/* a line drawn with "/" and "|" (Sub Sunk) */
	    if (!c || voiceover())
		return 0;
	    letters++;
	}
	else if (cell_is_graphic(row->cells[i])
		 && (c || (cell_inked(row->attrs[i], plain)
			   && !frame_glyph(cell_glyph(row->cells[i])))))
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
	else if (run || cell_is_graphic(row->cells[i]))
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

    if (cell_is_graphic(row->cells[i]))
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

/* Whether a row has a graphic on a paper of its own. */
int row_has_coloured_graphic(const screen_row *row, uchar plain)
{
    int i;

    for (i = 0; i < row->n; i++)
	if (cell_is_graphic(row->cells[i]) && cell_coloured(row->attrs[i], plain))
	    return 1;
    return 0;
}

/* Add an empty row; 0 if out of memory. */
static int row_open(screen_row **rows, int *nrows)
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
static void row_close(screen_row *row, int col, uchar plain)
{
    row->n = col;
    while (row->n > 0 && row->cells[row->n - 1] == ' '
	   && !cell_coloured(row->attrs[row->n - 1], plain))
	row->n--;
}

/* Lay `raw` (`len` bytes, as cap.raw holds them) out as the screen's rows,
 * the text in colours `plain` until a colour code, into *rowsp, and return
 * how many. Each cell keeps what codes named of its colours: `named` has
 * that for each CAP_ATTR in turn (cap.rnamed), or is NULL for none.
 * A row that fills the screen's columns ends there, and a line feed
 * straight after it ends nothing more (the cursor waits at the edge). */
int rows_lay_out(const char *raw, size_t len, const char *named,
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
	    if (!open && !row_open(&rows, &nrows))
		break;
	    row_close(&rows[nrows - 1], col, plain);
	    rows[nrows - 1].fed = c == '\n';
	    open = 0;
	    col = 0;
	    if (c == '\n')
		continue;
	}
	if (c == (uchar)CAP_GLYPH && i + 1 < len)
	    cell = graphic_cell((uchar)raw[++i]);
	else
	    cell = c;
	if (!open)
	{
	    if (!row_open(&rows, &nrows))
		break;
	    open = 1;
	}
	rows[nrows - 1].attrs[col] = attr;
	rows[nrows - 1].named[col] = names;
	rows[nrows - 1].cells[col++] = cell;
    }
    if (open)
	row_close(&rows[nrows - 1], col, plain);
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

/* The first of a row's columns `from` to n - 1 that is not a space, or n. */
int row_lead_from(const screen_row *row, int n, int from)
{
    while (from < n && row->cells[from] == ' ')
	from++;
    return from;
}

/* The spaces before a row's text; its length if it has none. */
int row_lead(const screen_row *row)
{
    return row_lead_from(row, row_text_len(row), 0);
}

/* The length of the word at column `lead` of a row of `n` columns: 0 if
 * there is none. */
int row_first_word(const screen_row *row, int n, int lead)
{
    int end = lead;

    while (end < n && row->cells[end] != ' ')
	end++;
    return end - lead;
}

/* Whether cell i of a row is a graphic. */
int cell_graphic(const screen_row *row, int i)
{
    return i >= 0 && i < row->n && cell_is_graphic(row->cells[i]);
}

/* Whether a row has a graphic in columns `from` to `to` - 1. */
int row_has_graphic(const screen_row *row, int from, int to)
{
    int i;

    for (i = from; i < to && i < row->n; i++)
	if (cell_is_graphic(row->cells[i]))
	    return 1;
    return 0;
}

/* Whether a row's text, `n` cells long, ends in an abbreviation, such as
 * De Vises Sten's "f.d.", rather than a sentence: a full stop two cells
 * before the last. */
int abbreviation(const screen_row *row, int n)
{
    return n >= 3 && row->cells[n - 3] == '.';
}

/* Whether a row ends a word with a hyphen: it is held back, to be printed
 * as hyphen_at_row_end() says if the next row goes on with the word. */
int row_hyphen(const screen_row *row, int n)
{
    return n >= 2 && row->cells[n - 1] == '-'
	&& !cell_is_graphic(row->cells[n - 2])
	&& is_letter((char)row->cells[n - 2]);
}

/* The letters of a row's cells from `from` on, or back from `from`, into w
 * (SCREEN_COLS_MAX of them at most); how many. */
int row_word(const screen_row *row, int n, int from, int back, char *w)
{
    int len = 0, i = from;

    while (i >= 0 && i < n && len < SCREEN_COLS_MAX
	   && !cell_is_graphic(row->cells[i])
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
