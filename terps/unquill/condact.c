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

/* condact.c: the conditions and actions of the process and response
 * tables: an entry's conditions (condtrue, cond_end) and its actions
 * (runact), and the names and operand counts that the dump and the loaders
 * ask for (act_name, cond_name, act_operands). */

#include <ctype.h>

#include "unquill.h"
#include "colours.h"
#include "condact.h"
#include "font.h"
#include "input.h"
#include "output.h"
#include "play.h"
#include "probe.h"
#include "randomness.h"
#include "runner.h"
#include "savefile.h"
#include "screen.h"
#include "text.h"
#include "wedge.h"

/* Early Spectrum games (dbver 0) have no CLS, DROPALL, AUTOx, PAPER, INK,
 * BORDER or PLACE, and PAUSE comes straight after SCORE. */
static const uchar act_map_early[] = {
    ACT_INVEN, ACT_DESC, ACT_QUIT, ACT_END, ACT_DONE, ACT_OK, ACT_ANYKEY,
    ACT_SAVE, ACT_LOAD, ACT_TURNS, ACT_SCORE, ACT_PAUSE,
    ACT_GOTO, ACT_MESSAGE, ACT_REMOVE, ACT_GET, ACT_DROP, ACT_WEAR,
    ACT_DESTROY, ACT_CREATE, ACT_SWAP, ACT_SET, ACT_CLEAR, ACT_PLUS,
    ACT_MINUS, ACT_LET, ACT_BEEP
};

/* The action a database byte stands for, or ACT_COUNT if none. */
static int act_opcode(uchar code)
{
    if (dbver == DB_EARLY)
	return code < sizeof act_map_early ? act_map_early[code] : ACT_COUNT;
    if (dbver < DB_LATER)		/* ACT_C64() the other way round */
	return code < ACT_AUTOG ? code
	     : code + 4 < ACT_COUNT ? code + 4 : ACT_COUNT;
    return code < ACT_COUNT ? code : ACT_COUNT;
}

/* The name of the action a database byte stands for, or NULL (dump.c). */
const char *act_name(uchar code)
{
    static const char *const names[ACT_COUNT] = {
	"INVEN", "DESC", "QUIT", "END", "DONE", "OK", "ANYKEY",
	"SAVE", "LOAD", "TURNS", "SCORE", "CLS", "DROPALL",
	"AUTOG", "AUTOD", "AUTOW", "AUTOR", "PAUSE", "PAPER",
	"INK", "BORDER", "GOTO", "MESSAGE", "REMOVE", "GET",
	"DROP", "WEAR", "DESTROY", "CREATE", "SWAP", "PLACE",
	"SET", "CLEAR", "PLUS", "MINUS", "LET", "BEEP"
    };
    int act = act_opcode(code);

    return act < ACT_COUNT ? names[act] : NULL;
}

/* How many operands the database's action byte takes, as dbver numbers
 * the actions and the machine's INK takes them, or -1 if it is no action. */
int act_operands(uchar code)
{
    return act_operands_of(act_opcode(code),
			   arch == ARCH_CPC && !runner.cpc.ink_pen);
}

/* The name of a condition byte, or NULL (dump.c). */
const char *cond_name(uchar code)
{
    static const char *const names[COND_COUNT] = {
	"AT", "NOTAT", "ATGT", "ATLT", "PRESENT", "ABSENT", "WORN",
	"NOTWORN", "CARRIED", "NOTCARR", "CHANCE", "ZERO", "NOTZERO",
	"EQ", "GT", "LT"
    };

    return code < COND_COUNT ? names[code] : NULL;
}

/* The system messages that the actions print, which later games number
 * from 23 rather than 20 and from 21 rather than 19. */
enum {
    SM_NOT_WORN,		/* REMOVE something not worn */
    SM_HANDS_FULL,		/* REMOVE, or DROP of a worn object, no hand free */
    SM_ALREADY_HAVE,	/* GET something carried */
    SM_NOT_HERE,		/* GET something not here */
    SM_DONT_HAVE,		/* DROP or WEAR something not carried */
    SM_ALREADY_WORN,	/* GET something worn */
    SM_SCORE,		/* SCORE: "You have scored " */
    SM_CANT_CARRY,		/* GET with too much carried */
    SM_COUNT
};

