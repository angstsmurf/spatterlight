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

#include <ctype.h>
#include "unquill.h"
#include "display.h"

/* Bajke's runner (0x642F) prints a status line in TURNS: its colours and
 * an AT 0,1 (message 16), the date from the clock, message 17 (".6 u ",
 * the 19th of June at), "hours:minutes", and messages 18-20 with the turns
 * and flag 30 between: "19.6 u 12:01,naredba 5; 0%." */
static void clock_status(void)
{
    sysmess(16);
    dec32(flags[29]);
    sysmess(17);
    dec32(flags[28]);
    opch32(':');
    if (flags[27] < 10) opch32('0');
    dec32(flags[27]);
    sysmess(18);
    dec32(TURNLO+(256*TURNHI));
    sysmess(19);
    dec32(flags[30]);
    sysmess(20);
}

/* The actions, numbered as in later Spectrum and CPC games. Early Spectrum
 * games and C64 games number them differently; act_opcode() translates. */
enum {
	ACT_INVEN, ACT_DESC, ACT_QUIT, ACT_END, ACT_DONE, ACT_OK, ACT_ANYKEY,
	ACT_SAVE, ACT_LOAD, ACT_TURNS, ACT_SCORE, ACT_CLS, ACT_DROPALL,
	ACT_AUTOG, ACT_AUTOD, ACT_AUTOW, ACT_AUTOR, ACT_PAUSE, ACT_PAPER,
	ACT_INK, ACT_BORDER, ACT_GOTO, ACT_MESSAGE, ACT_REMOVE, ACT_GET,
	ACT_DROP, ACT_WEAR, ACT_DESTROY, ACT_CREATE, ACT_SWAP, ACT_PLACE,
	ACT_SET, ACT_CLEAR, ACT_PLUS, ACT_MINUS, ACT_LET, ACT_BEEP,
    ACT_COUNT
};

/* Early Spectrum games (dbver 0) have no CLS, DROPALL, AUTOx, PAPER, INK,
 * BORDER or PLACE, and PAUSE comes straight after SCORE. */
static const uchar act_map_early[] = {
    ACT_INVEN, ACT_DESC, ACT_QUIT, ACT_END, ACT_DONE, ACT_OK, ACT_ANYKEY,
    ACT_SAVE, ACT_LOAD, ACT_TURNS, ACT_SCORE, ACT_PAUSE,
    ACT_GOTO, ACT_MESSAGE, ACT_REMOVE, ACT_GET, ACT_DROP, ACT_WEAR,
    ACT_DESTROY, ACT_CREATE, ACT_SWAP, ACT_SET, ACT_CLEAR, ACT_PLUS,
    ACT_MINUS, ACT_LET, ACT_BEEP
};

/* C64 games have no AUTOx: PAUSE comes straight after DROPALL. */
static const uchar act_map_c64[] = {
    ACT_INVEN, ACT_DESC, ACT_QUIT, ACT_END, ACT_DONE, ACT_OK, ACT_ANYKEY,
    ACT_SAVE, ACT_LOAD, ACT_TURNS, ACT_SCORE, ACT_CLS, ACT_DROPALL,
    ACT_PAUSE, ACT_PAPER, ACT_INK, ACT_BORDER, ACT_GOTO, ACT_MESSAGE,
    ACT_REMOVE, ACT_GET, ACT_DROP, ACT_WEAR, ACT_DESTROY, ACT_CREATE,
    ACT_SWAP, ACT_PLACE, ACT_SET, ACT_CLEAR, ACT_PLUS, ACT_MINUS, ACT_LET,
    ACT_BEEP
};

