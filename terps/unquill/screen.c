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
 * therefore through opch32(), oneitem() and listat()) is collected into
 * cap.text instead of being sent to a window, ready to be laid out. A
 * graphics character is kept as CAP_GLYPH and its code, and a colour code in
 * cap.raw as CAP_ATTR and the attribute (see display.h). Such a description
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

void sb_putc(strbuf *sb, char c)
{
    if (sb->len + 1 >= sb->cap)
    {
	size_t ncap = sb->cap ? sb->cap * 2 : 256;
	char *nb = realloc(sb->buf, ncap);
	if (!nb)
	    return;
	sb->buf = nb;
	sb->cap = ncap;
    }
    sb->buf[sb->len++] = c;
}

/* Routed output primitives: when capturing, divert to cap.text.buf; otherwise behave
 * exactly like the underlying Glk calls. opch32() and listat() use these so
 * that normal (non-description) output is unaffected. */
void put_ch(char c)
{
    op_flush();
    if (cap.on)
	sb_putc(&cap.text, c);
    else
	out_char(c);
}

void put_str(char *s)
{
    op_flush();
    if (cap.on)
	while (*s)
	    sb_putc(&cap.text, *s++);
    else
	out_string(s);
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
    return zmem(23693) & 0x7F;
}

/* The C64 screen's paper: the game sets it, from 0x802, as it starts, and
 * the border from 0x803 (Blizzard Pass's $9893). */
uchar c64_paper(void)
{
    return zmem(0x802) & 0x0F;
}

/* PRINT goes on in colours `a`. */
void set_attr(uchar a)
{
    if (a == cap.attr)
	return;
    cap.attr = a;
    if (cap.on)
    {
	sb_putc(&cap.raw, CAP_ATTR);
	sb_putc(&cap.raw, (char)a);
    }
}

void opattr(uchar code, uchar value)
{
    uchar a = cap.attr;

    switch (code)
    {
    case 0x10: if (value < 8) a = (uchar)((a & ~0x07) | value); break;
    case 0x11: if (value < 8) a = (uchar)((a & ~0x38) | value << 3); break;
    case 0x13: if (value < 2) a = (uchar)((a & ~0x40) | value << 6); break;
    case 0x14: if (value < 2) a = (uchar)((a & ~0x80) | value << 7); break;
    default: return;	/* flash, over, and 8 and 9 (transparent, contrast) */
    }
    set_attr(a);
}


void status_begin(void)
{
    op_flush();
    screen_flush();
    pad_reset();
    cap.text.len = 0;
    cap.raw.len = 0;
    cap.glyphs = 0;
    cap.attr = plain_attr();
    cap.on = 1;
    raw_log_mark("begin");
}


/* Whether VoiceOver is running: then letters stay text, which it can read,
 * even inside a picture. */
int voiceover(void)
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
    out_char('\n');
}

/* Print rows of text as running text, as the padding tracker in output.c
 * would have: a row runs on into the next unless a line feed ended it, or
 * it ends a sentence with three columns or more to spare, or the next row's
 * first word and a space would have fitted in it with a column to spare.
 * A word broken with a hyphen at a row's end is joined, keeping the hyphen
 * as hyphen_join() says, and leaving out one that starts the next row
 * as well (Subsunk's "majest-" "-ically"). Blank rows between text are one blank line, as are those before it if
 * rows were printed above (`printed`). */
static void screen_print_prose(const screen_row *rows, int from, int nrows,
			       int printed, int trim)
{
    int r, i, n, word, spare, blank = 0, prev_n = 0, skip, held = 0;
    const screen_row *prev = NULL;

    for (r = from; r < nrows; r++)
    {
	const screen_row *row = &rows[r];

	n = row_text_len(row);
	skip = 0;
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

	    spare = SCREEN_COLS - prev_n;
	    for (word = skip; word < n && row->cells[word] != ' '; word++)
		;
	    word -= skip;
	    if (prev->fed || word_would_fit(word, spare)
		|| (spare >= 3 && ends_sentence(last)
		    && !(last == '.' && abbreviation(prev, prev_n))))
		out_string(held ? "-\n" : "\n");
	    else if (held)
	    {
		char left[40], right[40];
		int ll, rl;

		int dash;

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
		out_char(' ');
	}
	blank = 0;
	held = row_hyphen(row, n);
	for (i = skip; i < n - held; i++)
	    if (row->cells[i] < 256)
		out_char((uchar)row->cells[i]);
	    else if (!draw_glyph_cell((uchar)(row->cells[i] - 256)))
		glk_put_char_uni((uchar)glyph_ascii((uchar)(row->cells[i] - 256)));
	prev = row;
	prev_n = n;
    }
    if (held)
	out_char('-');
}

/* Print the framed initial at row `r`, `w` by `h`, as a picture in the
 * left margin, and the text beside and under it, set in by its width, as a
 * paragraph flowing round it. Returns the row after the paragraph, or r if
 * the picture can't be drawn. */
