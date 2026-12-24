/* c64find.c: finding a Quill database in a C64 program, tape or disk.
 *
 * A C64 Quill game is a crunched, self-extracting program. It is unpacked
 * with the shared unp64 library, then searched for the Quill database,
 * which is not necessarily at 0x804 yet: the game copies itself up as it
 * starts. UnQuill's loader (load_c64.c) lays the image down as C64 memory;
 * Babel's quill.c only asks whether there is a database.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "codescan.h"
#include "c64find.h"
#include "../unp64/unp64_interface.h"
#include "../c64diskimage/c64diskimage.h"

typedef unsigned char uchar;

static long safe_word(uchar *img, long size, long idx)
{
    if (idx < 0 || idx + 1 >= size)
	return -1;
    return le16(img + idx);
}

/* Whether a C64 text character is one a game would write: a printable
 * PETSCII character, a line end, or one of the codes for colour (0x05,
 * 0x1C, 0x1E, 0x1F, 0x81, 0x90, 0x95 to 0x9F), reverse (0x12, 0x92), case
 * (0x0E, 0x8E) and the cursor (0x11, 0x91, 0x1D, 0x9D, 0x13, 0x93, 0x14).
 * The Diplomat's Dilemma, Revenge of the Moon Goddess and many others colour
 * their words, and were taken for something else. */
static int c64_text_code(uchar cch)
{
    uchar c = cch & 0x7F;

    if (c >= 32 && c < 127)
	return 1;
    switch (cch)
    {
    case 0x05: case 0x0D: case 0x0E: case 0x11: case 0x12: case 0x13:
    case 0x14: case 0x1C: case 0x1D: case 0x1E: case 0x1F:
    case 0x81: case 0x8D: case 0x8E: case 0x90: case 0x91: case 0x92:
    case 0x93:
	return 1;
    default:
	return cch >= 0x95 && cch <= 0x9F;
    }
}

/* Decode the C64 Quill text record at image offset idx (bytes complemented,
 * terminated by the byte that decodes to zero) and return the percentage of
 * characters c64_text_code() takes, in [0,100], or -1 if it never
 * terminates / is out of range. */
static int c64_text_clean(uchar *img, long size, long idx)
{
    int len = 0, good = 0;
    if (idx < 0)
	return -1;
    while (idx < size && len < 1000)
    {
	uchar cch = (0xFF - img[idx++]) & 0xFF;
	if (cch == 0)
	    return len ? (good * 100 / len) : 100;
	if (c64_text_code(cch))
	    good++;
	len++;
    }
    return -1;
}

/* Whether a pointer in the database, at its runtime address, leads to a
 * text: past the header at 0x804. Scott Adams, Mysterious Adventures and
 * TaylorMade tapes have stretches that pass for a header but whose pointers
 * are all 0, and the bytes they then lead to can happen to decode. */
static int c64_text_ptr(long ptr)
{
    return ptr > C64_DB && ptr < 0x10000;
}

/* Whether the n pointers of a table at offset idx each point higher than
 * the one before. */
static int c64_ptrs_rise(uchar *img, long size, long idx, int n)
{
    long prev = -1, ptr;
    int i;

    for (i = 0; i < n; i++)
    {
	ptr = safe_word(img, size, idx + 2 * i);
	if (ptr <= prev)
	    return 0;
	prev = ptr;
    }
    return 1;
}

/* Whether a C64 Quill database header is at offset H of a decompressed
 * image, with the address of each byte of its tables being its offset
 * plus S: its system messages 1 to 4 and nearly all its locations decode
 * as text. Every game checked against its RAM in VICE has 35 system
 * messages; their carrying limits (Twilight Zone's is 100, Lifeboat's 255)
 * and numbers of locations and messages (The Gift has four and ten) vary
 * too much to check. */
