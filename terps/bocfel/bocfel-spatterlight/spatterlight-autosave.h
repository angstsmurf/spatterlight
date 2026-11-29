
/* spatterlight-autosave.h
 *
 * This file is part of Spatterlight.
 *
 * Copyright (c) 2021 Petter Sjölund, adapted from code by Andrew Plotkin
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. The name of the author may not be used to endorse or promote products
 *    derived from this software without specific prior written permission.
 * 
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
 * NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */


#ifndef SPATTERLIGHT_AUTOSAVE_H
#define SPATTERLIGHT_AUTOSAVE_H

#include <vector>

#include "stack.h"
#include "v6_specific.h"

// Defined in osdep.cpp, which can't be included here (its Style
// clashes with MacTypes.h). While true, zterp_os_autosave_name()
// names the temp file spatterlight_do_autosave renames into place.
extern "C" bool zterp_os_autosave_to_tmp;

void spatterlight_do_autosave(enum SaveOpcode saveopcode);
bool spatterlight_restore_autosave(enum SaveOpcode *saveopcode);

struct JourneyWords {
    uint16_t pcm;
    uint16_t pcf;
    uint16_t str;
};

enum inputMode {
    INPUT_PARTY,
    INPUT_OBJECT,
    INPUT_SPECIAL,
    INPUT_ELVISH,
    INPUT_NAME,
};

#define BOCFEL_MAX_JOURNEY_WORDS 4
#define BOCFEL_MAX_MARGIN_IMAGES 100
#define BOCFEL_V6_LAYOUT_VALUES (4 + 8 * 6)

typedef struct library_state_data_struct {
    int wintag[8];
    int curwintag;
    int mainwintag;
    int statuswintag;
    int errorwintag;
    int upperwintag;
    int graphicswintag;
    int blorbfiletag;

    uint16_t routine;
    int queued_sound;
    int sound_channel_tag;
    int music_channel_tag;
    uint32_t random_state;
    bool random_predictable;
    int queued_volume;

    V6ScreenMode screenmode;

    int selected_journey_line;
    int selected_journey_column;
    inputMode current_input_mode;
    int current_input_length;
    int number_of_journey_words;
    struct JourneyWords journey_words[BOCFEL_MAX_JOURNEY_WORDS];
    int number_of_margin_images;
    uint16_t margin_images[BOCFEL_MAX_MARGIN_IMAGES];

    int current_graphics_win_tag;
    int graphics_fg_tag;

    int stored_lower_tag;

    int z0_right_status_tag;
    bool z0_shown_rebus_hint_message;

    int hints_depth;
    int slideshow_pic;
    int current_picture;

    int define_line;

    int shogun_menu;
    int shogun_menu_selection;

    int internal_read_char_hack;

    // The window layout of V6 games other than Infocom's: the story
    // window and the indices of the current, main and upper windows,
    // followed by y, x, height, width, flags and stamp of every window.
    int v6_layout_valid;
    int v6_layout[BOCFEL_V6_LAYOUT_VALUES];

    // The picture and the rule of the Mysterious Adventures which
    // draw them themselves, as pairs of a colour and a pixel count.
    std::vector<uint32_t> mysterious_canvas;

    // The Arcturus picture window, and the picture and mode last
    // drawn in it, if any.
    int arc_window_tag;
    int arc_pic;
    int arc_mode;

} library_state_data;

void recover_library_state(library_state_data *dat);
void stash_library_state(library_state_data *dat);

extern strid_t active_blorb_file_stream;

#endif
