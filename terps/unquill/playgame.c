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


#include "unquill.h"

static uchar doproc(ushort table, uchar verb, uchar noun);
static uchar matchword(char **wordbeg);

/* --- Interpreter-level UNDO ------------------------------------------------
 *
 * The Quill database itself has no notion of undo, so this is provided by the
 * interpreter as a convenience, in the same spirit as the Scott and Taylor
 * interpreters in this tree. The complete mutable game state is small (the 37
 * flags and the object-position table, plus a few runtime variables that
 * later games can change on the fly), so we keep a bounded stack of snapshots
 * and let "#undo" walk back through it one move at a time.
 *
 * A snapshot is captured once per real command prompt, immediately before the
 * player's line is read, mirroring the state shown to the player. */

#define MAX_UNDOS 64

typedef struct UndoState {
	uchar flags[NFLAGS];
	uchar objpos[NOBJPOS];
	uchar maxcar1;
	uchar alsosee;
	uchar fileid;
} UndoState;

/* A ring of the last MAX_UNDOS snapshots: undo_count of them, the newest
 * just before undo_next. */
static UndoState undos[MAX_UNDOS];
static int undo_next = 0;
static int undo_count = 0;
static int just_undid = 0;		/* suppress the snapshot after an undo */

/* The newest snapshot. */
static const UndoState *undo_newest(void)
{
	return &undos[(undo_next + MAX_UNDOS - 1) % MAX_UNDOS];
}

static void apply_undo(const UndoState *s)
{
	memcpy(flags,  s->flags,  NFLAGS);
	memcpy(objpos, s->objpos, NOBJPOS);
	maxcar1 = s->maxcar1;
	alsosee = s->alsosee;
	fileid  = s->fileid;
}

/* Push the current state onto the undo ring, overwriting the oldest once it
 * is full. Called once per prompt; skipped on the turn immediately following
 * an undo so that a second "#undo" steps back a further move rather than
 * re-saving. */
static void save_undo(void)
{
	UndoState *s;

	if (just_undid)
	{
		just_undid = 0;
		return;
	}

	s = &undos[undo_next];
	memcpy(s->flags,  flags,  NFLAGS);
	memcpy(s->objpos, objpos, NOBJPOS);
	s->maxcar1 = maxcar1;
	s->alsosee = alsosee;
	s->fileid  = fileid;
	undo_next = (undo_next + 1) % MAX_UNDOS;
	if (undo_count < MAX_UNDOS)
		undo_count++;
}

/* Restore the state from before the previous command. Returns 1 if a move was
 * undone (caller should redescribe), 0 if there was nothing to undo. */
static uchar restore_undo(void)
{
	/* The newest snapshot is the one taken at this prompt (the live state);
	 * the one before it is the state to roll back to. */
	if (undo_count < 2)
	{
		glk_printf("\nYou can't undo any further.\n");
		return 0;
	}

	undo_next = (undo_next + MAX_UNDOS - 1) % MAX_UNDOS;
	undo_count--;

	apply_undo(undo_newest());
	just_undid = 1;
	glk_printf("\nMove undone.\n");
	return 1;
}

/* True if the player's line is the interpreter UNDO meta-command. Leading and
 * trailing whitespace is ignored and the match is case-insensitive. During
 * normal play we require the '#' prefix so it can't clash with any UNDO word
 * in a game's own vocabulary; at the end-of-game prompt (allow_bare) a plain
 * "undo" is accepted too, as the game's parser is not involved there. */
static uchar is_undo_command(const char *line, uchar allow_bare)
{
	while (*line == ' ' || *line == '\t') line++;
	if (*line == '#') line++;
	else if (!allow_bare) return 0;
	if (tolower((uchar)line[0]) != 'u'
	||  tolower((uchar)line[1]) != 'n'
	||  tolower((uchar)line[2]) != 'd'
	||  tolower((uchar)line[3]) != 'o')
		return 0;
	line += 4;
	while (*line == ' ' || *line == '\t'
	|| *line == '\r' || *line == '\n') line++;
	return (*line == '\0');
}

