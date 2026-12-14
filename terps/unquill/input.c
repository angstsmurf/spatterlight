/* input.c: pauses, key presses and command lines.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include "unquill.h"
#include "charset.h"
#include "colours.h"
#include "input.h"
#include "output.h"
#include "picture.h"
#include "screen.h"
#include "settings.h"

/* Counts the player's commands and yes/no answers, so loadgame() can tell
 * whether the player chose to do anything between two LOAD requests. A key
 * pressed only because the game asked for one to go on is not counted: Robin
 * of Sherlock part 2 asks for a key before each LOAD, and that key is no way
 * to say the player wants out. Only this file adds to it, in player_chose(). */
unsigned long input_count = 0;

/* Set once the player has pressed a key during a pause, to skip the rest of a
 * pause sequence (such as a long scripted intro) up to the next command
 * prompt. Reset by myreadline() at the start of each turn. */
static int skip_pauses = 0;

static void player_chose(void)
{
    input_count++;
}

/* Wait for the key or line requested, keeping the pictures laid out and
 * flashing meanwhile. With timer_ends, a timer event ends the wait too, for
 * the caller to pass on itself. */
static void wait_for_input(event_t *ev, int timer_ends)
{
    op_flush();
    screen_flush();
    while (1)
    {
	glk_select(ev);
	switch (ev->type)
	{
	case evtype_Arrange:
	case evtype_Redraw:
	    pic_relayout();
	    break;
	case evtype_Timer:
	    if (timer_ends)
		return;
	    pic_flash_advance(pic_flash_interval());
	    break;
	case evtype_CharInput:
	case evtype_LineInput:
	    return;
	}
    }
}

/* BEEP: a note of `pitch` (as the Spectrum's BEEP takes it) lasting
 * `duration` centiseconds. In Spatterlight the Spectrum's tone is played,
 * the sound system queueing each note to start when the previous one ends,
 * so the interpreter does not have to block to keep a tune's rhythm.
 * Elsewhere the terminal bell, which has one pitch, rings, and the note's
 * length is waited out so that a tune keeps its rhythm: the old code
 * rounded every note up to a whole second, and the 15-note intro tune in
 * Bored of the Rings dragged on for 15 s instead of about 2.4. */
void beep(uchar pitch, uchar duration)
{
#ifdef SPATTERLIGHT
    screen_flush();
    win_beep_spectrum(pitch, duration);
#else
    (void)pitch;
    fputc(7, stderr);
    fflush(stderr);
    do_pause((glui32)duration * 10);
#endif
}

/* Pause for the given number of milliseconds, yielding to the Glk event loop
 * so the display keeps updating, instead of busy-waiting on the system clock.
 * Like the Delay() helper used by the Scott and Taylor interpreters it honours
 * the user's "delays" preference and libraries without timer support (such as
 * the stdio CLI harness) return at once; in addition a keypress cuts the pause
 * short and skips any remaining pauses until the next command is entered. */
void do_pause(glui32 millisecs)
{
    event_t ev;

    if (millisecs == 0 || skip_pauses)
	return;
    if (!setting_delays() || !glk_gestalt(gestalt_Timer, 0))
	return;

    /* The pause borrows the timer from a flashing picture, so it waits in
     * steps no longer than the flash interval and passes each one on. */
    glk_request_char_event(mainwin);
    while (millisecs > 0)
    {
	glui32 flash = pic_flash_interval();
	glui32 step = (flash && flash < millisecs) ? flash : millisecs;
	glk_request_timer_events(step);
	wait_for_input(&ev, 1);
	if (ev.type == evtype_CharInput)
	    break;
	pic_flash_advance(step);
	millisecs -= step;
    }
    glk_request_timer_events(pic_flash_interval());
    if (ev.type == evtype_CharInput)
    {
	skip_pauses = 1;	/* skip the rest of this pause sequence */
    }
    else
	glk_cancel_char_event(mainwin);
}

int getch(void)
{
    event_t ev;

    glk_request_char_event(mainwin);
    wait_for_input(&ev, 0);
    return ev.val1;
}

/* A yes or no, as 'Y' or 'N'; any other key asks again. */
char yesno(void)
{
    int key;
    char n;

    /* The question and the answer go round opch32(), so its column and
     * spacing are set here as if they had not. */
    colour_plain();
    if (xpos)
	out_char(' ');
    while (1)
    {
	out_string("[yn] ");
	key = getch();
	/* Return and the other special keys have codes above 255, which
	 * cut down to a char are letters: they are not echoed */
	n = key >= 0 && key < 256 ? (char)key : 0;
	if (n)
	    glk_put_char_uni((uchar)n);	/* as typed */
	out_char('\n');
	op_at_line_start();
	if (n == 'Y' || n == 'y' || n == 'N' || n == 'n')
	{
	    player_chose();	/* an answer, not just a key to go on */
	    return (n == 'Y' || n == 'y') ? 'Y' : 'N';
	}
    }
}

void myreadline(char *buf, int cap)
{
    event_t ev;

    skip_pauses = 0;	/* a new turn re-enables scripted pauses */

    colour_plain();	/* what is typed is in the plain colours */
    if (xpos == 0)
	out_string("> ");

    if (glk_gestalt(gestalt_Unicode, 0))
    {
	/* Typed characters become the bytes the game's text writes them as
	 * (uni_char), so Cyrillic can be typed to a KOI-7 game. */
	glui32 ubuf[256];
	glui32 i, n = cap < 256 ? (glui32)cap : 256;

	glk_request_line_event_uni(mainwin, ubuf, n, 0);
	wait_for_input(&ev, 0);
	for (i = 0; i < ev.val1; i++)
	    buf[i] = (char)uni_char(ubuf[i]);
    }
    else
    {
	glk_request_line_event(mainwin, buf, cap, 0);
	wait_for_input(&ev, 0);
    }
    player_chose();

    /* The line is not null-terminated: val1 is its length. */
    buf[ev.val1] = '\0';
}
