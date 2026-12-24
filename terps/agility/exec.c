/*  exec.c-- player command execution utilities           */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                         */
/* This is part of the source for AGiliTy                 */

/* This file contains the wrapper for running player commands,
   routines run at the end of the turn, and various other functions
   needed by runverb.c and token.c. */

#include <assert.h>
#include <ctype.h>
#include <stdio.h>
#include <limits.h>

#include "agility.h"
#include "interp.h"
#include "language.h"
#include "exec.h"

/* This updates the contents of compass_rose, which can be used by the 
   OS layer to print out some sort of representation of which way the
   player can go. */

static void set_compass_rose(void)
{
  int i, bit;
  
  compass_rose=0;
  if (!islit()) return;  /* No compass in darkness */
  for(i=0,bit=1;i<NUM_DIRS;i++,bit<<=1)
    if (troom(room[loc].path[i])) compass_rose|=bit;
}

void set_statline(void)
{
  char timestr[20];

  recompute_score();
  set_compass_rose();

  rstrncpy(l_stat,room[loc].name,sizeof(l_stat));

  time_out(timestr,sizeof(timestr));

  switch(statusmode) {
     case STATUS_SCORE_MOVES:snprintf(r_stat,sizeof(r_stat),"Score: %ld  Moves: %d",tscore,turncnt);break;
     case STATUS_SCORE_TIME:snprintf(r_stat,sizeof(r_stat),"Score: %ld   %s",tscore,timestr);break;
     case STATUS_MOVES:snprintf(r_stat,sizeof(r_stat),"Moves: %d",turncnt);break;
     case STATUS_TIME:snprintf(r_stat,sizeof(r_stat),"%s",timestr);break;
     case STATUS_NONE:r_stat[0]='\0';break;
     case STATUS_SCORE:snprintf(r_stat,sizeof(r_stat),"Score: %ld",tscore);break;
     }
}


/* The command being run: the penalty for vb, actor, etc being global
   variables. */
typedef struct {
  int vb;
  integer actor, dobj, iobj;
  word prep;
  parse_rec *actor_rec, *dobj_rec, *iobj_rec;
} cmd_ctx;

/* The current command; the records stay whose they were. */
static cmd_ctx ctx_get(void)
{
  cmd_ctx c;

  c.vb=vb; c.prep=prep;
  c.actor=actor; c.dobj=dobj; c.iobj=iobj;
  c.actor_rec=actor_rec; c.dobj_rec=dobj_rec; c.iobj_rec=iobj_rec;
  return c;
}

static void ctx_put(const cmd_ctx *c)
{
  vb=c->vb; prep=c->prep;
  actor=c->actor; dobj=c->dobj; iobj=c->iobj;
  actor_rec=c->actor_rec; dobj_rec=c->dobj_rec; iobj_rec=c->iobj_rec;
}

/* For running something that may free the records: the saved ones are
   copies, owned by the cmd_ctx until ctx_restore() hands them back. */
static void ctx_save(cmd_ctx *c)
{
  *c=ctx_get();
  c->actor_rec=copy_parserec(actor_rec);
  c->dobj_rec=copy_parserec(dobj_rec);
  c->iobj_rec=copy_parserec(iobj_rec);
}

/* Free whatever records are current and put c's back */
static void ctx_restore(const cmd_ctx *c)
{
  free_all_parserec();
  ctx_put(c);
}


void alt_sysmsg(int msgid,const char *s,
		parse_rec *new_dobjrec,parse_rec *new_iobjrec)
{
  cmd_ctx saved=ctx_get();

  dobj=p_obj(new_dobjrec); dobj_rec=new_dobjrec;
  iobj=p_obj(new_iobjrec); iobj_rec=new_iobjrec;
  gen_sysmsg(msgid,s,MSG_RUN,NULL);
  ctx_put(&saved);
}


void sysmsgd(int msgid,const char *s,parse_rec *new_dobjrec)
/* Front end for sysmsg w/alternative direct object */
{
  alt_sysmsg(msgid,s,new_dobjrec,NULL);
}


