/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/* Force-included (-include battle_glk.h) into every interpreter source built
   for build/battletest. It renames the Glk window, event and gestalt entry
   points to the window layer of battletest.c, which lays the windows out as a
   Glk library does and keeps what is written to them: the characters of the
   text grids, the pixels of every graphics window. Streams, files, styles and
   unicode still come from cheapglk.

   The rename happens before glk.h is read, so the prototypes move with it. */

#ifndef BATTLE_GLK_H
#define BATTLE_GLK_H

#define glk_exit                        battle_exit
#define glk_gestalt                     bglk_gestalt
#define glk_gestalt_ext                 bglk_gestalt_ext
#define glk_style_measure               bglk_style_measure

#define glk_set_window                  bglk_set_window
#define glk_window_open                 bglk_window_open
#define glk_window_close                bglk_window_close
#define glk_window_clear                bglk_window_clear
#define glk_window_get_size             bglk_window_get_size
#define glk_window_get_parent           bglk_window_get_parent
#define glk_window_set_arrangement      bglk_window_set_arrangement
#define glk_window_get_stream           bglk_window_get_stream
#define glk_window_set_echo_stream      bglk_window_set_echo_stream
#define glk_window_move_cursor          bglk_window_move_cursor
#define glk_window_fill_rect            bglk_window_fill_rect
#define glk_window_set_background_color bglk_window_set_background_color
#define glk_window_iterate              bglk_window_iterate

#define glk_select                      battle_select
#define glk_request_char_event          bglk_request_char_event
#define glk_request_char_event_uni      bglk_request_char_event_uni
#define glk_request_line_event_uni      bglk_request_line_event_uni
#define glk_cancel_char_event           bglk_cancel_char_event
#define glk_request_timer_events        bglk_request_timer_events

#endif
