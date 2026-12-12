/* The ZX Spectrum ROM's DRAW x,y,a and CIRCLE, in the ROM's own arithmetic.
 *
 * The ROM draws an arc as a run of short straight lines, and works out
 * where each one ends with its floating point calculator: five byte
 * numbers, a 32 bit mantissa, and sines, cosines and square roots made
 * from Chebyshev series. Each line's distances are rounded to whole
 * pixels, and now and then a distance comes out at a half, give or take
 * the last bit of the mantissa. Which way it then rounds depends on that
 * last bit, so the same sums done in doubles put the odd pixel somewhere
 * else. This is the calculator's arithmetic, then, with its rounding and
 * its quirks, so that the pictures come out as they do on a Spectrum.
 *
 * The ROM's calculator is a stack machine with six memories, and its
 * routines are programs for it. Here they are ordinary expressions that do
 * the same operations on the same numbers, in the same order where the
 * order matters. The addresses in the comments are the routines' in the
 * 48K ROM. */

#include <setjmp.h>
#include <stdint.h>
#include <string.h>

#include "zxarc.h"

typedef unsigned char uchar;

static const struct zxarc_host *host;
static jmp_buf failed;		/* where the ROM would report an error */

static const zxnum num_zero = { { 0x00, 0x00, 0x00, 0x00, 0x00 } };
static const zxnum num_one = { { 0x00, 0x00, 0x01, 0x00, 0x00 } };
static const zxnum num_half = { { 0x80, 0x00, 0x00, 0x00, 0x00 } };
const zxnum zxnum_pi_2 = { { 0x81, 0x49, 0x0F, 0xDA, 0xA2 } };

static void fail(void)
{
    longjmp(failed, 1);
}

/* ------------------------------------------------------------------ */
/* Numbers                                                            */
/* ------------------------------------------------------------------ */

/* A number is five bytes. With a first byte other than 0 it is floating
 * point: the first byte is the exponent plus 0x80, the other four the
 * mantissa, whose top bit is always 1 and so holds the sign instead. With
 * a first byte of 0 it is a whole number from -65535 to 65535: a sign byte
 * (0 or 0xFF), then the low and the high byte in two's complement. */

/* 0x34E9, TEST-ZERO (it does not look at the last byte). */
static int is_zero(zxnum n)
{
    return !(n.b[0] | n.b[1] | n.b[2] | n.b[3]);
}

static int is_negative(zxnum n)
{
    return n.b[1] >> 7;
}

static int is_positive(zxnum n)
{
    return !is_zero(n) && !is_negative(n);
}

/* 0x2D7F, INT-FETCH: the size of a whole number, and its sign byte. */
static unsigned int_fetch(const uchar *n, uchar *sign)
{
    uchar c = n[1];
    unsigned e = (unsigned)((uchar)(n[2] ^ c) - c);
    unsigned d = ((n[3] + c + ((e >> 8) & 1)) & 0xFF) ^ c;

    *sign = c;
    return d << 8 | (e & 0xFF);
}

/* 0x2D8E, INT-STORE. */
static void int_store(uchar *n, unsigned de, uchar c)
{
    unsigned e = (unsigned)((uchar)((de & 0xFF) ^ c) - c);

    n[0] = 0;
    n[1] = c;
    n[2] = (uchar)e;
    n[3] = (uchar)((((de >> 8) + c + ((e >> 8) & 1)) & 0xFF) ^ c);
    n[4] = 0;
}

zxnum zxnum_int(int n)
{
    zxnum v;

    int_store(v.b, (unsigned)(n < 0 ? -n : n) & 0xFFFF, n < 0 ? 0xFF : 0);
    return v;
}