static const uchar sm_early[SM_COUNT] = { 20, 21, 22, 23, 25, 26, 19, 24 };
static const uchar sm_later[SM_COUNT] = { 23, 24, 25, 26, 28, 29, 21, 27 };

static void sysmess_id(int id)
{
    sysmess(dbver > DB_EARLY ? sm_later[id] : sm_early[id]);
}

/* GET, DROP, WEAR and REMOVE, and their AUTOx forms. NO_OBJECT is what
 * autobj() gives when the noun is no object. Each returns what runact()
 * should: RUN_ON if it worked and the entry goes on, RUN_DONE if not. */
#define NO_OBJECT 0xFF
#define WEARABLE 200	/* AUTOW and AUTOR: the nouns from here up can be
			 * worn, as Quill numbers them */

/* Put object obj at `where`, a location or one of the LOC_ positions,
 * counting it off flag 1 if it was carried. DROP, DESTROY, CREATE and
 * PLACE all do this, in the Spectrum and C64 runners alike; a worn object
 * was never counted, so it stays off the count. */
static void move_object(uchar obj, uchar where)
{
    if (objpos[obj] == LOC_CARRIED)
	NUMCAR--;
    objpos[obj] = where;
}

static enum run_result do_get(uchar obj)
{
    enum run_result done = RUN_DONE;

    if (obj == NO_OBJECT)			sysmess(SYS_CANT);
    else if (objpos[obj] == LOC_CARRIED)	sysmess_id(SM_ALREADY_HAVE);
    else if (objpos[obj] == LOC_WORN)	sysmess_id(SM_ALREADY_WORN);
    else if (objpos[obj] != CURLOC)		sysmess_id(SM_NOT_HERE);
    else if (maxcar1 == NUMCAR)		sysmess_id(SM_CANT_CARRY);
    else
    {
	objpos[obj] = LOC_CARRIED;
	NUMCAR++;
	done = RUN_ON;
    }
    opch32('\n');
    return done;
}

/* A worn object is dropped as if taken off first: it needs a free hand,
 * and it was never counted in flag 1, so the count stays. That is what
 * the Spectrum runner (Alter Earth, 0x666D) and the C64 runner (Ship of
 * Doom, $963B) both do. Taking one off the count would wrap it below
 * zero, and Alter Earth would then find the player too heavy to fly. */
static enum run_result do_drop(uchar obj)
{
    enum run_result done = RUN_DONE;

    if (obj == NO_OBJECT)			sysmess(SYS_CANT);
    else if (!is_carried_or_worn(obj))	sysmess_id(SM_DONT_HAVE);
    else if (objpos[obj] == LOC_WORN && NUMCAR >= maxcar1)
					sysmess_id(SM_HANDS_FULL);
    else
    {
	move_object(obj, CURLOC);
	done = RUN_ON;
    }
    opch32('\n');
    return done;
}

/* WEAR and REMOVE in a database always name an object, but AUTOW and
 * AUTOR may not find one: that is answered as AUTOG and AUTOD answer it,
 * before objpos[] is read. */
static enum run_result do_wear(uchar obj)
{
    enum run_result done = RUN_DONE;

    if (obj == NO_OBJECT)			sysmess(SYS_CANT);
    else if (objpos[obj] != LOC_CARRIED)	sysmess_id(SM_DONT_HAVE);
    else
    {
	objpos[obj] = LOC_WORN;
	NUMCAR--;
	done = RUN_ON;
    }
    opch32('\n');
    return done;
}

static enum run_result do_remove(uchar obj)
{
    enum run_result done = RUN_DONE;