/* Case-insensitively match word (which must be lower-case) at the front of
 * line; return the position just past it on success, or NULL. */
static const char *match_word(const char *line, const char *word)
{
	while (*word)
	{
		if (tolower((uchar)*line) != *word) return NULL;
		line++;
		word++;
	}
	return line;
}

/* The interpreter-level meta-commands. These are recognised during play by
 * meta_command() below and acted on before the turn counter advances and before
 * the game's own parser runs, so they never count as a turn or clash with a
 * game's vocabulary. */
enum { META_NONE, META_UNDO, META_RESTORE, META_SAVE,
       META_RESTART, META_QUIT, META_TRANSCRIPT, META_HELP };

/* Each meta-command word and the action it maps to (several words may share an
 * action, e.g. "transcript"/"script"). This table also drives the #help
 * listing, so the two can never drift apart. */
static const struct { const char *name; int id; } meta_words[] = {
	{ "undo",       META_UNDO },
	{ "restore",    META_RESTORE },
	{ "save",       META_SAVE },
	{ "restart",    META_RESTART },
	{ "quit",       META_QUIT },
	{ "transcript", META_TRANSCRIPT },
	{ "script",     META_TRANSCRIPT },
	{ "help",       META_HELP },
	{ "commands",   META_HELP },
};

/* If line is an interpreter meta-command, return its META_* id, else META_NONE.
 * Same surface syntax as is_undo_command: leading/trailing whitespace ignored,
 * case-insensitive, and the '#' prefix is required during play so a command can
 * never clash with a word in the game's own vocabulary. */
static int meta_command(const char *line)
{
	size_t k;

	while (*line == ' ' || *line == '\t') line++;
	if (*line != '#') return META_NONE;
	line++;

	for (k = 0; k < sizeof meta_words / sizeof meta_words[0]; k++)
	{
		const char *rest = match_word(line, meta_words[k].name);
		if (!rest) continue;
		while (*rest == ' ' || *rest == '\t'
		|| *rest == '\r' || *rest == '\n') rest++;
		if (*rest == '\0') return meta_words[k].id;
	}
	return META_NONE;
}

/* Print the list of available meta-commands (the #help command). */
static void print_meta_help(void)
{
	glk_printf("\nInterpreter commands (type with the '#'):\n");
	glk_printf("  #undo       undo the last move\n");
	glk_printf("  #save       save your position to a file\n");
	glk_printf("  #restore    restore a saved position\n");
	glk_printf("  #restart    start the game again from the beginning\n");
	glk_printf("  #quit       stop playing\n");
	glk_printf("  #transcript start/stop recording a transcript (#script)\n");
	glk_printf("  #help       show this list (#commands)\n");
}

/* Discard the entire undo history. Called when a genuinely new game begins (a
 * first launch, a "play again" after the end, or a game-driven RESTART) so
 * that undo never reaches back into a previous life. The undo-after-death
 * resume path deliberately does *not* call this. */
void undo_reset(void)
{
	undo_next = 0;
	undo_count = 0;
	just_undid = 0;
}

/* Handle the prompt shown after the game ends (death or victory), once the
 * game's own "would you like to play again?" message has been printed. Reads
 * a line and recognises three answers:
 *   - "#undo" / "undo": roll back to the move before the game ended and resume
 *     the same game (returns END_UNDO; the caller re-enters playgame without
 *     re-initialising). No snapshot was taken for the fatal move, so the top
 *     of the stack already holds the pre-fatal-move state: restore it in place.
 *   - yes: start a new game            (returns END_AGAIN)
 *   - no:  stop playing                (returns END_QUIT)
 * The game's *F / *O diagnostics work here too. */
int end_game_prompt(void)
{
	char line[255];

	while (1)
	{
		myreadline(line, 254);
		while (line[0] == '*')		/* diagnostics */
			myreadline(line, 254);

		if (is_undo_command(line, 1))
		{
			if (!undo_count)
			{
				glk_printf("There is nothing to undo.\n");
				continue;
			}
			apply_undo(undo_newest());
			just_undid = 1;		/* keep this snapshot for next turn */
			glk_printf("Move undone.\n");
			return END_UNDO;
		}

		{
			char *p = line;
			while (*p == ' ' || *p == '\t') p++;
			if (*p == 'y' || *p == 'Y') return END_AGAIN;
			if (*p == 'n' || *p == 'N') return END_QUIT;
		}
		/* Anything else: ask again. */
	}
}

