/* vi: set ts=2 shiftwidth=2 expandtab:
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of version 2 of the GNU General Public License
 * as published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

/*
 * os_glk_pictures.c -- AGT Master's Edition pictures, for Spatterlight.
 *
 * Master's Edition games (aver >= AGTME10) list their pictures by name,
 * without extension: pictlist[] for VIEW <noun> and the ShowPicture
 * actions, pixlist[] for the room "PIX" (VIEW SKY and the like).  MRUN.EXE
 * looks for the file beside the game with one of these extensions:
 *
 *   .PCX .P40 .P41 .P42 .P43 .P06 .P16 .P14 .P13 .P19 .P18
 *
 * Every one of them is a PCX file; the number is the DOS video mode the
 * picture was drawn for, in decimal (13 = 0Dh, 320x200x16; 16 = 10h,
 * 640x350x16; 18 = 12h, 640x480x16; 19 = 13h, 320x200x256; 06 and 14 are
 * the CGA and EGA 640x200 modes).  MRUN flips the screen into that mode,
 * centres the picture on black and waits for a key.  At startup it shows
 * <game>.PCX (or <game>.P..) the same way, in 640x350, before the title.
 *
 * Only one of those modes has square pixels, so each picture is decoded,
 * stretched to the shape it had on a 4:3 monitor, blown up by whole pixels
 * so that it stays sharp when the app scales it, and handed to glkimp as a
 * temporary BMP.  The pictures then go into the transcript, inline, sized
 * as they would be on a 640x480-point screen but never wider than the
 * window.  The startup picture takes the whole frame until a key or a
 * click, as it did in DOS.
 *
 * The extensions with no mode we know (.P40-.P43) and pictures too big for
 * their mode keep square pixels.  Hurry! Hurry! Hurry!!'s two odd ones are
 * HOLMES.P06, 360x280 and so not a 640x200 picture whatever the name says,
 * and TIGER.P14, 318x176: that one is taken as a 320x200 picture, which is
 * the only shape in which the tiger does not look stretched.
 *
 * Elsewhere (Gargoyle, and a host that cannot draw) pictcmd() does nothing
 * and the game never asks "Would you like to see the picture?".  Songs
 * (.MUC) are in os_glk_music.c; fonts (.FNT) are not used.
 */

#include "os_glk_internal.h"
#include "filename.h"

#ifdef SPATTERLIGHT

#include <stdint.h>
#include <strings.h>

#define GAGT_PICT_USAGE 0x50696374  /* giblorb_ID_Pict, 'Pict' */
#define GAGT_MAX_DIMENSION 4096
#define GAGT_MAX_PICTURES 256

/* The logical screen a picture is sized against: what a full-screen
   picture becomes, in points. */
#define GAGT_SCREEN_WIDTH 640
#define GAGT_SCREEN_HEIGHT 480

/* The DOS modes' screens, as width, height. */
#define SCREEN_CGA_MEDIUM 320, 200      /* And VGA's 256 colours */
#define SCREEN_CGA_HIGH 640, 200
#define SCREEN_EGA 640, 350
#define SCREEN_VGA 640, 480
#define SCREEN_UNKNOWN 0, 0

/* Glk 0.7.6's fixed point 1.0, for image rules. */
#define GAGT_IMAGE_FULL 0x10000

/* Extensions in order of preference, best picture first, with the screen
   each was drawn for (unknown: square pixels). */
static const struct {
  const char *ext;
  int width, height;
} GAGT_PICTURE_TYPES[] = {
  { ".P18", SCREEN_VGA },
  { ".P19", SCREEN_CGA_MEDIUM },
  { ".P16", SCREEN_EGA },
  { ".P13", SCREEN_CGA_MEDIUM },
  { ".P14", SCREEN_CGA_HIGH },
  { ".P06", SCREEN_CGA_HIGH },
  { ".P40", SCREEN_UNKNOWN }, { ".P41", SCREEN_UNKNOWN },
  { ".P42", SCREEN_UNKNOWN }, { ".P43", SCREEN_UNKNOWN },
  { ".PCX", SCREEN_EGA },
  { NULL, SCREEN_UNKNOWN }
};

/* One entry per file looked for, found or not, so that nothing is decoded
   or searched for twice. */
typedef struct {
  char *name;              /* As the game gives it, plus the kind */
  int kind;                /* pictcmd()'s cmd */
  glui32 resno;            /* glkimp resource, 0 if none */
  int broken;              /* Missing or undecodable: do not try again */
  int width, height;       /* Display size in points, 4:3 corrected */
} gagt_picture_t;

