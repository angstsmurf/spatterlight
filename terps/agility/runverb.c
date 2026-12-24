/*  Runverb.c-- handles built-in verbs                    */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                        */
/* This is part of the source for AGiliTy, the (Mostly) Universal  */
/*       AGT Interpreter                                           */

/* 

   This file contains two things:
   i) The code for each of the built-in verbs, all prefixed with 'v_'
      (so, for example, the code for DROP is in v_drop()).
   ii) The main routine for checking and running player commands.
   
   */

#include <assert.h>
#include <stdio.h>

#include "agility.h"
#include "interp.h"
#include "language.h"
#include "exec.h"



/* ------------------------------------------------------------------- */
/* VERBS: Functions that implement the predefined verbs.   */
/* ------------------------------------------------------------------- */

void v_look(void)
{
  do_look=1;
}


/* If a hostile creature is in the player's room, say that it blocks
   the way and return 1.  objrec, if not NULL, is the thing being taken. */
static rbool blocked_by_hostile(parse_rec *objrec)
{
  parse_rec tmpcreat;
  int c;

  c=first_hostile_here();
  if (c==0) return 0;
  make_parserec(c,&tmpcreat);
  curr_creat_rec=&tmpcreat;
  if (objrec==NULL)
    sysmsg(SM_WAY_BLOCKED,"$The_c$$c_name$ blocks $your$ way.");
  else
    sysmsgd(SM_WAY_BLOCKED,"$The_c$$c_name$ blocks $your$ way.",objrec);
  curr_creat_rec=NULL;
  return 1;
}

static void v_go(int dir)
/* 1=N, etc. */
{
  int newloc, tmploc;
/*  rbool has_seen;*/

  dir--;

  tmploc=loc;
  newloc=room[loc].path[dir];
  if (newloc>exitmsg_base)   /* Customized error messages */
    { msgout(newloc-exitmsg_base,1);
      return;}
  if (newloc<0) { /* Run autoverb */
    int v0;

    v0=verb_code(-newloc);
    if (v0==0) {
      if (!PURE_ERROR) 
	writeln("GAME ERROR: Invalid verb.");
      return;
    }
    clear_stack();
    (void)scan_metacommand(0,v0,0,0,0,NULL,1);
    return;
  }
  if (newloc<first_room) {
    if (dir==DIR_SPECIAL)
      sysmsg(SM_SPECIAL_NO_EFFECT,"Nothing happens.");
    else if (dir==DIR_ENTER)
      sysmsg(SM_CANT_ENTER,"$You$ can't enter anything here.");
    else if (dir==DIR_EXIT)
      sysmsg(SM_CANT_EXIT,"$You're$ not inside anything that $you$ can exit.");
    else 
      sysmsg(SM_CANT_GO,"$You$ can't go that way.");  
    return;
  }
  if (newloc>maxroom) {
    if (!PURE_ERROR)
      writeln("GAME ERROR: Invalid room number.");
    return;}

 /* Then need to check for hostile creatures */
  /* (If we are going back to the room we came from and not PURE_HOSTILE
     is set, then we don't need to check this) */

  if (dir!=DIR_SPECIAL && (PURE_HOSTILE || newloc!=oldloc+first_room)
      && blocked_by_hostile(NULL))
    return;

/*  has_seen=room[newloc-first_room].has_seen;*/
  goto_room(newloc-first_room);
  if (dir!=DIR_SPECIAL && newloc!=tmploc+first_room)  /* SPECIAL */
    oldloc=tmploc;  /* Can backtrack as long as not from special */
  if (dir==DIR_SPECIAL && special_ptr[loc].size>0)
    /* need to print special of NEW room */
    runptr(loc,special_ptr,"INTERNAL ERROR: Invalid special ptr",0,NULL,NULL);

  if (tmploc==loc && dir==DIR_SPECIAL) /* SPECIAL that sends us nowhere */
    do_look=0;
}




/* What v_noun does */
enum { NV_PUSH, NV_PULL, NV_TURN, NV_PLAY, NV_CHANGE_LOCATIONS };

/* For each NV_ verb but CHANGE_LOCATIONS: the "can't" messages for a
   creature and for a noun (PUSH picks its own), and the description
   printed when it works with its default text and message number. */
static const struct {
  int cant_creat, cant_noun;
  descr_ptr **descr;
  const char *text;
  int msgid;
} nv_info[]={
  {SM_NONE,SM_PUSH_CANT,&push_ptr,
   "$You$ $verb$ $the_n$$noun$ for a while, but nothing happens.",SM_PUSH_NO_EFFECT},
  {SM_PULL_CREATURE,SM_PULL_CANT,&pull_ptr,
   "$You$ $verb$ $the_n$$noun$ a bit, but nothing happens.",SM_PULL_NO_EFFECT},
  {SM_TURN_CREATURE,SM_TURN_CANT,&turn_ptr,
   "$You$ $verb$ $the_n$$noun$, but nothing happens.",SM_TURN_NO_EFFECT},
  {SM_PLAY_CREATURE,SM_PLAY_CANT,&play_ptr,
   "$You$ $verb$ $the_n$$noun$ for a bit, but nothing happens.",SM_PLAY_NO_EFFECT}
};

static rbool nv_allowed(int vc,int dob)
{
  switch(vc) {
  case NV_PUSH: return it_pushable(dob);
  case NV_PULL: return it_pullable(dob);
  case NV_TURN: return it_turnable(dob);
  case NV_PLAY: return it_playable(dob);
  default: return 1;
  }
}

/* PUSH on a creature depends on its gender and whether it is hostile */
static int nv_cant_msg(int vc,int dob)
{
  if (!tcreat(dob)) return nv_info[vc].cant_noun;
  if (vc!=NV_PUSH) return nv_info[vc].cant_creat;
  if (creature[dob-first_creat].gender==GENDER_THING)
    return creature[dob-first_creat].hostile ? SM_PUSH_THING_HOSTILE
      : SM_PUSH_THING;
  return creature[dob-first_creat].hostile ? SM_PUSH_PERSON_HOSTILE
    : SM_PUSH_PERSON;
}

static void v_noun(int vc,parse_rec *nounrec)
{
  int dob;

  dob=p_obj(nounrec);

  if (!nv_allowed(vc,dob)) {
    sysmsgd(nv_cant_msg(vc,dob),"$You$ can't $verb$ $the_n$$noun$.",nounrec);
    return;
  }
  if (matchclass(dob,room[loc].key)) { /* SPECIAL triggered */    
    v_go(VERB_SPECIAL);
    return;
  }
  if (vc==NV_CHANGE_LOCATIONS) {
    sysmsgd(tcreat(dob) ? SM_CHANGE_CREATURE : SM_CHANGE_NO_EFFECT,
	    "Nothing happens.",nounrec);
    return;
  }
 /* otherwise, print out relevent description. */ 
  runptr(dob-first_noun,*nv_info[vc].descr,nv_info[vc].text,
	 nv_info[vc].msgid,nounrec,NULL);
}

enum { TALK_TELL, TALK_ASK };  /* v_talk's vc */

static void v_talk(int vc,parse_rec *nounrec,parse_rec *objrec)
{
  int dob,iob;

  dob=p_obj(nounrec);
  iob=p_obj(objrec);

  if (nounrec->info==D_END || nounrec->info==D_AND)
    {alt_sysmsg(SM_TALK_TO_WHOM,
		"Who $are$ $you$ addressing?",nounrec,objrec);return;}
  if (!genvisible(nounrec))
    {alt_sysmsg(SM_TALK_TO_ABSENT,
		"Who $are$ $you$ addressing?",nounrec,objrec);return;}
  if (!tcreat(dob))
    {alt_sysmsg(vc==TALK_ASK ? SM_ASK_NOT_CREATURE : SM_TELL_NOT_CREATURE,
		"That isn't animate.",nounrec,objrec);return;}
  if (vc==TALK_TELL)
    runptr(dob-first_creat,
	   talk_ptr,"$Your$ conversational gambit is ignored.",
	   creature[dob-first_creat].gender==GENDER_THING ? SM_TELL_IGNORED_BY_THING
	   : (iob==0 ? SM_TELL_IGNORED : SM_TELL_IGNORED_ABOUT),
	   nounrec,objrec);
  if (vc==TALK_ASK)
    runptr(dob-first_creat,ask_ptr,"$You$ get no answer.",
	   iob==0 ? SM_ASK_IGNORED : SM_ASK_IGNORED_ABOUT,nounrec,objrec);
}

static void v_examine(parse_rec *nounrec)
{
  if (!islit()) {
    sysmsgd( room[loc].light==1 ? SM_EXAMINE_DARK : SM_EXAMINE_DARK_SPECIAL,
	    "It's too dark to see anything.",
	    nounrec);
  }
  it_describe(nounrec->obj);
}

