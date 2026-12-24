/* vises.c - the picture engine of De Vises Sten
 *
 * De Vises Sten (1985, Swedish, written with The Quill) does not use The
 * Illustrator. It has its own picture engine at 0xF7A9, which the Quill
 * runtime calls from 0x68F9 each time it describes a location. This file is a
 * port of that engine. It follows the Z80 code closely, register by register
 * where the result depends on it, so that edge cases come out as on the
 * Spectrum. The addresses in the comments are those of the game's code.
 *
 * The engine draws into the top 96 pixel rows (12 character rows) of the
 * screen. It uses the bottom 96 rows as a scratch copy while it flood-fills,
 * and it keeps its state in a block at 0xFFBE. This port runs it on a private
 * copy of the game's memory, so the game's own memory is never changed.
 *
 * Coordinates are Spectrum PLOT coordinates: y counts up from the bottom of
 * the screen, so screen row = 191 - y. A picture's points have y in 96..191.
 *
 * Each picture is a record in a chain that starts at the address held in
 * 0xFFD5. A record begins with its length word; its commands follow and a
 * 0 byte ends it. The picture number is the location number (0x5B23).
 */

#include <setjmp.h>
#include <string.h>

#include "unquill.h"
#include "decompressz80.h"
#include "picture.h"
#include "vises.h"
#include "zx_rom_font.h"
#include "zxarc.h"
#include "zxfind.h"

#define VISES_PIC_H 96	/* the pictures fill the top 12 character rows */

#define V_ENTRY    0xF7A9	/* DI; EXX: the engine's entry point */
#define V_DISPATCH 0xF86F	/* the command dispatcher */

/* The engine's state block. */
#define STATE  0xFFBE	/* where IY points */
#define P1X    0xFFBF	/* point 1 */
#define P1Y    0xFFC0
#define P2X    0xFFC1	/* point 2 */
#define P2Y    0xFFC2
#define VFLAGS 0xFFC3	/* bit 0: XOR; bits 1-2: what a point command draws;
			   bit 4: inverse */
#define VATTR  0xFFC4	/* the attribute fills and attribute blocks lay down */
#define REP    0xFFC8	/* repeat: dx1, dy1, dx2, dy2, count */
#define SAVESP 0xFFCE
#define SYSIY  0xFFD0	/* the BASIC IY saved by the outer call (0x5C3A) */
#define PATF   0xFFD2	/* the pattern of fill command 0x0F */
#define ANGLE  0xFFD4	/* the arc's angle */
#define RECS   0xFFD5	/* the first picture record */
#define NESTED 0xFFD7	/* 1 while an included picture is drawn */
#define XOFF   0xFFE3	/* x and y offsets for point commands */
#define YOFF   0xFFE4

#define PICNUM 0x5B23	/* the picture number (the Quill's location flag) */
#define COORDX 0x5C7D	/* the ROM's COORDS */
#define COORDY 0x5C7E
#define BORDCR 0x5C48
#define BASIC_IY 0x5C3A	/* where BASIC has IY: ERR_NR */

/* The attributes of the picture's half of the screen, and of the text's
 * under it. */
#define HALF_ATTRS	(12 * ZX_SCREEN_COLS)
#define PICTURE_ATTRS	ZX_ATTR_BASE
#define TEXT_ATTRS	(ZX_ATTR_BASE + HALF_ATTRS)

/* The engine draws in a copy of memory, not in zxmemory: it writes the
 * screen, PICNUM and its state block, which are the game's memory too, and
 * a save or a walkthrough's memory hash would see them. */
static uchar vm[0x10000];		/* the working copy of memory */
static uchar vstate[0x10000 - STATE];	/* the state block, kept between calls */
static int vstate_valid = 0;
static jmp_buf shape_abort;		/* a line ran off the screen */
static int carry;			/* the Z80 carry flag, where it leaks */

