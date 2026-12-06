/* gamefix.c -- repairs to known broken databases, made in memory at load.
 *
 * A few games have a release or a copy that can't be won, or that is
 * damaged, and that a few changed bytes put right: see the table of byte
 * repairs further down. Each is made only where there is a working release
 * or copy to follow, or where the fix is plain from the game itself; a game
 * whose repair would be a guess is left alone (TODO.md lists them).
 *
 * Two C64 games lack response entries outright, and get them in a new copy
 * of the response table:
 *
 * Ship of Doom (Artic Computing 1984), the C64 Quill port by A.W.J. Adam,
 * in the only copy there is (GameBase64 23697, SHIPOFD2.T64, a Desperado
 * crack), has no entries for CUT and TIE. So the rope (object 27) and the
 * rope with the hook (28) never come to exist, THROW ROPE has nothing to
 * throw, and the rooms past GO ROPE (the bar, the prison, the control room
 * whose button sets the self-destruct) can't be reached. Message 37, "You
 * cut the rope and the android falls to the floor screaming.", is in the
 * database but nothing prints it. The repair adds:
 *
 *   GET  ROPE  PRESENT 28 : GET 28 OK
 *   DROP ROPE  CARRIED 28 : DROP 28 OK
 *   TIE  ROPE  CARRIED 27 CARRIED 10 : DESTROY 10 SWAP 27 28 OK
 *   TIE  HOOK  (the same)
 *   CUT  ROPE  PRESENT 44 CARRIED 22 : MESSAGE 37 DESTROY 44 CREATE 27 DONE
 *   CUT  ANDR  (the same)
 *
 * Island of Spies, the ISLANDOS release (GameBase64 3845), has no SOUTH
 * entry for the mining ground (42). PUSH PEDAL places the opening (object
 * 26) to the south, and the room has no south connection, so the game
 * stops there. The ESPIONI1 release (GameBase64 10172) has the entry, last
 * of the SOUTH ones, and the repair adds it there:
 *
 *   S  AT 42 PRESENT 26 : GOTO 44 DESC
 *
 * (ESPIONI1's other entry there, for the opening absent, prints a message
 * that ISLANDOS doesn't have; without it the runner says you can't go.)
 * ISLANDOS's strong room (28) also has its SOUTH lead back into itself,
 * not to the office (30) as in ESPIONI1: that byte is changed too.
 *
 * The new table goes in the free memory after the database: from the end
 * of the table of the objects' words to the top of free memory, which the
 * word at header + 0x18 gives. Each new entry goes before the old entries
 * with the same words, or after them if it says so, or else where its verb
 * sorts: the table is in verb order. A game is recognised by an FNV-1a
 * hash of its database, from the header to the table of the objects' words,
 * so another release or a copy already repaired is left alone.
 * test/walkthroughs/ship_of_doom.txt and island_of_spies.txt play the
 * repaired games to their ends.
 */

#include <string.h>

#include "unquill.h"
#include "c64find.h"
#include "condact.h"
#include "load.h"

/* The C64 numbers of the actions used below; the conditions are numbered
 * alike everywhere. */
enum {
    A_DESC = ACT_C64(ACT_DESC), A_DONE = ACT_C64(ACT_DONE),
    A_OK = ACT_C64(ACT_OK), A_GOTO = ACT_C64(ACT_GOTO),
    A_MESSAGE = ACT_C64(ACT_MESSAGE), A_GET = ACT_C64(ACT_GET),
    A_DROP = ACT_C64(ACT_DROP), A_DESTROY = ACT_C64(ACT_DESTROY),
    A_CREATE = ACT_C64(ACT_CREATE), A_SWAP = ACT_C64(ACT_SWAP)
};

static const uchar sod_get[] = { COND_PRESENT, 28, 0xFF,
				 A_GET, 28, A_OK, 0xFF };
