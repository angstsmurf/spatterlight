/* screen.c: the location's description, and messages, as the screen.
 *
 * A description is captured, and printed laid out as the Spectrum's
 * screen when it has graphics characters in it.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "chars.h"
#include "charset.h"
#include "colours.h"
#include "glyphs.h"
#include "layout.h"
#include "output.h"
#include "probe.h"
#include "screen.h"
#include "settings.h"
#include "text.h"
#include "words.h"
#include "zxfind.h"

/* --- The location's description ------------------------------------------ *
 * The location description and the list of objects present are captured and
 * then printed in the main buffer, laid out as the Spectrum's screen when
 * they have graphics characters in them (describe_end). */

/* A text grid kept at no height, to measure the grid font by. Shared with
 * picwin.c, which splits this window's parent to place the picture
 * window above the whole text stack. */
winid_t statuswin = NULL;

/* While capturing, description output produced through put_ch()/put_str() (and
 * therefore through opch32(), oneitem() and listat()) is collected into
 * cap.text instead of being sent to a window, ready to be laid out. A
 * graphics character is kept as CAP_GLYPH and its code, and a colour code in
 * cap.raw as CAP_ATTR and the attribute (see screen.h). Such a description
 * is laid out on the Spectrum's 32 columns (The Boggit centres its lines with
 * spaces and PRINT-comma tabs and stacks glyphs into letters two rows tall),
 * so it is printed as that screen, from cap.raw. */
Capture cap = { .attr = 0x38 };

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

/* Add c to sb, which grows as it needs to. Out of memory is fatal, as it
 * is in the loader: a capture missing characters would print wrong text. */
void sb_putc(strbuf *sb, char c)
{
    if (sb->len + 1 >= sb->cap)
    {
	size_t ncap = sb->cap ? sb->cap * 2 : 256;
	char *nb = realloc(sb->buf, ncap);

	if (!nb)
	    die("Out of memory.");
	sb->buf = nb;
	sb->cap = ncap;
    }
    sb->buf[sb->len++] = c;
}

/* Put c into sb before the character at `at`, which may be its length. */
void sb_insert(strbuf *sb, size_t at, char c)
{
    sb_putc(sb, c);	/* grow sb by one */
    memmove(sb->buf + at + 1, sb->buf + at, sb->len - 1 - at);
    sb->buf[at] = c;
}

/* Add c to cap.text, its colours to cap.tattr in the same place. */
void text_putc(char c)
{
    sb_putc(&cap.text, c);
    cap.tattr.len = cap.text.len - 1;	/* text may have been cut since */
    sb_putc(&cap.tattr, (char)cap.attr);
    cap.tnamed.len = cap.text.len - 1;
    sb_putc(&cap.tnamed, (char)cap.named);
}

/* Put c into cap.text before the character at `at`, in the colours of the
 * one before it. */
void text_insert(size_t at, char c)
{
    cap.tattr.len = cap.text.len;
    sb_insert(&cap.text, at, c);
    sb_insert(&cap.tattr, at, at ? cap.tattr.buf[at - 1] : (char)cap.attr);
    cap.tnamed.len = cap.text.len - 1;
    sb_insert(&cap.tnamed, at, at ? cap.tnamed.buf[at - 1] : (char)cap.named);
}

/* cap.text as a C string, to print. Its NUL is not counted in its length,
 * so more can be added after it. */
static const char *cap_text_cstr(void)
{
    sb_putc(&cap.text, '\0');
    cap.text.len--;
    return cap.text.buf;
}

/* Print cap.text, in colour mode each character in its colours. A newline
 * goes in the plain colours: on the machines a new line moves the cursor and
 * paints nothing, but in a window it would fill the line's end with the paper
 * colour (King Otto's Quest's red PRESS ANY KEY, which ends without a reset). */
static void print_cap_text(void)
{
    size_t i;

    if (!colour_mode)
    {
	out_string(cap_text_cstr());
	return;
    }
    for (i = 0; i < cap.text.len && cap.text.buf[i]; i++)
    {
	if (cap.text.buf[i] == '\n')
	    colour_plain();
	else if (i < cap.tattr.len)
	    colour_text((uchar)cap.tattr.buf[i], (uchar)cap.tnamed.buf[i]);
	else
	    colour_text(cap.attr, cap.named);
	out_char((uchar)cap.text.buf[i]);
    }
    colour_plain();
}

