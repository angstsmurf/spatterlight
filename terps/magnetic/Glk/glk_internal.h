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
/* For tempdir and gettempdir(), glkimp's per-session temporary folder */
#include "fileref.h"
#endif

/*
 * Music and the icons of things need a way to make a file in memory into a
 * Glk resource: the temporary files of Spatterlight, or Gargoyle's
 * garglk_add_resource_from_memory().  Without one, the games are silent and
 * the items window lists names only.  See gms_resource_append().
 */
#if defined (SPATTERLIGHT) || defined (GLK_MODULE_GARGLK_MEMORY_RESOURCES)
#define GMS_MEMORY_RESOURCES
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

/* Room for the name of a room, a thing or a map level, and for the path of
   a temporary file. */
enum { GMS_NAME_SIZE = 64, GMS_PATH_SIZE = 1024 };

/* The gamma correction in use, see glk_gamma.c */
enum gms_gamma {
  GAMMA_OFF, GAMMA_NORMAL, GAMMA_HIGH
};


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
   hotspots, as the loader gave them (see loaders/records.c); NULL if none. */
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
     picture in gms_graphics_place_picture() unless the player set it
     with -sc, when pixel_user_set is TRUE. */
  int pixel, pixel_user_set;
  glui32 proportion;        /* of the display to give the pictures */
  glui32 height_pixels;     /* of the graphics window; if not 0, takes
                               precedence over pixel */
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
/* The interpreter's version, as the banner and an unnamed game's status
   line give it; GMS_PORT_VERSION is the Glk port's, which "glk version"
   gives, and Gargoyle is told "Magnetic 2.3" (glkunix_startup_code). */
#define GMS_INTERPRETER_VERSION "2.4.0"
extern const glui32 GMS_PORT_VERSION;
extern struct gms_windows gms_window;
extern struct gms_streams gms_stream;
extern struct gms_options gms_option;
extern struct gms_loaded_tables gms_tables;
extern struct gms_timers gms_timer;
extern const glui32 GMS_MAP_BLINK_TIMEOUT;
void
gms_timer_arrange (void);
void
gms_fatal (const char *string) MS_NORETURN;
void *
gms_malloc (size_t size);
void *
gms_calloc (size_t count, size_t size);
void *
gms_realloc (void *ptr, size_t size);
int
gms_links_possible (glui32 wintype);
glui32
gms_get_buffer_crc (const void *void_buffer, size_t length);
int
gms_strncasecmp (const char *s1, const char *s2, size_t n);
int
gms_strcasecmp (const char *s1, const char *s2);
void
gms_event_dispatch (const event_t *event);
void
gms_event_wait (glui32 wait_type, event_t * event);
void
gms_redraw_all (void);
void
gms_window_resize (winid_t window, glui32 method, glui32 size, winid_t key);
void
gms_window_close (winid_t *window);

/* glk_output.c */
int
gms_game_prompted (void);
void
gms_output_help_requested (void);
void
gms_output_help_silence (void);
void
gms_output_flush (void);
void
gms_output_drop_prompt (void);
void
gms_standout_string (const char *message);
void
gms_normal_string (const char *message);
void
gms_normal_char (char c);
void
gms_header_string (const char *message);
void
gms_banner_string (const char *message);

/* glk_input.c */
int
gms_confirm (const char *prompt);

/* glk_gameid.c */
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
#if defined (GMS_MEMORY_RESOURCES)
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
#if defined (GMS_MEMORY_RESOURCES)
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
extern rgbsurf_t gms_title_surface;
void
gms_title_paint (void);
void
gms_show_titles (const struct ms_title_screen *title,
                 const struct ms_title_tune *tune);

/* glk_gamma.c */
/* The colours a picture can have, and those of one with a single palette
   as the games store it (see gms_graphics_merge_line_palettes()). */
enum { GMS_PALETTE_SIZE = 256, GMS_PICTURE_PALETTE_SIZE = 16 };

/* A gamma correction; the table of them ends with one whose level is NULL. */
typedef const struct
{
  const char * const level;      /* Gamma correction level. */
  const unsigned char table[8];  /* Color lookup table. */
  const int is_corrected;        /* Flag if non-linear. */
} gms_gamma_t;
typedef gms_gamma_t *gms_gammaref_t;

/* R,G,B color triple definition. */
typedef struct
{
  int red, green, blue;
} gms_rgb_t;
typedef gms_rgb_t *gms_rgbref_t;

extern gms_gamma_t GMS_GAMMA_TABLE[];
void
gms_graphics_count_colors (type8 bitmap[], type16 width, type16 height,
                           int *color_count, long color_usage[]);
void
gms_graphics_split_color (glui32 color, gms_rgbref_t rgb_color);
glui32
gms_graphics_combine_color (gms_rgbref_t rgb_color);
gms_gammaref_t
gms_graphics_select_gamma (type8 bitmap[], type16 width, type16 height,
                           type16 palette[]);
void
gms_graphics_convert_palette (type16 ms_palette[], gms_gammaref_t gamma,
                              glui32 glk_palette[]);
void
gms_graphics_merge_line_palettes (type8 bitmap[], type16 width,
                                  type16 height, const type16 lines[],
                                  type16 palette[]);

/* glk_graphics.c */
extern struct gms_graphics_size gms_graphics;
int
gms_graphics_open (void);
void
gms_graphics_close (void);
glui32
gms_graphics_timer_interval (void);
void
gms_main_colours (glui32 *paper, glui32 *ink);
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
gms_graphics_place_picture (winid_t glk_window, type16 width, type16 height,
                            int *x_offset, int *y_offset);
void
gms_graphics_unfit_window (void);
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
int
gms_click_picture (glsi32 x, glsi32 y, char *command, size_t size);

/* glk_compass.c */
extern struct gms_reported_room gms_room;
int
gms_compass_is_shown (void);
glui32
gms_compass_status_rows (void);
int
gms_compass_command (int direction, char *command, size_t size);
void
gms_compass_arrange (void);
void
gms_compass_draw (glui32 width, glui32 height);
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
