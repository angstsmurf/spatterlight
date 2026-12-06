/* UnQuill: Disassemble games written with the "Quill" adventure game system
    Copyright (C) 1996-2000  John Elliott

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
*/


#include <time.h>

#include "unquill.h"
#include "display.h"
#include "codescan.h"

static uchar doproc(ushort table, int all, uchar verb, uchar noun);
static uchar matchword(char **wordbeg);

/* --- Interpreter-level UNDO ------------------------------------------------
 *
 * The Quill database itself has no notion of undo, so this is provided by the
 * interpreter as a convenience, in the same spirit as the Scott and Taylor
 * interpreters in this tree. The complete mutable game state is small (the 37
 * flags and the object-position table, plus a few runtime variables that
 * later games can change on the fly), so we keep a bounded stack of snapshots
 * and let "#undo" walk back through it one move at a time.
 *
 * A snapshot is captured once per real command prompt, immediately before the
 * player's line is read, mirroring the state shown to the player. */

#define MAX_UNDOS 64

typedef struct UndoState {
    uchar flags[NFLAGS];
    uchar objpos[NOBJPOS];
    uchar maxcar1;
    uchar alsosee;
    uchar fileid;
} UndoState;

/* A ring of the last MAX_UNDOS snapshots: undo_count of them, the newest
 * just before undo_next. */
static time_t clock_last;		/* when clock_tick() last ran */
static uchar clock_frames;		/* the countdown clock's frame counter */
static UndoState undos[MAX_UNDOS];
static int undo_next = 0;
static int undo_count = 0;
static int just_undid = 0;		/* suppress the snapshot after an undo */

/* The newest snapshot. */
static const UndoState *undo_newest(void)
{
    return &undos[(undo_next + MAX_UNDOS - 1) % MAX_UNDOS];
}

static void apply_undo(const UndoState *s)
{
    memcpy(flags,  s->flags,  NFLAGS);
    memcpy(objpos, s->objpos, NOBJPOS);
    maxcar1 = s->maxcar1;
    alsosee = s->alsosee;
    fileid  = s->fileid;
}

/* Push the current state onto the undo ring, overwriting the oldest once it
 * is full. Called once per prompt; skipped on the turn immediately following
 * an undo so that a second "#undo" steps back a further move rather than
 * re-saving. */
static void save_undo(void)
{
    UndoState *s;

    if (just_undid)
    {
	just_undid = 0;
	return;
    }

    s = &undos[undo_next];
    memcpy(s->flags,  flags,  NFLAGS);
    memcpy(s->objpos, objpos, NOBJPOS);
    s->maxcar1 = maxcar1;
    s->alsosee = alsosee;
    s->fileid  = fileid;
    undo_next = (undo_next + 1) % MAX_UNDOS;
    if (undo_count < MAX_UNDOS)
	undo_count++;
}

/* Restore the state from before the previous command. Returns 1 if a move was
 * undone (caller should redescribe), 0 if there was nothing to undo. */
static uchar restore_undo(void)
{
	/* The newest snapshot is the one taken at this prompt (the live state);
	 * the one before it is the state to roll back to. */
    if (undo_count < 2)
    {
	glk_printf("\nYou can't undo any further.\n");
	return 0;
    }

    undo_next = (undo_next + MAX_UNDOS - 1) % MAX_UNDOS;
    undo_count--;

    apply_undo(undo_newest());
    just_undid = 1;
    glk_printf("\nMove undone.\n");
    return 1;
}

/* Case-insensitively match word (which must be lower-case) at the front of
 * line; return the position just past it on success, or NULL. */
static const char *match_word(const char *line, const char *word)
{
    while (*word)
    {
	if (tolower((uchar)*line) != *word) return NULL;
	line++;
	word++;
    }
    return line;
}

/* The interpreter-level meta-commands. These are recognised during play by
 * meta_command() below and acted on before the turn counter advances and before
 * the game's own parser runs, so they never count as a turn or clash with a
 * game's vocabulary. */
enum { META_NONE, META_UNDO, META_RESTORE, META_SAVE,
       META_RESTART, META_QUIT, META_TRANSCRIPT, META_HELP, META_PART };

static int meta_number;	/* the number after #part, or 0 */

/* Each meta-command word, the action it maps to and its line in the #help
 * listing. A word with no help line is another name for the one before it,
 * and the listing shows it in brackets. */
