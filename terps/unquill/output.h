/* output.h: the game's characters, one at a time, as the Spectrum prints
 * them (output.c).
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

extern int op_linefeed;		/* the line feeds opch32() last printed in a row */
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
