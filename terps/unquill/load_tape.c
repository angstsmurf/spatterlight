/* load_tape.c: the Spectrum's .tzx and .tap tapes, and the CPC's .cdt.
 *
 * Their blocks are read and searched with zxfind.c and cpcfind.c; here
 * they are put together into the memory a game is played from.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "cpcfind.h"
#include "decompressz80.h"	/* ZX_SCREEN_SIZE */
#include "load.h"
#include "loaders.h"

/* Whether a block of `len` bytes may be a loading screen: custom loaders
 * pad the 6912 bytes slightly. */
static int screen_sized(size_t len)
{
    return len >= ZX_SCREEN_SIZE && len <= ZX_SCREEN_SIZE + 0x40;
}

/* What load_zx_tape() knows as it reads a tape. Programs (BASIC loaders)
 * are numbered from 1, as zx_tape_walk counts them. */
struct tape
{
    uchar *img;			/* the 64K Spectrum memory assembled */
    uchar *owner;		/* which program loaded each byte, from 1 */
    uchar *codebuf;		/* the headerless blocks, one after another */
    size_t codelen;
    size_t parts[TAPE_PARTS_MAX]; /* where each program's blocks start in it */
    int nparts;
    size_t partcode;		/* where the wanted part's blocks start */
    int curpart;		/* the program being read */
    int partprog[TAPE_PARTS_MAX], stop; /* each part's program; the next's */
    const uchar *moved;		/* a CODE block whose database is not where */
    size_t movedlen;		/* it loads */
    size_t gdbat, gdbend;	/* where the last database went */
    struct { const uchar *at; size_t len; ushort addr; int part; }
	held[TAPE_PARTS_MAX];	/* blocks kept off another program's database */
    int nheld;
    int chars[256][2];		/* each program's CHARS pokes, -1 if none */

    /* The current program's loader, and what it has loaded so far. */
    int loads, ncode;		/* its LOAD CODEs, and the CODE blocks since */
    long want[ZX_LOADS_MAX];	/* where its LOADs put their blocks */
    int nwant, nloaded;
    size_t dbat, dbend;		/* where it put the database */
    struct zx_stub stub[ZX_STUBS_MAX]; /* the blocks its machine code reads */
    int nstubs, nextstub;
};

/* A PROGRAM header: a new loader. Returns 0 if it starts the part after
 * the wanted one, where the reading stops. */
static int tape_program(struct tape *t, int prog)
{
    t->curpart = prog < 255 ? prog : 255;
    if (t->stop && t->curpart == t->stop)
	return 0;
    if (tape_part > 1 && t->curpart == t->partprog[tape_part - 1])
	t->partcode = t->codelen;
    t->loads = t->ncode = t->nwant = t->nloaded = 0;
    t->dbat = t->dbend = 0;
    if (t->nparts < TAPE_PARTS_MAX
	&& (!t->nparts || t->parts[t->nparts - 1] != t->codelen))
	t->parts[t->nparts++] = t->codelen;
    return 1;
}

/* The BASIC loader itself: what it LOADs, POKEs and reads by machine code. */
static void tape_loader(struct tape *t, const uchar *p, size_t len,
			size_t vars)
{
    t->loads = zx_basic_code_loads(p, len, vars, t->want, &t->nwant);
    zx_basic_chars(p, len, vars, t->chars[t->curpart]);
    t->nstubs = zx_loader_stubs(p, len, t->stub);
    t->nextstub = 0;
}

/* Put `n` bytes at `addr` in the image, as the current program's. */
static void tape_put(struct tape *t, ushort addr, const uchar *p, size_t n)
{
    memcpy(t->img + addr, p, n);
    memset(t->owner + addr, t->curpart, n);
}

