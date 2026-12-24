/* eurorun.c: Eurorun's pictures and its list of exits.
 *
 * Eurorun (Kontrabant 2) draws its pictures with its own code in a modified
 * early runner, not The Illustrator. When the runner describes a location
 * it clears the screen and, if flag 26 is not 0 (the game starts with it 1,
 * and RISI and NE RISI turn the pictures on and off), takes the location's
 * picture from a table of words (0 for none) and calls the interpreter at
 * 0xFC17. That clears the top 16 character rows and runs the picture's
 * commands: points, lines, arcs and circles drawn by the Spectrum ROM's
 * PLOT and DRAW, pattern fills, text in enlarged characters, and attribute
 * changes. The text of the location then starts at row 17.
 *
 * This is a port of the interpreter. The ROM does its arcs and circles in
 * its own floating point, and zxarc.c does them the same way. The
 * addresses in the comments are those of the game's code and of the ROM.
 *
 * Coordinates are the ROM's PLOT coordinates: y counts up from the bottom
 * of the upper screen, so screen row = 175 - y.
 *
 * After the text of a location the runner also lists its exits, which the
 * Quill's runner does not (0x69D0): eurorun_exits() below.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <setjmp.h>
#include <string.h>

#include "unquill.h"
#include "eurorun.h"
#include "picture.h"
#include "text.h"
#include "zx_rom_font.h"
#include "zxarc.h"
#include "zxplot.h"

#define EURORUN_PIC_H 128	/* the pictures fill the top 16 rows */

#define E_LOOP	   0xFC46	/* the interpreter's command loop */
#define E_HANDLERS 0xFBDD	/* its table of the commands' handlers */
#define E_LENGTHS  0xFBFF	/* and of the commands' lengths */
#define E_TABLE	   0xFF53	/* holds the address of the picture table */
#define E_TOP	   0xEED2	/* the highest y a fill reaches */
#define E_BOTTOM   0xEED3	/* and the lowest */
#define E_HOOK	   0x6973	/* the runner's call of the interpreter */
#define E_EXITS	   0x69D0	/* the runner's list of exits */

#define CHARS 0x5C36		/* the ROM's system variables */
#define UDG   0x5C7B

#define ATTR_SIZE (ZX_SCREEN_SIZE - ZX_BITMAP_SIZE)

#define PICTURES_ON 26		/* the flag that turns the pictures on */

static uchar *screen;		/* the display file drawn into */
static uchar coord_x, coord_y;	/* COORDS */
/* The colours: ATTR_T, MASK_T and P_FLAG. The interpreter makes each
 * change of colour permanent, and every drawing command ends by copying
 * the permanent colours to the temporary ones, so one set stands for
 * both. */
static struct zx_colours colours;
static jmp_buf failed;		/* the ROM would have reported an error */

/* Whether the pixel at (x, y) is set. */
static int pixel(uchar x, uchar y)
{
    if (y > ZX_PLOT_TOP)
	longjmp(failed, 1);
    return zx_pixel(screen, x, y);
}

static void plot_pixel(uchar x, uchar y, int inverse)
{
    if (y > ZX_PLOT_TOP)
	longjmp(failed, 1);
    zx_plot(screen, x, y, inverse ? PF_INVERSE : 0, &colours);
}

/* 0x22E5, PLOT-SUB. */
static void plot(uchar x, uchar y)
{
    coord_x = x;
    coord_y = y;
    plot_pixel(x, y, 0);
}