/* --------------------------------------------------------------------	*/
/*  QUESTION and ANSWER processing                                      */
/* --------------------------------------------------------------------	*/


static char *match_string(char *ans,char *corr_ans,int n)
/* Searches for s (w/ surrounding whitespace removed) inside ans */
/* looking at only n characters of s */
{
  char *s;
  char *corr;
  int i;

  s=rstrdup(corr_ans);
  for(i=n-1;i>0 && isspace(s[i]);i--); /* Kill trailing whitespace */
  s[i+1]=0;
  for(i=0;s[i]!=0;i++) s[i]=tolower(s[i]);
  for(i=0;isspace(s[i]);i++); /* Kill leading whitespace */
  corr=strstr(ans,s+i);
  rfree(s);
  return corr;
}


static rbool check_answer(char *ans,long start,long size)
/* qnum has already been fixed to start from 0 */
/*   Master's edition answer checker. Master's edition answers can */
/* be seperate by AND and OR characters. If there is one OR in the */
/* answer, all ANDs will also be treated as ORs */
/*   Furthermore, AND-delimited strings must appear in the correct order */
/* unless PURE_ANSWER is false */
{
  char *corr, *corr2; /* Pointer into answer to match correct answers */
  int match_mode; /* 0=AND mode, 1=OR mode */
  descr_line *astr; /* Holds the answer string */
  int i; /* Index to line of astr we're on. */
  char *p,*q, *r;  /* Used to break astr up into pieces and 
		loop over them */

  astr=read_descr(start,size);
  if (astr==NULL) {
    if (!PURE_ERROR)
      writeln("GAME ERROR: Empty answer field.");
    return 1; }

  match_mode=0;
  for(i=0;astr[i]!=NULL;i++) 
    if (strstr(astr[i],"OR")!=NULL) {match_mode=1;break;}
  
  corr=ans;
  for(i=0;astr[i]!=NULL;i++) {  /* loop over all lines of the answer */
    p=astr[i];
    do {
      q=strstr(p,"OR");
      r=strstr(p,"AND");
      if (q==NULL || (r!=NULL && r<q)) q=r;
      if (q==NULL) q=p+strlen(p); /* i.e. points at the concluding null */
      corr2=match_string(corr,p,q-p);
      if (corr2==NULL && match_mode==0) {free_descr(astr);return 0;}
      if (corr2!=NULL && match_mode==1) {free_descr(astr);return 1;}
      if (PURE_ANSWER && match_mode==0) corr=corr2;
      if (*q=='O') p=q+2;
      else if (*q=='A') p=q+3;
      else assert(*q==0);
    } while (*q!=0);
  }
  free_descr(astr);
  if (match_mode==0) return 1; /* AND: Matched them all */
  else return 0;  /* OR: Didn't find a single match */
}


/* Does the answer in string ans match answer anum? */
/* Warning: this changes and then rfrees ans */
rbool match_answer(char *ans, int anum)
{
  char *corr;
  rbool ans_corr;

  for(corr=ans;*corr!=0;corr++)
    *corr=tolower(*corr);
  if (answer!=NULL) {
    /* corr=strstr(ans,answer[anum]); */
    corr=match_string(ans,answer[anum],strlen(answer[anum]));
    rfree(ans);
    if (corr==NULL) return 0;
  } else if (ans_ptr!=NULL) { 
    ans_corr=check_answer(ans,ans_ptr[anum].start,ans_ptr[anum].size);
    rfree(ans);
    return ans_corr; 
  }
  else writeln("INT ERR: Invalid answer pointer.");
  return 1;

}


rbool ask_question(int qnum)
/* 1=got it right, 0=got it wrong */
{
  char *ans;

  qnum--;

/* Now actually ask the question and compare the answers */
  if (question!=NULL) 
    writeln(question[qnum]);
  else if (quest_ptr!=NULL)
    print_descr(quest_ptr[qnum],1);
  else {writeln("INT ERR: Invalid question pointer");return 1;}
  ans=agt_readline(INPUT_QUESTION);
  return match_answer(ans,qnum);
}


