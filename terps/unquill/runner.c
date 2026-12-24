/* UnQuill: Disassemble games written with the "Quill" adventure game system
    Copyright (C) 1996-2000  John Elliott

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
*/

/* runner.c: what the game's runner does, read from its machine code.
 *
 * A Quill game is a database plus the runner that plays it, and runners
 * differ: in where they keep the system messages, whether they pack their
 * text, keep a clock, have the PAUSE extras or the parser that fills
 * flags 25 and 26, how it picks its prompt, whether it wraps words, and how
 * a CPC runner sets its inks. Each is found by
 * looking for a piece of its code (codescan.h). runner_detect() does it
 * all once the database header is read, from the 64K image the loader
 * leaves, which has the CPC runner below the database too.
 *
 * Still elsewhere: the loaders' own scans (trd_set_chars in load_disk.c,
 * the action numbering in load.c, the packers and loader stubs in
 * zxfind.c), the picture engines' (illustrator.c, strumpf.c, vises.c), and
 * c64_save_addr in savefile.c, which belongs with the save format. */

#include <string.h>

#include "unquill.h"
#include "codescan.h"
#include "cpcfind.h"
#include "runner.h"

struct runner runner;

/* Where an early Spectrum runner keeps its system messages, from its own
 * code, or 0. The routine that prints one starts it with LD HL,sysbase
 * after a CP 0xFD; JR NC: 0x6273 in Sub Sunk, at 0x69DB, as the fixed place
 * gives it. Bajke's runner, translated, has its messages elsewhere (0x6B3B),
 * and plain: it complements them when the game starts, with LD HL,addr;
 * LD BC,len, then a loop of LD A,(HL); XOR 0xFF; LD (HL),A, at 0x5F27. A
 * tape holds them as they were saved, so that is done here, unless they
 * already end in the complemented 0x1F, as in a snapshot of a game that has
 * started. Die Strumpfovi's runner, which draws pictures, does other
 * things between the JR NC and the LD HL,sysbase (0x699C), at 0x621D. */
static ushort early_runner_sysbase(ushort zxptr)
{
    static const short print[] = {	/* CP 0xFD; JR NC,+0x11; */
	0xFE, 0xFD, 0x30, 0x11, 0x21, ANY, ANY };	/* LD HL,sysbase */
    static const short load[] = { 0x21, ANY, ANY, 0xCD };  /* LD HL,nn; CALL */
    static const short flip[] = {	/* LD HL,sysbase; LD BC,len */
	0x21, ANY, ANY, 0x01, ANY, ANY,
	0x7E, 0xEE, 0xFF, 0x77, 0x23, 0x0B,	/* LD A,(HL); XOR 0xFF; LD (HL),A; */
	0x78, 0xB1, 0x20, 0xF6 };		/* INC HL; DEC BC; LD A,B; OR C; JR NZ */
    ushort a, sysbase = 0, at, len, i;
    int plain = 0, flipped = 0;

    for (a = mem_base; a + 16 < zxptr && !sysbase; a++)
	if (code_at(zxmemory, MEM_END, a, print, PAT_LEN(print)))
	    sysbase = zword(a + 5);
    for (a = mem_base; a + 32 < zxptr && !sysbase; a++)
	if (code_at(zxmemory, MEM_END, a, print, 3))
	    for (at = a + 4; at < a + 20 && !sysbase; at++)
		if (code_at(zxmemory, MEM_END, at, load, PAT_LEN(load)))
		    sysbase = zword(at + 1);
    if (!sysbase)
	return 0;
    for (a = mem_base; a + 16 < zxptr; a++)
	if (code_at(zxmemory, MEM_END, a, flip, PAT_LEN(flip))
	    && zword(a + 1) == sysbase)
	{
	    len = zword(a + 4);
	    if ((long)sysbase + len > (long)mem_base + mem_size)
		break;
	    for (i = 0; i < len; i++)
	    {
		plain += zmem(sysbase + i) == 0x1F;
		flipped += zmem(sysbase + i) == 0xFF - 0x1F;
	    }
	    if (plain > flipped)
		for (i = 0; i < len; i++)
		    zxmemory[sysbase + i] ^= 0xFF;
	    break;
	}
    return sysbase;
}

