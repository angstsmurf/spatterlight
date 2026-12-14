/* glyphs.c: graphics characters, drop capitals and coloured cells as
 * inline pictures, written as TIFFs, with SPATTERLIGHT; glyphs_stub.c is
 * what there is without it.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <zlib.h>

#include "unquill.h"
#include "colours.h"
#include "c64_font.h"
#include "cpc_font.h"
#include "font.h"
#include "glyphs.h"
#include "layout.h"
#include "screen.h"
#include "settings.h"

#ifdef SPATTERLIGHT

/* --- Graphics characters as inline pictures ----------------------------- *
 * The Spectrum prints 128-143 as the ROM's block graphics, quarters of a
 * cell, and 144-164 as user-defined graphics: 8x8 glyphs the game defines,
 * eight bytes each from udgbase (the UDG system variable, or the database), top
 * row first, bit 7 leftmost. The Boggit writes its authors' logo and the
 * first letters of their names with them.
 *
 * Glk draws pictures from files, so each glyph is written as a TIFF, the
 * first time it is wanted, to the end of one temporary file that is kept for
 * the session, and drawn inline in the text: the set pixels in the text's
 * colour, the rest transparent, a square as tall as the font is big. */

#include "gi_blorb.h"

#define GLYPH_FIRST   128
#define GLYPH_COUNT   128	/* the Spectrum's to 208, the C64's to 191, the CPC's to 255 */
#define GLYPH_SCALE   8			/* picture pixels per Spectrum pixel */

static char   glyph_path[1024];
/* The glyphs made so far, in each of the last few text colours they were
 * wanted in: in colour mode a game's graphics come in several inks, and a
 * picture for each is kept, not made again at each change. A colour new
 * to the set takes the place of the oldest. */
#define GLYPH_INKS 8
static glui32 glyph_images[GLYPH_INKS][GLYPH_COUNT];	/* 0: not written yet */
static glui32 glyph_colours[GLYPH_INKS] = {
    0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
    0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF
};
static int glyph_ink = 0, glyph_ink_next = 0;	/* in use; to go next */
#define glyph_image glyph_images[glyph_ink]

/* Drop caps: two glyphs, one above the other, as one picture. */
#define DROPCAP_MAX 16
static struct { uchar top, bottom; glui32 colour, image; } dropcaps[DROPCAP_MAX];
static int ndropcaps = 0;

static void put16(uchar *p, unsigned v) { p[0] = v & 0xFF; p[1] = v >> 8; }
static void put32(uchar *p, glui32 v)
{
    put16(p, v & 0xFFFF);
    put16(p + 2, v >> 16);
}

/* The temporary file the glyphs and coloured cells are written to,
 * glyph_path, made the first time; 0 if it cannot be.
 *
 * The file grows with every glyph drawn, to 0.5 MB in a long game, and is
 * read again whenever a picture in it is shown, so it stays to the end. It
 * goes in the Glk library's temp folder for the session, which glk_exit()
 * removes (and the next session sweeps up after a crash). */
static int glyph_file(void)
{
    const char *folder;
    int fd;

    if (glyph_path[0])
	return 1;
    gettempdir();
    folder = tempdir;
    if (!folder[0])
	return 0;
    if (strlen(folder) + 32 > sizeof(glyph_path))
	return 0;
    strcpy(glyph_path, folder);
    if (folder[strlen(folder) - 1] != '/')
	strcat(glyph_path, "/");
    strcat(glyph_path, "unquillglyphsXXXXXX.tiff");
    fd = mkstemps(glyph_path, 5);
    if (fd < 0)
    {
	glyph_path[0] = '\0';
	return 0;
    }
    close(fd);
    return 1;
}

/* Append the `n` bytes at `data` to the temporary file; 1 and where they
 * start (*offset) if they were written, else 0. */
static int glyph_file_append(const uchar *data, size_t n, glui32 *offset)
{
    FILE *stream = fopen(glyph_path, "ab");
    long start;
    int ok;

    if (!stream)
	return 0;
    fseek(stream, 0, SEEK_END);
    start = ftell(stream);
    ok = start >= 0 && fwrite(data, 1, n, stream) == n;
    if (fclose(stream) != 0 || !ok)
	return 0;
    *offset = (glui32)start;
    return 1;
}