/* Routed output primitives: when capturing, divert to cap.text.buf; otherwise behave
 * exactly like the underlying Glk calls. opch32() and listat() use these so
 * that normal (non-description) output is unaffected. */
void put_ch(char c)
{
    op_flush();
    if (cap.on)
	text_putc(c);
    else
    {
	if (c == '\n')
	    colour_plain();	/* paints nothing, as in print_cap_text() */
	else
	    colour_text(cap.attr, cap.named);
	out_char(c);
    }
}

void put_str(const char *s)
{
    op_flush();
    if (cap.on)
	while (*s)
	    text_putc(*s++);
    else
    {
	colour_text(cap.attr, cap.named);
	out_string(s);
    }
}

/* A line break of the interpreter's own, such as after each object listed:
 * a description laid out as the Spectrum's screen gets it too, where the game
 * starts each object on a line of its own (Sub Sunk's locker room). */
void put_line_break(void)
{
    if (cap.on)
	sb_putc(&cap.raw, '\n');
    raw_log('\n');
    put_ch('\n');
}

/* The screen's own colours, ATTR_P as the snapshot left it, without flash:
 * those of text that no colour code has touched. On the C64, the ink the
 * game sets before it prints, from 0x801. On the CPC, pen 1 on pen 0, which
 * the runner sets before each text it prints (Sub Sunk's 0x1A6D). */
uchar plain_attr(void)
{
    if (arch == ARCH_C64)
	return zmem(0x801) & 0x0F;
    if (arch == ARCH_CPC)
	return 0x01;
    return zmem(ZX_ATTR_P) & 0x7F;
}

/* The C64 screen's paper: the game sets it, from 0x802, as it starts, and
 * the border from 0x803 (Blizzard Pass's $9893). */
uchar c64_paper(void)
{
    return zmem(0x802) & 0x0F;
}

/* PRINT goes on in colours `a`, codes having named `named` of them. */
static void set_attr_named(uchar a, uchar named)
{
    if (a == cap.attr && named == cap.named)
	return;
    cap.attr = a;
    cap.named = named;
    if (cap.on)
    {
	sb_putc(&cap.raw, CAP_ATTR);
	sb_putc(&cap.raw, (char)a);
	sb_putc(&cap.rnamed, (char)named);
    }
}

void set_attr(uchar a)
{
    set_attr_named(a, cap.named);
}

void attr_reset(void)
{
    set_attr_named(plain_attr(), 0);
}

void opattr(uchar code, uchar value)
{
    uchar a = cap.attr, field;

    switch (code)
    {
    case 0x10: field = 0x07; value = value < 8 ? value : 0xFF; break;
    case 0x11: field = 0x38; value = value < 8 ? (uchar)(value << 3) : 0xFF; break;
    case 0x13: field = 0x40; value = value < 2 ? (uchar)(value << 6) : 0xFF; break;
    case 0x14: field = 0x80; value = value < 2 ? (uchar)(value << 7) : 0xFF; break;
    default: return;	/* flash and over */
    }
    if (value == 0xFF)
	return;		/* 8 and 9 (transparent, contrast) */
    a = (uchar)((a & ~field) | value);
    set_attr_named(a, (uchar)(cap.named | field));
}

void describe_begin(void)
{
    op_flush();
    screen_flush();
    pad_reset();
    cap.text.len = 0;
    cap.raw.len = 0;
    cap.rnamed.len = 0;
    cap.glyphs = 0;
    cap.attr = plain_attr();
    cap.named = 0;
    cap.on = 1;
    raw_log_mark("begin");
}

/* Print a row; a drop cap at column `cap` has `bottom` as its lower half.
 * The cells cell_in_picture() names are drawn in their colours, as a
 * picture of each cell. Letters, and spaces outside pictures, stay text,
 * without their colours, and graphics outside them are drawn in the text's
 * colours. */