static gagt_picture_t gagt_pictures[GAGT_MAX_PICTURES];
static int gagt_picture_count = 0;


/*---------------------------------------------------------------------*/
/*  Finding the file                                                   */
/*---------------------------------------------------------------------*/

/* gagt_find_game_file() ranks: the extensions' order in the table, or for
   a name given with its extension, only that name. */
static int
gagt_picture_rank (const char *rest)
{
  int i;

  for (i = 0; GAGT_PICTURE_TYPES[i].ext; i++)
    if (strcasecmp (rest, GAGT_PICTURE_TYPES[i].ext) == 0)
      return i;
  return -1;
}

static int
gagt_picture_exact (const char *rest)
{
  return *rest == '\0' ? 0 : -1;
}

/* The screen a picture with extension ext was drawn for; 0 x 0 if not
   known. */
static void
gagt_picture_screen (const char *ext, int *screen_w, int *screen_h)
{
  int rank = ext ? gagt_picture_rank (ext) : -1;

  *screen_w = rank < 0 ? 0 : GAGT_PICTURE_TYPES[rank].width;
  *screen_h = rank < 0 ? 0 : GAGT_PICTURE_TYPES[rank].height;
}

/*
 * Find name in the game's folder, in any case: as it is if it has an
 * extension, otherwise with the best extension present.  Returns a
 * malloc'd path, and the screen the picture was drawn for.
 */
static char *
gagt_picture_find (const char *name, int *screen_w, int *screen_h)
{
  char *path;
  int rank;

  if (strchr (name, '.'))
    {
      path = gagt_find_game_file (name, gagt_picture_exact, NULL);
      if (path)
        gagt_picture_screen (strrchr (name, '.'), screen_w, screen_h);
    }
  else
    {
      path = gagt_find_game_file (name, gagt_picture_rank, &rank);
      if (path)
        {
          *screen_w = GAGT_PICTURE_TYPES[rank].width;
          *screen_h = GAGT_PICTURE_TYPES[rank].height;
        }
    }
  return path;
}


/*---------------------------------------------------------------------*/
/*  Decoding                                                           */
/*---------------------------------------------------------------------*/

/* The PCX header: 128 bytes, little-endian words. */
enum {
  PCX_MAGIC_AT = 0,           /* PCX_MAGIC */
  PCX_ENCODING = 2,           /* 1: run-length */
  PCX_BITS_PER_PIXEL = 3,
  PCX_XMIN = 4, PCX_YMIN = 6, PCX_XMAX = 8, PCX_YMAX = 10,
  PCX_EGA_PALETTE = 16,       /* 16 RGB triples */
  PCX_PLANES = 65,
  PCX_BYTES_PER_LINE = 66,    /* Of one plane */
  PCX_SCREEN_WIDTH = 70, PCX_SCREEN_HEIGHT = 72,
  PCX_HEADER_SIZE = 128
};
#define PCX_MAGIC 0x0A
#define PCX_VGA_PALETTE_MARK 0x0C   /* Before the 768 bytes at the end */
#define PCX_PALETTE_SIZE 768

/* Run-length decode one row of every plane, need bytes, into line; a short
   file leaves the rest zero.  Advances *p. */
static void
gagt_pcx_unpack_row (const unsigned char **p, const unsigned char *end,
                     unsigned char *line, int need)
{
  int got = 0;

  while (got < need && *p < end)
    {
      int c = *(*p)++;
      if ((c & 0xC0) == 0xC0)
        {
          int count = c & 0x3F;
          if (*p == end)
            break;
          c = *(*p)++;
          while (count-- > 0 && got < need)
            line[got++] = c;
        }
      else
        line[got++] = c;
    }
  if (got < need)
    memset (line + got, 0, need - got);
}

/* The 768-byte RGB palette: VGA's at the end of the file (grey if it is
   missing), black and white for CGA, the header's 16 colours for EGA. */
static void
gagt_pcx_palette (const unsigned char *data, long length, int bpp,
                  int planes, unsigned char *palette)
{
  int i;

  memset (palette, 0, PCX_PALETTE_SIZE);
  if (bpp == 8 && length >= PCX_PALETTE_SIZE + 1
      && data[length - PCX_PALETTE_SIZE - 1] == PCX_VGA_PALETTE_MARK)
    memcpy (palette, data + length - PCX_PALETTE_SIZE, PCX_PALETTE_SIZE);
  else if (bpp == 8)
    for (i = 0; i < 256; i++)
      palette[i * 3] = palette[i * 3 + 1] = palette[i * 3 + 2] = i;
  else if (planes == 1)
    {
      /* CGA high resolution: black and white */
      palette[3] = palette[4] = palette[5] = 0xFF;
    }
  else
    memcpy (palette, data + PCX_EGA_PALETTE, 48);
}