/* 0x24BA, in DRAW-LINE: a line by (dx, dy) from COORDS, which it moves. */
static void draw_line(int dx, int dy)
{
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    int sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -1 : 1;
    int major, minor, hx, hy, a, n;

    if (ax > 255 || ay > 255)
	longjmp(failed, 1);
    if (ax >= ay)
    {
	if (ax == 0)
	    return;
	major = ax, minor = ay, hx = sx, hy = 0;
    }
    else
	major = ay, minor = ax, hx = 0, hy = sy;
    a = major >> 1;
    for (n = major; n > 0; n--)
    {
	int x = coord_x, y = coord_y;

	a += minor;
	if (a > 255 || a >= major)	/* a diagonal step */
	{
	    a = (a - major) & 0xFF;
	    x += sx;
	    y += sy;
	}
	else
	{
	    x += hx;
	    y += hy;
	}
	if (x < 0 || x > 255)
	    longjmp(failed, 1);
	plot((uchar)x, (uchar)y);
    }
}

/* A line to (x, y). 0xFA0F stacks the distances as whole numbers. */
static void line_to(uchar x, uchar y)
{
    draw_line(x - coord_x, y - coord_y);
}

/* What the ROM's DRAW and CIRCLE (zxarc.c) need of this engine. */
static uchar pen_x(void) { return coord_x; }
static uchar pen_y(void) { return coord_y; }

/* 0x24B7, DRAW-LINE, with the distances that came off the calculator. */
static void pen_line(uchar x, int minus_x, uchar y, int minus_y, int overflow)
{
    if (overflow)
	longjmp(failed, 1);
    draw_line(minus_x ? -x : x, minus_y ? -y : y);
}

static void pen_move(uchar x, uchar y)
{
    coord_x = x;
    coord_y = y;
}

static const struct zxarc_host pen = { pen_x, pen_y, pen_line, plot, pen_move };

/* 0xFA69: an arc to (x, y) that turns through (a - 128) / 128 of a full
 * turn. The game makes the angle with the calculator, in this order. */
static void arc_to(uchar x, uchar y, uchar a)
{
    zxnum angle = zxnum_div(zxnum_sub(zxnum_int(a), zxnum_int(128)),
	zxnum_int(128));

    angle = zxnum_mul(zxnum_mul(zxnum_int(4), angle), zxnum_pi_2);
    if (!zxarc_draw(&pen, zxnum_int(x - coord_x), zxnum_int(y - coord_y),
	    angle))
	longjmp(failed, 1);
}

/* The pattern fill, 0xF84F. It works in columns: up and then down from
 * its point until a set pixel or the limit, then the same from the first
 * clear pixel that it passed in the next column, and so on to the right;
 * then to the left of where it began. */
static struct {
    uchar pattern;	/* 0x5CB0: its bit for a pixel is by x's two low bits
			   and y's lowest */
    int skip_set;	/* command 8: a set pixel that stops it is left as it
			   is; command 4 gives it the pattern too */
    int step;		/* the next column: 1 to the right, -1 to the left */
    int seeded;		/* a point in the next column, 0xF84D */
    uchar seed_x, seed_y;
} fill;

/* 0xF820: a pixel of a column; whether the column stops there. */
static int fill_pixel(uchar x, uchar y, uchar limit)
{
    int set = pixel(x, y), bit;

    if (set && fill.skip_set)
	return 1;
    if (!set && !fill.seeded)		/* 0xF82D */
    {
	int nx = x + fill.step;
	if (nx >= 0 && nx <= 255 && !pixel((uchar)nx, y))
	{
	    fill.seeded = 1;
	    fill.seed_x = (uchar)nx;
	    fill.seed_y = y;
	}
    }
    bit = (x & 1) << 2 | (x & 2) | (y & 1);	/* 0xF88B */
    plot_pixel(x, y, !(fill.pattern >> bit & 1));
    return set || y == limit;
}

/* 0xF7E3: the columns from (x, y) on. */
static void fill_columns(uchar x, uchar y)
{
    uchar top = zmem(E_TOP), bottom = zmem(E_BOTTOM), at;

    while (!pixel(x, y))
    {
	fill.seeded = 0;
	for (at = y; !fill_pixel(x, at, top); at++)
	    ;
	at = (uchar)(y - 1);
	if (at != (uchar)(bottom - 1))
	    for (; !fill_pixel(x, at, bottom); at--)
		;
	if (!fill.seeded)
	    return;
	x = fill.seed_x;
	y = fill.seed_y;
    }
}

