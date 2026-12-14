/* colours.h: the colours of the screen's cells (colours.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_COLOURS_H
#define UNQUILL_COLOURS_H

#include "unquill.h"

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
