/* zxfind.c: finding a Quill database in Spectrum memory, tapes and disks.
 *
 * This is the finder layer, as cpcfind.c and c64find.c are: each function
 * takes a buffer and gives what it finds, with no globals and no Glk, so
 * that Babel's quill.c can use them as well as UnQuill's loaders (load.c,
 * load_tape.c, load_disk.c), which hand on the game found (struct loaded).
 *
 * Its sections, in order:
 *   The database         the signature; whether a database fits its place
 *   Tapes                placing headerless code; TZX/TAP blocks; the
 *                        BASIC loaders' LOADs
 *   CHARS                the POKEs and code that point CHARS at a font
 *   Parts, loader stubs  the parts of a tape; the packers and protections
 *     and protections    some tapes undo as they load
 *   A tape put together  zx_tape_image() and its helpers
 *   Disks                Multiface 3 saves, Zenobi's 128K build, MGT
 *                        directories, +3 files, a TR-DOS disk's boot
 *   Whether a file       zx_file_has_quill(), which is all Babel asks
 *     holds a game
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>

#include "codescan.h"
#include "quillhdr.h"
#include "zxfind.h"
#include "cpcfind.h"
#include "../common_utils/dsk_image.h"

typedef unsigned char uchar;
typedef unsigned short ushort;

/* --- The database --------------------------------------------------------- */

/* Whether `a` is in the `len` bytes placed at `base`. */
static inline int in_image(unsigned a, unsigned base, size_t len)
{
    return a >= base && a < base + (unsigned)len;
}

/* For zx_quill_consistent(): whether the tables of `nobj` objects,
 * `nloc` locations and `nmsg` messages, and each of their entries, lie
 * within the image. */
static int tables_fit(const uchar *buf, size_t len, unsigned base,
			    unsigned nobj, unsigned nloc, unsigned nmsg,
			    unsigned objtab, unsigned loctab, unsigned msgtab,
			    unsigned conntab)
{
    unsigned i;

    if (!nobj || !nloc || !nmsg) return 0;
    /* The header pointers, and the full extent of each word-pointer table,
     * must lie within the loaded image. */
    if (!in_image(objtab, base, len) || !in_image(objtab + 2*nobj, base, len))
	return 0;
    if (!in_image(loctab, base, len) || !in_image(loctab + 2*nloc, base, len))
	return 0;
    if (!in_image(msgtab, base, len) || !in_image(msgtab + 2*nmsg, base, len))
	return 0;
    if (!in_image(conntab, base, len) || !in_image(conntab + 2*nloc, base, len))
	return 0;

    /* Each entry of those tables is itself a pointer into the image. */
    for (i = 0; i < nloc; i++)
	if (!in_image(le16(buf + loctab - base + 2*i), base, len)) return 0;
    for (i = 0; i < nobj; i++)
	if (!in_image(le16(buf + objtab - base + 2*i), base, len)) return 0;
    for (i = 0; i < nmsg; i++)
	if (!in_image(le16(buf + msgtab - base + 2*i), base, len)) return 0;
    for (i = 0; i < nloc; i++)
	if (!in_image(le16(buf + conntab - base + 2*i), base, len)) return 0;

    return 1;
}

/* Test whether a Quill database is self-consistent when the buffer 'buf'
 * (length 'len', signature at byte offset 'sigoff') is loaded at absolute
 * address 'base', interpreted with the early (late=0) or later (late=1) header
 * layout. The header stores absolute addresses for its tables, so only the
 * correct base makes every table pointer -- and every word-sized entry within
 * the location, object, message and connection tables -- fall inside the loaded
 * image. Returns 1 when all those pointers are in range. */
int zx_quill_consistent(const uchar *buf, size_t len, size_t sigoff,
			unsigned base, int late)
{
    unsigned end = base + (unsigned)len;
    const struct quill_header *h = quill_header(late);
    const uchar *hp;	/* the header */
    unsigned nobj, nloc, nmsg;
    unsigned resptab, proctab, objtab, loctab, msgtab, conntab, vocab;

    if (sigoff + 34 >= len) return 0;              /* header must fit in buffer */

    hp = buf + sigoff + 13;
    nobj = hp[h->nobj];
    nloc = hp[h->nloc];
    nmsg = hp[h->nmsg];

    resptab = le16(hp + h->resptab);
    proctab = le16(hp + h->proctab);
    objtab  = le16(hp + h->objtab);
    loctab  = le16(hp + h->loctab);
    msgtab  = le16(hp + h->msgtab);
    conntab = le16(hp + h->conntab);
    vocab   = le16(hp + h->vocab);

    if (!in_image(resptab, base, len) || !in_image(proctab, base, len)
	|| !in_image(vocab, base, len))
	return 0;
    if (!late && !tables_fit(buf, len, base, nobj, nloc, nmsg,
				   objtab, loctab, msgtab, conntab))
    {
	/* Die Strumpfovi's runner keeps other things where the header has
	 * the numbers; an early database's tables give them too (see
	 * early_derived_counts() in load.c). */
	unsigned t[4] = { objtab, loctab, msgtab, conntab }, n[3], k, nx;

	for (k = 0; k < 3; k++)
	{
	    if (!in_image(t[k + 1], base, len) || t[k + 1] + 1 >= end)
		return 0;
	    nx = le16(buf + t[k + 1] - base);
	    if (nx <= t[k] || (nx - t[k]) % 2 || nx - t[k] > 2 * 255)
		return 0;
	    n[k] = (nx - t[k]) / 2;
	}
	nobj = n[0];
	nloc = n[1];
	nmsg = n[2];
    }
    return tables_fit(buf, len, base, nobj, nloc, nmsg,
			    objtab, loctab, msgtab, conntab);
}

/* Whether the database is self-consistent read with the later header or
 * with the early one. */
int zx_db_fits(const uchar *buf, size_t len, size_t sigoff, unsigned base)
{
    return zx_quill_consistent(buf, len, sigoff, base, 1)
	|| zx_quill_consistent(buf, len, sigoff, base, 0);
}

/* Copy `len` bytes to `at` in a 64K image, cut at its top. */
void img_put(uchar *img, unsigned at, const uchar *data, size_t len)
{
    if (at >= 0x10000)
	return;
    if (len > 0x10000 - at)
	len = 0x10000 - at;
    memcpy(img + at, data, len);
}

/* Whether the 12 bytes at p are the Quill database signature: the game's
 * starting colours, as the Spectrum's control codes INK, PAPER, FLASH,
 * BRIGHT, INVERSE and OVER (0x10 to 0x15), each followed by its value. The
 * values must be ones the Spectrum accepts, so that a table that only counts
 * upwards through those numbers is not taken for one: A Shadow on Glass, a
 * Graphic Adventure Creator game, has 0x10 0x10 0x11 0x11 ... */
int zx_signature(const uchar *p)
{
    int k;

    for (k = 0; k < 6; k++)
	if (p[2 * k] != 0x10 + k)
	    return 0;
    return p[1] <= 9 && p[3] <= 9	/* INK, PAPER: 0-9 */
	   && (p[5] <= 1 || p[5] == 8)	/* FLASH, BRIGHT: 0, 1 or 8 */
	   && (p[7] <= 1 || p[7] == 8)
	   && p[9] <= 1 && p[11] <= 1;	/* INVERSE, OVER: 0 or 1 */
}

/* The address of the Quill signature in the Spectrum memory `mem`, a whole
 * 64K image, from 0x5C00 up, or 0. */
ushort zx_find_signature(const uchar *mem)
{
    ushort n, at;
    for (n = 0x5C00; n < 0xFFF5; n++)
	if (zx_signature(mem + n))
	    return n;
    /* None: the early runner prints the colours with LD BC,12; LD DE,sig;
     * CALL. Bajke's Slovenian release has longer system messages than its
     * Croatian one, and they run over the colours up to the header's extra
     * byte; the runner still points there (0x6775), and so does this. */
    for (n = 0x5C00; n < 0x7000; n++)
    {
	const uchar *p = mem + n;

	if (p[0] != 0x01 || p[1] != 0x0C || p[2] != 0x00 || p[3] != 0x11 || p[6] != 0xCD)
	    continue;
	at = (ushort)le16(p + 4);
	if (at > n && at < 0xFF00)
	    return at;
    }
    return 0;
}

/* PAW's runner has colours too, followed by the start and end of its fonts,
 * 0x944E and one or more 0x300-byte fonts on: Zenobi's re-releases of River
 * Software's games are PAW games ("A PAWed game" in The Cup, one font, at
 * 0x9437). So are El Cruzado (three fonts), and El Gato con Botas and La
 * Ley del Mas Fuerte, 128K games whose colours are at 0xD437 (two). */
int zx_is_paw(const uchar *mem, unsigned sig)
{
    unsigned fonts, end;

    if (sig < 0x5C00 || sig + 22 > 0xFFFF)
	return 0;
    fonts = mem[sig + 19] | mem[sig + 20] << 8;
    end = mem[sig + 21] | mem[sig + 22] << 8;
    return fonts == 0x944E && end > 0x944E && (end - 0x944E) % 0x300 == 0;
}