static uchar rd(int a) { return vm[a & 0xFFFF]; }
static void wr(int a, int v)
{
    a &= 0xFFFF;
    if (a >= 0x4000)	/* the ROM cannot be written */
	vm[a] = (uchar)v;
}
static int rdw(int a) { return rd(a) | rd(a + 1) << 8; }
static void wrw(int a, int v) { wr(a, v & 0xFF); wr(a + 1, (v >> 8) & 0xFF); }

/* 0xFAD0: the display-file address of point (b, c): screen row 191 - b,
 * worked out in 8 bits as the Z80 does. */
static int scr_addr(uchar b, uchar c)
{
    uchar r = (uchar)(191 - b);
    return (0x40 | ((r >> 3) & 0x18) | (r & 7)) << 8 | ((r & 0x38) << 2) | (c >> 3);
}

/* 0xFAEB: the address and the bit mask of point (b, c). */
static int pix_addr(uchar b, uchar c, uchar *mask)
{
    *mask = (uchar)(0x80 >> (c & 7));
    return scr_addr(b, c);
}

static int flagsp = VFLAGS;	/* IY+5: the arc runs with IY = 0x5C3A */

/* 0xFBF5: plot point (b, c) as the flags at `flagsp` say, and give its
 * address and mask. A point above the screen changes nothing, those two
 * included; returns whether it was on the screen. */
static int plot_at(uchar b, uchar c, int *hl, uchar *mask)
{
    uchar m, a, f = rd(flagsp);

    if (b >= 192)
    {
	carry = 0;
	return 0;
    }
    *hl = pix_addr(b, c, &m);
    *mask = m;
    a = rd(*hl);
    if (!(f & 1))
	a &= (uchar)~m;
    if (!(f & 0x10))
	a ^= m;
    wr(*hl, a);
    /* AND or XOR clears the carry; with neither it is left from RRCA. */
    carry = ((f & 0x11) == 0x11) && (c & 7) == 0;
    return 1;
}

/* Plot, and return what that leaves in D: the mask, or the mask of the
 * point before for a point above the screen. */
static uchar plot(uchar b, uchar c)
{
    static uchar mask;
    int hl;

    plot_at(b, c, &hl, &mask);
    return mask;
}

static void abandon_shape(void)
{
    longjmp(shape_abort, 1);
}

/* The display-file address a pixel row from hl: up for a step with its
 * top bit set, down for any other. */
static int step_row(int hl, uchar step)
{
    uchar h = (uchar)((hl >> 8) + step), l = (uchar)hl;

    if ((h & 7) == 0)
    {
	if (!(step & 0x80))
	{
	    int s = l + 32;

	    l = (uchar)s;
	    if (s <= 0xFF)
		h = (uchar)(h - 8);
	}
    }
    else if ((h & 7) == 7 && (step & 0x80))
    {
	int s = l - 32;

	l = (uchar)s;
	if (s >= 0)
	    h = (uchar)(h + 8);
    }
    return h << 8 | l;
}

/* 0xFED8: a copy of the ROM's DRAW-LINE from 0x24BA. b = |dy|, c = |dx|,
 * d = the y step, e = the x step, from COORDS. A step of 255 moves up or
 * right, 1 down or left. It plots every pixel it steps to but does not move
 * COORDS. A line that runs into the attributes or off the left or right edge
 * of a row abandons the whole shape it belongs to. */