static const struct { const char *name; int id; const char *help; } meta_words[] = {
    { "undo",       META_UNDO,       "undo the last move" },
    { "save",       META_SAVE,       "save your position to a file" },
    { "restore",    META_RESTORE,    "restore a saved position" },
    { "restart",    META_RESTART,    "start the game again from the beginning" },
    { "quit",       META_QUIT,       "stop playing" },
    { "part",       META_PART,       "start another part of the game" },
    { "transcript", META_TRANSCRIPT, "start/stop recording a transcript" },
    { "script",     META_TRANSCRIPT, NULL },
    { "help",       META_HELP,       "show this list" },
    { "commands",   META_HELP,       NULL },
};
#define NMETA (sizeof meta_words / sizeof meta_words[0])

/* If line is an interpreter meta-command, return its META_* id, else
 * META_NONE. Leading and trailing whitespace is ignored and the match is
 * case-insensitive. During play the '#' prefix is required, so a command can
 * never clash with a word in the game's own vocabulary; at the end-of-game
 * prompt (allow_bare) the game's parser is not involved, and a plain "undo"
 * is accepted too. */
static int meta_command(const char *line, int allow_bare)
{
    size_t k;

    while (*line == ' ' || *line == '\t') line++;
    if (*line == '#') line++;
    else if (!allow_bare) return META_NONE;

    for (k = 0; k < NMETA; k++)
    {
	const char *rest = match_word(line, meta_words[k].name);
	if (!rest) continue;
	while (*rest == ' ' || *rest == '\t'
	       || *rest == '\r' || *rest == '\n') rest++;
	if (meta_words[k].id == META_PART)
	{
	    meta_number = 0;
	    while (isdigit((uchar)*rest) && meta_number < 100)
		meta_number = 10 * meta_number + *rest++ - '0';
	    while (isspace((uchar)*rest)) rest++;
	}
	if (*rest == '\0') return meta_words[k].id;
    }
    return META_NONE;
}

/* Print the list of available meta-commands (the #help command). */
static void print_meta_help(void)
{
    size_t k;

    glk_printf("\nInterpreter commands (type with the '#'):\n");
    for (k = 0; k < NMETA; k++)
    {
	if (!meta_words[k].help
	    || (meta_words[k].id == META_PART && tape_parts < 2))
	    continue;
	glk_printf("  #%-10s %s", meta_words[k].name, meta_words[k].help);
	if (k + 1 < NMETA && !meta_words[k + 1].help)
	    glk_printf(" (#%s)", meta_words[k + 1].name);
	glk_printf("\n");
    }
}

/* Read a line of input. A line that starts with '*' is one of the old
 * diagnostics, which are answered and another line read: *F lists the
 * flags and *O the object positions. */
static void read_line(char *buf, int cap)
{
    int n;

    myreadline(buf, cap);
    while (buf[0] == '*')
    {
	if (buf[1] == 'F')
	    for (n = 0; n < NFLAGS - 1; n++)
		glk_printf(" F%3.3d:%3.3d ", n, flags[n]);
	if (buf[1] == 'O')
	    for (n = 0; n < NOBJPOS; n++)
		glk_printf(" O%3.3d:%3.3d ", n, objpos[n]);
	myreadline(buf, cap);
    }
}

/* Discard the entire undo history. Called when a genuinely new game begins (a
 * first launch, a "play again" after the end, or a game-driven RESTART) so
 * that undo never reaches back into a previous life. The undo-after-death
 * resume path deliberately does *not* call this. */
void undo_reset(void)
{
    undo_next = 0;
    undo_count = 0;
    just_undid = 0;
}

/* input_count when the process table last kept the position for the next
 * part (see savegame). */
static unsigned long kept_at;

/* Set when the response table has kept the position for the next part:
 * the part ends when the game next waits for a command (see savegame). */
static int end_at_prompt;

/* Set once the player has typed LOAD in this part (see loadgame). */
static int player_loaded;

/* Handle the prompt shown after the game ends (death or victory), once the
 * game's own "would you like to play again?" message has been printed. Reads
 * a line and recognises three answers:
 *   - "#undo" / "undo": roll back to the move before the game ended and resume
 *     the same game (returns END_UNDO; the caller re-enters playgame without
 *     re-initialising). No snapshot was taken for the fatal move, so the top
 *     of the stack already holds the pre-fatal-move state: restore it in place.
 *   - yes: start a new game            (returns END_AGAIN)
 *   - no:  stop playing                (returns END_QUIT)
 * The game's *F / *O diagnostics work here too. */