/*
 * Decode a PCX file to one byte per pixel and a 768-byte RGB palette:
 * 8 bits in one plane with the palette at the end, or 1 bit in up to four
 * planes with the palette in the header.  These are the kinds MRUN reads
 * ("must be a CGA, EGA, VGA, or MCGA image").
 */
static unsigned char *
gagt_pcx_decode (const unsigned char *data, long length,
                 int *width, int *height, unsigned char *palette)
{
  int bpp, planes, bpl, w, h, x, y, plane;
  const unsigned char *p, *end;
  unsigned char *pixels, *line;

  if (length < PCX_HEADER_SIZE + 1 || data[PCX_MAGIC_AT] != PCX_MAGIC
      || data[PCX_ENCODING] != 1)
    return NULL;
  bpp = data[PCX_BITS_PER_PIXEL];
  w = gagt_get_le16 (data + PCX_XMAX) - gagt_get_le16 (data + PCX_XMIN) + 1;
  h = gagt_get_le16 (data + PCX_YMAX) - gagt_get_le16 (data + PCX_YMIN) + 1;
  planes = data[PCX_PLANES];
  bpl = gagt_get_le16 (data + PCX_BYTES_PER_LINE);
  if (w <= 0 || h <= 0 || w > GAGT_MAX_DIMENSION || h > GAGT_MAX_DIMENSION)
    return NULL;
  if (!((bpp == 8 && planes == 1) || (bpp == 1 && planes >= 1 && planes <= 4)))
    return NULL;
  if (bpl < (bpp == 8 ? w : (w + 7) / 8))
    return NULL;

  pixels = calloc ((size_t) w * h, 1);
  line = malloc ((size_t) bpl * planes);
  if (!pixels || !line)
    {
      free (pixels);
      free (line);
      return NULL;
    }

  p = data + PCX_HEADER_SIZE;
  end = data + length;
  for (y = 0; y < h; y++)
    {
      gagt_pcx_unpack_row (&p, end, line, bpl * planes);
      if (bpp == 8)
        memcpy (pixels + (size_t) y * w, line, w);
      else
        for (x = 0; x < w; x++)
          for (plane = 0; plane < planes; plane++)
            if (line[plane * bpl + (x >> 3)] & (0x80 >> (x & 7)))
              pixels[(size_t) y * w + x] |= 1 << plane;
    }
  free (line);

  gagt_pcx_palette (data, length, bpp, planes, palette);
  *width = w;
  *height = h;
  return pixels;
}

/*
 * Stretch the picture by whole pixels across and by the pixel aspect ratio
 * down, nearest neighbour, so that it keeps its hard edges.  Rows are
 * repeated unevenly where the ratio is not whole (4.8 times for 320x200),
 * which at this size cannot be seen.
 */
static unsigned char *
gagt_picture_stretch (const unsigned char *pixels, int w, int h,
                      int scale_x, int out_h)
{
  unsigned char *out;
  int x, y, out_w = w * scale_x;

  out = malloc ((size_t) out_w * out_h);
  if (!out)
    return NULL;
  for (y = 0; y < out_h; y++)
    {
      const unsigned char *src = pixels + (size_t) ((long) y * h / out_h) * w;
      unsigned char *dst = out + (size_t) y * out_w;
      for (x = 0; x < out_w; x++)
        dst[x] = src[x / scale_x];
    }
  return out;
}

/* A BMP file: header, 256 colours of four bytes, rows bottom up. */
enum {
  BMP_FILE_SIZE = 2,          /* Long words, but for the three marked */
  BMP_PIXELS_AT = 10,
  BMP_INFO_SIZE = 14,         /* Of the header from here on */
  BMP_WIDTH = 18, BMP_HEIGHT = 22,
  BMP_PLANES = 26,            /* Word */
  BMP_BITS_PER_PIXEL = 28,    /* Word */
  BMP_IMAGE_SIZE = 34,
  BMP_COLOURS = 46,
  BMP_HEADER_SIZE = 54,
  BMP_PALETTE_SIZE = 256 * 4  /* Blue, green, red, 0 */
};

/* The picture as an 8-bit palettised BMP, malloc'd; NULL if there is no
   memory for it. */