    if (obj == NO_OBJECT)			sysmess(SYS_CANT);
    else if (objpos[obj] != LOC_WORN)	sysmess_id(SM_NOT_WORN);
    else if (maxcar1 == NUMCAR)		sysmess_id(SM_HANDS_FULL);
    else
    {
	objpos[obj] = LOC_CARRIED;
	NUMCAR++;
	done = RUN_ON;
    }
    opch32('\n');
    return done;
}

/* AUTOW and AUTOR: WEAR or REMOVE (`act`) the object the noun names. A
 * noun below WEARABLE is not one that can be worn, and is answered with
 * SYS_CANT alone, without the line feed act() ends with. */
static enum run_result do_auto_worn(uchar noun,
				    enum run_result (*act)(uchar obj))
{
    if (noun < WEARABLE)
    {
	sysmess(SYS_CANT);
	return RUN_DONE;
    }
    return act(autobj(noun));
}

/* RAMSAVE keeps the state in memory, and RAMLOAD puts it back if there is
 * one, saying whether there was. */
static void ram_save(void)
{
    ramsaved = 1;
    pack_state(ramsave);
}

static int ram_load(void)
{
    if (!ramsaved)
	return 0;
    unpack_state(ramsave);
    return 1;
}

/* The functions that a runner with pause_functions == 1 gives PAUSE n when
 * flag 28 (PAUSE_FN) is below PAUSE_FN_COUNT. Clears flag 28, and returns
 * 0 if n is a plain pause after all (function 0). From PAUSE_FN_COUNT up
 * (23 and 24 among them) PAUSE is a pause, and flag 28 is left alone. */
#define PAUSE_FN_COUNT 0x17

static int pause_function(uchar n, enum run_result *cdone)
{
    int done = 1;

    switch (PAUSE_FN)
    {
    /* Those that cannot be shown on a text terminal, or do nothing */
    case 1: case 2: case 3: case 5: case 6:	/* sound effects */
    case 16: case 17: case 18:	/* set the keyboard click */
    case 4:			/* make the screen flicker */
    case 19:			/* graphics on or off */
    case 20:			/* nothing */
	break;
    case 7:			/* select font 1 */
    case 8:			/* select font 2 */
	select_font(PAUSE_FN);
	break;
    case 9:			/* clear the screen impressively */
	clrscr();
	break;
    case 10:			/* set the "you can also see" message */
	if (n < nsys) alsosee = n;
	break;
    case 11:			/* set maxcar1 */
	maxcar1 = n;
	break;
    case 12:			/* restart the game: initgame() starts it */
	*cdone = RUN_END;
	estop = 1;		/* emergency stop */
	break;
    case 13:			/* reboot the Spectrum */
	screen_flush();
	glk_put_string("\n\nGame terminated.\n");
	quit_game();
    case 14:			/* more objects can be carried */
	maxcar1 = 255 - n >= maxcar1 ? maxcar1 + n : 255;
	break;
    case 15:			/* fewer objects can be carried */
	maxcar1 = maxcar1 < n ? 0 : maxcar1 - n;
	break;
    case 21:			/* RAMsave, or with 50 RAMload */
	if (n == 50)
	    ram_load();
	else
	    ram_save();
	break;
    case 22:			/* the identity byte of a save file */
	fileid = n;
	break;
    default:			/* 0: a pause as any other */
	done = 0;
	break;
    }
    PAUSE_FN = 0;
    return done;
}

/* INVEN: what is carried, then what is worn, object by object. The
 * original runners leave INVEN through the exit of DONE (Spectrum 0x6600
 * later and 0x6571 early, CPC 0x1260, C64 0x93E3), so what follows it in
 * the entry is not run: it returns RUN_DONE. */
static enum run_result do_inven(void)
{
    int n, listed = 0;

    if (wedge_inventory())	/* Time Thief's, in a list */
	return RUN_DONE;
    opch32('\n');
    sysmess(SYS_CARRYING);
    opch32('\n');
    for (n = 0; n < nobj; n++)
    {
	if (objpos[n] == LOC_CARRIED)
	{
	    oneitem(objtab, (uchar)n);
	    opch32('\n');
	    listed++;
	}
	if (objpos[n] == LOC_WORN)
	{
	    oneitem(objtab, (uchar)n);
	    sysmess(SYS_WORN);
	    opch32('\n');
	    listed++;
	}
    }
    if (listed == 0)
	sysmess(SYS_NOTHING);
    opch32('\n');
    return RUN_DONE;
}