int end_game_prompt(void)
{
    char line[255];

    while (1)
    {
	read_line(line, 254);

	if (meta_command(line, 1) == META_UNDO)
	{
	    if (!undo_count)
	    {
		glk_printf("There is nothing to undo.\n");
		continue;
	    }
	    apply_undo(undo_newest());
	    just_undid = 1;		/* keep this snapshot for next turn */
	    glk_printf("Move undone.\n");
	    return END_UNDO;
	}

	{
	    char *p = line;
	    while (*p == ' ' || *p == '\t') p++;
	    if (*p == 'y' || *p == 'Y') return END_AGAIN;
	    if (*p == 'n' || *p == 'N') return END_QUIT;
	}
		/* Anything else: ask again. */
    }
}

void initgame(void)
{
    uchar  n;
    ushort obase;

    alsosee = 1;	/* Options possibly set by later games */
    font_restart();
    charset_detect();
    cpc_inks_reset();
    fileid  = 255;
    maxcar1 = maxcar;

    obase = postab; /* Object initial positions table */
    for (n = 0; n < 36; n++) flags[n] = 0;

    if (runner.clock)
    {
	/* As the runner starts it, then sets flags 26 and 27 to 1. */
	flags[26] = 1;
	flags[27] = 1;
	flags[28] = runner.clock == ZX_CLOCK_BAJKE ? runner.clock_hour : 60;
	flags[29] = runner.clock == ZX_CLOCK_BAJKE ? runner.clock_day : 60;
	clock_frames = runner.clock_frames;
	clock_last = time(NULL);
    }

    /* Only the game's own objects count as carried: the table ends with
     * 0xFF, and what the copy reads past that is not objects (The Sea
     * Phantom has a stray 0xFE there at 225). */
    kept_at = (unsigned long)-1;
    end_at_prompt = 0;
    player_loaded = 0;
    NUMCAR = 0;
    for (n = 0; n < NOBJPOS; n++)
    {
	objpos[n] = zmem(obase + n);
	if (n < nobj && objpos[n] == LOC_CARRIED) NUMCAR++;
    }
}


/* The part of the state that a saved position keeps, as the original
 * runtime saves it: the flags, then the first SAVE_OBJS object positions.
 * RAMSAVE keeps the same. */
void pack_state(uchar *buf)
{
    memcpy(buf, flags, NFLAGS);
    memcpy(buf + NFLAGS, objpos, SAVE_OBJS);
    font_pack_state(buf);
}

void unpack_state(const uchar *buf)
{
    memcpy(flags, buf, NFLAGS);
    memcpy(objpos, buf + NFLAGS, SAVE_OBJS);
    font_unpack_state(buf);
}

/* A save file is the original runtime's, a Spectrum tape block:

DW 0102h	;Length / magic no.
DB 0FFh		;Block type ("fileid") - usually 0FFh, but can be changed in
		;later games by PAUSE, subfunction 22.
DS 31		;Flags 0-30
DW xx		;Flags 31-32 = no. of turns
DB xx		;Flag  33    = verb
DB xx		;Flag  34    = noun
DW xx		;Flags 35-36 = location (flag 36 is always 0)
DS 0DBh		;Object locations table, terminated with 0FFh.
DB xsum		;XOR of all bytes except the 0102h.
*/
#define SAVE_FILE_LEN (3 + STATE_LEN + 1)

/* A C64 runtime saves the same state as a program file of its own shape:

DW addr		;Where the flags are in memory: the file's load address
DS 37		;Flags 0-36, as above
DS 256		;Object locations
DW sum		;The 293 bytes before it, added up

The runtime loads it over its flags wherever the file says it is from, and
takes it if it ends where its own would and the sum is right (Blizzard
Pass: SAVE at 0x941F, LOAD at 0x94AD, flags at 0x8930). UnQuill reads such
a file in any C64 game, and writes one instead of the Spectrum's when
c64_saves is set: the -c option, or UNQUILL_C64_SAVES in the environment.
Nothing follows the sum, so the file doesn't say which game saved it. */
#define C64_SAVE_OBJS 256
#define C64_SAVE_LEN (2 + NFLAGS + C64_SAVE_OBJS + 2)

int c64_saves = 0;