static void draw_line(uchar b, uchar c, uchar d, uchar e)
{
    /* Where the line has got to. A line from above the screen goes on from
     * where the one before it stopped. */
    static int hl;
    uchar y = rd(COORDY), x = rd(COORDX);
    uchar mask, a, minor, major, straight_d, straight_e, n;

    if (c < b)
    {
	minor = c; major = b;
	straight_d = d; straight_e = 0;
    }
    else
    {
	if (c == 0)
	    return;
	minor = b; major = c;
	straight_d = 0; straight_e = e;
    }
    /* The start is plotted twice. */
    plot_at(y, x, &hl, &mask);
    if (!plot_at(y, x, &hl, &mask))
	mask = (uchar)~y;
    a = (uchar)(major >> 1 | carry << 7);	/* RRA */
    for (n = major; n; n--)
    {
	int sum = a + minor;
	uchar step_d = straight_d, step_e = straight_e, v, f;

	a = (uchar)sum;
	if (sum > 0xFF || a >= major)	/* a diagonal step */
	{
	    a = (uchar)(a - major);
	    step_d = d; step_e = e;
	}
	if (step_d)
	    hl = step_row(hl, step_d);
	if ((hl >> 8) >= 0x58)
	    abandon_shape();
	if (step_e & 0x80)		/* right */
	{
	    mask = (uchar)(mask >> 1 | mask << 7);
	    if (mask & 0x80)
	    {
		if (((hl + 1) & 31) == 0)
		    abandon_shape();
		hl = (hl & 0xFF00) | (uchar)(hl + 1);
	    }
	}
	else if (step_e)		/* left */
	{
	    mask = (uchar)(mask << 1 | mask >> 7);
	    if (mask & 1)
	    {
		if ((hl & 31) == 0)
		    abandon_shape();
		hl = (hl & 0xFF00) | (uchar)(hl - 1);
	    }
	}
	f = rd(VFLAGS);
	v = rd(hl);
	if (f & 1)
	    v ^= mask;
	else if (f & 0x10)
	    v &= (uchar)~mask;
	else
	    v |= mask;
	wr(hl, v);
    }
}

/* 0xFCD5: the steps of a line from point 1 to point 2. It sets COORDS to the
 * corner with the smaller x and y, which only the box uses. */
static void line_params(uchar *b, uchar *c, uchar *d, uchar *e)
{
    uchar x1 = rd(P1X), y1 = rd(P1Y), x2 = rd(P2X), y2 = rd(P2Y);
    if (x2 >= x1)
    {
	*e = 255; *c = (uchar)(x2 - x1);
	wr(COORDX, x1); wr(COORDY, y1);
    }
    else
    {
	*e = 1; *c = (uchar)(x1 - x2);
	wr(COORDX, x2); wr(COORDY, y2);
    }
    if (y2 >= y1)
    {
	*d = 255; *b = (uchar)(y2 - y1);
	wr(COORDY, y1);
    }
    else
    {
	*d = 1; *b = (uchar)(y1 - y2);
	wr(COORDY, y2);
    }
}

/* 0xFD09: a line from point 1 to point 2. */
static void shape_line(void)
{
    uchar b, c, d, e;
    line_params(&b, &c, &d, &e);
    wr(COORDX, rd(P1X));
    wr(COORDY, rd(P1Y));
    draw_line(b, c, d, e);
}

/* 0xFD1D: a box with corners at point 1 and point 2. */
static void shape_box(void)
{
    uchar b, c, d, e;
    line_params(&b, &c, &d, &e);
    draw_line(b, 0, 255, e);		/* up the left side */
    d = plot(rd(COORDY), rd(COORDX));
    draw_line(0, c, d, 255);		/* along the bottom */
    wrw(COORDX, rdw(COORDX) + (b << 8 | c));	/* the opposite corner */
    if (b)
	draw_line((uchar)(b - 1), 0, 1, 1);	/* down the right side */
    d = plot(rd(COORDY), rd(COORDX));
    if (c)
	draw_line(0, (uchar)(c - 1), d, 1);	/* back along the top */
}

/* 0xFC9D: the eight-bit multiply, e * e. */
static unsigned short sq8(uchar e) { return (unsigned short)(e * e); }

/* 0xFC7E: plot four of a circle's points from (l, h) about point 2, and
 * hand back dx in *b and dy in *c. */
static void circle_points(uchar l, uchar h, uchar *b, uchar *c)
{
    uchar cx = rd(P2X), cy = rd(P2Y);
    plot(h, l);
    *c = (uchar)(h - cy);
    *b = (uchar)(l - cx);
    plot((uchar)(cy - *c), (uchar)(cx - *b));
    plot((uchar)(cy + *b), (uchar)(cx - *c));
    plot((uchar)(cy - *b), (uchar)(cx + *c));
}

