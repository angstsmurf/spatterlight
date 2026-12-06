/* gamefix.c -- repairs to known broken databases, made in memory at load.
 *
 * A few games have a release or a copy that can't be won, or that is
 * damaged, and that a few changed bytes put right; two C64 games also lack
 * response entries outright, and get them in a new copy of the response
 * table. gamefixes.c lists the games and their repairs; this is how they
 * are made.
 *
 * A database is recognised by its machine, the address of its header and
 * an FNV-1a hash of its memory from the header on, so another release or a
 * copy already repaired is left alone. The repairs are made before the
 * header is read, so that what they change there is read as repaired.
 *
 * The new table goes in the free memory after the database: from the end
 * of the table of the objects' words to the top of free memory, which the
 * word at header + 0x18 gives. Each new entry goes before the old entries
 * with the same words, or after them if it says so, or else where its verb
 * sorts: the table is in verb order.
 */

#include <string.h>

#include "unquill.h"
#include "c64find.h"
#include "gamefix.h"
#include "load.h"
#include "quillhdr.h"

/* The C64 header's fields used here. */
#define C64_NOBJ (C64_DB + quill_header(1)->nobj)	/* the number of objects */
#define C64_RESPTAB (C64_DB + quill_header(1)->resptab)	/* the response table */
#define C64_OBJMAP (C64_DB + quill_header(1)->objmap)	/* the objects' words */
#define C64_TOP (C64_DB + quill_header(1)->top)		/* the top of free memory */
#define MAX_ENTRIES 256		/* in an old table, at most */

static void poke(ushort addr, uchar value)
{
    zxmemory[addr] = value;
}

/* A new response table, the old one of `old` entries with `count` added,
 * in the free memory after the C64 database. */
static void add_entries(const struct fix_entry *list, size_t count, size_t old)
{
    struct { uchar verb, noun; ushort cond; } entry[MAX_ENTRIES + 8];
    ushort table, code, top, a;
    size_t n = 0, i, j, k;

    for (a = zword(C64_RESPTAB); zmem(a) && n < old; a += 4, n++)
    {
	entry[n].verb = zmem(a);
	entry[n].noun = zmem(a + 1);
	entry[n].cond = zword(a + 2);
    }
    if (n != old || zmem(a) || count > 8)
	return;

    table = (ushort)(zword(C64_OBJMAP) + zmem(C64_NOBJ));
    code = (ushort)(table + 4 * (old + count) + 1);
    top = zword(C64_TOP);
    for (i = 0; i < count; i++)
	code = (ushort)(code + list[i].len);
    if (code > top || (long)code > (long)mem_base + mem_size)
	return;
    code = (ushort)(table + 4 * (old + count) + 1);

    for (i = 0; i < count; i++)
    {
	const struct fix_entry *e = &list[i];

	for (j = 0; j < n; j++)
	    if (entry[j].verb == e->verb && entry[j].noun == e->noun)
		break;
	if (j < n && e->after)
	    while (j < n && entry[j].verb == e->verb && entry[j].noun == e->noun)
		j++;
	else if (j == n)
	    for (j = 0; j < n && entry[j].verb <= e->verb; j++)
		;
	memmove(&entry[j + 1], &entry[j], (n - j) * sizeof entry[0]);
	entry[j].verb = e->verb;
	entry[j].noun = e->noun;
	entry[j].cond = code;
	n++;
	for (k = 0; k < e->len; k++)
	    poke(code++, e->body[k]);
    }
    for (i = 0, a = table; i < n; i++, a += 4)
    {
	poke(a, entry[i].verb);
	poke(a + 1, entry[i].noun);
	poke(a + 2, entry[i].cond & 0xFF);
	poke(a + 3, entry[i].cond >> 8);
    }
    poke(a, 0);
    poke(C64_RESPTAB, table & 0xFF);	/* where parse_header will find it */
    poke(C64_RESPTAB + 1, table >> 8);
}

void fix_known_games(ushort zxptr)
{
    size_t i, j, k;

    for (i = 0; i < game_fix_count; i++)
    {
	const struct game_fix *f = &game_fixes[i];

	if (arch != f->arch || zxptr != f->header || mem_base > zxptr
	    || f->end <= zxptr || (long)f->end > (long)mem_base + mem_size
	    || fnv1a(FNV1A_BASIS, zxmemory + zxptr, f->end - zxptr) != f->hash)
	    continue;
	if (f->nentries)
	    add_entries(f->entries, f->nentries, f->old_entries);
	for (j = 0; j < f->nbytes; j++)
	    for (k = 0; k < f->bytes[j].len; k++)
		poke((ushort)(f->bytes[j].addr + k), (uchar)f->bytes[j].with[k]);
	return;
    }
}