/* --------------------------------------------------------------------	*/
/*  Miscellaneous support routines */
/* --------------------------------------------------------------------	*/

long read_number(void)
{
  char *s, *err;
  long n;
  
  n=1;
  do {
    if (n!=1) gen_sysmsg(SM_NUMBER_PROMPT,
			 "Please enter a *number*. ",MSG_MAIN,NULL);
    s=agt_readline(INPUT_NUMBER);
    n=strtol(s,&err,10);
    if (err==s) err=NULL;
    rfree(s);
  } while (!quitflag && (err==NULL || n<=INT_MIN || n>=INT_MAX));
  return n;
}




void runptr(int i, descr_ptr dptr[], const char *msg, int msgid,
	    parse_rec *nounrec, parse_rec *objrec)
/* Prints out description unless it doesn't exist, in which
   case it prints out either system message #msgid or the message
   contained in msg. */
{
  if (dptr[i].size>0) print_descr(dptr[i],1);
  else alt_sysmsg(msgid,msg,nounrec,objrec);
}



/* What SCORE shows for each score_mode: the score and the count of rooms
   visited, each with or without its "(out of ...)".  Mode 8 also disables
   SCORE. */
enum { SCORE_HIDE, SCORE_PLAIN, SCORE_OUT_OF };
#define NUM_SCORE_MODES 9
static const struct { uchar score, rooms; } score_modes[NUM_SCORE_MODES]={
  /* 0 */ {SCORE_OUT_OF, SCORE_OUT_OF},
  /* 1 */ {SCORE_OUT_OF, SCORE_PLAIN},
  /* 2 */ {SCORE_PLAIN,  SCORE_OUT_OF},
  /* 3 */ {SCORE_PLAIN,  SCORE_PLAIN},
  /* 4 */ {SCORE_OUT_OF, SCORE_HIDE},
  /* 5 */ {SCORE_PLAIN,  SCORE_HIDE},
  /* 6 */ {SCORE_HIDE,   SCORE_OUT_OF},
  /* 7 */ {SCORE_HIDE,   SCORE_PLAIN},
  /* 8 */ {SCORE_HIDE,   SCORE_HIDE}
};

void print_score(void)
{
  char s[80];
  int i,rmcnt, totroom, mode;

  if (lang->print_score!=NULL) {
    lang->print_score((long)tscore,(long)turncnt);
    return;
  }

  /* The number is the game file's, so it can be anything */
  mode=score_mode<NUM_SCORE_MODES ? score_mode : NUM_SCORE_MODES-1;
  if (score_modes[mode].score!=SCORE_HIDE) {
    if (score_modes[mode].score==SCORE_OUT_OF)
      snprintf(s,sizeof(s),"Your score is %ld (out of %ld possible).",tscore,max_score);
    else snprintf(s,sizeof(s),"Your score is %ld.",tscore);
    writeln(s);
  }

  if (score_modes[mode].rooms!=SCORE_HIDE) {
    rmcnt=0;
    totroom=0;
    for(i=0;i<room_count();i++)
      if (!room[i].unused) {
	if (room[i].seen) rmcnt++;
	/* Should really compute this once at the beginning, but */
	/* I don't want to add yet another global variable, particulary */
	/* since this is only used here. */
	totroom++; 
      }
    if (score_modes[mode].rooms==SCORE_OUT_OF)
      snprintf(s,sizeof(s),"You have visited %d locations (out of %d in the game)",rmcnt,
	      totroom);
    else snprintf(s,sizeof(s),"You have visited %d locations.",rmcnt);
    writeln(s);
  }
}


/* The time for hr and min, which may be out of range either way */
static int wrap_time(int hr, int min)
{
  while(min<0) {min+=60;hr--;}
  hr+=min/60; min%=60;
  while(hr<0) hr+=24;
  return time_make(hr%24,min);
}


int normalize_time(int tnum) /* Convert hhmm so mm<60 */
{
  return wrap_time(time_hours(tnum),time_minutes(tnum));
}


