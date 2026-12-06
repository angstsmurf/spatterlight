/* UnQuill: Disassemble and play games written with the "Quill" adventure game system
    Copyright (C) 1996,1999	John Elliott
    Copyright (C) 2005,		Tor Andersson

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
*/

/* The Illustrator location graphics: decoding and rendering of the vector
 * pictures that Gilsoft's "The Illustrator" attaches to Quill games, into
 * a Spectrum screen that picwin.c shows. The ZX display-file geometry comes
 * from decompressz80.h.
 *
 * Quill games drawn with Gilsoft's "The Illustrator" carry a vector picture
 * per location: a list of drawing commands (plot, line, fill, ...) that the
 * runtime walks to paint the screen. The command set and the 0xFAB8 pointer
 * block were confirmed against Bored of the Rings by disassembling its renderer
 * (an 8-way jump table at 0xfbef, low 3 bits of each command = opcode). */

#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "decompressz80.h"
#include "illustrator.h"
#include "picture.h"

#define ILL_W    PIC_W
#define ILL_H    PIC_H	/* ZX plot area; y is measured up from the bottom */
#define ILL_BASE 0xFAB8	/* Spectrum Illustrator graphics pointer block */

/* We render the picture into a genuine Spectrum display file - a 6912-byte
 * buffer laid out exactly as the hardware's screen memory: a 6144-byte 1bpp
 * bitmap in the non-linear display order, followed by a 768-byte grid of 8x8
 * attribute cells (ink, paper, bright). Drawing this way (rather than a private
 * colour-per-pixel buffer) lets the picture share the loading-screen blit and,
 * crucially, lets the fill be a faithful port of the ROM routine that walks the
 * same memory. picwin.c shows it as the hardware does: a set bit shows ink,
 * a clear bit shows paper. */
static uchar *canvas;	/* the display file being drawn */

/* The Illustrator plots in a 256x176 area with y measured up from the bottom;
 * the Spectrum screen is addressed top-down. These map a plot coordinate to a
 * display-file bitmap byte/bit and to its attribute byte. */
static int ill_bmoff(int x, int y)	/* y is a top-down screen row 0..191 */
{
    return ZXBitmapOffset(y, x >> 3);
}
static int ill_getpix(int x, int y)	/* y is a plot row (0 = bottom) */
{
    int sy = ILL_H - 1 - y;
    return (canvas[ill_bmoff(x, sy)] >> (7 - (x & 7))) & 1;
}
static void ill_putpix(int x, int y, int set)
{
    int sy = ILL_H - 1 - y, off = ill_bmoff(x, sy), bit = 0x80 >> (x & 7);
    if (set) canvas[off] |= (uchar)bit;
    else     canvas[off] &= (uchar)~bit;
}
static uchar *ill_attrp(int x, int y)
{
    int sy = ILL_H - 1 - y;
    return &canvas[ZX_BITMAP_SIZE + (sy >> 3) * ZX_SCREEN_COLS + (x >> 3)];
}

/* The pen while drawing one picture: its position, its attribute, and
 * per-component "transparent" flags, mirroring the Spectrum's MASK_T:
 * INK/PAPER/BRIGHT/FLASH 8 means "leave this component of the cell
 * unchanged". When a flag is set, drawing into a cell keeps that component
 * of the cell's existing attribute (e.g. the Fag End recess fill, drawn
 * after PAPER 8, keeps the white wall paper and only lays down black ink).
 * `sc` is the GOSUB scale factor (the command's sc field, 0 = unscaled):
 * when non-zero the relative deltas of the sub-picture's commands are
 * multiplied by sc/8, exactly as the Spectrum's coordinate routine (0xff5c
 * -> 0xff7c, which multiplies by sc then shifts right three times) does, so
 * scaled-down repeated sub-pictures (e.g. the trees) come out the right
 * size. A GOSUB sets and restores `sc` only: the rest carries on from the
 * sub-picture, as on the Spectrum. */
static struct pen {
    int x, y;
    int ink, paper, bright, flash;
    int ink_t, paper_t, bright_t, flash_t;
    int sc;
} pen;

static int ill_scaled(int v) { return pen.sc ? (v * pen.sc) >> 3 : v; }

