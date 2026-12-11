/*
 * glk_graphics.c -- pictures: decoding, gamma, painting, animation, the title.
 *
 * See glk.c for the authors and the licence.
 */

#include "glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port picture functions                                         */
/*---------------------------------------------------------------------*/

/*
 * Color conversions lookup tables, and a word about gamma corrections.
 *
 * When uncorrected, some game pictures can look dark (Corruption, Won-
 * derland), whereas others look just fine (Guild Of Thieves, Jinxter).
 *
 * The standard general-purpose gamma correction is around 2.1, with
 * specific values, normally, of 2.5-2.7 for IBM PC systems, and 1.8 for
 * Macintosh.  However, applying even the low end of this range can make
 * some pictures look washed out, yet improve others nicely.
 *
 * To try to solve this, here we'll set up a precalculated table with
 * discrete gamma values.  On displaying a picture, we'll try to find a
 * gamma correction that seems to offer a reasonable level of contrast
 * for the picture.
 *
 * Here's an AWK script to create the gamma table:
 *
 * BEGIN { max=255.0; step=max/7.0
 *         for (gamma=0.9; gamma<=2.7; gamma+=0.05) {
 *             printf "  {\"%2.2f\", {0, ", gamma
 *             for (i=1; i<8; i++) {
 *                 printf "%3.0f", (((step*i / max) ^ (1.0/gamma)) * max)
 *                 printf "%s", (i<7) ? ", " : ""
 *             }
 *             printf "}, "
 *             printf "%s },\n", (gamma>0.99 && gamma<1.01) ? "FALSE" : "TRUE "
 *         } }
 *
 */
typedef const struct
{
  const char * const level;      /* Gamma correction level. */
  const unsigned char table[8];  /* Color lookup table. */
  const int is_corrected;        /* Flag if non-linear. */
} gms_gamma_t;
typedef gms_gamma_t *gms_gammaref_t;

static gms_gamma_t GMS_GAMMA_TABLE[] = {
  {"0.90", {0,  29,  63,  99, 137, 175, 215, 255}, TRUE},
  {"0.95", {0,  33,  68, 105, 141, 179, 217, 255}, TRUE},
  {"1.00", {0,  36,  73, 109, 146, 182, 219, 255}, FALSE},
  {"1.05", {0,  40,  77, 114, 150, 185, 220, 255}, TRUE},
  {"1.10", {0,  43,  82, 118, 153, 188, 222, 255}, TRUE},
  {"1.15", {0,  47,  86, 122, 157, 190, 223, 255}, TRUE},
  {"1.20", {0,  50,  90, 126, 160, 193, 224, 255}, TRUE},
  {"1.25", {0,  54,  94, 129, 163, 195, 225, 255}, TRUE},
  {"1.30", {0,  57,  97, 133, 166, 197, 226, 255}, TRUE},
  {"1.35", {0,  60, 101, 136, 168, 199, 227, 255}, TRUE},
  {"1.40", {0,  64, 104, 139, 171, 201, 228, 255}, TRUE},
  {"1.45", {0,  67, 107, 142, 173, 202, 229, 255}, TRUE},
  {"1.50", {0,  70, 111, 145, 176, 204, 230, 255}, TRUE},
  {"1.55", {0,  73, 114, 148, 178, 205, 231, 255}, TRUE},
  {"1.60", {0,  76, 117, 150, 180, 207, 232, 255}, TRUE},
  {"1.65", {0,  78, 119, 153, 182, 208, 232, 255}, TRUE},
  {"1.70", {0,  81, 122, 155, 183, 209, 233, 255}, TRUE},
  {"1.75", {0,  84, 125, 157, 185, 210, 233, 255}, TRUE},
  {"1.80", {0,  87, 127, 159, 187, 212, 234, 255}, TRUE},
  {"1.85", {0,  89, 130, 161, 188, 213, 235, 255}, TRUE},
  {"1.90", {0,  92, 132, 163, 190, 214, 235, 255}, TRUE},
  {"1.95", {0,  94, 134, 165, 191, 215, 236, 255}, TRUE},
  {"2.00", {0,  96, 136, 167, 193, 216, 236, 255}, TRUE},
  {"2.05", {0,  99, 138, 169, 194, 216, 237, 255}, TRUE},
  {"2.10", {0, 101, 140, 170, 195, 217, 237, 255}, TRUE},
  {"2.15", {0, 103, 142, 172, 197, 218, 237, 255}, TRUE},
  {"2.20", {0, 105, 144, 173, 198, 219, 238, 255}, TRUE},
  {"2.25", {0, 107, 146, 175, 199, 220, 238, 255}, TRUE},
  {"2.30", {0, 109, 148, 176, 200, 220, 238, 255}, TRUE},
  {"2.35", {0, 111, 150, 178, 201, 221, 239, 255}, TRUE},
  {"2.40", {0, 113, 151, 179, 202, 222, 239, 255}, TRUE},
  {"2.45", {0, 115, 153, 180, 203, 222, 239, 255}, TRUE},
  {"2.50", {0, 117, 154, 182, 204, 223, 240, 255}, TRUE},
  {"2.55", {0, 119, 156, 183, 205, 223, 240, 255}, TRUE},
  {"2.60", {0, 121, 158, 184, 206, 224, 240, 255}, TRUE},
  {"2.65", {0, 122, 159, 185, 206, 225, 241, 255}, TRUE},
  {"2.70", {0, 124, 160, 186, 207, 225, 241, 255}, TRUE},
  {NULL,   {0,   0,   0,   0,   0,   0,   0,   0}, FALSE}
};

