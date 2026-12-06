/* quillhdr.h: where each field of a Quill database's header is, in the
 * early Spectrum games' header and in the later one (the later Spectrum
 * games', the C64's and the CPC's), which has a byte more after the
 * numbers and some fields more.
 *
 * It needs nothing else, so that the finder layer (zxfind.c), which
 * Babel's quill.c builds too, can read it as well as the interpreter.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_QUILLHDR_H
#define UNQUILL_QUILLHDR_H

/* Offsets from the header's first byte, the carrying capacity (13 bytes
 * after a Spectrum game's signature). The counts are bytes, the rest words
 * (addresses), but `dict`, which is where the dictionary of a compressed
 * game starts. 0: a field this header does not have. */
struct quill_header {
    unsigned char nobj, nloc, nmsg, nsys;	/* the numbers of each */
    unsigned char resptab, proctab;	/* the response and process tables */
    unsigned char objtab, loctab, msgtab;	/* the texts' tables */
    unsigned char sysbase;	/* the system messages' table */
    unsigned char conntab, vocab;	/* the connections, the vocabulary */
    unsigned char postab;	/* the objects' starting locations */
    unsigned char objmap;	/* the objects' words */
    unsigned char top;	/* the top of free memory */
    unsigned char dict;	/* the dictionary itself */
};

/* The early header, or the later one. */
static inline const struct quill_header *quill_header(int later)
{
    static const struct quill_header layout[2] = {
	{ .nobj = 1, .nloc = 2, .nmsg = 3,
	  .resptab = 4, .proctab = 6, .objtab = 8, .loctab = 10, .msgtab = 12,
	  .conntab = 14, .vocab = 16, .postab = 18 },
	{ .nobj = 1, .nloc = 2, .nmsg = 3, .nsys = 4,
	  .resptab = 5, .proctab = 7, .objtab = 9, .loctab = 11, .msgtab = 13,
	  .sysbase = 15, .conntab = 17, .vocab = 19, .postab = 21,
	  .objmap = 23, .top = 25, .dict = 30 },
    };
    return &layout[later != 0];
}

#endif /* UNQUILL_QUILLHDR_H */
