/* rows.h: a screen's rows, and what is in one (rows.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_ROWS_H
#define UNQUILL_ROWS_H

#include "unquill.h"

typedef struct
{
    unsigned short cells[SCREEN_COLS_MAX];	/* characters and graphics */
    uchar attrs[SCREEN_COLS_MAX];		/* each cell's attribute, as cap.attr */
    uchar named[SCREEN_COLS_MAX];		/* and what codes named of it, as
						 * cap.named */
    int n;				/* its length, trailing spaces dropped */
    int fed;				/* whether a line feed ended it */
} screen_row;

/* A cell of a row: a character's code, or CELL_GRAPHIC and a graphic's. */
#define CELL_GRAPHIC 256

static inline int cell_is_graphic(unsigned short cell)
{
    return cell >= CELL_GRAPHIC;
}

static inline uchar cell_glyph(unsigned short cell)	/* the graphic's code */
{
    return (uchar)(cell - CELL_GRAPHIC);
}

static inline unsigned short graphic_cell(uchar glyph)
{
    return (unsigned short)(CELL_GRAPHIC + glyph);
}

/* Lay raw (as cap.raw holds it) out as the screen's rows, into *rowsp (to
 * be freed); returns how many. `named`, if not NULL, is cap.rnamed for it. */
int rows_lay_out(const char *raw, size_t len, const char *named,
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
int row_text_len(const screen_row *row);	/* without trailing spaces */
int row_lead(const screen_row *row);		/* the spaces before its text */
int row_lead_from(const screen_row *row, int n, int from);
int row_first_word(const screen_row *row, int n, int lead);	/* its length */
int cell_graphic(const screen_row *row, int i);	/* whether cell i is one */
int row_has_graphic(const screen_row *row, int from, int to);
int row_picture_end(const screen_row *row, int n, uchar plain);
int cell_in_picture(const screen_row *row, int i, int last, uchar plain);
int row_hyphen(const screen_row *row, int n);	/* ends "word-" */
int abbreviation(const screen_row *row, int n);	/* ends "f.d." */
/* The letters from `from` on, or back from it, into w (SCREEN_COLS_MAX). */
int row_word(const screen_row *row, int n, int from, int back, char *w);

#endif /* UNQUILL_ROWS_H */
