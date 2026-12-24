/*
 * glk_map.c -- the map window of the Magnetic Windows games.
 *
 * See glk.c for the authors and the licence.
 */

#include "glk_internal.h"


/*
 * The map is a graphics window at the right of the main window that draws
 * the map of a Magnetic Windows game from the game's own tables and room
 * tiles; see loaders/records.c for their layout.  It follows the original,
 * as read from the Atari ST program of Wonderland and the Amiga one of the
 * Collection: all levels share one sheet, and each level is a pane on it,
 * around its rooms and the names of its areas, put up in front of the
 * others when the player comes to it.  Which panes then stay up, how they
 * are stacked and what border each has is for the game's table of level
 * change actions to say: most games keep one level without a border under
 * the pane of another, and Fish! shows one world at a time.  It shows the
 * rooms the player has been to, the exits the game has reported for them,
 * and the names of the areas reached so far.  The outline of the current
 * room blinks while the game waits for a command.
 *
 * Glk can only fill rectangles, so the map is drawn into a surface of the
 * shared rasteriser (common_utils/rgbsurface.h), which also has the font
 * for the names, and the rows that changed are sent to the window.
 */
enum {
  GMS_MAP_TILE = 24, GMS_MAP_STEP = 36,
  GMS_MAP_PERCENT = 40, GMS_MAP_NOWHERE = 0xffff,
  GMS_MAP_LIST_END = 0xffff,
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
  GMS_MAP_ACTION_BORDER_THIN = 5, GMS_MAP_ACTION_BORDER_FANCY = 6,
  GMS_MAP_ACTION_BORDER_NONE = 7,
  GMS_MAP_ACTION_TO_FRONT = 8, GMS_MAP_ACTION_TO_BACK = 9,

  /* How far the borders of a pane reach outside it. */
  GMS_MAP_BORDER_THIN = 3, GMS_MAP_BORDER_FANCY = 11
};

/* The kinds of exit in the map's list: lines, one of three marks, nothing at
   all, or a picture of its own. */
enum {
  GMS_MAP_EXIT_LINES, GMS_MAP_EXIT_AWAY, GMS_MAP_EXIT_FOREVER,
  GMS_MAP_EXIT_NONE, GMS_MAP_EXIT_RIGHT, GMS_MAP_EXIT_BITMAP
};

/*
 * The map is drawn in the colours of the main window's text, so that it is
 * light on dark where the text is; black on white if the library won't say.
 * The tiles of the rooms are black on white always; see gms_map_tile().
 * gms_map_update() sets them before each drawing.
 */
static glui32 gms_map_paper = 0x00ffffff,
              gms_map_ink = 0x00000000;


/*
 * The panes:
 *   shown, border  for each level whether its pane is up, and its border
 *       (one of the GMS_MAP_ACTION_BORDER_* actions).
 *   order  the levels in the order their panes are stacked, bottom up.
 *   level  the level the player was on when the level change actions last
 *       ran, -1 before the first time.
 *   layers, layer_count  the levels drawn, from the bottom up, for finding
 *       the room at a click: the panes that are up.
 */
static struct {
  type8 shown[GMS_MAP_LEVELS], border[GMS_MAP_LEVELS],
        order[GMS_MAP_LEVELS];
  int level;
  int layers[GMS_MAP_LEVELS + 1], layer_count;
} gms_map_panes = { .level = -1, .layer_count = 0 };

/*
 * The view:
 *   x, y, width, height  where the sheet's origin falls in the window, in
 *       pixels, and the window's size.  A point u of the sheet is at
 *       x + u * zoom / GMS_MAP_TILE.
 *   zoom  how many pixels wide a tile is drawn.  At GMS_MAP_TILE the map is
 *       as the original draws it, and at twice that each of its pixels is
 *       doubled.  Zoomed out the tiles are empty boxes; see gms_map_tile().
 *   follow, followed  while following, the player's room is kept in the
 *       middle (as far as the sheet's edges allow); a pan stops that until
 *       the player goes to another room.  followed is the room the view
 *       last followed.
 *   center_x, center_y  the point of the sheet in the middle of the view.
 */
static struct {
  int x, y, width, height;
  int zoom;
  int follow, followed;
  int center_x, center_y;
} gms_map_view = {
  .x = 0, .y = 0, .width = 0, .height = 0, .zoom = GMS_MAP_TILE,
  .follow = TRUE, .followed = 0, .center_x = 0, .center_y = 0
};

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
/*
 * The strip's height, 0 without buttons, and the buttons that can be used
 * now, a bit for each.
 */
static struct {
  int h;
  unsigned int enabled;
} gms_map_chrome = { 0, 0 };

/* The top of the row of buttons, in the strip at the bottom. */
#define GMS_MAP_BTN_TOP \
  (gms_map_view.height - GMS_MAP_BTN_PAD - GMS_MAP_BTN_SIZE)

/*
 * The surface being drawn, and the one the window shows.  The second has no
 * pixels when the window may have lost its contents.
 */
static rgbsurf_t gms_map_surface = { 0, 0, NULL },
                 gms_map_shown = { 0, 0, NULL };


/*
 * gms_map_table()
 *
 * Find a table of the map by name; see loaders/records.c.  Its data is NULL
 * and its length 0 if there is none.
 */
