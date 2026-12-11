/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  scott_meta.c
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 *
 *  Save/load, restart, transcript, undo, and meta-command handling.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "glk.h"

#include "restore_state.h"

#include "scott_parser.h"
#include "scott.h"
#include "scott_input.h"
#include "scott_meta.h"
#include "scott_actions.h"
#include "scott_display.h"

#ifdef SPATTERLIGHT
#include "glkimp.h"
#endif

/* Prompt for a file and open a (Unicode, if unicode is set) stream on it.
   Returns NULL if the player cancels the prompt, or if the file can't be
   opened, after printing failure_message if it is non-NULL. */
static strid_t OpenPromptedStream(glui32 usage, glui32 mode, int unicode,
    const char *failure_message)
{
    frefid_t ref = glk_fileref_create_by_prompt(usage, mode, 0);
    if (ref == NULL)
        return NULL;

    strid_t file;
    if (unicode)
        file = glk_stream_open_file_uni(ref, mode, 0);
    else
        file = glk_stream_open_file(ref, mode, 0);
    glk_fileref_destroy(ref);

    if (file == NULL && failure_message != NULL)
        Output(failure_message);
    return file;
}

/* Save the current game state to a file via Glk file prompts.
   Writes counters, room flags, bit flags, location, and item positions. */
void SaveGame(void)
{
    strid_t file = OpenPromptedStream(fileusage_TextMode | fileusage_SavedGame,
        filemode_Write, 0, NULL);
    if (file == NULL)
        return;

    SavedState *s = SaveCurrentState();
    WriteSavedState(file, s);
    FreeSavedState(s);
    glk_stream_close(file, NULL);
    Output(sys[SAVED]);
}

/* Load a saved game state from a file via Glk file prompts.
   The file is read into a snapshot, which only replaces the live
   state if every value in it is within the current database limits. */
void LoadGame(void)
{
    strid_t file = OpenPromptedStream(fileusage_TextMode | fileusage_SavedGame,
        filemode_Read, 0, NULL);
    if (file == NULL)
        return;

    SavedState *state = SaveCurrentState();

    int success = ReadSavedState(file, state);
    glk_stream_close(file, NULL);

    if (!success)
        Output(sys[BAD_DATA]);
    else
        RestoreState(state);
    FreeSavedState(state);

    /* The turn is not over, whether the restore worked or not */
    if (StopTime == 0)
        StopTime = 1;
    RequestImageRedraw();
    if (!success)
        return;

    SaveUndo();
    JustStarted = 0;
    StopTime = 1;
    RequestTranscriptLook();
}

void RestartGame(void)
{
    if (CurrentCommand)
        FreeCommands();
    RestoreState(InitialState);
    JustStarted = 0;
    StopTime = 0;
    Display(Bottom, "\n\n");
    glk_window_clear(Bottom);
    OpenTopWindow();
    should_restart = 0;
}

static void TranscriptOn(void)
{
    if (Transcript) {
        Output(sys[TRANSCRIPT_ALREADY]);
        return;
    }

    Transcript = OpenPromptedStream(fileusage_TextMode | fileusage_Transcript,
        filemode_Write, 1, sys[FAILED_TRANSCRIPT]);
    if (Transcript == NULL)
        return;

    PutUnicodeString(Transcript, sys[TRANSCRIPT_START]);

    LookIntoTranscript();

    glk_put_string_stream(glk_window_get_stream(Bottom),
        (char *)sys[TRANSCRIPT_ON]);
    glk_window_set_echo_stream(Bottom, Transcript);
}

static void TranscriptOff(void)
{
    if (Transcript == NULL) {
        Output(sys[NO_TRANSCRIPT]);
        return;
    }

    glk_window_set_echo_stream(Bottom, NULL);

    PutUnicodeString(Transcript, sys[TRANSCRIPT_END]);

    glk_stream_close(Transcript, NULL);
    Transcript = NULL;
    Output(sys[TRANSCRIPT_OFF]);
}

static void FlickerOn(void)
{
    Output(sys[(Options & FLICKER_ON) ? FLICKER_ALREADY_ON : FLICKER_NOW_ON]);
    if (Options & NO_DELAYS)
        Output(sys[FLICKER_HAS_NO_EFFECT]);
    else
        Output(".");
    Output("\n");
    Options |= FLICKER_ON;
}

static void FlickerOff(void)
{
    Output(sys[(Options & FLICKER_ON) ? FLICKER_NOW_OFF : FLICKER_ALREADY_OFF]);
    Output("\n");
    Options &= ~FLICKER_ON;
}

/* Handle meta-commands that aren't part of the game's action table:
   save, restore, restart, undo, RAM save/load, transcript, and flicker.
   Returns 1 if the command was handled, 0 otherwise. */
int PerformExtraCommand(int extra_stop_time)
{
    Command command = *CurrentCommand;
    int verb = command.verb;
    if (IsExtraWord(verb))
        verb = ExtraWordCode(verb);
    int noun = command.noun;
    if (IsExtraWord(noun))
        noun = ExtraWordCode(noun);
    else if (noun) {
        int newnoun = FindExtraNoun(CurrentCommand->nounwordindex);
        if (newnoun)
            noun = newnoun;
    }

    StopTime = 1 + extra_stop_time;

    switch (verb) {
    case RESTORE:
        if (noun == 0 || noun == GAME) {
            LoadGame();
            return 1;
        }
        break;
    case RESTART:
        if (noun == 0 || noun == GAME) {
            Output(sys[ARE_YOU_SURE]);
            if (YesOrNo()) {
                should_restart = 1;
            }
            return 1;
        }
        break;
    case SAVE:
        if (noun == 0 || noun == GAME) {
            SaveGame();
            return 1;
        }
        break;
    case UNDO:
        if (noun == 0 || noun == COMMAND) {
            RestoreUndo();
            return 1;
        }
        break;
    case RAM:
        if (noun == RAMLOAD) {
            RamRestore();
            return 1;
        } else if (noun == RAMSAVE) {
            RamSave();
            return 1;
        }
        break;
    case RAMSAVE:
        if (noun == 0) {
            RamSave();
            return 1;
        }
        break;
    case RAMLOAD:
        if (noun == 0) {
            RamRestore();
            return 1;
        }
        break;
    case SCRIPT:
        if (noun == ON || noun == 0) {
            TranscriptOn();
            return 1;
        } else if (noun == OFF) {
            TranscriptOff();
            return 1;
        }
        break;
    case EXCEPT:
        /* A bare EXCEPT/BUT (not following ALL) is meaningless: drop the
           command chain and fall through to the "not handled" path so the
           caller prints "I don't understand". */
        FreeCommands();
        break;
    case FLICKER:
        if (noun == ON || noun == 0) {
            FlickerOn();
            return 1;
        } else if (noun == OFF) {
            FlickerOff();
            return 1;
        }
        break;
    }

    StopTime = 0;
    return 0;
}
