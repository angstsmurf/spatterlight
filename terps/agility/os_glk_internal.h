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
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301
 * USA
 */

/*
 * os_glk_internal.h -- what the parts of the Glk port share.
 *
 * The Glk port of AGiliTy is split over these files:
 *
 *   os_glk.c           module state, startup and options, glk_main
 *   os_glk_util.c      fatal errors, malloc, UTF-32 string helpers, debug
 *   os_glk_charset.c   code page 437 to Latin-1 and Unicode
 *   os_glk_status.c    the status line
 *   os_glk_style.c     AGT colours and attributes, Glk style selection
 *   os_glk_buffer.c    the line and page buffers, agt_puts, agt_newline
 *   os_glk_paragraph.c the page divided into paragraphs, and their iterators
 *   os_glk_hints.c     font hints for the lines of each paragraph
 *   os_glk_hyphen.c    which line-end hyphens are kept when lines join
 *   os_glk_specials.c  interpreter paragraphs shown in the port's own words
 *   os_glk_display.c   output of the analysed page, agt_clrscr
 *   os_glk_delay.c     agt_delay, cut short by a keypress
 *   os_glk_title.c     the title screen, animated in the status grid
 *   os_glk_box.c       box drawing (agt_makebox, agt_endbox)
 *   os_glk_commands.c  "glk ..." command escapes
 *   os_glk_input.c     agt_input, agt_getkey, abbreviations, the event wait loop
 *   os_glk_files.c     the file prompts (get_user_file)
 *   os_glk_pictures.c  Master's Edition pictures (pictcmd), Spatterlight only
 *   os_glk_music.c     Master's Edition songs (musiccmd), Spatterlight only
 *   os_glk_resources.c files beside the game, and temp resources made from them
 *
 * Everything not declared here is static to its file.
 */

#ifndef OS_GLK_INTERNAL_H
#define OS_GLK_INTERNAL_H

#include <assert.h>
#include <errno.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>

#include "agility.h"
#include "interp.h"

#include "glk.h"

/*
 * The host: all that the port needs from the library beyond Glk itself.
 *
 *   glkunix_fileref_get_filename()   both hosts
 *   garglk_set_...()                 both, GARGLK; through the gagt_host_...
 *                                    macros, which do nothing elsewhere,
 *                                    but for the z-machine colours, which
 *                                    are all in os_glk_style.c
 *   gli_determinism, gli_sa_delays,  Spatterlight; Gargoyle has no testing
 *   win_beep_freq()                  mode, no delays option (pauses are
 *                                    always on) and no tone
 *   gli_add_resource_from_path(),    Spatterlight only, for pictures and
 *   tempdir, gettempdir()            songs (os_glk_resources.c)
 */
#ifdef SPATTERLIGHT
/* Spatterlight's glk.h declares these five; CheapGlk's, for the tests, does
   not. */
extern char *glkunix_fileref_get_filename (frefid_t fref);
extern void garglk_set_program_name (const char *name);
extern void garglk_set_program_info (const char *info);
extern void garglk_set_story_name (const char *name);
extern void garglk_set_zcolors (glui32 fg, glui32 bg);

extern int gli_determinism;     /* testing mode: dice and clock repeat */
extern int gli_sa_delays;       /* the "delays" option: pauses are on */

/* Synthesised square-wave tone (glkimp/connect.c); used by agt_tone(). */
extern void win_beep_freq(int frequency, int millisecs);

/* A picture or sound file for the glk_image_* and glk_schannel_* calls
   (glkimp/fileresource.c). */
extern glui32 gli_add_resource_from_path(glui32 usage, const char *path,
                                         glui32 offset, glui32 length);
/* glkimp's per-session temp folder (glkimp/fileref.m), removed with
   everything in it at glk_exit(); "" until gettempdir() has made it. */
extern char tempdir[];
extern void gettempdir(void);
#else
# include "glkstart.h"
# define gli_determinism 0
# define gli_sa_delays 1
# define win_beep_freq(frequency, millisecs) ((void) (frequency), (void) (millisecs))
#endif

#ifdef GARGLK
# define gagt_host_set_program(name, info) \
    (garglk_set_program_name (name), garglk_set_program_info (info))
# define gagt_host_set_story_name(name) garglk_set_story_name (name)
#else
# define gagt_host_set_program(name, info) ((void) (name), (void) (info))
# define gagt_host_set_story_name(name) ((void) (name))
#endif

/*
 * True and false definitions -- usually defined in glkstart.h, but we need
 * them early, so we'll define them here too.
 */
#ifndef FALSE
# define FALSE 0
#endif
#ifndef TRUE
# define TRUE (!FALSE)
#endif


/* Marks a function that does not return. */
#ifdef __GNUC__
# define GAGT_NORETURN __attribute__((__noreturn__))
#else
# define GAGT_NORETURN
#endif

