/*  exec.h-- Header file for verb execution routines      */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                        */
/* This is part of the source for AGiliTy: the (Mostly) Universal  */
/*       AGT Interpreter                                           */


#ifndef EXEC_H
#define EXEC_H

/* What the files that parse and run commands share.  What the other
   interpreter files or the Glk port use as well is in interp.h. */

/* The variables below are defined in globals_interp.c */



/* This contains the decoding of the current instruction */
typedef struct {
  integer op;
  int arg1;
  int arg2;
  int optype;
  int argcnt;  /* Actual number of argument words present */
  const opdef *opdata;
  const char *errmsg;
  rbool disambig; /* Trigger disambiguation? */
  rbool negate;  /* NOT? (cond token only) */
  rbool failmsg;  /* Run only on failure? */
  rbool endor;  /* End any OR blocks?  (action tokens, mainly) */
} op_rec;



/* Forget the command AGAIN would repeat; close_game() calls it. */
void again_free(void);

/* The following determines if we are doing disambiguation
   or actually executing a verb */
extern uchar do_disambig;
enum { DISAMBIG_OFF=0,     /* Executing */
       DISAMBIG_NOUN=1,    /* Disambiguating the noun */
       DISAMBIG_OBJECT=2   /* Disambiguating the object */
};


/* Flags used during turn execution */
extern rbool beforecmd;     /* Only used by 1.8x games */
extern rbool was_metaverb; /* Was the verb that just executed a metaverb? */
          /* Metaverbs are commands that should not take game time 
	     to execute: SAVE, RESTORE, RESTART, QUIT, SCRIPT, UNSCRIPT,
	     NOTIFY, SCORE, etc. */
extern integer oldloc;  /* Save old location for NO_BLOCK_HOSTILE purposes */


/* --------------------------------------------------------------------	*/
/* Defined in PARSER.C 							*/
/* --------------------------------------------------------------------	*/
parse_rec *copy_parserec(parse_rec *rec);
void free_all_parserec(void); /* Freeds doj_rec, iobj_rec, and actor_rec */
void set_cmd_objects(parse_rec *act, parse_rec *dorec, parse_rec *iorec);

/* --------------------------------------------------------------------	*/
/* Defined in MESSAGE.C 						*/
/* --------------------------------------------------------------------	*/
void raw_lineout(const char *s, rbool do_repl, 
		 int context, const char *pword);
void msgout(int msgnum,rbool add_nl);
void sysmsg(int msgid,const char *s);
void time_out(char *s, size_t size);  /* The game clock, as text */
void set_message_verb(word w);  /* The word $verb$ prints */

/* --------------------------------------------------------------------	*/
/* Defined in EXEC.C 							*/
/* -------------------------------------------------------------------- */
void goto_room(int newroom);  /* Move the player */
void alt_sysmsg(int msgid,const char *s,
		parse_rec *new_dobjrec,parse_rec *new_iobjrec);
void sysmsgd(int msgid,const char *s,parse_rec *new_dobj_rec);

rbool ask_question(int qnum);
void increment_turn(void);
void animate_turn(void);

/* Warning: the following function rfrees <ans> */
rbool match_answer(char *ans, int anum);

void look_room(void);
void runptr(int i, descr_ptr dp[], const char *msg, int msgid,
	    parse_rec *nounrec,parse_rec *objrec);

/* Game times, and the time arguments of the metacommands, are hhmm:
   hours*100+minutes */
#define time_hours(t) ((t)/100)
#define time_minutes(t) ((t)%100)
#define time_make(hr,min) ((hr)*100+(min))

int normalize_time(int tnum); /* Convert hhmm so mm<60 */
void add_time(int dt);


/* --------------------------------------------------------------------	*/
/* Defined in OBJECT.C 							*/
/* --------------------------------------------------------------------	*/
     /* actor, dobj, iobj and fresh copies of their records; iorec may
	be NULL for no indirect object */

rbool in_scope(int item);
rbool in_scope_noflag(int item);
rbool islit(void);
rbool it_possess(int item);
rbool it_proper(int item);
rbool it_isweapon(int item);
rbool it_door(int obj,word noun); /* Is obj a door? */
rbool is_within(integer obj1, integer obj2, rbool stop_if_closed);
#define TREE_WALK_MAX 40000L /* Steps up the object tree that mean a loop */
rbool tree_step_up(int *item, long *steps);
rbool climb_tree(int *item, int stop, rbool open_only);
rbool room_flag_on(int n);   /* In the current room; n is 1-based */
void set_room_flag(int n, rbool on);
rbool room_pix_on(int n);
integer find_named(word w);  /* A noun or creature, a visible one first */
integer same_creature(integer who); /* One number for creatures alike */
void clear_position(int i);  /* i is a noun index */
rbool hostile_here(int i);   /* i is a creature index */
int first_hostile_here(void); /* A creature number, or 0 */

integer it_room(int item); /* Returns the room that the item is in */

#define it_move(a,b) it_reposition(a,b,0)
#define it_destroy(item) it_move(item,0)
#define get_obj(dobj) it_move(dobj,1)
#define drop_obj(dobj) it_move(dobj,loc+first_room)

void it_reposition(int item,int newloc,rbool save_pos);

void it_describe(int dobj);
int print_contents(int obj,int ind_lev);
int show_contents(int obj);

void recompute_score(void);

int check_fit(int obj1, int obj2);

/* And its possible return values: */

enum {
  FIT_OK=0,  /* Fits */
  FIT_WEIGHT=1,  /* Too heavy [*]  */
  FIT_NETWEIGHT=2,  /* With other stuff is too heavy [*] */
  FIT_SIZE=3,  /* Too big */
  FIT_NETSIZE=4  /* With other stuff is too big */
};
/* [*]-- These can only occur if obj2==1 or for ME/1.5-1.7 */