/* 0xFC15: a circle about point 2 through point 1's x. */
static void shape_circle(void)
{
    uchar cx = rd(P2X), cy = rd(P2Y), a, b, c, l, h;
    unsigned short t, s;

    a = (uchar)(rd(P1X) - cx);
    if (a == 0)
    {
	plot(cy, cx);
	return;
    }
    if (rd(P1X) < cx)
	a = (uchar)~a;
    t = (unsigned short)(sq8(a) + 3 * a + (a < 4 ? a : 0));
    l = (uchar)(cx + a);
    h = cy;
    circle_points(l, h, &b, &c);
    for (;;)
    {
	uchar sh = h;
	circle_points(l, h, &b, &c);
	h = (uchar)(h - c - c);
	circle_points(l, h, &b, &c);
	h = sh;
	c = (uchar)~c;
	a = (uchar)(c - b);
	if (a == 255)
	{
	    circle_points(l, h, &b, &c);
	    return;
	}
	if (a == 254)
	    return;
	h++;
	b++;
	s = (unsigned short)(2 * sq8(b));
	s = (unsigned short)(s + sq8((uchar)(c + 3)) + sq8((uchar)(c + 2)));
	s = (unsigned short)(s - t);
	if (!(s < t))
	    l--;
    }
}

/* What the ROM's DRAW (zxarc.c) needs of this engine. */
static uchar pen_x(void) { return rd(COORDX); }
static uchar pen_y(void) { return rd(COORDY); }

/* 0xFE94: draw a line by the distances that came off the calculator and
 * move COORDS to its end. Unlike the ROM's DRAW-LINE it takes a distance
 * that does not fit in a byte, and goes by its low byte. */
static void pen_line(uchar x, int minus_x, uchar y, int minus_y, int overflow)
{
    uchar ty = (uchar)(minus_y ? rd(COORDY) - y : rd(COORDY) + y);
    uchar tx = (uchar)(minus_x ? rd(COORDX) - x : rd(COORDX) + x);

    (void)overflow;
    draw_line(y, x, minus_y ? 1 : 255, minus_x ? 1 : 255);
    wr(COORDX, tx);
    wr(COORDY, ty);
}

static const struct zxarc_host pen = { pen_x, pen_y, pen_line, 0, 0 };

/* 0xFD6C: an arc from point 2 to point 1 that turns through the angle
 * (ANGLE - 128) / 21 radians. The game has a copy of the ROM's DRAW x,y,a
 * (0x2394-0x24B6) that calls the ROM's calculator and draws the lines with
 * its own routine. */
static void shape_arc(void)
{
    flagsp = rdw(SYSIY) + 5;
    wr(COORDX, rd(P2X));
    wr(COORDY, rd(P2Y));
    plot(rd(P2Y), rd(P2X));
    zxarc_draw(&pen, zxnum_int(rd(P1X) - rd(P2X)),
	zxnum_int(rd(P1Y) - rd(P2Y)),
	zxnum_div(zxnum_sub(zxnum_int(rd(ANGLE)), zxnum_int(128)),
	    zxnum_int(21)));
}

/* Run a shape; a line that runs off the screen ends it there (0xFF77). */
static void run_shape(void (*shape)(void))
{
    if (!setjmp(shape_abort))
	shape();
    flagsp = VFLAGS;
}

/* Whether point (b, c) is set. */
static int scratch_set(uchar b, uchar c)
{
    uchar mask;
    int hl = pix_addr(b, c, &mask);

    return rd(hl) & mask;
}

static int whole_byte(uchar v) { return v == 0 || v == 0xFF; }

/* 0xF8FA: flood-fill from point 1 with the pattern of command `cmd`,
 * laying the fill attribute on every cell it touches. The fill is bounded by
 * a copy of the picture in the bottom half of the screen, where it marks
 * the pixels it has been to. It works in rows: from each seed it runs right
 * to the edge and then fills leftwards, seeding the rows above and below.
 *
 * The game's code steps display-file pointers where this works each address
 * out from the point. They differ in one case, which no picture of the game
 * comes to: for a seed in column 0 that is already filled when its turn
 * comes, the game steps back off the start of the row and fills from there.
 * Nor does this keep the game's pointers (0xFFDB-0xFFE2) in memory. */
