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

/* SAVE and LOAD: the save files of the original runtimes, the Spectrum's
 * and the C64's, and the position one part of a game keeps for the next
 * (parts.c keeps the file). */

#include <string.h>

#include "unquill.h"
#include "codescan.h"
#include "font.h"
#include "input.h"
#include "output.h"
#include "parts.h"
#include "savefile.h"
#include "screen.h"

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
    memcpy(buf + 2, flags, NFLAGS + C64_SAVE_OBJS);
    sum = c64_save_sum(buf);
    buf[C64_SAVE_LEN - 2] = (uchar)sum;
    buf[C64_SAVE_LEN - 1] = (uchar)(sum >> 8);
}

static int c64_save_fits(const uchar *buf)
{
    return c64_save_sum(buf)
	   == le16(buf + C64_SAVE_LEN - 2);
}

static void c64_save_unpack(const uchar *buf)
{
    memcpy(flags, buf + 2, NFLAGS + C64_SAVE_OBJS);
}

/* Set while the process table runs: a SAVE or LOAD there is the game's own,
 * and the only ones that hand the position from one part of a game to the
 * next (see parts.c). */
int in_process_table;

/* input_count when the process table last kept the position for the next
 * part (see savegame). */
static unsigned long kept_at;

/* Set when the response table has kept the position for the next part:
 * the part ends when the game next waits for a command (see savegame). */
static int end_at_prompt;

/* Set once the player has typed LOAD in this part (see loadgame). */
static int player_loaded;

/* A new game: nothing kept, nothing loaded. */
void save_parts_reset(void)
{
    kept_at = (unsigned long)-1;
    end_at_prompt = 0;
    player_loaded = 0;
}

/* Whether the response table has kept the position for the next part, so
 * that this part ends now, at the prompt. Asking clears it. */
int save_part_over(void)
{
    int over = end_at_prompt;

    end_at_prompt = 0;
    return over;
}

/* A save file's check byte, its last: the XOR of the bytes from the
 * identity byte on. */
static uchar save_sum(const uchar *buf)
{
    uchar xor = 0;
    int n;

    for (n = 2; n < SAVE_FILE_LEN - 1; n++)
	xor ^= buf[n];
    return xor;
}

int savegame(void)
{
    uchar buf[SAVE_FILE_LEN];
    frefid_t fref;
    strid_t str;

    opch32('\n');
    buf[0] = 2;
    buf[1] = 1;
    buf[2] = fileid;
    pack_state(buf + 3);
    buf[SAVE_FILE_LEN - 1] = save_sum(buf);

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
    return save_sum(buf) == buf[SAVE_FILE_LEN - 1] && buf[0] == 2
	   && buf[1] == 1 && buf[2] == fileid;
}

/* The runner's answer to a file it cannot load. */
static void not_suitable(void)
{
    glk_put_string("That is not a suitable save file\nPress RETURN...");
    getch();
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
	quit_game();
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
	not_suitable();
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
	not_suitable();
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