/* A buffer of `skip` zero bytes, then the rows of a `width` by `height`
 * RGBA picture deflated, each pixel a `scale` by `scale` square; *zlen is
 * the deflated length. NULL if out of memory or zlib fails. */
static uchar *tiff_deflate(const uchar *rgba, unsigned width, unsigned height,
			   unsigned scale, size_t skip, size_t *zlen)
{
    enum { CHUNK = 16384 };
    const unsigned W = width * scale, H = height * scale;
    size_t size = skip + CHUNK;
    uchar *out = calloc(1, size), *row = malloc((size_t)W * 4);
    z_stream z;
    unsigned x, y, k;
    int ok = 1;

    memset(&z, 0, sizeof z);
    if (!out || !row || deflateInit(&z, Z_BEST_SPEED) != Z_OK)
    {
	free(out);
	free(row);
	return NULL;
    }
    z.next_out = out + skip;
    z.avail_out = CHUNK;
    for (y = 0; y <= H && ok; y++)
    {
	if (y < H)
	{
	    const uchar *src = rgba + (size_t)(y / scale) * width * 4;

	    for (x = 0; x < width; x++)
		for (k = 0; k < scale; k++)
		    memcpy(row + ((size_t)x * scale + k) * 4, src + (size_t)x * 4, 4);
	    z.next_in = row;
	    z.avail_in = W * 4;
	}
	for (;;)
	{
	    int zr;

	    if (!z.avail_out)
	    {
		uchar *bigger = realloc(out, size * 2);

		if (!bigger)
		{
		    ok = 0;
		    break;
		}
		out = bigger;
		z.next_out = out + size;
		z.avail_out = (uInt)size;
		size *= 2;
	    }
	    zr = deflate(&z, y < H ? Z_NO_FLUSH : Z_FINISH);
	    if (zr == Z_STREAM_END || (y < H && !z.avail_in && z.avail_out))
		break;
	    if (zr != Z_OK && zr != Z_BUF_ERROR)
	    {
		ok = 0;
		break;
	    }
	}
    }
    free(row);
    deflateEnd(&z);
    if (!ok)
    {
	free(out);
	return NULL;
    }
    *zlen = z.total_out;
    return out;
}

/* Append a `width` by `height` RGBA picture, each pixel drawn as a `scale`
 * by `scale` square, to the temporary file as a TIFF, its pixels deflated.
 * Returns where it starts and its length, or 0.
 *
 * Built at one pixel a Spectrum pixel and scaled only as it is written, a
 * full screen of coloured cells is 192K in memory rather than 3M; and
 * deflated (at the fastest level, which costs no more time than writing
 * them whole did), its flat colours take a few K of the file rather than
 * 3M: the file reached 30M in a game and 1.3G over the walkthroughs
 * uncompressed, and is now at most 0.5M and 18M. */
static int tiff_write(const uchar *rgba, unsigned width, unsigned height,
		      unsigned scale, glui32 *offset, glui32 *length)
{
    enum { ENTRIES = 11, IFD = 8, BPS = IFD + 2 + ENTRIES * 12 + 4,
	   PIXELS = BPS + 8 };
    const unsigned W = width * scale, H = height * scale;
    unsigned tags[ENTRIES][3] = {	/* tag, type, value */
	{ 256, 3, W },			/* width */
	{ 257, 3, H },			/* height */
	{ 258, 3, BPS },		/* bits per sample: 4 SHORTs, at BPS */
	{ 259, 3, 8 },			/* deflated */
	{ 262, 3, 2 },			/* RGB */
	{ 273, 4, PIXELS },		/* the one strip */
	{ 277, 3, 4 },			/* samples per pixel */
	{ 278, 3, H },			/* rows per strip */
	{ 279, 4, 0 },			/* the strip's length, once deflated */
	{ 284, 3, 1 },			/* interleaved */
	{ 338, 3, 2 },			/* the fourth sample is alpha */
    };
    uchar *tiff, *e;
    size_t zlen;
    int i, ok;

    if (!glyph_file())
	return 0;
    /* The header goes in the PIXELS bytes before the rows. */
    tiff = tiff_deflate(rgba, width, height, scale, PIXELS, &zlen);
    if (!tiff)
	return 0;
    tags[8][2] = (unsigned)zlen;

    tiff[0] = tiff[1] = 'I';		/* little-endian */
    put16(tiff + 2, 42);
    put32(tiff + 4, IFD);
    put16(tiff + IFD, ENTRIES);
    for (i = 0; i < ENTRIES; i++)
    {
	e = tiff + IFD + 2 + i * 12;
	put16(e, tags[i][0]);
	put16(e + 2, tags[i][1]);
	put32(e + 4, tags[i][0] == 258 ? 4 : 1);
	if (tags[i][1] == 3 && tags[i][0] != 258)
	    put16(e + 8, tags[i][2]);
	else
	    put32(e + 8, tags[i][2]);
    }
    for (i = 0; i < 4; i++)
	put16(tiff + BPS + 2 * i, 8);

    ok = glyph_file_append(tiff, PIXELS + zlen, offset);
    free(tiff);
    if (!ok)
	return 0;
    *length = (glui32)(PIXELS + zlen);
    return 1;
}

