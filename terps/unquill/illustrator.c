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
 * pictures that Gilsoft's "The Illustrator" attaches to Quill games, plus the
 * Glk graphics-window plumbing that displays them. Split out of unquill.c.
 * Shared globals/prototypes (zmem, zword, mainwin, statuswin, arch,
 * draw_location_graphic, pic_relayout) come from unquill.h; the ZX display-file
 * geometry and palette come from decompressz80.h. */

#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "decompressz80.h"
#include "picture.h"
#include "screen.h"
#include "settings.h"
#include "vises.h"

/* --- The Illustrator location graphics ---------------------------------- *
 * Quill games drawn with Gilsoft's "The Illustrator" carry a vector picture
 * per location: a list of drawing commands (plot, line, fill, ...) that the
 * runtime walks to paint the screen. We decode that command list into an
 * offscreen framebuffer and blit it to a graphics window above the text. The command set and the 0xFAB8 pointer
 * block were confirmed against Bored of the Rings by disassembling its renderer
 * (an 8-way jump table at 0xfbef, low 3 bits of each command = opcode). */

#define ILL_W    256
#define ILL_H    176	/* ZX plot area; y is measured up from the bottom */
#define ILL_CX   (ILL_W / 8)	/* attribute cells across (32) */
#define ILL_CY   (ILL_H / 8)	/* attribute cells down (22) */
#define ILL_BASE 0xFAB8	/* Spectrum Illustrator graphics pointer block */

/* We render the picture into a genuine Spectrum display file - a 6912-byte
 * buffer laid out exactly as the hardware's screen memory: a 6144-byte 1bpp
 * bitmap in the non-linear display order, followed by a 768-byte grid of 8x8
 * attribute cells (ink, paper, bright). Drawing this way (rather than a private
 * colour-per-pixel buffer) lets the picture share the loading-screen blit and,
 * crucially, lets the fill be a faithful port of the ROM routine that walks the
 * same memory. The blit composes bitmap and attributes like the hardware: a set
 * bit shows ink, a clear bit shows paper. */
static winid_t picwin = NULL;
static uchar  *picscr = NULL;	/* ZX_SCREEN_SIZE display file (bitmap + attrs) */
static int     pic_scale = 1, pic_xoff = 0, pic_yoff = 0;

/* Split-screen detection. Fullscreen Illustrator games paint the whole 176-pixel
 * plot area; later "split screen" games (e.g. Bugsy) only draw into a fixed band
 * at the top and leave the rest for text, which would otherwise render as a black
 * lower half. After each picture we find the deepest screen row that shows
 * anything but the location's blank paper (ill_visible_depth) and keep the
 * session's running maximum, rounded up to a character cell, as the window
 * height (ill_draw_h). It is measured on the finished picture rather than on
 * every pixel or cell touched, because a fill can flood the whole empty area
 * below the band without changing how it looks: Robin of Sherlock's forest path
 * SHADEs the background with pattern 0 in black on black. It starts at 0
 * ("unknown" -> treat as full height) and only ever grows, so the graphics
 * window settles at the game's true picture-area height without flicking
 * shorter for sparsely drawn rooms. */
static int     ill_draw_h = 0;	/* picture-area height in pixels (0 = unknown) */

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
    return (picscr[ill_bmoff(x, sy)] >> (7 - (x & 7))) & 1;
}
static void ill_putpix(int x, int y, int set)
{
    int sy = ILL_H - 1 - y, off = ill_bmoff(x, sy), bit = 0x80 >> (x & 7);
    if (set) picscr[off] |= (uchar)bit;
    else     picscr[off] &= (uchar)~bit;
}
static uchar *ill_attrp(int x, int y)
{
    int sy = ILL_H - 1 - y;
    return &picscr[ZX_BITMAP_SIZE + (sy >> 3) * ZX_SCREEN_COLS + (x >> 3)];
}

/* Pen / attribute state while drawing one picture. */
static int pen_x, pen_y, pen_ink, pen_paper, pen_bright, pen_flash;

/* Per-component "transparent" flags, mirroring the Spectrum's MASK_T: INK/PAPER/
 * BRIGHT/FLASH 8 means "leave this component of the cell unchanged". When a
 * flag is set, drawing into a cell keeps that component of the cell's existing
 * attribute (e.g. the Fag End recess fill, drawn after PAPER 8, keeps the white
 * wall paper and only lays down black ink). */