static unsigned char *
gagt_bmp_make (int w, int h, const unsigned char *palette,
               const unsigned char *pixels, long *length)
{
  unsigned char *bmp, *p;
  int rowbytes = (w + 3) & ~3, i, y;
  long imagesize = (long) rowbytes * h;

  *length = BMP_HEADER_SIZE + BMP_PALETTE_SIZE + imagesize;
  bmp = calloc ((size_t) *length, 1);
  if (!bmp)
    return NULL;

  bmp[0] = 'B';
  bmp[1] = 'M';
  gagt_put_le32 (bmp + BMP_FILE_SIZE, (glui32) *length);
  gagt_put_le32 (bmp + BMP_PIXELS_AT, BMP_HEADER_SIZE + BMP_PALETTE_SIZE);
  gagt_put_le32 (bmp + BMP_INFO_SIZE, BMP_HEADER_SIZE - BMP_INFO_SIZE);
  gagt_put_le32 (bmp + BMP_WIDTH, (glui32) w);
  gagt_put_le32 (bmp + BMP_HEIGHT, (glui32) h);
  gagt_put_le16 (bmp + BMP_PLANES, 1);
  gagt_put_le16 (bmp + BMP_BITS_PER_PIXEL, 8);
  gagt_put_le32 (bmp + BMP_IMAGE_SIZE, (glui32) imagesize);
  gagt_put_le32 (bmp + BMP_COLOURS, 256);

  p = bmp + BMP_HEADER_SIZE;
  for (i = 0; i < 256; i++, p += 4)
    {
      p[0] = palette[i * 3 + 2];
      p[1] = palette[i * 3 + 1];
      p[2] = palette[i * 3];
    }
  for (y = h - 1; y >= 0; y--, p += rowbytes)
    memcpy (p, pixels + (size_t) y * w, w);
  return bmp;
}

static int
gagt_same_screen (int w, int h, int screen_w, int screen_h)
{
  return w == screen_w && h == screen_h;
}

/* A PCX file says what screen it was saved from; believe it over the
   extension's 640x350 when it is one of the EGA or VGA screens. */
static void
gagt_picture_screen_for (const unsigned char *data, long length,
                         int *screen_w, int *screen_h)
{
  int hs, vs;

  if (!gagt_same_screen (*screen_w, *screen_h, SCREEN_EGA)
      || length < PCX_SCREEN_HEIGHT + 2 || data[PCX_MAGIC_AT] != PCX_MAGIC)
    return;
  hs = gagt_get_le16 (data + PCX_SCREEN_WIDTH);
  vs = gagt_get_le16 (data + PCX_SCREEN_HEIGHT);
  if (gagt_same_screen (hs, vs, SCREEN_CGA_MEDIUM)
      || gagt_same_screen (hs, vs, SCREEN_CGA_HIGH)
      || gagt_same_screen (hs, vs, SCREEN_VGA))
    {
      *screen_w = hs;
      *screen_h = vs;
    }
}

/* How a w x h picture drawn for a screen_w x screen_h screen (0 x 0:
   unknown) is shown: its pixel's height over its width with the screen
   filling 4:3, points per pixel across, the whole number of device pixels
   each pixel becomes across, and the stretched bitmap's height. */
typedef struct {
  double aspect, points;
  int scale_x, out_h;
} gagt_geometry_t;

static gagt_geometry_t
gagt_picture_geometry (int w, int h, int screen_w, int screen_h)
{
  gagt_geometry_t g;

  if (screen_w > 0 && w <= screen_w && h <= screen_h)
    {
      g.aspect = (3.0 * screen_w) / (4.0 * screen_h);
      g.points = (double) GAGT_SCREEN_WIDTH / screen_w;
    }
  else
    {
      g.aspect = 1.0;
      g.points = 1.0;
    }

  /* Two device pixels to the point, at least one to the pixel */
  g.scale_x = (int) (2.0 * g.points + 0.5);
  if (g.scale_x < 1)
    g.scale_x = 1;
  while (g.scale_x > 1 && (long) w * g.scale_x > GAGT_MAX_DIMENSION)
    g.scale_x--;
  g.out_h = (int) (h * g.aspect * g.scale_x + 0.5);
  if (g.out_h < 1)
    g.out_h = 1;
  if (g.out_h > GAGT_MAX_DIMENSION)
    g.out_h = GAGT_MAX_DIMENSION;
  return g;
}

/*
 * Decode the file, correct its shape for the screen it was drawn for and
 * register it with glkimp.  Fills in the entry's resource and size.
 */
