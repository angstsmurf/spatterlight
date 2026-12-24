/* output.h: the game's characters, one at a time, as the Spectrum prints
 * them (output.c).
 *
 * A character reaches the window through up to four layers. Each passes
 * what it keeps to the one below it:
 *
 *   text_char (text.c)	A byte of the game's encoded text. The decoder
 *			text_init() chose turns it into characters and
 *			passes them to opch32() or opgfx().
 *   opch32, opgfx	A character as the game's runtime prints it. They
 *   (output.c)		count the screen's columns (xpos) and fold repeated
 *			spaces and line feeds. They hold back a hyphen or a
 *			space at a row's end until they know what it is.
 *			They feed probe(), the next part (part_text), the
 *			raw log and cap.raw. Everything the game PRINTs
 *			comes through here.
 *   put_ch, put_str,	Text past the Spectrum's screen: into the running
 *   put_line_break	text while a description is captured, else to the
 *   (capture.c)		window.
 *			The interpreter's own text inside a description
 *			goes here, such as listat()'s indent, so that it is
 *			not folded and takes no columns. put_line_break()
 *			also ends the row in cap.raw.
 *   out_char,		Straight to the current window, decoded by
 *   out_string		char_uni(). Never captured. For the interpreter's
 *   (screen.c)		text outside any description, such as the input
 *			prompt and yesno()'s "[yn]".
 *
 * put_ch, put_str and out_char flush what opch32() holds back (op_flush)
 * before they print, so text keeps its order. Text that goes round opch32()
 * leaves xpos and the spacing unchanged. A caller that should change them
 * sets them itself, as yesno() does with op_at_line_start().
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_OUTPUT_H
#define UNQUILL_OUTPUT_H

#include "unquill.h"

void opch32(char);
void opgfx(uchar);		/* graphics character 128-164, inline */
void op_flush(void);		/* what opch32 holds back */
void op_pad_row(void);		/* spaces to the row's end */
void raw_log(char ch);		/* see UNQUILL_RAWLOG */
void raw_log_mark(const char *what);	/* see UNQUILL_RAWLOG */

int op_linefeeds(void);		/* the line feeds opch32() last printed in a row */
void pad_reset(void);		/* forget the rows padded with spaces */

/* Where opch32() is on the row, and what it last printed, to be put back
 * after printing that is not the story's (a probe, the status bar). */
struct column
{
    char xpos;
    int space, linefeed, keep_space;
};
struct column op_column_save(void);
void op_column_restore(struct column c);

/* A line of the interpreter's own has ended the row, as a line feed would
 * have. */
void op_at_line_start(void);

/* Printing goes on from column `col` of a row, after nothing (the status
 * bar's text). */
void op_at_column(int col);

/* A text whose columns are counted from 0 starts here: if the row already
 * has text, its leading space is kept (oneitem). */
void op_text_from_column_0(void);

#endif /* UNQUILL_OUTPUT_H */
