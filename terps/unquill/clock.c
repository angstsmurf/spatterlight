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

/* The clock some early runners keep in flags 27-29 (see runner.clock,
 * which runner.c finds): Bajke's date and time, which a real second moves
 * on a game minute, and Kontrabant 2's countdown, which its interrupt
 * counts down 50 frames a second. */

#include <time.h>

#include "unquill.h"
#include "output.h"
#include "play.h"
#include "runner.h"
#include "screen.h"
#include "settings.h"

static time_t clock_last;		/* when clock_tick() last ran */
static uchar clock_frames;		/* the countdown clock's frame counter */

/* Start the clock as the runner does: flags 26 and 27 are set to 1, and
 * flags 28 and 29 and the frame counter to what the runner starts them at. */
void clock_start(void)
{
    if (!runner.clock)
	return;
    flags[26] = 1;
    flags[27] = 1;
    flags[28] = runner.clock == ZX_CLOCK_BAJKE ? runner.clock_hour : 60;
    flags[29] = runner.clock == ZX_CLOCK_BAJKE ? runner.clock_day : 60;
    clock_frames = runner.clock_frames;
    clock_last = time(NULL);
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

/* Move the runner's clock on by the real seconds the player took over a
 * command, or by 10 in testing. Bajke's runner counts a game minute for
 * each; at the end of day 30 it resets the machine, and here the game
 * starts again. The countdown runner counts 50 frames a second. */
void clock_tick(void)
{
    time_t now = time(NULL);
    long secs = setting_determinism() ? 10 : (long)(now - clock_last);

    if (!runner.clock)
	return;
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

/* Bajke's runner (0x642F) prints a status line in TURNS: its colours and
 * an AT 0,1 (message 16), the date from the clock, message 17 (".6 u ",
 * the 19th of June at), "hours:minutes", and messages 18-20 with the turns
 * and flag 30 between: "19.6 u 12:01,naredba 5; 0%." */
void clock_status(void)
{
    sysmess(16);
    dec32(flags[29]);
    sysmess(17);
    dec32(flags[28]);
    opch32(':');
    if (flags[27] < 10) opch32('0');
    dec32(flags[27]);
    sysmess(18);
    dec32(turns());
    sysmess(19);
    dec32(SCORE);
    sysmess(20);
}

/* The countdown runner's TURNS (0x65FA in Eurorun, 0x65D6 in Kontrabant 2)
 * is one sentence: the time used, each of flags 29-27 taken from 60 and
 * followed by a colon, the last of which a backspace gives to the space
 * that starts the next message; then the turns and flag 30. "Za 0:0:50
 * upisao si 5 poteza, i zaradio 0 %." */
void clock_turns(void)
{
    sysmess(SYS_COUNTDOWN_TIME);
    dec32((uchar)(60 - flags[29]));
    opch32(':');
    dec32((uchar)(60 - flags[28]));
    opch32(':');
    dec32((uchar)(60 - flags[27]));
    sysmess(SYS_COUNTDOWN_TURNS);
    dec32(turns());
    sysmess(SYS_COUNTDOWN_SCORE);
    dec32(SCORE);
    sysmess(SYS_COUNTDOWN_END);
    opch32('\n');
}
