/* picwin.c: the location pictures on screen.
 *
 * Four engines draw a location's picture into a Spectrum screen: The
 * Illustrator (illustrator.c), De Vises Sten's (vises.c), Die
 * Strumpfovi's (strumpf.c) and Eurorun's (eurorun.c). This file picks the
 * game's engine and shows what it drew in a graphics window above the text, with the screen's
 * FLASH; the picture test (cli_glk.c) takes the screen itself, through
 * picture_render().
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "decompressz80.h"
#include "illustrator.h"
#include "picture.h"
#include "screen.h"
#include "settings.h"
#include "eurorun.h"
#include "strumpf.h"
#include "vises.h"

#define PIC_CX (PIC_W / 8)	/* attribute cells across (32) */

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
 * anything but the location's blank paper (pic_visible_depth) and keep the
 * session's running maximum, rounded up to a character cell, as the window
 * height (pic_draw_h). It is measured on the finished picture rather than on
 * every pixel or cell touched, because a fill can flood the whole empty area
 * below the band without changing how it looks: Robin of Sherlock's forest path
 * SHADEs the background with pattern 0 in black on black. It starts at 0
 * ("unknown" -> treat as full height) and only ever grows, so the graphics
 * window settles at the game's true picture-area height without flicking
 * shorter for sparsely drawn rooms. */
static int     pic_draw_h = 0;	/* picture-area height in pixels (0 = unknown) */

/* FLASH. A cell with the flash bit (0x80) set swaps its ink and paper every 16
 * frames of the Spectrum's 50 Hz display, so 320 ms each way. We keep the bit
 * in the attribute file, show the cell swapped while pic_flash_phase is set,
 * and repaint only the flashing cells on a Glk timer. pic_flash_ms is the time
 * gathered towards the next swap. */
#define PIC_FLASH_MS 320
static int    pic_flash_phase = 0;
static glui32 pic_flash_ms = 0;

/* What the last full blit put in the window: the screen it was drawn from
 * and how it was laid out. A location described again with the same picture
 * (a LOOK, or a game whose process table describes every turn) is not
 * redrawn: a third of all blits were the picture already showing. Cleared
 * when the window closes and when a flash swap leaves the window showing
 * something else. */
static uchar *pic_shown = NULL;
static int pic_shown_valid = 0;
static struct pic_look {
    int dh, scale, xoff, yoff;
    glui32 w, h, bg;
    int bg_known;
} pic_shown_look;

/* Recompute scaling/centring of the picture window, and crop the window's
 * height so the image fills it exactly (no empty vertical band above or below
 * the picture). */
static void pic_layout(void)
{
    glui32 w = 0, h = 0;
    int sx, sy, target_h;
    int dh = (pic_draw_h > 0) ? pic_draw_h : PIC_H;	/* drawn picture height */
    winid_t parent;

    glk_window_get_size(picwin, &w, &h);
    sx = (int)w / PIC_W;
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
	sx = (int)w / PIC_W;
	sy = (int)h / dh;
	pic_scale = (sx < sy) ? sx : sy;
	if (pic_scale < 1)
	    pic_scale = 1;
    }

    pic_xoff = ((int)w - PIC_W * pic_scale) / 2;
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

/* Resolve screen row `sy` (0 = top) of the picture, columns x0 to x1, to
 * palette indices in out[x0..x1): each pixel's bit combined with its cell's
 * attribute. A set bit shows ink, a clear bit shows paper, both shifted
 * into the bright half of the palette when the cell's bright flag is set.
 * In the swapped half of the flash cycle (`phase` set) a flashing cell
 * shows its ink where its bit is clear and its paper where it is set.
 * A row at a time, since a picture is redrawn at every location: a call
 * per pixel was a tenth of a walkthrough's time. */