/* The Illustrator keeps the pen position as a byte pair and the screen-address
 * arithmetic wraps it: x is taken modulo 256 and y modulo the 176-row plot area
 * (ILL_H). Relative moves therefore wrap rather than running off the edge - e.g.
 * Bugsy's title draws five bullets by repeatedly GOSUBbing one sub-picture whose
 * first move is +160 in y; without the wrap each bullet climbs another ~161 rows
 * and only the first lands on screen, but mod-176 brings them back into a tidy
 * descending diagonal exactly as the Spectrum does. */
static int ill_wrapx(int x) { return x & (ILL_W - 1); }		/* ILL_W is 256 */
static int ill_wrapy(int y) { y %= ILL_H; if (y < 0) y += ILL_H; return y; }

/* Unit moves for RPLOT, indexed by bits 5-7 of the command byte (dx, dy with
 * dy measured up). The ROM's RPLOT handler (0xfd9f) reads a {ymove, dx} table
 * at 0xfddf in this order - direction 0 is straight up, then clockwise: N, NE,
 * E, SE, S, SW, W, NW. (An earlier table here started at E and ran the wrong
 * way round, which made every RPLOT step a step off, drifting figures by one
 * pixel and breaking flood-fill seals - e.g. Bugsy's "rough part of town".) */
static const int ill_rmoves[8][2] = {
    {0,1}, {1,1}, {1,0}, {1,-1}, {0,-1}, {-1,-1}, {-1,0}, {-1,1}
};

/* Stamp the current pen attribute onto the cell containing pixel (x,y), leaving
 * any component flagged transparent (INK/PAPER/BRIGHT 8) at its existing value -
 * exactly as the ROM's PO-ATTR combines ATTR_T through MASK_T. */
static void ill_setcell(int x, int y)
{
    uchar *a, v;
    x = ill_wrapx(x); y = ill_wrapy(y);
    a = ill_attrp(x, y);
    v = *a;
    if (!pen.ink_t)    v = (uchar)((v & ~0x07) | (pen.ink & 7));
    if (!pen.paper_t)  v = (uchar)((v & ~0x38) | ((pen.paper & 7) << 3));
    if (!pen.bright_t) v = (uchar)((v & ~0x40) | (pen.bright << 6));
    if (!pen.flash_t)  v = (uchar)((v & ~0x80) | (pen.flash << 7));
    *a = v;
}

/* Set (ink) or clear (paper) one pixel and stamp its cell's attribute. */
static void ill_plot(int x, int y, int set)
{
    x = ill_wrapx(x); y = ill_wrapy(y);
    ill_putpix(x, y, set);
    ill_setcell(x, y);
}

/* Plot as the ROM's PLOT-SUB (0x22e5) does for PLOT, LINE and RPLOT, whose
 * command byte sets OVER (0x08) and INVERSE (0x10) for that one command (0xfc50):
 * OVER toggles the pixel, INVERSE clears it, both leave it alone. The cell's
 * attribute is stamped in every case. A line drawn with OVER thus erases where
 * it crosses ink already there. */
static void ill_plot_mode(int x, int y, uchar gflag)
{
    int over = (gflag & 0x08) != 0, inverse = (gflag & 0x10) != 0;
    x = ill_wrapx(x); y = ill_wrapy(y);
    if (!over || !inverse)
	ill_putpix(x, y, inverse ? 0 : over ? !ill_getpix(x, y) : 1);
    ill_setcell(x, y);
}

/* Draw a line exactly as the ZX ROM's DRAW-LINE routine (0x24BA) does, since
 * that is what The Illustrator calls: step the major axis every pixel, step the
 * minor axis when an error accumulator (initialised to major/2) overflows. This
 * reproduces the ROM's pixel choices so flood fills bound identically to the
 * original. The start point is assumed already plotted (as on the Spectrum).
 * `gflag` carries the command's OVER and INVERSE bits (see ill_plot_mode).
 *
 * The two axes are symmetric, so rather than duplicate the loop we swap x<->y
 * for steep lines and run a single x-major loop, swapping back at the plot.
 * After the swap adx/ix/a are the major axis and ady/iy/b the minor; `steep`
 * keeps the tie-break (adx == ady -> not steep -> x-major) and makes the
 * adx == 0 test fire only on a true zero-length segment. */