/* 0x3297, RE-STACK: a whole number into floating point. */
static zxnum re_stack(zxnum x)
{
    uchar *n = x.b, c, exponent;
    unsigned hl;

    if (n[0])
	return x;
    hl = int_fetch(n, &c);
    if (!hl)
	return num_zero;
    for (exponent = 0x90; !(hl & 0x8000); exponent--)
	hl <<= 1;
    n[0] = exponent;
    n[1] = (uchar)(((hl >> 8) & 0x7F) | (c & 1) << 7);
    n[2] = (uchar)hl;
    n[3] = n[4] = 0;
    return x;
}

static uint32_t mantissa(const uchar *n)
{
    return (uint32_t)(n[1] | 0x80) << 24 | (uint32_t)n[2] << 16
	| (uint32_t)n[3] << 8 | n[4];
}

/* 0x315E, NEAR-ZERO and ZERO-RSLT: a number too small to hold becomes
 * nothing, or at the very edge the smallest number there is. */
static void underflow(uchar *n, int smallest)
{
    uchar sign = n[1] & 0x80;

    memset(n, 0, 5);
    if (smallest)
    {
	n[0] = 1;
	n[1] = sign;
    }
}

/* 0x3155, TEST-NORM, to the end of the arithmetic: make a number of the
 * mantissa m with the sign already in n[1], the exponent in n[0] and a
 * fifth byte of mantissa in a. */
static void finish(uchar *n, uint32_t m, unsigned a, int underflowed)
{
    int count;

    if (underflowed)
    {
	underflow(n, !n[0] && m >> 31);
	return;
    }
    for (count = 32; !(m >> 31); )
    {
	unsigned top = a >> 7;

	a = ((a << 1) | top) & 0xFF;
	m = (m << 1) | top;
	if (--n[0] == 0)
	{
	    underflow(n, (int)(m >> 31));
	    return;
	}
	if (--count == 0)
	{
	    underflow(n, 0);
	    return;
	}
    }
    if ((a & 0x80) && ++m == 0)	/* round up */
    {
	m = 0x80000000;
	if (++n[0] == 0)
	    fail();
    }
    n[1] = (uchar)(((m >> 24) & 0x7F) | (n[1] & 0x80));
    n[2] = (uchar)(m >> 16);
    n[3] = (uchar)(m >> 8);
    n[4] = (uchar)m;
}

/* 0x2F9B, PREP-ADD: the mantissa of a floating point number as a signed
 * number. */
static int64_t signed_mantissa(const uchar *n)
{
    int64_t m = mantissa(n);

    if (!n[0])
	return 0;
    return n[1] & 0x80 ? -m : m;
}

/* 0x2FDD, SHIFT-FP: v shifted right by `by` bits and rounded. */
static int64_t shift_fp(int64_t v, int by)
{
    int last;

    if (by == 0)
	return v;
    if (by > 0x20)
	return 0;
    last = (int)((v >> (by - 1)) & 1);
    /* An arithmetic shift, spelt out for compilers that would not */
    v = v < 0 ? ~(~v >> by) : v >> by;
    if (last && ((v + 1) & 0xFFFFFFFFLL) == 0)
	return 0;
    return v + last;
}

/* 0x3014, addition. */
static zxnum add(zxnum a, zxnum b)
{
    uchar *x = a.b, *y = b.b;
    int64_t first, second, sum;
    uint32_t m;

    if (!(x[0] | y[0]))		/* two whole numbers */
    {
	unsigned lo = (x[2] | (unsigned)x[3] << 8) + (y[2] | (unsigned)y[3] << 8);
	unsigned sign = (x[1] + y[1] + (lo >> 16)) & 0xFF;

	if (sign == 0 || sign == 0xFF)	/* and the sum is one as well */
	{
	    x[1] = (uchar)sign;
	    x[2] = (uchar)lo;
	    x[3] = (uchar)(lo >> 8);
	    return a;
	}
    }
    a = re_stack(a);
    b = re_stack(b);
    first = signed_mantissa(x);
    second = signed_mantissa(y);
    if (x[0] <= y[0])
    {
	first = shift_fp(first, y[0] - x[0]);
	x[0] = y[0];
    }
    else
	second = shift_fp(second, x[0] - y[0]);
    sum = first + second;
    if (((sum >> 32) ^ (sum >> 33)) & 1)	/* a bit too many */
    {
	sum = shift_fp(sum, 1);
	if (++x[0] == 0)
	    fail();
    }
    m = (uint32_t)sum;
    x[1] = 0;
    if (sum < 0)
    {
	x[1] = 0x80;
	m = 0 - m;
	if (m == 0)
	{
	    m = 0x80000000;
	    if (++x[0] == 0)
		fail();
	}
    }
    finish(x, m, 0, 0);
    return a;
}