/* The AGiliTy release this is a port of.  The banner texts matched in
   os_glk_specials.c have it too, as the engine prints them. */
#define GAGT_AGILITY_VERSION "1.1.2"


/*---------------------------------------------------------------------*/
/*  Shared types                                                       */
/*---------------------------------------------------------------------*/

/* Font and delay options, set by command line flags and "glk" commands. */
typedef enum {
  FONT_AUTOMATIC, FONT_FIXED_WIDTH, FONT_PROPORTIONAL, FONT_DEBUG
} gagt_font_mode_t;

typedef enum {
  DELAY_FULL, DELAY_SHORT, DELAY_OFF
} gagt_delay_mode_t;

/*
 * AGiliTy colors and text attributes seem a bit confused.  Let's see if we
 * can sort them out.  Sadly, once we have, it's often not possible to
 * render the full range in all Glk's anyway.  Nevertheless...
 */
typedef struct {
  int color;     /* Text color. */
  int blink;     /* Text blinking flag. */
  int fixed;     /* Text fixed font flag. */
  int emphasis;  /* Text emphasized flag. */
} gagt_attrset_t;

/*
 * Definition of font hints values.  Font hints may be:
 *   o none, for lines not in a definite paragraph;
 *   o proportional, for lines that can probably be safely rendered in a
 *     proportional font (if the AGT game text attributes allow it) and
 *     where the newline may be replaced by a space;
 *   o proportional_newline, for lines that may be rendered using a
 *     proportional font, but where the newline looks like it matters;
 *   o proportional_newline_standout, for proportional_newline lines that
 *     are also standout (for spacing in display functions);
 *   o fixed_width, for tables and other text that looks like it is a
 *     candidate for fixed font output.
 *
 * They are in order of strength; see gagt_raise_font_hint().
 */
typedef enum {
  HINT_NONE,
  HINT_PROPORTIONAL,
  HINT_PROPORTIONAL_NEWLINE,
  HINT_PROPORTIONAL_NEWLINE_STANDOUT,
  HINT_FIXED_WIDTH
} gagt_font_hint_t;

/*
 * What a line says about its paragraph being a table: nothing, a run of
 * dots or the like between two pieces of text, which is either a table's
 * leader ("Chapter 1.........12") or an ellipsis in a sentence ("I'm
 * coming........damn tourists"), or a run that only a table has.
 */
typedef enum {
  EVIDENCE_NONE, EVIDENCE_LEADER, EVIDENCE_TABLE
} gagt_evidence_t;

/*
 * Definition of a single line buffer.  This is a growable string and a
 * parallel growable attributes array.  The string is buffered without any
 * null terminator -- not needed since we retain length.
 */
typedef struct {
  glui32 *data;               /* Buffered character data, UTF-32. */
  unsigned char *attributes;  /* Parallel character attributes, packed. */
  int allocation;             /* Elements allocated to each of the above. */
  int length;                 /* Elements actually buffered. */
} gagt_string_t;

/*
 * Definition of a page buffer entry.  This is a structure that holds the
 * the result of a single line buffer above, plus additional areas that
 * describe line text positioning, a blank line flag, a paragraph pointer
 * (NULL if not in a paragraph), and a font hint.
 */
typedef struct gagt_line_s *gagt_lineref_t;
typedef struct gagt_paragraph_s *gagt_paragraphref_t;

struct gagt_line_s
{
  unsigned int magic;             /* Assertion check dog-tag. */

  gagt_string_t buffer;           /* Buffered line string data. */

  int indent;                     /* Line indentation. */
  int outdent;                    /* Trailing line whitespace. */
  int real_length;                /* Real line length. */
  int is_blank;                   /* Line blank flag. */
  int is_hyphenated;              /* Line hyphenated flag. */
  int keeps_hyphen;               /* Hyphen stays when line is joined. */
  int is_list_item;               /* Line begins an object list entry. */
  int in_list;                    /* Line is part of an object list. */

  int is_standout;                /* Line stands out from ordinary text. */
  gagt_evidence_t evidence;       /* Signs of a table on the line. */

  gagt_paragraphref_t paragraph;  /* Paragraph containing the line. */
  gagt_font_hint_t font_hint;     /* Line's font hint. */

  gagt_lineref_t next;            /* List next element. */
  gagt_lineref_t prior;           /* List prior element. */
};

/* Forward definition of special paragraph reference. */
typedef const struct gagt_special_s *gagt_specialref_t;

/*
 * Definition of a paragraph entry.  This is a structure that holds a
 * pointer to the first line buffer in the paragraph.
 */
struct gagt_paragraph_s
{
  unsigned int magic;             /* Assertion check dog-tag. */

  gagt_lineref_t first_line;      /* First line in the paragraph. */
  gagt_specialref_t special;      /* Special paragraph entry. */

