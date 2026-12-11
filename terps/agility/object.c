/*  object.c-- functions to manipulate rooms, nouns, and creatures  */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                        */
/* This is part of the source for AGiliTy                           */
/*                                                                  */
/* This module contains most of the routines that implement the     */
/*   "physics" of the AGT world, including the scope routines.      */

#include <stddef.h>
#include <assert.h>
#include <ctype.h>
#include "agility.h"
#include "interp.h"
#include "exec.h"


static rbool list_line=0;  /* Set by print_obj; see take_list_line */
static rbool in_list_entry=0;  /* print_obj is printing an entry */

int take_list_line(void)
{
  int r= list_line ? LIST_ENTRY_START : in_list_entry ? LIST_ENTRY_MORE : 0;

  list_line=0;
  return r;
}


/* ------------------------------------------------------------------- */
/*  Functions for manipulating parse_recs */
/* ------------------------------------------------------------------- */

/* Make artificial parse record for an object */
parse_rec *make_parserec(int obj,parse_rec *rec)
{
  if (rec==NULL) rec=rmalloc(sizeof(parse_rec));
  rec->obj=obj;
  rec->info=D_NOUN; 
  rec->noun=it_name(obj);
  rec->adj=it_adj(obj);
  rec->num=0;
  return rec;
}

/* This is used by the parser to initialize a blank parse_rec */
void tmpobj(parse_rec *objrec)
{
  objrec->info=D_NOUN;
  objrec->num=0;
  objrec->noun=objrec->adj=0;
  objrec->obj=0;
}

parse_rec *copy_parserec(parse_rec *rec)
{
  parse_rec *newrec;
  if (rec==NULL) return NULL;
  newrec=rmalloc(sizeof(parse_rec));
  memcpy(newrec,rec,sizeof(parse_rec));
  return newrec;
}

void free_all_parserec(void)
{
  rfree(actor_rec);rfree(dobj_rec);rfree(iobj_rec);
}

/* Make act, dorec and iorec the command's actor and objects, each
   global record a fresh copy that free_all_parserec() will free.  The
   records already there are not freed. */
void set_cmd_objects(parse_rec *act, parse_rec *dorec, parse_rec *iorec)
{
  actor=act->obj; actor_rec=copy_parserec(act);
  dobj=dorec->obj; dobj_rec=copy_parserec(dorec);
  if (iorec==NULL) {
    iobj=0; iobj_rec=make_parserec(0,NULL);
  } else {
    iobj=iorec->obj; iobj_rec=copy_parserec(iorec);
  }
}


/* ------------------------------------------------------------------- */
/* Functions for doing basic manipulation of items and extracting      */
/* nformation about these items                                         */
/* (often used to blackbox the difference between nouns and creatures) */



rbool matchclass(int obj, int oclass)
{
  int i;
  if (oclass==0) return 0;
  for(i=obj;i!=oclass && i!=0;i=it_class(i));
  return i==oclass;
}


/* Functions for getting bascic information about items */

static const char *it_sdesc(int item)
{
   if (tnoun(item)) return noun[item-first_noun].shortdesc;
   if (tcreat(item)) return creature[item-first_creat].shortdesc;
   if (item<0) return dict[-item];
   return NULL;
}

rbool it_possess(int item)  
{
  int l;

  l=it_loc(item);
  return (l==LOC_PLAYER || l==LOC_WORN);
}

rbool it_proper(int item) 
{
  if (tcreat(item))
    return (!PURE_PROPER) || creature[item-first_creat].proper;
  if (tnoun(item))
    return noun[item-first_noun].proper;
  return 0;
}


static rbool invischeck(const char *s) 
{
  while(rspace(*s)) s++;
  return strncasecmp(s,"INVISIBLE",9)==0; 
}


static rbool it_invisible(int item, rbool sdesc_flag)
{
  if (sdesc_flag) 
    return invischeck(it_sdesc(item));   
  else {
    char *s;
    rbool tmp;

    if (it_name(item)==0 && it_adj(item)==0) return 1;
    s=objname(item); /* Must remember to rfree s before exiting */
    tmp=invischeck(s);
    rfree(s);
    return tmp;
  }
}


static rbool it_appears_empty(int item)
{
  int i;
  int sdesc_flag;

  if (item<0) return 1;
  sdesc_flag=!player_has(item);

  contloop(i,item)
    if (!it_invisible(i,sdesc_flag)) return 0;
  return 1;
}

/* We classify something as a weapon if it kills something. */
rbool it_isweapon(int objnum)
{
  int i;

  creatloop(i)
    if (matchclass(objnum,creature[i].weapon)) return 1;
  return 0;
}

/* This used to be a macro like troom, tnoun, and tcreat, but it
   got too complicated and isn't used in time-critical areas,
   anyhow */

