/* screen.c: the location's description, and messages, as the screen.
 *
 * A description is captured (capture.c), and printed laid out as the
 * game's screen when it has graphics characters in it, or is laid out with
 * spaces: its rows (rows.c) by the kinds layout.c finds them to be.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "capture.h"
#include "chars.h"
#include "charset.h"
#include "colours.h"
#include "glyphs.h"
#include "layout.h"
#include "output.h"
#include "probe.h"
#include "rows.h"
#include "screen.h"
#include "settings.h"
#include "text.h"
#include "words.h"
#include "zxfind.h"

/* The status grid: at no height, to measure the grid font by, until the
 * game has a status line (status_grid). Shared with picwin.c, which splits
 * this window's parent to place the picture window above the whole text
 * stack. */
winid_t statuswin = NULL;

/* Text to the current window: the game's bytes as the characters they
 * stand for (char_uni), so a KOI-7 game shows Cyrillic. */
void out_char(uchar c)
{
    op_flush();
    screen_flush();
    glk_put_char_uni(char_uni(c));
}

void out_string(const char *s)
{
    while (*s)
	out_char((uchar)*s++);
}

/* --- The rows, printed --------------------------------------------------- */

/* Rows of text among those shown as the screen has them are printed as the
 * story is, between these two, in a paragraph of their own; `beside` if it
 * flowed round a picture in the margin. */
static void prose_begin(void)
{
    glk_set_style(style_Normal);
}

static void prose_end(int beside)
{
    if (beside)
	glk_window_flow_break(mainwin);
    glk_set_style(style_Preformatted);
}

/* Print graphic g of a row as a picture of its cell, or if it can't be
 * drawn (no glyph pictures, as in Gargoyle) as the line or block character
 * it is, or else the nearest ASCII. Of a row printed `as_screen`, one that
 * is such a character is printed as it, in the font's columns; as a space
 * for VoiceOver, which would read the lines' names out. */
static void put_graphic(uchar g, int as_screen)
{
    glui32 u = glyph_uni(g);

    if (as_screen && u)
	glk_put_char_uni(voiceover() ? ' ' : u);
    else if (draw_glyph_cell(g))
	;
    else if (u && !voiceover())
	glk_put_char_uni(u);
    else
	out_char((uchar)glyph_ascii(g));
}

/* Print columns `from` to `to` - 1 of a row in their colours. */
static void row_cells_print(const screen_row *row, int from, int to,
			    int as_screen)
{
    int i;

    for (i = from; i < to; i++)
    {
	colour_text(row->attrs[i], row->named[i]);
	if (cell_is_graphic(row->cells[i]))
	    put_graphic(cell_glyph(row->cells[i]), as_screen);
	else
	    out_char((uchar)row->cells[i]);
    }
}

/* Print a row; a drop cap at column `dropcap` has `bottom` as its lower half.
 * The cells cell_in_picture() names are drawn in their colours, as a
 * picture of each cell. Letters, and spaces outside pictures, stay text,
 * without their colours, and graphics outside them are drawn in the text's
 * colours. */
static void screen_row_print(const screen_row *row, int dropcap, uchar bottom,
			     uchar plain)
{
    /* Trailing spaces were kept for their colour, which text hasn't. */
    int i, n = row_text_len(row), last = row_picture_end(row, n, plain);

    for (i = 0; i < n; i++)
    {
	colour_text(row->attrs[i], row->named[i]);
	if (i == dropcap ? draw_dropcap(cell_glyph(row->cells[i]), bottom)
	    : cell_in_picture(row, i, last, plain)
	      && draw_colour_cells(row, 1, i, 1, plain, i <= last))
	    continue;
	row_cells_print(row, i, i + 1, 1);
    }
    colour_plain();
    out_char('\n');
}

/* Print what joins a word that `prev` breaks with a hyphen to the rest of
 * it, which starts `row` at column `from`: a hyphen that starts the row as
 * well (Subsunk's "majest-" "-ically") is left out. Returns the column the
 * row goes on from. */