  int line_count;                 /* Number of lines in the paragraph. */
  int runs_on;                    /* No blank line before the next one. */
  int id;                         /* Paragraph id, sequence, for debug only. */

  gagt_paragraphref_t next;       /* List next element. */
  gagt_paragraphref_t prior;      /* List prior element. */
};

/*---------------------------------------------------------------------*/
/*  Shared state, defined in os_glk.c                                  */
/*---------------------------------------------------------------------*/

/*
 * We use two Glk windows; one is two lines at the top of the display area
 * for status, and the other is the remainder of the display area, used for,
 * well, everything else.  Where a particular Glk implementation won't do
 * more than one window, the status window remains NULL.
 */
extern winid_t gagt_main_window, gagt_status_window;

/*
 * Transcript stream and input log.  These are NULL if there is no current
 * collection of these strings.
 */
extern strid_t gagt_transcript_stream, gagt_inputlog_stream;

/* Input read log stream, for reading back an input log. */
extern strid_t gagt_readlog_stream;

/*
 * The port's settings: the command line options (os_glk.c) and the "glk"
 * commands (os_glk_commands.c) set them.  All are ints, so that the
 * commands' table can point at any of them.
 */
typedef struct {
  int font_mode;            /* A gagt_font_mode_t */
  int delay_mode;           /* A gagt_delay_mode_t */
  int replacements;         /* Put the port's wording for special paragraphs */
  int extended_status;      /* Two status lines, not one */
  int abbreviations;        /* Expand one-letter commands */
  int commands;             /* Accept "glk" commands */
  int colours;              /* The game's own colours; set this one with
                               gagt_colours_set() (os_glk_style.c) */
} gagt_settings_t;
extern gagt_settings_t gagt_settings;

/* The test harness's hook: handed each command line first, it returns TRUE
   for one the game should not see. */
extern int (*gagt_input_filter) (const char *line);


/*---------------------------------------------------------------------*/
/*  Functions                                                          */
/*---------------------------------------------------------------------*/

/* os_glk_util.c */
void gagt_fatal (const char *string) GAGT_NORETURN;
void *gagt_malloc (size_t size);
void *gagt_realloc (void *ptr, size_t size);
void gagt_close_stream (strid_t *stream);
int gagt_uni_isspace (glui32 c);
int gagt_uni_isalpha (glui32 c);
int gagt_uni_ispunct (glui32 c);
int gagt_uni_isupper (glui32 c);
int gagt_uni_islower (glui32 c);
int gagt_uni_is_box_drawing (glui32 c);
glui32 gagt_strlen_uni (const glui32 *s);
int gagt_strcmp_uni (const glui32 *s1, const glui32 *s2);
int gagt_strncasecmpuni (const glui32 *s1, const char *s2, size_t n);
void gagt_debug (const char *function, const char *format, ...)
  AGT_PRINTF (2, 3);

/* os_glk.c */
void gagt_exit (void) GAGT_NORETURN;

/* os_glk_charset.c */
void gagt_cp_to_iso (const unsigned char *from_string, unsigned char *to_string);
void gagt_cp_to_uni (const unsigned char *from_string, glui32 *to_string);
void gagt_iso_to_cp (const unsigned char *from_string, unsigned char *to_string);

/* os_glk_status.c */
void gagt_status_open (void);
glui32 gagt_status_normal_height (void);
void gagt_status_set_height (glui32 rows);
void gagt_status_notify (void);
void gagt_status_redraw (void);
void gagt_status_in_delay (int inside_delay);
void gagt_status_cleanup (void);

/* os_glk_style.c */
void gagt_coerce_fixed_font (int coerce);
void gagt_unpack_attributes (unsigned char packed, gagt_attrset_t *attribute_set);
unsigned char gagt_pack_current_attributes (void);
void gagt_init_user_styles (void);
glui32 gagt_select_style (gagt_attrset_t *attribute_set);
/* The 16 text colours of the PC; backgrounds are among the first eight. */
enum {
  GAGT_PC_BLACK, GAGT_PC_BLUE, GAGT_PC_GREEN, GAGT_PC_CYAN,
  GAGT_PC_RED, GAGT_PC_MAGENTA, GAGT_PC_BROWN, GAGT_PC_LIGHTGRAY,
  GAGT_PC_DARKGRAY, GAGT_PC_LIGHTBLUE, GAGT_PC_LIGHTGREEN, GAGT_PC_LIGHTCYAN,
  GAGT_PC_LIGHTRED, GAGT_PC_LIGHTMAGENTA, GAGT_PC_YELLOW, GAGT_PC_WHITE,
  GAGT_PC_COLOUR_COUNT,
  GAGT_PC_BRIGHT = 8    /* The bit that tells the two halves apart */
};
/* The parts of a colour scheme, in the order of the COLORS line. */
enum { GAGT_SCHEME_NORMAL, GAGT_SCHEME_HIGHLIGHT, GAGT_SCHEME_BACK,
       GAGT_SCHEME_STATUS_FG, GAGT_SCHEME_STATUS_BG, GAGT_SCHEME_PARTS };
