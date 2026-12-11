/*
 * glk_internal.h -- what the files of the Glk front end share: glk.c and
 * the glk_*.c files split out of it.  Nothing else includes it.
 */

#ifndef GLK_INTERNAL_H
#define GLK_INTERNAL_H

/*
 * The front end uses Gargoyle's Glk extensions (garglk_set_story_name(),
 * style_User1 for the status line, ...), as Spatterlight and Gargoyle
 * both provide.
 */
#ifndef GARGLK
#error "The Magnetic Glk front end builds only with GARGLK defined."
#endif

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
#include "ms_bytes.h"
#include "../../common_utils/rgbsurface.h"

#include "glk.h"

#if defined (SPATTERLIGHT)
#include "glkimp.h"
/* glkimp's per-session temp folder (glkimp/fileref.m), removed with
   everything in it at glk_exit(); "" until gettempdir() has made it. */
extern char tempdir[];
extern void gettempdir (void);
#endif

/*
 * Music needs a way to make the sounds the interpreter makes into Glk
 * sounds: the temporary files of Spatterlight, or Gargoyle's
 * garglk_add_resource_from_memory().  Without one, the games are silent.
 */
#if defined (SPATTERLIGHT) || defined (GLK_MODULE_GARGLK_MEMORY_RESOURCES)
#define GMS_MUSIC
#endif

/*
 * True and false definitions -- usually defined in glkstart.h, but we need
 * them early, so we'll define them here too.  We also need NULL, but that's
 * normally from stdio.h or one of its cousins.
 */
#ifndef FALSE
# define FALSE 0
#endif
#ifndef TRUE
# define TRUE (!FALSE)
#endif

/* The gamma correction in use, see gms_graphics_... in glk_graphics.c */
enum gms_gamma {
  GAMMA_OFF, GAMMA_NORMAL, GAMMA_HIGH
};

/* The compass shares the status window; see glk_compass.c. */
enum { GMS_COMPASS_ROWS = 3, GMS_COMPASS_WIDTH = 14 };

/* A direction of the compass; see glk_compass.c. */
typedef struct {
  int direction;            /* MS_DIR_* */
  int row, column;          /* Position in the compass */
  const char *label;
  int dot_column;           /* Where the dot goes if no exit, -1 for none */
  const char *command;      /* What a click types */
} gms_compass_cell_t;


/*
 * The Glk windows.  The main window is always there.  The status and the
 * graphics window may be NULL, by the player's choice or for what the Glk
 * library can do; the hints windows are NULL except in the hints, and the
 * items and map windows unless they are shown.
 */
struct gms_windows {
  winid_t main, status, graphics, hint_menu, hint_text, items, map;
};

/* The transcript and the input log being written, and the input log being
   read back; NULL when there is none. */
struct gms_streams {
  strid_t transcript, inputlog, readlog;
};

/* What the player can turn on and off, by command line flags or with the
   "glk" commands. */
struct gms_options {
  int graphics;
  enum gms_gamma gamma;
  int animation, prompt, abbreviations, commands;
  int compass, items, items_tall, map;
};

/* The map tables and the icons of the items window, and the picture
   hotspots, as the loader gave them (see loaders/tables.c); NULL if none. */
struct gms_loaded_tables {
  type8 *map;
  type32 map_size;
  type8 *hotspots;
  type32 hotspots_size;
};

/* Whether pictures can be shown, and how big. */
struct gms_graphics_size {
  int possible;
  /* Pixel size multiplier for scaling the pictures. Recomputed for each
     picture in gms_graphics_position_picture() unless the player set it
     with -sc, when pixel_user_set is TRUE. */
  int pixel, pixel_user_set;
  glui32 proportion;        /* of the display to give the pictures */
  glui32 height_pixels;     /* of the graphics window; if not 0, takes
                               precedence over pixel */
};

/* The picture shown: its size and its name. */
struct gms_picture_shown {
  type16 width, height;
  char name[16];
};

/*
 * The timer.  interval is what was asked of Glk, 0 for no timer.  The map
 * blinks the outline of the player's room while a line is read:
 * map_blinking is TRUE while it does, map_blink_on while the outline shows.
 */
struct gms_timers {
  glui32 interval;
  int map_blinking, map_blink_on;
  glui32 map_blink_elapsed;
};

/* What the game last reported of the player's room: its number, and
   whether its exits are known (only Magnetic Windows games report them). */
struct gms_reported_room {
  type16 number;
  int exits_known;
};