static int print_broken_word(const screen_row *prev, const screen_row *row,
			     int from)
{
    char left[SCREEN_COLS_MAX], right[SCREEN_COLS_MAX];
    int prev_n = row_text_len(prev), n = row_text_len(row), ll, rl, before;
    unsigned facts = 0;

    if (from < n && row->cells[from] == '-')
    {
	facts |= HYPHEN_TWICE;
	from++;
    }
    ll = row_word(prev, prev_n, prev_n - 2, 1, left);
    rl = row_word(row, n, from, 0, right);
    before = prev_n - 2 - ll;
    if (before >= 0 && prev->cells[before] == '-')
	facts |= HYPHEN_BEFORE;
    if (from + rl < n && row->cells[from + rl] == '-')
	facts |= HYPHEN_AFTER;
    if (from < n && cell_is_graphic(row->cells[from]))
	facts |= HYPHEN_TO_GRAPHIC;
    out_string(hyphen_at_row_end(left, ll, right, rl, facts));
    return from;
}

/* Print rows of text as running text, each joined to the one before it as
 * row_join() says; one set in runs on without its margin. A hyphen that ends
 * a row is held until the next row tells what it is. With `trim`, the rows
 * are set in beside a picture in the margin, and start at their text. Blank
 * rows between text are one blank line, as are those before it if rows were
 * printed above (`printed`). */
static void screen_print_prose(const screen_row *rows, int from, int nrows,
			       int printed, int trim)
{
    int r, blank = 0, held = 0;
    const screen_row *prev = NULL;

    for (r = from; r < nrows; r++)
    {
	const screen_row *row = &rows[r];
	int n = row_text_len(row), skip = trim ? row_lead_from(row, n, 0) : 0;

	colour_plain();		/* what goes between the rows */
	if (n == 0)
	{
	    blank = prev != NULL || printed;
	    continue;
	}
	if (blank)
	{
	    if (held)
		out_char('-');
	    out_string(prev ? "\n\n" : "\n");
	}
	else if (prev)
	    switch (row_join(prev, row, skip))
	    {
	    case JOIN_LINE:
		out_string(held ? "-\n" : "\n");
		break;
	    case JOIN_SPACE:
		out_char(' ');
		skip = row_lead_from(row, n, skip);
		break;
	    case JOIN_HYPHEN:	/* Regno di Ghorr's "appiso- " "  lato" */
		skip = print_broken_word(prev, row, row_lead_from(row, n, skip));
		break;
	    }
	blank = 0;
	held = row_hyphen(row, n);
	row_cells_print(row, skip, n - held, 0);
	prev = row;
    }
    colour_plain();
    if (held)
	out_char('-');
}

/* A copy of `n` rows, to be changed and freed; NULL if out of memory. */
static screen_row *rows_copy(const screen_row *rows, int n)
{
    screen_row *copy = malloc(sizeof *copy * (size_t)n);

    return copy ? memcpy(copy, rows, sizeof *copy * (size_t)n) : NULL;
}

/* Print the framed initial `span` (a ROWS_BOX) as a picture in the left
 * margin, and the text beside and under it, set in by its width, as a
 * paragraph flowing round it. Returns 0 if the picture can't be drawn. */
static int screen_print_box(const screen_row *rows, const struct rows_span *span,
			    uchar plain)
{
    const screen_row *box = rows + span->from;
    int n = span->to - span->from, w = span->w, h = span->h, k, c;
    screen_row *para = rows_copy(box, n);	/* the text without the box */

    if (!para)
	return 0;
    for (k = 0; k < h; k++)
	for (c = 0; c < w; c++)
	    para[k].cells[c] = ' ';
    colour_plain();
    if (!draw_colour_margin(box, h, 0, w, plain))
    {
	free(para);
	return 0;
    }
    prose_begin();
    for (k = 0; k < h && row_text_len(&para[k]) == 0; k++)
	out_char('\n');	/* the frame's top, with nothing beside it */
    if (voiceover())		/* the letter, which VoiceOver can't see */
	for (int i = 1; i < h - 1; i++)
	    for (c = 1; c < w - 1; c++)
		if (!cell_is_graphic(box[i].cells[c]) && box[i].cells[c] != ' ')
		    out_char((uchar)box[i].cells[c]);
    screen_print_prose(para, k, n, 0, 1);
    out_char('\n');
    prose_end(1);
    free(para);
    return 1;
}

