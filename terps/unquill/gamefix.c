/* gamefix.c -- repairs to known broken databases, made in memory at load.
 *
 * Several Spectrum games have a release or a snapshot that can't be won
 * and that a few changed bytes put right: see the table further down.
 *
 * Ship of Doom (Artic Computing 1984), the C64 Quill port by A.W.J. Adam,
 * in the only copy there is (GameBase64 23697, SHIPOFD2.T64, a Desperado
 * crack), cannot be won. Its response table has no entries for CUT and
 * TIE. So the rope (object 27) and the rope with the hook (28) never come
 * to exist, THROW ROPE has nothing to throw, and the rooms past GO ROPE
 * (the bar, the prison, the control room whose button sets the
 * self-destruct) can't be reached. Message 37, "You cut the rope and the
 * android falls to the floor screaming.", is in the database but nothing
 * prints it.
 *
 * The repair copies the response table to the free memory above the
 * database (at the free pointer in the header, $57C7) and adds:
 *
 *   GET  ROPE  PRESENT 28 : GET 28 OK
 *   DROP ROPE  CARRIED 28 : DROP 28 OK
 *   TIE  ROPE  CARRIED 27 CARRIED 10 : DESTROY 10 SWAP 27 28 OK
 *   TIE  HOOK  (the same)
 *   CUT  ROPE  PRESENT 44 CARRIED 22 : MESSAGE 37 DESTROY 44 CREATE 27 DONE
 *   CUT  ANDR  (the same)
 *
 * Each new entry goes before the old entries with the same words, or else
 * where its verb sorts: the table is in verb order. The game is recognised
 * by an FNV-1a hash of its database, from the header to the free pointer,
 * so another release or a copy already repaired is left alone.
 * test/walkthroughs/ship_of_doom.txt plays the repaired game to its end.
 */

#include <string.h>
#include "unquill.h"

/* C64 Quill condition and action numbers used below. */
enum { C_PRESENT = 4, C_CARRIED = 8 };
enum { A_DONE = 4, A_OK = 5, A_MESSAGE = 18, A_GET = 20, A_DROP = 21,
       A_DESTROY = 23, A_CREATE = 24, A_SWAP = 25 };
enum { V_GET = 100, V_DROP = 101, V_TIE = 138, V_CUT = 155,
       N_HOOK = 122, N_ANDR = 126, N_ROPE = 137 };

static const uchar sod_get[] = { C_PRESENT, 28, 0xFF, A_GET, 28, A_OK, 0xFF };
static const uchar sod_drop[] = { C_CARRIED, 28, 0xFF, A_DROP, 28, A_OK, 0xFF };
static const uchar sod_tie[] = { C_CARRIED, 27, C_CARRIED, 10, 0xFF,
				 A_DESTROY, 10, A_SWAP, 27, 28, A_OK, 0xFF };
static const uchar sod_cut[] = { C_PRESENT, 44, C_CARRIED, 22, 0xFF,
				 A_MESSAGE, 37, A_DESTROY, 44, A_CREATE, 27,
				 A_DONE, 0xFF };

static const struct {
    uchar verb, noun;
    const uchar *body;
    size_t len;
} sod_new[] = {
    { V_GET, N_ROPE, sod_get, sizeof sod_get },
    { V_DROP, N_ROPE, sod_drop, sizeof sod_drop },
    { V_TIE, N_ROPE, sod_tie, sizeof sod_tie },
    { V_TIE, N_HOOK, sod_tie, sizeof sod_tie },
    { V_CUT, N_ROPE, sod_cut, sizeof sod_cut },
    { V_CUT, N_ANDR, sod_cut, sizeof sod_cut },
};
#define SOD_NEW (sizeof sod_new / sizeof sod_new[0])

#define SOD_DB 0x0804		/* what find_database() gives (C64: header - 1) */
#define SOD_HEADER 0x0805	/* where the database header starts */
#define SOD_RESPTAB 0x0809	/* the header's response table pointer */
#define SOD_FREE 0x081B		/* the free pointer: the end of the database */
#define SOD_TOP 0x081D		/* the top of the free memory */
#define SOD_HASH 0x1A4EC3A6UL	/* FNV-1a of SOD_HEADER up to the free pointer */
#define SOD_ENTRIES 167		/* in the original response table */

