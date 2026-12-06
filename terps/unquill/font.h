/* font.h: the game's character set (font.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_FONT_H
#define UNQUILL_FONT_H

#include "unquill.h"

int font_glyph(uchar);		/* the graphic a font symbol is, or 0 */
uchar glyph_letter(uchar);	/* the accented letter a graphic draws, or 0 */
uchar font_letter(uchar);	/* the accented letter or quote a font symbol draws, or 0 */
void select_font(int);		/* PAUSE 7 or 8 */
void font_init(void);		/* find the game's fonts, after loading */
void font_restart(void);	/* the font the game starts in */
void font_pack_state(uchar *state);	/* the font and capacity a save keeps */
void font_unpack_state(const uchar *state);
void charset_detect(void);	/* KOI-7? a lower-case vocabulary? */
glui32 char_uni(uchar);		/* the character a byte of text is */
uchar uni_char(glui32);		/* the byte a typed character is, or '?' */
extern char koi7, vocab_lower;

#define ZXCHARS_ROM 0x3C00
extern ushort zx_chars;		/* CHARS, as the game has set it */
void font_set_chars(ushort chars);	/* back to a font it was in */

/* The symbols a font may make into graphics, and the graphics codes they
 * are printed as, from FONT_GLYPH on. */
#define FONT_GLYPH 165
#define FONT_SYMBOL_COUNT 18
extern const char font_symbols[FONT_SYMBOL_COUNT + 1];

void font_rows(uchar ch, uchar rows[8]);	/* a character's 8 rows */

#endif /* UNQUILL_FONT_H */