static int c64_db_at(uchar *img, long size, long H, long S)
{
    uchar nloc = img[H + 2], nmsg = img[H + 3], nsys = img[H + 4];
    long loctop, sysbase;
    int i, total;

    if (!(nloc >= 1 && nmsg >= 1 && nsys == 35))
	return 0;
    loctop  = safe_word(img, size, H + 11);
    sysbase = safe_word(img, size, H + 15);
    if (loctop < 0x801 || safe_word(img, size, H + 13) < 0x801 ||
	sysbase < 0x801)
	return 0;

    /* The texts follow each other, so their pointers go up: in all 100
     * games checked in VICE, those to the system messages and to the
     * locations do. Spyplane's tape has a stretch that passes for a header
     * whose pointers are all one. */
    if (!c64_ptrs_rise(img, size, sysbase - S, nsys) ||
	!c64_ptrs_rise(img, size, loctop - S, nloc))
	return 0;

    /* System messages 1..4 are fixed Quill strings; they must decode.
     * They may be empty: The Miser blanks 2 to 4. */
    for (i = 1; i <= 4; i++)
    {
	long ptr = safe_word(img, size, (sysbase - S) + 2 * i);
	if (!c64_text_ptr(ptr) || c64_text_clean(img, size, ptr - S) < 90)
	    return 0;
    }

    /* Nearly all locations must decode cleanly (allow a few oddities). */
    total = 0;
    for (i = 0; i < nloc; i++)
    {
	long ptr = safe_word(img, size, (loctop - S) + 2 * i);
	if (c64_text_ptr(ptr) && c64_text_clean(img, size, ptr - S) >= 90)
	    total++;
    }
    return total >= nloc - nloc / 20;
}

/* Scan a decompressed C64 image for the Quill database header. The header is
 * not necessarily at 0x804 in the freshly-decompressed image (the game copies
 * itself up at runtime), so we find the offset H where c64_db_at() finds
 * one, and return the shift S = 0x804 - H that puts the database at 0x804.
 * Returns 1 and sets *shift on success.
 *
 * 0x804 itself is tried first. A program unpacked twice can come back as
 * the whole of memory, where the database is at 0x804 already, and the
 * screen at 0x400 below it, whose text can pass for a header. */
static int c64_find_db_shift(uchar *img, long size, long *shift)
{
    long H, n;
    for (n = 0; n <= 0x2000; n++)
    {
	H = n ? n - 1 : C64_DB;
	if (n && H == C64_DB)
	    continue;
	if (c64_db_at(img, size, H, C64_DB - H))
	{
	    *shift = C64_DB - H;
	    return 1;
	}
    }
    return 0;
}

/* A page of an unpacked program whose header, at its offset 4, has its
 * tables where they are: the game copies it down to 0x800 as it starts. The
 * Helm's does, from 0x8800, at 0x8700. The image is the program as unp64
 * gives it, its load address in front, so the address of offset i is i +
 * S, S being that address less 2. Returns 1 and sets *shift to S and *from
 * to the page's offset on success. */
static int c64_find_moved_page(uchar *img, long *shift, long *from)
{
    long S = (long)le16(img) - 2, page;

    for (page = 0x900; page < 0x10000; page += 0x100)
	if (page - S >= 0 && page - S + 0x100 <= 0x10000 &&
	    c64_db_at(img, 0x10000, page + 4 - S, S))
	{
	    *shift = S;
	    *from = page - S;
	    return 1;
	}
    return 0;
}

/* How many pages the copy loop at img[i] moves, if it counts them: it
 * steps its STA's high byte (INC) and stops when that reaches a page (LDA,
 * CMP #). Sub Sunk's, at $C000, copies 7 pages from $C044 to $0801.
 * Yellow Peril's compares its LDA's, so is taken as moving the rest of the
 * program. Returns 0 if it does not count. */
static long c64_mover_pages(uchar *img, long len, long i)
{
    long load = le16(img), hi = load - 2 + i + 5, j, k;

    for (j = i + 6; j + 3 <= len && j < i + 24; j++)
	if (img[j] == 0xEE && le16(img + j + 1) == hi)
	    for (k = j + 3; k + 5 <= len && k < j + 16; k++)
		if (img[k] == 0xAD && le16(img + k + 1) == hi
		    && img[k + 3] == 0xC9)
		    return img[k + 4] > 0x08 ? img[k + 4] - 0x08 : 0;
    return 0;
}

/* The program at img with `pages` pages from the copy loop at img[i]'s
 * source laid over it at 0x801, loaded at 0x801, written to `out`; returns
 * its length, or 0 if that changes nothing. */
static long c64_moved_block(uchar *img, long len, uchar *out, long i,
			    long pages)
{
    long load = le16(img), src = le16(img + i + 1);
    long end = load + len - 2, n = pages * 0x100;
    uchar *m;

    if (end > 0x10000 || src + n > 0x10000 || src < 0x801 + n)
	return 0;
    if (end < 0x801 + n)
	end = 0x801 + n;
    m = calloc(0x10000, 1);
    if (!m)
	return 0;
    memcpy(m + load, img + 2, len - 2);
    if (!memcmp(m + 0x801, m + src, n))
    {
	free(m);
	return 0;
    }
    memmove(m + 0x801, m + src, n);
    out[0] = 0x01;
    out[1] = 0x08;
    memcpy(out + 2, m + 0x801, end - 0x801);
    free(m);
    return end - 0x801 + 2;
}

