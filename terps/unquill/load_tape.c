/* load_tape.c: the Spectrum's .tzx and .tap tapes, and the CPC's .cdt.
 *
 * They are read, searched and put together by zxfind.c and cpcfind.c;
 * here what those find becomes the game played, and its loading screen.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "cpcfind.h"
#include "load.h"
#include "loaders.h"

/* Load a ZX Spectrum .tzx or .tap tape image (`tap`: a .tap), part
 * tape_part of it: see zx_tape_image() in zxfind.c, which Babel uses too.
 * The first block the size of a screen is kept as the loading screen. */
void load_zx_tape(int tap)
{
    long filelen;
    uchar *raw = read_whole_file(tap ? ".tap" : ".tzx", &filelen);
    uchar *img = malloc(0x10000);
    struct zx_tape_game game;
    int found;

    if (!tap && (filelen < 10 || memcmp(raw, "ZXTape!\x1a", 8) != 0))
	die("'%s' is not a ZX Spectrum TZX tape image.", inname);
    if (!img)
	die("Out of memory loading '%s'.", inname);
    found = zx_tape_image(raw, (size_t)filelen, tap, tape_part, img, &game);
    if (found < 0)
	die("Out of memory loading '%s'.", inname);
    tape_parts = game.parts;
    if (tape_part < 1 || tape_part > tape_parts)
	tape_part = 1;
    if (game.screen && !loaded_screen())
	loadscreen_keep(game.screen);
    if (found)
	take_image(ARCH_SPECTRUM, img);
    free(img);
    free(raw);
    if (!found)
	die("No Quill database found in '%s' (unsupported tape loader?).",
	    inname);
    say(tap ? ".tap tape image loaded.\n" : ".tzx tape image loaded.\n");
    tell_part();
}

/* A CPC tape: see cpcfind.c. */
void load_cdt(void)
{
    long filelen;
    uchar *raw = read_whole_file(".cdt", &filelen);
    struct parts parts;
    int n;

    parts_begin(&parts);
    n = cpc_cdt_find(raw, (size_t)filelen, cpc_found, &parts);
    free(raw);
    if (n < 0)
	die("'%s' is not a CPC .cdt tape image.", inname);
    if (!parts.found)
	die("No Quill database found in '%s' (unsupported tape loader?).", inname);
    parts_end(&parts, "tape");
    say(".cdt tape image loaded.\n");
    tell_part();
}
