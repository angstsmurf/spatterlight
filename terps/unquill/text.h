/* text.h: the game's texts, decoded and printed (text.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_TEXT_H
#define UNQUILL_TEXT_H

#include "unquill.h"

/* The Spectrum's control codes, as PRINT takes them. */
enum
{
    ZX_COMMA = 6,		/* to the next half of the row */
    ZX_LEFT = 8,
    ZX_ENTER = 0x0D,
    ZX_INK = 0x10,		/* INK to OVER take a value, */
    ZX_PAPER,
    ZX_FLASH,
    ZX_BRIGHT,
    ZX_INVERSE,
    ZX_OVER,
    ZX_AT,
    ZX_TAB			/* and TAB two */
};

void text_init(void);		/* choose the text decoder, after loading */
void oneitem(ushort table, uchar n);	/* text n of a table */
void sysmess_text(uchar);	/* a system message, as it is */
void text_char(uchar);		/* one character, through the decoder:
				 * the top layer of output.h's four */

#endif /* UNQUILL_TEXT_H */
