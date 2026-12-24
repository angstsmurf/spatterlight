/*
 * glk_graphics.c -- pictures: painting, animation, clicks.
 *
 * See glk.c for the authors and the licence.
 */

#include "glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port picture functions                                         */
/*---------------------------------------------------------------------*/

/*
 * The timer interval (ms) while a picture is painted or animated: Xglk
 * gives no finer than 50ms, and shorter gets little done between ticks.
 */
static const glui32 GMS_GRAPHICS_TIMEOUT = 50;

/*
 * Count of timeouts to wait in between animation paints, and to wait on
 * repaint request.  Waiting for 2 timeouts of around 50ms, gets us to the
 * 100ms recommended animation frame rate.  Waiting after a repaint smooths
 * the display where the frame is being resized, by helping to avoid
 * graphics output while more resize events are received; around 1/2 second
 * seems okay.
 */
static const int GMS_GRAPHICS_ANIMATION_WAIT = 2,
                 GMS_GRAPHICS_REPAINT_WAIT = 10;

/* Whether pictures can be shown, and how big; see glk_internal.h. */
struct gms_graphics_size gms_graphics = {
  .possible = TRUE, .pixel = 2, .pixel_user_set = FALSE,
  .proportion = 60, .height_pixels = 0
};

/*
 * Border and shading control.  For cases where we can't detect the back-
 * ground color of the main window, there's a default, white, background.
 * Bordering is black, with a 1 pixel border, 2 pixel shading, 8 steps
 * of shading fade, and 10 pixels of padding above and below image.
 */
static const glui32 GMS_GRAPHICS_DEFAULT_BACKGROUND = 0x00ffffff,
                    GMS_GRAPHICS_DEFAULT_INK = 0x00000000,
                    GMS_GRAPHICS_BORDER_COLOR = 0x00000000;
static const int GMS_GRAPHICS_BORDER = 1,
                 GMS_GRAPHICS_SHADING = 2,
                 GMS_GRAPHICS_SHADE_STEPS = 8,
                 GMS_VERTICAL_PADDING = 20;

/* The height or width a picture's frame adds: border, shading, padding */
#define GMS_GRAPHICS_FRAME \
  (GMS_GRAPHICS_BORDER * 2 + GMS_GRAPHICS_SHADING + GMS_VERTICAL_PADDING)

/*
 * Fitting the window to a picture leaves the text at least this many rows,
 * shrinking the picture's share at most this many times to get them.
 */
static const glui32 GMS_GRAPHICS_MIN_TEXT_ROWS = 4;
static const int GMS_GRAPHICS_FIT_ATTEMPTS = 10;

/*
 * The picture being displayed (its size and name are in gms_picture, which
 * the other files read):
 *   bitmap, palette, animated  the game's picture, copied.  A picture has
 *       16 colours, but one with a palette for each line (see
 *       ms_line_palettes()) is given a palette of all the colours of its
 *       lines, so there is room for 256 (of which it uses at most
 *       GMS_GRAPHICS_MERGED_COLOURS).
 *   id, crc  the last picture passed to ms_extract, for graphics restarts,
 *       and its bitmap's CRC, to see that a picture is the same again.
 *   new_picture, repaint, active  set on a new picture, set on resize or
 *       arrange events, and whether the background repaint is running.
 *   off_screen, on_screen  the frame to paint and the frame last painted
 *       (see gms_graphics_timeout()), malloc'ed.
 *   gamma, color_count  the gamma table entry and the number of palette
 *       colours the picture uses, set on the first timeout for a new
 *       picture.
 */
struct gms_current_picture {
  type8 *bitmap;
  type16 palette[GMS_PALETTE_SIZE];
  type8 animated;
  type32 id;
  glui32 crc;
  int new_picture, repaint, active;
  type8 *off_screen, *on_screen;
  gms_gammaref_t gamma;
  int color_count;
};
static struct gms_current_picture gms_current = {
  .bitmap = NULL, .animated = FALSE, .id = 0, .crc = 0,
  .new_picture = FALSE, .repaint = FALSE, .active = FALSE,
  .off_screen = NULL, .on_screen = NULL,
  .gamma = GMS_GAMMA_TABLE, .color_count = GMS_PALETTE_SIZE
};
/* The picture shown: its size and its name. */
static struct {
  type16 width, height;
  char name[16];
} gms_picture = { 0, 0, "" };

/* The number of pixels of the picture shown. */
static long
gms_picture_size (void)
{
  return (long) gms_picture.width * gms_picture.height;
}

/* Flag to try to monitor the state of interpreter graphics. */
static int gms_graphics_interpreter = FALSE;



/*
 * gms_graphics_open()
 *
 * If it's not open, open the graphics window.  Returns TRUE if graphics
 * was successfully started, or already on.
 */
int
gms_graphics_open (void)
{
  if (!gms_window.graphics)
    {
      int pinned = gms_graphics.height_pixels > 0;

      gms_window.graphics =
          glk_window_open (gms_window.main,
                           winmethod_Above | (pinned ? winmethod_Fixed
                                              : winmethod_Proportional),
                           pinned ? gms_graphics.height_pixels
                           : gms_graphics.proportion, wintype_Graphics, 0);
    }

  return gms_window.graphics != NULL;
}


/*
 * gms_graphics_close()
 *
 * If open, close the graphics window and set back to NULL.
 */
void
gms_graphics_close (void)
{
  gms_window_close (&gms_window.graphics);
}


