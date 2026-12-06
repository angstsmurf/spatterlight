/* gamefix.h: the repairs to known broken databases, as gamefixes.c lists
 * them and gamefix.c makes them.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_GAMEFIX_H
#define UNQUILL_GAMEFIX_H

#include <stddef.h>

#include "unquill.h"

/* Bytes to write at an address. */
struct fix_bytes {
    ushort addr;
    uchar len;
    const char *with;
};

/* A response entry to add: its words, its conditions and actions (each
 * list ended by 0xFF), and whether it goes after the old entries with the
 * same words rather than before them. */
struct fix_entry {
    uchar verb, noun;
    uchar after;
    const uchar *body;
    size_t len;
};

/* A database recognised by its machine, the address of its header and an
 * FNV-1a hash of memory from the header up to `end`, and what is done to
 * it: bytes written, and entries added to its response table (a C64 one,
 * of `old_entries` entries) in a new copy of the table. */
struct game_fix {
    char arch;
    ushort header, end;
    unsigned long hash;
    const struct fix_bytes *bytes;
    size_t nbytes;
    const struct fix_entry *entries;
    size_t nentries, old_entries;
};

extern const struct game_fix game_fixes[];
extern const size_t game_fix_count;

#endif /* UNQUILL_GAMEFIX_H */
