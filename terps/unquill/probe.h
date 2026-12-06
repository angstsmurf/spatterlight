/* probe.h: printing nothing, to see what would be printed (probe.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_PROBE_H
#define UNQUILL_PROBE_H

#include "unquill.h"

int sysmess_has_letters(uchar);	/* 0: a marker of no words */

extern int probe_glyph_run;	/* probe(): two graphics characters in a row */
extern int probe_set_in;	/* probe(): the text is laid out as a page */

/* Run `print` on `n` printing nothing, to see what it would print. */
void probe(void (*print)(uchar), uchar n);

/* A character, or a graphics character, for opch32() or opgfx(): taken
 * and counted while probing (returns 1), else left to print (0). */
int probe_ch(char ch);
int probe_gfx(uchar ch);

/* Whether the last character probed was a graphics character, and that
 * put back, around spaces that end a row (op_pad_row). */
int probe_glyph_mark(void);
void probe_glyph_restore(int mark);

#endif /* UNQUILL_PROBE_H */
