/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  pixelruns.c
 *
 *  A bitmap picture is decoded a pixel at a time in runs of one colour:
 *  left to right along the rows on MS-DOS, down 8-pixel columns on the
 *  Commodore 64 and Atari. Each fill_rect is a round trip to the window
 *  server, so the pixels are collected here: those of one colour that
 *  follow each other on a row into a run, and runs that lie exactly under
 *  each other into a block, which is sent as a single rectangle.
 *
 *  The rectangles go to the window that the caller names when they are
 *  sent, or nowhere if that is NULL. Nothing else may draw to the window
 *  until PixelRunsFlush().
 */

#include <stddef.h>

#include "pixelruns.h"

static void SendBlock(PixelRuns *runs, winid_t win)
{
    PixelRect *block = &runs->block;
    if (block->width == 0)
        return;
    if (win != NULL)
        glk_window_fill_rect(win, block->color, block->x, block->y,
            block->width, block->height);
    block->width = 0;
}

/* The run is finished: add it to the block if it continues it downwards,
   otherwise the block is finished too and the run starts a new one. */
static void CloseRun(PixelRuns *runs, winid_t win)
{
    PixelRect *run = &runs->run, *block = &runs->block;
    if (run->width == 0)
        return;
    if (block->width != 0 && run->color == block->color
        && run->x == block->x && run->width == block->width
        && run->y == block->y + (glsi32)block->height) {
        block->height += run->height;
    } else {
        SendBlock(runs, win);
        *block = *run;
    }
    run->width = 0;
}

void PixelRunsFill(PixelRuns *runs, winid_t win, glui32 color, glsi32 x,
    glsi32 y, glui32 width, glui32 height)
{
    if (width == 0 || height == 0)
        return;

    PixelRect *run = &runs->run;
    glsi32 right = x + (glsi32)width;
    glsi32 run_right = run->x + (glsi32)run->width;

    /* A rectangle of the same colour on the same row that touches or
       overlaps the collected run covers the same pixels when joined to
       it. Anything else is drawn after the run, keeping the order. */
    if (run->width != 0 && color == run->color
        && y == run->y && height == run->height
        && x <= run_right && right >= run->x) {
        if (x < run->x)
            run->x = x;
        if (right > run_right)
            run_right = right;
        run->width = (glui32)(run_right - run->x);
        return;
    }

    CloseRun(runs, win);
    run->color = color;
    run->x = x;
    run->y = y;
    run->width = width;
    run->height = height;
}

/* Send everything collected */
void PixelRunsFlush(PixelRuns *runs, winid_t win)
{
    CloseRun(runs, win);
    SendBlock(runs, win);
}