/* TURNS: the turn count, flags 31 and 32, between its system messages,
 * with "s" unless it is 1. Bajke's runner shows its clock in
 * the status line instead, at AT 0,1, and the countdown runner has a
 * sentence of its own. */
static void do_turns(void)
{
    if (runner.clock == ZX_CLOCK_BAJKE)
    {
	status_bar(clock_status, 1);
	return;
    }
    if (runner.clock == ZX_CLOCK_COUNTDOWN && runner.sys_sites)
    {
	clock_turns();
	return;
    }
    sysmess(SYS_TURNS);
    dec32(turns());
    /* Separate the count from the " turn(s)" message, which keeps its
     * own leading space (oneitem()) but in some games has none.
     * Duplicate spaces are collapsed, so this is harmless when the
     * message has its own. */
    opch32(' ');
    sysmess(SYS_TURN);
    if (turns() != 1)
    {
	if (dbver > DB_EARLY)
	    sysmess(SYS_TURN_S);
	else
	    opch32('s');
    }
    if (dbver > DB_EARLY)
	sysmess(SYS_TURN_END);
    else
	opch32('.');
    opch32('\n');
}

/* SCORE: the score, flag 30, between its two system messages. The
 * countdown runner's (0x662F in Eurorun) saves the screen to tape instead,
 * as "KONTRABANT", for the player to send in: nothing here. Its TURNS says
 * the score. */
static void do_score(void)
{
    if (runner.clock == ZX_CLOCK_COUNTDOWN && runner.sys_sites)
	return;
    sysmess_id(SM_SCORE);
    dec32(SCORE);
    /* A separator before " point(s)", as in do_turns(), unless the
     * message goes on with the number: Time Thief's score is ten times
     * flag 30, its message "0/2370." */
    if (dbver == DB_EARLY
	|| !isdigit((uchar)~zmem(zword(sysbase + 2 * SYS_SCORE_END))))
	opch32(' ');
    if (dbver > DB_EARLY)
	sysmess(SYS_SCORE_END);
    else
	opch32('.');
    opch32('\n');
}

/* DROPALL (note: not a true DROP ALL) */
static void do_dropall(void)
{
    uchar n;

    for (n=0;n<nobj;n++)
	if (is_carried_or_worn(n))
	    objpos[n]=CURLOC;
    NUMCAR=0;
    opch32('\n');
}

static void do_swap(uchar a, uchar b)
{
    uchar loc = objpos[a];

    objpos[a] = objpos[b];
    objpos[b] = loc;
}

/* PAUSE n, in fiftieths of a second, or one of the later runners' extra
 * functions, which may say in *cdone what the play loop does next. */
static void act_pause(uchar n, enum run_result *cdone)
{
    if (runner.pause_functions == 2 && n >= 254)
    {
	/* The later CPC runner's PAUSE 255 is RAMsave, 254 RAMload;
	 * both then describe the room, and 254 with nothing saved is
	 * no action at all. */
	if (n == 255)
	    ram_save();
	else if (!ram_load())
	    return;
	if (!wedge_note())
	    *cdone = RUN_DESC;
	return;
    }
    if (runner.pause_functions == 1 && dbver > DB_EARLY
	&& PAUSE_FN < PAUSE_FN_COUNT && pause_function(n, cdone))
	return;
    if (n>0) n--;
    n=n/50;
    n++;
    do_pause((glui32)n * 1000);
}

/* INK and PAPER only do anything on a CPC. There most runners' INK takes a
 * pen and a colour (SCR SET INK, Sub Sunk's 0x139D) and their PAPER is
 * skipped; but some have an INK of one operand, pen 1's colour, and PAPER
 * sets pen 0's (Wolfman's 0x13FB). */