/* glk.c */
extern const glui32 GMS_PORT_VERSION;
extern struct gms_windows gms_window;
extern struct gms_streams gms_stream;
extern struct gms_options gms_option;
extern struct gms_loaded_tables gms_tables;
void
gms_fatal (const char *string);
void *
gms_malloc (size_t size);
int
gms_strncasecmp (const char *s1, const char *s2, size_t n);
int
gms_strcasecmp (const char *s1, const char *s2);
int
gms_game_prompted (void);
void
gms_standout_string (const char *message);
void
gms_normal_string (const char *message);
void
gms_normal_char (char c);
void
gms_event_wait (glui32 wait_type, event_t * event);
void
gms_output_flush (void);
void
gms_redraw_all (void);
int
gms_confirm (const char *prompt);
void
gms_window_resize (winid_t window, glui32 method, glui32 size, winid_t key);
void
gms_window_close (winid_t *window);

/* glk_gameid.c */
glui32
gms_get_buffer_crc (const void *void_buffer, size_t length);
void
gms_gameid_identify_header (const type8 *header);
void
gms_gameid_identify_game (const char *text_file);
const char *
gms_gameid_get_game_name (void);

/* glk_status.c */
void
gms_status_notify (void);
void
gms_status_redraw (void);

/* glk_music.c */
#if defined (GMS_MUSIC)
void
gms_title_music_notify (const event_t *event);
int
gms_title_music_wanted (const struct ms_title_tune *tune);
void
gms_title_music_start (const struct ms_title_tune *tune);
void
gms_title_music_stop (void);
#endif

/* glk_files.c */
#if defined (GMS_MUSIC)
glui32
gms_resource_append (glui32 usage, char *path, size_t path_size,
                     const char *pattern,
                     const type8 *head, glui32 head_length,
                     const type8 *rest, glui32 rest_length);
#endif
strid_t
gms_open_prompted_stream (glui32 usage, glui32 mode);
char *
gms_sound_filename (const char *text_file);
void
gms_establish_filenames (char *name, char **text, char **graphics, char **hints);

/* glk_title.c */
void
gms_title_paint (void);
void
gms_show_titles (const struct ms_title_screen *title,
                 const struct ms_title_tune *tune);

/* glk_graphics.c */
extern struct gms_graphics_size gms_graphics;
extern struct gms_picture_shown gms_picture;
extern struct gms_timers gms_timer;
extern rgbsurf_t gms_title_surface;
extern const glui32 GMS_MAP_BLINK_TIMEOUT;
int
gms_graphics_open (void);
void
gms_graphics_close (void);
void
gms_timer_arrange (void);
void
gms_graphics_stop (void);
int
gms_graphics_are_displayed (void);
void
gms_graphics_paint (void);
void
gms_graphics_restart (void);
void
gms_graphics_clear_and_border (winid_t glk_window, int x_offset, int y_offset,
                               int pixel_size, type16 width, type16 height);
void
gms_graphics_position_picture (winid_t glk_window,
                               int pixel_size, type16 width, type16 height,
                               int *x_offset, int *y_offset);
#if !defined (SPATTERLIGHT)
void
gms_graphics_unfit_window (void);
#endif
void
gms_graphics_timeout (void);
int
gms_graphics_picture_is_available (void);
int
gms_graphics_get_picture_details (int *width, int *height, int *is_animated);
int
gms_graphics_get_rendering_details (const char **gamma, int *color_count,
                                    int *is_active);
int
gms_graphics_interpreter_enabled (void);
void
gms_graphics_cleanup (void);

/* glk_compass.c */
extern struct gms_reported_room gms_room;
extern const gms_compass_cell_t GMS_COMPASS_CELLS[12];
enum { GMS_COMPASS_CELL_COUNT
         = sizeof (GMS_COMPASS_CELLS) / sizeof (GMS_COMPASS_CELLS[0]) };
int
gms_compass_is_shown (void);
glui32
gms_compass_status_rows (void);
int
gms_compass_links_possible (void);
void
gms_compass_arrange (void);
void
gms_compass_draw (glui32 width, glui32 height);
int
gms_click_picture (glsi32 x, glsi32 y, char *command, size_t size);
int
gms_click_compass (glui32 link, char *command, size_t size);

/* glk_items.c */
int
gms_items_possible (void);
void
gms_items_fit (void);
void
gms_items_arrange (void);
int
gms_items_reopen (int tall);
void
gms_items_update (void);
int
gms_click_item (glui32 link, char *command, size_t size);

/* glk_map.c */
int
gms_map_possible (void);
void
gms_map_arrange (void);
int
gms_click_map (glsi32 x, glsi32 y, char *command, size_t size);
void
gms_map_update (int lost);
void
gms_map_blink (int blinking);
void
gms_map_timeout (void);

/* glk_hints.c */
void
gms_hint_redraw (void);
void
gms_hints_cleanup (void);

/* glk_commands.c */
int
gms_command_escape (const char *string, int *undo_command);
int
gms_command_undo_special (const char *string);

#endif