/* Whether an early runner keeps Kontrabant 2's clock. Its interrupt (IM 2,
 * through 0x5D22 to 0x6141) runs every frame:
 *
 *	LD IX,0x5B00 ; LD HL,frames ; DEC (HL) ; JR NZ,done ; LD (HL),50
 *	DEC (IX+0x1B) ; JR NZ,done ; LD (IX+0x1B),60
 *	DEC (IX+0x1C) ; JR NZ,done ; LD (IX+0x1C),60
 *	DEC (IX+0x1D)
 *
 * so flags 27-29 count down the seconds, minutes and hours from 60. The
 * game starts it with flags 27-29 at 60, then sets 26 and 27 to 1; the
 * frame counter starts at the byte the snapshot holds. The sign room lets
 * the player north only while the minutes read 31-44 ("open at a quarter,
 * shut at half"), and the vault door opens only in the first two hours. */
static int countdown_runner_clock(ushort zxptr)
{
    static const short tick[] = {
	0xDD, 0x21, 0x00, 0x5B, 0x21, ANY, ANY, 0x35, 0x20, ANY, 0x36, 0x32,
	0xDD, 0x35, 0x1B, 0x20, ANY, 0xDD, 0x36, 0x1B, 0x3C,
	0xDD, 0x35, 0x1C, 0x20, ANY, 0xDD, 0x36, 0x1C, 0x3C,
	0xDD, 0x35, 0x1D };
    ushort a;

    for (a = mem_base; a + PAT_LEN(tick) < zxptr; a++)
    {
	if (!code_at(zxmemory, MEM_END, a, tick, PAT_LEN(tick)))
	    continue;
	runner.clock = ZX_CLOCK_COUNTDOWN;
	runner.clock_frames = zmem(zword(a + 5));
	return 1;
    }
    return 0;
}

/* Whether an early Spectrum runner keeps a clock, and where it starts it.
 * Bajke's starts it at 0x5F38, with XOR A; LD B,hour; LD C,day, into flags
 * 27-29 (IX+0x1B-0x1D), and an interrupt every 50th frame (0x5F8D) moves
 * flag 27 on, carrying into 28 at 60 and into 29 after 23. Its game has day
 * and night: with the flags at 0 it starts in the dark at midnight. */
static void early_runner_clock(ushort zxptr)
{
    static const short start[] = {	/* XOR A; LD B,hour; LD C,day; */
	0xAF, 0x06, ANY, 0x0E, ANY,
	0xDD, 0x77, 0x1B, 0xDD, 0x70, 0x1C,	/* LD (IX+0x1B),A ... */
	0xDD, 0x71, 0x1D };
    static const short tick[] = {	/* LD HL,0x5B1B; LD A,60; INC (HL); */
	0x21, 0x1B, 0x5B, 0x3E, 0x3C, 0x34, 0xBE };	/* CP (HL) */
    ushort a, found = 0;

    runner.clock = ZX_CLOCK_NONE;
    if (countdown_runner_clock(zxptr))
	return;
    for (a = mem_base; a + 16 < zxptr; a++)
	if (code_at(zxmemory, MEM_END, a, tick, PAT_LEN(tick)))
	    found = 1;
    for (a = mem_base; found && a + 21 < zxptr; a++)
	if (code_at(zxmemory, MEM_END, a, start, PAT_LEN(start)))
	{
	    runner.clock = ZX_CLOCK_BAJKE;
	    runner.clock_hour = zmem(a + 2);
	    runner.clock_day = zmem(a + 4);
	    return;
	}
}

/* Where an early Spectrum runner loads the address of each system message,
 * with LD HL,addr, or 0 if this one does not. */
static const ushort early_sys_site[EARLY_SYSMESS] = {
    0x6272, 0x62AE, 0x631D, 0x6324, 0x632B, 0x6332, 0x6354, 0x63C4,
    0x63CE, 0x64EC, 0x6520, 0x6536, 0x653F, 0x6553, 0x6562, 0x6578,
    0x6581, 0x65D5, 0x65E8, 0x6603, 0x6636, 0x663F, 0x6644, 0x664D,
    0x6656, 0x6681, 0x6693, 0x683E, 0x68D3
};
/* Die Strumpfovi's runner, which draws pictures and lists what is carried
 * in a panel of its own, is the same code moved about, less the messages
 * of the inventory, QUIT, the turns, PAUSE and wearing. Its "I'm not
 * wearing it", "my hands are full" and "I'm already wearing it" sites load
 * addresses its pictures have since taken over. Those are 0: none. */