static int cpc_ink_takes_pen(void)
{
    return arch == ARCH_CPC && !runner.cpc.ink_pen;
}

static void act_ink(const uchar op[2])
{
    if (cpc_ink_takes_pen())
	cpc_set_ink(op[0], op[1]);
    else if (arch == ARCH_CPC)
	cpc_set_ink(1, op[0]);
}

static void act_paper(uchar colour)
{
    if (arch == ARCH_CPC && !cpc_ink_takes_pen())
	cpc_set_ink(0, colour);
}

/* PLUS stops at 255 and MINUS at 0, as in the runner (Alter Earth, 0x66CB
 * and 0x66D4). April 7th takes 1 from flags 15 and 9 every turn; wrapping,
 * they would flood level 4 at once and blow up the generator. Castle Thade
 * Revisited's score would wrap past 255. */
static void flag_add(uchar flag, uchar n)
{
    flags[flag] = flags[flag] + n > 255 ? 255 : (uchar)(flags[flag] + n);
}

static void flag_sub(uchar flag, uchar n)
{
    flags[flag] = flags[flag] < n ? 0 : (uchar)(flags[flag] - n);
}

/* Conditions have been met; execute the actions. Each action's operands
 * (act_operands_of) are read into op[] before it runs, and ccond is left
 * on the last of them. */
enum run_result runact(ushort ccond,uchar noun)
{
    enum run_result cdone = RUN_ON;
    uchar op[2] = { 0, 0 };
    int act, nops, k;

    while (zmem(ccond) != 0xFF && cdone == RUN_ON)
    {
	act = act_opcode(zmem(ccond));
	nops = act_operands_of(act, cpc_ink_takes_pen());
	for (k = 0; k < nops; k++)
	    op[k] = zmem(++ccond);
	switch(act)
	{
	case ACT_INVEN:
	    cdone = do_inven();
	    break;
	case ACT_DESC:
	    if (!wedge_note())	/* Time Thief's: a text, and go on */
		cdone = RUN_DESC;
	    break;
	case ACT_QUIT:
	    sysmess(SYS_QUIT_SURE);
	    if (yesno()=='N') cdone = RUN_DONE;
	    break;
	case ACT_END:
	    cdone = RUN_END;
	    break;
	case ACT_DONE:
	    cdone = RUN_DONE;
	    break;
	case ACT_OK:
	    cdone = RUN_DONE;
	    sysmess(SYS_OK);
	    opch32('\n');
	    break;
	case ACT_ANYKEY:
	    if (sysmess_has_letters(SYS_ANYKEY))
		sysmess(SYS_ANYKEY);
	    getch();
	    opch32('\n');
	    break;
	case ACT_SAVE:
	    cdone = savegame() ? RUN_END : RUN_DESC;
	    clock_after_tape(1500);
	    break;
	case ACT_LOAD:
	    loadgame();
	    clock_after_tape(170);
	    cdone = RUN_DESC;
	    break;
	case ACT_TURNS:
	    do_turns();
	    break;
	case ACT_SCORE:
	    do_score();
	    break;
	case ACT_CLS:
	    clrscr();
	    break;
	case ACT_DROPALL:
	    do_dropall();
	    break;
	case ACT_AUTOG:
	    cdone = do_get(autobj(noun));
	    break;
	case ACT_AUTOD:
	    cdone = do_drop(autobj(noun));
	    break;
	case ACT_AUTOW:
	    cdone = do_auto_worn(noun, do_wear);
	    break;
	case ACT_AUTOR:
	    cdone = do_auto_worn(noun, do_remove);
	    break;
	case ACT_PAUSE:
	    act_pause(op[0], &cdone);
	    break;
	case ACT_INK:
	    act_ink(op);
	    break;
	case ACT_PAPER:
	    act_paper(op[0]);
	    break;
	case ACT_BORDER: 	/* Ignore its colour. */
	    break;
	case ACT_GOTO:
	    CURLOC=op[0];
	    break;
	case ACT_MESSAGE:
	    if (wedge_note())
		break;
	    message(op[0]);
	    opch32('\n');
	    break;
	case ACT_REMOVE:
	    cdone = do_remove(op[0]);
	    break;
	case ACT_GET:
	    cdone = do_get(op[0]);
	    break;
	case ACT_DROP:
	    cdone = do_drop(op[0]);
	    break;
	case ACT_WEAR:
	    cdone = do_wear(op[0]);
	    break;
	case ACT_DESTROY:
	    move_object(op[0], LOC_DESTROYED);
	    break;
	case ACT_CREATE:
	    move_object(op[0], CURLOC);
	    break;
	case ACT_SWAP:
	    do_swap(op[0], op[1]);
	    break;
	case ACT_PLACE:
	    move_object(op[0], op[1]);
	    break;
	case ACT_SET:
	    flags[op[0]]=0xFF;
	    break;
	case ACT_CLEAR:
	    flags[op[0]]=0;
	    break;
	case ACT_PLUS:
	    flag_add(op[0], op[1]);
	    break;
	case ACT_MINUS:
	    flag_sub(op[0], op[1]);
	    break;
	case ACT_LET:
	    flags[op[0]]=op[1];
	    break;
	case ACT_BEEP:		/* duration in centiseconds, then pitch */
	    beep(op[1], op[0]);
	    break;
	default:
	    note("Invalid action %d\n", zmem(ccond));
	}
	++ccond;
    }
    return(cdone);
}