void initgame(void)
{
	uchar  n; 
	ushort obase;

	alsosee = 1;	/* Options possibly set by later games */
	font_restart();
	fileid  = 255;
	maxcar1 = maxcar;

	obase = postab; /* Object initial positions table */
	for (n = 0; n < 36; n++) flags[n] = 0;
	
	NUMCAR = 0;
	for (n = 0; n < NOBJPOS; n++)
	{
		objpos[n] = zmem(obase + n);
		if (objpos[n] == LOC_CARRIED) NUMCAR++;
	}
}


/* The part of the state that a saved position keeps, as the original
 * runtime saves it: the flags, then the first SAVE_OBJS object positions.
 * RAMSAVE keeps the same. */
void pack_state(uchar *buf)
{
	memcpy(buf, flags, NFLAGS);
	memcpy(buf + NFLAGS, objpos, SAVE_OBJS);
}

void unpack_state(const uchar *buf)
{
	memcpy(flags, buf, NFLAGS);
	memcpy(objpos, buf + NFLAGS, SAVE_OBJS);
}

/* A save file is the original runtime's, a Spectrum tape block:

DW 0102h	;Length / magic no.
DB 0FFh		;Block type ("fileid") - usually 0FFh, but can be changed in
		;later games by PAUSE, subfunction 22.
DS 31		;Flags 0-30
DW xx		;Flags 31-32 = no. of turns
DB xx		;Flag  33    = verb
DB xx		;Flag  34    = noun
DW xx		;Flags 35-36 = location (flag 36 is always 0)
DS 0DBh		;Object locations table, terminated with 0FFh.
DB xsum		;XOR of all bytes except the 0102h.
*/
#define SAVE_FILE_LEN (3 + STATE_LEN + 1)

void savegame(void)
{
	uchar buf[SAVE_FILE_LEN];
	uchar xor = 0;
	frefid_t fref;
	strid_t str;
	int n;

	opch32('\n');
	buf[0] = 2;
	buf[1] = 1;
	buf[2] = fileid;
	pack_state(buf + 3);
	for (n = 2; n < SAVE_FILE_LEN - 1; n++)
		xor ^= buf[n];
	buf[SAVE_FILE_LEN - 1] = xor;

	fref = glk_fileref_create_by_prompt(fileusage_SavedGame | fileusage_BinaryMode,
					    filemode_Write, 0);
	if (!fref)
		return;
	str = glk_stream_open_file(fref, filemode_Write, 0);
	glk_fileref_destroy(fref);
	if (!str)
	{
		glk_put_string("Could not create the save file.\n");
		return;
	}
	glk_put_buffer_stream(str, (char *)buf, SAVE_FILE_LEN);
	glk_stream_close(str, NULL);
}