void add_time(int dt)
{
  int min,hr;

  min=time_minutes(curr_time);
  hr=time_hours(curr_time);
  if (aver==AGT183) min+=dt; /* AGT 1.83 version */
  else {  /* Normal version */
    min+=time_minutes(dt);
    hr+=time_hours(dt);}
  curr_time=wrap_time(hr,min);
}


void look_room(void)
{
  compute_seen();
  writeln("");
  if (islit()) {
    if (room[loc].name!=NULL && room[loc].name[0]!=0 && 
	(!PURE_ROOMTITLE) ) 
      {
	agt_textcolor(AGT_EMPHASIS);  /* Emphasized text on */
	writestr(room[loc].name);
	agt_textcolor(AGT_DE_EMPHASIS);
	writeln("");
      }  /* Emphasized text off */
    if (room_firstdesc && room[loc].initdesc!=0) 
      msgout(room[loc].initdesc,1);
    else if (room_ptr[loc].size>0) 
      print_descr(room_ptr[loc],1);
    print_contents(loc+first_room,1);
    if (listexit_flag)
      v_listexit();
  }
  else 
    sysmsg( room[loc].light==1 ? SM_ROOM_DARK : SM_ROOM_DARK_SPECIAL,
	    "It is dark. $You$ can't see anything.");
  room_firstdesc=0;
  do_look=0;
}


/*---------------------------------------------------------------------*/
/* goto_room, the basic primitive used to move the player around       */

void goto_room(int newroom)
{
  int i, j;
  
/* Move group members in old room to new room */
  safecontloop(i,j,loc+first_room)
    if (it_group(i)) 
      it_move(i,newroom+first_room);

  /* v_go sets oldloc, for NO_BLOCK_HOSTILE. */
  loc=newroom;
  if (!room[loc].seen) {
    room[loc].seen=1;
    tscore+=room[loc].points;
    first_visit_flag=1;
    room_firstdesc=1;
    v_look();
  } else {
    first_visit_flag=0;
    if (verboseflag)
      v_look(); /* But see v_go() for a special case involving SPECIAL */
    room_firstdesc=0;
  }
  if (room[loc].end) endflag=1;
  if (room[loc].win) winflag=1;
  if (room[loc].killplayer) deadflag=1;
  do_autoverb=1;  
  set_statline();
}



static void run_autoverb(void)
{
  int v0; /* Will hold the verb number of the autoverb */
  cmd_ctx saved;

  beforecmd=1;

  ctx_save(&saved);
  if (room[loc].autoverb!=0) {
    v0=verb_code(room[loc].autoverb);
    (void)scan_metacommand(0,v0,0,0,0,NULL,1);
  }
  ctx_restore(&saved);
}



/* ------------------------------------------------------------------- */
/* MAIN COMMAND EXECUTION ROUTINES-- */
/*  These routines handle the execution of player commands  */
/*  Then they change the status line, update counters, etc. */
/* ------------------------------------------------------------------- */

static void creat_initdesc(void)
{
  int i;

  creatloop(i) 
    if (creature[i].location==loc+first_room &&
	creature[i].initdesc!=0) {
      msgout(creature[i].initdesc,1);
      creature[i].initdesc=0;
    }
}

/* Print out a picture name, with the heading before the first one;
   *listed says whether one has been printed yet. */
static void listpictname(const char *s, rbool *listed)
{
  if (!*listed) {
    writeln(""); /* Skip a line */
    sysmsg(SM_ILLUSTRATIONS,"  Illustrations:");
    *listed=1;
  }
  writestr("  ");
  writestr(s);
}


static void listpict(int obj, rbool *listed)
{
  char *s;

  if (it_pict(obj)!=0 ) {
    s=objname(obj);
    listpictname(s,listed);
    rfree(s);
  }
}