/* Where the runtime in memory keeps its flags, from its SAVE: LDA #lo;
 * STA FB; LDA #hi; STA FC; LDX #; LDY #; LDA #FB; JSR FFD8. Blizzard
 * Pass's, if the runtime isn't in memory: a C64 loads the file where the
 * game says, whatever address it has. *found says which. */
ushort c64_save_addr(int *found)
{
    static const short save[] = {
	0xA9, ANY, 0x85, 0xFB,		/* LDA #lo; STA $FB */
	0xA9, ANY, 0x85, 0xFC,		/* LDA #hi; STA $FC */
	0xA2, ANY, 0xA0, ANY,		/* LDX #; LDY # (the end) */
	0xA9, 0xFB, 0x20, 0xD8, 0xFF };	/* LDA #$FB; JSR SAVE */
    const uchar *m = zxmemory;
    long i;

    for (i = 0; i + 17 <= 0x10000; i++)
	if (code_at(m, 0x10000, (size_t)i, save, PAT_LEN(save))
	    && (m[i + 9] | m[i + 11] << 8) - (m[i + 1] | m[i + 5] << 8)
	       == C64_SAVE_LEN - 2)
	{
	    if (found) *found = 1;
	    return (ushort)(m[i + 1] | m[i + 5] << 8);
	}
    if (found) *found = 0;
    return 0x8930;
}

static unsigned c64_save_sum(const uchar *buf)
{
    unsigned sum = 0;
    int n;

    for (n = 2; n < C64_SAVE_LEN - 2; n++)
	sum += buf[n];
    return sum & 0xFFFF;
}

/* The position as a C64 save file, C64_SAVE_LEN bytes. */
static void c64_save_pack(uchar *buf)
{
    ushort addr = c64_save_addr(NULL);
    unsigned sum;

    memset(buf, 0, C64_SAVE_LEN);
    buf[0] = (uchar)addr;
    buf[1] = (uchar)(addr >> 8);
    memcpy(buf + 2, flags, NFLAGS + NOBJPOS);
    sum = c64_save_sum(buf);
    buf[C64_SAVE_LEN - 2] = (uchar)sum;
    buf[C64_SAVE_LEN - 1] = (uchar)(sum >> 8);
}

static int c64_save_fits(const uchar *buf)
{
    return c64_save_sum(buf)
	   == (unsigned)(buf[C64_SAVE_LEN - 2] | buf[C64_SAVE_LEN - 1] << 8);
}

static void c64_save_unpack(const uchar *buf)
{
    memcpy(flags, buf + 2, NFLAGS + NOBJPOS);
}

/* Set while the process table runs: a SAVE or LOAD there is the game's own,
 * and the only ones that hand the position from one part of a game to the
 * next (see parts.c). */
static int in_process_table;

int savegame(void)
{
    uchar buf[SAVE_FILE_LEN];
    uchar xor = 0;
    frefid_t fref;
    strid_t str;
    int n;

    opch32('\n');
    buf[0] = 2;
    buf[1] = 1;
    buf[2] = fileid;
    pack_state(buf + 3);
    for (n = 2; n < SAVE_FILE_LEN - 1; n++)
	xor ^= buf[n];
    buf[SAVE_FILE_LEN - 1] = xor;

    /* The game's own SAVE: from the process table, or from the response
     * table for a way out (The Boggit's part 3, going west from the forest
     * road, saves for part 1). */
    if ((in_process_table || VERB < 20) && part_save(buf, SAVE_FILE_LEN))
    {
	/* Some parts never END: the process table saves again and again
	 * (Operation Berlin part 1), and on tape the player reset the
	 * machine and loaded the next part. After a way out the turn goes
	 * on, for the process table to say what to load next (Slack
	 * Bladder's "NOW! LOAD PART TWO"), and the part ends before the
	 * next command: The Boggit goes on as if nothing had happened. */
	if (kept_at == input_count)
	    return 1;
	kept_at = input_count;
	screen_flush();
	glk_put_string("[The position is kept for the next part.]\n");
	if (!in_process_table)
	    end_at_prompt = 1;
	return 0;
    }
    fref = glk_fileref_create_by_prompt(fileusage_SavedGame | fileusage_BinaryMode,
					filemode_Write, 0);
    if (!fref)
	return 0;
    str = glk_stream_open_file(fref, filemode_Write, 0);
    glk_fileref_destroy(fref);
    if (!str)
    {
	glk_put_string("Could not create the save file.\n");
	return 0;
    }
    if (c64_saves && arch == ARCH_C64)
    {
	uchar c64[C64_SAVE_LEN];

	c64_save_pack(c64);
	glk_put_buffer_stream(str, (char *)c64, C64_SAVE_LEN);
    }
    else
    {
	glk_put_buffer_stream(str, (char *)buf, SAVE_FILE_LEN);
	save_origin_write(str);
    }
    glk_stream_close(str, NULL);
    return 0;
}

