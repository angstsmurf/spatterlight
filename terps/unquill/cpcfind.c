/* cpcfind.c: finding a Quill database on an Amstrad CPC tape or disk.
 *
 * A CPC game is a binary file the runner loads below its database, which
 * is at 0x1BD1 in every one (the CPCEMU snapshots, and the files on tape
 * and disk: some load at 0x0898, the runner and the database, others at
 * 0x0E48). The search here puts each file, or what a loader of its own
 * reads, in a 64K RAM image and looks for a database at CPC_DB. UnQuill's
 * loader (load.c) plays each image found as a part; Babel's quill.c only
 * asks whether there is one.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>

#include "cpcfind.h"
#include "../common_utils/dsk_image.h"

typedef unsigned char uchar;

/* For zx_quill_consistent(): whether the tables of `nobj` objects,
 * `nloc` locations and `nmsg` messages, and each of their entries, lie
 * within the image. */
static int tables_fit(const uchar *buf, size_t len, unsigned base,
			    unsigned nobj, unsigned nloc, unsigned nmsg,
			    unsigned objtab, unsigned loctab, unsigned msgtab,
			    unsigned conntab)
{
    unsigned end = base + (unsigned)len, i;

#define W16(o)   ((unsigned)buf[(o)] | ((unsigned)buf[(o)+1] << 8))
#define INIMG(a) ((unsigned)(a) >= base && (unsigned)(a) < end)
    if (!nobj || !nloc || !nmsg) return 0;
    /* The header pointers, and the full extent of each word-pointer table,
     * must lie within the loaded image. */
    if (!INIMG(objtab)  || !INIMG(objtab  + 2*nobj))           return 0;
    if (!INIMG(loctab)  || !INIMG(loctab  + 2*nloc))           return 0;
    if (!INIMG(msgtab)  || !INIMG(msgtab  + 2*nmsg))           return 0;
    if (!INIMG(conntab) || !INIMG(conntab + 2*nloc))           return 0;

    /* Each entry of those tables is itself a pointer into the image. */
    for (i = 0; i < nloc; i++) if (!INIMG(W16(loctab  - base + 2*i))) return 0;
    for (i = 0; i < nobj; i++) if (!INIMG(W16(objtab  - base + 2*i))) return 0;
    for (i = 0; i < nmsg; i++) if (!INIMG(W16(msgtab  - base + 2*i))) return 0;
    for (i = 0; i < nloc; i++) if (!INIMG(W16(conntab - base + 2*i))) return 0;

    return 1;

#undef W16
#undef INIMG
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
    size_t   zp  = sigoff + 13 + (late ? 1 : 0);   /* buffer offset of zxptr */
    unsigned nobj, nloc, nmsg;
    unsigned resptab, proctab, objtab, loctab, msgtab, conntab, vocab;

#define W16(o)   ((unsigned)buf[(o)] | ((unsigned)buf[(o)+1] << 8))
#define INIMG(a) ((unsigned)(a) >= base && (unsigned)(a) < end)

    if (sigoff + 34 >= len) return 0;              /* header must fit in buffer */

    nobj = buf[sigoff + 14];
    nloc = buf[sigoff + 15];
    nmsg = buf[sigoff + 16];

    resptab = W16(zp + 4);
    proctab = W16(zp + 6);
    objtab  = W16(zp + 8);
    loctab  = W16(zp + 10);
    msgtab  = W16(zp + 12);
    conntab = W16(zp + 14 + (late ? 2 : 0));
    vocab   = late ? W16(zp + 18) : W16(zp + 16);

    if (!INIMG(resptab) || !INIMG(proctab) || !INIMG(vocab))   return 0;
    if (!late && !tables_fit(buf, len, base, nobj, nloc, nmsg,
				   objtab, loctab, msgtab, conntab))
    {
	/* Die Strumpfovi's runner keeps other things where the header has
	 * the numbers; an early database's tables give them too (see
	 * early_derived_counts() in load.c). */
	unsigned t[4] = { objtab, loctab, msgtab, conntab }, n[3], k, nx;

	for (k = 0; k < 3; k++)
	{
	    if (!INIMG(t[k + 1]) || t[k + 1] + 1 >= end)
		return 0;
	    nx = W16(t[k + 1] - base);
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

#undef W16
#undef INIMG
}

/* The CPC interpreter sees the RAM from 0x1B00 to 0xC000. */
#define CPC_LO 0x1B00
#define CPC_HI 0xC000

int cpc_db_fits(const uchar *img)
{
    return zx_quill_consistent(img + CPC_LO, CPC_HI - CPC_LO,
			       CPC_DB - 13 - CPC_LO, CPC_LO, 1);
}

/* A CPC runner's INK that sets pen 1 only, with one operand: LD E,1; PUSH
 * BC; LD C,A; LD B,A; LD A,E; CALL &BC32 (SCR SET INK), PAPER being the
 * same with LD E,0 (Wolfman, 0x13FB). The other CPC runners read the pen
 * from the database first, LD E,A; INC BC; LD A,(BC) (Sub Sunk,
 * Videoworld, Orb Quest), so their INK has two. */
int cpc_has_ink_pen(const uchar *buf, size_t len)
{
    static const uchar sig[] = { 0x1E, 0x01, 0xC5, 0x4F, 0x47, 0x7B,
				 0xCD, 0x32, 0xBC };
    size_t i;

    for (i = 0; i + sizeof sig <= len; i++)
	if (!memcmp(buf + i, sig, sizeof sig))
	    return 1;
    return 0;
}

void img_put(uchar *img, unsigned at, const uchar *data, size_t len)
{
    if (at >= 0x10000)
	return;
    if (len > 0x10000 - at)
	len = 0x10000 - at;
    memcpy(img + at, data, len);
}

/* Its first 67 bytes sum to the word at 67. */
int amsdos_header(const uchar *h)
{
    unsigned sum = 0;
    int i;

    for (i = 0; i < 67; i++)
	sum += h[i];
    return sum && (sum & 0xFFFF) == (unsigned)(h[67] | h[68] << 8);
}

/* --- A database looked for anywhere -------------------------------------- */

/* A byte or word of what the interpreter would see of `img`, or -1
 * outside it. */
static int img_byte(const uchar *img, long addr)
{
    return addr < CPC_LO || addr >= CPC_HI ? -1 : img[addr];
}

static long img_word(const uchar *img, long addr)
{
    int lo = img_byte(img, addr), hi = img_byte(img, addr + 1);

    return lo < 0 || hi < 0 ? -1 : lo + 256L * hi;
}

/* How many operands a CPC database's action byte takes, or -1 if it is no
 * action: 0 to 16 none; SWAP, PLACE, PLUS, MINUS, LET and BEEP two; INK
 * (19) two unless the runner's takes the pen alone; the rest one. */
static int cpc_act_operands(uchar code, int ink_pen)
{
    if (code > 36)
	return -1;
    if (code < 17)
	return 0;
    switch (code)
    {
    case 29: case 30: case 33: case 34: case 35: case 36:
	return 2;
    case 19:
	return ink_pen ? 1 : 2;
    default:
	return 1;
    }
}

/* Whether every entry of both tables of the database at CPC_DB has only
 * known conditions (0 to 15) and actions, all of it in memory: a stricter
 * test than cpc_db_fits(), for a database looked for anywhere. */
static int tables_sound(const uchar *img)
{
    int t, n, ink_pen = cpc_has_ink_pen(img, CPC_DB);
    long e, c;

    for (t = 0; t < 2; t++)
	for (e = img_word(img, CPC_DB + 1 + 4 + 2 * t); ; e += 4)
	{
	    if ((n = img_byte(img, e)) < 0)
		return 0;
	    if (n == 0)
		break;
	    for (c = img_word(img, e + 2); (n = img_byte(img, c)) != 0xFF;
		 c += 1 + (n >= 13 ? 2 : 1))
		if (n < 0 || n > 15)
		    return 0;
	    for (c++; (n = img_byte(img, c)) != 0xFF; c += 1 + n)
		if (n < 0 || (n = cpc_act_operands((uchar)n, ink_pen)) < 0)
		    return 0;
	}
    return 1;
}

/* Out of every 100 characters of the first locations' texts of the
 * database at CPC_DB, how many a CPC prints as text (expch_cpc): letters
 * and the like, a new line, 0x14, and in a compressed game (its dictionary
 * starting with 0x80) the codes above 164 that stand for words. Code and
 * other data read as a database scores 0 on the tapes tried, the games 46
 * (Wolfman's disk) to 100. */
static int text_score(const uchar *img)
{
    int nloc = img_byte(img, CPC_DB + 2);
    int compressed = img_byte(img, CPC_DB + 29) == 0x80;
    long loctab = img_word(img, CPC_DB + 11), a;
    int i, k, c, good = 0, all = 0;

    for (i = 0; i < nloc && i < 10; i++)
	for (a = img_word(img, loctab + 2 * i), k = 0; k < 400; k++, all++)
	{
	    if ((c = img_byte(img, a + k)) < 0)
		return 0;
	    if ((c = 0xFF - c) == 0)
		break;
	    if ((c >= 0x20 && c < 0x7F) || c == 0x0D || c == 0x14
		|| (compressed && c > 164))
		good++;
	}
    return all < 20 ? 0 : good * 100 / all;
}

/* Search the `len` bytes at `flat` (a disk's sectors, or a tape's blocks,
 * one after the other) for a CPC database at every place. Each one found is
 * laid down with what comes before it so that it is at CPC_DB, and counted
 * if its tables hold only known conditions and actions and its locations
 * read as text. Returns how many were, or with the sign flipped if `found`
 * asked to stop. */
static int search_raw(const uchar *flat, size_t len, uchar *img,
		      cpc_found_fn found, void *ctx)
{
    size_t p, lo = CPC_DB - CPC_LO, n, from;
    int count = 0;

    for (p = lo; p + 0x200 < len; p++)
    {
	n = len - (p - lo) < CPC_HI - CPC_LO ? len - (p - lo) : CPC_HI - CPC_LO;
	if (!zx_quill_consistent(flat + p - lo, n, CPC_DB - 13 - CPC_LO,
				 CPC_LO, 1))
	    continue;
	memset(img, 0, 0x10000);
	from = p > CPC_DB ? p - CPC_DB : 0;	/* offset of what goes in img */
	n = len - from < 0x10000 - (from + CPC_DB - p)
	    ? len - from : 0x10000 - (from + CPC_DB - p);
	memcpy(img + from + CPC_DB - p, flat + from, n);
	if (tables_sound(img) && text_score(img) >= 30)
	{
	    count++;
	    if (found(ctx, img))
		return -count;
	}
    }
    return count;
}

/* --- Tapes --------------------------------------------------------------- */

/* A CPC tape (.cdt) is a TZX file of turbo blocks. A file is written in
 * records of up to 2K, each a header block (sync 0x2C: name, record number,
 * last-record flag, type, the record's length and address) and a data block
 * (sync 0x16: the record in 256-byte segments, each followed by a 2-byte
 * CRC). Each binary file's records are put in place in a RAM image; when its
 * last record is in, the image is tried.
 *
 * CRL's Rod Pike tapes load each part with a loader of their own (in the
 * file WOLFMAN n, run at 0xA80C, on Wolfman): 15 to 17 records of 0xA00
 * bytes with no header blocks and sync byte 0x00, put one after the other.
 * Wolfman's go from 0x0E10, the runner starting at 0x0E48; Dracula's parts
 * from 0x0708 and 0x055E. Such a run of records is kept apart, and when it
 * ends it is tried at each address that puts a database at CPC_DB. */
struct tape
{
    uchar *img, *run;
    unsigned run_len;
    int count, stop;
    cpc_found_fn found;
    void *ctx;
};

static void tape_found(struct tape *t)
{
    t->count++;
    if (t->found(t->ctx, t->img))
	t->stop = 1;
}

static void tape_try_run(struct tape *t)
{
    unsigned at, len;

    for (at = 0; t->run_len && at < CPC_DB && at + t->run_len > CPC_DB + 0x100;
	 at++)
    {
	len = t->run_len < 0x10000u - at ? t->run_len : 0x10000u - at;
	memset(t->img, 0, 0x10000);
	memcpy(t->img + at, t->run, len);
	if (cpc_db_fits(t->img))
	{
	    tape_found(t);
	    break;
	}
    }
    t->run_len = 0;
}

int cpc_cdt_find(const uchar *raw, size_t end, cpc_found_fn found, void *ctx)
{
    uchar *all, *whole;		/* every data block's data; as it is stored */
    uchar *fix;			/* a block's data with its sync bit dropped */
    uchar *tail;		/* a data block found inside a header block */
    size_t all_len = 0, whole_len = 0, pos = 10;
    unsigned rec_at = 0, rec_len = 0;
    int rec_binary = 0, rec_last = 0, have_header = 0;
    struct tape t;

    if (end < 10 || memcmp(raw, "ZXTape!\x1a", 8) != 0)
	return -1;
    t.img = calloc(0x10000, 1);
    t.run = malloc(0x10000);
    all = malloc(end);
    whole = malloc(end);
    fix = malloc(end);
    tail = malloc(end);
    t.run_len = 0;
    t.count = t.stop = 0;
    t.found = found;
    t.ctx = ctx;
    if (!t.img || !t.run || !all || !whole || !fix || !tail)
	goto out;

    while (pos < end && !t.stop)
    {
	uchar id = raw[pos++];
	size_t dlen, skip, i;
	const uchar *data;

	switch (id)
	{
	case 0x10: skip = 4;  if (pos + 4 > end) goto done;
	    dlen = raw[pos + 2] | (size_t)raw[pos + 3] << 8; break;
	case 0x11: skip = 18; if (pos + 18 > end) goto done;
	    dlen = raw[pos + 15] | (size_t)raw[pos + 16] << 8 | (size_t)raw[pos + 17] << 16; break;
	case 0x14: skip = 10; if (pos + 10 > end) goto done;
	    dlen = raw[pos + 7] | (size_t)raw[pos + 8] << 8 | (size_t)raw[pos + 9] << 16; break;
	case 0x12: pos += 4; continue;	/* pure tone */
	case 0x13: if (pos < end) pos += 1 + 2 * (size_t)raw[pos]; continue;	/* pulses */
	case 0x15: if (pos + 8 > end) goto done;	/* direct recording */
	    pos += 8 + (raw[pos + 5] | (size_t)raw[pos + 6] << 8 | (size_t)raw[pos + 7] << 16);
	    continue;
	case 0x20: pos += 2; continue;	/* pause */
	case 0x21: case 0x30: if (pos < end) pos += 1 + raw[pos]; continue;	/* group, text */
	case 0x22: case 0x25: continue;	/* group end, loop end */
	case 0x24: pos += 2; continue;	/* loop start */
	case 0x2A: case 0x2B: case 0x19:	/* stop if 48K, signal level, generalized */
	    if (pos + 4 > end) goto done;
	    pos += 4 + (raw[pos] | (size_t)raw[pos + 1] << 8 | (size_t)raw[pos + 2] << 16
			| (size_t)raw[pos + 3] << 24);
	    continue;
	case 0x31: if (pos + 1 < end) pos += 2 + raw[pos + 1]; continue;	/* message */
	case 0x32: if (pos + 1 < end) pos += 2 + (raw[pos] | (size_t)raw[pos + 1] << 8); continue;
	case 0x33: if (pos < end) pos += 1 + 3 * (size_t)raw[pos]; continue;	/* hardware */
	case 0x35: if (pos + 20 > end) goto done;	/* custom info */
	    pos += 20 + (raw[pos + 16] | (size_t)raw[pos + 17] << 8 | (size_t)raw[pos + 18] << 16
			 | (size_t)raw[pos + 19] << 24);
	    continue;
	case 0x5A: pos += 9; continue;	/* glue */
	default: goto done;
	}
	data = raw + pos + skip;
	pos += skip + dlen;
	if (pos > end || dlen < 1)
	    goto done;
	/* The CPC reads pilot one bits until a zero bit, the sync, and the
	 * data follows it. A turbo block whose sync pulses are a one bit (the
	 * last block of Prison Blues: 1667 and 1825 T) holds that zero bit as
	 * its first data bit: drop the ones before it and it. */
	if (id == 0x11 && (raw[pos - dlen - 16] | raw[pos - dlen - 15] << 8)
		+ (raw[pos - dlen - 14] | raw[pos - dlen - 13] << 8)
		> (raw[pos - dlen - 12] | raw[pos - dlen - 11] << 8)
		+ (raw[pos - dlen - 10] | raw[pos - dlen - 9] << 8))
	{
	    size_t bit = 0, nbits = dlen * 8;

	    while (bit < nbits && (data[bit >> 3] >> (7 - (bit & 7)) & 1))
		bit++;
	    bit++;	/* the sync bit */
	    if (bit + 8 > nbits)
		continue;
	    dlen = (nbits - bit) / 8;
	    for (i = 0; i < dlen; i++, bit += 8)
		fix[i] = (uchar)(data[bit >> 3] << (bit & 7)
				 | (bit & 7 ? data[(bit >> 3) + 1] >> (8 - (bit & 7)) : 0));
	    data = fix;
	}
    block:
	if (data[0] != 0x2C)
	{
	    for (i = 0; 1 + i * 258 + 256 <= dlen; i++, all_len += 256)
		memcpy(all + all_len, data + 1 + i * 258, 256);
	    memcpy(whole + whole_len, data + 1, dlen - 1);
	    whole_len += dlen - 1;
	}

	if (data[0] == 0x00 && !have_header && dlen > 5)	/* no header */
	{
	    for (i = 0; 1 + i * 258 + 256 <= dlen - 4
			&& t.run_len + 256 <= 0x10000; i++, t.run_len += 256)
		memcpy(t.run + t.run_len, data + 1 + i * 258, 256);
	    continue;
	}
	if (t.run_len)
	    tape_try_run(&t);
	if (t.stop)
	    break;

	if (data[0] == 0x2C && dlen >= 65)	/* a record's header */
	{
	    const uchar *h = data + 1;

	    rec_binary = (h[18] & 0x0E) == 2;
	    rec_last = h[17] != 0;
	    rec_len = h[19] | h[20] << 8;
	    rec_at = h[21] | h[22] << 8;
	    if (h[23])	/* a file's first record: a fresh image */
		memset(t.img, 0, 0x10000);
	    have_header = 1;
	    /* One tape of The Colour of Magic (side B) has a header block
	     * and the data block after it dumped as one turbo block: the
	     * header's 256 bytes and CRC, then the pilot ones, the zero bit
	     * and the data's sync byte 0x16, at any bit. Go on with that. */
	    if (dlen > 259 + 32 + 1 + 259)
	    {
		size_t bit = 259 * 8, nbits = dlen * 8, ones = 0;

		for (; bit + 9 <= nbits; bit++)
		{
		    if (data[bit >> 3] >> (7 - (bit & 7)) & 1)
		    {
			ones++;
			continue;
		    }
		    if (ones >= 256)
			break;
		    ones = 0;
		}
		bit++;	/* the zero bit */
		if (bit + 8 * 259 <= nbits)
		{
		    dlen = (nbits - bit) / 8;
		    for (i = 0; i < dlen; i++, bit += 8)
			tail[i] = (uchar)(data[bit >> 3] << (bit & 7)
					  | (bit & 7 ? data[(bit >> 3) + 1] >> (8 - (bit & 7)) : 0));
		    if (tail[0] == 0x16)
		    {
			data = tail;
			goto block;
		    }
		}
	    }
	}
	else if (data[0] == 0x16 && have_header)	/* its data */
	{
	    have_header = 0;
	    if (!rec_binary)
		continue;
	    for (i = 0; i * 256 < rec_len && 1 + i * 258 + 256 <= dlen; i++)
		img_put(t.img, rec_at + i * 256u, data + 1 + i * 258,
			rec_len - i * 256 < 256 ? rec_len - i * 256 : 256);
	    if (rec_last && cpc_db_fits(t.img))
		tape_found(&t);
	}
    }
done:
    if (!t.stop)
	tape_try_run(&t);
    if (!t.count)	/* a loader of its own */
	t.count = abs(search_raw(all, all_len, t.img, found, ctx));
    if (!t.count)	/* one that reads a block whole, without CRCs */
	t.count = abs(search_raw(whole, whole_len, t.img, found, ctx));
out:
    free(tail);
    free(fix);
    free(whole);
    free(all);
    free(t.run);
    free(t.img);
    return t.count;
}

/* --- Disks --------------------------------------------------------------- */

/* A cracked game packed by a run-length packer (the Falcon Hacker crack of
 * Dracula): the file's exec address copies the unpacker to 0x0040 and runs
 * it there. It works down from the packed data's last byte and the game's
 * last, until the game's first: a byte other than the marker is itself;
 * the marker after a count and a byte (reading down) is the count of that
 * byte, and the marker after 2 is the marker. Unpacks into `img`, which
 * holds the file, and returns 1, if the code at `exec` is that unpacker.
 * 0xFF in the patterns matches any byte. */
static int cpc_unrun(uchar *img, unsigned exec)
{
    static const uchar copier[] = {
	0xF3, 0x21, 0xFF, 0xFF, 0x11, 0x40, 0x00, 0x01, 0x00, 0x01, 0xD5,
	0xED, 0xB0, 0xC9
    };
    static const uchar unpacker[] = {
	0xDD, 0x21, 0xFF, 0xFF, 0x21, 0xFF, 0xFF, 0x11, 0xFF, 0xFF, 0xDD,
	0x7E, 0x00, 0xFE, 0xFF, 0x20, 0x22, 0xDD, 0x7E, 0xFF, 0xFE, 0x02,
	0x28, 0x14, 0xD5, 0x4F, 0x06, 0x00, 0x54, 0x5D, 0x1B, 0xDD, 0x7E,
	0xFE, 0x77, 0xED, 0xB8
    };
    unsigned code, i;
    long ix, hl, stop;
    uchar mark, *out;

    if (exec + sizeof copier > 0x10000)
	return 0;
    for (i = 0; i < sizeof copier; i++)
	if (copier[i] != 0xFF && img[exec + i] != copier[i])
	    return 0;
    code = img[exec + 2] | img[exec + 3] << 8;
    if (code + sizeof unpacker > 0x10000)
	return 0;
    for (i = 0; i < sizeof unpacker; i++)
	if (unpacker[i] != 0xFF && i != 19 && img[code + i] != unpacker[i])
	    return 0;
    if (img[code + 19] != 0xFF)	/* (ix-1): a real 0xFF in the code */
	return 0;
    ix = img[code + 2] | img[code + 3] << 8;
    hl = img[code + 5] | img[code + 6] << 8;
    stop = img[code + 8] | img[code + 9] << 8;
    mark = img[code + 14];
    if (!(out = malloc(0x10000)))
	return 0;
    memcpy(out, img, 0x10000);
    while (hl != stop)
    {
	if (ix < 2 || hl < stop)
	    break;
	if (img[ix] != mark)
	    out[hl--] = img[ix--];
	else if (img[ix - 1] == 2)
	{
	    out[hl--] = mark;
	    ix -= 2;
	}
	else
	{
	    unsigned n = img[ix - 1];

	    if (n == 0 || hl - (long)n < stop)
		break;
	    for (i = 0; i < n; i++)
		out[hl - i] = img[ix - 2];
	    hl -= n;
	    ix -= 3;
	}
    }
    if (hl == stop)
	memcpy(img, out, 0x10000);
    free(out);
    return hl == stop;
}

/* The packer of the Falcon Hacker crack's second Dracula part: the exec
 * address copies the unpacker to 0xB000 and runs it there. Its parameters
 * follow its code, at 0xB059: two marker bytes, then the packed data's
 * address, the address it is first copied down to and its length less one,
 * the game's start address, and the last bytes of the game and of the
 * packed data. Working down from the last, the two markers (reading down)
 * then a count and a byte are a run of that byte; anything else is itself.
 * Unpacks into `img` and returns 1 if the code at `exec` is that packer. */
static int cpc_unrun_b000(uchar *img, unsigned exec)
{
    static const uchar stub[] = {
	0xED, 0x5B, 0x7D, 0xBE, 0x1A, 0xF5, 0x21, 0xFF, 0xB0, 0x11, 0x40,
	0x00, 0x0E, 0x07, 0xCD, 0xCE, 0xBC, 0xF1, 0xED, 0x5B, 0x7D, 0xBE,
	0x12, 0x21, 0x00, 0x00, 0x11, 0x00, 0xB0, 0x01, 0x68, 0x00, 0xED,
	0xB0, 0xC3, 0x00, 0xB0
    };
    static const uchar code[] = {
	0x2A, 0x5B, 0xB0, 0xED, 0x5B, 0x5D, 0xB0, 0xED, 0x4B, 0x5F, 0xB0,
	0x03, 0xED, 0xB0, 0xDD, 0x2A, 0x63, 0xB0, 0x2A, 0x65, 0xB0, 0xED,
	0x5B, 0x59, 0xB0, 0xED, 0x4B, 0x5D, 0xB0, 0x7E, 0xBB, 0x28, 0x1E,
	0xDD, 0x77, 0x00, 0x2B, 0xDD, 0x2B, 0xF5, 0x7C, 0xB8, 0x20, 0x04,
	0x7D, 0xB9, 0x28, 0x03, 0xF1, 0x18, 0xEA, 0xF1, 0x3A, 0x67, 0xB0,
	0xB7, 0x20, 0x01, 0xC9, 0x2A, 0x61, 0xB0, 0xE9, 0x2B, 0x7E, 0xBA,
	0x28, 0x04, 0x23, 0x7E, 0x18, 0xD9, 0x2B, 0xC5, 0x46, 0x2B, 0x7E,
	0xDD, 0x77, 0x00, 0xDD, 0x2B, 0x10, 0xF9, 0xC1, 0xDD, 0x23, 0x18,
	0xCE
    };
    unsigned at, src, dst, n, ix, hl;
    uchar *p, m1, m2;
    uchar *out;

    if (exec + sizeof stub > 0x10000)
	return 0;
    for (n = 0; n < sizeof stub; n++)
	if (n != 24 && n != 25 && img[exec + n] != stub[n])
	    return 0;
    at = img[exec + 24] | img[exec + 25] << 8;
    if (at + 0x68 > 0x10000 || memcmp(img + at, code, sizeof code))
	return 0;
    p = img + at + 0x59;
    m1 = p[0];
    m2 = p[1];
    src = p[2] | p[3] << 8;
    dst = p[4] | p[5] << 8;
    n = (p[6] | p[7] << 8) + 1u;
    ix = p[10] | p[11] << 8;
    hl = p[12] | p[13] << 8;
    if (src + n > 0x10000 || dst + n > 0x10000 || hl <= dst || ix <= dst)
	return 0;
    if (!(out = malloc(0x10000)))
	return 0;
    memcpy(out, img, 0x10000);
    memmove(out + dst, img + src, n);
    /* Reads and writes are both downwards from separate pointers, so
     * unpacking in place in `out` is what the Z80 does. */
    for (;;)
    {
	uchar a = out[hl];

	if (a == m1 && hl > dst + 2 && out[hl - 1] == m2)
	{
	    unsigned run = out[hl - 2] ? out[hl - 2] : 256;

	    hl -= 3;
	    a = out[hl];
	    if (ix < run)
		break;
	    while (run--)
		out[ix--] = a;
	    ix++;
	    if (hl == dst)
		break;
	    continue;
	}
	out[ix--] = a;
	if (--hl == dst || ix == 0)
	    break;
    }
    if (hl == dst)
	memcpy(img, out, 0x10000);
    free(out);
    return hl == dst;
}

/* The packer of Mc Spe's French cracks (Marmelade, Rat Connection, Le
 * Manoir du Comte Frozarda), whose one file loads at 0x0040: the exec
 * address copies the unpacker to 0xBE80 and runs it there. It works down
 * from the packed data's last byte and the game's last until the game
 * reaches 0x0040: "XN", a byte and a count (reading up) are a run of that
 * byte; anything else is itself. Unpacks into `img` and returns 1 if the
 * code at `exec` is that packer. */
static int cpc_unrun_xn(uchar *img, unsigned exec)
{
    static const uchar stub[] = {
	0x21, 0x00, 0x00, 0x11, 0x80, 0xBE, 0x01, 0x80, 0x00, 0xED, 0xB0,
	0xC3, 0x80, 0xBE
    };
    static const uchar code[] = {
	0x21, 0xFF, 0xA6, 0xDD, 0x21, 0x9C, 0x9D, 0x01, 0x3F, 0x00, 0xDD,
	0x7E, 0xFD, 0xFE, 0x58, 0x28, 0x31, 0xDD, 0x7E, 0x00, 0x77, 0x2B,
	0xDD, 0x2B, 0xF5, 0x7C, 0xB8, 0x20, 0x04, 0x7D, 0xB9, 0x28, 0x03,
	0xF1, 0x18, 0xE6, 0xF1, 0xC3, 0x48, 0x0E, 0x11, 0x40, 0x00, 0x06,
	0x08, 0xCD, 0x77, 0xBC, 0xD5, 0xE5, 0xDD, 0xE1, 0xDD, 0x46, 0x1B,
	0xDD, 0x4E, 0x1A, 0xE1, 0xC5, 0xCD, 0x83, 0xBC, 0xC3, 0x7A, 0xBC,
	0xDD, 0x7E, 0xFE, 0xFE, 0x4E, 0x20, 0xC8, 0xC5, 0xDD, 0x46, 0x00,
	0xDD, 0x7E, 0xFF, 0x77, 0x2B, 0x10, 0xFC, 0xC1, 0xDD, 0x2B, 0xDD,
	0x2B, 0xDD, 0x2B, 0x18, 0xB9
    };
    unsigned i, at;
    long hl, ix, stop;
    uchar *out;

    if (exec + sizeof stub + sizeof code > 0x10000)
	return 0;
    for (i = 0; i < sizeof stub; i++)
	if (i != 1 && i != 2 && img[exec + i] != stub[i])
	    return 0;
    at = exec + sizeof stub;
    if ((unsigned)(img[exec + 1] | img[exec + 2] << 8) != at)
	return 0;
    for (i = 0; i < sizeof code; i++)
	if (!(i >= 1 && i <= 2) && !(i >= 5 && i <= 6) && !(i >= 8 && i <= 9)
	    && img[at + i] != code[i])
	    return 0;
    hl = img[at + 1] | img[at + 2] << 8;
    ix = img[at + 5] | img[at + 6] << 8;
    stop = img[at + 8] | img[at + 9] << 8;
    if (!(out = malloc(0x10000)))
	return 0;
    memcpy(out, img, 0x10000);
    while (hl > stop && ix >= 3)
    {
	if (img[ix - 3] == 'X' && img[ix - 2] == 'N')
	{
	    unsigned n = img[ix] ? img[ix] : 256;

	    for (i = 0; i < n && hl >= 0; i++)
		out[hl--] = img[ix - 1];
	    ix -= 4;
	}
	else
	    out[hl--] = img[ix--];
    }
    if (hl == stop)
	memcpy(img, out, 0x10000);
    free(out);
    return hl == stop;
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
 * packed as the Multiface 3 packs memory, read backwards: its first word
 * is its packed length, the word there being the one moved over it, and a
 * run of a byte is 37 ED CB after the byte, its count high and low. */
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
    packed = d[0] | (size_t)d[1] << 8;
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
	flen = buf[16] | (size_t)buf[17] << 8;
	if (n < 128 || memcmp(buf, "PLUS3DOS\x1a", 9) || buf[15] != 3
	    || (unsigned)(buf[18] | buf[19] << 8) != at || !flen
	    || flen > n - 128)
	    return 0;
	*body = buf + 128;
	return flen;
    }
    return 0;
}

/* If entry n is NAME1 of the 128K build, put the 48K the game sees in
 * `img`. */
static int z128_image(const struct cpm_volume *vol, int n, uchar *img)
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

/* Put the directory entries `order` holds in the order of their files'
 * names (an entry that is no file's first goes last), by insertion. */
static void sort_entries(const struct cpm_volume *vol, int *order)
{
    char names[CPM_DIR_ENTRIES][12];
    int i, j;

    for (i = 0; i < CPM_DIR_ENTRIES; i++)
	if (cpm_first_entry(vol, i))
	    cpm_name(cpm_entry(vol, i), names[i]);
	else
	    memset(names[i], 0xFF, 11), names[i][11] = 0;
    for (i = 1; i < CPM_DIR_ENTRIES; i++)
    {
	int e = order[i];

	for (j = i; j > 0 && memcmp(names[order[j - 1]], names[e], 11) > 0; j--)
	    order[j] = order[j - 1];
	order[j] = e;
    }
}

/* A disk's files, in the order of their first directory entries: each is
 * read whole, from its extents in order, and tried, and each game found is
 * a part (the +3 disk of Bugsy holds two). Zenobi's 128K builds on a +3
 * disk come first, in the order of their names: the Curse of Calutha's
 * directory has part two's TWO1 before ONE1 (the menu's part 1 runs LOAD1,
 * which reads ONE0 to ONE7), and part two again as TWOC, a copy, which is
 * then left out. An AMSDOS binary file is tried as a CPC game, packed or
 * not; the caller tries the others. A game whose own loader reads it from sectors outside the file system (CRL's Wolfman
 * disk: PART1.BIN and the others are only loaders, the parts being on
 * tracks 14 to 39, sector ids 0x41 to 0x49, one after the other): the whole
 * disk is searched. */
int cpc_dsk_find(const uchar *raw, size_t len, cpc_found_fn found,
		 cpc_other_fn other, void *ctx)
{
    struct dsk_image disk;
    struct cpm_volume vol;
    uchar *img = NULL, *data = NULL, *flat = NULL;
    size_t vlen;
    int first, dirtrack, i, k, count = 0;
    int order[CPM_DIR_ENTRIES];

    if (!dsk_open(&disk, raw, len))
	return -1;
    if (!dsk_layout(&disk, &first, &dirtrack))
	return 0;
    img = calloc(0x10000, 1);
    data = malloc(0x10000 + 0x400);
    flat = dsk_cylinders(&disk, dirtrack, first, 9, &vlen);
    if (!img || !data || !flat)
	goto out;
    vol.data = flat;
    vol.len = vlen;

    if (first == 0x01 && other)	/* a +3 disk: 128K builds, by name */
    {
	for (k = 0; k < CPM_DIR_ENTRIES; k++)
	    order[k] = k;
	sort_entries(&vol, order);
	for (k = 0; k < CPM_DIR_ENTRIES; k++)
	    if (cpm_first_entry(&vol, order[k])
		&& z128_image(&vol, order[k], img))
	    {
		if (other(ctx, img, NULL, 0, 0))
		    count++;
	    }
    }
    for (i = 0; i < CPM_DIR_ENTRIES; i++)
    {
	size_t n, size;
	unsigned exec;

	if (!cpm_first_entry(&vol, i))	/* tried with its first entry */
	    continue;
	n = cpm_read(&vol, i, data, 0x10000 + 0x400, &size);
	if (n < 128)
	    continue;
	memset(img, 0, 0x10000);
	if (amsdos_header(data) && (data[18] & 0x0E) == 2)
	{
	    exec = data[26] | data[27] << 8;
	    img_put(img, data[21] | data[22] << 8, data + 128,
		    (size_t)(data[64] | data[65] << 8));
	    if (cpc_db_fits(img)
		|| ((cpc_unrun(img, exec) || cpc_unrun_b000(img, exec)
		     || cpc_unrun_xn(img, exec))
		    && cpc_db_fits(img)))
	    {
		count++;
		if (found(ctx, img))
		    goto out;
	    }
	}
	else if (other && other(ctx, img, data, n, size))
	    count++;
    }
    if (!count && first != 0x01)	/* a CPC disk */
    {
	size_t flen;
	uchar *sectors = dsk_flatten(&disk, DSK_SECTOR, &flen);

	if (sectors)
	    count = abs(search_raw(sectors, flen, img, found, ctx));
	free(sectors);
    }
out:
    free(flat);
    free(data);
    free(img);
    return count;
}

static int found_one(void *ctx, const uchar *img)
{
    (void)ctx;
    (void)img;
    return 1;
}

int cpc_file_has_quill(const uchar *file, size_t len)
{
    if (len >= 10 && !memcmp(file, "ZXTape!\x1a", 8))
	return cpc_cdt_find(file, len, found_one, NULL) > 0;
    return cpc_dsk_find(file, len, found_one, NULL, NULL) > 0;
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

static const uchar trd_lz_entry[] = {
    0xCD, 0, 0, 0xF3, 0xED, 0x73, 0, 0, 0x21, 0, 0, 0x11, 0, 0, 0x01, 0, 0,
    0xD5, 0xED, 0xB0, 0x21, 0, 0, 0x11, 0, 0, 0x01, 0, 0, 0xC9 };
static const uchar trd_lz_entry_ops[] = {
    1, 2, 6, 7, 9, 10, 12, 13, 15, 16, 21, 22, 24, 25, 27, 28, 0 };
static const uchar trd_lz_stub[] = {
    0xED, 0xB8, 0x21, 0, 0, 0x11, 0, 0, 0x06, 0x00, 0x7E, 0xCB, 0x7F, 0x20,
    0x1D, 0xE6, 0x0F, 0x47, 0xED, 0x6F, 0xC6, 0x03, 0x4F, 0x23, 0x7B, 0x96,
    0x23, 0xF9, 0x66, 0x6F, 0x7A, 0x98, 0x44, 0x67, 0x78, 0x06, 0x00, 0xED,
    0xB0, 0x60, 0x69, 0x39, 0x18, 0xDF, 0xE6, 0x7F, 0x28, 0x19, 0x23, 0xCB,
    0x77, 0x20, 0x05, 0x4F, 0xED, 0xB0, 0x18, 0xD0, 0xE6, 0x3F, 0xC6, 0x03,
    0x47, 0x7E, 0x23, 0x4E, 0x12, 0x13, 0x10, 0xFC, 0x79, 0x18, 0xC2 };
static const uchar trd_lz_stub_ops[] = { 3, 4, 6, 7, 0 };

/* Whether `len` bytes at p are `pat`, but for the offsets in `ops`. */
static int code_is(const uchar *p, const uchar *pat, size_t len,
		   const uchar *ops)
{
    size_t i;

    for (i = 0; i < len; i++)
	if (p[i] != pat[i] && !memchr(ops, (int)i, strlen((const char *)ops)))
	    return 0;
    return 1;
}

/* Unpacks as the Z80 does, in place: a run reads its byte and the next
 * code before it writes, so the end code is read before the last run
 * covers it. */
static int trd_lz_unpack(uchar *img, unsigned entry)
{
#define W(a) (img[(a)] | (unsigned)img[(a) + 1] << 8)
    unsigned stub, from, to, cnt, hl, de, src, n, steps;
    uchar a, v;

    if (entry + sizeof trd_lz_entry > 0x10000
	|| !code_is(img + entry, trd_lz_entry, sizeof trd_lz_entry,
		    trd_lz_entry_ops))
	return 0;
    stub = W(entry + 9);
    from = W(entry + 21);	/* the packed data's last byte */
    to = W(entry + 24);		/* and where it is moved */
    cnt = W(entry + 27);
    if (stub + sizeof trd_lz_stub + 0x30 > 0x10000
	|| !code_is(img + stub, trd_lz_stub, sizeof trd_lz_stub,
		    trd_lz_stub_ops)
	|| !cnt || from < 0x4000 + cnt - 1 || to < from || to > 0xFFFF)
	return 0;
    memmove(img + to - cnt + 1, img + from - cnt + 1, cnt);
    hl = W(stub + 3);
    de = W(stub + 6);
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
	unsigned at = W(stub + 0x5B + 3 * n);

	if (at >= 0x4000)
	    img[at] = img[stub + 0x5B + 3 * n + 2];
    }
    return 1;
#undef W
}

int trd_boot_image(const uchar *raw, size_t len, uchar *img)
{
    static const uchar read_ops[] = { 1, 2, 9, 0 };
    static const uchar read_call[] = {
	0x21, 0, 0, 0xED, 0x5B, 0xF4, 0x5C, 0x01, 0x05, 0, 0xCD, 0x13, 0x3D };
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
	blen = (size_t)(e[9] | e[10] << 8);
	if (blen > len - at)
	    blen = len - at;
	/* The boot itself is read first; its reads go on from there. */
	sector = at / 256 + (blen + 255) / 256;
	memset(img, 0, 0x10000);
	for (i = 0; i + sizeof read_call <= blen; i++)
	{
	    const uchar *p = raw + at + i;
	    size_t from = sector * 256, nb = (size_t)p[9] * 256;

	    if (!code_is(p, read_call, sizeof read_call, read_ops))
		continue;
	    if (from >= len)
		break;
	    if (nb > len - from)
		nb = len - from;
	    img_put(img, p[1] | p[2] << 8, raw + from, nb);
	    sector += p[9];
	    reads++;
	    i += sizeof read_call - 1;
	    if (i + 3 < blen && p[sizeof read_call] == 0xC3)
		entry = p[sizeof read_call + 1] | p[sizeof read_call + 2] << 8;
	}
	if (reads && entry && trd_lz_unpack(img, entry))
	    return 1;
    }
    return 0;
}