static const uchar sod_drop[] = { COND_CARRIED, 28, 0xFF,
				  A_DROP, 28, A_OK, 0xFF };
static const uchar sod_tie[] = { COND_CARRIED, 27, COND_CARRIED, 10, 0xFF,
				 A_DESTROY, 10, A_SWAP, 27, 28, A_OK, 0xFF };
static const uchar sod_cut[] = { COND_PRESENT, 44, COND_CARRIED, 22, 0xFF,
				 A_MESSAGE, 37, A_DESTROY, 44, A_CREATE, 27,
				 A_DONE, 0xFF };
static const uchar ios_south[] = { COND_AT, 42, COND_PRESENT, 26, 0xFF,
				   A_GOTO, 44, A_DESC, 0xFF };

struct entry {
    uchar verb, noun;
    uchar after;		/* after the old entries with these words */
    const uchar *body;
    size_t len;
};
#define ENTRY(verb, noun, after, body) { verb, noun, after, body, sizeof body }

static const struct entry sod_new[] = {
    ENTRY(100, 137, 0, sod_get),	/* GET ROPE */
    ENTRY(101, 137, 0, sod_drop),	/* DROP ROPE */
    ENTRY(138, 137, 0, sod_tie),	/* TIE ROPE */
    ENTRY(138, 122, 0, sod_tie),	/* TIE HOOK */
    ENTRY(155, 137, 0, sod_cut),	/* CUT ROPE */
    ENTRY(155, 126, 0, sod_cut),	/* CUT ANDR */
};
static const struct entry ios_new[] = {
    ENTRY(2, 255, 1, ios_south),	/* S */
};

#define C64_HEADER (C64_DB + 1)	/* where the database header starts */
#define C64_RESPTAB 0x0809	/* the header's response table pointer */
#define C64_OBJMAP 0x081B	/* its pointer to the objects' words */
#define C64_TOP 0x081D		/* its top of free memory */
#define MAX_ENTRIES 256		/* in an old table, at most */

#define ADD(hash, entries, list, at, with) \
    { hash, entries, list, sizeof list / sizeof list[0], at, with }

static const struct {
    unsigned long hash;		/* FNV-1a of C64_HEADER up to the objects' words */
    size_t entries;		/* in the old response table */
    const struct entry *list;
    size_t n;
    ushort at;			/* and a byte to change there, if not 0 */
    uchar with;
} additions[] = {
    ADD(0x1A4EC3A6UL, 167, sod_new, 0, 0),	/* Ship of Doom */
    /* Island of Spies, ISLANDOS; also the strong room's (28) SOUTH, which
     * leads back into it: ESPIONI1 has the office (30). */
    ADD(0x432A20BBUL, 138, ios_new, 0x5CB5, 30),
};

static unsigned long fnv1a(ushort from, ushort to)
{
    unsigned long hash = 0x811C9DC5UL;
    ushort a;

    for (a = from; a < to; a++)
	hash = ((hash ^ zxmemory[a]) * 0x01000193UL) & 0xFFFFFFFFUL;
    return hash;
}

static void poke(ushort addr, uchar value)
{
    zxmemory[addr] = value;
}

