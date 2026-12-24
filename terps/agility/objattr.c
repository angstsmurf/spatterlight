/*  objattr.c-- the object flags and properties of AGX games */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                       */
/* This is part of the source for both AGiliTy: the (Mostly) Universal */
/*       AGT Interpreter and for the Magx adventure game compiler.    */

#include "agility.h"


/* ------------------------------------------------------------------- */
/*  ObjFlag and ObjProp routines                                       */
/* ------------------------------------------------------------------- */

/* Entries needed in objflag[] (OBJATTR_FLAG) or objprop[] (OBJATTR_PROP) */
long objextsize(rbool prop)
{
  rbool isflag=(prop==OBJATTR_FLAG);

  return num_oattrs(OBJ_KIND_ROOM,isflag)*rangefix(room_count())
    +num_oattrs(OBJ_KIND_NOUN,isflag)*rangefix(noun_count())
    +num_oattrs(OBJ_KIND_CREATURE,isflag)*rangefix(creat_count());
}

/* The OBJ_KIND_ of obj, and the first number of that kind; -1 if obj is
   not a room, noun or creature */
static int obj_kind_of(integer obj, int *firstobj)
{
  if (troom(obj)) {*firstobj=first_room; return OBJ_KIND_ROOM;}
  if (tnoun(obj)) {*firstobj=first_noun; return OBJ_KIND_NOUN;}
  if (tcreat(obj)) {*firstobj=first_creat; return OBJ_KIND_CREATURE;}
  return -1;
}

long lookup_objflag(int id, int t, char *ofs)
{
  if (id<0 || id>=oflag_cnt) return -1;
  switch (t) 
    {
    case OBJ_KIND_ROOM: *ofs=attrtable[id].rbit; return attrtable[id].r;
    case OBJ_KIND_NOUN: *ofs=attrtable[id].nbit; return attrtable[id].n; 
    case OBJ_KIND_CREATURE: *ofs=attrtable[id].cbit; return attrtable[id].c; 
    default: rprintf("INT ERROR: Invalid object type.\n");
      return -1;
    }
}

long lookup_objprop(int id, int t)
{
  if (id<0 || id>=oprop_cnt) return -1;
  switch (t) 
    {
    case OBJ_KIND_ROOM: return proptable[id].r;
    case OBJ_KIND_NOUN: return proptable[id].n;
    case OBJ_KIND_CREATURE: return proptable[id].c;
    default: rprintf("INT ERROR: Invalid object type.\n");
      return -1;
    }
}

int num_oattrs(int t, rbool isflag)
{
  switch(t) 
    {
    case OBJ_KIND_ROOM: return isflag ? num_rflags : num_rprops;
    case OBJ_KIND_NOUN: return isflag ? num_nflags : num_nprops;
    case OBJ_KIND_CREATURE: return isflag ? num_cflags : num_cprops;
    default: rprintf("INT ERROR: Invalid object type.\n");
        return 0;
    }
}

static rbool op_simpflag(uchar *pf, char ofs, int op)
     /* op: 0=clear, 1=set, 2=nop, 3=toggle    two bits: <ab> */
{
  unsigned char mask, amask, bmask;

  mask=1<<ofs;
  amask=~mask | ( (op>>1) << ofs );
  bmask=(op&1)<<ofs;

  *pf=(*pf & amask)^bmask;

  return (*pf & mask)!=0;  
}

static long calcindex(integer obj, integer objbase, int ocnt, int base)
{
  int rval;

  if (base==-1) rval=-1;
  else rval=(obj-objbase)*ocnt + base;
  /* rprintf("INDEX %d + %d::%d ==> %d\n",base,obj,ocnt,rval); */
  return rval;
}


rbool have_objattr(rbool prop,integer obj,int id)
{
  int t, firstobj;
  char ofs;

  t=obj_kind_of(obj,&firstobj);
  if (t<0) return 0;
  if (prop)
    return (lookup_objprop(id,t)>=0);
  else 
    return (lookup_objflag(id,t,&ofs)>=0);
}


rbool op_objflag(int op, integer obj, int id)
{
  /* op: OBJFLAG_CLEAR, _SET, _GET (no change) or _TOGGLE */
  int index;
  int t, firstobj;
  char ofs;

  t=obj_kind_of(obj,&firstobj);
  if (t<0) return 0;

  index=calcindex(obj,firstobj,num_oattrs(t,1),lookup_objflag(id,t,&ofs));
  if (index==-1) return 0;

  return op_simpflag(&objflag[index],ofs,op);
}

long op_objprop(int op, int obj, int id, long val)
{
  /* op: OBJPROP_GET or OBJPROP_SET */
  int index, t, firstobj;

  t=obj_kind_of(obj,&firstobj);
  if (t<0) return 0;

  index=calcindex(obj,firstobj,num_oattrs(t,0),lookup_objprop(id,t));
  if (index==-1) return 0;

  if (op==OBJPROP_GET) return objprop[index];
  else objprop[index]=val;
  return val;
}

const char *get_objattr_str(int dtype,int id,long val)
{
  int max_val;

  if (dtype==AGT_OBJPROP) {
    if (!proptable || !propstr || id<0 || id>=oprop_cnt) return "";
    max_val=proptable[id].str_cnt;
    if (val<0) val=0;
    if (val>=max_val) val=max_val-1;
    if (max_val>0)
      return propstr[ proptable[id].str_list + val ];
    return "";
  } else if (dtype==AGT_VAR) {
    if (!vartable || !propstr || id<0 || id>VAR_NUM) return "";
    max_val=vartable[id].str_cnt;
    if (val<0) val=0;
    if (val>=max_val) val=max_val-1;
    if (max_val>0)
	return propstr[ vartable[id].str_list + val ];
    return "";
  } else if (dtype==AGT_OBJFLAG) {
    if (attrtable && id>=0 && id<oflag_cnt) 
      return (val ? attrtable[id].ystr : attrtable[id].nstr);
    else
      return (val ? "yes" : "no");
  } else if (dtype==AGT_FLAG) {
    /* This uses yes/no as defaults, not on/off */
    if (flagtable && id>=0 && id<=FLAG_NUM) 
      return val ? flagtable[id].ystr : flagtable[id].nstr;
    else
      return val ? "on" : "off";
  } else
    rprintf("INTERNAL ERROR: Invalid data type for get_objattr_str().");
  return "";
}