/*
 * gms_graphics_timer_interval()
 *
 * The timer interval the picture updates want: the fast one while a
 * picture is being painted or animated, else 0.
 */
glui32
gms_graphics_timer_interval (void)
{
  return gms_current.active ? GMS_GRAPHICS_TIMEOUT : 0;
}


/*
 * gms_graphics_start()
 *
 * If graphics enabled, start any background picture update processing.
 */
static void
gms_graphics_start (void)
{
  if (gms_option.graphics)
    {
      /* If not running, start the updating "thread". */
      if (!gms_current.active)
        {
          gms_current.active = TRUE;
          gms_timer_arrange ();
        }
    }
}


/*
 * gms_graphics_stop()
 *
 * Stop any background picture update processing.
 */
void
gms_graphics_stop (void)
{
  /* If running, stop the updating "thread". */
  if (gms_current.active)
    {
      gms_current.active = FALSE;
      gms_timer_arrange ();
    }
}


/*
 * gms_graphics_are_displayed()
 *
 * Return TRUE if graphics are currently being displayed, FALSE otherwise.
 */
int
gms_graphics_are_displayed (void)
{
  return gms_window.graphics != NULL;
}


/*
 * gms_graphics_paint()
 *
 * Set up a complete repaint of the current picture in the graphics window.
 * This function should be called on the appropriate Glk window resize and
 * arrange events.
 */
void
gms_graphics_paint (void)
{
  if (gms_title_surface.px)
    {
      gms_title_paint ();
      return;
    }
  if (gms_option.graphics && gms_graphics_are_displayed ())
    {
      /* Set the repaint flag, and start graphics. */
      gms_current.repaint = TRUE;
      gms_graphics_start ();
    }
}


/*
 * gms_graphics_restart()
 *
 * Restart graphics as if the current picture is a new picture.  This
 * function should be called whenever graphics is re-enabled after being
 * disabled, on change of gamma color correction policy, and on change
 * of animation policy.
 */
void
gms_graphics_restart (void)
{
  if (gms_option.graphics && gms_graphics_are_displayed ())
    {
      /*
       * If the picture is animated, we'll need to be able to re-get the
       * first animation frame so that the picture can be treated as if
       * it is a new one.  So here, we'll try to re-extract the current
       * picture to do this.  Calling ms_extract() is safe because we
       * don't get here unless graphics are displayed, and graphics aren't
       * displayed until there's a valid picture loaded, and ms_showpic
       * only loads a picture after it's called ms_extract and set the
       * picture id into gms_current.id.
       *
       * The bitmap and other picture stuff can be ignored because it's
       * the precise same stuff as we already have in picture details
       * variables.  If the ms_extract() fails, we'll carry on regardless,
       * which may, or may not, result in the ideal picture display.
       *
       * One or two non-animated pictures return NULL from ms_extract()
       * being re-called, so we'll restrict calls to animations only.
       * And just to be safe, we'll also call only if we're already
       * holding a bitmap (and we should be; how else could the graphics
       * animation flag be set?...).
       */
      if (gms_current.animated && gms_current.bitmap)
        {
          type8 animated;
          type16 width, height, palette[GMS_PICTURE_PALETTE_SIZE];

          /* Extract the bitmap into dummy variables. */
          ms_extract (gms_current.id, &width, &height,
                               palette, &animated);
        }

      /* Set the new picture flag, and start graphics. */
      gms_current.new_picture = TRUE;
      gms_graphics_start ();
    }
}


/*
 * gms_main_colours()
 *
 * The main window's colours: the background of its Normal style in *paper,
 * and the text colour in *ink unless ink is NULL.  Glk offers no way to get
 * a window's colours directly.  If either can't be measured, they are white
 * and black.
 */
void
gms_main_colours (glui32 *paper, glui32 *ink)
{
  if (!glk_style_measure (gms_window.main,
                          style_Normal, stylehint_BackColor, paper)
      || (ink && !glk_style_measure (gms_window.main,
                                     style_Normal, stylehint_TextColor, ink)))
    {
      *paper = GMS_GRAPHICS_DEFAULT_BACKGROUND;
      if (ink)
        *ink = GMS_GRAPHICS_DEFAULT_INK;
    }
}


/*
 * gms_graphics_clear_and_border()
 *
 * Clear the graphics window, and border and shade the area where the
 * picture is going to be rendered.  This attempts a small raised effect
 * for the picture, in keeping with modern trends.
 */
