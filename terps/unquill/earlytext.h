/* earlytext.h: Fortress of Keler's and Firelance's packed texts
 * (earlytext.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_EARLYTEXT_H
#define UNQUILL_EARLYTEXT_H

#include "unquill.h"

void keler_entry(uchar n);	/* dictionary entry n, PACK_KELER */
void lance_start(void);		/* a text begins: its first letter a capital */
void lance_code(uchar cch, ushort addr);	/* one code of a PACK_FIRELANCE text */

#endif /* UNQUILL_EARLYTEXT_H */
