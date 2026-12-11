/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  pixelruns.h
 *
 *  Pixels of a picture collected into rectangles before they go to Glk.
 */

#ifndef pixelruns_h
#define pixelruns_h

#include "glk.h"

typedef struct {
    glui32 color;
    glsi32 x, y;
    glui32 width, height; /* width 0: empty */
} PixelRect;

/* The rectangles not sent yet. Zeroed, it is empty. */
typedef struct {
    PixelRect run;   /* The row being collected */
    PixelRect block; /* The finished runs above it */
} PixelRuns;

void PixelRunsFill(PixelRuns *runs, winid_t win, glui32 color, glsi32 x,
    glsi32 y, glui32 width, glui32 height);
void PixelRunsFlush(PixelRuns *runs, winid_t win);

#endif /* pixelruns_h */