/* Append `nrows` rows of glyph pixels (8 for a glyph, 16 for a drop cap) to
 * the temporary file as a TIFF: the set pixels in `colour`, the rest
 * transparent. Returns where it starts and its length, or 0. */
static int glyph_write(const uchar *rows, int nrows, glui32 colour,
		       glui32 *offset, glui32 *length)
{
    uchar *rgba = calloc((size_t)8 * nrows, 4), *px = rgba;
    int x, y, ok;

    if (!rgba)
	return 0;
    for (y = 0; y < nrows; y++)
	for (x = 0; x < 8; x++, px += 4)
	    if (rows[y] & (0x80 >> x))
	    {
		px[0] = (colour >> 16) & 0xFF;
		px[1] = (colour >> 8) & 0xFF;
		px[2] = colour & 0xFF;
		px[3] = 0xFF;
	    }
    ok = tiff_write(rgba, 8, (unsigned)nrows, GLYPH_SCALE, offset, length);
    free(rgba);
    return ok;
}

int glyph_drawable(uchar ch)
{
    if (ch < GLYPH_FIRST	/* GLYPH_COUNT takes the rest */
	|| !mainwin || !glk_gestalt(gestalt_DrawImage, wintype_TextBuffer))
	return 0;
    if (arch == ARCH_CPC)
	return 1;
    if (arch == ARCH_C64)
	return ch < C64_GLYPH + 0x40;
    return ch < 144 || (ch >= FONT_GLYPH && ch < FONT_GLYPH + FONT_SYMBOL_COUNT)
	|| udgbase >= 0x5C00;
}

/* The font's symbols are drawn again after PAUSE 7 or 8. */
void glyph_font_changed(void)
{
    int i;

    int k;

    for (k = 0; k < GLYPH_INKS; k++)
	for (i = FONT_GLYPH - GLYPH_FIRST; i < GLYPH_COUNT; i++)
	    glyph_images[k][i] = 0;
    ndropcaps = 0;
}

/* A new game file: its font and UDGs may differ. */
void glyphs_forget(void)
{
    memset(glyph_images, 0, sizeof(glyph_images));
    ndropcaps = 0;
}

/* The glyphs are made in `style`'s text colour, or in colour mode the ink
 * the text is in, and made again in a colour they haven't been made in (a
 * theme switch). Returns the colour. */
static glui32 glyph_set_colour(glui32 style)
{
    glui32 colour = 0;
    int k;

    if (!colour_ink(&colour)
	&& !glk_style_measure(mainwin, style, stylehint_TextColor, &colour))
	colour = 0;
    for (k = 0; k < GLYPH_INKS; k++)
	if (glyph_colours[k] == colour)
	{
	    glyph_ink = k;
	    return colour;
	}
    glyph_ink = glyph_ink_next;
    glyph_ink_next = (glyph_ink_next + 1) % GLYPH_INKS;
    memset(glyph_image, 0, sizeof(glyph_image));
    glyph_colours[glyph_ink] = colour;
    return colour;
}