rbool it_door(int obj,word nword)
{
  if (agt_is_magx()) return 0; /* No doors under Magx */
  if (tdoor(obj)) return 1; /* The basic door */
  if (it_loc(obj)==loc+first_room) return 0;
  return (nword==ext_code[wdoor]);
}


/* ------------------------------------------------------------------- */
/* Routines that manipulate the linked lists representing containment  */
/*  information   */

static void set_contents(int p, int newval)
{
  if (troom(p)) room[p-first_room].contents=newval;
  else if (p==LOC_PLAYER) player_contents=newval;
  else if (p==LOC_WORN) player_worn=newval;
  else if (tnoun(p)) noun[p-first_noun].contents=newval;
  else if (tcreat(p)) creature[p-first_creat].contents=newval;
  else {writeln("INT ERR: Invalid object heading chain.");return;}
}

static void set_next(int p, int newval)
{
  if (tnoun(p)) noun[p-first_noun].next=newval;
  else if (tcreat(p)) creature[p-first_creat].next=newval;
  else {writeln("INT ERR: Invalid object in chain.");return;}
}

void add_object(int where,int item)
{
  int p, q;

  set_next(item,0);

  if (where==0) return;
  p=it_contents(where);
 
  if (p==0 || p>item) {   
    set_contents(where,item);
    set_next(item,p);
  } else {  /* Figure out where to put the item */
    do {
      q=p;
      p=it_next(p);
    } while (p!=0 && p<item);
   
    set_next(q,item);  
    set_next(item,p);
  }
}


/* Reset the per-game flags and rebuild everything that follows from the
   object locations: contents lists, carried weight and size, and the
   something_pos_near_noun marks.  Run at start-up and after every
   restore. */
void init_vals(void)
{
  int i;

  quitflag=winflag=deadflag=endflag=0;
  cmd_saveable=0;
  last_he=last_she=last_it=0;
  totwt=totsize=0;
  for(i=0;i<room_count();i++)
    room[i].contents=0;
  player_contents=player_worn=0;
  for(i=0;i<noun_count();i++) {
    if (player_has(i+first_noun)) totwt+=noun[i].weight;
    if (noun[i].location==LOC_PLAYER) totsize+=noun[i].size;
    noun[i].something_pos_near_noun=0;
    noun[i].contents=noun[i].next=0;
  }
  for(i=0;i<creat_count();i++) 
    creature[i].contents=creature[i].next=0;
  for(i=0;i<noun_count();i++) {
    add_object(noun[i].location,i+first_noun);
    if (noun[i].nearby_noun>=first_noun && 
	noun[i].nearby_noun<=maxnoun)
      noun[noun[i].nearby_noun-first_noun].something_pos_near_noun=1;
  }
  for(i=0;i<creat_count();i++)
    add_object(creature[i].location,i+first_creat);
  objscore=0; /* Will need to recompute this ... */
}


static void set_location(int item, int newloc)
/* This routine assumes item is either a noun or a creature */
{
  int p,q;

  p=it_loc(item);
  if (p!=0) {    /* Fix .next values */
    q=it_contents(p);
    if (q==item) set_contents(p,it_next(item));
    else {
      while(q!=item && q!=0) {p=q;q=it_next(p);}
      assert(q!=0); /* This would mean the list structure was corrupted */     
      set_next(p,it_next(item));
    }
  }
  /* We've unlinked it from the list at this point. */
  
  if (tnoun(item))  
    noun[item-first_noun].location=newloc;
  else if (tcreat(item)) 
    creature[item-first_creat].location=newloc;

  add_object(newloc,item);
}


static long contweight(integer obj);

void it_reposition(int item,int newloc,rbool save_pos)
{
  integer i;

  if (tnoun(item)) {
    /* A container takes the weight of its contents with it */
    if (player_has(item)) totwt-=noun[item-first_noun].weight+contweight(item);
    if (it_loc(item)==LOC_PLAYER) totsize-=noun[item-first_noun].size;
    
    /* Set position to NULL */
    if (!save_pos) {
      noun[item-first_noun].pos_prep=0;
      noun[item-first_noun].pos_name=0;
      noun[item-first_noun].nearby_noun=0;
      noun[item-first_noun].position=NULL;
    }
    
    set_location(item,newloc);

    if (player_has(item))
      {
	totwt+=noun[item-first_noun].weight+contweight(item);
	if (noun[item-first_noun].win)
	  winflag=1;
      }
  if (it_loc(item)==LOC_PLAYER) /* only things you are carrying directly count vs.
			  size limit. */
    totsize+=noun[item-first_noun].size;
  }
  else if (tcreat(item)) {
    if (newloc==0) {
      creature[item-first_creat].timecounter=0; /* Reset attack counter */
      creature[item-first_creat].counter=0;
    }
    set_location(item,newloc);
  }

  nounloop(i) 
    if (noun[i].nearby_noun==item) {
      noun[i].nearby_noun=0;
      noun[i].pos_prep=0;
      noun[i].pos_name=0;
      noun[i].position=NULL;
    }
}



