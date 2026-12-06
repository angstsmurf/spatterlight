/* loadscreen.c: the Spectrum loading screen a game file has, and showing
 * it before the game starts.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include "unquill.h"

#include "decompressz80.h"
#include "zx_title.h"   /* shared ZX loading-screen title renderer */

#include "load.h"
#include "loaders.h"

/* A ZX Spectrum loading screen (SCREEN$) is a 6912-byte dump of the display
 * file: 6144 bytes of bitmap followed by 768 bytes of colour attributes (one
 * byte per 8x8 cell). Of a .z80 snapshot, a tape or an MGT disk we keep a copy
 * here so it can be shown as a title image before the game starts. NULL when
 * absent.
 * The format geometry (ZX_SCREEN_SIZE, ZX_BITMAP_SIZE, ZX_SCREEN_WIDTH/HEIGHT,
 * ZX_SCREEN_COLS) and the decode helpers come from decompressz80.h. */
static uchar *zxloadscreen = NULL;

/* The loading screen kept from the last file loaded, or NULL. */
const uchar *loaded_screen(void)
{
    return zxloadscreen;
}

void loadscreen_keep(const uchar *screen)
{
    free(zxloadscreen);
    zxloadscreen = malloc(ZX_SCREEN_SIZE);
    if (zxloadscreen)
	memcpy(zxloadscreen, screen, ZX_SCREEN_SIZE);
}

/* --- ZX Spectrum loading-screen (SCREEN$) display ----------------------- *
 * The scaled/centred drawing and the slow reveal live in the shared ZXTitle
 * renderer (zx_title.h); here we just set up the window, hand it the captured
 * SCREEN$ with unquill's palette, and tear the window down afterward. */

/* If a usable loading screen was captured from the snapshot, show it in a
 * graphics window and wait for a keypress before starting the game. Replaces
 * mainwin for the duration and opens a fresh text window afterwards. */
void show_zx_loadscreen(void)
{
    winid_t zx_gw, keywin;
    int slow = 0;

    if (!zxloadscreen)
	return;
#ifdef SPATTERLIGHT
    if (!gli_enable_graphics)
    {
	free(zxloadscreen);
	zxloadscreen = NULL;
	return;
    }
#endif
    if (!glk_gestalt(gestalt_Graphics, 0) || ZXScreenIsBlackOnWhite(zxloadscreen))
    {
	free(zxloadscreen);
	zxloadscreen = NULL;
	return;
    }

    if (mainwin)
    {
	glk_window_close(mainwin, NULL);
	mainwin = NULL;
    }

    zx_gw = glk_window_open(0, 0, 0, wintype_Graphics, 0);
    if (zx_gw)
    {
	glk_window_set_background_color(zx_gw, 0x000000);
	glk_window_clear(zx_gw);

	/* Graphics windows can take key input directly on some libraries;
	 * otherwise borrow a one-line text window below for the keypress. */
	if (glk_gestalt(gestalt_GraphicsCharInput, 0))
	{
	    keywin = zx_gw;
	}
	else
	{
	    keywin = glk_window_open(zx_gw, winmethod_Below | winmethod_Fixed, 1,
				     wintype_TextBuffer, 0);
	    if (!keywin)
		keywin = zx_gw;
	}

#ifdef SPATTERLIGHT
	/* Revealed slowly only when both slow drawing and delays are on */
	slow = gli_slowdraw && gli_sa_delays;
#endif
	/* unquill uses the authentic ZX RGB palette and sits the picture a
	 * little above centre (vcentre divisor 3); a NULL order reveals it
	 * linearly, top to bottom, as a real Spectrum loaded from tape. */
	ZXTitle title = { zx_gw, ZXPalette, 3, 0, 0, 0 };
	ZXTitleShow(&title, zxloadscreen, keywin, slow, NULL, 0);

	if (keywin != zx_gw)
	    glk_window_close(keywin, NULL);
	glk_window_close(zx_gw, NULL);
	zx_gw = NULL;
    }

    /* Back to a fresh text window for the game itself. */
    mainwin = glk_window_open(0, 0, 0, wintype_TextBuffer, 0);
    if (!mainwin)
    {
	fprintf(stderr, "could not create glk window!\n");
	exit(1);
    }
    glk_set_window(mainwin);

    free(zxloadscreen);
    zxloadscreen = NULL;
}