/* The database must fit the RAM from 0x5C00, every table entry in it, so
 * an unfinished one is not a game: the Robyn Hode A06 tapes hold the Quill
 * editor with a database whose header counts 198 messages and whose
 * table has 118, and whose vocabulary is Quill's default one. */
int zx_image_has_quill(const uchar *mem)
{
    ushort sig = zx_find_signature(mem);

    return sig >= 0x5C00 && !zx_is_paw(mem, sig)
	&& zx_db_fits(mem + 0x5C00, 0xA400, sig - 0x5C00, 0x5C00);
}

/* How many of the location, object and message texts start just after a
 * text's terminator (0x1F, stored complemented) when the database in `buf`
 * is placed at `base`, as zx_quill_consistent() takes it, which it must
 * have passed. */
int zx_text_starts(const uchar *buf, size_t len, size_t sigoff,
		   unsigned base, int late)
{
    const struct quill_header *h = quill_header(late);
    const uchar *hp = buf + sigoff + 13;
    unsigned count[3], table[3], i, k, at;
    int score = 0;

    count[0] = hp[h->nobj];
    count[1] = hp[h->nloc];
    count[2] = hp[h->nmsg];
    table[0] = le16(hp + h->objtab);
    table[1] = le16(hp + h->loctab);
    table[2] = le16(hp + h->msgtab);
    for (k = 0; k < 3; k++)
	for (i = 0; i < count[k]; i++)
	{
	    at = le16(buf + (table[k] - base + 2 * i)) - base;
	    if (at > 0 && at < len && buf[at - 1] == 0xFF - 0x1F)
		score++;
	}
    return score;
}

/* --- Tapes ---------------------------------------------------------------- */

/* Reconstruct a Spectrum RAM image from the code blocks of a custom-loader tape
 * (one whose game data rides in headerless blocks, so the standard-header pass
 * placed nothing). The blocks are concatenated in tape order, then located by
 * trying each base from the top of RAM downward and taking, of those at
 * which the Quill database's own table pointers are self-consistent
 * (zx_quill_consistent), the one where most texts start after another's end.
 * Returns 1 and copies the blocks into the absolute 64K image 'img' on
 * success. */
int zx_place_code(uchar *img, const uchar *codebuf, size_t codelen)
{
    size_t   sigoff;
    unsigned base, top, best = 0;
    int      late, best_score = -1;

    if (codelen < 16 || codelen > 0xC000) return 0;  /* must fit RAM at 0x4000+ */

    /* Find the Quill signature within the concatenated code image. */
    for (sigoff = 0; sigoff + 11 < codelen; sigoff++)
	if (zx_signature(codebuf + sigoff))
	    break;
    if (sigoff + 11 >= codelen)
    {
	/* No signature, but a block of the whole 48K is the memory from
	 * 0x4000, where the runner may still point at it (Bajke_Sl.tzx; see
	 * zx_find_signature()). */
	if (codelen != 0xC000)
	    return 0;
	memcpy(img + 0x4000, codebuf, codelen);
	return zx_find_signature(img) != 0;
    }

    /* Of the self-consistent placements, from the highest base that keeps
     * the image inside the 64K address space downward, take the one where
     * most texts start just after another's terminator: COLOSSAL.TAP's block
     * is consistent three bytes too high as well, where the table entries
     * land in the middle of the texts. */
    top = (unsigned)(0x10000 - codelen);
    for (base = top; base >= 0x4000; base--)
	for (late = 1; late >= 0; late--)
	    if (zx_quill_consistent(codebuf, codelen, sigoff, base, late))
	    {
		int score = zx_text_starts(codebuf, codelen, sigoff, base, late);
		if (score > best_score)
		{
		    best_score = score;
		    best = base;
		}
	    }
    if (best_score < 0)
	return 0;
    memcpy(img + best, codebuf, codelen);
    return 1;
}

int tzx_next(const uchar *raw, size_t len, size_t *pos, struct tzx_block *b)
{
    size_t p = *pos, skip;

    while (p < len)
    {
	uchar id = raw[p++];

	switch (id)
	{
	case 0x10: /* Standard Speed Data: pause(2) + len(2) + data */
	    if (p + 4 > len) return 0;
	    skip = 4;
	    b->dlen = le16(raw + p + 2);
	    break;
	case 0x11: /* Turbo Speed Data: 15 timings + len(3) + data */
	    if (p + 18 > len) return 0;
	    skip = 18;
	    b->dlen = le24(raw + p + 15);
	    break;
	case 0x14: /* Pure Data: 7 timings + len(3) + data */
	    if (p + 10 > len) return 0;
	    skip = 10;
	    b->dlen = le24(raw + p + 7);
	    break;
	case 0x12: p += 4; continue;				/* Pure Tone */
	case 0x13: if (p < len) p += 1 + 2 * (size_t)raw[p]; continue; /* Pulses */
	case 0x15: /* Direct Recording: 5 params + len(3) + samples */
	    if (p + 8 > len) return 0;
	    p += 8 + le24(raw + p + 5);
	    continue;
	case 0x20: p += 2; continue;				/* Pause */
	case 0x21: case 0x30:			/* Group Start, Text Description */
	    if (p < len) p += 1 + raw[p];
	    continue;
	case 0x22: case 0x25: continue;			/* Group End, Loop End */
	case 0x24: p += 2; continue;				/* Loop Start */
	case 0x19: case 0x2A: case 0x2B: /* Generalized Data, Stop if 48K,
					  * Signal Level: len(4) + data */
	    if (p + 4 > len) return 0;
	    p += 4 + (le24(raw + p) | (size_t)raw[p + 3] << 24);
	    continue;
	case 0x31: if (p + 1 < len) p += 2 + raw[p + 1]; continue; /* Message */
	case 0x32: if (p + 1 < len) p += 2 + le16(raw + p); continue; /* Archive Info */
	case 0x33: if (p < len) p += 1 + 3 * (size_t)raw[p]; continue; /* Hardware */
	case 0x35: /* Custom Info: id(16) + len(4) + data */
	    if (p + 20 > len) return 0;
	    p += 20 + (le24(raw + p + 16) | (size_t)raw[p + 19] << 24);
	    continue;
	case 0x5A: p += 9; continue;				/* Glue */
	default:
	    return 0; /* a block it does not know: stop walking */
	}
	b->id = id;
	b->params = raw + p;
	b->data = raw + p + skip;
	p += skip + b->dlen;
	if (p > len)
	    return 0;
	*pos = p;
	return 1;
    }
    return 0;
}

/* The next data block of a tape from *pos, which is left past it. A .tap
 * holds only the blocks, each len(2) + data; a .tzx has an id before each.
 * Returns 0 at the end of the tape, or at a block it does not know. */
int zx_tape_block(const uchar *raw, size_t filelen, int tap, size_t *pos,
		  const uchar **data, size_t *dlen)
{
    struct tzx_block b;

    if (tap)
    {
	size_t p = *pos;

	if (p + 2 > filelen)
	    return 0;
	*dlen = le16(raw + p);
	*data = raw + p + 2;
	p += 2 + *dlen;
	if (p > filelen)
	    return 0;
	*pos = p;
	return 1;
    }
    do
	if (!tzx_next(raw, filelen, pos, &b))
	    return 0;
    /* A byte or two between a header and its block is part of the
     * loader's signal, not a block (Beatle Quest). */
    while (b.id == 0x14 && b.dlen <= 2);
    *data = b.data;
    *dlen = b.dlen;
    return 1;
}

/* Whether a block is a standard header: flag 0x00, type(1), name(10),
 * datalen(2), param1/load address(2), param2(2), checksum(1). Some tapes
 * have a stray byte after the checksum (Crystal Quest from Pocket Money),
 * which the ROM does not read. Bajke's game is a headerless block with flag
 * 0 too, the 48K from 0x4000. */
int zx_tape_header(const uchar *data, size_t dlen)
{
    uchar sum = 0;
    size_t i;

    if (dlen < 19 || data[0] != 0x00)
	return 0;
    if (dlen == 19)
	return 1;
    if (dlen != 20 || data[1] > 3)
	return 0;
    for (i = 0; i < 19; i++)
	sum ^= data[i];
    return sum == 0;
}

void zx_tape_walk_begin(struct zx_tape_walk *w, const uchar *raw, size_t len,
			int tap)
{
    memset(w, 0, sizeof *w);
    w->raw = raw;
    w->len = len;
    w->tap = tap;
    w->pos = tap ? 0 : 10;	/* past a .tzx's header */
    w->type = -1;
}

/* A header holds for the one block after it, whatever that is. */
int zx_tape_next(struct zx_tape_walk *w)
{
    if (w->payload)		/* a data block was the last */
    {
	w->type = -1;
	w->payload = NULL;
    }
    if (!zx_tape_block(w->raw, w->len, w->tap, &w->pos, &w->data, &w->dlen))
	return ZX_TAPE_END;
    if (w->dlen < 2)
    {
	w->type = -1;
	return ZX_TAPE_SHORT;
    }
    if (zx_tape_header(w->data, w->dlen))
    {
	w->type = w->data[1];
	w->addr = le16(w->data + 14);
	w->vars = le16(w->data + 16);
	if (w->type == 0)
	    w->prog++;
	return ZX_TAPE_HEADER;
    }
    w->payload = w->data + 1;
    w->paylen = w->dlen - 2;
    return ZX_TAPE_DATA;
}

