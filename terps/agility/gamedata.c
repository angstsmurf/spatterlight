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

#define rnc(p) {#p,offsetof(room_rec,p),offsetof(noun_rec,p), \
    offsetof(creat_rec,p)}
#define rn(p) {#p,offsetof(room_rec,p),offsetof(noun_rec,p),-1}
#define nc(p) {#p,-1,offsetof(noun_rec,p),offsetof(creat_rec,p)}
#define rc(p) {#p,offsetof(room_rec,p),-1,offsetof(creat_rec,p)}
#define r(p) {#p, offsetof(room_rec,p), -1, -1}
#define n(p) {#p, -1, offsetof(noun_rec,p),-1}
#define c(p) {#p, -1, -1, offsetof(creat_rec,p)}

const prop_struct proplist[NUM_PROP]={
     /* The following are writable */
  rnc(oclass),rnc(points),r(light),
  n(num_shots),n(weight),n(size),
  c(counter),c(timecounter),
    /* The remaining properties are read-only */
  nc(location),rn(key),c(weapon),c(threshold),c(timethresh),
  nc(flagnum)
};

const prop_struct attrlist[NUM_ATTR]={
     /* The following are writable */
  n(on),n(open),n(locked),n(movable),
  c(groupmemb), c(hostile),
     /* The remaining attributes are read-only */
  r(end),rn(win),r(killplayer),n(plural),
  n(pushable),n(pullable),n(turnable),n(playable),n(readable),n(closable),
  n(lockable),n(edible),n(wearable),n(drinkable),n(poisonous),n(light),
  n(shootable),nc(isglobal),
  /* This is writable again */
  rnc(seen),  /* ATTR_SEEN */
  nc(proper) /* This is not writable */
};

#undef rnc
#undef rn
#undef nc
#undef rc
#undef r
#undef c
#undef n


/* ------------------------------------------------------------- */
/*  Tables of Opcodes                                            */
/*   These gives the names and argument types of all of the AGT  */
/*   opcodes.                                                    */
/* ------------------------------------------------------------- */


/* All of the following are undefined again just after the table */

#define n AGT_NUM
#define v AGT_VAR
#define r AGT_ROOM
#define i AGT_ITEM

#define o (AGT_ITEM|AGT_CREAT)  /* "object" */
#define l (r|o|AGT_NONE|AGT_SELF|AGT_WORN)   /* "location" */


/* opcode, argnum, arg1, arg2 */
#define a(s)  {#s,0,0,0}  
#define b(s,a1) {#s,1,(a1),0}
#define c(s,a1,a2) {#s,2,(a1),(a2)}

const opdef cond_def[]=
{
  AGT_COND_OPS(a,b,c)
};


const opdef act_def[]=
{
  AGT_ACT_OPS(a,b,c)
};

const opdef end_def[]=
{
  AGT_END_OPS(a,b,c)
};

const opdef illegal_def=a(ILLEGAL);

/* The enums in opcodes.h must end where the ranges above say they do. */
typedef char agt_cond_ops_end_at_MAX_COND[COND_CanGo==MAX_COND ? 1 : -1];
typedef char agt_act_ops_end_at_PREWIN_ACT
  [ACT_MoveInDirection==PREWIN_ACT ? 1 : -1];
typedef char agt_end_ops_end_at_MAX_ACT[ACT_DoneWithTurn==MAX_ACT ? 1 : -1];

#undef a
#undef b
#undef c

#undef n 
#undef v
#undef r
#undef i
#undef o
#undef l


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

  if (i<0) 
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