/* Print the picture `span` (a ROWS_MARGIN) in the left margin, and each
 * row's text beside it on a line of its own, as the screen sets it: 24
 * Horas's credits, one centred line to every other row. Returns 0 if the
 * picture can't be drawn. */
static int screen_print_margin(const screen_row *rows,
			       const struct rows_span *span, uchar plain)
{
    int r, n;

    colour_plain();
    if (!draw_colour_margin(rows + span->from, span->h, span->col, span->w,
			    plain))
	return 0;
    prose_begin();
    for (r = span->from; r < span->to; r++)
    {
	n = row_text_len(&rows[r]);
	row_cells_print(&rows[r], row_lead_from(&rows[r], n,
						span->col + span->w), n, 0);
	colour_plain();
	out_char('\n');
    }
    prose_end(1);
    return 1;
}

/* Print the frame `span` (a ROWS_FRAME) as one picture. On a Spectrum
 * screen whose plain ink is its paper (99Y's 00), what the text drew
 * without setting a colour, the frame, its inverse bars and the bright 99,
 * shows in the ink the database starts the runner with, as on the screen.
 * Returns 0 if it can't be drawn. */
static int screen_print_frame(const screen_row *rows,
			      const struct rows_span *span, uchar plain)
{
    int n = span->to - span->from, r, c, drawn;
    screen_row *frame = rows_copy(rows + span->from, n);

    if (!frame)
	return 0;
    if (arch == ARCH_SPECTRUM && attr_ink(plain) == attr_paper(plain))
	for (r = 0; r < n; r++)
	    for (c = 0; c < frame[r].n; c++)
		if (attr_ink(frame[r].attrs[c]) == attr_ink(plain)
		    && attr_paper(frame[r].attrs[c]) == attr_paper(plain))
		    frame[r].attrs[c] = (uchar)((frame[r].attrs[c] & ~ATTR_INK)
						| attr_ink(screen_colours));
    colour_plain();
    drawn = draw_colour_cells(frame, n, 0, SCREEN_COLS, plain, 1);
    free(frame);
    if (drawn)
	out_char('\n');
    return drawn;
}

/* Print a span of rows as layout_span() says; 0 if it is a picture that
 * can't be drawn. */
static int screen_print_span(const screen_row *rows,
			     const struct rows_span *span, uchar plain)
{
    const screen_row *row = &rows[span->from];

    switch (span->kind)
    {
    case ROWS_BOX:
	return screen_print_box(rows, span, plain);
    case ROWS_MARGIN:
	return screen_print_margin(rows, span, plain);
    case ROWS_FRAME:
	return screen_print_frame(rows, span, plain);
    case ROWS_PICTURE:
	colour_plain();
	if (!draw_colour_cells(row, span->to - span->from, 0, SCREEN_COLS,
			       plain, 1))
	    return 0;
	out_char('\n');
	return 1;
    case ROWS_DROPCAP:
	screen_row_print(row, span->cap,
			 cell_glyph(row[1].cells[span->cap]), plain);
	return 1;
    case ROWS_PROSE:
	prose_begin();
	screen_print_prose(rows, span->from, span->to, 0, 0);
	out_char('\n');
	prose_end(0);
	return 1;
    default:
	screen_row_print(row, -1, 0, plain);
	return 1;
    }
}

/* With UNQUILL_LAYOUTLOG set to a file, each screen laid out is written to
 * it, as layoutcheck (test/layoutcheck.c) reads it: what the classifier in
 * layout.c is given. The machine, the plain colours, whether it has
 * graphics, the C64's paper, whether VoiceOver is on; each graphic's
 * character as glyph_uni() gives it (0 if it has none), which depends on
 * the game's font; cap.raw in hex. */
static void layout_log(uchar plain)
{
    static struct env_log layout = { .var = "UNQUILL_LAYOUTLOG", .mode = "w" };
    FILE *log = env_log(&layout);
    char seen[256] = { 0 };
    size_t i;

    if (!log)
	return;
    fprintf(log, "screen %d %02x %d %x %d\nuni", arch, plain, cap.glyphs != 0,
	    arch == ARCH_C64 ? c64_paper() : 0, voiceover());
    for (i = 0; i + 1 < cap.raw.len; i++)
	if (cap.raw.buf[i] == CAP_ATTR)
	    i++;
	else if (cap.raw.buf[i] == CAP_GLYPH)
	{
	    uchar ch = (uchar)cap.raw.buf[++i];

	    if (!seen[ch])
		fprintf(log, " %02x=%lx", ch, (unsigned long)glyph_uni(ch));
	    seen[ch] = 1;
	}
    fputs("\nraw ", log);
    for (i = 0; i < cap.raw.len; i++)
	fprintf(log, "%02x", (uchar)cap.raw.buf[i]);
    fputs("\n", log);
    fflush(log);
}