/* How often a BASIC program (len bytes, its variables from vars) says
 * LOAD ... CODE. Fills want[] with the address each LOAD ... CODE or
 * LOAD ... SCREEN$ gives, in the order they come, or -1 where a CODE has
 * none and the block goes where its header says; *nwant is how many. */
int zx_basic_code_loads(const uchar *prog, size_t len, size_t vars,
			long *want, int *nwant)
{
    size_t at = 0, end, i;
    int n = 0;

    *nwant = 0;

    if (vars < len)
	len = vars;
    while (at + 4 <= len)
    {
	int quoted = 0, load = 0;

	end = at + 4 + le16(prog + at+2);
	if (end > len)
	    end = len;
	for (i = at + 4; i < end; i++)
	{
	    uchar c = prog[i];

	    if (c == '"')
		quoted = !quoted;
	    if (quoted)
		continue;
	    if (c == 0x0E)		/* a number's binary form */
		i += 5;
	    else if (c == 0xEA)		/* REM */
		break;
	    else if (c == 0xEF)		/* LOAD */
		load = 1;
	    else if (c == ':')
		load = 0;
	    else if (c == 0xAA && load)	/* SCREEN$ */
	    {
		if (*nwant < ZX_LOADS_MAX)
		    want[(*nwant)++] = 0x4000;
		load = 0;
	    }
	    else if (c == 0xAF && load)	/* CODE */
	    {
		long addr = -1;
		size_t k = i + 1;

		while (k < end && prog[k] == ' ')
		    k++;
		if (k < end && prog[k] >= '0' && prog[k] <= '9')
		    for (addr = 0; k < end && prog[k] >= '0' && prog[k] <= '9'; k++)
			addr = addr * 10 + (prog[k] - '0');
		if (addr > 0xFFFF)
		    addr = -1;
		if (*nwant < ZX_LOADS_MAX)
		    want[(*nwant)++] = addr;
		n++;
		load = 0;
	    }
	}
	at = end;
    }
    return n;
}

/* --- CHARS: where a tape's font is --------------------------------------- */

/* A number a BASIC line gives at *k, written out (its digits, then the
 * hidden five-byte form) or as VAL "digits", which saves the five bytes:
 * Colossal Cave's loader has POKE VAL "23606", VAL "120". Returns 0 if
 * there is none, else 1 with *k after it. */
static int basic_number(const uchar *prog, size_t *k, size_t end, long *v)
{
    size_t at = *k;
    int val = at + 1 < end && prog[at] == 0xB0 && prog[at + 1] == '"';

    if (val)
	at += 2;
    if (at >= end || prog[at] < '0' || prog[at] > '9')
	return 0;
    *v = 0;
    while (at < end && prog[at] >= '0' && prog[at] <= '9' && *v < 100000)
	*v = *v * 10 + (prog[at++] - '0');
    if (at >= end || prog[at] != (val ? '"' : 0x0E) || at + (val ? 1 : 6) > end)
	return 0;
    /* BASIC goes by the hidden form, not the digits listed: Zut Alors!
     * shows POKE 23607,232 and pokes 229. */
    if (!val && prog[at + 1] == 0 && prog[at + 2] == 0 && prog[at + 5] == 0)
	*v = le16(prog + at + 3);
    *k = at + (val ? 1 : 6);
    return 1;
}

/* A tape gives no system variables, so a loader that points CHARS at a font
 * of its own, POKE 23606,lo and POKE 23607,hi (24 Horas: 96 and 233; 99Y
 * only the high byte, 200), has the pokes noted in chars[0] (low) and
 * chars[1] (high), for the image once the game's own loader is known. */
void zx_basic_chars(const uchar *prog, size_t len, size_t vars,
		    int chars[2])
{
    size_t at = 0, end, i;

    if (vars < len)
	len = vars;
    while (at + 4 <= len)
    {
	end = at + 4 + le16(prog + at+2);
	if (end > len)
	    end = len;
	for (i = at + 4; i + 13 < end; i++)
	{
	    long addr = 0, v = 0;
	    size_t k = i + 1;

	    if (prog[i] == '"')
		while (++i < end && prog[i] != '"')
		    ;
	    if (i >= end || prog[i] == 0xEA)	/* REM */
		break;
	    if (prog[i] != 0xF4)		/* POKE */
		continue;
	    if (!basic_number(prog, &k, end, &addr)
		|| (addr != ZX_CHARS && addr != ZX_CHARS + 1)
		|| k >= end || prog[k++] != ','
		|| !basic_number(prog, &k, end, &v) || v > 255)
		continue;
	    chars[addr - ZX_CHARS] = (int)v;
	}
	at = end;
    }
}

void zx_set_chars(uchar *img, unsigned chars)
{
    img[ZX_CHARS] = chars & 0xFF;
    img[ZX_CHARS + 1] = chars >> 8;
}

/* Whether CHARS as `chars` would point at a font in the 64K `img`: in RAM,
 * a blank space, and most of the other characters drawn. */
int zx_font_fits(const uchar *img, unsigned chars)
{
    static const uchar blank[8] = { 0 };
    int c, drawn = 0;

    if (chars + 256 < 0x5C00 || chars + 1024 > 0x10000
	|| memcmp(img + chars + 256, blank, 8))
	return 0;
    for (c = 33; c < 128; c++)
	if (memcmp(img + chars + c * 8, blank, 8))
	    drawn++;
    return drawn >= 64;
}

/* A snapshot whose CHARS is still the ROM's, though the BASIC loader in it
 * POKEs CHARS at a font that is there (V - The Silver Saucer, Earthbound),
 * was made before the loader ran: CHARS is set as the loader would. */
void zx_snapshot_chars(uchar *img)
{
    unsigned prog = le16(img + ZX_PROG), vars = le16(img + ZX_VARS), to;
    int chars[2] = { -1, -1 };

    if (le16(img + ZX_CHARS) != 0x3C00 || prog < 0x5C00 || vars <= prog)
	return;
    zx_basic_chars(img + prog, vars - prog, vars - prog, chars);
    if (chars[0] < 0 && chars[1] < 0)
	return;
    to = (unsigned)(chars[1] < 0 ? 0x3C : chars[1]) << 8
	| (unsigned)(chars[0] < 0 ? 0 : chars[0]);
    if (zx_font_fits(img, to))
    {
	zx_set_chars(img, to);
    }
}

/* The font that machine code in the `len` bytes at `code` points CHARS at,
 * if it is one in the 64K `img`, else 0. A loader's stub does so before it
 * starts the runner, in one of these ways:
 *
 *   LD HL,font  LD (CHARS),HL			(Dracula, Prelude)
 *   LD A,hi  LD (CHARS+1),A  LD A,lo  LD (CHARS),A	(Ankebergsaventyret)
 *   LD HL,CHARS  LD (HL),lo  INC HL  LD (HL),hi	(The Prisoner of the
 *							 Village)
 *   LD A,lo  LD HL,CHARS  LD (HL),A  INC HL  LD A,hi  LD (HL),A  (The Helm)
 *
 * and the early runner has a routine of its own with two ways in, one for
 * the game's text and one for what the player types, both giving the ROM's
 * font until a game changes the first (Kontrabant 2, to LD HL,(nn)):
 *
 *   PUSH HL  LD HL,text  JR +4  PUSH HL  LD HL,3C00h  LD (CHARS),HL */
unsigned zx_code_chars(const uchar *code, size_t len, const uchar *img)
{
    static const uchar set[3] = { 0x22, 0x36, 0x5C };	/* LD (CHARS),HL */
    size_t i;

    for (i = 0; i + 16 <= len; i++)
    {
	const uchar *p = code + i;
	unsigned to = 0;

	if (p[0] == 0x21 && !memcmp(p + 3, set, 3))
	{
	    /* not PAUSE 7 and 8's, which font_init() knows */
	    if (p[6] != 0xAF && !(p[6] == 0x3E && p[7] == 0xFF))
		to = le16(p + 1);
	}
	else if (p[0] == 0x3E && p[2] == 0x32 && p[3] == 0x37 && p[4] == 0x5C
		 && p[5] == 0x3E && p[7] == 0x32 && p[8] == 0x36
		 && p[9] == 0x5C)
	    to = (unsigned)p[1] << 8 | p[6];
	else if (p[0] == 0x21 && p[1] == 0x36 && p[2] == 0x5C && p[3] == 0x36
		 && p[5] == 0x23 && p[6] == 0x36)
	    to = (unsigned)p[7] << 8 | p[4];
	else if (p[0] == 0x3E && p[2] == 0x21 && p[3] == 0x36 && p[4] == 0x5C
		 && p[5] == 0x77 && p[6] == 0x23 && p[7] == 0x3E
		 && p[9] == 0x77)
	    to = (unsigned)p[8] << 8 | p[1];
	else if (p[0] == 0xE5 && p[4] == 0x18 && p[5] == 4 && p[6] == 0xE5
		 && p[7] == 0x21 && !memcmp(p + 10, set, 3))
	{
	    if (p[1] == 0x21)
		to = le16(p + 2);
	    else if (p[1] == 0x2A && le16(p + 2) >= 0x5C00
		     && le16(p + 2) < 0xFFFF)
		to = le16(img + le16(p + 2));
	}
	if (to && zx_font_fits(img, to))
	    return to;
    }
    return 0;
}