/* A program that a program unp64 gives (2-byte load address and data,
 * `len` bytes in all) moves down to 0x801 and runs: a loop that copies
 * page by page, LDA $hh00,X then STA $0801,X (or both with Y). A cracker's
 * intro in front of The Witch and The Cup copies $2700 up, Yellow Peril's
 * loader $4800 up and The Black Jewel's $3200 up, storing each byte to
 * the screen too, and each program is packed again. Writes what lies from
 * the first page copied up to the end, loaded at 0x801, to `out` and
 * returns its length, or 0. A loop that counts its pages moves only those,
 * onto the rest of the program, which is in place. */
static long c64_moved_program(uchar *img, long len, uchar *out)
{
    long load = le16(img), i, from, pages, moved;

    for (i = 2; i + 6 <= len; i++)
    {
	if (!((img[i] == 0xBD && img[i + 3] == 0x9D)
	      || (img[i] == 0xB9 && img[i + 3] == 0x99))
	    || img[i + 4] != 0x01 || img[i + 5] != 0x08)
	    continue;
	if ((pages = c64_mover_pages(img, len, i)) > 0
	    && (moved = c64_moved_block(img, len, out, i, pages)) > 0)
	    return moved;
	if (img[i + 1] != 0x00)
	    continue;
	from = (img[i + 2] << 8) - load + 2;
	if (from < 2 || from >= len)
	    continue;
	if (len - from > 0x10000 - 0x801)
	    len = from + 0x10000 - 0x801;
	out[0] = 0x01;
	out[1] = 0x08;
	memcpy(out + 2, img + from, len - from);
	return len - from + 2;
    }
    return 0;
}

/* A BASIC program further up a program unp64 gives, packed with a SYS
 * stub of its own: a line linking to one further on in 0x08xx, with a SYS
 * and a number. The Colour of Magic's intro carries one at $1201, packed
 * twice more, whose line goes on "2085 HOTLINE". Writes the first such
 * program, loaded at 0x801, to `out` and returns its length, or 0. */
static long c64_embedded_basic(uchar *img, long len, uchar *out)
{
    long load = le16(img), i, j;

    for (i = 0x900 - load + 2; i + 16 < len; i++)
    {
	if (i < 2 || img[i + 1] != 0x08 || img[i + 4] != 0x9E)
	    continue;
	for (j = i + 5; j < len && img[j] == ' '; j++)
	    ;
	if (j >= len || img[j] < '0' || img[j] > '9')
	    continue;
	while (j < len && j < i + 80 && img[j])
	    j++;
	if (j >= len || img[j] || le16(img + i) < 0x801 + (j + 1 - i))
	    continue;
	out[0] = 0x01;
	out[1] = 0x08;
	memcpy(out + 2, img + i, len - i);
	return len - i + 2;
    }
    return 0;
}

/* Where `n` bytes of `what` are in the program at img, as an address, or
 * 0. */
static long c64_code_at(uchar *img, long len, const short *what, size_t n)
{
    long i = len < 2 ? -1 : code_find(img, (size_t)len, 2, what, n);

    return i < 0 ? 0 : (long)le16(img) + i - 2;
}

/* The game behind Spy Plane's cracker intro, which unp64 takes the packer
 * of before the intro has run, and so ends up with only its trainer. Part
 * of the packed game is parked further up, so as to put a picture in its
 * place, until SPACE is pressed. So unp64 is made to run the intro from
 * just after that wait up to its next look at the keyboard, and then what
 * is at $080D, where the intro goes when it is done. Writes the result to
 * `out` and returns its length, or 0 for any other program. */
static long c64_intro_program(uchar *img, long len, uchar *out)
{
    /* LDA $C5 : CMP #$3C : BNE : SEI */
    static const short wait[] = { 0xA5, 0xC5, 0xC9, 0x3C, 0xD0, 0xFA, 0x78 };
    /* LDA $DC01 : CMP #$EF : BEQ */
    static const short keys[] = { 0xAD, 0x01, 0xDC, 0xC9, 0xEF, 0xF0 };
    long from = c64_code_at(img, len, wait, PAT_LEN(wait));
    long to = c64_code_at(img, len, keys, PAT_LEN(keys));
    char settings[64];
    size_t restored = 0, unpacked = 0;
    uchar *m;

    if (!from || !to)
	return 0;
    m = calloc(UNP64_OUTPUT_CAPACITY, 1);
    if (!m)
	return 0;
    snprintf(settings, sizeof settings, "-e%ld -d%ld",
	     from + (long)sizeof wait - 1, to);
    if (!unp64(img, len, m, &restored, settings)
	|| !unp64(m, restored, out, &unpacked, "-e0x80d"))
	unpacked = 0;
    free(m);
    return (long)unpacked;
}