/* A CPC description laid out as the screen waits to be printed until
 * something else is printed or the game waits for the player: an INK
 * changes the colour a pen shows over the whole screen at once, and Sub
 * Sunk sets pen 3 to pastel yellow just after it describes its first room.
 * The cells keep their pens (cap.raw) until then. */
static int screen_pending;

/* Print rows as the screen shows them: those layout_plan() says run on
 * as text as prose, the rest in the Preformatted style, span by span
 * (layout_span). A span that can't be drawn is printed as the next kind it
 * can be. Blank rows between them stay, one at most in a row; none lead or
 * trail. */
static void print_screen(const screen_row *rows, int nrows, uchar plain)
{
    int r, blanks = 0, printed = 0;
    struct layout_plan plan;
    struct rows_span span;

    layout_log(plain);
    layout_plan(rows, nrows, plain, cap.glyphs, &plan);
    if (plan.head)
    {
	screen_print_prose(rows, 0, plan.head, 0, 0);
	out_char('\n');
	printed = 1;
    }
    glk_set_style(style_Preformatted);
    for (r = plan.head; r < plan.prose; r = span.to)
    {
	unsigned skip = 0;

	layout_span(rows, nrows, plain, plan.page, plan.prose, r, 0, &span);
	if (span.kind == ROWS_BLANK)
	{
	    blanks = printed;
	    continue;
	}
	if (blanks)
	    out_char('\n');
	blanks = 0;
	while (!screen_print_span(rows, &span, plain))
	{
	    skip |= 1u << span.kind;
	    layout_span(rows, nrows, plain, plan.page, plan.prose, r, skip,
			&span);
	}
	if (rows_kind_is_art(span.kind) && plan.prose < span.to)
	    plan.prose = span.to;	/* it ran into the text */
	printed = 1;
    }
    glk_set_style(style_Normal);
    if (plan.prose < nrows)
    {
	screen_print_prose(rows, plan.prose, nrows, printed, 0);
	out_char('\n');
    }
    colour_plain();
    out_char('\n');
}

/* What was captured, as the screen's rows (rows_lay_out), to be freed. */
static int capture_rows(uchar plain, screen_row **rows)
{
    return rows_lay_out(cap.raw.buf, cap.raw.len, cap.rnamed.buf, plain, rows);
}

/* A CPC description laid out as the screen waits to be printed until
 * something else is printed or the game waits for the player: an INK
 * changes the colour a pen shows over the whole screen at once, and Sub
 * Sunk sets pen 3 to pastel yellow just after it describes its first room.
 * The cells keep their pens (cap.raw) until then. */
static int screen_pending;

void screen_flush(void)
{
    op_flush();
    if (!screen_pending)
	return;
    screen_pending = 0;
    if (mainwin)
    {
	screen_row *rows = NULL;
	uchar plain = plain_attr();
	int nrows = capture_rows(plain, &rows);

	glk_set_window(mainwin);	/* status_bar() flushes before it */
	print_screen(rows, nrows, plain);
	free(rows);
    }
}

/* CLS: the window cleared, after what is waiting to be printed. */
void clrscr(void)
{
    screen_flush();	/* shown, if only until it is cleared */
    colour_window_clear(mainwin);
}

/* Open the status grid above mainwin if it isn't open. With no rows it is
 * only there to measure the grid font (describe_end). Given rows, it is
 * set to that height even if it is already open (status_bar), and it
 * keeps them: a description doesn't take the line away. */
static void status_grid(glui32 rows)
{
    winid_t parent;

    if (!statuswin)
    {
	if (mainwin)
	    statuswin = glk_window_open(mainwin, winmethod_Above | winmethod_Fixed,
					rows, wintype_TextGrid, 0);
    }
    else if (rows && (parent = glk_window_get_parent(statuswin)))
	glk_window_set_arrangement(parent, winmethod_Above | winmethod_Fixed,
				   rows, statuswin);
}