/* The glyph in `style`'s text colour, `width` by `height`. */
static int draw_glyph_sized(uchar ch, glui32 style, glui32 width, glui32 height)
{
    glui32 colour, offset, length;
    uchar rows[8];
    int i = ch - GLYPH_FIRST;

    if (!glyph_drawable(ch))
	return 0;

    colour = glyph_set_colour(style);
    if (!glyph_image[i])
    {
	glyph_rows(ch, rows);
	if (!glyph_write(rows, 8, colour, &offset, &length))
	    return 0;
	glyph_image[i] = gli_add_resource_from_path(giblorb_ID_Pict, glyph_path,
						    offset, length);
	if (!glyph_image[i])
	    return 0;
    }

    return glk_image_draw_scaled(mainwin, glyph_image[i],
				 imagealign_InlineCenter, 0, width, height) != 0;
}

/* The point size of `style` in the buffer. */
static glui32 glyph_font_size(glui32 style)
{
    glui32 size = 0;

    if (!glk_style_measure(mainwin, style, stylehint_Size, &size)
	|| size == 0 || size > 200)
	size = 14;
    return size;
}

/* In running text: a square as tall as the font is big. */
int draw_glyph(uchar ch)
{
    glui32 side = glyph_font_size(style_Normal);

    return draw_glyph_sized(ch, style_Normal, side, side);
}

/* In Preformatted text: one character cell wide, so the columns after it stay
 * in line, and as tall as the font is big. Spatterlight sets Preformatted in
 * the grid's font at the buffer's size, so a cell is the grid's cell scaled
 * by the two sizes; without a grid to measure, a typical monospaced advance
 * of 0.6 of the size. */
static void glyph_cell_size(double *width, double *height)
{
    glui32 size = glyph_font_size(style_Preformatted), gridsize = 0;

    *width = size * 0.6;
    *height = size * 1.2;
    if (statuswin
	&& glk_style_measure(statuswin, style_Normal, stylehint_Size, &gridsize)
	&& gridsize > 0 && gridsize <= 200 && gcellw > 0 && gcellh > 0)
    {
	*width = gcellw * size / gridsize;
	*height = gcellh * size / gridsize;
    }
    if (*width < 1)
	*width = 1;
    if (*height < 1)
	*height = 1;
}

int draw_glyph_cell(uchar ch)
{
    double width, height;

    glyph_cell_size(&width, &height);
    return draw_glyph_sized(ch, style_Preformatted, (glui32)(width + 0.5),
			    glyph_font_size(style_Preformatted));
}

/* A drop cap: `top` over `bottom`, one cell wide and two rows tall, hanging
 * from the top of its line (InlineDown), which grows to hold it. */
int draw_dropcap(uchar top, uchar bottom)
{
    glui32 colour, offset, length, image = 0;
    double width, height;
    uchar rows[16];
    int i;

    if (!glyph_drawable(top) || !glyph_drawable(bottom))
	return 0;
    colour = glyph_set_colour(style_Preformatted);
    for (i = 0; i < ndropcaps; i++)
	if (dropcaps[i].top == top && dropcaps[i].bottom == bottom
	    && dropcaps[i].colour == colour)
	    image = dropcaps[i].image;
    if (!image)
    {
	glyph_rows(top, rows);
	glyph_rows(bottom, rows + 8);
	if (!glyph_write(rows, 16, colour, &offset, &length))
	    return 0;
	image = gli_add_resource_from_path(giblorb_ID_Pict, glyph_path,
					   offset, length);
	if (!image)
	    return 0;
	if (ndropcaps < DROPCAP_MAX)
	{
	    dropcaps[ndropcaps].top = top;
	    dropcaps[ndropcaps].bottom = bottom;
	    dropcaps[ndropcaps].colour = colour;
	    dropcaps[ndropcaps++].image = image;
	}
    }
    glyph_cell_size(&width, &height);
    return glk_image_draw_scaled(mainwin, image, imagealign_InlineDown, 0,
				 (glui32)(width + 0.5),
				 (glui32)(2 * height + 0.5)) != 0;
}

