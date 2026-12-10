/*
 * glk_items.c -- the items window of the Magnetic Windows games.
 *
 * See glk.c for the authors and the licence.
 */

#include "glk_internal.h"
#include "gi_blorb.h"


/*
 * The items window is a text buffer at the right of the main window that
 * lists what the player carries and wears and what is in the room, in place
 * of the two icon windows of Magnetic Windows.  The game gives the lists,
 * and with each thing the name of its icon.  Where the library can draw it,
 * the icon stands in the margin with the name beside it; both are a
 * hyperlink, where the library has them, that examines the thing.
 */
enum { GMS_ITEMS_WIDTH = 10, GMS_ITEMS_MAX = 64 };

/* The width the items window was last given, in characters. */
static glui32 gms_items_width = 0;

/* What the items window shows, so that it is only redrawn on a change. */
static glui32 gms_items_shown = 0;

/* Whether the open items window is the tall one, and whether the other
   windows were last redrawn around a tall one; see gms_items_arrange(). */
static int gms_items_open_tall = FALSE;
static int gms_items_drawn_tall = FALSE;


/*
 * gms_items_possible()
 *
 * Return TRUE if the game is one that has item lists: a Magnetic Windows
 * game, which is also the only kind that reports exits.
 */
int
gms_items_possible (void)
{
  return gms_room.exits_known && gms_window.main;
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

  if (!gms_window.items)
    return;

  glk_window_get_size (gms_window.main, &main_width, NULL);
  glk_window_get_size (gms_window.items, &items_width, NULL);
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
      glk_window_set_arrangement (glk_window_get_parent (gms_window.items),
                                  winmethod_Right | winmethod_Fixed,
                                  width, gms_window.items);
    }
}


/*
 * gms_items_split()
 *
 * Return the window to split to open the items window.  The usual one is at
 * the right of the main window only, under the graphics window.  The tall
 * one is at the right of the graphics and main windows together, from below
 * the status window down: it splits the pair window that holds everything
 * under the status window, or the root window if there is no status window.
 */
static winid_t
gms_items_split (int tall)
{
  winid_t split = NULL;

  if (!tall)
    return gms_window.main;

  if (gms_window.status)
    split = glk_window_get_sibling (gms_window.status);
  if (!split)
    split = glk_window_get_root ();
  return split;
}


/*
 * gms_items_close()
 *
 * Close the items window, if it is open.
 */
static void
gms_items_close (void)
{
  if (gms_window.items)
    {
      glk_window_close (gms_window.items, NULL);
      gms_window.items = NULL;
    }
}


/*
 * gms_items_arrange()
 *
 * Open or close the items window to match the settings.  A window of the
 * wrong shape, tall or not, is closed and opened again.
 *
 * The tall window takes its width from the graphics window as well, and
 * the program opening or closing a window brings no Arrange event, so then
 * the windows that depend on their size are redrawn here.
 */
void
gms_items_arrange (void)
{
  if (gms_option.items && gms_items_possible ())
    {
      if (gms_window.items && gms_items_open_tall != gms_option.items_tall)
        gms_items_close ();

      if (!gms_window.items)
        {
          glui32 width;

          glk_window_get_size (gms_window.main, &width, NULL);
          width /= 3;
          if (width > GMS_ITEMS_WIDTH)
            width = GMS_ITEMS_WIDTH;
          if (width < 1)
            width = 1;
          gms_items_width = width;
          gms_window.items = glk_window_open (gms_items_split
                                                (gms_option.items_tall),
                                              winmethod_Right
                                              | winmethod_Fixed,
                                              width,
                                              wintype_TextBuffer, 0);
          gms_items_open_tall = gms_option.items_tall;
          gms_items_shown = 0;
#if defined (GLK_MODULE_GARGLK_MORE_PROMPT)
          /*
           * The window is redrawn every turn, so a [more] prompt in it
           * would hold up input to the main window until it was paged.
           */
          if (gms_window.items)
            garglk_window_set_more_prompt (gms_window.items, FALSE);
#endif
        }
    }
  else
    gms_items_close ();

  if (gms_items_drawn_tall != (gms_window.items && gms_items_open_tall))
    {
      gms_items_drawn_tall = !gms_items_drawn_tall;
      gms_redraw_all ();
    }
}


/*
 * gms_items_reopen()
 *
 * Close any items window and open a new one, tall or not.  Return TRUE if
 * it opened.
 */
int
gms_items_reopen (int tall)
{
  gms_items_close ();
  gms_option.items = TRUE;
  gms_option.items_tall = tall;
  gms_items_arrange ();
  if (!gms_window.items)
    gms_option.items = FALSE;
  return gms_window.items != NULL;
}


