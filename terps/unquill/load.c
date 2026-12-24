/* load.c: reading a game file, and making it the one played.
 *
 * Which loader a file goes to, by its extension; the snapshots (.sna,
 * .z80, CPCEMU and VICE); the parts a tape or disk holds; what a loader
 * fills in (struct loaded) becoming the game's; and the database once
 * loaded: where its header is, and whether it is an early one.
 *
 * The tapes are in load_tape.c, the Spectrum and CPC disks in
 * load_disk.c, the C64's in load_c64.c, and the loading screen in
 * loadscreen.c. What they find a game with, from a buffer alone, is the
 * finder layer: zxfind.c, cpcfind.c and c64find.c, which Babel's quill.c
 * uses too.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "unquill.h"
#include "condact.h"
#include "cpcfind.h"
#include "decompressz80.h"
#include "load.h"
#include "loaders.h"
#include "partflow.h"
#include "play.h"
#include "quillhdr.h"
#include "wedge.h"

void loaded_say(struct loaded *game, const char *fmt, ...)
{
    size_t n = strlen(game->said);
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(game->said + n, sizeof game->said - n, fmt, ap);
    va_end(ap);
}

uchar *read_whole_file(struct loading *ld, const char *kind, long *len)
{
    struct stat st;
    uchar *raw;

    if (fstat(fileno(ld->file), &st) != 0)
	die("Cannot read %s file '%s'.", kind, ld->name);
    raw = malloc(st.st_size ? (size_t)st.st_size : 1);
    if (!raw || fread(raw, (size_t)st.st_size, 1, ld->file) != 1)
	die("Cannot read %s file '%s'.", kind, ld->name);
    *len = (long)st.st_size;
    return raw;
}

void loaded_screen_keep(struct loaded *game, const uchar *screen)
{
    if (game->screen)
	return;
    game->screen = malloc(ZX_SCREEN_SIZE);
    if (game->screen)
	memcpy(game->screen, screen, ZX_SCREEN_SIZE);
}

/* Load a .z80 snapshot (the common Spectrum emulator format, which the
 * plain .SNA reader below cannot handle because it is usually compressed).
 * We decompress the whole 48K image with the shared decompressz80 library
 * and copy it into the game's memory from 0x4000, the screen and system
 * variables with it, as the .SNA path does. */
static void load_z80(struct loading *ld)
{
    struct loaded *game = ld->game;
    long filelen;
    uchar *raw = read_whole_file(ld, ".z80", &filelen);
    uchar *uncompressed;
    size_t len;

    len = (size_t)filelen;
    uncompressed = DecompressZ80(raw, &len);
    free(raw);

    /* DecompressZ80 returns the RAM image starting at 0x4000 (0xC000 bytes
     * for a 48K snapshot, more for 128K). It must reach the end of the game's
     * memory. */
    if (!uncompressed
	|| len < (size_t)((game->mem_base - 0x4000) + game->mem_size))
    {
	free(uncompressed);
	die("'%s' is not a usable Spectrum .z80 snapshot.", ld->name);
    }

    memcpy(game->img + 0x4000, uncompressed, 0xC000);
    zx_snapshot_chars(game->img);

    /* Keep the SCREEN$ (display file at 0x4000, i.e. the first 6912 bytes of
     * the decompressed image) so it can be shown as a loading-screen title. */
    loaded_screen_keep(game, uncompressed);

    free(uncompressed);

    loaded_say(game, ".z80 snapshot loaded.\n");
}

/* --- The parts of a tape or disk ------------------------------------------ */

void parts_begin(struct parts *p, struct loading *ld)
{
    p->game = ld->game;
    p->wanted = ld->want;
    p->found = 0;
}

int parts_add(struct parts *p, int arch_, const uchar *img, size_t header)
{
    int k;

    if (p->found >= TAPE_PARTS_MAX || header > IMAGE_SIZE - DB_HEADER_LEN)
	return 0;
    for (k = 0; k < p->found; k++)
	if (!memcmp(p->headers[k], img + header, DB_HEADER_LEN))
	    return 0;	/* a copy */
    memcpy(p->headers[p->found], img + header, DB_HEADER_LEN);
    if (++p->found != 1 && p->found != p->wanted)
	return 0;
    take_image(p->game, arch_, img);
    return 1;
}

void parts_end(struct parts *p, const char *medium)
{
    if (p->found)
    {
	p->game->parts = p->found;
	p->game->part = p->wanted > p->found ? 1 : p->wanted;
	p->game->medium = medium;
    }
}

/* --- The database once loaded --------------------------------------------- */

/* A byte or word of the snapshot, or -1 outside it (where zmem() would
 * stop the game). */