static const ushort strumpf_sys_site[EARLY_SYSMESS] = {
    0x621D, 0x62E4, 0x634C, 0x6353, 0x635A, 0x6361, 0x6382, 0x63F1,
    0x63FB, 0,      0,      0,      0,      0x6588, 0,      0x65A2,
    0,      0,      0,      0x6616, 0,      0,      0x6668, 0x6671,
    0x667A, 0x66A5, 0,      0x6870, 0
};

/* The countdown runner (Kontrabant 2, Eurorun: countdown_runner_clock) is
 * that code moved about once more. Its TURNS says the time left, the turns
 * and the score, with messages 17-19 between and a fourth, "%.", that the
 * usual runner does not have (clock.c). Its empty inventory loads the
 * address of "I can't see it here", and "Bye" has no end, so "OK" follows
 * it on the screen. */
static const ushort kontrabant2_sys_site[EARLY_SYSMESS] = {
    0x6250, 0x628F, 0x62FE, 0x6305, 0x630C, 0x6313, 0x6335, 0x63A5,
    0x63AF, 0x64CD, 0x6501, 0x6517, 0x6520, 0x6534, 0x6543, 0x6559,
    0x6562, 0x65D6, 0x65E0, 0x65F2, 0x66A2, 0x66AB, 0x66B0, 0x66B9,
    0x66C2, 0x66ED, 0x66FF, 0x68BA, 0x6845
};
static const ushort eurorun_sys_site[EARLY_SYSMESS] = {
    0x6268, 0x62A7, 0x6318, 0x631F, 0x6326, 0x632D, 0x634F, 0x63BF,
    0x63C9, 0x64E7, 0x651B, 0x6531, 0x653A, 0x654E, 0x655D, 0x6573,
    0x657C, 0x65FA, 0x6604, 0x6616, 0x66C6, 0x66CF, 0x66D4, 0x66DD,
    0x66E6, 0x6711, 0x6723, 0x68DA, 0x6869
};

static int runner_has(ushort addr, const short *code, size_t len)
{
    return addr >= mem_base
	&& code_at(zxmemory, MEM_END, addr, code, len);
}

/* Whether the runner packs its text, and where it loads the system
 * messages from. Two early Spectrum games compress their text, each with a
 * print routine of its own in place of the runner's loop at 0x67B5. In both
 * a byte with bit 7 set is an entry of a dictionary, number code & 0x7F,
 * stored plain after that routine. Firelance's routine wraps words too. */
static void early_text_detect(void)
{
    /* Fortress of Keler: LD A,(HL); CPL; CP 0x1F; JR Z; INC HL; JP 0x6D84,
     * and there PUSH HL; BIT 7,A; JR Z; AND 0x7F; LD HL,dictionary. */
    static const short keler[] = {
	0x7E, 0x2F, 0xFE, 0x1F, 0x28, 0x04, 0x23, 0xC3, 0x84, 0x6D };
    static const short keler_dict[] = {
	0xE5, 0xCB, 0x7F, 0x28, 0x1A, 0xE6, 0x7F, 0x21 };
    /* Firelance: PUSH BC; PUSH DE; CALL 0x6D29; POP DE; POP BC, and at
     * 0x6D3B PUSH HL; LD A,(HL); CPL; BIT 7,A; JR Z; LD DE,dictionary. */
    static const short lance[] = {
	0xC5, 0xD5, 0xCD, 0x29, 0x6D, 0xD1, 0xC1 };
    static const short lance_dict[] = {
	0xE5, 0x7E, 0x2F, 0xCB, 0x7F, 0x28, 0x44, 0x11 };
    static const ushort *const sites[] = { early_sys_site, strumpf_sys_site,
	kontrabant2_sys_site, eurorun_sys_site };
    size_t i;

    if (runner_has(0x67B5, keler, PAT_LEN(keler))
	&& runner_has(0x6D84, keler_dict, PAT_LEN(keler_dict)))
    {
	runner.pack = PACK_KELER;
	runner.dict = zword(0x6D84 + PAT_LEN(keler_dict));
    }
    else if (runner_has(0x67B5, lance, PAT_LEN(lance))
	&& runner_has(0x6D3B, lance_dict, PAT_LEN(lance_dict)))
    {
	runner.pack = PACK_FIRELANCE;
	runner.wraps = 1;
	runner.dict = zword(0x6D3B + PAT_LEN(lance_dict));
    }
    runner.sys_sites = NULL;
    for (i = 0; i < sizeof sites / sizeof *sites; i++)
	if (zmem(sites[i][0]) == 0x21 && zword(sites[i][0] + 1) == sysbase)
	    runner.sys_sites = sites[i];
}