static void ill_line(int x0, int y0, int x1, int y1, uchar gflag)
{
    int adx = abs(x1 - x0), ady = abs(y1 - y0);
    int ix = (x1 > x0) ? 1 : -1, iy = (y1 > y0) ? 1 : -1;
    int t, err, k, a, b;

    int steep = ady > adx;		/* y is the major axis */
    if (steep) { t = x0; x0 = y0; y0 = t;  t = adx; adx = ady; ady = t;  t = ix; ix = iy; iy = t; }
    if (adx == 0)			/* adx == ady == 0: plot nothing */
	return;
    err = adx >> 1; a = x0; b = y0;
    for (k = 0; k < adx; k++)
    {
	err += ady;
	a += ix;
	if (err >= adx) { err -= adx; b += iy; }
	if (steep) ill_plot_mode(b, a, gflag);
	else       ill_plot_mode(a, b, gflag);
    }
}

/* How many seeds the fill may keep waiting at once. The fill (0xfc6c in St
 * Brides) keeps its seeds on the Z80 stack and sizes that from the free space
 * between SP and STKEND: E = (SP - 14 - STKEND - 1) / 2, or 255 if that is more
 * than 255 (the -1 is the carry that ADD HL,SP leaves for SBC HL,DE). SP there
 * is the draw routine's own (ERR_SP - 6: Quill's main loop runs on the stack
 * ERR_SP points at, then PUSH IX and the CALL) less 4 bytes for every GOSUB the
 * fill is nested in (each pushes IX and AF). Most games have room for 255
 * seeds; St Brides has only 67, and a big fill there drops seeds and leaves
 * specks unfilled. */
static int ill_seed_budget(int depth)
{
    unsigned erp = zword(0x5c3d), stkend = zword(0x5c65), hl;
    if (erp < 0x5c00 || erp <= stkend)	/* no sensible stack: no limit */
	return 255;
    hl = (erp - 6 - 4u * (unsigned)depth - 15 - stkend) & 0xffff;
    return (hl >> 9) ? 255 : (int)((hl >> 1) & 0xff);
}

/* FILL, ported from the game's own routine (0xfc6c in St Brides; the same code
 * in the other Illustrator variants). A scanline fill: from a seed it scans
 * right to the first set pixel (or off the edge), then sets pixels leftwards
 * down to the next set pixel or x = 0, stamping each one's cell attribute. For
 * every pixel it sets it looks at the row above and the row below and pushes
 * one seed at the start of each clear run there (D bits 1 and 0 say a run is
 * open). A seed is pushed only while the budget (E, see ill_seed_budget)
 * lasts; a pop gives one back. A popped seed that is now set is skipped. Rows
 * are plot rows, 0 at the bottom and 175 at the top. */
static void ill_fill(int x, int y, int depth)
{
    static uchar sx[300], sy[300];
    int n = 0, e = ill_seed_budget(depth), d, c = x, b = y;

    if (x < 0 || x >= ILL_W || y < 0 || y >= ILL_H || ill_getpix(x, y))
	return;
    for (;;)
    {
	d = 0;
	/* Scan right; wrapping past 255 leaves C = 255, as DEC C from 0 does. */
	do c++; while (c < ILL_W && !ill_getpix(c, b));
	while (c > 0)
	{
	    c--;
	    if (ill_getpix(c, b))
		break;
	    ill_putpix(c, b, 1);
	    ill_setcell(c, b);
	    if (b != ILL_H - 1)
	    {
		if (ill_getpix(c, b + 1))
		    d &= ~2;
		else if (!(d & 2) && e)
		{
		    e--; sx[n] = (uchar)c; sy[n++] = (uchar)(b + 1); d |= 2;
		}
	    }
	    if (b != 0)
	    {
		if (ill_getpix(c, b - 1))
		    d &= ~1;
		else if (!(d & 1) && e)
		{
		    e--; sx[n] = (uchar)c; sy[n++] = (uchar)(b - 1); d |= 1;
		}
	    }
	}
	/* Pop the next seed that is still clear. */
	do
	{
	    if (!n)
		return;
	    n--; e++;
	    c = sx[n]; b = sy[n];
	} while (ill_getpix(c, b));
    }
}

