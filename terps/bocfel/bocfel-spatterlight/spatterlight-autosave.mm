
/* spatterlight-autosave.m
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

extern "C" {
#include "glk.h"
#include "glkimp.h"
#include "fileref.h"
}

#include "autosavefiles.h"

#include "zterp.h"
#include "stack.h"
#include "process.h"
#include "spatterlight-autosave.h"

#import "TempLibrary.h"

static void spatterlight_library_archive(TempLibrary *library, NSCoder *encoder);
static void spatterlight_library_unarchive(TempLibrary *library, NSCoder *decoder);
static library_state_data library_state; /* used by the archive/unarchive hooks */

/* Do an auto-save of the game state, to an macOS-appropriate location. This also saves the Glk library state.
 
 The game goes into ~Library/Application Support/Spatterlight/Bocfel Files/Autosaves/(FILE HASH)/autosave.glksave; the library state into autosave.plist. Both are written to temp names first and only then renamed into place, so a failed or interrupted write leaves the previous good pair intact; if the second rename fails, the first is rolled back. (Only a crash in the instant between the two renames can still split the pair.)

 Writing the library state and renaming the pair into place is glkimp's autosavefiles.m, shared with the other terps.
 */

void spatterlight_do_autosave(enum SaveOpcode saveopcode) {

    if (!gli_autosave_wanted())
        return;

    // Create the directory every time, not only when autosavedir is unset:
    // the startup autorestore check sets autosavedir without creating it,
    // and the directory may since have been deleted.
    if (!create_autosavedir(const_cast<char *>(game_file.c_str()))) {
        win_showerror("Could not create autosave directory.");
        return;
    }

    @autoreleasepool {
        /* 1. The game state, to autosave-tmp.glksave (zterp_os_autosave_name).
         * glkimp's autosavefiles.m does the rest: the library state, and
         * renaming the two into place as a pair. */
        unsigned long stored_pc = pc;
        if (saveopcode == SaveOpcode::None) {
            saveopcode = SaveOpcode::ReadChar;
            pc--;
        }
        zterp_os_autosave_to_tmp = true;
        bool res = do_save(SaveType::Autosave, saveopcode);
        zterp_os_autosave_to_tmp = false;
        pc = stored_pc;

        if (!res) {
            win_showerror("Failed to autosave.");
            NSLog(@"do_save() failed!");
            gli_autosave_discard_tmp(game_file.c_str());
            return;
        }

        /* 2. The spatterlight_library_archive hook will write out the contents of library_state. */
        stash_library_state(&library_state);
        gli_autosave_commit(game_file.c_str(), spatterlight_library_archive);
    }
}

// Restore an autosaved game, if one exists.
// Returns true if the game was restored successfully, false if not.
bool spatterlight_restore_autosave(enum SaveOpcode *saveopcode)
{
    if (!gli_enable_autosave)
        return false;
    @autoreleasepool {
        if (!gli_autosave_exists(game_file.c_str())) {
            if (autosavedir == NULL)
                win_showerror("Could not create autosave directory name.");
            return false;
        }

        int res = do_restore(SaveType::Autosave, *saveopcode);
        /* save_file is now closed */

        if (!res) {
            NSLog(@"Unable to restore autosave file.");
            return 0;
        }

        TempLibrary *newlib = gli_autosave_load_library(game_file.c_str(),
                                                        spatterlight_library_unarchive);

        if (newlib) {
            bool blorb_stream_was_active = (active_blorb_file_stream != nullptr);
            char old_blorb_file_name[2048];
            size_t old_name_length;
            if (blorb_stream_was_active) {
                old_name_length = strnlen(active_blorb_file_stream->filename, 2047) + 1;
                strncpy(old_blorb_file_name, active_blorb_file_stream->filename, old_name_length + 1);
                giblorb_unset_resource_map();
                active_blorb_file_stream = nullptr;
            }
            [newlib updateFromLibrary];
            recover_library_state(&library_state);

            if (active_blorb_file_stream != nullptr && blorb_stream_was_active &&
                strncmp(active_blorb_file_stream->filename, old_blorb_file_name, 2048) != 0) {
                // If the autorestored stream file name doesn't match the one
                // we opened before the autorestore, we need to close it (and
                // reopen the old one below.)
                glk_stream_close(active_blorb_file_stream, 0);
                active_blorb_file_stream = nullptr;
            }

            // If there was a working, active blorb file, but there isn't
            // anymore we just reopen the blorb file we used before the
            // autorestore
            if (active_blorb_file_stream == nullptr && blorb_stream_was_active) {
                active_blorb_file_stream = glkunix_stream_open_pathname(old_blorb_file_name, 0, 0);
            }

            if (active_blorb_file_stream != nullptr) {
                giblorb_err_t err = giblorb_set_resource_map(active_blorb_file_stream);
                if (err != giblorb_err_None) {
                    glk_stream_close(active_blorb_file_stream, 0);
                    active_blorb_file_stream = nullptr;
                }
            }

            [newlib updateFromLibraryLate];
        } else { win_reset(); exit(0); }
        
    }

    return true;
}