void loadgame(void)
{
	uchar buf[SAVE_FILE_LEN];
	uchar xor = 0;
	frefid_t fref;
	strid_t str;
	glui32 got;
	int n;
	/* input_count when the player last cancelled the file dialog. */
	static unsigned long cancelled_at = (unsigned long)-1;

	opch32('\n');
	/* A later part of a multi-part game, such as Very Big Cave Adventure
	 * part 2, starts by asking for the position saved at the end of the
	 * previous part, and asks again for as long as none is loaded. If the
	 * player cancelled the dialog and the game asks again before they have
	 * typed a command or answered a question, cancelling was the only way
	 * they had to say they want out: end the game rather than open the dialog
	 * for ever. A key the game asked for in between, as Robin of Sherlock
	 * part 2 does, does not count (see input_count). */
	if (cancelled_at == input_count)
	{
	    glk_put_string("No saved position was loaded, and the game cannot "
			   "go on without one.\n");
	    glk_exit();
	}
	fref = glk_fileref_create_by_prompt(fileusage_SavedGame | fileusage_BinaryMode,
					    filemode_Read, 0);
	if (!fref)
	{
	    cancelled_at = input_count;
	    return;
	}
	str = glk_stream_open_file(fref, filemode_Read, 0);
	glk_fileref_destroy(fref);
	if (!str)
	{
		glk_put_string("Could not open the save file.\n");
		return;
	}
	got = glk_get_buffer_stream(str, (char *)buf, SAVE_FILE_LEN);
	glk_stream_close(str, NULL);
	if (got < SAVE_FILE_LEN)
	{
		glk_put_string("Read error on the save file.\n");
		return;
	}
	for (n = 2; n < SAVE_FILE_LEN - 1; n++)
		xor ^= buf[n];
	if (xor != buf[SAVE_FILE_LEN - 1] || buf[0] != 2 || buf[1] != 1
	    || buf[2] != fileid)
	{
		glk_put_string("That is not a suitable save file\nPress RETURN...");
		getch();
		return;
	}
	unpack_state(buf + 3);
}


char present(uchar obj)
{
	return is_carried_or_worn(obj) || objpos[obj] == CURLOC;
}