/* Columns `col` to `col + ncols` of rows with colours in them, as the
 * Spectrum shows them: one picture of 8 by 8 pixel cells. A whole run of rows
 * is as wide as 32 Preformatted cells and as tall as the Spectrum's square
 * cells make it; a single cell in a row of text is drawn as a graphic is, one
 * Preformatted cell wide and as tall as the font is big. A cell in the
 * screen's own paper is left transparent and its ink drawn in the text colour,
 * so plain cells look like the text around them; a cell with a paper of its
 * own is drawn in its own colours throughout. With `solid`, so is every cell
 * between the first and last columns with colour in them: those in the
 * screen's paper are part of the picture (the white ends of Sub Sunk's
 * bunks). Letters
 * are drawn in the game's characters, from CHARS, or the ROM's. */
#define COLOUR_SCALE 4		/* picture pixels per Spectrum pixel */
/* The pictures made so far, by the cells they show (`hash`) and by their
 * pixels (`pixels`): cells that look the same, such as a run of one
 * graphic in different rows of a picture, share one picture. When it is
 * full the oldest goes. Without that, a room drawn after the memo filled
 * wrote all its pictures again every time it was shown: the glyph file
 * grew to 100 MB, and the test harness ran out of picture numbers. */
#define COLOUR_MEMO 1024
static struct { unsigned long long hash, pixels; glui32 image; }
    colour_memo[COLOUR_MEMO];
static int ncolour_memo = 0, colour_memo_next = 0;

/* FNV-1a over the bytes of `value`. Each field gets all of its bytes, so
 * fields cannot trade off against each other: with hash * 33 + value, a
 * row of 39 cells ending in A came out as one of 40 ending in a space,
 * and Sub Sunk's galley read "THE G LLEY". */
static unsigned long long memo_mix(unsigned long long hash, unsigned value)
{
    int i;

    for (i = 0; i < 4; i++)
    {
	hash ^= (value >> (8 * i)) & 0xFF;
	hash *= 0x100000001B3ULL;
    }
    return hash;
}

static void colour_memo_add(unsigned long long hash, unsigned long long pixels,
			    glui32 image)
{
    colour_memo[colour_memo_next].hash = hash;
    colour_memo[colour_memo_next].pixels = pixels;
    colour_memo[colour_memo_next].image = image;
    colour_memo_next = (colour_memo_next + 1) % COLOUR_MEMO;
    if (ncolour_memo < COLOUR_MEMO)
	ncolour_memo++;
}

/* The eight rows of a letter, as PRINT draws it: from the character set
 * CHARS points 256 bytes before, the game's own if that is in RAM, else the
 * ROM's. The pound and copyright signs are back in their Spectrum codes,
 * and an accented letter in the symbol or UDG it was printed with (99Y's
 * Å is its 1). */
static void colour_letter_rows(unsigned short cell, uchar rows[8])
{
    int ch = cell == 0xA3 ? 96 : cell == 0xA9 ? 127 : cell;

    if (arch == ARCH_C64)
    {
	/* the C64's screen code: lower case letters 1-26, capitals as they
	 * are, and the pound sign 0x1C */
	ch = cell == 0xA3 ? 0x1C : cell >= 'a' && cell <= 'z' ? cell - 'a' + 1
	   : cell == '@' ? 0 : cell >= 0x5B && cell <= 0x5F ? cell - 0x40
	   : cell < 0x20 || cell > 0x5A ? 0x20 : cell;
	memcpy(rows, c64_font + ch * 8, 8);
	return;
    }
    memset(rows, 0, 8);
    if (arch == ARCH_SPECTRUM && cell >= 0xC0 && cell < 256)
    {
	/* an accented letter: the symbol or UDG that drew it */
	for (ch = 33; ch < 127; ch++)
	    if (font_letter((uchar)ch) == cell)
	    {
		font_rows((uchar)ch, rows);
		return;
	    }
	for (ch = 144; ch < 165; ch++)
	    if (glyph_letter((uchar)ch) == cell)
	    {
		glyph_rows((uchar)ch, rows);
		return;
	    }
	return;
    }
    if (ch < 32 || ch > 127)
	return;
    if (arch == ARCH_CPC)
    {
	/* the firmware's letters: the runner draws text in them */
	memcpy(rows, cpc_font + (cell - 0x20) * 8, 8);
	return;
    }
    font_rows((uchar)ch, rows);
}