/* Whether pict, from a pict field, numbers a picture: 0 is none, and an
   AGX file can hold numbers without having the list of pictures */
static rbool has_picture(int pict)
{
  return pict>=1 && pict<=maxpict;
}

static void v_view(parse_rec *nounrec)  /* VIEW a picture */
{
  int i;
  int dob;
  dob=p_obj(nounrec);

  if (tnoun(dob) && has_picture(noun[dob-first_noun].pict))
    pictcmd(PICT_SHOW,pictable[noun[dob-first_noun].pict-1]);
  else if (tcreat(dob) && has_picture(creature[dob-first_creat].pict))
    pictcmd(PICT_SHOW,pictable[creature[dob-first_creat].pict-1]);
  else if (dob==-ext_code[wscene] && has_picture(room[loc].pict))
    /* View the room picture */
    pictcmd(PICT_SHOW,pictable[room[loc].pict-1]);
  else {  /* room.PIX_bits */
    if (dob<0)
      for(i=0;i<maxpix;i++)  /* Check them all */
	if (dob==-pix_name[i] && room_pix_on(i+1))
	  {pictcmd(PICT_ROOM,i);return;}
    sysmsgd(SM_VIEW_CANT,"That can't be VIEWed here.",nounrec);
  }
}


static void v_read(parse_rec *nounrec)
{
  int dob;
  dob=p_obj(nounrec);

  if (!tnoun(dob) || !noun[dob-first_noun].readable) {
    sysmsg(SM_READ_CANT,
      "$You$ can't read $the_n$$noun$, "
	   "so instead $you$ just examine $n_indir$.");
    it_describe(dob);
    return;}
  if (text_ptr[dob-first_noun].size>0)
    runptr(dob-first_noun,text_ptr,
	   "INTERNAL ERROR: Invalid read pointer",0,NULL,NULL);
  else if (agt_pre_15())
    /* Classic AGT prints the short description when a readable noun
       has no text (AGT 1.7 Describe_It); Space Mule's main console */
    writeln(noun[dob-first_noun].shortdesc);
  else 
    runptr(dob-first_noun,noun_ptr,"$You$ learn nothing new.",
	   SM_READ_NOTHING_NEW,nounrec,NULL);
}


enum { EAT_EAT, EAT_DRINK };  /* v_eat's vc */

static void v_eat(int vc,parse_rec *nounrec)
{
  int dob;
  dob=p_obj(nounrec);

  /* The original has one message per verb, for creatures and the like as
     well as for nouns that are not edible or drinkable */
  if (!tnoun(dob))
    {sysmsgd(vc==EAT_DRINK ? SM_DRINK_CANT : SM_EAT_CANT,
	     "That can't be consumed.",nounrec);return;}
  if (vc==EAT_EAT && !noun[dob-first_noun].edible)
    {sysmsgd(SM_EAT_CANT,"$You$ can't eat that.",nounrec);return;}
  if (vc==EAT_DRINK && !noun[dob-first_noun].drinkable)
    {sysmsgd(SM_DRINK_CANT,"$You$ can't drink that.",nounrec);return;}

  sysmsgd(SM_CONSUMED,"$You$ $verb$ $the_n$$adjective$ $noun$.",nounrec);

  if (noun[dob-first_noun].movable) it_destroy(dob);
  if (noun[dob-first_noun].poisonous) {
    sysmsgd(SM_POISONOUS,"Unfortunately, $n_pro$ $n_was$ poisonous.",nounrec);
    deadflag=1;
  }
}


/* Whether objrec fits on the player (where is LOC_PLAYER or LOC_WORN);
   if not, prints message msgbase+FIT_xxx-1 with default errs[FIT_xxx-1].
   Assumes objrec is in the noun range. */
static rbool fits_on_player(parse_rec *objrec,int where,int msgbase,
			  const char *const errs[])
{
  int n;

  n=check_fit(objrec->obj,where);
  if (n==FIT_OK) return 1;
  sysmsgd(msgbase+n-1,errs[n-1],objrec);
  return 0;
}

static rbool can_wear(parse_rec *objrec)
{
  static const char *const errs[]={
    "$The_n$$noun$ $n_is$ far too heavy to wear.",
    "$You're$ already loaded down with too much weight as it is.",
    "$The_n$$noun$ $n_is$ too big and bulky to wear.",
    "$You're$ wearing too much to also wear $the_n$$noun$."};

  if (!it_canmove(objrec->obj)) {
    sysmsgd(SM_WEAR_CANT_MOVE,"$You$ can't move $the_n$$noun$.",objrec);
    return 0;
  }
  return fits_on_player(objrec,LOC_WORN,SM_WEAR_TOO_HEAVY,errs);
}

static rbool can_carry(parse_rec *objrec)
{
  static const char *const errs[]={
    "$The_n$$noun$ $n_is$ far too heavy to carry.",
    "$You're$ already carrying too much weight as it is.",    
    "$The_n$$noun$ $n_is$ too big and bulky to pick up.",
    "$You're$ carrying too much to also carry $the_n$$noun$."};

  return fits_on_player(objrec,LOC_PLAYER,SM_GET_TOO_HEAVY,errs);
}

/* GET, REMOVE, DROP and WEAR with ALL: do act to every noun that wanted
   accepts, or to every noun if it is NULL. where is the place whose
   contents to go through, in their order there, or 0 for all the nouns in
   the game. Each noun is judged when its turn comes, so after act has been
   done to those before it.  Returns how many were accepted. */
static int for_each_all(int where,rbool (*wanted)(int obj),
			void (*act)(parse_rec *objrec))
{
  int i,next;
  int cnt=0;
  parse_rec objrec;

  if (where!=0) {
    safecontloop(i,next,where)
      if (wanted==NULL || wanted(i)) {
	make_parserec(i,&objrec);
	act(&objrec);
	cnt++;
      }
  } else nounloop(i)
    if (wanted==NULL || wanted(i+first_noun)) {
      make_parserec(i+first_noun,&objrec);
      act(&objrec);
      cnt++;
    }
  return cnt;
}

static rbool get_one(parse_rec *objrec)
{
  if (!can_carry(objrec)) return 0;
  get_obj(objrec->obj);
  sysmsgd(SM_TAKEN,"$You$ pick up $the_n$$adjective$ $noun$.",objrec);
  return 1;
}

/* What GET ALL tries to take; what turns out not to fit still counts */
static rbool is_takeable(int obj)
{
  return noun[obj-first_noun].location==loc+first_room
    && noun[obj-first_noun].movable;
}

static void get_one_of_all(parse_rec *objrec)
{
  get_one(objrec);
}

static rbool v_get(parse_rec *objrec)
{
  int obj;

  obj=objrec->obj;

  /* If there is a hostile creature in the room and PURE_GETHOSTILE isn't
     set, then don't let the player pick up anything */
  if (!PURE_GETHOSTILE && blocked_by_hostile(objrec))
    return 0;

  if (objrec->info==D_ALL) {
    if (for_each_all(0,is_takeable,get_one_of_all)!=0) return 1;
    sysmsgd(SM_GET_ALL_NONE,
	    "There doesn't seem to be anything here to take.",objrec);
    return 0;
  }
  if (it_door(obj,objrec->noun)) {
    if (room[loc].locked_door)
      sysmsgd(SM_GET_DOOR,"You can't pick up the door.",objrec);
    else 
      sysmsgd(SM_GET_DOORWAY,"You can't pick up the doorway.",objrec);
    return 0;
  }
  if (!tnoun(obj) || !noun[obj-first_noun].movable)
    {
      sysmsgd( tcreat(obj) ? (creature[obj-first_creat].hostile ? SM_GET_HOSTILE
			      : SM_GET_CREATURE) : SM_GET_CANT,
	     "$You$ can't pick $the_n$$noun$ up.", objrec );
      return 0;
    }
  if (it_loc(obj)==LOC_PLAYER)
    {sysmsgd(SM_GET_ALREADY,
	     "$You$ already have $the_n$$noun$.",objrec);return 1;}
  return get_one(objrec);
}

static void remove_msg(parse_rec *objrec)
{
  sysmsgd(SM_DROPPED,"$You$ take off $the_n$$noun$.",objrec);
}

static rbool is_removable(int obj)
{
  return it_canmove(obj);
}

/* The object moves before the message with ALL and after it without; so
   too with DROP and WEAR. The order shows if a message names a place. */
static void remove_one_of_all(parse_rec *objrec)
{
  drop_obj(objrec->obj);
  remove_msg(objrec);
}