static void pattern_fill(uchar x, uchar y, uchar pattern, int skip_set)
{
    fill.pattern = pattern;
    fill.skip_set = skip_set;
    fill.step = 1;
    fill_columns(x, y);
    if (x == 0)
	return;
    fill.step = -1;
    fill_columns((uchar)(x - 1), y);
}

/* The eight rows of character c, as 0xF8E1 finds them: in the ROM's
 * character set, or the game's graphics for a code over 0x7E. */
static void glyph(uchar c, uchar rows[8])
{
    ushort chars = zword(CHARS), at;
    int i;

    if (c < 0x7F && chars == 0x3C00)	/* the ROM's own */
    {
	if (c >= 0x20)
	    memcpy(rows, zx_rom_font + (c - 0x20) * 8, 8);
	else
	    memset(rows, 0, 8);
	return;
    }
    at = (ushort)((c < 0x7F ? chars : zword(UDG) - 0x480) + c * 8);
    for (i = 0; i < 8; i++)
	rows[i] = zmem((ushort)(at + i));
}

/* 0xF8D6: text in characters enlarged xs by ys times, its top left corner
 * at (x, row), which is a screen row, counted from the top. Each pixel of
 * a character becomes a block, set or clear, and colours its cells. The
 * text ends with 0xFF; the address after it. */
static ushort big_text(ushort text, uchar x, uchar row, uchar xs, uchar ys)
{
    uchar c, rows[8], colour = (uchar)(colours.attr_t & ~colours.mask_t);

    while ((c = zmem(text++)) != 0xFF)
    {
	uchar r = row;
	int i, bit;

	glyph(c, rows);
	for (i = 0; i < 8; i++)
	{
	    uchar px = x, w, h;

	    for (bit = 0x80; bit; bit >>= 1)
	    {
		w = xs;
		do
		{
		    uchar py = r;

		    h = ys;
		    do
		    {
			if (py < 192)		/* 0xF98C */
			{
			    uchar *a = screen + ZX_BITMAP_SIZE
				+ (py >> 3) * 32 + (px >> 3);
			    uchar *p = screen + ZXBitmapOffset(py, px >> 3);

			    *a = (uchar)((*a & colours.mask_t) | colour);
			    if (rows[i] & bit)
				*p |= (uchar)(0x80 >> (px & 7));
			    else
				*p &= (uchar)~(0x80 >> (px & 7));
			}
			py++;
		    } while (--h);
		    px++;
		} while (--w);
	    }
	    r = (uchar)(r + ys);
	}
	x = (uchar)(x + 8 * xs);
    }
    return text;
}

/* 0x2211, CO-TEMP-5: INK (bits 0x07) or PAPER (bits 0x38) `colour`, where
 * 8 leaves the cells' own and 9 picks black or white. */
static void set_colour(uchar colour, uchar bits)
{
    uchar value = (uchar)(bits == 0x07 ? colour : colour << 3);
    uchar nine = bits == 0x07 ? PF_INK_9 : PF_PAPER_9;

    if (colour > 9)
	longjmp(failed, 1);
    if (colour == 8)
	value = colours.attr_t;
    else if (colour == 9)
	value = (~(colours.attr_t | bits) & 0x24) ? bits : 0;
    colours.attr_t = (uchar)((colours.attr_t & ~bits) | (value & bits));
    colours.mask_t = (uchar)(colour > 7 ? colours.mask_t | bits
			     : colours.mask_t & ~bits);
    colours.p_flag = (uchar)(colour > 8 ? colours.p_flag | nine
			     : colours.p_flag & ~nine);
}

