/* capture.h: the description being captured, or a message laid out as one:
 * its text, and its colours (capture.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_CAPTURE_H
#define UNQUILL_CAPTURE_H

#include "unquill.h"

/* A string that grows as it is added to. */
typedef struct
{
    char  *buf;
    size_t len, cap;
} strbuf;

/* A character of the running text, the colours it was printed in, and what
 * codes named of them (Capture.named). */
typedef struct
{
    char  ch;
    uchar attr, named;
} text_cell;

/* A description being captured, or a message laid out as one. */
typedef struct
{
    int    on;		/* output goes here, not to the window */
    text_cell *text;	/* it, as running text (text_putc and the rest) */
    size_t text_len, text_cap;
    strbuf raw;		/* it as the characters reached opch32() and opgfx(),
			 * before its spaces and line feeds were folded */
    strbuf rnamed;	/* `named` for each CAP_ATTR in raw, in turn */
    int    glyphs;	/* it has graphics characters */
    uchar  attr;	/* the colours PRINT is using */
    uchar  named;	/* the fields of attr a colour code has named since
			 * the text began, as attr's bits: on the Spectrum,
			 * one that names ATTR_P's colour is the only way to
			 * tell it from one left as it was (colour mode) */
} Capture;

extern Capture cap;

/* The running text: its length, its last character or 0, character `at`
 * or 0 past its end. */
size_t text_len(void);
char text_last(void);
char text_at(size_t at);
void text_putc(char c);			/* add c, in cap.attr */
void text_insert(size_t at, char c);	/* put c before `at` */
void text_set(size_t at, char c);	/* c for the character at `at` */
void text_unput(void);			/* take the last one away */
void text_print(void);			/* to the window */

void raw_putc(char c);			/* add c to cap.raw */

/* A graphics character is kept in the running text and in cap.raw as
 * CAP_GLYPH and its code: The Boggit's opening screen, its location 0, has
 * them. */
#define CAP_GLYPH '\x01'

/* A colour code (INK, PAPER, BRIGHT, INVERSE) in the description is kept in
 * cap.raw as CAP_ATTR and the attribute it leaves PRINT using: ink in bits
 * 0-2, paper 3-5, bright 6 and inverse 7, as the Spectrum's attribute byte
 * but with inverse where flash goes. Flash and over are ignored. Sub Sunk
 * draws each location's picture with coloured spaces and graphics this way. */
#define CAP_ATTR '\x02'

/* Capture output from here on, afresh: in the buffers there are
 * (capture_begin), or in new ones, the capture under way, if any, kept in
 * *saved for capture_pop() to go back to. capture_stop() keeps the buffers,
 * to be printed. */
void capture_begin(void);
void capture_push(Capture *saved);
void capture_stop(void);
void capture_pop(const Capture *saved);

void set_attr(uchar a);		/* PRINT goes on in colours `a` */
void attr_reset(void);		/* in the plain colours, none named */
void attr_restart(void);	/* the same, for a new game or capture, which
				 * has no text before it to change colour in */
void opattr(uchar code, uchar value);	/* a PRINTed colour code */

/* The interpreter's own text: captured with a description, but not
 * through opch32(). output.h tells the four layers apart. */
void put_ch(char);
void put_line_break(void);
void put_str(const char *);

#endif /* UNQUILL_CAPTURE_H */
