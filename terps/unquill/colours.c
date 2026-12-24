/* colours.c: the colours of the screen's cells: the machines' palettes,
 * the CPC's inks, the colours a game starts in and the #colours mode.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include "unquill.h"
#include "colours.h"
#include "rows.h"
#include "runner.h"
#include "screen.h"
#include "zx_title.h"	/* ZXPalette */
#include "zxfind.h"

/* --- The Spectrum's starting colours ------------------------------------ *
 * The runner starts by PRINTing the database's signature, INK, PAPER,
 * FLASH, BRIGHT, INVERSE and OVER with their values, and then makes those
 * colours permanent (it jumps into the ROM's INK statement at 0x1CAD, which
 * copies ATTR_T to ATTR_P): Sub Sunk's 0x6897, Curse of Calutha's 0x69F7.
 * Its CLS then clears the screen in them, and every text starts in them.
 * A snapshot's own ATTR_P is often from before that (Curse of Calutha's is
 * black on black), and a tape has none.
 *
 * INK 9 is the ROM's contrast: white on the dark papers 0-3, black on the
 * light ones. PAPER 9 contrasts with the ink the same way. 8 keeps what
 * was there before, here ATTR_P. Inverse goes in bit 7, as in cap.attr. */
uchar zx_start_attr(ushort db)
{
    const uchar *sig = zxmemory + (ushort)(db - 13);
    uchar before = zmem(ZX_ATTR_P), ink, paper, bright;

    if (!zx_signature(sig))
	return before & ~ATTR_INVERSE;	/* Bajke's messages run over it */
    ink = sig[1] == 8 ? attr_ink(before) : (sig[1] & 7);
    paper = sig[3] == 8 ? attr_paper(before) : (sig[3] & 7);
    bright = sig[7] == 8 ? (before >> 6 & 1) : sig[7];
    if (sig[3] == 9)
	paper = ink >= 4 && sig[1] != 9 ? 0 : 7;
    if (sig[1] == 9)
	ink = paper >= 4 ? 0 : 7;
    return attr_make(ink, paper, bright, sig[9]);
}

/* Where the runners keep the colours they start in: the C64's ink and paper,
 * before its database, and the CPC's four inks. */
#define C64_INK 0x801
#define C64_PAPER 0x802
#define CPC_INKS 0x1BCC

/* The screen's own colours, ATTR_P as the snapshot left it, without flash:
 * those of text that no colour code has touched. On the C64, the ink the
 * game sets before it prints, from C64_INK. On the CPC, pen 1 on pen 0, which
 * the runner sets before each text it prints (Sub Sunk's 0x1A6D). */
uchar plain_attr(void)
{
    if (arch == ARCH_C64)
	return zmem(C64_INK) & ATTR_C64_INK;
    if (arch == ARCH_CPC)
	return 0x01;
    return zmem(ZX_ATTR_P) & ~ATTR_INVERSE;
}

/* The C64 screen's paper: the game sets it, from C64_PAPER, as it starts, and
 * the border from 0x803 (Blizzard Pass's $9893). */
uchar c64_paper(void)
{
    return zmem(C64_PAPER) & 0x0F;
}

/* The C64's colours, as VICE shows them (its "pepto" palette). */
static const glui32 C64Palette[16] = {
    0x000000, 0xFFFFFF, 0x68372B, 0x70A4B2, 0x6F3D86, 0x588D43, 0x352879,
    0xB8C76F, 0x6F4F25, 0x433900, 0x9A6759, 0x444444, 0x6C6C6C, 0x9AD284,
    0x6C5EB5, 0x959595
};

/* The CPC's 27 colours, as MAME shows them: firmware colour n is green
 * n / 9, red n / 3 % 3 and blue n % 3, each off, half (0x60) or full. */
static glui32 cpc_colour(uchar n)
{
    static const glui32 level[3] = { 0x00, 0x60, 0xFF };

    return level[n / 3 % 3] << 16 | level[n / 9] << 8 | level[n % 3];
}

/* The inks of pens 0-3: blue, bright yellow, bright cyan and bright red
 * are the firmware's own, for the runners that leave them. */
#define CPC_FIRMWARE_INKS { 1, 24, 20, 6 }
uchar cpc_inks[4] = CPC_FIRMWARE_INKS;

void cpc_inks_reset(void)
{
    static const uchar firmware[4] = CPC_FIRMWARE_INKS;
    int i;

    for (i = 0; i < 4; i++)
	cpc_inks[i] = firmware[i];
    if (arch == ARCH_CPC && runner.cpc.inks)
	for (i = 0; i < 4; i++)
	    cpc_set_ink((uchar)i, zmem((ushort)(CPC_INKS + i)));
}

/* SCR SET INK: colours 27-31 are the hardware's spare codes, which show
 * white, purple, pastel yellow, blue and sea green. Pens above 3 don't
 * show in mode 1. */
void cpc_set_ink(uchar pen, uchar colour)
{
    static const uchar spare[5] = { 13, 7, 25, 1, 19 };

    colour &= 0x1F;
    if (pen < 4)
	cpc_inks[pen] = colour > 26 ? spare[colour - 27] : colour;
}