static int peek_byte(long addr)
{
    if (addr < mem_base || addr >= (long)mem_base + mem_size)
	return -1;
    return zxmemory[addr];
}

static long peek_word(long addr)
{
    int lo = peek_byte(addr), hi = peek_byte(addr + 1);

    return (lo < 0 || hi < 0) ? -1 : lo + 256L * hi;
}

static int peek_in_ram(long addr)
{
    return addr >= mem_base && peek_byte(addr) >= 0;
}

/* Whether a Spectrum database at `zxptr` reads as an early game: its table
 * pointers, and those of every location and message, all in RAM. A later
 * database read this way (its header has one byte more) points outside RAM
 * somewhere, which zmem() would otherwise find only once the game was being
 * played, after Very Big Cave had printed a screen of misread text. */
static int early_layout_fits(ushort zxptr, int nloc_, int nmsg_)
{
    const struct quill_header *h = quill_header(0);
    long loc, msg;
    int n, i, ends = 0;

    if (nloc_ < 0 || nmsg_ < 0)
	return 0;
    for (i = h->resptab; i <= h->postab; i += 2)	/* every address */
	if (!peek_in_ram(peek_word(zxptr + i)))
	    return 0;
    loc = peek_word(zxptr + h->loctab);
    msg = peek_word(zxptr + h->msgtab);
    for (n = 0; n < nloc_; n++)
	if (!peek_in_ram(peek_word(loc + 2 * n)))
	    return 0;
    for (n = 0; n < nmsg_; n++)
	if (!peek_in_ram(peek_word(msg + 2 * n)))
	    return 0;
    /* Pointers into a 48K Spectrum's RAM are no proof: Timetrap's later
     * header, read one byte early, gives tables that point at addresses all
     * above 0x5C00. The texts follow one another, so most of them start just
     * after the 0x1F (stored as 0xE0) that ends the one before. */
    for (n = 1; n < nloc_; n++)
	ends += peek_byte(peek_word(loc + 2 * n) - 1) == 0xE0;
    for (n = 1; n < nmsg_; n++)
	ends += peek_byte(peek_word(msg + 2 * n) - 1) == 0xE0;
    return 2 * ends >= (nloc_ > 0 ? nloc_ - 1 : 0) + (nmsg_ > 0 ? nmsg_ - 1 : 0);
}

/* The numbers of objects, locations and messages of an early database,
 * from where its tables are: each table of texts is followed by the first
 * text of the next, and the message table by the first connection list.
 * So it is in every early game; Die Strumpfovi's runner, which draws
 * pictures, keeps a variable and its picture table's address where the
 * header has the numbers. Returns 0 if they make no sense. */
static int early_derived_counts(ushort zxptr, int *nobj_, int *nloc_,
				int *nmsg_)
{
    const struct quill_header *h = quill_header(0);
    long tab[4], next[3];
    int k, n[3];

    tab[0] = peek_word(zxptr + h->objtab);
    tab[1] = peek_word(zxptr + h->loctab);
    tab[2] = peek_word(zxptr + h->msgtab);
    tab[3] = peek_word(zxptr + h->conntab);
    for (k = 0; k < 3; k++)
    {
	next[k] = peek_word(tab[k + 1]);
	if (tab[k] < 0 || next[k] <= tab[k] || (next[k] - tab[k]) % 2
	    || next[k] - tab[k] > 2 * 255)
	    return 0;
	n[k] = (int)(next[k] - tab[k]) / 2;
    }
    *nobj_ = n[0];
    *nloc_ = n[1];
    *nmsg_ = n[2];
    return 1;
}

/* How many entries of a later Spectrum database's response and process
 * tables (header at `zxptr`) hold a byte that is no action, as dbver numbers
 * them, or -1 if a table runs outside the snapshot. Each entry is verb,
 * noun and a pointer to its conditions (EQ, GT and LT take two operands,
 * the rest, and a byte that is no condition, one), 0xFF, its actions,
 * 0xFF. */
static int bad_action_entries(ushort zxptr)
{
    int t, bad = 0, n;
    long e, c, tab;

    for (t = 0; t < 2; t++)
    {
	tab = peek_word(zxptr + (t ? quill_header(1)->proctab
				   : quill_header(1)->resptab));
	for (e = tab; ; e += 4)
	{
	    n = peek_byte(e);
	    if (n < 0)
		return -1;
	    if (n == 0)
		break;
	    c = peek_word(e + 2);
	    while ((n = peek_byte(c)) != 0xFF)
	    {
		if (n < 0)
		    return -1;
		c += 1 + (cond_operands(n) == 2 ? 2 : 1);
	    }
	    for (c++; (n = peek_byte(c)) != 0xFF; c += 1 + n)
	    {
		if (n < 0)
		    return -1;
		if ((n = act_operands((uchar)n)) < 0)
		{
		    bad++;
		    break;
		}
	    }
	}
    }
    return bad;
}