/* A standard CODE block, whose header says `addr`. */
static void tape_code_block(struct tape *t, const uchar *payload,
			    size_t paylen, ushort addr)
{
    size_t n = paylen, sigoff, k;
    int packed, holds;

    /* LOAD "" CODE 60000 puts the block at 60000, whatever its header
     * says: 24 Horas's font, saved from 31744, would land on the
     * database's text. */
    if (t->nloaded < t->nwant && t->want[t->nloaded] >= 0
	&& t->want[t->nloaded] != 0x4000)
	addr = (ushort)t->want[t->nloaded];
    t->nloaded++;
    if (n > (size_t)(0x10000 - addr))
	n = (size_t)(0x10000 - addr);
    holds = zx_holds_signature(payload, n);

    /* A tape may hold two versions of a game, each with its own loader:
     * The Curse of Shaleth's alternate #2 has one with graphics and a
     * shorter text-only one at the same address. Code from a later
     * program that covers the database another program loaded clears what
     * that program loaded, so the shorter version is not left with the
     * longer one's tail. */
    sigoff = zx_find_signature(t->img);
    if (sigoff && sigoff >= addr && sigoff < addr + n
	&& t->owner[sigoff] && t->owner[sigoff] != t->curpart)
    {
	uchar old = t->owner[sigoff];
	for (k = 0; k < 0x10000; k++)
	    if (t->owner[k] == old)
		t->img[k] = t->owner[k] = 0;
	t->moved = NULL;
    }

    /* A program after the game's that is no game itself would land on its
     * database: Bored of the Rings' side B goes on with Delta 4's tape
     * magazine, whose code sits at 40000, or with CRL's QL ROM joke at
     * 55000. Such a block is held back, and only put in place if its
     * program then loads a database of its own. */
    if (t->gdbend && addr < t->gdbend && addr + n > t->gdbat
	&& t->owner[t->gdbat] && t->owner[t->gdbat] != t->curpart && !holds)
    {
	if (t->nheld < TAPE_PARTS_MAX)
	{
	    t->held[t->nheld].at = payload;
	    t->held[t->nheld].len = n;
	    t->held[t->nheld].addr = addr;
	    t->held[t->nheld].part = t->curpart;
	    t->nheld++;
	}
	return;
    }
    if (holds)
    {
	int h;
	for (h = 0; h < t->nheld; h++)
	    if (t->held[h].part == t->curpart)
		tape_put(t, t->held[h].addr, t->held[h].at, t->held[h].len);
    }
    tape_put(t, addr, payload, n);
    packed = zx_unpack(t->img, addr, n);
    if (holds)
    {
	t->gdbat = t->dbat = addr;
	t->gdbend = t->dbend = addr + n;
    }

    /* The loader may move it: Bugsy's .tap loads its code at 0x6057, but
     * its database's pointers fit elsewhere. */
    for (sigoff = 0; sigoff + 12 < n; sigoff++)
	if (zx_signature(payload + sigoff))
	    break;
    if (sigoff + 12 < n && !t->moved && !packed
	&& !zx_db_fits(payload, n, sigoff, addr))
    {
	t->moved = payload;
	t->movedlen = n;
    }
}

/* A data block, after a header of type `type` (-1 if none) with `addr`. */
static void tape_data(struct tape *t, const struct zx_tape_walk *w)
{
    const uchar *payload = w->payload;
    size_t paylen = w->paylen;
    int code = w->data[0] == 0xFF && w->type == 3;
    int basic = w->type == 0;

    if (!loaded_screen() && screen_sized(paylen))
	loadscreen_keep(payload);

    if (basic)
	tape_loader(t, payload, paylen, w->vars);

    if (code && t->loads && ++t->ncode > t->loads
	&& w->addr == QUILL_EDITOR_DB
	&& w->addr >= t->dbat && w->addr < t->dbend)
	/* The Quill's source database, saved after the game on its tape
	 * though the loader never asks for it (School II, The Envelope):
	 * it would land on top of the game. */
	;
    else if (code)
	tape_code_block(t, payload, paylen, w->addr);
    else if (w->data[0] == 0xFF && !basic && t->nextstub < t->nstubs
	     && paylen == t->stub[t->nextstub].len
	     && t->stub[t->nextstub].addr + paylen <= 0x10000)
    {
	/* A block the loader's own code reads: where it says. */
	tape_put(t, t->stub[t->nextstub].addr, payload, paylen);
	t->nextstub++;
    }
    else if (!basic && !screen_sized(paylen))
    {
	/* A headerless or non-standard block: a candidate piece of a
	 * custom loader's code image. */
	memcpy(t->codebuf + t->codelen, payload, paylen);
	t->codelen += paylen;
    }
}

/* Make t->img the game, once the tape is read. Returns 0 if no database is
 * found in it. */