/* Plot one SHADE pixel as the ROM's 0xfebc does: bit ((x&1)<<2 | ((x>>1)&1)<<1
 * | (y&1)) of the pattern says whether the pixel is set. When the bit is clear,
 * SHADE leaves the pixel alone and BSHADE (`erase`) clears it; either plot also
 * stamps the cell's attribute. Returns whether the walk must stop here: on a
 * pixel that was already set, or on the top or bottom row. */
static int ill_shade_pixel(int x, int y, int pattern, int erase)
{
    int was_set = ill_getpix(x, y);
    int idx = ((x & 1) << 2) | (((x >> 1) & 1) << 1) | (y & 1);
    if ((pattern >> idx) & 1)
	ill_plot(x, y, 1);
    else if (erase)
	ill_plot(x, y, 0);
    return was_set || y == 0 || y == ILL_H - 1;
}

/* Walk one column of a SHADE from (x,y), first upwards and then downwards from
 * y-1, each way until a set pixel or the screen edge. Meanwhile remember the
 * first clear pixel beside the walked run in column x+dir: that is where the
 * next column's walk starts. Returns that column's seed row, or -1. */
static int ill_shade_column(int x, int y, int dir, int pattern, int erase)
{
    int nx = x + dir, seed = -1, py;
    for (py = y; ; py++)
    {
	if (ill_shade_pixel(x, py, pattern, erase))
	    break;
	if (seed < 0 && nx >= 0 && nx < ILL_W && !ill_getpix(nx, py))
	    seed = py;
    }
    for (py = y - 1; py >= 0; py--)
    {
	if (ill_shade_pixel(x, py, pattern, erase))
	    break;
	if (seed < 0 && nx >= 0 && nx < ILL_W && !ill_getpix(nx, py))
	    seed = py;
    }
    return seed;
}

/* SHADE: dither a region at (x,y). This is not a flood fill: the ROM (0xfe92,
 * sweeping in 0xfe24) walks the seed column, then moves one column at a time to
 * the right, carrying a single seed row along, then does the same leftwards from
 * x-1. A sweep ends at a column with no clear pixel beside the run. Pixels the
 * shade has set itself count as walls, and an area that only a second seed would
 * reach is left alone. A flood instead leaked through every gap in an outline:
 * the tree canopies in The Woodland Realm shaded the whole picture. */
static void ill_shade(int x, int y, int pattern, int erase)
{
    int dir, cx, cy;
    for (dir = 1; dir >= -1; dir -= 2)
    {
	cx = (dir > 0) ? x : ill_wrapx(x - 1);
	cy = y;
	while (cy >= 0 && !ill_getpix(cx, cy))
	{
	    cy = ill_shade_column(cx, cy, dir, pattern, erase);
	    cx += dir;
	}
    }
}

/* Decode and render one picture (a list of commands at gptr) into the bitmap.
 * `depth` guards against runaway GOSUB recursion. */