/* A later Spectrum database whose actions are numbered as the C64's are,
 * without AUTOG..AUTOR (BEEP is 32, not 36): the text version of Gilsoft's
 * The Hollow. Read as a later game, its LET flag,100 is action 100. */
static void pick_action_numbering(ushort zxptr)
{
    int later, middle;

    later = bad_action_entries(zxptr);
    if (later <= 0)
	return;
    dbver = DB_C64;
    middle = bad_action_entries(zxptr);
    if (middle != 0)
	dbver = DB_LATER;
    else
	note("Actions numbered as on the C64.\n");
}

/* --- Snapshots, and handing over an image -------------------------------- */

/* What each machine's memory is to the interpreter: the part from
 * mem_base, mem_size bytes, that the game is read from, and the database
 * version its engine has (-1: the Spectrum's is decided by find_database).
 * A snapshot has mem_base at `snapshot_at` in the file. */
static const struct machine
{
    ushort mem_base, mem_size;
    char dbver;
    long snapshot_at;
} machines[] = {
    [ARCH_SPECTRUM] = { 0x5C00, 0xA400, -1, 0x1C1B },	/* .sna */
    /* The CPC engine is the later Spectrum one. A CPC game is a binary
     * file the runner loads below its database, which is at 0x1BD1 in
     * every one (the CPCEMU snapshots, and the files on tape and disk:
     * some load at 0x0898, the runner and the database, others at 0x0E48).
     * On a tape or a disk each such file is a part. */
    [ARCH_CPC]      = { 0x1B00, 0xA500, 10, 0x1C00 },	/* CPCEMU */
    /* The C64 engine is between the two Spectrum ones. */
    [ARCH_C64]      = { 0x0800, 0xA500, 5,  0x874 },	/* VICE */
};

static void set_machine(struct loaded *game, int a)
{
    game->arch = (char)a;
    game->mem_base = machines[a].mem_base;
    game->mem_size = machines[a].mem_size;
    game->dbver = machines[a].dbver;
}

void take_image(struct loaded *game, int a, const uchar *img)
{
    set_machine(game, a);
    memcpy(game->img, img, IMAGE_SIZE);
}

/* A .sna (Spectrum), CPCEMU (CPC) or VICE (C64) snapshot: memory from a
 * fixed place in the file: the machine's range first, then the RAM below
 * it where the snapshot has that. */
static void load_snapshot(struct loading *ld)
{
    struct loaded *game = ld->game;
    FILE *f = ld->file;
    char snapid[20];
    long seekpos;
    ushort lo, base;

    if (fread(snapid, sizeof(snapid), 1, f) != 1)
	die("Not in Spectrum, CPC or C64 snapshot format.");

    if (!memcmp(snapid, "MV - SNA", 9))
    {
	set_machine(game, ARCH_CPC);
	loaded_say(game, "CPC snapshot signature found.\n");
    }
    if (!memcmp(snapid, "VICE Snapshot File\032", 19))
    {
	set_machine(game, ARCH_C64);
	loaded_say(game, "C64 snapshot signature found.\n");
    }
    seekpos = machines[(int)game->arch].snapshot_at;
    base = game->mem_base;
    if (fseek(f, seekpos, SEEK_SET)
	|| fread(game->img + base, game->mem_size, 1, f) != 1)
	die("Cannot read '%s'.", ld->name);
    /* And the RAM below that, where the snapshot has it: the CPC's runner,
     * from 0 at 0x100, and the Spectrum's screen and system variables. */
    lo = game->arch == ARCH_CPC ? 0
	: game->arch == ARCH_SPECTRUM ? 0x4000 : base;
    if (lo < base
	&& (fseek(f, seekpos - (base - lo), SEEK_SET)
	    || fread(game->img + lo, base - lo, 1, f) != 1))
	memset(game->img + lo, 0, base - lo);
    if (game->arch == ARCH_SPECTRUM)
	zx_snapshot_chars(game->img);
}

int cpc_found(void *ctx, const uchar *img)
{
    parts_add(ctx, ARCH_CPC, img, CPC_DB);
    return 0;
}

/* --- Which loader --------------------------------------------------------- */

/* Whether `name` ends in `ext`, in any case. */
static int has_extension(const char *name, const char *ext)
{
    size_t n = strlen(name), e = strlen(ext);
    return n >= e && !strcasecmp(name + n - e, ext);
}