typedef struct {
  const type8 *data;
  type32 length;
} gms_map_table_t;

static gms_map_table_t
gms_map_table (const char *name)
{
  gms_map_table_t table;

  table.data = ms_map_table (gms_tables.map, gms_tables.map_size, name,
                             &table.length);
  return table;
}


/*
 * gms_map_possible()
 *
 * Return TRUE if the game has a map and the library can draw it.
 */
int
gms_map_possible (void)
{
  /* The buffer has the icons of the item windows too, in every game. */
  return gms_map_table ("maporg").data
         && gms_window.main && glk_gestalt (gestalt_Graphics, 0);
}


/*
 * gms_map_arrange()
 *
 * Open or close the map window to match the setting.
 */
void
gms_map_arrange (void)
{
  if (gms_option.map && gms_map_possible ())
    {
      if (!gms_window.map)
        {
          gms_window.map = glk_window_open (gms_window.main,
                                            winmethod_Right
                                            | winmethod_Proportional,
                                            GMS_MAP_PERCENT,
                                            wintype_Graphics, 0);
          if (!gms_window.map)
            gms_option.map = FALSE;
        }
    }
  else if (gms_window.map)
    {
      gms_window_close (&gms_window.map);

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
  return le16 (table);
}


/*
 * The tables of the map.  Of its rooms, from 1: where on the sheet the tile
 * of each goes, its level, its tile, and which exits lead out of it.  Then
 * the exits, the rooms with stairs in their own tile, the names of the
 * areas with their rooms and places, and the level change actions.  rooms
 * is how many rooms the first three have, and wide is TRUE if the tiles
 * are words, as in the Collection, and not bytes, as in Wonderland.  All
 * but the first two may be missing.
 */
typedef struct {
  gms_map_table_t origins, levels, tiles, directions, exits, stairs,
                  area_names, area_rooms, area_places, actions;
  int rooms, wide;
} gms_map_tables_t;


/*
 * gms_map_load_tables()
 *
 * Find the tables of the map.  Returns FALSE if there is no map.
 */
static int
gms_map_load_tables (gms_map_tables_t *t)
{
  t->origins = gms_map_table ("maporg");
  t->levels = gms_map_table ("maplev");
  t->tiles = gms_map_table ("maptok");
  t->directions = gms_map_table ("mapdat");
  t->exits = gms_map_table ("mapexi");
  t->stairs = gms_map_table ("mapsir");
  t->area_names = gms_map_table ("mapcdt");
  t->area_rooms = gms_map_table ("mapcdr");
  t->area_places = gms_map_table ("mapcdo");
  t->actions = gms_map_table ("maplca");
  if (!t->origins.data || !t->levels.data)
    return FALSE;

  t->rooms = t->origins.length / 4;
  if ((type32) t->rooms > t->levels.length)
    t->rooms = t->levels.length;
  t->wide = t->rooms > 0 && t->tiles.length >= 2 * (t->origins.length / 4);
  if (t->tiles.data && (type32) t->rooms > t->tiles.length / (t->wide ? 2 : 1))
    t->rooms = t->tiles.length / (t->wide ? 2 : 1);
  if (t->rooms >= GMS_MAP_ROOMS)
    t->rooms = GMS_MAP_ROOMS - 1;
  return TRUE;
}


/*
 * gms_map_origin()
 *
 * Read where on the sheet the tile of a room, from 1, goes.  Returns FALSE
 * if the room isn't on the sheet.
 */
static int
gms_map_origin (const gms_map_tables_t *t, int room, int *x, int *y)
{
  *x = gms_map_word (t->origins.data + 4 * (room - 1));
  *y = gms_map_word (t->origins.data + 4 * (room - 1) + 2);
  return *x != GMS_MAP_NOWHERE && *y != GMS_MAP_NOWHERE;
}


/*
 * gms_map_level()
 *
 * Return the level of a room, from 1.
 */
static int
gms_map_level (const gms_map_tables_t *t, int room)
{
  return t->levels.data[room - 1];
}


/*
 * A rectangle of the sheet, right and bottom not included, and one that
 * holds nothing, which gms_map_grow() can start from.
 */
typedef struct {
  int left, top, right, bottom;
} gms_map_rect_t;

static const gms_map_rect_t GMS_MAP_EMPTY = {
  INT_MAX, INT_MAX, INT_MIN, INT_MIN
};

static int
gms_map_is_empty (const gms_map_rect_t *rect)
{
  return rect->left >= rect->right || rect->top >= rect->bottom;
}

/* Make rect hold what other does too. */
static void
gms_map_grow (gms_map_rect_t *rect, const gms_map_rect_t *other)
{
  if (gms_map_is_empty (other))
    return;
  if (other->left < rect->left)
    rect->left = other->left;
  if (other->top < rect->top)
    rect->top = other->top;
  if (other->right > rect->right)
    rect->right = other->right;
  if (other->bottom > rect->bottom)
    rect->bottom = other->bottom;
}

/* The rectangle with a margin around it. */
static gms_map_rect_t
gms_map_widened (gms_map_rect_t rect, int margin)
{
  rect.left -= margin;
  rect.top -= margin;
  rect.right += margin;
  rect.bottom += margin;
  return rect;
}

/* The rectangle of a tile with its top left at x, y. */
static gms_map_rect_t
gms_map_tile_rect (int x, int y)
{
  gms_map_rect_t rect = { x, y, x + GMS_MAP_TILE, y + GMS_MAP_TILE };

  return rect;
}


/*
 * gms_map_room_seen()
 *
 * Return TRUE if the map is to show a room: one the game has marked as
 * visited, or one it has reported exits for.  The game only marks a room
 * when it describes it, so a room the player has only been in without a
 * light, which is "too dark to see", has no mark; the original front end
 * still draws it once the player has been there, from the exits.
 */
static int
gms_map_room_seen (int room)
{
  return ms_room_visited ((type16) room)
         || (room >= 0 && (ms_room_exits ((type16) room) & MS_EXITS_KNOWN));
}


/*
 * gms_map_room_shown()
 *
 * Return TRUE if the pane of a level shows a room: if it is on that level
 * and the sheet, and the player has seen it or, as room is, is in it.
 * *x and *y are set to where its tile goes.
 */
static int
gms_map_room_shown (const gms_map_tables_t *t, int level, int index, int room,
                    int *x, int *y)
{
  return gms_map_level (t, index) == level
         && gms_map_origin (t, index, x, y)
         && (index == room || gms_map_room_seen (index));
}


/*
 * gms_map_scale()
 *
 * Return a length of the sheet in pixels at the zoom, rounded down.
 */
static int
gms_map_scale (int length)
{
  long scaled = (long) length * gms_map_view.zoom;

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
  return gms_map_view.x + gms_map_scale (x);
}

static int
gms_map_py (int y)
{
  return gms_map_view.y + gms_map_scale (y);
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
 * gms_map_runs()
 *
 * Draw a picture with its top left at x, y of the sheet: each run of set
 * bits in each row.
 */
static void
gms_map_runs (const struct ms_bitmap *picture, int x, int y, glui32 color)
{
  int row, column;

  for (row = 0; row < picture->height; row++)
    {
      const type8 *bits = picture->bits + picture->stride * row;

      for (column = 0; column < picture->width; column++)
        {
          int start = column;

          while (column < picture->width
                 && (bits[column >> 3] >> (column & 7) & 1))
            column++;
          if (column > start)
            gms_map_fill (x + start, y + row, column - start, 1, color);
        }
    }
}


/*
 * gms_map_text()
 *
 * Write a string of the given length with its top left at x, y of the
 * sheet, each letter as wide as its shape, on a patch of paper so that it
 * stays readable across a line.  If measured is not NULL nothing is drawn:
 * it is set to the rectangle of the patch.
 */
static void
gms_map_text (const char *text, size_t length, int x, int y,
              gms_map_rect_t *measured)
{
  /* The names are placed for letters about 6 pixels wide. */
  const rgbsurf_font_t *font = &rgbsurf_font5x7;
  size_t index;
  int width = 0;

  for (index = 0; index < length; index++)
    {
      int columns = rgbsurf_glyph_cols (font, (unsigned char) text[index]);

      width += (columns ? columns : font->w / 2) + 1;
    }
  if (measured)
    {
      measured->left = x;
      measured->top = y;
      measured->right = x + width;
      measured->bottom = y + font->h + 1;
      return;
    }

  /* Zoomed out, letters would be a smudge: the map shows only the boxes. */
  if (gms_map_view.zoom < GMS_MAP_TILE)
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
 * with the leftmost pixel in the lowest bit: GMS_MAP_EXIT_AWAY is an arrow
 * away to the north-east, GMS_MAP_EXIT_FOREVER a way south that goes on for
 * ever (a stem with bars that get shorter) and GMS_MAP_EXIT_RIGHT an arrow
 * to the right.  The first two are in the program in the other order.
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
  struct ms_bitmap mark = { NULL, 0, 0, 2 };

  switch (kind)
    {
    case GMS_MAP_EXIT_AWAY: mark.bits = away; mark.width = 15; mark.height = 23; break;
    case GMS_MAP_EXIT_FOREVER: mark.bits = forever; mark.width = 12; mark.height = 19; break;
    case GMS_MAP_EXIT_RIGHT: mark.bits = right; mark.width = 12; mark.height = 5; break;
    default: return;
    }
  gms_map_runs (&mark, x, y, gms_map_ink);
}


/*
 * gms_map_bitmap()
 *
 * Draw a picture of the map's resources, a room's tile or any other, with
 * its top left at x, y of the sheet: each set bit in the given colour.  If
 * measured is not NULL nothing is drawn: it is set to the picture's
 * rectangle, if there is such a picture.
 */
static void
gms_map_bitmap (const char *name, int x, int y, glui32 color,
                gms_map_rect_t *measured)
{
  struct ms_bitmap picture;

  if (!ms_map_picture (gms_tables.map, gms_tables.map_size, name, &picture)
      || picture.width > 1024 || picture.height > 1024)
    return;
  if (measured)
    {
      measured->left = x;
      measured->top = y;
      measured->right = x + picture.width;
      measured->bottom = y + picture.height;
      return;
    }

  /* Zoomed out, the pictures can't be made smaller and stay readable. */
  if (gms_map_view.zoom >= GMS_MAP_TILE)
    gms_map_runs (&picture, x, y, color);
}


/*
 * gms_map_exit()
 *
 * Draw the given record, counted from 0, of the table of exits.  A record
 * is a line through some points, a mark built into the program, a picture
 * among the resources, or nothing at all, as record 0 is.
 */
static void
gms_map_exit (const gms_map_tables_t *t, int number)
{
  const type8 *exits = t->exits.data;
  type32 length = t->exits.length, pos = 0;

  while (length >= 2 && pos <= length - 2)
    {
      int kind = gms_map_word (exits + pos);
      type32 points = 0, size, index;

      if (kind == GMS_MAP_LIST_END)
        return;
      switch (kind)
        {
        case GMS_MAP_EXIT_LINES:
          if (length - pos < 6)
            return;
          points = (type32) gms_map_word (exits + pos + 4) + 1;
          size = 6 + 4 * points;
          break;
        case GMS_MAP_EXIT_NONE: size = 2; break;
        case GMS_MAP_EXIT_BITMAP: size = 10; break;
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
            case GMS_MAP_EXIT_LINES:
              for (index = 0; index + 1 < points; index++, point += 4)
                {
                  gms_map_line ((short) gms_map_word (point),
                                (short) gms_map_word (point + 2),
                                (short) gms_map_word (point + 4),
                                (short) gms_map_word (point + 6));
                }
              break;
            case GMS_MAP_EXIT_NONE:
              break;
            case GMS_MAP_EXIT_BITMAP:
              snprintf (name, sizeof (name), "map%d",
                        gms_map_word (exits + pos + 4));
              gms_map_bitmap (name, (short) gms_map_word (exits + pos + 6),
                              (short) gms_map_word (exits + pos + 8),
                              gms_map_ink, NULL);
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
  struct ms_bitmap picture;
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
      line = gms_map_view.zoom > GMS_MAP_TILE ? gms_map_view.zoom / GMS_MAP_TILE : 1;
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
      if (gms_timer.map_blink_on)
        rgbsurf_fill_rect (surface, left - line, top - line, right + line,
                           bottom + line, gms_map_ink, 255);
      here = FALSE;
    }

  if (left >= gms_map_view.width || right <= 0
      || top >= gms_map_view.height || bottom <= 0)
    return;

  /*
   * The pictures can't be made smaller and stay readable, so zoomed out a
   * room is an empty box, as one without a tile is.
   */
  snprintf (name, sizeof (name), "map%d", tile);
  if (gms_map_view.zoom < GMS_MAP_TILE
      || !ms_map_picture (gms_tables.map, gms_tables.map_size, name, &picture)
      || picture.width != GMS_MAP_TILE || picture.height != GMS_MAP_TILE)
    {
      rgbsurf_fill_rect (surface, left, top, right, bottom,
                         here && !gms_timer.map_blink_on ? paper : ink, 255);
      rgbsurf_fill_rect (surface, left + line, top + line, right - line,
                         bottom - line, paper, 255);
      return;
    }

  rgbsurf_fill_rect (surface, left, top, right, bottom, paper, 255);
  gms_map_runs (&picture, x, y, ink);

  if (here && !gms_timer.map_blink_on)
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
 * If bounds is not NULL nothing is drawn: it is a rectangle that is widened
 * to hold the names and pictures of the level, all of them if all is TRUE
 * or else the reached ones.
 */
static void
gms_map_areas (const gms_map_tables_t *t, int room, int level,
               gms_map_rect_t *bounds, int all)
{
  const type8 *names = t->area_names.data, *lists = t->area_rooms.data,
              *places = t->area_places.data;
  type32 names_length = t->area_names.length,
         lists_length = t->area_rooms.length,
         places_length = t->area_places.length, pos = 0;

  if (!names || !lists || !places)
    return;

  /* Each list is the area's number, its rooms, and -1. */
  while (lists_length - pos >= 4 && lists_length >= 4)
    {
      int area = gms_map_word (lists + pos), reached = FALSE, index;
      type32 start = 0, end;

      if (area == GMS_MAP_LIST_END)
        break;
      for (pos += 2; lists_length - pos >= 2; pos += 2)
        {
          int listed = gms_map_word (lists + pos);

          if (listed == GMS_MAP_LIST_END)
            break;
          if (listed >= 1 && listed <= t->rooms && gms_map_level (t, listed) == level
              && (all || listed == room || gms_map_room_seen (listed)))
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
          gms_map_rect_t area_rect = GMS_MAP_EMPTY,
                         *measured = bounds ? &area_rect : NULL;

          if (names[start] == 1)
            {
              char name[16];

              snprintf (name, sizeof (name), "%.*s",
                        (int) (end - start - 1 < 8 ? end - start - 1 : 8),
                        (const char *) names + start + 1);
              gms_map_bitmap (name, x, y, gms_map_ink, measured);
            }
          else
            gms_map_text ((const char *) names + start, end - start, x, y,
                          measured);
          if (bounds)
            gms_map_grow (bounds, &area_rect);
        }
    }
}


/*
 * gms_map_pane_extent()
 *
 * Find the rectangle of the pane of a level: that around its rooms and the
 * names and pictures of its areas, with a tile's width of margin, as the
 * original sizes its panes.  Returns FALSE if the level has no rooms.
 */
static int
gms_map_pane_extent (const gms_map_tables_t *t, int level,
                     gms_map_rect_t *extent)
{
  gms_map_rect_t rooms = GMS_MAP_EMPTY;
  int index, x, y;

  if (level >= GMS_MAP_LEVELS)
    return FALSE;
  for (index = 1; index <= t->rooms; index++)
    {
      if (gms_map_level (t, index) == level
          && gms_map_origin (t, index, &x, &y))
        {
          gms_map_rect_t tile = gms_map_tile_rect (x, y);

          gms_map_grow (&rooms, &tile);
        }
    }
  if (gms_map_is_empty (&rooms))
    return FALSE;

  gms_map_areas (t, 0, level, &rooms, TRUE);
  *extent = gms_map_widened (rooms, GMS_MAP_TILE);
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
gms_map_pane_exists (const gms_map_tables_t *t, int room, int level)
{
  int index;

  for (index = 1; index <= t->rooms; index++)
    {
      if (gms_map_level (t, index) == level
          && (index == room || gms_map_room_seen (index)))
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
      if (gms_map_panes.order[from] == level)
        break;
    }
  if (from == GMS_MAP_LEVELS)
    return;

  to = front ? GMS_MAP_LEVELS - 1 : 0;
  for (; from < to; from++)
    gms_map_panes.order[from] = gms_map_panes.order[from + 1];
  for (; from > to; from--)
    gms_map_panes.order[from] = gms_map_panes.order[from - 1];
  gms_map_panes.order[to] = level;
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
gms_map_level_actions (const gms_map_tables_t *t, int room, int level,
                       int borders)
{
  const type8 *actions = t->actions.data;
  type32 length = t->actions.length, pos = 0;
  int index;

  for (index = level; index > 0 && pos < length; pos++)
    {
      if (actions[pos] == 0xff)
        index--;
    }
  for (; length - pos >= 2 && pos < length && actions[pos] != 0xff; pos += 2)
    {
      int action = actions[pos], target = actions[pos + 1];

      if (target >= GMS_MAP_LEVELS
          || (borders && (action < GMS_MAP_ACTION_BORDER_THIN
                          || action > GMS_MAP_ACTION_BORDER_NONE)))
        continue;
      switch (action)
        {
        case GMS_MAP_ACTION_SHOW:
        case GMS_MAP_ACTION_HIDE:
          gms_map_panes.shown[target] = action == GMS_MAP_ACTION_SHOW;
          break;
        case GMS_MAP_ACTION_SHOW_OTHERS:
        case GMS_MAP_ACTION_HIDE_OTHERS:
          for (index = 0; index < GMS_MAP_LEVELS; index++)
            {
              if (index != target)
                gms_map_panes.shown[index] = action == GMS_MAP_ACTION_SHOW_OTHERS;
            }
          break;
        case GMS_MAP_ACTION_BORDER_THIN:
        case GMS_MAP_ACTION_BORDER_FANCY:
        case GMS_MAP_ACTION_BORDER_NONE:
          if (gms_map_pane_exists (t, room, target))
            gms_map_panes.border[target] = action;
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
gms_map_enter_level (const gms_map_tables_t *t, int room, int level)
{
  int index;

  if (gms_map_panes.level == -1)
    {
      /*
       * A pane is up, and has the thin border, until an action says
       * otherwise.  The levels the player has been on, as after a restore,
       * get the borders that coming to them would have set.
       */
      for (index = 0; index < GMS_MAP_LEVELS; index++)
        {
          gms_map_panes.shown[index] = TRUE;
          gms_map_panes.border[index] = GMS_MAP_ACTION_BORDER_THIN;
          gms_map_panes.order[index] = index;
        }
      for (index = 0; index < GMS_MAP_LEVELS; index++)
        {
          if (index != level
              && gms_map_pane_exists (t, room, index))
            gms_map_level_actions (t, room, index, TRUE);
        }
    }
  gms_map_panes.level = level;

  gms_map_level_actions (t, room, level, FALSE);
  gms_map_panes.shown[level] = TRUE;
  gms_map_pane_restack (level, TRUE);
}


/*
 * gms_map_fill_rect()
 *
 * Fill a rectangle of the sheet.
 */
static void
gms_map_fill_rect (const gms_map_rect_t *rect, glui32 color)
{
  gms_map_fill (rect->left, rect->top, rect->right - rect->left,
                rect->bottom - rect->top, color);
}


/*
 * gms_map_frame()
 *
 * Draw a frame one pixel thick, out pixels outside the given rectangle.
 */
static void
gms_map_frame (const gms_map_rect_t *rect, int out)
{
  gms_map_rect_t f = gms_map_widened (*rect, out);

  gms_map_fill (f.left, f.top, f.right - f.left, 1, gms_map_ink);
  gms_map_fill (f.left, f.bottom - 1, f.right - f.left, 1, gms_map_ink);
  gms_map_fill (f.left, f.top, 1, f.bottom - f.top, gms_map_ink);
  gms_map_fill (f.right - 1, f.top, 1, f.bottom - f.top, gms_map_ink);
}


/*
 * gms_map_border()
 *
 * Draw the border of a pane around the given rectangle.  The fancy one is
 * a band of paper with five frames in it, closer together towards the
 * pane; the thin one a line with a shadow to the right and below.
 */
static void
gms_map_border (int border, const gms_map_rect_t *pane)
{
  static const int frames[] = { 11, 7, 4, 2, 1 };
  size_t index;

  if (border == GMS_MAP_ACTION_BORDER_FANCY)
    {
      gms_map_rect_t band = gms_map_widened (*pane, GMS_MAP_BORDER_FANCY);

      gms_map_fill_rect (&band, gms_map_paper);
      for (index = 0; index < sizeof (frames) / sizeof (frames[0]); index++)
        gms_map_frame (pane, frames[index]);
    }
  else if (border == GMS_MAP_ACTION_BORDER_THIN)
    {
      gms_map_fill (pane->right + 1, pane->top + 1, 2,
                    pane->bottom - pane->top + 2, gms_map_ink);
      gms_map_fill (pane->left + 1, pane->bottom + 1,
                    pane->right - pane->left + 2, 2, gms_map_ink);
      gms_map_frame (pane, 1);
    }
}


/*
 * gms_map_room_tile()
 *
 * Return the number of the tile for a room.  A room the game reports a way
 * up or down for is drawn with a tile of stairs in place of its own, unless
 * it is one of those listed as having the stairs in their own tile.
 */
static int
gms_map_room_tile (const gms_map_tables_t *t, int room)
{
  const type8 *drawn = t->stairs.data;
  type32 index;
  type16 reported = ms_room_exits ((type16) room);
  int up = reported >> MS_DIR_UP & 1,
      down = reported >> MS_DIR_DOWN & 1,
      tile = t->wide ? gms_map_word (t->tiles.data + 2 * (room - 1))
                     : t->tiles.data[room - 1];

  if (!up && !down)
    return tile;

  for (index = 0; index < t->stairs.length && drawn[index] != 0xff; index++)
    {
      if (drawn[index] == room)
        return tile;
    }
  if (t->wide)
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
 * there, with its border.
 */
static void
gms_map_layer (const gms_map_tables_t *t, int level, int room)
{
  gms_map_rect_t pane;
  int index, x, y, direction;

  if (gms_map_pane_extent (t, level, &pane))
    {
      gms_map_border (gms_map_panes.border[level], &pane);
      gms_map_fill_rect (&pane, gms_map_paper);
    }

  for (index = 1; index <= t->rooms; index++)
    {
      int seen = ms_room_exits ((type16) index);

      if (!gms_map_room_shown (t, level, index, room, &x, &y))
        continue;

      gms_map_tile (gms_map_room_tile (t, index), x, y, index == room);

      if (!t->exits.data || (type32) index * 8 > t->directions.length)
        continue;
      for (direction = 0; direction < 8; direction++)
        {
          int number = t->directions.data[8 * (index - 1) + direction];

          if (number
              && (!(seen & MS_EXITS_KNOWN) || (seen >> direction & 1)))
            gms_map_exit (t, number);
        }
    }

  gms_map_areas (t, room, level, NULL, FALSE);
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
gms_map_shown_extent (const gms_map_tables_t *t, int room,
                      gms_map_rect_t *extent)
{
  int index, pane, x, y;

  *extent = GMS_MAP_EMPTY;
  for (pane = 0; pane < GMS_MAP_LEVELS; pane++)
    {
      gms_map_rect_t shown = GMS_MAP_EMPTY, edges;
      int border = gms_map_panes.border[pane];

      if (!gms_map_panes.shown[pane]
          || !gms_map_pane_exists (t, room, pane))
        continue;

      for (index = 1; index <= t->rooms; index++)
        {
          if (gms_map_room_shown (t, pane, index, room, &x, &y))
            {
              gms_map_rect_t tile = gms_map_widened (gms_map_tile_rect (x, y),
                                                     GMS_MAP_TILE);

              gms_map_grow (&shown, &tile);
            }
        }
      if (gms_map_is_empty (&shown))
        continue;
      gms_map_areas (t, room, pane, &shown, FALSE);

      /*
       * A border is in the view only where what is shown comes near it:
       * the margin added for it is cut back to the pane and its border.
       */
      if ((border == GMS_MAP_ACTION_BORDER_FANCY
           || border == GMS_MAP_ACTION_BORDER_THIN)
          && gms_map_pane_extent (t, pane, &edges))
        {
          int margin = border == GMS_MAP_ACTION_BORDER_FANCY
                       ? GMS_MAP_BORDER_FANCY : GMS_MAP_BORDER_THIN;

          shown = gms_map_widened (shown, margin);
          edges = gms_map_widened (edges, margin);
          if (shown.left < edges.left)
            shown.left = edges.left;
          if (shown.top < edges.top)
            shown.top = edges.top;
          if (shown.right > edges.right)
            shown.right = edges.right;
          if (shown.bottom > edges.bottom)
            shown.bottom = edges.bottom;
        }
      gms_map_grow (extent, &shown);
    }
  return !gms_map_is_empty (extent);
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
    gms_map_chrome.enabled |= 1u << back;
  if (offset <= last)
    offset = last;
  else
    gms_map_chrome.enabled |= 1u << fwd;

  /*
   * Only when an end stopped it: turning pixels back into the sheet's
   * units rounds, and would otherwise creep at each drawing.
   */
  if (offset == first || offset == last)
    *center = (size / 2 - offset) * GMS_MAP_TILE / gms_map_view.zoom;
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
  gms_map_tables_t t;
  int room = gms_room.number, level, index;
  gms_map_rect_t extent;
  int room_x, room_y;

  gms_map_panes.layer_count = 0;

  if (!gms_map_load_tables (&t) || !t.tiles.data)
    return;
  if (room < 1 || room > t.rooms)
    return;

  if (!gms_map_origin (&t, room, &room_x, &room_y))
    return;
  level = gms_map_level (&t, room);
  if (level >= GMS_MAP_LEVELS)
    return;
  if (level != gms_map_panes.level)
    gms_map_enter_level (&t, room, level);

  /*
   * If what the panes show fits in the window, under the strip of the
   * buttons, it is centered there; otherwise the player's room is, as far
   * as the edges of what is shown allow, or after a pan the point the pan
   * left in the middle.  Going to another room follows the player again.
   */
  if (!gms_map_shown_extent (&t, room, &extent))
    return;

  if (room != gms_map_view.followed)
    {
      gms_map_view.followed = room;
      gms_map_view.follow = TRUE;
    }
  if (gms_map_view.follow)
    {
      gms_map_view.center_x = room_x + GMS_MAP_TILE / 2;
      gms_map_view.center_y = room_y + GMS_MAP_TILE / 2;
    }

  gms_map_view.x = gms_map_frame_axis (extent.left, extent.right,
                                  gms_map_view.width,
                                  &gms_map_view.center_x,
                                  GMS_MAP_BTN_PAN_L, GMS_MAP_BTN_PAN_R);
  gms_map_view.y = gms_map_frame_axis (extent.top, extent.bottom,
                                  gms_map_view.height - gms_map_chrome.h,
                                  &gms_map_view.center_y,
                                  GMS_MAP_BTN_PAN_U, GMS_MAP_BTN_PAN_D);

  /*
   * The panes that are up, from the bottom one: of this level, and of the
   * levels the player has been on that the actions have left up.
   */
  for (index = 0; index < GMS_MAP_LEVELS; index++)
    {
      int pane = gms_map_panes.order[index];

      if (!gms_map_panes.shown[pane]
          || !gms_map_pane_exists (&t, room, pane))
        continue;
      gms_map_layer (&t, pane, room);
      gms_map_panes.layers[gms_map_panes.layer_count++] = pane;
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

  if (gms_map_chrome.h == 0)
    return 0;
  count = gms_map_chrome.enabled & GMS_MAP_PAN_BITS ? GMS_MAP_BTN_COUNT : 2;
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
 * Draw the face, in the colour of the paper, and mark of a button with its
 * left edge at x.  A greyed button stays in its place, so that the row does
 * not shuffle about under the pointer as the view moves.  The marks are
 * drawn by hand so that each is an even number of pixels across and sits
 * with the same gap either side: an arrow is a triangle 4 deep and 8
 * wide, a plus 6 square with strokes 2 thick.
 */
static void
gms_map_draw_button (int kind, int x, int enabled)
{
  const rgbsurf_t *surface = &gms_map_surface;
  glui32 face = gms_map_paper, ink = gms_map_button_ink (enabled);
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
                         gms_map_chrome.enabled >> kinds[index] & 1);
  for (index = 0; index < count; index++)
    {
      int on = gms_map_chrome.enabled >> kinds[index] & 1;
      int next_on = index + 1 < count
                    && (gms_map_chrome.enabled >> kinds[index + 1] & 1);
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
      if (GMS_MAP_ZOOMS[index] >= gms_map_view.zoom)
        break;
    }
  index += steps;
  if (index < 0)
    index = 0;
  if (index > GMS_MAP_ZOOM_COUNT - 1)
    index = GMS_MAP_ZOOM_COUNT - 1;
  zoom = GMS_MAP_ZOOMS[index];
  if (zoom == gms_map_view.zoom)
    return FALSE;
  gms_map_view.zoom = zoom;
  return TRUE;
}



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
  int dx = gms_map_view.width / 4,
      dy = (gms_map_view.height - gms_map_chrome.h) / 4;

  if (!(gms_map_chrome.enabled >> button & 1))
    return;
  if (dx < 16)
    dx = 16;
  if (dy < 16)
    dy = 16;
  dx = dx * GMS_MAP_TILE / gms_map_view.zoom;
  dy = dy * GMS_MAP_TILE / gms_map_view.zoom;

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
      gms_map_view.follow = FALSE;
      if (button == GMS_MAP_BTN_PAN_L)
        gms_map_view.center_x -= dx;
      else if (button == GMS_MAP_BTN_PAN_R)
        gms_map_view.center_x += dx;
      else if (button == GMS_MAP_BTN_PAN_U)
        gms_map_view.center_y -= dy;
      else
        gms_map_view.center_y += dy;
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
gms_map_direction (const gms_map_tables_t *t, glsi32 x, glsi32 y)
{
  /* The directions, by where the click is: -1, 0 or 1 across and down. */
  static const int directions[3][3] = {
    {MS_DIR_NW, MS_DIR_N, MS_DIR_NE},
    {MS_DIR_W, -1, MS_DIR_E},
    {MS_DIR_SW, MS_DIR_S, MS_DIR_SE}
  };
  int room = gms_room.number, room_x, room_y, left, top, right, bottom;
  int reach, across, down, direction;

  if (room < 1 || room > t->rooms)
    return -1;
  if (!gms_map_origin (t, room, &room_x, &room_y))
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
      || ((ms_room_exits ((type16) room) & MS_EXITS_KNOWN)
          && !(ms_room_exits ((type16) room) >> direction & 1)))
    return -1;
  return direction;
}


/*
 * gms_map_hit()
 *
 * Return TRUE if x, y of the window is in a rectangle of the sheet.
 */
static int
gms_map_hit (const gms_map_rect_t *rect, glsi32 x, glsi32 y)
{
  return x >= gms_map_px (rect->left) && x < gms_map_px (rect->right)
         && y >= gms_map_py (rect->top) && y < gms_map_py (rect->bottom);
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
int
gms_click_map (glsi32 x, glsi32 y, char *command, size_t size)
{
  gms_map_tables_t t;
  int layer, button, direction;
  char name[GMS_NAME_SIZE];

  button = gms_map_button_at (x, y);
  if (button != GMS_MAP_BTN_NONE)
    {
      gms_map_press (button);
      return FALSE;
    }

  if (!gms_map_load_tables (&t))
    return FALSE;

  for (layer = gms_map_panes.layer_count - 1; layer >= 0; layer--)
    {
      int level = gms_map_panes.layers[layer], index;
      gms_map_rect_t pane;

      for (index = 1; index <= t.rooms; index++)
        {
          gms_map_rect_t tile;
          int room_x, room_y;

          if (!gms_map_room_shown (&t, level, index, gms_room.number,
                                   &room_x, &room_y))
            continue;
          tile = gms_map_tile_rect (room_x, room_y);
          if (!gms_map_hit (&tile, x, y))
            continue;

          if (index == gms_room.number)
            {
              type8 data[3];

              if (!(ms_room_exits ((type16) index) & MS_EXITS_PICTURE))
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
      if (gms_map_pane_extent (&t, level, &pane) && gms_map_hit (&pane, x, y))
        break;
    }

  direction = gms_map_direction (&t, x, y);
  return direction >= 0 && gms_compass_command (direction, command, size);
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
  glk_window_fill_rect (gms_window.map, color, x, y, width, height);
}


/*
 * gms_map_update()
 *
 * Draw the map window, if it is open.  If lost is TRUE the window may no
 * longer hold what was drawn before, as after a resize, and all of the map
 * is sent; otherwise only the rows that changed.
 */
void
gms_map_update (int lost)
{
  glui32 width, height, paper, ink;
  unsigned int *pixels;
  size_t count, index;

  if (!gms_window.map)
    return;

  glk_window_get_size (gms_window.map, &width, &height);
  if (width == 0 || height == 0 || width > 0x4000 || height > 0x4000)
    return;
  count = (size_t) width * height;

  pixels = malloc (count * sizeof (*pixels));
  if (!pixels)
    return;

  gms_main_colours (&paper, &ink);
  gms_map_paper = paper & 0x00ffffff;
  gms_map_ink = ink & 0x00ffffff;

  for (index = 0; index < count; index++)
    pixels[index] = gms_map_paper;
  gms_map_surface.w = gms_map_view.width = width;
  gms_map_surface.h = gms_map_view.height = height;
  gms_map_surface.px = pixels;

  /*
   * The buttons and their strip, where they can be clicked; gms_map_paint()
   * adds the pan buttons that have somewhere to go.
   */
  gms_map_chrome.h = glk_gestalt (gestalt_MouseInput, wintype_Graphics)
                     && height > GMS_MAP_CHROME_H ? GMS_MAP_CHROME_H : 0;
  gms_map_chrome.enabled = 0;
  if (gms_map_view.zoom < GMS_MAP_ZOOMS[GMS_MAP_ZOOM_COUNT - 1])
    gms_map_chrome.enabled |= 1u << GMS_MAP_BTN_ZOOM_IN;
  if (gms_map_view.zoom > GMS_MAP_ZOOMS[0])
    gms_map_chrome.enabled |= 1u << GMS_MAP_BTN_ZOOM_OUT;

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
void
gms_map_blink (int blinking)
{
  gms_timer.map_blinking = blinking && gms_window.map
                     && glk_gestalt (gestalt_Timer, 0);
  gms_timer.map_blink_elapsed = 0;
  if (!gms_timer.map_blink_on)
    {
      gms_timer.map_blink_on = TRUE;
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
void
gms_map_timeout (void)
{
  if (!gms_timer.map_blinking)
    return;

  gms_timer.map_blink_elapsed += gms_timer.interval;
  if (gms_timer.map_blink_elapsed >= GMS_MAP_BLINK_TIMEOUT)
    {
      gms_timer.map_blink_elapsed = 0;
      gms_timer.map_blink_on = !gms_timer.map_blink_on;
      gms_map_update (FALSE);
    }
}
