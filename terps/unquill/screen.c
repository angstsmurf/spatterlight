/* screen.c: the location's description, and messages, as the screen.
 *
 * A description is captured, and printed laid out as the Spectrum's
 * screen when it has graphics characters in it.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include "unquill.h"
#include "display.h"

/* --- The location's description ------------------------------------------ *
 * The location description and the list of objects present are captured and
 * then printed in the main buffer, laid out as the Spectrum's screen when
 * they have graphics characters in them (status_end). */

/* A text grid kept at no height, to measure the grid font by. Shared with
 * illustrator.c, which splits this window's parent to place the picture
 * window above the whole text stack. */
winid_t statuswin = NULL;

/* While capturing, description output produced through put_ch()/put_str() (and
 * therefore through opch32(), oneitem() and listat()) is collected into capbuf
 * instead of being sent to a window, ready to be laid out. */
int    status_capture = 0;
char  *capbuf = NULL;
size_t caplen = 0;
static size_t capcap = 0;

/* A graphics character is kept in capbuf as CAP_GLYPH and its code (see
 * display.h). */
int    cap_glyphs = 0;

/* The colours PRINT is using, as kept with CAP_ATTR (see display.h). */
uchar  cap_attr = 0x38;

/* The same description as the characters reached opch32() and opgfx(),
 * before its spaces and line feeds were folded: such a description is laid
 * out on the Spectrum's 32 columns (The Boggit centres its lines with spaces
 * and PRINT-comma tabs and stacks glyphs into letters two rows tall), so it is
 * printed as that screen. */
static char  *rawbuf = NULL;
static size_t rawlen = 0, rawcap = 0;

void cap_putc(char c)
{
    if (caplen + 1 >= capcap)
    {
	size_t ncap = capcap ? capcap * 2 : 256;
	char *nb = realloc(capbuf, ncap);
	if (!nb)
	    return;
	capbuf = nb;
	capcap = ncap;
    }
    capbuf[caplen++] = c;
}

/* Routed output primitives: when capturing, divert to capbuf; otherwise behave
 * exactly like the underlying Glk calls. opch32() and listat() use these so
 * that normal (non-description) output is unaffected. */
void put_ch(char c)
{
    if (status_capture)
	cap_putc(c);
    else
	glk_put_char(c);
}

void put_str(char *s)
{
    if (status_capture)
	while (*s)
	    cap_putc(*s++);
    else
	glk_put_string(s);
}


/* A line break of the interpreter's own, such as after each object listed:
 * a description laid out as the Spectrum's screen gets it too, where the game
 * starts each object on a line of its own (Sub Sunk's locker room). */
void put_line_break(void)
{
    if (status_capture)
	raw_putc('\n');
    put_ch('\n');
}

void raw_putc(char c)
{
    if (rawlen + 1 >= rawcap)
    {
	size_t ncap = rawcap ? rawcap * 2 : 256;
	char *nb = realloc(rawbuf, ncap);
	if (!nb)
	    return;
	rawbuf = nb;
	rawcap = ncap;
    }
    rawbuf[rawlen++] = c;
}

/* The screen's own colours, ATTR_P as the snapshot left it, without flash:
 * those of text that no colour code has touched. */
static uchar plain_attr(void)
{
    return arch == ARCH_SPECTRUM ? (zmem(23693) & 0x7F) : 0x38;
}

void opattr(uchar code, uchar value)
{
    uchar a = cap_attr;

    switch (code)
    {
    case 0x10: if (value < 8) a = (uchar)((a & ~0x07) | value); break;
    case 0x11: if (value < 8) a = (uchar)((a & ~0x38) | value << 3); break;
    case 0x13: if (value < 2) a = (uchar)((a & ~0x40) | value << 6); break;
    case 0x14: if (value < 2) a = (uchar)((a & ~0x80) | value << 7); break;
    default: return;	/* flash, over, and 8 and 9 (transparent, contrast) */
    }
    if (a == cap_attr)
	return;
    cap_attr = a;
    if (status_capture)
    {
	raw_putc(CAP_ATTR);
	raw_putc((char)a);
    }
}


