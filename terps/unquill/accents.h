/* accents.h: accented letters and quotation marks told from 8x8 glyphs
 * (accents.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_ACCENTS_H
#define UNQUILL_ACCENTS_H

#include "unquill.h"

/* The letters an accented letter is drawn over, in the order
 * accent_letter() is given them in. */
#define ACCENT_BASES "aoeuycAOEUCszSZ"
#define ACCENT_BASE_COUNT 15

/* The letter a glyph draws, in Latin-1 or with a caron (chars.h), or 0: one of ACCENT_BASES as the game's
 * font draws it (`font`, in that order) or as the ROM's does, with marks. */
uchar accent_letter(const uchar glyph[8],
		    const uchar font[ACCENT_BASE_COUNT][8]);

/* The quotation mark a glyph draws, ' or ", or 0. */
uchar accent_quote(const uchar glyph[8]);

#endif /* UNQUILL_ACCENTS_H */