static void list_viewable(void)
     /* List pictures that can be viewed, if any */
{
  int i;
  rbool listed=0;

  if (room[loc].pict!=0) 
    listpictname("scene",&listed);
  contloop(i,LOC_PLAYER)
    listpict(i,&listed);
  contloop(i,LOC_WORN)
    listpict(i,&listed);
  contloop(i,loc+first_room)
    listpict(i,&listed);
	   
  for(i=0;i<maxpix;i++)
    if (room_pix_on(i+1))
      listpictname(dict[pix_name[i]],&listed);
  if (listed) writeln(""); /* Trailing newline */
}



void newroom(void)
{
  rbool save_do_look;
  integer prevloc;
  
  do {
    save_do_look=do_look;
    if (do_look==1) look_room();
    creat_initdesc();
    if (save_do_look==1 && agt_is_me()) 
      list_viewable();   /* Print out picts that can be viewed here. */
    do_look=0;

    prevloc=loc;
    if (do_autoverb) {
      do_autoverb=0;
      run_autoverb();
    }

    if (!room[loc].seen) { /* This only runs on the first turn */
      room[loc].seen=1;
      tscore+=room[loc].points;
    }
  } while (prevloc!=loc);  /* Autoverb could move player */
}


static int min_delta(void)
{
  return (aver==AGT183) ? 1 : 0 ;
}


void increment_turn(void)
{
  compute_seen();

  newlife_flag=0;

  if (quitflag) return;

  newroom();

  if (winflag || deadflag || endflag) return;

  if (was_metaverb) return;  /* No time should pass during a metaverb. */

  turncnt++;
  /* Now increment the time counter */
  if (delta_time>0) {
    if (PURE_TIME) 
      add_time(get_random(min_delta(),delta_time)); 
    else /* if !PURE_TIME */
      add_time(delta_time);
  }

  animate_turn();
}


/* The end of a turn that runs the counters and the hostile creatures'
   timers.  AGT 1.7 calls this Animate (animate.pa4) and runs it after every
   command it parses -- RESTORE too, so a restored game's counters move on
   once before the next command (see classicsave.c). */
void animate_turn(void)
{
  int i;

  for(i=0;i<=maxcounter;i++)
    if (agt_counter[i]>=0) ++agt_counter[i];
  creatloop(i)
    if (hostile_here(i) && creature[i].timethresh>0) 
      {       
	parse_rec tmpcreat; /* Used for creature messages */
	make_parserec(i+first_creat,&tmpcreat);
	curr_creat_rec=&tmpcreat;

	if (++creature[i].timecounter>=creature[i].timethresh)
	  {   /* Creature attacks */
	    sysmsg(SM_CREATURE_ATTACKS,
		   "$The_c$$c_name$ suddenly attacks $you_obj$!");
	    sysmsg(creature[i].gender==GENDER_THING ? SM_KILLED_BY_THING : SM_KILLED_BY_PERSON,
		   "    $You$ try to defend $your$self, but $the_c$$c_name$ "
		   "kills $you_obj$ anyhow.");
	    deadflag=1;
	  }
	else  /* 'Angrier' messages */
	  if (creature[i].timethresh>0 && 
	      creature[i].timecounter>creature[i].timethresh-3)
	    sysmsg(SM_CREATURE_ANGRIER,
		   "$The_c$$c_name$ seems to be getting angrier.");
	curr_creat_rec=NULL; /* tmpcreat goes out of scope */
      }
    else  /* AGT 1.7 animate.pa4: the count starts over whenever the
	     creature isn't a hostile timed attacker in the player's room
	     (Adventures in Sherwood's dungeon guards are fought three times
	     after being moved between rooms 285 and 296) */
      creature[i].timecounter=0;
}


/* Wrapper for increment_turn used by exec routines below. 
   This just checks to make sure we're not one of the 1.8x versions
   (which call increment turn from elsewhere) */
static void exec_increment_turn(void)
{
  if (PURE_AFTER) increment_turn();
}

static void end_turn(void)
{
  if (textbold) agt_textcolor(AGT_DE_EMPHASIS);
  textbold=0;
  set_statline();

  if (quitflag) return;

  if (notify_flag && !was_metaverb) {
    if (old_score<tscore)
      sysmsg(SM_SCORE_UP,"  [Your score just went up]");
    else if (old_score>tscore)
      sysmsg(SM_SCORE_DOWN,"  [Your score just went down]");
  }
  old_score=tscore;

}