static rbool v_remove(parse_rec *objrec)
{
  integer obj;

  obj=objrec->obj;
  if (objrec->info==D_ALL) {
    if (player_worn==0) {
      sysmsgd(SM_REMOVE_ALL_NONE,"$You're$ not wearing anything.",objrec);
      return 0;}
    for_each_all(LOC_WORN,is_removable,remove_one_of_all);
    return 1;
  }  
  if (it_loc(obj)!=LOC_WORN) 
    {sysmsgd(SM_REMOVE_NOT_WORN,"$You're$ not wearing that.",objrec);return 0;}
  if (!it_canmove(obj)) {
    sysmsgd(SM_REMOVE_CANT,
	    "$You're$ not able to remove $the_n$$noun$.",objrec);return 0;
   }
  remove_msg(objrec);
  drop_obj(obj);  /* Required to be consistent w/ AGT */
  return 1;
}

static void drop_msg(parse_rec *objrec)
{
  if (dutch_agt)  /* The Dutch runtime doesn't use message 9 here */
    sysmsgd(SM_NONE,"Je legt een $adjective$ $noun$ neer.",objrec);
  else sysmsgd(SM_DROPPED,"$You$ $verb$ $the_n$$noun$.",objrec);
}

/* Message 216, before something worn is moved: the default text is
   either "it" or $n_indir$ depending on the caller. */
static void taking_off_first(int obj,const char *text,
			     parse_rec *nounrec,parse_rec *objrec)
{
  if (it_loc(obj)==LOC_WORN)
    alt_sysmsg(SM_TAKING_OFF_FIRST,text,nounrec,objrec);
}

static void drop_one_of_all(parse_rec *objrec)
{
  drop_obj(objrec->obj);
  drop_msg(objrec);
}

static void v_drop(parse_rec *objrec)
{
  int obj;
  obj=objrec->obj;
  
  if (objrec->info==D_ALL) {
    if (player_contents==0) 
      sysmsgd(SM_DROP_ALL_NONE,"$You$ don't have anything to drop.",objrec);
    else for_each_all(LOC_PLAYER,NULL,drop_one_of_all);
    return;
  }
  if (!it_possess(obj))
    {sysmsgd(SM_DONT_HAVE,"$You$ don't have that.",objrec);return;}
  if (!it_canmove(obj)) {
    sysmsgd(SM_DROP_CANT,"$You're$ not able to $verb$ $the_n$$noun$.",objrec);
    return;
  }
  taking_off_first(obj,"(Taking it off first)",objrec,NULL);
  drop_msg(objrec);
  drop_obj(obj);
}

/* What WEAR ALL tries to put on; what turns out not to fit still counts */
static rbool is_wearable(int obj)
{
  return noun[obj-first_noun].location!=LOC_WORN && visible(obj)
    && noun[obj-first_noun].wearable;
}

static void wear_one_of_all(parse_rec *objrec)
{
  if (!can_wear(objrec)) return;
  it_move(objrec->obj,LOC_WORN);
  sysmsgd(SM_WEAR_DONE,"$You$ put on $the_n$$adjective$ $noun$.",objrec);
}

static void v_wear(parse_rec *objrec)
{
  int obj;

  obj=objrec->obj;
  if (objrec->info==D_ALL) {
    if (for_each_all(0,is_wearable,wear_one_of_all)==0)
      sysmsgd(SM_WEAR_ALL_NONE,
	      "There doesn't seem to be anything $you$ can wear here.",
	      objrec);
    return;
  }
  if (!tnoun(obj) || !noun[obj-first_noun].wearable) {
    sysmsgd( tcreat(obj) ? (creature[obj-first_creat].hostile ? SM_WEAR_HOSTILE
			    : SM_WEAR_CREATURE) : SM_WEAR_CANT,
	    "$You$ can't wear that.",objrec);
    return;
  }
  if (it_loc(obj)==LOC_WORN)
    {sysmsgd(SM_WEAR_ALREADY,
	     "$You$ $are$ already wearing $the_n$$noun$.",objrec);return;}
  if (!can_wear(objrec)) return;
  sysmsgd(SM_WEAR_DONE,"$You$ put on $the_n$$noun$.",objrec);
  it_move(obj,LOC_WORN);
}

/* The unlock argument of do_lock() and v_lock() */
enum { DO_LOCK=0, DO_UNLOCK=1 };

/* Why nounrec can't be locked or unlocked with objrec: the number of the
   message that says so, with its default in *text; 0 if it can. */
static int lock_refusal(rbool unlock,parse_rec *nounrec,parse_rec *objrec,
			const char **text)
{
  int dob, iob;
  rbool is_door;

  dob=p_obj(nounrec);
  iob=p_obj(objrec);
  is_door=it_door(dob,nounrec->noun);

  if (is_door && unlock!=room[loc].locked_door) {
    /* That is, trying to unlock an unlocked door, or lock a locked one. */
    *text=unlock
      ? "There doesn't seem to be any door here that need unlocking."
      : "The door is already locked.";
    return unlock ? SM_UNLOCK_DOOR_ALREADY : SM_LOCK_DOOR_ALREADY;
  }
  if (!it_lockable(dob,nounrec->noun)) {
    *text="$The_n$$noun$ can't be $verb$ed.";
    return unlock ? SM_UNLOCK_CANT : SM_LOCK_CANT;
  }
  if (tnoun(dob) && noun[dob-first_noun].closable && it_open(dob)) {
    *text=unlock ? "$The_n$$noun$ $n_is$ already open!"
      : "$You$ will need to close $the_n$$noun$ first.";
    return unlock ? SM_UNLOCK_IS_OPEN : SM_LOCK_IS_OPEN;
  }
  if (it_locked(dob,nounrec->noun)!=unlock) {
    *text="$The_n$$noun$ $n_is$ already $verb$ed";
    return unlock ? SM_UNLOCK_ALREADY : SM_LOCK_ALREADY;
  }
  if (is_door || dob<0) { /* i.e. a door */
    *text="$You$ try to $verb$ $the_n$$noun$, but fail.";
    return unlock ? SM_UNLOCK_DOOR_CANT : SM_LOCK_DOOR_CANT;
  }
  if (iob==0) {
    *text="$You$ will need to use something to do that.";
    return unlock ? SM_UNLOCK_NO_KEY : SM_LOCK_NO_KEY;
  }
  if (!player_has(iob)) {
    *text="$You$ don't have $the_o$$object$.";
    return unlock ? SM_UNLOCK_DONT_HAVE_KEY : SM_LOCK_DONT_HAVE_KEY;
  }
  if (!matchclass(iob,noun[dob-first_noun].key)) {
    *text="$The_o$$object$ doesn't fit.";
    if (!unlock) return SM_LOCK_WRONG_KEY;
    return vb==VERB_OPEN ? SM_OPEN_WRONG_KEY : SM_UNLOCK_WRONG_KEY;
  }
  return 0;
}

static rbool do_lock(rbool unlock,parse_rec *nounrec,parse_rec *objrec)
{
  int msgid;
  const char *text=NULL;

  msgid=lock_refusal(unlock,nounrec,objrec,&text);
  if (msgid!=0) {
    alt_sysmsg(msgid,text,nounrec,objrec);
    return 0;
  }
  noun[p_obj(nounrec)-first_noun].locked=!unlock;
  return 1;
}

static void v_lock(rbool unlock,parse_rec *nounrec,parse_rec *objrec)
{
  if (!do_lock(unlock,nounrec,objrec)) return;
 /* Need to fix these messages: */
  alt_sysmsg( (unlock ? SM_UNLOCK_DONE : SM_LOCK_DONE), 
	      "$You$ $verb$ $the_n$$noun$ with $the_o$$object$.",
	      nounrec,objrec);
}

