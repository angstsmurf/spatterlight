/* screen.h: the description being captured and laid out, and the
 * window's text and colours (screen.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_SCREEN_H
#define UNQUILL_SCREEN_H

#include "unquill.h"

/* A string that grows as it is added to. */
typedef struct
{
    char  *buf;
    size_t len, cap;
} strbuf;

void sb_putc(strbuf *sb, char c);
void sb_insert(strbuf *sb, size_t at, char c);	/* before sb->buf[at] */

/* A description being captured, or a message laid out as one. */
typedef struct
{
    int    on;		/* output goes here, not to the window */
    strbuf text;	/* it, as running text */
    strbuf tattr;	/* the colours of text's characters, place for place
			 * (text_putc); cut with it, its length can run past
			 * text's */
    strbuf tnamed;	/* what codes named of those colours (cap.named),
			 * kept as tattr is */
    strbuf raw;		/* it as the characters reached opch32() and opgfx(),
			 * before its spaces and line feeds were folded */
    strbuf rnamed;	/* cap.named for each CAP_ATTR in raw, in turn */
    int    glyphs;	/* it has graphics characters */
    uchar  attr;	/* the colours PRINT is using */
    uchar  named;	/* the fields of attr a colour code has named since
			 * the text began, as attr's bits: on the Spectrum,
			 * one that names ATTR_P's colour is the only way to
			 * tell it from one left as it was (colour mode) */
} Capture;

extern Capture cap;
void text_putc(char c);		/* to cap.text, in cap.attr */
void text_insert(size_t at, char c);	/* into cap.text before `at` */

/* A graphics character is kept in cap.text and cap.raw as CAP_GLYPH and its code: The
 * Boggit's opening screen, its location 0, has them. */
#define CAP_GLYPH '\x01'

/* A colour code (INK, PAPER, BRIGHT, INVERSE) in the description is kept in
 * cap.raw as CAP_ATTR and the attribute it leaves PRINT using: ink in bits
 * 0-2, paper 3-5, bright 6 and inverse 7, as the Spectrum's attribute byte
 * but with inverse where flash goes. Flash and over are ignored. Sub Sunk
 * draws each location's picture with coloured spaces and graphics this way. */
#define CAP_ATTR '\x02'

/* On the C64, an attribute is the ink, 0-15, in bits 0-3, and reverse in
 * bit 7; the paper is the screen's (c64_paper). The C64's print routine
 * keeps reverse in $C7 and the ink in $0286. */
uchar c64_paper(void);
void set_attr(uchar a);		/* PRINT goes on in colours `a` */
void attr_reset(void);		/* in the plain colours, none named */
uchar plain_attr(void);		/* the colours of text with no codes */
void screen_flush(void);	/* a CPC screen waiting for its inks */
void out_char(uchar c);		/* to the window, never captured (output.h) */
void out_string(const char *s);
void opattr(uchar code, uchar value);	/* a PRINTed colour code */

/* The screen's columns: 32 on the Spectrum, 40 on the C64 and the CPC. */
#define SCREEN_COLS_MAX 40
#define SCREEN_COLS (arch == ARCH_SPECTRUM ? 32 : 40)

typedef struct
{
    unsigned short cells[SCREEN_COLS_MAX];	/* < 256 a character, else 256 + a graphic */
    uchar attrs[SCREEN_COLS_MAX];		/* each cell's attribute, as cap.attr */
    uchar named[SCREEN_COLS_MAX];		/* and what codes named of it, as
						 * cap.named */
    int n;				/* its length, trailing spaces dropped */
    int fed;				/* whether a line feed ended it */
} screen_row;

/* The interpreter's own text: captured with a description, but not
 * through opch32(). output.h tells the four layers apart. */
void put_ch(char);
void put_line_break(void);
void put_str(const char *);

/* A description: what is printed between these is captured and laid out. */
void describe_begin(void);
void describe_end(void);
void status_bar(void (*print)(void), int col);	/* a line drawn at the top */
extern winid_t statuswin;	/* the status window */

void clrscr(void);		/* CLS */

void sysmess(uchar);		/* a system message, with a picture as the screen */
void message(uchar);		/* MESSAGE: the same */

#endif /* UNQUILL_SCREEN_H */