/* How many images of a program are searched: the program as it is on the
 * tape, each time it is unpacked, and a program found in one. */
#define C64_MAX_PASSES 8

/* The program as it is on the tape, in a 64K buffer the caller frees, with
 * *inlen its length. NULL if it is too short. */
static uchar *c64_first_pass(const uchar *prg, long len, long *inlen)
{
    uchar *img;

    if (len < 3)
	return NULL;
    img = calloc(UNP64_OUTPUT_CAPACITY, 1);
    if (!img)
	return NULL;
    *inlen = len < 0x10000 ? len : 0x10000;
    memcpy(img, prg, *inlen);
    return img;
}

/* The passes made last, each with its input: the same programs are unpacked
 * again to probe a file, to load it and to load each later part, and
 * unpacking is emulated 6502 code, most of the time it takes to start a C64
 * game. A pass is the same for the same input, so one made before is
 * copied. The ring holds what one game's files need. */
#define PASS_MEMO 16
static struct pass_memo
{
    uchar *in, *out;
    long inlen, outlen;	/* outlen 0: the input has no next pass */
} pass_memo[PASS_MEMO];
static int pass_memo_next;

/* The next image of a program: the game behind an intro, or else what unp64
 * unpacks it to, or else the program it moves into place, or else a BASIC
 * program it carries. Returns a 64K buffer the caller frees, with *outlen
 * its length, or NULL. */
static uchar *c64_next_pass(uchar *in, long inlen, long *outlen)
{
    uchar *img = calloc(UNP64_OUTPUT_CAPACITY, 1);
    size_t len = 0;
    struct pass_memo *m;
    int i;

    if (!img)
	return NULL;
    for (i = 0; i < PASS_MEMO; i++)
    {
	m = &pass_memo[i];
	if (m->in && m->inlen == inlen && !memcmp(m->in, in, (size_t)inlen))
	{
	    if (!m->outlen)
	    {
		free(img);
		return NULL;
	    }
	    memcpy(img, m->out, (size_t)m->outlen);
	    *outlen = m->outlen;
	    return img;
	}
    }
    if (!(len = (size_t)c64_intro_program(in, inlen, img))
	&& !unp64(in, inlen, img, &len, NULL)
	&& !(len = (size_t)c64_moved_program(in, inlen, img))
	&& !(len = (size_t)c64_embedded_basic(in, inlen, img)))
    {
	free(img);
	img = NULL;
	len = 0;
    }

    m = &pass_memo[pass_memo_next];
    pass_memo_next = (pass_memo_next + 1) % PASS_MEMO;
    free(m->in);
    free(m->out);
    m->in = malloc((size_t)inlen);
    m->out = len ? malloc(len) : NULL;
    if (m->in && (m->out || !len))
    {
	memcpy(m->in, in, (size_t)inlen);
	if (len)
	    memcpy(m->out, img, len);
	m->inlen = inlen;
	m->outlen = (long)len;
    }
    else
    {
	free(m->in);
	free(m->out);
	m->in = m->out = NULL;
    }

    if (!img)
	return NULL;
    *outlen = (long)len;
    return img;
}

uint8_t *c64_find_quill(const uint8_t *prg, long len, long *shift,
			long *moved)
{
    uchar *pass[C64_MAX_PASSES], *img;
    long inlen, outlen;
    int npass, i;

    /* A program may be packed more than once: Africa Gardens is unpacked
     * into another packed program, and The Witch, Yellow Peril and The
     * Black Jewel into one that moves another into place. Unpack until
     * unp64 recognises no more, then look for the database in the last
     * result first, and in the program as it is on the tape last:
     * Seaphant's is not packed. */
    if (!(pass[0] = c64_first_pass(prg, len, &inlen)))
	return NULL;
    npass = 1;
    while (npass < C64_MAX_PASSES
	   && (img = c64_next_pass(pass[npass - 1], inlen, &outlen)))
    {
	pass[npass++] = img;
	inlen = outlen;
    }

    /* A header in place in any pass comes before a moved page. */
    img = NULL;
    *moved = -1;
    for (i = npass - 1; i >= 0 && !img; i--)
	if (c64_find_db_shift(pass[i], 0x10000, shift))
	    img = pass[i];
    for (i = npass - 1; i >= 0 && !img; i--)
	if (c64_find_moved_page(pass[i], shift, moved))
	    img = pass[i];
    for (i = 0; i < npass; i++)
	if (pass[i] != img)
	    free(pass[i]);
    return img;
}

