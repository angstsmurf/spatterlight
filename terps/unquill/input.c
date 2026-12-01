/* input.c: pauses, key presses and command lines.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include "unquill.h"
#include <time.h>

/* Counts the player's commands and yes/no answers, so loadgame() can tell
 * whether the player chose to do anything between two LOAD requests. A key
 * pressed only because the game asked for one to go on is not counted: Robin
 * of Sherlock part 2 asks for a key before each LOAD, and that key is no way
 * to say the player wants out. */
unsigned long input_count = 0;

/* Set once the player has pressed a key during a pause, to skip the rest of a
 * pause sequence (such as a long scripted intro) up to the next command
 * prompt. Reset by myreadline() at the start of each turn. */
static int skip_pauses = 0;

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
#ifdef SPATTERLIGHT
    if (!gli_sa_delays)
	return;
#endif
    if (!glk_gestalt(gestalt_Timer, 0))
	return;

    /* The pause borrows the timer from a flashing picture, so it waits in
     * steps no longer than the flash interval and passes each one on. */
    glk_request_char_event(mainwin);
    while (millisecs > 0)
    {
	glui32 flash = pic_flash_interval();
	glui32 step = (flash && flash < millisecs) ? flash : millisecs;
	glk_request_timer_events(step);
	do {
	    glk_select(&ev);
	    if (ev.type == evtype_Arrange || ev.type == evtype_Redraw)
	    {
		pic_relayout();
	    }
	} while (ev.type != evtype_Timer && ev.type != evtype_CharInput);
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
    event_t event;

    glk_request_char_event(mainwin);

    while (1)
    {
	glk_select(&event);
	if (event.type == evtype_Arrange || event.type == evtype_Redraw)
	{
	    pic_relayout();
	}
	if (event.type == evtype_Timer)
	    pic_flash_advance(pic_flash_interval());
	if (event.type == evtype_CharInput)
	    break;
    }

    return event.val1;
}

void myreadline(char *buf, int cap)
{
    event_t ev;

    skip_pauses = 0;	/* a new turn re-enables scripted pauses */

    if (xpos == 0)
	glk_put_string("> ");

    glk_request_line_event(mainwin, buf, cap, 0);

    while (1)
    {
	glk_select(&ev);
	if (ev.type == evtype_Arrange || ev.type == evtype_Redraw)
	{
	    pic_relayout();
	}
	if (ev.type == evtype_Timer)
	    pic_flash_advance(pic_flash_interval());
	if (ev.type == evtype_LineInput)
	    break;
    }

    input_count++;

    /* The line we have received in commandbuf is not null-terminated */
    buf[ev.val1] = '\0';	/* i.e., the length */
}
