/* colours.c: the colours of the screen's cells: the machines' palettes and
 * the CPC's inks.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include "unquill.h"
#include "colours.h"
#include "layout.h"
#include "runner.h"
#include "screen.h"
#include "zx_title.h"	/* ZXPalette */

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
uchar cpc_inks[4] = { 1, 24, 20, 6 };

void cpc_inks_reset(void)
{
    static const uchar firmware[4] = { 1, 24, 20, 6 };
    int i;

    for (i = 0; i < 4; i++)
	cpc_inks[i] = firmware[i];
    if (arch == ARCH_CPC && runner.cpc.inks)
	for (i = 0; i < 4; i++)
	    cpc_set_ink((uchar)i, zmem((ushort)(0x1BCC + i)));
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