static int
gagt_picture_load (gagt_picture_t *picture)
{
  char *path;
  unsigned char *data, *pixels, *stretched, *bmp, palette[PCX_PALETTE_SIZE];
  long length, bmplength;
  int screen_w = 0, screen_h = 0, w, h;
  gagt_geometry_t g;

  path = gagt_picture_find (picture->name, &screen_w, &screen_h);
  if (!path)
    return FALSE;
  data = gagt_read_game_file (path, 0x400000, &length);
  free (path);
  if (!data)
    return FALSE;   /* rmalloc'd: rfree() it */

  gagt_picture_screen_for (data, length, &screen_w, &screen_h);
  pixels = gagt_pcx_decode (data, length, &w, &h, palette);
  rfree (data);
  if (!pixels)
    return FALSE;

  /* A 640x200 picture no wider than 320 is a 320x200 one (TIGER.P14) */
  if (gagt_same_screen (screen_w, screen_h, SCREEN_CGA_HIGH) && w <= 320)
    screen_w = 320;

  g = gagt_picture_geometry (w, h, screen_w, screen_h);
  stretched = gagt_picture_stretch (pixels, w, h, g.scale_x, g.out_h);
  free (pixels);
  if (!stretched)
    return FALSE;

  bmp = gagt_bmp_make (w * g.scale_x, g.out_h, palette, stretched, &bmplength);
  free (stretched);
  if (!bmp)
    return FALSE;
  picture->resno = gagt_temp_resource (GAGT_PICT_USAGE, "agtpict", ".bmp",
                                       bmp, bmplength);
  free (bmp);
  picture->width = (int) (w * g.points + 0.5);
  picture->height = (int) (h * g.aspect * g.points + 0.5);
  return picture->resno != 0;
}


/*---------------------------------------------------------------------*/
/*  Picture lookup                                                     */
/*---------------------------------------------------------------------*/

/* The file name pictcmd()'s arguments stand for, or NULL. */
static const char *
gagt_picture_name (int cmd, int pict)
{
  switch (cmd)
    {
    case PICT_SHOW:
      return pictlist && pict >= 0 && pict < maxpict ? pictlist[pict] : NULL;
    case PICT_ROOM:
      return pixlist && pict >= 0 && pict < maxpix ? pixlist[pict] : NULL;
    case PICT_TITLE:
      return game_base (hold_fc);
    default:
      return NULL;
    }
}

/* Can the host draw pictures into the transcript at all? */
static int
gagt_pictures_drawable (void)
{
  return glk_gestalt (gestalt_Graphics, 0)
         && glk_gestalt (gestalt_DrawImage, wintype_TextBuffer);
}

/* The loaded picture for pictcmd()'s arguments, or NULL. */
static gagt_picture_t *
gagt_picture_get (int cmd, int pict)
{
  const char *name;
  gagt_picture_t *picture;
  int index;

  name = gagt_picture_name (cmd, pict);
  if (!name || !*name)
    return NULL;

  for (index = 0; index < gagt_picture_count; index++)
    {
      picture = gagt_pictures + index;
      if (picture->kind == cmd && strcmp (picture->name, name) == 0)
        return picture->broken ? NULL : picture;
    }

  if (gagt_picture_count == GAGT_MAX_PICTURES)
    return NULL;
  picture = gagt_pictures + gagt_picture_count++;
  memset (picture, 0, sizeof *picture);
  picture->name = gagt_malloc (strlen (name) + 1);
  strcpy (picture->name, name);
  picture->kind = cmd;
  if (!gagt_picture_load (picture))
    {
      picture->broken = TRUE;
      return NULL;
    }
  return picture;
}


/*---------------------------------------------------------------------*/
/*  The startup picture                                                */
/*---------------------------------------------------------------------*/

static winid_t gagt_picture_window = NULL;
static gagt_picture_t *gagt_window_picture = NULL;

/*
 * Draw the picture as MRUN did: centred on black, the size it would be on
 * a 4:3 screen as big as the window allows.
 */
