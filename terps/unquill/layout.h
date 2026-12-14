/* layout.h: a screen's rows, and what each is (layout.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_LAYOUT_H
#define UNQUILL_LAYOUT_H

#include "unquill.h"
#include "screen.h"

/* Lay raw (as cap.raw holds it) out as the screen's rows, into *rowsp (to
 * be freed); returns how many. `named`, if not NULL, is cap.rnamed for it. */
int screen_layout(const char *raw, size_t len, const char *named,
		  uchar plain, screen_row **rowsp);

/* A cell's colours as shown, inverse or reverse swapping them: the
 * machine's colour numbers (the Spectrum's 0 to 7, the CPC's pens, the
 * C64's 0 to 15), and the Spectrum's brightness. */
struct cell_look
{
    uchar ink, paper, bright;
};
struct cell_look cell_look(uchar attr);

int cell_coloured(uchar attr, uchar plain);	/* a paper of its own */
int row_coloured(const screen_row *row, uchar plain);	/* a picture */
int row_blank(const screen_row *row);		/* only spaces */
int row_has_coloured_graphic(const screen_row *row, uchar plain);
int row_prose(const screen_row *rows, int nrows, int r, uchar plain);	/* running text */
int row_text_len(const screen_row *row);	/* without trailing spaces */
int row_picture_end(const screen_row *row, int n, uchar plain);
int cell_in_picture(const screen_row *row, int i, int last, uchar plain);
int row_hyphen(const screen_row *row, int n);	/* ends "word-" */
int abbreviation(const screen_row *row, int n);	/* ends "f.d." */
int row_word(const screen_row *row, int n, int from, int back, char *w);

/* A page coloured edge to edge; the column of a drop cap, or -1; whether
 * rows r, r + 1 hold one; a framed initial at row r, w by h. */
int rows_page(const screen_row *rows, int nrows, uchar plain);
int screen_dropcap(const screen_row *row, const screen_row *next);
int rows_dropcap(const screen_row *rows, int nrows, int r);
int screen_box(const screen_row *rows, int nrows, int r, int *w, int *h);

/* The first of the rows of text that end the screen, or nrows. */
int screen_prose_start(const screen_row *rows, int nrows, uchar plain);

/* Whether `text` rows, `set` of them set in, `chars` columns of text in
 * all, are laid out as a page. */
int rows_set_in(int text, int set, int chars);

/* The most columns a paragraph is indented by: text set in further is
 * centred, or laid out. */
#define PARAGRAPH_INDENT 5

/* Whether cap.raw is laid out with spaces as a screen of its own. */
int screen_laid_out(int loose);

/* How a screen's rows divide (screen_plan): rows [0, head) and [prose,
 * nrows) run on as text; those between are printed as spans of rows. */
struct screen_plan
{
    int head;			/* rows of text that start it, or 0 */
    int prose;			/* the first of those that end it */
    int page;			/* coloured edge to edge (rows_page) */
};

enum rows_kind
{
    ROWS_BLANK, ROWS_BOX, ROWS_PICTURE, ROWS_DROPCAP, ROWS_PLAIN,
    ROWS_PROSE,			/* rows of text that run on */
    ROWS_MARGIN,		/* a picture at the left, text beside it */
    ROWS_FRAME			/* a frame round the screen drawn in pieces
				 * of a picture, one picture with the text
				 * inside it (99Y's title) */
};

/* A span of rows [from, to) of one kind (screen_span). */
struct rows_span
{
    enum rows_kind kind;
    int from, to;
    int w, h;			/* a framed initial's or margin picture's
				 * columns and rows */
    int col;			/* a margin picture's first column */
    int cap;			/* a drop cap's column, or -1 */
};

void screen_plan(const screen_row *rows, int nrows, uchar plain, int glyphs,
		 struct screen_plan *plan);
void screen_span(const screen_row *rows, int nrows, uchar plain, int page,
		 int limit, int r, unsigned skip, struct rows_span *span);
const char *rows_kind_name(enum rows_kind kind);

#endif /* UNQUILL_LAYOUT_H */