/* Whether a save file's bytes are one this game can load. */
static int save_file_fits(const uchar *buf)
{
    uchar xor = 0;
    int n;

    for (n = 2; n < SAVE_FILE_LEN - 1; n++)
	xor ^= buf[n];
    return xor == buf[SAVE_FILE_LEN - 1] && buf[0] == 2 && buf[1] == 1
	   && buf[2] == fileid;
}

/* Load the position an earlier part of the game kept (see parts.c). */
static int load_part(void)
{
    uchar buf[SAVE_FILE_LEN];
    char from[256];

    if (!part_load(buf, SAVE_FILE_LEN, from, sizeof from) || !save_file_fits(buf))
	return 0;
    unpack_state(buf + 3);
    screen_flush();
    glk_put_string("[The position saved at the end of ");
    glk_put_string(from);
    glk_put_string(" is loaded.]\n");
    return 1;
}

void loadgame(void)
{
    uchar buf[C64_SAVE_LEN + 1];
    char from[256];
    frefid_t fref;
    strid_t str;
    glui32 got;
    int origin;
	/* input_count when the player last cancelled the file dialog. */
    static unsigned long cancelled_at = (unsigned long)-1;

    opch32('\n');
	/* A later part of a multi-part game, such as Very Big Cave Adventure
	 * part 2, starts by asking for the position saved at the end of the
	 * previous part, and asks again for as long as none is loaded. If the
	 * player cancelled the dialog and the game asks again before they have
	 * typed a command or answered a question, cancelling was the only way
	 * they had to say they want out: end the game rather than open the dialog
	 * for ever. A key the game asked for in between, as Robin of Sherlock
	 * part 2 does, does not count (see input_count). */
	/* Before the first turn (and after a restart), the game's own LOAD
	 * takes the position another part kept, if there is one; and so does
	 * the player's first LOAD, whenever it comes, for the parts that say
	 * to type LOAD when coming back from a later one (The Boggit, Slack
	 * Bladder); on the CPC a title key press can reach the parser as a
	 * turn first. */
    if (((in_process_table && TURNLO == 0 && TURNHI == 0)
	 || (!in_process_table && !player_loaded++))
	&& load_part())
	return;
    if (cancelled_at == input_count)
    {
	glk_put_string("No saved position was loaded, and the game cannot "
		       "go on without one.\n");
	glk_exit();
    }
    fref = glk_fileref_create_by_prompt(fileusage_SavedGame | fileusage_BinaryMode,
					filemode_Read, 0);
    if (!fref)
    {
	cancelled_at = input_count;
	return;
    }
    str = glk_stream_open_file(fref, filemode_Read, 0);
    glk_fileref_destroy(fref);
    if (!str)
    {
	glk_put_string("Could not open the save file.\n");
	return;
    }
    got = glk_get_buffer_stream(str, (char *)buf, SAVE_FILE_LEN);
    if (got == SAVE_FILE_LEN && arch == ARCH_C64 && !save_file_fits(buf))
    {
	/* A C64 runtime's file, if it is that long and no longer. */
	got += glk_get_buffer_stream(str, (char *)buf + SAVE_FILE_LEN,
				     C64_SAVE_LEN + 1 - SAVE_FILE_LEN);
	glk_stream_close(str, NULL);
	if (got == C64_SAVE_LEN && c64_save_fits(buf))
	{
	    c64_save_unpack(buf);
	    return;
	}
	glk_put_string("That is not a suitable save file\nPress RETURN...");
	getch();
	return;
    }
    origin = got == SAVE_FILE_LEN ? save_origin_read(str, from, sizeof from)
				  : SAVED_UNKNOWN;
    glk_stream_close(str, NULL);
    if (got < SAVE_FILE_LEN)
    {
	glk_put_string("Read error on the save file.\n");
	return;
    }
    if (!save_file_fits(buf))
    {
	glk_put_string("That is not a suitable save file\nPress RETURN...");
	getch();
	return;
    }
    unpack_state(buf + 3);
	/* The runner loads a position saved in any game; say whose it was. */
    if (origin == SAVED_ELSEWHERE)
    {
	glk_put_string("[This position was saved in ");
	glk_put_string(from);
	glk_put_string(".]\n");
    }
}