/* The action a database byte stands for, or ACT_COUNT if none. */
static int act_opcode(uchar code)
{
    if (dbver == 0)
	return code < sizeof act_map_early ? act_map_early[code] : ACT_COUNT;
    if (dbver < 10)
	return code < sizeof act_map_c64 ? act_map_c64[code] : ACT_COUNT;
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

/* How many operands a Spectrum database's action byte takes, as dbver
 * numbers the actions, or -1 if it is no action. */
int act_operands(uchar code)
{
    int act = act_opcode(code);

    if (act >= ACT_COUNT)
	return -1;
    if (act < ACT_PAUSE)
	return 0;
    switch (act)
    {
    case ACT_SWAP: case ACT_PLACE: case ACT_PLUS: case ACT_MINUS:
    case ACT_LET: case ACT_BEEP:
	return 2;
    case ACT_INK:	/* the pen and the colour, as ACT_INK takes them */
	return arch == ARCH_CPC && !runner.cpc.ink_pen ? 2 : 1;
    default:
	return 1;
    }
}

/* The system messages that the actions print, which later games number
 * from 23 rather than 20 and from 21 rather than 19. */
enum {
    SM_NOT_WORN,		/* REMOVE something not worn */
    SM_HANDS_FULL,		/* REMOVE, or DROP of a worn object, likewise */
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
    sysmess(dbver ? sm_later[id] : sm_early[id]);
}

/* GET, DROP, WEAR and REMOVE, and their AUTOx forms. NO_OBJECT is what
 * autobj() gives when the noun is no object. Each returns what runact()
 * should: 0 if it worked and the entry goes on, 1 (DONE) if not. */
#define NO_OBJECT 0xFF

static uchar do_get(uchar obj)
{
    uchar done = 1;

    if (obj == NO_OBJECT)			sysmess(8);
    else if (objpos[obj] == LOC_CARRIED)	sysmess_id(SM_ALREADY_HAVE);
    else if (objpos[obj] == LOC_WORN)	sysmess_id(SM_ALREADY_WORN);
    else if (objpos[obj] != CURLOC)		sysmess_id(SM_NOT_HERE);
    else if (maxcar1 == NUMCAR)		sysmess_id(SM_CANT_CARRY);
    else
    {
	objpos[obj] = LOC_CARRIED;
	NUMCAR++;
	done = 0;
    }
    opch32('\n');
    return done;
}

/* A worn object is dropped as if taken off first: it needs a free hand,
 * and it was never counted in flag 1, so the count stays. That is what
 * the Spectrum runner (Alter Earth, 0x666D) and the C64 runner (Ship of
 * Doom, $963B) both do. Taking one off from the count let it wrap below
 * zero, and Alter Earth then found the player too heavy to fly. */
static uchar do_drop(uchar obj)
{
    uchar done = 1;

    if (obj == NO_OBJECT)			sysmess(8);
    else if (!is_carried_or_worn(obj))	sysmess_id(SM_DONT_HAVE);
    else if (objpos[obj] == LOC_WORN && NUMCAR >= maxcar1)
					sysmess_id(SM_HANDS_FULL);
    else
    {
	if (objpos[obj] == LOC_CARRIED) NUMCAR--;
	objpos[obj] = CURLOC;
	done = 0;
    }
    opch32('\n');
    return done;
}

/* WEAR and REMOVE in a database always name an object, but AUTOW and
 * AUTOR may not find one: that is answered as AUTOG and AUTOD answer it.
 * (It used to read objpos[255], past the end.) */
static uchar do_wear(uchar obj)
{
    uchar done = 1;

    if (obj == NO_OBJECT)			sysmess(8);
    else if (objpos[obj] != LOC_CARRIED)	sysmess_id(SM_DONT_HAVE);
    else
    {
	objpos[obj] = LOC_WORN;
	NUMCAR--;
	done = 0;
    }
    opch32('\n');
    return done;
}

static uchar do_remove(uchar obj)
{
    uchar done = 1;

    if (obj == NO_OBJECT)			sysmess(8);
    else if (objpos[obj] != LOC_WORN)	sysmess_id(SM_NOT_WORN);
    else if (maxcar1 == NUMCAR)		sysmess_id(SM_HANDS_FULL);
    else
    {
	objpos[obj] = LOC_CARRIED;
	NUMCAR++;
	done = 0;
    }
    opch32('\n');
    return done;
}

/* Conditions have been met; execute the actions */
uchar runact(ushort ccond,uchar noun)
{
    uchar cdone=0, cobj, nout,n;
    int act;

    while (zmem(ccond) != 0xFF && !cdone)
    {
	act = act_opcode(zmem(ccond));
	switch(act)
	{
	case ACT_INVEN:
	    if (wedge_inventory())	/* Time Thief's, in a list */
	    {
		cdone=1;
		break;
	    }
	    nout=0;
	    opch32('\n');
	    sysmess(9);
	    opch32('\n');
	    for (n=0;n<nobj;n++)
	    {
		if (objpos[n]==LOC_CARRIED)
		{
		    oneitem(objtab,n);
		    opch32('\n');
		    nout++;
		}
		if (objpos[n]==LOC_WORN)
		{
		    oneitem(objtab,n);
		    sysmess(10);
		    opch32('\n');
		    nout++;
		}
	    }
	    if (nout==0) sysmess(11);
	    opch32('\n');
	    /* The original runners leave INVEN through the exit of DONE
	     * (Spectrum 0x6600 later and 0x6571 early, CPC 0x1260, C64
	     * 0x93E3), so what follows it in the entry is not run */
	    cdone=1;
	    break;
	case ACT_DESC:
	    if (!wedge_note())	/* Time Thief's: a text, and go on */
		cdone=2;
	    break;
	case ACT_QUIT:
	    sysmess(12);
	    if (yesno()=='N') cdone=1;
	    break;
	case ACT_END:
	    cdone=3;
	    break;
	case ACT_DONE:
	    cdone=1;
	    break;
	case ACT_OK:
	    cdone=1;
	    sysmess(15);
	    opch32('\n');
	    break;
	case ACT_ANYKEY:
	    if (sysmess_has_letters(16))
		sysmess(16);
	    getch();
	    opch32('\n');
	    break;
	case ACT_SAVE:
	    cdone = savegame() ? 3 : 2;
	    clock_after_tape(1500);
	    break;
	case ACT_LOAD:
	    loadgame();
	    clock_after_tape(170);
	    cdone=2;
	    break;
	case ACT_TURNS:
	    if (runner.clock == ZX_CLOCK_BAJKE)
	    {
		status_bar(clock_status, 1);	/* at AT 0,1 */
		break;
	    }
	    sysmess(17);
	    dec32(TURNLO+(256*TURNHI));
	    /* Separate the count from the " turn(s)" message, which keeps its
	     * own leading space (oneitem()) but in some games has none.
	     * Duplicate spaces are collapsed, so this is harmless when the
	     * message has its own. */
	    opch32(' ');
	    sysmess(18);
	    if (TURNLO+(256*TURNHI) !=1)
	    {
		if(dbver > 0)
		    sysmess(19);
		else	opch32('s');
	    }
	    if (dbver > 0)
		sysmess(20);
	    else	opch32('.');
	    opch32('\n');
	    break;
	case ACT_SCORE:
	    sysmess_id(SM_SCORE);
	    dec32(flags[30]);
	    /* A separator before " point(s)" - see TURNS above - unless the
	     * message goes on with the number: Time Thief's score is ten
	     * times flag 30, its message "0/2370." */
	    if (dbver == 0 || !isdigit((uchar)~zmem(zword(sysbase + 2 * 22))))
		opch32(' ');
	    if(dbver > 0)
		sysmess(22);
	    else	opch32('.');
	    opch32('\n');
	    break;
	case ACT_CLS:
	    clrscr();
	    break;
	case ACT_DROPALL: /* (note: not a true DROP ALL) */
	    for (cobj=0;cobj<nobj;cobj++)
		if (is_carried_or_worn(cobj))
		    objpos[cobj]=CURLOC;
	    NUMCAR=0;
	    opch32('\n');
	    break;
	case ACT_AUTOG:
	    cdone = do_get(autobj(noun));
	    break;
	case ACT_AUTOD:
	    cdone = do_drop(autobj(noun));
	    break;
	case ACT_AUTOW:
	    if (noun < 200) { sysmess(8); cdone = 1; break; } /* v0.5 */
	    cdone = do_wear(autobj(noun));
	    break;
	case ACT_AUTOR:
	    if (noun < 200) { sysmess(8); cdone = 1; break; } /* v0.5 */
	    cdone = do_remove(autobj(noun));
	    break;
	case ACT_PAUSE: /* and extra functions */
	    n=zmem(++ccond);
	    if (runner.pause_functions == 2 && n >= 254)
	    {
		/* The later CPC runner's PAUSE 255 is RAMsave, 254 RAMload;
		 * both then describe the room, and 254 with nothing saved is
		 * no action at all. */
		if (n == 255)
		{
		    ramsaved = 1;
		    pack_state(ramsave);
		}
		else if (!ramsaved)
		    break;
		else
		    unpack_state(ramsave);
		if (!wedge_note())
		    cdone=2;
		break;
	    }
	    if (runner.pause_functions == 1 && dbver > 0 && flags[28] < 0x17)
	    {
		uchar ybrk=1;
		switch(flags[28])
		{
/* The following subfunctions of PAUSE cannot be implemented on this style
  of text-based terminal, or deliberately are no-ops. */

		case 1: case 2: case 3: case 5: case 6:
				/* Sound effects... */
		case 16: case 17: case 18:
				/* Set the keyboard click */
		case 4: /* Make the screen flicker */
		case 19: /* Graphics on/off */
		case 20: /* No-op */
		    break;

/* Subfunctions which can be implemented */

		case 7: /* Select font 1 */
		case 8: /* Select font 2 */
		    select_font(flags[28]);
		    break;

		case 9:
		    clrscr();  /* Clear screen impressively */
		    break;
		case 10: /* Set the "you can also see" message */
		    if (n<nsys) alsosee=n;
		    break;
		case 11: /* Set maxcar1 */
		    maxcar1=n;
		    break;
		case 12: /* Restart the game */
		    alsosee=1;
		    fileid=255;
		    maxcar1=maxcar;
		    cdone=3;	/* End game */
		    estop=1;	/* Emergency stop */
		    break;
		case 13: /* Reboot the Spectrum */
		    screen_flush();
		    glk_put_string("\n\nGame terminated.\n");
		    glk_exit();
		case 14:  /* Increase number of portable objects */
		    if ((255-n) >= maxcar1) maxcar1+=n;
		    else maxcar1=255;
		    break;
		case 15:  /* Decrease number of portable objects */
		    if (maxcar1<n) maxcar1=0;
		    else maxcar1-=n;
		    break;
		case 21: /* RAMsave & RAMload */
		    if (n==50) /* RAMload */
		    {
			if (ramsaved)
			    unpack_state(ramsave);
		    }
		    else	/* RAMsave */
		    {
			ramsaved = 1;
			pack_state(ramsave);
		    }
		    break;

		case 22: /* Change identity byte in save file */
		    fileid=n;
		    break;

		default: /* Cases 0, 23, 24 */
		    ybrk = 0;
		    break;	 /* Pretend it's a normal pause */
		}
		flags[28]=0;
		if(ybrk) break;
	    }
	    if (n>0) n--;
	    n=n/50;
	    n++;
	    do_pause((glui32)n * 1000);
	    break;
	case ACT_INK:
	    if (arch == ARCH_CPC && !runner.cpc.ink_pen)
	    {
		/* INK pen, colour: SCR SET INK (Sub Sunk's 0x139D) */
		cpc_set_ink(zmem((ushort)(ccond + 1)), zmem((ushort)(ccond + 2)));
		ccond += 2;
		break;
	    }
	    if (arch == ARCH_CPC)
		cpc_set_ink(1, zmem((ushort)(ccond + 1)));	/* pen 1 only */
	    ++ccond;
	    break;
	case ACT_PAPER:
	    /* On a CPC runner whose INK sets pen 1, PAPER sets pen 0's ink
	     * (Wolfman's 0x13FB); the others skip it. */
	    if (arch == ARCH_CPC && runner.cpc.ink_pen)
		cpc_set_ink(0, zmem((ushort)(ccond + 1)));
	    ++ccond;
	    break;
	case ACT_BORDER: 	/* Ignore. */
	    ++ccond;	/* (v0.5 Skip parameter byte!) */
	    break;
	case ACT_GOTO:
	    CURLOC=zmem(++ccond);
	    break;
	case ACT_MESSAGE:
	    if (wedge_note())
	    {
		ccond++;
		break;
	    }
	    message(zmem(++ccond));
	    opch32('\n');
	    break;
	case ACT_REMOVE:
	    cdone = do_remove(zmem(++ccond));
	    break;
	case ACT_GET:
	    cdone = do_get(zmem(++ccond));
	    break;
	case ACT_DROP:
	    cdone = do_drop(zmem(++ccond));
	    break;
	case ACT_WEAR:
	    cdone = do_wear(zmem(++ccond));
	    break;
	case ACT_DESTROY:
	    cobj=zmem(++ccond);
	    if (objpos[cobj]==LOC_CARRIED) NUMCAR--;
	    objpos[cobj]=LOC_DESTROYED;
	    break;
	/* CREATE, like DESTROY and PLACE, counts a carried object off, in
	 * the Spectrum and C64 runners alike. */
	case ACT_CREATE:
	    cobj=zmem(++ccond);
	    if (objpos[cobj]==LOC_CARRIED) NUMCAR--;
	    objpos[cobj]=CURLOC;
	    break;
	case ACT_SWAP:
	    cobj=zmem(++ccond);
	    nout=zmem(++ccond);
	    n=objpos[cobj];
	    objpos[cobj]=objpos[nout];
	    objpos[nout]=n;
	    break;
	case ACT_PLACE:
	    cobj=zmem(++ccond);
	    nout=zmem(++ccond);
	    if (objpos[cobj]==LOC_CARRIED) NUMCAR--;
	    objpos[cobj]=nout;
	    break;
	case ACT_SET:
	    flags[zmem(++ccond)]=0xFF;
	    break;
	case ACT_CLEAR:
	    flags[zmem(++ccond)]=0;
	    break;
	/* PLUS stops at 255 and MINUS at 0, as in the runner (Alter Earth,
	 * 0x66CB and 0x66D4). April 7th takes 1 from flags 15 and 9 every
	 * turn; wrapping, they flooded level 4 at once and blew up the
	 * generator. Castle Thade Revisited's score wrapped past 255. */
	case ACT_PLUS:
	    n=zmem(++ccond);
	    { int v = flags[n] + zmem(++ccond); flags[n] = v > 255 ? 255 : (uchar)v; }
	    break;
	case ACT_MINUS:
	    n=zmem(++ccond);
	    { int v = flags[n] - zmem(++ccond); flags[n] = v < 0 ? 0 : (uchar)v; }
	    break;
	case ACT_LET:
	    n=zmem(++ccond);
	    flags[n]=zmem(++ccond);
	    break;
	case ACT_BEEP:
	{
	    uchar bdur = zmem(++ccond);	/* note duration, in centiseconds */
	    uchar bpitch = zmem(++ccond);	/* note pitch */
#ifdef SPATTERLIGHT
	    /* Play the actual ZX Spectrum tone. The sound system queues each
           * note to start when the previous one ends, so the interpreter
           * does not have to block to preserve a tune's rhythm. */
	    screen_flush();
	    win_beep_spectrum(bpitch, bdur);
#else
	    (void)bpitch;	/* the terminal bell has one pitch */
	    fputc(7, stderr);
	    fflush(stderr);
#endif
#ifndef SPATTERLIGHT
	    /* Hold for the note's real length so a tune keeps its rhythm (and the
           * synthesised tone has time to play). The old code rounded every note
           * up to a whole second, so the 15-note intro tune in Bored of the
           * Rings dragged on for 15s instead of ~2.4s. */
	    do_pause((glui32)bdur * 10);
#endif
	    break;
	}
	default:
	    fprintf(stderr,"Invalid action %d\n",zmem(ccond));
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

    while ((cond = zmem(ccond)) != 0xFF)
    {
	if (cond > 15)		/* no condition: fall back on the end marker */
	{
	    while (zmem(ccond) != 0xFF)
		ccond++;
	    break;
	}
	ccond += (cond >= 13) ? 3 : 2;
    }
    return (ushort)(ccond + 1);
}

uchar condtrue(ushort ccond)
{
    uchar cond,ctrue=1,cobj,n;

    cond=zmem(ccond);  /* Condition byte */

    while ((cond != 0xFF) && ctrue)  /* If ctrue = 0, condition invalid */
    {
	switch(cond)
	{
	case 0:   /* AT */
	    ctrue=(zmem(++ccond)==CURLOC);
	    break;
	case 1:   /* NOTAT */
	    ctrue=(zmem(++ccond)!=CURLOC);
	    break;
	case 2:   /* ATGT */
	    ctrue=(zmem(++ccond) <CURLOC);
	    break;
	case 3:   /* ATLT */
	    ctrue=(zmem(++ccond)> CURLOC);
	    break;
	case 4:   /* PRESENT */
	    cobj=zmem(++ccond);
	    ctrue=present(cobj);
	    break;
	case 5:   /* ABSENT */
	    cobj=zmem(++ccond);
	    ctrue=(!present(cobj));
	    break;
	case 6:   /* WORN */
	    ctrue=(objpos[zmem(++ccond)]==LOC_WORN);
	    break;
	case 7:   /* NOTWORN */
	    ctrue=(objpos[zmem(++ccond)]!=LOC_WORN);
	    break;
	case 8:   /* CARRIED */
	    ctrue=(objpos[zmem(++ccond)]==LOC_CARRIED);
	    break;
	case 9:   /* NOTCARR */
	    ctrue=(objpos[zmem(++ccond)]!=LOC_CARRIED);
	    break;
	case 10:  /* CHANCE */
	    ctrue=((erkyrath_random () % 100) < (zmem(++ccond)));
	    break;
	case 11:  /* ZERO */
	    ctrue=(flags[zmem(++ccond)]==0);
	    break;
	case 12:  /* NOTZERO */
	    ctrue=(flags[zmem(++ccond)]);
	    break;
	case 13:  /* EQ */
	    n=zmem(++ccond);
	    ctrue=(flags[n] == zmem(++ccond));
	    break;
	case 14:  /* GT */
	    n=zmem(++ccond);
	    ctrue=(flags[n] > zmem(++ccond));
	    break;
	case 15:  /* LT */
	    n=zmem(++ccond);
	    ctrue=(flags[n] < zmem(++ccond));
	    break;
	default:
	    fprintf(stderr,"Unknown condition %d in table\n",zmem(ccond));
	    ctrue=0;
	}
	cond=zmem(++ccond);
    }
    return(ctrue);
}