void
gms_graphics_clear_and_border (winid_t glk_window, int x_offset, int y_offset,
                               int pixel_size, type16 width, type16 height)
{
  glui32 background, fade_color, shading_color;
  gms_rgb_t rgb_background, rgb_border, rgb_fade;
  int index;
  assert (glk_window);

  /* The graphics window's background matches the main window's. */
  gms_main_colours (&background, NULL);

  /*
   * Set the graphics window background to match the main window background,
   * as best as we can tell, and clear the window.
   */
  glk_window_set_background_color (glk_window, background);
  glk_window_clear (glk_window);

  /*
   * For very small pictures, just border them, but don't try and do any
   * shading.  Failing this check is probably highly unlikely.
   */
  if (width < 2 * GMS_GRAPHICS_SHADE_STEPS
      || height < 2 * GMS_GRAPHICS_SHADE_STEPS)
    {
      /* Paint a rectangle bigger than the picture by border pixels. */
      glk_window_fill_rect (glk_window,
                            GMS_GRAPHICS_BORDER_COLOR,
                            x_offset - GMS_GRAPHICS_BORDER,
                            y_offset - GMS_GRAPHICS_BORDER,
                            width * pixel_size + GMS_GRAPHICS_BORDER * 2,
                            height * pixel_size + GMS_GRAPHICS_BORDER * 2);
      return;
    }

  /*
   * Paint a rectangle bigger than the picture by border pixels all round,
   * and with additional shading pixels right and below.  Some of these
   * shading pixels are later overwritten by the fading loop below.  The
   * picture will sit over this rectangle.
   */
  glk_window_fill_rect (glk_window,
                        GMS_GRAPHICS_BORDER_COLOR,
                        x_offset - GMS_GRAPHICS_BORDER,
                        y_offset - GMS_GRAPHICS_BORDER,
                        width * pixel_size + GMS_GRAPHICS_BORDER * 2
                          + GMS_GRAPHICS_SHADING,
                        height * pixel_size + GMS_GRAPHICS_BORDER * 2
                          + GMS_GRAPHICS_SHADING);

  /*
   * Split the main window background color and the border color into
   * components.
   */
  gms_graphics_split_color (background, &rgb_background);
  gms_graphics_split_color (GMS_GRAPHICS_BORDER_COLOR, &rgb_border);

  /*
   * Generate the incremental color to use in fade steps.  Here we're
   * assuming that the border is always darker than the main window
   * background (currently valid, as we're using black).
   */
  rgb_fade.red = (rgb_background.red - rgb_border.red)
                 / GMS_GRAPHICS_SHADE_STEPS;
  rgb_fade.green = (rgb_background.green - rgb_border.green)
                 / GMS_GRAPHICS_SHADE_STEPS;
  rgb_fade.blue = (rgb_background.blue - rgb_border.blue)
                 / GMS_GRAPHICS_SHADE_STEPS;

  /* Combine RGB fade into a single incremental Glk color. */
  fade_color = gms_graphics_combine_color (&rgb_fade);

  /* Fade in edge, from background to border, shading in stages. */
  shading_color = background;
  for (index = 0; index < GMS_GRAPHICS_SHADE_STEPS; index++)
    {
      /* Shade the two border areas with this color. */
      glk_window_fill_rect (glk_window, shading_color,
                            x_offset + width * pixel_size
                              + GMS_GRAPHICS_BORDER,
                            y_offset + index - GMS_GRAPHICS_BORDER,
                            GMS_GRAPHICS_SHADING, 1);
      glk_window_fill_rect (glk_window, shading_color,
                            x_offset + index - GMS_GRAPHICS_BORDER,
                            y_offset + height * pixel_size
                              + GMS_GRAPHICS_BORDER,
                            1, GMS_GRAPHICS_SHADING);

      /* Update the shading color for the fade next iteration. */
      shading_color -= fade_color;
    }
}


/*
 * gms_graphics_scale_to_width()
 *
 * Pick the largest integer scale that still fits the image horizontally —
 * same idea as OptimalPictureSize() in scott_display.c, but width-only
 * since the height is what we're resizing the window to match. Skip if the
 * user pinned the scale with -sc.
 *
 * The pictures of a Magnetic Windows game come in many sizes (Wonderland's
 * are from 68 to 289 pixels wide). They get the scale at which a picture
 * of the game's standard width fits, that of Wonderland's first room; a
 * small picture blown up to the width of the window would have coarser
 * pixels than the others, and be so tall as to leave little room for the
 * text. Only a picture wider than the standard gets smaller pixels.
 */
static void
gms_graphics_scale_to_width (glui32 window_width, type16 width,
                             int *pixel_size)
{
  if (!gms_graphics.pixel_user_set)
    {
      static type16 standard = 0;
      static int standard_known = FALSE;
      int optimal_pixel;

      /* Ask once: the answer is read from the graphics file. */
      if (!standard_known)
        {
          standard = ms_picture_standard_width ();
          standard_known = TRUE;
        }
      optimal_pixel = window_width / (standard > width ? standard : width);
      if (optimal_pixel < 1)
        optimal_pixel = 1;
      *pixel_size = optimal_pixel;
    }
}


/*
 * Make the graphics window target_height high, then check that the text
 * window kept its rows.  Glk can't say how high a row is, so if the text
 * came out too short the target shrinks and the resize is tried again, a
 * bounded number of times so that a degenerate window can't loop forever.
 */
static void
gms_graphics_resize_keeping_text (glui32 target_height)
{
  int attempt;

  for (attempt = 0; attempt < GMS_GRAPHICS_FIT_ATTEMPTS; attempt++)
    {
      glui32 main_cols, main_rows, shrink;

      gms_window_resize (gms_window.graphics,
                         winmethod_Above | winmethod_Fixed,
                         target_height, gms_window.graphics);
      if (!gms_window.main)
        break;
      glk_window_get_size (gms_window.main, &main_cols, &main_rows);
      if (main_rows >= GMS_GRAPHICS_MIN_TEXT_ROWS || target_height == 0)
        break;
      /* Shrink proportionally to how many rows short we are. */
      shrink = target_height / (GMS_GRAPHICS_MIN_TEXT_ROWS - main_rows + 1);
      if (shrink == 0)
        shrink = 1;
      target_height = target_height > shrink ? target_height - shrink : 0;
    }
}

/*
 * gms_graphics_fit_window()
 *
 * Make the graphics window as high as a picture of the given height at
 * *pixel_size, leaving the text its rows, and give the picture smaller
 * pixels if it still does not fit.  Returns the window's new size.  A
 * window height the player pinned with -gx is left alone.
 */