/* 0xFB56: the ink in the high four bits, the paper in the low. */
static void set_colours(uchar inks)
{
    set_colour(inks >> 4, 0x07);
    set_colour(inks & 0x0F, 0x38);
}

/* Command 7: the paper of a run of cells. The cell is x's high five bits
 * down and y's across, the paper x's low three, and the count y's low three
 * and z, 0 being all there are. */
static void paper_run(uchar x, uchar y, uchar z)
{
    unsigned from = (unsigned)(x >> 3) * 32 + (y >> 3);
    unsigned count = (unsigned)(y & 7) << 8 | z;

    if (count == 0)
	count = 0x10000;
    for (; count && from < ATTR_SIZE; count--, from++)
	screen[ZX_BITMAP_SIZE + from] = (uchar)
	    ((screen[ZX_BITMAP_SIZE + from] & 0xC7) | (x & 7) << 3);
}

/* Command 10: the border, which isn't shown, and the rows under the picture
 * in its colour, with black or white text. */
static void border(uchar colour)
{
    if (colour > 7)
	longjmp(failed, 1);
    memset(screen + ZX_BITMAP_SIZE + 16 * 32,
	colour << 3 | (colour <= 3 ? 7 : 0), 8 * 32);
}

/* 0xFC46: run the commands at `at`. */
static void run_commands(ushort at)
{
    for (;;)
    {
	uchar cmd = zmem(at), x = zmem((ushort)(at + 1));
	uchar y = zmem((ushort)(at + 2)), z = zmem((ushort)(at + 3));
	uchar save_x = coord_x, save_y = coord_y;

	if (cmd >= 0x80)		/* a line to x, and y in 7 bits */
	{
	    line_to(x, (uchar)((cmd & 0x7F) + 0x30));
	    at += 2;
	    continue;
	}
	switch (cmd)
	{
	case 0x00:			/* the end */
	    return;
	case 0x01:			/* a point */
	    plot(x, y);
	    break;
	case 0x02:			/* a line */
	    line_to(x, y);
	    break;
	case 0x03:			/* text: x, row, sizes, characters */
	    at = big_text((ushort)(at + 4), x, y, z & 0x0F, z >> 4);
	    continue;
	case 0x04:			/* fills */
	case 0x08:
	    pattern_fill(x, y, z, cmd == 0x08);
	    break;
	case 0x05:			/* colours */
	    set_colours(x);
	    break;
	case 0x06:			/* an arc of (z - 128) / 128 turns */
	    arc_to(x, y, z);
	    break;
	case 0x07:			/* the paper of a run of cells */
	    paper_run(x, y, z);
	    break;
	case 0x09:			/* a circle, the pen left where it is */
	    if (!zxarc_circle(&pen, zxnum_int(x), zxnum_int(y), zxnum_int(z)))
		longjmp(failed, 1);
	    coord_x = save_x;
	    coord_y = save_y;
	    break;
	case 0x0A:			/* the border, and the text's rows */
	    border(x);
	    break;
	case 0x0B:			/* a line, the pen left where it is */
	    line_to(x, y);
	    coord_x = save_x;
	    coord_y = save_y;
	    break;
	default:
	    if (cmd > 0x10)		/* the game's own error */
		return;
	    break;			/* 0x0C-0x10 do nothing */
	}
	at += zmem((ushort)(E_LENGTHS + cmd));
    }
}

/* The runner's call of the interpreter, from 0x6974: XOR A; CP (IX+0x1A);
 * JR Z; LD HL,(table); and the interpreter's command loop, 0xFC46:
 * LD B,(IX+0); LD A,B; CP 0x80; JR C. */
int eurorun_detect(void)
{
    static const uchar hook[] = { 0xAF, 0xDD, 0xBE, 0x1A, 0x28, 0x23, 0x2A,
	E_TABLE & 0xFF, E_TABLE >> 8 };
    static const uchar loop[] = { 0xDD, 0x46, 0x00, 0x78, 0xFE, 0x80, 0x38,
	0x07 };

    return arch == ARCH_SPECTRUM && mem_base <= E_HOOK && MEM_END == 0x10000
	&& !memcmp(zxmemory + E_HOOK + 1, hook, sizeof hook)
	&& !memcmp(zxmemory + E_LOOP, loop, sizeof loop);
}