/* Draw the cells into `rgba`, W1 by H1 pixels at 1x, zeroed: each in its
 * ink and paper, except that cells on the plain paper outside the coloured
 * columns are left clear, their ink `text`'s colour. With `solid`, the
 * columns from the first coloured one to the last are all picture. */
static void colour_cells_pixels(const screen_row *rows, int nrows, int col,
				int ncols, uchar plain, int solid,
				glui32 text, uchar *rgba, unsigned W1)
{
    int r, c, x, y;
    glui32 plain_ink, plain_paper;
    int first = SCREEN_COLS, last = -1;	/* the columns with colour */

    /* Shown as the screen shows them: a field no colour code named is in
     * the runner's starting colours, not ATTR_P's (Loony Bin's frame, on a
     * tape's black on black). Which cells have colour is the layout's,
     * from the attrs as they are. */
    cell_colours(shown_attr((uchar)(plain & 0x7F), 0), &plain_ink,
		 &plain_paper);
    if (solid && nrows == 1 && ncols == 1)
    {
	first = col;	/* a single cell is all picture */
	last = col;
    }
    else if (solid)
	for (r = 0; r < nrows; r++)
	    for (c = 0; c < rows[r].n; c++)
		if (cell_coloured(rows[r].attrs[c], plain))
		{
		    if (first > c)
			first = c;
		    if (last < c)
			last = c;
		}
    for (r = 0; r < nrows; r++)
    {
	for (c = col; c < col + ncols && (c < rows[r].n || c <= last); c++)
	{
	    /* past the row's end, the paper it was cleared to */
	    unsigned short cell = c < rows[r].n ? rows[r].cells[c] : ' ';
	    uchar attr = c < rows[r].n
		? shown_attr(rows[r].attrs[c], rows[r].named[c])
		: shown_attr(plain, 0), glyph[8];
	    glui32 ink, paper;
	    int clear;

	    cell_colours(attr, &ink, &paper);
	    clear = paper == plain_paper && (c < first || c > last);
	    if (clear)
		ink = text;		/* as a graphic in plain text is */
	    if (cell >= 256)
		glyph_rows((uchar)(cell - 256), glyph);
	    else
		colour_letter_rows(cell, glyph);
	    for (y = 0; y < 8; y++)
		for (x = 0; x < 8; x++)
		{
		    uchar *px = rgba + 4 * ((size_t)(r * 8 + y) * W1
					    + (c - col) * 8 + x);
		    int set = glyph[y] & (0x80 >> x);
		    glui32 colour = set ? ink : paper;

		    if (!set && clear)
			continue;
		    px[0] = (colour >> 16) & 0xFF;
		    px[1] = (colour >> 8) & 0xFF;
		    px[2] = colour & 0xFF;
		    px[3] = 0xFF;
		}
	}
    }
}

/* The image of the W1 by H1 pixels at `rgba`, each a COLOUR_SCALE square:
 * one the memo has with the same pixels, else a new one written out.
 * *pixels is the pixels' hash. 0 if it cannot be written. */
static glui32 colour_cells_resource(const uchar *rgba, unsigned W1,
				    unsigned H1, unsigned long long *pixels)
{
    const unsigned W = W1 * COLOUR_SCALE, H = H1 * COLOUR_SCALE;
    glui32 offset, length, image = 0;
    unsigned long long h = memo_mix(memo_mix(0xCBF29CE484222325ULL, W), H);
    unsigned x, y;
    size_t i;
    int r;

    for (y = 0; y < H1; y++)
	for (x = 0; x < W1; x++)
	{
	    i = 4 * ((size_t)y * W1 + x);
	    h = memo_mix(h, (unsigned)rgba[i] | rgba[i + 1] << 8
			    | rgba[i + 2] << 16 | (unsigned)rgba[i + 3] << 24);
	}
    *pixels = h;
    for (r = 0; r < ncolour_memo && !image; r++)
	if (colour_memo[r].pixels == h)
	    image = colour_memo[r].image;
    if (!image && tiff_write(rgba, W1, H1, COLOUR_SCALE, &offset, &length))
	image = gli_add_resource_from_path(giblorb_ID_Pict, glyph_path,
					   offset, length);
    return image;
}