/* R,G,B color triple definition. */
typedef struct
{
  int red, green, blue;
} gms_rgb_t;
typedef gms_rgb_t *gms_rgbref_t;

/*
 * Weighting values for calculating the luminance of a color.  There are
 * two commonly used sets of values for these -- 299,587,114, taken from
 * NTSC (Never The Same Color) 1953 standards, and 212,716,72, which is the
 * set that modern CRTs tend to match.  The NTSC ones seem to give the best
 * subjective results.
 */
static const gms_rgb_t GMS_LUMINANCE_WEIGHTS = { 299, 587, 114 };

/*
 * Graphics timeout; we like an update call after this period (ms).
 *
 * Setting this value is tricky.  We'd like it to be the shortest possible
 * consistent with getting other stuff done, say 10ms.  However, Xglk has
 * a granularity of 50ms on checking for timeouts, as it uses a 1/20s
 * timeout on X select.  This means that the shortest timeout we'll ever
 * get from Xglk will be 50ms, so there's no point in setting this shorter
 * than that.  With luck, other Glk libraries will be more efficient than
 * this, and can give us higher timer resolution; we'll set 50ms here, and
 * hope that no other Glk library is worse.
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
 * The most colours a picture merged from line palettes gets (see
 * gms_graphics_merge_line_palettes()).
 */
static const int GMS_GRAPHICS_MERGED_COLOURS = 0xff;

/*
 * The current picture bitmap being displayed, its width, height, palette,
 * animation flag, and picture id.  A picture has 16 colours, but one with a
 * palette for each line (see ms_line_palettes()) is given a palette of all
 * the colours of its lines, so there is room for 256 (of which it uses at
 * most GMS_GRAPHICS_MERGED_COLOURS).
 */
enum { GMS_PALETTE_SIZE = 256, GMS_PICTURE_PALETTE_SIZE = 16 };
static type8 *gms_graphics_bitmap = NULL;
struct gms_picture_shown gms_picture = { 0, 0, "" };
static type16 gms_graphics_palette[GMS_PALETTE_SIZE]; /* = { 0, ... }; */
static type8 gms_graphics_animated = FALSE;
static type32 gms_graphics_picture = 0;

/*
 * A title shown before the game that is no picture of the graphics file,
 * as the Amiga's, in 0x00RRGGBB pixels each as wide as two rows are high
 * (ms_loaded_game's title_rgb), while it is shown; px is NULL otherwise.
 */
rgbsurf_t gms_title_surface = { 0, 0, NULL };

/*
 * Flags set on new picture, and on resize or arrange events, and a flag
 * to indicate whether background repaint is stopped or active.
 */
static int gms_graphics_new_picture = FALSE,
           gms_graphics_repaint = FALSE,
           gms_graphics_active = FALSE;

/* Flag to try to monitor the state of interpreter graphics. */
static int gms_graphics_interpreter = FALSE;

/*
 * The map blinks the outline of the player's room while a line is read, so
 * it wants timer events too, but slower ones; see glk_internal.h.
 */