/* A new response table, the old one with the entries added. */
static void add_entries(const struct entry *list, size_t count, size_t old)
{
    struct { uchar verb, noun; ushort cond; } entry[MAX_ENTRIES + 8];
    ushort table, code, top, a;
    size_t n = 0, i, j, k;

    for (a = resptab; zmem(a) && n < old; a += 4, n++)
    {
	entry[n].verb = zmem(a);
	entry[n].noun = zmem(a + 1);
	entry[n].cond = zword(a + 2);
    }
    if (n != old || zmem(a) || count > 8)
	return;

    table = (ushort)(objmap + nobj);
    code = (ushort)(table + 4 * (old + count) + 1);
    top = zword(C64_TOP);
    for (i = 0; i < count; i++)
	code = (ushort)(code + list[i].len);
    if (code > top || (long)code > (long)mem_base + mem_size)
	return;
    code = (ushort)(table + 4 * (old + count) + 1);

    for (i = 0; i < count; i++)
    {
	const struct entry *e = &list[i];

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
    /* The header too, so that what the game's memory says agrees. */
    poke(C64_RESPTAB, table & 0xFF);
    poke(C64_RESPTAB + 1, table >> 8);
    resptab = table;
}

static void fix_c64_entries(ushort zxptr)
{
    size_t i;
    unsigned long hash;

    if (arch != ARCH_C64 || zxptr != C64_DB || mem_base > C64_DB
	|| objmap < C64_HEADER || (long)objmap > (long)mem_base + mem_size)
	return;
    hash = fnv1a(C64_HEADER, objmap);
    for (i = 0; i < sizeof additions / sizeof additions[0]; i++)
	if (hash == additions[i].hash)
	{
	    add_entries(additions[i].list, additions[i].n, additions[i].entries);
	    if (additions[i].at)
		poke(additions[i].at, additions[i].with);
	    return;
	}
}

/* Databases broken in one release, snapshot or copy of a game: each is put
 * right by changing a few bytes. A database is recognised by its machine,
 * the address of its header and an FNV-1a hash, from the header to the end
 * of the last table it points to. */
struct bytes {
    ushort addr;
    uchar len;
    const char *with;
};
#define AT_(addr, s) { addr, sizeof s - 1, s }

/* Appleton, a snapshot: in SIPHON PETROL the end of the conditions and the
 * SWAP that fills the can are overwritten. The tape has them. */
static const struct bytes appleton[] = { AT_(0x786B, "\xFF\x1D") };

/* Orc Island: DIG GRAVE starts with junk for AT 75, so there is no staff.
 * The other releases have it. */
static const struct bytes orc_island[] = { AT_(0x6F41, "\x00\x4B") };

/* Gates of Garralon, two releases: TAKE PASS wants flag 24 clear, which
 * TAKE MONEY has set. A later release asks for the pass (object 78) to be
 * absent instead. */
static const struct bytes garralon_a[] = {
    AT_(0x77B5, "\x04\x4D\x05\x4E\xFF\x13\x4E\x0F\x4E\x05\xFF")
};
static const struct bytes garralon_b[] = {
    AT_(0x769A, "\x04\x4D\x05\x4E\xFF\x1C\x4E\x18\x4E\x05\xFF")
};

/* Ocean Dancer: an EXAMINE anything entry comes before the one that finds
 * the grey key. The two change places (their condition pointers). */
static const struct bytes ocean_a[] = {
    AT_(0x7722, "\x2D\x6E"), AT_(0x7726, "\x28\x6E")
};
static const struct bytes ocean_b[] = {
    AT_(0x75A8, "\xB3\x6C"), AT_(0x75AC, "\xAE\x6C")
};

/* Fantasy: the same with LIGHT LAMP, whose last entry wins the game. */
static const struct bytes fantasy[] = {
    AT_(0x729A, "\x18\x6E"), AT_(0x729E, "\x13\x6E")
};

/* Dunshalt Donut: the entry that sets flag 18, without which the lamp
 * can't be lit, is never reached. The tune at the start gives up one of
 * its repeated notes to set it (the note before gets its length). */
static const struct bytes dunshalt[] = {
    AT_(0x922D, "\x1A\x4B\xA0\x19\x12\x03")
};

/* Beatle Quest: EXAMINE DROPPINGS keeps its state in flag 28, which is
 * overwritten every turn. The Bugfix release uses flag 21. */
static const struct bytes beatle[] = {
    AT_(0x6F8C, "\x0D\x15\xFE"),
    AT_(0x6F95, "\x0D\x15\xFF\xFF\x22\x15\x01"),
    AT_(0x6FA5, "\x0F\x15\x02\xFF\x1F\x15"),
    AT_(0x7484, "\x0E\x15\x00")
};

/* Noah, the revised release: the house is location 74, up from 0, so the
 * status entries meant for the animal house, which test ATGT 32, now work
 * there too. Before the ark is boarded their flags count other things, and
 * the buns and biscuits are destroyed. Each of those entries gets NOTAT 74,
 * in a new copy of its conditions above the database (from $C900). */
static const struct bytes noah[] = {
    AT_(0x8652, "\x00\xC9"), AT_(0x867E, "\x0E\xC9"),
    AT_(0x8682, "\x19\xC9"), AT_(0x8686, "\x24\xC9"),
    AT_(0x868A, "\x2F\xC9"), AT_(0x868E, "\x3A\xC9"),
    AT_(0x8692, "\x45\xC9"), AT_(0x8696, "\x50\xC9"),
    AT_(0x869A, "\x5B\xC9"), AT_(0x869E, "\x68\xC9"),
    AT_(0xC900, "\x01\x4A\x02\x20\x0D\x17\x03\xFF\x1D\x3E\x3F\x20\x17\xFF"),
    AT_(0xC90E, "\x01\x4A\x02\x20\x0D\x0F\x04\xFF\x1B\x36\xFF"),
    AT_(0xC919, "\x01\x4A\x02\x20\x0D\x10\x02\xFF\x1B\x37\xFF"),
    AT_(0xC924, "\x01\x4A\x02\x20\x0D\x11\x02\xFF\x1B\x38\xFF"),
    AT_(0xC92F, "\x01\x4A\x02\x20\x0D\x12\x02\xFF\x1B\x39\xFF"),
    AT_(0xC93A, "\x01\x4A\x02\x20\x0D\x14\x02\xFF\x1B\x3B\xFF"),
    AT_(0xC945, "\x01\x4A\x02\x20\x0D\x15\x06\xFF\x1B\x3C\xFF"),
    AT_(0xC950, "\x01\x4A\x02\x20\x0D\x16\x02\xFF\x1B\x3D\xFF"),
    AT_(0xC95B, "\x01\x4A\x02\x20\x0B\x1C\x0D\x05\xFA\xFF\x16\x3A\xFF"),
    AT_(0xC968,
	"\x01\x4A\x02\x20\x0B\x1C\x0D\x05\xF5\xFF\x16\x3B\x0A\x09\x03\xFF")
};

/* Birthday Surprise, the development version: the table of the objects'
 * words has no entry for object 2, so from there on each word names the
 * object before its own, and the game can't be started. The release has
 * the same table with the entry. */
static const struct bytes birthday[] = {
    AT_(0x97DD, "\xFF\x34\x61\x54\x4E\x62\x5F\x36\xCA\x59\x63\x43\x4F\x41"
		"\x55\x45\x57\x56\x4C\x6D\x5A\xFF\xCB\x6D\x14\x34")
};

/* Magical Mystery Tour, the first of the three releases of the original
 * edition, put right where the revised release differs:
 * - dying down the well and saying yes leads back to the room with no way
 *   out (location 61) instead of the one with (65);
 * - location 25, outside the cave, has no exit north into it;
 * - neither examining the web nor pulling the lift's rope sets the counter
 *   that what follows needs;
 * - "to cat" and "give apple" ask for the witch (object 50) to be carried
 *   instead of the apple (60), and "to cat" takes the witch away;
 * - "kill witch" in the bedroom always wakes the witch, so that the entry
 *   after it, which kills the witch, is never reached.
 * The connections and the changed responses are written above the
 * database. */
static const struct bytes mystery[] = {
    AT_(0x73FE, "\x3C"),
    AT_(0x7934, "\x41"),
    AT_(0x7AE0, "\x6C\xE3"),
    AT_(0x7C00, "\x83\xE3"),
    AT_(0x7CFC, "\x75\xE3"),
    AT_(0x7F34, "\x94\xE3"),
    AT_(0xDDD3, "\x65\xE3"),
    AT_(0xE365, "\x09\x1D\x02\x16\x01\x1B\xFF"
		"\x00\x50\xFF\x16\xA8\x23\x05\x04\xFF"
		"\x00\x54\xFF\x16\xAE\x11\xF0\x15\x55\x23\x06\x06\x01\xFF"
		"\x00\x5D\x05\x32\x05\x41\xFF\x1C\x32\x1C\x3F\x16\xCF\x11\xC8\x01\xFF"
		"\x00\x5D\x04\x3F\x08\x3C\xFF\x16\xD3\x1C\x40\x1B\x3C\x1B\x3F\xFF")
};

/* Adventure (Paul McGuire): the silver bars are never created, so 92% is the
 * most that can be scored. Every other treasure starts where the original
 * Colossal Cave has it, and there the silver lies in the low N/S passage at
 * the hole in the floor, location 31 here. */
static const struct bytes adventure[] = {
    AT_(0xBFB5, "\x1F"),          /* object 12 starts at 31 */
};

/* Colossal Cave Adventure (Anubis Software). The game ends with "Full marks"
 * only at exactly 235: 5 for finding and 10 for bringing home each of 15
 * treasures (finding the 15th starts the closing of the cave), and 10 for the
 * gazette left at Witt's End. As released:
 * - the status entry for finding the platinum pyramid swaps object 34 with
 *   itself, not with the takeable 35;
 * - the way back through the tight tunnel lets nothing past but the emerald,
 *   so the pyramid has to go by PLOVER, which needs flag 17, and nothing sets
 *   it. The words XYZZY and PLUGH work once the player has been where they
 *   lead; likewise, walking east into the plover room (location 58) now sets
 *   the flag. The two changed responses are written above the database;
 * - both ming vases (28, and 29, the takeable one) start in the oriental
 *   room, so that the vase is found again on every turn spent there;
 * - the trident starts as its takeable object (33, not 32), so that finding
 *   it is never counted;
 * - an entry for finding the diamonds, filed under BRID, comes before the one
 *   under DIAM and counts nothing: it is made to apply nowhere;
 * - Spelunker's Gazette is never created: it goes to the anteroom (38). */
static const struct bytes colossal[] = {
    AT_(0x7E3D, "\xCE\xE4"),      /* E at 57, empty-handed (+SET 17) */
    AT_(0x7E41, "\xDC\xE4"),      /* E at 57, with the emerald (+SET 17) */
    AT_(0x86CE, "\x23"),          /* SWAP 34 35 */
    AT_(0x86EF, "\x00\xFC"),      /* BRID entry: AT 252 */
    AT_(0xE445, "\xFC"),          /* object 29 not created */
    AT_(0xE448, "\x4A\xFC"),      /* object 32 at 74, 33 not created */
    AT_(0xE461, "\x26"),          /* the gazette in the anteroom */
    AT_(0xE4CE, "\x00\x39\x0B\x01\xFF\x1F\x11\x15\x3A\x20\x00\x01\x04\xFF"
             "\x00\x39\x0D\x01\x01\x08\x2B\xFF\x1F\x11\x20\x00\x15\x3A\x01\x04\xFF")
};

/* London Adventure, the tape: three letters of the word QUEUE are damaged,
 * so JOIN QUEUE at the theatre is not understood. The snapshot has them. */
static const struct bytes london[] = { AT_(0xE31F, "\xAA\xBA\xAA") };

/* Jason and the Golden Fleece, the tape: six bytes of an object's text are
 * damaged. The Alternate tape, otherwise the same, has them. */
static const struct bytes jason[] = { AT_(0x7FF9, "\x6B\x6B\x6B\x6E\x68\xA6") };

/* Quann Tulla, the QUANNTU1 release (C64): the header sets the carrying
 * limit to 1, so the second object can't be taken. QUANNTU2 and the
 * Spectrum release have 4. */
static const struct bytes quann_tulla[] = { AT_(0x0804, "\x04") };

/* The Helm, the C64 release (GameBase64 3493): the connection pointer of
 * the necropolis (37) is 0x8200, before the connection lists, not 0x82C1. 0x82C1 is where the list of location 36 ends, and the list there,
 * up to 36 and on to 38, is the necropolis's: location 38 leads back to 37. */
static const struct bytes helm[] = { AT_(0x837F, "\xC1") };

/* The Temple Curse (C64, GameBase64 7808, the only copy): the second
 * status entry, NOTAT 19 : CLEAR 0 DONE, ends the process table on every
 * turn outside location 19, so the entries after it can never run: the
 * win (AT 1 GT 30 50 : MESSAGE 40, "WELL DONE! YOU HAVE MANAGED TO ESCAPE
 * WITH ENOUGH TREASURE...") and the death in location 25 (there twice).
 * The entry is moved to the end of the status entries, where it does what
 * it did and lets the others run. That it belongs there is an inference,
 * but the win can't be reached any other way. */
static const struct bytes temple_curse[] = {
    AT_(0x100E, "\xFA\xFF\xBA\x0F\xFA\xFF\xC9\x0F\xFA\xFF\xDE\x0F"
		"\xFA\xFF\xEB\x0F\xFA\xFF\xF5\x0F\xFA\xFF\xB3\x0F")
};

/* Yukon (C64, GameBase64 8830, the only copy): five letters of the
 * ghost's DIG message are damaged, "doesn't loo" then graphics and
 * "ased!", in VICE too. They are "k ple". */
static const struct bytes yukon[] = { AT_(0x67ED, "\xB4\xDF\xAF\xB3\xBA") };

/* Night of the Walking Dead (C64, GameBase64 5214, the only copy): flag
 * 21 follows the locket. Crossing the south end of the cemetery with it
 * has it stolen (process: AT 16 CARRIED 38 LT 18 255 : ... DESTROY 38
 * LET 21 2 ...), and EXAMINE BED in the shack, where the thief leaves it,
 * needs 3 (LOOK BED AT 37 EQ 21 3 : LET 21 2 CREATE 38 ...), which nothing
 * sets. The theft sets 3. */
static const struct bytes night_dead[] = { AT_(0x20EC, "\x03") };

/* Herpes or Bust (C64, GameBase64 10400, the only copy): PULL SUCKER in
 * the glass tube (84) needs flag 16, which paying the club's bouncer sets
 * (N AT 81 CARRIED 43), but the way out north clears it again (N AT 81
 * NOTZERO 16 : GOTO 80 CLEAR 16 DESC), so the game can't be won. The
 * solution (CASA 3435) pays, leaves and pulls the sucker, so the flag was
 * kept; without it, too, the club can't be left once the pound is spent.
 * CLEAR 16 becomes a second GOTO 80. */
static const struct bytes herpes[] = { AT_(0x0888, "\x11\x50") };

/* Danger! Adventurer at Work!, the TOSEC .dsk (CPC): the AMSDOS header of
 * its file gives a length 8 bytes short of the end of the database, so the
 * words of objects 50-57 (the pills and the game among them) are missing
 * and GET can't take them. The tape has them. */
static const struct bytes danger[] = {
    AT_(0x8C16, "\xFF\x80\xFF\xC4\xFF\xFF\xFF\xFD")
};

/* Manor of Doom, the first release and Krypton Force's: two bytes of the
 * location texts have lost their top bit (in the complemented text, so
 * they print as 0x9F and 0xD9). On the motorbike in the lay-by, the end of
 * the text is a UDG, so the runner goes on to print the next location's
 * text as well, in which "You can" is the keyword INK, then "ou can". The
 * three other releases have the end (0x1F) and the "Y" (0x59). */
static const struct bytes manor_doom[] = {
    AT_(0xA932, "\xE0"), AT_(0xA988, "\xA6")
};

#define FIX(zx, end, hash, list) FIXON(ARCH_SPECTRUM, zx, end, hash, list)
#define FIXON(on, zx, end, hash, list) \
    { on, zx, end, hash, list, sizeof list / sizeof list[0] }

static const struct {
    char arch;
    ushort header, end;
    unsigned long hash;
    const struct bytes *list;
    size_t n;
} fixes[] = {
    FIX(0x6D11, 0xBFD1, 0x6542B56BUL, adventure),
    FIX(0x6B92, 0xDA40, 0x0301D229UL, appleton),
    FIX(0x6B92, 0xE4CE, 0xF83B7144UL, colossal),
    FIX(0x6D11, 0xD25C, 0xCE9F634EUL, orc_island),
    FIX(0x6D11, 0xDEE2, 0x801F8704UL, garralon_a),
    FIX(0x6B92, 0xE0A2, 0x3639C3EDUL, garralon_b),
    FIX(0x6D11, 0xDEB5, 0x4C1A064DUL, ocean_a),
    FIX(0x6B92, 0xDF66, 0x913DCDBBUL, ocean_b),
    FIX(0x6B92, 0xE451, 0x85D0D30CUL, fantasy),
    FIX(0x6D11, 0xE4DD, 0x4A672D07UL, dunshalt),
    FIX(0x6B92, 0xE17F, 0x75AF10D0UL, beatle),
    FIX(0x6B92, 0xC900, 0xF5DF5FEAUL, noah),
    FIX(0x6B92, 0x980A, 0x14F95C08UL, birthday),
    FIX(0x6B92, 0xE365, 0xC7110A3CUL, mystery),
    FIX(0x6B92, 0xE4E5, 0x65D508DBUL, london),
    FIX(0x6D11, 0xE66D, 0x9B1AF8FDUL, jason),
    FIX(0x6D11, 0xE677, 0xABE9E48EUL, manor_doom),
    FIXON(ARCH_C64, 0x0804, 0x82BC, 0xBBEF8E00UL, quann_tulla),
    FIXON(ARCH_CPC, 0x1BD1, 0x8C16, 0xB70966A1UL, danger),
    FIXON(ARCH_C64, 0x0804, 0x86D6, 0x3BE3AC0EUL, helm),
    FIXON(ARCH_C64, 0x0804, 0x49D3, 0xC4C0AC9FUL, temple_curse),
    FIXON(ARCH_C64, 0x0804, 0x87E5, 0x979EDFABUL, yukon),
    FIXON(ARCH_C64, 0x0804, 0x6533, 0xA3CD2554UL, night_dead),
    FIXON(ARCH_C64, 0x0804, 0x84C9, 0x6FE8976CUL, herpes),
};

static void fix_bytes(ushort zxptr)
{
    size_t i, j, k;

    for (i = 0; i < sizeof fixes / sizeof fixes[0]; i++)
    {
	if (arch != fixes[i].arch || zxptr != fixes[i].header || mem_base > zxptr
	    || (long)fixes[i].end > (long)mem_base + mem_size
	    || fnv1a(zxptr, fixes[i].end) != fixes[i].hash)
	    continue;
	for (j = 0; j < fixes[i].n; j++)
	    for (k = 0; k < fixes[i].list[j].len; k++)
		poke((ushort)(fixes[i].list[j].addr + k),
		     (uchar)fixes[i].list[j].with[k]);
	/* The header has been read by now: of what a repair may change
	 * there, only the carrying limit (its first byte) is kept apart. */
	maxcar1 = maxcar = zmem(zxptr);
	return;
    }
}

void fix_known_games(ushort zxptr)
{
    fix_c64_entries(zxptr);
    fix_bytes(zxptr);
}
