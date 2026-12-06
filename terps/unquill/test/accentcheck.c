/* accentcheck.c: the accent recogniser (accents.c) run on the glyphs the
 * walkthroughs gave it, without the games.
 *
 * Reads accents/glyphs.txt, as make accent-collect writes it from font.c's
 * accent_log() (UNQUILL_ACCENTLOG): a line "font F", F being the game's
 * letters ACCENT_BASES as 8 hex bytes each, then a line per glyph seen in
 * that font, "G L Q": the glyph's 8 bytes, and what accent_letter() and
 * accent_quote() made of it. Prints the same with L and Q as they are now,
 * so the output is the input while nothing has changed.
 *
 *     accentcheck < accents/glyphs.txt
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdio.h>
#include <string.h>

#include "accents.h"

/* `n` bytes from hex at `s`; 0 if it is not that. */
static int unhex(const char *s, uchar *out, size_t n)
{
    size_t i;
    unsigned b;

    for (i = 0; i < n; i++, s += 2)
    {
	if (sscanf(s, "%2x", &b) != 1)
	    return 0;
	out[i] = (uchar)b;
    }
    return 1;
}

int main(void)
{
    static char line[1024];
    uchar font[ACCENT_BASE_COUNT][8], glyph[8];
    int lineno = 0;

    memset(font, 0, sizeof font);
    while (fgets(line, sizeof line, stdin))
    {
	lineno++;
	if (!strncmp(line, "font ", 5))
	{
	    if (!unhex(line + 5, (uchar *)font, sizeof font))
		goto bad;
	    fputs(line, stdout);
	}
	else if (strlen(line) >= 16 && unhex(line, glyph, 8))
	{
	    fwrite(line, 1, 16, stdout);
	    printf(" %02x %02x\n", accent_letter(glyph, font),
		   accent_quote(glyph));
	}
	else
	    goto bad;
    }
    return 0;
bad:
    fprintf(stderr, "accentcheck: line %d is neither a font nor a glyph\n",
	    lineno);
    return 1;
}
