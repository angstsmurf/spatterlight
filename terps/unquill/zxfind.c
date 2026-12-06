/* zxfind.c: finding a Quill database in Spectrum memory, tapes and disks.
 *
 * This is the finder layer, as cpcfind.c and c64find.c are: each function
 * takes a buffer and gives what it finds, with no globals and no Glk, so
 * that Babel's quill.c can use them as well as UnQuill's loaders (load.c,
 * load_tape.c, load_disk.c), which lay the game down in zxmemory.
 *
 * Here: the signature and the test that a database fits where it is put;
 * the blocks of a tape, its BASIC loaders and the parts it holds; placing
 * headerless code, and the packers and protections some tapes undo as they
 * load; Multiface 3 saves, Zenobi's 128K build on a +3 disk, MGT
 * directories, and a TR-DOS disk's boot.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>

#include "codescan.h"
#include "quillhdr.h"
#include "zxfind.h"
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
 * trying each base from the top of RAM downward and accepting the first at
 * which the Quill database's own table pointers are self-consistent
 * (zx_quill_consistent). Returns 1 and copies the blocks into the absolute 64K
 * image 'img' on success. */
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

/* A tape gives no system variables, so a loader that points CHARS at a font
 * of its own, POKE 23606,lo and POKE 23607,hi (24 Horas: 96 and 233; 99Y
 * only the high byte, 200), has the pokes noted in chars[0] (low) and
 * chars[1] (high), for the image once the game's own loader is known: as
 * numbers written out, which is how they are. */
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
	    while (k < end && prog[k] >= '0' && prog[k] <= '9')
		addr = addr * 10 + (prog[k++] - '0');
	    if ((addr != 23606 && addr != 23607) || k + 6 >= end
		|| prog[k] != 0x0E)
		continue;
	    k += 6;
	    if (prog[k++] != ',' || k >= end || prog[k] < '0' || prog[k] > '9')
		continue;
	    while (k < end && prog[k] >= '0' && prog[k] <= '9')
		v = v * 10 + (prog[k++] - '0');
	    if (k < end && prog[k] == 0x0E && v < 256)
		chars[addr - 23606] = (int)v;
	}
	at = end;
    }
}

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

/* A packer some tapes' CODE blocks unpack themselves with (Bugsy's and Star
 * Reporter's, from 1998's .tap files): the block copies a stub to 0x5BC6
 * and returns into it. The stub moves the packed data down, then unpacks it
 * backwards to the top of memory, as literals up to a marker byte and copies
 * of what it has already unpacked, and jumps to the unpacked code that undoes
 * a second, run-length coding, also backwards. Each is done here on the 64K
 * image, from the block at `at`, `n` bytes long. Returns 1 if it was done. */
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


int zx_unpack(uchar *img, unsigned at, size_t n)
{
    unsigned stub, src, dst, cnt, hl, de, bc, rle, steps;
    uchar marker, a, c, run;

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

    /* Back from the end of the packed data, until the unpacked data meets
     * it. */
    hl = dst + cnt;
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
    if (hl != de
	|| !code_at(img, 0x10000, rle, zx_packer_rle, PAT_LEN(zx_packer_rle)))
	return 0;

    /* Runs: a count byte, its top bit saying whether the one byte below it
     * is repeated or that many bytes are copied. */
    hl = le16(img + rle + 13);
    de = le16(img + rle + 16);
    bc = le16(img + rle + 19);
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

/* --- Disks ---------------------------------------------------------------- */

/* A game saved from memory with a Multiface 3, as on the disk of Corporal
 * Stone: a file with no header, the memory from 0x5FE0, in which a run of a
 * byte is its length (2 bytes), the byte, and 37 ED CB. The BASIC beside it
 * does CLEAR 24543 and reads it there. */
#define MF3_BASE 0x5FE0
#define MF3_MIN_RUNS 8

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
 * read to `at`, into `buf` (64K and a block); its length, or 0. */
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
