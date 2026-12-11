/*
 * glk_compass.c -- the status window compass, exits, and picture clicks.
 *
 * See glk.c for the authors and the licence.
 */

#include "glk_internal.h"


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
/* The compass shares the status window. */
enum { GMS_COMPASS_ROWS = 3, GMS_COMPASS_WIDTH = 14 };

/* A direction of the compass. */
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

/* The exits the game last reported, and its room; see glk_internal.h. */
static int gms_compass_exits[MS_DIR_COUNT];
struct gms_reported_room gms_room = { 0, FALSE };


/*
 * gms_compass_is_shown()
 *
 * Return TRUE if the status window should have room for the compass: the
 * player has it on and the game has reported exits.
 */
int
gms_compass_is_shown (void)
{
  return gms_option.compass && gms_room.exits_known && gms_window.status;
}


/*
 * gms_compass_status_rows()
 *
 * Return the height the status window needs, with or without the compass.
 */
glui32
gms_compass_status_rows (void)
{
  return gms_compass_is_shown () ? GMS_COMPASS_ROWS : 1;
}


/*
 * gms_compass_links_possible()
 *
 * Return TRUE if the compass directions can be hyperlinks.
 */
int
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
void
gms_compass_arrange (void)
{
  glui32 width, height, wanted;

  if (!gms_window.status)
    return;

  wanted = gms_compass_status_rows ();
  glk_window_get_size (gms_window.status, &width, &height);
  if (height != wanted)
    {
      gms_window_resize (gms_window.status, winmethod_Above | winmethod_Fixed,
                         wanted, gms_window.status);
    }
}


/*
 * gms_compass_draw()
 *
 * Draw the compass at the right of the status window, which is the current
 * output stream and has the given size.  Does nothing if the compass is off
 * or the window is too small for it and the status text.
 */
void
gms_compass_draw (glui32 width, glui32 height)
{
  int index, links;
  glui32 left;

  if (!gms_compass_is_shown ()
      || height < GMS_COMPASS_ROWS || width < 3 * GMS_COMPASS_WIDTH)
    return;

  left = width - GMS_COMPASS_WIDTH - 1;
  links = gms_compass_links_possible ();

  glk_window_move_cursor (gms_window.status, left + 3, 1);
  glk_put_char ('+');

  for (index = 0; index < GMS_COMPASS_CELL_COUNT; index++)
    {
      const gms_compass_cell_t *cell = GMS_COMPASS_CELLS + index;

      if (gms_compass_exits[cell->direction])
        {
          glk_window_move_cursor (gms_window.status,
                                  left + cell->column, cell->row);
          if (links)
            glk_set_hyperlink (cell->direction + 1);
          glk_put_string ((char *) cell->label);
          if (links)
            glk_set_hyperlink (0);
        }
      else if (cell->dot_column >= 0)
        {
          glk_window_move_cursor (gms_window.status,
                                  left + cell->dot_column, cell->row);
          glk_put_char ('.');
        }
    }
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
  gms_room.exits_known = TRUE;
  gms_room.number = room;

  /* The status window is redrawn before the next input. */
  gms_compass_arrange ();
}


/*
 * gms_click_picture()
 *
 * Turn a mouse click at x, y in the graphics window into a command, if
 * there is something in the picture there.  Return TRUE if the command
 * buffer, of the given size, was filled.
 */
int
gms_click_picture (glsi32 x, glsi32 y, char *command, size_t size)
{
  glui32 window_width, window_height;
  char name[64];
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


/*
 * gms_click_compass()
 *
 * Turn a click on a compass hyperlink into a command.  Return TRUE if the
 * command buffer, of the given size, was filled.
 */
int
gms_click_compass (glui32 link, char *command, size_t size)
{
  return link >= 1 && gms_compass_command ((int) link - 1, command, size);
}


/*
 * gms_compass_command()
 *
 * Fill the command buffer, of the given size, with the command that goes
 * in a direction (MS_DIR_*).  Return TRUE if there is one.
 */
int
gms_compass_command (int direction, char *command, size_t size)
{
  int index;

  for (index = 0; index < GMS_COMPASS_CELL_COUNT; index++)
    {
      if (GMS_COMPASS_CELLS[index].direction == direction)
        {
          snprintf (command, size, "%s", GMS_COMPASS_CELLS[index].command);
          return TRUE;
        }
    }
  return FALSE;
}