/* ------------------------------------------------------------------- */
/*  Routines to deal with size and weight      */

static long contsize(integer obj)
{
  int i;
  long net;

  net=0;
  contloop(i,obj) {
    if (tnoun(i)) 
      net+=noun[i-first_noun].size;
    if (!agt_is_magx())  /* Under Magx, size isn't recursive */
      net+=contsize(i);
  }
  return net;
}

static long contweight(integer obj)
{
  int i;
  long net;

  net=0;
  contloop(i,obj) {
    if (tnoun(i)) 
      net+=noun[i-first_noun].weight;
    net+=contweight(i);
  }
  return net;
}

/* The weight the LoadWeight conditions test.  AGT 1.7's Load_Weight
   (spctools.pa4) sums the nouns whose chain of locations ends at the
   player: things inside carried containers count, but worn things (and
   anything inside them) don't. */
long load_weight(void)
{
  if (agt_is_classic_runtime())
    return contweight(LOC_PLAYER);
  return totwt;
}

/* One step up the object tree: what *item is in.  Returns 0, leaving
   *item, if *item is its own location (Klaustrophobia has one) or the
   walk has gone on for TREE_WALK_MAX steps: a loop in the tree. */
rbool tree_step_up(int *item, long *steps)
{
  int next;

  next=it_loc(*item);
  if (next==*item || ++*steps>=TREE_WALK_MAX) {
    /* writeln("GAME ERROR: Loop in object tree.");*/
    return 0;
  }
  *item=next;
  return 1;
}

rbool is_within(integer obj1, integer obj2, rbool stop_if_closed)
     /* True if obj1 is contained in obj2 */     
{
  int i;
  long steps;

  for(i=obj1, steps=0; i!=obj2 && i>=maxroom && i!=LOC_WORN; ) {
    if (!tree_step_up(&i,&steps)) return 0;
    if (stop_if_closed && !it_open(i)) break;
  }
  return i==obj2;
}



int check_fit(int obj1, int obj2)
     /* Does obj1 fit inside obj2?  Return one of the FIT_... values 
	defined in exec.h */
{
  int size, weight;
  long net;
  /* Interpreters before ME 1.56 checked a container's weight limit and
     the size of what it already held only for the player's own load;
     Magx deliberately leaves the weight limit unchecked. */
  rbool checks_container_weight=(aver>AGTME155 && !agt_is_magx());
  rbool checks_net_size=(aver>AGTME155);

  assert(tnoun(obj1)); /* This should have been checked earlier */
  if (obj2==LOC_WORN) obj2=LOC_PLAYER; 

  if (obj2==LOC_PLAYER) size=weight=100;
  else {
    assert(tnoun(obj2)); /* check_fit shouldn't be called otherwise */
    size=noun[obj2-first_noun].size;
    weight=noun[obj2-first_noun].weight;
  }

  /* Weight */
  if (obj2==LOC_PLAYER || checks_container_weight) {

    net=noun[obj1-first_noun].weight;
    if (agt_is_magx()) net+=contweight(obj1);
    if (net>weight) return FIT_WEIGHT;

    if (obj2==LOC_PLAYER){
      if (is_within(obj1,LOC_PLAYER,0) || is_within(obj1,LOC_WORN,0)) net=0;
      net+=contweight(LOC_PLAYER);
      if (agt_is_magx()) 
	net+=contweight(LOC_WORN); 
      if (!PURE_SIZE) net=0;
    } else {
      if (is_within(obj1,obj2,0)) net=0; /* Avoid double-counting */
      net+=contweight(obj2); /* Net size of contents of obj2 */
    }
    if (net>weight) return FIT_NETWEIGHT;
  }

  net=noun[obj1-first_noun].size;
  if (net>size) return FIT_SIZE;
  /* The classic Put turns away a thing as large as the container, too
     (AGT 1.7 EXECSUBS.PA4: "IF N[num]^.size >= N[dest]^.size ... won't
     fit"); only the player's own load is tested with ">".  Checked in
     DOSBox with Klaustrophobia's RUNB.EXE (BIG 1.35): "The checkbook
     won't fit in the bucket!" */
  if (obj2!=LOC_PLAYER && net==size && agt_is_classic_runtime())
    return FIT_SIZE;

  if (obj2==LOC_PLAYER && !PURE_SIZE) return FIT_OK;

  if (obj2==LOC_PLAYER || checks_net_size) {
    if (it_loc(obj1)==obj2 
	|| (!agt_is_magx() && is_within(obj1,obj2,0)) )
      net=0; /* Avoid double-counting */
    net+=contsize(obj2); /* Net size of contents of obj2 */
    if (net>size) return FIT_NETSIZE;
  }
  
  return FIT_OK;
}