/*
 * Item icons need a way to make a picture into a Glk image: the temporary
 * files of Spatterlight, or Gargoyle's garglk_add_resource_from_memory().
 * Without one, the items window lists names only.
 */
#if defined (SPATTERLIGHT) || defined (GLK_MODULE_GARGLK_MEMORY_RESOURCES)
#define GMS_ITEM_ICONS
#endif

#if defined (GMS_ITEM_ICONS)

/*
 * The icons are 24 pixels square and one bit deep, which is small on a
 * modern display.  They are drawn at twice that size, from pictures of
 * four times the size so that they stay sharp on a display with two pixels
 * to the point.  Each icon is made into a PNG the first time it is wanted.
 * Gargoyle takes the PNG from memory; Spatterlight draws pictures from
 * files, so there it goes to the end of one temporary file that is kept
 * for the session.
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


/*
 * gms_png_put32()
 *
 * Write a number to a PNG, most significant byte first.
 */
static void
gms_png_put32 (type8 *out, glui32 value)
{
  out[0] = (value >> 24) & 0xff;
  out[1] = (value >> 16) & 0xff;
  out[2] = (value >> 8) & 0xff;
  out[3] = value & 0xff;
}


/*
 * gms_png_chunk()
 *
 * Finish the PNG chunk at out, whose type and data of the given length are
 * in place after the room left for the length: write the length and the
 * CRC.  Returns the size of the whole chunk.
 */
static glui32
gms_png_chunk (type8 *out, glui32 length)
{
  glui32 crc = 0xffffffffu, index;
  int bit;

  gms_png_put32 (out, length);
  for (index = 4; index < 8 + length; index++)
    {
      crc ^= out[index];
      for (bit = 0; bit < 8; bit++)
        crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1)));
    }
  gms_png_put32 (out + 8 + length, crc ^ 0xffffffffu);
  return 12 + length;
}


/*
 * gms_icon_png()
 *
 * Make an icon into a one-bit grey PNG, black on white, each pixel of it
 * a square of scale pixels.  The image data is stored, not compressed: an
 * icon is small.  Returns the PNG, to be freed, and its length, or NULL.
 */
static type8 *
gms_icon_png (const type8 *bits, glui32 width, glui32 height,
              glui32 row_bytes, glui32 scale, glui32 *length)
{
  static const type8 signature[8] = {
    0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'
  };
  glui32 out_width = width * scale, out_height = height * scale;
  glui32 out_row = 1 + (out_width + 7) / 8;
  glui32 raw_size = out_row * out_height;
  glui32 blocks = (raw_size + 0xfffe) / 0xffff;
  glui32 idat_size = 2 + 5 * blocks + raw_size + 4;
  glui32 adler_low = 1, adler_high = 0, x, y, done, position;
  type8 *png, *raw;

  png = malloc (8 + 25 + 12 + idat_size + 12);
  if (!png)
    return NULL;
  memcpy (png, signature, sizeof (signature));
  position = sizeof (signature);

  /* The header: one bit to the pixel, grey, no interlacing. */
  memcpy (png + position + 4, "IHDR", 4);
  gms_png_put32 (png + position + 8, out_width);
  gms_png_put32 (png + position + 12, out_height);
  png[position + 16] = 1;
  png[position + 17] = 0;
  png[position + 18] = 0;
  png[position + 19] = 0;
  png[position + 20] = 0;
  position += gms_png_chunk (png + position, 13);

  /*
   * The rows, each after a byte for no filter, go to the end of the IDAT
   * chunk, to be moved down into stored blocks.  A set bit is white in a
   * grey PNG, and a set bit of an icon is black.
   */
  raw = png + position + 8 + idat_size - raw_size;
  for (y = 0; y < out_height; y++)
    {
      const type8 *source = bits + (y / scale) * row_bytes;
      type8 *row = raw + y * out_row;

      row[0] = 0;
      memset (row + 1, 0xff, out_row - 1);
      for (x = 0; x < out_width; x++)
        {
          glui32 pixel = x / scale;

          if (source[pixel >> 3] & (1 << (pixel & 7)))
            row[1 + (x >> 3)] &= ~(0x80 >> (x & 7));
        }
    }
  for (x = 0; x < raw_size; x++)
    {
      adler_low = (adler_low + raw[x]) % 65521;
      adler_high = (adler_high + adler_low) % 65521;
    }

  /* A zlib stream of stored blocks.  The data only ever moves down. */
  memcpy (png + position + 4, "IDAT", 4);
  {
    type8 *out = png + position + 8;

    *out++ = 0x78;
    *out++ = 0x01;
    for (done = 0; done < raw_size;)
      {
        glui32 size = raw_size - done > 0xffff ? 0xffff : raw_size - done;

        out[0] = done + size == raw_size ? 1 : 0;
        out[1] = size & 0xff;
        out[2] = size >> 8;
        out[3] = ~size & 0xff;
        out[4] = (~size >> 8) & 0xff;
        memmove (out + 5, raw + done, size);
        out += 5 + size;
        done += size;
      }
    gms_png_put32 (out, adler_high << 16 | adler_low);
  }
  position += gms_png_chunk (png + position, idat_size);

  memcpy (png + position + 4, "IEND", 4);
  position += gms_png_chunk (png + position, 0);

  *length = position;
  return png;
}