static void
gms_graphics_fit_window (type16 height, int *pixel_size,
                         glui32 *window_width, glui32 *window_height)
{
  glui32 target_height = height * *pixel_size + GMS_GRAPHICS_FRAME;
  int fit;

  if (gms_graphics.height_pixels != 0 || *window_height == target_height)
    return;
  gms_graphics_resize_keeping_text (target_height);
  glk_window_get_size (gms_window.graphics, window_width, window_height);

  /* A picture too tall for the room left, as the title of Jinxter for the
   * Atari ST in a short window, gets smaller pixels rather than lose its
   * top and bottom. */
  if (gms_graphics.pixel_user_set || height == 0)
    return;
  fit = ((int) *window_height - GMS_GRAPHICS_FRAME) / height;
  if (fit < 1)
    fit = 1;
  if (fit < *pixel_size)
    {
      *pixel_size = fit;
      gms_window_resize (gms_window.graphics,
                         winmethod_Above | winmethod_Fixed,
                         height * *pixel_size + GMS_GRAPHICS_FRAME,
                         gms_window.graphics);
      glk_window_get_size (gms_window.graphics, window_width, window_height);
    }
}


/*
 * Spatterlight fits the graphics window to every picture.  Gargoyle keeps
 * the share of the display the player gave it, except for a title, as the
 * Amiga's, which is shown alone and has the window fitted as in Spatterlight.
 */
#if defined (SPATTERLIGHT)
static int
gms_graphics_fits_window (void)
{
  return TRUE;
}

static void
gms_graphics_fit_kept_window (int fit_window, glui32 window_width,
                              glui32 window_height, type16 width,
                              type16 height, int *pixel_size)
{
  (void) fit_window;
  (void) window_width;
  (void) window_height;
  (void) width;
  (void) height;
  (void) pixel_size;
}

void
gms_graphics_unfit_window (void)
{
}
#else
/*
 * The size of the pixels when nothing makes them smaller: 2, or what the
 * player set with -sc.  Not known before the first picture is placed.
 */
static int gms_graphics_usual_pixel = 0;

/*
 * Whether the window is fitted to the picture about to be placed; notes
 * the usual size of the pixels the first time.
 */
static int
gms_graphics_fits_window (void)
{
  if (gms_graphics_usual_pixel == 0)
    gms_graphics_usual_pixel = gms_graphics.pixel;
  return gms_title_surface.px != NULL;
}

/*
 * In a window that keeps its height, a picture too tall for it gets
 * smaller pixels rather than lose its top and bottom, and the next picture
 * that fits has the usual size again.  A title in a window the player
 * pinned with -gx takes the largest pixels that fit.
 */
static void
gms_graphics_fit_kept_window (int fit_window, glui32 window_width,
                              glui32 window_height, type16 width,
                              type16 height, int *pixel_size)
{
  int fit, fit_across;

  if (gms_graphics.pixel_user_set || height == 0 || width == 0
      || (fit_window && gms_graphics.height_pixels == 0))
    return;
  fit = ((int) window_height - GMS_GRAPHICS_FRAME) / height;
  fit_across = ((int) window_width - GMS_GRAPHICS_FRAME) / width;
  if (fit_across < fit)
    fit = fit_across;
  if (!fit_window && fit > gms_graphics_usual_pixel)
    fit = gms_graphics_usual_pixel;
  if (fit < 1)
    fit = 1;
  *pixel_size = fit;
}

/*
 * gms_graphics_unfit_window()
 *
 * Give the graphics window back the share of the display the player chose,
 * after a title has had it fitted to its height, and the pixels their
 * usual size.
 */
void
gms_graphics_unfit_window (void)
{
  if (gms_graphics_usual_pixel != 0)
    gms_graphics.pixel = gms_graphics_usual_pixel;
  if (gms_window.graphics && gms_graphics.height_pixels == 0)
    gms_window_resize (gms_window.graphics,
                       winmethod_Above | winmethod_Proportional,
                       gms_graphics.proportion, gms_window.graphics);
}
#endif


/*
 * gms_graphics_place_picture()
 *
 * Make the current graphics window and a picture of the given width and
 * height fit each other, by a new size for the window, for the picture's
 * pixels (gms_graphics.pixel), or both, and return the x and y offsets that
 * center the picture in the window.
 */
void
gms_graphics_place_picture (winid_t glk_window, type16 width, type16 height,
                            int *x_offset, int *y_offset)
{
  int pixel_size = gms_graphics.pixel;
  glui32 window_width, window_height;
  int fit_window;
  assert (glk_window && x_offset && y_offset);

  /* Measure the current graphics window dimensions. */
  glk_window_get_size (glk_window, &window_width, &window_height);

  fit_window = gms_graphics_fits_window ();
  if (fit_window)
    {
      gms_graphics_scale_to_width (window_width, width, &pixel_size);
      gms_graphics_fit_window (height, &pixel_size,
                               &window_width, &window_height);
    }
  gms_graphics_fit_kept_window (fit_window, window_width, window_height,
                                width, height, &pixel_size);
  gms_graphics.pixel = pixel_size;

  /*
   * Calculate and return an x and y offset to use on point plotting, so that
   * the image centers inside the graphical window.
   */
  *x_offset = ((int) window_width - width * pixel_size) / 2;
  *y_offset = ((int) window_height - height * pixel_size) / 2;
}