static void fill(int cmd)
{
    static unsigned short stack[0x8000];
    int sp = 0, i, pat;
    uchar b, c, d;

    if (rd(P1Y) < 96)
	return;
    for (i = 0; i < 8; i++)	/* rows 0-95 to rows 96-191 */
    {
	memcpy(&vm[0x4880 + i * 256], &vm[0x4000 + i * 256], 128);
	memcpy(&vm[0x5080 + i * 256], &vm[0x4800 + i * 256], 128);
	memcpy(&vm[0x5000 + i * 256], &vm[0x4080 + i * 256], 128);
    }
    switch (cmd)
    {
    case 11: pat = 0x3B00; break;
    case 12: pat = 0xFFE8; break;
    case 13: pat = 0xFFF0; break;
    case 14: pat = 0xFFF8; break;
    default: pat = rdw(PATF); break;
    }

    c = rd(P1X);
    b = (uchar)(rd(P1Y) - 96);
    if (scratch_set(b, c))
	return;
    stack[sp++] = 254 << 8;	/* the end of the seeds */

    for (;;)
    {
	int in_run[2] = { 0, 0 };	/* above and below */
	uchar pattern, colour = rd(VATTR);

	/* Run right to the edge of this span. */
	while (!scratch_set(b, c))
	    if (++c == 0)
		break;
	c--;
	pattern = rd((pat & 0xFF00) | (uchar)(pat + (~(b + 96) & 7)));
	if (rd(VFLAGS) & 0x10)
	    pattern = (uchar)~pattern;

	for (;;)	/* and fill leftwards */
	{
	    int row = pix_addr(b, c, &d), scr = scr_addr((uchar)(b + 96), c);

	    if (d & rd(row))
		break;
	    wr(row, d | rd(row));
	    wr(scr, (d & pattern) | rd(scr));
	    wr((0x58 | ((scr >> 11) & 3)) << 8 | (scr & 0xFF), colour);
	    /* Seed the row above and the row below at the start of each run. */
	    for (i = 0; i < 2; i++)
	    {
		uchar beside = (uchar)(i ? b - 1 : b + 1);
		int clear = !scratch_set(beside, c);

		if (clear && !in_run[i])
		    stack[sp++] = (unsigned short)(beside << 8 | c);
		in_run[i] = clear;
	    }
	    /* 0xF9B4: at the right of a byte, fill the whole byte at once if
	     * the rows either side are all clear or all set and the byte is
	     * empty. */
	    if ((d & 1) && whole_byte(rd(scr_addr((uchar)(b - 1), c)))
		&& whole_byte(rd(scr_addr((uchar)(b + 1), c))) && rd(row) == 1)
	    {
		wr(row, 0xFF);
		wr(scr, pattern);
		c &= 0xF8;
		if (sp >= (int)(sizeof stack / sizeof stack[0]) - 4)
		    return;	/* cannot happen on a 96-row area; guard all the same */
	    }
	    if (c-- == 0)
		break;
	}

	do	/* the next seed, if it is on the scratch copy */
	{
	    unsigned short bc = stack[--sp];

	    b = (uchar)(bc >> 8);
	    c = (uchar)bc;
	    if (b == 254)
		return;
	} while (b >= 96);
    }
}

static void draw_record(void);

static int ix;		/* the next byte of the picture's commands */

/* Command 8: colour a block of cells, as many rows and columns as the next
 * two bytes say, from point 1. */
static void attr_block(void)
{
    int v = ((uchar)~rd(P1Y) >> 3) << 8 | rd(P1X);
    uchar rows, w;
    int hl;

    v >>= 3;
    hl = (v & 0xFF) | ((v >> 8) + 0x57) << 8;
    rows = rd(ix++);
    for (;;)
    {
	uchar l = (uchar)hl;

	w = rd(ix);
	do
	    wr((hl & 0xFF00) | l++, rd(VATTR));
	while (--w);
	hl += 32;
	if ((hl >> 8) >= 0x5B)
	    break;
	if (--rows == 0)
	    break;
    }
    ix++;
}

