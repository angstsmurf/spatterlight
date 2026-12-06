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

#include <math.h>
#include <setjmp.h>
#include <string.h>

#include "unquill.h"
#include "vises.h"
#include "zx_rom_font.h"

#define V_ENTRY    0xF7A9	/* DI; EXX: the engine's entry point */
#define V_DISPATCH 0xF86F	/* the command dispatcher */

/* The engine's state block (IY = 0xFFBE). */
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
#define FROW   0xFFDB	/* fill: the scratch-row pointers (3 words) */
#define FPAT   0xFFE1	/* fill: the pattern pointer */
#define XOFF   0xFFE3	/* x and y offsets for point commands */
#define YOFF   0xFFE4

#define PICNUM 0x5B23	/* the picture number (the Quill's location flag) */
#define CHARS  0x5C36
#define COORDX 0x5C7D	/* the ROM's COORDS */
#define COORDY 0x5C7E
#define ATTR_P 0x5C8D

/* The engine draws in a copy of memory, not in zxmemory: it writes the
 * screen, PICNUM and its state block, which are the game's memory too, and
 * a save or a walkthrough's memory hash would see them. */
static uchar vm[0x10000];		/* the working copy of memory */
static uchar vstate[0x10000 - 0xFFBE];	/* the state block, kept between calls */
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

/* The alternate register set the line routine works in. */
static int aHL;
static uchar aB, aC, aD;

/* 0xFBF5: plot point (b, c) as the flags at `flagsp` say. It leaves the
 * address in HL, the mask in D and its inverse in B, as the line routine
 * expects; a point above the screen changes nothing. */
static void plot_flags(uchar b, uchar c, int flagsp, int *hl, uchar *rb, uchar *rd_)
{
    uchar m, nm, a, f = rd(flagsp);
    if (b >= 192)
    {
	carry = 0;
	*rb = b;
	return;
    }
    *hl = pix_addr(b, c, &m);
    *rd_ = m;
    nm = (uchar)~m;
    *rb = nm;
    a = rd(*hl);
    if (!(f & 1))
	a &= nm;
    if (!(f & 0x10))
	a = (uchar)~(a ^ nm);
    wr(*hl, a);
    /* AND or XOR clears the carry; with neither it is left from RRCA. */
    carry = ((f & 0x11) == 0x11) && (c & 7) == 0;
}

static int flagsp = VFLAGS;	/* IY+5: the arc runs with IY = 0x5C3A */

/* Plot in the main register set; return what is left in D (the mask). */
static uchar plot(uchar b, uchar c)
{
    static int hl;
    static uchar rb, rdd;
    plot_flags(b, c, flagsp, &hl, &rb, &rdd);
    return rdd;
}

/* 0xFED8: a copy of the ROM's DRAW-LINE (0x24BA). b = |dy|, c = |dx|,
 * d = the y step, e = the x step, from COORDS. A step of 255 moves up or
 * right, 1 down or left. It plots every pixel it steps to but does not move
 * COORDS. A line that runs into the attributes or off the left or right edge
 * of a row abandons the whole shape it belongs to. */