/*
 * gms_graphics_apply_animation_frame()
 *
 * Apply a single animation frame to the given off-screen image buffer, using
 * the frame bitmap, width, height and mask, the off-screen buffer, and the
 * width and height of the main picture.
 *
 * Note that 'mask' may be NULL, implying that no frame pixel is transparent.
 */
static void
gms_graphics_apply_animation_frame (type8 bitmap[],
                                    type16 frame_width, type16 frame_height,
                                    type8 mask[], int frame_x, int frame_y,
                                    type8 off_screen[], type16 width,
                                    type16 height)
{
  int mask_width, x, y;
  type8 mask_hibit;
  long frame_row, buffer_row, mask_row;
  assert (bitmap && off_screen);

  /*
   * It turns out that the mask isn't quite as described in defs.h, and thanks
   * to Torbjorn Andersson and his Gtk port of Magnetic for illuminating this.
   * The mask is made up of lines of 16-bit words, so the mask width is always
   * even.  Here we'll calculate the real width of a mask, and also set a high
   * bit for later on.
   */
  mask_width = (((frame_width - 1) / CHAR_BIT) + 2) & (~1);
  mask_hibit = 1 << (CHAR_BIT - 1);

  /*
   * Initialize row index components; these are optimizations to avoid the
   * need for multiplications in the frame iteration loop.
   */
  frame_row = 0;
  buffer_row = frame_y * width;
  mask_row = 0;

  /*
   * Iterate over each frame row, clipping where y lies outside the main
   * picture area.
   */
  for (y = 0; y < frame_height; y++)
    {
      /* Clip if y is outside the main picture area. */
      if (y + frame_y < 0 || y + frame_y >= height)
        {
          /* Update optimization variables as if not clipped. */
          frame_row += frame_width;
          buffer_row += width;
          mask_row += mask_width;
          continue;
        }

      /* Iterate over each frame column, clipping again. */
      for (x = 0; x < frame_width; x++)
        {
          long frame_index, buffer_index;

          /* Clip if x is outside the main picture area. */
          if (x + frame_x < 0 || x + frame_x >= width)
            continue;

          /*
           * If there's a mask, check the bit associated with this x,y, and
           * ignore any transparent pixels.
           */
          if (mask)
            {
              type8 mask_byte;

              /* Isolate the mask byte, and test the transparency bit. */
              mask_byte = mask[mask_row + (x / CHAR_BIT)];
              if ((mask_byte & (mask_hibit >> (x % CHAR_BIT))) != 0)
                continue;
            }

          /*
           * Calculate indexes for this pixel into the frame, and into the
           * main off-screen buffer, and transfer the frame pixel into the
           * off-screen buffer.
           */
          frame_index = frame_row + x;
          buffer_index = buffer_row + x + frame_x;
          off_screen[buffer_index] = bitmap[frame_index];
        }

      /* Update row index components on change of y. */
      frame_row += frame_width;
      buffer_row += width;
      mask_row += mask_width;
    }
}


/*
 * gms_graphics_animate()
 *
 * This function finds and applies the next set of animation frames to the
 * given off-screen image buffer.  It's handed the width and height of the
 * main picture, and the off-screen buffer.
 *
 * It returns FALSE if at the end of animations, TRUE if more animations
 * remain.
 */
static int
gms_graphics_animate (type8 off_screen[], type16 width, type16 height)
{
  struct ms_position *positions;
  type16 count;
  type8 status;
  int frame;
  assert (off_screen);

  /* Search for more animation frames, and return zero if none. */
  status = ms_animate (&positions, &count);
  if (status == 0)
    return FALSE;

  /* Apply each animation frame to the off-screen buffer. */
  for (frame = 0; frame < count; frame++)
    {
      type8 *bitmap, *mask;
      type16 frame_width, frame_height;

      /*
       * Get the bitmap and other details for this frame.  If we can't get
       * this animation frame, skip it and see if any others are available.
       */
      bitmap = ms_get_anim_frame (positions[frame].number,
                                  &frame_width, &frame_height, &mask);
      if (bitmap)
        {
          gms_graphics_apply_animation_frame (bitmap,
                                              frame_width, frame_height, mask,
                                              positions[frame].x,
                                              positions[frame].y,
                                              off_screen, width, height);
        }
    }

  /* Return TRUE since more animation frames remain. */
  return TRUE;
}


/*
 * The state gms_graphics_timeout() keeps between calls: the picture's
 * palette converted to Glk colours, where the picture sits in the window,
 * whether a repaint is waiting for a resize to settle, how many more
 * timeouts to let pass before painting again, and the frame last painted
 * in Glk colours, whose px is NULL when the window may not hold it.
 */
static struct {
  glui32 palette[GMS_PALETTE_SIZE];
  int x_offset, y_offset;
  int deferred_repaint;
  int ignore_counter;
  rgbsurf_t shown;
} gms_paint = { { 0 }, 0, 0, FALSE, 0, { 0, 0, NULL } };

/* Forget the frame last painted, as the window no longer shows it. */
static void
gms_graphics_forget_shown (void)
{
  free (gms_paint.shown.px);
  gms_paint.shown.px = NULL;
}

/*
 * gms_graphics_paint_rect()
 * gms_graphics_paint_everything()
 *
 * Paint the off-screen buffer into the graphics window, as few Glk
 * rectangle fills as rgbsurf_send_rects() finds, each picture pixel
 * gms_graphics.pixel square.  Rows that have not changed since the frame
 * last painted are left alone, so an animation frame sends only what
 * moved.
 */