char present(uchar obj)
{
    return is_carried_or_worn(obj) || objpos[obj] == CURLOC;
}



/* Object 0 is the light source: with flag 0 set the player is in the dark
 * unless it is here. */
static int is_dark(void)
{
    return flags[0] && !present(0);
}

/* Draw the location's picture and print its description and the objects
 * there, as the Spectrum prints them. status_begin()/status_end() capture
 * the text in between and lay it out. Only done for a genuine re-describe
 * (movement, a DESC action, an undo or restore): draw_location_graphic
 * redraws the whole picture and replays its reveal. */
static void describe_location(void)
{
    if (wedge_note())	/* Time Thief's, as DESC does it */
	return;
    if (!is_dark())
	draw_location_graphic(CURLOC);

    status_begin();
    if (is_dark())
    {
	sysmess(0);
	opch32('\n');
    }
    else
    {
	if (!wedge_room())
	{
	    oneitem(loctab, CURLOC);
	    opch32('\n');
	}
	if (!wedge_loaded())	/* the wedge's come after the process table */
	    listat(CURLOC);
	put_ch('\n');
    }
    status_end();
}

/* The countdown flags. 2-4 count the descriptions (3 those made in the
 * dark, 4 those made in the dark without the light source), and 5-10 the
 * turns (9 in the dark, 10 in the dark without the light source). The
 * turn counters go down after the process table runs, which Bugsy needs. */
static void tick_flags_on_describe(void)
{
    if (flags[2]) flags[2]--;
    if (flags[0] && flags[3]) flags[3]--;
    if (is_dark() && flags[4]) flags[4]--;
}

static void tick_flags_each_turn(void)
{
    int n;

    for (n = 5; n <= 8; n++)
	if (flags[n]) flags[n]--;
    if (flags[0] && flags[9]) flags[9]--;
    if (is_dark() && flags[10]) flags[10]--;
}

/* The countdown clock's frames, as its interrupt counts them. */
static void countdown_frames(long frames)
{
    while (frames-- > 0)
    {
	if (--clock_frames) continue;
	clock_frames = 50;
	if (--flags[27]) continue;
	flags[27] = 60;
	if (--flags[28]) continue;
	flags[28] = 60;
	flags[29]--;
    }
}

/* The countdown runner stops its interrupts while the tape runs, then moves
 * the clock on by a set number of frames: 1500 after SAVE (0x663A), 170
 * after LOAD (0x65A0). The time the file dialog took does not count. */
void clock_after_tape(long frames)
{
    if (runner.clock != ZX_CLOCK_COUNTDOWN)
	return;
    clock_last = time(NULL);
    countdown_frames(frames);
}

/* Move the runner's clock on (see runner.clock) by the real seconds the
 * player took over a command, or by 10 in testing. Bajke's runner counts a
 * game minute for each; at the end of day 30 it resets the machine, and
 * here the game starts again. The countdown runner counts 50 frames a
 * second. */
static void clock_tick(void)
{
    time_t now = time(NULL);
    long secs = gli_determinism ? 10 : (long)(now - clock_last);

    clock_last = now;
    if (runner.clock == ZX_CLOCK_COUNTDOWN)
    {
	if (secs > 0)
	    countdown_frames(secs * 50);
	return;
    }
    while (secs-- > 0)
    {
	if (++flags[27] < 60) continue;
	flags[27] = 0;
	if (++flags[28] <= 23) continue;
	flags[28] = 0;
	if (++flags[29] == 31)
	{
	    estop = 1;
	    return;
	}
    }
}

/* Print one of the four prompts at random, and read the player's line. */
static void read_command(char *buf, int cap)
{
    /* The CPC's prompts start with a row of spaces, to move the cursor down
     * a row from a message left mid-row (Lords of Magic's "Don't understand
     * that"); a message starts at column 0 here, so it is ended now. */
    if (arch == ARCH_CPC && xpos)
	opch32('\n');
    sysmess((erkyrath_random() & 3) + 2);
    opch32('\n');
    /* An early runner's cursor: an inverse space in Sub Sunk, "_" in
     * Bajke. The input line has its own. */
    if (dbver == 0 && sysmess_has_letters(28)) sysmess(28);
    read_line(buf, cap);
    if (runner.clock)
	clock_tick();
}