static void v_open(parse_rec *nounrec,parse_rec *objrec)
/* OPEN ... WITH ... */
{
  int dnoun;
  int dob,iob;

  dob=p_obj(nounrec);
  iob=p_obj(objrec);

  dnoun=dob-first_noun;
  if (it_door(dob,nounrec->noun)) {
    if (room[loc].locked_door)
      alt_sysmsg(SM_OPEN_DOOR_LOCKED,"$The_n$$noun$ $n_is$ locked.",
		 nounrec,objrec);
    else 
      alt_sysmsg(SM_OPEN_DOOR_ALREADY,"$The_n$$noun$ $n_is$ already open.",
		 nounrec,objrec);
    return;
  }
  if (it_open(dob)) {
    alt_sysmsg(SM_OPEN_ALREADY,
	       "$The_n$$noun$ $n_is$ already open.",nounrec,objrec);  
    return;
  }
  if (!tnoun(dob) || !noun[dnoun].closable) {
    alt_sysmsg(SM_OPEN_CANT,"$You$ can't open $the_n$$noun$.",nounrec,objrec); 
    return;
  }
  if (iob!=0)  /* Need to do unlock action */
    {
      if (!do_lock(DO_UNLOCK,nounrec,objrec)) return;
      /* If something goes wrong, return */
    }
  if (noun[dnoun].lockable && noun[dnoun].locked) {
    alt_sysmsg(SM_OPEN_LOCKED,"It is locked.",nounrec,objrec);
    return;
    }
  noun[dnoun].open=1;
  if (iob!=0)   /* Obviously these messages need improvement */
    alt_sysmsg(SM_OPEN_WITH_DONE,
	       "$You$ have opened $the_n$$noun$ with $the_o$$object$.",
	   nounrec,objrec);
  else alt_sysmsg(SM_OPEN_DONE,
		  "$You$ have opened $the_n$$noun$.",nounrec,objrec);
  if (noun[dnoun].contents!=0)
    alt_sysmsg(SM_OPEN_CONTENTS,
	       "Inside, $you$ see the following:",nounrec,objrec);
  print_contents(dob,1);
}

static void v_close(parse_rec *nounrec)
{
  int dob;
  dob=nounrec->obj;

  if (it_door(dob,nounrec->noun)) {
    if (room[loc].locked_door)
      sysmsgd(SM_CLOSE_DOOR_ALREADY,"The door is already closed.",nounrec);
    else
      sysmsgd(SM_CLOSE_DOOR_CANT,"That apparently can't be closed.",nounrec);
    return;
  }
  if (!it_open(dob)) {
    sysmsgd(SM_CLOSE_ALREADY,"$The_n$$noun$ $n_is$ already closed.",nounrec);
    return;
  }
  if (!tnoun(dob) || !noun[dob-first_noun].closable) {
    sysmsgd(SM_CLOSE_CANT,"$You$ can't close $the_n$$noun$.",nounrec);
    return;
  }
  noun[dob-first_noun].open=0;
  sysmsgd(SM_CLOSE_DONE,"$You$ have closed $the_n$$noun$.",nounrec);
}


static void v_light(int newstate,parse_rec *nounrec)
{
  int dob;
  dob=p_obj(nounrec);

  if (!tnoun(dob) || !noun[dob-first_noun].light) {
    sysmsgd(newstate ? SM_LIGHT_CANT : SM_EXTINGUISH_CANT,
	    "$You$ can't $verb$ $the_n$$noun$.",nounrec);
    return;
    }
  dob-=first_noun;
  if (noun[dob].on==newstate) {
    if (newstate)
      sysmsgd(SM_LIGHT_ALREADY,"$The_n$$noun$ $n_is$ already lit.",nounrec);
    else sysmsgd(SM_EXTINGUISH_ALREADY,
          "$The_n$$noun$ $n_is$n't lit, so $you$ can't extinguish $n_indir$",
	  nounrec);
    return;
  }
  noun[dob].on=newstate;
  if (newstate) sysmsgd(SM_LIGHT_DONE,"$The_n$$noun$ $n_is$ now lit.",nounrec);
  else sysmsgd(SM_EXTINGUISH_DONE,
	       "$The_n$$noun$ $n_is$ no longer lit.",nounrec);
}

static void v_turn(word prp, parse_rec *nounrec)
{
  int newstate;  /* 1=on, 0=off */
  int dob;
  dob=p_obj(nounrec);

  newstate=(prp==ext_code[won]); /* ON or OFF ? */
  if (!it_turnable(dob) && !nounattr(dob,light)) {
    sysmsgd(newstate ? SM_TURN_ON_CANT : SM_TURN_OFF_CANT,
	    "$You$ can't turn $the_n$$noun$ $prep$.",nounrec);
    return;
  }
  if (matchclass(dob,room[loc].key)) { /* SPECIAL triggered */    
    v_go(VERB_SPECIAL);
    return;
  }
  if (!tnoun(dob)) { /* This should be redundant */
    writeln("INTERNAL ERROR: Non-noun turn on/off not supported");
    return;
  }
  dob-=first_noun;
  if (noun[dob].on==newstate) {
    sysmsgd(newstate ? SM_TURN_ON_ALREADY : SM_TURN_OFF_ALREADY,
	    "$The_n$$noun$ $n_is$ already $prep$.",
	    nounrec);
    return;
  }
  noun[dob].on=newstate;
  sysmsgd(newstate ? SM_TURN_ON_DONE : SM_TURN_OFF_DONE,
	  "$The_n$$noun$ $n_is$ now $prep$.",nounrec);
}



/* Fire wep: print why not and return 0, or use up a shot. */
static rbool fire_weapon(int wep,parse_rec *targrec,parse_rec *weprec)
{
  if (wep==0) {
    sysmsgd(SM_SHOOT_NO_WEAPON,
	    "It's not clear what $you$ want to $verb$ with.",targrec);
    return 0;
  }
  if (!tnoun(wep) || !noun[wep-first_noun].shootable) {
    alt_sysmsg(it_isweapon(wep) ? SM_SHOOT_NOT_SHOOTABLE : SM_SHOOT_NOT_WEAPON,
	       "$The_o$$object$ doesn't seem to be able to fire.",
	       targrec,weprec);
    return 0;
  }
  if (noun[wep-first_noun].num_shots<=0) {
    alt_sysmsg(SM_SHOOT_NO_AMMO,"$The_o$$object$ $o_is$ out of ammunition.",
	       targrec,weprec);
    return 0;
  }
  noun[wep-first_noun].num_shots--;
  return 1;
}

/* The weapon is the one that kills targ */
static void attack_kills(rbool missile,parse_rec *targrec,parse_rec *weprec)
{
  int targ=targrec->obj;
  rbool hostile=creature[targ-first_creat].hostile;

  if (missile)
    alt_sysmsg(hostile ? SM_SHOOT_KILLS_HOSTILE : SM_SHOOT_KILLS,
	       "$You$ shoot $the_n$$noun$; "
	       "$n_pro$ vanishes in a cloud of red smoke.",
	       targrec,weprec);
  else
    alt_sysmsg(hostile ? SM_ATTACK_KILLS_HOSTILE : SM_ATTACK_KILLS,
	       "$You$ kill $the_o$$object$; "
	       "$o_pro$ vanishes in a cloud of red smoke.",
	       weprec,targrec);
  it_destroy(targ);
  if (!missile) drop_obj(weprec->obj);
}

/* It is some other weapon, which is lost or dropped unless it was fired */
static void attack_fails(rbool missile,parse_rec *targrec,parse_rec *weprec)
{
  int wep=weprec->obj;
  rbool hostile=creature[targrec->obj-first_creat].hostile;

  if (missile) {
    alt_sysmsg(hostile ? SM_SHOOT_FAILS_HOSTILE : SM_SHOOT_FAILS,
	       "$You$ fire at $the_n$$noun$ with $the_o$$object$, but $your$ "
	       "shots don't seem to have any effect.",targrec,weprec);
    return;
  }
  if (hostile)
    alt_sysmsg(SM_ATTACK_HOSTILE,NULL,weprec,targrec); /* Preliminary message */
  if (noun[wep-first_noun].drinkable) {  /* i.e. a liquid */
    alt_sysmsg(hostile ? SM_SPLASH_HOSTILE : SM_SPLASH,
	       "$You$ splash $the_o$$object$ with "
	       "$the_n$$noun$, but the liquid quickly evaporates "
	       "without noticeable effect.",weprec,targrec);
    it_destroy(wep);
  } else {
    alt_sysmsg(hostile ? SM_ATTACK_FAILS_HOSTILE : SM_ATTACK_FAILS,
	       "$You$ strike at $the_o$$object$ with $the_n$$noun$, "
	       "but $your$ weapon bounces off of $o_indir$ harmlessly",
	       weprec,targrec);
    drop_obj(wep);
  }
}

/* A hostile creature puts up with only so many failed attacks */
static void counterattack(parse_rec *targrec,parse_rec *weprec)
{
  creat_rec *targ=&creature[targrec->obj-first_creat];

  if (!targ->hostile || ++targ->counter<targ->threshold) return;
  alt_sysmsg(SM_COUNTERATTACK,
	     "$The_n$$noun$ counterattacks! $N_pro$ fights "
	     "viciously and $you$ $are$ unable to defend $your$self "
	     "against $n_indir$.",targrec,weprec);
  deadflag=1;
}

