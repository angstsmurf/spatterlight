/*  Runverb.c-- handles built-in verbs                    */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                        */
/* This is part of the source for AGiliTy, the (Mostly) Universal  */
/*       AGT Interpreter                                           */

/* 

   This file contains several things:
   i) The code for each of the built-in verbs, all prefixed with 'v_'
      (so, for example, the code for DROP is in v_drop()).
   ii) The main routine for checking and running player commands.
   iii) The main routine for doing intelligent disambiguation.
   
   */

#include <assert.h>
#include <ctype.h>
#include <stdio.h>
#include <limits.h>

#include "agility.h"
#include "interp.h"
#include "dutch.h"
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
    sysmsg(14,"$The_c$$c_name$ blocks $your$ way.");
  else
    sysmsgd(14,"$The_c$$c_name$ blocks $your$ way.",objrec);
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
    (void)scan_metacommand(0,v0,0,0,0,NULL);
    return;
  }
  if (newloc<first_room) {
    if (dir==DIR_SPECIAL)
      sysmsg(182,"Nothing happens.");
    else if (dir==DIR_ENTER)
      sysmsg(197,"$You$ can't enter anything here.");
    else if (dir==DIR_EXIT)
      sysmsg(198,"$You're$ not inside anything that $you$ can exit.");
    else 
      sysmsg(13,"$You$ can't go that way.");  
    return;
  }
  if (newloc>maxroom) {
    if (!PURE_ERROR)
      writeln("GAME ERROR: Invalid room number.");
    return;}

 /* Then need to check for hostile creatures */
  /* (If we are going back to the room we came from and not PURE_HOSTILE
     is set, then we don't need to check this) */

  if (dir!=12 && (PURE_HOSTILE || newloc!=oldloc+first_room)
      && blocked_by_hostile(NULL))
    return;

/*  has_seen=room[newloc-first_room].has_seen;*/
  goto_room(newloc-first_room);
  if (dir!=12 && newloc!=tmploc+first_room)  /* SPECIAL */
    oldloc=tmploc;  /* Can backtrack as long as not from special */
  if (dir==12 && special_ptr[loc].size>0)
    /* need to print special of NEW room */
    runptr(loc,special_ptr,"INTERNAL ERROR: Invalid special ptr",0,NULL,NULL);

  if (tmploc==loc && dir==12) /* SPECIAL that sends us nowhere */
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
  char *text;
  int msgid;
} nv_info[]={
  {0,172,&push_ptr,
   "$You$ $verb$ $the_n$$noun$ for a while, but nothing happens.",171},
  {173,175,&pull_ptr,
   "$You$ $verb$ $the_n$$noun$ a bit, but nothing happens.",174},
  {164,166,&turn_ptr,
   "$You$ $verb$ $the_n$$noun$, but nothing happens.",165},
  {176,178,&play_ptr,
   "$You$ $verb$ $the_n$$noun$ for a bit, but nothing happens.",177}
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
  if (creature[dob-first_creat].gender==0)
    return creature[dob-first_creat].hostile ? 167 : 168;
  return creature[dob-first_creat].hostile ? 169 : 170;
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
    sysmsgd(tcreat(dob)?180:181,"Nothing happens.",nounrec);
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
    {alt_sysmsg(211,"Who $are$ $you$ addressing?",nounrec,objrec);return;}
  if (!genvisible(nounrec))
    {alt_sysmsg(212,"Who $are$ $you$ addressing?",nounrec,objrec);return;}
  if (!tcreat(dob))
    {alt_sysmsg(vc==TALK_ASK?161:156,"That isn't animate.",nounrec,objrec);return;}
  if (vc==TALK_TELL)
    runptr(dob-first_creat,
	   talk_ptr,"$Your$ conversational gambit is ignored.",
	   creature[dob-first_creat].gender==0 ? 157 : (iob==0?159:158),
	   nounrec,objrec);
  if (vc==TALK_ASK)
    runptr(dob-first_creat,ask_ptr,"$You$ get no answer.",
	   iob==0?162:163,nounrec,objrec);
}

static void v_examine(parse_rec *nounrec)
{
  if (!islit()) {
    sysmsgd( room[loc].light==1?19:20,"It's too dark to see anything.",
	    nounrec);
  }
  it_describe(nounrec->obj);
}

static void v_view(parse_rec *nounrec)  /* VIEW a picture */
{
  int i;
  int dob;
  dob=p_obj(nounrec);

  if (tnoun(dob) && noun[dob-first_noun].pict!=0) 
    pictcmd(PICT_SHOW,pictable[noun[dob-first_noun].pict-1]);
  else if (tcreat(dob) && creature[dob-first_creat].pict!=0)
    pictcmd(PICT_SHOW,pictable[creature[dob-first_creat].pict-1]);
  else if (dob==-ext_code[wscene] && room[loc].pict!=0)
    /* View the room picture */
    pictcmd(PICT_SHOW,pictable[room[loc].pict-1]);
  else {  /* room.PIX_bits */
    if (dob<0)
      for(i=0;i<maxpix;i++)  /* Check them all */
	if (dob==-pix_name[i] && 
	    (room[loc].PIX_bits & (1L<<i) ) ) 
	  {pictcmd(PICT_ROOM,i);return;}
    sysmsgd(217,"That can't be VIEWed here.",nounrec);
  }
}