/* What the play loop does with a line after handle_meta(). */
enum { LINE_PARSE, LINE_AGAIN, LINE_LEAVE };

/* Act on an interpreter meta-command. None of these count as a turn.
 * #undo/#restore/#save redescribe the location like the game's own verbs;
 * the destructive #restart/#quit confirm first. */
static int handle_meta(const char *line, uchar *desc)
{
    switch (meta_command(line, 0))
    {
    case META_UNDO:
	if (restore_undo()) *desc = 1;
	return LINE_AGAIN;
    case META_TRANSCRIPT:
	script_toggle();
	return LINE_AGAIN;
    case META_RESTORE:	/* synonym for the LOAD verb */
	loadgame();
	*desc = 1;
	return LINE_AGAIN;
    case META_SAVE:		/* synonym for the SAVE verb */
	savegame();
	*desc = 1;
	return LINE_AGAIN;
    case META_HELP:
	print_meta_help();
	return LINE_AGAIN;
    case META_RESTART:
	glk_printf("\nRestart from the beginning? ");
	if (yesno() != 'Y') return LINE_AGAIN;
	estop = 1;	/* glk_main restarts the game */
	return LINE_LEAVE;
    case META_PART:
	if (tape_parts < 2)
	    glk_printf("\nThere is only one part here.\n");
	else if (meta_number < 1 || meta_number > tape_parts)
	    glk_printf("\nThis is part %d of %d.\n", tape_part, tape_parts);
	else
	{
	    glk_printf("\nStart part %d? ", meta_number);
	    if (yesno() != 'Y') return LINE_AGAIN;
	    part_wanted = meta_number;
	    return LINE_LEAVE;
	}
	return LINE_AGAIN;
    case META_QUIT:
	glk_printf("\nStop playing this game? ");
	if (yesno() != 'Y') return LINE_AGAIN;
	return LINE_LEAVE;	/* -> "play again?" prompt */
    default:
	return LINE_PARSE;
    }
}

/* Move the player if this location has a connection for verb. Any word can
 * be a direction: Quill does not insist that it is below 20. */
static int try_move(uchar verb)
{
    ushort conn = zword(2 * CURLOC + conntab);

    for (; zmem(conn) != 0xFF; conn += 2)
	if (zmem(conn) == verb)
	{
	    CURLOC = zmem(conn + 1);
	    return 1;
	}
    return 0;
}

void playgame(void)
{
    uchar desc = 1, verb, noun, r;
    char line[255], *p;

	/* The undo stack is *not* cleared here. playgame() is re-entered to
	 * resume the same game after an undo-after-death (see end_game_prompt),
	 * and that path must keep its history. A genuinely new game clears it via
	 * undo_reset() in the caller's play loop. */

    for (;;)
    {
	if (desc)
	{
	    describe_location();
	    tick_flags_on_describe();
	    desc = 0;
	}

	in_process_table = 1;
	r = doproc(proctab, 1, 0xFF, 0xFF);	/* The Process Table */
	in_process_table = 0;
	if (r == 2)		/* DESC */
	{
	    desc = 1;
	    continue;
	}
	if (r == 3)		/* END */
	    return;
	if (end_at_prompt)	/* the response table kept the position */
	{
	    end_at_prompt = 0;
	    return;
	}
	wedge_objects();

	tick_flags_each_turn();

		/* Snapshot the state shown to the player so that a later "#undo"
		 * can roll this move back. */
	save_undo();

	read_command(line, 254);
	switch (handle_meta(line, &desc))
	{
	case LINE_AGAIN:
	    continue;
	case LINE_LEAVE:
	    return;
	}

	TURNLO++;
	if (TURNLO == 0) TURNHI++;

	p = line;
	verb = matchword(&p);
	if (verb == 0xFF)
	{
	    sysmess(6);	/* Unknown verb */
	    opch32('\n');
	    continue;
	}
	VERB = verb;
	noun = matchword(&p);
	NOUN = noun;	/* 0xFF if there was none */
	if (runner.extra_nouns)	/* The Big Sleaze, Wolfman */
	{
	    flags[25] = matchword(&p);
	    flags[26] = matchword(&p);
	}

		/* v0.7.5: the response table runs after the attempt to move. */
	if (try_move(verb))
	{
	    desc = 1;
	    continue;
	}
	r = doproc(resptab, 0, verb, noun);	/* The Response Table */
	if (r == 2)		/* DESC */
	    desc = 1;
	else if (r == 3)	/* END */
	    return;
	else if (r == 0)	/* "I can't do that/go that way" */
	{
	    sysmess(verb < 20 ? 7 : 8);
	    opch32('\n');
	}
    }
}


