/* partflow.c: playing a game from part to part.
 *
 * run_game() plays until the player quits. When a game ends it decides
 * what comes next: another part of the same tape or disk, the next part's
 * file (when the part kept its position for it), the offer of the next
 * part, or the end-of-game prompt. parts.c finds the parts' files and
 * keeps the position between them; its header comment tells the whole
 * story of how a part hands on to the next.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "input.h"
#include "load.h"
#include "output.h"
#include "partflow.h"
#include "parts.h"
#include "play.h"
#include "randomness.h"
#include "screen.h"
#include "settings.h"

/* --- Handing the position on ------------------------------------------- *
 * savefile.c's SAVE and LOAD ask here whether the game means to hand its
 * position to another part, and parts.c keeps the bytes between them. */

/* Set while the process table runs: a SAVE or LOAD there is the game's own,
 * and the only ones that hand the position from one part of a game to the
 * next (see parts.c). */
int in_process_table;

/* input_count when the process table last kept the position for the next
 * part (see handoff_kept). */
static unsigned long kept_at;

/* Set when the response table has kept the position for the next part:
 * the part ends when the game next waits for a command (see handoff_kept). */
static int end_at_prompt;

/* Set once the player has typed LOAD in this part (see handoff_load_wanted). */
static int player_loaded;

/* A new game: nothing kept, nothing loaded. */
void handoff_reset(void)
{
    kept_at = (unsigned long)-1;
    end_at_prompt = 0;
    player_loaded = 0;
}

/* Whether the response table has kept the position for the next part, so
 * that this part ends now, at the prompt. Asking clears it. */
int handoff_over(void)
{
    int over = end_at_prompt;

    end_at_prompt = 0;
    return over;
}

/* Whether a SAVE is the game's own, to keep for the next part: from the
 * process table, or from the response table for a way out (The Boggit's
 * part 3, going west from the forest road, saves for part 1). */
int handoff_save_wanted(void)
{
    return in_process_table || VERB < 20;
}

/* The position was kept for the next part: what savegame() returns, 1 if
 * the part is over. Some parts never END: the process table saves again
 * and again (Operation Berlin part 1), and on tape the player reset the
 * machine and loaded the next part. After a way out the turn goes on, for
 * the process table to say what to load next (Slack Bladder's "NOW! LOAD
 * PART TWO"), and the part ends before the next command: The Boggit goes
 * on as if nothing had happened. */
int handoff_kept(void)
{
    if (kept_at == input_count)
	return 1;
    kept_at = input_count;
    screen_flush();
    glk_put_string("[The position is kept for the next part.]\n");
    if (!in_process_table)
	end_at_prompt = 1;
    return 0;
}

/* Whether a LOAD should take the position another part kept. Before the
 * first turn (and after a restart), the game's own LOAD does; and so does
 * the player's first LOAD, whenever it comes, for the parts that say to
 * type LOAD when coming back from a later one (The Boggit, Slack Bladder);
 * on the CPC a title key press can reach the parser as a turn first. */
int handoff_load_wanted(void)
{
    return (in_process_table && TURNLO == 0 && TURNHI == 0)
	   || (!in_process_table && !player_loaded++);
}

struct parts_now parts_now = { .part = 1, .count = 1, .medium = "tape" };

/* The game file's name, when a later part's file replaced the one given on
 * the command line: ours to free. */
static char *owned_name = NULL;

/* Start the part #part asked for. Returns 0 if it asked for none. */
static int load_wanted_part(void)
{
    int n = parts_now.wanted;

    if (!n)
	return 0;
    parts_now.wanted = 0;
    glk_put_string("\n");
    load_tape_part(n);
    return 1;
}

/* A part has ended without keeping a position, and its tape holds another.
 * The game doesn't say whether it was won, so ask: END_AGAIN if the next
 * part has been loaded, END_QUIT if not, or END_UNDO. */
static int offer_next_part(void)
{
    int answer;

    glk_printf("\n[The %s holds part %d of %d next. Load it?] ",
	       parts_now.medium, parts_now.part + 1, parts_now.count);
    answer = end_game_prompt();
    if (answer == END_AGAIN)
    {
	glk_put_string("\n");
	load_tape_part(parts_now.part + 1);
    }
    return answer;
}

/* Make the file next, to be freed, the game's, as part `part` of it.
 * Returns 0 if it can't be opened. */
static int open_part(char *next, int part)
{
    const char *slash;
    FILE *f;

    if ((f = fopen(next, "rb")) == NULL)
    {
	free(next);
	return 0;
    }
    slash = strrchr(next, '/');
    glk_put_string("\n[The next part, ");
    glk_put_string((char *)(slash ? slash + 1 : next));
    glk_put_string(", is loaded.]\n\n");

    fclose(infile);
    infile = f;
    free(owned_name);
    inname = owned_name = next;
    parts_now.part = part;
    reload_database();
    return 1;
}