static int eurorun_off(void)
{
    return flags[PICTURES_ON] == 0;
}

/* The picture on paper 7, or as much of it as was drawn before the ROM
 * would have stopped with an error. */
static int eurorun_render(uchar loc, uchar *scr, int *paper)
{
    ushort pic;

    if (!eurorun_detect() || loc >= nloc)
	return 0;
    pic = zword((ushort)(zword(E_TABLE) + 2 * loc));
    if (pic < mem_base)		/* 0: no picture */
	return 0;

    /* 0xFC17. The clear screen before it left COORDS at 0, 0. */
    screen = scr;
    memset(scr, 0, ZX_BITMAP_SIZE);
    memset(scr + ZX_BITMAP_SIZE, 0x38, ATTR_SIZE);
    coord_x = coord_y = 0;
    colours.attr_t = 0x38;
    colours.mask_t = colours.p_flag = 0;
    *paper = 7;
    if (!setjmp(failed))
    {
	set_colours(0x07);
	/* A picture is a CALL of the interpreter, and its commands. */
	run_commands((ushort)(pic + 3));
    }
    return 1;
}

const struct picture_engine eurorun_engine = {
    eurorun_detect, eurorun_render, EURORUN_PIC_H, 0, eurorun_off
};

/* A text of the runner's own, stored complemented and ended by 0x1F. Its
 * carriage return and backspace are left to eurorun_exits(). */
static void runner_text(ushort at)
{
    uchar c;

    while (at >= mem_base && (c = (uchar)~zmem(at++)) != 0x1F)
	if (c >= 0x20)
	    text_char(c);
}

/* 0x69D0: after a location's text the runner lists its exits on a line of
 * their own, by the first word in the vocabulary of each connection, up
 * to its first space: "Poti vodijo na S,Z." (the paths lead...), or says
 * that it sees none. The routine starts LD HL,(connections);
 * LD DE,(0x5B23); LD D,0; LD A,E; CP 0; RET Z, and loads the addresses of
 * its three texts 0x19, 0x2A and 0x31 bytes on. Whether it printed. */
int eurorun_exits(uchar loc)
{
    static const uchar code[] = { 0x2A, 0x1F, 0x6D, 0xED, 0x5B, 0x23, 0x5B,
	0x16, 0x00, 0x7B, 0xFE, 0x00, 0xC8 };
    ushort conn;
    int i;

    if (arch != ARCH_SPECTRUM || mem_base > E_EXITS || MEM_END != 0x10000
	|| memcmp(zxmemory + E_EXITS, code, sizeof code)
	|| loc == 0 || loc >= nloc)
	return 0;
    conn = zword((ushort)(conntab + 2 * loc));
    if (zmem(conn) == 0xFF)
    {
	runner_text(zword(E_EXITS + 0x32));
	return 1;
    }
    runner_text(zword(E_EXITS + 0x1A));
    while (zmem(conn) != 0xFF)
    {
	unsigned word = vocab;		/* 0x6A08 */
	uchar c;

	while (word + 4 < 0x10000 && zmem((ushort)(word + 4)) != zmem(conn))
	    word += 5;
	for (i = 0; i < 4 && word + 4 < 0x10000; i++)
	    if ((c = (uchar)~zmem((ushort)(word + i))) == ' ')
		break;
	    else
		text_char(c);
	conn += 2;
	/* The runner prints a comma after each, and the last text is a
	 * backspace and a full stop. */
	if (zmem(conn) != 0xFF)
	    text_char(',');
    }
    runner_text(zword(E_EXITS + 0x2B));
    return 1;
}