static void
gms_graphics_paint_rect (void *context, unsigned int color, int x, int y,
                         int width, int height)
{
  int pixel = gms_graphics.pixel;

  (void) context;
  glk_window_fill_rect (gms_window.graphics, color,
                        x * pixel + gms_paint.x_offset,
                        y * pixel + gms_paint.y_offset,
                        width * pixel, height * pixel);
}

static void
gms_graphics_paint_everything (const type8 off_screen[],
                               type16 width, type16 height)
{
  rgbsurf_t now;
  long index, size = (long) width * height;

  now.w = width;
  now.h = height;
  now.px = gms_malloc (size * sizeof (*now.px));
  for (index = 0; index < size; index++)
    now.px[index] = gms_paint.palette[off_screen[index]];

  rgbsurf_send_rects (&now, gms_paint.shown.px ? &gms_paint.shown : NULL,
                      gms_graphics_paint_rect, NULL);

  gms_graphics_forget_shown ();
  gms_paint.shown = now;
}

/*
 * gms_graphics_prepare_picture()
 *
 * For a new picture: make the off-screen buffer a copy of it with its first
 * animation frames applied, choose a gamma for it, convert its palette, and
 * count its colours.
 */
static void
gms_graphics_prepare_picture (void)
{
  long picture_size = gms_picture_size ();
  type8 *off_screen;

  free (gms_current.off_screen);
  off_screen = gms_malloc (picture_size * sizeof (*off_screen));
  memcpy (off_screen, gms_current.bitmap,
          picture_size * sizeof (*off_screen));
  gms_current.off_screen = off_screen;

  /*
   * If the picture is animated, apply the first animation frames now.
   * This is important, since they form an intrinsic part of the first
   * displayed image (in type2 animation cases, perhaps _all_ of the
   * first displayed image).
   */
  if (gms_current.animated)
    gms_graphics_animate (off_screen, gms_picture.width, gms_picture.height);

  /*
   * Select a suitable gamma for the picture, taking care to use the
   * off-screen buffer, and pre-convert all the picture palette colors into
   * their corresponding Glk colors.
   */
  gms_current.gamma =
      gms_graphics_select_gamma (off_screen,
                                 gms_picture.width, gms_picture.height,
                                 gms_current.palette);
  gms_graphics_convert_palette (gms_current.palette,
                                gms_current.gamma, gms_paint.palette);

  /* Save the color count for possible queries later. */
  gms_graphics_count_colors (off_screen,
                             gms_picture.width, gms_picture.height,
                             &gms_current.color_count, NULL);
}

/*
 * gms_graphics_start_paint()
 *
 * For a new picture, or a repaint of the one shown: centre the picture in
 * the graphics window, make sure there is an on-screen buffer for it, and
 * clear the window.
 */
static void
gms_graphics_start_paint (void)
{
  gms_graphics_place_picture (gms_window.graphics,
                              gms_picture.width, gms_picture.height,
                              &gms_paint.x_offset, &gms_paint.y_offset);

  free (gms_current.on_screen);
  gms_current.on_screen =
      gms_malloc (gms_picture_size () * sizeof (*gms_current.on_screen));
  gms_graphics_forget_shown ();

  gms_graphics_clear_and_border (gms_window.graphics,
                                 gms_paint.x_offset, gms_paint.y_offset,
                                 gms_graphics.pixel,
                                 gms_picture.width, gms_picture.height);
}

/*
 * gms_graphics_next_frame()
 *
 * Put the next animation frame in the off-screen buffer and return TRUE,
 * or, if the animation has ended, leave its last frame there and return
 * FALSE.
 */
static int
gms_graphics_next_frame (void)
{
  long picture_size = gms_picture_size ();
  type8 *off_screen = gms_current.off_screen;

  /*
   * Reset the off-screen buffer to a copy of the base picture.  This is
   * the correct state for applying animation frames.
   */
  memcpy (off_screen, gms_current.bitmap,
          picture_size * sizeof (*off_screen));
  if (gms_graphics_animate (off_screen, gms_picture.width, gms_picture.height))
    return TRUE;

  /*
   * The base picture just put into the off-screen buffer isn't really
   * complete (and for type2 animations, might be pure garbage), so a repaint
   * after the animation has ended would show the wrong thing.  Put back the
   * final frame, which the on-screen buffer still holds.
   */
  memcpy (off_screen, gms_current.on_screen,
          picture_size * sizeof (*off_screen));
  return FALSE;
}

/*
 * gms_graphics_timeout()
 *
 * This is a background function, called on Glk timeouts.  Its job is to
 * paint the current picture, and then each frame of its animation.
 *
 * The function should be called on Glk timeout events.  When the picture
 * is painted and the animation, if any, has ended, the function will turn
 * off Glk timers.
 *
 * The off-screen buffer holds the frame to paint; the on-screen buffer
 * holds the frame last painted, from which the final frame is restored when
 * an animation ends.
 */