void status_begin(void)
{
    pad_reset();
    caplen = 0;
    rawlen = 0;
    cap_glyphs = 0;
    cap_attr = plain_attr();
    status_capture = 1;
}

/* Whether a cell has a paper of its own: its paper, or with inverse its ink,
 * is another colour than the screen's paper. Brightness doesn't count: Sub
 * Sunk prints its text on bright white, on a screen of white. Nor does ink: a
 * graphic on the screen's paper is drawn in the text colour, which shows on
 * any theme, where its own ink might not. */
int cell_coloured(uchar attr, uchar plain)
{
    return ((attr >> 7 & 1 ? attr : attr >> 3) & 7) != (plain >> 3 & 7);
}

/* Whether a cell's ink, as shown, is not the text's: Sub Sunk's torn map
 * piece is yellow teeth, INVERSE, on the white paper. */
static int cell_inked(uchar attr, uchar plain)
{
    return ((attr >> 7 & 1 ? attr >> 3 : attr) & 7) != (plain & 7);
}

static int voiceover(void);

/* Whether a row is a picture drawn in colours: graphics and spaces, some of
 * them on coloured paper or in a coloured ink. Letters on the plain colours
 * keep a row text, so that it can still be read (The Boggit's credits, Bored
 * of the Rings' runes). Coloured letters among at least twice as many
 * coloured graphics are a label painted in the picture (Sub Sunk's "COLD
 * ROOM" sign, the "N" on its map), unless VoiceOver is on: then the row is
 * printed cell by cell, its letters as text. */
static int row_coloured(const screen_row *row, uchar plain)
{
    int i, coloured = 0, letters = 0, graphics = 0;

    for (i = 0; i < row->n; i++)
    {
	int c = cell_coloured(row->attrs[i], plain);

	if (row->cells[i] < 256 && row->cells[i] != ' ')
	{
	    if (!c || voiceover())
		return 0;
	    letters++;
	}
	else if (row->cells[i] >= 256 && (c || cell_inked(row->attrs[i], plain)))
	{
	    graphics++;
	    c = 1;
	}
	if (c)
	    coloured = 1;
    }
    return coloured && letters * 2 <= graphics;
}

static int row_has_coloured_graphic(const screen_row *row, uchar plain)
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
static int screen_dropcap(const screen_row *row, const screen_row *next)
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

/* Whether VoiceOver is running: then letters stay text, which it can read,
 * even inside a picture. */
static int voiceover(void)
{
#ifdef SPATTERLIGHT
    return gli_voiceover_on;
#else
    return 0;
#endif
}

/* Print a row; a drop cap at column `cap` has `bottom` as its lower half. A
 * graphic with a paper of its own is drawn in its colours, as a picture of
 * the cell. So is every coloured cell, and every graphic, up to the last
 * cell of a picture beside the text (Sub Sunk's locker room), the graphics
 * on the screen's paper too, as part of the picture, and its letters too,
 * unless VoiceOver is on. A space in the screen's
 * paper is left as text is, on the window's background (inside Hampstead's
 * frame). Letters, and spaces
 * outside pictures, stay text, without their colours. */