static int pen_ink_t, pen_paper_t, pen_bright_t, pen_flash_t;

/* FLASH. A cell with the flash bit (0x80) set swaps its ink and paper every 16
 * frames of the Spectrum's 50 Hz display, so 320 ms each way. We keep the bit
 * in the attribute file, show the cell swapped while pic_flash_phase is set,
 * and repaint only the flashing cells on a Glk timer. pic_flash_ms is the time
 * gathered towards the next swap. */
#define PIC_FLASH_MS 320
static int    pic_flash_phase = 0;
static glui32 pic_flash_ms = 0;

/* GOSUB scale factor (the command's sc field, 0 = unscaled). When non-zero the
 * relative deltas of the sub-picture's commands are multiplied by sc/8, exactly
 * as the Spectrum's coordinate routine (0xff5c -> 0xff7c, which multiplies by
 * sc then shifts right three times) does, so scaled-down repeated sub-pictures
 * (e.g. the trees) come out the right size. */
static int ill_sc = 0;
static int ill_scaled(int v) { return ill_sc ? (v * ill_sc) >> 3 : v; }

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
    if (!pen_ink_t)    v = (uchar)((v & ~0x07) | (pen_ink & 7));
    if (!pen_paper_t)  v = (uchar)((v & ~0x38) | ((pen_paper & 7) << 3));
    if (!pen_bright_t) v = (uchar)((v & ~0x40) | (pen_bright << 6));
    if (!pen_flash_t)  v = (uchar)((v & ~0x80) | (pen_flash << 7));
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
	    pen_x = ill_wrapx(zmem(gptr + 1));
	    pen_y = ill_wrapy(zmem(gptr + 2));
	    ill_plot_mode(pen_x, pen_y, gflag);
	    break;

	case 1:	/* LINE dx,dy  (over+inverse => MOVE only) */
	    nargs = 2;
	    a0 = ill_scaled(zmem(gptr + 1)) * ((gflag & 0x40) ? -1 : 1);
	    a1 = ill_scaled(zmem(gptr + 2)) * ((gflag & 0x80) ? -1 : 1);
	    if ((gflag & 0x08) && (gflag & 0x10))
	    {
		pen_x += a0; pen_y += a1;	/* MOVE */
	    }
	    else
	    {
		ill_line(pen_x, pen_y, pen_x + a0, pen_y + a1, gflag);
		pen_x += a0; pen_y += a1;
	    }
	    pen_x = ill_wrapx(pen_x); pen_y = ill_wrapy(pen_y);
	    break;

	case 2:	/* FILL / BLOCK / SHADE / BSHADE */
	    switch (gflag & 0x30)
	    {
	    case 0x00:	/* FILL: flood at pen + (dx,dy). Does NOT move the pen -
			 * the ROM computes COORDS +/- args but never stores it back. */
		nargs = 2;
		a0 = ill_scaled(zmem(gptr + 1)) * ((gflag & 0x40) ? -1 : 1);
		a1 = ill_scaled(zmem(gptr + 2)) * ((gflag & 0x80) ? -1 : 1);
		ill_fill(ill_wrapx(pen_x + a0), ill_wrapy(pen_y + a1), depth);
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
		ill_shade(ill_wrapx(pen_x + a0), ill_wrapy(pen_y + a1), zmem(gptr + 3),
			  (gflag & 0x10) != 0);
		break;
	    }
	    break;

	case 3:	/* GOSUB: draw sub-picture at scale sc. The pen is NOT restored
		 * afterwards - as on the Spectrum, the sub-picture leaves it at
		 * its last point, and the parent's next MOVE is relative to that. */
	{
	    int sub = zmem(gptr + 1), old_sc = ill_sc;
	    nargs = 1;
	    ill_sc = value & 7;
	    ill_render(gfx_ptrs, zword(gfx_ptrs + 2 * sub), depth + 1);
	    ill_sc = old_sc;
	    break;
	}

	case 4:	/* RPLOT: plot one step in a direction */
	    nargs = 0;
	    pen_x = ill_wrapx(pen_x + ill_rmoves[(value >> 2) & 7][0]);
	    pen_y = ill_wrapy(pen_y + ill_rmoves[(value >> 2) & 7][1]);
	    ill_plot_mode(pen_x, pen_y, gflag);
	    break;

	case 5:	/* PAPER / BRIGHT. The colour value is 0-7 to set, 8 = transparent
		 * (leave unchanged), 9 = contrast; the engine forms it the same way
		 * the ZX PRINT control code does, so honour 8 instead of masking it
		 * down to 0 (PAPER 8 is how a fill keeps the paper it inherited). */
	    nargs = 0;
	    {
		int v = value & 0x0F;
		if (gflag & 0x80) { pen_bright_t = (v == 8); if (v < 8) pen_bright = v & 1; }
		else              { pen_paper_t  = (v == 8); if (v < 8) pen_paper  = v;     }
	    }
	    break;

	case 6:	/* INK / FLASH; 8 is transparent, as above. */
	    nargs = 0;
	    {
		int v = value & 0x0F;
		if (gflag & 0x80) { pen_flash_t = (v == 8); if (v < 8) pen_flash = v & 1; }
		else              { pen_ink_t   = (v == 8); if (v < 8) pen_ink   = v;     }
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

/* Recompute scaling/centring of the picture window, and crop the window's
 * height so the image fills it exactly (no empty vertical band above or below
 * the picture). */
static void pic_layout(void)
{
    glui32 w = 0, h = 0;
    int sx, sy, target_h;
    int dh = (ill_draw_h > 0) ? ill_draw_h : ILL_H;	/* drawn picture height */
    winid_t parent;

    glk_window_get_size(picwin, &w, &h);
    sx = (int)w / ILL_W;
    sy = (int)h / dh;
    pic_scale = (sx < sy) ? sx : sy;
    if (pic_scale < 1)
	pic_scale = 1;

    /* Resize the window's height to the picture's exact rendered height (which,
     * for a split-screen game, is only the top band it actually draws into). */
    target_h = dh * pic_scale;
    parent = glk_window_get_parent(picwin);
    if (parent && target_h > 0 && (int)h != target_h)
    {
	glk_window_set_arrangement(parent,
				   winmethod_Above | winmethod_Fixed, (glui32)target_h, picwin);
	glk_window_get_size(picwin, &w, &h);
	/* The arrangement may have been clamped; honour the actual size. */
	sx = (int)w / ILL_W;
	sy = (int)h / dh;
	pic_scale = (sx < sy) ? sx : sy;
	if (pic_scale < 1)
	    pic_scale = 1;
    }

    pic_xoff = ((int)w - ILL_W * pic_scale) / 2;
    pic_yoff = ((int)h - dh * pic_scale) / 2;
    if (pic_xoff < 0) pic_xoff = 0;
    if (pic_yoff < 0) pic_yoff = 0;
}

/* Repaint the picture after a window resize (evtype_Arrange) or a redraw
 * request (evtype_Redraw). The Fixed cropping we leave behind on pic_layout
 * makes the window stop growing when the parent does, so we first reset the
 * arrangement to the proportional default to let the layout pick up the
 * parent's new available space, then re-layout (which crops down) and re-blit
 * from the stored bitmap. Mirrors the Updates() / Look() flow used by the
 * Scott, Taylor and Plus interpreters. */
static void pic_blit(void);

void pic_relayout(void)
{
    winid_t parent;
    if (!picwin || !picscr)
	return;
    parent = glk_window_get_parent(picwin);
    if (parent)
	glk_window_set_arrangement(parent,
				   winmethod_Above | winmethod_Proportional, 55, picwin);
    pic_layout();
    pic_blit();
}

/* Resolve one pixel to a palette index by combining its bit with its cell's
 * attribute: a set bit shows ink, a clear bit shows paper, both shifted into
 * the bright half of the palette when the cell's bright flag is set. In the
 * swapped half of the flash cycle (`phase` set) a flashing cell shows its ink
 * where its bit is clear and its paper where it is set. */
static int pic_pixel_phase(int x, int y, int phase)
{
    uchar a = *ill_attrp(x, y);
    int bright = (a & 0x40) ? 8 : 0;
    int ink = ill_getpix(x, y);
    if (phase && (a & 0x80))
	ink = !ink;
    return ink
	       ? ((a & 7) + bright)		/* ink */
	       : (((a >> 3) & 7) + bright);	/* paper */
}

static int pic_pixel(int x, int y)
{
    return pic_pixel_phase(x, y, pic_flash_phase);
}

/* Paint screen row `sy` (0 = top) of the picture from column x0 up to x1,
 * one rectangle per run of a colour. */
static void pic_blit_span(int sy, int x0, int x1)
{
    int y = ILL_H - 1 - sy, x = x0;
    while (x < x1)
    {
	int c = pic_pixel(x, y);
	int start = x;
	while (x < x1 && pic_pixel(x, y) == c)
	    x++;
	glk_window_fill_rect(picwin, ZXPalette[c],
			     pic_xoff + start * pic_scale, pic_yoff + sy * pic_scale,
			     (x - start) * pic_scale, pic_scale);
    }
}

/* Whether the cell at attribute row `row` (0 = top), column `col` flashes in
 * a way that shows: its flash bit is set and its ink and paper differ. */
static int pic_cell_flashes(int row, int col)
{
    uchar a = picscr[ZX_BITMAP_SIZE + row * ZX_SCREEN_COLS + col];
    int bright = (a & 0x40) ? 8 : 0;
    return (a & 0x80)
	   && ZXPalette[(a & 7) + bright] != ZXPalette[((a >> 3) & 7) + bright];
}

/* Whether a cell in the band the picture shows flashes. */
static int pic_has_flash(void)
{
    int dh = (ill_draw_h > 0) ? ill_draw_h : ILL_H;
    int row, col;
    if (!picwin || !picscr)
	return 0;
    for (row = 0; row < dh / 8; row++)
	for (col = 0; col < ILL_CX; col++)
	    if (pic_cell_flashes(row, col))
		return 1;
    return 0;
}

/* The timer interval the picture needs: PIC_FLASH_MS while a cell of it
 * flashes, else 0. do_pause() hands the timer back with this when done. */
glui32 pic_flash_interval(void)
{
    return pic_has_flash() ? PIC_FLASH_MS : 0;
}

/* Start the flash cycle afresh for a new picture, or stop the timer when
 * nothing flashes. A new picture is shown unswapped first. */
static void pic_flash_restart(void)
{
    pic_flash_phase = 0;
    pic_flash_ms = 0;
    if (glk_gestalt(gestalt_Timer, 0))
	glk_request_timer_events(pic_flash_interval());
}

/* Count `ms` towards the flash cycle, the time a timer event stood for. On
 * each full PIC_FLASH_MS the flashing cells swap, and only they are
 * repainted. */
void pic_flash_advance(glui32 ms)
{
    int dh, row, col, sy, swaps = 0;
    if (!pic_has_flash())
	return;
    pic_flash_ms += ms;
    while (pic_flash_ms >= PIC_FLASH_MS)
    {
	pic_flash_ms -= PIC_FLASH_MS;
	swaps++;
    }
    if (!(swaps & 1))
	return;
    pic_flash_phase = !pic_flash_phase;
    dh = (ill_draw_h > 0) ? ill_draw_h : ILL_H;
    for (row = 0; row < dh / 8; row++)
	for (col = 0; col < ILL_CX; col++)
	    if (pic_cell_flashes(row, col))
		for (sy = row * 8; sy < row * 8 + 8; sy++)
		    pic_blit_span(sy, col * 8, col * 8 + 8);
}

/* Blit the bitmap+attributes to the picture window (run-length per row; ZX y
 * is flipped). */
static void pic_blit(void)
{
    int sy;
    int dh = (ill_draw_h > 0) ? ill_draw_h : ILL_H;	/* drawn picture height */
    glui32 bg;
    if (!picwin || !picscr)
	return;
    /* The area outside the picture (margins and any band the image does not
     * fill) should match the text window's Normal background rather than a
     * fixed colour, as the Scott, Level9 and Magnetic interpreters do. Re-measure
     * on every blit so it tracks light/dark theme changes (a Redraw event comes
     * through pic_relayout -> pic_blit). */
    if (mainwin && glk_style_measure(mainwin, style_Normal, stylehint_BackColor, &bg))
	glk_window_set_background_color(picwin, bg);
    glk_window_clear(picwin);
    for (sy = 0; sy < dh; sy++)	/* only the band the picture draws into */
	pic_blit_span(sy, 0, ILL_W);
}

/* The deepest screen row (0 = top) of the finished picture with a pixel that
 * looks different from `paper`, the location's starting paper without bright:
 * the blank field the picture was drawn on. Colours are compared, not palette
 * indices, since bright black is black. A flashing cell counts if it shows in
 * either half of its cycle. -1 if the whole picture is blank. */
static int ill_visible_depth(int paper)
{
    int sy, x;
    for (sy = ILL_H - 1; sy >= 0; sy--)
	for (x = 0; x < ILL_W; x++)
	    if (ZXPalette[pic_pixel_phase(x, ILL_H - 1 - sy, 0)] != ZXPalette[paper]
		|| ZXPalette[pic_pixel_phase(x, ILL_H - 1 - sy, 1)] != ZXPalette[paper])
		return sy;
    return -1;
}

/* Close the picture window, if one is open, so the text reclaims its space
 * and a later resize cannot redraw a stale bitmap. */
static void pic_close(void)
{
    if (picwin)
    {
	glk_window_close(picwin, NULL);
	picwin = NULL;
	pic_flash_restart();	/* nothing left to flash: stop the timer */
    }
}

/* Make sure there is a bitmap to draw into and a window to show it in.
 * Returns 0 if either cannot be had. */
static int pic_open(void)
{
    if (!picscr)
    {
	picscr = malloc(ZX_SCREEN_SIZE);
	if (!picscr)
	    return 0;
    }
    if (!picwin)
    {
	/* Put the picture at the very top: split the status window's parent
	 * so the picture sits over the whole [grid + text buffer] stack
	 * rather than between them. The grid has no height now (status_end),
	 * but it is opened after the first picture. */
	winid_t split = (statuswin && glk_window_get_parent(statuswin))
			    ? glk_window_get_parent(statuswin) : mainwin;
	picwin = glk_window_open(split,
				 winmethod_Above | winmethod_Proportional, 55,
				 wintype_Graphics, 0);
	if (!picwin)
	    return 0;
    }
    return 1;
}

/* Set the height of the band the picture shows. The window may have been
 * cropped to an old, shorter band, which would scale a deeper picture down
 * to fit it: hand back the full share first, as pic_relayout does, and let
 * pic_layout crop. */
static void pic_set_height(int h)
{
    winid_t parent = glk_window_get_parent(picwin);
    ill_draw_h = h;
    if (parent)
	glk_window_set_arrangement(parent,
				   winmethod_Above | winmethod_Proportional, 55, picwin);
}

/* De Vises Sten draws its pictures with its own engine (vises.c) into the
 * top 12 character rows. */
static void vises_location_graphic(uchar loc)
{
    if (!pic_open())
	return;
    if (!vises_render(loc, picscr))
    {
	pic_close();
	return;
    }
    if (ill_draw_h != VISES_PIC_H)
	pic_set_height(VISES_PIC_H);
    pic_layout();
    pic_flash_restart();
    pic_blit();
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
static int ill_render_location(uchar loc, uchar *scr, int *paper)
{
    ushort gfx_ptrs, gptr;
    uchar gflag, *keep;

    if (!ill_has_picture(loc))
	return 0;
    gfx_ptrs  = zword(ILL_BASE);
    gptr = zword(gfx_ptrs + 2 * loc);
    gflag = zmem(zword(ILL_BASE + 2) + loc);

    /* The picture starts from the location's flag attribute: ink and paper come
     * from it, but not bright (pictures render without bright unless a BRIGHT
     * command turns it on). INK/PAPER/BRIGHT commands change these as it draws. */
    pen_ink    = gflag & 7;
    pen_paper  = (gflag >> 3) & 7;
    pen_bright = 0;
    pen_flash = 0;
    pen_ink_t = pen_paper_t = pen_bright_t = pen_flash_t = 0;
    pen_x = 0; pen_y = 0;
    ill_sc = 0;
    *paper = pen_paper;

    /* Clear the bitmap and set every cell to the location's initial attribute,
     * so the picture starts as a blank field of its paper colour. */
    memset(scr, 0, ZX_BITMAP_SIZE);
    memset(scr + ZX_BITMAP_SIZE,
	   (uchar)(pen_ink | (pen_paper << 3) | (pen_bright << 6)),
	   ZX_SCREEN_SIZE - ZX_BITMAP_SIZE);

    keep = picscr;
    picscr = scr;
    ill_render(gfx_ptrs, gptr, 0);
    picscr = keep;
    return 1;
}

/* --- Die Strumpfovi's pictures ------------------------------------------- *
 * Die Strumpfovi (and its Slovenian version, Smrkci) draw their pictures with
 * their own code in a modified runner, not The Illustrator. The routine (0x6230
 * on the tape) runs when the location changes: it clears the picture's
 * attributes, then takes the location's picture from a table of words (0 for
 * none) and unpacks it into a 144x80 pixel box at character rows 1-10, columns
 * 1-18, inside a frame that the loading screen draws and an interrupt routine
 * keeps cycling through colours. */

#define STRUMPF_PIC_H 96	/* the frame and picture fill the top 12 rows */

/* The address of the picture table, found from the routine's
 * LD HL,(table); ADD HL,BC; ADD HL,BC; LD E,(HL); INC HL; LD D,(HL);
 * LD A,E; OR D; JR Z,..; EX DE,HL; LD BC,0xA708; AND A; LD D,0.
 * 0 if the game doesn't have it. */
static ushort strumpf_table(void)
{
    static const uchar pat[] = { 0x09, 0x09, 0x5E, 0x23, 0x56, 0x7B, 0xB2, 0x28,
	0, 0xEB, 0x01, 0x08, 0xA7, 0x16, 0x00 };
    unsigned a, i;

    for (a = 0x5C00; a < 0x8000; a++)
    {
	if (zmem((ushort)a) != 0x2A)
	    continue;
	for (i = 0; i < sizeof pat; i++)
	    if (i != 8 && zmem((ushort)(a + 3 + i)) != pat[i])
		break;
	if (i == sizeof pat)
	    return zword(zword((ushort)(a + 1)));
    }
    return 0;
}

/* Offset in the display file of byte column `c` on screen pixel row `r`. */
static int zx_byte_offset(int r, int c)
{
    return (r & 0xC0) << 5 | (r & 7) << 8 | (r & 0x38) << 2 | c;
}

/* The frame round the picture, as the loading screen draws it: a rounded
 * band of pixels round the edge of character rows 0-11, columns 0-19, the
 * same at the top and bottom, narrower at the sides in three places. Its
 * colours are those of one moment of the interrupt routine's cycle: a
 * repeating run of red to white round the 60 border cells. */
static void strumpf_frame(uchar *scr)
{
    static const uchar top_mid[4] = { 0xFC, 0x3F, 0xFF, 0xFF };
    int r, c, i;

    for (r = 0; r < 8; r++)
	for (c = 0; c < 20; c++)
	{
	    uchar v;
	    if (r < 2)
		v = 0;
	    else if (r == 2)
		v = c == 0 ? 0x1F : c == 19 ? 0xF8 : top_mid[(c - 1) & 3];
	    else if (r < 7)
		v = c == 0 ? 0x3F : c == 19 ? 0xFC : 0xFF;
	    else
		v = c == 0 ? 0x3E : c == 19 ? 0x7C : 0;
	    scr[zx_byte_offset(r, c)] = v;
	    scr[zx_byte_offset(STRUMPF_PIC_H - 1 - r, c)] = v;
	}
    for (r = 8; r < STRUMPF_PIC_H - 8; r++)
    {
	int narrow = (r + 18) % 32 < 4;	/* rows 14-17, 46-49, 78-81 */
	scr[zx_byte_offset(r, 0)] = narrow ? 0x1E : 0x3E;
	scr[zx_byte_offset(r, 19)] = narrow && r != 49 ? 0x78 : 0x7C;
    }

    /* Clockwise from the top left corner. */
    for (i = 0; i < 60; i++)
    {
	uchar a = (uchar)(2 + (i + 5) % 6);
	if (i < 20)
	    r = 0, c = i;
	else if (i < 31)
	    r = i - 19, c = 19;
	else if (i < 50)
	    r = 11, c = 49 - i;
	else
	    r = 60 - i, c = 0;
	scr[ZX_BITMAP_SIZE + r * 32 + c] = a;
    }
}

/* Draw location `loc`'s picture and its frame into `scr`, a ZX_SCREEN_SIZE
 * display file, the rest of which is cleared. A location with no picture
 * shows an empty black box, as the game leaves it. Returns 0 if the game
 * doesn't draw pictures this way. */
static int strumpf_render(uchar loc, uchar *scr)
{
    ushort table = strumpf_table(), p;
    int y, x, n, row, col;

    if (!table || loc >= nloc)
	return 0;
    memset(scr, 0, ZX_SCREEN_SIZE);
    strumpf_frame(scr);
    p = zword((ushort)(table + 2 * loc));
    if (!p)
	return 1;
    /* The table has fewer entries than the game has locations, and the
     * words after it are not pictures. */
    if (p < 0x5C00)
	return 0;

    /* The bitmap, row by row from the top, 18 bytes to a row. A 0 byte is
     * followed by a count of 0 bytes to write. */
    n = 0;
    for (y = 8; y < 88; y++)
	for (x = 1; x <= 18; x++)
	{
	    uchar b = 0;
	    if (n)
		n--;
	    else
	    {
		if (p >= 0xFFFF)
		    return 1;
		if ((b = zmem(p++)) == 0)
		    n = (zmem(p++) - 1) & 0xFF;
	    }
	    scr[zx_byte_offset(y, x)] = b;
	}

    /* The attributes, as (attribute, count) pairs, written backwards from
     * the bottom right cell. A count of 0 is 256. */
    row = 10;
    col = 18;
    for (;;)
    {
	uchar a, c;
	if (p >= 0xFFFF)
	    return 1;
	a = zmem(p);
	c = zmem((ushort)(p + 1));
	p += 2;
	do
	{
	    scr[ZX_BITMAP_SIZE + row * 32 + col] = a;
	    if (--col == 0)
	    {
		col = 18;
		if (--row == 0)
		    return 1;
	    }
	} while (--c);
    }
}

/* Show location `loc`'s picture in its frame at the top of the window. */
static void strumpf_location_graphic(uchar loc)
{
    if (!pic_open())
	return;
    strumpf_render(loc, picscr);
    if (ill_draw_h != STRUMPF_PIC_H)
	pic_set_height(STRUMPF_PIC_H);
    pic_layout();
    pic_flash_restart();
    pic_blit();
}

/* Draw the picture for location `loc` into `scr`, a ZX_SCREEN_SIZE display
 * file, without touching any window: the picture test compares it with what
 * the game's own code draws on an emulated Spectrum. Returns the height in
 * pixel rows of the band the picture engine draws into (the rest of `scr` is
 * whatever the engine left there), or 0 if the location has no picture. */
int picture_render(uchar loc, uchar *scr)
{
    int paper;

    if (arch != ARCH_SPECTRUM)
	return 0;
    if (vises_detect())
	return vises_render(loc, scr) ? VISES_PIC_H : 0;
    if (strumpf_render(loc, scr))
	return STRUMPF_PIC_H;
    return ill_render_location(loc, scr, &paper) ? ILL_H : 0;
}

/* Draw the picture for location `loc`, if it has one, into a graphics window
 * above the text. Returns silently when graphics are unavailable or the game
 * has no pictures. */
void draw_location_graphic(uchar loc)
{
    int paper0;

    if (arch != ARCH_SPECTRUM)
	return;
    if (!setting_graphics() || !glk_gestalt(gestalt_Graphics, 0))
	return;

    if (vises_detect())
    {
	vises_location_graphic(loc);
	return;
    }
    if (strumpf_table())
    {
	strumpf_location_graphic(loc);
	return;
    }

    /* At a location with no picture, tear down any window left from a
     * previous one, so the text reclaims that space and a later resize cannot
     * redraw the stale bitmap. */
    if (!ill_has_picture(loc))
    {
	pic_close();
	return;
    }
    if (!pic_open())
	return;
    ill_render_location(loc, picscr, &paper0);

    {
	/* Grow the picture-area height to the deepest visible row so far,
	 * rounded up to a character cell. Monotonic, so a split-screen game
	 * settles on its fixed top band and a fullscreen game expands to the
	 * full height. */
	int sy = ill_visible_depth(paper0);
	int h = ((sy >> 3) + 1) << 3;
	if (sy >= 0 && h > ill_draw_h)
	    pic_set_height(h);
    }

    pic_layout();
    pic_flash_restart();
    pic_blit();
}