/* Whether the runner has the extra PAUSE functions (selected by flag 28), 1,
 * or the later CPC runner's, 2, or neither, 0. Later Spectrum runners do,
 * with a dispatch that starts LD A,(5B1C); CP n (Earthshock, The Big Sleaze).
 * Plain runners, Brian the Bold's among them, never read flag 28 and only
 * pause, so a game there can keep its own marker in flag 28. The C64 runner's
 * PAUSE is a delay loop and nothing else (I'm Innocent's self-playing ending
 * keeps its step in flag 28), and so is the CPC's: HALT six times, DEC A, JR
 * NZ (0x138D, action 17 of the table at 0x1580 in The Lost Phirious; the same
 * bytes are in every CPC Quill file of the corpus). Lost Phirious 2's GET
 * ROBOT sets flag 28 to 1 before a PAUSE, and FIX ROBOT then needs it still
 * 1. The later CPC runner's PAUSE 255 and 254 are RAMsave and RAMload instead
 * (runner.cpc.ram_pause). */
static char find_pause_functions(void)
{
    static const short patch[] = { 0x3A, 0x1C, 0x5B, 0xFE };  /* LD A,(0x5B1C); CP */

    if (arch == ARCH_CPC)
	return runner.cpc.ram_pause ? 2 : 0;
    if (arch != ARCH_SPECTRUM)
	return 0;
    return (char)code_has(zxmemory, sizeof zxmemory, patch, PAT_LEN(patch));
}

/* How the runner picks its prompt, from system messages 2-5. A later
 * Spectrum or CPC runner draws a number from 1 to 100 (the high byte of
 * the seed's low byte plus one, times 101), then:
 *
 *	LD HL,2 ; CP 30 ; JR C,print ; LD HL,3 ; CP 60 ; JR C,print
 *	LD HL,4 ; CP 90 ; JR C,print ; LD HL,5
 *
 * so 30%, 30%, 30% and 10%. Some later ones test only twice, at 45 and
 * 90, and so never prompt with message 5: their games may use it for
 * something else, as Robin of Sherlock uses it for "It was here that Robin
 * noticed" (PAUSE function 10). Some of those have the third test and
 * LD HL,5 overwritten with NOPs (0x6366 in Robin of Sherlock), others are
 * without them. Sets runner.prompts to how many there are and prompt_below to the
 * numbers tested, or leaves prompts 0 if the code is not there (the early
 * runners, the C64's). */
static void find_prompts(void)
{
    static const short pick[] = {
	0x21, 0x02, 0x00, 0xFE, ANY, 0x38, ANY,		/* LD HL,2; CP; JR C */
	0x21, 0x03, 0x00, 0xFE, ANY, 0x38, ANY,		/* LD HL,3; CP; JR C */
	0x21, 0x04, 0x00 };				/* LD HL,4 */
    static const short fourth[] = {
	0xFE, ANY, 0x38, ANY, 0x21, 0x05, 0x00 };	/* CP; JR C; LD HL,5 */
    long a;

    if (arch != ARCH_SPECTRUM && arch != ARCH_CPC)
	return;
    a = code_find(zxmemory, sizeof zxmemory, 0, pick, PAT_LEN(pick));
    if (a < 0)
	return;
    runner.prompt_below[0] = zxmemory[a + 4];
    runner.prompt_below[1] = zxmemory[a + 11];
    runner.prompts = 3;
    if (code_at(zxmemory, sizeof zxmemory, (size_t)a + PAT_LEN(pick),
		fourth, PAT_LEN(fourth)))
    {
	runner.prompt_below[2] = zxmemory[a + PAT_LEN(pick) + 1];
	runner.prompts = 4;
    }
}