#if defined (SPATTERLIGHT)

static char gms_icon_path[1024];

/*
 * gms_icon_register()
 *
 * Add a PNG to the temporary file, and return its Glk image, or 0.
 */
static glui32
gms_icon_register (const type8 *png, glui32 length)
{
  long start;
  FILE *stream;
  int written;

  if (!gms_icon_path[0])
    {
      const char *folder;
      int descriptor;

      /* glkimp's session folder, which goes when the interpreter exits */
      gettempdir ();
      folder = tempdir;
      if (!folder[0])
        folder = getenv ("TMPDIR");
      if (!folder || !folder[0])
        folder = "/tmp";
      snprintf (gms_icon_path, sizeof (gms_icon_path),
                "%s%smagneticiconsXXXXXX.png", folder,
                folder[strlen (folder) - 1] == '/' ? "" : "/");
      descriptor = mkstemps (gms_icon_path, 4);
      if (descriptor < 0)
        {
          gms_icon_path[0] = '\0';
          return 0;
        }
      close (descriptor);
    }

  stream = fopen (gms_icon_path, "ab");
  if (!stream)
    return 0;
  fseek (stream, 0, SEEK_END);
  start = ftell (stream);
  written = start >= 0 && fwrite (png, 1, length, stream) == length;
  if (fclose (stream) != 0 || !written)
    return 0;
  return gli_add_resource_from_path (giblorb_ID_Pict, gms_icon_path,
                                     (glui32) start, length);
}

#else

/*
 * gms_icon_register()
 *
 * Give a PNG to Gargoyle, and return its Glk image, or 0.
 */
static glui32
gms_icon_register (const type8 *png, glui32 length)
{
  return garglk_add_resource_from_memory (giblorb_ID_Pict, png, length);
}

#endif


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
  glui32 bits_size, row_bytes, length, image = 0;
  int index;

  if (!gms_option.graphics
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
  data = ms_map_table (gms_tables.map, gms_tables.map_size, name, &size);
  if (data && size >= 6)
    {
      *width = data[0] | (glui32) data[1] << 8;
      *height = data[2] | (glui32) data[3] << 8;
      row_bytes = (*width + 7) / 8;
      bits_size = row_bytes * *height;
      if (*width > 0 && *width <= GMS_ICON_MAX_SIDE
          && *height > 0 && *height <= GMS_ICON_MAX_SIDE
          && bits_size <= size - 6 && row_bytes * 8 >= *width)
        {
          type8 *png = gms_icon_png (data + 6, *width, *height, row_bytes,
                                     GMS_ICON_ZOOM * GMS_ICON_OVERSAMPLE,
                                     &length);

          if (png)
            {
              image = gms_icon_register (png, length);
              free (png);
            }
        }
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
#if defined (GMS_ITEM_ICONS)
      {
        glui32 image, width, height;

        /*
         * The icon has to be the first thing of its line, and the name
         * goes beside it; the next line starts below the icon.
         */
        image = gms_item_icon (items[index], &width, &height);
        icon = image
               && glk_image_draw_scaled (gms_window.items, image,
                                         imagealign_MarginLeft, 0,
                                         width, height);
      }
#endif
      glk_put_string (name);
      if (links)
        glk_set_hyperlink (0);
      glk_put_char ('\n');
      if (icon)
        glk_window_flow_break (gms_window.items);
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
  hash ^= gms_option.graphics ? 1 : 0;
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

  if (!gms_window.items)
    return;

  signature = gms_items_signature ();
  if (signature == gms_items_shown)
    return;
  gms_items_shown = signature;

  glk_set_window (gms_window.items);
  glk_window_clear (gms_window.items);

  gms_items_list ("Carrying", MS_ITEMS_CARRIED);
  gms_items_list ("Wearing", MS_ITEMS_WORN);
  gms_items_list ("Here", MS_ITEMS_ROOM);

  glk_set_window (gms_window.main);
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