/* 0x313D, DIVN-EXPT: the end of both multiplication and division, where
 * the exponent is checked and stored. */
static void finish_product(uchar *x, uint32_t m, unsigned guard, int exponent)
{
    if (exponent > 0x100 || (exponent == 0x100 && m >> 31))
	fail();
    x[0] = (uchar)exponent;
    finish(x, m, guard, exponent <= 0);
}

/* 0x30CA, multiply. */
static zxnum mul(zxnum a, zxnum b)
{
    uchar *x = a.b, *y = b.b;
    uint64_t product;
    int exponent;

    if (!(x[0] | y[0]))		/* two whole numbers */
    {
	uchar sx, sy;
	uint32_t p = (uint32_t)int_fetch(x, &sx) * int_fetch(y, &sy);

	if (p <= 0xFFFF)
	{
	    int_store(x, p, p ? sx ^ sy : 0);
	    return a;
	}
    }
    a = re_stack(a);
    b = re_stack(b);
    if (is_zero(a))
	return a;
    if (is_zero(b))
	return num_zero;
    product = (uint64_t)mantissa(x) * mantissa(y);
    exponent = x[0] + y[0] - 0x80;
    x[1] ^= y[1];
    finish_product(x, (uint32_t)(product >> 32),
	(unsigned)(product >> 24) & 0xFF, exponent);
    return a;
}

/* 0x31AF, division. It works out 34 bits of the quotient, the last
 * without moving on a place first, as the ROM does. */
static zxnum divide(zxnum a, zxnum b)
{
    uchar *x = a.b, *y = b.b;
    uint32_t hl, de, q = 0;
    unsigned bit = 0, last;
    int i;

    a = re_stack(a);
    b = re_stack(b);
    if (is_zero(b))
	fail();
    if (is_zero(a))
	return a;
    hl = mantissa(x);
    de = mantissa(y);
    for (i = 0; i < 32; i++)
    {
	/* Take the divisor away if it will go, as it does when a bit has
	 * just been moved out of the top */
	bit = bit || hl >= de;
	if (bit)
	    hl -= de;
	q = (q << 1) | bit;
	bit = hl >> 31;
	hl <<= 1;
    }
    bit = bit || hl >= de;
    if (bit)
	hl -= de;
    last = hl >= (uint64_t)de + bit;
    x[1] ^= y[1];
    finish_product(x, q, bit << 7 | last << 6, x[0] - y[0] + 0x81);
    return a;
}

/* 0x3214, truncate: toward zero, into a whole number if it fits. */
static zxnum truncate(zxnum x)
{
    uchar *n = x.b;
    unsigned exponent = n[0];

    if (exponent == 0)
	return x;
    if (exponent < 0x81)
	return num_zero;
    if (exponent == 0x91 && n[1] == 0x80 && !(n[2] | (n[3] & 0x80)))
    {
	x = num_zero;		/* -65536, which has a form of its own */
	n[1] = 0xFF;
    }
    else if (exponent < 0x91)
	int_store(n, ((unsigned)(n[1] | 0x80) << 8 | n[2]) >> (0x90 - exponent),
	    n[1] & 0x80 ? 0xFF : 0);
    else if (exponent < 0xA0)	/* 0x3272, NIL-BYTES */
    {
	unsigned low = (n[3] << 8 | n[4]) & (0xFFFF << (0xA0 - exponent));

	n[3] = (uchar)(low >> 8);
	n[4] = (uchar)low;
    }
    return x;
}