/* The location's description, captured between describe_begin() and
 * describe_end(), is printed in the buffer when the game describes the
 * location, as the screen shows it: one with graphics characters, or one
 * laid out with spaces (description_laid_out), on the screen's 32 or 40 columns.
 * A text grid can't show the pictures, so the grid is kept at no height,
 * only to measure the grid font that the graphics cells are sized by
 * (glyph_cell_size). */
void describe_begin(void)
{
    op_flush();
    screen_flush();
    pad_reset();
    capture_begin();
    raw_log_mark("begin");
}

void describe_end(void)
{
    screen_row *rows = NULL;
    uchar plain = plain_attr();
    int nrows;

    capture_stop();
    xpos = 0;		/* buffer output that follows starts at column 0 */

    status_grid(0);
    if (!mainwin)
	return;
    glk_set_window(mainwin);
    nrows = capture_rows(plain, &rows);
    if (cap.glyphs || description_laid_out(rows, nrows))
    {
	raw_log_mark("screen");
	if (arch == ARCH_CPC)
	    screen_pending = 1;	/* printed with the inks it is shown in */
	else
	    print_screen(rows, nrows, plain);
    }
    else if (text_len())
    {
	/* Its line feeds at the end become one blank line, as after the
	 * game's other messages. */
	while (text_last() == '\n' || text_last() == ' ')
	    text_unput();
	text_print();
	out_string("\n\n");
    }
    free(rows);
}

/* A status line the game draws at the top of the screen, as `print` prints
 * it, starting at column `col`: Bajke's clock, which its runner prints in
 * TURNS with an AT 0,1. It goes in the status grid, given a row for it, and
 * the story is left as it was. */
void status_bar(void (*print)(void), int col)
{
    Capture saved;
    struct column was = op_column_save();

    screen_flush();
    capture_push(&saved);
    op_at_column(col);
    print();
    capture_stop();
    op_column_restore(was);

    status_grid(1);
    if (statuswin)
    {
	glk_set_window(statuswin);
	colour_window_clear(statuswin);
	glk_window_move_cursor(statuswin, (glui32)col, 0);
	text_print();
	glk_set_window(mainwin);
    }
    capture_pop(&saved);
}

static void print_message(uchar n)
{
    oneitem(msgtab, n);
}

/* Print a message, `print` printing number `n`. One with a picture in it,
 * two graphics characters side by side, is laid out as the Spectrum's
 * screen, as a description with graphics is: Sub Sunk's map is rows of 16
 * graphics on yellow, each row ended by the 32 columns, which as running
 * text ran into one another, and De Vises Sten's prompts start with a letter
 * in a frame of graphics three rows tall. A graphic on its own among
 * letters stays in the running text. So is a message laid out with spaces,
 * as a description is (message_laid_out): Twelve Days' title page is a
 * message of centred rows, with blank rows between them. */
static void laid_out(void (*print)(uchar), uchar n)
{
    Capture saved;
    screen_row *rows = NULL;
    uchar plain;
    int nrows, screen, saved_xpos = xpos;

    if (cap.on || !mainwin)
    {
	print(n);
	return;
    }
    screen_flush();
    probe(print, n);
    if (!probe_glyph_run && !probe_set_in)
    {
	print(n);
	return;
    }

    /* Capture it as a description is, in buffers of its own. */
    capture_push(&saved);
    raw_log_mark("begin");
    print(n);
    capture_stop();

    plain = plain_attr();
    nrows = capture_rows(plain, &rows);
    screen = cap.glyphs || message_laid_out(rows, nrows);
    if (screen)
	raw_log_mark("screen");
    if (screen && saved_xpos)
	out_char('\n');	/* laid out from a line of its own */
    if (screen)
	print_screen(rows, nrows, plain);
    else
	text_print();
    free(rows);
    capture_pop(&saved);
    if (screen)
	op_at_line_start();	/* it ended with its line, and a blank one */
}

/* MESSAGE n. */
void message(uchar n)
{
    laid_out(print_message, n);
}

/* A system message. */
void sysmess(uchar n)
{
    laid_out(sysmess_text, n);
}