/* The formats by extension; any other file is taken as a snapshot. */
static const struct format
{
    const char *ext;
    void (*load)(struct loading *ld);
    const char *what;
} formats[] = {
    { ".sna", load_snapshot, "Spectrum snapshot (or CPCEMU, VICE)" },
    { ".z80", load_z80,  "Spectrum snapshot" },
    { ".tzx", load_tzx,  "Spectrum tape" },
    { ".tap", load_tap,  "Spectrum tape" },
    { ".mgt", load_mgt,  "Spectrum +D or DISCiPLE disk" },
    { ".trd", load_trd,  "Spectrum TR-DOS disk" },
    { ".dsk", load_dsk,  "Spectrum +3 or CPC disk" },
    { ".cdt", load_cdt,  "CPC tape" },
    { ".t64", load_t64,  "C64 tape" },
    { ".d64", load_d64,  "C64 disk" },
};

void list_formats(FILE *f)
{
    size_t i;

    for (i = 0; i < sizeof formats / sizeof *formats; i++)
	fprintf(f, "    %s  %s\n", formats[i].ext, formats[i].what);
}

void load_file(struct loaded *game, FILE *f, const char *name, int part)
{
    struct loading ld = { f, name, part < 1 ? 1 : part, game };
    size_t i;

    memset(game, 0, sizeof *game);
    game->img = calloc(IMAGE_SIZE, 1);
    if (!game->img)
	die("Out of memory loading '%s'.", name);
    /* A Spectrum's RAM from 0x5C00 up, unless the loader says otherwise. */
    set_machine(game, ARCH_SPECTRUM);
    game->parts = game->part = 1;
    game->medium = "tape";

    for (i = 0; i < sizeof formats / sizeof *formats; i++)
	if (has_extension(name, formats[i].ext))
	    break;
    if (i < sizeof formats / sizeof *formats)
	formats[i].load(&ld);
    else
	load_snapshot(&ld);
    /* Whatever the file said of CHARS, a stub in the game may say more. */
    if (game->arch == ARCH_SPECTRUM)
	zx_image_chars(game->img);
}

void loaded_install(const struct loaded *game)
{
    int i;

    memcpy(zxmemory, game->img, sizeof zxmemory);
    arch = game->arch;
    mem_base = game->mem_base;
    mem_size = game->mem_size;
    if (game->dbver >= 0)
	dbver = game->dbver;
    parts_now.count = game->parts;
    parts_now.part = game->part;
    parts_now.medium = game->medium;
    loadscreen_keep(game->screen);
    for (i = 0; i < game->wedges; i++)
	wedge_file(game->wedge[i].name, game->part, game->wedge[i].prg,
		   game->wedge[i].len);
}

void loaded_tell(const struct loaded *game)
{
    glk_put_string((char *)game->said);
    if (game->parts > 1)
	glk_printf("[This is part %d of the %d on the %s. \"#part\" and a"
		   " number starts another.]\n",
		   game->part, game->parts, game->medium);
}

void loaded_free(struct loaded *game)
{
    int i;

    free(game->img);
    free(game->screen);
    for (i = 0; i < game->wedges; i++)
	free(game->wedge[i].prg);
    memset(game, 0, sizeof *game);
}

ushort find_database(void)
{
    ushort sig;

    switch (arch)
    {
    case ARCH_CPC:
	return CPC_DB;
    case ARCH_C64:
	return C64_DB; /* load_c64.c moves it there; a VICE snapshot has it there */
    default:
	sig = zx_find_signature(zxmemory);
	if (!sig)
	    die("%s does not seem to be a valid Quill .SNA file. "
		"If you know it is, you have found a bug.", inname);
	/* PAW's runner has colours too: see zxfind.c. */
	if (zx_is_paw(zxmemory, sig))
	    die("%s is a PAW game, which UnQuill does not play.", inname);
	note("Quill signature found.\n");
	/* The header follows the 12-byte signature and one more byte. */
	memset(early_counts, 0, sizeof early_counts);
	if (dbver == DB_EARLY)
	{
	    ushort h = (ushort)(sig + 13);
	    int no, nl, nm;

	    if (early_layout_fits(h, peek_byte(h + 2), peek_byte(h + 3)))
		;
	    else if (arch == ARCH_SPECTRUM
		     && early_derived_counts(h, &no, &nl, &nm)
		     && early_layout_fits(h, nl, nm))
	    {
		early_counts[0] = no;
		early_counts[1] = nl;
		early_counts[2] = nm;
	    }
	    else
		dbver = DB_LATER;
	}
	if (dbver == DB_LATER)
	    pick_action_numbering((ushort)(sig + 13));
	return (ushort)(sig + 13);
    }
}