/* Whether the vocabulary entry at addr spells word, four characters padded
 * with spaces. Vocabulary is stored complemented. */
static int vocab_word_is(ushort addr, const char *word)
{
    int i;

    for (i = 0; i < 4; i++)
	if (((0xFF - zmem(addr + i)) & 0x7F) != (uchar)word[i])
	    return 0;
    return 1;
}

static int ends_word(char c)
{
    return c == '\0' || c == ' ' || c == '\n' || c == '\r';
}

/* Match a word of player input with the vocabulary table: the first word
 * from *wordbeg on that is in it, by its first four letters. Returns its
 * number and leaves *wordbeg after it, or 0xFF at the end of the line. As
 * Quill does, a run of spaces (or nothing at all) is looked up as a word of
 * four spaces. */
static uchar matchword(char **wordbeg)
{
    char *p = *wordbeg;
    char word[4];
    ushort entry;
    int i;

    for (;;)
    {
	/* (v0.4.1) The letters in the case of the vocabulary: Diamond's is in
	 * lower case, the KOI-7 letters for Cyrillic. */
	for (i = 0; i < 4; i++)
	    word[i] = ends_word(*p) ? ' '
		    : vocab_lower ? (char)tolower((uchar)*p++)
		    : (char)toupper((uchar)*p++);
	while (!ends_word(*p))
	    p++;
	for (entry = vocab; zmem(entry); entry += 5)
	    if (vocab_word_is(entry, word))
	    {
		*wordbeg = p;
		return zmem(entry + 4);
	    }
	if (*p != ' ')
	{
	    *wordbeg = p;
	    return 0xFF;
	}
	while (*p == ' ')
	    p++;
    }
}


void listat(uchar locno)
{
/* List items at location n */

    uchar any = 0, n;

    for (n=0; n<nobj; n++)
	if (objpos[n] == locno)
	{
	    if (any==0)
	    {
		any = 1;
		if (locno < LOC_WORN)	/* a location, not the player */
		{
		    sysmess(alsosee);
		    put_line_break();
		}
	    }
	    put_str("    ");
	    oneitem(objtab,n);
	    put_line_break();
	}
}



/* Does a table entry's word match the word typed? 0xFF in the entry (_)
 * matches any word, or none. 0xFF typed (no word) matches only that: a game
 * may give a real word the number 254 (Earthshock's COLLAR), so "no noun"
 * can't be stood in for by 254. */
static uchar word_match(uchar typed, uchar entry)
{
    return (uchar)(entry == 0xFF || entry == typed);
}




/* Run a table: every entry if `all` (the process table), else those whose
 * words match. */
static uchar doproc(ushort table, int all, uchar verb, uchar noun)
{
    ushort ccond;
    uchar done = 0; /* Done returns: 0 for fell off end of table
                                        1 for DONE
                                        2 for DESC
                                        3 for END (end game) */
    uchar t, tverb, tnoun, td1 = 0;

    while ((zmem(table)) && !done)
    {
	tverb = zmem(table++);
	tnoun = zmem(table++);
	ccond = zword(table++);
	table++;

	if (all || (word_match(verb, tverb) && word_match(noun, tnoun)))
	{
	    t = condtrue(ccond);
	    ccond = cond_end(ccond);	/* the actions follow the conditions */
	    if (t)
	    {
		done = runact(ccond,noun);
				/* Returned nonzero if should not scan */
		td1 = 1;  /* Something was run */
	    }
	}
    }
    if ((done==0) && (td1)) done=1;
    return(done);
}



uchar autobj(uchar noun)  /* Find object number for AUTOx actions */
{
    uchar n;

    if (dbver == 0) return 0xFF;
    if (noun == 0xFF) return 0xFF;	/* no noun */
    for (n = 0; n < nobj; n++) if (noun == zmem(objmap + n)) return n;
    return 0xFF;
}