/* 0x346A, abs, and 0x346E, negate. */
static zxnum with_sign(zxnum x, int make_positive)
{
    uchar *n = x.b, c;
    unsigned de;

    if (!make_positive && is_zero(x))
	return x;
    if (n[0])
	n[1] = make_positive ? n[1] & 0x7F : n[1] ^ 0x80;
    else
    {
	de = int_fetch(n, &c);
	int_store(n, de, make_positive ? 0 : (uchar)~c);
    }
    return x;
}

static zxnum absolute(zxnum x) { return with_sign(x, 1); }
static zxnum negate(zxnum x) { return with_sign(x, 0); }
static zxnum sub(zxnum a, zxnum b) { return add(a, negate(b)); }

/* 0x36AF, int: the whole number below. */
static zxnum int_below(zxnum x)
{
    zxnum whole = truncate(x);

    if (!is_negative(x) || is_zero(sub(x, whole)))
	return whole;
    return sub(whole, num_one);
}

/* 0x2DA2, FP-TO-BC: a number rounded to the nearest whole number. Returns
 * its size; `minus` is for its sign and `carry` for one that is too big to
 * be a whole number. */
static unsigned fp_to_bc(zxnum x, int *minus, int *carry)
{
    uchar c;
    unsigned bc;

    if (x.b[0])
	x = int_below(add(x, num_half));
    bc = int_fetch(x.b, &c);
    *carry = x.b[0] != 0;
    *minus = c >> 7;
    return bc;
}

/* 0x2DD5, FP-TO-A. */
static uchar fp_to_a(zxnum x, int *minus, int *carry)
{
    unsigned bc = fp_to_bc(x, minus, carry);

    if (bc >> 8)
	*carry = 1;
    return (uchar)bc;
}

/* ------------------------------------------------------------------ */
/* Functions                                                          */
/* ------------------------------------------------------------------ */

/* 0x3449, the series generator: a sum of Chebyshev polynomials of x. */
static zxnum series(zxnum x, const zxnum *constants, int count)
{
    zxnum twice = add(x, x), b = num_zero, b1 = num_zero, b2 = num_zero;
    int i;

    for (i = 0; i < count; i++)
    {
	b2 = b1;
	b1 = b;
	b = add(sub(mul(b1, twice), b2), constants[i]);
    }
    return sub(b, b2);
}

/* 0x3783, get-argt: an angle brought into the range the sine series takes.
 * `past_quarter` is for what COS needs to know. */
static zxnum get_argt(zxnum x, int *past_quarter)
{
    static const zxnum one_over_2pi = { { 0x7E, 0x22, 0xF9, 0x83, 0x6E } };
    zxnum turns = mul(x, one_over_2pi), y, z;

    y = sub(turns, int_below(add(turns, num_half)));
    y = add(y, y);
    y = add(y, y);
    z = sub(absolute(y), num_one);
    *past_quarter = is_positive(z);
    if (!*past_quarter)
	return y;
    z = sub(z, num_one);
    return is_negative(y) ? z : negate(z);
}

/* 0x37B7, the end of both SIN and COS. */
static zxnum sine_series(zxnum w)
{
    static const zxnum constants[6] = {
	{ { 0x64, 0xE6, 0x00, 0x00, 0x00 } },
	{ { 0x6C, 0x1F, 0x0B, 0x00, 0x00 } },
	{ { 0x73, 0x8F, 0x38, 0xEE, 0x00 } },
	{ { 0x79, 0x15, 0x63, 0xBB, 0x23 } },
	{ { 0x7E, 0x92, 0x0D, 0xCD, 0xED } },
	{ { 0x81, 0x23, 0x5D, 0x1B, 0xEA } },
    };
    zxnum square = mul(w, w);

    return mul(w, series(sub(add(square, square), num_one), constants, 6));
}