void playgame(void)
{
	uchar desc = 1, verb, noun, pn, r, n; 
	char *lbstart;
	ushort connbase;
	char linebuf[255];

	/* The undo stack is *not* cleared here. playgame() is re-entered to
	 * resume the same game after an undo-after-death (see end_game_prompt),
	 * and that path must keep its history. A genuinely new game clears it via
	 * undo_reset() in the caller's play loop. */

	lbstart = linebuf;
	while(1) /* Main loop */
	{
		/* `desc` marks a genuine re-describe (movement, a DESC condact, or
		 * undo/restore): only then do we (re)draw the Illustrator picture and
		 * run the once-per-description flag decrements. draw_location_graphic
		 * redraws the whole bitmap (and replays its reveal), so it must not
		 * fire on turns where the location is unchanged. */
		if (desc && !(flags[0] && (!present(0))))
			draw_location_graphic(CURLOC);

		/* The location description and the objects present are printed
		 * in the buffer when the location is described, as the Spectrum
		 * prints them. status_begin()/status_end() capture the text in
		 * between and lay it out. */
		if (desc)
		{
			status_begin();
			/* 0.7.5: Darkness */
			if (flags[0] && (!present(0)))
			{
				sysmess(0);
				opch32('\n');
			}
			else
			{
				oneitem(loctab,CURLOC);
				opch32('\n');
				listat(CURLOC);  /* List objects present */
				put_ch('\n');
			}
			status_end();
		}

		if (desc)
		{
			desc = 0;

		/* Decrement flags depending on location descriptions */

			if (flags[2]) flags[2]--;
			if (flags[0] && flags[3]) flags[3]--;
			if (flags[0] && (!present(0)) && flags[4]) flags[4]--;
		}

		/* [new in 0.7.0: Flag decrements moved to *after* the
                 * process table; this makes Bugsy work properly */

		/* Process "process" conditions */

		verb = 0xFF; noun = 0xFF;
		
		r = doproc(proctab, verb, noun);  /* The Process Table */
		if      (r == 2) desc = 1;      /* DESC */
		else if (r == 3) break;  	/* END  */
		else
		{ 
                   /* Decrement flags not depending on location descriptions */

                	if (flags[5]) flags[5]--;
                	if (flags[6]) flags[6]--;
                	if (flags[7]) flags[7]--;
                	if (flags[8]) flags[8]--;
       	        	if (flags[0] && flags[9]) flags[9]--;
	                if (flags[0] && (!present(0)) && flags[10]) flags[10]--;
 
			/* Snapshot the state shown to the player so that a later
			 * "#undo" can roll this move back. */
			save_undo();

			/* Print the prompt */

			pn = (erkyrath_random() & 3);
			sysmess(pn + 2);
			opch32('\n');
			if (dbver == 0) sysmess(28);
			myreadline(linebuf, 254);

			while (linebuf[0] == '*')  /* Diagnostics: */
			{
				if (linebuf[1]=='F')  /* *F: dump flags */
					for (n=0; n<36; n++) glk_printf(" F%3.3d:%3.3d ",n,flags[n]);
				if (linebuf[1]=='O')  /* *O: dump object locations */
					for (n=0; n<255; n++) glk_printf(" O%3.3d:%3.3d ",n,objpos[n]);
				myreadline(linebuf,254);
			}

			/* Interpreter-level meta-commands. None of these count as
			 * a turn (handled before TURNLO++). #undo/#restore/#save
			 * redescribe the location like the game's own verbs; the
			 * destructive #restart/#quit confirm first. A 'continue'
			 * inside the switch re-loops; to leave the play loop we set
			 * `leave` and break the loop after the switch (a plain
			 * `break` would only leave the switch). */
			{
			int leave = 0;
			switch (meta_command(linebuf))
			{
			case META_UNDO:
				if (restore_undo()) desc = 1;
				continue;
			case META_TRANSCRIPT:
				script_toggle();
				continue;
			case META_RESTORE:	/* synonym for the LOAD verb */
				loadgame();
				desc = 1;
				continue;
			case META_SAVE:		/* synonym for the SAVE verb */
				savegame();
				desc = 1;
				continue;
			case META_HELP:
				print_meta_help();
				continue;
			case META_RESTART:
				glk_printf("\nRestart from the beginning? ");
				if (yesno() != 'Y') continue;
				estop = 1;	/* glk_main restarts the game */
				leave = 1;
				break;
			case META_QUIT:
				glk_printf("\nStop playing this game? ");
				if (yesno() != 'Y') continue;
				leave = 1;	/* -> "play again?" prompt */
				break;
			default:
				break;		/* not a meta-command: parse it */
			}
			if (leave) break;	/* exit the while(1) play loop */
			}

    			TURNLO++;
			if (TURNLO == 0) TURNHI++;

			/* Parse the input */
	
			lbstart = linebuf;
			verb    = matchword(&lbstart);
			if (verb != 0xFF)
 			{
 				VERB = verb;
				noun = matchword(&lbstart);
				NOUN = noun;
				if (noun == 0xFF) noun = 0xFE;

	/* v0.7.5: Moved "response" conditions to after the attempt to 
	 *         move the player
	 */

    	/* Attempt to move player */
				r = 0;
/*				if (verb < 20)*/   /* A movement word       */
/*				{  * This test is incorrect; Quill does not *
 *				   * insist on the word number being < 20   */
					connbase = zword(2*CURLOC+conntab);
					while ((!r) && (zmem(connbase) != 0xFF)) if (verb == zmem(connbase))
					{
						CURLOC=zmem(++connbase);
						desc = 1; r = 1;
					}
				   	else connbase += 2; 
	    			/* } */
    	 			if (r == 0)
				{
			        /* Process "response" conditions */
                                	r = doproc(resptab,verb,noun);
                                	if      (r == 2) desc=1;        /* DESC */
                                	else if (r == 3) break;         /* END  */
				}
				/* Print "I can't do that/go that way" */
				if (r == 0)
				{
					if (verb < 20) sysmess(7); 
					else           sysmess(8);
					opch32('\n');
				}	
        		}
        		else sysmess(6); /* Unknown verb */
      		}
	}
}




static uchar cplscmp(ushort first, char *snd)
{
	if (((255-(zmem(first++))) & 0x7F) != (snd[0])) return 0;
	if (((255-(zmem(first++))) & 0x7F) != (snd[1])) return 0;
	if (((255-(zmem(first++))) & 0x7F) != (snd[2])) return 0;
	if (((255-(zmem(first++))) & 0x7F) != (snd[3])) return 0;
	return 1;
}