/* ------------------------------------------------------------------- */
/*  Scope and visibility routines                                      */

integer it_room(int item)
{
  long steps;

  steps=0;
  while(!troom(item)) {
    if (item==0) return 0;    
    if (item==LOC_PLAYER || item==LOC_WORN) {
      /* The player's room, by number: troom() and the callers want a
	 number, and loc is an index */
      if (item==loc+first_room || ++steps>=TREE_WALK_MAX) return 0;
      item=loc+first_room;
    } else if (!tree_step_up(&item,&steps)) return 0;
  }
  return item;
}

rbool player_has(int item)
{
  return is_within(item,LOC_PLAYER,0) || is_within(item,LOC_WORN,0);
}


/* Is room flag flagnum (1-based; 0 is none) set in the current room? */
static rbool room_flag_on(int flagnum)
{
  return flagnum && (room[loc].flag_noun_bits & (1L<<(flagnum-1)));
}

static rbool scope_check(int item, rbool use_flags)
{
  int curloc;
  long steps;

 if (it_isglobal(item)) return 1;  /* Global objects always in scope. */

 /* Flag objects in scope if their associated flag is set. */
 if (use_flags && room_flag_on(it_flagnum(item))) return 1;

 curloc=it_loc(item); /* Should work for nouns or creatures */
 steps=0;
 while (curloc>maxroom && curloc!=LOC_WORN && it_open(curloc))
   if (!tree_step_up(&curloc,&steps)) return 0;
 if (curloc==LOC_PLAYER || curloc==LOC_WORN || curloc==loc+first_room) return 1;
 else return 0;
}

rbool in_scope(int item)
/* strictly speaking, visible actually checks scope; this routine
   determines if an object would be in scope if there were no light
   problems. */
{
  return scope_check(item,1);
}

rbool in_scope_noflag(int item)
/* As in_scope, but a noun is not present just because the room has
   its flag set. The Present condition uses this: MRUN.EXE fails
   ?Present for a flag noun that is elsewhere (Elf's Christmas mirror
   at the ice door), although the player can still refer to it. */
{
  return scope_check(item,0);
}


static int good_light(int obj,int roomlight,rbool active)
     /* obj is a noun number */
     /* If active is false, we don't care if the light is actually turned
	on is the valid light */
{
  if (roomlight==1 && !noun[obj].light)
    return 0; /* obj is not a light source */
  if (roomlight>1) {
    if (!matchclass(first_noun+obj,roomlight))
      return 0; /* Not the correct light */    
    else return 1; /* The correct light _always_ illuminates the room */
  }
  if (!active) return 1;
 /* Now need to determine if obj is actually providing light */
  if (!noun[obj].on)
    return 0;  /* Light source is off or extinguished */
  return 1;
}

static int lightcheck(int parent,int roomlight,rbool active)
     /* This checks to see if anything contained in parent is a valid 
	room light */
     /* active=1 means that we only want active lights; 
	active=0 indicates that extinguished light sources are okay. */
{
  int i;

  contloop(i,parent) {
    if (tnoun(i) && good_light(i-first_noun,roomlight,active)) return 1;
    if (it_open(i) && lightcheck(i,roomlight,active)) 
      return 1; /* Check children */
  }
  return 0;
}


rbool islit(void)
{
  if (room[loc].light==0) return 1;
  if (lightcheck(loc+first_room,room[loc].light,1)) return 1;
  if (lightcheck(LOC_PLAYER,room[loc].light,1)) return 1; /* Player carried light */
  if (lightcheck(LOC_WORN,room[loc].light,1)) return 1; /* Worn light */
  return 0;
}

/* Is item visible to player? */
/* visible only works for "normal" items; if the object could 
   be a virtual object (i.e. with negative item number), then use
   gen_visible() below */
rbool visible(int item)
{
  assert(item>=0);
  /* The classic runtimes never ask about light here: their Is_Visible
     (AGT 1.7 SPCTOOLS.PA4) only wants the thing in the room, carried or
     worn, so what lies in a dark room can be picked up by name.  Hiding
     it came with the Master's Edition. */
  if (islit() || agt_is_classic())
    return in_scope(item);
  else 
    return player_has(item);
}