/* 0x37B5, sin. */
static zxnum sine(zxnum x)
{
    int past_quarter;

    return sine_series(get_argt(x, &past_quarter));
}

/* 0x37AA, cos. */
static zxnum cosine(zxnum x)
{
    int past_quarter;
    zxnum w = sub(absolute(get_argt(x, &past_quarter)), num_one);

    return sine_series(past_quarter ? w : negate(w));
}

/* 0x3713, ln. */
static zxnum ln(zxnum x)
{
    static const zxnum constants[12] = {
	{ { 0x61, 0xAC, 0x00, 0x00, 0x00 } },
	{ { 0x64, 0x09, 0x00, 0x00, 0x00 } },
	{ { 0x66, 0xDA, 0xA5, 0x00, 0x00 } },
	{ { 0x69, 0x30, 0xC5, 0x00, 0x00 } },
	{ { 0x6C, 0x90, 0xAA, 0x00, 0x00 } },
	{ { 0x6E, 0x70, 0x6F, 0x61, 0x00 } },
	{ { 0x71, 0xCB, 0xDA, 0x96, 0x00 } },
	{ { 0x74, 0x31, 0x9F, 0xB4, 0x00 } },
	{ { 0x77, 0xA0, 0xFE, 0x5C, 0xFC } },
	{ { 0x7A, 0x1B, 0x43, 0xCA, 0x36 } },
	{ { 0x7D, 0xA7, 0x9C, 0x7E, 0x5E } },
	{ { 0x80, 0x6E, 0x23, 0x80, 0x93 } },
    };
    static const zxnum n0_8 = { { 0x80, 0x4C, 0xCC, 0xCC, 0xCD } };
    static const zxnum ln_2 = { { 0x80, 0x31, 0x72, 0x17, 0xF8 } };
    static const zxnum n2_5 = { { 0x82, 0x20, 0x00, 0x00, 0x00 } };
    zxnum exponent, d;

    x = re_stack(x);
    if (!is_positive(x))
	fail();
    /* x as a power of two times a number from 0.8 to 1.6 */
    exponent = sub(zxnum_int(x.b[0]), zxnum_int(0x80));
    x.b[0] = 0x80;
    if (!is_positive(sub(x, n0_8)))
    {
	exponent = sub(exponent, num_one);
	x.b[0]++;
    }
    d = sub(sub(x, num_half), num_half);
    return add(mul(exponent, ln_2),
	mul(d, series(sub(mul(d, n2_5), num_half), constants, 12)));
}

/* 0x36C4, exp. */
static zxnum exponential(zxnum x)
{
    static const zxnum constants[8] = {
	{ { 0x63, 0x36, 0x00, 0x00, 0x00 } },
	{ { 0x68, 0x65, 0x66, 0x00, 0x00 } },
	{ { 0x6D, 0x78, 0x65, 0x40, 0x00 } },
	{ { 0x72, 0x60, 0x32, 0xC9, 0x00 } },
	{ { 0x77, 0x21, 0xF7, 0xAF, 0x24 } },
	{ { 0x7B, 0x2F, 0xB0, 0xB0, 0x14 } },
	{ { 0x7E, 0x7E, 0xBB, 0x94, 0x58 } },
	{ { 0x81, 0x3A, 0x7E, 0xF8, 0xCF } },
    };
    static const zxnum one_over_ln_2 = { { 0x81, 0x38, 0xAA, 0x3B, 0x29 } };
    zxnum whole, part;
    int minus, carry;
    unsigned power;

    /* Two to the power of the fraction, then of the whole number */
    x = mul(x, one_over_ln_2);
    whole = int_below(x);
    part = sub(x, whole);
    part = series(sub(add(part, part), num_one), constants, 8);
    power = fp_to_a(whole, &minus, &carry);
    if (!minus)
    {
	if (carry || power + part.b[0] > 0xFF)
	    fail();
	part.b[0] = (uchar)(part.b[0] + power);
    }
    else if (carry || power >= part.b[0])
	return num_zero;
    else
	part.b[0] = (uchar)(part.b[0] - power);
    return part;
}

