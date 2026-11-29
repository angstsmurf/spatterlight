/* vi: set ts=2 shiftwidth=2 expandtab:
 *
 * Copyright (C) 2002-2006  Simon Baldwin, simon_baldwin@yahoo.com
 * Mac portions Copyright (C) 2002  Ben Hines
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of version 2 of the GNU General Public License
 * as published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307
 * USA
 */

/*
 * Glk interface for Magnetic Scrolls 2.4.0
 * ----------------------------------------
 *
 * This module contains the the Glk porting layer for the Magnetic
 * Scrolls interpreter.  It defines the Glk arguments list structure,
 * the entry points for the Glk library framework to use, and all
 * platform-abstracted I/O to link to Glk's I/O.
 *
 * The following items are omitted from this Glk port:
 *
 *  o Glk tries to assert control over _all_ file I/O.  It's just too
 *    disruptive to add it to existing code, so for now, the Magnetic
 *    Scrolls interpreter is still dependent on stdio and the like.
 *
 */

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <ctype.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <stddef.h>

#include "defs.h"
#include "loaders.h"
#include "../../common_utils/rgbsurface.h"

#include "glk.h"

#if defined (SPATTERLIGHT)

#include <unistd.h>
#include "gi_blorb.h"

extern glui32 gli_determinism;

#endif

/*
 * True and false definitions -- usually defined in glkstart.h, but we need
 * them early, so we'll define them here too.  We also need NULL, but that's
 * normally from stdio.h or one of it's cousins.
 */
#ifndef FALSE
# define FALSE 0
#endif
#ifndef TRUE
# define TRUE (!FALSE)
#endif


/*---------------------------------------------------------------------*/
/*  Module variables, miscellaneous other stuff                        */
/*---------------------------------------------------------------------*/

/* Glk Magnetic Scrolls port version number. */
static const glui32 GMS_PORT_VERSION = 0x00010601;

/*
 * We use a maximum of five Glk windows, one for status, one for pictures,
 * two for hints, and one for everything else.  The status and pictures
 * windows may be NULL, depending on user selections and the capabilities
 * of the Glk library.  The hints windows will normally be NULL, except
 * when in the hints subsystem.
 */
static winid_t gms_main_window = NULL,
               gms_status_window = NULL,
               gms_graphics_window = NULL,
               gms_hint_menu_window = NULL,
               gms_hint_text_window = NULL;

/*
 * Transcript stream and input log.  These are NULL if there is no current
 * collection of these strings.
 */
static strid_t gms_transcript_stream = NULL,
               gms_inputlog_stream = NULL;

/* Input read log stream, for reading back an input log. */
static strid_t gms_readlog_stream = NULL;

/* Note about whether graphics is possible, or not. */
static int gms_graphics_possible = TRUE;

/* Options that may be turned off or set by command line flags. */
static int gms_graphics_enabled = TRUE;
static enum {
  GAMMA_OFF, GAMMA_NORMAL, GAMMA_HIGH
}
gms_gamma_mode = GAMMA_NORMAL;
static int gms_animation_enabled = TRUE,
           gms_prompt_enabled = TRUE,
           gms_abbreviations_enabled = TRUE,
           gms_commands_enabled = TRUE;

/* Magnetic Scrolls standard input prompt string. */
static const char * const GMS_INPUT_PROMPT = ">";

/* Forward declaration of event wait function. */
static void gms_event_wait (glui32 wait_type, event_t * event);


/*---------------------------------------------------------------------*/
/*  Glk port utility functions                                         */
/*---------------------------------------------------------------------*/

/*
 * gms_fatal()
 *
 * Fatal error handler.  The function returns, expecting the caller to
 * abort() or otherwise handle the error.
 */
static void
gms_fatal (const char *string)
{
  /*
   * If the failure happens too early for us to have a window, print
   * the message to stderr.
   */
  if (!gms_main_window)
    {
      fprintf (stderr, "\n\nINTERNAL ERROR: %s\n", string);

      fprintf (stderr, "\nPlease record the details of this error, try to"
                       " note down everything you did to cause it, and email"
                       " this information to simon_baldwin@yahoo.com.\n\n");
      return;
    }

  /* Cancel all possible pending window input events. */
  glk_cancel_line_event (gms_main_window, NULL);
  glk_cancel_char_event (gms_main_window);
  if (gms_hint_menu_window)
    {
      glk_cancel_char_event (gms_hint_menu_window);
      glk_window_close (gms_hint_menu_window, NULL);
    }
  if (gms_hint_text_window)
    {
      glk_cancel_char_event (gms_hint_text_window);
      glk_window_close (gms_hint_text_window, NULL);
    }

  /* Print a message indicating the error. */
  glk_set_window (gms_main_window);
  glk_set_style (style_Normal);
  glk_put_string ("\n\nINTERNAL ERROR: ");
  glk_put_string ((char *) string);

  glk_put_string ("\n\nPlease record the details of this error, try to"
                  " note down everything you did to cause it, and email"
                  " this information to simon_baldwin@yahoo.com.\n\n");
}


/*
 * gms_malloc()
 * gms_realloc()
 *
 * Non-failing malloc and realloc; call gms_fatal and exit if memory
 * allocation fails.
 */
static void *
gms_malloc (size_t size)
{
  void *pointer;

  pointer = malloc (size);
  if (!pointer)
    {
      gms_fatal ("GLK: Out of system memory");
      glk_exit ();
    }

  return pointer;
}

static void *
gms_realloc (void *ptr, size_t size)
{
  void *pointer;

  pointer = realloc (ptr, size);
  if (!pointer)
    {
      gms_fatal ("GLK: Out of system memory");
      glk_exit ();
    }

  return pointer;
}


/*
 * gms_strncasecmp()
 * gms_strcasecmp()
 *
 * Strncasecmp and strcasecmp are not ANSI functions, so here are local
 * definitions to do the same jobs.
 */
static int
gms_strncasecmp (const char *s1, const char *s2, size_t n)
{
  size_t index;

  for (index = 0; index < n; index++)
    {
      int diff;

      diff = glk_char_to_lower (s1[index]) - glk_char_to_lower (s2[index]);
      if (diff < 0 || diff > 0)
        return diff < 0 ? -1 : 1;
    }

  return 0;
}

static int
gms_strcasecmp (const char *s1, const char *s2)
{
  size_t s1len, s2len;
  int result;

  s1len = strlen (s1);
  s2len = strlen (s2);

  result = gms_strncasecmp (s1, s2, s1len < s2len ? s1len : s2len);
  if (result < 0 || result > 0)
    return result;
  else
    return s1len < s2len ? -1 : s1len > s2len ? 1 : 0;
}


/*---------------------------------------------------------------------*/
/*  Glk port stub graphics functions                                   */
/*---------------------------------------------------------------------*/

/*
 * If we're working with a very stripped down, old, or lazy Glk library
 * that neither offers Glk graphics nor graphics stubs functions, here
 * we define our own stubs, to avoid link-time errors.
 */
#ifndef GLK_MODULE_IMAGE
static glui32
glk_image_draw (winid_t win, glui32 image, glsi32 val1, glsi32 val2)
{
  return FALSE;
}
static glui32
glk_image_draw_scaled (winid_t win, glui32 image, glsi32 val1, glsi32 val2,
                       glui32 width, glui32 height)
{
  return FALSE;
}
static glui32
glk_image_get_info (glui32 image, glui32 * width, glui32 * height)
{
  return FALSE;
}
static void
glk_window_flow_break (winid_t win)
{
}
static void
glk_window_erase_rect (winid_t win, glsi32 left, glsi32 top,
                       glui32 width, glui32 height)
{
}
static void
glk_window_fill_rect (winid_t win, glui32 color, glsi32 left, glsi32 top,
                      glui32 width, glui32 height)
{
}
static void
glk_window_set_background_color (winid_t win, glui32 color)
{
}
#endif


/*---------------------------------------------------------------------*/
/*  Glk port CRC functions                                             */
/*---------------------------------------------------------------------*/

/* CRC table initialization polynomial. */
static const glui32 GMS_CRC_POLYNOMIAL = 0xedb88320;


/*
 * gms_get_buffer_crc()
 *
 * Return the CRC of the bytes in buffer[0..length-1].
 *
 * This algorithm is taken from the PNG specification, version 1.0.
 */
static glui32
gms_get_buffer_crc (const void *void_buffer, size_t length)
{
  static int is_initialized = FALSE;
  static glui32 crc_table[UCHAR_MAX + 1];

  const char *buffer = (const char *) void_buffer;
  glui32 crc;
  size_t index;

  /* Build the static CRC lookup table on first call. */
  if (!is_initialized)
    {
      for (index = 0; index < UCHAR_MAX + 1; index++)
        {
          int bit;

          crc = (glui32) index;
          for (bit = 0; bit < CHAR_BIT; bit++)
            crc = crc & 1 ? GMS_CRC_POLYNOMIAL ^ (crc >> 1) : crc >> 1;

          crc_table[index] = crc;
        }

      is_initialized = TRUE;

      /* CRC lookup table self-test, after is_initialized set -- recursion. */
      assert (gms_get_buffer_crc ("123456789", 9) == 0xcbf43926);
    }

  /*
   * Start with all ones in the crc, then update using table entries.  Xor
   * with all ones again, finally, before returning.
   */
  crc = 0xffffffff;
  for (index = 0; index < length; index++)
    crc = crc_table[(crc ^ buffer[index]) & UCHAR_MAX] ^ (crc >> CHAR_BIT);
  return crc ^ 0xffffffff;
}


/*---------------------------------------------------------------------*/
/*  Glk port game identification data and identification functions     */
/*---------------------------------------------------------------------*/

/*
 * The game's name, suitable for printing out on a status line, or other
 * location where game information is relevant.  Set on game startup, by
 * identifying the game from its text file header.
 */
static const char *gms_gameid_game_name = NULL;


/*
 * The following game database is built from Generic/games.txt, and is used
 * to identify the game being run.  Magnetic Scrolls games don't generally
 * supply a status line, so this data can be used instead.
 */
typedef const struct {
  const type32 undo_size;   /* Header word at offset 0x22 */
  const type32 undo_pc;     /* Header word at offset 0x26 */
  const char * const name;  /* Game title and platform */
} gms_game_table_t;
typedef gms_game_table_t *gms_game_tableref_t;

static gms_game_table_t GMS_GAME_TABLE[] = {
  {0x2100, 0x427e, "Corruption v1.11 (Amstrad CPC)"},
  {0x2100, 0x43a0, "Corruption v1.11 (Archimedes)"},
  {0x2100, 0x43a0, "Corruption v1.11 (DOS)"},
  {0x2100, 0x4336, "Corruption v1.11 (Commodore 64)"},
  {0x2100, 0x4222, "Corruption v1.11 (Spectrum +3)"},
  {0x2100, 0x4350, "Corruption v1.12 (Archimedes)"},
  {0x2500, 0x6624, "Corruption v1.12 (DOS, Magnetic Windows)"},

  {0x2300, 0x3fa0, "Fish v1.02 (DOS)"},
  {0x2400, 0x4364, "Fish v1.03 (Spectrum +3)"},
  {0x2300, 0x3f72, "Fish v1.07 (Commodore 64)"},
  {0x2200, 0x3f9c, "Fish v1.08 (Archimedes)"},
  {0x2a00, 0x583a, "Fish v1.10 (DOS, Magnetic Windows)"},

  {0x5000, 0x6c30, "Guild v1.0 (Amstrad CPC)"},
  {0x5000, 0x6cac, "Guild v1.0 (Commodore 64)"},
  {0x5000, 0x6d5c, "Guild v1.1 (DOS)"},
  {0x3300, 0x698a, "Guild v1.3 (Archimedes)"},
  {0x3200, 0x6772, "Guild v1.3 (Spectrum +3)"},
  {0x3400, 0x6528, "Guild v1.3 (DOS, Magnetic Windows)"},

  {0x2b00, 0x488c, "Jinxter v1.05 (Commodore 64)"},
  {0x2c00, 0x4a08, "Jinxter v1.05 (DOS)"},
  {0x2c00, 0x487a, "Jinxter v1.05 (Spectrum +3)"},
  {0x2c00, 0x4a56, "Jinxter v1.10 (DOS)"},
  {0x2b00, 0x4924, "Jinxter v1.22 (Amstrad CPC)"},
  {0x2c00, 0x4960, "Jinxter v1.30 (Archimedes)"},

  {0x1600, 0x3940, "Myth v1.0 (Commodore 64)"},
  {0x1500, 0x3a0a, "Myth v1.0 (DOS)"},

  {0x3600, 0x42cc, "Pawn v2.3 (Amstrad CPC)"},
  {0x3600, 0x4420, "Pawn v2.3 (Archimedes)"},
  {0x3600, 0x3fb0, "Pawn v2.3 (Commodore 64)"},
  {0x3600, 0x4420, "Pawn v2.3 (DOS)"},
  {0x3900, 0x42e4, "Pawn v2.3 (Spectrum 128)"},
  {0x3900, 0x42f4, "Pawn v2.4 (Spectrum +3)"},

  {0x3900, 0x75f2, "Wonderland v1.21 (DOS, Magnetic Windows)"},
  {0x3900, 0x75f8, "Wonderland v1.27 (Archimedes)"},
  {0, 0, NULL}
};


/*
 * gms_gameid_lookup_game()
 *
 * Look up and return the game table entry given a game's undo size and
 * undo pc values.  Returns the entry, or NULL if not found.
 */
static gms_game_tableref_t
gms_gameid_lookup_game (type32 undo_size, type32 undo_pc)
{
  gms_game_tableref_t game;

  for (game = GMS_GAME_TABLE; game->name; game++)
    {
      if (game->undo_size == undo_size && game->undo_pc == undo_pc)
        break;
    }

  return game->name ? game : NULL;
}


/*
 * gms_gameid_read_uint32()
 *
 * Endian-safe unsigned 32 bit integer read from game text file.  Returns
 * 0 on error, a known unused table value.
 */
static type32
gms_gameid_read_uint32 (int offset, FILE *stream)
{
  unsigned char buffer[4];

  if (fseek (stream, offset, SEEK_SET) != 0)
    return 0;
  if (fread (buffer, 1, sizeof (buffer), stream) != sizeof (buffer))
    return 0;

  return buffer[0] << 24 | buffer[1] << 16 | buffer[2] << 8 | buffer[3];
}


/*
 * gms_gameid_identify_header()
 *
 * As gms_gameid_identify_game(), but from the first 42 bytes of the game
 * text, for games built in memory from original media.
 */
static void
gms_gameid_identify_header (const type8 *header)
{
  type32 undo_size, undo_pc;
  gms_game_tableref_t game;

  undo_size = (type32) header[0x22] << 24 | header[0x23] << 16
              | header[0x24] << 8 | header[0x25];
  undo_pc = (type32) header[0x26] << 24 | header[0x27] << 16
            | header[0x28] << 8 | header[0x29];
  game = gms_gameid_lookup_game (undo_size, undo_pc);
  gms_gameid_game_name = game ? game->name : NULL;
}


/*
 * gms_gameid_identify_game()
 *
 * Identify a game from its text file header, and cache the game's name for
 * later queries.  Sets the cache to NULL if not found.
 */
static void
gms_gameid_identify_game (const char *text_file)
{
  FILE *stream;
  assert (text_file);

  stream = fopen (text_file, "r");
  if (stream)
    {
      type32 undo_size, undo_pc;
      gms_game_tableref_t game;

      /* Read the game's signature undo size and undo pc values. */
      undo_size = gms_gameid_read_uint32 (0x22, stream);
      undo_pc = gms_gameid_read_uint32 (0x26, stream);
      fclose (stream);

      /* Search for these values in the table, and set game name if found. */
      game = gms_gameid_lookup_game (undo_size, undo_pc);
      gms_gameid_game_name = game ? game->name : NULL;
    }
  else
    gms_gameid_game_name = NULL;
}


/*
 * gms_gameid_get_game_name()
 *
 * Return the name of the game, or NULL if not identifiable.
 */
static const char *
gms_gameid_get_game_name (void)
{
  return gms_gameid_game_name;
}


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
 * Maximum number of regions to consider in a single repaint pass.  A
 * couple of hundred seems to strike the right balance between not too
 * sluggardly picture updates, and responsiveness to input during graphics
 * rendering, when combined with short timeouts.
 */
static const int GMS_REPAINT_LIMIT = 256;

/*
 * Graphics timeout; we like an update call after this period (ms).  In
 * practice, this timeout may actually be shorter than the time taken
 * to reach the limit on repaint regions, but because Glk guarantees that
 * user interactions (in this case, line events) take precedence over
 * timeouts, this should be okay; we'll still see a game that responds to
 * input each time the background repaint function yields.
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

/* Pixel size multiplier for image size scaling.
 * Recomputed per picture in gms_graphics_position_picture() unless the user
 * pinned it via -sc, in which case gms_graphics_pixel_user_set is TRUE. */
static int gms_graphics_pixel = 2;
static int gms_graphics_pixel_user_set = FALSE;

/* Proportion of the display to use for graphics. */
static glui32 gms_graphics_proportion = 60;

/* Height, in pixels, of the graphics window. Takes precendence over
 * gms_graphics_pixel. If 0, ignore.
 */
static glui32 gms_graphics_height_pixels = 0;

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

/*
 * Guaranteed unused pixel value.  This value is used to fill the on-screen
 * buffer on new pictures or repaints, resulting in a full paint of all
 * pixels since no off-screen, real picture, pixel will match it.
 */
static const int GMS_GRAPHICS_UNUSED_PIXEL = 0xff;

/*
 * The current picture bitmap being displayed, its width, height, palette,
 * animation flag, and picture id.  A picture has 16 colours, but one with a
 * palette for each line (see ms_line_palettes()) is given a palette of all
 * the colours of its lines, so there is room for 256; not all of them can
 * be used, since GMS_GRAPHICS_UNUSED_PIXEL must stay unused.
 */
enum { GMS_PALETTE_SIZE = 256, GMS_PICTURE_PALETTE_SIZE = 16 };
static type8 *gms_graphics_bitmap = NULL;
static type16 gms_graphics_width = 0,
              gms_graphics_height = 0,
              gms_graphics_palette[GMS_PALETTE_SIZE]; /* = { 0, ... }; */
static type8 gms_graphics_animated = FALSE;
static type32 gms_graphics_picture = 0;
static char gms_graphics_picture_name[16] = "";

/*
 * A title shown before the game that is no picture of the graphics file,
 * as the Amiga's, in 0x00RRGGBB pixels each as wide as two rows are high
 * (ms_loaded_game's title_rgb), while it is shown; px is NULL otherwise.
 */
static rgbsurf_t gms_title_surface = { 0, 0, NULL };
static void gms_title_paint (void);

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
 * it wants timer events too, but slower ones.  gms_map_blinking is TRUE
 * while it does, gms_map_blink_on while the outline shows, and
 * gms_timer_interval is the interval asked of Glk, 0 for no timer.
 */
static const glui32 GMS_MAP_BLINK_TIMEOUT = 500;
static int gms_map_blinking = FALSE, gms_map_blink_on = TRUE;
static glui32 gms_timer_interval = 0, gms_map_blink_elapsed = 0;

/*
 * Pointer to the two graphics buffers, one the off-screen representation
 * of pixels, and the other tracking on-screen data.  These are temporary
 * graphics malloc'ed memory, and should be free'd on exit.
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
static int
gms_graphics_open (void)
{
  if (!gms_graphics_window)
    {
      if (gms_graphics_height_pixels > 0)
        {
      gms_graphics_window = glk_window_open (gms_main_window,
                                             winmethod_Above
                                                | winmethod_Fixed,
                                                gms_graphics_height_pixels,
                                                wintype_Graphics, 0);
        }
      else
        {
          gms_graphics_window = glk_window_open (gms_main_window,
                                                 winmethod_Above
                                             | winmethod_Proportional,
                                             gms_graphics_proportion,
                                             wintype_Graphics, 0);
    }
    }

  return gms_graphics_window != NULL;
}


/*
 * gms_graphics_close()
 *
 * If open, close the graphics window and set back to NULL.
 */
static void
gms_graphics_close (void)
{
  if (gms_graphics_window)
    {
      glk_window_close (gms_graphics_window, NULL);
      gms_graphics_window = NULL;
    }
}


/*
 * gms_timer_arrange()
 *
 * Ask Glk for the timer events that the picture updates and the map need
 * between them: the fast ones while a picture is being painted or
 * animated, else the slow ones while the map blinks, else none.
 */
