/* codescan.h: reading the runners' and loaders' machine code.
 *
 * UnQuill learns a lot from the code that came with a game: where its
 * runner keeps the system messages, whether it has a clock or the PAUSE
 * extras, how a tape's loader unpacks the game. Each test is a piece of
 * code to look for, written as a pattern of bytes in which ANY stands for
 * a byte that may be anything (an operand: an address or a count), with
 * the disassembly in a comment beside it.
 *
 * Header only, and needing nothing of the interpreter's, since Babel builds
 * zxfind.c, cpcfind.c and c64find.c without it.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_CODESCAN_H
#define UNQUILL_CODESCAN_H

#include <stddef.h>

/* A byte of a pattern that matches any byte. */
#define ANY (-1)

/* How many bytes a pattern (an array, not a pointer) has. */
#define PAT_LEN(pat) (sizeof (pat) / sizeof (pat)[0])

/* The little-endian word at p. */
static inline unsigned le16(const unsigned char *p)
{
    return p[0] | (unsigned)p[1] << 8;
}

/* The little-endian three-byte length at p (a TZX block's). */
static inline unsigned long le24(const unsigned char *p)
{
    return le16(p) | (unsigned long)p[2] << 16;
}

/* Whether the n bytes of pat are at offset `at` of buf, which is len bytes
 * long. */
static inline int code_at(const unsigned char *buf, size_t len, size_t at,
			  const short *pat, size_t n)
{
    size_t i;

    if (at > len || n > len - at)
	return 0;
    for (i = 0; i < n; i++)
	if (pat[i] != ANY && buf[at + i] != pat[i])
	    return 0;
    return 1;
}

/* The first offset from `from` on at which pat is in buf, or -1. */
static inline long code_find(const unsigned char *buf, size_t len,
			     size_t from, const short *pat, size_t n)
{
    size_t i;

    for (i = from; i < len && n <= len - i; i++)
	if (code_at(buf, len, i, pat, n))
	    return (long)i;
    return -1;
}

/* Whether pat is anywhere in buf. */
static inline int code_has(const unsigned char *buf, size_t len,
			   const short *pat, size_t n)
{
    return code_find(buf, len, 0, pat, n) >= 0;
}

#endif