const glui32 GMS_MAP_BLINK_TIMEOUT = 500;
struct gms_timers gms_timer = {
  .interval = 0, .map_blinking = FALSE, .map_blink_on = TRUE,
  .map_blink_elapsed = 0
};

/*
 * Pointer to the two graphics buffers, one the frame to paint and the
 * other the frame last painted (see gms_graphics_timeout()).  These are
 * temporary graphics malloc'ed memory, and should be free'd on exit.
 */
static type8 *gms_graphics_off_screen = NULL,
             *gms_graphics_on_screen = NULL;

/*
 * Pointer to the current active gamma table entry.  Because of the way
 * it's queried, this may not be NULL, otherwise we risk a race, with
 * admittedly a very low probability, with the updater.  So, it's init-
 * ialized instead to the gamma table.  The real value in use is inserted
 * on the first picture update timeout call for a new picture.
 */
static gms_gammaref_t gms_graphics_current_gamma = GMS_GAMMA_TABLE;

/*
 * The number of colors used in the palette by the current picture.  This
 * value is also at risk of a race with the updater, so it too has a mild
 * lie for a default value.
 */
static int gms_graphics_color_count = GMS_PALETTE_SIZE;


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
      if (gms_graphics.height_pixels > 0)
        {
      gms_window.graphics = glk_window_open (gms_window.main,
                                             winmethod_Above
                                                | winmethod_Fixed,
                                                gms_graphics.height_pixels,
                                                wintype_Graphics, 0);
        }
      else
        {
          gms_window.graphics = glk_window_open (gms_window.main,
                                                 winmethod_Above
                                             | winmethod_Proportional,
                                             gms_graphics.proportion,
                                             wintype_Graphics, 0);
    }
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
 * gms_timer_arrange()
 *
 * Ask Glk for the timer events that the picture updates and the map need
 * between them: the fast ones while a picture is being painted or
 * animated, else the slow ones while the map blinks, else none.
 */