static int screen_print_box(const screen_row *rows, int nrows, int r, int w,
			    int h, uchar plain)
{
    screen_row *para;
    int end = r + h, k, c;

    while (end < nrows && rows[end].n > w)
    {
	for (c = 0; c < w && rows[end].cells[c] == ' '; c++)
	    ;
	if (c < w)
	    break;
	end++;
    }
    para = malloc(sizeof *para * (size_t)(end - r));
    if (!para)
	return r;
    memcpy(para, rows + r, sizeof *para * (size_t)(end - r));
    for (k = 0; k < h; k++)
	for (c = 0; c < w; c++)
	    para[k].cells[c] = ' ';
    if (!draw_colour_margin(rows + r, h, 0, w, plain))
    {
	free(para);
	return r;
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
    return end;
}

/* Print cap.raw.buf as the screen's rows, in the Preformatted style. Blank rows
 * between text stay, one at most in a row; none lead or trail. A drop cap is
 * drawn as one picture hanging from its row, which grows to take the place
 * of the row of its lower half. */
static void status_print_screen(void)
{
    screen_row *rows = NULL;
    uchar plain = plain_attr();
    int nrows = screen_layout(cap.raw.buf, cap.raw.len, plain, &rows), r, blanks = 0, printed = 0;
    int prose = screen_prose_start(rows, nrows, plain), bw, bh, next;
    int page = !cap.glyphs && rows_page(rows, nrows, plain);
    int head, text = 0;

    /* Rows of text that start the screen run on as text too, before its
     * first picture or row set in: Twelve Days' courtyard, above a row of
     * hearts drawn with its font. */
    for (head = 0; head < prose && (rows[head].n == 0 || row_prose(&rows[head], plain))
	 && !rows_dropcap(rows, nrows, head); head++)
	text += rows[head].n != 0;
    while (head > 0 && rows[head - 1].n == 0)
	head--;
    if (text && head < prose)
    {
	screen_print_prose(rows, 0, head, 0, 0);
	out_char('\n');
	printed = 1;
    }
    else
	head = 0;
    glk_set_style(style_Preformatted);
    for (r = head; r < prose; r++)
    {
	int cap = -1;

	if (rows[r].n == 0 || (page && row_blank(&rows[r])))
	{
	    blanks = printed;
	    continue;
	}
	if (blanks)
	    out_char('\n');
	blanks = 0;
	if (screen_box(rows, nrows, r, &bw, &bh)
	    && (next = screen_print_box(rows, nrows, r, bw, bh, plain)) > r)
	{
	    r = next - 1;
	    if (prose < next)
		prose = next;
	    printed = 1;
	    continue;
	}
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
		out_char('\n');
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
    if (prose < nrows)
    {
	screen_print_prose(rows, prose, nrows, printed, 0);
	out_char('\n');
    }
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
	status_print_screen();
    }
}

/* The location's description, captured between status_begin() and
 * status_end(), is printed in the buffer when the game describes the
 * location, as the screen shows it: one with graphics characters, or one laid
 * out with spaces (screen_laid_out), on the screen's 32 or 40 columns. A text grid can't show the pictures, so the grid is kept
 * at no height, only to measure the grid font that the graphics cells are
 * sized by (glyph_cell_size). */
void status_end(void)
{
    op_flush();
    cap.on = 0;
    xpos = 0;		/* buffer output that follows starts at column 0 */

    if (!statuswin && mainwin)
	statuswin = glk_window_open(mainwin, winmethod_Above | winmethod_Fixed,
				    0, wintype_TextGrid, 0);
    if (!mainwin)
	return;
    glk_set_window(mainwin);
    if (cap.glyphs || screen_laid_out(1))
    {
	raw_log_mark("screen");
	if (arch == ARCH_CPC)
	    screen_pending = 1;	/* printed with the inks it is shown in */
	else
	    status_print_screen();
    }
    else if (cap.text.buf && cap.text.len)
    {
	/* Its line feeds at the end become one blank line, as after the
	 * game's other messages. */
	while (cap.text.len && (cap.text.buf[cap.text.len - 1] == '\n' || cap.text.buf[cap.text.len - 1] == ' '))
	    cap.text.len--;
	sb_putc(&cap.text, '\0');
	out_string(cap.text.buf);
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
    op_flush();
    saved = cap;
    memset(&cap, 0, sizeof cap);
    cap.attr = plain_attr();
    cap.on = 1;
    op_at_column(col);
    print();
    op_flush();
    cap.on = 0;
    op_column_restore(was);

    if (!statuswin && mainwin)
	statuswin = glk_window_open(mainwin, winmethod_Above | winmethod_Fixed,
				    1, wintype_TextGrid, 0);
    else if (statuswin && glk_window_get_parent(statuswin))
	glk_window_set_arrangement(glk_window_get_parent(statuswin),
				   winmethod_Above | winmethod_Fixed, 1, statuswin);
    if (statuswin)
    {
	sb_putc(&cap.text, '\0');
	glk_set_window(statuswin);
	glk_window_clear(statuswin);
	glk_window_move_cursor(statuswin, (glui32)col, 0);
	out_string(cap.text.buf);
	glk_set_window(mainwin);
    }
    free(cap.raw.buf);
    free(cap.text.buf);
    cap = saved;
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

    /* Capture it as a description is, in buffers of its own: the
     * description's are kept for laying it out again. */
    op_flush();
    saved = cap;
    memset(&cap, 0, sizeof cap);
    cap.attr = plain_attr();
    cap.on = 1;
    raw_log_mark("begin");
    print(n);
    op_flush();
    cap.on = 0;

    screen = cap.glyphs || screen_laid_out(0);
    if (screen)
	raw_log_mark("screen");
    if (screen && saved_xpos)
	out_char('\n');	/* laid out from a line of its own */
    if (screen)
	status_print_screen();
    else if (cap.text.buf)
    {
	sb_putc(&cap.text, '\0');
	out_string(cap.text.buf);
    }
    free(cap.raw.buf);
    free(cap.text.buf);
    cap = saved;
    if (screen)
    {
	op_at_line_start();	/* it ended with its line, and a blank one */
    }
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