static void v_attack(uchar missile,parse_rec *targrec,parse_rec *weprec)
/* Missile=1 if actually firing a weapon. */
{
  int targ, wep;
  targ=targrec->obj;
  wep=weprec->obj;

  /* The following fix really belongs in the parser, but it might
     break some games to do this translation before running metacommands */
  if (missile && targ==0)  /* SHOOT <target> */
    if (!tnoun(wep) || !noun[wep-first_noun].shootable)
      {targ=wep; targrec=weprec; wep=0;}

  curr_creat_rec=targrec;  /* So error messages will print properly */
  if (wep>0 && !player_has(wep)) {
    alt_sysmsg(SM_GETTING_WEAPON_FIRST,
	       "(Getting $the_o$$object$ first)",targrec,weprec);
    if (!v_get(weprec)) return;
  }
  if ((targ>0 && !tcreat(targ)) || targ<0) {
    alt_sysmsg(missile ? SM_SHOOT_NOT_CREATURE : SM_ATTACK_NOT_CREATURE,
	       "It only makes sense to attack living things.",
	       targrec,weprec);
    return;
    }
  if (missile && !fire_weapon(wep,targrec,weprec)) return;

  if (targ==0) {
    if (missile)
      alt_sysmsg(SM_SHOOT_AIR,"$You$ fire a shot into the air.",NULL,weprec);
    else
      alt_sysmsg(SM_ATTACK_WHAT,"Attack what???",NULL,weprec);
    return;
  }
  if (wep==0) {  /* and !missile, but that's taken care of above */
    sysmsgd(creature[targ-first_creat].hostile ? SM_BARE_HANDS_HOSTILE : SM_BARE_HANDS,
	   "$You$ attack $the_n$$noun$ with $your$ bare hands, but $n_pro$ "
	   "evades $your$ attack.",targrec);
    return;
  }
  if (matchclass(wep,creature[targ-first_creat].weapon))
    attack_kills(missile,targrec,weprec);
  else {
    attack_fails(missile,targrec,weprec);
    counterattack(targrec,weprec);
  }
}   

/* Whether prp puts one thing inside another, rather than beside it */
static rbool is_in_prep(word prp)
{
  return prp==ext_code[win] || prp==ext_code[winto]
    || prp==ext_code[winside];
}

/* Why nounrec can't be put prp objrec; as lock_refusal() */
static int put_refusal(parse_rec *nounrec,word prp,parse_rec *objrec,
		       const char **text)
{
  int dob,iob;
  
  dob=p_obj(nounrec);
  iob=p_obj(objrec);

  if (!tnoun(dob)) {
    *text="$You$ can't do that with $the_n$$noun$.";
    return tcreat(dob) ? SM_PUT_A_CREATURE : SM_PUT_NOT_A_NOUN;
  }
  if (!noun[dob-first_noun].movable) {
    *text="$You$ can't move $the_n$$adjective$ $noun$.";
    return SM_PUT_CANT_MOVE;
  }  
  if (tcreat(iob)) {
    *text="$The_o$$object$ doesn't want $n_indir$.";
    return SM_PUT_REFUSED;
  }
  if (!tnoun(iob)) {
    *text="$You$ can't put something $prep$ $the_o$$object$.";
    return SM_PUT_BAD_OBJECT;
  }
  if (dob==iob) {
    *text="$You$ can't put something $prep$ $n_indir$self.";
    return SM_PUT_ON_ITSELF;
  }
  if (!it_open(iob) && is_in_prep(prp)) {
    *text="$The_o$$object$ $o_is$n't open.";
    return SM_PUT_NOT_OPEN;
  }
  if (player_has(iob) && !is_in_prep(prp)) {
    *text="$You$ can't put $the_n$$noun$ $prep$ something that $you$ "
      "$are$ carrying.";
    return is_within(iob,LOC_PLAYER,0) ? SM_PUT_ON_CARRIED : SM_PUT_ON_WORN;
  }
  if (is_in_prep(prp) && check_fit(dob,iob)!=FIT_OK) {
    *text="$You$ can't fit $the_n$$noun$ into $the_o$$object$.";
    return SM_PUT_NO_ROOM;
  }
  return 0;
}

typedef enum {
  PUT_REFUSED,  /* And said why */
  PUT_DROPPED,  /* No place was named, so it was dropped instead, or
		   v_drop() said why not */
  PUT_DONE      /* And nothing said about it yet */
} put_result;

/* Put nounrec prp objrec. A preposition other than IN puts it into
   whatever objrec is in, with a note of what it is next to. */
static put_result put_object(parse_rec *nounrec,word prp,parse_rec *objrec)
{
  static const char taking_off[]="(Taking $n_indir$ off first)";
  int dob,iob,parent,msgid;
  const char *text=NULL;

  dob=p_obj(nounrec);
  iob=p_obj(objrec);

  if (prp==0 || iob==0) {
    v_drop(nounrec);
    return PUT_DROPPED;
  }
  msgid=put_refusal(nounrec,prp,objrec,&text);
  if (msgid!=0) {
    alt_sysmsg(msgid,text,nounrec,objrec);
    return PUT_REFUSED;
  }

  if (is_in_prep(prp)) {
    taking_off_first(dob,taking_off,nounrec,objrec);
    it_move(dob,iob);
    return PUT_DONE;
  }

  parent=it_loc(iob);
  if (!troom(parent)) {
    parse_rec parent_rec;
    make_parserec(parent,&parent_rec);
    if (put_object(nounrec,ext_code[win],&parent_rec)==PUT_REFUSED)
      return PUT_REFUSED;
  }
  else {
    taking_off_first(dob,taking_off,nounrec,objrec);
    drop_obj(dob);
  }
  dob-=first_noun;
  assert(noun[dob].pos_prep==0);  /* moving it should have ensured this */
  noun[dob].pos_prep=prp;
  noun[dob].pos_name=it_name(iob);
  if (iob>0) noun[dob].nearby_noun=iob;
  return PUT_DONE;
}

static void v_put(parse_rec *nounrec,word prp,parse_rec *objrec)
{
  if (put_object(nounrec,prp,objrec)==PUT_DONE)
    alt_sysmsg(SM_PUT_DONE,"$You$ place $the_n$$noun$ $prep$ $the_o$$object$.",
	       nounrec,objrec);
}


/* A liquid thrown at a thing is gone */
static void throw_liquid(int dob,int iob,parse_rec *nounrec,parse_rec *objrec)
{
  if (tnoun(iob) && noun[iob-first_noun].open)
    alt_sysmsg(SM_THROW_LIQUID_INTO,
	       "$You$ throw $the_n$$noun$ into $the_o$$object$, "
	       "but $n_pro$ quickly evaporates.",
	       nounrec,objrec);
  else
    alt_sysmsg(SM_THROW_LIQUID_ON,
	       "$The_n$$noun$ splashes on $the_o$$object$ but "
	       "quickly evaporates.",nounrec,objrec);
  it_destroy(dob);
}

/* Anything else lands inside it, if it is open and there is room, or else
   on the floor */
static void throw_solid(int dob,int iob,parse_rec *nounrec,parse_rec *objrec)
{
  if (!tnoun(iob) || !noun[iob-first_noun].open) {
    alt_sysmsg(SM_THROW_BOUNCES,
	       "$The_n$$noun$ bounces off $the_o$$object$.",
	       nounrec,objrec);
    it_move(dob,first_room+loc);
  } else if (check_fit(dob,iob)!=FIT_OK) {
    alt_sysmsg(SM_THROW_NO_ROOM,
	       "You $verb$ $the_n$$noun$ into $the_o$$object$, "
	       "but there isn't enough room and $n_pro$ falls out.",
	       nounrec,objrec);
    it_move(dob,first_room+loc);
  } else {
    alt_sysmsg(SM_THROW_LANDS_INSIDE,
	       "$The_n$$noun$ lands inside $the_o$$object$.",
	       nounrec,objrec);
    it_move(dob,iob);
  }
}

static void throw_at(parse_rec *nounrec,parse_rec *objrec)
{
  int dob,iob;
  dob=p_obj(nounrec);
  iob=p_obj(objrec);

  if (!noun[dob-first_noun].movable) {
    alt_sysmsg(SM_THROW_CANT_MOVE,
	       "$You$ can't move $the_n$$adjective$ $noun$.",
	       nounrec,objrec);
    return;
  }
  if (tcreat(iob)) {  /* If a creature, treat as an attack */
    v_attack(0,objrec,nounrec);
    return;
  }
  if (dob==iob) {
    alt_sysmsg(SM_THROW_AT_ITSELF,
	       "$You$ can't $verb$ $the_n$$noun$ $prep$ $n_indir$self.",
	       nounrec,objrec);
    return;
  }
  taking_off_first(dob,"(Taking it off first)",nounrec,objrec);
  if (tnoun(dob) && noun[dob-first_noun].drinkable)
    throw_liquid(dob,iob,nounrec,objrec);
  else throw_solid(dob,iob,nounrec,objrec);
}