/* Where an entry's actions start: just past the 0xFF that ends its
 * conditions. The conditions are walked one by one with their operands
 * (two for EQ, GT and LT, one for the rest), as the runner does, since an
 * operand can itself be 255 (The Sea Phantom's EQ 28 255). */
ushort cond_end(ushort ccond)
{
    uchar cond;
    int ops;

    while ((cond = zmem(ccond)) != 0xFF)
    {
	if ((ops = cond_operands(cond)) < 0)
	{			/* no condition: fall back on the end marker */
	    while (zmem(ccond) != 0xFF)
		ccond++;
	    break;
	}
	ccond += 1 + ops;
    }
    return (ushort)(ccond + 1);
}

/* Whether an entry's conditions all hold. Each condition's operands
 * (cond_operands) are read into op[] before it is tested. */
uchar condtrue(ushort ccond)
{
    uchar cond, ctrue = 1;
    uchar op[2] = { 0, 0 };
    int nops, k;

    while ((cond = zmem(ccond)) != 0xFF && ctrue)
    {
	nops = cond_operands(cond);
	for (k = 0; k < nops; k++)
	    op[k] = zmem(++ccond);
	switch (cond)
	{
	case COND_AT:       ctrue = op[0] == CURLOC; break;
	case COND_NOTAT:    ctrue = op[0] != CURLOC; break;
	case COND_ATGT:     ctrue = op[0] < CURLOC; break;
	case COND_ATLT:     ctrue = op[0] > CURLOC; break;
	case COND_PRESENT:  ctrue = present(op[0]); break;
	case COND_ABSENT:   ctrue = !present(op[0]); break;
	case COND_WORN:     ctrue = objpos[op[0]] == LOC_WORN; break;
	case COND_NOTWORN:  ctrue = objpos[op[0]] != LOC_WORN; break;
	case COND_CARRIED:  ctrue = objpos[op[0]] == LOC_CARRIED; break;
	case COND_NOTCARR:  ctrue = objpos[op[0]] != LOC_CARRIED; break;
	case COND_CHANCE:   ctrue = erkyrath_random() % 100 < op[0]; break;
	case COND_ZERO:     ctrue = flags[op[0]] == 0; break;
	case COND_NOTZERO:  ctrue = flags[op[0]] != 0; break;
	case COND_EQ:       ctrue = flags[op[0]] == op[1]; break;
	case COND_GT:       ctrue = flags[op[0]] > op[1]; break;
	case COND_LT:       ctrue = flags[op[0]] < op[1]; break;
	default:
	    note("Unknown condition %d in table\n", cond);
	    ctrue = 0;
	}
	++ccond;
    }
    return ctrue;
}
