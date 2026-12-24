/* strumpf.c: Die Strumpfovi's pictures.
 *
 * Die Strumpfovi (and its Slovenian version, Smrkci) draw their pictures with
 * their own code in a modified runner, not The Illustrator. The routine (0x6230
 * on the tape) runs when the location changes: it clears the picture's
 * attributes, then takes the location's picture from a table of words (0 for
 * none) and unpacks it into a 144x80 pixel box at character rows 1-10, columns
 * 1-18, inside a frame that the loading screen draws and an interrupt routine
 * keeps cycling through colours.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <string.h>

#include "unquill.h"
#include "decompressz80.h"
#include "picture.h"

#define STRUMPF_PIC_H 96	/* the frame and picture fill the top 12 rows */

/* The address of the picture table, found from the routine's
 * LD HL,(table); ADD HL,BC; ADD HL,BC; LD E,(HL); INC HL; LD D,(HL);
 * LD A,E; OR D; JR Z,..; EX DE,HL; LD BC,0xA708; AND A; LD D,0.
 * 0 if the game doesn't have it. */
static ushort strumpf_table(void)
{
    static const uchar pat[] = { 0x09, 0x09, 0x5E, 0x23, 0x56, 0x7B, 0xB2, 0x28,
	0, 0xEB, 0x01, 0x08, 0xA7, 0x16, 0x00 };
    unsigned start = mem_base > 0x5C00 ? mem_base : 0x5C00;
    unsigned end = 0x8000, i;
    const uchar *p, *stop;

    /* Read zxmemory itself, not through zmem(): this runs at every
     * location's picture, and a byte at a time it cost more than drawing
     * the picture. The pattern's last byte must lie in what was loaded. */
    if (end + 2 + sizeof pat > MEM_END)
	end = MEM_END > 2 + sizeof pat ? (unsigned)(MEM_END - 2 - sizeof pat) : 0;
    if (start >= end)
	return 0;
    p = zxmemory + start;
    stop = zxmemory + end;
    while ((p = memchr(p, 0x2A, (size_t)(stop - p))) != NULL)
    {
	for (i = 0; i < sizeof pat; i++)
	    if (i != 8 && p[3 + i] != pat[i])
		break;
	if (i == sizeof pat)
	    return zword(zword((ushort)(p - zxmemory + 1)));
	p++;
    }
    return 0;
}

/* The frame round the picture, as the loading screen draws it: a rounded
 * band of pixels round the edge of character rows 0-11, columns 0-19, the
 * same at the top and bottom, narrower at the sides in three places. Its
 * colours are those of one moment of the interrupt routine's cycle: a
 * repeating run of red to white round the 60 border cells. */
static void strumpf_frame(uchar *scr)
{
    static const uchar top_mid[4] = { 0xFC, 0x3F, 0xFF, 0xFF };
    int r, c, i;

    for (r = 0; r < 8; r++)
	for (c = 0; c < 20; c++)
	{
	    uchar v;
	    if (r < 2)
		v = 0;
	    else if (r == 2)
		v = c == 0 ? 0x1F : c == 19 ? 0xF8 : top_mid[(c - 1) & 3];
	    else if (r < 7)
		v = c == 0 ? 0x3F : c == 19 ? 0xFC : 0xFF;
	    else
		v = c == 0 ? 0x3E : c == 19 ? 0x7C : 0;
	    scr[ZXBitmapOffset(r, c)] = v;
	    scr[ZXBitmapOffset(STRUMPF_PIC_H - 1 - r, c)] = v;
	}
    for (r = 8; r < STRUMPF_PIC_H - 8; r++)
    {
	int narrow = (r + 18) % 32 < 4;	/* rows 14-17, 46-49, 78-81 */
	scr[ZXBitmapOffset(r, 0)] = narrow ? 0x1E : 0x3E;
	scr[ZXBitmapOffset(r, 19)] = narrow && r != 49 ? 0x78 : 0x7C;
    }

    /* Clockwise from the top left corner. */
    for (i = 0; i < 60; i++)
    {
	uchar a = (uchar)(2 + (i + 5) % 6);
	if (i < 20)
	    r = 0, c = i;
	else if (i < 31)
	    r = i - 19, c = 19;
	else if (i < 50)
	    r = 11, c = 49 - i;
	else
	    r = 60 - i, c = 0;
	scr[ZX_BITMAP_SIZE + r * 32 + c] = a;
    }
}

/* Draw location `loc`'s picture and its frame into `scr`, a ZX_SCREEN_SIZE
 * display file, the rest of which is cleared. A location with no picture
 * shows an empty black box, as the game leaves it. *paper is 0, black.
 * Returns 0 if the game doesn't draw pictures this way. */
static int strumpf_render(uchar loc, uchar *scr, int *paper)
{
    ushort table = strumpf_table(), p;
    int y, x, n, row, col;

    *paper = 0;
    if (!table || loc >= nloc)
	return 0;
    memset(scr, 0, ZX_SCREEN_SIZE);
    strumpf_frame(scr);
    p = zword((ushort)(table + 2 * loc));
    if (!p)
	return 1;
    /* The table has fewer entries than the game has locations, and the
     * words after it are not pictures. */
    if (p < 0x5C00)
	return 0;

    /* The bitmap, row by row from the top, 18 bytes to a row. A 0 byte is
     * followed by a count of 0 bytes to write. */
    n = 0;
    for (y = 8; y < 88; y++)
	for (x = 1; x <= 18; x++)
	{
	    uchar b = 0;
	    if (n)
		n--;
	    else
	    {
		if (p >= 0xFFFF)
		    return 1;
		if ((b = zmem(p++)) == 0)
		    n = (zmem(p++) - 1) & 0xFF;
	    }
	    scr[ZXBitmapOffset(y, x)] = b;
	}

    /* The attributes, as (attribute, count) pairs, written backwards from
     * the bottom right cell. A count of 0 is 256. */
    row = 10;
    col = 18;
    for (;;)
    {
	uchar a, c;
	if (p >= 0xFFFF)
	    return 1;
	a = zmem(p);
	c = zmem((ushort)(p + 1));
	p += 2;
	do
	{
	    scr[ZX_BITMAP_SIZE + row * 32 + col] = a;
	    if (--col == 0)
	    {
		col = 18;
		if (--row == 0)
		    return 1;
	    }
	} while (--c);
    }
}

/* Whether the game draws its pictures this way. */
static int strumpf_detect(void)
{
    return strumpf_table() != 0;
}

const struct picture_engine strumpf_engine = {
    strumpf_detect, strumpf_render, STRUMPF_PIC_H, 1, NULL
};