/* Command 24: draw a shape a number of times, both points moving on after
 * each. */
static void repeat_shape(void)
{
    uchar type;

    for (int i = 0; i < 5; i++)
	wr(REP + i, rd(ix++));
    type = rd(ix);
    do
    {
	int p1 = rdw(P1X), p2 = rdw(P2X);

	run_shape(type == 1 ? shape_arc : type == 2 ? shape_box
		  : type == 3 ? shape_circle : shape_line);
	wr(P2X, (p2 & 0xFF) + rd(REP + 2));
	wr(P2Y, (p2 >> 8) + rd(REP + 3));
	wr(P1X, (p1 & 0xFF) + rd(REP));
	wr(P1Y, (p1 >> 8) + rd(REP + 1));
	wr(REP + 4, rd(REP + 4) - 1);
    } while (rd(REP + 4));
    ix++;
}

/* Command 25: draw another picture as part of this one; a picture that
 * names itself is not drawn again. */
static void include_picture(void)
{
    uchar n = rd(ix);
    int saved = rdw(PICNUM), sx = ix;

    if (n != (uchar)saved)
    {
	wr(PICNUM, n);
	wr(NESTED, 1);
	draw_record();
	ix = sx;
	wrw(PICNUM, saved);
	wrw(XOFF, 0);
	wr(NESTED, 0);
    }
    ix++;
}

/* Commands from 46: a point, its y from the command and its x from the
 * next byte. Those below 151 set point 1, the rest point 2; and the flags
 * may have a line or the point itself drawn. */
static void point_command(uchar cmd)
{
    int is1 = cmd < 151;
    uchar y = (uchar)((is1 ? cmd + 50 : cmd - 55) + rd(YOFF));
    uchar x = (uchar)(rd(ix) + rd(XOFF));

    if (y < 96)
	y = 96;
    if (y >= 191)
	y = 191;
    wr(is1 ? P1X : P2X, x);
    wr(is1 ? P1Y : P2Y, y);
    if (rd(VFLAGS) & 2)
	run_shape(shape_line);
    else if (rd(VFLAGS) & 4)
	plot(y, x);
    ix++;
}

/* 0xF867: run one command; ix points just past its byte. */
static void command(uchar cmd)
{
    switch (cmd)
    {
    case 5: wr(VFLAGS, rd(VFLAGS) | 1); return;
    case 6: wr(VFLAGS, rd(VFLAGS) & ~1); return;
    case 9: wr(VATTR, rd(ix++)); return;
    case 7:
    {
	int p1 = rdw(P1X);
	wrw(P1X, rdw(P2X));
	wrw(P2X, p1);
	return;
    }
    case 8: attr_block(); return;
    case 11: case 12: case 13: case 14: case 15:
	fill(cmd);
	return;
    case 20:
	wr(XOFF, rd(ix++));
	wr(YOFF, rd(ix++));
	return;
    case 21: case 22: case 23:
	wr(VFLAGS, (rd(VFLAGS) & 0xF1) | (cmd == 21 ? 4 : cmd == 22 ? 2 : 0));
	return;
    case 24: repeat_shape(); return;
    case 25: include_picture(); return;
    case 10:
    {
	int hl = rdw(ZX_CHARS);
	uchar n = rd(ix++);
	while (--n)
	    hl += 8;
	wrw(PATF, hl);
	return;
    }
    case 26:
	wr(ZX_CHARS, rd(ix++));
	wr(ZX_CHARS + 1, rd(ix++));
	return;
    case 31:
	wr(BORDCR, rd(ix++));	/* the border itself is not shown */
	return;
    case 32: wr(VFLAGS, rd(VFLAGS) | 0x10); return;
    case 33: wr(VFLAGS, rd(VFLAGS) & ~0x10); return;
    case 3: run_shape(shape_circle); return;
    case 4: run_shape(shape_line); return;
    case 2: run_shape(shape_box); return;
    case 1:
	wr(ANGLE, rd(ix++));
	run_shape(shape_arc);
	return;
    default:
	break;
    }
    if (cmd >= 46)
	point_command(cmd);
}

