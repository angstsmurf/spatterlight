/*
 * glk_title.c -- the title pictures some games show before they start.
 *
 * See glk.c for the authors and the licence.
 */

#include "glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port title pictures                                            */
/*---------------------------------------------------------------------*/

/*
 * A title shown before the game that is no picture of the graphics file,
 * as the Amiga's, in 0x00RRGGBB pixels each as wide as two rows are high
 * (ms_loaded_game's title_rgb), while it is shown; px is NULL otherwise.
 */
rgbsurf_t gms_title_surface = { 0, 0, NULL };

/* Wait for a key before going on from a title. */
static void
gms_title_wait_key (void)
{
  event_t event;

  gms_normal_string ("[Press any key to begin.]\n");
  gms_output_flush ();
  glk_request_char_event (gms_window.main);
  gms_event_wait (evtype_CharInput, &event);
}

/*
 * gms_show_title_picture()
 *
 * Show the title picture of a game that has one it doesn't show itself, as
 * Jinxter for the Atari ST, and wait for a key before the game starts.  The
 * game's own first picture replaces it.
 */
static void
gms_show_title_picture (type32 picture)
{
  ms_showpic (picture, 2);
  if (!gms_graphics_are_displayed ())
    return;
  gms_title_wait_key ();
  glk_window_clear (gms_window.main);
}

/*
 * gms_title_rect()
 * gms_title_paint()
 *
 * Paint the title in gms_title_surface into the graphics window, sized as
 * a picture half as many rows high would be, its pairs of rows averaged
 * when the pixels are too small to show each.  A title too large for the
 * window even so, as the CPC's in a short one, is shown at half the size.
 */
static void
gms_title_rect (void *context, unsigned int color, int x, int y,
                int width, int height)
{
  const int *offset = context;

  glk_window_fill_rect (gms_window.graphics, color, offset[0] + x,
                        offset[1] + y, width, height);
}

/* Half the title in both directions, each pixel the average of four.  Its
   px is NULL if there is no memory for it. */
static rgbsurf_t
gms_title_halved (const rgbsurf_t *title)
{
  rgbsurf_t half;
  int x, y, shift;

  half.w = title->w / 2;
  half.h = title->h / 2;
  half.px = malloc ((size_t) half.w * half.h * sizeof (*half.px));
  for (y = 0; half.px && y < half.h; y++)
    for (x = 0; x < half.w; x++)
      {
        const unsigned int *from =
            title->px + (size_t) 2 * y * title->w + 2 * x;
        unsigned int color = 0;

        for (shift = 0; shift < 24; shift += 8)
          color |= ((from[0] >> shift & 0xff) + (from[1] >> shift & 0xff)
                    + (from[title->w] >> shift & 0xff)
                    + (from[title->w + 1] >> shift & 0xff)) / 4 << shift;
        half.px[(size_t) y * half.w + x] = color;
      }
  return half;
}

void
gms_title_paint (void)
{
  const rgbsurf_t *title = &gms_title_surface;
  type16 height = (type16) ((title->h + 1) / 2);
  int offset[2], pixel, x, y;
  rgbsurf_t scaled, half = { 0, 0, NULL };

  if (!gms_window.graphics || !title->px)
    return;
  gms_graphics_place_picture (gms_window.graphics, (type16) title->w, height,
                              &offset[0], &offset[1]);
  if ((offset[0] < 0 || offset[1] < 0) && title->w > 1 && title->h > 1)
    half = gms_title_halved (title);
  if (half.px)
    {
      title = &half;
      height = (type16) ((title->h + 1) / 2);
      gms_graphics_place_picture (gms_window.graphics,
                                  (type16) title->w, height,
                                  &offset[0], &offset[1]);
    }
  pixel = gms_graphics.pixel;
  gms_graphics_clear_and_border (gms_window.graphics, offset[0], offset[1],
                                 pixel, (type16) title->w, height);

  scaled.w = title->w * pixel;
  scaled.h = height * pixel;
  scaled.px = malloc ((size_t) scaled.w * scaled.h * sizeof (*scaled.px));
  if (!scaled.px)
    {
      free (half.px);
      return;
    }
  for (y = 0; y < scaled.h; y++)
    {
      /* The rows of the title that this row of the window covers. */
      int first = 2 * y / pixel, last = (2 * y + 2) / pixel;
      unsigned int *out = scaled.px + (size_t) y * scaled.w;

      if (last <= first)
        last = first + 1;
      if (last > title->h)
        last = title->h;
      if (first >= last)
        first = last - 1;
      for (x = 0; x < title->w; x++)
        {
          unsigned int red = 0, green = 0, blue = 0, color;
          int row, count = last - first, repeat;

          for (row = first; row < last; row++)
            {
              unsigned int c = title->px[(size_t) row * title->w + x];

              red += c >> 16 & 0xff;
              green += c >> 8 & 0xff;
              blue += c & 0xff;
            }
          color = (red / count) << 16 | (green / count) << 8 | blue / count;
          for (repeat = 0; repeat < pixel; repeat++)
            out[x * pixel + repeat] = color;
        }
    }
  rgbsurf_send_rects (&scaled, NULL, gms_title_rect, offset);
  free (scaled.px);
  free (half.px);
}


/*
 * gms_show_title_image()
 *
 * Show a title that is no picture of the graphics file, as the Amiga's, the
 * CPC's or MS-DOS Wonderland's, and wait for a key before the game starts.  The
 * title music, if there is any, plays the while.
 */
static void
gms_show_title_image (const struct ms_title_screen *title,
                      const struct ms_title_tune *tune)
{
  if (!gms_graphics_open ())
    return;
  gms_title_surface.w = title->width;
  gms_title_surface.h = title->height;
  gms_title_surface.px = title->rgb;
  gms_title_paint ();
#if defined (GMS_MEMORY_RESOURCES)
  /* Making the Amiga's music is a pause, so say what it is. Spatterlight
     shows what was printed when the interpreter looks for events: a poll
     does that and carries on. */
  if (gms_title_music_wanted (tune) && tune->disk)
    {
      event_t event;

      gms_normal_string ("[Making the Amiga title music...]\n");
      gms_output_flush ();
      glk_select_poll (&event);
      gms_event_dispatch (&event);
    }
  gms_title_music_start (tune);
#else
  (void) tune;
#endif
  gms_title_wait_key ();
#if defined (GMS_MEMORY_RESOURCES)
  gms_title_music_stop ();
#endif
  gms_title_surface.px = NULL;
  /* Gargoyle fitted the window to the title; give it back its share. */
  gms_graphics_unfit_window ();
  glk_window_clear (gms_window.main);

  /* The game opens the window again for its first picture. */
  if (!gms_graphics_picture_is_available ())
    gms_graphics_close ();
  else
    gms_graphics_restart ();
}


/*
 * gms_show_titles()
 *
 * Show the title a game doesn't show itself, if pictures are shown.
 */
void
gms_show_titles (const struct ms_title_screen *title,
                 const struct ms_title_tune *tune)
{
  if (!gms_graphics.possible || !gms_option.graphics)
    return;
  if (title->has_picture)
    gms_show_title_picture (title->picture);
  if (title->rgb)
    gms_show_title_image (title, tune);
}