/* 0x384A, sqr: the ROM does it as x to the power of a half, which is
 * EXP (LN x / 2). */
static zxnum square_root(zxnum x)
{
    return is_zero(x) ? x : exponential(mul(num_half, ln(x)));
}

/* ------------------------------------------------------------------ */
/* DRAW and CIRCLE                                                    */
/* ------------------------------------------------------------------ */

/* How an arc is cut into lines. */
struct arc
{
    unsigned lines;
    zxnum turn;		/* the angle that each line turns through */
    zxnum half_sin;	/* the sine of half of it */
    zxnum cos, sin;	/* the cosine and the sine of all of it */
};

/* 0x24B7, DRAW-LINE, as far as rounding the two distances; the host draws
 * the line. */
static void draw_line(zxnum x, zxnum y)
{
    int minus_x, minus_y, carry_x, carry_y;
    uchar ay = fp_to_a(y, &minus_y, &carry_y);
    uchar ax = fp_to_a(x, &minus_x, &carry_x);

    host->line(ax, minus_x, ay, minus_y, carry_x || carry_y);
}

/* 0x22DC, PLOT. */
static void plot(zxnum x, zxnum y)
{
    int minus, carry_x, carry_y;
    uchar ay = fp_to_a(y, &minus, &carry_y);
    uchar ax = fp_to_a(x, &minus, &carry_x);

    if (carry_x || carry_y)
	fail();
    host->plot(ax, ay);
}

/* 0x247D, CD-PRMS1: from the size of an arc and its angle, the number of
 * lines to draw it with and the angle between them. */
static struct arc arc_parameters(zxnum size, zxnum angle)
{
    static const zxnum two = { { 0x82, 0x00, 0x00, 0x00, 0x00 } };
    struct arc arc;
    zxnum square;
    int minus, carry;
    unsigned lines;

    /* A multiple of four, from 4 to 252 */
    lines = fp_to_a(absolute(divide(angle, divide(two, square_root(size)))),
	&minus, &carry);
    arc.lines = carry || lines >= 0xFC ? 0xFC : (lines & 0xFC) + 4;
    arc.turn = divide(angle, zxnum_int((int)arc.lines));
    arc.sin = sine(arc.turn);
    arc.half_sin = sine(mul(arc.turn, num_half));
    square = mul(arc.half_sin, arc.half_sin);
    arc.cos = negate(sub(add(square, square), num_one));
    return arc;
}

/* 0x2420, DRW-STEPS: the lines of the arc, which ends at (end_x, end_y)
 * and whose first line starts at (x, y) and goes (dx, dy) from there. Each
 * line after it is the one before turned by the arc's angle. The last line
 * goes to where the arc ends, whatever the sums have drifted to. */
static void arc_lines(const struct arc *arc, zxnum end_x, zxnum end_y,
    zxnum x, zxnum y, zxnum dx, zxnum dy)
{
    zxnum across;
    unsigned i;

    for (i = 1; i < arc->lines; i++)
    {
	if (i > 1)
	{
	    zxnum turned = sub(mul(dx, arc->cos), mul(dy, arc->sin));

	    dy = add(mul(dx, arc->sin), mul(dy, arc->cos));
	    dx = turned;
	}
	x = add(x, dx);
	across = sub(x, zxnum_int(host->coord_x()));
	y = add(y, dy);
	draw_line(across, sub(y, zxnum_int(host->coord_y())));
    }
    across = sub(end_x, zxnum_int(host->coord_x()));
    draw_line(across, sub(end_y, zxnum_int(host->coord_y())));
}