static void spatterlight_library_archive(TempLibrary *library, NSCoder *encoder) {
    for (int i = 0; i < 8; i++) {
        [encoder encodeInt32:library_state.wintag[i] forKey:[NSString stringWithFormat:@"bocfel_win%d", i]];
    }

    [encoder encodeInt32:library_state.curwintag forKey:@"bocfel_curwintag"];
    [encoder encodeInt32:library_state.mainwintag forKey:@"bocfel_mainwintag"];
    [encoder encodeInt32:library_state.statuswintag forKey:@"bocfel_statuswintag"];
    [encoder encodeInt32:library_state.upperwintag forKey:@"bocfel_upperwintag"];
    [encoder encodeInt32:library_state.errorwintag forKey:@"bocfel_errorwintag"];
    [encoder encodeInt32:library_state.graphicswintag forKey:@"bocfel_graphicswintag"];
    [encoder encodeInt32:library_state.z0_right_status_tag forKey:@"bocfel_z0_right_status_tag"];
    [encoder encodeBool:library_state.z0_shown_rebus_hint_message forKey:@"bocfel_z0_shown_rebus_hint_message"];
    [encoder encodeInt32:library_state.blorbfiletag forKey:@"bocfel_blorbfiletag"];
    [encoder encodeInt32:(int32_t)library_state.routine forKey:@"bocfel_routine"];
    [encoder encodeInt32:(int32_t)library_state.queued_sound forKey:@"bocfel_next_sample"];
    [encoder encodeInt32:(int32_t)library_state.sound_channel_tag forKey:@"bocfel_sound_channel_tag"];
    [encoder encodeInt32:(int32_t)library_state.music_channel_tag forKey:@"bocfel_music_channel_tag"];
    [encoder encodeInt32:(int32_t)library_state.queued_volume forKey:@"bocfel_queued_volume"];
    [encoder encodeInt64:library_state.random_state forKey:@"bocfel_random_state"];
    [encoder encodeBool:library_state.random_predictable forKey:@"bocfel_random_predictable"];

    [encoder encodeInt32:(int32_t)library_state.screenmode forKey:@"bocfel_screenmode"];
    [encoder encodeInt32:(int32_t)library_state.selected_journey_line forKey:@"bocfel_selected_journey_line"];
    [encoder encodeInt32:(int32_t)library_state.selected_journey_column forKey:@"bocfel_selected_journey_column"];
    [encoder encodeInt32:(int32_t)library_state.current_input_mode forKey:@"bocfel_current_input_mode"];
    [encoder encodeInt32:(int32_t)library_state.current_input_length forKey:@"bocfel_current_input_length"];

    [encoder encodeInt32:(int32_t)library_state.current_graphics_win_tag forKey:@"bocfel_current_graphics_win_tag"];
    [encoder encodeInt32:(int32_t)library_state.graphics_fg_tag forKey:@"bocfel_graphics_fg_tag"];
    [encoder encodeInt32:(int32_t)library_state.stored_lower_tag forKey:@"bocfel_stored_lower_tag"];
    [encoder encodeInt32:(int32_t)library_state.hints_depth forKey:@"bocfel_hints_depth"];
    [encoder encodeInt32:(int32_t)library_state.slideshow_pic forKey:@"bocfel_slideshow_pic"];
    [encoder encodeInt32:(int32_t)library_state.current_picture forKey:@"bocfel_current_picture"];

    [encoder encodeInt32:(int32_t)library_state.shogun_menu forKey:@"bocfel_shogun_menu"];
    [encoder encodeInt32:(int32_t)library_state.shogun_menu_selection forKey:@"bocfel_shogun_menu_selection"];
    [encoder encodeInt32:(int32_t)library_state.define_line forKey:@"bocfel_define_line"];

    [encoder encodeInt32:(int32_t)library_state.arc_window_tag forKey:@"bocfel_arc_window_tag"];
    [encoder encodeInt32:(int32_t)library_state.arc_pic forKey:@"bocfel_arc_pic"];
    [encoder encodeInt32:(int32_t)library_state.arc_mode forKey:@"bocfel_arc_mode"];

    [encoder encodeInt32:(int32_t)library_state.internal_read_char_hack forKey:@"internal_read_char_hack"];

    if (library_state.number_of_journey_words > 0) {
        NSMutableArray<NSArray *> *tempMutArray = [[NSMutableArray alloc] initWithCapacity:library_state.number_of_journey_words];

        for (int i = 0; i < library_state.number_of_journey_words; i++) {
            NSArray<NSNumber *> *tempArray = @[@(library_state.journey_words[i].str), @(library_state.journey_words[i].pcf), @(library_state.journey_words[i].pcm)];
            [tempMutArray addObject:tempArray];
        }

        [encoder encodeObject:tempMutArray forKey:@"bocfel_printed_journey_words"];
    }

    if (library_state.number_of_margin_images > 0) {
        NSMutableArray<NSNumber *> *tempMutArray2 = [[NSMutableArray alloc] initWithCapacity:library_state.number_of_margin_images];

        for (int i = 0; i < library_state.number_of_margin_images; i++) {
            [tempMutArray2 addObject:@(library_state.margin_images[i])];
        }

        [encoder encodeObject:tempMutArray2 forKey:@"bocfel_margin_images"];
    }

    if (library_state.v6_layout_valid) {
        NSMutableArray<NSNumber *> *tempMutArray3 = [[NSMutableArray alloc] initWithCapacity:BOCFEL_V6_LAYOUT_VALUES];

        for (int i = 0; i < BOCFEL_V6_LAYOUT_VALUES; i++) {
            [tempMutArray3 addObject:@(library_state.v6_layout[i])];
        }

        [encoder encodeObject:tempMutArray3 forKey:@"bocfel_v6_layout"];
    }

    if (!library_state.mysterious_canvas.empty()) {
        NSData *canvas = [NSData dataWithBytes:library_state.mysterious_canvas.data()
                                        length:library_state.mysterious_canvas.size() * sizeof(uint32_t)];
        [encoder encodeObject:canvas forKey:@"bocfel_mysterious_canvas"];
    }
}