static void ill_render(ushort gfx_ptrs, ushort gptr, int depth)
{
    uchar gflag;
    int op, value, nargs, a0, a1;

    if (depth > 8)
	return;

    do
    {
	gflag = zmem(gptr);
	op    = gflag & 7;
	value = gflag >> 3;
	nargs = 0;

	switch (op)
	{
	case 0:	/* PLOT x,y  (over+inverse => AMOVE: the pixel is left alone,
		 * though the ROM still stamps its cell's attribute) */
	    nargs = 2;
	    pen.x = ill_wrapx(zmem(gptr + 1));
	    pen.y = ill_wrapy(zmem(gptr + 2));
	    ill_plot_mode(pen.x, pen.y, gflag);
	    break;

	case 1:	/* LINE dx,dy  (over+inverse => MOVE only) */
	    nargs = 2;
	    a0 = ill_scaled(zmem(gptr + 1)) * ((gflag & 0x40) ? -1 : 1);
	    a1 = ill_scaled(zmem(gptr + 2)) * ((gflag & 0x80) ? -1 : 1);
	    if ((gflag & 0x08) && (gflag & 0x10))
	    {
		pen.x += a0; pen.y += a1;	/* MOVE */
	    }
	    else
	    {
		ill_line(pen.x, pen.y, pen.x + a0, pen.y + a1, gflag);
		pen.x += a0; pen.y += a1;
	    }
	    pen.x = ill_wrapx(pen.x); pen.y = ill_wrapy(pen.y);
	    break;

	case 2:	/* FILL / BLOCK / SHADE / BSHADE */
	    switch (gflag & 0x30)
	    {
	    case 0x00:	/* FILL: flood at pen + (dx,dy). Does NOT move the pen -
			 * the ROM computes COORDS +/- args but never stores it back. */
		nargs = 2;
		a0 = ill_scaled(zmem(gptr + 1)) * ((gflag & 0x40) ? -1 : 1);
		a1 = ill_scaled(zmem(gptr + 2)) * ((gflag & 0x80) ? -1 : 1);
		ill_fill(ill_wrapx(pen.x + a0), ill_wrapy(pen.y + a1), depth);
		break;
	    case 0x10:	/* BLOCK: recolour a rectangle of attribute cells. The ROM's
			 * handler (0xfd1a) writes only the attribute file, never the
			 * bitmap, so ink already plotted survives - e.g. the death
			 * screen washes the picture red over the ringwraith, which
			 * stays black on the new red paper. */
	    {
		/* args: height, width, start col, start row (all in 8x8 cells,
		 * rows numbered top-down as on the Spectrum's attribute file). */
		int bh = zmem(gptr + 1), bw = zmem(gptr + 2);
		int bcol = zmem(gptr + 3), brow = zmem(gptr + 4);
		int row, col;
		nargs = 4;
		for (row = brow; row <= brow + bh; row++)
		    for (col = bcol; col <= bcol + bw; col++)
			ill_setcell(col * 8, 175 - row * 8);
		break;
	    }
	    default:	/* SHADE (0x20) / BSHADE (0x30): dither at pen + (dx,dy),
			 * again without moving the pen (so a run of shades stays
			 * anchored to the preceding MOVE rather than drifting). */
		nargs = 3;
		a0 = ill_scaled(zmem(gptr + 1)) * ((gflag & 0x40) ? -1 : 1);
		a1 = ill_scaled(zmem(gptr + 2)) * ((gflag & 0x80) ? -1 : 1);
		ill_shade(ill_wrapx(pen.x + a0), ill_wrapy(pen.y + a1), zmem(gptr + 3),
			  (gflag & 0x10) != 0);
		break;
	    }
	    break;

	case 3:	/* GOSUB: draw sub-picture at scale sc. The pen is NOT restored
		 * afterwards - as on the Spectrum, the sub-picture leaves it at
		 * its last point, and the parent's next MOVE is relative to that. */
	{
	    int sub = zmem(gptr + 1), old_sc = pen.sc;
	    nargs = 1;
	    pen.sc = value & 7;
	    ill_render(gfx_ptrs, zword(gfx_ptrs + 2 * sub), depth + 1);
	    pen.sc = old_sc;
	    break;
	}

	case 4:	/* RPLOT: plot one step in a direction */
	    nargs = 0;
	    pen.x = ill_wrapx(pen.x + ill_rmoves[(value >> 2) & 7][0]);
	    pen.y = ill_wrapy(pen.y + ill_rmoves[(value >> 2) & 7][1]);
	    ill_plot_mode(pen.x, pen.y, gflag);
	    break;

	case 5:	/* PAPER / BRIGHT. The colour value is 0-7 to set, 8 = transparent
		 * (leave unchanged), 9 = contrast; the engine forms it the same way
		 * the ZX PRINT control code does, so honour 8 instead of masking it
		 * down to 0 (PAPER 8 is how a fill keeps the paper it inherited). */
	    nargs = 0;
	    {
		int v = value & 0x0F;
		if (gflag & 0x80) { pen.bright_t = (v == 8); if (v < 8) pen.bright = v & 1; }
		else              { pen.paper_t  = (v == 8); if (v < 8) pen.paper  = v;     }
	    }
	    break;

	case 6:	/* INK / FLASH; 8 is transparent, as above. */
	    nargs = 0;
	    {
		int v = value & 0x0F;
		if (gflag & 0x80) { pen.flash_t = (v == 8); if (v < 8) pen.flash = v & 1; }
		else              { pen.ink_t   = (v == 8); if (v < 8) pen.ink   = v;     }
	    }
	    break;

	case 7:	/* END */
	    nargs = 0;
	    break;
	}

	gptr += nargs + 1;
    }
    while (op != 7);
}