static int tape_image(struct tape *t)
{
    int i;

    zx_lumpsoft(t->img);
    /* Standard-loader game? The CODE blocks are already in place. Otherwise
     * rebuild from the gathered custom-loader code blocks. */
    if (t->moved)
    {
	memset(t->img, 0, 0x10000);
	if (!zx_place_code(t->img, t->moved, t->movedlen))
	    memset(t->img, 0, 0x10000);
    }
    /* A later part in headerless blocks: its own come first. */
    if (!zx_find_signature(t->img) && t->partcode)
	zx_place_code(t->img, t->codebuf + t->partcode,
		      t->codelen - t->partcode);
    if (zx_find_signature(t->img)
	|| zx_place_code(t->img, t->codebuf, t->codelen))
	return 1;
    /* A tape may hold several parts, each a program and its headerless
     * blocks (Murder Off Miami's side 1): the first part that holds a
     * database is the game. */
    for (i = 0; i < t->nparts; i++)
    {
	size_t from = t->parts[i];
	size_t end = i + 1 < t->nparts ? t->parts[i + 1] : t->codelen;

	memset(t->img, 0, 0x10000);
	if (end > from && zx_place_code(t->img, t->codebuf + from, end - from))
	    return 1;
    }
    return 0;
}

/* Load a ZX Spectrum .tzx or .tap tape image (`tap`: a .tap, the blocks
 * with no block ids). Standard-loader games carry each CODE block behind a
 * tape header giving its load address; those are copied straight into
 * place, reconstructing the RAM image a real machine would hold after all
 * LOAD "" CODE calls. Custom turbo-loader games (e.g. Bugsy) instead store
 * the game as headerless blocks with a non-standard flag byte and no load
 * address; when the standard pass yields no Quill database, we fall back
 * to zx_place_code(), which self-locates the concatenated code blocks. A
 * loading screen (a ~6912-byte block) is kept with loadscreen_keep().
 *
 * Of a tape with several parts, tape_part is loaded: the tape is read up to
 * the next part's program, so what the earlier parts left in memory is there
 * as it would be after loading them all. */
void load_zx_tape(int tap)
{
    long filelen;
    uchar *raw = read_whole_file(tap ? ".tap" : ".tzx", &filelen);
    struct tape *t;
    struct zx_tape_walk w;
    int kind, found;
    int charsby = 1;		/* the program that loaded the database */
    ushort at;

    if (!tap && (filelen < 10 || memcmp(raw, "ZXTape!\x1a", 8) != 0))
	die("'%s' is not a ZX Spectrum TZX tape image.", inname);

    t = calloc(1, sizeof *t);
    if (t)
    {
	t->img = calloc(0x10000, 1);
	t->owner = calloc(0x10000, 1);
	/* Worst case the whole file is one code image; +2 guards the le16
	 * reads. */
	t->codebuf = malloc((size_t)filelen + 2);
    }
    if (!t || !t->img || !t->owner || !t->codebuf)
	die("Out of memory loading '%s'.", inname);
    memset(t->chars, 0xFF, sizeof t->chars);

    tape_parts = zx_tape_parts(raw, (size_t)filelen, tap, t->partprog);
    if (tape_parts < 1)
	tape_parts = 1;
    if (tape_part < 1 || tape_part > tape_parts)
	tape_part = 1;
    if (tape_part < tape_parts)
	t->stop = t->partprog[tape_part];

    zx_tape_walk_begin(&w, raw, (size_t)filelen, tap);
    while ((kind = zx_tape_next(&w)) != ZX_TAPE_END)
    {
	if (kind == ZX_TAPE_HEADER && w.type == 0 && !tape_program(t, w.prog))
	    break;	/* the next part starts here */
	if (kind == ZX_TAPE_DATA)
	    tape_data(t, &w);
    }

    /* Only the game's own loader sets its font: Zepherus's part 2 loader
     * points CHARS at a font part 1 never sees. */
    at = zx_find_signature(t->img);
    if (at && t->owner[at])
	charsby = t->owner[at];

    found = tape_image(t);
    if (found)
    {
	if (t->chars[charsby][0] >= 0)
	    t->img[23606] = (uchar)t->chars[charsby][0];
	if (t->chars[charsby][1] >= 0)
	    t->img[23607] = (uchar)t->chars[charsby][1];
	take_image(ARCH_SPECTRUM, t->img);
    }
    free(t->img);
    free(t->owner);
    free(t->codebuf);
    free(t);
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