rbool genvisible(parse_rec *dob)
{
  int i;

  if (dob->obj>0) return visible(dob->obj);
  
  if (dob->info==D_INTERN) {
    if (dob->obj!=-ext_code[wdoor]) return 1;
    return islit(); /* If item is a is a door */
  }
  if (dob->info==D_GLOBAL || dob->info==D_NUM) return 1;
  if (dob->info==D_FLAG) {
    for(i=0;i<MAX_FLAG_NOUN;i++)  /* Flag nouns */
      if (flag_noun[i]!=0 && dob->obj==-flag_noun[i]
	  && (room[loc].flag_noun_bits & (1L<<i))!=0)
	 return 1;
    return 0;
  }
  if (dob->info==D_PIX) {
    for(i=0;i<MAX_PIX;i++)  /* PIX names */
      if (pix_name[i]!=0 && dob->obj==-pix_name[i] && 
	  (room[loc].PIX_bits & (1L<<i))!=0)
	return 1;
    return 0;
  }
  fatal("INTERNAL ERROR: Invalid gen_visible type.");
  return 0;
}




/* Need to find a noun related to w */
/* If there is an object with name w in scope, it returns 0
   (since the object will have already been added to the menu).
   if there are none, it returns the first object with name w. */
static integer find_related(word w)
{
  int i;
  int item;

  if (w==0) return 0;
  item=0;
  nounloop(i)
    if (noun[i].name==w) {
      if (visible(i+first_noun)) return i+first_noun;
      else if (item==0) item=i+first_noun;
    }
  creatloop(i)
    if (creature[i].name==w) {
      if (visible(i+first_creat)) return i+first_creat;
      else if (item==0) item=i+first_creat;
    }
  return item;
}


/* Can what item holds be seen: is it the player, what they wear, a
   room or something open? */
static rbool it_shows_contents(int item)
{
  return item==LOC_PLAYER || item==LOC_WORN || troom(item) || it_open(item);
}

/* Call visit on each root of the scope: what the player carries and
   wears, the current room, and the global things and those whose room
   flag is set.  The visitor walks into contents itself. */
static void for_each_scope_root(void (*visit)(integer item, void *ctx),
				void *ctx)
{
  int i;

  visit(LOC_PLAYER,ctx);
  visit(LOC_WORN,ctx);
  visit(loc+first_room,ctx);
  nounloop(i)
    if (noun[i].isglobal || room_flag_on(noun[i].flagnum))
      visit(i+first_noun,ctx);
  creatloop(i)
    if (creature[i].isglobal || room_flag_on(creature[i].flagnum))
      visit(i+first_creat,ctx);
}


static void add_to_scope(integer item, void *ctx)
{
  integer i;

  if (tnoun(item)) {
    noun[item-first_noun].scope=1;
    i=find_related(noun[item-first_noun].related_name);
    if (i!=0) {
      if (tnoun(i)) noun[i-first_noun].scope=1;
      else if (tcreat(i)) creature[i-first_creat].scope=1;
    }
  }
  else if (tcreat(item)) creature[item-first_creat].scope=1;
  if (it_shows_contents(item))
    contloop(i,item) 
      add_to_scope(i,ctx);
}


void compute_scope(void)
{
  int i;

  nounloop(i) noun[i].scope=0;
  creatloop(i) creature[i].scope=0;
  for_each_scope_root(add_to_scope,NULL);
}

void compute_seen(void)
{
  int i;

  compute_scope();
  nounloop(i)
    noun[i].seen=noun[i].seen || noun[i].scope;
  creatloop(i)
    creature[i].seen=creature[i].seen || creature[i].scope;
}


/* Is creature index i (not number) hostile and in the player's room? */
rbool hostile_here(int i)
{
  return creature[i].location==loc+first_room && creature[i].hostile;
}

/* The first hostile creature in the player's room, by number; 0 if none */
int first_hostile_here(void)
{
  int i;

  creatloop(i)
    if (hostile_here(i)) return i+first_creat;
  return 0;
}


/*---------------------------------------------------------------------*/
/*  Routines to compute the score */

void recompute_score(void)
{
  int obj;

  tscore-=objscore;
  objscore=0;
  nounloop(obj)
    if (noun[obj].points && !noun[obj].unused &&
	( visible(obj+first_noun) 
	  || is_within(obj+first_noun,treas_room,0) )   )
      objscore+=noun[obj].points;
  creatloop(obj)
    if (!creature[obj].unused && creature[obj].points 
	&& visible(obj+first_creat))
      objscore+=creature[obj].points;
  tscore+=objscore;
}



/*---------------------------------------------------------------------*/
/*  Menu Noun section: routines to get a list of 'relevant' nouns for  */
/*    the menuing system. They're here because they belong next to the */
/*    scope routines, above   */ 

/* The list get_nouns builds: 0-terminated, leng entries before the 0 */
typedef struct {
  int *list;
  int leng;
} noun_list;

static void add_mnoun(noun_list *nl, int n) 
{
  nl->list=rrealloc(nl->list,(nl->leng+2)*sizeof(int));
  nl->list[nl->leng]=n;
  nl->list[++nl->leng]=0;
}


