/* load_tape.c: the Spectrum's .tzx and .tap tapes, and the CPC's .cdt.
 *
 * Their blocks are read and searched with zxfind.c and cpcfind.c; here
 * they are put together into the memory a game is played from.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include "unquill.h"

#include "decompressz80.h"	/* ZX_SCREEN_SIZE */
#include "cpcfind.h"
#include "load.h"
#include "loaders.h"

/* Load a ZX Spectrum .tzx or .tap tape image (`tap`: a .tap, the blocks
 * with no block ids). Standard-loader games carry each CODE
 * block behind a tape header giving its load address; those are copied straight
 * into place, reconstructing the RAM image a real machine would hold after all
 * LOAD "" CODE calls. Custom turbo-loader games (e.g. Bugsy) instead store the
 * game as headerless blocks with a non-standard flag byte and no load address;
 * when the standard pass yields no Quill database, we fall back to
 * zx_place_code(), which self-locates the concatenated code blocks. A
 * loading screen (a ~6912-byte block) is kept with loadscreen_keep().
 *
 * Of a tape with several parts, tape_part is loaded: the tape is read up to
 * the next part's program, so what the earlier parts left in memory is there
 * as it would be after loading them all. */
void load_zx_tape(int tap)
{
    long filelen;
    uchar *raw = read_whole_file(tap ? ".tap" : ".tzx", &filelen);
    size_t pos;
    int pending_code = 0;     /* preceded by a standard CODE header        */
    int pending_basic = 0;    /* next data block is the BASIC loader        */
    ushort pending_addr = 0;
    uchar *img;               /* absolute 64K Spectrum image we assemble   */
    uchar *codebuf;
    size_t codelen = 0;
    const uchar *moved = NULL; /* a CODE block whose database is not where it loads */
    size_t movedlen = 0;
    size_t parts[TAPE_PARTS_MAX]; /* where each program's blocks start in codebuf */
    int nparts = 0;
    uchar *owner;             /* which program loaded each byte of img, from 1 */
    int curpart = 0;
    int partprog[TAPE_PARTS_MAX], stop = 0;
    size_t partcode = 0;      /* where the wanted part's blocks start */
    size_t loader_vars = 0;   /* length of the loader without variables */
    int loads = 0, ncode = 0; /* LOAD CODEs of the loader, blocks since */
    long want[ZX_LOADS_MAX]; /* where the loader's LOADs put their blocks */
    int nwant = 0, nloaded = 0;
    size_t dbat = 0, dbend = 0; /* where it put the database */
    size_t gdbat = 0, gdbend = 0; /* where the last database went */
    struct { const uchar *at; size_t len; ushort addr; int part; }
	held[TAPE_PARTS_MAX];  /* blocks kept off another program's database */
    int nheld = 0;
    size_t dlen;
    const uchar *data;
    struct zx_stub stub[ZX_STUBS_MAX];
    int nstubs = 0, nextstub = 0;
    int chars[256][2];        /* each program's CHARS pokes, -1 if none */
    int charsby = 1;          /* the program that loaded the database */

    if (!tap && (filelen < 10 || memcmp(raw, "ZXTape!\x1a", 8) != 0))
	die("'%s' is not a ZX Spectrum TZX tape image.", inname);

    img = calloc(0x10000, 1);
    owner = calloc(0x10000, 1);
    /* Worst case the whole file is one code image; +2 guards the le16 reads. */
    codebuf = malloc((size_t)filelen + 2);
    if (!img || !owner || !codebuf) die("Out of memory loading '%s'.", inname);

    memset(chars, 0xFF, sizeof(chars));
    pos = tap ? 0 : 10; /* skip 10-byte TZX header */

    tape_parts = zx_tape_parts(raw, (size_t)filelen, tap, partprog);
    if (tape_parts < 1)
	tape_parts = 1;
    if (tape_part < 1 || tape_part > tape_parts)
	tape_part = 1;
    if (tape_part < tape_parts)
	stop = partprog[tape_part];

    while (zx_tape_block(raw, (size_t)filelen, tap, &pos, &data, &dlen))
    {
	if (dlen < 2) { pending_code = 0; pending_basic = 0; continue; }

	if (zx_tape_header(data, dlen))
	{
	    pending_code = pending_basic = 0;
	    if (data[1] == 0x03)                      /* type 3 = CODE    */
	    {
		pending_addr = data[14] | ((ushort)data[15] << 8);
		pending_code = 1;
	    }
	    else if (data[1] == 0x00)                 /* type 0 = PROGRAM */
	    {
		pending_basic = 1;                    /* its data is the loader */
		loader_vars = data[16] | ((size_t)data[17] << 8);
		if (curpart < 255)
		    curpart++;
		if (stop && curpart == stop)
		    break;	/* the next part starts here */
		if (tape_part > 1 && curpart == partprog[tape_part - 1])
		    partcode = codelen;
		loads = ncode = nwant = nloaded = 0;
		dbat = dbend = 0;
		if (nparts < TAPE_PARTS_MAX && (!nparts || parts[nparts - 1] != codelen))
		    parts[nparts++] = codelen;
	    }
	}
	else
	{
	    const uchar *payload = data + 1;   /* strip leading flag byte */
	    size_t paylen  = dlen - 2;   /* strip trailing checksum */

	    /* Capture the ZX loading screen (a ~6912-byte block; custom loaders
             * pad it slightly, so accept a small surplus). */
	    if (!loaded_screen() && paylen >= ZX_SCREEN_SIZE &&
		paylen <= ZX_SCREEN_SIZE + 0x40)
		loadscreen_keep(payload);

	    if (pending_basic)
	    {
		loads = zx_basic_code_loads(payload, paylen,
					    loader_vars, want, &nwant);
		zx_basic_chars(payload, paylen, loader_vars, chars[curpart]);
		nstubs = zx_loader_stubs(payload, paylen, stub);
		nextstub = 0;
	    }

	    /* The Quill's source database, saved after the game on its tape
	     * though the loader never asks for it (School II, The Envelope):
	     * it would land on top of the game. */
	    if (data[0] == 0xFF && pending_code && loads && ++ncode > loads
		&& pending_addr == QUILL_EDITOR_DB
		&& pending_addr >= dbat && pending_addr < dbend)
		;
	    else if (data[0] == 0xFF && pending_code) /* standard CODE data */
	    {
		size_t n = paylen, sigoff, k;
		int packed;

		/* LOAD "" CODE 60000 puts the block at 60000, whatever its
		 * header says: 24 Horas's font, saved from 31744, would land
		 * on the database's text. */
		if (nloaded < nwant && want[nloaded] >= 0
		    && want[nloaded] != 0x4000)
		    pending_addr = (ushort)want[nloaded];
		nloaded++;
		if (n > (size_t)(0x10000 - pending_addr))
		    n = (size_t)(0x10000 - pending_addr);

		/* A tape may hold two versions of a game, each with its own
		 * loader: The Curse of Shaleth's alternate #2 has one with
		 * graphics and a shorter text-only one at the same address.
		 * Code from a later program that covers the database another
		 * program loaded clears what that program loaded, so the
		 * shorter version is not left with the longer one's tail. */
		sigoff = zx_find_signature(img);
		if (sigoff && sigoff >= pending_addr && sigoff < pending_addr + n
		    && owner[sigoff] && owner[sigoff] != curpart)
		{
		    uchar old = owner[sigoff];
		    for (k = 0; k < 0x10000; k++)
			if (owner[k] == old)
			    img[k] = owner[k] = 0;
		    moved = NULL;
		}

		/* A program after the game's that is no game itself would
		 * land on its database: Bored of the Rings' side B goes on
		 * with Delta 4's tape magazine, whose code sits at 40000, or
		 * with CRL's QL ROM joke at 55000. Such a block is held back,
		 * and only put in place if its program then loads a database
		 * of its own. */
		if (gdbend && pending_addr < gdbend && pending_addr + n > gdbat
		    && owner[gdbat] && owner[gdbat] != curpart
		    && !zx_holds_signature(payload, n))
		{
		    if (nheld < TAPE_PARTS_MAX)
		    {
			held[nheld].at = payload;
			held[nheld].len = n;
			held[nheld].addr = pending_addr;
			held[nheld].part = curpart;
			nheld++;
		    }
		    pending_code = pending_basic = 0;
		    continue;
		}
		if (zx_holds_signature(payload, n))
		{
		    int h;
		    for (h = 0; h < nheld; h++)
			if (held[h].part == curpart)
			{
			    memcpy(img + held[h].addr, held[h].at, held[h].len);
			    memset(owner + held[h].addr, curpart, held[h].len);
			}
		}
		memcpy(img + pending_addr, payload, n);
		memset(owner + pending_addr, curpart, n);
		packed = zx_unpack(img, pending_addr, n);
		if (zx_holds_signature(payload, n))
		{
		    gdbat = dbat = pending_addr;
		    gdbend = dbend = pending_addr + n;
		}

		/* The loader may move it: Bugsy's .tap loads its code at
		 * 0x6057, but its database's pointers fit elsewhere. */
		for (sigoff = 0; sigoff + 12 < n; sigoff++)
		    if (zx_signature(payload + sigoff))
			break;
		if (sigoff + 12 < n && !moved && !packed
		    && !zx_db_fits(payload, n, sigoff, pending_addr))
		{
		    moved = payload;
		    movedlen = n;
		}
	    }
	    else if (data[0] == 0xFF && !pending_basic && nextstub < nstubs
		     && paylen == stub[nextstub].len
		     && stub[nextstub].addr + paylen <= 0x10000)
	    {
		/* A block the loader's own code reads: where it says. */
		memcpy(img + stub[nextstub].addr, payload, paylen);
		memset(owner + stub[nextstub].addr, curpart, paylen);
		nextstub++;
	    }
	    else if (!pending_basic &&                /* skip the BASIC loader */
		     !(paylen >= ZX_SCREEN_SIZE && paylen <= ZX_SCREEN_SIZE + 0x40))
	    {
		/* A headerless / non-standard data block: stash it as a
                 * candidate piece of a custom-loader code image. */
		memcpy(codebuf + codelen, payload, paylen);
		codelen += paylen;
	    }
	    pending_code = pending_basic = 0;
	}
    }

    /* Only the game's own loader sets its font: Zepherus's part 2 loader
     * points CHARS at a font part 1 never sees. */
    {
	ushort at = zx_find_signature(img);
	if (at && owner[at])
	    charsby = owner[at];
    }
    free(owner);
    zx_lumpsoft(img);
    /* Standard-loader game? The CODE blocks are already in place. Otherwise
     * rebuild from the gathered custom-loader code blocks. */
    if (moved)
    {
	memset(img, 0, 0x10000);
	if (!zx_place_code(img, moved, movedlen))
	    memset(img, 0, 0x10000);
    }
    /* A later part in headerless blocks: its own come first. */
    if (!zx_find_signature(img) && partcode)
	zx_place_code(img, codebuf + partcode, codelen - partcode);
    if (!zx_find_signature(img) && !zx_place_code(img, codebuf, codelen))
    {
	/* A tape may hold several parts, each a program and its headerless
	 * blocks (Murder Off Miami's side 1): the first part that holds a
	 * database is the game. */
	int i;
	for (i = 0; i < nparts; i++)
	{
	    size_t end = i + 1 < nparts ? parts[i + 1] : codelen;
	    memset(img, 0, 0x10000);
	    if (end > parts[i] &&
		zx_place_code(img, codebuf + parts[i], end - parts[i]))
		break;
	}
	if (i < nparts)
	    goto tzx_found;
	free(img);
	free(codebuf);
	free(raw);
	die("No Quill database found in '%s' (unsupported tape loader?).",
	    inname);
    }
tzx_found:
    if (chars[charsby][0] >= 0)
	img[23606] = (uchar)chars[charsby][0];
    if (chars[charsby][1] >= 0)
	img[23607] = (uchar)chars[charsby][1];

    zx_take(img);

    free(img);
    free(codebuf);
    free(raw);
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