static void v_throw(parse_rec *nounrec,word prp,parse_rec *objrec)
/* at, to, in, into, across, inside */
{
  if (!player_has(nounrec->obj)) {
     alt_sysmsg(SM_DONT_HAVE,"$You$ don't have $the_n$$noun$.",nounrec,objrec);
     return;
  }
  if (prp==0) v_drop(nounrec);
  else if (prp==ext_code[wat]) throw_at(nounrec,objrec);
  else v_put(nounrec,prp,objrec);
}



void v_inventory(void) 
{
  if (player_contents!=0) {
    sysmsg(SM_CARRYING,"$You're$ carrying:");
    print_contents(LOC_PLAYER,1);   /* ind_lev=1 */
  } else sysmsg(SM_EMPTY_HANDED,"$You$ $are$ empty-handed.");    
  if (player_worn!=0) {
    sysmsg(SM_WEARING,"$You're$ wearing:");
    print_contents(LOC_WORN,1);
  }
}	





static void v_quit(void)
{
  sysmsg(SM_QUIT_ASK,"Are you sure you want to quit?");
  if (yesno("")) {
    sysmsg(SM_QUIT_DONE,NULL);
    quitflag=1;
  }
}

void v_listexit(void)
{
  int i, j,k;

  if (!islit()) {
    sysmsg(SM_LISTEXIT_DARK,"It is too dark to see anything.");return;}
  j=k=0;
  for(i=0;i<NUM_DIRS;i++)
    if (room[loc].path[i]!=0) k++;
  if (k==0) 
    sysmsg(SM_NO_EXITS,"There are no immediately visible exits.");
  else {
    sysmsg(SM_EXITS,"There are exits to");
    for(i=0;i<NUM_DIRS;i++)
      if (room[loc].path[i]!=0) {
	j++;
	if (j>1) writestr(", ");
	if (!dutch_agt) {
	  if (j>1 && j==k) writestr("or ");
	  if (i<8) writestr("the ");
	}
	writestr(lang->directions[i]);
      }
    writeln(".");
  }
}


static void v_yell(void)
{
  sysmsg(SM_YELL,"YAAAAEEEEEEEEOOOOOOUUUUUAAAAHHHHHH!!!!!");
}



/* ------------------------------------------------------------------- */
/*  VERB EXECUTION AND GRAMMER CHECKING */


/* verb_info.flags */
enum {
  VI_ALL=1,     /* Takes ALL as its noun */
  VI_DOOR=2,    /* The door of a room will do as its noun */
  VI_SESSION=4  /* Acts on the session: not repeated by AGAIN, nor UNDOne */
};

/* What checkgram, verify_scope and run_system_verb need to know about the
   built-in verbs.  A message number of 0 stands for the general message
   named beside it. */
typedef struct {
  uchar flags;
  int bad_prep;       /* SM_BAD_PREP */
  int no_all;         /* SM_NO_ALL */
  int not_here;       /* SM_NOUN_NOT_HERE */
  int obj_not_here;   /* SM_OBJECT_NOT_HERE */
} verb_info;

static const verb_info verb_table[BASE_VERB]={
  [VERB_THROW]={.bad_prep=SM_THROW_BAD_PREP},
  [VERB_OPEN]={.flags=VI_DOOR, .bad_prep=SM_OPEN_BAD_PREP,
	       .not_here=SM_OPEN_NOT_HERE,
	       .obj_not_here=SM_OPEN_KEY_NOT_HERE},
  [VERB_CLOSE]={.flags=VI_DOOR, .not_here=SM_CLOSE_NOT_HERE},
  [VERB_LOCK]={.flags=VI_DOOR, .bad_prep=SM_LOCK_BAD_PREP},
  [VERB_UNLOCK]={.flags=VI_DOOR, .obj_not_here=SM_UNLOCK_KEY_NOT_HERE},
  [VERB_PUT]={.flags=VI_DOOR, .not_here=SM_PUT_NOT_HERE},
  [VERB_READ]={.flags=VI_DOOR, .not_here=SM_READ_NOT_HERE},
  [VERB_DRINK]={.flags=VI_DOOR, .not_here=SM_DRINK_NOT_HERE},
  [VERB_CHANGE_LOCATIONS]={.flags=VI_DOOR, .not_here=SM_CHANGE_NOT_HERE},
  [VERB_TELL]={.no_all=SM_TELL_NO_ALL},
  [VERB_ASK]={.no_all=SM_ASK_NO_ALL},
  [VERB_GET]={.flags=VI_ALL|VI_DOOR, .not_here=SM_GET_NOT_HERE},
  [VERB_DROP]={.flags=VI_ALL},
  [VERB_WEAR]={.flags=VI_ALL},
  [VERB_REMOVE]={.flags=VI_ALL},
  [VERB_QUIT]={.flags=VI_SESSION},
  [VERB_BRIEF]={.flags=VI_SESSION},
  [VERB_VERBOSE]={.flags=VI_SESSION},
  [VERB_SAVE]={.flags=VI_SESSION},
  [VERB_RESTORE]={.flags=VI_SESSION},
  [VERB_SCRIPT]={.flags=VI_SESSION},
  [VERB_UNSCRIPT]={.flags=VI_SESSION},
  [VERB_RESTART]={.flags=VI_SESSION},
  [VERB_NOTIFY]={.flags=VI_SESSION}
};

/* The row for v, which may be a verb of the game's own */
static const verb_info *get_verb_info(int v)
{
  static const verb_info no_info={0,0,0,0,0};
  return (v>=0 && v<BASE_VERB) ? &verb_table[v] : &no_info;
}

/* A verb's own message, or the general one */
static int verb_msg(int own, int general)
{
  return own ? own : general;
}

/* Whether the grammar of the command is one the verb takes; if not, it
   says why. */
static rbool checkgram(int v,int dob,word prp, int iob, redir_kind redirected)
{
  int i;
  rbool lax;

  /* We turn off certain sorts of grammar checking if either PURE_GRAMMAR
     is set or there has been signicant redirection. */
  lax=PURE_GRAMMAR || redirected==REDIR_NARROWED;

 /* First of all, no constraints on dummy_verb grammer */
  if (v>=BASE_VERB && v<verb_count()) return 1;
     
  if (!(verbflag[v]&VERB_TAKEOBJ) 
      && (dob!=0 || iob!=0 || prp>0)) 
    {
      if (lax) return 1; /* Original AGT doesn't check this. */
      sysmsg(SM_TAKES_NO_NOUN,"$Verb$ doesn't take an object.");
      return 0;}

  /* Now verify prepositons. If PURE_GRAMMAR is set, we don't
     check prepositions unless the verb actually accepts at least one.
     (this reflects the behavior of the original AGT interpreters). */
  /* The classic runtimes' Push looks at neither the preposition nor its
     object (AGT 1.7 SPECIALS.PA4), so PUSH BEHIND TREE is PUSH TREE:
     Two Ways' own solution opens its hidden path with LOOK BEHIND TREE,
     LOOK being a room synonym of PUSH there. */
  if (prp>0 && v==VERB_PUSH && agt_is_classic() && PURE_GRAMMAR) prp=0;
  if (prp>0 && !(lax && syntbl[preplist[v]]==0)) 
      {
	for(i=preplist[v];syntbl[i]!=0 && syntbl[i]!=prp;i++);
	if (syntbl[i]!=prp) { 
	  sysmsg(verb_msg(get_verb_info(v)->bad_prep,SM_BAD_PREP),
		 "$Verb$ doesn't take $prep$ as a preposition.");
	  return 0;
	}
  }
  if (iob==ALL_MARK) {
    sysmsg(SM_NO_ALL_AS_OBJECT,
	   "You can't use ALL as an indirect object");return 0;}
  if (dob==ALL_MARK && !(get_verb_info(v)->flags & VI_ALL)) {
    sysmsg(verb_msg(get_verb_info(v)->no_all,SM_NO_ALL),
	   "You can't use ALL with '$verb$'.");
    return 0;
  }
  return 1;
}


