/*
 * glk_items.c -- the items window of the Magnetic Windows games.
 *
 * Split out of glk.c; see glk_internal.h.
 */

#include "glk_internal.h"


/*
 * The items window is a text buffer at the right of the main window that
 * lists what the player carries and wears and what is in the room, in place
 * of the two icon windows of Magnetic Windows.  The game gives the lists,
 * and with each thing the name of its icon.  Where the library can draw it,
 * the icon stands in the margin with the name beside it; both are a
 * hyperlink, where the library has them, that examines the thing.
 */
enum { GMS_ITEMS_WIDTH = 20, GMS_ITEMS_MAX = 64 };

winid_t gms_items_window = NULL;
int gms_items_enabled = FALSE;
type16 gms_items_room = 0;

/*
 * The map tables and the icons of the items window, as the loader gave
 * them; see loaders.h.
 */
type8 *gms_map = NULL;
type32 gms_map_size = 0;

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
type16 gms_map_exits[256];


/*
 * gms_items_possible()
 *
 * Return TRUE if the game is one that has item lists: a Magnetic Windows
 * game, which is also the only kind that reports exits.
 */
int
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
void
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
void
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
void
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
int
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
