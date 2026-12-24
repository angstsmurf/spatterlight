/* picfile.c: pictures made as a game is played (its graphics characters and
 * coloured cells), written as TIFFs for Glk to draw, with SPATTERLIGHT.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <zlib.h>

#include "unquill.h"
#include "picfile.h"
#include "settings.h"

#ifdef SPATTERLIGHT

#include "gi_blorb.h"

static char picture_path[1024];

static void put16(uchar *p, unsigned v) { p[0] = v & 0xFF; p[1] = v >> 8; }
static void put32(uchar *p, glui32 v)
{
    put16(p, v & 0xFFFF);
    put16(p + 2, v >> 16);
}

/* The temporary file the pictures are written to, picture_path, made the
 * first time; 0 if it cannot be.
 *
 * The file grows with every glyph drawn, to 0.5 MB in a long game, and is
 * read again whenever a picture in it is shown, so it stays to the end. It
 * goes in the Glk library's temp folder for the session, which glk_exit()
 * removes (and the next session sweeps up after a crash). */
static int picture_file(void)
{
    const char *folder;
    int fd;

    if (picture_path[0])
	return 1;
    gettempdir();
    folder = tempdir;
    if (!folder[0])
	return 0;
    if (strlen(folder) + 32 > sizeof(picture_path))
	return 0;
    strcpy(picture_path, folder);
    if (folder[strlen(folder) - 1] != '/')
	strcat(picture_path, "/");
    strcat(picture_path, "unquillglyphsXXXXXX.tiff");
    fd = mkstemps(picture_path, 5);
    if (fd < 0)
    {
	picture_path[0] = '\0';
	return 0;
    }
    close(fd);
    return 1;
}

/* Append the `n` bytes at `data` to the temporary file; 1 and where they
 * start (*offset) if they were written, else 0. */
static int picture_file_append(const uchar *data, size_t n, glui32 *offset)
{
    FILE *stream = fopen(picture_path, "ab");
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
 * them whole), its flat colours take a few K of the file rather than 3M:
 * uncompressed the file would reach 30M in a game and 1.3G over the
 * walkthroughs, where it is at most 0.5M and 18M. */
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

    if (!picture_file())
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

    ok = picture_file_append(tiff, PIXELS + zlen, offset);
    free(tiff);
    if (!ok)
	return 0;
    *length = (glui32)(PIXELS + zlen);
    return 1;
}

glui32 picture_add(const uchar *rgba, unsigned width, unsigned height,
		   unsigned scale)
{
    glui32 offset, length;

    if (!tiff_write(rgba, width, height, scale, &offset, &length))
	return 0;
    return gli_add_resource_from_path(giblorb_ID_Pict, picture_path, offset,
				      length);
}

void put_rgba(uchar *px, glui32 colour)
{
    px[0] = (colour >> 16) & 0xFF;
    px[1] = (colour >> 8) & 0xFF;
    px[2] = colour & 0xFF;
    px[3] = 0xFF;
}

#endif /* SPATTERLIGHT */