void
gms_timer_arrange (void)
{
  glui32 interval = gms_graphics_active ? GMS_GRAPHICS_TIMEOUT
                    : gms_timer.map_blinking ? GMS_MAP_BLINK_TIMEOUT : 0;

  if (interval != gms_timer.interval)
    {
      glk_request_timer_events (interval);
      gms_timer.interval = interval;
    }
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
      if (!gms_graphics_active)
        {
          gms_graphics_active = TRUE;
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
  if (gms_graphics_active)
    {
      gms_graphics_active = FALSE;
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
      gms_graphics_repaint = TRUE;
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
       * picture id into gms_graphics_picture.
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
      if (gms_graphics_animated && gms_graphics_bitmap)
        {
          type8 animated;
          type16 width, height, palette[GMS_PALETTE_SIZE];

          /* Extract the bitmap into dummy variables. */
          ms_extract (gms_graphics_picture, &width, &height,
                               palette, &animated);
        }

      /* Set the new picture flag, and start graphics. */
      gms_graphics_new_picture = TRUE;
      gms_graphics_start ();
    }
}


/*
 * gms_graphics_count_colors()
 *
 * Analyze an image, and return the usage count of each palette color, and
 * an overall count of how many colors out of the palette are used.  NULL
 * arguments indicate no interest in the return value.
 */
static void
gms_graphics_count_colors (type8 bitmap[], type16 width, type16 height,
                           int *color_count, long color_usage[])
{
  int x, y, count;
  long usage[GMS_PALETTE_SIZE], index_row;
  assert (bitmap);

  /*
   * Traverse the image, counting each pixel usage.  For the y iterator,
   * maintain an index row as an optimization to avoid multiplications in
   * the loop.
   */
  count = 0;
  memset (usage, 0, sizeof (usage));
  for (y = 0, index_row = 0; y < height; y++, index_row += width)
    {
      for (x = 0; x < width; x++)
        {
          long index;

          /* Get the pixel index, and update the count for this color. */
          index = index_row + x;
          usage[bitmap[index]]++;

          /* If color usage is now 1, note new color encountered. */
          if (usage[bitmap[index]] == 1)
            count++;
        }
    }

  if (color_count)
    *color_count = count;

  if (color_usage)
    memcpy (color_usage, usage, sizeof (usage));
}


/*
 * gms_graphics_game_to_rgb_color()
 * gms_graphics_split_color()
 * gms_graphics_combine_color()
 * gms_graphics_color_luminance()
 *
 * General graphics helper functions, to convert between Magnetic Scrolls
 * and RGB color representations, and between RGB and Glk glui32 color
 * representations, and to calculate color luminance.
 */
static void
gms_graphics_game_to_rgb_color (type16 color, gms_gammaref_t gamma,
                                gms_rgbref_t rgb_color)
{
  assert (gamma && rgb_color);

  /*
   * Convert Magnetic Scrolls color, through gamma, into RGB.  This splits
   * the color into components based on the 3-bits used in the game palette,
   * and gamma-corrects and rescales each to the range 0-255, using the given
   * correction.
   */
  rgb_color->red   = gamma->table[(color & 0x700) >> 8];
  rgb_color->green = gamma->table[(color & 0x070) >> 4];
  rgb_color->blue  = gamma->table[(color & 0x007)];
}

static void
gms_graphics_split_color (glui32 color, gms_rgbref_t rgb_color)
{
  assert (rgb_color);

  rgb_color->red   = (color >> 16) & 0xff;
  rgb_color->green = (color >> 8) & 0xff;
  rgb_color->blue  = color & 0xff;
}

static glui32
gms_graphics_combine_color (gms_rgbref_t rgb_color)
{
  glui32 color;
  assert (rgb_color);

  color = (rgb_color->red << 16) | (rgb_color->green << 8) | rgb_color->blue;
  return color;
}

static int
gms_graphics_color_luminance (gms_rgbref_t rgb_color)
{
  static int is_initialized = FALSE;
  static int weighting = 0;

  long luminance;

  /* On the first call, calculate the overall weighting. */
  if (!is_initialized)
    {
      weighting = GMS_LUMINANCE_WEIGHTS.red + GMS_LUMINANCE_WEIGHTS.green
                  + GMS_LUMINANCE_WEIGHTS.blue;

      is_initialized = TRUE;
    }

  /* Calculate the luminance and scale back by 1000 to 0-255 before return. */
  luminance = ((long) rgb_color->red   * (long) GMS_LUMINANCE_WEIGHTS.red
             + (long) rgb_color->green * (long) GMS_LUMINANCE_WEIGHTS.green
             + (long) rgb_color->blue  * (long) GMS_LUMINANCE_WEIGHTS.blue);

  assert (weighting > 0);
  return (int) (luminance / weighting);
}


/*
 * gms_graphics_compare_luminance()
 * gms_graphics_contrast_variance()
 *
 * Calculate the contrast variance of the given palette and color usage, at
 * the given gamma correction level.  Helper functions for automatic gamma
 * correction.
 */
static int
gms_graphics_compare_luminance (const void *void_first,
                                const void *void_second)
{
  int first = *(int *) void_first;
  int second = *(int *) void_second;

  return first > second ? 1 : second > first ? -1 : 0;
}

static long
gms_graphics_contrast_variance (type16 palette[],
                                long color_usage[], gms_gammaref_t gamma)
{
  int index, count, has_black, mean;
  long sum;
  int contrast[GMS_PALETTE_SIZE];
  int luminance[GMS_PALETTE_SIZE + 1];  /* Luminance for each color,
                                           plus one extra for black */

  /* Calculate the luminance energy of each palette color at this gamma. */
  has_black = FALSE;
  for (index = 0, count = 0; index < GMS_PALETTE_SIZE; index++)
    {
      if (color_usage[index] > 0)
        {
          gms_rgb_t rgb_color;

          /*
           * Convert the 16-bit base picture color to RGB using the gamma
           * currently under consideration.  Calculate luminance for this
           * color and store in the next available luminance array entry.
           */
          gms_graphics_game_to_rgb_color (palette[index], gamma, &rgb_color);
          luminance[count++] = gms_graphics_color_luminance (&rgb_color);

          /* Note if black is present in the palette. */
          has_black |= luminance[count - 1] == 0;
        }
    }

  /*
   * For best results, we want to anchor contrast calculations to black, so
   * if black is not represented in the palette, add it as an extra luminance.
   */
  if (!has_black)
    luminance[count++] = 0;

  /* Sort luminance values so that the darkest color is at index 0. */
  qsort (luminance, count,
         sizeof (*luminance), gms_graphics_compare_luminance);

  /*
   * Calculate the difference in luminance between adjacent luminances in
   * the sorted array, as contrast, and at the same time sum contrasts to
   * calculate the mean.
   */
  sum = 0;
  for (index = 0; index < count - 1; index++)
    {
      contrast[index] = luminance[index + 1] - luminance[index];
      sum += contrast[index];
    }
  mean = sum / (count - 1);

  /* Calculate and return the variance in contrasts. */
  sum = 0;
  for (index = 0; index < count - 1; index++)
    sum += (contrast[index] - mean) * (contrast[index] - mean);

  return sum / (count - 1);
}


/*
 * gms_graphics_equal_contrast_gamma()
 *
 * Try to find a gamma correction for the given palette and color usage that
 * gives relatively equal contrast among the displayed colors.
 *
 * To do this, we search the gamma tables, computing color luminance for each
 * color in the palette given this gamma.  From luminances, we then compute
 * the contrasts between the colors, and settle on the gamma correction that
 * gives the most even and well-distributed picture contrast.  We ignore
 * colors not used in the palette.
 *
 * Note that we don't consider how often a palette color is used, only whether
 * it's represented, or not.  Some weighting might improve things, but the
 * simple method seems to work adequately.  In practice, as there are only 16
 * colors in a palette, most pictures use most colors in a relatively well
 * distributed manner.  This algorithm probably wouldn't work well on real
 * photographs, though.
 */
static gms_gammaref_t
gms_graphics_equal_contrast_gamma (type16 palette[], long color_usage[])
{
  gms_gammaref_t gamma, result;
  long lowest_variance;
  assert (palette && color_usage);

  result = NULL;
  lowest_variance = LONG_MAX;

  /* Search the gamma table for the entry with the lowest contrast variance. */
  for (gamma = GMS_GAMMA_TABLE; gamma->level; gamma++)
    {
      long variance;

      /* Find the color contrast variance of the palette at this gamma. */
      variance = gms_graphics_contrast_variance (palette, color_usage, gamma);

      /*
       * Compare the variance to the lowest so far, and if it is lower, note
       * the gamma entry that produced it as being the current best found.
       */
      if (variance < lowest_variance)
        {
          result = gamma;
          lowest_variance = variance;
        }
    }

  assert (result);
  return result;
}


/*
 * gms_graphics_select_gamma()
 *
 * Select a suitable gamma for the picture, based on the current gamma mode.
 *
 * The function returns either the linear gamma, a gamma value half way
 * between linear and the gamma that gives the most even contrast, or just
 * the gamma that gives the most even contrast.
 *
 * In the normal case, a value half way to the extreme case of making color
 * contrast equal for all colors is, subjectively, a reasonable value to use.
 * The problem cases are the darkest pictures, and selecting this value
 * brightens them while at the same time not making them look overbright or
 * too "sunny".
 */
static gms_gammaref_t
gms_graphics_select_gamma (type8 bitmap[], type16 width, type16 height,
                           type16 palette[])
{
  static int is_initialized = FALSE;
  static gms_gammaref_t linear_gamma = NULL;

  long color_usage[GMS_PALETTE_SIZE];
  int color_count;
  gms_gammaref_t contrast_gamma;

  /* On first call, find and cache the uncorrected gamma table entry. */
  if (!is_initialized)
    {
      gms_gammaref_t gamma;

      for (gamma = GMS_GAMMA_TABLE; gamma->level; gamma++)
        {
          if (!gamma->is_corrected)
            {
              linear_gamma = gamma;
              break;
            }
        }

      is_initialized = TRUE;
    }
  assert (linear_gamma);

  /*
   * Check to see if automated correction is turned off; if it is, return
   * the linear gamma.
   */
  if (gms_option.gamma == GAMMA_OFF)
    return linear_gamma;

  /*
   * Get the color usage and count of total colors represented.  For a
   * degenerate picture with one color or less, return the linear gamma.
   */
  gms_graphics_count_colors (bitmap, width, height, &color_count, color_usage);
  if (color_count <= 1)
    return linear_gamma;

  /*
   * Now calculate a gamma setting to give the most equal contrast across the
   * picture colors.  We'll return either half this gamma, or all of it.
   */
  contrast_gamma = gms_graphics_equal_contrast_gamma (palette, color_usage);

  /*
   * For normal automated correction, return a gamma value half way between
   * the linear gamma and the equal contrast gamma.
   */
  if (gms_option.gamma == GAMMA_NORMAL)
    return linear_gamma + (contrast_gamma - linear_gamma) / 2;

  /* Correction must be high; return the equal contrast gamma. */
  assert (gms_option.gamma == GAMMA_HIGH);
  return contrast_gamma;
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

  /*
   * Try to detect the background color of the main window, by getting the
   * background for Normal style (Glk offers no way to directly get a window's
   * background color).  If we can get it, we'll match the graphics window
   * background to it.  If we can't, we'll default the color to white.
   */
  if (!glk_style_measure (gms_window.main,
                          style_Normal, stylehint_BackColor, &background))
    {
      /*
       * Unable to get the main window background, so assume, and default
       * graphics to white.
       */
      background = GMS_GRAPHICS_DEFAULT_BACKGROUND;
    }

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
 * gms_graphics_convert_palette()
 *
 * Convert a Magnetic Scrolls color palette to a Glk one, using the given
 * gamma corrections.
 */
static void
gms_graphics_convert_palette (type16 ms_palette[], gms_gammaref_t gamma,
                              glui32 glk_palette[])
{
  int index;
  assert (ms_palette && gamma && glk_palette);

  for (index = 0; index < GMS_PALETTE_SIZE; index++)
    {
      gms_rgb_t rgb_color;

      /*
       * Convert the 16-bit base picture color through gamma to a 32-bit
       * RGB color, and combine into a Glk color and store in the Glk palette.
       */
      gms_graphics_game_to_rgb_color (ms_palette[index], gamma, &rgb_color);
      glk_palette[index] = gms_graphics_combine_color (&rgb_color);
    }
}


/*
 * gms_graphics_merge_line_palettes()
 *
 * Turn a picture with a palette for each line into one with a single
 * palette: every colour of the lines gets an entry, and the pixels are
 * changed to index it.  The title of Jinxter for the Atari ST, the one such
 * picture, has 189 colours.  Should a picture have more than there is room
 * for, the rest are drawn in the nearest that has an entry.
 */
static void
gms_graphics_merge_line_palettes (type8 bitmap[], type16 width,
                                  type16 height, const type16 lines[],
                                  type16 palette[])
{
  static const int limit = GMS_GRAPHICS_MERGED_COLOURS;
  short entry[0x800];  /* Entry for each colour 0x0RGB, or -1 */
  int count = 0, x, y;
  assert (bitmap && lines && palette);

  memset (entry, 0xff, sizeof (entry));
  memset (palette, 0, GMS_PALETTE_SIZE * sizeof (*palette));
  for (y = 0; y < height; y++)
    {
      for (x = 0; x < width; x++)
        {
          type8 *pixel = bitmap + (long) y * width + x;
          int color = lines[y * GMS_PICTURE_PALETTE_SIZE
                            + (*pixel & 0x0f)] & 0x777;

          if (entry[color] < 0 && count < limit)
            {
              palette[count] = (type16) color;
              entry[color] = (short) count++;
            }
          else if (entry[color] < 0)
            {
              /* No room: the nearest colour with an entry. */
              int best = 0, best_distance = INT_MAX, index;

              for (index = 0; index < count; index++)
                {
                  int red = ((palette[index] >> 8) & 7) - ((color >> 8) & 7),
                      green = ((palette[index] >> 4) & 7) - ((color >> 4) & 7),
                      blue = (palette[index] & 7) - (color & 7);
                  int distance = red * red + green * green + blue * blue;

                  if (distance < best_distance)
                    {
                      best = index;
                      best_distance = distance;
                    }
                }
              entry[color] = (short) best;
            }
          *pixel = (type8) entry[color];
        }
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
      gms_graphics.pixel = optimal_pixel;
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
      gms_graphics.pixel = *pixel_size = fit;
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
  gms_graphics.pixel = *pixel_size = fit;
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
 * gms_graphics_position_picture()
 *
 * Given a picture width and height, return the x and y offsets to center
 * this picture in the current graphics window, fitting the window to it
 * first where that is done.
 */
void
gms_graphics_position_picture (winid_t glk_window,
                               int pixel_size, type16 width, type16 height,
                               int *x_offset, int *y_offset)
{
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
 * gms_graphics_paint_everything()
 *
 * Paint the whole off-screen buffer into the graphics window, one Glk
 * rectangle fill for each picture pixel.
 */
static void
gms_graphics_paint_everything (winid_t glk_window, glui32 palette[],
                              type8 off_screen[], int x_offset,
                              int y_offset, type16 width, type16 height)
{
  type8   pixel;      /* Reference pixel color */
  int   x, y;

  for (y = 0; y < height; y++)
  {
    for (x = 0; x < width; x ++)
      {
        pixel = off_screen[ y * width + x ];
        glk_window_fill_rect (glk_window,
                              palette[ pixel ],
                              x * gms_graphics.pixel + x_offset,
                              y * gms_graphics.pixel + y_offset,
                              gms_graphics.pixel, gms_graphics.pixel);
      }
  }
}

/*
 * The state gms_graphics_timeout() keeps between calls: the picture's
 * palette converted to Glk colours, where the picture sits in the window,
 * whether a repaint is waiting for a resize to settle, and how many more
 * timeouts to let pass before painting again.
 */
static struct {
  glui32 palette[GMS_PALETTE_SIZE];
  int x_offset, y_offset;
  int deferred_repaint;
  int ignore_counter;
} gms_paint = { { 0 }, 0, 0, FALSE, 0 };

/*
 * gms_graphics_prepare_picture()
 *
 * For a new picture: make the off-screen buffer a copy of it with its first
 * animation frames applied, choose a gamma for it, convert its palette, and
 * count its colours.
 */
static void
gms_graphics_prepare_picture (long picture_size)
{
  type8 *off_screen;

  free (gms_graphics_off_screen);
  off_screen = gms_malloc (picture_size * sizeof (*off_screen));
  memcpy (off_screen, gms_graphics_bitmap,
          picture_size * sizeof (*off_screen));
  gms_graphics_off_screen = off_screen;

  /*
   * If the picture is animated, apply the first animation frames now.
   * This is important, since they form an intrinsic part of the first
   * displayed image (in type2 animation cases, perhaps _all_ of the
   * first displayed image).
   */
  if (gms_graphics_animated)
    gms_graphics_animate (off_screen, gms_picture.width, gms_picture.height);

  /*
   * Select a suitable gamma for the picture, taking care to use the
   * off-screen buffer, and pre-convert all the picture palette colors into
   * their corresponding Glk colors.
   */
  gms_graphics_current_gamma =
      gms_graphics_select_gamma (off_screen,
                                 gms_picture.width, gms_picture.height,
                                 gms_graphics_palette);
  gms_graphics_convert_palette (gms_graphics_palette,
                                gms_graphics_current_gamma, gms_paint.palette);

  /* Save the color count for possible queries later. */
  gms_graphics_count_colors (off_screen,
                             gms_picture.width, gms_picture.height,
                             &gms_graphics_color_count, NULL);
}

/*
 * gms_graphics_start_paint()
 *
 * For a new picture, or a repaint of the one shown: centre the picture in
 * the graphics window, make sure there is an on-screen buffer for it, and
 * clear the window.
 */
static void
gms_graphics_start_paint (long picture_size)
{
  gms_graphics_position_picture (gms_window.graphics, gms_graphics.pixel,
                                 gms_picture.width, gms_picture.height,
                                 &gms_paint.x_offset, &gms_paint.y_offset);

  free (gms_graphics_on_screen);
  gms_graphics_on_screen =
      gms_malloc (picture_size * sizeof (*gms_graphics_on_screen));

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
gms_graphics_next_frame (long picture_size)
{
  type8 *off_screen = gms_graphics_off_screen;

  /*
   * Reset the off-screen buffer to a copy of the base picture.  This is
   * the correct state for applying animation frames.
   */
  memcpy (off_screen, gms_graphics_bitmap,
          picture_size * sizeof (*off_screen));
  if (gms_graphics_animate (off_screen, gms_picture.width, gms_picture.height))
    return TRUE;

  /*
   * The base picture just put into the off-screen buffer isn't really
   * complete (and for type2 animations, might be pure garbage), so a repaint
   * after the animation has ended would show the wrong thing.  Put back the
   * final frame, which the on-screen buffer still holds.
   */
  memcpy (off_screen, gms_graphics_on_screen,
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
  long picture_size;

  /* Ignore the call if the current graphics state is inactive. */
  if (!gms_graphics_active)
    return;
  assert (gms_window.graphics);

  /*
   * On detecting a repaint request, note the flag, then set up a graphics
   * delay to wait until, hopefully, the resize, if that's what caused it, is
   * complete, and return.  This makes resizing the window a lot smoother,
   * since it prevents unnecessary paints where we are receiving consecutive
   * Glk arrange or redraw events.
   */
  if (gms_graphics_repaint)
    {
      gms_paint.deferred_repaint = TRUE;
      gms_graphics_repaint = FALSE;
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

  picture_size = gms_picture.width * gms_picture.height;
  if (gms_graphics_new_picture)
    gms_graphics_prepare_picture (picture_size);
  if (gms_graphics_new_picture || gms_paint.deferred_repaint)
    {
      gms_graphics_start_paint (picture_size);
      gms_graphics_new_picture = FALSE;
      gms_paint.deferred_repaint = FALSE;
    }

  gms_graphics_paint_everything (gms_window.graphics, gms_paint.palette,
                                 gms_graphics_off_screen,
                                 gms_paint.x_offset, gms_paint.y_offset,
                                 gms_picture.width, gms_picture.height);
  memcpy (gms_graphics_on_screen, gms_graphics_off_screen,
          picture_size * sizeof (*gms_graphics_on_screen));

  /*
   * If animated, and if animations are enabled, wait for the next frame;
   * otherwise there's no more to be done until something restarts us.
   */
  if (gms_option.animation && gms_graphics_animated
      && gms_graphics_next_frame (picture_size))
    gms_paint.ignore_counter = GMS_GRAPHICS_ANIMATION_WAIT - 1;
  else
    gms_graphics_stop ();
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
  static glui32 current_crc = 0;  /* CRC of the current picture */

  type8 *bitmap, animated;
  type16 width, height, palette[GMS_PALETTE_SIZE];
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
  gms_graphics_picture = picture;

  /*
   * Keep the name of a Magnetic Windows picture for looking up clicks on
   * it.  The game reuses the memory the name is in for its next request.
   */
  {
    const char *name = ms_picture_name (picture);

    snprintf (gms_picture.name, sizeof (gms_picture.name),
              "%s", name ? name : "");
  }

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
      && crc == current_crc
      && gms_option.graphics && gms_graphics_are_displayed ())
    return;

  /*
   * We know now that this is either a genuine change of picture, or graphics
   * were off and have been turned on.  So, record picture details, ensure
   * graphics is on, set the flags, and start the background graphics update.
   */

  /*
   * Save the picture details for the update code.  Here we take a complete
   * local copy of the bitmap, since the interpreter core may reuse part of
   * its memory for animations.
   */
  free (gms_graphics_bitmap);
  gms_graphics_bitmap = gms_malloc (picture_bytes);
  memcpy (gms_graphics_bitmap, bitmap, picture_bytes);
  gms_picture.width = width;
  gms_picture.height = height;
  memset (gms_graphics_palette, 0, sizeof (gms_graphics_palette));
  memcpy (gms_graphics_palette, palette,
          GMS_PICTURE_PALETTE_SIZE * sizeof (*palette));
  if (ms_line_palettes ())
    gms_graphics_merge_line_palettes (gms_graphics_bitmap, width, height,
                                      ms_line_palettes (),
                                      gms_graphics_palette);
  gms_graphics_animated = animated;

  /* Retain the new picture CRC. */
  current_crc = crc;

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
          gms_graphics_new_picture = TRUE;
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
  return gms_graphics_bitmap != NULL;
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
        *is_animated = gms_graphics_animated;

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
          assert (gms_graphics_current_gamma);
          *gamma = gms_graphics_current_gamma->level;
        }

      /*
       * Return the color count noted by timeouts on the first timeout
       * following a new picture.  Again, we might return the one for
       * the prior picture.
       */
      if (color_count)
        *color_count = gms_graphics_color_count;

      /* Return graphics active flag. */
      if (is_active)
        *is_active = gms_graphics_active;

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
  free (gms_graphics_bitmap);
  gms_graphics_bitmap = NULL;
  free (gms_graphics_off_screen);
  gms_graphics_off_screen = NULL;
  free (gms_graphics_on_screen);
  gms_graphics_on_screen = NULL;

  gms_graphics_animated = FALSE;
  gms_graphics_picture = 0;
}
