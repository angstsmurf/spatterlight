/* charset.h: the character set the game writes in (charset.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_CHARSET_H
#define UNQUILL_CHARSET_H

#include "unquill.h"

void charset_detect(void);	/* KOI-7? a lower-case vocabulary? */
glui32 char_uni(uchar);		/* the character a byte of text is */
uchar uni_char(glui32);		/* the byte a typed character is, or '?' */
extern char koi7, vocab_lower;

#endif /* UNQUILL_CHARSET_H */