/* Point CHARS in the 64K `img` at the font its code would, unless it is
 * at one already. */
void zx_image_chars(uchar *img)
{
    unsigned to;

    if (zx_font_fits(img, le16(img + ZX_CHARS)))
	return;
    to = zx_code_chars(img + 0x5B00, 0x10000 - 0x5B00, img);
    if (to)
    {
	zx_set_chars(img, to);
    }
}

/* --- Parts, loader stubs and protections --------------------------------- */

/* Whether a signature is anywhere in the `len` bytes at p. */
int zx_holds_signature(const uchar *p, size_t len)
{
    size_t i;

    for (i = 0; i + 12 < len; i++)
	if (zx_signature(p + i))
	    return 1;
    return 0;
}

/* A tape may hold the parts of a game one after another, each with its own
 * BASIC loader: Future Zoo, Magus, Don't Panic. A part starts with each
 * program that loads a database unlike those before it; the same one twice
 * is a safety copy. Programs are numbered from 1. Fills start[] with the
 * program of each part and returns how many there are. */
int zx_tape_parts(const uchar *raw, size_t filelen, int tap, int *start)
{
    const uchar *seen[ZX_TAPE_PARTS_MAX];
    size_t seenlen[ZX_TAPE_PARTS_MAX];
    struct zx_tape_walk w;
    int kind, n = 0, i;

    zx_tape_walk_begin(&w, raw, filelen, tap);
    while ((kind = zx_tape_next(&w)) != ZX_TAPE_END)
    {
	const uchar *p = w.payload;
	size_t len = w.paylen;

	if (kind != ZX_TAPE_DATA || w.type == 0 || n >= ZX_TAPE_PARTS_MAX
	    || (n && start[n-1] == w.prog)
	    || (w.type == 3 && w.addr == QUILL_EDITOR_DB)
	    || !zx_holds_signature(p, len))
	    continue;
	for (i = 0; i < n; i++)
	    if (seenlen[i] == len && !memcmp(seen[i], p, len))
		break;
	if (i == n)
	{
	    seen[n] = p;
	    seenlen[n] = len;
	    start[n++] = w.prog;
	}
    }
    return n;
}

/* Lumpsoft's protection (The Key to Time, the Sentient tape): the loader
 * at 0xFB00 times the tones that end the tape for a key byte, XORs the
 * 9744 bytes from 0x7D00 with it, and jumps to the runner. That timing is
 * the ROM's and the tape's, so here each key is tried in turn: the one
 * that starts the most texts just after another's end is taken. */
void zx_lumpsoft(uchar *img)
{
    static const short code[] = {	/* LD DE,from; LD BC,count; ... */
	0x11, ANY, ANY, 0x01, ANY, ANY, 0x1A, 0xAE, 0x12, 0x13, 0x0D,
	0x20, 0xF9, 0x10, 0xF7, 0xC9 };
    static const short run[] = { 0xDD, 0xE5, 0xF5, 0xC5, 0xD5, 0xE5,
	0x3E, 0x01, 0xD3, 0xFE };	/* at 0xFB00 */
    unsigned from, len, i, key, sig, best_key = 0;
    int best = 0;
    uchar *copy;

    if (!code_at(img, 0x10000, 0xFB00, run, PAT_LEN(run))
	|| !code_at(img, 0x10000, 0xFBB7, code, PAT_LEN(code)))
	return;
    from = le16(img + 0xFBB8);
    /* The inner loop runs C times first, then 256 times for each of B - 1. */
    len = (img[0xFBBB] ? img[0xFBBB] : 256)
	+ 256 * (unsigned)((img[0xFBBC] ? img[0xFBBC] : 256) - 1);
    if (from < 0x5C00 || from + len > 0xFB00)
	return;
    copy = malloc(len);
    if (!copy)
	return;
    memcpy(copy, img + from, len);
    for (key = 0; key < 256; key++)
    {
	int late, n;

	for (i = 0; i < len; i++)
	    img[from + i] = copy[i] ^ key;
	sig = zx_find_signature(img);
	for (late = 0; sig && late < 2; late++)
	    if (zx_quill_consistent(img, 0x10000, sig, 0, late)
		&& (n = zx_text_starts(img, 0x10000, sig, 0, late)) > best)
	    {
		best = n;
		best_key = key;
	    }
    }
    for (i = 0; i < len; i++)
	img[from + i] = copy[i] ^ best_key;
    free(copy);
}

/* The ROM loads a loader asks for in its machine code: LD IX,addr; LD
 * DE,length; LD A,0xFF; SCF, maybe a PUSH, then CALL or JP 0x0556. Gilsoft's
 * own tapes (The Crystal Frog, The Globe, Murder Hunt, Time of the End) hide
 * such loads in a REM and read the game as headerless blocks, the last of
 * them onto the registers it then pops. Returns how many it found. */
int zx_loader_stubs(const uchar *p, size_t len, struct zx_stub *stub)
{
    static const short load[] = {	/* LD IX,addr; LD DE,length; */
	0xDD, 0x21, ANY, ANY, 0x11, ANY, ANY,	/* LD A,0xFF; SCF */
	0x3E, 0xFF, 0x37 };
    size_t i, k;
    int n = 0;

    for (i = 0; i + 14 <= len && n < ZX_STUBS_MAX; i++)
    {
	if (!code_at(p, len, i, load, PAT_LEN(load)))
	    continue;
	k = i + PAT_LEN(load);
	if (p[k] == 0xC5 || p[k] == 0xD5 || p[k] == 0xE5)
	    k++;			/* PUSH: where LD-BYTES returns to */
	if (k + 3 > len || (p[k] != 0xCD && p[k] != 0xC3)
	    || le16(p + k + 1) != 0x0556)
	    continue;
	stub[n].addr = (ushort)le16(p + i + 2);
	stub[n].len = (ushort)le16(p + i + 5);
	if (stub[n].addr >= 0x4000 && stub[n].len)
	    n++;
    }
    return n;
}

/* A loader that inverts a block in place before it runs it: LD HL,addr;
 * LD BC,length; then LD A,(HL); CPL; LD (HL),A; INC HL; DEC BC; LD A,B;
 * OR C (Runesoft's Robyn Hode, alternate #2). Returns 1 and the block if
 * there is one. */
int zx_loader_inverts(const uchar *p, size_t len, struct zx_stub *block)
{
    static const short flip[] = {	/* LD HL,addr; LD BC,length */
	0x21, ANY, ANY, 0x01, ANY, ANY,
	0x7E, 0x2F, 0x77, 0x23, 0x0B, 0x78, 0xB1 };
    size_t i;

    for (i = 0; i + PAT_LEN(flip) <= len; i++)
	if (code_at(p, len, i, flip, PAT_LEN(flip)))
	{
	    block->addr = (ushort)le16(p + i + 1);
	    block->len = (ushort)le16(p + i + 4);
	    return block->addr >= 0x4000 && block->len;
	}
    return 0;
}

/* A packer some tapes' CODE blocks unpack themselves with (Bugsy's and Star
 * Reporter's, from 1998's .tap files): the block copies a stub to 0x5BC6
 * and returns into it. The stub moves the packed data down, then unpacks it
 * backwards to the top of memory, as literals up to a marker byte and copies
 * of what it has already unpacked, and jumps to the unpacked code that undoes
 * a second, run-length coding, also backwards. zx_unpack() does both. */
static const short zx_packer_entry[] = {	/* LD HL,stub ... */
    0x21, ANY, ANY, 0x01, 0x34, 0x00, 0x11, 0xC6, 0x5B, 0xD5, 0xED,
    0xB0, 0xB7, 0xC9 };
static const short zx_packer_stub[] = {	/* LD DE,to; LD BC,count; LDIR ... */
    0x11, ANY, ANY, 0x01, ANY, ANY, 0xED, 0xB0, 0xEB, 0x11, ANY, ANY,
    0x2B, 0x7E, 0x1B, 0x12, 0xD6, ANY, 0x20, 0xF8, 0x2B, 0xB6, 0x28,
    0x14, 0x2B, 0xE5, 0x6E, 0x4F, 0xE6, 0x07, 0x67, 0x23, 0x19, 0xA9,
    0x0F, 0x0F, 0x0F, 0xC6, 0x03, 0x4F, 0xED, 0xB8, 0x13, 0xE1, 0xED,
    0x52, 0x19, 0x20, 0xDB, 0xC3 };