/* This adds mitem and everything it contains */
static void add_mitem(integer item, void *ctx)
{
  noun_list *nl=ctx;
  integer i;

  if (tnoun(item) || tcreat(item)) add_mnoun(nl,item);
  if (it_shows_contents(item))
    contloop(i,item) 
      add_mitem(i,nl);
  /* Need to check related nouns */
  if (tnoun(item)) {
    i=find_related(noun[item-first_noun].related_name);
    if (i!=0) add_mnoun(nl,i);
  }
}


static word getword(int item,int n)
/* Gets nth word associated with item */
{
  if (n==1) {
    if (item<0) return -item;
    else if (tnoun(item)) return noun[item-first_noun].adj;
    else if (tcreat(item)) return creature[item-first_creat].adj;
  }
  if (n==2)
    if (tnoun(item) || tcreat(item)) return it_name(item);
  return 0;
}

static int cmp_nouns(const void *a,const void *b)
/*   *a, *b are object numbers; need alphabetic sort.*/
{
  word wa,wb;
  int cmp;

  wa=getword(*((const int*)a),1);
  wb=getword(*((const int*)b),1);
  cmp=strcmp(dict[wa],dict[wb]);
  if (cmp!=0) return cmp;
  wa=getword(*(const int*)a,2);
  wb=getword(*(const int*)b,2);
  return strcmp(dict[wa],dict[wb]);
}