static unsigned long fnv1a(ushort from, ushort to)
{
    unsigned long hash = 0x811C9DC5UL;
    ushort a;

    for (a = from; a < to; a++)
	hash = ((hash ^ zxmemory[a - mem_base]) * 0x01000193UL) & 0xFFFFFFFFUL;
    return hash;
}

static void poke(ushort addr, uchar value)
{
    zxmemory[addr - mem_base] = value;
}

static void fix_ship_of_doom(ushort zxptr)
{
    struct { uchar verb, noun; ushort cond; } entry[SOD_ENTRIES + SOD_NEW];
    ushort free_at, top, table, code, a;
    size_t n = 0, i, j, k;

    if (arch != ARCH_C64 || zxptr != SOD_DB || mem_base > SOD_DB)
	return;
    free_at = zword(SOD_FREE);
    top = zword(SOD_TOP);
    /* The image must reach past the new table and its code. */
    if (free_at < SOD_FREE || (long)free_at + 0x300 > (long)mem_base + mem_size
	|| fnv1a(SOD_HEADER, free_at) != SOD_HASH)
	return;

    for (a = resptab; zmem(a) && n < SOD_ENTRIES; a += 4, n++)
    {
	entry[n].verb = zmem(a);
	entry[n].noun = zmem(a + 1);
	entry[n].cond = zword(a + 2);
    }
    if (n != SOD_ENTRIES || zmem(a))
	return;

    table = free_at;
    code = (ushort)(table + 4 * (SOD_ENTRIES + SOD_NEW) + 1);
    if (code + 0x40 > top)
	return;
    for (i = 0; i < SOD_NEW; i++)
    {
	for (j = 0; j < n; j++)
	    if (entry[j].verb == sod_new[i].verb && entry[j].noun == sod_new[i].noun)
		break;
	if (j == n)
	    for (j = 0; j < n && entry[j].verb <= sod_new[i].verb; j++)
		;
	memmove(&entry[j + 1], &entry[j], (n - j) * sizeof entry[0]);
	entry[j].verb = sod_new[i].verb;
	entry[j].noun = sod_new[i].noun;
	entry[j].cond = code;
	n++;
	for (k = 0; k < sod_new[i].len; k++)
	    poke(code++, sod_new[i].body[k]);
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
    poke(SOD_RESPTAB, table & 0xFF);
    poke(SOD_RESPTAB + 1, table >> 8);
    poke(SOD_FREE, code & 0xFF);
    poke(SOD_FREE + 1, code >> 8);
    resptab = table;
}

/* Spectrum databases broken in one release or snapshot of a game: each is
 * put right by changing a few bytes. A database is recognised by an FNV-1a
 * hash, from the header to the end of the last table it points to. */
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

#define FIX(zx, end, hash, list) \
    { zx, end, hash, list, sizeof list / sizeof list[0] }

static const struct {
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
};

static void fix_spectrum_bytes(ushort zxptr)
{
    size_t i, j, k;

    if (arch != ARCH_SPECTRUM)
	return;
    for (i = 0; i < sizeof fixes / sizeof fixes[0]; i++)
    {
	if (zxptr != fixes[i].header || mem_base > zxptr
	    || (long)fixes[i].end > (long)mem_base + mem_size
	    || fnv1a(zxptr, fixes[i].end) != fixes[i].hash)
	    continue;
	for (j = 0; j < fixes[i].n; j++)
	    for (k = 0; k < fixes[i].list[j].len; k++)
		poke((ushort)(fixes[i].list[j].addr + k),
		     (uchar)fixes[i].list[j].with[k]);
	return;
    }
}

void fix_known_games(ushort zxptr)
{
    fix_ship_of_doom(zxptr);
    fix_spectrum_bytes(zxptr);
}