void
gms_graphics_timeout (void)
{
  /* Ignore the call if the current graphics state is inactive. */
  if (!gms_current.active)
    return;
  assert (gms_window.graphics);

  /*
   * On detecting a repaint request, note the flag, then set up a graphics
   * delay to wait until, hopefully, the resize, if that's what caused it, is
   * complete, and return.  This makes resizing the window a lot smoother,
   * since it prevents unnecessary paints where we are receiving consecutive
   * Glk arrange or redraw events.
   */
  if (gms_current.repaint)
    {
      gms_paint.deferred_repaint = TRUE;
      gms_current.repaint = FALSE;
      gms_paint.ignore_counter = GMS_GRAPHICS_REPAINT_WAIT - 1;
      return;
    }

  /*
   * If asked to ignore a given number of calls, decrement the ignore counter
   * and return having done nothing more.  This lets us delay graphics
   * operations by a number of timeouts, providing animation timing and
   * partial protection from resize event "storms".
   *
   * Note -- to wait for N timeouts, set the count of timeouts to be ignored
   * to N-1.
   */
  assert (gms_paint.ignore_counter >= 0);
  if (gms_paint.ignore_counter > 0)
    {
      gms_paint.ignore_counter--;
      return;
    }

  if (gms_current.new_picture)
    gms_graphics_prepare_picture ();
  if (gms_current.new_picture || gms_paint.deferred_repaint)
    {
      gms_graphics_start_paint ();
      gms_current.new_picture = FALSE;
      gms_paint.deferred_repaint = FALSE;
    }

  gms_graphics_paint_everything (gms_current.off_screen,
                                 gms_picture.width, gms_picture.height);
  memcpy (gms_current.on_screen, gms_current.off_screen,
          gms_picture_size () * sizeof (*gms_current.on_screen));

  /*
   * If animated, and if animations are enabled, wait for the next frame;
   * otherwise there's no more to be done until something restarts us.
   */
  if (gms_option.animation && gms_current.animated
      && gms_graphics_next_frame ())
    gms_paint.ignore_counter = GMS_GRAPHICS_ANIMATION_WAIT - 1;
  else
    gms_graphics_stop ();
}

/*
 * gms_graphics_store_picture()
 *
 * Save the picture details for the update code.  Here we take a complete
 * local copy of the bitmap, since the interpreter core may reuse part of
 * its memory for animations.
 */
static void
gms_graphics_store_picture (const type8 *bitmap, type16 width, type16 height,
                            const type16 *palette, type8 animated)
{
  long picture_bytes = width * height * sizeof (*bitmap);

  free (gms_current.bitmap);
  gms_current.bitmap = gms_malloc (picture_bytes);
  memcpy (gms_current.bitmap, bitmap, picture_bytes);
  gms_picture.width = width;
  gms_picture.height = height;
  memset (gms_current.palette, 0, sizeof (gms_current.palette));
  memcpy (gms_current.palette, palette,
          GMS_PICTURE_PALETTE_SIZE * sizeof (*palette));
  if (ms_line_palettes ())
    gms_graphics_merge_line_palettes (gms_current.bitmap, width, height,
                                      ms_line_palettes (),
                                      gms_current.palette);
  gms_current.animated = animated;
}


/*
 * ms_showpic()
 *
 * Called by the main interpreter when it wants us to display a picture.
 * The function gets the picture bitmap, palette, and dimensions, and
 * saves them, and the picture id, in module variables for the background
 * rendering function.
 *
 * The graphics window is opened if required, or closed if mode is zero.
 *
 * The function checks for changes of actual picture by calculating the
 * CRC for picture data; this helps to prevent unnecessary repaints in
 * cases where the interpreter passes us the same picture as we're already
 * displaying.  There is a less than 1 in 4,294,967,296 chance that a new
 * picture will be missed.  We'll live with that.
 *
 * Why use CRCs, rather than simply storing the values of picture passed in
 * a static variable?  Because some games, typically Magnetic Windows, use
 * the picture argument as a form of string pointer, and can pass in the
 * same value for several, perhaps all, game pictures.  If we just checked
 * for a change in the picture argument, we'd never see one.  So we must
 * instead look for changes in the real picture data.
 */
void
ms_showpic (type32 picture, type8 mode)
{
  type8 *bitmap, animated;
  type16 width, height, palette[GMS_PICTURE_PALETTE_SIZE];
  const char *name;
  long picture_bytes;
  glui32 crc;

  /* See if the mode indicates no graphics. */
  if (mode == 0)
    {
      /* Note that the interpreter turned graphics off. */
      gms_graphics_interpreter = FALSE;

      /*
       * If we are currently displaying the graphics window, stop any update
       * "thread" and turn off graphics.
       */
      if (gms_option.graphics && gms_graphics_are_displayed ())
        {
          gms_graphics_stop ();
          gms_graphics_close ();
        }

      /* Nothing more to do now graphics are off. */
      return;
    }

  /* Note that the interpreter turned graphics on. */
  gms_graphics_interpreter = TRUE;

  /*
   * Obtain the image details for the requested picture.  The call returns
   * NULL if there's a problem with the picture.
   */
  bitmap = ms_extract (picture, &width, &height, palette, &animated);
  if (!bitmap)
    return;

  /* Note the last thing passed to ms_extract, in case of graphics restarts. */
  gms_current.id = picture;

  /*
   * Keep the name of a Magnetic Windows picture for looking up clicks on
   * it.  The game reuses the memory the name is in for its next request.
   */
  name = ms_picture_name (picture);
  snprintf (gms_picture.name, sizeof (gms_picture.name),
            "%s", name ? name : "");

  /* Calculate the picture size, and the CRC for the bitmap data. */
  picture_bytes = width * height * sizeof (*bitmap);
  crc = gms_get_buffer_crc (bitmap, picture_bytes);

  /*
   * If there is no change of picture, we might be able to largely ignore the
   * call.  Check for a change, and if we don't see one, and if graphics are
   * enabled and being displayed, we can safely ignore the call.
   */
  if (width == gms_picture.width
      && height == gms_picture.height
      && crc == gms_current.crc
      && gms_option.graphics && gms_graphics_are_displayed ())
    return;

  /*
   * We know now that this is either a genuine change of picture, or graphics
   * were off and have been turned on.  So, record picture details, ensure
   * graphics is on, set the flags, and start the background graphics update.
   */

  gms_graphics_store_picture (bitmap, width, height, palette, animated);

  /* Retain the new picture CRC. */
  gms_current.crc = crc;

  /*
   * If graphics are enabled, ensure the window is displayed, set the
   * appropriate flags, and start graphics update.  If they're not enabled,
   * the picture details will simply stick around in module variables until
   * they are required.
   */
  if (gms_option.graphics)
    {
      /*
       * Ensure graphics on, then set the new picture flag and start the
       * updating "thread".
       */
      if (gms_graphics_open ())
        {
          gms_current.new_picture = TRUE;
          gms_graphics_start ();
        }
    }
}