static void
gms_timer_arrange (void)
{
  glui32 interval = gms_graphics_active ? GMS_GRAPHICS_TIMEOUT
                    : gms_map_blinking ? GMS_MAP_BLINK_TIMEOUT : 0;

  if (interval != gms_timer_interval)
    {
      glk_request_timer_events (interval);
      gms_timer_interval = interval;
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
  if (gms_graphics_enabled)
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
static void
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
static int
gms_graphics_are_displayed (void)
{
  return gms_graphics_window != NULL;
}


/*
 * gms_graphics_paint()
 *
 * Set up a complete repaint of the current picture in the graphics window.
 * This function should be called on the appropriate Glk window resize and
 * arrange events.
 */
static void
gms_graphics_paint (void)
{
  if (gms_title_surface.px)
    {
      gms_title_paint ();
      return;
    }
  if (gms_graphics_enabled && gms_graphics_are_displayed ())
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
static void
gms_graphics_restart (void)
{
  if (gms_graphics_enabled && gms_graphics_are_displayed ())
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
 * gms_graphics_constrast_variance()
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
  if (gms_gamma_mode == GAMMA_OFF)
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
  if (gms_gamma_mode == GAMMA_NORMAL)
    return linear_gamma + (contrast_gamma - linear_gamma) / 2;

  /* Correction must be high; return the equal contrast gamma. */
  assert (gms_gamma_mode == GAMMA_HIGH);
  return contrast_gamma;
}


/*
 * gms_graphics_clear_and_border()
 *
 * Clear the graphics window, and border and shade the area where the
 * picture is going to be rendered.  This attempts a small raised effect
 * for the picture, in keeping with modern trends.
 */
static void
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
  if (!glk_style_measure (gms_main_window,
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
  static const int limit = GMS_GRAPHICS_UNUSED_PIXEL;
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
 * gms_graphics_position_picture()
 *
 * Given a picture width and height, return the x and y offsets to center
 * this picture in the current graphics window.
 */
static void
gms_graphics_position_picture (winid_t glk_window,
                               int pixel_size, type16 width, type16 height,
                               int *x_offset, int *y_offset)
{
  glui32 window_width, window_height;
  assert (glk_window && x_offset && y_offset);

  /* Measure the current graphics window dimensions. */
  glk_window_get_size (glk_window, &window_width, &window_height);

#ifdef SPATTERLIGHT
  /* Pick the largest integer scale that still fits the image horizontally —
   * same idea as OptimalPictureSize() in scott_display.c, but width-only
   * since the height is what we're resizing the window to match. Skip if the
   * user pinned the scale with -sc.
   *
   * The pictures of a Magnetic Windows game come in many sizes (Wonderland's
   * are from 68 to 289 pixels wide). They get the scale at which a picture
   * of the game's standard width fits, that of Wonderland's first room; a
   * small picture blown up to the width of the window would have coarser
   * pixels than the others, and be so tall as to leave little room for the
   * text. Only a picture wider than the standard gets smaller pixels. */
  if (!gms_graphics_pixel_user_set)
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
      gms_graphics_pixel = optimal_pixel;
      pixel_size = optimal_pixel;
    }

  /* Honour a user-pinned window height (-gx) by skipping the resize. */
  if (gms_graphics_height_pixels == 0)
    {
      glui32 target_height = height * pixel_size + GMS_GRAPHICS_BORDER * 2 + GMS_GRAPHICS_SHADING + GMS_VERTICAL_PADDING;
      if (window_height != target_height)
        {
          winid_t parent = glk_window_get_parent (gms_graphics_window);

          /* Resize, then verify the text buffer kept at least 4 rows. Glk has
           * no "pixels per line" query, so if the text buffer came out too
           * short we shrink the graphics target and retry. Bounded so a
           * degenerate window can't loop forever. */
          for (int attempt = 0; attempt < 10; attempt++)
            {
              glk_window_set_arrangement (parent,
                                          winmethod_Above | winmethod_Fixed,
                                          target_height,
                                          gms_graphics_window);
              if (!gms_main_window)
                break;
              glui32 main_cols, main_rows;
              glk_window_get_size (gms_main_window, &main_cols, &main_rows);
              if (main_rows >= 4 || target_height == 0)
                break;
              /* Shrink proportionally to how many rows short we are. */
              glui32 shrink = target_height / (4 - main_rows + 1);
              if (shrink == 0)
                shrink = 1;
              target_height = (target_height > shrink) ? target_height - shrink : 0;
            }
          glk_window_get_size (gms_graphics_window, &window_width, &window_height);

          /* A picture too tall for the room left, as the title of Jinxter
           * for the Atari ST in a short window, gets smaller pixels rather
           * than lose its top and bottom. */
          if (!gms_graphics_pixel_user_set && height > 0)
            {
              int extra = GMS_GRAPHICS_BORDER * 2 + GMS_GRAPHICS_SHADING
                          + GMS_VERTICAL_PADDING;
              int fit = ((int) window_height - extra) / height;

              if (fit < 1)
                fit = 1;
              if (fit < pixel_size)
                {
                  gms_graphics_pixel = pixel_size = fit;
                  glk_window_set_arrangement (glk_window_get_parent (gms_graphics_window),
                                              winmethod_Above | winmethod_Fixed,
                                              height * pixel_size + extra,
                                              gms_graphics_window);
                  glk_window_get_size (gms_graphics_window,
                                       &window_width, &window_height);
                }
            }
        }
    }
#endif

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
 * gms_graphics_is_vertex()
 *
 * Given a point, return TRUE if that point is the vertex of a fillable
 * region.  This is a helper function for layering pictures.  When assign-
 * ing layers, we want to weight the colors that have the most complex
 * shapes, or the largest count of isolated areas, heavier than simpler
 * areas.
 *
 * By painting the colors with the largest number of isolated areas or
 * the most complex shapes first, we help to minimize the number of fill
 * regions needed to render the complete picture.
 */
static int
gms_graphics_is_vertex (type8 off_screen[], type16 width, type16 height,
                        int x, int y)
{
  type8 pixel;
  int above, below, left, right;
  long index_row;
  assert (off_screen);

  /* Use an index row to cut down on multiplications. */
  index_row = y * width;

  /* Find the color of the reference pixel. */
  pixel = off_screen[index_row + x];
  assert (pixel < GMS_PALETTE_SIZE);

  /*
   * Detect differences between the reference pixel and its upper, lower, left
   * and right neighbors.  Mark as different if the neighbor doesn't exist,
   * that is, at the edge of the picture.
   */
  above = (y == 0 || off_screen[index_row - width + x] != pixel);
  below = (y == height - 1 || off_screen[index_row + width + x] != pixel);
  left  = (x == 0 || off_screen[index_row + x - 1] != pixel);
  right = (x == width - 1 || off_screen[index_row + x + 1] != pixel);

  /*
   * Return TRUE if this pixel lies at the vertex of a rectangular, fillable,
   * area.  That is, if two adjacent neighbors aren't the same color (or if
   * absent -- at the edge of the picture).
   */
  return ((above || below) && (left || right));
}


/*
 * gms_graphics_compare_layering_inverted()
 * gms_graphics_assign_layers()
 *
 * Given two sets of image bitmaps, and a palette, this function will
 * assign layers palette colors.
 *
 * Layers are assigned by first counting the number of vertices in the
 * color plane, to get a measure of the complexity of shapes displayed in
 * this color, and also the raw number of times each palette color is
 * used.  This is then sorted, so that layers are assigned to colors, with
 * the lowest layer being the color with the most complex shapes, and
 * within this (or where the count of vertices is zero, as it could be
 * in some animation frames) the most used color.
 *
 * The function compares pixels in the two image bitmaps given, these
 * being the off-screen and on-screen buffers, and generates counts only
 * where these bitmaps differ.  This ensures that only pixels not yet
 * painted are included in layering.
 *
 * As well as assigning layers, this function returns a set of layer usage
 * flags, to help the rendering loop to terminate as early as possible.
 *
 * By painting lower layers first, the paint can take in larger areas if
 * it's permitted to include not-yet-validated higher levels.  This helps
 * minimize the amount of Glk areas fills needed to render a picture.
 */
typedef struct {
  long complexity;  /* Count of vertices for this color. */
  long usage;       /* Color usage count. */
  int color;        /* Color index into palette. */
} gms_layering_t;

static int
gms_graphics_compare_layering_inverted (const void *void_first,
                                        const void *void_second)
{
  gms_layering_t * first = (gms_layering_t *) void_first;
  gms_layering_t * second = (gms_layering_t *) void_second;

  /*
   * Order by complexity first, then by usage, putting largest first.  Some
   * colors may have no vertices at all when doing animation frames, but
   * rendering optimization relies on the first layer that contains no areas
   * to fill halting the rendering loop.  So it's important here that we order
   * indexes so that colors that render complex shapes come first, non-empty,
   * but simpler shaped colors next, and finally all genuinely empty layers.
   */
  return second->complexity > first->complexity ? 1 :
         first->complexity > second->complexity ? -1 :
         second->usage > first->usage ? 1 :
         first->usage > second->usage ? -1 : 0;
}

static void
gms_graphics_assign_layers (type8 off_screen[], type8 on_screen[],
                            type16 width, type16 height,
                            int layers[], long layer_usage[])
{
  int index, x, y;
  long index_row;
  gms_layering_t layering[GMS_PALETTE_SIZE];
  assert (off_screen && on_screen && layers && layer_usage);

  /* Clear initial complexity and usage counts, and set initial colors. */
  for (index = 0; index < GMS_PALETTE_SIZE; index++)
    {
      layering[index].complexity = 0;
      layering[index].usage = 0;
      layering[index].color = index;
    }

  /*
   * Traverse the image, counting vertices and pixel usage where the pixels
   * differ between the off-screen and on-screen buffers.  Optimize by
   * maintaining an index row to avoid multiplications.
   */
  for (y = 0, index_row = 0; y < height; y++, index_row += width)
    {
      for (x = 0; x < width; x++)
        {
          long index;

          /*
           * Get the index for this pixel, and update complexity and usage
           * if off-screen and on-screen pixels differ.
           */
          index = index_row + x;
          if (on_screen[index] != off_screen[index])
            {
              if (gms_graphics_is_vertex (off_screen, width, height, x, y))
                layering[off_screen[index]].complexity++;

              layering[off_screen[index]].usage++;
            }
        }
    }

  /*
   * Sort counts to form color indexes.  The primary sort is on the shape
   * complexity, and within this, on color usage.
   */
  qsort (layering, GMS_PALETTE_SIZE,
         sizeof (*layering), gms_graphics_compare_layering_inverted);

  /*
   * Assign a layer to each palette color, and also return the layer usage
   * for each layer.
   */
  for (index = 0; index < GMS_PALETTE_SIZE; index++)
    {
      layers[layering[index].color] = index;
      layer_usage[index] = layering[index].usage;
    }
}


/*
 * gms_graphics_paint_region()
 *
 * This is a partially optimized point plot.  Given a point in the graphics
 * bitmap, it tries to extend the point to a color region, and fill a number
 * of pixels in a single Glk rectangle fill.  The goal here is to reduce the
 * number of Glk rectangle fills, which tend to be extremely inefficient
 * operations for generalized point plotting.
 *
 * The extension works in image layers; each palette color is assigned a
 * layer, and we paint each layer individually, starting at the lowest.  So,
 * the region is free to fill any invalidated pixel in a higher layer, and
 * all pixels, invalidated or already validated, in the same layer.  In
 * practice, it is good enough to look for either invalidated pixels or pixels
 * in the same layer, and construct a region as large as possible from these,
 * then on marking points as validated, mark only those in the same layer as
 * the initial point.
 *
 * The optimization here is not the best possible, but is reasonable.  What
 * we do is to try and stretch the region horizontally first, then vertically.
 * In practice, we might find larger areas by stretching vertically and then
 * horizontally, or by stretching both dimensions at the same time.  In
 * mitigation, the number of colors in a picture is small (16), and the
 * aspect ratio of pictures makes them generally wider than they are tall.
 *
 * Once we've found the region, we render it with a single Glk rectangle fill,
 * and mark all the pixels in this region that match the layer of the initial
 * given point as validated.
 */
static void
gms_graphics_paint_region (winid_t glk_window, glui32 palette[], int layers[],
                           type8 off_screen[], type8 on_screen[],
                           int x, int y, int x_offset, int y_offset,
                           int pixel_size, type16 width, type16 height)
{
  type8 pixel;
  int layer, x_min, x_max, y_min, y_max, x_index, y_index;
  long index_row;
  assert (glk_window && palette && layers && off_screen && on_screen);

  /* Find the color and layer for the initial pixel. */
  pixel = off_screen[y * width + x];
  layer = layers[pixel];
  assert (pixel < GMS_PALETTE_SIZE);

  /*
   * Start by finding the extent to which we can pull the x coordinate and
   * still find either invalidated pixels, or pixels in this layer.
   *
   * Use an index row to remove multiplications from the loops.
   */
  index_row = y * width;
  for (x_min = x; x_min - 1 >= 0; x_min--)
    {
      long index = index_row + x_min - 1;

      if (on_screen[index] == off_screen[index]
          && layers[off_screen[index]] != layer)
        break;
    }
  for (x_max = x; x_max + 1 < width; x_max++)
    {
      long index = index_row + x_max + 1;

      if (on_screen[index] == off_screen[index]
          && layers[off_screen[index]] != layer)
        break;
    }

  /*
   * Now try to stretch the height of the region, by extending the y
   * coordinate as much as possible too.  Again, we're looking for pixels
   * that are invalidated or ones in the same layer.  We need to check
   * across the full width of the current region.
   *
   * As above, an index row removes multiplications from the loops.
   */
  for (y_min = y, index_row = (y - 1) * width;
       y_min - 1 >= 0; y_min--, index_row -= width)
    {
      for (x_index = x_min; x_index <= x_max; x_index++)
        {
          long index = index_row + x_index;

          if (on_screen[index] == off_screen[index]
              && layers[off_screen[index]] != layer)
            goto break_y_min;
        }
    }
break_y_min:

  for (y_max = y, index_row = (y + 1) * width;
       y_max + 1 < height; y_max++, index_row += width)
    {
      for (x_index = x_min; x_index <= x_max; x_index++)
        {
          long index = index_row + x_index;

          if (on_screen[index] == off_screen[index]
              && layers[off_screen[index]] != layer)
            goto break_y_max;
        }
    }
break_y_max:

  /* Fill the region using Glk's rectangle fill. */
  glk_window_fill_rect (glk_window, palette[pixel],
                        x_min * pixel_size + x_offset,
                        y_min * pixel_size + y_offset,
                        (x_max - x_min + 1) * pixel_size,
                        (y_max - y_min + 1) * pixel_size);

  /*
   * Validate each pixel in the reference layer that was rendered by the
   * rectangle fill.  We don't validate pixels that are not in this layer
   * (and are by definition in higher layers, as we've validated all lower
   * layers), since although we colored them, we did it for optimization
   * reasons, and they're not yet colored correctly.
   *
   * Maintain an index row as an optimization to avoid multiplication.
   */
  index_row = y_min * width;
  for (y_index = y_min; y_index <= y_max; y_index++)
    {
      for (x_index = x_min; x_index <= x_max; x_index++)
        {
          long index;

          /*
           * Get the index for x_index,y_index.  If the layers match, update
           * the on-screen buffer.
           */
          index = index_row + x_index;
          if (layers[off_screen[index]] == layer)
            {
              assert (off_screen[index] == pixel);
              on_screen[index] = off_screen[index];
            }
        }

      /* Update row index component on change of y. */
      index_row += width;
    }
}

#ifdef GARGLK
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
                              x * gms_graphics_pixel + x_offset,
                              y * gms_graphics_pixel + y_offset,
                              gms_graphics_pixel, gms_graphics_pixel);
      }
  }
}
#endif

/*
 * gms_graphics_timeout()
 *
 * This is a background function, called on Glk timeouts.  Its job is to
 * repaint some of the current graphics image.  On successive calls, it
 * does a part of the repaint, then yields to other processing.  This is
 * useful since the Glk primitive to plot points in graphical windows is
 * extremely slow; this way, the repaint doesn't block game play.
 *
 * The function should be called on Glk timeout events.  When the repaint
 * is complete, the function will turn off Glk timers.
 *
 * The function uses double-buffering to track how much of the graphics
 * buffer has been rendered.  This helps to minimize the amount of point
 * plots required, as only the differences between the two buffers need
 * to be rendered.
 */
static void
gms_graphics_timeout (void)
{
  static glui32 palette[GMS_PALETTE_SIZE];   /* Precomputed Glk palette */
  static int layers[GMS_PALETTE_SIZE];       /* Assigned image layers */
  static long layer_usage[GMS_PALETTE_SIZE]; /* Image layer occupancies */

  static int deferred_repaint = FALSE;       /* Local delayed repaint flag */
  static int ignore_counter;                 /* Count of calls ignored */

  static int x_offset, y_offset;             /* Point plot offsets */
  static int yield_counter;                  /* Yields in rendering */
  static int saved_layer;                    /* Saved current layer */
  static int saved_x, saved_y;               /* Saved x,y coord */

  static int total_regions;                  /* Debug statistic */

  type8 *on_screen;                          /* On-screen image buffer */
  type8 *off_screen;                         /* Off-screen image buffer */
  long picture_size;                         /* Picture size in pixels */
  int layer;                                 /* Image layer iterator */
  int x, y;                                  /* Image iterators */
  int regions;                               /* Count of regions painted */

  /* Ignore the call if the current graphics state is inactive. */
  if (!gms_graphics_active)
    return;
  assert (gms_graphics_window);

  /*
   * On detecting a repaint request, note the flag in a local static variable,
   * then set up a graphics delay to wait until, hopefully, the resize, if
   * that's what caused it, is complete, and return.  This makes resizing the
   * window a lot smoother, since it prevents unnecessary region paints where
   * we are receiving consecutive Glk arrange or redraw events.
   */
  if (gms_graphics_repaint)
    {
      deferred_repaint = TRUE;
      gms_graphics_repaint = FALSE;
      ignore_counter = GMS_GRAPHICS_REPAINT_WAIT - 1;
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
  assert (ignore_counter >= 0);
  if (ignore_counter > 0)
    {
      ignore_counter--;
      return;
    }

  /* Calculate the picture size, and synchronize screen buffer pointers. */
  picture_size = gms_graphics_width * gms_graphics_height;
  off_screen = gms_graphics_off_screen;
  on_screen = gms_graphics_on_screen;

  /*
   * If we received a new picture, set up the local static variables for that
   * picture -- decide on gamma correction, convert the color palette, and
   * initialize the off_screen buffer to be the base picture.
   */
  if (gms_graphics_new_picture)
    {
      /* Initialize the off_screen buffer to be a copy of the base picture. */
      free (off_screen);
      off_screen = gms_malloc (picture_size * sizeof (*off_screen));
      memcpy (off_screen, gms_graphics_bitmap,
              picture_size * sizeof (*off_screen));

      /* Note the buffer for freeing on cleanup. */
      gms_graphics_off_screen = off_screen;

      /*
       * If the picture is animated, apply the first animation frames now.
       * This is important, since they form an intrinsic part of the first
       * displayed image (in type2 animation cases, perhaps _all_ of the
       * first displayed image).
       */
      if (gms_graphics_animated)
        {
          gms_graphics_animate (off_screen,
                                gms_graphics_width, gms_graphics_height);
        }

      /*
       * Select a suitable gamma for the picture, taking care to use the
       * off-screen buffer.
       */
      gms_graphics_current_gamma =
          gms_graphics_select_gamma (off_screen,
                                     gms_graphics_width,
                                     gms_graphics_height,
                                     gms_graphics_palette);

      /*
       * Pre-convert all the picture palette colors into their corresponding
       * Glk colors.
       */
      gms_graphics_convert_palette (gms_graphics_palette,
                                    gms_graphics_current_gamma, palette);

      /* Save the color count for possible queries later. */
      gms_graphics_count_colors (off_screen,
                                 gms_graphics_width, gms_graphics_height,
                                 &gms_graphics_color_count, NULL);
    }

  /*
   * For a new picture, or a repaint of a prior one, calculate new values for
   * the x and y offsets used to draw image points, and set the on-screen
   * buffer to an unused pixel value, in effect invalidating all on-screen
   * data.  Also, reset the saved image scan coordinates so that we scan for
   * unpainted pixels from top left starting at layer zero, and clear the
   * graphics window.
   */
  if (gms_graphics_new_picture || deferred_repaint)
    {
      /*
       * Calculate the x and y offset to center the picture in the graphics
       * window.
       */
      gms_graphics_position_picture (gms_graphics_window,
                                     gms_graphics_pixel,
                                     gms_graphics_width, gms_graphics_height,
                                     &x_offset, &y_offset);

      /*
       * Reset all on-screen pixels to an unused value, guaranteed not to
       * match any in a real picture.  This forces all pixels to be repainted
       * on a buffer/on-screen comparison.
       */
      free (on_screen);
      on_screen = gms_malloc (picture_size * sizeof (*on_screen));
      memset (on_screen, GMS_GRAPHICS_UNUSED_PIXEL,
              picture_size * sizeof (*on_screen));

      /* Note the buffer for freeing on cleanup. */
      gms_graphics_on_screen = on_screen;

      /*
       * Assign new layers to the current image.  This sorts colors by usage
       * and puts the most used colors in the lower layers.  It also hands us
       * a count of pixels in each layer, useful for knowing when to stop
       * scanning for layers in the rendering loop.
       */
#ifndef GARGLK
      gms_graphics_assign_layers (off_screen, on_screen,
                                  gms_graphics_width, gms_graphics_height,
                                  layers, layer_usage);
#endif

      /* Clear the graphics window. */
      gms_graphics_clear_and_border (gms_graphics_window,
                                     x_offset, y_offset,
                                     gms_graphics_pixel,
                                     gms_graphics_width, gms_graphics_height);

      /* Start a fresh picture rendering pass. */
      yield_counter = 0;
      saved_layer = 0;
      saved_x = 0;
      saved_y = 0;
      total_regions = 0;

      /* Clear the new picture and deferred repaint flags. */
      gms_graphics_new_picture = FALSE;
      deferred_repaint = FALSE;
    }

#ifndef GARGLK
  /*
   * Make a portion of an image pass, from lower to higher image layers,
   * scanning for invalidated pixels that are in the current image layer we
   * are painting.  Each invalidated pixel gives rise to a region paint,
   * which equates to one Glk rectangle fill.
   *
   * When the limit on regions is reached, save the current image pass layer
   * and coordinates, and yield control to the main game playing code by
   * returning.  On the next call, pick up where we left off.
   *
   * As an optimization, we can leave the loop on the first empty layer we
   * encounter.  Since layers are ordered by complexity and color usage, all
   * layers higher than the first unused one will also be empty, so we don't
   * need to scan them.
   */
  regions = 0;
  for (layer = saved_layer;
       layer < GMS_PALETTE_SIZE && layer_usage[layer] > 0; layer++)
    {
      long index_row;

      /*
       * As an optimization to avoid multiplications in the loop, maintain a
       * separate index row.
       */
      index_row = saved_y * gms_graphics_width;
      for (y = saved_y; y < gms_graphics_height; y++)
        {
          for (x = saved_x; x < gms_graphics_width; x++)
            {
              long index;

              /* Get the index for this pixel. */
              index = index_row + x;
              assert (index < picture_size * sizeof (*off_screen));

              /*
               * Ignore pixels not in the current layer, and pixels not
               * currently invalid (that is, ones whose on-screen represen-
               * tation matches the off-screen buffer).
               */
              if (layers[off_screen[index]] == layer
                  && on_screen[index] != off_screen[index])
                {
                  /*
                   * Rather than painting just one pixel, here we try to
                   * paint the maximal region we can for the layer of the
                   * given pixel.
                   */
                  gms_graphics_paint_region (gms_graphics_window,
                                             palette, layers,
                                             off_screen, on_screen,
                                             x, y, x_offset, y_offset,
                                             GMS_GRAPHICS_PIXEL,
                                             gms_graphics_width,
                                             gms_graphics_height);

                  /*
                   * Increment count of regions handled, and yield, by
                   * returning, if the limit on paint regions is reached.
                   * Before returning, save the current layer and scan
                   * coordinates, so we can pick up here on the next call.
                   */
                  regions++;
                  if (regions >= GMS_REPAINT_LIMIT)
                    {
                      yield_counter++;
                      saved_layer = layer;
                      saved_x = x;
                      saved_y = y;
                      total_regions += regions;
                      return;
                    }
                }
            }

          /* Reset the saved x coordinate on y increment. */
          saved_x = 0;

          /* Update the index row on change of y. */
          index_row += gms_graphics_width;
        }

      /* Reset the saved y coordinate on layer change. */
      saved_y = 0;
    }

  /*
   * If we reach this point, then we didn't get to the limit on regions
   * painted on this pass.  In that case, we've finished rendering the
   * image.
   */
  assert (regions < GMS_REPAINT_LIMIT);
  total_regions += regions;

#else
  gms_graphics_paint_everything (gms_graphics_window, palette, off_screen,
       x_offset, y_offset,
                                 gms_graphics_width, gms_graphics_height);

  /*
   * The whole picture is now on screen.  Keep the on-screen buffer in step,
   * as the region painter does: when an animation ends it becomes the final
   * frame, and left at the unused value it would repaint black.
   */
  memcpy (on_screen, off_screen, picture_size * sizeof (*on_screen));
#endif

  /*
   * If animated, and if animations are enabled, handle further animation
   * frames, if any.
   */
  if (gms_animation_enabled && gms_graphics_animated)
    {
      int more_animation;

      /*
       * Reset the off-screen buffer to a copy of the base picture.  This is
       * the correct state for applying animation frames.
       */
      memcpy (off_screen, gms_graphics_bitmap,
              picture_size * sizeof (*off_screen));

      /*
       * Apply any further animations.  If none, then stop the graphics
       * "thread" and return.  There's no more to be done until something
       * restarts us.
       */
      more_animation = gms_graphics_animate (off_screen,
                                             gms_graphics_width,
                                             gms_graphics_height);
      if (!more_animation)
        {
          /*
           * There's one extra wrinkle here.  The base picture we've just put
           * into the off-screen buffer isn't really complete (and for type2
           * animations, might be pure garbage), so if we happen to get a
           * repaint after an animation has ended, the off-screen data we'll
           * be painting could well look wrong.
           *
           * So... here we want to set the off-screen buffer to contain the
           * final animation frame.  Fortunately, we still have it in the
           * on-screen buffer.
           */
          memcpy (off_screen, on_screen, picture_size * sizeof (*off_screen));
          gms_graphics_stop ();
          return;
        }

      /*
       * Re-assign layers based on animation changes to the off-screen
       * buffer.
       */
#ifndef GARGLK
      gms_graphics_assign_layers (off_screen, on_screen,
                                  gms_graphics_width, gms_graphics_height,
                                  layers, layer_usage);
#endif

      /*
       * Set up an animation wait, adjusted here by the number of times we
       * had to yield while rendering, as we're now that late with animations,
       * and capped at zero, as we can't do anything to compensate for being
       * too late.  In practice, we're running too close to the edge to have
       * much of an effect here, but nevertheless...
       */
      ignore_counter = GMS_GRAPHICS_ANIMATION_WAIT - 1;
      if (yield_counter > ignore_counter)
        ignore_counter = 0;
      else
        ignore_counter -= yield_counter;

      /* Start a fresh picture rendering pass. */
      yield_counter = 0;
      saved_layer = 0;
      saved_x = 0;
      saved_y = 0;
      total_regions = 0;
    }
  else
    {
      /*
       * Not an animated picture, so just stop graphics, as again, there's
       * no more to be done until something restarts us.
       */
      gms_graphics_stop ();
    }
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
      if (gms_graphics_enabled && gms_graphics_are_displayed ())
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

    snprintf (gms_graphics_picture_name, sizeof (gms_graphics_picture_name),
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
  if (width == gms_graphics_width
      && height == gms_graphics_height
      && crc == current_crc
      && gms_graphics_enabled && gms_graphics_are_displayed ())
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
  gms_graphics_width = width;
  gms_graphics_height = height;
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
  if (gms_graphics_enabled)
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
static int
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
static int
gms_graphics_get_picture_details (int *width, int *height, int *is_animated)
{
  if (gms_graphics_picture_is_available ())
    {
      if (width)
        *width = gms_graphics_width;
      if (height)
        *height = gms_graphics_height;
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
static int
gms_graphics_get_rendering_details (const char **gamma, int *color_count,
                                    int *is_active)
{
  if (gms_graphics_enabled && gms_graphics_are_displayed ())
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
static int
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
static void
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


/*---------------------------------------------------------------------*/
/*  Glk port status line functions                                     */
/*---------------------------------------------------------------------*/

/*
 * The interpreter feeds us status line characters one at a time, with Tab
 * indicating right justify, and CR indicating the line is complete.  To get
 * this to fit with the Glk event and redraw model, here we'll buffer each
 * completed status line, so we have a stable string to output when needed.
 * It's also handy to have this buffer for Glk libraries that don't support
 * separate windows.
 */
enum { GMS_STATBUFFER_LENGTH = 1024 };
static char gms_status_buffer[GMS_STATBUFFER_LENGTH];
static int gms_status_length = 0;

/* Default width used for non-windowing Glk status lines. */
static const int GMS_DEFAULT_STATUS_WIDTH = 74;


/*
 * ms_statuschar()
 *
 * Receive one status character from the interpreter.  Characters are
 * buffered internally, and on CR, the buffer is copied to the main static
 * status buffer for use by the status line printing function.
 */
void
ms_statuschar (type8 c)
{
  static char buffer[GMS_STATBUFFER_LENGTH];
  static int length = 0;

  /*
   * If the status character is newline, transfer locally buffered data to
   * the common buffer, empty the local buffer; otherwise, if space permits,
   * buffer the character.
   */
  if (c == '\n')
    {
      memcpy (gms_status_buffer, buffer, length);
      gms_status_length = length;

      length = 0;
    }
  else
    {
      if (length < sizeof (buffer))
        buffer[length++] = c;
    }
}


/* The compass shares the status window; see the compass functions below. */
enum { GMS_COMPASS_ROWS = 3, GMS_COMPASS_WIDTH = 14 };
static int gms_compass_is_shown (void);
static void gms_compass_draw (glui32 width, glui32 height);
static void gms_hint_redraw (void);

/*
 * gms_status_update()
 *
 * Update the information in the status window with the current contents of
 * the completed status line buffer, or a default string if no completed
 * status line.
 */
static void
gms_status_update (void)
{
  glui32 width, height;
  assert (gms_status_window);

  glk_window_get_size (gms_status_window, &width, &height);
  if (height > 0)
    {
      glk_window_clear (gms_status_window);
      glk_window_move_cursor (gms_status_window, 0, 0);
      glk_set_window (gms_status_window);

#ifdef GARGLK
      glk_set_style(style_User1);
      for (glui32 row = 0; row < height; row++) {
        glk_window_move_cursor (gms_status_window, 0, row);
        for (glui32 index = 0; index < width; index++) {
          glk_put_char (' ');
        }
      }
      glk_window_move_cursor (gms_status_window, 1, 0);
#endif

      if (gms_status_length > 0)
        {
          int index;

          /*
           * Output each character from the status line buffer.  If the
           * character is Tab, position the cursor to eleven characters shy
           * of the status window right.
           */
          for (index = 0; index < gms_status_length; index++)
            {
              if (gms_status_buffer[index] == '\t')
                glk_window_move_cursor (gms_status_window, width - 11, 0);
              else
                glk_put_char (gms_status_buffer[index]);
            }
        }
      else
        {
          const char *game_name;

          /*
           * We have no status line to display, so print the game's name, or
           * a standard message if unable to identify the game.  Having no
           * status line is common with Magnetic Windows games, which don't,
           * in general, seem to use one.
           */
          game_name = gms_gameid_get_game_name ();
          glk_put_string (game_name ? (char *) game_name
                                    : "Glk Magnetic version 2.4.0");
        }

      gms_compass_draw (width, height);

      glk_set_window (gms_main_window);
    }
}


/*
 * gms_status_print()
 *
 * Print the current contents of the completed status line buffer out in the
 * main window, if it has changed since the last call.  This is for non-
 * windowing Glk libraries.
 */
static void
gms_status_print (void)
{
  static char buffer[GMS_STATBUFFER_LENGTH];
  static int length = 0;

  int index, column;

  /*
   * Do nothing if there is no status line to print, or if the status
   * line hasn't changed since last printed.
   */
  if (gms_status_length == 0
      || (gms_status_length == length
          && strncmp (buffer, gms_status_buffer, length)) == 0)
    return;

  /* Set fixed width font to try to preserve status line formatting. */
  glk_set_style (style_Preformatted);

  /* Bracket, and output the status line buffer. */
  glk_put_string ("[ ");
  column = 1;
  for (index = 0; index < gms_status_length; index++)
    {
      /*
       * If the character is Tab, position the cursor to eleven characters
       * shy of the right edge.  In the absence of the real window dimensions,
       * we'll select 74 characters, which gives us a 78 character status
       * line; pretty standard.
       */
      if (gms_status_buffer[index] == '\t')
        {
          while (column <= GMS_DEFAULT_STATUS_WIDTH - 11)
            {
              glk_put_char (' ');
              column++;
            }
        }
      else
        {
          glk_put_char (gms_status_buffer[index]);
          column++;
        }
    }

  while (column <= GMS_DEFAULT_STATUS_WIDTH)
    {
      glk_put_char (' ');
      column++;
    }
  glk_put_string (" ]\n");

  /* Save the details of the printed status buffer. */
  memcpy (buffer, gms_status_buffer, gms_status_length);
  length = gms_status_length;
}


/*
 * gms_status_notify()
 *
 * Front end function for updating status.  Either updates the status window
 * or prints the status line to the main window.
 */
static void
gms_status_notify (void)
{
  if (gms_status_window)
    gms_status_update ();
  else
    gms_status_print ();
}


/*
 * gms_status_redraw()
 *
 * Redraw the contents of any status window with the buffered status string.
 * This function should be called on the appropriate Glk window resize and
 * arrange events.
 */
static void
gms_status_redraw (void)
{
  if (gms_status_window)
    {
      winid_t parent;

      /*
       * Rearrange the status window, without changing its actual arrangement
       * in any way.  This is a hack to work round incorrect window repainting
       * in Xglk; it forces a complete repaint of affected windows on Glk
       * window resize and arrange events, and works in part because Xglk
       * doesn't check for actual arrangement changes in any way before
       * invalidating its windows.  The hack should be harmless to Glk
       * libraries other than Xglk, moreover, we're careful to activate it
       * only on resize and arrange events.
       */
      parent = glk_window_get_parent (gms_status_window);
      glk_window_set_arrangement (parent,
                                  winmethod_Above | winmethod_Fixed,
                                  gms_compass_is_shown ()
                                  ? GMS_COMPASS_ROWS : 1, NULL);

      gms_status_update ();
    }
}


/*---------------------------------------------------------------------*/
/*  Glk port compass and picture click functions                       */
/*---------------------------------------------------------------------*/

/*
 * The Magnetic Windows games tell the interpreter the exits of the room the
 * player is in, for the compass window of the original front end.  Here the
 * compass is three rows at the right of the status window:
 *
 *   NW N NE  U In
 *    W + E
 *   SW S SE  D Out
 *
 * Directions that lead nowhere show as dots, or for up, down, in and out,
 * not at all.  Where the Glk library has hyperlinks, the directions can be
 * clicked to go that way.
 *
 * Wonderland also lists the things in each picture and where they are; a
 * click on one examines it, where the library reports mouse clicks in
 * graphics windows.
 */
typedef struct {
  int direction;            /* MS_DIR_* */
  int row, column;          /* Position in the compass */
  const char *label;
  int dot_column;           /* Where the dot goes if no exit, -1 for none */
  const char *command;      /* What a click types */
} gms_compass_cell_t;

static const gms_compass_cell_t GMS_COMPASS_CELLS[] = {
  {MS_DIR_NW,   0,  0, "NW",   1, "northwest"},
  {MS_DIR_N,    0,  3, "N",    3, "north"},
  {MS_DIR_NE,   0,  5, "NE",   5, "northeast"},
  {MS_DIR_UP,   0,  9, "U",   -1, "up"},
  {MS_DIR_IN,   0, 11, "In",  -1, "in"},
  {MS_DIR_W,    1,  1, "W",    1, "west"},
  {MS_DIR_E,    1,  5, "E",    5, "east"},
  {MS_DIR_SW,   2,  0, "SW",   1, "southwest"},
  {MS_DIR_S,    2,  3, "S",    3, "south"},
  {MS_DIR_SE,   2,  5, "SE",   5, "southeast"},
  {MS_DIR_DOWN, 2,  9, "D",   -1, "down"},
  {MS_DIR_OUT,  2, 11, "Out", -1, "out"}
};
enum { GMS_COMPASS_CELL_COUNT
         = sizeof (GMS_COMPASS_CELLS) / sizeof (GMS_COMPASS_CELLS[0]) };

/* Whether the player wants the compass, and what the game last reported. */
static int gms_compass_enabled = TRUE,
           gms_compass_known = FALSE,
           gms_compass_exits[MS_DIR_COUNT];

/* The game's picture hotspots, from the loader; NULL if none. */
static type8 *gms_hotspots = NULL;
static type32 gms_hotspots_size = 0;


/*
 * gms_compass_is_shown()
 *
 * Return TRUE if the status window should have room for the compass: the
 * player has it on and the game has reported exits.
 */
static int
gms_compass_is_shown (void)
{
  return gms_compass_enabled && gms_compass_known && gms_status_window;
}


/*
 * gms_compass_links_possible()
 *
 * Return TRUE if the compass directions can be hyperlinks.
 */
static int
gms_compass_links_possible (void)
{
  return glk_gestalt (gestalt_Hyperlinks, 0)
         && glk_gestalt (gestalt_HyperlinkInput, wintype_TextGrid);
}


/*
 * gms_compass_arrange()
 *
 * Give the status window the height it needs with or without the compass.
 */
static void
gms_compass_arrange (void)
{
  glui32 width, height, wanted;

  if (!gms_status_window)
    return;

  wanted = gms_compass_is_shown () ? GMS_COMPASS_ROWS : 1;
  glk_window_get_size (gms_status_window, &width, &height);
  if (height != wanted)
    {
      glk_window_set_arrangement (glk_window_get_parent (gms_status_window),
                                  winmethod_Above | winmethod_Fixed,
                                  wanted, gms_status_window);
    }
}


/*
 * gms_compass_draw()
 *
 * Draw the compass at the right of the status window, which is the current
 * output stream and has the given size.  Does nothing if the compass is off
 * or the window is too small for it and the status text.
 */
static void
gms_compass_draw (glui32 width, glui32 height)
{
  int index, links;
  glui32 left;

  if (!gms_compass_is_shown ()
      || height < GMS_COMPASS_ROWS || width < 3 * GMS_COMPASS_WIDTH)
    return;

  left = width - GMS_COMPASS_WIDTH - 1;
  links = gms_compass_links_possible ();

  glk_window_move_cursor (gms_status_window, left + 3, 1);
  glk_put_char ('+');

  for (index = 0; index < GMS_COMPASS_CELL_COUNT; index++)
    {
      const gms_compass_cell_t *cell = GMS_COMPASS_CELLS + index;

      if (gms_compass_exits[cell->direction])
        {
          glk_window_move_cursor (gms_status_window,
                                  left + cell->column, cell->row);
          if (links)
            glk_set_hyperlink (cell->direction + 1);
          glk_put_string ((char *) cell->label);
          if (links)
            glk_set_hyperlink (0);
        }
      else if (cell->dot_column >= 0)
        {
          glk_window_move_cursor (gms_status_window,
                                  left + cell->dot_column, cell->row);
          glk_put_char ('.');
        }
    }
}


/*
 * The items window is a text buffer at the right of the main window that
 * lists what the player carries and wears and what is in the room, in place
 * of the two icon windows of Magnetic Windows.  The game gives the lists,
 * and with each thing the name of its icon.  Where the library can draw it,
 * the icon stands in the margin with the name beside it; both are a
 * hyperlink, where the library has them, that examines the thing.
 */
enum { GMS_ITEMS_WIDTH = 20, GMS_ITEMS_MAX = 64 };

static winid_t gms_items_window = NULL;
static int gms_items_enabled = FALSE;
static type16 gms_items_room = 0;

/*
 * The map tables and the icons of the items window, as the loader gave
 * them; see loaders.h.
 */
static type8 *gms_map = NULL;
static type32 gms_map_size = 0;

/* The width the items window was last given, in characters. */
static glui32 gms_items_width = 0;

/* What the items window shows, so that it is only redrawn on a change. */
static glui32 gms_items_shown = 0;

/*
 * The exits the game has reported for each room, for the map, which like
 * the original only draws an exit once the game has listed it: a bit for
 * each direction (MS_DIR_*), and GMS_MAP_EXITS_KNOWN once there has been a
 * report at all, and GMS_MAP_HAS_PICTURE if the report said that the room
 * has a picture (the byte after the exits).  This lives outside the game, so after a restore the
 * rooms visited before it have no report; the map then draws all of their
 * exits.
 */
#define GMS_MAP_EXITS_KNOWN 0x8000
#define GMS_MAP_HAS_PICTURE 0x4000
static type16 gms_map_exits[256];


/*
 * gms_items_possible()
 *
 * Return TRUE if the game is one that has item lists: a Magnetic Windows
 * game, which is also the only kind that reports exits.
 */
static int
gms_items_possible (void)
{
  return gms_compass_known && gms_main_window;
}


/*
 * gms_items_fit()
 *
 * Keep the items window to a third of the width it shares with the main
 * window, and to GMS_ITEMS_WIDTH characters when a third is more than that.
 * Called when the window opens and when the windows are rearranged.
 */
static void
gms_items_fit (void)
{
  glui32 main_width, items_width, width;

  if (!gms_items_window)
    return;

  glk_window_get_size (gms_main_window, &main_width, NULL);
  glk_window_get_size (gms_items_window, &items_width, NULL);
  width = (main_width + items_width) / 3;
  if (width > GMS_ITEMS_WIDTH)
    width = GMS_ITEMS_WIDTH;
  if (width < 1)
    width = 1;

  /*
   * The sizes read back are rounded, so a difference of one character is
   * left alone; otherwise the width could go back and forth.
   */
  if (width + 1 < gms_items_width || width > gms_items_width + 1)
    {
      gms_items_width = width;
      glk_window_set_arrangement (glk_window_get_parent (gms_items_window),
                                  winmethod_Right | winmethod_Fixed,
                                  width, gms_items_window);
    }
}


/*
 * gms_items_arrange()
 *
 * Open or close the items window to match the setting.
 */
static void
gms_items_arrange (void)
{
  if (gms_items_enabled && gms_items_possible ())
    {
      if (!gms_items_window)
        {
          glui32 width;

          glk_window_get_size (gms_main_window, &width, NULL);
          width /= 3;
          if (width > GMS_ITEMS_WIDTH)
            width = GMS_ITEMS_WIDTH;
          if (width < 1)
            width = 1;
          gms_items_width = width;
          gms_items_window = glk_window_open (gms_main_window,
                                              winmethod_Right
                                              | winmethod_Fixed,
                                              width,
                                              wintype_TextBuffer, 0);
          gms_items_shown = 0;
        }
    }
  else if (gms_items_window)
    {
      glk_window_close (gms_items_window, NULL);
      gms_items_window = NULL;
    }
}


#if defined (SPATTERLIGHT)

/*
 * The icons are 24 pixels square and one bit deep, which is small on a
 * modern display.  They are drawn at twice that size, from pictures of
 * four times the size so that they stay sharp on a display with two pixels
 * to the point.  Glk draws pictures from files, so each icon is written as
 * a BMP, the first time it is wanted, to the end of one temporary file that
 * is kept for the session.
 */
enum {
  GMS_ICON_ZOOM = 2, GMS_ICON_OVERSAMPLE = 2, GMS_ICON_CACHE = 512,
  GMS_ICON_MAX_SIDE = 64
};

static struct {
  char name[9];
  glui32 image, width, height;
} gms_icon_cache[GMS_ICON_CACHE];
static int gms_icon_count = 0;
static char gms_icon_path[1024];

extern glui32 gli_add_resource_from_path (glui32 usage, const char *path,
                                          glui32 offset, glui32 length);


/*
 * gms_icon_write()
 *
 * Add an icon to the temporary file as a one-bit BMP, black on white,
 * each pixel of it a square of scale pixels.  Returns the place and the
 * length of the BMP in the file, or FALSE.
 */
static int
gms_icon_write (const type8 *bits, glui32 width, glui32 height,
                glui32 row_bytes, glui32 scale,
                glui32 *offset, glui32 *length)
{
  static const type8 palette[8] = { 0xff, 0xff, 0xff, 0, 0, 0, 0, 0 };
  glui32 out_width = width * scale, out_height = height * scale;
  glui32 out_row = ((out_width + 31) / 32) * 4;
  glui32 image_size = out_row * out_height;
  glui32 file_size = 62 + image_size, x, y;
  type8 header[54], *row;
  long start;
  FILE *stream;

  if (!gms_icon_path[0])
    {
      const char *folder = getenv ("TMPDIR");
      int descriptor;

      if (!folder || !folder[0])
        folder = "/tmp";
      snprintf (gms_icon_path, sizeof (gms_icon_path),
                "%s%smagneticiconsXXXXXX.bmp", folder,
                folder[strlen (folder) - 1] == '/' ? "" : "/");
      descriptor = mkstemps (gms_icon_path, 4);
      if (descriptor < 0)
        {
          gms_icon_path[0] = '\0';
          return FALSE;
        }
      close (descriptor);
    }

  stream = fopen (gms_icon_path, "ab");
  if (!stream)
    return FALSE;
  fseek (stream, 0, SEEK_END);
  start = ftell (stream);
  row = calloc (1, out_row);
  if (start < 0 || !row)
    {
      free (row);
      fclose (stream);
      return FALSE;
    }

  memset (header, 0, sizeof (header));
  header[0] = 'B';
  header[1] = 'M';
  header[2] = file_size & 0xff;
  header[3] = (file_size >> 8) & 0xff;
  header[4] = (file_size >> 16) & 0xff;
  header[10] = 62;                      /* where the bitmap starts */
  header[14] = 40;                      /* size of the info header */
  header[18] = out_width & 0xff;
  header[19] = (out_width >> 8) & 0xff;
  header[22] = out_height & 0xff;
  header[23] = (out_height >> 8) & 0xff;
  header[26] = 1;                       /* planes */
  header[28] = 1;                       /* bits per pixel */
  header[34] = image_size & 0xff;
  header[35] = (image_size >> 8) & 0xff;
  header[36] = (image_size >> 16) & 0xff;
  header[46] = 2;                       /* colours */
  fwrite (header, 1, sizeof (header), stream);
  fwrite (palette, 1, sizeof (palette), stream);

  /* A BMP has its rows from the bottom up and the leftmost pixel on top. */
  for (y = out_height; y-- > 0;)
    {
      const type8 *source = bits + (y / scale) * row_bytes;

      memset (row, 0, out_row);
      for (x = 0; x < out_width; x++)
        {
          glui32 pixel = x / scale;

          if (source[pixel >> 3] & (1 << (pixel & 7)))
            row[x >> 3] |= 0x80 >> (x & 7);
        }
      fwrite (row, 1, out_row, stream);
    }
  free (row);

  if (fclose (stream) != 0)
    return FALSE;
  *offset = (glui32) start;
  *length = file_size;
  return TRUE;
}


/*
 * gms_item_icon()
 *
 * Return the Glk image of the icon of a thing and the size to draw it at,
 * or 0 if it has none or pictures are off.
 */
static glui32
gms_item_icon (type16 item, glui32 *width, glui32 *height)
{
  char name[9];
  const type8 *data;
  type32 size;
  glui32 bits_size, row_bytes, offset, length, image = 0;
  int index;

  if (!gms_graphics_enabled
      || !glk_gestalt (gestalt_DrawImage, wintype_TextBuffer)
      || !ms_item_icon (item, name, sizeof (name)))
    return 0;

  for (index = 0; index < gms_icon_count; index++)
    {
      if (strcmp (gms_icon_cache[index].name, name) == 0)
        {
          *width = gms_icon_cache[index].width;
          *height = gms_icon_cache[index].height;
          return gms_icon_cache[index].image;
        }
    }

  /*
   * An icon is a width, a height and a length, then rows of bits.  The
   * length is that of the rows in Wonderland and of the whole icon in the
   * Collection, so it is not used.
   */
  data = ms_map_table (gms_map, gms_map_size, name, &size);
  if (data && size >= 6)
    {
      *width = data[0] | (glui32) data[1] << 8;
      *height = data[2] | (glui32) data[3] << 8;
      row_bytes = (*width + 7) / 8;
      bits_size = row_bytes * *height;
      if (*width > 0 && *width <= GMS_ICON_MAX_SIDE
          && *height > 0 && *height <= GMS_ICON_MAX_SIDE
          && bits_size <= size - 6 && row_bytes * 8 >= *width
          && gms_icon_write (data + 6, *width, *height, row_bytes,
                             GMS_ICON_ZOOM * GMS_ICON_OVERSAMPLE,
                             &offset, &length))
        image = gli_add_resource_from_path (giblorb_ID_Pict, gms_icon_path,
                                            offset, length);
      *width *= GMS_ICON_ZOOM;
      *height *= GMS_ICON_ZOOM;
    }

  /* A failure is remembered too, so that it isn't tried again each turn. */
  if (gms_icon_count < GMS_ICON_CACHE)
    {
      strcpy (gms_icon_cache[gms_icon_count].name, name);
      gms_icon_cache[gms_icon_count].image = image;
      gms_icon_cache[gms_icon_count].width = *width;
      gms_icon_cache[gms_icon_count].height = *height;
      gms_icon_count++;
    }
  return image;
}

#endif


/*
 * gms_items_list()
 *
 * Print one list of the items window under a heading.  The list of things
 * worn is left out when it is empty: the game lists them with the things
 * carried, and the interpreter can't always tell them apart.
 */
static void
gms_items_list (const char *heading, type8 list)
{
  type16 items[GMS_ITEMS_MAX], count, index;
  int links = gms_compass_links_possible ();

  count = ms_items (list, items, GMS_ITEMS_MAX);
  if (count == 0 && list == MS_ITEMS_WORN)
    return;

  glk_set_style (style_Subheader);
  glk_put_string ((char *) heading);
  glk_set_style (style_Normal);
  glk_put_char ('\n');

  if (count == 0)
    glk_put_string ("nothing\n");
  for (index = 0; index < count; index++)
    {
      char name[64];
      int icon = FALSE;

      if (!ms_item_name (items[index], name, sizeof (name)))
        continue;

      if (links)
        glk_set_hyperlink (items[index]);
#if defined (SPATTERLIGHT)
      {
        glui32 image, width, height;

        /*
         * The icon has to be the first thing of its line, and the name
         * goes beside it; the next line starts below the icon.
         */
        image = gms_item_icon (items[index], &width, &height);
        icon = image
               && glk_image_draw_scaled (gms_items_window, image,
                                         imagealign_MarginLeft, 0,
                                         width, height);
      }
#endif
      glk_put_string (name);
      if (links)
        glk_set_hyperlink (0);
      glk_put_char ('\n');
      if (icon)
        glk_window_flow_break (gms_items_window);
    }
  glk_put_char ('\n');
}


/*
 * gms_items_signature()
 *
 * Return a number that changes when the lists of the items window do.
 */
static glui32
gms_items_signature (void)
{
  glui32 hash = 2166136261u;
  type8 list;

  for (list = 0; list < 3; list++)
    {
      type16 items[GMS_ITEMS_MAX], count, index;

      count = ms_items (list, items, GMS_ITEMS_MAX);
      hash = (hash ^ count ^ 0x100) * 16777619u;
      for (index = 0; index < count; index++)
        {
          char name[64];
          const char *letter;

          hash = (hash ^ items[index]) * 16777619u;
          if (!ms_item_name (items[index], name, sizeof (name)))
            continue;
          for (letter = name; *letter; letter++)
            hash = (hash ^ (unsigned char) *letter) * 16777619u;
        }
    }
  hash ^= gms_graphics_enabled ? 1 : 0;
  return hash ? hash : 1;
}


/*
 * gms_items_update()
 *
 * Redraw the items window, if it is open and what it lists has changed.
 */
static void
gms_items_update (void)
{
  glui32 signature;

  if (!gms_items_window)
    return;

  signature = gms_items_signature ();
  if (signature == gms_items_shown)
    return;
  gms_items_shown = signature;

  glk_set_window (gms_items_window);
  glk_window_clear (gms_items_window);

  gms_items_list ("Carrying", MS_ITEMS_CARRIED);
  gms_items_list ("Wearing", MS_ITEMS_WORN);
  gms_items_list ("Here", MS_ITEMS_ROOM);

  glk_set_window (gms_main_window);
}


/*
 * gms_click_item()
 *
 * Turn a click on a name in the items window into a command.  Return TRUE
 * if the command buffer, of the given size, was filled.
 */
static int
gms_click_item (glui32 link, char *command, size_t size)
{
  char name[64];

  if (link == 0 || link > 0xffff
      || !ms_item_name ((type16) link, name, sizeof (name)))
    return FALSE;

  snprintf (command, size, "examine %s", name);
  return TRUE;
}


/*
 * ms_itemschanged()
 *
 * The game reports that an item list changed.  Nothing to do: the items
 * window is redrawn before every input line.
 */
void
ms_itemschanged (type8 window)
{
  (void) window;
}


/*
 * ms_exits()
 *
 * The game reports the exits of the room the player is in.
 */
void
ms_exits (const type8 *exits, type8 count, type8 room)
{
  int index;

  memset (gms_compass_exits, 0, sizeof (gms_compass_exits));
  for (index = 0; index < count; index++)
    {
      /*
       * A direction that leads back to the room itself is one the game
       * answers with a message, such as every direction while falling down
       * Wonderland's well; it isn't a way out.
       */
      if (exits[2 * index] < MS_DIR_COUNT && exits[2 * index + 1] != room)
        gms_compass_exits[exits[2 * index]] = TRUE;
    }
  gms_compass_known = TRUE;
  gms_items_room = room;

  ms_mapexits (exits, count, room);

  /* The status window is redrawn before the next input. */
  gms_compass_arrange ();
}


/*
 * ms_mapexits()
 *
 * The game reports the exits of a room for the map: of the player's room
 * through ms_exits(), and of a room whose exits change while the player
 * stays, such as Wonderland's field when the rabbit goes into its hole.
 * The map is redrawn at the next input.
 */
void
ms_mapexits (const type8 *exits, type8 count, type8 room)
{
  int index;

  /*
   * For the map the exits to the sides add up over the visits, and up and
   * down are those of the latest report, as in the original.
   */
  gms_map_exits[room] &= 0xff;
  gms_map_exits[room] |= GMS_MAP_EXITS_KNOWN;
  if (exits[2 * count])
    gms_map_exits[room] |= GMS_MAP_HAS_PICTURE;
  for (index = 0; index < count; index++)
    {
      if (exits[2 * index] <= MS_DIR_DOWN)
        gms_map_exits[room] |= 1 << exits[2 * index];
    }
}


/*
 * The map is a graphics window at the right of the main window that draws
 * the map of a Magnetic Windows game from the game's own tables and room
 * tiles; see loaders.h for their layout.  It follows the original, as read
 * from the Atari ST program of Wonderland and the Amiga one of the
 * Collection: all levels share one sheet, and each level is a pane on it,
 * around its rooms and the names of its areas, put up in front of the
 * others when the player comes to it.  Which panes then stay up, how they
 * are stacked and what border each has is for the game's table of level
 * change actions to say: most games keep one level without a border under
 * the pane of another, and Fish! shows one world at a time.  It shows the rooms the player has been to, the exits
 * the game has reported for them, and the names of the areas reached so
 * far.  The outline of the current room blinks while the game waits for a
 * command.
 *
 * Glk can only fill rectangles, so the map is drawn into a surface of the
 * shared rasteriser (common_utils/rgbsurface.h), which also has the font
 * for the names, and the rows that changed are sent to the window.
 */
enum {
  GMS_MAP_TILE = 24, GMS_MAP_STEP = 36,
  GMS_MAP_PERCENT = 40, GMS_MAP_NOWHERE = 0xffff,
  GMS_MAP_ROOMS = 256, GMS_MAP_LEVELS = 255,

  /*
   * The tiles for a room with stairs up, both ways, and down: in
   * Wonderland, and in the games of the Collection.
   */
  GMS_MAP_TILE_UP = 2, GMS_MAP_TILE_BOTH = 5, GMS_MAP_TILE_DOWN = 6,
  GMS_MAP_WIDE_TILE_UP = 900, GMS_MAP_WIDE_TILE_DOWN = 901,
  GMS_MAP_WIDE_TILE_BOTH = 902,

  /* The level change actions. */
  GMS_MAP_ACTION_SHOW = 1, GMS_MAP_ACTION_SHOW_OTHERS = 2,
  GMS_MAP_ACTION_HIDE = 3, GMS_MAP_ACTION_HIDE_OTHERS = 4,
  GMS_MAP_ACTION_BORDER_FANCY = 5, GMS_MAP_ACTION_BORDER_THIN = 6,
  GMS_MAP_ACTION_BORDER_NONE = 7,
  GMS_MAP_ACTION_TO_FRONT = 8, GMS_MAP_ACTION_TO_BACK = 9,

  /* How far the fancy border of a pane reaches outside it. */
  GMS_MAP_BORDER_FANCY = 11
};
/*
 * The map is drawn in the colours of the main window's text, so that it is
 * light on dark where the text is; black on white if the library won't say.
 * The tiles of the rooms are black on white always; see gms_map_tile().
 * gms_map_update() sets them before each drawing.
 */
static glui32 gms_map_paper = 0x00ffffff,
              gms_map_ink = 0x00000000;

static winid_t gms_map_window = NULL;
static int gms_map_enabled = FALSE;

/*
 * The levels drawn, from the bottom up, for finding the room at a click:
 * the panes that are up.
 */
static int gms_map_layers[GMS_MAP_LEVELS + 1], gms_map_layer_count = 0;

/*
 * The panes: for each level whether its pane is up, and its border (one of
 * the GMS_MAP_ACTION_BORDER_* actions); the levels in the order their panes
 * are stacked, from the bottom up; and the level the player was on when the
 * level change actions last ran, -1 before the first time.
 */
static type8 gms_map_pane_shown[GMS_MAP_LEVELS],
             gms_map_pane_border[GMS_MAP_LEVELS],
             gms_map_pane_order[GMS_MAP_LEVELS];
static int gms_map_pane_level = -1;

/*
 * Where the sheet's origin falls in the window, in pixels, and the window's
 * size.  A point u of the sheet is at gms_map_x + u * gms_map_zoom /
 * GMS_MAP_TILE: gms_map_zoom is how many pixels wide a tile is drawn.  At
 * GMS_MAP_TILE the map is as the original draws it, and at twice that each
 * of its pixels is doubled.  Zoomed out the tiles are empty boxes; see
 * gms_map_tile().
 */
static int gms_map_x = 0, gms_map_y = 0,
           gms_map_width = 0, gms_map_height = 0;
static int gms_map_zoom = GMS_MAP_TILE;

/*
 * The view: while following, the player's room is kept in the middle (as
 * far as the sheet's edges allow); a pan stops that until the player goes
 * to another room.  The point of the sheet in the middle of the view, and
 * the room the view last followed.
 */
static int gms_map_follow = TRUE, gms_map_followed = 0;
static int gms_map_center_x = 0, gms_map_center_y = 0;

/*
 * The pan and zoom buttons, as Scarier's map has them (see
 * terps/scarier/map/map_layout.cpp, where these are drawn the same way): a
 * row at the bottom left of the window, over a strip of it the map is
 * kept out of.  There are no buttons, and no strip, where the library has no
 * mouse input for the window.
 */
enum {
  GMS_MAP_BTN_PAN_L, GMS_MAP_BTN_PAN_R, GMS_MAP_BTN_PAN_U, GMS_MAP_BTN_PAN_D,
  GMS_MAP_BTN_ZOOM_IN, GMS_MAP_BTN_ZOOM_OUT, GMS_MAP_BTN_COUNT,
  GMS_MAP_BTN_NONE = -1,

  GMS_MAP_BTN_SIZE = 14, GMS_MAP_BTN_PAD = 3, GMS_MAP_BTN_ALPHA = 230,
  GMS_MAP_CHROME_H = 20
};
static int gms_map_chrome_h = 0;

/* The top of the row of buttons, in the strip at the bottom. */
#define GMS_MAP_BTN_TOP \
  (gms_map_height - GMS_MAP_BTN_PAD - GMS_MAP_BTN_SIZE)
static unsigned int gms_map_chrome_enabled = 0;

/*
 * The surface being drawn, and the one the window shows.  The second has no
 * pixels when the window may have lost its contents.
 */
static rgbsurf_t gms_map_surface = { 0, 0, NULL },
                 gms_map_shown = { 0, 0, NULL };


/*
 * gms_map_possible()
 *
 * Return TRUE if the game has a map and the library can draw it.
 */
static int
gms_map_possible (void)
{
  type32 length;

  /* The buffer has the icons of the item windows too, in every game. */
  return ms_map_table (gms_map, gms_map_size, "maporg", &length)
         && gms_main_window && glk_gestalt (gestalt_Graphics, 0);
}


/*
 * gms_map_arrange()
 *
 * Open or close the map window to match the setting.
 */
static void
gms_map_arrange (void)
{
  if (gms_map_enabled && gms_map_possible ())
    {
      if (!gms_map_window)
        {
          gms_map_window = glk_window_open (gms_main_window,
                                            winmethod_Right
                                            | winmethod_Proportional,
                                            GMS_MAP_PERCENT,
                                            wintype_Graphics, 0);
          if (!gms_map_window)
            gms_map_enabled = FALSE;
        }
    }
  else if (gms_map_window)
    {
      glk_window_close (gms_map_window, NULL);
      gms_map_window = NULL;

      free (gms_map_surface.px);
      free (gms_map_shown.px);
      gms_map_surface.px = gms_map_shown.px = NULL;
    }
}


/*
 * gms_map_word()
 *
 * Read a little-endian word of a map table.
 */
static int
gms_map_word (const type8 *table)
{
  return table[0] | table[1] << 8;
}


/*
 * gms_map_scale()
 *
 * Return a length of the sheet in pixels at the zoom, rounded down.
 */
static int
gms_map_scale (int length)
{
  long scaled = (long) length * gms_map_zoom;

  /* Rounded down for negative lengths too, so that no pixel is drawn twice. */
  if (scaled < 0)
    return (int) -((-scaled + GMS_MAP_TILE - 1) / GMS_MAP_TILE);
  return (int) (scaled / GMS_MAP_TILE);
}


/*
 * gms_map_px()
 * gms_map_py()
 *
 * Return where a point of the sheet is in the window.
 */
static int
gms_map_px (int x)
{
  return gms_map_x + gms_map_scale (x);
}

static int
gms_map_py (int y)
{
  return gms_map_y + gms_map_scale (y);
}


/*
 * gms_map_fill()
 *
 * Fill a rectangle given in sheet coordinates.  Zoomed out, a rectangle
 * that is not empty still gets at least a pixel each way, so that lines
 * and the pixels of pictures do not vanish.
 */
static void
gms_map_fill (int x, int y, int width, int height, glui32 color)
{
  int x0 = gms_map_px (x), y0 = gms_map_py (y),
      x1 = gms_map_px (x + width), y1 = gms_map_py (y + height);

  if (width > 0 && x1 <= x0)
    x1 = x0 + 1;
  if (height > 0 && y1 <= y0)
    y1 = y0 + 1;
  rgbsurf_fill_rect (&gms_map_surface, x0, y0, x1, y1, color, 255);
}


/*
 * The size of the area name or picture last drawn, and whether the drawing
 * of names and pictures is only to measure them; see gms_map_areas().
 */
static int gms_map_area_width = 0, gms_map_area_height = 0,
           gms_map_measuring = FALSE;


/*
 * gms_map_text()
 *
 * Write a string of the given length with its top left at x, y of the
 * sheet, each letter as wide as its shape, on a patch of paper so that it
 * stays readable across a line.
 */
static void
gms_map_text (const char *text, size_t length, int x, int y)
{
  /* The names are placed for letters about 6 pixels wide. */
  const rgbsurf_font_t *font = &rgbsurf_font5x7;
  size_t index;
  int width = 0;

  /*
   * With no surface to draw on this only measures: gms_map_area_width and
   * gms_map_area_height are set to the size of the patch.
   */
  for (index = 0; index < length; index++)
    {
      int columns = rgbsurf_glyph_cols (font, (unsigned char) text[index]);

      width += (columns ? columns : font->w / 2) + 1;
    }
  gms_map_area_width = width;
  gms_map_area_height = font->h + 1;

  /* Zoomed out, letters would be a smudge: the map shows only the boxes. */
  if (gms_map_measuring || gms_map_zoom < GMS_MAP_TILE)
    return;
  gms_map_fill (x - 1, y - 1, width + 1, font->h + 2, gms_map_paper);

  /* Pixel by pixel, as rgbsurf_draw_glyph() does, but scaled with the map. */
  for (index = 0; index < length; index++)
    {
      unsigned char c = (unsigned char) text[index];
      int columns = rgbsurf_glyph_cols (font, c), row, column;

      for (row = 0; c >= 32 && c <= 126 && row < font->h; row++)
        {
          unsigned char bits = font->rows[(c - 32) * font->h + row];

          for (column = 0; column < font->w; column++)
            {
              if (bits & (1 << column))
                gms_map_fill (x + column, y + row, 1, 1, gms_map_ink);
            }
        }
      x += (columns ? columns : font->w / 2) + 1;
    }
}


/*
 * gms_map_line()
 *
 * Draw a line between two points of the sheet.  The map's lines are
 * horizontal, vertical or at 45 degrees.
 */
static void
gms_map_line (int x1, int y1, int x2, int y2)
{
  int dx = abs (x2 - x1), dy = abs (y2 - y1);
  int steps = dx > dy ? dx : dy, index;

  if (dy == 0)
    gms_map_fill (x1 < x2 ? x1 : x2, y1, dx + 1, 1, gms_map_ink);
  else if (dx == 0)
    gms_map_fill (x1, y1 < y2 ? y1 : y2, 1, dy + 1, gms_map_ink);
  else
    {
      for (index = 0; index <= steps; index++)
        {
          gms_map_fill (x1 + (x2 - x1) * index / steps,
                        y1 + (y2 - y1) * index / steps, 1, 1, gms_map_ink);
        }
    }
}


/*
 * gms_map_mark()
 *
 * Draw the mark of an exit that leaves the sheet, with its top left at x, y.
 * The pictures are those built into the original program, two bytes a row
 * with the leftmost pixel in the lowest bit: kind 1 is an arrow away to
 * the north-east, kind 2 a way south that goes on for ever (a stem with
 * bars that get shorter) and kind 4 an arrow to the right.  The first two
 * are in the program in the other order.
 */
static void
gms_map_mark (int kind, int x, int y)
{
  static const type8 forever[] = {
    0x40, 0x00, 0x40, 0x00, 0x40, 0x00, 0x40, 0x00, 0x40, 0x00, 0xfe, 0x0f,
    0xfc, 0x07, 0xf8, 0x03, 0xfe, 0x0f, 0xe0, 0x00, 0xfc, 0x07, 0x40, 0x00,
    0xf8, 0x03, 0x40, 0x00, 0xf0, 0x01, 0x40, 0x00, 0xe0, 0x00, 0x40, 0x00,
    0x00, 0x00
  };
  static const type8 away[] = {
    0x00, 0x00, 0x02, 0x00, 0x0c, 0x00, 0x4c, 0x00, 0x30, 0x02, 0x30, 0x09,
    0xc8, 0x04, 0xc0, 0x7f, 0xa0, 0x3f, 0x90, 0x1f, 0xc0, 0x0f, 0xa0, 0x0f,
    0x80, 0x13, 0x80, 0x09, 0x80, 0x04, 0x00, 0x02, 0x00, 0x01, 0x80, 0x00,
    0x40, 0x00, 0x20, 0x00, 0x10, 0x00, 0x08, 0x00, 0x04, 0x00
  };
  static const type8 right[] = {
    0x00, 0x03, 0x00, 0x06, 0xff, 0x0f, 0x00, 0x06, 0x00, 0x03
  };
  const type8 *bits;
  int width, height, row, column;

  switch (kind)
    {
    case 1: bits = away; width = 15; height = 23; break;
    case 2: bits = forever; width = 12; height = 19; break;
    case 4: bits = right; width = 12; height = 5; break;
    default: return;
    }

  for (row = 0; row < height; row++)
    {
      int line = bits[2 * row] | bits[2 * row + 1] << 8;

      for (column = 0; column < width; column++)
        {
          int start = column;

          while (column < width && (line >> column & 1))
            column++;
          if (column > start)
            gms_map_fill (x + start, y + row, column - start, 1, gms_map_ink);
        }
    }
}


/*
 * gms_map_bitmap()
 *
 * Draw a picture of the map's resources, a room's tile or any other, with
 * its top left at x, y of the sheet: each set bit in the given colour.
 * Return FALSE if there is no such picture.
 */
static int
gms_map_bitmap (const char *name, int x, int y, glui32 color)
{
  const type8 *data;
  type32 length;
  int width, height, stride, row, column;

  data = ms_map_table (gms_map, gms_map_size, name, &length);
  if (!data || length < 6)
    return FALSE;
  width = gms_map_word (data);
  height = gms_map_word (data + 2);
  stride = (width + 7) / 8;
  if (width == 0 || height == 0 || width > 1024 || height > 1024
      || (type32) stride * height > length - 6)
    return FALSE;
  gms_map_area_width = width;
  gms_map_area_height = height;

  /* Zoomed out, the pictures can't be made smaller and stay readable. */
  if (gms_map_measuring || gms_map_zoom < GMS_MAP_TILE)
    return TRUE;

  /* Each run of set bits in each row. */
  for (row = 0; row < height; row++)
    {
      const type8 *bits = data + 6 + stride * row;

      for (column = 0; column < width; column++)
        {
          int start = column;

          while (column < width && (bits[column >> 3] >> (column & 7) & 1))
            column++;
          if (column > start)
            gms_map_fill (x + start, y + row, column - start, 1, color);
        }
    }
  return TRUE;
}


/*
 * gms_map_exit()
 *
 * Draw the given record, counted from 0, of the table of exits.  A record
 * is a line through some points, a mark built into the program, a picture
 * among the resources, or nothing at all, as record 0 is.
 */
static void
gms_map_exit (const type8 *exits, type32 length, int number)
{
  type32 pos = 0;

  while (length >= 2 && pos <= length - 2)
    {
      int kind = gms_map_word (exits + pos);
      type32 points = 0, size, index;

      if (kind == 0xffff)
        return;
      switch (kind)
        {
        case 0:
          if (length - pos < 6)
            return;
          points = (type32) gms_map_word (exits + pos + 4) + 1;
          size = 6 + 4 * points;
          break;
        case 3: size = 2; break;
        case 5: size = 10; break;
        default: size = 8; break;
        }
      if (size > length - pos)
        return;

      if (number-- == 0)
        {
          const type8 *point = exits + pos + 6;
          char name[16];

          switch (kind)
            {
            case 0:
              for (index = 0; index + 1 < points; index++, point += 4)
                {
                  gms_map_line ((short) gms_map_word (point),
                                (short) gms_map_word (point + 2),
                                (short) gms_map_word (point + 4),
                                (short) gms_map_word (point + 6));
                }
              break;
            case 3:
              break;
            case 5:
              snprintf (name, sizeof (name), "map%d",
                        gms_map_word (exits + pos + 4));
              gms_map_bitmap (name, (short) gms_map_word (exits + pos + 6),
                              (short) gms_map_word (exits + pos + 8),
                              gms_map_ink);
              break;
            default:
              gms_map_mark (kind, (short) gms_map_word (exits + pos + 4),
                            (short) gms_map_word (exits + pos + 6));
              break;
            }
          return;
        }

      pos += size;
    }
}


/*
 * gms_map_tile()
 *
 * Draw the tile of a room with its top left at x, y of the sheet.  A room
 * without a tile gets an empty box.  The outline of a tile is its outermost
 * pixels; for the room the player is in, it is left out while the blink is
 * in its off half.
 */
static void
gms_map_tile (int tile, int x, int y, int here)
{
  /*
   * The tiles are little pictures made to be black on white, and hard to
   * read the other way round, so they keep those colours whatever the
   * colours of the rest of the map.
   */
  const glui32 paper = 0x00ffffff, ink = 0x00000000;
  const type8 *data = NULL;
  type32 length;
  char name[16];
  int dark;

  /*
   * The tile in pixels.  The outlines are a pixel wide zoomed out, so they
   * are drawn in pixels: at the full size that is a pixel of the sheet, and
   * zoomed in as wide as a pixel of the sheet is.
   */
  int left = gms_map_px (x), top = gms_map_py (y),
      right = gms_map_px (x + GMS_MAP_TILE),
      bottom = gms_map_py (y + GMS_MAP_TILE),
      line = gms_map_zoom > GMS_MAP_TILE ? gms_map_zoom / GMS_MAP_TILE : 1;
  const rgbsurf_t *surface = &gms_map_surface;

  /*
   * On a dark map the black outline of a tile can't be seen, and neither
   * could its blinking.  There the room the player is in gets a frame in
   * the colour of the text around its tile, which blinks instead, and the
   * tile is left as it is.
   */
  dark = (gms_map_paper >> 16 & 0xff) * 3 + (gms_map_paper >> 8 & 0xff) * 6
         + (gms_map_paper & 0xff) < 1275;
  if (here && dark)
    {
      if (gms_map_blink_on)
        rgbsurf_fill_rect (surface, left - line, top - line, right + line,
                           bottom + line, gms_map_ink, 255);
      here = FALSE;
    }

  if (left >= gms_map_width || right <= 0
      || top >= gms_map_height || bottom <= 0)
    return;

  /*
   * The pictures can't be made smaller and stay readable, so zoomed out a
   * room is an empty box, as one without a tile is.
   */
  snprintf (name, sizeof (name), "map%d", tile);
  if (gms_map_zoom >= GMS_MAP_TILE)
    data = ms_map_table (gms_map, gms_map_size, name, &length);
  if (!data || length < 6 + 3 * GMS_MAP_TILE
      || gms_map_word (data) != GMS_MAP_TILE
      || gms_map_word (data + 2) != GMS_MAP_TILE)
    {
      rgbsurf_fill_rect (surface, left, top, right, bottom,
                         here && !gms_map_blink_on ? paper : ink, 255);
      rgbsurf_fill_rect (surface, left + line, top + line, right - line,
                         bottom - line, paper, 255);
      return;
    }

  rgbsurf_fill_rect (surface, left, top, right, bottom, paper, 255);
  gms_map_bitmap (name, x, y, ink);

  if (here && !gms_map_blink_on)
    {
      rgbsurf_fill_rect (surface, left, top, right, top + line, paper, 255);
      rgbsurf_fill_rect (surface, left, bottom - line, right, bottom, paper,
                         255);
      rgbsurf_fill_rect (surface, left, top, left + line, bottom, paper, 255);
      rgbsurf_fill_rect (surface, right - line, top, right, bottom, paper,
                         255);
    }
}


/*
 * gms_map_areas()
 *
 * Write the names of the areas of the given level that the player has
 * reached: those with a visited room among the rooms listed for them.  A
 * name that begins with the byte 1 is that of a picture to draw there
 * instead, which is how the Collection furnishes its maps.
 *
 * If bounds is not NULL nothing is drawn: it is four numbers, the left, top,
 * right and bottom of a rectangle, which is widened to hold the names and
 * pictures of the level, all of them if all is TRUE or else the reached ones.
 */
static void
gms_map_areas (const type8 *levels, int rooms, int room, int level,
               int *bounds, int all)
{
  const type8 *names, *lists, *places;
  type32 names_length, lists_length, places_length, pos = 0;

  names = ms_map_table (gms_map, gms_map_size, "mapcdt", &names_length);
  lists = ms_map_table (gms_map, gms_map_size, "mapcdr", &lists_length);
  places = ms_map_table (gms_map, gms_map_size, "mapcdo", &places_length);
  if (!names || !lists || !places)
    return;

  /* Each list is the area's number, its rooms, and -1. */
  while (lists_length - pos >= 4 && lists_length >= 4)
    {
      int area = gms_map_word (lists + pos), reached = FALSE, index;
      type32 start = 0, end;

      if (area == 0xffff)
        break;
      for (pos += 2; lists_length - pos >= 2; pos += 2)
        {
          int listed = gms_map_word (lists + pos);

          if (listed == 0xffff)
            break;
          if (listed >= 1 && listed <= rooms && levels[listed - 1] == level
              && (all || listed == room || ms_room_visited (listed)))
            reached = TRUE;
        }
      pos += 2;
      if (!reached || (type32) area * 4 + 4 > places_length)
        continue;

      /* Find the area's name among the NUL separated ones. */
      for (index = 0; index < area && start < names_length; start++)
        {
          if (names[start] == 0)
            index++;
        }
      for (end = start; end < names_length && names[end]; end++)
        ;
      if (end > start)
        {
          int x = gms_map_word (places + 4 * area),
              y = gms_map_word (places + 4 * area + 2);

          gms_map_measuring = bounds != NULL;
          gms_map_area_width = gms_map_area_height = 0;
          if (names[start] == 1)
            {
              char name[16];

              snprintf (name, sizeof (name), "%.*s",
                        (int) (end - start - 1 < 8 ? end - start - 1 : 8),
                        (const char *) names + start + 1);
              gms_map_bitmap (name, x, y, gms_map_ink);
            }
          else
            gms_map_text ((const char *) names + start, end - start, x, y);
          gms_map_measuring = FALSE;

          if (bounds && gms_map_area_width > 0)
            {
              if (x < bounds[0])
                bounds[0] = x;
              if (y < bounds[1])
                bounds[1] = y;
              if (x + gms_map_area_width > bounds[2])
                bounds[2] = x + gms_map_area_width;
              if (y + gms_map_area_height > bounds[3])
                bounds[3] = y + gms_map_area_height;
            }
        }
    }
}


/*
 * gms_map_extent()
 *
 * Find the rectangle around the rooms of a level, or of all levels if level
 * is -1, with a tile's width of margin, as the original sizes its panes.
 * Returns FALSE if there are no such rooms.
 */
static int
gms_map_extent (const type8 *origins, const type8 *levels, int rooms,
                int level, int *left, int *top, int *right, int *bottom)
{
  int index, found = FALSE;

  for (index = 1; index <= rooms; index++)
    {
      int x = gms_map_word (origins + 4 * (index - 1)),
          y = gms_map_word (origins + 4 * (index - 1) + 2);

      if ((level != -1 && levels[index - 1] != level)
          || levels[index - 1] >= GMS_MAP_LEVELS
          || x == GMS_MAP_NOWHERE || y == GMS_MAP_NOWHERE)
        continue;
      if (!found || x - GMS_MAP_TILE < *left)
        *left = x - GMS_MAP_TILE;
      if (!found || y - GMS_MAP_TILE < *top)
        *top = y - GMS_MAP_TILE;
      if (!found || x + 2 * GMS_MAP_TILE > *right)
        *right = x + 2 * GMS_MAP_TILE;
      if (!found || y + 2 * GMS_MAP_TILE > *bottom)
        *bottom = y + 2 * GMS_MAP_TILE;
      found = TRUE;
    }
  return found;
}


/*
 * gms_map_pane_extent()
 *
 * Find the rectangle of the pane of a level: that around its rooms and the
 * names and pictures of its areas, with a tile's width of margin.  Returns
 * FALSE if the level has no rooms.
 */
static int
gms_map_pane_extent (const type8 *origins, const type8 *levels, int rooms,
                     int level, int *left, int *top, int *right, int *bottom)
{
  int bounds[4];

  if (!gms_map_extent (origins, levels, rooms, level,
                       left, top, right, bottom))
    return FALSE;

  bounds[0] = *left + GMS_MAP_TILE;
  bounds[1] = *top + GMS_MAP_TILE;
  bounds[2] = *right - GMS_MAP_TILE;
  bounds[3] = *bottom - GMS_MAP_TILE;
  gms_map_areas (levels, rooms, 0, level, bounds, TRUE);
  *left = bounds[0] - GMS_MAP_TILE;
  *top = bounds[1] - GMS_MAP_TILE;
  *right = bounds[2] + GMS_MAP_TILE;
  *bottom = bounds[3] + GMS_MAP_TILE;
  return TRUE;
}


/*
 * gms_map_pane_exists()
 *
 * The original makes the pane of a level when the player first comes to
 * the level, and the actions only reach panes that have been made.  Return
 * TRUE if the level has one: if the player is on it or has been.
 */
static int
gms_map_pane_exists (const type8 *levels, int rooms, int room, int level)
{
  int index;

  for (index = 1; index <= rooms; index++)
    {
      if (levels[index - 1] == level
          && (index == room || ms_room_visited (index)))
        return TRUE;
    }
  return FALSE;
}


/*
 * gms_map_pane_restack()
 *
 * Move the pane of a level to the front of the others, or behind them.
 */
static void
gms_map_pane_restack (int level, int front)
{
  int from, to;

  for (from = 0; from < GMS_MAP_LEVELS; from++)
    {
      if (gms_map_pane_order[from] == level)
        break;
    }
  if (from == GMS_MAP_LEVELS)
    return;

  to = front ? GMS_MAP_LEVELS - 1 : 0;
  for (; from < to; from++)
    gms_map_pane_order[from] = gms_map_pane_order[from + 1];
  for (; from > to; from--)
    gms_map_pane_order[from] = gms_map_pane_order[from - 1];
  gms_map_pane_order[to] = level;
}


/*
 * gms_map_level_actions()
 *
 * Run the level change actions of a level on the panes, as the original
 * does on its windows when the player comes to the level.  The table has a
 * list for each level, of pairs of an action and a level, ending with 0xff.
 * If borders is TRUE only the actions that set a border are run.
 */
static void
gms_map_level_actions (const type8 *levels, int rooms, int room, int level,
                       int borders)
{
  const type8 *actions;
  type32 length, pos = 0;
  int index;

  actions = ms_map_table (gms_map, gms_map_size, "maplca", &length);
  if (!actions)
    length = 0;
  for (index = level; index > 0 && pos < length; pos++)
    {
      if (actions[pos] == 0xff)
        index--;
    }
  for (; length - pos >= 2 && pos < length && actions[pos] != 0xff; pos += 2)
    {
      int action = actions[pos], target = actions[pos + 1];

      if (target >= GMS_MAP_LEVELS
          || (borders && (action < GMS_MAP_ACTION_BORDER_FANCY
                          || action > GMS_MAP_ACTION_BORDER_NONE)))
        continue;
      switch (action)
        {
        case GMS_MAP_ACTION_SHOW:
        case GMS_MAP_ACTION_HIDE:
          gms_map_pane_shown[target] = action == GMS_MAP_ACTION_SHOW;
          break;
        case GMS_MAP_ACTION_SHOW_OTHERS:
        case GMS_MAP_ACTION_HIDE_OTHERS:
          for (index = 0; index < GMS_MAP_LEVELS; index++)
            {
              if (index != target)
                gms_map_pane_shown[index] = action == GMS_MAP_ACTION_SHOW_OTHERS;
            }
          break;
        case GMS_MAP_ACTION_BORDER_FANCY:
        case GMS_MAP_ACTION_BORDER_THIN:
        case GMS_MAP_ACTION_BORDER_NONE:
          if (gms_map_pane_exists (levels, rooms, room, target))
            gms_map_pane_border[target] = action;
          break;
        case GMS_MAP_ACTION_TO_FRONT:
        case GMS_MAP_ACTION_TO_BACK:
          gms_map_pane_restack (target, action == GMS_MAP_ACTION_TO_FRONT);
          break;
        }
    }
}


/*
 * gms_map_enter_level()
 *
 * The player has come to a level: run its level change actions and then
 * put its own pane up, in front.
 */
static void
gms_map_enter_level (const type8 *levels, int rooms, int room, int level)
{
  int index;

  if (gms_map_pane_level == -1)
    {
      /*
       * A pane is up, and has the thin border, until an action says
       * otherwise.  The levels the player has been on, as after a restore,
       * get the borders that coming to them would have set.
       */
      for (index = 0; index < GMS_MAP_LEVELS; index++)
        {
          gms_map_pane_shown[index] = TRUE;
          gms_map_pane_border[index] = GMS_MAP_ACTION_BORDER_THIN;
          gms_map_pane_order[index] = index;
        }
      for (index = 0; index < GMS_MAP_LEVELS; index++)
        {
          if (index != level
              && gms_map_pane_exists (levels, rooms, room, index))
            gms_map_level_actions (levels, rooms, room, index, TRUE);
        }
    }
  gms_map_pane_level = level;

  gms_map_level_actions (levels, rooms, room, level, FALSE);
  gms_map_pane_shown[level] = TRUE;
  gms_map_pane_restack (level, TRUE);
}


/*
 * gms_map_frame()
 *
 * Draw a frame one pixel thick, out pixels outside the given rectangle of
 * the sheet, right and bottom not included.
 */
static void
gms_map_frame (int left, int top, int right, int bottom, int out)
{
  left -= out;
  top -= out;
  right += out;
  bottom += out;
  gms_map_fill (left, top, right - left, 1, gms_map_ink);
  gms_map_fill (left, bottom - 1, right - left, 1, gms_map_ink);
  gms_map_fill (left, top, 1, bottom - top, gms_map_ink);
  gms_map_fill (right - 1, top, 1, bottom - top, gms_map_ink);
}


/*
 * gms_map_border()
 *
 * Draw the border of a pane around the given rectangle.  The fancy one is
 * a band of paper with five frames in it, closer together towards the
 * pane; the thin one a line with a shadow to the right and below.
 */
static void
gms_map_border (int border, int left, int top, int right, int bottom)
{
  static const int frames[] = { 11, 7, 4, 2, 1 };
  size_t index;

  if (border == GMS_MAP_ACTION_BORDER_FANCY)
    {
      gms_map_fill (left - GMS_MAP_BORDER_FANCY, top - GMS_MAP_BORDER_FANCY,
                    right - left + 2 * GMS_MAP_BORDER_FANCY,
                    bottom - top + 2 * GMS_MAP_BORDER_FANCY, gms_map_paper);
      for (index = 0; index < sizeof (frames) / sizeof (frames[0]); index++)
        gms_map_frame (left, top, right, bottom, frames[index]);
    }
  else if (border == GMS_MAP_ACTION_BORDER_THIN)
    {
      gms_map_fill (right + 1, top + 1, 2, bottom - top + 2, gms_map_ink);
      gms_map_fill (left + 1, bottom + 1, right - left + 2, 2, gms_map_ink);
      gms_map_frame (left, top, right, bottom, 1);
    }
}


/*
 * gms_map_token()
 *
 * Return the number of the tile of a room.  The table has a byte for each
 * room in Wonderland and a word in the Collection; wide says which.
 */
static int
gms_map_token (const type8 *tiles, int wide, int room)
{
  return wide ? gms_map_word (tiles + 2 * (room - 1)) : tiles[room - 1];
}


/*
 * gms_map_stairs()
 *
 * Return the tile for a room.  A room the game reports a way up or down
 * for is drawn with a tile of stairs in place of its own, unless it is one
 * of those listed as having the stairs in their own tile.
 */
static int
gms_map_stairs (int room, int tile, int wide)
{
  const type8 *drawn;
  type32 length, index;
  int up = gms_map_exits[room] >> MS_DIR_UP & 1,
      down = gms_map_exits[room] >> MS_DIR_DOWN & 1;

  if (!up && !down)
    return tile;

  drawn = ms_map_table (gms_map, gms_map_size, "mapsir", &length);
  for (index = 0; drawn && index < length && drawn[index] != 0xff; index++)
    {
      if (drawn[index] == room)
        return tile;
    }
  if (wide)
    return up && down ? GMS_MAP_WIDE_TILE_BOTH
                      : up ? GMS_MAP_WIDE_TILE_UP : GMS_MAP_WIDE_TILE_DOWN;
  return up && down ? GMS_MAP_TILE_BOTH
                    : up ? GMS_MAP_TILE_UP : GMS_MAP_TILE_DOWN;
}


/*
 * gms_map_layer()
 *
 * Draw the visited rooms of a level, the exits reported for them and the
 * names of its areas, on a pane: a blank sheet of its own over what is
 * there, with its border.  wide is as for gms_map_token().
 */
static void
gms_map_layer (int level, int room, int rooms, int wide)
{
  const type8 *origins, *levels, *tiles, *directions, *exits;
  type32 length, directions_length, exits_length;
  int index, left = 0, top = 0, right = 0, bottom = 0;

  origins = ms_map_table (gms_map, gms_map_size, "maporg", &length);
  levels = ms_map_table (gms_map, gms_map_size, "maplev", &length);
  tiles = ms_map_table (gms_map, gms_map_size, "maptok", &length);
  directions = ms_map_table (gms_map, gms_map_size, "mapdat",
                             &directions_length);
  exits = ms_map_table (gms_map, gms_map_size, "mapexi", &exits_length);

  if (gms_map_pane_extent (origins, levels, rooms, level,
                              &left, &top, &right, &bottom))
    {
      gms_map_border (gms_map_pane_border[level], left, top, right, bottom);
      gms_map_fill (left, top, right - left, bottom - top, gms_map_paper);
    }

  for (index = 1; index <= rooms; index++)
    {
      int x = gms_map_word (origins + 4 * (index - 1)),
          y = gms_map_word (origins + 4 * (index - 1) + 2), direction;
      int seen = gms_map_exits[index];

      if (levels[index - 1] != level
          || x == GMS_MAP_NOWHERE || y == GMS_MAP_NOWHERE
          || !(index == room || ms_room_visited (index)))
        continue;

      gms_map_tile (gms_map_stairs (index,
                                    gms_map_token (tiles, wide, index),
                                    wide),
                    x, y, index == room);

      if (!directions || !exits
          || (type32) index * 8 > directions_length)
        continue;
      for (direction = 0; direction < 8; direction++)
        {
          int number = directions[8 * (index - 1) + direction];

          if (number
              && (!(seen & GMS_MAP_EXITS_KNOWN) || (seen >> direction & 1)))
            gms_map_exit (exits, exits_length, number);
        }
    }

  gms_map_areas (levels, rooms, room, level, NULL, FALSE);
}


/*
 * gms_map_shown_extent()
 *
 * Find the rectangle around what the panes that are up show: the rooms the
 * player has seen, with a tile's width of margin for the exits drawn out of
 * them, and the names of the areas reached; and the border of a pane where
 * they come near it.  The rest of a pane, where the rooms not yet seen
 * are, is blank.  This, not the whole sheet, is what the view can be moved
 * over.  Returns FALSE if nothing is shown.
 */
static int
gms_map_shown_extent (const type8 *origins, const type8 *levels, int rooms,
                      int room, int *left, int *top, int *right, int *bottom)
{
  int index, pane, found = FALSE;

  for (pane = 0; pane < GMS_MAP_LEVELS; pane++)
    {
      int bounds[4], edges[4], have = FALSE;

      if (!gms_map_pane_shown[pane]
          || !gms_map_pane_exists (levels, rooms, room, pane))
        continue;

      for (index = 1; index <= rooms; index++)
        {
          int x = gms_map_word (origins + 4 * (index - 1)),
              y = gms_map_word (origins + 4 * (index - 1) + 2);

          if (levels[index - 1] != pane
              || x == GMS_MAP_NOWHERE || y == GMS_MAP_NOWHERE
              || !(index == room || ms_room_visited (index)))
            continue;
          if (!have || x - GMS_MAP_TILE < bounds[0])
            bounds[0] = x - GMS_MAP_TILE;
          if (!have || y - GMS_MAP_TILE < bounds[1])
            bounds[1] = y - GMS_MAP_TILE;
          if (!have || x + 2 * GMS_MAP_TILE > bounds[2])
            bounds[2] = x + 2 * GMS_MAP_TILE;
          if (!have || y + 2 * GMS_MAP_TILE > bounds[3])
            bounds[3] = y + 2 * GMS_MAP_TILE;
          have = TRUE;
        }
      if (!have)
        continue;
      gms_map_areas (levels, rooms, room, pane, bounds, FALSE);

      /*
       * A border is in the view only where what is shown comes near it:
       * the margin added for it is cut back to the pane and its border.
       */
      if ((gms_map_pane_border[pane] == GMS_MAP_ACTION_BORDER_FANCY
           || gms_map_pane_border[pane] == GMS_MAP_ACTION_BORDER_THIN)
          && gms_map_pane_extent (origins, levels, rooms, pane, &edges[0],
                                  &edges[1], &edges[2], &edges[3]))
        {
          int margin = gms_map_pane_border[pane]
                       == GMS_MAP_ACTION_BORDER_FANCY
                       ? GMS_MAP_BORDER_FANCY : 3;

          for (index = 0; index < 4; index++)
            {
              int out = index < 2 ? -margin : margin;

              bounds[index] += out;
              edges[index] += out;
              if (index < 2 ? bounds[index] < edges[index]
                            : bounds[index] > edges[index])
                bounds[index] = edges[index];
            }
        }

      if (!found || bounds[0] < *left)
        *left = bounds[0];
      if (!found || bounds[1] < *top)
        *top = bounds[1];
      if (!found || bounds[2] > *right)
        *right = bounds[2];
      if (!found || bounds[3] > *bottom)
        *bottom = bounds[3];
      found = TRUE;
    }
  return found;
}


/*
 * gms_map_frame_axis()
 *
 * Place the sheet along one axis of the view, which is size pixels long,
 * and return where the sheet's origin falls in it.  lo and hi are the ends
 * of the sheet.  A sheet that fits is centered; one that does not has the
 * point center in the middle, as far as its ends allow, and the pan button
 * back or forward is enabled if the sheet goes on that way.  center is
 * moved to where the ends stopped it, so that a pan does not pile up past
 * an end.
 */
static int
gms_map_frame_axis (int lo, int hi, int size, int *center, int back, int fwd)
{
  int span = gms_map_scale (hi) - gms_map_scale (lo);
  int first = -gms_map_scale (lo), last = size - gms_map_scale (hi), offset;

  if (span <= size)
    return (size - span) / 2 + first;

  offset = size / 2 - gms_map_scale (*center);
  if (offset >= first)
    offset = first;
  else
    gms_map_chrome_enabled |= 1u << back;
  if (offset <= last)
    offset = last;
  else
    gms_map_chrome_enabled |= 1u << fwd;

  /*
   * Only when an end stopped it: turning pixels back into the sheet's
   * units rounds, and would otherwise creep at each drawing.
   */
  if (offset == first || offset == last)
    *center = (size / 2 - offset) * GMS_MAP_TILE / gms_map_zoom;
  return offset;
}


/*
 * gms_map_paint()
 *
 * Draw the map on the surface, which has been cleared.
 */
static void
gms_map_paint (void)
{
  const type8 *origins, *levels, *tiles;
  type32 origins_length, levels_length, tiles_length;
  int rooms, room = gms_items_room, level, index, wide;
  int left = 0, top = 0, right = 0, bottom = 0;
  int room_x, room_y;

  gms_map_layer_count = 0;

  origins = ms_map_table (gms_map, gms_map_size, "maporg", &origins_length);
  levels = ms_map_table (gms_map, gms_map_size, "maplev", &levels_length);
  tiles = ms_map_table (gms_map, gms_map_size, "maptok", &tiles_length);
  if (!origins || !levels || !tiles)
    return;

  rooms = origins_length / 4;
  if ((type32) rooms > levels_length)
    rooms = levels_length;
  wide = rooms > 0 && tiles_length >= 2 * (origins_length / 4);
  if ((type32) rooms > tiles_length / (wide ? 2 : 1))
    rooms = tiles_length / (wide ? 2 : 1);
  if (rooms >= GMS_MAP_ROOMS)
    rooms = GMS_MAP_ROOMS - 1;
  if (room < 1 || room > rooms)
    return;

  room_x = gms_map_word (origins + 4 * (room - 1));
  room_y = gms_map_word (origins + 4 * (room - 1) + 2);
  if (room_x == GMS_MAP_NOWHERE || room_y == GMS_MAP_NOWHERE)
    return;
  level = levels[room - 1];
  if (level >= GMS_MAP_LEVELS)
    return;
  if (level != gms_map_pane_level)
    gms_map_enter_level (levels, rooms, room, level);

  /*
   * If what the panes show fits in the window, under the strip of the
   * buttons, it is centered there; otherwise the player's room is, as far
   * as the edges of what is shown allow, or after a pan the point the pan
   * left in the middle.  Going to another room follows the player again.
   */
  if (!gms_map_shown_extent (origins, levels, rooms, room,
                             &left, &top, &right, &bottom))
    return;

  if (room != gms_map_followed)
    {
      gms_map_followed = room;
      gms_map_follow = TRUE;
    }
  if (gms_map_follow)
    {
      gms_map_center_x = room_x + GMS_MAP_TILE / 2;
      gms_map_center_y = room_y + GMS_MAP_TILE / 2;
    }

  gms_map_x = gms_map_frame_axis (left, right, gms_map_width,
                                  &gms_map_center_x,
                                  GMS_MAP_BTN_PAN_L, GMS_MAP_BTN_PAN_R);
  gms_map_y = gms_map_frame_axis (top, bottom,
                                  gms_map_height - gms_map_chrome_h,
                                  &gms_map_center_y,
                                  GMS_MAP_BTN_PAN_U, GMS_MAP_BTN_PAN_D);

  /*
   * The panes that are up, from the bottom one: of this level, and of the
   * levels the player has been on that the actions have left up.
   */
  for (index = 0; index < GMS_MAP_LEVELS; index++)
    {
      int pane = gms_map_pane_order[index];

      if (!gms_map_pane_shown[pane]
          || !gms_map_pane_exists (levels, rooms, room, pane))
        continue;
      gms_map_layer (pane, room, rooms, wide);
      gms_map_layers[gms_map_layer_count++] = pane;
    }
}


/*
 * The zooms, as the width of a tile in pixels: up to the original's size,
 * then that with each pixel doubled.  Below 4 a room is too small to click.
 */
static const int GMS_MAP_ZOOMS[] = { 4, 6, 8, 12, 18, GMS_MAP_TILE,
                                     2 * GMS_MAP_TILE };
enum { GMS_MAP_ZOOM_COUNT = sizeof (GMS_MAP_ZOOMS) / sizeof (GMS_MAP_ZOOMS[0]) };

#define GMS_MAP_PAN_BITS \
  (1u << GMS_MAP_BTN_PAN_L | 1u << GMS_MAP_BTN_PAN_R \
   | 1u << GMS_MAP_BTN_PAN_U | 1u << GMS_MAP_BTN_PAN_D)


/*
 * gms_map_buttons()
 *
 * Lay out the row of buttons, at the bottom left of the window: zoom in
 * and out in the corner, then the four pan buttons, left out while the
 * whole sheet fits, so that the zoom buttons stay put.  Fill in the
 * buttons' kinds and the left edge of each, and return how many there are;
 * neighbours share a column of border.
 */
static int
gms_map_buttons (int kinds[GMS_MAP_BTN_COUNT], int lefts[GMS_MAP_BTN_COUNT])
{
  static const int order[GMS_MAP_BTN_COUNT] = {
    GMS_MAP_BTN_ZOOM_IN, GMS_MAP_BTN_ZOOM_OUT, GMS_MAP_BTN_PAN_L,
    GMS_MAP_BTN_PAN_R, GMS_MAP_BTN_PAN_U, GMS_MAP_BTN_PAN_D
  };
  int count, index, x = GMS_MAP_BTN_PAD;

  if (gms_map_chrome_h == 0)
    return 0;
  count = gms_map_chrome_enabled & GMS_MAP_PAN_BITS ? GMS_MAP_BTN_COUNT : 2;
  for (index = 0; index < count; index++)
    {
      kinds[index] = order[index];
      lefts[index] = x;
      x += GMS_MAP_BTN_SIZE - 1;
    }
  return count;
}


/*
 * gms_map_mix()
 *
 * Return the colour the given fraction of the way from one to another.
 */
static glui32
gms_map_mix (glui32 from, glui32 to, double fraction)
{
  glui32 mixed = 0;
  int shift;

  for (shift = 0; shift <= 16; shift += 8)
    {
      int a = from >> shift & 0xff, b = to >> shift & 0xff;

      mixed |= (glui32) (a + (b - a) * fraction + 0.5) << shift;
    }
  return mixed;
}


/*
 * gms_map_button_ink()
 *
 * Return the colour of the border and mark of a button, greyed if it is
 * not enabled.
 */
static glui32
gms_map_button_ink (int enabled)
{
  return enabled ? gms_map_ink : gms_map_mix (gms_map_ink, gms_map_paper, 0.55);
}


/*
 * gms_map_draw_button()
 *
 * Draw the face and mark of a button with its left edge at x.  A greyed
 * button stays in its place, so that the row does not shuffle about under
 * the pointer as the view moves.  The marks are drawn by hand so that each
 * is an even number of pixels across and sits with the same gap either
 * side: an arrow is a triangle 4 deep and 8 wide, a plus 6 square with
 * strokes 2 thick.
 */
static void
gms_map_draw_button (int kind, int x, int enabled)
{
  const rgbsurf_t *surface = &gms_map_surface;
  glui32 face = gms_map_mix (gms_map_paper, gms_map_ink,
                             enabled ? 0.12 : 0.06),
         ink = gms_map_button_ink (enabled);
  int mid = (GMS_MAP_BTN_SIZE - 2) / 2, alpha = enabled ? 255 : 140;
  int left = x + 1, top = GMS_MAP_BTN_TOP + 1, along, across, step;

  /* Inside the border only, so that a shared border is not blended twice. */
  rgbsurf_fill_rect (surface, left, top, x + GMS_MAP_BTN_SIZE - 1,
                     GMS_MAP_BTN_TOP + GMS_MAP_BTN_SIZE - 1,
                     face, GMS_MAP_BTN_ALPHA);

  if (kind == GMS_MAP_BTN_ZOOM_IN || kind == GMS_MAP_BTN_ZOOM_OUT)
    {
      for (along = -3; along < 3; along++)
        for (across = -1; across < 1; across++)
          {
            rgbsurf_blend (surface, left + mid + along, top + mid + across,
                           ink, alpha);
            if (kind == GMS_MAP_BTN_ZOOM_IN && (along < -1 || along >= 1))
              rgbsurf_blend (surface, left + mid + across,
                             top + mid + along, ink, alpha);
          }
      return;
    }

  /* step goes from the base of the arrow towards its tip. */
  for (step = 0; step < 4; step++)
    for (across = -(4 - step); across < 4 - step; across++)
      {
        along = kind == GMS_MAP_BTN_PAN_R || kind == GMS_MAP_BTN_PAN_D
                ? mid - 2 + step : mid + 1 - step;
        if (kind == GMS_MAP_BTN_PAN_L || kind == GMS_MAP_BTN_PAN_R)
          rgbsurf_blend (surface, left + along, top + mid + across,
                         ink, alpha);
        else
          rgbsurf_blend (surface, left + mid + across, top + along,
                         ink, alpha);
      }
}


/*
 * gms_map_button_edge()
 *
 * Draw a line of a button's border, x0 to x1 and y0 to y1 inclusive.
 */
static void
gms_map_button_edge (int x0, int y0, int x1, int y1, int enabled)
{
  rgbsurf_fill_rect (&gms_map_surface, x0, y0, x1 + 1, y1 + 1,
                     gms_map_button_ink (enabled),
                     enabled ? GMS_MAP_BTN_ALPHA : GMS_MAP_BTN_ALPHA / 2);
}


/*
 * gms_map_draw_buttons()
 *
 * Draw the row of buttons over the map.  Each pixel of a border is painted
 * once, so that the see-through ink is even all round: a button's left edge
 * is the right edge of the one before, drawn live if either is enabled.
 */
static void
gms_map_draw_buttons (void)
{
  int kinds[GMS_MAP_BTN_COUNT], lefts[GMS_MAP_BTN_COUNT], count, index;
  const int top = GMS_MAP_BTN_TOP, bottom = top + GMS_MAP_BTN_SIZE - 1;

  count = gms_map_buttons (kinds, lefts);
  for (index = 0; index < count; index++)
    gms_map_draw_button (kinds[index], lefts[index],
                         gms_map_chrome_enabled >> kinds[index] & 1);
  for (index = 0; index < count; index++)
    {
      int on = gms_map_chrome_enabled >> kinds[index] & 1;
      int next_on = index + 1 < count
                    && (gms_map_chrome_enabled >> kinds[index + 1] & 1);
      int x0 = lefts[index], x1 = x0 + GMS_MAP_BTN_SIZE - 1;
      int from = index > 0 ? x0 + 1 : x0;

      gms_map_button_edge (from, top, x1 - 1, top, on);
      gms_map_button_edge (from, bottom, x1 - 1, bottom, on);
      if (index == 0)
        gms_map_button_edge (x0, top + 1, x0, bottom - 1, on);
      gms_map_button_edge (x1, top, x1, bottom, on || next_on);
    }
}


/*
 * gms_map_button_at()
 *
 * Return the button at x, y of the window, or GMS_MAP_BTN_NONE.  A greyed
 * button answers too, so that a click on it does nothing rather than reach
 * the map underneath.
 */
static int
gms_map_button_at (glsi32 x, glsi32 y)
{
  int kinds[GMS_MAP_BTN_COUNT], lefts[GMS_MAP_BTN_COUNT], count, index;

  count = gms_map_buttons (kinds, lefts);
  for (index = 0; index < count; index++)
    {
      if (x >= lefts[index] && x < lefts[index] + GMS_MAP_BTN_SIZE
          && y >= GMS_MAP_BTN_TOP && y < GMS_MAP_BTN_TOP + GMS_MAP_BTN_SIZE)
        return kinds[index];
    }
  return GMS_MAP_BTN_NONE;
}


/*
 * gms_map_zoom_by()
 *
 * Move the zoom the given number of steps in, or out if it is negative.
 * Return TRUE if it changed.
 */
static int
gms_map_zoom_by (int steps)
{
  int index, zoom;

  for (index = 0; index < GMS_MAP_ZOOM_COUNT - 1; index++)
    {
      if (GMS_MAP_ZOOMS[index] >= gms_map_zoom)
        break;
    }
  index += steps;
  if (index < 0)
    index = 0;
  if (index > GMS_MAP_ZOOM_COUNT - 1)
    index = GMS_MAP_ZOOM_COUNT - 1;
  zoom = GMS_MAP_ZOOMS[index];
  if (zoom == gms_map_zoom)
    return FALSE;
  gms_map_zoom = zoom;
  return TRUE;
}


static void gms_map_update (int lost);

/*
 * gms_map_press()
 *
 * Act on a click on a button and draw the map again.  A pan moves the view
 * a quarter of the window at a time, but never less than 16 pixels, and
 * stops it following the player.  A greyed button does nothing.
 */
static void
gms_map_press (int button)
{
  int dx = gms_map_width / 4,
      dy = (gms_map_height - gms_map_chrome_h) / 4;

  if (!(gms_map_chrome_enabled >> button & 1))
    return;
  if (dx < 16)
    dx = 16;
  if (dy < 16)
    dy = 16;
  dx = dx * GMS_MAP_TILE / gms_map_zoom;
  dy = dy * GMS_MAP_TILE / gms_map_zoom;

  switch (button)
    {
    case GMS_MAP_BTN_ZOOM_IN:
      gms_map_zoom_by (1);
      break;
    case GMS_MAP_BTN_ZOOM_OUT:
      gms_map_zoom_by (-1);
      break;
    case GMS_MAP_BTN_PAN_L:
    case GMS_MAP_BTN_PAN_R:
    case GMS_MAP_BTN_PAN_U:
    case GMS_MAP_BTN_PAN_D:
      gms_map_follow = FALSE;
      if (button == GMS_MAP_BTN_PAN_L)
        gms_map_center_x -= dx;
      else if (button == GMS_MAP_BTN_PAN_R)
        gms_map_center_x += dx;
      else if (button == GMS_MAP_BTN_PAN_U)
        gms_map_center_y -= dy;
      else
        gms_map_center_y += dy;
      break;
    }
  gms_map_update (FALSE);
}


/*
 * gms_map_direction()
 *
 * Return the direction (MS_DIR_*) of a click at x, y of the window just
 * off a side or corner of the tile of the player's room, as a click there
 * goes that way in Scarier's map, or -1.  "Just off" is within a room's
 * pitch on the sheet, the gap between two rooms and the next room's tile:
 * so a click on that room's place goes there even before it is drawn.
 * A direction the game has said has no way out is -1 too.
 */
static int
gms_map_direction (const type8 *origins, int rooms, glsi32 x, glsi32 y)
{
  /* The directions, by where the click is: -1, 0 or 1 across and down. */
  static const int directions[3][3] = {
    {MS_DIR_NW, MS_DIR_N, MS_DIR_NE},
    {MS_DIR_W, -1, MS_DIR_E},
    {MS_DIR_SW, MS_DIR_S, MS_DIR_SE}
  };
  int room = gms_items_room, room_x, room_y, left, top, right, bottom;
  int reach, across, down, direction;

  if (room < 1 || room > rooms)
    return -1;
  room_x = gms_map_word (origins + 4 * (room - 1));
  room_y = gms_map_word (origins + 4 * (room - 1) + 2);
  if (room_x == GMS_MAP_NOWHERE || room_y == GMS_MAP_NOWHERE)
    return -1;

  left = gms_map_px (room_x);
  top = gms_map_py (room_y);
  right = gms_map_px (room_x + GMS_MAP_TILE);
  bottom = gms_map_py (room_y + GMS_MAP_TILE);
  reach = gms_map_scale (GMS_MAP_STEP);
  if (x < left - reach || x >= right + reach
      || y < top - reach || y >= bottom + reach)
    return -1;

  across = x < left ? 0 : x >= right ? 2 : 1;
  down = y < top ? 0 : y >= bottom ? 2 : 1;
  direction = directions[down][across];
  if (direction == -1
      || ((gms_map_exits[room] & GMS_MAP_EXITS_KNOWN)
          && !(gms_map_exits[room] >> direction & 1)))
    return -1;
  return direction;
}


/*
 * gms_click_map()
 *
 * Turn a click on a room of the map into a command to go there, as a click
 * does in the original.  That also has a menu on the other mouse button,
 * with "Go to" and "View graphic", where "Go to" is greyed for the player's
 * room; Glk has neither, so a click on the player's room is "View graphic",
 * which has the game show the room's picture.  That is a request to the
 * game and not a command, so the command is then empty.  Return TRUE if
 * the command buffer, of the given size, was filled.
 *
 * The original passes the game the number of the room, and the game fills
 * its name into "go to %s."; here the name is the room's word in the
 * dictionary.
 *
 * A click beside the player's room that is not on another room goes that
 * way, as in Scarier's map; see gms_map_direction().  A click on a pan or
 * zoom button moves the view and is no command.
 */
static int
gms_click_map (glsi32 x, glsi32 y, char *command, size_t size)
{
  const type8 *origins, *levels;
  type32 origins_length, levels_length;
  int rooms, layer, button, direction, cell;
  char name[64];

  button = gms_map_button_at (x, y);
  if (button != GMS_MAP_BTN_NONE)
    {
      gms_map_press (button);
      return FALSE;
    }

  origins = ms_map_table (gms_map, gms_map_size, "maporg", &origins_length);
  levels = ms_map_table (gms_map, gms_map_size, "maplev", &levels_length);
  if (!origins || !levels)
    return FALSE;
  rooms = origins_length / 4;
  if ((type32) rooms > levels_length)
    rooms = levels_length;
  if (rooms >= GMS_MAP_ROOMS)
    rooms = GMS_MAP_ROOMS - 1;

  for (layer = gms_map_layer_count - 1; layer >= 0; layer--)
    {
      int level = gms_map_layers[layer], index;
      int left = 0, top = 0, right = 0, bottom = 0;

      for (index = 1; index <= rooms; index++)
        {
          int room_x = gms_map_word (origins + 4 * (index - 1)),
              room_y = gms_map_word (origins + 4 * (index - 1) + 2);

          if (levels[index - 1] != level
              || room_x == GMS_MAP_NOWHERE || room_y == GMS_MAP_NOWHERE
              || x < gms_map_px (room_x)
              || x >= gms_map_px (room_x + GMS_MAP_TILE)
              || y < gms_map_py (room_y)
              || y >= gms_map_py (room_y + GMS_MAP_TILE)
              || !(index == gms_items_room || ms_room_visited (index)))
            continue;

          if (index == gms_items_room)
            {
              type8 data[3];

              if (!(gms_map_exits[index] & GMS_MAP_HAS_PICTURE))
                return FALSE;

              data[0] = index >> 8;
              data[1] = index & 0xff;
              data[2] = 0;
              if (!ms_request (MS_REQUEST_VIEW_GRAPHIC, data, sizeof (data)))
                return FALSE;
              command[0] = '\0';
              return TRUE;
            }
          if (!ms_item_name ((type16) index, name, sizeof (name)))
            return FALSE;
          snprintf (command, size, "go to %s", name);
          return TRUE;
        }

      /* A pane hides what is under it. */
      if (gms_map_pane_extent (origins, levels, rooms, level,
                               &left, &top, &right, &bottom)
          && x >= gms_map_px (left) && x < gms_map_px (right)
          && y >= gms_map_py (top) && y < gms_map_py (bottom))
        break;
    }

  direction = gms_map_direction (origins, rooms, x, y);
  if (direction < 0)
    return FALSE;
  for (cell = 0; cell < GMS_COMPASS_CELL_COUNT; cell++)
    {
      if (GMS_COMPASS_CELLS[cell].direction == direction)
        {
          snprintf (command, size, "%s", GMS_COMPASS_CELLS[cell].command);
          return TRUE;
        }
    }
  return FALSE;
}


/*
 * gms_map_span()
 *
 * Send a rectangle of the surface to the map window.
 */
static void
gms_map_span (void *context, unsigned int color, int x, int y,
              int width, int height)
{
  (void) context;
  glk_window_fill_rect (gms_map_window, color, x, y, width, height);
}


/*
 * gms_map_update()
 *
 * Draw the map window, if it is open.  If lost is TRUE the window may no
 * longer hold what was drawn before, as after a resize, and all of the map
 * is sent; otherwise only the rows that changed.
 */
static void
gms_map_update (int lost)
{
  glui32 width, height, paper, ink;
  unsigned int *pixels;
  size_t count, index;

  if (!gms_map_window)
    return;

  glk_window_get_size (gms_map_window, &width, &height);
  if (width == 0 || height == 0 || width > 0x4000 || height > 0x4000)
    return;
  count = (size_t) width * height;

  pixels = malloc (count * sizeof (*pixels));
  if (!pixels)
    return;

  if (!glk_style_measure (gms_main_window,
                          style_Normal, stylehint_BackColor, &paper)
      || !glk_style_measure (gms_main_window,
                             style_Normal, stylehint_TextColor, &ink))
    {
      paper = 0x00ffffff;
      ink = 0x00000000;
    }
  gms_map_paper = paper & 0x00ffffff;
  gms_map_ink = ink & 0x00ffffff;

  for (index = 0; index < count; index++)
    pixels[index] = gms_map_paper;
  gms_map_surface.w = gms_map_width = width;
  gms_map_surface.h = gms_map_height = height;
  gms_map_surface.px = pixels;

  /*
   * The buttons and their strip, where they can be clicked; gms_map_paint()
   * adds the pan buttons that have somewhere to go.
   */
  gms_map_chrome_h = glk_gestalt (gestalt_MouseInput, wintype_Graphics)
                     && height > GMS_MAP_CHROME_H ? GMS_MAP_CHROME_H : 0;
  gms_map_chrome_enabled = 0;
  if (gms_map_zoom < GMS_MAP_ZOOMS[GMS_MAP_ZOOM_COUNT - 1])
    gms_map_chrome_enabled |= 1u << GMS_MAP_BTN_ZOOM_IN;
  if (gms_map_zoom > GMS_MAP_ZOOMS[0])
    gms_map_chrome_enabled |= 1u << GMS_MAP_BTN_ZOOM_OUT;

  gms_map_paint ();
  gms_map_draw_buttons ();

  rgbsurf_send_rects (&gms_map_surface,
                      lost || !gms_map_shown.px ? NULL : &gms_map_shown,
                      gms_map_span, NULL);

  free (gms_map_shown.px);
  gms_map_shown = gms_map_surface;
  gms_map_surface.px = NULL;
}


/*
 * gms_map_blink()
 *
 * Start or stop blinking the outline of the player's room.  The outline is
 * left showing when the blinking stops.
 */
static void
gms_map_blink (int blinking)
{
  gms_map_blinking = blinking && gms_map_window
                     && glk_gestalt (gestalt_Timer, 0);
  gms_map_blink_elapsed = 0;
  if (!gms_map_blink_on)
    {
      gms_map_blink_on = TRUE;
      gms_map_update (FALSE);
    }
  gms_timer_arrange ();
}


/*
 * gms_map_timeout()
 *
 * Called on a timer event: turn the outline of the player's room on or
 * off if it is time to.
 */
static void
gms_map_timeout (void)
{
  if (!gms_map_blinking)
    return;

  gms_map_blink_elapsed += gms_timer_interval;
  if (gms_map_blink_elapsed >= GMS_MAP_BLINK_TIMEOUT)
    {
      gms_map_blink_elapsed = 0;
      gms_map_blink_on = !gms_map_blink_on;
      gms_map_update (FALSE);
    }
}


/*
 * ms_openwindow()
 *
 * The player asked the game for one of the Magnetic Windows windows.  There
 * is a compass, and one items window for both the things carried and the
 * things in the room, and a map if the game has one; asking for one turns it
 * on or off.
 */
type8
ms_openwindow (type8 window)
{
  const char *message;

  if (window == MS_WINDOW_COMPASS && gms_status_window)
    {
      gms_compass_enabled = !gms_compass_enabled;
      gms_compass_arrange ();

      message = gms_compass_enabled ? "[The compass is now on.]\n"
                                    : "[The compass is now off.]\n";
    }
  else if ((window == MS_WINDOW_INVENTORY || window == MS_WINDOW_ROOM)
           && gms_items_possible ())
    {
      gms_items_enabled = !gms_items_enabled;
      gms_items_arrange ();

      message = gms_items_enabled ? "[The items window is now on.]\n"
                                  : "[The items window is now off.]\n";
    }
  else if (window == MS_WINDOW_MAP && gms_map_possible ())
    {
      gms_map_enabled = !gms_map_enabled;
      gms_map_arrange ();

      message = gms_map_enabled ? "[The map is now on.]\n"
                                : "[The map is now off.]\n";
    }
  else
    return 0;

  for (; *message; message++)
    ms_putchar (*message);
  return 1;
}


/*
 * gms_click_picture()
 *
 * Turn a mouse click at x, y in the graphics window into a command, if
 * there is something in the picture there.  Return TRUE if the command
 * buffer, of the given size, was filled.
 */
static int
gms_click_picture (glsi32 x, glsi32 y, char *command, size_t size)
{
  glui32 window_width, window_height;
  char name[64];
  int pixel = gms_graphics_pixel;

  if (!gms_hotspots || !gms_graphics_window || !gms_graphics_are_displayed ()
      || gms_graphics_width == 0 || gms_graphics_height == 0 || pixel < 1
      || !gms_graphics_picture_name[0])
    return FALSE;

  /* The picture is centered in the window, each pixel a square. */
  glk_window_get_size (gms_graphics_window, &window_width, &window_height);
  x -= ((int) window_width - gms_graphics_width * pixel) / 2;
  y -= ((int) window_height - gms_graphics_height * pixel) / 2;
  if (x < 0 || y < 0
      || x >= gms_graphics_width * pixel || y >= gms_graphics_height * pixel)
    return FALSE;

  if (!ms_hotspot_at (gms_hotspots, gms_hotspots_size,
                      gms_graphics_picture_name,
                      x / pixel, y / pixel, name, sizeof (name)))
    return FALSE;

  snprintf (command, size, "examine %s", name);
  return TRUE;
}


/*
 * gms_click_compass()
 *
 * Turn a click on a compass hyperlink into a command.  Return TRUE if the
 * command buffer, of the given size, was filled.
 */
static int
gms_click_compass (glui32 link, char *command, size_t size)
{
  int index;

  for (index = 0; index < GMS_COMPASS_CELL_COUNT; index++)
    {
      if ((glui32) GMS_COMPASS_CELLS[index].direction + 1 == link)
        {
          snprintf (command, size, "%s", GMS_COMPASS_CELLS[index].command);
          return TRUE;
        }
    }
  return FALSE;
}


/*
 * gms_read_line()
 *
 * Read a line from the main window into the buffer, which gets a
 * terminating NUL.  A click on the compass, on a name in the items window
 * or on something in the picture ends the input with the command for it instead, replacing anything typed.
 *
 * So that a clicked command shows at the prompt like a typed one, the
 * library's echo of the line is turned off and the line printed here, if
 * the library can do that; otherwise the command follows on a new line.
 */
/*
 * A click that is a request to the game and not a command, such as on the
 * player's own room on the map, still has to answer the game's read of a
 * line, but should leave no trace: no empty line is echoed, and the game's
 * answer, a blank line and its prompt, is dropped (see gms_buffer_input()),
 * so the prompt already on the screen stays.  What was typed at it is held
 * here and given back to the next line read.
 */
static int gms_quiet_request = FALSE;
static char gms_held_input[256] = "";

static void
gms_read_line (char *buffer, size_t size)
{
  int mouse, links, items, echo;
  int mouse_requested = FALSE, link_requested = FALSE;
  int item_requested = FALSE, clicked = FALSE;
  int map = FALSE, map_requested = FALSE;
  event_t event;

  gms_items_arrange ();
  gms_items_update ();
  gms_map_arrange ();
  gms_map_update (FALSE);
  gms_map_blink (TRUE);

  mouse = gms_hotspots && gms_graphics_window
          && gms_graphics_are_displayed ()
          && glk_gestalt (gestalt_MouseInput, wintype_Graphics);
  links = gms_compass_is_shown () && gms_compass_links_possible ();
  items = gms_items_window && gms_compass_links_possible ();
  map = gms_map_window != NULL
        && glk_gestalt (gestalt_MouseInput, wintype_Graphics);
  echo = (mouse || links || items || map)
         && glk_gestalt (gestalt_LineInputEcho, 0);

  if (echo)
    glk_set_echo_line_event (gms_main_window, 0);
  snprintf (buffer, size, "%s", gms_held_input);
  gms_held_input[0] = '\0';
  glk_request_line_event (gms_main_window, buffer, size - 1, strlen (buffer));

  for (;;)
    {
      if (mouse && !mouse_requested)
        {
          glk_request_mouse_event (gms_graphics_window);
          mouse_requested = TRUE;
        }
      if (map && !map_requested)
        {
          glk_request_mouse_event (gms_map_window);
          map_requested = TRUE;
        }
      if (links && !link_requested)
        {
          glk_request_hyperlink_event (gms_status_window);
          link_requested = TRUE;
        }
      if (items && !item_requested)
        {
          glk_request_hyperlink_event (gms_items_window);
          item_requested = TRUE;
        }

      glk_select (&event);

      switch (event.type)
        {
        case evtype_Arrange:
        case evtype_Redraw:
          gms_status_redraw ();
          gms_hint_redraw ();
          gms_graphics_paint ();
          gms_items_fit ();
          gms_items_update ();
          gms_map_update (TRUE);
          break;

        case evtype_Timer:
          gms_graphics_timeout ();
          gms_map_timeout ();
          break;

        case evtype_MouseInput:
          if (event.win == gms_map_window && map)
            {
              map_requested = FALSE;
              clicked = gms_click_map (event.val1, event.val2, buffer, size);
            }
          else if (event.win == gms_graphics_window)
            {
              mouse_requested = FALSE;
              clicked = gms_click_picture (event.val1, event.val2,
                                           buffer, size);
            }
          break;

        case evtype_Hyperlink:
          if (event.win == gms_status_window)
            {
              link_requested = FALSE;
              clicked = gms_click_compass (event.val1, buffer, size);
            }
          else if (event.win == gms_items_window)
            {
              item_requested = FALSE;
              clicked = gms_click_item (event.val1, buffer, size);
            }
          break;
        }

      if (clicked || event.type == evtype_LineInput)
        break;
    }

  gms_map_blink (FALSE);

  if (clicked)
    {
      /*
       * Cancelling stores what was typed so far in the buffer, so the
       * command is built in a second one and copied over afterwards.
       */
      char command[80];
      event_t cancelled;

      snprintf (command, sizeof (command), "%s", buffer);
      glk_cancel_line_event (gms_main_window, &cancelled);
      if (!command[0] && echo)
        {
          size_t typed = cancelled.val1 < size - 1 ? cancelled.val1 : size - 1;

          if (typed >= sizeof (gms_held_input))
            typed = sizeof (gms_held_input) - 1;
          memcpy (gms_held_input, buffer, typed);
          gms_held_input[typed] = '\0';
          gms_quiet_request = TRUE;
          clicked = FALSE;
          echo = FALSE;
        }
      snprintf (buffer, size, "%s", command);
    }
  else
    {
      assert (event.val1 <= size - 1);
      buffer[event.val1] = '\0';
    }

  if (mouse_requested)
    glk_cancel_mouse_event (gms_graphics_window);
  if (map_requested)
    glk_cancel_mouse_event (gms_map_window);
  if (link_requested)
    glk_cancel_hyperlink_event (gms_status_window);
  if (item_requested)
    glk_cancel_hyperlink_event (gms_items_window);

  if (echo || clicked)
    {
      glk_set_style (style_Input);
      glk_put_string (buffer);
      glk_set_style (style_Normal);
      glk_put_char ('\n');
    }
  if (echo || gms_quiet_request)
    glk_set_echo_line_event (gms_main_window, 1);
}


/*---------------------------------------------------------------------*/
/*  Glk port output functions                                          */
/*---------------------------------------------------------------------*/

/*
 * Flag for if the user entered "help" as their last input, or if hints have
 * been silenced as a result of already using a Glk command.
 */
static int gms_help_requested = FALSE,
           gms_help_hints_silenced = FALSE;

/*
 * Output buffer.  We receive characters one at a time, and it's a bit
 * more efficient for everyone if we buffer them, and output a complete
 * string on a flush call.
 */
static char *gms_output_buffer = NULL;
static int gms_output_allocation = 0,
           gms_output_length = 0;

/*
 * Flag to indicate if the last buffer flushed looked like it ended in a
 * ">" prompt.
 */
static int gms_output_prompt = FALSE;


/*
 * gms_output_register_help_request()
 * gms_output_silence_help_hints()
 * gms_output_provide_help_hint()
 *
 * Register a request for help, and print a note of how to get Glk command
 * help from the interpreter unless silenced.
 */
static void
gms_output_register_help_request (void)
{
  gms_help_requested = TRUE;
}

static void
gms_output_silence_help_hints (void)
{
  gms_help_hints_silenced = TRUE;
}

static void
gms_output_provide_help_hint (void)
{
  if (gms_help_requested && !gms_help_hints_silenced)
    {
      glk_set_style (style_Emphasized);
      glk_put_string ("[Try 'glk help' for help on special interpreter"
                      " commands]\n");

      gms_help_requested = FALSE;
      glk_set_style (style_Normal);
    }
}


/*
 * gms_game_prompted()
 *
 * Return TRUE if the last game output appears to have been a ">" prompt.
 * Once called, the flag is reset to FALSE, and requires more game output
 * to set it again.
 */
static int
gms_game_prompted (void)
{
  int result;

  result = gms_output_prompt;
  gms_output_prompt = FALSE;

  return result;
}


/*
 * gms_detect_game_prompt()
 *
 * See if the last non-newline-terminated line in the output buffer seems
 * to be a prompt, and set the game prompted flag if it does, otherwise
 * clear it.
 */
static void
gms_detect_game_prompt (void)
{
  int index;

  gms_output_prompt = FALSE;

  /*
   * Search for a prompt across any last unterminated buffered line; a prompt
   * is any non-space character on that line.
   */
  for (index = gms_output_length - 1;
       index >= 0 && gms_output_buffer[index] != '\n'; index--)
    {
      if (gms_output_buffer[index] != ' ')
        {
          gms_output_prompt = TRUE;
          break;
        }
    }
}


/*
 * gms_output_delete()
 *
 * Delete all buffered output text.  Free all malloc'ed buffer memory, and
 * return the buffer variables to their initial values.
 */
static void
gms_output_delete (void)
{
  free (gms_output_buffer);
  gms_output_buffer = NULL;
  gms_output_allocation = gms_output_length = 0;
}


/*
 * gms_output_flush()
 *
 * Flush any buffered output text to the Glk main window, and clear the
 * buffer.
 */
static void
gms_output_flush (void)
{
  assert (glk_stream_get_current ());

  if (gms_output_length > 0)
    {
      /*
       * See if the game issued a standard prompt, then print the buffer to
       * the main window.  If providing a help hint, position that before
       * the game's prompt (if any).
       */
      gms_detect_game_prompt ();
      glk_set_style (style_Normal);

      if (gms_output_prompt)
        {
          int index;

          for (index = gms_output_length - 1;
               index >= 0 && gms_output_buffer[index] != '\n'; )
            index--;

          glk_put_buffer (gms_output_buffer, index + 1);
          gms_output_provide_help_hint ();
          glk_put_buffer (gms_output_buffer + index + 1,
                          gms_output_length - index - 1);
        }
      else
        {
          glk_put_buffer (gms_output_buffer, gms_output_length);
          gms_output_provide_help_hint ();
        }

      gms_output_delete ();
    }
}


/*
 * ms_putchar()
 *
 * Buffer a character for eventual printing to the main window.
 */
void
ms_putchar (type8 c)
{
  int bytes;
  assert (gms_output_length <= gms_output_allocation);

  /*
   * See if the character is a backspace.  Magnetic Scrolls games can send
   * backspace characters to the display.  We'll need to handle such
   * characters specially, by taking the last character out of the buffer.
   */
  if (c == '\b')
    {
      if (gms_output_length > 0)
        gms_output_length--;

      return;
    }

  /* Grow the output buffer if necessary, then add the character. */
  for (bytes = gms_output_allocation; bytes < gms_output_length + 1; )
    bytes = bytes == 0 ? 1 : bytes << 1;

  if (bytes > gms_output_allocation)
    {
      gms_output_buffer = gms_realloc (gms_output_buffer, bytes);
      gms_output_allocation = bytes;
    }

  gms_output_buffer[gms_output_length++] = c;
}


/*
 * gms_styled_string()
 * gms_styled_char()
 * gms_standout_string()
 * gms_standout_char()
 * gms_normal_string()
 * gms_normal_char()
 * gms_header_string()
 * gms_banner_string()
 *
 * Convenience functions to print strings in assorted styles.  A standout
 * string is one that hints that it's from the interpreter, not the game.
 */
static void
gms_styled_string (glui32 style, const char *message)
{
  assert (message);

  glk_set_style (style);
  glk_put_string ((char *) message);
  glk_set_style (style_Normal);
}

static void
gms_styled_char (glui32 style, char c)
{
  char buffer[2];

  buffer[0] = c;
  buffer[1] = '\0';
  gms_styled_string (style, buffer);
}

static void
gms_standout_string (const char *message)
{
  gms_styled_string (style_Emphasized, message);
}

static void
gms_standout_char (char c)
{
  gms_styled_char (style_Emphasized, c);
}

static void
gms_normal_string (const char *message)
{
  gms_styled_string (style_Normal, message);
}

static void
gms_normal_char (char c)
{
  gms_styled_char (style_Normal, c);
}

static void
gms_header_string (const char *message)
{
  gms_styled_string (style_Header, message);
}

static void
gms_banner_string (const char *message)
{
  gms_styled_string (style_Subheader, message);
}


/*
 * ms_fatal()
 *
 * Handle fatal interpreter error message.
 */
void
ms_fatal (type8s * string)
{
  gms_status_notify ();
  gms_output_flush ();

  gms_fatal (string);
  glk_exit ();
}


/*
 * ms_flush()
 *
 * Handle a core interpreter call to flush the output buffer.  Because Glk
 * only flushes its buffers and displays text on glk_select(), we can ignore
 * these calls as long as we call gms_output_flush() when reading line input.
 *
 * Taking ms_flush() at face value can cause game text to appear before status
 * line text where we are working with a non-windowing Glk, so it's best
 * ignored where we can.
 */
void
ms_flush (void)
{
}


/*---------------------------------------------------------------------*/
/*  Glk port hint functions                                            */
/*---------------------------------------------------------------------*/

/* Hint type definitions. */
enum {
  GMS_HINT_TYPE_FOLDER = 1,
  GMS_HINT_TYPE_TEXT = 2
};

/* Success and fail return codes from hint functions. */
static const type8 GMS_HINT_SUCCESS = 1,
                   GMS_HINT_ERROR = 0;

/* Default window sizes for non-windowing Glk libraries. */
static const glui32 GMS_HINT_DEFAULT_WIDTH = 72,
                    GMS_HINT_DEFAULT_HEIGHT = 25;

/*
 * Special hint nodes indicating the root hint node, and a value to signal
 * quit from hints subsystem.
 */
static const type16 GMS_HINT_ROOT_NODE = 0,
                    GMS_HINTS_DONE = USHRT_MAX;

/* Generic hint topic for the root hints node. */
static const char * const GMS_GENERIC_TOPIC = "Hints Menu";

/*
 * Note of the interpreter's hints array.  Note that keeping its address
 * like this assumes that it's either static or heap in the interpreter.
 */
static struct ms_hint *gms_hints = NULL;

/* Details of the current hint node on display from the hints array. */
static type16 gms_current_hint_node = 0;

/*
 * Array of cursors for each hint.  The cursor indicates the current hint
 * position in a folder, and the last hint shown in text hints.  Space
 * is allocated as needed for a given set of hints, and needs to be freed
 * on interpreter exit.
 */
static int *gms_hint_cursor = NULL;


/*
 * gms_get_hint_max_node()
 *
 * Return the maximum hint node referred to by the tree under the given node.
 * The result is the largest index found, or node, if greater.  Because the
 * interpreter doesn't supply it, we need to uncover it the hard way.  The
 * function is recursive, and since it is a tree search, assumes that hints
 * is a tree, not a graph.
 */
static type16
gms_get_hint_max_node (const struct ms_hint hints[], type16 node)
{
  const struct ms_hint *hint;
  int index;
  type16 max_node;
  assert (hints);

  hint = hints + node;
  max_node = node;

  switch (hint->nodetype)
    {
    case GMS_HINT_TYPE_TEXT:
      break;

    case GMS_HINT_TYPE_FOLDER:
      /*
       * Recursively find the maximum node reference for each link, and keep
       * the largest value found.
       */
      for (index = 0; index < hint->elcount; index++)
        {
          type16 link_max;

          link_max = gms_get_hint_max_node (hints, hint->links[index]);
          if (link_max > max_node)
            max_node = link_max;
        }
      break;

    default:
      gms_fatal ("GLK: Invalid hints node type encountered");
      glk_exit ();
    }

  /*
   * Return the largest node reference found, capped to avoid overlapping the
   * special end-hints value.
   */
  return max_node < GMS_HINTS_DONE ? max_node : GMS_HINTS_DONE - 1;
}


/*
 * gms_get_hint_content()
 *
 * Return the content string for a given hint number within a given node.
 * This counts over 'number' ASCII NULs in the node's content, returning
 * the address of the string located this way.
 */
static const char *
gms_get_hint_content (const struct ms_hint hints[], type16 node, int number)
{
  const struct ms_hint *hint;
  int offset, index;
  assert (hints);

  hint = hints + node;

  /* Run through content until 'number' strings found. */
  offset = 0;
  for (index = 0; index < number; index++)
    offset += strlen (hint->content + offset) + 1;

  /* Return the start of the number'th string encountered. */
  return hint->content + offset;
}


/*
 * gms_get_hint_topic()
 *
 * Return the topic string for a given hint node.  This is found by searching
 * the parent node for a link to the node handed in.  For the root node, the
 * string is defaulted, since the root node has no parent.
 */
static const char *
gms_get_hint_topic (const struct ms_hint hints[], type16 node)
{
  assert (hints);

  if (node == GMS_HINT_ROOT_NODE)
    {
      /* If the node is the root node, return a generic string. */
      return GMS_GENERIC_TOPIC;
    }
  else
    {
      type16 parent;
      int index;
      const char *topic;

      /*
       * Search the parent for a link to node, and use that as the hint topic;
       * NULL if none found.
       */
      parent = hints[node].parent;

      topic = NULL;
      for (index = 0; index < hints[parent].elcount; index++)
        {
          if (hints[parent].links[index] == node)
            {
              topic = gms_get_hint_content (hints, parent, index);
              break;
            }
        }

      return topic ? topic : GMS_GENERIC_TOPIC;
    }
}


/*
 * gms_hint_open()
 *
 * If not already open, open the hints windows.  Returns TRUE if the windows
 * opened, or were already open.
 *
 * The function creates two hints windows -- a text grid on top, for menus,
 * and a text buffer below for hints.
 */
static int
gms_hint_open (void)
{
  if (!gms_hint_menu_window)
    {
      assert (!gms_hint_text_window);

      /*
       * Open the hint menu window.  The initial size is two lines, but we'll
       * change this later to suit the hint.
       */
      gms_hint_menu_window = glk_window_open (gms_main_window,
                                              winmethod_Above | winmethod_Fixed,
                                              2, wintype_TextGrid, 0);
      if (!gms_hint_menu_window)
        return FALSE;

      /*
       * Now open the hints text window.  This is set to be 100% of the size
       * of the main window, so should cover what remains of it completely.
       */
      gms_hint_text_window = glk_window_open (gms_main_window,
                                              winmethod_Above
                                                | winmethod_Proportional,
                                              100, wintype_TextBuffer, 0);
      if (!gms_hint_text_window)
        {
          glk_window_close (gms_hint_menu_window, NULL);
          gms_hint_menu_window = NULL;
          return FALSE;
        }
    }

  return TRUE;
}


/*
 * gms_hint_close()
 *
 * If open, close the hints windows.
 */
static void
gms_hint_close (void)
{
  if (gms_hint_menu_window)
    {
      assert (gms_hint_text_window);

      glk_window_close (gms_hint_menu_window, NULL);
      gms_hint_menu_window = NULL;
      glk_window_close (gms_hint_text_window, NULL);
      gms_hint_text_window = NULL;
    }
}


/*
 * gms_hint_windows_available()
 *
 * Return TRUE if hints windows are available.  If they're not, the hints
 * system will need to use alternative output methods.
 */
static int
gms_hint_windows_available (void)
{
  return (gms_hint_menu_window && gms_hint_text_window);
}


/*
 * gms_hint_menu_print()
 * gms_hint_menu_header()
 * gms_hint_menu_justify()
 * gms_hint_text_print()
 * gms_hint_menutext_done()
 * gms_hint_menutext_start()
 *
 * Output functions for writing hints.  These functions will write to hints
 * windows where available, and to the main window where not.  When writing
 * to hints windows, they also take care not to line wrap in the menu window.
 * Limited formatting is available.
 */
static void
gms_hint_menu_print (int line, int column, const char *string,
                     glui32 width, glui32 height)
{
  assert (string);

  /* Ignore the call if the text position is outside the window. */
  if (!(line > height || column > width))
    {
      if (gms_hint_windows_available ())
        {
          int posn, index;

          glk_window_move_cursor (gms_hint_menu_window, column, line);
          glk_set_window (gms_hint_menu_window);

          /* Write until the end of the string, or the end of the window. */
          for (posn = column, index = 0;
               posn < width && index < strlen (string); posn++, index++)
            {
              glk_put_char (string[index]);
            }

          glk_set_window (gms_main_window);
        }
      else
        {
          static int current_line = 0;    /* Retained line number */
          static int current_column = 0;  /* Retained col number */

          int index;

          /*
           * Check the line number against the last one output.  If it is less,
           * assume the start of a new block.  In this case, perform a hokey
           * type of screen clear.
           */
          if (line < current_line)
            {
              for (index = 0; index < height; index++)
                gms_normal_char ('\n');

              current_line = 0;
              current_column = 0;
            }

          /* Print blank lines until the target line is reached. */
          for (; current_line < line; current_line++)
            {
              gms_normal_char ('\n');
              current_column = 0;
            }

          /* Now print spaces until the target column is reached. */
          for (; current_column < column; current_column++)
            gms_normal_char (' ');

          /*
           * Write characters until the end of the string, or the end of the
           * (self-imposed not-really-there) window.
           */
          for (index = 0;
               current_column < width && index < strlen (string);
               current_column++, index++)
            {
              gms_normal_char (string[index]);
            }
        }
    }
}

static void
gms_hint_menu_header (int line, const char *string,
                      glui32 width, glui32 height)
{
  int posn, length;
  assert (string);

  /* Output the text in the approximate line center. */
  length = strlen (string);
  posn = length < width ? (width - length) / 2 : 0;
  gms_hint_menu_print (line, posn, string, width, height);
}

static void
gms_hint_menu_justify (int line,
                       const char *left_string, const char *right_string,
                       glui32 width, glui32 height)
{
  int posn, length;
  assert (left_string && right_string);

  /* Write left text normally to window left. */
  gms_hint_menu_print (line, 0, left_string, width, height);

  /* Output the right text flush with the right of the window. */
  length = strlen (right_string);
  posn = length < width ? width - length : 0;
  gms_hint_menu_print (line, posn, right_string, width, height);
}

static void
gms_hint_text_print (const char *string)
{
  assert (string);

  if (gms_hint_windows_available ())
    {
      glk_set_window (gms_hint_text_window);
      glk_put_string ((char *) string);
      glk_set_window (gms_main_window);
    }
  else
    gms_normal_string (string);
}

static void
gms_hint_menutext_start (void)
{
  /*
   * Twiddle for non-windowing libraries; 'clear' the main window by writing
   * a null string at line 1, then a null string at line 0.  This works
   * because we know the current output line in gms_hint_menu_print() is zero,
   * since we set it that way with gms_hint_menutext_done(), or if this is
   * the first call, then that's its initial value.
   */
  if (!gms_hint_windows_available ())
    {
      gms_hint_menu_print (1, 0, "",
                           GMS_HINT_DEFAULT_WIDTH, GMS_HINT_DEFAULT_HEIGHT);
      gms_hint_menu_print (0, 0, "",
                           GMS_HINT_DEFAULT_WIDTH, GMS_HINT_DEFAULT_HEIGHT);
    }
}

static void
gms_hint_menutext_done (void)
{
  /*
   * Twiddle for non-windowing libraries; 'clear' the main window by writing
   * an empty string to line zero.  For windowing Glk libraries, this function
   * does nothing.
   */
  if (!gms_hint_windows_available ())
    {
      gms_hint_menu_print (0, 0, "",
                           GMS_HINT_DEFAULT_WIDTH, GMS_HINT_DEFAULT_HEIGHT);
    }
}


/*
 * gms_hint_menutext_char_event()
 *
 * Request and return a character event from the hints windows.  In practice,
 * this means either of the hints windows if available, or the main window
 * if not.
 */
static void
gms_hint_menutext_char_event (event_t * event)
{
  assert (event);

  if (gms_hint_windows_available ())
    {
      glk_request_char_event (gms_hint_menu_window);
      glk_request_char_event (gms_hint_text_window);

      gms_event_wait (evtype_CharInput, event);
      assert (event->win == gms_hint_menu_window
              || event->win == gms_hint_text_window);

      glk_cancel_char_event (gms_hint_menu_window);
      glk_cancel_char_event (gms_hint_text_window);
    }
  else
    {
      glk_request_char_event (gms_main_window);
      gms_event_wait (evtype_CharInput, event);
    }
}


/*
 * gms_hint_arrange_windows()
 *
 * Arrange the hints windows so that the hint menu window has the requested
 * number of lines.  Returns the actual hint menu window width and height,
 * or defaults if no hints windows are available.
 */
static void
gms_hint_arrange_windows (int requested_lines, glui32 * width, glui32 * height)
{
  if (gms_hint_windows_available ())
    {
      winid_t parent;

      /* Resize the hint menu window to fit the current hint. */
      parent = glk_window_get_parent (gms_hint_menu_window);
      glk_window_set_arrangement (parent,
                                  winmethod_Above | winmethod_Fixed,
                                  requested_lines, NULL);

      /* Measure, and return the size of the hint menu window. */
      glk_window_get_size (gms_hint_menu_window, width, height);

      /* Clear both the hint menu and the hint text window. */
      glk_window_clear (gms_hint_menu_window);
      glk_window_clear (gms_hint_text_window);
    }
  else
    {
      /*
       * No hints windows, so default width and height.  The hints output
       * functions will cope with this.
       */
      if (width)
        *width = GMS_HINT_DEFAULT_WIDTH;
      if (height)
        *height = GMS_HINT_DEFAULT_HEIGHT;
    }
}


/*
 * gms_hint_display_folder()
 *
 * Update the hints windows for the given folder hint node.
 */
static void
gms_hint_display_folder (const struct ms_hint hints[],
                         const int cursor[], type16 node)
{
  glui32 width, height;
  int line, index;
  assert (hints && cursor);

  /*
   * Arrange windows to suit the hint folder.  For a folder menu window we
   * use one line for each element, three for the controls, and two spacers,
   * making a total of five additional lines.  Width and height receive the
   * actual menu window dimensions.
   */
  gms_hint_arrange_windows (hints[node].elcount + 5, &width, &height);

  /* Paint in the menu header. */
  line = 0;
  gms_hint_menu_header (line++,
                        gms_get_hint_topic (hints, node),
                        width, height);
  gms_hint_menu_justify (line++,
                         " N = next subject  ", "  P = previous ",
                         width, height);
  gms_hint_menu_justify (line++,
                         " RETURN = read subject  ",
                         node == GMS_HINT_ROOT_NODE
                           ? "  Q = resume game " : "  Q = previous menu ",
                         width, height);

  /*
   * Output a blank line, then the menu for the node's folder hint.  The folder
   * text for the selected hint is preceded by a '>' pointer.
   */
  line++;
  for (index = 0; index < hints[node].elcount; index++)
    {
      gms_hint_menu_print (line, 3,
                           index == cursor[node] ? ">" : " ",
                           width, height);
      gms_hint_menu_print (line++, 5,
                           gms_get_hint_content (hints, node, index),
                           width, height);
    }

  /*
   * Terminate with a blank line; using a single space here improves cursor
   * positioning for optimized output libraries (for example, without it,
   * curses output will leave the cursor at the end of the previous line).
   */
  gms_hint_menu_print (line, 0, " ", width, height);
}


/*
 * gms_hint_display_text()
 *
 * Update the hints windows for the given text hint node.
 */
static void
gms_hint_display_text (const struct ms_hint hints[],
                       const int cursor[], type16 node)
{
  glui32 width, height;
  int line, index;
  assert (hints && cursor);

  /*
   * Arrange windows to suit the hint text.  For a hint menu, we use a simple
   * two-line set of controls; everything else is in the hints text window.
   * Width and height receive the actual menu window dimensions.
   */
  gms_hint_arrange_windows (2, &width, &height);

  /* Paint in a short menu header. */
  line = 0;
  gms_hint_menu_header (line++,
                        gms_get_hint_topic (hints, node),
                        width, height);
  gms_hint_menu_justify (line++,
                         " RETURN = read hint  ", "  Q = previous menu ",
                         width, height);

  /*
   * Output hints to the hints text window.  Hints not yet exposed are
   * indicated by the cursor for the hint, and are displayed as a dash.
   */
  gms_hint_text_print ("\n");
  for (index = 0; index < hints[node].elcount; index++)
    {
      char buffer[16];

      snprintf (buffer, sizeof(buffer), "%3d.  ", index + 1);
      gms_hint_text_print (buffer);

      gms_hint_text_print (index < cursor[node]
                           ? gms_get_hint_content (hints, node, index) : "-");
      gms_hint_text_print ("\n");
    }
}


/*
 * gms_hint_display()
 *
 * Display the given hint using the appropriate display function.
 */
static void
gms_hint_display (const struct ms_hint hints[],
                  const int cursor[], type16 node)
{
  assert (hints && cursor);

  switch (hints[node].nodetype)
    {
    case GMS_HINT_TYPE_TEXT:
      gms_hint_display_text (hints, cursor, node);
      break;

    case GMS_HINT_TYPE_FOLDER:
      gms_hint_display_folder (hints, cursor, node);
      break;

    default:
      gms_fatal ("GLK: Invalid hints node type encountered");
      glk_exit ();
    }
}


/*
 * gms_hint_handle_folder()
 *
 * Handle a Glk keycode for the given folder hint.  Return the next node to
 * handle, or the special end-hints on Quit at the root node.
 */
static type16
gms_hint_handle_folder (const struct ms_hint hints[],
                        int cursor[], type16 node, glui32 keycode)
{
  unsigned char response;
  type16 next_node;
  assert (hints && cursor);

  /* Convert key code into a single response character. */
  switch (keycode)
    {
    case keycode_Down:
      response = 'N';
      break;
    case keycode_Up:
      response = 'P';
      break;
    case keycode_Right:
    case keycode_Return:
      response = '\n';
      break;
    case keycode_Left:
    case keycode_Escape:
      response = 'Q';
      break;
    default:
      response = keycode <= UCHAR_MAX ? glk_char_to_upper (keycode) : 0;
      break;
    }

  /*
   * Now handle the response character.  We'll default the next node to be
   * this node, but a response case can change it.
   */
  next_node = node;
  switch (response)
    {
    case 'N':
      /* Advance the hint cursor, wrapping at the folder end. */
      if (cursor[node] < hints[node].elcount - 1)
        cursor[node]++;
      else
        cursor[node] = 0;
      break;

    case 'P':
      /* Regress the hint cursor, wrapping at the folder start. */
      if (cursor[node] > 0)
        cursor[node]--;
      else
        cursor[node] = hints[node].elcount - 1;
      break;

    case '\n':
      /* The next node is the hint node at the cursor position. */
      next_node = hints[node].links[cursor[node]];
      break;

    case 'Q':
      /* If root, we're done; if not, next node is node's parent. */
      next_node = node == GMS_HINT_ROOT_NODE
                  ? GMS_HINTS_DONE : hints[node].parent;
      break;

    default:
      break;
    }

  return next_node;
}


/*
 * gms_hint_handle_text()
 *
 * Handle a Glk keycode for the given text hint.  Return the next node to
 * handle.
 */
static type16
gms_hint_handle_text (const struct ms_hint hints[],
                      int cursor[], type16 node, glui32 keycode)
{
  unsigned char response;
  type16 next_node;
  assert (hints && cursor);

  /* Convert key code into a single response character. */
  switch (keycode)
    {
    case keycode_Right:
    case keycode_Return:
      response = '\n';
      break;
    case keycode_Left:
    case keycode_Escape:
      response = 'Q';
      break;
    default:
      response = keycode <= UCHAR_MAX ? glk_char_to_upper (keycode) : 0;
      break;
    }

  /*
   * Now handle the response character.  We'll default the next node to be
   * this node, but a response case can change it.
   */
  next_node = node;
  switch (response)
    {
    case '\n':
      /* If not at end of the hint, advance the hint cursor. */
      if (cursor[node] < hints[node].elcount)
        cursor[node]++;
      break;

    case 'Q':
      /* Done with this hint node, so next node is its parent. */
      next_node = hints[node].parent;
      break;

    default:
      break;
    }

  return next_node;
}


/*
 * gms_hint_handle()
 *
 * Handle a Glk keycode for the given hint using the appropriate handler
 * function.  Return the next node to handle.
 */
static type16
gms_hint_handle (const struct ms_hint hints[],
                 int cursor[], type16 node, glui32 keycode)
{
  type16 next_node;
  assert (hints && cursor);

  switch (hints[node].nodetype)
    {
    case GMS_HINT_TYPE_TEXT:
      next_node = gms_hint_handle_text (hints, cursor, node, keycode);
      break;

    case GMS_HINT_TYPE_FOLDER:
      next_node = gms_hint_handle_folder (hints, cursor, node, keycode);
      break;

    default:
      gms_fatal ("GLK: Invalid hints node type encountered");
      glk_exit ();
    }

  return next_node;
}


/*
 * ms_showhints()
 *
 * Start game hints.  These are modal, though there's no overriding Glk
 * reason why.  It's just that this matches the way they're implemented by
 * most Inform games.  This may not be the best way of doing help, but at
 * least it's likely to be familiar, and anything more ambitious may be
 * beyond the current Glk capabilities.
 *
 * This function uses CRCs to detect any change of hints data.  Normally,
 * we'd expect none, at least within a given game run, but we can probably
 * handle it okay if it happens.
 */
type8
ms_showhints (struct ms_hint * hints)
{
  static int is_initialized = FALSE;
  static glui32 current_crc = 0;

  type16 hint_count;
  glui32 crc;
  assert (hints);

  /*
   * Find the number of hints in the array.  To do this, we'll visit every
   * node in a tree search, starting at the root, to locate the maximum node
   * number found, then add one to that.  It's a pity that the interpreter
   * doesn't hand us this information directly.
   */
  hint_count = gms_get_hint_max_node (hints, GMS_HINT_ROOT_NODE) + 1;

  /*
   * Calculate a CRC for the hints array data.  If the CRC has changed, or
   * this is the first call, assign a new cursor array.
   */
  crc = gms_get_buffer_crc (hints, hint_count * sizeof (*hints));
  if (crc != current_crc || !is_initialized)
    {
      int bytes;

      /* Allocate new cursors, and set all to zero initial state. */
      free (gms_hint_cursor);
      bytes = hint_count * sizeof (*gms_hint_cursor);
      gms_hint_cursor = gms_malloc (bytes);
      memset (gms_hint_cursor, 0, bytes);

      /*
       * Retain the hints CRC, for later comparisons, and set is_initialized
       * flag.
       */
      current_crc = crc;
      is_initialized = TRUE;
    }

  /*
   * Save the hints array passed in.  This is done here since even if the data
   * remains the same (found by the CRC check above), the pointer to it might
   * have changed.
   */
  gms_hints = hints;

  /*
   * Try to create the hints windows.  If they can't be created, perhaps
   * because the Glk library doesn't support it, the output functions will
   * work around this.
   */
  gms_hint_open ();
  gms_hint_menutext_start ();

  /*
   * Begin hints display at the root node, and navigate until the user exits
   * hints.
   */
  gms_current_hint_node = GMS_HINT_ROOT_NODE;
  while (gms_current_hint_node != GMS_HINTS_DONE)
    {
      event_t event;

      assert (gms_current_hint_node < hint_count);
      gms_hint_display (gms_hints, gms_hint_cursor, gms_current_hint_node);

      /* Get and handle a character key event for hint navigation. */
      gms_hint_menutext_char_event (&event);
      assert (event.type == evtype_CharInput);
      gms_current_hint_node = gms_hint_handle (gms_hints,
                                               gms_hint_cursor,
                                               gms_current_hint_node,
                                               event.val1);
    }

  /* Done with hint windows. */
  gms_hint_menutext_done ();
  gms_hint_close ();

  return GMS_HINT_SUCCESS;
}


/*
 * gms_hint_redraw()
 *
 * Update the hints windows for the current hint.  This function should be
 * called from the event handler on resize events, to repaint the hints
 * display.  It does nothing if no hints windows have been opened, since
 * in this case, there's no resize action required -- either we're not in
 * the hints subsystem, or hints are being displayed in the main game
 * window, for whatever reason.
 */
static void
gms_hint_redraw (void)
{
  if (gms_hint_windows_available ())
    {
      assert (gms_hints && gms_hint_cursor);
      gms_hint_display (gms_hints, gms_hint_cursor, gms_current_hint_node);
    }
}


/*
 * gms_hints_cleanup()
 *
 * Free memory resources allocated by hints functions.  Called on game
 * end.
 */
static void
gms_hints_cleanup (void)
{
  free (gms_hint_cursor);
  gms_hint_cursor = NULL;

  gms_hints = NULL;
  gms_current_hint_node = 0;
}


/*---------------------------------------------------------------------*/
/*  Glk port music functions                                           */
/*---------------------------------------------------------------------*/

#if defined (SPATTERLIGHT)

/*
 * Wonderland has six tunes.  Each is a
 * MIDI file, and Glk plays sounds from files, so a tune is written, the
 * first time the game asks for it, to the end of one temporary file that
 * is kept for the session.
 *
 * A tune is played once.  Whether the original programs repeated it has
 * not been looked into.
 */
enum { GMS_MUSIC_CACHE = 16 };

static struct {
  type32 length, sum;
  glui32 sound;
} gms_music_cache[GMS_MUSIC_CACHE];
static int gms_music_count = 0;
static char gms_music_path[1024];
static schanid_t gms_music_channel = NULL;


/*
 * gms_music_write()
 *
 * Add a tune to the temporary file.  The MIDI file says nothing about how
 * fast it is to be played, so the tempo, in beats a minute, is put in as
 * the first event of the track.  Returns the place and the length of the
 * tune in the file, or FALSE.
 */
static int
gms_music_write (const type8 *midi_data, type32 length, type16 tempo,
                 glui32 *offset, glui32 *file_length)
{
  type8 header[22], event[7];
  type32 track, beat;
  size_t extra = 0;
  long start;
  FILE *stream;

  if (length < sizeof (header) || memcmp (midi_data, "MThd", 4) != 0
      || memcmp (midi_data + 14, "MTrk", 4) != 0)
    return FALSE;

  if (!gms_music_path[0])
    {
      const char *folder = getenv ("TMPDIR");
      int descriptor;

      if (!folder || !folder[0])
        folder = "/tmp";
      snprintf (gms_music_path, sizeof (gms_music_path),
                "%s%smagneticmusicXXXXXX.mid", folder,
                folder[strlen (folder) - 1] == '/' ? "" : "/");
      descriptor = mkstemps (gms_music_path, 4);
      if (descriptor < 0)
        {
          gms_music_path[0] = '\0';
          return FALSE;
        }
      close (descriptor);
    }

  memcpy (header, midi_data, sizeof (header));
  if (tempo > 0)
    {
      /* Set tempo: the length of a beat in microseconds. */
      beat = 60000000 / tempo;
      event[0] = 0x00;
      event[1] = 0xff;
      event[2] = 0x51;
      event[3] = 0x03;
      event[4] = (beat >> 16) & 0xff;
      event[5] = (beat >> 8) & 0xff;
      event[6] = beat & 0xff;
      extra = sizeof (event);

      track = ((type32) header[18] << 24 | (type32) header[19] << 16
               | (type32) header[20] << 8 | header[21]) + extra;
      header[18] = (track >> 24) & 0xff;
      header[19] = (track >> 16) & 0xff;
      header[20] = (track >> 8) & 0xff;
      header[21] = track & 0xff;
    }

  stream = fopen (gms_music_path, "ab");
  if (!stream)
    return FALSE;
  fseek (stream, 0, SEEK_END);
  start = ftell (stream);
  if (start < 0
      || fwrite (header, 1, sizeof (header), stream) != sizeof (header)
      || fwrite (event, 1, extra, stream) != extra
      || fwrite (midi_data + sizeof (header), 1, length - sizeof (header),
                 stream) != length - sizeof (header))
    {
      fclose (stream);
      return FALSE;
    }
  if (fclose (stream) != 0)
    return FALSE;

  *offset = (glui32) start;
  *file_length = length + (glui32) extra;
  return TRUE;
}


/*
 * gms_music_sound()
 *
 * Return the Glk sound for a tune, making it if this is the first time
 * the tune is asked for, or 0 if there is none to be had.
 */
static glui32
gms_music_sound (const type8 *midi_data, type32 length, type16 tempo)
{
  type32 sum = tempo, index;
  glui32 offset, file_length, sound;
  int entry;

  for (index = 0; index < length; index++)
    sum = sum * 31 + midi_data[index];

  for (entry = 0; entry < gms_music_count; entry++)
    {
      if (gms_music_cache[entry].length == length
          && gms_music_cache[entry].sum == sum)
        return gms_music_cache[entry].sound;
    }

  if (!gms_music_write (midi_data, length, tempo, &offset, &file_length))
    return 0;
  sound = gli_add_resource_from_path (giblorb_ID_Snd, gms_music_path,
                                      offset, file_length);
  if (sound != 0 && gms_music_count < GMS_MUSIC_CACHE)
    {
      gms_music_cache[gms_music_count].length = length;
      gms_music_cache[gms_music_count].sum = sum;
      gms_music_cache[gms_music_count].sound = sound;
      gms_music_count++;
    }
  return sound;
}


/*
 * The Amiga's title music: the tune that The Pawn, Jinxter, Corruption and
 * Fish! play while their title picture is up.  The loader makes a WAV file
 * of it, by running the program that played it.  The tunes have no end:
 * each plays up to some point and then goes back, not always to the start.
 * So the file is written out as two, one after the other: what comes
 * before the place the tune goes back to, played once, and the rest,
 * played round and round after it until the key is pressed.
 */
enum { GMS_TITLE_MUSIC_NOTIFY = 0x7469746c, GMS_WAV_HEADER = 44 };

static char gms_title_music_path[1024];
static glui32 gms_title_music_round = 0;
static int gms_title_music_playing = FALSE;


/*
 * gms_title_music_part()
 *
 * Write a part of the sound of a WAV file as a WAV file of its own, and
 * make a Glk sound of it.
 */
static glui32
gms_title_music_part (FILE *stream, const type8 *wav, type32 from, type32 to)
{
  type8 header[GMS_WAV_HEADER];
  type32 length = to - from, riff = length + GMS_WAV_HEADER - 8;
  long start = ftell (stream);
  int index;

  memcpy (header, wav, sizeof (header));
  for (index = 0; index < 4; index++)
    {
      header[4 + index] = (type8) (riff >> (8 * index));
      header[40 + index] = (type8) (length >> (8 * index));
    }
  if (start < 0 || fwrite (header, 1, sizeof (header), stream) != sizeof (header)
      || fwrite (wav + from, 1, length, stream) != length
      || fflush (stream) != 0)
    return 0;
  return gli_add_resource_from_path (giblorb_ID_Snd, gms_title_music_path,
                                     (glui32) start,
                                     length + GMS_WAV_HEADER);
}


/*
 * gms_title_music_start()
 *
 * Start the title music of the game, if it has any.  Making it takes a
 * second or so.
 */
static void
gms_title_music_start (const struct ms_loaded_game *game)
{
  const char *folder = getenv ("TMPDIR");
  type32 length, repeat;
  type8 *wav;
  glui32 once = 0, round = 0;
  int descriptor;
  FILE *stream;

  if (!game->music_disk || !glk_gestalt (gestalt_Sound, 0)
      || !glk_gestalt (gestalt_Sound2, 0))
    return;
  wav = ms_title_music (game, &length, &repeat);
  if (!wav)
    return;
  if (length <= GMS_WAV_HEADER || (repeat != 0 && repeat < GMS_WAV_HEADER)
      || repeat >= length)
    {
      free (wav);
      return;
    }

  if (!folder || !folder[0])
    folder = "/tmp";
  snprintf (gms_title_music_path, sizeof (gms_title_music_path),
            "%s%smagnetictitleXXXXXX.wav", folder,
            folder[strlen (folder) - 1] == '/' ? "" : "/");
  descriptor = mkstemps (gms_title_music_path, 4);
  stream = descriptor < 0 ? NULL : fdopen (descriptor, "wb");
  if (!stream)
    {
      if (descriptor >= 0)
        close (descriptor);
      gms_title_music_path[0] = '\0';
      free (wav);
      return;
    }

  if (repeat == 0)
    once = gms_title_music_part (stream, wav, GMS_WAV_HEADER, length);
  else
    {
      if (repeat > GMS_WAV_HEADER)
        once = gms_title_music_part (stream, wav, GMS_WAV_HEADER, repeat);
      round = gms_title_music_part (stream, wav, repeat, length);
    }
  fclose (stream);
  free (wav);

  if (!gms_music_channel)
    gms_music_channel = glk_schannel_create (0);
  if (!gms_music_channel || (once == 0 && round == 0))
    return;
  gms_title_music_round = round;
  gms_title_music_playing = TRUE;
  if (once != 0)
    glk_schannel_play_ext (gms_music_channel, once, 1,
                           round != 0 ? GMS_TITLE_MUSIC_NOTIFY : 0);
  else
    glk_schannel_play_ext (gms_music_channel, round, (glui32) -1, 0);
}


/*
 * gms_title_music_notify()
 *
 * A sound has ended.  If it is the first part of the title music, go on
 * with the part that goes round.
 */
static void
gms_title_music_notify (const event_t *event)
{
  if (event->val2 == GMS_TITLE_MUSIC_NOTIFY && gms_title_music_playing
      && gms_title_music_round != 0)
    glk_schannel_play_ext (gms_music_channel, gms_title_music_round,
                           (glui32) -1, 0);
}


/*
 * gms_title_music_stop()
 *
 * Stop the title music and remove its file.
 */
static void
gms_title_music_stop (void)
{
  if (gms_title_music_playing)
    glk_schannel_stop (gms_music_channel);
  gms_title_music_playing = FALSE;
  gms_title_music_round = 0;
  if (gms_title_music_path[0])
    remove (gms_title_music_path);
  gms_title_music_path[0] = '\0';
}

#endif


/*
 * ms_playmusic()
 *
 * Play a tune, or with no tune stop the one that is playing.
 */
void ms_playmusic(type8 * midi_data, type32 length, type16 tempo)
{
#if defined (SPATTERLIGHT)
  glui32 sound;

  if (!glk_gestalt (gestalt_Sound, 0))
    return;

  if (!midi_data)
    {
      if (gms_music_channel)
        glk_schannel_stop (gms_music_channel);
      return;
    }

  sound = gms_music_sound (midi_data, length, tempo);
  if (sound == 0)
    return;
  if (!gms_music_channel)
    gms_music_channel = glk_schannel_create (0);
  if (gms_music_channel)
    glk_schannel_play (gms_music_channel, sound);
#endif
}


/*---------------------------------------------------------------------*/
/*  Glk command escape functions                                       */
/*---------------------------------------------------------------------*/

/*
 * gms_command_undo()
 *
 * Stub function for the undo command.  The real work is to return the
 * undo code to the input functions.
 */
static void
gms_command_undo (const char *argument)
{
  assert (argument);
}


/*
 * gms_command_script()
 *
 * Turn game output scripting (logging) on and off.
 */
static void
gms_command_script (const char *argument)
{
  assert (argument);

  if (gms_strcasecmp (argument, "on") == 0)
    {
      frefid_t fileref;

      if (gms_transcript_stream)
        {
          gms_normal_string ("Glk transcript is already on.\n");
          return;
        }

      fileref = glk_fileref_create_by_prompt (fileusage_Transcript
                                              | fileusage_TextMode,
                                              filemode_WriteAppend, 0);
      if (!fileref)
        {
          gms_standout_string ("Glk transcript failed.\n");
          return;
        }

      gms_transcript_stream = glk_stream_open_file (fileref,
                                                     filemode_WriteAppend, 0);
      glk_fileref_destroy (fileref);
      if (!gms_transcript_stream)
        {
          gms_standout_string ("Glk transcript failed.\n");
          return;
        }

      glk_window_set_echo_stream (gms_main_window, gms_transcript_stream);

      gms_normal_string ("Glk transcript is now on.\n");
    }

  else if (gms_strcasecmp (argument, "off") == 0)
    {
      if (!gms_transcript_stream)
        {
          gms_normal_string ("Glk transcript is already off.\n");
          return;
        }

      glk_stream_close (gms_transcript_stream, NULL);
      gms_transcript_stream = NULL;

      glk_window_set_echo_stream (gms_main_window, NULL);

      gms_normal_string ("Glk transcript is now off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk transcript is ");
      gms_normal_string (gms_transcript_stream ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("Glk transcript can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_inputlog()
 *
 * Turn game input logging on and off.
 */
static void
gms_command_inputlog (const char *argument)
{
  assert (argument);

  if (gms_strcasecmp (argument, "on") == 0)
    {
      frefid_t fileref;

      if (gms_inputlog_stream)
        {
          gms_normal_string ("Glk input logging is already on.\n");
          return;
        }

      fileref = glk_fileref_create_by_prompt (fileusage_InputRecord
                                              | fileusage_BinaryMode,
                                              filemode_WriteAppend, 0);
      if (!fileref)
        {
          gms_standout_string ("Glk input logging failed.\n");
          return;
        }

      gms_inputlog_stream = glk_stream_open_file (fileref,
                                                   filemode_WriteAppend, 0);
      glk_fileref_destroy (fileref);
      if (!gms_inputlog_stream)
        {
          gms_standout_string ("Glk input logging failed.\n");
          return;
        }

      gms_normal_string ("Glk input logging is now on.\n");
    }

  else if (gms_strcasecmp (argument, "off") == 0)
    {
      if (!gms_inputlog_stream)
        {
          gms_normal_string ("Glk input logging is already off.\n");
          return;
        }

      glk_stream_close (gms_inputlog_stream, NULL);
      gms_inputlog_stream = NULL;

      gms_normal_string ("Glk input log is now off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk input logging is ");
      gms_normal_string (gms_inputlog_stream ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("Glk input logging can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_readlog()
 *
 * Set the game input log, to read input from a file.
 */
static void
gms_command_readlog (const char *argument)
{
  assert (argument);

  if (gms_strcasecmp (argument, "on") == 0)
    {
      frefid_t fileref;

      if (gms_readlog_stream)
        {
          gms_normal_string ("Glk read log is already on.\n");
          return;
        }

      fileref = glk_fileref_create_by_prompt (fileusage_InputRecord
                                              | fileusage_BinaryMode,
                                              filemode_Read, 0);
      if (!fileref)
        {
          gms_standout_string ("Glk read log failed.\n");
          return;
        }

      if (!glk_fileref_does_file_exist (fileref))
        {
          glk_fileref_destroy (fileref);
          gms_standout_string ("Glk read log failed.\n");
          return;
        }

      gms_readlog_stream = glk_stream_open_file (fileref, filemode_Read, 0);
      glk_fileref_destroy (fileref);
      if (!gms_readlog_stream)
        {
          gms_standout_string ("Glk read log failed.\n");
          return;
        }

      gms_normal_string ("Glk read log is now on.\n");
    }

  else if (gms_strcasecmp (argument, "off") == 0)
    {
      if (!gms_readlog_stream)
        {
          gms_normal_string ("Glk read log is already off.\n");
          return;
        }

      glk_stream_close (gms_readlog_stream, NULL);
      gms_readlog_stream = NULL;

      gms_normal_string ("Glk read log is now off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk read log is ");
      gms_normal_string (gms_readlog_stream ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("Glk read log can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_abbreviations()
 *
 * Turn abbreviation expansions on and off.
 */
static void
gms_command_abbreviations (const char *argument)
{
  assert (argument);

  if (gms_strcasecmp (argument, "on") == 0)
    {
      if (gms_abbreviations_enabled)
        {
          gms_normal_string ("Glk abbreviation expansions are already on.\n");
          return;
        }

      gms_abbreviations_enabled = TRUE;
      gms_normal_string ("Glk abbreviation expansions are now on.\n");
    }

  else if (gms_strcasecmp (argument, "off") == 0)
    {
      if (!gms_abbreviations_enabled)
        {
          gms_normal_string ("Glk abbreviation expansions are already off.\n");
          return;
        }

      gms_abbreviations_enabled = FALSE;
      gms_normal_string ("Glk abbreviation expansions are now off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk abbreviation expansions are ");
      gms_normal_string (gms_abbreviations_enabled ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("Glk abbreviation expansions can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_graphics()
 *
 * Enable or disable graphics more permanently than is done by the main
 * interpreter.  Also, print out a few brief details about the graphics
 * state of the program.
 */
static void
gms_command_graphics (const char *argument)
{
  assert (argument);

  if (!gms_graphics_possible)
    {
      gms_normal_string ("Glk graphics are not available.\n");
      return;
    }

  if (gms_strcasecmp (argument, "on") == 0)
    {
      if (gms_graphics_enabled)
        {
          gms_normal_string ("Glk graphics are already on.\n");
          return;
        }

      gms_graphics_enabled = TRUE;

      /* If a picture is loaded, call the restart function to repaint it. */
      if (gms_graphics_picture_is_available ())
        {
          if (!gms_graphics_open ())
            {
              gms_normal_string ("Glk graphics error.\n");
              return;
            }
          gms_graphics_restart ();
        }

      gms_normal_string ("Glk graphics are now on.\n");
    }

  else if (gms_strcasecmp (argument, "off") == 0)
    {
      if (!gms_graphics_enabled)
        {
          gms_normal_string ("Glk graphics are already off.\n");
          return;
        }

      /*
       * Set graphics to disabled, and stop any graphics processing.  Close
       * the graphics window.
       */
      gms_graphics_enabled = FALSE;
      gms_graphics_stop ();
      gms_graphics_close ();

      gms_normal_string ("Glk graphics are now off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk graphics are available,");
      gms_normal_string (gms_graphics_enabled
                         ? " and enabled.\n" : " but disabled.\n");

      if (gms_graphics_picture_is_available ())
        {
          int width, height, is_animated;

          if (gms_graphics_get_picture_details (&width, &height, &is_animated))
            {
              char buffer[16];

              gms_normal_string ("There is ");
              gms_normal_string (is_animated ? "an animated" : "a");
              gms_normal_string (" picture loaded, ");

              snprintf (buffer, sizeof(buffer), "%d", width);
              gms_normal_string (buffer);
              gms_normal_string (" by ");

              snprintf (buffer, sizeof(buffer), "%d", height);
              gms_normal_string (buffer);

              gms_normal_string (" pixels.\n");
            }
        }

      if (!gms_graphics_interpreter_enabled ())
        gms_normal_string ("Interpreter graphics are disabled.\n");

      if (gms_graphics_enabled && gms_graphics_are_displayed ())
        {
          int color_count, is_active;
          const char *gamma;

          if (gms_graphics_get_rendering_details (&gamma, &color_count,
                                                  &is_active))
            {
              char buffer[16];

              gms_normal_string ("Graphics are ");
              gms_normal_string (is_active ? "active, " : "displayed, ");

              snprintf (buffer, sizeof(buffer), "%d", color_count);
              gms_normal_string (buffer);
              gms_normal_string (" colours");

              if (gms_gamma_mode == GAMMA_OFF)
                gms_normal_string (", without gamma correction");
              else
                {
                  gms_normal_string (", with gamma ");
                  gms_normal_string (gamma);
                  gms_normal_string (" correction");
                }
              gms_normal_string (".\n");
            }
          else
            gms_normal_string ("Graphics are being displayed.\n");
        }

      if (gms_graphics_enabled && !gms_graphics_are_displayed ())
        gms_normal_string ("Graphics are not being displayed.\n");
    }

  else
    {
      gms_normal_string ("Glk graphics can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_gamma()
 *
 * Enable or disable picture gamma corrections.
 */
static void
gms_command_gamma (const char *argument)
{
  assert (argument);

  if (!gms_graphics_possible)
    {
      gms_normal_string ("Glk automatic gamma correction is not available.\n");
      return;
    }

  if (gms_strcasecmp (argument, "high") == 0)
    {
      if (gms_gamma_mode == GAMMA_HIGH)
        {
          gms_normal_string ("Glk automatic gamma correction mode is"
                             " already 'high'.\n");
          return;
        }

      gms_gamma_mode = GAMMA_HIGH;
      gms_graphics_restart ();

      gms_normal_string ("Glk automatic gamma correction mode is"
                         " now 'high'.\n");
    }

  else if (gms_strcasecmp (argument, "normal") == 0
           || gms_strcasecmp (argument, "on") == 0)
    {
      if (gms_gamma_mode == GAMMA_NORMAL)
        {
          gms_normal_string ("Glk automatic gamma correction mode is"
                             " already 'normal'.\n");
          return;
        }

      gms_gamma_mode = GAMMA_NORMAL;
      gms_graphics_restart ();

      gms_normal_string ("Glk automatic gamma correction mode is"
                         " now 'normal'.\n");
    }

  else if (gms_strcasecmp (argument, "none") == 0
           || gms_strcasecmp (argument, "off") == 0)
    {
      if (gms_gamma_mode == GAMMA_OFF)
        {
          gms_normal_string ("Glk automatic gamma correction mode is"
                             " already 'off'.\n");
          return;
        }

      gms_gamma_mode = GAMMA_OFF;
      gms_graphics_restart ();

      gms_normal_string ("Glk automatic gamma correction mode is"
                         " now 'off'.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk automatic gamma correction mode is '");
      switch (gms_gamma_mode)
        {
        case GAMMA_OFF:
          gms_normal_string ("off");
          break;
        case GAMMA_NORMAL:
          gms_normal_string ("normal");
          break;
        case GAMMA_HIGH:
          gms_normal_string ("high");
          break;
        }
      gms_normal_string ("'.\n");
    }

  else
    {
      gms_normal_string ("Glk automatic gamma correction mode can be ");
      gms_standout_string ("high");
      gms_normal_string (", ");
      gms_standout_string ("normal");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * Set while "glk summary" asks each command for its setting by giving it
 * an empty argument.  The compass, items and map commands otherwise take a missing
 * argument for "on".
 */
static int gms_summarising = FALSE;


/*
 * gms_command_compass()
 *
 * Show or hide the compass in the status window.  With no argument, show
 * it.
 */
static void
gms_command_compass (const char *argument)
{
  assert (argument);

  if (strlen (argument) == 0 && !gms_summarising)
    argument = "on";

  if (!gms_status_window)
    {
      gms_normal_string ("The Glk compass is not available.\n");
      return;
    }

  if (gms_strcasecmp (argument, "on") == 0
      || gms_strcasecmp (argument, "off") == 0)
    {
      int enable = gms_strcasecmp (argument, "on") == 0;

      if (gms_compass_enabled == enable)
        {
          gms_normal_string ("The Glk compass is already ");
          gms_normal_string (enable ? "on.\n" : "off.\n");
          return;
        }

      gms_compass_enabled = enable;
      gms_compass_arrange ();

      gms_normal_string ("The Glk compass is now ");
      gms_normal_string (enable ? "on.\n" : "off.\n");
      if (enable && !gms_compass_known)
        {
          gms_normal_string ("It appears once the game reports a room's"
                             " exits; only Wonderland and the Magnetic"
                             " Scrolls Collection games do.\n");
        }
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("The Glk compass is ");
      gms_normal_string (gms_compass_enabled ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("The Glk compass can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_items()
 *
 * Show or hide the items window.  With no argument, show it.
 */
static void
gms_command_items (const char *argument)
{
  assert (argument);

  if (strlen (argument) == 0 && !gms_summarising)
    argument = "on";

  if (!gms_items_possible ())
    {
      gms_normal_string ("The Glk items window is not available; only"
                         " Wonderland and the Magnetic Scrolls Collection"
                         " games have one.\n");
      return;
    }

  if (gms_strcasecmp (argument, "on") == 0
      || gms_strcasecmp (argument, "off") == 0)
    {
      int enable = gms_strcasecmp (argument, "on") == 0;

      if (gms_items_enabled == enable)
        {
          gms_normal_string ("The Glk items window is already ");
          gms_normal_string (enable ? "on.\n" : "off.\n");
          return;
        }

      gms_items_enabled = enable;
      gms_items_arrange ();

      gms_normal_string ("The Glk items window is now ");
      gms_normal_string (enable ? "on.\n" : "off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("The Glk items window is ");
      gms_normal_string (gms_items_enabled ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("The Glk items window can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_map()
 *
 * Show or hide the map.  With no argument, show it.
 */
static void
gms_command_map (const char *argument)
{
  assert (argument);

  if (strlen (argument) == 0 && !gms_summarising)
    argument = "on";

  if (!gms_map_possible ())
    {
      gms_normal_string ("The Glk map is not available; only Wonderland"
                         " and the games of the Magnetic Scrolls Collection"
                         " have one, and it needs graphics.\n");
      return;
    }

  if (gms_strcasecmp (argument, "on") == 0
      || gms_strcasecmp (argument, "off") == 0)
    {
      int enable = gms_strcasecmp (argument, "on") == 0;

      if (gms_map_enabled == enable)
        {
          gms_normal_string ("The Glk map is already ");
          gms_normal_string (enable ? "on.\n" : "off.\n");
          return;
        }

      gms_map_enabled = enable;
      gms_map_arrange ();

      gms_normal_string ("The Glk map is now ");
      gms_normal_string (enable ? "on.\n" : "off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("The Glk map is ");
      gms_normal_string (gms_map_enabled ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("The Glk map can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_animations()
 *
 * Enable or disable picture animations.
 */
static void
gms_command_animations (const char *argument)
{
  assert (argument);

  if (!gms_graphics_possible)
    {
      gms_normal_string ("Glk graphics animations are not available.\n");
      return;
    }

  if (gms_strcasecmp (argument, "on") == 0)
    {
      int is_animated;

      if (gms_animation_enabled)
        {
          gms_normal_string ("Glk graphics animations are already on.\n");
          return;
        }

      /*
       * Set animation to on, and restart graphics if the current picture
       * is animated; if it isn't, we can leave it displayed as is, since
       * changing animation mode doesn't affect this picture.
       */
      gms_animation_enabled = TRUE;
      if (gms_graphics_get_picture_details (NULL, NULL, &is_animated))
        {
          if (is_animated)
            gms_graphics_restart ();
        }

      gms_normal_string ("Glk graphics animations are now on.\n");
    }

  else if (gms_strcasecmp (argument, "off") == 0)
    {
      int is_animated;

      if (!gms_animation_enabled)
        {
          gms_normal_string ("Glk graphics animations are already off.\n");
          return;
        }

      gms_animation_enabled = FALSE;
      if (gms_graphics_get_picture_details (NULL, NULL, &is_animated))
        {
          if (is_animated)
            gms_graphics_restart ();
        }

      gms_normal_string ("Glk graphics animations are now off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk graphics animations are ");
      gms_normal_string (gms_animation_enabled ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("Glk graphics animations can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_prompts()
 *
 * Turn the extra "> " prompt output on and off.
 */
static void
gms_command_prompts (const char *argument)
{
  assert (argument);

  if (gms_strcasecmp (argument, "on") == 0)
    {
      if (gms_prompt_enabled)
        {
          gms_normal_string ("Glk extra prompts are already on.\n");
          return;
        }

      gms_prompt_enabled = TRUE;
      gms_normal_string ("Glk extra prompts are now on.\n");

      /* Check for a game prompt to clear the flag. */
      gms_game_prompted ();
    }

  else if (gms_strcasecmp (argument, "off") == 0)
    {
      if (!gms_prompt_enabled)
        {
          gms_normal_string ("Glk extra prompts are already off.\n");
          return;
        }

      gms_prompt_enabled = FALSE;
      gms_normal_string ("Glk extra prompts are now off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk extra prompts are ");
      gms_normal_string (gms_prompt_enabled ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("Glk extra prompts can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_print_version_number()
 * gms_command_version()
 *
 * Print out the Glk library version number.
 */
static void
gms_command_print_version_number (glui32 version)
{
  char buffer[64];

  snprintf (buffer, sizeof(buffer), "%lu.%lu.%lu",
#ifdef GARGLK
          (unsigned long) version >> 16,
          (unsigned long) (version >> 8) & 0xff,
          (unsigned long) version & 0xff);
#else
           version >> 16, (version >> 8) & 0xff, version & 0xff);
#endif
  gms_normal_string (buffer);
}

static void
gms_command_version (const char *argument)
{
  glui32 version;
  assert (argument);

  gms_normal_string ("This is version ");
  gms_command_print_version_number (GMS_PORT_VERSION);
  gms_normal_string (" of the Glk Magnetic port.\n");

  version = glk_gestalt (gestalt_Version, 0);
  gms_normal_string ("The Glk library version is ");
  gms_command_print_version_number (version);
  gms_normal_string (".\n");
}


/*
 * gms_command_commands()
 *
 * Turn command escapes off.  Once off, there's no way to turn them back on.
 * Commands must be on already to enter this function.
 */
static void
gms_command_commands (const char *argument)
{
  assert (argument);

  if (gms_strcasecmp (argument, "on") == 0)
    {
      gms_normal_string ("Glk commands are already on.\n");
    }

  else if (gms_strcasecmp (argument, "off") == 0)
    {
      gms_commands_enabled = FALSE;
      gms_normal_string ("Glk commands are now off.\n");
    }

  else if (strlen (argument) == 0)
    {
      gms_normal_string ("Glk commands are ");
      gms_normal_string (gms_commands_enabled ? "on" : "off");
      gms_normal_string (".\n");
    }

  else
    {
      gms_normal_string ("Glk commands can be ");
      gms_standout_string ("on");
      gms_normal_string (", or ");
      gms_standout_string ("off");
      gms_normal_string (".\n");
    }
}


/*
 * gms_command_license()
 *
 * Print licensing terms.
 */
static void
gms_command_license (const char *argument)
{
  assert (argument);

  gms_normal_string ("This program is free software; you can redistribute it"
                      " and/or modify it under the terms of version 2 of the"
                      " GNU General Public License as published by the Free"
                      " Software Foundation.\n\n");

  gms_normal_string ("This program is distributed in the hope that it will be"
                      " useful, but ");
  gms_standout_string ("WITHOUT ANY WARRANTY");
  gms_normal_string ("; without even the implied warranty of ");
  gms_standout_string ("MERCHANTABILITY");
  gms_normal_string (" or ");
  gms_standout_string ("FITNESS FOR A PARTICULAR PURPOSE");
  gms_normal_string (".  See the GNU General Public License for more"
                      " details.\n\n");

  gms_normal_string ("You should have received a copy of the GNU General"
                      " Public License along with this program; if not, write"
                      " to the Free Software Foundation, Inc., 59 Temple"
                      " Place, Suite 330, Boston, MA  02111-1307 USA\n\n");

  gms_normal_string ("Please report any bugs, omissions, or misfeatures to ");
  gms_standout_string ("simon_baldwin@yahoo.com");
  gms_normal_string (".\n");
}


/* Glk subcommands and handler functions. */
typedef const struct
{
  const char * const command;                     /* Glk subcommand. */
  void (* const handler) (const char *argument);  /* Subcommand handler. */
  const int takes_argument;                       /* Argument flag. */
  const int undo_return;                          /* "Undo" return value. */
} gms_command_t;
typedef gms_command_t *gms_commandref_t;

static void gms_command_summary (const char *argument);
static void gms_command_help (const char *argument);

static gms_command_t GMS_COMMAND_TABLE[] = {
  {"summary",        gms_command_summary,        FALSE, FALSE},
  {"undo",           gms_command_undo,           FALSE, TRUE},
  {"script",         gms_command_script,         TRUE,  FALSE},
  {"inputlog",       gms_command_inputlog,       TRUE,  FALSE},
  {"readlog",        gms_command_readlog,        TRUE,  FALSE},
  {"abbreviations",  gms_command_abbreviations,  TRUE,  FALSE},
  {"graphics",       gms_command_graphics,       TRUE,  FALSE},
  {"gamma",          gms_command_gamma,          TRUE,  FALSE},
  {"animations",     gms_command_animations,     TRUE,  FALSE},
  {"compass",        gms_command_compass,        TRUE,  FALSE},
  {"items",          gms_command_items,          TRUE,  FALSE},
  {"map",            gms_command_map,            TRUE,  FALSE},
  {"prompts",        gms_command_prompts,        TRUE,  FALSE},
  {"version",        gms_command_version,        FALSE, FALSE},
  {"commands",       gms_command_commands,       TRUE,  FALSE},
  {"license",        gms_command_license,        FALSE, FALSE},
  {"help",           gms_command_help,           TRUE,  FALSE},
  {NULL, NULL, FALSE, FALSE}
};


/*
 * gms_command_summary()
 *
 * Report all current Glk settings.
 */
static void
gms_command_summary (const char *argument)
{
  gms_commandref_t entry;
  assert (argument);

  /*
   * Call handlers that have status to report with an empty argument,
   * prompting each to print its current setting.
   */
  for (entry = GMS_COMMAND_TABLE; entry->command; entry++)
    {
      if (entry->handler == gms_command_summary
            || entry->handler == gms_command_undo
            || entry->handler == gms_command_license
            || entry->handler == gms_command_help)
        continue;

      gms_summarising = TRUE;
      entry->handler ("");
      gms_summarising = FALSE;
    }
}


/*
 * gms_command_help()
 *
 * Document the available Glk commands.
 */
static void
gms_command_help (const char *command)
{
  gms_commandref_t entry, matched;
  assert (command);

  if (strlen (command) == 0)
    {
      gms_normal_string ("Glk commands are");
      for (entry = GMS_COMMAND_TABLE; entry->command; entry++)
        {
          gms_commandref_t next;

          next = entry + 1;
          gms_normal_string (next->command ? " " : " and ");
          gms_standout_string (entry->command);
          gms_normal_string (next->command ? "," : ".\n\n");
        }

      gms_normal_string ("Glk commands may be abbreviated, as long as"
                          " the abbreviation is unambiguous.  Use ");
      gms_standout_string ("glk help");
      gms_normal_string (" followed by a Glk command name for help on that"
                          " command.\n");
      return;
    }

  matched = NULL;
  for (entry = GMS_COMMAND_TABLE; entry->command; entry++)
    {
      if (gms_strncasecmp (command, entry->command, strlen (command)) == 0)
        {
          if (matched)
            {
              gms_normal_string ("The Glk command ");
              gms_standout_string (command);
              gms_normal_string (" is ambiguous.  Try ");
              gms_standout_string ("glk help");
              gms_normal_string (" for more information.\n");
              return;
            }
          matched = entry;
        }
    }
  if (!matched)
    {
      gms_normal_string ("The Glk command ");
      gms_standout_string (command);
      gms_normal_string (" is not valid.  Try ");
      gms_standout_string ("glk help");
      gms_normal_string (" for more information.\n");
      return;
    }

  if (matched->handler == gms_command_summary)
    {
      gms_normal_string ("Prints a summary of all the current Glk Magnetic"
                          " settings.\n");
    }

  else if (matched->handler == gms_command_undo)
    {
      gms_normal_string ("Undoes a single game turn; give it again to go"
                         " back further.\n\nEquivalent to the"
                         " standalone game 'undo' command.\n");
    }

  else if (matched->handler == gms_command_script)
    {
      gms_normal_string ("Logs the game's output to a file.\n\nUse ");
      gms_standout_string ("glk script on");
      gms_normal_string (" to begin logging game output, and ");
      gms_standout_string ("glk script off");
      gms_normal_string (" to end it.  Glk Magnetic will ask you for a file"
                          " when you turn scripts on.\n");
    }

  else if (matched->handler == gms_command_inputlog)
    {
      gms_normal_string ("Records the commands you type into a game.\n\nUse ");
      gms_standout_string ("glk inputlog on");
      gms_normal_string (", to begin recording your commands, and ");
      gms_standout_string ("glk inputlog off");
      gms_normal_string (" to turn off input logs.  You can play back"
                          " recorded commands into a game with the ");
      gms_standout_string ("glk readlog");
      gms_normal_string (" command.\n");
    }

  else if (matched->handler == gms_command_readlog)
    {
      gms_normal_string ("Plays back commands recorded with ");
      gms_standout_string ("glk inputlog on");
      gms_normal_string (".\n\nUse ");
      gms_standout_string ("glk readlog on");
      gms_normal_string (".  Command play back stops at the end of the"
                          " file.  You can also play back commands from a"
                          " text file created using any standard editor.\n");
    }

  else if (matched->handler == gms_command_abbreviations)
    {
      gms_normal_string ("Controls abbreviation expansion.\n\nGlk Magnetic"
                          " automatically expands several standard single"
                          " letter abbreviations for you; for example, \"x\""
                          " becomes \"examine\".  Use ");
      gms_standout_string ("glk abbreviations on");
      gms_normal_string (" to turn this feature on, and ");
      gms_standout_string ("glk abbreviations off");
      gms_normal_string (" to turn it off.  While the feature is on, you"
                          " can bypass abbreviation expansion for an"
                          " individual game command by prefixing it with a"
                          " single quote.\n");
    }

  else if (matched->handler == gms_command_graphics)
    {
      gms_normal_string ("Turns interpreter graphics on and off.\n\nUse ");
      gms_standout_string ("glk graphics on");
      gms_normal_string (" to enable interpreter graphics, and ");
      gms_standout_string ("glk graphics off");
      gms_normal_string (" to turn graphics off and close the graphics window."
                         "  This control works slightly differently to the"
                         " 'graphics' command in Magnetic Windows and Magnetic"
                         " Scrolls games themselves; the game's 'graphics'"
                         " command may disable new images, but leave old ones"
                         " displayed.  For graphics to be displayed, they"
                         " must be turned on in both the game and the"
                         " interpreter.\n");
    }

  else if (matched->handler == gms_command_gamma)
    {
      gms_normal_string ("Sets the level of automatic gamma correction applied"
                         " to game graphics.\n\nUse ");
      gms_standout_string ("glk gamma normal");
      gms_normal_string (" to set moderate automatic colour contrast"
                         " correction, ");
      gms_standout_string ("glk gamma high");
      gms_normal_string (" to set high automatic colour contrast correction,"
                         " or ");
      gms_standout_string ("glk gamma off");
      gms_normal_string (" to turn off all automatic gamma correction.\n");
    }

  else if (matched->handler == gms_command_items)
    {
      gms_normal_string ("Shows or hides the items window.\n\nUse ");
      gms_standout_string ("glk items on");
      gms_normal_string (", or just ");
      gms_standout_string ("glk items");
      gms_normal_string (", to list what you carry and wear and what is in"
                         " the room in a window at the right, or ");
      gms_standout_string ("glk items off");
      gms_normal_string (" to close it.  The game's own CARRIED and"
                         " ROOM_ITEMS commands do the same.  Only Wonderland"
                         " and the games of the Magnetic Scrolls Collection"
                         " have item lists.  Where the Glk library allows,"
                         " clicking a name examines the thing.\n");
    }

  else if (matched->handler == gms_command_map)
    {
      gms_normal_string ("Shows or hides the map.\n\nUse ");
      gms_standout_string ("glk map on");
      gms_normal_string (", or just ");
      gms_standout_string ("glk map");
      gms_normal_string (", to open a window at the right that draws the"
                         " rooms you have been to on the current level and"
                         " their exits, with a frame around the room you"
                         " are in and the names of the areas, or ");
      gms_standout_string ("glk map off");
      gms_normal_string (" to close it.  The game's own MAP command does"
                         " the same.  Only Wonderland and the games of the"
                         " Magnetic Scrolls Collection have a map.\n");
    }

  else if (matched->handler == gms_command_compass)
    {
      gms_normal_string ("Shows or hides the compass.\n\nUse ");
      gms_standout_string ("glk compass on");
      gms_normal_string (", or just ");
      gms_standout_string ("glk compass");
      gms_normal_string (", to show the exits of the current room at the"
                         " right of the status line, or ");
      gms_standout_string ("glk compass off");
      gms_normal_string (" to hide them.  Only Wonderland and the games of"
                         " the Magnetic Scrolls Collection report their"
                         " exits.  Where the Glk library allows, clicking a"
                         " direction goes that way.\n");
    }

  else if (matched->handler == gms_command_animations)
    {
      gms_normal_string ("Turns graphic animations on and off.\n\nUse ");
      gms_standout_string ("glk animation on");
      gms_normal_string (" to enable animations, or ");
      gms_standout_string ("glk animation off");
      gms_normal_string (" to turn animations off.  Not all game graphics are"
                         " animated, so this control works only on graphics"
                         " that are animated.  When animation is off, Glk"
                         " Magnetic displays only the static portions of a"
                         " game's pictures.\n");
    }

  else if (matched->handler == gms_command_prompts)
    {
      gms_normal_string ("Controls extra input prompting.\n\n"
                          "Glk Magnetic can issue a replacement '>' input"
                          " prompt if it detects that the game hasn't prompted"
                          " after, say, an empty input line.  Use ");
      gms_standout_string ("glk prompts on");
      gms_normal_string (" to turn this feature on, and ");
      gms_standout_string ("glk prompts off");
      gms_normal_string (" to turn it off.\n");
    }

  else if (matched->handler == gms_command_version)
    {
      gms_normal_string ("Prints the version numbers of the Glk library"
                          " and the Glk Magnetic port.\n");
    }

  else if (matched->handler == gms_command_commands)
    {
      gms_normal_string ("Turn off Glk commands.\n\nUse ");
      gms_standout_string ("glk commands off");
      gms_normal_string (" to disable all Glk commands, including this one."
                          "  Once turned off, there is no way to turn Glk"
                          " commands back on while inside the game.\n");
    }

  else if (matched->handler == gms_command_license)
    {
      gms_normal_string ("Prints Glk Magnetic's software license.\n");
    }

  else if (matched->handler == gms_command_help)
    gms_command_help ("");

  else
    gms_normal_string ("There is no help available on that Glk command."
                        "  Sorry.\n");
}


/*
 * gms_command_escape()
 *
 * This function is handed each input line.  If the line contains a specific
 * Glk port command, handle it and return TRUE, otherwise return FALSE.
 *
 * On unambiguous returns, it will also set the value for undo_command to the
 * table undo return value.
 */
static int
gms_command_escape (const char *string, int *undo_command)
{
  int posn;
  char *string_copy, *command, *argument;
  assert (string && undo_command);

  /*
   * Return FALSE if the string doesn't begin with the Glk command escape
   * introducer.
   */
  posn = strspn (string, "\t ");
  if (gms_strncasecmp (string + posn, "glk", strlen ("glk")) != 0)
    return FALSE;

  /* Take a copy of the string, without any leading space or introducer. */
  size_t stringlength = strlen (string + posn) + 1 - strlen ("glk");
  string_copy = gms_malloc (stringlength);
  strncpy (string_copy, string + posn + strlen ("glk"), stringlength);

  /*
   * Find the subcommand; the first word in the string copy.  Find its end,
   * and ensure it terminates with a NUL.
   */
  posn = strspn (string_copy, "\t ");
  command = string_copy + posn;
  posn += strcspn (string_copy + posn, "\t ");
  if (string_copy[posn] != '\0')
    string_copy[posn++] = '\0';

  /*
   * Now find any argument data for the command, ensuring it too terminates
   * with a NUL.
   */
  posn += strspn (string_copy + posn, "\t ");
  argument = string_copy + posn;
  posn += strcspn (string_copy + posn, "\t ");
  string_copy[posn] = '\0';

  /*
   * Try to handle the command and argument as a Glk subcommand.  If it
   * doesn't run unambiguously, print command usage.  Treat an empty command
   * as "help".
   */
  if (strlen (command) > 0)
    {
      gms_commandref_t entry, matched;
      int matches;

      /*
       * Search for the first unambiguous table command string matching
       * the command passed in.
       */
      matches = 0;
      matched = NULL;
      for (entry = GMS_COMMAND_TABLE; entry->command; entry++)
        {
          if (gms_strncasecmp (command, entry->command, strlen (command)) == 0)
            {
              matches++;
              matched = entry;
            }
        }

      /* If the match was unambiguous, call the command handler. */
      if (matches == 1)
        {
          if (!matched->undo_return)
            gms_normal_char ('\n');
          matched->handler (argument);

          if (!matched->takes_argument && strlen (argument) > 0)
            {
              gms_normal_string ("[The ");
              gms_standout_string (matched->command);
              gms_normal_string (" command ignores arguments.]\n");
            }

          *undo_command = matched->undo_return;
        }

      /* No match, or the command was ambiguous. */
      else
        {
          gms_normal_string ("\nThe Glk command ");
          gms_standout_string (command);
          gms_normal_string (" is ");
          gms_normal_string (matches == 0 ? "not valid" : "ambiguous");
          gms_normal_string (".  Try ");
          gms_standout_string ("glk help");
          gms_normal_string (" for more information.\n");
        }
    }
  else
    {
      gms_normal_char ('\n');
      gms_command_help ("");
    }

  /* The string contained a Glk command; return TRUE. */
  free (string_copy);
  return TRUE;
}


/*
 * gms_command_undo_special()
 *
 * This function makes a special case of the input line containing the single
 * word "undo", treating it as if it is "glk undo".  This makes life a bit
 * more convenient for the player, since it's the same behavior that most
 * other IF systems have.  It returns TRUE if "undo" found, FALSE otherwise.
 */
static int
gms_command_undo_special (const char *string)
{
  int posn, end;
  assert (string);

  /* Find the start and end of the first string word. */
  posn = strspn (string, "\t ");
  end = posn + strcspn (string + posn, "\t ");

  /* See if string contains an "undo" request, with nothing following. */
  if (end - posn == strlen ("undo")
      && gms_strncasecmp (string + posn, "undo", end - posn) == 0)
    {
      posn = end + strspn (string + end, "\t ");
      if (string[posn] == '\0')
        return TRUE;
    }

  return FALSE;
}


/*---------------------------------------------------------------------*/
/*  Glk port input functions                                           */
/*---------------------------------------------------------------------*/

/*
 * Input buffer allocated for reading input lines.  The buffer is filled
 * from either an input log, if one is currently being read, or from Glk
 * line input.  We also need an "undo" notification flag.
 */
enum { GMS_INPUTBUFFER_LENGTH = 256 };
static char gms_input_buffer[GMS_INPUTBUFFER_LENGTH];
static int gms_input_length = 0,
           gms_input_cursor = 0,
           gms_undo_notification = FALSE;

/* Table of single-character command abbreviations. */
typedef const struct
{
  const char abbreviation;       /* Abbreviation character. */
  const char * const expansion;  /* Expansion string. */
} gms_abbreviation_t;
typedef gms_abbreviation_t *gms_abbreviationref_t;

static gms_abbreviation_t GMS_ABBREVIATIONS[] = {
  {'c', "close"},    {'g', "again"},  {'i', "inventory"},
  {'k', "attack"},   {'l', "look"},   {'p', "open"},
  {'q', "quit"},     {'r', "drop"},   {'t', "take"},
  {'x', "examine"},  {'y', "yes"},    {'z', "wait"},
  {'\0', NULL}
};


/*
 * gms_expand_abbreviations()
 *
 * Expand a few common one-character abbreviations commonly found in other
 * game systems, but not always normal in Magnetic Scrolls games.
 */
static void
gms_expand_abbreviations (char *buffer, int size)
{
  char *command, abbreviation;
  const char *expansion;
  gms_abbreviationref_t entry;
  assert (buffer);

  /* Ignore anything that isn't a single letter command. */
  command = buffer + strspn (buffer, "\t ");
  if (!(strlen (command) == 1
        || (strlen (command) > 1 && isspace (command[1]))))
    return;

  /* Scan the abbreviations table for a match. */
  abbreviation = glk_char_to_lower ((unsigned char) command[0]);
  expansion = NULL;
  for (entry = GMS_ABBREVIATIONS; entry->expansion; entry++)
    {
      if (entry->abbreviation == abbreviation)
        {
          expansion = entry->expansion;
          break;
        }
    }

  /*
   * If a match found, check for a fit, then replace the character with the
   * expansion string.
   */
  if (expansion)
    {
      if (strlen (buffer) + strlen (expansion) - 1 >= size)
        return;

      memmove (command + strlen (expansion) - 1, command, strlen (command) + 1);
      memcpy (command, expansion, strlen (expansion));

#ifndef GARGLK
      gms_standout_string ("[");
      gms_standout_char (abbreviation);
      gms_standout_string (" -> ");
      gms_standout_string (expansion);
      gms_standout_string ("]\n");
#endif
    }
}


/*
 * gms_buffer_input
 *
 * Read and buffer a line of input.  If there is an input log active, then
 * data is taken by reading this first.  Otherwise, the function gets a
 * line from Glk.
 *
 * It also makes special cases of some lines read from the user, either
 * handling commands inside them directly, or expanding abbreviations as
 * appropriate.  This is not reflected in the buffer, which is adjusted as
 * required before returning.
 */
static void
gms_buffer_input (void)
{
  /*
   * Update the current status line display, and flush any pending buffered
   * output.
   */
  gms_status_notify ();

  /*
   * After a quiet request the game's blank line and prompt are dropped, so
   * that the prompt it answered stays; anything more it says is printed.
   */
  if (gms_quiet_request)
    {
      int index, prompts = 0;

      gms_quiet_request = FALSE;
      for (index = 0; index < gms_output_length; index++)
        {
          char c = gms_output_buffer[index];

          if (c == '>')
            prompts++;
          else if (c != ' ' && c != '\n')
            break;
        }
      if (index == gms_output_length && prompts <= 1)
        {
          gms_output_delete ();
          gms_output_prompt = TRUE;
        }
    }
  gms_output_flush ();

  /*
   * Magnetic Windows games tend not to issue a prompt after reading an empty
   * line of input.  This can make for a very blank looking screen.
   *
   * To slightly improve things, if it looks like we didn't get a prompt from
   * the game, do our own.
   */
  if (gms_prompt_enabled && !gms_game_prompted ())
    {
      gms_normal_char ('\n');
      gms_normal_string (GMS_INPUT_PROMPT);
    }

  /*
   * If we have an input log to read from, use that until it is exhausted.  On
   * end of file, close the stream and resume input from line requests.
   */
  if (gms_readlog_stream)
    {
      glui32 chars;

      /* Get the next line from the log stream. */
      chars = glk_get_line_stream (gms_readlog_stream,
                                   gms_input_buffer, sizeof (gms_input_buffer));
      if (chars > 0)
        {
          /* Echo the line just read in input style. */
          glk_set_style (style_Input);
          glk_put_buffer (gms_input_buffer, chars);
          glk_set_style (style_Normal);

          /* Note how many characters buffered, and return. */
          gms_input_length = chars;
          return;
        }

      /*
       * We're at the end of the log stream.  Close it, and then continue
       * on to request a line from Glk.
       */
      glk_stream_close (gms_readlog_stream, NULL);
      gms_readlog_stream = NULL;
    }

  /*
   * No input log being read, or we just hit the end of file on one.  Revert
   * to normal line input; start by getting a new line from Glk.
   */
  gms_read_line (gms_input_buffer, sizeof (gms_input_buffer));

  /* Special handling for "undo" commands. */
  if (gms_command_undo_special (gms_input_buffer))
    {
      /* Write the "undo" to any input log. */
      if (gms_inputlog_stream)
        {
          glk_put_string_stream (gms_inputlog_stream, gms_input_buffer);
          glk_put_char_stream (gms_inputlog_stream, '\n');
        }

      /* Overwrite buffer with an empty line if we saw "undo". */
      gms_input_buffer[0] = '\n';
      gms_input_length = 1;

      gms_undo_notification = TRUE;
      return;
    }

  /*
   * If neither abbreviations nor local commands are enabled, use the data
   * read above without further massaging.
   */
  if (gms_abbreviations_enabled || gms_commands_enabled)
    {
      char *command;

      /*
       * If the first non-space input character is a quote, bypass all
       * abbreviation expansion and local command recognition, and use the
       * unadulterated input, less introductory quote.
       */
      command = gms_input_buffer + strspn (gms_input_buffer, "\t ");
      if (command[0] == '\'')
        {
          /* Delete the quote with memmove(). */
          memmove (command, command + 1, strlen (command));
        }
      else
        {
          /* Check for, and expand, any abbreviated commands. */
          if (gms_abbreviations_enabled)
            {
              gms_expand_abbreviations (gms_input_buffer,
                                        sizeof (gms_input_buffer));
            }

          /*
           * Check for standalone "help", then for Glk port special commands;
           * suppress the interpreter's use of this input for Glk commands
           * by overwriting the line with a single newline character.
           */
          if (gms_commands_enabled)
            {
              int posn;

              posn = strspn (gms_input_buffer, "\t ");
              if (gms_strncasecmp (gms_input_buffer + posn,
                                   "help", strlen ("help"))== 0)
                {
                  if (strspn (gms_input_buffer + posn + strlen ("help"), "\t ")
                      == strlen (gms_input_buffer + posn + strlen ("help")))
                    {
                      gms_output_register_help_request ();
                    }
                }

              if (gms_command_escape (gms_input_buffer,
                                      &gms_undo_notification))
                {
                  gms_output_silence_help_hints ();
                  gms_input_buffer[0] = '\n';
                  gms_input_length = 1;
                  return;
                }
            }
        }
    }

  /*
   * If there is an input log active, log this input string to it.  Note that
   * by logging here we get any abbreviation expansions but we won't log glk
   * special commands, nor any input read from a current open input log.
   */
  if (gms_inputlog_stream)
    {
      glk_put_string_stream (gms_inputlog_stream, gms_input_buffer);
      glk_put_char_stream (gms_inputlog_stream, '\n');
    }

  /*
   * Now append a newline to the buffer, since Glk line input doesn't provide
   * one, and in any case, abbreviation expansion may have edited the buffer
   * contents (and in particular, changed the length).
   */
  gms_input_buffer[strlen (gms_input_buffer) + 1] = '\0';
  gms_input_buffer[strlen (gms_input_buffer)] = '\n';

  /* Note how many characters are buffered after all of the above. */
  gms_input_length = strlen (gms_input_buffer);
}


/*
 * ms_getchar()
 *
 * Return the single next character to the interpreter.  This function
 * extracts characters from the input buffer until empty, when it then
 * tries to buffer more data.
 */
type8
ms_getchar (type8 trans)
{
  /* See if we are at the end of the input buffer. */
  if (gms_input_cursor == gms_input_length)
    {
      /*
       * Try to read in more data, and rewind buffer cursor.  As well as
       * reading input, this may set an undo notification.
       */
      gms_buffer_input ();
      gms_input_cursor = 0;

      if (gms_undo_notification)
        {
          /*
           * Clear the undo notification, and discard buffered input (usually
           * just the '\n' placed there when the undo command was recognized).
           */
          gms_undo_notification = FALSE;
          gms_input_length = 0;

          /*
           * Return the special 0, or a blank line if no undo is allowed at
           * this point.
           */
          return trans ? 0 : '\n';
        }
    }

  /* Return the next character from the input buffer. */
  assert (gms_input_cursor < gms_input_length);
  return gms_input_buffer[gms_input_cursor++];
}


/*
 * gms_confirm()
 *
 * Print a confirmation prompt, and read a single input character, taking
 * only [YyNn] input.  If the character is 'Y' or 'y', return TRUE.
 */
static int
gms_confirm (const char *prompt)
{
  event_t event;
  unsigned char response;
  assert (prompt);

  /*
   * Print the confirmation prompt, in a style that hints that it's from the
   * interpreter, not the game.
   */
  gms_standout_string (prompt);

  /* Wait for a single 'Y' or 'N' character response. */
  response = ' ';
  do
    {
      glk_request_char_event (gms_main_window);
      gms_event_wait (evtype_CharInput, &event);

      if (event.val1 <= UCHAR_MAX)
        response = glk_char_to_upper (event.val1);
    }
  while (!(response == 'Y' || response == 'N'));

  /* Echo the confirmation response, and a blank line. */
  glk_set_style (style_Input);
  glk_put_string (response == 'Y' ? "Yes" : "No");
  glk_set_style (style_Normal);
  glk_put_string ("\n\n");

  return response == 'Y';
}


/*---------------------------------------------------------------------*/
/*  Glk port event functions                                           */
/*---------------------------------------------------------------------*/

/*
 * gms_event_wait()
 *
 * Process Glk events until one of the expected type arrives.  Return
 * the event of that type.
 */
static void
gms_event_wait (glui32 wait_type, event_t * event)
{
  assert (event);

  do
    {
      glk_select (event);

      switch (event->type)
        {
        case evtype_Arrange:
        case evtype_Redraw:
          /* Refresh any sensitive windows on size events. */
          gms_status_redraw ();
          gms_hint_redraw ();
          gms_graphics_paint ();
          gms_items_fit ();
          gms_items_update ();
          gms_map_update (TRUE);
          break;

        case evtype_Timer:
          /* Do background graphics updates on timeout. */
          gms_graphics_timeout ();
          break;

#if defined (SPATTERLIGHT)
        case evtype_SoundNotify:
          gms_title_music_notify (event);
          break;
#endif
        }
    }
  while (event->type != wait_type);
}


/*---------------------------------------------------------------------*/
/*  Glk port file functions                                            */
/*---------------------------------------------------------------------*/

/* Success and fail return codes from file functions. */
static const type8 GMS_FILE_SUCCESS = 0,
                   GMS_FILE_ERROR = 1;


/*
 * ms_save_file ()
 * ms_load_file ()
 *
 * Save the current game state to a file, and load a game state.
 */
type8
ms_save_file (type8s * name, type8 * ptr, type16 size)
{
  assert (ptr);

  /* Flush any pending buffered output. */
  gms_output_flush ();

  /* If there is no name, use Glk to prompt for one, and save. */
  if (!name)
    {
      frefid_t fileref;
      strid_t stream;

      fileref = glk_fileref_create_by_prompt (fileusage_SavedGame,
                                              filemode_Write, 0);
      if (!fileref)
        return GMS_FILE_ERROR;

      stream = glk_stream_open_file (fileref, filemode_Write, 0);
      if (!stream)
        {
          glk_fileref_destroy (fileref);
          return GMS_FILE_ERROR;
        }

      /* Write game state. */
#ifdef GARGLK
      glk_put_buffer_stream (stream, (char *)ptr, size);
#else
      glk_put_buffer_stream (stream, ptr, size);
#endif

      glk_stream_close (stream, NULL);
      glk_fileref_destroy (fileref);
    }

  else
    {
      FILE *stream;

      /*
       * If openable for read, assume the file already exists and confirm
       * overwrite.
       */
      stream = fopen (name, "r");
      if (stream)
        {
          fclose (stream);

          /*
           * Confirm overwrite, clearing the game prompted flag beforehand
           * so we're sure to issue a new prompt on the next line input.
           */
          gms_game_prompted ();
          if (!gms_confirm ("Overwrite existing file? [y/n] "))
            return GMS_FILE_ERROR;
        }

      /* Open output file directly.  There's no Glk way to achieve this. */
      stream = fopen (name, "wb");
      if (!stream)
        return GMS_FILE_ERROR;

      /* Write game state. */
      if (fwrite (ptr, 1, size, stream) != size)
        {
          fclose (stream);
          return GMS_FILE_ERROR;
        }

      fclose (stream);
    }

  return GMS_FILE_SUCCESS;
}

type8
ms_load_file (type8s * name, type8 * ptr, type16 size)
{
  assert (ptr);

  /* Flush any pending buffered output. */
  gms_output_flush ();

  /* If there is no name, use Glk to prompt for one, and load. */
  if (!name)
    {
      frefid_t fileref;
      strid_t stream;

      fileref = glk_fileref_create_by_prompt (fileusage_SavedGame,
                                              filemode_Read, 0);
      if (!fileref)
        return GMS_FILE_ERROR;

      /*
       * Reject the file reference if we're expecting to read from it, and
       * the referenced file doesn't exist.
       */
      if (!glk_fileref_does_file_exist (fileref))
        {
          glk_fileref_destroy (fileref);
          return GMS_FILE_ERROR;
        }

      stream = glk_stream_open_file (fileref, filemode_Read, 0);
      if (!stream)
        {
          glk_fileref_destroy (fileref);
          return GMS_FILE_ERROR;
        }

      /* Restore saved game data. */
#ifdef GARGLK
      glk_get_buffer_stream (stream, (char *)ptr, size);
#else
      glk_get_buffer_stream (stream, ptr, size);
#endif

      glk_stream_close (stream, NULL);
      glk_fileref_destroy (fileref);
    }

  else
    {
      FILE *stream;

      /*
       * Open the input file directly.  As above, there's no Glk way to
       * achieve this.
       */
      stream = fopen (name, "rb");
      if (!stream)
        return GMS_FILE_ERROR;

      /* Restore saved game data. */
      if (fread (ptr, 1, size, stream) != size)
        {
          fclose (stream);
          return GMS_FILE_ERROR;
        }

      fclose (stream);
    }

  return GMS_FILE_SUCCESS;
}


/*---------------------------------------------------------------------*/
/*  Functions intercepted by link-time wrappers                        */
/*---------------------------------------------------------------------*/

/*
 * __wrap_toupper()
 * __wrap_tolower()
 *
 * Wrapper functions around toupper() and tolower().  The Linux linker's
 * --wrap option will convert calls to mumble() to __wrap_mumble() if we
 * give it the right options.  We'll use this feature to translate all
 * toupper() and tolower() calls in the interpreter code into calls to
 * Glk's versions of these functions.
 *
 * It's not critical that we do this.  If a linker, say a non-Linux one,
 * won't do --wrap, then just do without it.  It's unlikely that there
 * will be much noticeable difference.
 */
int
__wrap_toupper (int ch)
{
  unsigned char uch;

  uch = glk_char_to_upper ((unsigned char) ch);
  return (int) uch;
}

int
__wrap_tolower (int ch)
{
  unsigned char lch;

  lch = glk_char_to_lower ((unsigned char) ch);
  return (int) lch;
}


/*---------------------------------------------------------------------*/
/*  main() and options parsing                                         */
/*---------------------------------------------------------------------*/

/*
 * The following values need to be passed between the startup_code and main
 * functions.
 */
static char *gms_gamefile = NULL,      /* Name of game file. */
            *gms_game_message = NULL;  /* Error message. */


/*
 * gms_establish_filenames()
 *
 * Given a game name, try to establish three filenames from it - the main game
 * text file, the (optional) graphics data file, and the (optional) hints
 * file.  Given an input "file" X, the function looks for X.MAG or X.mag for
 * game data, X.GFX or X.gfx for graphics, and X.HNT or X.hnt for hints.
 * If the input file already ends with .MAG, .GFX, or .HNT, the extension
 * is stripped first.
 *
 * The function returns NULL for filenames not available.  It's not fatal if
 * the graphics filename or hints filename is NULL, but it is if the main game
 * filename is NULL.  Filenames are malloc'ed, and need to be freed by the
 * caller.
 */
static void
gms_establish_filenames (char *name, char **text, char **graphics, char **hints)
{
  char *base, *text_file, *graphics_file, *hints_file;
  FILE *stream;
  assert (name && text && graphics && hints);

  /* Take a destroyable copy of the input filename. */
  base = gms_malloc (strlen (name) + 1);
  memcpy (base, name, strlen (name) + 1);

  /* If base has an extension .MAG, .GFX, or .HNT, remove it. */
  if (strlen (base) > strlen (".XXX"))
    {
      if (gms_strcasecmp (base + strlen (base) - strlen (".MAG"), ".MAG") == 0
       || gms_strcasecmp (base + strlen (base) - strlen (".GFX"), ".GFX") == 0
       || gms_strcasecmp (base + strlen (base) - strlen (".HNT"), ".HNT") == 0)
        base[strlen (base) - strlen (".XXX")] = '\0';
    }

  /* Allocate space for the return text file. */
  text_file = gms_malloc (strlen (base) + strlen (".MAG") + 1);

  /* Form a candidate text file, by adding a .MAG extension. */
  memcpy (text_file, base, strlen (base) + 1);
  strncat (text_file, ".MAG", 4);
  stream = fopen (text_file, "rb");
  if (!stream)
    {
      /* Retry, using a .mag extension instead. */
      memcpy (text_file, base, strlen (base) + 1);
      strncat (text_file, ".mag", 4);
      stream = fopen (text_file, "rb");
      if (!stream)
        {
          /*
           * No access to a usable game text file.  Return immediately,
           * without looking for any associated graphics or hints files.
           */
          *text = NULL;
          *graphics = NULL;
          *hints = NULL;

          free (text_file);
          free (base);
          return;
        }
    }
  if (stream)
    fclose (stream);

  /* Now allocate space for the return graphics file. */
  graphics_file = gms_malloc (strlen (base) + strlen (".GFX") + 1);

  /* As above, form a candidate graphics file, using a .GFX extension. */
  memcpy (graphics_file, base, strlen (base) + 1);
  strncat (graphics_file, ".GFX", 4);
  stream = fopen (graphics_file, "rb");
  if (!stream)
    {
      /* Retry, using a .gfx extension instead. */
      memcpy (graphics_file, base, strlen (base) + 1);
      strncat (graphics_file, ".gfx", 4);
      stream = fopen (graphics_file, "rb");
      if (!stream)
        {
          /*
           * No access to any graphics file.  In this case, free memory and
           * reset graphics file to NULL.
           */
          free (graphics_file);
          graphics_file = NULL;
        }
    }
  if (stream)
    fclose (stream);

  /* Now allocate space for the return hints file. */
  hints_file = gms_malloc (strlen (base) + strlen (".HNT") + 1);

  /* As above, form a candidate graphics file, using a .HNT extension. */
  memcpy (hints_file, base, strlen (base) + 1);
  strncat (hints_file, ".HNT", 4);
  stream = fopen (hints_file, "rb");
  if (!stream)
    {
      /* Retry, using a .hnt extension instead. */
      memcpy (hints_file, base, strlen (base) + 1);
      strncat (hints_file, ".hnt", 4);
      stream = fopen (hints_file, "rb");
      if (!stream)
        {
          /*
           * No access to any hints file.  In this case, free memory and
           * reset hints file to NULL.
           */
          free (hints_file);
          hints_file = NULL;
        }
    }
  if (stream)
    fclose (stream);

  /* Return the text file, and graphics and hints, which may be NULL. */
  *text = text_file;
  *graphics = graphics_file;
  *hints = hints_file;

  free (base);
}


/*
 * gms_sound_filename()
 *
 * Return the path of the music file that goes with a game file, X.SND or
 * X.snd beside X.MAG, or NULL if there is none.  The caller frees it.
 */
static char *
gms_sound_filename (const char *text_file)
{
  static const char *const EXTENSIONS[] = { ".SND", ".snd", NULL };
  size_t length = strlen (text_file);
  char *sound_file;
  int index;

  if (length < 4 || text_file[length - 4] != '.')
    return NULL;

  sound_file = gms_malloc (length + 1);
  for (index = 0; EXTENSIONS[index]; index++)
    {
      FILE *stream;

      memcpy (sound_file, text_file, length + 1);
      memcpy (sound_file + length - 4, EXTENSIONS[index], 4);
      stream = fopen (sound_file, "rb");
      if (stream)
        {
          fclose (stream);
          return sound_file;
        }
    }

  free (sound_file);
  return NULL;
}


/*
 * gms_startup_code()
 * gms_main()
 *
 * Together, these functions take the place of the original main().  The
 * first one is called from glkunix_startup_code(), to parse and generally
 * handle options.  The second is called from glk_main(), and does the real
 * work of running the game.
 */
static int
gms_startup_code (int argc, char *argv[])
{
  int argv_index;

  /* Handle command line arguments. */
  for (argv_index = 1;
       argv_index < argc && argv[argv_index][0] == '-'; argv_index++)
    {
      if (strcmp (argv[argv_index], "-nc") == 0)
        {
          gms_commands_enabled = FALSE;
          continue;
        }
      if (strcmp (argv[argv_index], "-na") == 0)
        {
          gms_abbreviations_enabled = FALSE;
          continue;
        }
      if (strcmp (argv[argv_index], "-np") == 0)
        {
          gms_graphics_enabled = FALSE;
          continue;
        }
      if (strcmp (argv[argv_index], "-ng") == 0)
        {
          gms_gamma_mode = GAMMA_OFF;
          continue;
        }
      if (strcmp (argv[argv_index], "-nx") == 0)
        {
          gms_animation_enabled = FALSE;
          continue;
        }
      if (strcmp (argv[argv_index], "-ne") == 0)
        {
          gms_prompt_enabled = FALSE;
          continue;
        }
#ifdef GARGLK
      if (strcmp (argv[argv_index], "-sc") == 0)
        {
          char *endptr;
          long scale = strtol(argv[++argv_index], &endptr, 10);
          if (scale >= 1 && scale <= 8 && *endptr == 0)
            {
              gms_graphics_pixel = scale;
              gms_graphics_pixel_user_set = TRUE;
            }
          continue;
        }
      if (strcmp (argv[argv_index], "-gp") == 0)
        {
          char *endptr;
          long proportion = strtol(argv[++argv_index], &endptr, 10);
          if (proportion >= 1 && proportion <= 100 && *endptr == 0)
            {
              gms_graphics_proportion = proportion;
            }
          continue;
        }
      if (strcmp (argv[argv_index], "-gx") == 0)
        {
          char *endptr;
          long pixels = strtol(argv[++argv_index], &endptr, 10);
          if (pixels > 0 && *endptr == 0)
            {
              gms_graphics_height_pixels = pixels;
            }
          continue;
        }
#endif
      return FALSE;
    }

  /*
   * Get the name of the game file.  Since we need this in our call from
   * glk_main, we need to keep it in a module static variable.  If the game
   * file name is omitted, then here we'll set the pointer to NULL, and
   * complain about it later in main.  Passing the message string around
   * like this is a nuisance...
   */
  if (argv_index == argc - 1)
    {
      gms_gamefile = argv[argv_index];
      gms_game_message = NULL;
#ifdef GARGLK
      char *s;
      s = strrchr(gms_gamefile, '\\');
      if (s)
        garglk_set_story_name(s+1);
      s = strrchr(gms_gamefile, '/');
      if (s)
        garglk_set_story_name(s+1);
#endif
    }
  else
    {
      gms_gamefile = NULL;
      if (argv_index < argc - 1)
        gms_game_message = "More than one game file was given"
                           " on the command line.";
      else
        gms_game_message = "No game file was given on the command line.";
    }

  /* All startup options were handled successfully. */
  return TRUE;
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
  event_t event;

  ms_showpic (picture, 2);
  if (!gms_graphics_are_displayed ())
    return;
  gms_normal_string ("[Press any key to begin.]\n");
  gms_output_flush ();
  glk_request_char_event (gms_main_window);
  gms_event_wait (evtype_CharInput, &event);
  glk_window_clear (gms_main_window);
}

/*
 * gms_title_rect()
 * gms_title_paint()
 *
 * Paint the title in gms_title_surface into the graphics window, sized as
 * a picture half as many rows high would be, its pairs of rows averaged
 * when the pixels are too small to show each.
 */
static void
gms_title_rect (void *context, unsigned int color, int x, int y,
                int width, int height)
{
  const int *offset = context;

  glk_window_fill_rect (gms_graphics_window, color, offset[0] + x,
                        offset[1] + y, width, height);
}

static void
gms_title_paint (void)
{
  const rgbsurf_t *title = &gms_title_surface;
  type16 height = (type16) ((title->h + 1) / 2);
  int offset[2], pixel, x, y;
  rgbsurf_t scaled;

  if (!gms_graphics_window || !title->px)
    return;
  gms_graphics_position_picture (gms_graphics_window, gms_graphics_pixel,
                                 (type16) title->w, height,
                                 &offset[0], &offset[1]);
  pixel = gms_graphics_pixel;
  gms_graphics_clear_and_border (gms_graphics_window, offset[0], offset[1],
                                 pixel, (type16) title->w, height);

  scaled.w = title->w * pixel;
  scaled.h = height * pixel;
  scaled.px = malloc ((size_t) scaled.w * scaled.h * sizeof (*scaled.px));
  if (!scaled.px)
    return;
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
}


/*
 * gms_show_title_image()
 *
 * Show a title that is no picture of the graphics file, as the Amiga's,
 * and wait for a key before the game starts.  Takes the pixels, and frees
 * them.  The title music, if music is the game the title came with and has
 * any, plays the while.
 */
static void
gms_show_title_image (unsigned int *rgb, type16 width, type16 height,
                      const struct ms_loaded_game *music)
{
  event_t event;

  if (!gms_graphics_open ())
    {
      free (rgb);
      return;
    }
  gms_title_surface.w = width;
  gms_title_surface.h = height;
  gms_title_surface.px = rgb;
  gms_title_paint ();
  gms_normal_string ("[Press any key to begin.]\n");
  gms_output_flush ();
#if defined (SPATTERLIGHT)
  gms_title_music_start (music);
#endif
  glk_request_char_event (gms_main_window);
  gms_event_wait (evtype_CharInput, &event);
#if defined (SPATTERLIGHT)
  gms_title_music_stop ();
#endif
  gms_title_surface.px = NULL;
  free (rgb);
  glk_window_clear (gms_main_window);

  /* The game opens the window again for its first picture. */
  if (!gms_graphics_picture_is_available ())
    gms_graphics_close ();
  else
    gms_graphics_restart ();
}

static void
gms_main (void)
{
  char *text_file = NULL, *graphics_file = NULL, *hints_file = NULL;
  int ms_init_status, is_running;
  struct ms_loaded_game original;
  int is_original = FALSE;
  int has_title_picture = FALSE;
  type32 title_picture = 0;
  unsigned int *title_rgb = NULL;
  type16 title_width = 0, title_height = 0;
  struct ms_loaded_game title_music;

  memset (&original, 0, sizeof (original));
  memset (&title_music, 0, sizeof (title_music));

  /* Ensure Magnetic Scrolls internal types have the right sizes. */
  if (!(sizeof (type8) == 1 && sizeof (type8s) == 1
        && sizeof (type16) == 2 && sizeof (type16s) == 2
        && sizeof (type32) == 4 && sizeof (type32s) == 4))
    {
      gms_fatal ("GLK: Types sized incorrectly, recompilation is needed");
      glk_exit ();
    }

  /* Create the main Glk window, and set its stream as current. */
  gms_main_window = glk_window_open (0, 0, 0, wintype_TextBuffer, 0);
  if (!gms_main_window)
    {
      gms_fatal ("GLK: Can't open main window");
      glk_exit ();
    }
  glk_window_clear (gms_main_window);
  glk_set_window (gms_main_window);
  glk_set_style (style_Normal);

  /* If there's a problem with the game file, complain now. */
  if (!gms_gamefile)
    {
      assert (gms_game_message);
      gms_header_string ("Glk Magnetic Error\n\n");
      gms_normal_string (gms_game_message);
      gms_normal_char ('\n');
      glk_exit ();
    }

  /*
   * A game in its original form, such as the resource files of a Magnetic
   * Windows game, is converted in memory.  Anything else is a .mag file,
   * with optional .gfx and .hnt files next to it.
   */
  if (ms_original_name_matches (gms_gamefile))
    {
      char message[256];

      if (!ms_load_original (gms_gamefile, &original,
                             message, sizeof (message)))
        {
          gms_header_string ("Glk Magnetic Error\n\n");
          gms_normal_string (message);
          gms_normal_char ('\n');
          glk_exit ();
        }
      is_original = TRUE;
    }

  /*
   * Given the basic game name, try to come up with usable text, graphics,
   * and hints filenames.  The graphics and hints files may be null, but the
   * text file may not.
   */
  errno = 0;
  if (!is_original)
    gms_establish_filenames (gms_gamefile,
                             &text_file, &graphics_file, &hints_file);
  if (!text_file && !is_original)
    {
      assert (!graphics_file && !hints_file);
      gms_header_string ("Glk Magnetic Error\n\n");
      gms_normal_string ("Can't find or open game '");
      gms_normal_string (gms_gamefile);
      gms_normal_string ("[.mag|.MAG]'");
      if (errno != 0)
        {
          gms_normal_string (": ");
          gms_normal_string (strerror (errno));
        }
      gms_normal_char ('\n');
      glk_exit ();
    }

  /* Set the possibility of pictures depending on graphics file. */
  if (graphics_file || original.gfx)
    {
      /*
       * Check Glk library capabilities, and note pictures are impossible if
       * the library can't offer both graphics and timers.  We need timers to
       * create the background "thread" for picture updates.
       */
      gms_graphics_possible = glk_gestalt (gestalt_Graphics, 0)
                              && glk_gestalt (gestalt_Timer, 0);
    }
  else
    gms_graphics_possible = FALSE;


  /*
   * If pictures are impossible, clear pictures enabled flag.  That is, act
   * as if -np was given on the command line, even though it may not have
   * been.  If pictures are impossible, they can never be enabled.
   */
  if (!gms_graphics_possible)
    gms_graphics_enabled = FALSE;

  /* Try to create a one-line status window.  We can live without it. */
#ifdef GARGLK
  glk_stylehint_set (wintype_TextGrid, style_User1, stylehint_ReverseColor, 1);
#endif
  gms_status_window = glk_window_open (gms_main_window,
                                       winmethod_Above | winmethod_Fixed,
                                       1, wintype_TextGrid, 0);

  /* Seed the random number generator. */
  ms_seed (time (NULL));

  /*
   * Load the game.  If no graphics are possible, then passing the NULL to
   * ms_init() runs a game without graphics.
   */
  errno = 0;
  if (is_original)
    {
      ms_init_status = ms_init_mem (original.mag, original.mag_size,
                                    gms_graphics_possible ? original.gfx : NULL,
                                    original.gfx_size,
                                    original.hnt, original.hnt_size,
                                    original.snd, original.snd_size);

      /* ms_init_mem() copied what it keeps; the header is all we need. */
      if (ms_init_status != 0 && original.mag_size >= 42)
        gms_gameid_identify_header (original.mag);
      gms_map = original.map;
      gms_map_size = original.map_size;
      gms_hotspots = original.hot;
      gms_hotspots_size = original.hot_size;
      original.hot = NULL;
      original.map = NULL;
      has_title_picture = original.has_title_picture;
      title_picture = original.title_picture;
      title_rgb = original.title_rgb;
      title_width = original.title_width;
      title_height = original.title_height;
      original.title_rgb = NULL;
      /* The disk the title music is on is kept until the title is over. */
      title_music.music_disk = original.music_disk;
      title_music.music_disk_size = original.music_disk_size;
      title_music.music_program = original.music_program;
      original.music_disk = NULL;
      ms_free_loaded_game (&original);
    }
  else
    {
      char *sound_file = gms_sound_filename (text_file);

      assert (!gms_graphics_possible || graphics_file);
      ms_init_status = ms_init (text_file,
                                gms_graphics_possible ? graphics_file : NULL,
                                hints_file, sound_file);
      free (sound_file);
    }

  /* Look for a complete failure to load the game. */
  if (ms_init_status == 0)
    {
      if (gms_status_window)
        glk_window_close (gms_status_window, NULL);
      gms_header_string ("Glk Magnetic Error\n\n");
      gms_normal_string ("Can't load game '");
      gms_normal_string (gms_gamefile);
      gms_normal_char ('\'');
      if (errno != 0)
        {
          gms_normal_string (": ");
          gms_normal_string (strerror (errno));
        }
      gms_normal_char ('\n');

      /*
       * Free the text file path, any graphics/hints file path, and
       * interpreter allocated memory.
       */
      free (text_file);
      free (graphics_file);
      free (hints_file);
      ms_freemem ();
      glk_exit ();
    }

  /* Try to identify the game from its text file header. */
  if (!is_original)
    gms_gameid_identify_game (text_file);

  /* Print out a short banner. */
  gms_header_string ("\nMagnetic Scrolls Interpreter, version 2.4.0\n");
  gms_banner_string ("Written by Niclas Karlsson\n"
                     "Glk interface by Simon Baldwin\n\n");

  /* Look for failure to load just game graphics. */
  if (gms_graphics_possible && ms_init_status == 1)
    {
      /*
       * Output a warning if graphics failed, but the main game text
       * initialized okay.
       */
      gms_standout_string ("Error: Unable to open graphics file\n"
                           "Continuing without pictures...\n\n");

      gms_graphics_possible = FALSE;
    }

  /* Show a title picture that the game doesn't show itself. */
  if (has_title_picture && gms_graphics_possible && gms_graphics_enabled)
    gms_show_title_picture (title_picture);
  if (title_rgb && gms_graphics_possible && gms_graphics_enabled)
    gms_show_title_image (title_rgb, title_width, title_height, &title_music);
  else
    free (title_rgb);
  ms_free_loaded_game (&title_music);

  /* Run the game opcodes -- ms_rungame() returns FALSE on game end. */
  do
    {
      is_running = ms_rungame ();
      glk_tick ();
    }
  while (is_running);

  /* Handle any updated status and pending buffered output. */
  gms_status_notify ();
  gms_output_flush ();

  /* Turn off any background graphics "thread". */
  gms_graphics_stop ();

  /* Free interpreter allocated memory. */
  ms_freemem ();

  /*
   * Free any temporary memory that may have been used by graphics and hints.
   */
  gms_graphics_cleanup ();
  gms_hints_cleanup ();

  /* Close any open transcript, input log, and/or read log. */
  if (gms_transcript_stream)
    {
      glk_stream_close (gms_transcript_stream, NULL);
      gms_transcript_stream = NULL;
    }
  if (gms_inputlog_stream)
    {
      glk_stream_close (gms_inputlog_stream, NULL);
      gms_inputlog_stream = NULL;
    }
  if (gms_readlog_stream)
    {
      glk_stream_close (gms_readlog_stream, NULL);
      gms_readlog_stream = NULL;
    }

  /* Free the text file path, and any graphics/hints file path. */
  free (text_file);
  free (graphics_file);
  free (hints_file);
}


/*---------------------------------------------------------------------*/
/*  Linkage between Glk entry/exit calls and the Magnetic interpreter  */
/*---------------------------------------------------------------------*/

/*
 * Safety flags, to ensure we always get startup before main, and that
 * we only get a call to main once.
 */
static int gms_startup_called = FALSE,
           gms_main_called = FALSE;

/*
 * glk_main()
 *
 * Main entry point for Glk.  Here, all startup is done, and we call our
 * function to run the game.
 */
void
glk_main (void)
{
  assert (gms_startup_called && !gms_main_called);
  gms_main_called = TRUE;

  /* Call the interpreter main function. */
  gms_main ();
}


/*---------------------------------------------------------------------*/
/*  Glk linkage relevant only to the UNIX platform                     */
/*---------------------------------------------------------------------*/
#ifdef MAGNETIC_GLKUNIX

#include "glkstart.h"

/*
 * Glk arguments for UNIX versions of the Glk interpreter.
 */
glkunix_argumentlist_t glkunix_arguments[] = {
  {(char *) "-nc", glkunix_arg_NoValue,
   (char *) "-nc        No local handling for Glk special commands"},
  {(char *) "-na", glkunix_arg_NoValue,
   (char *) "-na        Turn off abbreviation expansions"},
  {(char *) "-np", glkunix_arg_NoValue,
   (char *) "-np        Turn off pictures"},
  {(char *) "-ng", glkunix_arg_NoValue,
   (char *) "-ng        Turn off automatic gamma correction on pictures"},
  {(char *) "-nx", glkunix_arg_NoValue,
   (char *) "-nx        Turn off picture animations"},
  {(char *) "-ne", glkunix_arg_NoValue,
   (char *) "-ne        Turn off additional interpreter prompt"},
  {(char *) "-sc", glkunix_arg_ValueFollows,
   (char *) "-sc        Scale pictures by integer value (1-8)"},
  {(char *) "", glkunix_arg_ValueCanFollow,
   (char *) "filename   game to run"},
  {NULL, glkunix_arg_End, NULL}
};


/*
 * glkunix_startup_code()
 *
 * Startup entry point for UNIX versions of Glk interpreter.  Glk will
 * call glkunix_startup_code() to pass in arguments.  On startup, we call
 * our function to parse arguments and generally set stuff up.
 */
int
glkunix_startup_code (glkunix_startup_t * data)
{
  assert (!gms_startup_called);
  gms_startup_called = TRUE;

#ifdef GARGLK
  garglk_set_program_name("Magnetic 2.3");
  garglk_set_program_info(
      "Magnetic 2.3 by Niclas Karlsson, David Kinder,\n"
      "Stefan Meier, and Paul David Doherty.\n"
      "Glk port by Simon Baldwin.\n"
      "Gargoyle tweaks by Tor Andersson.\n");
#endif

  return gms_startup_code (data->argc, data->argv);
}
#endif /* MAGNETIC_GLKUNIX */

#ifdef SPATTERLIGHT

type32 spatterlight_rseed(type32 seed)
{
    if (gli_determinism)
      return 1234;
    else
      return seed;
}

#endif

/*---------------------------------------------------------------------*/
/*  Glk linkage relevant only to the Mac platform                      */
/*---------------------------------------------------------------------*/
#ifndef GARGLK
#ifdef TARGET_OS_MAC

#include "macglk_startup.h"

static strid_t gms_mac_gamefile = NULL;
static short gms_savedVRefNum = 0;
static long gms_savedDirID = 0;


/*
 * gms_mac_whenselected()
 * gms_mac_whenbuiltin()
 * macglk_startup_code()
 *
 * Startup entry points for Mac versions of Glk interpreter.  Glk will call
 * macglk_startup_code() for details on what to do when the application is
 * selected.  On selection, an argv[] vector is built, and passed to the
 * normal interpreter startup code, after which, Glk will call glk_main().
 */
static Boolean
gms_mac_whenselected (FSSpec * file, OSType filetype)
{
  static char *argv[2];
  assert (!gms_startup_called);
  gms_startup_called = TRUE;

  /* Set the WD to where the file is, so later fopens work. */
  if (HGetVol (0, &gms_savedVRefNum, &gms_savedDirID) != 0)
    {
      gms_fatal ("GLK: HGetVol failed");
      return FALSE;
    }
  if (HSetVol (0, file->vRefNum, file->parID) != 0);
    {
      gms_fatal ("GLK: HSetVol failed");
      return FALSE;
    }

  /* Put a CString version of the PString name into argv[1]. */
  argv[1] = gms_malloc (file->name[0] + 1);
  BlockMoveData (file->name + 1, argv[1], file->name[0]);
  argv[1][file->name[0]] = '\0';
  argv[2] = NULL;

  return gms_startup_code (2, argv);
}

static Boolean
gms_mac_whenbuiltin (void)
{
  /* Not implemented yet. */
  return TRUE;
}

Boolean
macglk_startup_code (macglk_startup_t * data)
{
  static OSType gms_mac_gamefile_types[] = { 'MaSc' };

  data->startup_model = macglk_model_ChooseOrBuiltIn;
  data->app_creator = 'cAGL';
  data->gamefile_types = gms_mac_gamefile_types;
  data->num_gamefile_types = sizeof (gms_mac_gamefile_types)
                             / sizeof (*gms_mac_gamefile_types);
  data->savefile_type = 'BINA';
  data->datafile_type = 0x3f3f3f3f;
  data->gamefile = &gms_mac_gamefile;
  data->when_selected = gms_mac_whenselected;
  data->when_builtin = gms_mac_whenbuiltin;
  /* macglk_setprefs(); */
  return TRUE;
}
#endif /* TARGET_OS_MAC */
#endif
