/* text.h: the game's texts, decoded and printed (text.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_TEXT_H
#define UNQUILL_TEXT_H

#include "unquill.h"

void text_init(void);		/* choose the text decoder, after loading */
void oneitem(ushort table, uchar n);	/* text n of a table */
void sysmess_text(uchar);	/* a system message, as it is */
void text_char(uchar);		/* one character, through the decoder:
				 * the top layer of output.h's four */

#endif /* UNQUILL_TEXT_H */