static void draw_line(uchar b, uchar c, uchar d, uchar e)
{
    uchar l, h, a, cc, sd, se, xd, xe, dcount;
    int cy;

    if (c < b)
    {
	l = c;
	sd = d; se = e;		/* PUSH DE: the diagonal step */
	xd = d; xe = 0;		/* the straight step */
    }
    else
    {
	if (c == 0)
	    return;
	l = b;
	b = c;
	sd = d; se = e;
	xd = 0; xe = e;
    }
    h = b;
    /* EXX: plot the start twice in the alternate set. */
    plot_flags(rd(COORDY), rd(COORDX), flagsp, &aHL, &aB, &aD);
    plot_flags(rd(COORDY), rd(COORDX), flagsp, &aHL, &aB, &aD);
    aD = (uchar)~aB;
    cy = carry;
    a = (uchar)(b >> 1 | (cy ? 0x80 : 0));	/* RRA */
    dcount = b;
    for (;;)
    {
	int sum = a + l;
	a = (uchar)sum;
	if (sum > 0xFF || a >= h)
	{
	    a = (uchar)(a - h);
	    aB = sd; aC = se;
	}
	else
	{
	    aB = xd; aC = xe;
	}
	cc = a;
	/* Step the address in y. */
	if (aB)
	{
	    uchar hh = (uchar)((aHL >> 8) + aB), ll = (uchar)aHL;
	    if ((hh & 7) == 0)
	    {
		if (!(aB & 0x80))
		{
		    int s = ll + 32;
		    ll = (uchar)s;
		    if (s <= 0xFF)
			hh = (uchar)(hh - 8);
		}
	    }
	    else if ((hh & 7) == 7 && (aB & 0x80))
	    {
		int s = ll - 32;
		ll = (uchar)s;
		if (s >= 0)
		    hh = (uchar)(hh + 8);
	    }
	    aHL = hh << 8 | ll;
	}
	if ((aHL >> 8) >= 0x58)
	    longjmp(shape_abort, 1);
	/* Step in x. */
	if (aC)
	{
	    uchar ll = (uchar)aHL;
	    if (aC & 0x80)
	    {
		int cyo = aD & 1;
		aD = (uchar)(aD >> 1 | cyo << 7);
		if (cyo)
		{
		    ll++;
		    if ((ll & 31) == 0)
			longjmp(shape_abort, 1);
		}
	    }
	    else
	    {
		int cyo = aD >> 7;
		aD = (uchar)(aD << 1 | cyo);
		if (cyo)
		{
		    if ((ll & 31) == 0)
			longjmp(shape_abort, 1);
		    ll--;
		}
	    }
	    aHL = (aHL & 0xFF00) | ll;
	}
	{
	    uchar f = rd(VFLAGS), v = rd(aHL);
	    if (f & 1)
		v ^= aD;
	    else
	    {
		v = (uchar)((v | aD) ^ aD);
		if (!(f & 0x10))
		    v ^= aD;
	    }
	    wr(aHL, v);
	}
	a = cc;
	if (--dcount == 0)
	    break;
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
    uchar b, c, d, e, h, l;
    int hl;
    line_params(&b, &c, &d, &e);
    draw_line(b, 0, 255, e);		/* up the left side */
    d = plot(rd(COORDY), rd(COORDX));
    draw_line(0, c, d, 255);		/* along the bottom */
    hl = rdw(COORDX) + (b << 8 | c);	/* the opposite corner */
    l = (uchar)hl; h = (uchar)(hl >> 8);
    wr(COORDX, l); wr(COORDY, h);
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

/* FP-TO-A: round to the nearest whole number, as INT (v + 0.5). Where the
 * arc's steps come out at exactly a half in doubles, the ROM's own sums fall
 * a hair short of it, so a half rounds toward zero (pictures 29 and 58). */
static int fp_round(double v, int *neg)
{
    double n = floor(v + 0.5), frac = fabs(v - trunc(v));
    if (frac > 0.5 - 1e-7 && frac < 0.5 + 1e-7)
	n = trunc(v);
    *neg = n < 0;
    return (int)fabs(n);
}

/* 0xFE94: draw a line by (dx, dy) from COORDS and move COORDS to its end. */
static void arc_line(double dx, double dy)
{
    int neg, ay, ax;
    uchar ty, tx, sy, sx;
    ay = fp_round(dy, &neg) & 0xFF;
    ty = (uchar)(neg ? rd(COORDY) - ay : rd(COORDY) + ay);
    sy = neg ? 1 : 255;
    ax = fp_round(dx, &neg) & 0xFF;
    tx = (uchar)(neg ? rd(COORDX) - ax : rd(COORDX) + ax);
    sx = neg ? 1 : 255;
    draw_line((uchar)ay, (uchar)ax, sy, sx);
    wr(COORDX, tx);
    wr(COORDY, ty);
}

/* 0xFD6C: an arc from point 2 to point 1 that turns through the angle
 * (ANGLE - 128) / 21 radians. It is a copy of the ROM's DRAW x,y,a
 * (0x2394-0x24B6); the ROM does it in its own floating point, this in
 * doubles, so a point that falls on a half could land a pixel off. */
static void shape_arc(void)
{
    double X, Y, G, s, Z, m0, m1, m2, m3, m4, f, u, v, ang, xe, ye, xf, yf;
    int a, neg, steps;

    flagsp = rdw(SYSIY) + 5;
    wr(COORDX, rd(P2X));
    wr(COORDY, rd(P2Y));
    plot(rd(P2Y), rd(P2X));
    X = (double)rd(P1X) - rd(P2X);
    Y = (double)rd(P1Y) - rd(P2Y);
    G = ((double)rd(ANGLE) - 128) / 21;

    s = sin(G / 2);
    if (s == 0)
    {
	arc_line(X, Y);
	return;
    }
    Z = fabs((fabs(X) + fabs(Y)) / s);
    if (Z < 1)
    {
	arc_line(X, Y);
	return;
    }
    /* CD-PRMS1 (0x247D) in the ROM: the number of steps and the rotation. */
    a = fp_round(fabs(G * sqrt(Z) / 2), &neg);
    if (a > 255)
	a = 252;
    else
    {
	a = (a & 0xFC) + 4;
	if (a > 255)
	    a = 252;
    }
    m0 = G / a;
    m4 = sin(m0);
    m1 = sin(m0 / 2);
    m3 = 1 - 2 * m1 * m1;

    f = m1 / s;
    u = X * f;
    v = Y * f;
    ang = (G - m0) / 2;
    m1 = u * cos(ang) + v * sin(ang);
    m2 = v * cos(ang) - u * sin(ang);
    if (fabs(m1) + fabs(m2) < 1)
    {
	arc_line(X, Y);
	return;
    }
    xf = rd(P2X);
    yf = rd(P2Y);
    xe = X + xf;
    ye = Y + yf;
    steps = a;
    while (--steps)
    {
	xf += m1;
	yf += m2;
	arc_line(xf - rd(COORDX), yf - rd(COORDY));
	if (steps > 1)
	{
	    double n1 = m1 * m3 - m2 * m4;
	    m2 = m1 * m4 + m2 * m3;
	    m1 = n1;
	}
    }
    arc_line(xe - rd(COORDX), ye - rd(COORDY));
}

/* Run a shape; a line that runs off the screen ends it there (0xFF77). */
static void run_shape(void (*shape)(void))
{
    if (!setjmp(shape_abort))
	shape();
    flagsp = VFLAGS;
}

/* 0xF8FA: flood-fill from point 1 with the pattern of command `cmd`,
 * laying the fill attribute on every cell it touches. The fill is bounded by
 * a copy of the picture in the bottom half of the screen, where it marks
 * the pixels it has been to. */
static void fill(int cmd)
{
    static unsigned short stack[0x8000];
    int sp = 0, i, hl, pat;
    uchar b, c, d, e, m;
    int aHLf;
    uchar aBf, aCf, aDf, aEf;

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
    wrw(FPAT, pat);

    c = rd(P1X);
    b = (uchar)(rd(P1Y) - 96);
    hl = pix_addr(b, c, &d);
    if (d & rd(hl))
	return;
    stack[sp++] = 254 << 8;
    goto seed;

pop:
    for (;;)
    {
	unsigned short bc = stack[--sp];
	b = (uchar)(bc >> 8);
	c = (uchar)bc;
	if (b == 254)
	    return;
	if (b < 96)
	    break;
    }
seed:
    hl = pix_addr(b, c, &d);
    /* Run right to the edge of this span. */
    while (!(d & rd(hl)))
    {
	c++;
	m = d & 1;
	d = (uchar)(d >> 1 | m << 7);
	if (!m)
	    continue;
	hl++;
	if (c == 0)
	    break;
    }
    e = 0;
    c--;
    m = d >> 7;
    d = (uchar)(d << 1 | m);
    if (m)
	hl--;
    wrw(FROW, hl);
    {
	int up = hl - 0x100, down = hl + 0x100;
	if (((up >> 8) & 7) == 7)
	    up = scr_addr((uchar)(b + 1), c);
	wrw(FROW + 2, up);
	if (((down >> 8) & 7) == 0)
	    down = scr_addr((uchar)(b - 1), c);
	wrw(FROW + 4, down);
    }
    /* The alternate set: the screen pixel, its attribute and the pattern. */
    aBf = (uchar)(b + 96);
    aCf = c;
    {
	int pp = (pat & 0xFF00) | (uchar)(pat + ((uchar)~aBf & 7));
	aEf = rd(pp);
	if (rd(VFLAGS) & 0x10)
	    aEf = (uchar)~aEf;
    }
    aHLf = scr_addr(aBf, aCf);
    {
	int attr = (0x58 | ((aHLf >> 11) & 3)) << 8 | (aHLf & 0xFF);
	aBf = (uchar)(attr >> 8);
	aCf = (uchar)attr;
    }
    aDf = rd(VATTR);
    goto fillpix;

    for (;;)
    {
	/* 0xF96C: one pixel left. */
	if (c == 0)
	    goto pop;
	c--;
	m = d >> 7;
	d = (uchar)(d << 1 | m);
	if (m)
	{
	    for (i = 0; i < 3; i++)
		wr(FROW + 2 * i, rd(FROW + 2 * i) - 1);
	    aHLf = (aHLf & 0xFF00) | (uchar)(aHLf - 1);
	    aCf--;
	}
fillpix:
	hl = rdw(FROW);
	if (d & rd(hl))
	    goto pop;
	wr(hl, d | rd(hl));
	wr(aHLf, (d & aEf) | rd(aHLf));
	wr(aBf << 8 | aCf, aDf);
	/* Seed the row above and the row below at the start of each run. */
	hl = rdw(FROW + 2);
	if (!(e & 1))
	{
	    if (!(d & rd(hl)))
	    {
		stack[sp++] = (unsigned short)((uchar)(b + 1) << 8 | c);
		e |= 1;
	    }
	}
	else if (d & rd(hl))
	    e &= ~1;
	hl = rdw(FROW + 4);
	if (!(e & 2))
	{
	    if (!(d & rd(hl)))
	    {
		stack[sp++] = (unsigned short)((uchar)(b - 1) << 8 | c);
		e |= 2;
	    }
	}
	else if (d & rd(hl))
	    e &= ~2;
	if (!(d & 1))
	    continue;
	/* 0xF9B4: at the right of a byte, fill the whole byte at once if the
	 * rows either side are all clear or all set and the byte is empty. */
	{
	    uchar v = rd(hl);
	    if (v != 0 && v != 0xFF)
		continue;
	    v = rd(rdw(FROW + 2));
	    if (v != 0 && v != 0xFF)
		continue;
	    hl = rdw(FROW);
	    if (rd(hl) >> 1)
		continue;
	    wr(hl, 0xFF);
	    wr(aHLf, aEf);
	    c &= 0xF8;
	    d = 0x80;
	}
	if (sp >= (int)(sizeof stack / sizeof stack[0]) - 4)
	    return;	/* cannot happen on a 96-row area; guard all the same */
    }
}

static void draw_record(void);

/* 0xF867: run one command; ix points just past its byte. */
static int ix;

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
    case 8:	/* a block of attributes, `rows` by `width`, from point 1 */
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
	return;
    }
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
    case 24:	/* repeat a shape */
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
	return;
    }
    case 25:	/* include another picture */
    {
	uchar n = rd(ix);
	int saved = rdw(PICNUM), sx = ix;
	if (n == (uchar)saved)
	{
	    ix++;
	    return;
	}
	wr(PICNUM, n);
	wr(NESTED, 1);
	draw_record();
	ix = sx;
	wrw(PICNUM, saved);
	wrw(XOFF, 0);
	wr(NESTED, 0);
	ix++;
	return;
    }
    case 10:
    {
	int hl = rdw(CHARS);
	uchar n = rd(ix++);
	while (--n)
	    hl += 8;
	wrw(PATF, hl);
	return;
    }
    case 26:
	wr(CHARS, rd(ix++));
	wr(CHARS + 1, rd(ix++));
	return;
    case 31:
	wr(0x5C48, rd(ix++));	/* BORDCR; the border itself is not shown */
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
    if (cmd >= 46)	/* a point: y from the command, x from the next byte */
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
	memset(&vm[0x5980], rd(ATTR_P), 384);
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

/* Whether a picture record starts at `a` and the chain to it stays below
 * the engine. */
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

int vises_detect(void)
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

int vises_render(int pic, uchar *scr)
{
    load_memory();
    if (vstate_valid)
	memcpy(&vm[0xFFBE], vstate, sizeof vstate);
    if (pic < 0 || pic >= record_count())
	return 0;

    /* 0xF7B2: the outer call's set-up. */
    memset(&vm[0x4000], 0, 0x1800);
    memset(&vm[0x5800], 0x38, 384);
    memset(&vm[0x5980], 0x09, 384);
    wr(P1X, 0); wr(P1Y, 0x8F);
    wr(P2X, 0xFF); wr(P2Y, 0x8F);
    wr(VFLAGS, 0);
    wrw(XOFF, 0);
    wr(VATTR, 0x2C);
    wrw(SYSIY, 0x5C3A);
    wr(NESTED, 0);
    wr(PICNUM, (uchar)pic);
    flagsp = VFLAGS;

    draw_record();

    memcpy(vstate, &vm[0xFFBE], sizeof vstate);
    vstate_valid = 1;
    memcpy(scr, &vm[0x4000], 6912);
    return 1;
}

void vises_reset(void)
{
    vstate_valid = 0;
}