static rbool verify_scope(int v,parse_rec *nounrec,
			 word prp, parse_rec *objrec)
     /* This checks to make sure that all of the objects are present */
{
  int dob,iob;
  const verb_info *vi=get_verb_info(v);
  dob=nounrec->obj; iob=objrec->obj;

  if (!(verbflag[v]&VERB_TAKEOBJ)) return 1;
      /* No objects (and we've already checked the grammar in 
	 a previous routine) */

  if (v==VERB_TELL || v==VERB_ASK)  /* TELL, ASK */
    return 1;  /* These verbs handle this themselves */

  if (dob==0) {    
    sysmsg(SM_NO_NOUN,"What do $you$ want to $verb$?");
    return 0;
  }
  if (dob!=ALL_MARK && !genvisible(nounrec) 
      && !(it_door(dob,nounrec->noun) &&  /* DOOR object handling */
	   (vi->flags & VI_DOOR))) {
    sysmsg(verb_msg(vi->not_here,SM_NOUN_NOT_HERE),
	   "$You$ don't see any $noun$ here.");
    return 0;
  }

  if (prp!=0 && v!=VERB_TURN) { /* TURN takes ON|OFF */
    if (iob==0) {
      sysmsg(v==VERB_PUT ? SM_PUT_NO_OBJECT : SM_NO_OBJECT,
	     "What do $you$ want to $verb$ $the_n$$noun$ $prep$?");
      return 0;
    }
    if (iob==-ext_code[wdoor]) {
      sysmsg(SM_DOOR_AS_OBJECT,"You can't $verb$ $prep$ $the_o$$object$.");
      return 0;
    }
    if (iob!=ALL_MARK && !genvisible(objrec)) {
      sysmsg(verb_msg(vi->obj_not_here,SM_OBJECT_NOT_HERE),
	     "$You$ don't see any $object$ here.");
      return 0;
    }
  }
  return 1;
}


/* AGT 1.7 run.pas, Check_If_Here (animate.pa4): once the game's own
   commands have declined the turn, and before any built-in verb or the
   refusal of an unknown one, the classic runtimes turn away a noun or
   object that is not in the room, carried or worn.  RUN.EXE 1.35 says
   this for EXAMINE, GET, PUT x IN y, ASK and the game's own verbs
   alike.  DOOR is let through, as are words that name no noun. */
static rbool classic_absent(parse_rec *rec)
{
  int obj=rec->obj;
  char buff[200];
  const char *name;

  if (obj<=0 || !(tnoun(obj) || tcreat(obj)) || visible(obj)) return 0;
  name=dict[it_name(obj)];
  if (strcasecmp(name,"door")==0 || strcasecmp(name,"doors")==0) return 0;
  if (aver==AGTCOS) {
    /* The Cosmoserve and Shades of Gray runtimes word it their own way */
    writeln("Not sure what you're referring to...");
    return 1;
  }
  snprintf(buff,sizeof(buff),"What %s?  There %s no %s here.",name,
	   (tnoun(obj) && it_plur(obj)) ? "are" : "is",name);
  writeln(buff);
  return 1;
}

static rbool classic_check_if_here(parse_rec *nounrec, parse_rec *objrec)
{
  if (!agt_is_classic_runtime()) return 1;
  if (classic_absent(nounrec)) return 0;
  if (classic_absent(objrec)) return 0;
  return 1;
}


static void exec_verb_info(void)
{
  char *a,*b,*c;
  char buff[200];

  a=objname(dobj);
  b=objname(iobj);
  c=objname(actor);
  snprintf(buff,sizeof(buff),"\t\t]]%s, %s %s(%ld) %s %s(%ld)",c,dict[ syntbl[auxsyn[vb]] ],
	 a, dobj_rec->num, prep==0 ? "->" : dict[prep], b, iobj_rec->num);
  writeln(buff);
  rfree(a);rfree(b);rfree(c);
}


/* Returns true if the turn is done. */
static rbool metacommand_cycle(int save_vb, redir_kind *redirected)
{
     if (!have_meta) return 0;


     /* Now check metacommands */     
     if (DEBUG_AGT_CMD)
       debugout("*** Scanning: ANY metacommands ****\n");
     /* ANY metacommands: */
     clear_stack();
     if ((PURE_METAVERB || !was_metaverb) 
	 && META_END_TURN==scan_metacommand(0,VERB_ANY,0,0,0,NULL,debug_any))
       return 1;

     vb=save_vb;     
     actor_in_scope|=visible(actor); /* Set up for ActorWasPresent */

     if (META_END_TURN==scan_anybody_first(vb,dobj,prep,iobj,1))
       return 1;

     clear_stack();
     if (DEBUG_AGT_CMD)
       debugout("*** Scanning: VERB metacommands ****\n");
     /* Normal treatment */
     if (META_END_TURN==scan_metacommand(actor,vb,dobj,prep,iobj,redirected,1))
       return 1;
     /* Note that scan_metacommand will change the -global- copy of vb if a 
	RedirectTo occurs. */ 
     
     return 0;
}



/* A verb with no built-in action that no command handled */
static void no_builtin_action(void)
{
  if (agt_is_classic_runtime()) {
    /* AGT 1.7 execute.pa4: ask for a noun, or refuse the one given */
    if (dobj==0) writeln("You need to specify a noun!");
    else if (agt_is_soggy_runtime())
      writeln("Better try something else...");
    else writeln("Sorry, you can't do that....");
  } else sysmsg(SM_CANT_DO_THAT,"Don't know how to $verb$ here...");
}

/* exec_verb's object swap: a command with an indirect object but no
   direct one runs its metacommands with the indirect object as NOUN.
   Returns true if it swapped. */
static rbool swap_iobj_to_dobj(void)
{
  if (dobj==0 && dobj_rec->info!=D_NUM && iobj!=0) {
    dobj=iobj;
    rfree(dobj_rec);
    dobj_rec=copy_parserec(iobj_rec);
    return 1;
  }
  return 0;
}


/* UNDO: put back the state from before the last line of commands.
   Returns false, having said why, if it could not. */
rbool v_undo(void)
{
  if (undo_state==NULL) {
    writeln("There is insufficient memory to support UNDO");
    return 0;
  }
  if (can_undo==0) {
    if (newlife_flag)
      writeln("You can't UNDO on the first turn.");
    else writeln("You can only UNDO one turn.");
    return 0;
  }
  writeln("");
  writeln("UNDOing a turn...");
  can_undo=0;
  putstate(undo_state);
  set_statline();
  return 1;
}


/* What run_system_verb did */
enum { SYSVERB_NONE, SYSVERB_DONE, SYSVERB_PENDING };

/* The interpreter's own verbs, which act on the session rather than the
   game: SYSVERB_NONE if vb is not one of them, SYSVERB_PENDING if
   RESTORE or RESTART is to happen once the command returns. */
static int run_system_verb(void)
{
  if (get_verb_info(vb)->flags & VI_SESSION) cmd_saveable=0;

  switch(vb) {
	case VERB_QUIT: v_quit();break;
	case VERB_BRIEF: verboseflag=0;  /* BRIEF */
        writeln(
	   "[Now in BRIEF mode (room descriptions will only be printed"
		  " when they are entered the first time)]");
	  break;
	case VERB_VERBOSE:
	  verboseflag=1;v_look();  /* VERBOSE */
	  writeln("[Now in VERBOSE mode (room descriptions will be"
		  " printed every time you enter a room)]");
	  break;
	case VERB_SAVE: savegame();break;
	case VERB_RESTORE: pending=PENDING_RESTORE; return SYSVERB_PENDING;
	case VERB_SCRIPT: script(1);break;
	case VERB_UNSCRIPT: script(0);break;
	case VERB_INSTRUCTIONS:         /* INSTRUCTIONS */
	  agt_clrscr();
	  print_instructions(hold_fc); 
	  close_ins_file();
	  break;
	case VERB_RESTART: /* RESTART */
	  if (restart_state==NULL) 
	   writeln("Sorry, too little memory to support RESTART.");
	  else {pending=PENDING_RESTART;return SYSVERB_PENDING;}
	  break;
	case VERB_NOTIFY:    /* NOTIFY */
	  notify_flag=!notify_flag; 
	  if (notify_flag) writeln("Score notification is now on.");
	 else writeln("Score notification is now off."); break; 
	case VERB_LISTEXIT_ON: listexit_flag=1;
	  writeln("[LISTEXIT mode on: room exits will be listed.]");
	  break; /* LISTEXIT ON */
	case VERB_LISTEXIT_OFF: listexit_flag=0;
	  writeln("[LISTEXIT mode off: room exits will not be listed.]");
	  break; 
	case VERB_AGILDEBUG:  /* AGILDEBUG */
	  if (debug_mode) get_debugcmd();
	  else writeln("Nice try.");
	  break;
	case VERB_LOG: /* LOG, LOG ON */
	  logon();break;
	case VERB_LOGOFF: /* LOG OFF */
	  if (logflag&LOG_REPLAYING) break; /* We're replaying; ignore. */
	  if (logflag&LOG_WRITING) close_pfile(log_out,AGT_LOG_WRITE);
	  logflag=0;break;
	case VERB_REPLAY: /* REPLAY n */
	  fast_replay=0;
	  replay(dobj_rec->num);break;
	case VERB_REPLAY_STEP: /* REPLAY STEP */
	  fast_replay=0;
	  replay(-1);break;
      case VERB_REPLAY_FAST: /* REPLAY FAST */
	  fast_replay=1;
	  replay(0); break;
	case VERB_MENU: /* MENU */
	  if (verbmenu==NULL) {
	    writeln("Sorry, but menus are not supported by this game.");
	    menu_mode=0;
	    break;
	  }
	  if (freeze_mode) {
	    writeln("Sorry, but that is not allowed.");
	    break;
	  }
	  menu_mode=!menu_mode;
	  break;
	case VERB_SOUND_ON: /* SOUND ON */
	  musiccmd(MUSIC_SOUND_ON,0);break;
	case VERB_SOUND_OFF: /* SOUND OFF */
	  musiccmd(MUSIC_SOUND_OFF,0);break;
      case VERB_INTRODUCTION:  /* INTRO */
	  agt_clrscr();
	  print_descr(intro_ptr,1);
	  break;
	default:
	  return SYSVERB_NONE;
  }
  return SYSVERB_DONE;
}