/* 0x2394, in DRAW: an arc to (x, y) from the pen that turns through
 * `angle`. */
static void draw(zxnum x, zxnum y, zxnum angle)
{
    struct arc arc;
    zxnum half_sin, size, scale, xs, ys, lean, sin_lean, cos_lean, dx, dy;
    zxnum pen_x, pen_y;

    half_sin = sine(mul(angle, num_half));
    if (is_zero(half_sin))	/* no angle to speak of: a straight line */
    {
	draw_line(x, y);
	return;
    }
    size = absolute(divide(add(absolute(x), absolute(y)), half_sin));
    if (size.b[0] < 0x81)	/* too small to be worth an arc */
    {
	draw_line(x, y);
	return;
    }
    arc = arc_parameters(size, angle);

    /* The first line: the chord made shorter and turned to lean out */
    scale = divide(arc.half_sin, half_sin);
    xs = mul(x, scale);
    ys = mul(y, scale);
    lean = mul(sub(angle, arc.turn), num_half);
    sin_lean = sine(lean);
    cos_lean = cosine(lean);
    dx = add(mul(ys, sin_lean), mul(cos_lean, xs));
    dy = sub(mul(ys, cos_lean), mul(xs, sin_lean));
    if (add(absolute(dy), absolute(dx)).b[0] < 0x81)	/* under a pixel long */
    {
	draw_line(x, y);
	return;
    }

    pen_x = zxnum_int(host->coord_x());
    pen_y = zxnum_int(host->coord_y());
    arc_lines(&arc, add(x, pen_x), add(y, pen_y), pen_x, pen_y, dx, dy);
}

/* 0x232D, in CIRCLE. */
static void circle(zxnum x, zxnum y, zxnum radius)
{
    struct arc arc;
    zxnum full_turn = zxnum_pi_2, chord;
    int minus, carry;
    uchar ax, ay;

    radius = re_stack(absolute(radius));
    if (radius.b[0] < 0x81)	/* a radius under 1: a point */
    {
	plot(x, y);
	return;
    }
    full_turn.b[0] = 0x83;	/* which makes four of them */
    arc = arc_parameters(radius, full_turn);
    chord = mul(radius, arc.half_sin);	/* half of a line's length */
    if (chord.b[0] < 0x80)
    {
	plot(x, y);
	return;
    }

    /* From the right of the circle, and the first line straight up */
    y = sub(y, chord);
    x = add(x, radius);
    chord.b[0]++;
    ax = fp_to_a(x, &minus, &carry);	/* 0x1E94, FIND-INT1 */
    if (carry || minus)
	fail();
    ay = fp_to_a(y, &minus, &carry);
    if (carry || minus)
	fail();
    host->move(ax, ay);
    arc_lines(&arc, x, y, x, y, num_zero, chord);
}

/* ------------------------------------------------------------------ */
/* What the engines call                                              */
/* ------------------------------------------------------------------ */

static zxnum sum(zxnum a, zxnum b, zxnum (*op)(zxnum, zxnum))
{
    if (setjmp(failed))
	return num_zero;
    return op(a, b);
}

zxnum zxnum_sub(zxnum a, zxnum b) { return sum(a, b, sub); }
zxnum zxnum_mul(zxnum a, zxnum b) { return sum(a, b, mul); }
zxnum zxnum_div(zxnum a, zxnum b) { return sum(a, b, divide); }

static int run(const struct zxarc_host *h, zxnum a, zxnum b, zxnum c,
    void (*routine)(zxnum, zxnum, zxnum))
{
    host = h;
    if (setjmp(failed))
	return 0;
    routine(a, b, c);
    return 1;
}

int zxarc_draw(const struct zxarc_host *h, zxnum x, zxnum y, zxnum angle)
{
    return run(h, x, y, angle, draw);
}

int zxarc_circle(const struct zxarc_host *h, zxnum x, zxnum y, zxnum radius)
{
    return run(h, x, y, radius, circle);
}
