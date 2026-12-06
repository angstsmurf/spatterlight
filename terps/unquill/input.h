/* input.h: reading keys and lines, and waiting (input.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_INPUT_H
#define UNQUILL_INPUT_H

#include "unquill.h"

void myreadline(char *buf, int cap);
int getch(void);
char yesno(void);		/* 'Y' or 'N' */
extern unsigned long input_count;	/* commands and answers */
void do_pause(glui32 millisecs);
void beep(uchar pitch, uchar duration);	/* BEEP */
#ifdef SPATTERLIGHT
void win_beep_spectrum(int pitch, int duration);	/* the Glk library's */
#endif

#endif /* UNQUILL_INPUT_H */