static const short zx_packer_rle[] = {	/* ... LD HL,from; LD DE,to; LD BC,n */
    0x21, ANY, ANY, 0x11, 0xCC, 0x5B, 0x01, 0x12, 0x00, 0xD5, 0xED,
    0xB0, 0x21, ANY, ANY, 0x11, ANY, ANY, 0x01, ANY, ANY, 0xC9, 0x7E,
    0x07, 0xCB, 0x3F, 0x2B, 0xED, 0xA8, 0xE0, 0x3D, 0xCB, 0xBF, 0x28,
    0xF3, 0x30, 0xF6, 0x23, 0x18, 0xF3 };


/* The packer's first stage: copies of what is already unpacked, and the
 * rest as it is. Works down from the packed data's end `hl` and the
 * unpacked data's top `de` until the two meet. Returns 0 if they do not. */
static int zx_unpack_copies(uchar *img, unsigned hl, unsigned de, uchar marker)
{
    unsigned steps;
    uchar a, c;

    for (steps = 0; steps < 0x20000; steps++)
    {
	if (hl <= 0x4000 || de <= 0x4000)
	    return 0;
	a = img[--hl];
	img[--de] = a;
	if (a != marker)
	    continue;
	a = img[--hl];
	if (a)		/* a copy; 0 is the marker byte itself */
	{
	    unsigned from = de + (img[--hl] | (unsigned)(a & 7) << 8) + 1;

	    c = (uchar)((a >> 3) + 3);
	    if (from >= 0x10000 || from < c || de < 0x4000 + c)
		return 0;
	    while (c--)
		img[de--] = img[from--];
	    de++;
	}
	if (hl == de)
	    break;
    }
    return hl == de;
}

/* Its second: runs, `bc` bytes of them, down from `hl` to `de`. A count
 * byte's top bit says whether the one byte below it is repeated or that
 * many bytes are copied. */
static int zx_unpack_runs(uchar *img, unsigned hl, unsigned de, unsigned bc)
{
    uchar c, run;

    while (bc)
    {
	c = img[hl];
	run = c & 0x80;
	c &= 0x7F;
	hl--;
	for (;;)
	{
	    if (hl < 0x4000 || de < 0x4000)
		return 0;
	    img[de--] = img[hl--];
	    if (!--bc)
		break;
	    c = (uchar)(c - 1) & 0x7F;
	    if (!c)
		break;
	    if (run)
		hl++;
	}
    }
    return 1;
}

/* Undo both codings on the 64K image, if the block at `at`, `n` bytes long,
 * starts with that packer. Returns 1 if it was done. */
int zx_unpack(uchar *img, unsigned at, size_t n)
{
    unsigned stub, src, dst, cnt, de, rle;
    uchar marker;

    if (n < PAT_LEN(zx_packer_entry) || at + n > 0x10000
	|| !code_at(img, 0x10000, at, zx_packer_entry,
		    PAT_LEN(zx_packer_entry)))
	return 0;
    stub = le16(img + at + 1);
    if (stub < at || stub + 0x34 + 2 > at + n
	|| !code_at(img, 0x10000, stub, zx_packer_stub,
		    PAT_LEN(zx_packer_stub)))
	return 0;
    src = stub + 0x34;		/* the packed data follows the stub */
    dst = le16(img + stub + 1);
    cnt = le16(img + stub + 4);
    de = le16(img + stub + 10);		/* the top of the unpacked data */
    marker = img[stub + 17];
    rle = le16(img + (stub + PAT_LEN(zx_packer_stub)));
    if (dst < 0x4000 || dst > src || src + cnt > 0x10000 || de <= dst + cnt)
	return 0;
    memmove(img + dst, img + src, cnt);

    if (!zx_unpack_copies(img, dst + cnt, de, marker)
	|| !code_at(img, 0x10000, rle, zx_packer_rle, PAT_LEN(zx_packer_rle)))
	return 0;
    return zx_unpack_runs(img, le16(img + rle + 13), le16(img + rle + 16),
			  le16(img + rle + 19));
}

/* --- A tape put together ------------------------------------------------ */

/* A loading screen's bitmap and attributes (decompressz80.h's
 * ZX_SCREEN_SIZE, which Babel's build does not include). */
#define ZX_SCREEN_LEN 6912

/* Whether a block of `len` bytes may be a loading screen: custom loaders
 * pad the 6912 bytes slightly. */
static int screen_sized(size_t len)
{
    return len >= ZX_SCREEN_LEN && len <= ZX_SCREEN_LEN + 0x40;
}

#define SHORTS_MAX 8	/* the short blocks kept, for a font set by code */

/* What zx_tape_image() knows as it reads a tape. Programs (BASIC loaders)
 * are numbered from 1, as zx_tape_walk counts them. */
struct zx_tape_state
{
    uchar *img;			/* the 64K Spectrum memory assembled */
    uchar *owner;		/* which program loaded each byte, from 1 */
    uchar *codebuf;		/* the headerless blocks, one after another */
    size_t codelen;
    size_t parts[ZX_TAPE_PARTS_MAX]; /* where each program's blocks start in it */
    int nparts;
    size_t partcode;		/* where the wanted part's blocks start */
    int curpart;		/* the program being read */
    int partprog[ZX_TAPE_PARTS_MAX], stop; /* each part's program; the next's */
    const uchar *moved;		/* a CODE block whose database is not where */
    size_t movedlen;		/* it loads */
    size_t gdbat, gdbend;	/* where the last database went */
    struct { const uchar *at; size_t len; ushort addr; int part; }
	held[ZX_TAPE_PARTS_MAX];	/* blocks kept off another program's database */
    int nheld;
    int chars[256][2];		/* each program's CHARS pokes, -1 if none */
    int part;			/* the part wanted, from 1 */
    const uchar *screen;	/* the first block the size of a screen */

    /* The current program's loader, and what it has loaded so far. */
    int loads, ncode;		/* its LOAD CODEs, and the CODE blocks since */
    long want[ZX_LOADS_MAX];	/* where its LOADs put their blocks */
    int nwant, nloaded;
    size_t dbat, dbend;		/* where it put the database */
    struct zx_stub stub[ZX_STUBS_MAX]; /* the blocks its machine code reads */
    int nstubs, nextstub;
    struct zx_stub flip;	/* the block it inverts, len 0 if none */
    uchar *flipped[ZX_STUBS_MAX]; /* inverted copies of such blocks */
    int nflipped;

    /* The first short blocks of the tape: one may be code that sets the
     * font, loaded where the image does not reach. */
    struct { const uchar *at; size_t len; } shorts[SHORTS_MAX];
    int nshorts;
};

/* A PROGRAM header: a new loader. Returns 0 if it starts the part after
 * the wanted one, where the reading stops. */
static int tape_program(struct zx_tape_state *t, int prog)
{
    t->curpart = prog < 255 ? prog : 255;
    if (t->stop && t->curpart == t->stop)
	return 0;
    if (t->part > 1 && t->curpart == t->partprog[t->part - 1])
	t->partcode = t->codelen;
    t->loads = t->ncode = t->nwant = t->nloaded = 0;
    t->dbat = t->dbend = 0;
    if (t->nparts < ZX_TAPE_PARTS_MAX
	&& (!t->nparts || t->parts[t->nparts - 1] != t->codelen))
	t->parts[t->nparts++] = t->codelen;
    return 1;
}

/* The BASIC loader itself: what it LOADs, POKEs and reads by machine code. */
static void tape_loader(struct zx_tape_state *t, const uchar *p, size_t len,
			size_t vars)
{
    t->loads = zx_basic_code_loads(p, len, vars, t->want, &t->nwant);
    zx_basic_chars(p, len, vars, t->chars[t->curpart]);
    t->nstubs = zx_loader_stubs(p, len, t->stub);
    t->nextstub = 0;
    if (!zx_loader_inverts(p, len, &t->flip))
	t->flip.len = 0;
}

/* The CODE block `payload` as the loader leaves it: inverted, if it is
 * the block the loader inverts. The copy lives as long as `t`. */
static const uchar *tape_unflip(struct zx_tape_state *t, const uchar *payload,
				size_t paylen, ushort addr)
{
    uchar *copy;
    size_t i;

    if (!t->flip.len || t->flip.addr != addr || t->flip.len != paylen
	|| t->nflipped == ZX_STUBS_MAX || !(copy = malloc(paylen)))
	return payload;
    for (i = 0; i < paylen; i++)
	copy[i] = payload[i] ^ 0xFF;
    t->flipped[t->nflipped++] = copy;
    return copy;
}

/* Put `n` bytes at `addr` in the image, as the current program's. */
static void tape_put(struct zx_tape_state *t, ushort addr, const uchar *p,
		     size_t n)
{
    memcpy(t->img + addr, p, n);
    memset(t->owner + addr, t->curpart, n);
}

/* Clears what program `part` loaded. */
static void tape_clear_part(struct zx_tape_state *t, uchar part)
{
    size_t k;

    for (k = 0; k < 0x10000; k++)
	if (t->owner[k] == part)
	    t->img[k] = t->owner[k] = 0;
    t->moved = NULL;
}