int *get_nouns(void)
/* This returns the list of all objects that should show up on the menu */
/* The list should be 0 terminated and needs to be sorted */
{
  int i;
  noun_list nl;

  nl.list=rmalloc(sizeof(int));
  nl.list[0]=0;
  nl.leng=0;
  
  for(i=0;i<numglobal;i++) 
    add_mnoun(&nl,-globalnoun[i]);
  for(i=0;i<MAX_FLAG_NOUN;i++)
    if (room_flag_on(i+1))
      add_mnoun(&nl,-flag_noun[i]);
  for_each_scope_root(add_mitem,&nl);
  qsort(nl.list,nl.leng,sizeof(int),cmp_nouns);
  return nl.list;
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


static void rundesc(int i, descr_ptr dptr[],const char *shortdesc, int msgid)
{
  if (dptr[i].size>0) 
    print_descr(dptr[i],1);
  else if (!invischeck(shortdesc)) 
    raw_lineout(shortdesc,1,MSG_DESC,NULL);
  else sysmsg(msgid,"$You$ see nothing unexpected.");
} 

/* The classic runtimes' List_Contents (AGT 1.7 DESCRIBE.PA4; checked
   against RUN.EXE 1.35) differs from the Master's Edition one in three
   ways: below the top level each entry ends in " (in the <noun>)" and
   shows no position; what an INVISIBLE noun holds is not listed; and
   EXAMINE lists a noun's contents a level down with no "Which contains:"
   above them.  It also indents two spaces a level where we keep three:
   the Glk front end tells a list from a paragraph by its indentation,
   and descriptions indented three spaces are common.  The runtimes of
   Cosmoserve and Shades of Gray (the 1992 and 1991 releases, tried in
   DOSBox-X) list the same way.  Not 1.8x (see agt_is_classic_runtime). */


void it_describe(int dob)
{
  if (troom(dob)) 
    print_descr(room_ptr[dob-first_room],1);
  else if (tnoun(dob))
    rundesc(dob-first_noun,noun_ptr,noun[dob-first_noun].shortdesc,194);
  else if (tcreat(dob))
    rundesc(dob-first_creat,creat_ptr,
	   creature[dob-first_creat].shortdesc,195);
  else if (dob==-ext_code[wdoor])  /* i.e. DOOR */
    {
      if (room[loc].locked_door) 
	sysmsg(21,"$You$ see a locked door.");
      else sysmsg(22,"$You$ see a perfectly normal doorway.");
    }
  else sysmsg(194,"$You$ see nothing unexpected.");
  /* Only an open container shows what it holds, as in the scope rules
     (it_open). The Atari ST runtime shows nothing in Dragonslayer's marble
     stone, which is neither open nor closable; listing such contents gave
     away the wallet in pp20 before the game's own "you find" text. */
  if (tnoun(dob) && 
      noun[dob-first_noun].open && 
      !it_appears_empty(dob)) {
    /* A noun with no description of its own was described by its short
       one, which ends no line. */
    if (curr_x>0) writeln("");
    if (agt_is_classic_runtime())
      print_contents(dob,2);
    else {
      sysmsg(228,"Which contains:");
      print_contents(dob,1);
    }
  }
}



static char *build_position(word prp,word name)
/* Return the malloc'd string '$prep$ the $name$' */
{
  int leng;
  char *s;

  leng=strlen(dict[prp])+strlen(dict[name])+6; /* includes final '\0' */
  s=rmalloc(leng*sizeof(char));
  
  strncpy(s,dict[prp],leng);
  strncat(s," the ",leng-strlen(s)-1);
  strncat(s,dict[name],leng-strlen(s)-1);
  assert((int)strlen(s)+1==leng);
  return s;
}






/* AGT 1.7 Inventory (execsubs.pa4) never shows a position: the Master's
   Edition does, for what the player carries or wears too */
static rbool shows_position(int parent)
{
  return (parent!=LOC_PLAYER && parent!=LOC_WORN) || agt_is_me();
}

static void print_obj_where(int obj,int ind_lev,rbool sdesc_flag)
/* The note after an object in a list that says where it is: its
   container in a classic game, its position, or the invisible object
   holding it */
{
  int parent;
  char *t, *posstr;

  parent=it_loc(obj);
  if (agt_is_classic_runtime() && ind_lev>1) {
    writestr(" (in the ");
    writestr(dict[it_name(parent)]);
    writestr(")");
  }
  else if (tnoun(obj) && noun[obj-first_noun].pos_prep!=0
	   && shows_position(parent)) {
    writestr(" (");
    if (noun[obj-first_noun].pos_prep==-1)
      writestr(noun[obj-first_noun].position);
    else  {
      posstr=build_position(noun[obj-first_noun].pos_prep,
			    noun[obj-first_noun].pos_name);
      writestr(posstr);
      rfree(posstr);
    }
    writestr(")");
  }
  else if (!agt_is_classic_runtime()
	   && parent>=first_noun && it_invisible(parent,sdesc_flag) 
	   && (it_name(parent)!=0 || it_adj(parent)!=0) ) {
    /* (The classic List_Contents has nothing of the kind: Cosmoserve's
       runtime lists the letter in the INVISIBLE drain with no note.) */
    /* If the parent object *isn't* invisible, we will already have
       printed it out */
    /* This also relies on sdesc_flag being the same for parent 
       and child objects */
    if (parent>=first_creat && parent<=maxcreat)
      sysmsg(221,"(Carried by");
    else 
      sysmsg(222," (Inside");      
    t=objname(parent);
    writestr(t);rfree(t);
    sysmsg(223,")");
  }
}

static int print_obj(int obj,int ind_lev,rbool by_sdesc)
/* Prints out s on a line of its own if obj isn't INVISIBLE */
/* by_sdesc: always use the short description (show_contents() in a
   classic game) */
/* parent_descr is true if the parent has been described, false
   otherwise (say if the parent is invisible). */
/* ind_lev=indentation level */
/* Return 1 if we actually printed something, 0 if obj is invisible */
{
  int sdesc_flag; /* True if should print out as sdesc rather than
		as adjective-noun */
  int i, retval;
  const char *s;
  char *t, *s0;

  if (tcreat(obj) && creature[obj-first_creat].initdesc!=0)
    return 0; /* Don't print normal description if printing initdesc */

  s0=NULL;
  sdesc_flag=!player_has(obj); /* This should be tested. */
  sdesc_flag=sdesc_flag||by_sdesc;
  sdesc_flag=sdesc_flag||(ind_lev>1);  /* It seems that AGT uses the
					    sdesc for describing items
					    contained in other items */
  /* Some code below relies on this, as well */

  if (sdesc_flag) 
    s=it_sdesc(obj);
  else if (it_name(obj)==0 && it_adj(obj)==0)  /* Invisible */
    return 0;
  else {
    s0=objname(obj); /* Must remember to rfree s before exiting */
    if (agt_is_me()) {
      for(t=s0;isspace(*t);t++); /* Skip over initial whitespace... */
      *t=toupper(*t);  /* ...and upcase the first non-space character */
    }
    s=s0;
  }

  retval=0;
  if (sdesc_flag && tnoun(obj) && noun[obj-first_noun].initdesc!=0) {
    retval=1;
    msgout(noun[obj-first_noun].initdesc,1);
    noun[obj-first_noun].initdesc=0; /* Only show it once */
  }
  else if (!invischeck(s)) {
    retval=1; /* We're actually going to print something */
    list_line=1;
    in_list_entry=1;
    for(i=0;i<ind_lev;i++) writestr("   ");
    raw_lineout(s,sdesc_flag,MSG_DESC,NULL);
        /* Do $word$ formatting if sdesc */
    print_obj_where(obj,ind_lev,sdesc_flag);
    if (tnoun(obj) && noun[obj-first_noun].light && noun[obj-first_noun].on
	&& PURE_OBJ_DESC)
      sysmsg(220," (Providing light)");
    writeln("");
    in_list_entry=0;
  }
  if (!sdesc_flag)
    rfree(s0);
  return retval;
}


static int list_contents(int obj,int ind_lev,rbool by_sdesc)
/* obj=object to list contents of; ind_lev=indentation level */
/* Returns number of objects contained in obj that were listed */
{
  int i, cnt;

  cnt=0;

  contloop(i,obj) {
      int shown=print_obj(i,ind_lev,by_sdesc);
      if (shown) cnt++;
      if (it_open(i) && (shown || !agt_is_classic_runtime()))
	list_contents(i,ind_lev+1,by_sdesc);
    }
  return cnt;
}

int print_contents(int obj,int ind_lev)
{
  return list_contents(obj,ind_lev,0);
}


/* The ShowContents action.  The classic List_Contents (AGT 1.7
   DESCRIBE.PA4, which COMMAND.PA4 calls for it) always prints the short
   description; only the inventory, which is separate code there, names
   what the player holds.  So the contents of a carried container come
   out as descriptions, as Shades of Gray's runtime shows them for OPEN
   WALLET. */
int show_contents(int obj)
{
  return list_contents(obj,1,agt_is_classic_runtime());
}


/* ------------------------------------------------------------------- */
/*  Routines for directly getting and setting object properties and   */
/*   attributes. */



static void *compute_addr(int obj, int prop, const prop_struct *ptable)
{
  int ofs;
  void *base;

  if (DIAG)
    rprintf("(Accessing %s->%s)\n",dict[it_name(obj)],ptable[prop].name);
  if (troom(obj)) {
    base=(void*)(&room[obj-first_room]);
    ofs=ptable[prop].room;
  }
  else if (tnoun(obj)) {
    base=(void*)(&noun[obj-first_noun]);
    ofs=ptable[prop].noun;
  }
  else if (tcreat(obj)) {
    base=(void*)(&creature[obj-first_creat]);
    ofs=ptable[prop].creature;
  }
  else return NULL;
  
  if (ofs==-1) /* Field doesn't exist in this type of object */
    return NULL;

  return (void*) ( ((char*)base) + ofs );
}


long getprop(int obj, int prop) 
{
  integer *paddr;

  if (prop>=NUM_PROP) return 0;
  paddr=(integer*)compute_addr(obj,prop,proplist);
  if (paddr==NULL) return 0;
  return *paddr;
}

void setprop(int obj, int prop, long val)
{
  integer *paddr;

  if (prop>=NUM_WPROP) {
    writeln("GAME ERROR: Read-only or non-existant property.");
    return;
  }

  paddr=(integer*)compute_addr(obj,prop,proplist);
  if (paddr==NULL) {
    writeln("GAME ERROR: Property-object mismatch.");
    return;
  }
  *paddr=val;
}

rbool getattr(int obj, int prop) 
{
  rbool *paddr;

  if (prop>=NUM_ATTR) return 0;
  paddr=(rbool*)compute_addr(obj,prop,attrlist);
  if (paddr==NULL) return 0;
  return *paddr;
}

void setattr(int obj, int prop, rbool val)
{
  rbool *paddr;

  if (prop>=NUM_WATTR && prop!=ATTR_SEEN) {
    writeln("GAME ERROR: Read-only or non-existant attribute.");
    return;
  }

  paddr=(rbool*)compute_addr(obj,prop,attrlist);
  if (paddr==NULL) {
    writeln("GAME ERROR: Property-object mismatch.");
    return;
  }
  *paddr=val;
}



/* ------------------------------------------------------------------- */
/*  This sets up the creat_fix[] array, which is used to determine the */
/*  scan ranges for addressed creatures in cases where there is more */
/*  than one creature of the same name */

void init_creat_fix(void)
{
  int i,j;

  creat_fix=rmalloc(rangefix(creat_count())*sizeof(integer));
  for(i=0;i<creat_count();i++)
    creat_fix[i]=i+first_creat;  
  for(i=0;i<creat_count();i++)
    if (creat_fix[i]==i+first_creat)  /* That is, it hasn't changed. */
      for(j=i+1;j<creat_count();j++)
	if (creature[i].name==creature[j].name &&
	    creature[i].adj==creature[j].adj)
	  creat_fix[j]=i+first_creat;  /* That is, j --> i */  
}

void free_creat_fix(void)
{
  rfree(creat_fix);
}

/* ------------------------------------------------------------------- */

int it_contents(integer obj)
{
  if (tnoun(obj)) return noun[obj-first_noun].contents;
  else if (troom(obj)) return room[obj-first_room].contents;
  else if (tcreat(obj)) return creature[obj-first_creat].contents;
  else if (obj==LOC_PLAYER) return player_contents;
  else if (obj==LOC_WORN) return player_worn;
  else return 0;
}

rbool it_lockable(integer obj, word nword)
{
  if (tnoun(obj)) return noun[obj-first_noun].lockable;
  else if (it_door(obj,nword)) return 1;
  else return 0;
}

rbool it_locked(integer obj, word nword)
{
  if (tnoun(obj)) return noun[obj-first_noun].locked;
  else if (it_door(obj,nword) && room[loc].locked_door) return 1;
  else return 0;
}