static void v_read(parse_rec *nounrec)
{
  int dob;
  dob=p_obj(nounrec);

  if (!tnoun(dob) || !noun[dob-first_noun].readable) {
    sysmsg(134,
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
	   193,nounrec,NULL);
}


enum { EAT_EAT, EAT_DRINK };  /* v_eat's vc */

static void v_eat(int vc,parse_rec *nounrec)
{
  int dob;
  dob=p_obj(nounrec);

  if (!tnoun(dob))
    {sysmsgd(124,"That can't be consumed.",nounrec);return;}
  if (vc==EAT_EAT && !noun[dob-first_noun].edible)
    {sysmsgd(124,"$You$ can't eat that.",nounrec);return;}
  if (vc==EAT_DRINK && !noun[dob-first_noun].drinkable)
    {sysmsgd(127,"$You$ can't drink that.",nounrec);return;}

  sysmsgd(128,"$You$ $verb$ $the_n$$adjective$ $noun$.",nounrec);

  if (noun[dob-first_noun].movable) it_destroy(dob);
  if (noun[dob-first_noun].poisonous) {
    sysmsgd(129,"Unfortunately, $n_pro$ $n_was$ poisonous.",nounrec);
    deadflag=1;
  }
}


/* Whether objrec fits on the player (where is LOC_PLAYER or LOC_WORN);
   if not, prints message msgbase+FIT_xxx-1 with default errs[FIT_xxx-1].
   Assumes objrec is in the noun range. */
static int fits_on_player(parse_rec *objrec,int where,int msgbase,
			  char *errs[])
{
  int n;

  n=check_fit(objrec->obj,where);
  if (n==FIT_OK) return 1;
  sysmsgd(msgbase+n-1,errs[n-1],objrec);
  return 0;
}

static int can_wear(parse_rec *objrec)
{
  static char *errs[]={
    "$The_n$$noun$ $n_is$ far too heavy to wear.",
    "$You're$ already loaded down with too much weight as it is.",
    "$The_n$$noun$ $n_is$ too big and bulky to wear.",
    "$You're$ wearing too much to also wear $the_n$$noun$."};

  if (!it_canmove(objrec->obj)) {
    sysmsgd(202,"$You$ can't move $the_n$$noun$.",objrec);
    return 0;
  }
  return fits_on_player(objrec,LOC_WORN,38,errs);
}

static int can_carry(parse_rec *objrec)
{
  static char *errs[]={
    "$The_n$$noun$ $n_is$ far too heavy to carry.",
    "$You're$ already carrying too much weight as it is.",    
    "$The_n$$noun$ $n_is$ too big and bulky to pick up.",
    "$You're$ carrying too much to also carry $the_n$$noun$."};

  return fits_on_player(objrec,LOC_PLAYER,30,errs);
}

static int v_get(parse_rec *objrec)
{
  int cnt,i;
  int obj;

  obj=objrec->obj;

  /* If there is a hostile creature in the room and PURE_GETHOSTILE isn't
     set, then don't let the player pick up anything */
  if (!PURE_GETHOSTILE && blocked_by_hostile(objrec))
    return 0;

  if (objrec->info==D_ALL) {
    cnt=0;
    nounloop(i) 
      if (noun[i].location==loc+first_room && noun[i].movable) {
   /* Need to add weight/size check */
	parse_rec tmpnoun;
	make_parserec(i+first_noun,&tmpnoun);
	if (can_carry(&tmpnoun)) {
	  get_obj(i+first_noun);
	  sysmsgd(8,"$You$ pick up $the_n$$adjective$ $noun$.",&tmpnoun);
	}
	cnt++;
	}
    if (cnt==0) {
      sysmsgd(24,"There doesn't seem to be anything here to take.",objrec);
      return 0;
    } else return 1;
  }
  if (it_door(obj,objrec->noun)) {
    if (room[loc].locked_door)
      sysmsgd(25,"You can't pick up the door.",objrec);
    else 
      sysmsgd(26,"You can't pick up the doorway.",objrec);
    return 0;
  }
  if (!tnoun(obj) || !noun[obj-first_noun].movable)
    {
      sysmsgd( tcreat(obj)?(creature[obj-first_creat].hostile?34:35):29,
	     "$You$ can't pick $the_n$$noun$ up.", objrec );
      return 0;
    }
  if (it_loc(obj)==LOC_PLAYER)
    {sysmsgd(27,"$You$ already have $the_n$$noun$.",objrec);return 1;}
  if (!can_carry(objrec)) return 0;
  get_obj(obj);
  sysmsgd(8,"$You$ pick up $the_n$$adjective$ $noun$.",objrec);
  return 1;
}

static int v_remove(parse_rec *objrec)
{
  int i,j;
  integer obj;

  obj=objrec->obj;
  if (objrec->info==D_ALL) {
    if (player_worn==0) {
      sysmsgd(46,"$You're$ not wearing anything.",objrec);
      return 0;}
    safecontloop(i,j,LOC_WORN)
      if (it_canmove(i)) {
	parse_rec tmp;
	drop_obj(i);
	make_parserec(i,&tmp);
	sysmsgd(9,"$You$ take off $the_n$$noun$.",&tmp);
      }
    return 1;
  }  
  if (it_loc(obj)!=LOC_WORN) 
    {sysmsgd(213,"$You're$ not wearing that.",objrec);return 0;}
  if (!it_canmove(obj)) {
    sysmsgd(201,"$You're$ not able to remove $the_n$$noun$.",objrec);return 0;
   }
  sysmsgd(9,"$You$ take off $the_n$$noun$.",objrec);
  drop_obj(obj);  /* Required to be consistent w/ AGT */
  return 1;
}

static void drop_msg(parse_rec *objrec)
{
  if (dutch_agt)  /* The Dutch runtime doesn't use message 9 here */
    sysmsgd(0,"Je legt een $adjective$ $noun$ neer.",objrec);
  else sysmsgd(9,"$You$ $verb$ $the_n$$noun$.",objrec);
}

/* Message 216, before something worn is moved: the default text is
   either "it" or $n_indir$ depending on the caller. */
static void taking_off_first(int obj,char *text,
			     parse_rec *nounrec,parse_rec *objrec)
{
  if (it_loc(obj)==LOC_WORN)
    alt_sysmsg(216,text,nounrec,objrec);
}

static void v_drop(parse_rec *objrec)
{
  int i, j;
  int obj;
  obj=objrec->obj;
  
  if (obj==ALL_MARK) {    
    if (player_contents==0) 
      sysmsgd(45,"$You$ don't have anything to drop.",objrec);
    else safecontloop(i,j,LOC_PLAYER) {
      parse_rec tmp;
      make_parserec(i,&tmp);
      drop_obj(i);
      drop_msg(&tmp);
    }
    return;
  }
  if (!it_possess(obj))
    {sysmsgd(47,"$You$ don't have that.",objrec);return;}
  if (!it_canmove(obj)) {
    sysmsgd(200,"$You're$ not able to $verb$ $the_n$$noun$.",objrec);
    return;
  }
  taking_off_first(obj,"(Taking it off first)",objrec,NULL);
  drop_msg(objrec);
  drop_obj(obj);
}

static void v_wear(parse_rec *objrec)
{
  int i, cnt;
  int obj;

  obj=objrec->obj;
  if (objrec->info==D_ALL) {
    cnt=0;
    nounloop(i) 
      if (noun[i].location!=LOC_WORN && visible(i+first_noun) && 
	  noun[i].wearable) {
	parse_rec tmp;
	make_parserec(i+first_noun,&tmp);
	if (can_wear(&tmp)) {
	  it_move(i+first_noun,LOC_WORN);
	  sysmsgd(42,"$You$ put on $the_n$$adjective$ $noun$.",&tmp);
	}
	cnt++;
	}
    if (cnt==0) 
      sysmsgd(36,"There doesn't seem to be anything $you$ can wear here.",
	      objrec);
    return;
  }
  if (!tnoun(obj) || !noun[obj-first_noun].wearable) {
    sysmsgd( tcreat(obj)?(creature[obj-first_creat].hostile?43:44):203,
	    "$You$ can't wear that.",objrec);
    return;
  }
  if (it_loc(obj)==LOC_WORN)
    {sysmsgd(37,"$You$ $are$ already wearing $the_n$$noun$.",objrec);return;}
  if (!can_wear(objrec)) return;
  sysmsgd(42,"$You$ put on $the_n$$noun$.",objrec);
  it_move(obj,LOC_WORN);
}

/* l_or_u is DO_LOCK or DO_UNLOCK; it is also compared with, and stored
   as, the inverse of the locked flag */
enum { DO_LOCK=0, DO_UNLOCK=1 };

static int do_lock(uchar l_or_u,
		   parse_rec *nounrec, parse_rec *objrec)
{
  int dnoun;
  int dob, iob;
  word dobj_word;

  dob=p_obj(nounrec);
  iob=p_obj(objrec);
  dobj_word=nounrec->noun;

  if (it_door(dob,dobj_word) && l_or_u!=room[loc].locked_door) {
    /* That is, trying to unlock an unlocked door, or lock a locked one. */
    if (l_or_u==0)
      alt_sysmsg(114,"The door is already locked.",nounrec,objrec);
    else 
      alt_sysmsg(105,
	     "There doesn't seem to be any door here that need unlocking.",
	     nounrec,objrec);
    return 0;
  }
  if (!it_lockable(dob,dobj_word)) {
    alt_sysmsg( (l_or_u ? 108 : 118 ),"$The_n$$noun$ can't be $verb$ed.",
		nounrec,objrec);
    return 0;
  }
  if (tnoun(dob) && noun[dob-first_noun].closable && it_open(dob)) {
    if (l_or_u==0) {
      alt_sysmsg(120,"$You$ will need to close $the_n$$noun$ first.",
		 nounrec,objrec);
      return 0;
    } else { /* l_or_u==1 */
      alt_sysmsg(110,"$The_n$$noun$ $n_is$ already open!",
		 nounrec,objrec); 
      return 0;
    }
  }
  if (it_locked(dob,dobj_word)!=l_or_u) {
    alt_sysmsg( (l_or_u ? 109 : 119),"$The_n$$noun$ $n_is$ already $verb$ed",
		nounrec,objrec); 
    return 0;
  }
  if (it_door(dob,dobj_word) || dob<0) { /* i.e. a door */
    alt_sysmsg( (l_or_u ? 104 :115),
	    "$You$ try to $verb$ $the_n$$noun$, but fail.",
	    nounrec,objrec); 
    return 0;
  }
  dnoun=dob-first_noun;
  if (iob==0) {
    alt_sysmsg( (l_or_u ? 106 : 208), 
		"$You$ will need to use something to do that.",
		nounrec,objrec);  
    return 0;
  }
  if (!player_has(iob)) {
    alt_sysmsg( (l_or_u ? 107 : 117), "$You$ don't have $the_o$$object$.",
	    		nounrec,objrec); 
    return 0;
  }
  if (!matchclass(iob,noun[dnoun].key)) { 
    alt_sysmsg( l_or_u ? (vb==VERB_OPEN?80:111) : 121,
		"$The_o$$object$ doesn't fit.",nounrec,objrec); 
    return 0;
  }
  noun[dnoun].locked=!l_or_u;
  return 1;
}

static void v_lock(uchar l_or_u,parse_rec *nounrec,parse_rec *objrec)
/* l_or_u: DO_LOCK or DO_UNLOCK */
{
  if (!do_lock(l_or_u,nounrec,objrec)) return;
 /* Need to fix these messages: */
  alt_sysmsg( (l_or_u ? 112 : 122), 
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
      alt_sysmsg(71,"$The_n$$noun$ $n_is$ locked.",
		 nounrec,objrec);
    else 
      alt_sysmsg(72,"$The_n$$noun$ $n_is$ already open.",
		 nounrec,objrec);
    return;
  }
  if (it_open(dob)) {
    alt_sysmsg(78,"$The_n$$noun$ $n_is$ already open.",nounrec,objrec);  
    return;
  }
  if (!tnoun(dob) || !noun[dnoun].closable) {
    alt_sysmsg(77,"$You$ can't open $the_n$$noun$.",nounrec,objrec); 
    return;
  }
  if (iob!=0)  /* Need to do unlock action */
    {
      if (!do_lock(DO_UNLOCK,nounrec,objrec)) return;
      /* If something goes wrong, return */
    }
  if (noun[dnoun].lockable && noun[dnoun].locked) {
    alt_sysmsg(79,"It is locked.",nounrec,objrec);
    return;
    }
  noun[dnoun].open=1;
  if (iob!=0)   /* Obviously these messages need improvement */
    alt_sysmsg(81,"$You$ have opened $the_n$$noun$ with $the_o$$object$.",
	   nounrec,objrec);
  else alt_sysmsg(82,"$You$ have opened $the_n$$noun$.",nounrec,objrec);
  if (noun[dnoun].contents!=0)
    alt_sysmsg(187,"Inside, $you$ see the following:",nounrec,objrec);
  print_contents(dob,1);
}

static void v_close(parse_rec *nounrec)
{
  int dob;
  dob=nounrec->obj;

  if (it_door(dob,nounrec->noun)) {
    if (room[loc].locked_door)
      sysmsgd(84,"The door is already closed.",nounrec);
    else
      sysmsgd(85,"That apparently can't be closed.",nounrec);
    return;
  }
  if (!it_open(dob)) {
    sysmsgd(88,"$The_n$$noun$ $n_is$ already closed.",nounrec);
    return;
  }
  if (!tnoun(dob) || !noun[dob-first_noun].closable) {
    sysmsgd(87,"$You$ can't close $the_n$$noun$.",nounrec);
    return;
  }
  noun[dob-first_noun].open=0;
  sysmsgd(89,"$You$ have closed $the_n$$noun$.",nounrec);
}


static void v_light(int newstate,parse_rec *nounrec)
{
  int dob;
  dob=p_obj(nounrec);

  if (!tnoun(dob) || !noun[dob-first_noun].light) {
    sysmsgd(newstate?135:140,"$You$ can't $verb$ $the_n$$noun$.",nounrec);
    return;
    }
  dob-=first_noun;
  if (noun[dob].on==newstate) {
    if (newstate)
      sysmsgd(136,"$The_n$$noun$ $n_is$ already lit.",nounrec);
    else sysmsgd(141,
          "$The_n$$noun$ $n_is$n't lit, so $you$ can't extinguish $n_indir$",
	  nounrec);
    return;
  }
  noun[dob].on=newstate;
  if (newstate) sysmsgd(138,"$The_n$$noun$ $n_is$ now lit.",nounrec);
  else sysmsgd(143,"$The_n$$noun$ $n_is$ no longer lit.",nounrec);
}

static void v_turn(word prp, parse_rec *nounrec)
{
  int newstate;  /* 1=on, 0=off */
  int dob;
  dob=p_obj(nounrec);

  newstate=(prp==ext_code[won]); /* ON or OFF ? */
  if (!it_turnable(dob) && !nounattr(dob,light)) {
    sysmsgd(newstate?209:210,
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
    sysmsgd(newstate?137:142,"$The_n$$noun$ $n_is$ already $prep$.",
	    nounrec);
    return;
  }
  noun[dob].on=newstate;
  sysmsgd(newstate?139:144,"$The_n$$noun$ $n_is$ now $prep$.",nounrec);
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
    alt_sysmsg(98,"(Getting $the_o$$object$ first)",targrec,weprec);
    if (!v_get(weprec)) return;
  }
  if ((targ>0 && !tcreat(targ)) || targ<0) {
    alt_sysmsg(missile ? 90 : 93,
	       "It only makes sense to attack living things.",
	       targrec,weprec);
    return;
    }
  if (missile) {
    if (wep==0) {
      sysmsgd(94,"It's not clear what $you$ want to $verb$ with.",targrec);
      return;
      }
    else if (!tnoun(wep) || !noun[wep-first_noun].shootable) {
      alt_sysmsg(it_isweapon(wep)?96:95,
		 "$The_o$$object$ doesn't seem to be able to fire.",
		 targrec,weprec);
      return;
    } 
    else if (noun[wep-first_noun].num_shots<=0) { 
      alt_sysmsg(97,"$The_o$$object$ $o_is$ out of ammunition.",
		 targrec,weprec);
      return;}
    else noun[wep-first_noun].num_shots--;
  }

  if (targ==0) {
    if (!missile) {
      alt_sysmsg(206,"Attack what???",NULL,weprec);
      return;
    }
    else {
      alt_sysmsg(188,"$You$ fire a shot into the air.",NULL,weprec);
      return;
    }
  }

  if (wep==0) {  /* and !missile, but that's taken care of above */
    sysmsgd(creature[targ-first_creat].hostile?91:92,
	   "$You$ attack $the_n$$noun$ with $your$ bare hands, but $n_pro$ "
	   "evades $your$ attack.",targrec);
    return;
  }
 
  if (matchclass(wep,creature[targ-first_creat].weapon))
    {
      if (missile) 
	alt_sysmsg(creature[targ-first_creat].hostile?99:101,
		"$You$ shoot $the_n$$noun$; "
		"$n_pro$ vanishes in a cloud of red smoke."
		,targrec,weprec);
      else 
	alt_sysmsg(creature[targ-first_creat].hostile?49:53,
	      "$You$ kill $the_o$$object$; "
	      "$o_pro$ vanishes in a cloud of red smoke.",
	      weprec,targrec);
      it_destroy(targ);
      if (!missile) drop_obj(wep);
      return; 
    }
  else {
    if (!missile) {
      int msgnum;
      if (creature[targ-first_creat].hostile) {
	alt_sysmsg(50,NULL,weprec,targrec); /* Preliminary message */
	msgnum=51;
      } else msgnum=54;
      if (noun[wep-first_noun].drinkable) {  /* i.e. a liquid */
	alt_sysmsg(msgnum+1,"$You$ splash $the_o$$object$ with "
		   "$the_n$$noun$, but the liquid quickly evaporates "
		   "without noticeable effect.",weprec,targrec);
	it_destroy(wep);
      } else {
	alt_sysmsg(msgnum,
		   "$You$ strike at $the_o$$object$ with $the_n$$noun$, "
		   "but $your$ weapon bounces off of $o_indir$ harmlessly",
		   weprec,targrec);
	drop_obj(wep);
      }
    }
    else 
      alt_sysmsg(creature[targ-first_creat].hostile?100:102 ,
	     "$You$ fire at $the_n$$noun$ with $the_o$$object$, but $your$ "
	     "shots don't seem to have any effect.",targrec,weprec);

    if (creature[targ-first_creat].hostile &&
	++creature[targ-first_creat].counter>=
	creature[targ-first_creat].threshold)
      {
	alt_sysmsg(204,"$The_n$$noun$ counterattacks! $N_pro$ fights "
		   "viciously and $you$ $are$ unable to defend $your$self "
		   "against $n_indir$.",targrec,weprec);
	deadflag=1;
      }
  }
}   

/* child_proc is true if v_put is being called by v_put, and so
   shouldn't print success messages */
static rbool v_put(parse_rec *nounrec,word prp,
		   parse_rec *objrec,rbool child_proc)
{
  rbool in_prep;
  int dob,iob;
  
  dob=p_obj(nounrec);
  iob=p_obj(objrec);

  in_prep=(prp==ext_code[win] || prp==ext_code[winto] 
	    || prp==ext_code[winside]);
  
  if (prp==0 || iob==0) 
    { v_drop(nounrec); return 1;}
  if (!tnoun(dob)) {
    alt_sysmsg(tcreat(dob)?11:10,
	       "$You$ can't do that with $the_n$$noun$.",
	       nounrec,objrec);
    return 0;
  }
  if (!noun[dob-first_noun].movable) {
    alt_sysmsg(61,"$You$ can't move $the_n$$adjective$ $noun$.",
	       nounrec,objrec);
    return 0;
  }  
  if (tcreat(iob)) {
    alt_sysmsg(189,"$The_o$$object$ doesn't want $n_indir$.",
	       nounrec,objrec);
    return 0;
  }
  if (!tnoun(iob)) {
    alt_sysmsg(tcreat(iob)?12:64,
	    "$You$ can't put something $prep$ $the_o$$object$.",
	   nounrec,objrec);
    return 0;
    } 
  if (dob==iob) {
    alt_sysmsg(62,"$You$ can't put something $prep$ $n_indir$self.",
	   nounrec,objrec);
    return 0;
  }
  if (!it_open(iob) && in_prep) {
    alt_sysmsg(65,"$The_o$$object$ $o_is$n't open.",nounrec,objrec);
    return 0;
  }
  if (player_has(iob) && !in_prep) {
    alt_sysmsg(is_within(iob,LOC_PLAYER,0)?68:69,
	   "$You$ can't put $the_n$$noun$ $prep$ something that $you$ "
	   "$are$ carrying.",nounrec,objrec);
    return 0;
  }

  if (in_prep) { /* PUT IN */
    if (check_fit(dob,iob)!=FIT_OK) {
	alt_sysmsg(66,"$You$ can't fit $the_n$$noun$ into $the_o$$object$.",
		   nounrec,objrec);
	return 0;
    }
    taking_off_first(dob,"(Taking $n_indir$ off first)",nounrec,objrec);
    it_move(dob,iob);
  }
  else { /* PUT <prep> with a preposition other than IN */
    int parent;

    parent=it_loc(iob);
    if (!troom(parent)) {
      parse_rec parent_rec;
      make_parserec(parent,&parent_rec);
      if (!v_put(nounrec,ext_code[win],&parent_rec,1)) return 0;
    }
    else { 
      taking_off_first(dob,"(Taking $n_indir$ off first)",nounrec,objrec);
      drop_obj(dob);
    }
    dob-=first_noun;
    assert(noun[dob].pos_prep==0);  /* v_put should have ensured this */
    noun[dob].pos_prep=prp;
    noun[dob].pos_name=it_name(iob);
    if (iob>0) noun[dob].nearby_noun=iob;
  }
  if (!child_proc)
    alt_sysmsg(67,"$You$ place $the_n$$noun$ $prep$ $the_o$$object$.",
	       nounrec,objrec);
  return 1;
}


static void v_throw(parse_rec *nounrec,word prp,parse_rec *objrec)
/* at, to, in, into, across, inside */
{
  int dob,iob;
  dob=p_obj(nounrec);
  iob=p_obj(objrec);

  /* Need to check to see what the preposition is-- if it is AT
     then we should send it to attack routine. */
  if (!player_has(nounrec->obj)) {
     alt_sysmsg(47,"$You$ don't have $the_n$$noun$.",nounrec,objrec);
     return;
  }
  if (prp==0) {
    v_drop(nounrec);
    return;
  }
  if (prp!=ext_code[wat]) 
    v_put(nounrec,prp,objrec,0);
  else { /* prep is AT */
    if (!noun[dob-first_noun].movable) {
      alt_sysmsg(215,"$You$ can't move $the_n$$adjective$ $noun$.",
	      nounrec,objrec);
      return;
    }
    if (tcreat(iob))  /* If a creature, treat as an attack */
      v_attack(0,objrec,nounrec);
    else {  /* THROW AT somethin inanimate */
      if (dob==iob) {
	alt_sysmsg(56,"$You$ can't $verb$ $the_n$$noun$ $prep$ $n_indir$self.",
	       nounrec,objrec);
	return;
      }
      taking_off_first(dob,"(Taking it off first)",nounrec,objrec);

      if (tnoun(dob) && noun[dob-first_noun].drinkable) {
	/* A liquid */
	if (tnoun(iob) && noun[iob-first_noun].open)
	  alt_sysmsg(58,"$You$ throw $the_n$$noun$ into $the_o$$object$, "
		     "but $n_pro$ quickly evaporates.",
		     nounrec,objrec);
	else 
	  alt_sysmsg(57,"$The_n$$noun$ splashes on $the_o$$object$ but "
		     "quickly evaporates.",nounrec,objrec);
	it_destroy(dob);
      } else { /* _Not_ a liquid: */
	if (tnoun(iob) && noun[iob-first_noun].open) 
	  if (check_fit(dob,iob)==FIT_OK) {
	    alt_sysmsg(60,"$The_n$$noun$ lands inside $the_o$$object$.",
		       nounrec,objrec);
	    it_move(dob,iob);
	    return;
	  } else {
	    alt_sysmsg(205,"You $verb$ $the_n$$noun$ into $the_o$$object$, "
		       "but there isn't enough room and $n_pro$ falls out.",
		       nounrec,objrec);
	  } else
	    alt_sysmsg(59,"$The_n$$noun$ bounces off $the_o$$object$.",
		       nounrec,objrec);
      /* At this point, either the object is closed or doesn't have enough 
	 room */
      it_move(dob,first_room+loc);
      }
    }
  }
}



void v_inventory(void) 
{
  if (player_contents!=0) {
    sysmsg(130,"$You're$ carrying:");
    print_contents(LOC_PLAYER,1);   /* ind_lev=1 */
  } else sysmsg(131,"$You$ $are$ empty-handed.");    
  if (player_worn!=0) {
    sysmsg(132,"$You're$ wearing:");
    print_contents(LOC_WORN,1);
  }
}	





static void v_quit(void)
{
  sysmsg(145,"Are you sure you want to quit?");
  if (yesno("")) {
    sysmsg(146,NULL);
    quitflag=1;
  }
}

// Gargoyle: this was originally called "dirname", but that conflicts
// with the POSIX function of the same name.
static const char directions[NUM_DIRS][10]={"north","south","east","west",
			      "northeast","northwest","southeast","southwest",
			      "up","down","in","out"};

void v_listexit(void)
{
  int i, j,k;

  if (!islit()) {
    sysmsg(23,"It is too dark to see anything.");return;}
  j=k=0;
  for(i=0;i<NUM_DIRS;i++)
    if (room[loc].path[i]!=0) k++;
  if (k==0) 
    sysmsg(224,"There are no immediately visible exits.");
  else {
    sysmsg(225,"There are exits to");
    for(i=0;i<NUM_DIRS;i++)
      if (room[loc].path[i]!=0) {
	j++;
	if (j>1) writestr(", ");
	if (dutch_agt) {
	  writestr(dutch_directions[i]);
	  continue;
	}
	if (j>1 && j==k) writestr("or ");
	if (i<8) writestr("the ");
	writestr(directions[i]);
      }
    writeln(".");
  }
}


static void v_yell(void)
{
  sysmsg(150,"YAAAAEEEEEEEEOOOOOOUUUUUAAAAHHHHHH!!!!!");
}



/* ------------------------------------------------------------------- */
/*  VERB EXECUTION AND GRAMMER CHECKING */


/* The verb-specific message numbers for checkgram and verify_scope */
static int bad_prep_msg(int v)
{
  switch(v) {
  case VERB_OPEN: return 74;
  case VERB_LOCK: return 116;
  case VERB_THROW: return 48;
  default: return 191;
  }
}

static int all_not_allowed_msg(int v)
{
  switch(v) {
  case VERB_TELL: return 155;
  case VERB_ASK: return 160;
  default: return 5;
  }
}

static int not_here_msg(int v)
{
  switch(v) {
  case VERB_GET: return 28;
  case VERB_PUT: return 63;
  case VERB_OPEN: return 75;
  case VERB_CLOSE: return 86;
  case VERB_DRINK: return 126;
  case VERB_READ: return 133;
  case VERB_CHANGE_LOCATIONS: return 179;
  default: return 3;
  }
}

static int indir_not_here_msg(int v)
{
  switch(v) {
  case VERB_OPEN: return 76;
  case VERB_UNLOCK: return 207;
  default: return 4;
  }
}

static int checkgram(int v,int dob,word prp, int iob, rbool redir_flag)
{
  int i;

  /* We turn off certain sorts of grammar checking if either PURE_GRAMMAR
     is set or there has been signicant redirection. */
  if (redir_flag<2) redir_flag=0;
  if (PURE_GRAMMAR) redir_flag=1;

 /* First of all, no constraints on dummy_verb grammer */
  if (v>=BASE_VERB && v<TOTAL_VERB) return 0;
     
  if (!(verbflag[v]&VERB_TAKEOBJ) 
      && (dob!=0 || iob!=0 || prp>0)) 
    {
      if (redir_flag) return 0; /* Original AGT doesn't check this. */
      sysmsg(190,"$Verb$ doesn't take an object.");
      return -1;}

  /* Now verify prepositons. If PURE_GRAMMAR is set, we don't
     check prepositions unless the verb actually accepts at least one.
     (this reflects the behavior of the original AGT interpreters). */
  /* The classic runtimes' Push looks at neither the preposition nor its
     object (AGT 1.7 SPECIALS.PA4), so PUSH BEHIND TREE is PUSH TREE:
     Two Ways' own solution opens its hidden path with LOOK BEHIND TREE,
     LOOK being a room synonym of PUSH there. */
  if (prp>0 && v==VERB_PUSH && agt_is_classic() && PURE_GRAMMAR) prp=0;
  if (prp>0 && !(redir_flag && syntbl[preplist[v]]==0)) 
      {
	for(i=preplist[v];syntbl[i]!=0 && syntbl[i]!=prp;i++);
	if (syntbl[i]!=prp) { 
	  sysmsg(bad_prep_msg(v),"$Verb$ doesn't take $prep$ as a preposition.");
	  return -1;
	}
  }
  if (iob==ALL_MARK) {
    sysmsg(199,"You can't use ALL as an indirect object");return -1;}
  if (dob==ALL_MARK && v!=VERB_GET && v!=VERB_DROP && v!=VERB_WEAR && v!=VERB_REMOVE) {
    /* i.e. verb is not GET,DROP,WEAR,REMOVE */
    sysmsg(all_not_allowed_msg(v),"You can't use ALL with '$verb$'.");return -1;}
  return 0;
}


static rbool verify_scope(int v,parse_rec *nounrec,
			 word prp, parse_rec *objrec)
     /* This checks to make sure that all of the objects are present */
{
  int dob,iob;
  dob=nounrec->obj; iob=objrec->obj;

  if (!(verbflag[v]&VERB_TAKEOBJ)) return 1;
      /* No objects (and we've already checked the grammar in 
	 a previous routine) */

  if (v==VERB_TELL || v==VERB_ASK)  /* TELL, ASK */
    return 1;  /* These verbs handle this themselves */

  if (dob==0) {    
    sysmsg(184,"What do $you$ want to $verb$?");
    return 0;
  }
  if (dob!=ALL_MARK && !genvisible(nounrec) 
      && !(it_door(dob,nounrec->noun) &&  /* DOOR object handling */
	   (v==VERB_GET || v==VERB_OPEN || v==VERB_CLOSE || v==VERB_LOCK || v==VERB_UNLOCK
  	      || v==VERB_PUT || v==VERB_DRINK || v==VERB_READ || v==VERB_CHANGE_LOCATIONS))) {
    sysmsg(not_here_msg(v),"$You$ don't see any $noun$ here.");
    return 0;
  }

  if (prp!=0 && v!=VERB_TURN) { /* TURN takes ON|OFF */
    if (iob==0) {
      sysmsg(v==VERB_PUT ? 70 : 214,"What do $you$ want to $verb$ $the_n$$noun$ $prep$?");
      return 0;
    }
    if (iob==-ext_code[wdoor]) {
      sysmsg(183,"You can't $verb$ $prep$ $the_o$$object$.");
      return 0;
    }
    if (iob!=ALL_MARK && !genvisible(objrec)) {
      sysmsg(indir_not_here_msg(v),"$You$ don't see any $object$ here.");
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


/* Except in AGX (Master's Edition) games, a command addressed to an
   actor runs the ANYBODY metacommands first. Clears the stack; returns
   META_NEXT if there is nothing to scan. */
static meta_result scan_anybody_first(int verbid,int dob,word prp,int iob,
				      rbool trace)
{
  clear_stack();
  if (actor==0 || agt_is_magx()) return META_NEXT;
  if (trace && DEBUG_AGT_CMD)
    debugout("*** Scanning: ANYBODY metacommands ****\n");
  return scan_metacommand(CMD_ACTOR_ANYBODY,verbid,dob,prp,iob,NULL);
}

/* Returns true if the turn is done. */
static rbool metacommand_cycle(int save_vb, int *p_redir_flag)
{
     if (!have_meta) return 0;


     /* Now check metacommands */     
     if (DEBUG_AGT_CMD)
       debugout("*** Scanning: ANY metacommands ****\n");
     /* ANY metacommands: */
     supress_debug=!debug_any;
     clear_stack();
     if ((PURE_METAVERB || !was_metaverb) 
	 && META_END_TURN==scan_metacommand(0,VERB_ANY,0,0,0,NULL)) {
       supress_debug=0;
       return 1;
     }

     supress_debug=0;

     vb=save_vb;     
     actor_in_scope|=visible(actor); /* Set up for ActorWasPresent */

     if (META_END_TURN==scan_anybody_first(vb,dobj,prep,iobj,1))
       return 1;

     clear_stack();
     if (DEBUG_AGT_CMD)
       debugout("*** Scanning: VERB metacommands ****\n");
     /* Normal treatment */
     if (META_END_TURN==scan_metacommand(actor,vb,dobj,prep,iobj,p_redir_flag))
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
  } else sysmsg(185,"Don't know how to $verb$ here...");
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


/* UNDO: put back the state from before the last line of commands */
void v_undo(void)
{
  if (undo_state==NULL) {
    writeln("There is insufficiant memory to support UNDO");
    ip=-1;
    return;
  }
  if (can_undo==0) {
    if (newlife_flag)
      writeln("You can't UNDO on the first turn.");
    else writeln("You can only UNDO one turn.");
    ip=-1;
    return;
  }
  writeln("");
  writeln("UNDOing a turn...");
  can_undo=0;
  putstate(undo_state);
  ip=1;
  set_statline();
  return;
}


/* What run_system_verb did */
enum { SYSVERB_NONE, SYSVERB_DONE, SYSVERB_PENDING };

/* The interpreter's own verbs, which act on the session rather than the
   game: SYSVERB_NONE if vb is not one of them, SYSVERB_PENDING if
   RESTORE or RESTART is to happen once the command returns. */
static int run_system_verb(void)
{
  switch(vb) {  /* These are not saved for UNDO */
  case VERB_QUIT: case VERB_BRIEF: case VERB_VERBOSE:
  case VERB_SAVE: case VERB_RESTORE: case VERB_SCRIPT: case VERB_UNSCRIPT:
  case VERB_RESTART: case VERB_NOTIFY:
    cmd_saveable=0;
    break;
  default: break;
  }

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
static rbool run_builtin_verb(rbool objswap, int redir_flag)
{
  if (!classic_check_if_here(dobj_rec,iobj_rec)) return 0;
  /* Execute normal verbs: check grammer and then call */
  if (!objswap) 
    {if (checkgram(vb,dobj,prep,iobj,redir_flag)==-1) return 0;}
  else if (checkgram(vb,0,prep,iobj,redir_flag)==-1) return 0;

  if (!verify_scope(vb,dobj_rec,prep,iobj_rec)) return 0;

  if (vb<VERB_SPECIAL && vb>0) v_go(vb);
  else switch(vb) {
	
	case VERB_THROW: v_throw(dobj_rec,prep,iobj_rec);break;
	case VERB_PUT: v_put(dobj_rec,prep,iobj_rec,0);break;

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
	  sysmsg(149,"Time passes...");
	  break;            /* wait */
	case VERB_MAGIC_WORD: v_go(VERB_SPECIAL);break;  /* magic_word */

      /* case VERB_LOOK: v_look();break;  -- this is moved up above */

	case VERB_HELP: runptr(loc,help_ptr,"Sorry, you're on your own here.",
			2,NULL,NULL);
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
static void finish_turn(int save_vb, rbool turndone, int *p_redir_flag)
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
    metacommand_cycle(save_vb,p_redir_flag);
  }

  if (aver>=AGT15 && !quitflag && !endflag && !deadflag) {
    if (DEBUG_AGT_CMD)
      debugout("*** Scanning: AFTER metacommands ****\n");
    /* AFTER metacommands: */
    supress_debug=!debug_any;
    clear_stack();
    if (PURE_METAVERB || !was_metaverb)
      scan_metacommand(0,VERB_AFTER,0,0,0,NULL);
    supress_debug=0;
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
  int redir_flag;

  if (DEBUG_EXEC_VERB) exec_verb_info();

  do_disambig=0;  /* We're doing this for real */

  save_vb=vb;
  cmd_saveable=1;
  redir_flag=0;

  was_metaverb=(verbflag[vb] & VERB_META) 
    && actor==0 && dobj==0 && prep==0 && iobj==0;

  objswap=swap_iobj_to_dobj();

  beforecmd=1; /* This is for 1.8x support */
  
  turndone=metacommand_cycle(save_vb,&redir_flag) || deadflag;

  if (!turndone && DEBUG_AGT_CMD)
    debugout("*** Executing Built-in Verbs ****\n");    
  
  if (actor>0 && !turndone) {     
    if (!actor_in_scope)
      sysmsg(196,"I don't see whom $you$ $are$ trying to address here.");
    else 
      sysmsg(192,"$The_name$$name$ doesn't want to.");
  }
  else if (vb==VERB_LOOK && dobj==0 && prep==0 && iobj==0) 
    /* LOOK: Doesn't matter if turn is done. */
    v_look();
  else if (!turndone) {  
    if (!run_builtin_verb(objswap,redir_flag)) return;
  }

  finish_turn(save_vb,turndone,&redir_flag);
}







/* We need to be able to handle both NOUN and OBJECT searches */
/* If obj==0, then we are doing a noun search, otherwise we are doing
  an object search */
/* Return the disambiguation score;
     0 if the object doesn't trigger anything
     1000 if it runs an action token or built in verb.
     Other values may be returned if an ErrMessage token is encountered.
     DISAMBIG_PLAUSIBLE is the cutoff for ALL expansion.
  */


static int objcheck_cycle(rbool *success, parse_rec *act, int verbid, 
		   parse_rec *dorec, word prp, parse_rec *iorec)
{
  meta_result result;

  /* The xobj_rec don't really matter */
  set_cmd_objects(act,dorec,iorec);

  *success=1;
  supress_debug=!debug_disambig;    
  result=scan_anybody_first(verbid,dobj,prp,iobj,0);
  if (result==META_END_TURN || result==META_DISAMBIG_HIT) {
    supress_debug=0;
    free_all_parserec();
    return (result==META_END_TURN) ? disambig_score : DISAMBIG_SUCC;
  }
  clear_stack();
  result=scan_metacommand(actor,verbid,dobj,prp,iobj,NULL);
  supress_debug=0;
  switch (result)
    {
    case META_DISAMBIG_HIT:
      free_all_parserec();
      return DISAMBIG_SUCC; /* We matched with something */
    case META_NEXT:
    case META_END_CMDS:break;  /* Nothing matched, but we still need to check
		      built-in verbs */
    case META_END_TURN:
      free_all_parserec();
      return disambig_score; /* End of turn, no match */
    default:
      writeln("INTERNAL ERROR: Invalid scan_metacommand return value.");      
    }
  *success=0;
  free_all_parserec();
  return 0;
}



int check_obj(parse_rec *act, int verbid, 
	       parse_rec *dorec, word prp, parse_rec *iorec)
{
  int result;
  rbool success;
 
  if (iorec==NULL) 
    do_disambig=1; /* Disambiguating dobj */
  else  
    do_disambig=2; /* Disambiguating iobj */

  disambig_score=0;
  if (have_meta) {
    beforecmd=1;
    result=objcheck_cycle(&success,act,verbid,dorec,prp,iorec);
    if (success) return result;
  }

  /* Check built-in verbs here */
  if (verbid<BASE_VERB)
    switch(verbid) {
      case VERB_THROW: /* dobj prep iobj */
      case VERB_PUT: /* dobj prep iobj */
	if (do_disambig==2 && genvisible(iorec)) return DISAMBIG_SUCC;
	/* ... fall through to next case ... */ 
      case VERB_DROP:
	if (do_disambig==1 && it_possess(dobj)) return DISAMBIG_SUCC;
	break;
	
      case VERB_FIRE: /* SHOOT ... AT or WITH ... */
	if (prp==ext_code[wwith]) {
	  if (do_disambig==1 && tcreat(dobj) ) return DISAMBIG_SUCC;
	  else if (do_disambig==2 && it_possess(iobj) && tnoun(iobj) 
		   && noun[iobj-first_noun].shootable )
	    return DISAMBIG_SUCC;
	} else {         /* prep!=wwith */
	  if (do_disambig==2 && tcreat(iobj)) return DISAMBIG_SUCC;
	  else if (do_disambig==1 && it_possess(dobj) && tnoun(dobj) 
		   && noun[dobj-first_noun].shootable) 
	    return DISAMBIG_SUCC;
	}
	break;
	
      case VERB_ATTACK: /* ... WITH ... */
	if (do_disambig==2 && it_possess(iobj)) return DISAMBIG_SUCC;
	if (do_disambig==1 && tcreat(dobj) && visible(dobj)) 
	  return DISAMBIG_SUCC;
	break;
	
      case VERB_WEAR:
	if (do_disambig==1)
	  if (tnoun(dobj) && visible(dobj) && noun[dobj-first_noun].wearable
	      && it_loc(dobj)!=LOC_WORN)
	    return DISAMBIG_SUCC;
	break;
      case VERB_GET:
	if (do_disambig==1 && tnoun(dobj) 
	    && visible(dobj) 
	    && noun[dobj-first_noun].location!=LOC_PLAYER
	    && noun[dobj-first_noun].movable) 
	  return (player_has(dobj)) ? DISAMBIG_HELD : DISAMBIG_SUCC;
	break;
      case VERB_REMOVE:
	if (do_disambig==1 && it_loc(dobj)==LOC_WORN) return DISAMBIG_SUCC;
	break;
	
      /* The following could be better, but I don't want to give
	 away puzzles by accident */
      case VERB_OPEN:
      case VERB_LOCK:
      case VERB_UNLOCK:
	if (do_disambig==2 && it_possess(iobj)) return DISAMBIG_SUCC;
	/* ... fall through ... */
      default: /* All other verbs just use visibility check */
	if (do_disambig==1 && genvisible(dorec)) return DISAMBIG_SUCC;
	if (do_disambig==2 && genvisible(iorec)) return DISAMBIG_SUCC;
      }
  
  if (have_meta && TWO_CYCLE) {
    beforecmd=0;
    result=objcheck_cycle(&success,act,verbid,dorec,prp,iorec);
    if (success) return result;
  }

  return disambig_score; /* Failed to find a match */
}