static void set_pronoun(int item)
{
  if (item==0) return;
  switch (it_gender(item)) {
     case GENDER_THING: 
         if (it_plur(item)) 
	   last_they=item; 
	 last_it=item;  /* Change: last_it will be set even if the
			   noun is plural */
	 break;
     case GENDER_WOMAN: last_she=item;break;
     case GENDER_MAN: last_he=item;break;
  }
}


/* True if the current noun is the last one in the list. */
static rbool lastnoun(parse_rec *list)
{
  if (list->info==D_END) return 1;
  list++;
  while(list->info==D_AND) list++;
  return (list->info==D_END);
}




static void runverbs(parse_rec *actor0,int vnum,
		     parse_rec *lnoun,word prep0,parse_rec *iobj0)
/* The zeros are postpended simply to avoid a name conflict */
{
  parse_rec *currnoun;

  textbold=0;
  do_look=0;do_autoverb=0;
  set_cmd_objects(actor0,lnoun,iobj0);
  vb=vnum;
  prep=prep0;
  set_pronoun(actor);  /* Basically the last one that isn't 0 will stick */
  set_pronoun(iobj0->obj);
  was_metaverb=0; /* Most verbs are not metaverbs; assume this by default */
  start_of_turn=1; end_of_turn=0;

  if (lnoun[0].info==D_END || lnoun[0].info==D_ALL) {
    end_of_turn=1;
    exec_verb();
    if (pending) {free_all_parserec();return;}
    if (PURE_AND) exec_increment_turn();
  }
  else for(currnoun=lnoun;currnoun->info!=D_END;currnoun++)
    if (currnoun->info!=D_AND) {
      free_all_parserec();
      end_of_turn=lastnoun(currnoun);
      set_cmd_objects(actor0,currnoun,iobj0);
      vb=vnum;
      set_pronoun(dobj);
      exec_verb();
      if (pending) {free_all_parserec();return;}
      if (PURE_AND) 
	exec_increment_turn();
      else 
	start_of_turn=0;
      if (quitflag || winflag || deadflag || endflag) 
	break;
    }
  /* The game can end before the last noun is reached */
  assert(end_of_turn || quitflag || winflag || deadflag || endflag);
  if (!PURE_AND) exec_increment_turn();
  end_turn();
  free_all_parserec();
}


/* The last saveable command, for AGAIN (so AGAIN can be implemented
   just by executing runverbs w/ the saved values). lnoun is NULL until
   there is one. */
static struct {
  int vnum;
  word prep;
  parse_rec actor;
  parse_rec obj;
  parse_rec *lnoun;
} again;

void again_free(void)
{
  rfree(again.lnoun);
}



void exec(parse_rec *who, int vnum,
	  parse_rec *lnoun, word prp, parse_rec *iob)
{

  cmd_saveable=0;

  if (vnum==verb_code(ext_code[wagain]) && lnoun[0].info==D_END
      && iob->info==D_END && 
      (who->info==D_END || who->obj==again.actor.obj) )
    if (again.lnoun==NULL) {
      rfree(lnoun);
      sysmsg(SM_AGAIN_NOTHING,
 	"You can't use AGAIN until you've entered at least one command.");
      return;
    } else {
	*who=again.actor;
	vnum=again.vnum;
	prp=again.prep;
	*iob=again.obj;
	rfree(lnoun);
	lnoun=again.lnoun;again.lnoun=NULL;
      }
  else 
    set_message_verb(input[vp]);


  runverbs(who,vnum,lnoun,prp,iob);

  if (cmd_saveable) {
    rfree(again.lnoun);
    again.actor=*who;
    again.vnum=vnum;
    again.lnoun=lnoun; lnoun=NULL;
    again.prep=prp;
    again.obj=*iob;
  } 
  else 
    rfree(lnoun);
}
