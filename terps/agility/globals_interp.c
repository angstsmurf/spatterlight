/*  globals_interp.c-- Storage for the variables interp.h and exec.h declare */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                        */
/* This is part of the source for AGiliTy: the (Mostly) Universal  */
/*       AGT Interpreter                                           */

/* The interpreter's own state; the tools do without it.  Each is
   described where its header declares it. */

#include "agility.h"
#include "interp.h"
#include "exec.h"

/* interp.h */
rbool stable_random;
rbool debug_parse;
rbool DEBUG_AGT_CMD;
rbool DEBUG_EXEC_VERB;
rbool DEBUG_DISAMBIG;
rbool DEBUG_SMSG;
rbool debug_disambig, debug_any;
rbool DEBUG_OUT;
FILE *debugfile;
rbool PURE_INPUT=1;
rbool PURE_TONE=0;
rbool PURE_DOT;
rbool notify_flag, listexit_flag, menu_mode;
rbool cmd_saveable;
rbool can_undo;
uchar *restart_state, *undo_state;
pending_action pending;
rbool do_look;
rbool do_autoverb;
rbool script_on;
genfile scriptfile;
signed char logflag;
int logdelay;
genfile log_in, log_out;
rbool fast_replay;
rbool sound_on;
integer *pictable;
fc_type hold_fc;
const game_hooks *hooks;
unsigned short compass_rose;
rbool quitflag, deadflag, winflag, endflag;
rbool first_visit_flag, newlife_flag, room_firstdesc;
rbool start_of_turn;
rbool end_of_turn;
rbool actor_in_scope;
integer loc;
integer player_contents, player_worn;
long totwt, totsize;
integer curr_lives;
long tscore, old_score;
long objscore;
integer turncnt;
integer curr_time;
rbool *flag;  /* flag[0] to flag[FLAG_NUM].  Flag 0 is not a real AGT flag,
		but Spelunker's Tremendous Cave Adventure tests it */
short *agt_counter;
long *agt_var;
long agt_number;
rbool agt_answer;
tline l_stat, r_stat;
rbool nomatch_aware;
rbool smart_look;
int vm_width;
menuentry *verbmenu;
int vb;
integer actor, dobj, iobj;
parse_rec *actor_rec, *dobj_rec, *iobj_rec;
word prep;
parse_rec *curr_creat_rec;
int disambig_score;
word input[MAXINPUT];
words in_text[MAXINPUT];
short ip,ep;
short ap,vp,np,pp,op;
word ext_code[wabout+1];
short last_he, last_she, last_it, last_they;
volatile int screen_width, status_width;
int screen_height;
volatile int curr_x;
rbool par_fill_on, center_on;
rbool textbold;

/* exec.h */
uchar do_disambig;
rbool beforecmd;
rbool was_metaverb;
integer oldloc;
integer *creat_fix;