/*
 * gms_graphics_picture_is_available()
 *
 * Return TRUE if the graphics module data is loaded with a usable picture,
 * FALSE if there is no picture available to display.
 */
int
gms_graphics_picture_is_available (void)
{
  return gms_current.bitmap != NULL;
}


/*
 * gms_graphics_get_picture_details()
 *
 * Return the width, height, and animation flag of the currently loaded
 * picture.  The function returns FALSE if no picture is loaded, otherwise
 * TRUE, with picture details in the return arguments.
 */
int
gms_graphics_get_picture_details (int *width, int *height, int *is_animated)
{
  if (gms_graphics_picture_is_available ())
    {
      if (width)
        *width = gms_picture.width;
      if (height)
        *height = gms_picture.height;
      if (is_animated)
        *is_animated = gms_current.animated;

      return TRUE;
    }

  return FALSE;
}


/*
 * gms_graphics_get_rendering_details()
 *
 * Returns the current level of applied gamma correction, as a string, the
 * count of colors in the picture, and a flag indicating if graphics is
 * active (busy).  The function return FALSE if graphics is not enabled or
 * if not being displayed, otherwise TRUE with the gamma, color count, and
 * active flag in the return arguments.
 *
 * This function races with the graphics timeout, as it returns information
 * set up by the first timeout following a new picture.  There's a very,
 * very small chance that it might win the race, in which case out-of-date
 * gamma and color count values are returned.
 */
int
gms_graphics_get_rendering_details (const char **gamma, int *color_count,
                                    int *is_active)
{
  if (gms_option.graphics && gms_graphics_are_displayed ())
    {
      /*
       * Return the string representing the gamma correction.  If racing
       * with timeouts, we might return the gamma for the last picture.
       */
      if (gamma)
        {
          assert (gms_current.gamma);
          *gamma = gms_current.gamma->level;
        }

      /*
       * Return the color count noted by timeouts on the first timeout
       * following a new picture.  Again, we might return the one for
       * the prior picture.
       */
      if (color_count)
        *color_count = gms_current.color_count;

      /* Return graphics active flag. */
      if (is_active)
        *is_active = gms_current.active;

      return TRUE;
    }

  return FALSE;
}


/*
 * gms_graphics_interpreter_enabled()
 *
 * Return TRUE if it looks like interpreter graphics are turned on, FALSE
 * otherwise.
 */
int
gms_graphics_interpreter_enabled (void)
{
  return gms_graphics_interpreter;
}


/*
 * gms_graphics_cleanup()
 *
 * Free memory resources allocated by graphics functions.  Called on game
 * end.
 */
void
gms_graphics_cleanup (void)
{
  free (gms_current.bitmap);
  gms_current.bitmap = NULL;
  free (gms_current.off_screen);
  gms_current.off_screen = NULL;
  free (gms_current.on_screen);
  gms_current.on_screen = NULL;
  gms_graphics_forget_shown ();

  gms_current.animated = FALSE;
  gms_current.id = 0;
}


/*
 * gms_click_picture()
 *
 * Turn a mouse click at x, y in the graphics window into a command, if
 * there is something in the picture there.  Return TRUE if the command
 * buffer, of the given size, was filled.  Only Wonderland lists the things
 * in its pictures and where they are.
 */
int
gms_click_picture (glsi32 x, glsi32 y, char *command, size_t size)
{
  glui32 window_width, window_height;
  char name[GMS_NAME_SIZE];
  int pixel = gms_graphics.pixel;

  if (!gms_tables.hotspots || !gms_window.graphics || !gms_graphics_are_displayed ()
      || gms_picture.width == 0 || gms_picture.height == 0 || pixel < 1
      || !gms_picture.name[0])
    return FALSE;

  /* The picture is centered in the window, each pixel a square. */
  glk_window_get_size (gms_window.graphics, &window_width, &window_height);
  x -= ((int) window_width - gms_picture.width * pixel) / 2;
  y -= ((int) window_height - gms_picture.height * pixel) / 2;
  if (x < 0 || y < 0
      || x >= gms_picture.width * pixel || y >= gms_picture.height * pixel)
    return FALSE;

  if (!ms_hotspot_at (gms_tables.hotspots, gms_tables.hotspots_size,
                      gms_picture.name,
                      x / pixel, y / pixel, name, sizeof (name)))
    return FALSE;

  snprintf (command, size, "examine %s", name);
  return TRUE;
}