/* Start part `part` of the file next, to be freed: of the tape or disk
 * already open, if next is the game's own file. Returns 0 if it can't be
 * opened. */
static int start_part(char *next, int part)
{
    if (strcmp(next, inname))
	return open_part(next, part);
    free(next);
    glk_printf("\n[Part %d on the %s is loaded.]\n\n", part, parts_now.medium);
    load_tape_part(part);
    return 1;
}

/* How many parts the file path holds; the game played is left as it is.
 * 0 if it can't be opened. */
static int parts_in(const char *path)
{
    FILE *f = fopen(path, "rb");
    struct loaded file;
    int n;

    if (!f)
	return 0;
    load_file(&file, f, path, 1);
    fclose(f);
    n = file.parts;
    loaded_free(&file);
    return n;
}

/* The file of the part the ending part named for the player to load next
 * (see part_named), to be freed, with the part's number on its tape or
 * disk in *part; NULL if it named none, named itself, or names one there
 * isn't. Robin of Sherlock's part 3 goes back to part 2, and its part 2
 * back to part 1, which the order of the parts wouldn't say; on the CPC's
 * tapes, side A holds parts 1 and 2, side B part 3. */
static char *named_part(int *part)
{
    char **files, *path = NULL;
    int n = part_named(), count = 0, i, before = 0, here;

    if (n == 0)
	return NULL;
    files = part_files(&count);
    if (!files)
    {
	if (n == parts_now.part || n > parts_now.count)
	    return NULL;
	*part = n;
	return strdup(inname);
    }
    for (i = 0; i < count && !path; i++)
    {
	here = parts_in(files[i]);
	if (n <= before + here
	    && (strcmp(files[i], inname) || n - before != parts_now.part))
	{
	    path = files[i];
	    files[i] = NULL;
	    *part = n - before;
	}
	before += here;
    }
    for (i = 0; i < count; i++)
	free(files[i]);
    free(files);
    return path;
}

/* When a part that kept its position for the next one has ended, start
 * the next part in its place: the one it named (see named_part), or else
 * the next on the same tape, or else the next file, or else a part that
 * was skipped, or else the first part, once (see parts.c). Returns 0 if
 * there is none. */
static int load_next_part(void)
{
    char *next;
    int part = 1;

    if (!part_kept())
	return 0;
    if ((next = named_part(&part)) != NULL)
	return start_part(next, part);
    if (parts_now.part < parts_now.count)
    {
	glk_printf("\n[The next part on the %s is loaded.]\n\n", parts_now.medium);
	load_tape_part(parts_now.part + 1);
	return 1;
    }

    next = next_part_file();
    if (!next)
	next = part_skipped(&part);
    if (!next)
	next = first_part();
    if (!next)
	return 0;
    return start_part(next, part);
}

/* What follows a game's end. */
enum {
    GAME_NEW,			/* a part, or the same one, starts afresh */
    GAME_UNDO,			/* the fatal move was undone: play on */
    GAME_AGAIN,			/* the player plays the game again */
    GAME_QUIT			/* the player has had enough */
};

/* A game has ended: start the part it asks for, or the next part, or
 * ask the player. */
static int after_play(void)
{
    if (load_wanted_part())	/* another part of the tape */
	return GAME_NEW;
    if (estop)			/* an emergency stop: the game restarts */
	return GAME_NEW;
    if (load_next_part())	/* it loads the position kept for it */
	return GAME_NEW;
    if (parts_now.part < parts_now.count)
    {
	switch (offer_next_part())
	{
	case END_UNDO:
	    return GAME_UNDO;
	case END_AGAIN:
	    return GAME_NEW;	/* the next part */
	}
    }
    sysmess(SYS_PLAY_AGAIN);
    opch32('\n');
    switch (end_game_prompt())
    {
    case END_UNDO:
	return GAME_UNDO;
    case END_QUIT:
	sysmess(SYS_BYE);
	return GAME_QUIT;
    default:
	return GAME_AGAIN;
    }
}

/* Play games until the player quits. A game that ends asks whether to play
 * again; besides yes and no it takes "#undo", which goes back to the move
 * before the end and plays on, without starting again (and so without the
 * introduction). */
void run_game(void)
{
    int next = GAME_NEW;

    ramsaved = 0;
    for (;;)
    {
	/* A game played again after its end goes on with the random numbers,
	 * so the chances that come before any input do not repeat (The Magic
	 * Journey's start object). A part that is loaded starts them again. */
	if (next != GAME_AGAIN)
	    set_erkyrath_random(setting_determinism() ? 1234 : 0);
	estop = 0;
	undo_reset();	/* a new game has no undo history */
	initgame();
	do
	{
	    playgame();
	    next = after_play();
	} while (next == GAME_UNDO);
	if (next == GAME_QUIT)
	    return;
    }
}