int c64_has_quill(const uint8_t *prg, long len)
{
    uchar *img, *next;
    long inlen, shift, moved;
    int npass, found = 0;

    /* The same images as c64_find_quill() searches, each searched as soon
     * as it is unpacked. */
    img = c64_first_pass(prg, len, &inlen);
    for (npass = 1; img; npass++)
    {
	if (c64_find_db_shift(img, 0x10000, &shift)
	    || c64_find_moved_page(img, &shift, &moved))
	{
	    found = 1;
	    break;
	}
	next = npass < C64_MAX_PASSES ? c64_next_pass(img, inlen, &inlen)
				      : NULL;
	free(img);
	img = next;
    }
    free(img);
    return found;
}

int c64_t64_entries(const uint8_t *raw, long filelen)
{
    int entries;

    if (filelen < 96)
	return 0;
    entries = le16(raw + 34);
    if (entries > (filelen - 64) / 32)
	entries = (int)((filelen - 64) / 32);
    return entries > 0 ? entries : 1;
}

/* Where the data of the T64 directory entry at e starts. */
static long t64_offset(const uint8_t *e)
{
    return (long)(le24(e + 8) | (unsigned long)e[11] << 24);
}

uint8_t *c64_t64_program(const uint8_t *raw, long filelen, int n,
			 long *prglen)
{
    const uint8_t *entry;
    long dataoff, datalen;
    unsigned start;
    uint8_t *prg;
    int i, entries = c64_t64_entries(raw, filelen);

    if (n < 0 || n >= entries)
	return NULL;

    /* The directory starts at offset 64, 32 bytes an entry: whether it is
     * in use at +0, load address at +2, file data offset (32-bit) at +8.
     * The first is taken as it is. */
    entry = raw + 64 + 32 * n;
    if (n && !entry[0])
	return NULL;
    start   = le16(entry + 2);
    dataoff = t64_offset(entry);
    if (dataoff < 96 || dataoff >= filelen)
	return NULL;
    datalen = filelen - dataoff;

    /* The file runs up to the next one in the image, if any: The Colour of
     * Magic's tape holds its four parts, and unp64 takes what follows one
     * for part of it. The entries' end addresses are often wrong. */
    for (i = 0; i < entries; i++)
    {
	const uint8_t *e = raw + 64 + 32 * i;
	long off = t64_offset(e);
	if (e[0] && off > dataoff && off - dataoff < datalen)
	    datalen = off - dataoff;
    }

    prg = malloc(datalen + 2);
    if (!prg)
	return NULL;
    prg[0] = start & 0xFF;
    prg[1] = (start >> 8) & 0xFF;
    memcpy(prg + 2, raw + dataoff, datalen);
    *prglen = datalen + 2;
    return prg;
}

int c64_file_has_quill(const uint8_t *file, size_t len)
{
    DiskImage *di;
    char **names;
    int count, i, found = 0;

    if (len >= 96 && !memcmp(file, "C64", 3))
    {
	count = c64_t64_entries(file, (long)len);
	for (i = 0; i < count && !found; i++)
	{
	    long prglen;
	    uint8_t *prg = c64_t64_program(file, (long)len, i, &prglen);

	    found = prg && c64_has_quill(prg, prglen);
	    free(prg);
	}
	return found;
    }

    /* c64diskimage also reads .D71 and .D81 disks, which UnQuill does not. */
    if (len != 174848 && len != 175531 && len != 196608 && len != 197376)
	return 0;
    di = di_create_from_data(file, len);
    if (!di)
	return 0;
    names = di_get_all_file_names(di, &count);
    for (i = 0; i < count && !found; i++)
    {
	size_t plen;
	int type;
	uint8_t *prg = di_read_file_number(di, i, &plen, &type);

	found = prg && type == 2 && c64_has_quill(prg, (long)plen);
	free(prg);
    }
    for (i = 0; i < count; i++)
	free(names[i]);
    free(names);
    di_free(di);
    return found;
}