int gagt_scheme_parse (const char *colors, int scheme[GAGT_SCHEME_PARTS]);
void gagt_colour_text (unsigned char packed);
void gagt_colour_plain (void);
void gagt_colour_input (void);
void gagt_colour_status (void);
void gagt_colour_title_plain (void);
void gagt_colour_title_shadow (void);
void gagt_colour_title_box (int fg, int bg);
void gagt_colour_clear (winid_t window, int status);
int gagt_colours_set (int on);

/* os_glk_buffer.c */
void gagt_output_delete (void);
const gagt_string_t *gagt_get_current_buffer (void);
gagt_lineref_t gagt_get_first_page_line (void);
gagt_lineref_t gagt_get_next_page_line (const gagt_lineref_t line);
gagt_lineref_t gagt_get_prior_page_line (const gagt_lineref_t line);

/* os_glk_paragraph.c */
void gagt_paragraphs_delete (void);
void gagt_paragraph_page (void);
void gagt_split_paragraph (gagt_lineref_t first_line);
gagt_paragraphref_t gagt_get_first_paragraph (void);
gagt_paragraphref_t gagt_get_next_paragraph (const gagt_paragraphref_t paragraph);
gagt_lineref_t gagt_get_first_paragraph_line (const gagt_paragraphref_t paragraph);
gagt_lineref_t gagt_get_next_paragraph_line (const gagt_lineref_t line);
gagt_lineref_t gagt_get_prior_paragraph_line (const gagt_lineref_t line);

/* os_glk_hints.c */
void gagt_examine_page (void);
void gagt_assign_font_hints (void);

/* os_glk_hyphen.c */
void gagt_mark_kept_hyphens (gagt_lineref_t first_line);

/* os_glk_specials.c */
#define GAGT_WAIT_PROMPT "--- HIT ANY KEY ---"  /* wait_return()'s line */
void gagt_mark_specials (void);
glui32 gagt_display_special (const gagt_specialref_t special, glui32 current_style);
int gagt_special_number (const gagt_specialref_t special);

/* os_glk_display.c */
void gagt_put_run (const glui32 *string, int start, int end);
void gagt_styled_string (glui32 style, const char *message);
void gagt_output_flush (void);
void gagt_standout_string (const char *message);
void gagt_standout_char (char c);
void gagt_normal_string (const char *message);
void gagt_normal_char (char c);
void gagt_header_string (const char *message);

/* os_glk_delay.c */
int gagt_delays_enabled (void);
void gagt_delay_resume (void);

/*
 * os_glk_title.c: the title screen, shown in the (temporarily enlarged)
 * status grid window, so it can be animated the way the original runner
 * did: the box of RUNF and MRUN growing out from the middle, or Cosmoserve
 * 97's title typed in.  While gagt_title_owns_grid(), the normal status
 * line is suppressed; gagt_title_paint repaints the title on resize and
 * redraw, except while gagt_title_is_animating().
 */
int gagt_title_owns_grid (void);
int gagt_title_is_animating (void);
void gagt_title_paint (void);
void gagt_title_box_closed (void);
void gagt_title_collapse (void);

/* os_glk_commands.c */
int gagt_command_escape (const char *string);
void gagt_help_request (void);
void gagt_help_silence (void);
int gagt_help_take_request (void);
int gagt_help_take_hint (void);

/* os_glk_files.c */
frefid_t gagt_prompt_fileref (glui32 usage, glui32 fmode);

/* os_glk_event.c */
void gagt_event_wait (glui32 wait_type_1, glui32 wait_type_2, event_t *event);
int gagt_event_in_glk_select (void);

#ifdef SPATTERLIGHT
/* os_glk_resources.c */
char *gagt_find_game_file (const char *name, int (*rank) (const char *rest),
                           int *best);
unsigned char *gagt_read_game_file (const char *path, long max, long *length);
glui32 gagt_temp_resource (glui32 usage, const char *prefix, const char *suffix,
                           const unsigned char *bytes, long length);
int gagt_get_le16 (const unsigned char *p);
void gagt_put_le32 (unsigned char *p, glui32 value);
void gagt_put_le16 (unsigned char *p, glui32 value);
#endif

/* os_glk_pictures.c */
void gagt_pictures_redraw (void);
void gagt_pictures_reset (void);

/* os_glk_music.c */
void gagt_music_notify (const event_t *event);
void gagt_music_reset (void);

#endif /* OS_GLK_INTERNAL_H */
