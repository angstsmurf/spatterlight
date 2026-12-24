/* capture.c: capturing a description, or a message, to be laid out: its
 * running text, and its characters as the game printed them (cap.raw). The
 * colours PRINT is using are kept here too, captured or not.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "capture.h"
#include "colours.h"
#include "output.h"
#include "screen.h"
#include "text.h"
#include "zxfind.h"

/* While capturing, what is printed through put_ch(), put_str() and opch32()
 * is collected here instead of being sent to a window. What opch32() prints
 * is collected twice: as running text with the colours of each character
 * (cap.text), and as the characters before their spaces and line feeds were
 * folded (cap.raw), with a graphic as CAP_GLYPH and its code and a colour
 * code as CAP_ATTR and the attribute. put_ch() and put_str(), the
 * interpreter's own text, go to cap.text alone. The Boggit centres its lines
 * with spaces and PRINT-comma tabs and stacks glyphs into letters two rows
 * tall: such a description is printed from cap.raw, laid out on the screen's
 * columns (screen.c); any other from cap.text. */
Capture cap = { .attr = ATTR_WHITE_PAPER };

/* Room in buf, which has `len` elements of `size` bytes and space for *room,
 * for another and one more: buf, or where it moved to. Out of memory is
 * fatal, as it is in the loader: a capture missing characters would print
 * wrong text. */
static void *grown(void *buf, size_t len, size_t *room, size_t size)
{
    if (len + 1 < *room)
	return buf;
    *room = *room ? *room * 2 : 256;
    if (!(buf = realloc(buf, *room * size)))
	die("Out of memory.");
    return buf;
}

static void sb_putc(strbuf *sb, char c)
{
    sb->buf = grown(sb->buf, sb->len, &sb->cap, 1);
    sb->buf[sb->len++] = c;
}

void raw_putc(char c)
{
    sb_putc(&cap.raw, c);
}

/* --- The running text --------------------------------------------------- */

size_t text_len(void)
{
    return cap.text_len;
}

char text_at(size_t at)
{
    return at < cap.text_len ? cap.text[at].ch : 0;
}

char text_last(void)
{
    return cap.text_len ? cap.text[cap.text_len - 1].ch : 0;
}

void text_putc(char c)
{
    cap.text = grown(cap.text, cap.text_len, &cap.text_cap, sizeof *cap.text);
    cap.text[cap.text_len++] = (text_cell){ c, cap.attr, cap.named };
}

/* Put c before the character at `at`, in the colours of the one before
 * it. */
void text_insert(size_t at, char c)
{
    text_putc(c);	/* grow it by one */
    memmove(cap.text + at + 1, cap.text + at,
	    (cap.text_len - 1 - at) * sizeof *cap.text);
    cap.text[at] = at ? cap.text[at - 1]
	: (text_cell){ c, cap.attr, cap.named };
    cap.text[at].ch = c;
}

void text_set(size_t at, char c)
{
    cap.text[at].ch = c;
}

void text_unput(void)
{
    if (cap.text_len)
	cap.text_len--;
}

/* Print the running text, in colour mode each character in its colours. A
 * newline goes in the plain colours: on the machines a new line moves the
 * cursor and paints nothing, but in a window it would fill the line's end
 * with the paper colour (King Otto's Quest's red PRESS ANY KEY, which ends
 * without a reset). */
void text_print(void)
{
    size_t i;

    for (i = 0; i < cap.text_len && cap.text[i].ch; i++)
    {
	if (cap.text[i].ch == '\n')
	    colour_plain();
	else
	    colour_text(cap.text[i].attr, cap.text[i].named);
	out_char((uchar)cap.text[i].ch);
    }
    colour_plain();
}

/* Text past the game's screen (output.h): to the running text while
 * capturing, else to the window. */
void put_ch(char c)
{
    op_flush();
    if (cap.on)
	text_putc(c);
    else
    {
	if (c == '\n')
	    colour_plain();	/* paints nothing, as in text_print() */
	else
	    colour_text(cap.attr, cap.named);
	out_char(c);
    }
}

void put_str(const char *s)
{
    op_flush();
    if (cap.on)
	while (*s)
	    text_putc(*s++);
    else
    {
	colour_text(cap.attr, cap.named);
	out_string(s);
    }
}

/* A line break of the interpreter's own, such as after each object listed:
 * a description laid out as the Spectrum's screen gets it too, where the game
 * starts each object on a line of its own (Sub Sunk's locker room). */
void put_line_break(void)
{
    if (cap.on)
	raw_putc('\n');
    raw_log('\n');
    put_ch('\n');
}

/* --- The colours -------------------------------------------------------- */

/* PRINT goes on in colours `a`, codes having named `named` of them. */
static void set_attr_named(uchar a, uchar named)
{
    if (a == cap.attr && named == cap.named)
	return;
    cap.attr = a;
    cap.named = named;
    if (cap.on)
    {
	raw_putc(CAP_ATTR);
	raw_putc((char)a);
	sb_putc(&cap.rnamed, (char)named);
    }
}

void set_attr(uchar a)
{
    set_attr_named(a, cap.named);
}

void attr_restart(void)
{
    cap.attr = plain_attr();
    cap.named = 0;
}

void attr_reset(void)
{
    set_attr_named(plain_attr(), 0);
}

void opattr(uchar code, uchar value)
{
    uchar a = cap.attr, field;

    switch (code)
    {
    case ZX_INK:
	field = ATTR_INK;
	value = value < 8 ? value : 0xFF;
	break;
    case ZX_PAPER:
	field = ATTR_PAPER;
	value = value < 8 ? (uchar)(value << 3) : 0xFF;
	break;
    case ZX_BRIGHT:
	field = ATTR_BRIGHT;
	value = value < 2 ? (uchar)(value << 6) : 0xFF;
	break;
    case ZX_INVERSE:
	field = ATTR_INVERSE;
	value = value < 2 ? (uchar)(value << 7) : 0xFF;
	break;
    default: return;	/* flash and over */
    }
    if (value == 0xFF)
	return;		/* 8 and 9 (transparent, contrast) */
    a = (uchar)((a & ~field) | value);
    set_attr_named(a, (uchar)(cap.named | field));
}

/* --- Beginning and ending ------------------------------------------------ */

void capture_begin(void)
{
    cap.text_len = 0;
    cap.raw.len = 0;
    cap.rnamed.len = 0;
    cap.glyphs = 0;
    attr_restart();
    cap.on = 1;
}

/* The capture under way is kept in *saved, for capture_pop() to go back
 * to, and a new one begun. */
void capture_push(Capture *saved)
{
    op_flush();
    *saved = cap;
    memset(&cap, 0, sizeof cap);
    capture_begin();
}

void capture_stop(void)
{
    op_flush();
    cap.on = 0;
}

void capture_pop(const Capture *saved)
{
    free(cap.raw.buf);
    free(cap.rnamed.buf);
    free(cap.text);
    cap = *saved;
}
