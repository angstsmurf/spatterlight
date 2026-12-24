/*  gamedata.c-- Miscellaneous utilities and data structures */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                       */
/* This is part of the source for both AGiliTy: the (Mostly) Universal */
/*       AGT Interpreter and for the Magx adventure game compiler.    */

/*
  The tables of built-in properties, attributes and opcodes, a few strings,
  and the lookups that go with them.  The dictionary is in dict.c, the verb
  synonyms and the sorting of commands in verbs.c, object flags and
  properties in objattr.c.
*/

#include "agility.h"
#include <assert.h>
#include <stddef.h>


/* ------------------------------------------------------------------- */
/*  Preinitialized data structures                                     */
/*    Most of the preinitialized data structures used by all of the    */
/*    AGT-related programs go here .                                   */
/* ------------------------------------------------------------------- */


/* ------------------------------------------------------------- */
/* Tables of built in properties and attributes */
/* ------------------------------------------------------------- */

#define ALL_THREE(p) {#p,offsetof(room_rec,p),offsetof(noun_rec,p), \
    offsetof(creat_rec,p)}
#define ROOM_NOUN(p) {#p,offsetof(room_rec,p),offsetof(noun_rec,p),-1}
#define NOUN_CREAT(p) {#p,-1,offsetof(noun_rec,p),offsetof(creat_rec,p)}
#define ROOM_ONLY(p) {#p, offsetof(room_rec,p), -1, -1}
#define NOUN_ONLY(p) {#p, -1, offsetof(noun_rec,p),-1}
#define CREAT_ONLY(p) {#p, -1, -1, offsetof(creat_rec,p)}

const prop_struct proplist[NUM_PROP]={
     /* The following are writable */
  ALL_THREE(oclass),ALL_THREE(points),ROOM_ONLY(light),
  NOUN_ONLY(num_shots),NOUN_ONLY(weight),NOUN_ONLY(size),
  CREAT_ONLY(counter),CREAT_ONLY(timecounter),
    /* The remaining properties are read-only */
  NOUN_CREAT(location),ROOM_NOUN(key),CREAT_ONLY(weapon),CREAT_ONLY(threshold),CREAT_ONLY(timethresh),
  NOUN_CREAT(flagnum)
};

const prop_struct attrlist[NUM_ATTR]={
     /* The following are writable */
  NOUN_ONLY(on),NOUN_ONLY(open),NOUN_ONLY(locked),NOUN_ONLY(movable),
  CREAT_ONLY(groupmemb), CREAT_ONLY(hostile),
     /* The remaining attributes are read-only */
  ROOM_ONLY(end),ROOM_NOUN(win),ROOM_ONLY(killplayer),NOUN_ONLY(plural),
  NOUN_ONLY(pushable),NOUN_ONLY(pullable),NOUN_ONLY(turnable),NOUN_ONLY(playable),NOUN_ONLY(readable),NOUN_ONLY(closable),
  NOUN_ONLY(lockable),NOUN_ONLY(edible),NOUN_ONLY(wearable),NOUN_ONLY(drinkable),NOUN_ONLY(poisonous),NOUN_ONLY(light),
  NOUN_ONLY(shootable),NOUN_CREAT(isglobal),
  /* This is writable again */
  ALL_THREE(seen),  /* ATTR_SEEN */
  NOUN_CREAT(proper) /* This is not writable */
};

#undef ALL_THREE
#undef ROOM_NOUN
#undef NOUN_CREAT
#undef ROOM_ONLY
#undef CREAT_ONLY
#undef NOUN_ONLY


/* ------------------------------------------------------------- */
/*  Tables of Opcodes                                            */
/*   These gives the names and argument types of all of the AGT  */
/*   opcodes.                                                    */
/* ------------------------------------------------------------- */


/* All of the following are undefined again just after the table */

#define OPT_NUM AGT_NUM
#define OPT_VAR AGT_VAR
#define OPT_ROOM AGT_ROOM
#define OPT_ITEM AGT_ITEM
#define OPT_OBJ (AGT_ITEM|AGT_CREAT)
#define OPT_LOC (OPT_ROOM|OPT_OBJ|AGT_NONE|AGT_SELF|AGT_WORN)


/* opcode, argnum, arg1, arg2 */
#define OP0(s)  {#s,0,0,0}
#define OP1(s,a1) {#s,1,(a1),0}
#define OP2(s,a1,a2) {#s,2,(a1),(a2)}

const opdef cond_def[]=
{
  AGT_COND_OPS(OP0,OP1,OP2)
};


