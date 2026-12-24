/* screen.h: a description or a message printed as the screen shows it, and
 * the window's text (screen.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_SCREEN_H
#define UNQUILL_SCREEN_H

#include "unquill.h"

void screen_flush(void);	/* a CPC screen waiting for its inks */
void out_char(uchar c);		/* to the window, never captured (output.h) */
void out_string(const char *s);

/* A description: what is printed between these is captured and laid out. */
void describe_begin(void);
void describe_end(void);
void status_bar(void (*print)(void), int col);	/* a line drawn at the top */
extern winid_t statuswin;	/* the status window */

void clrscr(void);		/* CLS */

void sysmess(uchar);		/* a system message, with a picture as the screen */
void message(uchar);		/* MESSAGE: the same */

#endif /* UNQUILL_SCREEN_H */