static void screen_row_print(const screen_row *row, int cap, uchar bottom,
			     uchar plain)
{
    int i, n = row->n, last = -1, run;

    while (n > 0 && row->cells[n - 1] == ' ')
	n--;			/* kept for their colour, which text hasn't */
    /* The picture's last cell: the end of a run of coloured cells that
     * starts with a graphic. Coloured text not joined to one stays text
     * (Bored of the Rings' "* Part 3 *"). */
    for (i = 0, run = 0; i < n; i++)
	if (!cell_coloured(row->attrs[i], plain))
	    run = 0;
	else if (run || row->cells[i] >= 256)
	{
	    run = 1;
	    last = i;
	}
    for (i = 0; i < n; i++)
    {
	unsigned short cell = row->cells[i];
	int coloured = cell_coloured(row->attrs[i], plain);

	if (i != cap
	    && (cell >= 256 ? coloured || i <= last
		: coloured && i <= last && (cell == ' ' || !voiceover()))
	    && draw_colour_cells(row, 1, i, 1, plain, i <= last))
	    ;
	else if (cell < 256)
	    glk_put_char((uchar)cell);
	else if (i == cap && draw_dropcap((uchar)(cell - 256), bottom))
	    ;
	else if (!draw_glyph_cell((uchar)(cell - 256)))
	    glk_put_char('?');
    }
    glk_put_char('\n');
}

/* Lay rawbuf out as the screen's rows, into *rowsp, and return how many.
 * A row that fills the screen's columns ends there, and a line feed
 * straight after it ends nothing more (the cursor waits at the edge). */
static int screen_layout(screen_row **rowsp, uchar plain)
{
    screen_row *rows = NULL;
    int nrows = 0, col = 0, open = 0;
    uchar attr = plain;
    size_t i;

    for (i = 0; i < rawlen; i++)
    {
	uchar c = (uchar)rawbuf[i];
	unsigned short cell;

	if (c == (uchar)CAP_ATTR && i + 1 < rawlen)
	{
	    attr = (uchar)rawbuf[++i];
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
	    open = 0;
	    col = 0;
	    if (c == '\n')
		continue;
	}
	if (c == (uchar)CAP_GLYPH && i + 1 < rawlen)
	    cell = (unsigned short)(256 + (uchar)rawbuf[++i]);
	else
	    cell = c;
	if (!open)
	{
	    if (!screen_row_open(&rows, &nrows))
		break;
	    open = 1;
	}
	rows[nrows - 1].attrs[col] = attr;
	rows[nrows - 1].cells[col++] = cell;
    }
    if (open)
	screen_row_close(&rows[nrows - 1], col, plain);
    *rowsp = rows;
    return nrows;
}

/* Whether the description is laid out with spaces as a screen of its own:
 * two rows or more of text with columns blank on both sides of it, centred
 * or set in. Blizzard Pass on the C64 pads every line of its title page out
 * to the 40 columns, centring most of them. */
static int screen_laid_out(void)
{
    screen_row *rows = NULL;
    int nrows = screen_layout(&rows, plain_attr()), r, set = 0;

    for (r = 0; r < nrows; r++)
	if (rows[r].n > 0 && rows[r].n <= SCREEN_COLS - 2
	    && rows[r].cells[0] == ' ' && rows[r].cells[1] == ' ')
	    set++;
    free(rows);
    return set >= 2;
}

/* Print rawbuf as the screen's rows, in the Preformatted style. Blank rows
 * between text stay, one at most in a row; none lead or trail. A drop cap is
 * drawn as one picture hanging from its row, which grows to take the place
 * of the row of its lower half. */
static void status_print_screen(void)
{
    screen_row *rows = NULL;
    uchar plain = plain_attr();
    int nrows = screen_layout(&rows, plain), r, blanks = 0, printed = 0;

    glk_set_style(style_Preformatted);
    for (r = 0; r < nrows; r++)
    {
	int cap = -1;

	if (rows[r].n == 0)
	{
	    blanks = printed;
	    continue;
	}
	if (blanks)
	    glk_put_char('\n');
	blanks = 0;
	if (row_coloured(&rows[r], plain))
	{
	    /* A run of rows with colours in it is drawn as one picture, at
	     * the Spectrum's proportions, unless it goes on into the rows of
	     * text next to it (Hampstead's frame round its title): then each
	     * row is printed as those are, cell by cell, so that they meet. */
	    int end = r + 1;

	    while (end < nrows && row_coloured(&rows[end], plain))
		end++;
	    if (!(r > 0 && row_has_coloured_graphic(&rows[r - 1], plain))
		&& !(end < nrows && row_has_coloured_graphic(&rows[end], plain))
		&& draw_colour_cells(&rows[r], end - r, 0, SCREEN_COLS, plain, 1))
	    {
		glk_put_char('\n');
		r = end - 1;
		printed = 1;
		continue;
	    }
	}
	if (r + 1 < nrows)
	    cap = screen_dropcap(&rows[r], &rows[r + 1]);
	screen_row_print(&rows[r], cap,
			 cap >= 0 ? (uchar)(rows[r + 1].cells[cap] - 256) : 0,
			 plain);
	if (cap >= 0)
	    r++;		/* the drop cap's lower half is drawn */
	printed = 1;
    }
    glk_set_style(style_Normal);
    glk_put_char('\n');
    free(rows);
}