static void screen_row_print(const screen_row *row, int cap, uchar bottom,
			     uchar plain)
{
    /* Trailing spaces were kept for their colour, which text hasn't. */
    int i, n = row_text_len(row), last = row_picture_end(row, n, plain);

    for (i = 0; i < n; i++)
    {
	unsigned short cell = row->cells[i];

	colour_text(row->attrs[i], row->named[i]);
	if (i != cap && cell_in_picture(row, i, last, plain)
	    && draw_colour_cells(row, 1, i, 1, plain, i <= last))
	    continue;
	if (cell < 256)
	    out_char((uchar)cell);
	else if (i == cap && draw_dropcap((uchar)(cell - 256), bottom))
	    ;
	else if (glyph_uni((uchar)(cell - 256)))
	    /* As text, in the font's columns; a space for VoiceOver, which
	     * would read the lines' names out. */
	    glk_put_char_uni(voiceover() ? ' ' : glyph_uni((uchar)(cell - 256)));
	else if (!draw_glyph_cell((uchar)(cell - 256)))
	    out_char('?');
    }
    colour_plain();
    out_char('\n');
}

/* Print rows of text as running text, as the padding tracker in output.c
 * would have: a row runs on into the next unless a line feed ended it, or
 * it ends a sentence with three columns or more to spare, or the next row's
 * first word and a space would have fitted in it with a column to spare.
 * A row set in runs on without its margin, unless it is set in two columns
 * further than the one before, as a paragraph's first row is.
 * A word broken with a hyphen at a row's end is joined, keeping the hyphen
 * as hyphen_join() says, and leaving out one that starts the next row as
 * well (Subsunk's "majest-" "-ically"). Blank rows between text are one
 * blank line, as are those before it if rows were printed above
 * (`printed`). */
static void screen_print_prose(const screen_row *rows, int from, int nrows,
			       int printed, int trim)
{
    int r, i, n, word, spare, blank = 0, prev_n = 0, prev_lead = 0, skip;
    int held = 0;
    const screen_row *prev = NULL;

    for (r = from; r < nrows; r++)
    {
	const screen_row *row = &rows[r];

	n = row_text_len(row);
	skip = 0;
	colour_plain();		/* what goes between the rows */
	while (trim && skip < n && row->cells[skip] == ' ')
	    skip++;		/* set in beside a picture in the margin */
	if (n == 0)
	{
	    blank = prev != NULL || printed;
	    continue;
	}
	if (held && blank)
	    out_char('-');
	if (blank)
	    out_string(prev ? "\n\n" : "\n");
	else if (prev)
	{
	    unsigned short last = prev->cells[prev_n - 1];

	    int lead = skip;

	    /* a row set in runs on like any other, without its margin */
	    while (lead < n && row->cells[lead] == ' ')
		lead++;
	    spare = SCREEN_COLS - prev_n;
	    for (word = lead; word < n && row->cells[word] != ' '; word++)
		;
	    word -= lead;
	    if (lead >= prev_lead + 2)
		word = 0;	/* a paragraph's first row, or one centred */
	    for (i = 0; i < n && lead > skip; i++)
		if (row->cells[i] >= 256)
		    word = 0;	/* or one set in beside a graphic */
	    if (prev->fed || word_would_fit(word, spare)
		|| (spare >= 3 && ends_sentence(last)
		    && !(last == '.' && abbreviation(prev, prev_n))))
		out_string(held ? "-\n" : "\n");
	    else if (held)
	    {
		char left[40], right[40];
		int ll, rl, dash;

		while (skip < n && row->cells[skip] == ' ')
		    skip++;	/* Regno di Ghorr's "appiso- " "  lato" */
		dash = skip < n && row->cells[skip] == '-';
		skip += dash;	/* a word broken, joined */
		ll = row_word(prev, prev_n, prev_n - 2, 1, left);
		rl = row_word(row, n, skip, 0, right);
		if (!rl && dash && skip < n && row->cells[skip] == '-')
		    out_char(EM_DASH), out_string(" -");	/* "out-" "---UM." */
		else if (!rl && (dash || (skip < n && row->cells[skip] >= 256)))
		    out_char('-');	/* "ZX-" "-80", or a drawn letter next */
		else if (!rl)
		    out_char(EM_DASH);
		else
		    out_string(hyphen_join(left, ll, right, rl,
			(prev_n - 2 - ll >= 0
			 && prev->cells[prev_n - 2 - ll] == '-')
			| (skip + rl < n && row->cells[skip + rl] == '-') << 1));
	    }
	    else
	    {
		out_char(' ');
		skip = lead;
	    }
	}
	blank = 0;
	held = row_hyphen(row, n);
	for (i = skip; i < n - held; i++)
	    if (colour_text(row->attrs[i], row->named[i]),
		row->cells[i] < 256)
		out_char((uchar)row->cells[i]);
	    else if (!draw_glyph_cell((uchar)(row->cells[i] - 256)))
	    {
		/* Not drawn (no glyph pictures, as in Gargoyle): its line or
		 * block character, else the nearest ASCII. */
		uchar g = (uchar)(row->cells[i] - 256);
		glui32 u = voiceover() ? 0 : glyph_uni(g);

		glk_put_char_uni(u ? u : (uchar)glyph_ascii(g));
	    }
	prev = row;
	prev_n = n;
	for (prev_lead = 0; prev_lead < n && row->cells[prev_lead] == ' ';
	     prev_lead++)
	    ;
    }
    colour_plain();
    if (held)
	out_char('-');
}