void
gagt_pictures_redraw (void)
{
  glui32 ww, wh, dw, dh;
  double scale;

  if (!gagt_picture_window || !gagt_window_picture)
    return;
  glk_window_get_size (gagt_picture_window, &ww, &wh);
  glk_window_clear (gagt_picture_window);
  if (ww == 0 || wh == 0)
    return;

  scale = (double) ww / GAGT_SCREEN_WIDTH;
  if ((double) wh / GAGT_SCREEN_HEIGHT < scale)
    scale = (double) wh / GAGT_SCREEN_HEIGHT;
  dw = (glui32) (gagt_window_picture->width * scale + 0.5);
  dh = (glui32) (gagt_window_picture->height * scale + 0.5);
  if (dw > ww)
    {
      dh = (glui32) ((uint64_t) dh * ww / dw);
      dw = ww;
    }
  if (dh > wh)
    {
      dw = (glui32) ((uint64_t) dw * wh / dh);
      dh = wh;
    }
  if (dw == 0 || dh == 0)
    return;

  glk_image_draw_scaled (gagt_picture_window, gagt_window_picture->resno,
                         (glsi32) (ww - dw) / 2, (glsi32) (wh - dh) / 2,
                         dw, dh);
}

/* Forget the pictures: the next game may have others by the same names. */
void
gagt_pictures_reset (void)
{
  int index;

  for (index = 0; index < gagt_picture_count; index++)
    free (gagt_pictures[index].name);
  gagt_picture_count = 0;
  gagt_window_picture = NULL;
}

/*
 * Cover the whole frame, status line included, with the picture until a
 * key or a click.  FALSE if the host will not give us the window.
 */
static int
gagt_picture_show_fullscreen (gagt_picture_t *picture)
{
  event_t event;
  winid_t keywin;

  if (!glk_gestalt (gestalt_DrawImage, wintype_Graphics))
    return FALSE;

  gagt_picture_window = glk_window_open (glk_window_get_root (),
                                         winmethod_Above
                                         | winmethod_Proportional,
                                         100, wintype_Graphics, 0);
  if (!gagt_picture_window)
    return FALSE;
  glk_window_set_background_color (gagt_picture_window, 0x000000);
  gagt_window_picture = picture;
  gagt_pictures_redraw ();

  /* Keys go to the graphics window where the host allows it, otherwise to
     the squeezed main window, which still has the focus. */
  keywin = glk_gestalt (gestalt_GraphicsCharInput, 0)
           ? gagt_picture_window : gagt_main_window;
  glk_request_char_event (keywin);
  glk_request_mouse_event (gagt_picture_window);
  gagt_event_wait (evtype_CharInput, evtype_MouseInput, &event);
  if (event.type == evtype_MouseInput)
    glk_cancel_char_event (keywin);
  else
    glk_cancel_mouse_event (gagt_picture_window);

  glk_window_close (gagt_picture_window, NULL);
  gagt_picture_window = NULL;
  gagt_window_picture = NULL;
  glk_set_window (gagt_main_window);
  return TRUE;
}


/*---------------------------------------------------------------------*/
/*  The interpreter's calls                                            */
/*---------------------------------------------------------------------*/

/*
 * Whether the picture pictcmd(cmd, pict) would show is there to be shown:
 * the IfYShowPicture actions ask "Would you like to see the picture?" only
 * then.
 */
rbool
agt_picture_available (int cmd, int pict)
{
  return gagt_pictures_drawable () && gagt_picture_get (cmd, pict) != NULL;
}

/*
 * pictcmd()
 *
 * 1 = global picture pictlist[pict], 2 = room picture pixlist[pict],
 * 3 = the startup picture, <gamename>.PCX or <gamename>.P..
 */
void
pictcmd (int cmd, int pict)
{
  gagt_picture_t *picture;

  if (!gagt_pictures_drawable ())
    return;
  picture = gagt_picture_get (cmd, pict);
  if (!picture)
    return;

  gagt_output_flush ();
  if (cmd == PICT_TITLE && gagt_picture_show_fullscreen (picture))
    return;

  /* Sized as on a 640x480 screen, the aspect ratio kept, but never wider
     than the window. */
  glk_image_draw_scaled_ext (gagt_main_window, picture->resno,
                             imagealign_InlineUp, 0,
                             picture->width, GAGT_IMAGE_FULL,
                             imagerule_WidthFixed | imagerule_AspectRatio,
                             GAGT_IMAGE_FULL);
  glk_put_char_stream (glk_window_get_stream (gagt_main_window), '\n');
}

#else /* !SPATTERLIGHT */

rbool
agt_picture_available (int cmd, int pict)
{
  (void) cmd;
  (void) pict;
  return FALSE;
}

void
pictcmd (int cmd, int pict)
{
  (void) cmd;
  (void) pict;
}

void
gagt_pictures_reset (void)
{
}

void
gagt_pictures_redraw (void)
{
}

#endif /* SPATTERLIGHT */
