/* layout.h: a screen's rows, and what each is (layout.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_LAYOUT_H
#define UNQUILL_LAYOUT_H

#include "unquill.h"
#include "rows.h"

/* Whether row r is text that can run on. */
int row_prose(const screen_row *rows, int nrows, int r, uchar plain);

/* A page coloured edge to edge; the column of a drop cap, or -1; whether
 * rows r, r + 1 hold one; a framed initial at row r, w by h. */
int rows_page(const screen_row *rows, int nrows, uchar plain);
int row_dropcap(const screen_row *row, const screen_row *next);
int rows_dropcap(const screen_row *rows, int nrows, int r);
int span_box(const screen_row *rows, int nrows, int r, int *w, int *h);

/* The first of the rows of text that end the screen, or nrows. */
int layout_prose_start(const screen_row *rows, int nrows, uchar plain);

/* Whether `text` rows, `set` of them set in, `chars` columns of text in
 * all, are laid out as a page. */
int rows_set_in(int text, int set, int chars);

/* The most columns a paragraph is indented by: text set in further is
 * centred, or laid out. */
#define PARAGRAPH_INDENT 5

/* Whether a description, or a message, is laid out with spaces as a screen
 * of its own. */
int description_laid_out(const screen_row *rows, int nrows);
int message_laid_out(const screen_row *rows, int nrows);

/* How a row of running text joins the one before it: on a new line, after a
 * space, or as the rest of a word that `prev` breaks with a hyphen. */
enum row_join { JOIN_LINE, JOIN_SPACE, JOIN_HYPHEN };
enum row_join row_join(const screen_row *prev, const screen_row *row, int skip);

/* How a screen's rows divide (layout_plan): rows [0, head) and [prose,
 * nrows) run on as text; those between are printed as spans of rows. */
struct layout_plan
{
    int head;			/* rows of text that start it, or 0 */
    int prose;			/* the first of those that end it */
    int page;			/* coloured edge to edge (rows_page) */
};

enum rows_kind
{
    ROWS_BLANK,			/* nothing, or only spaces on a page */
    ROWS_BOX,			/* a framed initial, a paragraph round it */
    ROWS_PICTURE,		/* rows with colours, drawn as one picture */
    ROWS_DROPCAP,		/* a drop cap hanging from its row */
    ROWS_PLAIN,			/* a row printed as it is */
    ROWS_PROSE,			/* rows of text that run on */
    ROWS_MARGIN,		/* a picture at the left, text beside it */
    ROWS_FRAME			/* a frame round the screen drawn in pieces
				 * of a picture, one picture with the text
				 * inside it (99Y's title) */
};

/* A span of rows [from, to) of one kind (layout_span). */
struct rows_span
{
    enum rows_kind kind;
    int from, to;
    int w, h;			/* a framed initial's or margin picture's
				 * columns and rows */
    int col;			/* a margin picture's first column */
    int cap;			/* a drop cap's column, or -1 */
};

void layout_plan(const screen_row *rows, int nrows, uchar plain, int glyphs,
		 struct layout_plan *plan);
void layout_span(const screen_row *rows, int nrows, uchar plain, int page,
		 int limit, int r, unsigned skip, struct rows_span *span);
int rows_kind_is_art(enum rows_kind kind);
const char *rows_kind_name(enum rows_kind kind);

#endif /* UNQUILL_LAYOUT_H */
