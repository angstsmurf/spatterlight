/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  sagagraphics.c
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 *
 *  Created by Petter Sjölund on 2022-09-07.
 */

#include <stdlib.h>
#include <ctype.h>
#include <string.h>

#include "apple2draw.h"
#include "pixelruns.h"
#include "sagadraw_host.h"
#include "apple2_vector_draw.h"
#include "atari_8bit_vector_draw.h"
#include "vector_common.h"
#include "common_file_utils.h"
#include "rtpi_graphics.h"
#include "glk.h"
#include "scott.h"
#include "detect_game.h"

#include "sagagraphics.h"

int pixel_size;
int x_offset = 0;
/* The y_offset global is only used by the title image.
 We always position the in-game graphics
 relative to the graphics window top.
 Images have an internal "y origin" value
 that determines their vertical position. */
int y_offset = 0;
/* The first picture column to draw */
int left_margin = 0;

USImage *USImages = NULL;

int HasGraphics(void)
{
    return (USImages != NULL);
}

void DrawImageOrVector(void) {
    if (!Graphics)
        return;
    if (USImages && (USImages->systype == SYS_APPLE2_LINES || USImages->systype == SYS_ATARI8_LINES)) {
        /* DrawSomeVectorPixels() picks the Apple II or Atari 8-bit
           renderer from CurrentSys, which matches the image system type */
        if (gli_slowdraw)
            glk_request_timer_events(TimerDelay());
        else
            DrawSomeVectorPixels(1);
    } else if (CurrentSys == SYS_APPLE2 && USImages) {
        DrawApple2ImageFromVideoMem();
    } else if (CurrentGame == RETURN_TO_PIRATES_ISLE) {
        DrawRTPIFromMem();
    }
}

USImage *NewImage(void)
{
    USImage *new = MemCalloc(sizeof(USImage));
    new->index = -1;
    return new;
}

USImage *AddImage(USImageType usage, int index, MachineType systype,
                  uint8_t *data, size_t datasize)
{
    USImage *image = NewImage();
    image->usage = usage;
    image->index = index;
    image->systype = systype;
    image->imagedata = data;
    image->datasize = datasize;

    USImage **link = &USImages;
    while (*link != NULL)
        link = &(*link)->next;
    *link = image;
    return image;
}

void FreeImages(void)
{
    while (USImages != NULL) {
        USImage *next = USImages->next;
        free(USImages->imagedata);
        free(USImages);
        USImages = next;
    }
}

void SetColor(int32_t index, glui32 color)
{
    pal[index] = color;
}

/* The pixels of a picture drawn in one go, between StartPixelRuns() and
   FlushPixelRuns(), are sent as rectangles (pixelruns.c) */
static PixelRuns pixel_runs;
static int collecting_runs = 0;

/* Start collecting the pixels of a picture into runs. Only for a picture
   that is drawn in one go: nothing else may draw to the graphics window,
   and no event may be waited for, before FlushPixelRuns(). */
void StartPixelRuns(void)
{
    collecting_runs = 1;
}

/* Send what is left of the picture and go back to drawing every pixel
   as it comes. */
void FlushPixelRuns(void)
{
    PixelRunsFlush(&pixel_runs, Graphics);
    collecting_runs = 0;
}

void PutPixelWithWidth(glsi32 xpos, glsi32 ypos, int32_t color, int pixel_width)
{
    if (!Graphics || xpos < 0 || xpos < left_margin) {
        return;
    }

    glsi32 x = xpos * pixel_size + x_offset;
    glsi32 y = ypos * pixel_size + y_offset;

    if (collecting_runs)
        PixelRunsFill(&pixel_runs, Graphics, pal[color], x, y, pixel_size * pixel_width, pixel_size);
    else
        glk_window_fill_rect(Graphics, pal[color], x, y, pixel_size * pixel_width, pixel_size);
}

void PutPixel(glsi32 xpos, glsi32 ypos, int32_t color)
{
    PutPixelWithWidth(xpos, ypos, color, 1);
}

void PutDoublePixel(glsi32 xpos, glsi32 ypos, int32_t color)
{
    PutPixelWithWidth(xpos, ypos, color, 2);
}

void RectFill(int32_t x, int32_t y, int32_t width, int32_t height,
              int32_t color)
{
    if (!Graphics)
        return;

    glk_window_fill_rect(Graphics, pal[color], x * pixel_size + x_offset,
                         y * pixel_size + y_offset, width * pixel_size,
                         height * pixel_size);
}

/* DefinePalette() gives every palette but these three the C64 colours,
   in which white is 1 and blue is 6. The others are in Spectrum order:
   bright white is 15 and bright blue is 9. */
int PaletteHasC64Colours(void)
{
    return palchosen != ZX && palchosen != ZXOPT && palchosen != VGA;
}

int WhiteColour(void)
{
    return PaletteHasC64Colours() ? 1 : 15;
}

int BlueColour(void)
{
    return PaletteHasC64Colours() ? 6 : 9;
}

int IsSagaImage(const char *name)
{
    if (name == NULL)
        return 0;
    size_t len = strlen(name);
    if (len < 4)
        return 0;
    char c = name[0];
    if (c == 'R' || c == 'B' || c == 'S') {
        for (int i = 1; i < 4; i++)
            if (!isdigit(name[i]))
                return 0;
        return 1;
    }
    return 0;
}

uint8_t *FindImageFile(const char *shortname, size_t *datasize)
{
    *datasize = 0;
    uint8_t *data = NULL;
    size_t pathlen = strlen(DirPath) + strlen(shortname) + 5;
    char *filename = MemAlloc(pathlen);
    int n = snprintf(filename, pathlen, "%s%s.PAK", DirPath, shortname);
    if (n > 0) {
        data = ReadFileIfExists(filename, datasize);
        if (data == NULL) {
            fprintf(stderr, "Could not find or read image file %s\n", filename);
        }
    }
    free(filename);
    return data;
}