/* The image of `ncols` columns from `col` of `nrows` screen rows, in
 * their colours: from the memo if these cells were drawn before
 * (colour_cells_pixels, colour_cells_resource). 0 if it cannot be drawn. */
static glui32 colour_cells_image(const screen_row *rows, int nrows, int col,
				 int ncols, uchar plain, int solid)
{
    const unsigned W1 = (unsigned)ncols * 8, H1 = (unsigned)nrows * 8;
    int r, c;
    glui32 text, image = 0;
    unsigned long long hash = 0xCBF29CE484222325ULL, pixels;
    uchar *rgba;

    if (!mainwin
	|| !glk_gestalt(gestalt_DrawImage, wintype_TextBuffer))
	return 0;
    for (r = 0; r < nrows; r++)
	for (c = col; c < rows[r].n && c < col + ncols; c++)
	    if (rows[r].cells[c] >= 256
		&& !glyph_drawable((uchar)(rows[r].cells[c] - 256)))
		return 0;

    text = glyph_set_colour(style_Preformatted);
    hash = memo_mix(hash, text);
    hash = memo_mix(memo_mix(hash, (unsigned)nrows), (unsigned)ncols);
    hash = memo_mix(hash, (unsigned)solid);
    hash = memo_mix(hash, zx_chars);
    if (arch == ARCH_CPC)
	for (r = 0; r < 4; r++)
	    hash = memo_mix(hash, cpc_inks[r]);	/* INK changes what they show */
    for (r = 0; r < nrows; r++)
    {
	hash = memo_mix(hash, (unsigned)rows[r].n);
	for (c = col; c < rows[r].n && c < col + ncols; c++)
	{
	    hash = memo_mix(memo_mix(hash, rows[r].cells[c]), rows[r].attrs[c]);
	    hash = memo_mix(hash, rows[r].named[c]);	/* see shown_attr */
	}
    }
    for (r = 0; r < ncolour_memo; r++)
	if (colour_memo[r].hash == hash)
	    image = colour_memo[r].image;
    if (image)
	return image;

    rgba = calloc((size_t)W1 * H1, 4);
    if (!rgba)
	return 0;
    colour_cells_pixels(rows, nrows, col, ncols, plain, solid, text, rgba, W1);
    image = colour_cells_resource(rgba, W1, H1, &pixels);
    free(rgba);
    if (image)
	colour_memo_add(hash, pixels, image);
    return image;
}

int draw_colour_cells(const screen_row *rows, int nrows, int col,
		      int ncols, uchar plain, int solid)
{
    glui32 image = colour_cells_image(rows, nrows, col, ncols, plain, solid);
    double cellw, cellh;

    if (!image)
	return 0;
    glyph_cell_size(&cellw, &cellh);
    if (nrows == 1 && ncols == 1)
	return glk_image_draw_scaled(mainwin, image, imagealign_InlineCenter, 0,
				     (glui32)(cellw + 0.5),
				     glyph_font_size(style_Preformatted)) != 0;
    cellw *= ncols;
    return glk_image_draw_scaled(mainwin, image, imagealign_InlineUp, 0,
				 (glui32)(cellw + 0.5),
				 (glui32)(cellw * nrows / ncols + 0.5)) != 0;
}

/* The same cells in the left margin, the text flowing round them: square
 * cells, `nrows` lines of text tall. De Vises Sten's framed initials. */
int draw_colour_margin(const screen_row *rows, int nrows, int col,
		       int ncols, uchar plain)
{
    glui32 image = colour_cells_image(rows, nrows, col, ncols, plain, 1);
    double cellw, cellh;

    if (!image)
	return 0;
    glyph_cell_size(&cellw, &cellh);
    return glk_image_draw_scaled(mainwin, image, imagealign_MarginLeft, 0,
				 (glui32)(cellh * ncols + 0.5),
				 (glui32)(cellh * nrows + 0.5)) != 0;
}

#endif /* SPATTERLIGHT */