/* Print the framed initial `span` (a ROWS_BOX) as a picture in the left
 * margin, and the text beside and under it, set in by its width, as a
 * paragraph flowing round it. Returns 0 if the picture can't be drawn. */
static int screen_print_box(const screen_row *rows, const struct rows_span *span,
			    uchar plain)
{
    screen_row *para;
    int r = span->from, end = span->to, w = span->w, h = span->h, k, c;

    para = malloc(sizeof *para * (size_t)(end - r));
    if (!para)
	return 0;
    memcpy(para, rows + r, sizeof *para * (size_t)(end - r));
    for (k = 0; k < h; k++)
	for (c = 0; c < w; c++)
	    para[k].cells[c] = ' ';
    colour_plain();
    if (!draw_colour_margin(rows + r, h, 0, w, plain))
    {
	free(para);
	return 0;
    }
    glk_set_style(style_Normal);
    for (k = 0; k < h && row_text_len(&para[k]) == 0; k++)
	out_char('\n');	/* the frame's top, with nothing beside it */
    if (voiceover())		/* the letter, which VoiceOver can't see */
	for (int i = r + 1; i < r + h - 1; i++)
	    for (c = 1; c < w - 1; c++)
		if (rows[i].cells[c] < 256 && rows[i].cells[c] != ' ')
		    out_char((uchar)rows[i].cells[c]);
    screen_print_prose(para, k, end - r, 0, 1);
    out_char('\n');
    glk_window_flow_break(mainwin);
    glk_set_style(style_Preformatted);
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
    int r, i, n, end = span->col + span->w;

    colour_plain();
    if (!draw_colour_margin(rows + span->from, span->h, span->col, span->w,
			    plain))
	return 0;
    glk_set_style(style_Normal);
    for (r = span->from; r < span->to; r++)
    {
	n = row_text_len(&rows[r]);
	for (i = end; i < n && rows[r].cells[i] == ' '; i++)
	    ;
	for (; i < n; i++)
	{
	    colour_text(rows[r].attrs[i], rows[r].named[i]);
	    out_char((uchar)rows[r].cells[i]);
	}
	colour_plain();
	out_char('\n');
    }
    glk_window_flow_break(mainwin);
    glk_set_style(style_Preformatted);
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
    screen_row *frame = malloc(sizeof *frame * (size_t)n);

    if (!frame)
	return 0;
    memcpy(frame, rows + span->from, sizeof *frame * (size_t)n);
    if (arch == ARCH_SPECTRUM && (plain & 7) == (plain >> 3 & 7))
	for (r = 0; r < n; r++)
	    for (c = 0; c < frame[r].n; c++)
		if ((frame[r].attrs[c] & 0x3F) == (plain & 0x3F))
		    frame[r].attrs[c] = (uchar)((frame[r].attrs[c] & ~7)
						| (screen_colours & 7));
    colour_plain();
    drawn = draw_colour_cells(frame, n, 0, SCREEN_COLS, plain, 1);
    free(frame);
    if (drawn)
	out_char('\n');
    return drawn;
}