static uchar matchword(char **wordbeg)
{
/* Match a word of player input with the vocabulary table */

	ushort matchp=vocab;
	char wordbuf[5];
	int i;

	wordbuf[4]=0;
	while(1)
	{
		for (i=0; i<4; i++)
		{
			wordbuf[i]=(**wordbeg);
			if (islower(wordbuf[i])) wordbuf[i] = toupper(wordbuf[i]);	/* (v0.4.1), was munging numbers */
			if (wordbuf[i]==0)    wordbuf[i]=' ';
			if (wordbuf[i]=='\n') wordbuf[i]=' ';
			if (wordbuf[i]=='\r') wordbuf[i]=' ';
			if (wordbuf[i]==' ')  (*wordbeg)--;
			(*wordbeg)++;
		}
		while ((**wordbeg) 
		&&     (**wordbeg!='\n')
		&&     (**wordbeg!='\r')
		&&     (**wordbeg!=' '))
			(*wordbeg)++; 
		while (zmem(matchp))
		{
			if (cplscmp(matchp,wordbuf))
			{
				return zmem(matchp+4);
			}
			matchp+=5;
		}
		matchp=vocab;
		
		if (((**wordbeg)==0)
		||  ((**wordbeg)=='\r')
		||  ((**wordbeg)=='\n'))
		return 0xFF;

		while ((**wordbeg)==0x20)
		{
			if ((**wordbeg)==0) return 0xFF;
			(*wordbeg)++;
		}
	}
	return 0xFF;
		
}


void listat(uchar locno)
{
/* List items at location n */
	
	uchar any = 0, n;

	for (n=0; n<nobj; n++) if (objpos[n] == locno)
        {
		if (any==0)
		{
			any = 1;
			if (locno < LOC_WORN)	/* a location, not the player */
                  	{
				sysmess(alsosee);
				put_line_break();
			}
		}
		put_str("    ");
		oneitem(objtab,n);
		put_line_break();
	}
}



static uchar ffeq(uchar x,uchar y)  /* Match x with y, 0FFh matches any */
{
	return (uchar)((x == 0xFF) || (y == 0xFF) || (x == y));
}




static uchar doproc(ushort table, uchar verb, uchar noun)
{
	ushort ccond;
	uchar done = 0; /* Done returns: 0 for fell off end of table
                                        1 for DONE
                                        2 for DESC
                                        3 for END (end game) */
	uchar t, tverb, tnoun, td1 = 0;

	while ((zmem(table)) && !done)
    	{
		tverb = zmem(table++);
		tnoun = zmem(table++);
		ccond = zword(table++);
		table++;

		if (ffeq(verb,tverb) && ffeq(noun,tnoun))
		{
			t = condtrue(ccond);
      			/* Skip over condition clauses */
      			while (zmem(ccond++) != 0xFF);	
			if (t) 
			{
        			done = runact(ccond,noun);    
        			/* Returned nonzero if should not scan */
				td1 = 1;  /* Something was run */
			}
		} 
	}
	if ((done==0) && (td1)) done=1;
	return(done);
} 



uchar autobj(uchar noun)  /* Find object number for AUTOx actions */
{
	uchar n;

	if (dbver == 0) return 0xFF;
	if (noun > 253) return 0xFF;
	for (n = 0; n < nobj; n++) if (noun == zmem(objmap + n)) return n;
	return 0xFF;
}


char yesno(void)
{
    char n;
    
    while (1)
    {
	glk_put_string("[yn] ");
	n = getch();
	glk_put_char(n);
	glk_put_char('\n');
	if ((n == 'Y') || (n == 'y') || (n == 'N') || (n == 'n'))
	{
	    input_count++;	/* an answer, not just a key to go on */
	    return (n == 'Y' || n == 'y') ? 'Y' : 'N';
	}
    }
    return('N');
}



void sysmess(uchar sysno)
{
	uchar  cch = 0;
	ushort msgadd;

	if (dbver > 0) 
	{	
		oneitem(sysbase,sysno);
		return;
	}
	msgadd = sysbase;
	while (sysno)	/* Skip (sysno) messages */
	{
		while (cch != 0x1F) cch = 0xFF - (zmem(msgadd++));
		sysno--;
		cch = 0xFF - (zmem(msgadd++));
      	}
	msgadd--;
	expch_reset();
	while (cch != 0x1F)
	{
		cch = 0xFF - (zmem(msgadd++));
		expch (cch,&msgadd);
	}
}