static void spatterlight_library_unarchive(TempLibrary *library, NSCoder *decoder) {
    for (int i = 0; i < 8; i++) {
        library_state.wintag[i] = [decoder decodeInt32ForKey:[NSString stringWithFormat:@"bocfel_win%d", i]];
    }

    library_state.curwintag = [decoder decodeInt32ForKey:@"bocfel_curwintag"];
    library_state.mainwintag = [decoder decodeInt32ForKey:@"bocfel_mainwintag"];
    library_state.statuswintag = [decoder decodeInt32ForKey:@"bocfel_statuswintag"];
    library_state.upperwintag = [decoder decodeInt32ForKey:@"bocfel_upperwintag"];
    library_state.errorwintag = [decoder decodeInt32ForKey:@"bocfel_errorwintag"];
    library_state.graphicswintag = [decoder decodeInt32ForKey:@"bocfel_graphicswintag"];
    library_state.z0_right_status_tag = [decoder decodeInt32ForKey:@"bocfel_z0_right_status_tag"];
    library_state.z0_shown_rebus_hint_message = [decoder decodeBoolForKey:@"bocfel_z0_shown_rebus_hint_message"];
    library_state.blorbfiletag = [decoder decodeInt32ForKey:@"bocfel_blorbfiletag"];
    library_state.routine = [decoder decodeInt32ForKey:@"bocfel_routine"];
    library_state.queued_sound = [decoder decodeInt32ForKey:@"bocfel_next_sample"];
    library_state.sound_channel_tag = [decoder decodeInt32ForKey:@"bocfel_sound_channel_tag"];
    library_state.music_channel_tag = [decoder decodeInt32ForKey:@"bocfel_music_channel_tag"];
    library_state.queued_volume = [decoder decodeInt32ForKey:@"bocfel_queued_volume"];
    library_state.random_state = (uint32_t)[decoder decodeInt64ForKey:@"bocfel_random_state"];
    library_state.random_predictable = [decoder decodeBoolForKey:@"bocfel_random_predictable"];

    library_state.screenmode = (V6ScreenMode)[decoder decodeInt32ForKey:@"bocfel_screenmode"];
    library_state.selected_journey_line = [decoder decodeInt32ForKey:@"bocfel_selected_journey_line"];
    library_state.selected_journey_column = [decoder decodeInt32ForKey:@"bocfel_selected_journey_column"];
    library_state.current_input_mode = (inputMode)[decoder decodeInt32ForKey:@"bocfel_current_input_mode"];
    library_state.current_input_length = [decoder decodeInt32ForKey:@"bocfel_current_input_length"];

    library_state.current_graphics_win_tag = [decoder decodeInt32ForKey:@"bocfel_current_graphics_win_tag"];
    library_state.graphics_fg_tag = [decoder decodeInt32ForKey:@"bocfel_graphics_fg_tag"];
    library_state.stored_lower_tag = [decoder decodeInt32ForKey:@"bocfel_stored_lower_tag"];
    library_state.hints_depth = [decoder decodeInt32ForKey:@"bocfel_hints_depth"];
    library_state.slideshow_pic = [decoder decodeInt32ForKey:@"bocfel_slideshow_pic"];
    library_state.current_picture = [decoder decodeInt32ForKey:@"bocfel_current_picture"];

    library_state.shogun_menu = [decoder decodeInt32ForKey:@"bocfel_shogun_menu"];
    library_state.shogun_menu_selection = [decoder decodeInt32ForKey:@"bocfel_shogun_menu_selection"];
    library_state.define_line = [decoder decodeInt32ForKey:@"bocfel_define_line"];

    library_state.arc_window_tag = [decoder decodeInt32ForKey:@"bocfel_arc_window_tag"];
    library_state.arc_pic = [decoder decodeInt32ForKey:@"bocfel_arc_pic"];
    library_state.arc_mode = [decoder decodeInt32ForKey:@"bocfel_arc_mode"];

    library_state.internal_read_char_hack = [decoder decodeInt32ForKey:@"internal_read_char_hack"];

    NSArray<NSArray *> *tempArray = [decoder decodeObjectOfClass:[NSArray class] forKey:@"bocfel_printed_journey_words"];
    library_state.number_of_journey_words = (int)MIN(tempArray.count, (NSUInteger)BOCFEL_MAX_JOURNEY_WORDS);
    NSUInteger i = 0;
    for (NSArray *array in tempArray) {
        if (i >= (NSUInteger)BOCFEL_MAX_JOURNEY_WORDS) break;
        library_state.journey_words[i].str = ((NSNumber *)[array objectAtIndex:0]).intValue;
        library_state.journey_words[i].pcf = ((NSNumber *)[array objectAtIndex:1]).intValue;
        library_state.journey_words[i].pcm = ((NSNumber *)[array objectAtIndex:2]).intValue;
        i++;
    }

    NSArray<NSNumber *> *tempArray2 = [decoder decodeObjectOfClass:[NSArray class] forKey:@"bocfel_margin_images"];
    library_state.number_of_margin_images = (int)MIN(tempArray2.count, (NSUInteger)BOCFEL_MAX_MARGIN_IMAGES);
    i = 0;

    for (NSNumber *number in tempArray2) {
        if (i >= (NSUInteger)BOCFEL_MAX_MARGIN_IMAGES) break;
        library_state.margin_images[i] = number.intValue;
        i++;
    }

    NSArray<NSNumber *> *tempArray3 = [decoder decodeObjectOfClass:[NSArray class] forKey:@"bocfel_v6_layout"];
    library_state.v6_layout_valid = (tempArray3.count == BOCFEL_V6_LAYOUT_VALUES);
    if (library_state.v6_layout_valid) {
        i = 0;
        for (NSNumber *number in tempArray3) {
            library_state.v6_layout[i] = number.intValue;
            i++;
        }
    }

    NSData *canvas = [decoder decodeObjectOfClass:[NSData class] forKey:@"bocfel_mysterious_canvas"];
    library_state.mysterious_canvas.resize(canvas.length / sizeof(uint32_t));
    if (!library_state.mysterious_canvas.empty()) {
        memcpy(library_state.mysterious_canvas.data(), canvas.bytes, library_state.mysterious_canvas.size() * sizeof(uint32_t));
    }
}