long getprop(int obj, int prop);
void setprop(int obj, int prop, long val);
rbool getattr(int obj, int prop);
void setattr(int obj, int prop, rbool val);

rbool matchclass(int obj, int oclass);

/* ---------------------------------------------------------------------- */
/* Define in RUNVERB.C                                                    */
/* ---------------------------------------------------------------------- */

/* Verbs actually used elsewhere in th interpreter */
void v_inventory(void);
void v_look(void);
void v_listexit(void);

/* The routine that actually runs the current player command */
void exec_verb(void); 


/* ---------------------------------------------------------------------- */
/* In METACOMMAND.C 							  */
/* ---------------------------------------------------------------------- */
/* What one metacommand, or a scan of them, leaves its caller to do.
   run_metacommand() returns any of these; scan_metacommand() only the
   first four.  In disambiguation, scan_metacommand()'s META_NEXT and
   META_END_CMDS both mean nothing happened, META_END_TURN means the turn
   ended without a match. */
typedef enum {
  META_DISAMBIG_HIT=-2, /* disambiguating, and reached an action token */
  META_NEXT=0,          /* go on to the next metacommand */
  META_END_CMDS=1,      /* stop running metacommands; built-in verb next */
  META_END_TURN=2,      /* end the turn */
  META_REDIRECT=3,      /* a RedirectTo or XRedirect just ran */
  META_SUBCALL=4,       /* a DoSubroutine just ran */
  META_RETURN=5         /* a Return just ran: resume the caller */
} meta_result;

/* Whether RedirectTo tokens changed a command's grammar */
typedef enum { REDIR_NONE,
	       REDIR_ANY,       /* Redirected */
	       REDIR_NARROWED   /* ... from a broader grammar to a narrower one */
} redir_kind;

/* The main routine to search the metacommand list and run the appropriate
   meta-commands */
meta_result scan_metacommand(integer m_actor,int vcode,
		     integer m_dobj, word m_prep, integer m_iobj,
		     redir_kind *redirected, rbool trace);

/* Run the ANYBODY metacommands an addressed actor sets off, or only look
   for a match when disambiguating */
meta_result scan_anybody_first(int verbid,int dob,word prp,int iob,
			       rbool trace);

/* The verbs that name a way out of a room, whose exit is path[v-1].
   SPECIAL is one to the conditions, but typing it goes nowhere. */
#define is_direction_verb(v) ((v)>0 && (v)<=VERB_SPECIAL)

/* The type checking routine */
rbool argvalid(int argtype,int arg);

/* ---------------------------------------------------------------------- */
/* In TOKEN.C 								  */
/* ---------------------------------------------------------------------- */
typedef enum {
  INSTR_OK,    /* Go on with the command */
  INSTR_FAIL,  /* A conditional token that failed */
  INSTR_STOP   /* A token that stops the command, *result saying how */
} instr_result;
instr_result exec_instr(op_rec *oprec, meta_result *result); /* Execute instruction */
long pop_expr_stack(void);  /* Wrapper around routine to access TOS */

/* ---------------------------------------------------------------------- */ 
/* Defined in DEBUGCMD.C 						  */
/* ---------------------------------------------------------------------- */
void get_debugcmd(void);  /* Get and execute debugging commands */


/* ------------------------------------------------------------------- 	*/
/* Macros for getting information about items 				*/
/* (mainly used to blackbox the difference between nouns and creatures) */
/* --------------------------------------------------------------------	*/

/* A note on object codes:
       <0                 obj is a 'virtual' object, existing only as the word
                           dict[-obj], e.g. DOOR, flag nouns, global nouns
       0                  No object (or any object) 
       1                  Self(i.e. the player)
   first_room..last_room  Rooms
   first_noun..last_noun  Nouns
   first_creat..last_creat Creatures
      1000                Being worn by the player			*/


/* The following macro loops over the contents of an object */
#define contloop(i,obj)   for(i=it_contents(obj);i!=0;i=it_next(i))
#define safecontloop(i,j,obj) for(i=it_contents(obj),j=it_next(i); \
				  i!=0;i=j,j=it_next(i))

#define cnt_val(c) ((c)==-1 ? 0 : (c))


/* --------------------------------------------------------------------	*/
/* These are the macros that should usually be used to determine 	*/
/*  information about the objects in the game, unless the object type   */
/*  is definitely known  						*/
/* ------------------------------------------------------------------- 	*/

#define it_on(item) nounattr(item,on)
#define it_group(item) creatattr(item,groupmemb)
#define it_adj(item) objattr(item,adj)
#define it_pushable(item) nounattr(item,pushable)
#define it_pullable(item) nounattr(item,pullable)
#define it_turnable(item) nounattr(item,turnable)
#define it_playable(item) nounattr(item,playable) 
#define it_plur(item) nounattr(item,plural)
#define it_gender(item) creatattr(item,gender)

#define it_pict(item) objattr(item,pict)
#define it_class(item) anyattr(item,oclass)
#define it_next(item) objattr(item,next)
#define it_isglobal(item) objattr(item,isglobal)
#define it_flagnum(item) objattr(item,flagnum)
#define it_seen(item) anyattr(item,seen)


#define it_name(item) objattr2(item,name,(item<0) ? -item : 0)
#define it_open(item) nounattr2(item,open, tcreat(item) || \
				(tdoor(item) && !room[loc].locked_door))

     /* This checks to make sure the object isn't unmovable. */
     /* (As such, all non-nouns automatically pass) */
#define it_canmove(item) (!tnoun(item) || noun[(item)-first_noun].movable)


int it_contents(integer obj);
rbool it_lockable(integer obj,word noun);
rbool it_locked(integer obj, word noun);

#endif /* EXEC_H */