/* The location's description, captured between status_begin() and
 * status_end(), is printed in the buffer when the game describes the
 * location, as the screen shows it: one with graphics characters, or one laid
 * out with spaces (screen_laid_out), on the screen's 32 or 40 columns. A text grid can't show the pictures, so the grid is kept
 * at no height, only to measure the grid font that the graphics cells are
 * sized by (glyph_cell_size). */
void status_end(void)
{
    status_capture = 0;
    xpos = 0;		/* buffer output that follows starts at column 0 */

    if (!statuswin && mainwin)
	statuswin = glk_window_open(mainwin, winmethod_Above | winmethod_Fixed,
				    0, wintype_TextGrid, 0);
    if (!mainwin)
	return;
    glk_set_window(mainwin);
    if (cap_glyphs || screen_laid_out())
	status_print_screen();
    else if (capbuf && caplen)
    {
	/* Its line feeds at the end become one blank line, as after the
	 * game's other messages. */
	while (caplen && (capbuf[caplen - 1] == '\n' || capbuf[caplen - 1] == ' '))
	    caplen--;
	cap_putc('\0');
	glk_put_string(capbuf);
	glk_put_string("\n\n");
    }
}

static void print_message(uchar n)
{
    oneitem(msgtab, n);
}

/* Print message `n`. One with a picture in it, two graphics characters side
 * by side, is laid out as the Spectrum's screen, as a description with
 * graphics is: Sub Sunk's map is rows of 16 graphics on yellow, each row
 * ended by the 32 columns, which as running text ran into one another. A
 * graphic on its own among letters, such as an accented letter, stays in the
 * running text. */
void message(uchar n)
{
    char *sraw = rawbuf, *scap = capbuf;
    size_t srawlen = rawlen, srawcap = rawcap, scaplen = caplen, scapcap = capcap;
    int sglyphs = cap_glyphs;
    uchar sattr = cap_attr;

    if (arch != ARCH_SPECTRUM || status_capture || !mainwin)
    {
	print_message(n);
	return;
    }
    probe(print_message, n);
    if (!probe_glyph_run)
    {
	print_message(n);
	return;
    }

    /* Capture it as a description is, in buffers of its own: the
     * description's are kept for laying it out again. */
    rawbuf = capbuf = NULL;
    rawlen = rawcap = caplen = capcap = 0;
    cap_glyphs = 0;
    cap_attr = plain_attr();
    status_capture = 1;
    print_message(n);
    status_capture = 0;

    if (cap_glyphs)
	status_print_screen();
    else if (capbuf)
    {
	cap_putc('\0');
	glk_put_string(capbuf);
    }
    free(rawbuf);
    free(capbuf);
    rawbuf = sraw;
    rawlen = srawlen;
    rawcap = srawcap;
    capbuf = scap;
    caplen = scaplen;
    capcap = scapcap;
    cap_glyphs = sglyphs;
    cap_attr = sattr;

    /* The screen's last row has ended its line. */
    xpos = 0;
    op_space = 0;
    op_linefeed = 1;
}
