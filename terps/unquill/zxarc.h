/* The ZX Spectrum ROM's DRAW x,y,a and CIRCLE, done in a port of the ROM's
 * floating point calculator so that every pixel lands where the ROM puts
 * it. For the picture engines whose games call those routines, or carry a
 * copy of them. */

#ifndef ZXARC_H
#define ZXARC_H

/* A number as the ROM's calculator holds it: five bytes. */
typedef struct
{
    unsigned char b[5];
} zxnum;

/* What an engine lends the routines: its screen and its pen. */
struct zxarc_host
{
    /* COORDS, where the pen is */
    unsigned char (*coord_x)(void);
    unsigned char (*coord_y)(void);
    /* Draw a line from the pen, x across and y up, or down and to the left
     * where minus_x and minus_y are set, and leave the pen at its end.
     * `overflow` is set where a distance did not fit in a byte (x or y is
     * then only its low byte): the ROM stops with an error there. */
    void (*line)(unsigned char x, int minus_x, unsigned char y, int minus_y,
	int overflow);
    /* For circles only, and NULL in an engine that never calls
     * zxarc_circle(): plot a point, and move the pen without drawing */
    void (*plot)(unsigned char x, unsigned char y);
    void (*move)(unsigned char x, unsigned char y);
};

/* A whole number from -65535 to 65535, and the sums that a game does to
 * make an angle. A sum that the ROM would stop at with an error is 0. */
zxnum zxnum_int(int n);
zxnum zxnum_sub(zxnum a, zxnum b);
zxnum zxnum_mul(zxnum a, zxnum b);
zxnum zxnum_div(zxnum a, zxnum b);
extern const zxnum zxnum_pi_2;	/* a quarter turn in radians */

/* DRAW x,y,angle: an arc from the pen to a point (x, y) away from it that
 * turns through `angle` radians. Returns 0 if the ROM would have stopped
 * with an error before it was done. */
int zxarc_draw(const struct zxarc_host *h, zxnum x, zxnum y, zxnum angle);

/* CIRCLE x,y,radius. Returns 0 as zxarc_draw does. */
int zxarc_circle(const struct zxarc_host *h, zxnum x, zxnum y, zxnum radius);

#endif