/* 0xF7AB: draw picture (PICNUM), then clear the scratch half. */
static void draw_record(void)
{
    int hl = rdw(RECS), n = rd(PICNUM);
    while (n--)
	hl += rdw(hl);
    ix = hl + 2;
    for (;;)
    {
	uchar cmd = rd(ix++);
	if (!cmd)
	    break;
	command(cmd);
    }
    if (!rd(NESTED))	/* the outer call ends: the text area's colours */
	memset(&vm[TEXT_ATTRS], rd(ZX_ATTR_P), HALF_ATTRS);
    for (int i = 0; i < 8; i++)
	memset(&vm[0x4880 + i * 256], 0, 128);
    memset(&vm[0x5000], 0, 0x800);
}

/* Read the game's memory into the working copy, with as much of the ROM as
 * the engine reads: the solid pattern at 0x3B00 and the character set. */
static void load_memory(void)
{
    size_t lo = mem_base > 0x4000 ? mem_base : 0x4000;
    size_t hi = MEM_END < 0x10000 ? MEM_END : 0x10000;
    memset(vm, 0, sizeof vm);
    memset(&vm[0x386E], 0xFF, 0x3D00 - 0x386E);
    memcpy(&vm[0x3D00], zx_rom_font, 0x300);
    if (hi > lo)
	memcpy(&vm[lo], &zxmemory[lo], hi - lo);
}

/* How many picture records there are: the chain ends where its next would
 * be too short for one, or not between the screen and the engine. */
static int record_count(void)
{
    int hl = rdw(RECS), n = 0;
    while (hl >= 0x5B00 && hl < V_ENTRY && rdw(hl) > 2 && n < 256)
    {
	hl += rdw(hl);
	n++;
    }
    return n;
}

static int vises_detect(void)
{
    static const uchar sig[] = {
	0xfe, 0x05, 0x20, 0x05, 0xfd, 0xcb, 0x05, 0xc6, 0xc9,
	0xfe, 0x06, 0x20, 0x05, 0xfd, 0xcb, 0x05, 0x86, 0xc9
    };
    if (arch != ARCH_SPECTRUM || mem_base > V_ENTRY
	|| mem_base + mem_size < V_DISPATCH + (int)sizeof sig)
	return 0;
    return zxmemory[V_ENTRY] == 0xF3 && zxmemory[V_ENTRY + 1] == 0xD9
	&& !memcmp(&zxmemory[V_DISPATCH], sig, sizeof sig);
}

/* Picture `pic`, which is the location's number. *paper is always 0. */
static int vises_render(uchar pic, uchar *scr, int *paper)
{
    *paper = 0;
    load_memory();
    if (vstate_valid)
	memcpy(&vm[STATE], vstate, sizeof vstate);
    if (pic >= record_count())
	return 0;

    /* 0xF7B2: the outer call's set-up. */
    memset(&vm[ZX_BITMAP_BASE], 0, ZX_BITMAP_SIZE);
    memset(&vm[PICTURE_ATTRS], 0x38, HALF_ATTRS);	/* black on white */
    memset(&vm[TEXT_ATTRS], 0x09, HALF_ATTRS);	/* blue on blue */
    wr(P1X, 0); wr(P1Y, 0x8F);
    wr(P2X, 0xFF); wr(P2Y, 0x8F);
    wr(VFLAGS, 0);
    wrw(XOFF, 0);
    wr(VATTR, 0x2C);	/* green on cyan */
    wrw(SYSIY, BASIC_IY);
    wr(NESTED, 0);
    wr(PICNUM, pic);
    flagsp = VFLAGS;

    draw_record();

    memcpy(vstate, &vm[STATE], sizeof vstate);
    vstate_valid = 1;
    memcpy(scr, &vm[ZX_BITMAP_BASE], ZX_SCREEN_SIZE);
    return 1;
}

void vises_reset(void)
{
    vstate_valid = 0;
}

const struct picture_engine vises_engine = {
    vises_detect, vises_render, VISES_PIC_H, 0, NULL
};