/* A cell's ink and paper as shown, reverse or inverse swapping them. */
void cell_colours(uchar attr, glui32 *ink, glui32 *paper)
{
    struct cell_look look = cell_look(attr);

    if (arch == ARCH_C64)
    {
	*ink = C64Palette[look.ink];
	*paper = C64Palette[look.paper];
    }
    else if (arch == ARCH_CPC)
    {
	*ink = cpc_colour(cpc_inks[look.ink & 3]);
	*paper = cpc_colour(cpc_inks[look.paper & 3]);
    }
    else
    {
	*ink = ZXPalette[look.ink + 8 * look.bright];
	*paper = ZXPalette[look.paper + 8 * look.bright];
    }
}

/* --- Colour mode --------------------------------------------------------- *
 * With #colours on, text is drawn in the colours the game gives it, on the
 * paper the screen starts in, as Scarier's "glk colour" and Question's
 * COLOURS do it: each span's ink and paper as zcolors, and the window
 * cleared with the paper as its background, since a clear is the only way
 * Glk gives to paint one. Off, as it starts, text follows the theme.
 *
 * The colours text has are those the layout works from (cap.attr, a
 * screen row's attrs): on the Spectrum, "plain" there is ATTR_P as the
 * snapshot left it, which is often from before the runner set the
 * database's colours (zx_start_attr), and on a tape is black on black. So
 * what no colour code has named since the text began (cap.named), field by
 * field, is shown in the colours the runner starts with, as each text
 * starts in them (print_text_at). A code can name ATTR_P's own colour,
 * which a tape's black on black makes likely, and that is the game's:
 * The Key to Time's INK 0 on yellow, Oregon's PAPER 0. */
int colour_mode = 0;	/* off until #colours on */
static uchar zx_page = ATTR_WHITE_PAPER;	/* zx_start_attr's, for the database */
static int game_known = 0;	/* colour_game_start has run: the colours
				 * can be read from the game's memory */

void colour_game_start(ushort db)
{
    if (arch == ARCH_SPECTRUM)
	zx_page = zx_start_attr(db);
    colour_forget();
    if (!game_known)
    {
	/* The window was opened before there were colours to paint it in. */
	game_known = 1;
	if (colour_mode)
	    colour_window_clear(mainwin);
    }
}

uchar shown_attr(uchar attr, uchar named)
{
    if (arch != ARCH_SPECTRUM)
	return attr;
    return (uchar)((attr & named) | (zx_page & ~named));
}

#ifdef UNQUILL_ZCOLORS

/* What was last named, and on which stream: naming the same again sends
 * nothing to the window. */
static strid_t named_stream = NULL;
static int named_attr = -1;
static glui32 named_ink;

void colour_forget(void)
{
    named_stream = NULL;
    named_attr = -1;
}

void colour_text(uchar attr, uchar named)
{
    strid_t str;
    glui32 paper;

    if (!colour_mode || !game_known)
	return;
    attr = shown_attr(attr, named);
    str = glk_stream_get_current();
    if (!str || (str == named_stream && attr == named_attr))
	return;
    cell_colours(attr, &named_ink, &paper);
    garglk_set_zcolors(named_ink, paper);
    named_stream = str;
    named_attr = attr;
}

void colour_plain(void)
{
    colour_text(plain_attr(), 0);
}

int colour_ink(glui32 *ink)
{
    if (!colour_mode || named_attr < 0)
	return 0;
    *ink = named_ink;
    return 1;
}

/* Clear `win`: in colour mode, to the screen's paper, the text after it in
 * its ink; else to the theme. Turning the mode off, the theme's background
 * has to be named for the clear, a window keeping the background its last
 * clear gave it: zcolors dropped to Default first, so that the measure is
 * the theme's, then that background for the clear, then Default again. */
static void colour_clear(winid_t win, int on)
{
    strid_t str;
    glui32 ink, paper;

    if (!win)
	return;
    str = glk_window_get_stream(win);
    if (on && !game_known)	/* nothing to colour yet */
	on = 0;
    if (on)
    {
	cell_colours(shown_attr(plain_attr(), 0), &ink, &paper);
	garglk_set_zcolors_stream(str, ink, paper);
    }
    else
    {
	garglk_set_zcolors_stream(str, zcolor_Default, zcolor_Default);
	if (glk_style_measure(win, style_Normal, stylehint_BackColor, &paper))
	    garglk_set_zcolors_stream(str, zcolor_Default, paper);
    }
    glk_window_clear(win);
    if (!on)
	garglk_set_zcolors_stream(str, zcolor_Default, zcolor_Default);
    colour_forget();
}

void colour_window_clear(winid_t win)
{
    if (colour_mode && game_known)
	colour_clear(win, 1);
    else if (win)
	glk_window_clear(win);
}

void colour_set_mode(int on)
{
    on = on != 0;
    if (on == colour_mode)
	return;
    colour_mode = on;
    colour_clear(statuswin, on);
    colour_clear(mainwin, on);
    if (mainwin)
	glk_set_window(mainwin);
}

#else /* no zcolors: the mode can't be turned on */

void colour_forget(void) {}
void colour_text(uchar attr, uchar named) { (void)attr; (void)named; }
void colour_plain(void) {}
int colour_ink(glui32 *ink) { (void)ink; return 0; }
void colour_window_clear(winid_t win) { if (win) glk_window_clear(win); }
void colour_set_mode(int on) { (void)on; }

#endif /* UNQUILL_ZCOLORS */