/* Whether the game has The Illustrator at all. Its routine for a location's
 * picture (0xFAF5 in most versions) does PUSH IX; CALL setup; CALL draw;
 * CALL ..; POP IX, with the routines at addresses that differ between
 * versions, so we look for that sequence where it can be. A Quill game
 * without pictures can have anything at ILL_BASE: Brook the Barbarian has
 * 0xFF bytes there, which read as tables at 0xFFFF. */
static int ill_present(void)
{
    unsigned a;
    for (a = 0xFAC2; a < 0xFC00; a++)
	if (zmem((ushort)a) == 0xDD && zmem((ushort)(a + 1)) == 0xE5
	    && zmem((ushort)(a + 2)) == 0xCD && zmem((ushort)(a + 5)) == 0xCD
	    && zmem((ushort)(a + 8)) == 0xCD && zmem((ushort)(a + 11)) == 0xDD
	    && zmem((ushort)(a + 12)) == 0xE1)
	    return 1;
    return 0;
}

/* Whether The Illustrator has a picture for location `loc`. A location has
 * none if its record is just END, or if its flag byte leaves bit 7 clear: a
 * subroutine that other pictures GOSUB (The Boggit's location 0 is the sword
 * frame its pictures share), never drawn on arrival. */
static int ill_has_picture(uchar loc)
{
    unsigned gfx_ptrs, gfx_flags, gfx_count, rec;

    if (!ill_present())
	return 0;
    gfx_ptrs  = zword(ILL_BASE);
    gfx_flags = zword(ILL_BASE + 2);
    gfx_count = zmem(ILL_BASE + 6);
    if (gfx_count == 0 || loc >= gfx_count)
	return 0;
    /* Sanity-check the pointer block before trusting it. */
    if (gfx_ptrs < 0x5C00 || gfx_flags < 0x5C00
	|| gfx_ptrs + 2 * gfx_count > 0x10000 || gfx_flags + gfx_count > 0x10000)
	return 0;
    rec = zword((ushort)(gfx_ptrs + 2 * loc));
    if (rec < 0x5C00)
	return 0;
    return (zmem((ushort)rec) & 7) != 7 && (zmem((ushort)(gfx_flags + loc)) & 0x80);
}

/* The Illustrator's picture for location `loc`, drawn into `scr` (a
 * ZX_SCREEN_SIZE display file) as the game's own routines draw it: the
 * location's colours, a cleared screen, then the record. Sets *paper to the
 * starting paper colour. Returns 0, leaving `scr` alone, if the location has
 * no picture. */
int ill_render_location(uchar loc, uchar *scr, int *paper)
{
    ushort gfx_ptrs, gptr;
    uchar gflag;

    if (!ill_has_picture(loc))
	return 0;
    gfx_ptrs  = zword(ILL_BASE);
    gptr = zword(gfx_ptrs + 2 * loc);
    gflag = zmem(zword(ILL_BASE + 2) + loc);

    /* The picture starts from the location's flag attribute: ink and paper come
     * from it, but not bright (pictures render without bright unless a BRIGHT
     * command turns it on). INK/PAPER/BRIGHT commands change these as it draws. */
    memset(&pen, 0, sizeof pen);
    pen.ink    = gflag & 7;
    pen.paper  = (gflag >> 3) & 7;
    *paper = pen.paper;

    /* Clear the bitmap and set every cell to the location's initial attribute,
     * so the picture starts as a blank field of its paper colour. */
    memset(scr, 0, ZX_BITMAP_SIZE);
    memset(scr + ZX_BITMAP_SIZE,
	   (uchar)(pen.ink | (pen.paper << 3) | (pen.bright << 6)),
	   ZX_SCREEN_SIZE - ZX_BITMAP_SIZE);

    canvas = scr;
    ill_render(gfx_ptrs, gptr, 0);
    return 1;
}