/* Print a span of rows as screen_span() says; 0 if it is a picture that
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
			 (uchar)(row[1].cells[span->cap] - 256), plain);
	return 1;
    case ROWS_PROSE:
	glk_set_style(style_Normal);
	screen_print_prose(rows, span->from, span->to, 0, 0);
	out_char('\n');
	glk_set_style(style_Preformatted);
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

/* Print cap.raw.buf as the screen's rows: those screen_plan() says run on
 * as text as prose, the rest in the Preformatted style, span by span
 * (screen_span). A span that can't be drawn is printed as the next kind it
 * can be. Blank rows between them stay, one at most in a row; none lead or
 * trail. */
static void print_captured_screen(void)
{
    screen_row *rows = NULL;
    uchar plain = plain_attr();
    int nrows = screen_layout(cap.raw.buf, cap.raw.len, cap.rnamed.buf,
			      plain, &rows);
    int r, blanks = 0, printed = 0;
    struct screen_plan plan;
    struct rows_span span;

    layout_log(plain);
    screen_plan(rows, nrows, plain, cap.glyphs, &plan);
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

	screen_span(rows, nrows, plain, plan.page, plan.prose, r, 0, &span);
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
	    screen_span(rows, nrows, plain, plan.page, plan.prose, r, skip,
			&span);
	}
	if ((span.kind == ROWS_BOX || span.kind == ROWS_MARGIN
	     || span.kind == ROWS_PICTURE || span.kind == ROWS_FRAME)
	    && plan.prose < span.to)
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
    free(rows);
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
	glk_set_window(mainwin);	/* status_bar() flushes before it */
	print_captured_screen();
    }
}

/* CLS: the window cleared, after what is waiting to be printed. */
void clrscr(void)
{
    screen_flush();	/* shown, if only until it is cleared */
    colour_window_clear(mainwin);
}

/* Capture output in buffers of its own, keeping the capture under way, if
 * any, in *saved, as capture_pop() gives it back: a description's buffers
 * are kept for laying it out again. */
static void capture_push(Capture *saved)
{
    op_flush();
    *saved = cap;
    memset(&cap, 0, sizeof cap);
    cap.attr = plain_attr();
    cap.on = 1;
}

/* Stop capturing, the buffers kept to be printed. */
static void capture_stop(void)
{
    op_flush();
    cap.on = 0;
}

/* Free the buffers capture_push() began, and go back to *saved. */
static void capture_pop(const Capture *saved)
{
    free(cap.raw.buf);
    free(cap.text.buf);
    free(cap.tattr.buf);
    free(cap.tnamed.buf);
    free(cap.rnamed.buf);
    cap = *saved;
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
 * laid out with spaces (screen_laid_out), on the screen's 32 or 40 columns.
 * A text grid can't show the pictures, so the grid is kept at no height,
 * only to measure the grid font that the graphics cells are sized by
 * (glyph_cell_size). */
void describe_end(void)
{
    capture_stop();
    xpos = 0;		/* buffer output that follows starts at column 0 */

    status_grid(0);
    if (!mainwin)
	return;
    glk_set_window(mainwin);
    if (cap.glyphs || screen_laid_out(1))
    {
	raw_log_mark("screen");
	if (arch == ARCH_CPC)
	    screen_pending = 1;	/* printed with the inks it is shown in */
	else
	    print_captured_screen();
    }
    else if (cap.text.buf && cap.text.len)
    {
	/* Its line feeds at the end become one blank line, as after the
	 * game's other messages. */
	while (cap.text.len && (cap.text.buf[cap.text.len - 1] == '\n'
				|| cap.text.buf[cap.text.len - 1] == ' '))
	    cap.text.len--;
	print_cap_text();
	out_string("\n\n");
    }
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
	print_cap_text();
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
 * as a description is (screen_laid_out): Twelve Days' title page is a
 * message of centred rows, with blank rows between them. */
static void laid_out(void (*print)(uchar), uchar n)
{
    Capture saved;
    int screen, saved_xpos = xpos;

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

    screen = cap.glyphs || screen_laid_out(0);
    if (screen)
	raw_log_mark("screen");
    if (screen && saved_xpos)
	out_char('\n');	/* laid out from a line of its own */
    if (screen)
	print_captured_screen();
    else if (cap.text.buf)
	print_cap_text();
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