static void pic_row(int sy, int phase, int x0, int x1, uchar out[PIC_W])
{
    const uchar *bits = picscr + ZXBitmapOffset(sy, 0);
    const uchar *attrs = picscr + ZX_BITMAP_SIZE + (sy >> 3) * ZX_SCREEN_COLS;
    int x;

    for (x = x0; x < x1; x++)
    {
	uchar a = attrs[x >> 3];
	int bright = (a & 0x40) ? 8 : 0;
	int ink = (bits[x >> 3] >> (7 - (x & 7))) & 1;
	if (phase && (a & 0x80))
	    ink = !ink;
	out[x] = (uchar)(ink ? (a & 7) + bright		/* ink */
			 : ((a >> 3) & 7) + bright);	/* paper */
    }
}

/* Paint screen row `sy` (0 = top) of the picture from column x0 up to x1,
 * one rectangle per run of a colour. */
static void pic_blit_span(int sy, int x0, int x1)
{
    uchar row[PIC_W];
    int x = x0;

    pic_row(sy, pic_flash_phase, x0, x1, row);
    while (x < x1)
    {
	int c = row[x];
	int start = x;
	while (x < x1 && row[x] == c)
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
    int dh = (pic_draw_h > 0) ? pic_draw_h : PIC_H;
    int row, col;
    if (!picwin || !picscr)
	return 0;
    for (row = 0; row < dh / 8; row++)
	for (col = 0; col < PIC_CX; col++)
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
    pic_shown_valid = 0;
    dh = (pic_draw_h > 0) ? pic_draw_h : PIC_H;
    for (row = 0; row < dh / 8; row++)
	for (col = 0; col < PIC_CX; col++)
	    if (pic_cell_flashes(row, col))
		for (sy = row * 8; sy < row * 8 + 8; sy++)
		    pic_blit_span(sy, col * 8, col * 8 + 8);
}

/* How the picture would be drawn now. */
static void pic_measure_look(struct pic_look *look)
{
    memset(look, 0, sizeof *look);
    look->dh = (pic_draw_h > 0) ? pic_draw_h : PIC_H;
    look->scale = pic_scale;
    look->xoff = pic_xoff;
    look->yoff = pic_yoff;
    glk_window_get_size(picwin, &look->w, &look->h);
    look->bg_known = mainwin
	&& glk_style_measure(mainwin, style_Normal, stylehint_BackColor, &look->bg);
}

/* Whether the window already shows picscr as it would be drawn now. */
static int pic_already_shown(void)
{
    struct pic_look look;

    if (!pic_shown_valid || pic_flash_phase)
	return 0;
    pic_measure_look(&look);
    return !memcmp(&look, &pic_shown_look, sizeof look)
	&& !memcmp(pic_shown, picscr, ZX_SCREEN_SIZE);
}

/* Blit the bitmap+attributes to the picture window (run-length per row; ZX y
 * is flipped). */
static void pic_blit(void)
{
    int sy;
    int dh = (pic_draw_h > 0) ? pic_draw_h : PIC_H;	/* drawn picture height */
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
	pic_blit_span(sy, 0, PIC_W);

    if (!pic_shown)
	pic_shown = malloc(ZX_SCREEN_SIZE);
    pic_shown_valid = pic_shown && !pic_flash_phase;
    if (pic_shown_valid)
    {
	memcpy(pic_shown, picscr, ZX_SCREEN_SIZE);
	pic_measure_look(&pic_shown_look);
    }
}

/* Close the picture window, if one is open, so the text reclaims its space
 * and a later resize cannot redraw a stale bitmap. */
static void pic_close(void)
{
    if (picwin)
    {
	glk_window_close(picwin, NULL);
	picwin = NULL;
	pic_shown_valid = 0;
	pic_flash_restart();	/* nothing left to flash: stop the timer */
    }
}

/* Make sure there is a window to show the picture in. Returns 0 if there
 * cannot be one. */
static int pic_open(void)
{
    if (!picwin)
    {
	/* Put the picture at the very top: split the status window's parent
	 * so the picture sits over the whole [grid + text buffer] stack
	 * rather than between them. The grid has no height now (describe_end),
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
    pic_draw_h = h;
    if (parent)
	glk_window_set_arrangement(parent,
				   winmethod_Above | winmethod_Proportional, 55, picwin);
}

/* The deepest screen row (0 = top) of the finished picture with a pixel that
 * looks different from `paper`, the location's starting paper without bright:
 * the blank field the picture was drawn on. Colours are compared, not palette
 * indices, since bright black is black. A flashing cell counts if it shows in
 * either half of its cycle. -1 if the whole picture is blank. */
static int pic_visible_depth(int paper)
{
    uchar steady[PIC_W], swapped[PIC_W];
    int sy, x;
    for (sy = PIC_H - 1; sy >= 0; sy--)
    {
	pic_row(sy, 0, 0, PIC_W, steady);
	pic_row(sy, 1, 0, PIC_W, swapped);
	for (x = 0; x < PIC_W; x++)
	    if (ZXPalette[steady[x]] != ZXPalette[paper]
		|| ZXPalette[swapped[x]] != ZXPalette[paper])
		return sy;
    }
    return -1;
}


/* --- The engines ---------------------------------------------------------- */

/* An engine draws location `loc`'s picture into `scr`, a ZX_SCREEN_SIZE
 * display file, and sets *paper to the paper the picture starts on;
 * render() returns 0 if the location has no picture. The picture fills
 * the top `height` pixel rows, or with height 0 as deep as it shows
 * anything (see pic_draw_h). A `framed` engine draws a frame that stays on
 * screen at a location without a picture. off(), if there is one, says
 * that the game has turned its pictures off. The last engine is the
 * default. */
static const struct picture_engine {
    int (*detect)(void);
    int (*render)(uchar loc, uchar *scr, int *paper);
    int height;
    int framed;
    int (*off)(void);
} engines[] = {
    { vises_detect, vises_render, VISES_PIC_H, 0, NULL },
    { strumpf_detect, strumpf_render, STRUMPF_PIC_H, 1, NULL },
    { eurorun_detect, eurorun_render, EURORUN_PIC_H, 0, eurorun_off },
    { NULL, ill_render_location, 0, 0, NULL },
};

static const struct picture_engine *picture_engine(void)
{
    const struct picture_engine *e = engines;
    while (e->detect && !e->detect())
	e++;
    return e;
}

/* Draw the picture for location `loc` into `scr`, a ZX_SCREEN_SIZE display
 * file, without touching any window: the picture test compares it with what
 * the game's own code draws on an emulated Spectrum. Returns the height in
 * pixel rows of the band the picture engine draws into (the rest of `scr` is
 * whatever the engine left there), or 0 if the location has no picture. */
int picture_render(uchar loc, uchar *scr)
{
    const struct picture_engine *e;
    int paper;

    if (arch != ARCH_SPECTRUM)
	return 0;
    e = picture_engine();
    if (!e->render(loc, scr, &paper))
	return 0;
    return e->height ? e->height : PIC_H;
}

/* Draw the picture for location `loc`, if it has one, into a graphics window
 * above the text. Returns silently when graphics are unavailable or the game
 * has no pictures. */
void draw_location_graphic(uchar loc)
{
    const struct picture_engine *e;
    int paper;

    if (arch != ARCH_SPECTRUM)
	return;
    if (!setting_graphics() || !glk_gestalt(gestalt_Graphics, 0))
	return;
    if (!picscr && !(picscr = malloc(ZX_SCREEN_SIZE)))
	return;

    /* At a location with no picture, tear down any window left from a
     * previous one, so the text reclaims that space and a later resize cannot
     * redraw the stale bitmap. */
    e = picture_engine();
    if (((e->off && e->off()) || !e->render(loc, picscr, &paper))
	&& !e->framed)
    {
	pic_close();
	return;
    }
    if (!pic_open())
	return;

    if (e->height)
    {
	if (pic_draw_h != e->height)
	    pic_set_height(e->height);
    }
    else
    {
	/* Grow the picture-area height to the deepest visible row so far,
	 * rounded up to a character cell. Monotonic, so a split-screen game
	 * settles on its fixed top band and a fullscreen game expands to the
	 * full height. */
	int sy = pic_visible_depth(paper);
	int h = ((sy >> 3) + 1) << 3;
	if (sy >= 0 && h > pic_draw_h)
	    pic_set_height(h);
    }

    pic_layout();
    if (pic_already_shown())
    {
	pic_flash_restart();
	return;
    }
    pic_flash_restart();
    pic_blit();
}
