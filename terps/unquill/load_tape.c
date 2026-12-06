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

/* Load a ZX Spectrum .tzx or .tap tape image (`tap`: a .tap), the part
 * wanted of it: see zx_tape_image() in zxfind.c, which Babel uses too.
 * The first block the size of a screen is kept as the loading screen. */
static void load_zx_tape(struct loading *ld, int tap)
{
    struct loaded *game = ld->game;
    long filelen;
    uchar *raw = read_whole_file(ld, tap ? ".tap" : ".tzx", &filelen);
    struct zx_tape_game tape;
    int found;

    if (!tap && (filelen < 10 || memcmp(raw, "ZXTape!\x1a", 8) != 0))
	die("'%s' is not a ZX Spectrum TZX tape image.", ld->name);
    found = zx_tape_image(raw, (size_t)filelen, tap, ld->want, game->img,
			  &tape);
    if (found < 0)
	die("Out of memory loading '%s'.", ld->name);
    game->parts = tape.parts;
    game->part = ld->want > tape.parts ? 1 : ld->want;
    if (tape.screen)
	loaded_screen_keep(game, tape.screen);
    free(raw);
    if (!found)
	die("No Quill database found in '%s' (unsupported tape loader?).",
	    ld->name);
    loaded_say(game, tap ? ".tap tape image loaded.\n"
		       : ".tzx tape image loaded.\n");
}

void load_tzx(struct loading *ld) { load_zx_tape(ld, 0); }
void load_tap(struct loading *ld) { load_zx_tape(ld, 1); }

/* A CPC tape: see cpcfind.c. */
void load_cdt(struct loading *ld)
{
    long filelen;
    uchar *raw = read_whole_file(ld, ".cdt", &filelen);
    struct parts parts;
    int n;

    parts_begin(&parts, ld);
    n = cpc_cdt_find(raw, (size_t)filelen, cpc_found, &parts);
    free(raw);
    if (n < 0)
	die("'%s' is not a CPC .cdt tape image.", ld->name);
    if (!parts.found)
	die("No Quill database found in '%s' (unsupported tape loader?).",
	    ld->name);
    parts_end(&parts, "tape");
    loaded_say(ld->game, ".cdt tape image loaded.\n");
}
