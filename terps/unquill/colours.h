/* colours.h: the colours of the screen's cells (colours.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_COLOURS_H
#define UNQUILL_COLOURS_H

#include "unquill.h"

/* An attribute as the Spectrum lays one out: ink in bits 0-2, paper 3-5 and
 * bright 6. Bit 7 is inverse, where the Spectrum's own (picwin.c) is flash.
 * The CPC has pens in the ink's and the paper's bits; the C64 has the ink in
 * bits 0-3 and reverse in bit 7, the paper being the screen's (c64_paper),
 * where its print routine keeps reverse in $C7 and the ink in $0286. */
#define ATTR_INK 0x07
#define ATTR_PAPER 0x38
#define ATTR_BRIGHT 0x40
#define ATTR_INVERSE 0x80
#define ATTR_WHITE_PAPER 0x38	/* black on white, as the ROM starts */
#define ATTR_C64_INK 0x0F

static inline uchar attr_ink(uchar attr)
{
    return attr & ATTR_INK;
}

static inline uchar attr_paper(uchar attr)
{
    return (attr & ATTR_PAPER) >> 3;
}

static inline uchar attr_make(int ink, int paper, int bright, int inverse)
{
    return (uchar)(ink | paper << 3 | bright << 6 | inverse << 7);
}

uchar plain_attr(void);		/* the colours of text with no codes */
uchar c64_paper(void);		/* the C64 screen's paper */

/* The Spectrum's colours as the runner starts (ZX_ATTR_P's layout, with
 * inverse in bit 7), from the database at `db` (colours.c). */
uchar zx_start_attr(ushort db);

/* On the CPC, an attribute is the pen, 0-3, in bits 0-2 and the paper's pen
 * in bits 3-5, as the firmware's TXT SET PEN and TXT SET PAPER leave them:
 * its TXT INVERSE swaps the two, there and then. What a pen shows is its
 * ink, one of the 27 colours (cpc_inks), which INK changes. */
extern uchar cpc_inks[4];
void cpc_inks_reset(void);	/* the inks the runner starts with */
void cpc_set_ink(uchar pen, uchar colour);

/* A cell's ink and paper as shown, as 0xRRGGBB, reverse or inverse
 * swapping them. */
void cell_colours(uchar attr, glui32 *ink, glui32 *paper);

/* `attr`, of which colour codes have named the fields in `named`, as the
 * screen shows it: on the Spectrum, the fields not named are in the colours
 * the runner starts with (colour_game_start), as each text starts in them. */
uchar shown_attr(uchar attr, uchar named);

/* Whether this Glk has garglk_set_zcolors, and with it colour mode. */
#if defined(SPATTERLIGHT) || defined(GARGLK)
#define UNQUILL_ZCOLORS 1
#endif

/* Colour mode (#colours): text in the game's colours, on its paper.
 * colour_text names the zcolors of text in `attr`, of which colour codes
 * have named the fields in `named` (as cap.attr and cap.named hold them),
 * colour_plain those of text the game hasn't coloured, and colour_ink gives
 * the ink last named, for a graphic drawn as a picture in it; all three do
 * nothing with the mode off. colour_window_clear clears a window, to the
 * paper in colour mode. colour_forget drops what was last named, after a
 * window's colours changed behind its back; colour_game_start reads the
 * colours the database's runner starts with, at `db`. */
extern int colour_mode;
void colour_game_start(ushort db);
void colour_set_mode(int on);
void colour_text(uchar attr, uchar named);
void colour_plain(void);
int colour_ink(glui32 *ink);
void colour_window_clear(winid_t win);
void colour_forget(void);

#endif /* UNQUILL_COLOURS_H */