/* Holds a block back, for tape_put_held(). */
static void tape_hold(struct zx_tape_state *t, ushort addr,
		      const uchar *payload, size_t n)
{
    if (t->nheld >= ZX_TAPE_PARTS_MAX)
	return;
    t->held[t->nheld].at = payload;
    t->held[t->nheld].len = n;
    t->held[t->nheld].addr = addr;
    t->held[t->nheld].part = t->curpart;
    t->nheld++;
}

/* Puts the current program's held blocks in place. */
static void tape_put_held(struct zx_tape_state *t)
{
    int h;

    for (h = 0; h < t->nheld; h++)
	if (t->held[h].part == t->curpart)
	    tape_put(t, t->held[h].addr, t->held[h].at, t->held[h].len);
}

/* A standard CODE block, whose header says `addr`. */
static void tape_code_block(struct zx_tape_state *t, const uchar *payload,
			    size_t paylen, ushort addr)
{
    size_t n = paylen, sigoff;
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
	tape_clear_part(t, t->owner[sigoff]);

    /* A program after the game's that is no game itself would land on its
     * database: Bored of the Rings' side B goes on with Delta 4's tape
     * magazine, whose code sits at 40000, or with CRL's QL ROM joke at
     * 55000. Such a block is held back, and only put in place if its
     * program then loads a database of its own. */
    if (t->gdbend && addr < t->gdbend && addr + n > t->gdbat
	&& t->owner[t->gdbat] && t->owner[t->gdbat] != t->curpart && !holds)
    {
	tape_hold(t, addr, payload, n);
	return;
    }
    if (holds)
	tape_put_held(t);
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

/* A data block, after a header of type w->type (-1 if none) with w->addr. */
static void tape_data(struct zx_tape_state *t, const struct zx_tape_walk *w)
{
    const uchar *payload = w->payload;
    size_t paylen = w->paylen;
    int code = w->data[0] == 0xFF && w->type == 3;
    int basic = w->type == 0;

    if (!t->screen && screen_sized(paylen))
	t->screen = payload;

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
	tape_code_block(t, tape_unflip(t, payload, paylen, w->addr), paylen,
			w->addr);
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
static int tape_image(struct zx_tape_state *t)
{
    int i;

    zx_lumpsoft(t->img);
    /* A CODE block whose database doesn't fit where it loads (tape_data):
     * it alone is placed where it does. */
    if (t->moved)
    {
	memset(t->img, 0, 0x10000);
	if (!zx_place_code(t->img, t->moved, t->movedlen))
	    memset(t->img, 0, 0x10000);
    }
    /* Standard-loader game? The CODE blocks are already in place. Otherwise
     * rebuild from the gathered custom-loader code blocks: a later part in
     * headerless blocks has its own come first. */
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

/* Set CHARS in the image of a tape read as its loaders would: the POKEs of
 * the programs from the wanted part's first up to `charsby`, the one that
 * loaded the database, then failing a font there, a short block's code. */
static void tape_set_chars(struct zx_tape_state *t, int charsby)
{
    int p = t->part > 1 ? t->partprog[t->part - 2] + 1 : 1;

    if (p > charsby)
	p = charsby;
    for (; p <= charsby; p++)
    {
	unsigned lo = t->img[ZX_CHARS], hi = t->img[ZX_CHARS + 1], to;

	if (t->chars[p][0] >= 0)
	    lo = (unsigned)t->chars[p][0];
	if (t->chars[p][1] >= 0)
	    hi = (unsigned)t->chars[p][1];
	/* Not where no font is: Avior's instructions have a font the
	 * game loads over, and Fakultet's is made by code. */
	to = hi << 8 | lo;
	if (to == 0x3C00 || zx_font_fits(t->img, to))
	    zx_set_chars(t->img, to);
    }
    for (p = 0; p < t->nshorts; p++)
    {
	unsigned to;

	if (zx_font_fits(t->img, le16(t->img + ZX_CHARS)))
	    break;
	to = zx_code_chars(t->shorts[p].at, t->shorts[p].len, t->img);
	if (to)
	    zx_set_chars(t->img, to);
    }
}

/* Put together in the 64K `img` the memory a Spectrum holds once the tape
 * `raw` (`tap`: a .tap, the blocks with no block ids) has loaded part
 * `part`. Standard-loader games carry each CODE block behind a header
 * giving its load address, and those are copied straight into place, as
 * LOAD "" CODE puts them. Custom turbo-loader games (Bugsy) store the game
 * as headerless blocks with no load address: when the standard blocks
 * yield no database, those blocks are placed where their database fits.
 *
 * The tape is read up to the next part's program, so what the earlier
 * parts left in memory is there as it would be after loading them all, and
 * CHARS is set as the game's own loader POKEs it. Returns 1 if the image
 * holds a database, 0 if not, -1 if out of memory. */
int zx_tape_image(const uchar *raw, size_t len, int tap, int part,
		  uchar *img, struct zx_tape_game *game)
{
    struct zx_tape_state *t = calloc(1, sizeof *t);
    struct zx_tape_walk w;
    int kind, found = -1;
    int charsby = 1;		/* the program that loaded the database */
    ushort at;

    game->parts = 1;
    game->screen = NULL;
    if (!t)
	return -1;
    t->img = img;
    t->owner = calloc(0x10000, 1);
    /* Worst case the whole file is one code image; +2 guards the le16
     * reads. */
    t->codebuf = malloc(len + 2);
    if (!t->owner || !t->codebuf)
	goto out;
    memset(t->img, 0, 0x10000);
    memset(t->chars, 0xFF, sizeof t->chars);

    game->parts = zx_tape_parts(raw, len, tap, t->partprog);
    if (game->parts < 1)
	game->parts = 1;
    t->part = part < 1 || part > game->parts ? 1 : part;
    if (t->part < game->parts)
	t->stop = t->partprog[t->part];

    zx_tape_walk_begin(&w, raw, len, tap);
    while ((kind = zx_tape_next(&w)) != ZX_TAPE_END)
    {
	if (kind == ZX_TAPE_HEADER && w.type == 0 && !tape_program(t, w.prog))
	    break;	/* the next part starts here */
	if (kind == ZX_TAPE_DATA)
	{
	    tape_data(t, &w);
	    /* A short block may be a stub that sets the font, loaded where
	     * the image does not reach: The Helm's goes in the printer
	     * buffer. */
	    if (w.paylen <= 512 && t->nshorts < SHORTS_MAX)
	    {
		t->shorts[t->nshorts].at = w.payload;
		t->shorts[t->nshorts++].len = w.paylen;
	    }
	}
    }
    game->screen = t->screen;

    /* The game's own loader sets its font, or a program before it that
     * LOADs it does (The Tower of Despair, Olga 1), back to the last part's
     * loader. No later one: Zepherus's part 2 loader points CHARS at a font
     * part 1 never sees. */
    at = zx_find_signature(t->img);
    if (at && t->owner[at])
	charsby = t->owner[at];

    found = tape_image(t);
    if (found)
	tape_set_chars(t, charsby);
out:
    while (t->nflipped)
	free(t->flipped[--t->nflipped]);
    free(t->owner);
    free(t->codebuf);
    free(t);
    return found;
}

/* --- Disks ---------------------------------------------------------------- */

/* A game saved from memory with a Multiface 3, as on the disk of Corporal
 * Stone: a file with no header, the memory from 0x5FE0, in which a run of a
 * byte is its length (2 bytes), the byte, and 37 ED CB. The BASIC beside it
 * does CLEAR 24543 and reads it there. */
#define MF3_BASE 0x5FE0
#define MF3_MIN_RUNS 8		/* fewer runs than this: not such a file */

int zx_mf3_unpack(uchar *img, const uchar *data, size_t len)
{
    static const uchar mark[] = { 0x37, 0xED, 0xCB };
    size_t i, at = MF3_BASE;
    int runs = 0;
    ushort sig;

    for (i = 0; i < len && at < 0x10000; )
	if (len - i >= 6 && !memcmp(data + i + 3, mark, sizeof(mark)))
	{
	    size_t n = le16(data + i);

	    if (n > 0x10000 - at)
		n = 0x10000 - at;
	    memset(img + at, data[i + 2], n);
	    at += n;
	    i += 6;
	    runs++;
	}
	else
	    img[at++] = data[i++];
    if (runs < MF3_MIN_RUNS)
	return 0;
    sig = zx_find_signature(img);
    return sig >= MF3_BASE
	   && zx_db_fits(img + MF3_BASE, at - MF3_BASE, sig - MF3_BASE, MF3_BASE);
}

/* --- Zenobi's 128K +3 build --------------------------------------------- *
 * Zenobi's +3 disks of Bulbo, Deek's Deeds, the first part of the Curse of
 * Calutha and others hold the game as files NAME0 to NAME7 and CODE1 and
 * CODE2, which the BASIC loader reads: NAME2 (at 0x4000) is copied by CODE1
 * to bank 7 at 0xD000, NAME0 (at 0x4000) is unpacked by CODE2 to end at
 * 0x5B00, NAME1 (at 0x61A8) to end at 0x10000, and NAME3 to NAME7 go to
 * other banks. CODE1 then starts the game: it moves 0xD022 to 0xD6C9 of
 * bank 7, from NAME2, to 0x5B00. The game's database is all in the 48K
 * from 0x4000 so made; the banks hold the runner's own code. A file is
 * packed in zx_mf3_unpack's runs, but unpacked backwards in place, from
 * its end down: its first word is its packed length, the word there being
 * the one moved over it, and a run of a byte is 37 ED CB after the byte,
 * its count high and low. */
#define Z128_BLOCK	0x22	/* NAME2's bytes moved to 0x5B00 */
#define Z128_BLOCK_LEN	0x6A8
#define Z128_LOW	0x4000
#define Z128_HIGH	0x61A8

/* Unpack the file `d` of `len` bytes, read to `at`, to end at `end`, in
 * the 64K `mem`. Returns 0 if it is not packed so. */
static int z128_unpack(uchar *mem, unsigned at, const uchar *d, size_t len,
		       unsigned end)
{
    long hl, de = (long)end - 1, stop = (long)at - 1;
    size_t packed;

    if (len < 4 || at + len > 0x10000)
	return 0;
    memcpy(mem + at, d, len);
    packed = le16(d);
    if (packed + 2 > len)
	return 0;
    hl = (long)(at + packed);
    mem[at] = mem[hl];
    mem[at + 1] = mem[hl + 1];
    for (hl--; hl > stop; )
	if (hl - 5 > stop && mem[hl] == 0xCB && mem[hl - 1] == 0xED
	    && mem[hl - 2] == 0x37)
	{
	    uchar v = mem[hl - 3];
	    long n = mem[hl - 4] << 8 | mem[hl - 5];

	    if (!n || n > de + 1 - at)
		return 0;
	    hl -= 6;
	    while (n--)
		mem[de--] = v;
	}
	else if (de < (long)at)
	    return 0;
	else
	    mem[de--] = mem[hl--];
    return 1;
}

/* The +3DOS CODE file named `name` (11 characters, as cpm_name gives),
 * read to `at`, into `buf` (64K and a block); its length, or 0. *body is
 * set to where it starts in the volume. */
static size_t z128_file(const struct cpm_volume *vol, const char *name,
			unsigned at, uchar *buf, const uchar **body)
{
    char this[12];
    size_t n, flen;
    int i;

    for (i = 0; i < CPM_DIR_ENTRIES; i++)
    {
	if (!cpm_first_entry(vol, i))
	    continue;
	cpm_name(cpm_entry(vol, i), this);
	if (memcmp(this, name, 11))
	    continue;
	n = cpm_read(vol, i, buf, 0x10000 + 0x400, NULL);
	flen = le16(buf + 16);
	if (n < 128 || memcmp(buf, "PLUS3DOS\x1a", 9) || buf[15] != 3
	    || le16(buf + 18) != at || !flen
	    || flen > n - 128)
	    return 0;
	*body = buf + 128;
	return flen;
    }
    return 0;
}

int zx_z128_image(const struct cpm_volume *vol, int n, uchar *img)
{
    char name[12];
    uchar *buf = malloc(0x10000 + 0x400), *mem = calloc(0x10000, 1);
    const uchar *body;
    size_t len, last;
    int ok = 0;

    if (!buf || !mem)
	goto out;
    cpm_name(cpm_entry(vol, n), name);
    for (last = 11; last && name[last - 1] == ' '; last--)
	;
    if (last < 2 || name[last - 1] != '1')
	goto out;
    memset(img, 0, 0x10000);
    if (!(len = z128_file(vol, name, Z128_HIGH, buf, &body))
	|| !z128_unpack(img, Z128_HIGH, body, len, 0x10000))
	goto out;
    name[last - 1] = '2';
    if ((len = z128_file(vol, name, Z128_LOW, buf, &body))
	< Z128_BLOCK + Z128_BLOCK_LEN)
	goto out;
    memcpy(img + 0x5B00, body + Z128_BLOCK, Z128_BLOCK_LEN);
    name[last - 1] = '0';
    if (!(len = z128_file(vol, name, Z128_LOW, buf, &body))
	|| !z128_unpack(mem, Z128_LOW, body, len, 0x5B00))
	goto out;
    memcpy(img + Z128_LOW, mem + Z128_LOW, 0x5B00 - Z128_LOW);
    ok = 1;
out:
    free(mem);
    free(buf);
    return ok;
}

/* --- MGT (+D, DISCiPLE) disks -------------------------------------------- *
 * Zenobi sold games on +D disks as 48K snapshots, one for each part, which
 * the disk's loader picks between. The image holds its 80 tracks of ten
 * 512-byte sectors side by side: track 0 side 0, track 0 side 1, track 1...
 * The directory is the first four tracks of side 0, two 256-byte entries to
 * a sector: type, name, sector count (high byte first), first track (bit 7:
 * side 1) and sector. A file's sectors each end with the track and sector of
 * the next. A snapshot is the 48K from 0x4000 and nothing else; other files
 * start with a nine-byte header. */

/* Entry n is in track n/20 of side 0, whose tracks are every other one. */
const uchar *zx_mgt_entry(const uchar *raw, int n)
{
    return raw + (size_t)(n / 20) * 2 * 5120 + (n % 20) * 256;
}

/* Read the first `len` bytes of the file of directory entry `n` into `out`.
 * Returns 0 if the entry's sectors do not hold that much. */
int zx_mgt_file(const uchar *raw, int n, uchar *out, size_t len)
{
    const uchar *e = zx_mgt_entry(raw, n);
    int track = e[13], sector = e[14], count;
    size_t at = 0;

    for (count = e[11] << 8 | e[12]; count && at < len; count--)
    {
	const uchar *s;
	size_t take = len - at < 510 ? len - at : 510;

	if ((track & 0x7F) >= 80 || sector < 1 || sector > 10)
	    return 0;
	s = raw + (size_t)((track & 0x7F) * 2 + (track >> 7)) * 5120
	    + (sector - 1) * 512;
	memcpy(out + at, s, take);
	at += take;
	track = s[510];
	sector = s[511];
    }
    return at == len;
}

/* --- A +3 disk's files ------------------------------------------------- */

int zx_plus3_file(uchar *img, const uchar *data, size_t n, size_t size)
{
    ushort sig;

    if (!data)
    {
	/* Zenobi's 128K build, its database in the 48K from 0x4000. */
	sig = zx_find_signature(img);
	return sig >= 0x4000
	    && zx_db_fits(img + 0x4000, 0xC000, sig - 0x4000, 0x4000);
    }
    if (n >= 128 && !memcmp(data, "PLUS3DOS\x1a", 9))
    {
	unsigned at = data[18] | data[19] << 8;
	size_t flen = data[16] | data[17] << 8;

	if (data[15] != 3 || flen > n - 128)
	    return 0;
	img_put(img, at, data + 128, flen);
	sig = zx_find_signature(img);
	return sig && sig >= at && zx_db_fits(img + at, flen, sig - at, at);
    }
    if (size > n)
	return 0;
    if (zx_mf3_unpack(img, data, size))
	return 1;
    /* A file with no header, which the game's own loader reads to where it
     * belongs: April 7th's APRILC. It is placed as a headerless tape block
     * is. */
    memset(img, 0, 0x10000);
    return zx_place_code(img, data, size);
}

/* --- A TR-DOS disk read by its BASIC boot -------------------------------- *
 * Crystal Dream's CDINEUSU.TRD has one file, a BASIC "boot" whose REM
 * code reads the rest of the file with the TR-DOS ROM, a run of sectors to
 * an address each time (LD HL,addr; LD DE,(5CF4); LD BC,nn05; CALL 3D13:
 * B sectors, C 5 for "read", from the sector after the last one read),
 * and jumps (JP) to the packed game. Its entry moves an unpacker to
 * 0x5B8D and the packed data to the top (LDDR), and the unpacker writes
 * the game upwards from the entry:
 *   0LLLOOOO oooooooo   copy L+3 bytes from O bytes back
 *   10nnnnnn ...        copy n literal bytes (n 0: the end)
 *   11nnnnnn b          n+3 copies of b
 * It ends by poking three bytes from a table (ROM addresses here, which
 * change nothing) and jumping to the game. */

static const short trd_lz_entry[] = {
    0xCD, ANY, ANY, 0xF3, 0xED, 0x73, ANY, ANY, 0x21, ANY, ANY, 0x11,
    ANY, ANY, 0x01, ANY, ANY, 0xD5, 0xED, 0xB0, 0x21, ANY, ANY, 0x11,
    ANY, ANY, 0x01, ANY, ANY, 0xC9 };
static const short trd_lz_stub[] = {
    0xED, 0xB8, 0x21, ANY, ANY, 0x11, ANY, ANY, 0x06, 0x00, 0x7E, 0xCB,
    0x7F, 0x20, 0x1D, 0xE6, 0x0F, 0x47, 0xED, 0x6F, 0xC6, 0x03, 0x4F,
    0x23, 0x7B, 0x96, 0x23, 0xF9, 0x66, 0x6F, 0x7A, 0x98, 0x44, 0x67,
    0x78, 0x06, 0x00, 0xED, 0xB0, 0x60, 0x69, 0x39, 0x18, 0xDF, 0xE6,
    0x7F, 0x28, 0x19, 0x23, 0xCB, 0x77, 0x20, 0x05, 0x4F, 0xED, 0xB0,
    0x18, 0xD0, 0xE6, 0x3F, 0xC6, 0x03, 0x47, 0x7E, 0x23, 0x4E, 0x12,
    0x13, 0x10, 0xFC, 0x79, 0x18, 0xC2 };

/* Unpacks as the Z80 does, in place: a run reads its byte and the next
 * code before it writes, so the end code is read before the last run
 * covers it. */
static int trd_lz_unpack(uchar *img, unsigned entry)
{
    unsigned stub, from, to, cnt, hl, de, src, n, steps;
    uchar a, v;

    if (!code_at(img, 0x10000, entry, trd_lz_entry, PAT_LEN(trd_lz_entry)))
	return 0;
    stub = le16(img + entry + 9);
    from = le16(img + entry + 21);	/* the packed data's last byte */
    to = le16(img + entry + 24);		/* and where it is moved */
    cnt = le16(img + entry + 27);
    if (stub + PAT_LEN(trd_lz_stub) + 0x30 > 0x10000
	|| !code_at(img, 0x10000, stub, trd_lz_stub, PAT_LEN(trd_lz_stub))
	|| !cnt || from < 0x4000 + cnt - 1 || to < from || to > 0xFFFF)
	return 0;
    memmove(img + to - cnt + 1, img + from - cnt + 1, cnt);
    hl = le16(img + stub + 3);
    de = le16(img + stub + 6);
    if (hl != to - cnt + 1 || de < 0x4000 || de >= hl)
	return 0;

    a = img[hl];
    for (steps = 0; ; steps++)
    {
	if (steps > 0x10000 || hl > 0xFFFE || de > hl + 1)
	    return 0;
	if (!(a & 0x80))
	{
	    n = (unsigned)(a >> 4) + 3;
	    src = de - ((unsigned)(a & 0x0F) << 8 | img[hl + 1]);
	    if (src < 0x4000 || src >= de || de + n > 0x10000)
		return 0;
	    while (n--)
		img[de++] = img[src++];
	    hl += 2;
	    a = img[hl];
	    continue;
	}
	a &= 0x7F;
	if (!a)
	    break;
	hl++;
	if (a & 0x40)
	{
	    n = (unsigned)(a & 0x3F) + 3;
	    v = img[hl++];
	    a = img[hl];
	    if (de + n > 0x10000)
		return 0;
	    while (n--)
		img[de++] = v;
	}
	else
	{
	    if (de + a > 0x10000 || hl + a > 0xFFFF)
		return 0;
	    memmove(img + de, img + hl, a);
	    de += a;
	    hl += a;
	    a = img[hl];
	}
    }
    /* The poke table, after the stub's JP to the game. */
    for (n = 0; n < 3; n++)
    {
	unsigned at = le16(img + stub + 0x5B + 3 * n);

	if (at >= 0x4000)
	    img[at] = img[stub + 0x5B + 3 * n + 2];
    }
    return 1;
}

int trd_boot_image(const uchar *raw, size_t len, uchar *img)
{
    static const short read_call[] = {	/* LD HL,to; LD DE,(0x5CF4); */
	0x21, ANY, ANY, 0xED, 0x5B, 0xF4, 0x5C,	/* LD BC,n*256+5; */
	0x01, 0x05, ANY, 0xCD, 0x13, 0x3D };	/* CALL 0x3D13 */
    int n;

    if (len < 9 * 256 || raw[8 * 256 + 0xE7] != 0x10)
	return 0;
    for (n = 0; n < 128 && raw[n * 16]; n++)
    {
	const uchar *e = raw + n * 16;
	size_t at = (size_t)(e[15] * 16 + e[14]) * 256, blen, i, sector;
	unsigned entry = 0, reads = 0;

	if (e[0] == 1 || e[8] != 'B' || at >= len)
	    continue;
	blen = le16(e + 9);
	if (blen > len - at)
	    blen = len - at;
	/* The boot itself is read first; its reads go on from there. */
	sector = at / 256 + (blen + 255) / 256;
	memset(img, 0, 0x10000);
	for (i = 0; i + PAT_LEN(read_call) <= blen; i++)
	{
	    const uchar *p = raw + at + i;
	    size_t from = sector * 256, nb = (size_t)p[9] * 256;

	    if (!code_at(raw + at, blen, i, read_call, PAT_LEN(read_call)))
		continue;
	    if (from >= len)
		break;
	    if (nb > len - from)
		nb = len - from;
	    img_put(img, le16(p + 1), raw + from, nb);
	    sector += p[9];
	    reads++;
	    i += PAT_LEN(read_call) - 1;
	    if (i + 3 < blen && p[PAT_LEN(read_call)] == 0xC3)
		entry = le16(p + PAT_LEN(read_call) + 1);
	}
	if (reads && entry && trd_lz_unpack(img, entry))
	    return 1;
    }
    return 0;
}

ushort zx_trd_image(const uchar *raw, size_t len, uchar *img)
{
    ushort sig;
    int n;

    if (len < 9 * TRD_SECTOR || raw[8 * TRD_SECTOR + 0xE7] != 0x10)
	return 0;
    for (n = 0; n < TRD_ENTRIES; n++)
    {
	const uchar *e = raw + n * 16;
	size_t at, flen;

	if (e[0] == 0)
	    break;	/* the end of the catalogue */
	if (e[0] == 1 || e[8] != 'C')
	    continue;	/* deleted, or not code */
	at = (size_t)(e[15] * 16 + e[14]) * TRD_SECTOR;
	flen = e[11] | e[12] << 8;
	if (at >= len)
	    continue;
	if (flen > len - at)
	    flen = len - at;
	img_put(img, e[9] | e[10] << 8, raw + at, flen);
    }
    sig = zx_find_signature(img);
    if (!sig && trd_boot_image(raw, len, img))
	sig = zx_find_signature(img);
    if (!sig || !zx_db_fits(img + 0x5C00, 0xA400, sig - 0x5C00, 0x5C00))
	return 0;
    return sig;
}

/* --- Whether a file holds a game ------------------------------------------ */

/* A .dsk file: a Spectrum game is counted, a CPC one is not. */
static int no_cpc(void *ctx, const uchar *img)
{
    (void)ctx;
    (void)img;
    return 0;
}

static int plus3_game(void *ctx, uchar *img, const uchar *data, size_t n,
		      size_t size)
{
    if (!zx_plus3_file(img, data, n, size) || !zx_image_has_quill(img))
	return 0;
    ++*(int *)ctx;
    return 1;
}

/* Whether the blocks of a .tap cover it exactly. */
static int tap_blocks(const uchar *file, size_t len)
{
    size_t pos = 0;

    while (pos + 2 <= len)
    {
	size_t n = file[pos] | file[pos + 1] << 8;

	if (n < 2 || n > len - pos - 2)
	    return 0;
	pos += 2 + n;
    }
    return pos == len;
}

static int mgt_has_quill(const uchar *file, uchar *img)
{
    int n;

    for (n = 0; n < MGT_ENTRIES; n++)
	if ((zx_mgt_entry(file, n)[0] & 0x3F) == MGT_SNAP48
	    && zx_mgt_file(file, n, img + 0x4000, MGT_RAM)
	    && zx_image_has_quill(img))
	    return 1;
    return 0;
}

int zx_file_has_quill(const uchar *file, size_t len)
{
    uchar *img = calloc(0x10000, 1);
    int found = 0;

    if (!img)
	return 0;
    if (len >= 10 && !memcmp(file, "ZXTape!\x1a", 8))
	found = zx_tape_image(file, len, 0, 1, img, &(struct zx_tape_game){0})
	    > 0 && zx_image_has_quill(img);
    else if (len >= 8 && (!memcmp(file, "MV - CPC", 8)
			  || !memcmp(file, "EXTENDED", 8)))
	cpc_dsk_find(file, len, no_cpc, plus3_game, &found);
    else if (len == MGT_SIZE)
	found = mgt_has_quill(file, img);
    else if (len >= 9 * TRD_SECTOR && file[8 * TRD_SECTOR + 0xE7] == 0x10)
	found = zx_trd_image(file, len, img) && zx_image_has_quill(img);
    else if (tap_blocks(file, len))
	found = zx_tape_image(file, len, 1, 1, img, &(struct zx_tape_game){0})
	    > 0 && zx_image_has_quill(img);
    else if (len >= ZX_SNA_SIZE && memcmp(file, "MV - SNA", 8)
	     && memcmp(file, "VICE Snapshot File\x1a", 19))
    {
	/* A .sna: its header, then the RAM from 0x4000. */
	memcpy(img + 0x4000, file + ZX_SNA_HEADER, 0xC000);
	found = zx_image_has_quill(img);
    }
    free(img);
    return found > 0;
}