/* Whether buf holds a parser that keeps the second and third words after
 * the verb in flags 25 and 26, as the runners of The Big Sleaze and Wolfman
 * do on all three machines. It starts by setting the noun and both flags to
 * 255: LD A,FF; LD (flags+34),A; LD (flags+25),A; LD (flags+26),A on the
 * Spectrum (0x6382 in The Big Sleaze, flags at 0x5B00) and the CPC (flags at
 * 0xA6AE), LDA #FF and three STAs on the C64 (flags at 0xCAB0). Then the
 * same word scanner as the noun's fills them in turn, skipping words that
 * are not in the vocabulary, and stops at the end of the line. */
static int has_extra_nouns(const uchar *buf, size_t len)
{
    static const short z80[] = {	/* LD A,0xFF; LD (nn),A three times */
	0x3E, 0xFF, 0x32, ANY, ANY, 0x32, ANY, ANY, 0x32, ANY, ANY };
    static const short m6502[] = {	/* LDA #0xFF; STA nn three times */
	0xA9, 0xFF, 0x8D, ANY, ANY, 0x8D, ANY, ANY, 0x8D, ANY, ANY };
    size_t i;

    for (i = 0; i + PAT_LEN(z80) <= len; i++)
    {
	ushort a = (ushort)le16(buf + i + 3);	/* the noun */

	if ((long)le16(buf + i + 6) != (long)a - 9
	    || (long)le16(buf + i + 9) != (long)a - 8)
	    continue;
	if (code_at(buf, len, i, z80, PAT_LEN(z80))
	    || code_at(buf, len, i, m6502, PAT_LEN(m6502)))
	    return 1;
    }
    return 0;
}

/* Whether buf holds a CPC runner that starts with the inks of pens 0-3 from
 * 0x1BCC-0x1BCF, just below the database, and the border from 0x1BD0:
 * LD BC,(0x1BCC); LD B,C; XOR A; CALL &BC32 (SCR SET INK), and so on for
 * pens 1-3 (Sub Sunk's, at 0x1754). Every CPC runner on the tapes and disks
 * does; a few tapes don't hold the runner. */
static int has_runner_inks(const uchar *buf, size_t len)
{
    static const short inks[] = { 0xED, 0x4B, 0xCC, 0x1B };

    return code_has(buf, len, inks, PAT_LEN(inks));
}

/* Whether the CPC runner in buf has the later PAUSE, which looks at its
 * operand before the delay: CP FE; JP Z,ramload; JP NC,ramsave; then HALT
 * six times, DEC A, JR NZ (0x1423 in The Very Big Cave Adventure, whose
 * ramsave at 0x155C copies the 0x226 bytes of flags and objects from 0xA6AE
 * to 0xA93A, and ramload back, both then going on to DESC). St. Brides',
 * Delta 4's and Piranha's games of 1986-87 have it; the earlier runner's
 * PAUSE is the delay alone. */
static int has_ram_pause(const uchar *buf, size_t len)
{
    static const short pause[] = {
	0xFE, 0xFE, 0xCA, ANY, ANY, 0xD2, ANY, ANY,
	0x76, 0x76, 0x76, 0x76, 0x76, 0x76, 0x3D, 0x20, 0xF7 };

    return code_has(buf, len, pause, PAT_LEN(pause));
}

/* What the CPC runner in buf, below the database, does with colours and
 * with PAUSE. */
static void runner_cpc(const uchar *buf, size_t len)
{
    runner.cpc.ink_pen = (char)cpc_has_ink_pen(buf, len);
    runner.cpc.inks = (char)has_runner_inks(buf, len);
    runner.cpc.ram_pause = (char)has_ram_pause(buf, len);
}

/* Everything the runner says about itself, from its code, for the
 * database whose header is at db. Called once per load, after
 * parse_header(), which has set sysbase as the header (or for an early
 * game, the place after the UDGs) gives it. */
void runner_detect(ushort db)
{
    ushort base;

    memset(&runner, 0, sizeof runner);
    if (arch == ARCH_CPC)
	runner_cpc(zxmemory, CPC_DB);
    if (dbver == DB_EARLY && arch == ARCH_SPECTRUM)
    {
	if ((base = early_runner_sysbase(db)) != 0)
	    sysbase = base;
	early_runner_clock(db);
	early_text_detect();
    }
    runner.pause_functions = find_pause_functions();
    runner.extra_nouns = (char)has_extra_nouns(zxmemory, sizeof zxmemory);
    find_prompts();
}