/* exec_verb's built-in dispatch, once no metacommand has ended the turn:
   grammar and scope checks, then the verb.  Returns false if the turn
   stops here, with no end-of-turn processing. */
static rbool run_builtin_verb(rbool objswap, redir_kind redirected)
{
  if (!classic_check_if_here(dobj_rec,iobj_rec)) return 0;
  /* Execute normal verbs: check grammer and then call */
  if (!objswap) 
    {if (!checkgram(vb,dobj,prep,iobj,redirected)) return 0;}
  else if (!checkgram(vb,0,prep,iobj,redirected)) return 0;

  if (!verify_scope(vb,dobj_rec,prep,iobj_rec)) return 0;

  if (is_direction_verb(vb) && vb!=VERB_SPECIAL) v_go(vb);
  else switch(vb) {
	
	case VERB_THROW: v_throw(dobj_rec,prep,iobj_rec);break;
	case VERB_PUT: v_put(dobj_rec,prep,iobj_rec);break;

     /* _with_ verbs */
	case VERB_OPEN: v_open(dobj_rec,iobj_rec);break;
	case VERB_CLOSE: v_close(dobj_rec);break;
	case VERB_LOCK: v_lock(DO_LOCK,dobj_rec,iobj_rec);break;
	case VERB_UNLOCK: v_lock(DO_UNLOCK,dobj_rec,iobj_rec);break;
	case VERB_PUSH: v_noun(NV_PUSH,dobj_rec);break; /* Ignore indir object*/

	case VERB_ATTACK: v_attack(0,dobj_rec,iobj_rec);break;
	case VERB_FIRE: 
	  if (prep==ext_code[wwith])
	    v_attack(1,dobj_rec,iobj_rec); /* SHOOT WITH */
	  else 
	    v_attack(1,iobj_rec,dobj_rec); /* SHOOT AT */
	  break;

     /* _about_ verbs */
	case VERB_TELL: v_talk(TALK_TELL,dobj_rec,iobj_rec);break;
	case VERB_ASK: v_talk(TALK_ASK,dobj_rec,iobj_rec);break;	  

	case VERB_YELL: v_yell();break;
	case VERB_WAIT: 
	  sysmsg(SM_TIME_PASSES,"Time passes...");
	  break;            /* wait */
	case VERB_MAGIC_WORD: v_go(VERB_SPECIAL);break;  /* magic_word */

      /* case VERB_LOOK: v_look();break;  -- this is moved up above */

	case VERB_HELP: runptr(loc,help_ptr,"Sorry, you're on your own here.",
			SM_NO_HELP,NULL,NULL);
	  break;   /* HELP */
	case VERB_INVENTORY: v_inventory();break;
	case VERB_VIEW: v_view(dobj_rec); break;  /* VIEW */
	case VERB_TURN:
	  if (prep>0) 
	    v_turn(prep,dobj_rec); /* TURN ON|OFF */
	  else 
	    v_noun(NV_TURN,dobj_rec);
	  break;
	case VERB_EXAMINE: v_examine(dobj_rec);break;
	case VERB_READ: v_read(dobj_rec);break;
	case VERB_EAT: v_eat(EAT_EAT,dobj_rec);break;
	case VERB_DRINK: v_eat(EAT_DRINK,dobj_rec);break;
	case VERB_PULL: v_noun(NV_PULL,dobj_rec);break;
	case VERB_PLAY: v_noun(NV_PLAY,dobj_rec);break;
	case VERB_LIGHT: v_light(1,dobj_rec);break;   /* LIGHT */
	case VERB_EXTINGUISH: v_light(0,dobj_rec);break;   /* EXTINGUISH */
	case VERB_CHANGE_LOCATIONS: v_noun(NV_CHANGE_LOCATIONS,dobj_rec);break;

	case VERB_WEAR: v_wear(dobj_rec);break;
	case VERB_GET: v_get(dobj_rec);break;    /* ? */
	case VERB_REMOVE: v_remove(dobj_rec);break;
	case VERB_DROP: v_drop(dobj_rec);break;

      case VERB_LOOK: v_look();break;
	case VERB_SCORE: print_score();break;
	  /* case VERB_SHOW:  SHOW --> default message */
      case VERB_LIST: 
	case VERB_LISTEXIT: v_listexit();break;
	case VERB_AFTER: /* AFTER ?!? */
	  writeln("INTERNAL ERROR: Invalid execution of AFTER");
	  break;
	default:
	  switch(run_system_verb()) {
	  case SYSVERB_NONE: no_builtin_action(); return 0;
	  case SYSVERB_PENDING: return 0;
	  default: break;
	  }
  }
  return 1;
}


/* exec_verb's end of turn: the turn counter (if PURE_AFTER is off), the
   1.8x second metacommand cycle and the AFTER metacommands. */
static void finish_turn(int save_vb, rbool turndone, redir_kind *redirected)
{
  compute_seen();

  if (!PURE_AFTER && !pending && end_of_turn)
    increment_turn();

  beforecmd=0; 

  /* In AGT 1.8x, run aftercommand verb metacommands. */
  /* (This is the most serious flaw in 1.82/1.83; it drastically changes the 
     semantics of metacommand execution from the earlier formats) */
  if (TWO_CYCLE && !quitflag && !turndone && !deadflag) {
    if (DEBUG_AGT_CMD)
      debugout("*** Scanning (after) metacommands ****\n");
    /* Normal treatment */
    metacommand_cycle(save_vb,redirected);
  }

  if (aver>=AGT15 && !quitflag && !endflag && !deadflag) {
    if (DEBUG_AGT_CMD)
      debugout("*** Scanning: AFTER metacommands ****\n");
    /* AFTER metacommands: */
    clear_stack();
    if (PURE_METAVERB || !was_metaverb)
      scan_metacommand(0,VERB_AFTER,0,0,0,NULL,debug_any);
  }

  /* If the player really typed 'q' and we generated an "EndGame"
     metacommand, then really quit. (usually it just gives the
     "restart, restore, undo, quit..." message */
  if (save_vb==VERB_QUIT && endflag) quitflag=1;
}


void exec_verb(void)
/* Execute both meta-commands and more normal commands: the object swap,
   the metacommand cycle, the built-in verb, then the end of the turn. */
/* May need tweaking for AGAIN and UNDO */
{
  rbool objswap;  /* iobj was moved to dobj (swap_iobj_to_dobj) */
  rbool turndone;
  int save_vb;
  redir_kind redirected;

  if (DEBUG_EXEC_VERB) exec_verb_info();

  do_disambig=DISAMBIG_OFF;

  save_vb=vb;
  cmd_saveable=1;
  redirected=REDIR_NONE;

  was_metaverb=(verbflag[vb] & VERB_META) 
    && actor==0 && dobj==0 && prep==0 && iobj==0;

  objswap=swap_iobj_to_dobj();

  beforecmd=1; /* This is for 1.8x support */
  
  turndone=metacommand_cycle(save_vb,&redirected) || deadflag;

  if (!turndone && DEBUG_AGT_CMD)
    debugout("*** Executing Built-in Verbs ****\n");    
  
  if (actor>0 && !turndone) {     
    if (!actor_in_scope)
      sysmsg(SM_ACTOR_NOT_HERE,
	     "I don't see whom $you$ $are$ trying to address here.");
    else 
      sysmsg(SM_ACTOR_REFUSES,"$The_name$$name$ doesn't want to.");
  }
  else if (vb==VERB_LOOK && dobj==0 && prep==0 && iobj==0) 
    /* LOOK: Doesn't matter if turn is done. */
    v_look();
  else if (!turndone) {  
    if (!run_builtin_verb(objswap,redirected)) return;
  }

  finish_turn(save_vb,turndone,&redirected);
}