const opdef act_def[]=
{
  AGT_ACT_OPS(OP0,OP1,OP2)
};

const opdef end_def[]=
{
  AGT_END_OPS(OP0,OP1,OP2)
};

const opdef illegal_def=OP0(ILLEGAL);

/* The enums in opcodes.h must end where the ranges above say they do. */
typedef char agt_cond_ops_end_at_MAX_COND[COND_CanGo==MAX_COND ? 1 : -1];
typedef char agt_act_ops_end_at_PREWIN_ACT
  [ACT_MoveInDirection==PREWIN_ACT ? 1 : -1];
typedef char agt_end_ops_end_at_MAX_ACT[ACT_DoneWithTurn==MAX_ACT ? 1 : -1];

#undef OP0
#undef OP1
#undef OP2

#undef OPT_NUM
#undef OPT_VAR
#undef OPT_ROOM
#undef OPT_ITEM
#undef OPT_OBJ
#undef OPT_LOC


/* ------------------------------------------------------------- */
/* Miscellaneous collections of strings                          */
/* ------------------------------------------------------------- */

const char* verstr[]={"????","SMALL","BIG","MASTER","SOGGY"};
const char* averstr[]={"????","1.0","1.18",
		       "1.2","1.32/COS","Classic",
		       "1.82","1.83",
		       "1.5/H","1.5/F","1.6",
		       "ME/1.0b","ME/1.0a",
		       "ME/1.5","ME/1.55","ME/1.6",
		       "Magx"};
_Static_assert(sizeof(averstr)/sizeof(averstr[0])==AGX00+1,
	       "averstr needs a name for each aver");

const char *portstr=PORTSTR;
const char *version_str="version 1.1.2";

/* Names of exits */
const char* exitname[NUM_DIRS+1]=
        {"N","S","E","W","NE","NW","SE","SW","U","D","IN","OUT","SPC"};




/* ------------------------------------------------------------------- */
/* General utilities linking objects to their names                   */
/* ------------------------------------------------------------------- */

char *objname(int i)  /* returns malloc'd name string of object i */
{
  char *s;
  size_t sLen;

  if (i<0 && i>-dp)
    return rstrdup(dict[-i]);
  if (i==0)
    return rstrdup("....");
  if (i==LOC_PLAYER) return rstrdup("*Self*");
  if (i==LOC_WORN) return rstrdup("*Worn*");
  if (i>=first_room && i<=maxroom)
    return rstrdup(room[i-first_room].name);
  if ( (i>=first_noun && i<=maxnoun) || (i>=first_creat && i<=maxcreat) ) 
    {
      word adjw,nounw;
      if (i>=first_noun && i<=maxnoun) {
	adjw=noun[i-first_noun].adj;
	nounw=noun[i-first_noun].name;
      }
      else {
	adjw=creature[i-first_creat].adj;
	nounw=creature[i-first_creat].name;
      }
      if (adjw==0 || !strcmp(dict[adjw],"no_adjective")) 
	return rstrdup(dict[nounw]);
      return concdup(dict[adjw],dict[nounw]);
    }
 /* At this point we can't get a name: return ILLn. */
  sLen = 3+1+(5*sizeof(int))/2+1;
  s=rmalloc(sLen);
         /* Make sure we have enough space in case i is big */
  snprintf(s,sLen,"ILL%d",i);
  return s;
}


/* ------------------------------------------------------------------- */
/*  Functions for getting opcode information                           */
/* ------------------------------------------------------------------- */


/* Returns the opdef structure associated with an opcode */
const opdef *get_opdef(integer op)
{
  op=OP_CODE(op);  /* Strip operand information */
  if (op<0 || (op>MAX_COND && op<START_ACT) || (op>PREWIN_ACT && op<WIN_ACT)
      || (op>MAX_ACT) ) {
    return &illegal_def;
  }
  if (op>=WIN_ACT) 
    return &end_def[op-WIN_ACT];
  if (op>=START_ACT)
    return &act_def[op-START_ACT];
  return &cond_def[op];
}


/* ------------------------------------------------------------------- */
/* Functions for reading in descriptions                               */
/* ------------------------------------------------------------------- */


descr_line *read_descr(long start,long size)
{
  if (agx_file) 
    return agx_read_descr(start,size);
  else 
    return agt_read_descr(start,size);
}

void free_descr(descr_line *txt)
{
  if (txt==NULL) return;
  rfree(txt[0]);  /* First free the string block containing the text...*/
  rfree(txt);    /* ... then the array of pointers to it */
}


