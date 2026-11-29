/*
 * glk_internal.h -- what the files of the Glk front end share: glk.c and
 * the glk_*.c files split out of it.  Nothing else includes it.
 */

#ifndef GLK_INTERNAL_H
#define GLK_INTERNAL_H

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
extern glui32 gli_add_resource_from_path (glui32 usage, const char *path,
                                          glui32 offset, glui32 length);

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

/* The gamma correction in use, see gms_graphics_... in glk_graphics.c */
enum gms_gamma {
  GAMMA_OFF, GAMMA_NORMAL, GAMMA_HIGH
};

/* The compass shares the status window; see the compass functions below. */
enum { GMS_COMPASS_ROWS = 3, GMS_COMPASS_WIDTH = 14 };

/* A direction of the compass; see glk_compass.c. */
typedef struct {
  int direction;            /* MS_DIR_* */
  int row, column;          /* Position in the compass */
  const char *label;
  int dot_column;           /* Where the dot goes if no exit, -1 for none */
  const char *command;      /* What a click types */
} gms_compass_cell_t;

/* The bits of gms_map_exits[] besides the directions; see glk_items.c. */
#define GMS_MAP_EXITS_KNOWN 0x8000
#define GMS_MAP_HAS_PICTURE 0x4000

/* glk.c */
extern const glui32 GMS_PORT_VERSION;
extern winid_t gms_main_window;
extern winid_t gms_status_window;
extern winid_t gms_graphics_window;
extern winid_t gms_hint_menu_window;
extern winid_t gms_hint_text_window;
extern strid_t gms_transcript_stream;
extern strid_t gms_inputlog_stream;
extern strid_t gms_readlog_stream;
extern int gms_graphics_possible;
extern int gms_graphics_enabled;
extern enum gms_gamma gms_gamma_mode;
extern int gms_animation_enabled;
extern int gms_prompt_enabled;
extern int gms_abbreviations_enabled;
extern int gms_commands_enabled;
void
gms_fatal (const char *string);
void *
gms_malloc (size_t size);
int
gms_strncasecmp (const char *s1, const char *s2, size_t n);
int
gms_strcasecmp (const char *s1, const char *s2);
glui32
gms_get_buffer_crc (const void *void_buffer, size_t length);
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
gms_title_paint (void);

/* glk_graphics.c */
extern int gms_graphics_pixel;
extern int gms_graphics_pixel_user_set;
extern glui32 gms_graphics_proportion;
extern glui32 gms_graphics_height_pixels;
extern type16 gms_graphics_width;
extern type16 gms_graphics_height;
extern char gms_graphics_picture_name[16];
extern rgbsurf_t gms_title_surface;
extern const glui32 GMS_MAP_BLINK_TIMEOUT;
extern int gms_map_blinking;
extern int gms_map_blink_on;
extern glui32 gms_timer_interval;
extern glui32 gms_map_blink_elapsed;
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
extern const gms_compass_cell_t GMS_COMPASS_CELLS[12];
extern int gms_compass_enabled;
extern int gms_compass_known;
extern type8 *gms_hotspots;
extern type32 gms_hotspots_size;
enum { GMS_COMPASS_CELL_COUNT
         = sizeof (GMS_COMPASS_CELLS) / sizeof (GMS_COMPASS_CELLS[0]) };
int
gms_compass_is_shown (void);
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
extern winid_t gms_items_window;
extern int gms_items_enabled;
extern type16 gms_items_room;
extern type8 *gms_map;
extern type32 gms_map_size;
extern type16 gms_map_exits[256];
int
gms_items_possible (void);
void
gms_items_fit (void);
void
gms_items_arrange (void);
void
gms_items_update (void);
int
gms_click_item (glui32 link, char *command, size_t size);

/* glk_map.c */
extern winid_t gms_map_window;
extern int gms_map_enabled;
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
