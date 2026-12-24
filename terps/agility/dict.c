/*  dict.c-- the dictionary and the vocabulary it starts with */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                       */
/* This is part of the source for both AGiliTy: the (Mostly) Universal */
/*       AGT Interpreter and for the Magx adventure game compiler.    */

#include <ctype.h>
#include <assert.h>
#include "agility.h"
#include "language.h"


/* ------------------------------------------------------------------- */
/* Dictionary primitives: the basic functions for manipulating the     */
/* dictionary data structures.                                         */
/* ------------------------------------------------------------------- */
#define DICT_INIT 12*1024 /* Starting size of dictstr */
#define DICT_GRAN 1024  /* Granularity of dictstr size requests 
			   must be at least 4. */
#define SYN_GRAIN 32 /* Granularity of requests for synonym array; this
			   is in units of sizeof(word) */

#define HASHSIZE (1<<HASHBITS)
#define HASHMASK (HASHSIZE-1)

static word hash[HASHSIZE];

static int hashfunc(const char *s)
{
  unsigned long n, i;

  n=0;
  for(;*s!=0;s++) {
    n+=(n<<2)+(uchar)*s;
    i=n & ~HASHMASK;
    if (i)
     n=(n^(i>>HASHBITS))&HASHMASK; 
  }
  return (n & HASHMASK);
}

/* The hash slot after s: the first empty one from its hash value on */
static int free_slot(const char *s)
{
  int i;

  for(i=hashfunc(s);hash[i]!=-1;i=(i+1)&HASHMASK);
  return i;
}

static word search0_dict(const char *s)
{
  int i;

  for(i=hashfunc(s);
      hash[i]!=-1 && strcmp(s,dict[hash[i]])!=0;
      i=(i+1)&HASHMASK);
  return hash[i];
}

word search_dict(const char *s)	    
/* This does a case-insensitive search */
{
  word w;
  char *t,*p;

  t=rstrdup(s);
  for(p=t;*p;p++) *p=tolower(*p);
  w=search0_dict(t);
  rfree(t);
  return w;
}
  
/* The basic routine to add s to the dictionary; this does no preprocessing
  of s; use add_dict for that */
static word add0_dict(const char *s)
{
  int i;
  long newptr;
  char *newstr;

  i=search0_dict(s);
  if (i!=-1) return i; 
  /* Okay, it's not in the dictionary; need to add it. */
  /*  rprintf("Adding %s\n",s);*/

  dict=rrealloc(dict,sizeof(char*)*(dp+1));
  newptr=dictstrptr+strlen(s)+1;
  if (newptr>dictstrsize) {  /* Enlarge dictstr */
    if (dictstrsize==0) dictstrsize=DICT_INIT;
    while(newptr>dictstrsize)
      dictstrsize+=DICT_GRAN;
    newstr=rrealloc(dictstr,dictstrsize);
    /* Now need to update all of our pointers */
    for(i=0;i<dp;i++)
      dict[i]=(dict[i]-dictstr)+newstr;
    dictstr=newstr;
  }
  strncpy(dictstr+dictstrptr,s,dictstrsize-dictstrptr); /* Copy word into memory */
  dict[dp]=dictstr+dictstrptr;
  dictstrptr=newptr;

  /* Update the hash table */
  /* One entry stays empty: that is what ends a search */
  if (dp>=HASHSIZE-1) fatal("Hash table overflow");
  hash[free_slot(s)]=dp;
  return dp++;
}

static void init_hash(void)
{
  int i;

  for(i=0;i<HASHSIZE;i++) hash[i]=-1;
}


/* This routine rebuilds the hash table from the dictionary. */
/* It's used by the AGX reading routines, since they save */
/* the dictionary but not the hash table */
static void rebuild_hash(void)  
{
  int i;

  if (dp>=HASHSIZE) fatal("Hash table overflow");
  init_hash();

  for(i=0;i<dp;i++)
    hash[free_slot(dict[i])]=i;
}


static void init0_dict(void)
/* This sets up the basic data structures associated with the dictionary */
/* (It's called by init_dict, which also adds the basic verbs) */
{
  init_hash();
  hash[hashfunc("any")]=0;

  dict=rmalloc(sizeof(char*));
  dictstr=rmalloc(DICT_GRAN);
  strncpy(dictstr,"any", DICT_GRAN);
  dict[0]=dictstr;
  
  dictstrptr=4; /* Point just after 'any' */
  dictstrsize=DICT_GRAN;
  dp=1;
  syntbl=NULL;synptr=0;syntbl_size=0; /* Clear synonym table */
} 


/* ------------------------------------------------------------------- */
/* Higher level dictionary routines: Things that load initial vocab,   */
/* and massage strings into the correct form for the dictionary        */
/* ------------------------------------------------------------------- */

/* reinit_dict() is entering the built-in words. agt2agx (no_auxsyn) wants
   the words but not the synonym lists, since those should be created when
   the interpreter loads the game file and not before. */
static rbool entering_builtin;
#define skip_syn() (entering_builtin && no_auxsyn)

/* This splits dict[w] into space-separated pieces and adds them to
   the dictionary and to a growing synonym list, which it marks the end of. 
   It returns a pointer to the beginning of this list.
   If there are no spaces, it doesn't do anything and returns 0. */
static slist add_multi_word(word w)
{
  slist start_list;
  rbool end_found;
  char *curr;
  char *s,*t;

  for(s=dict[w];*s!=0 && *s!=' ';s++);
  if (*s!=' ') return 0;

  start_list=synptr;
  curr=t=rstrdup(dict[w]);
  s=t+(s-dict[w]);

  addsyn(w); /* First entry is the 'word' to condense to */
  while(1) {
    end_found=(*s==0);
    *s=0;
    addsyn(add0_dict(curr)); /* Add to comb list */
    if (end_found) break;
    curr=++s;
    while(*s!=0 && *s!=' ') s++;
  }
  addsyn(-1); /* Mark the end of the list */
  rfree(t);
  return start_list;
}


/* Check verb vp for multiwords and enter any found in the auxilary
   combination list */
static void verb_multiword(int vp) 
{
  int i;
  slist ptr;

  if (skip_syn()) return;
  for(i=auxsyn[vp];syntbl[i]!=0;i++) {
    ptr=add_multi_word(syntbl[i]);
    if (ptr!=0) {
      num_auxcomb+=1;
      auxcomb=rrealloc(auxcomb,num_auxcomb*sizeof(slist));
      auxcomb[num_auxcomb-1]=ptr;
    }
  }
}


static void enter_verbs(int vp, const char *s)
/* Read definition string s, starting to make entries at verb # vp */
/* WARNING: This doesn't do any sort of checking; it assumes the input
   string is correctly formed. */
{
  const char *p; /* Points along string. */
  words curr;  /* word currently being read. */
  int n; /* length of curr */
  rbool have_multiword;

  n=0;
  have_multiword=0;
  auxsyn[vp]=synptr;
  for(p=s;*p!=0;p++)
    if (*p==';' || *p==',' || *p=='.' || *p=='!' || isspace(*p)) {
      if (n>0) { /* word just ended: need to add it to dictionary etc */
	curr[n]=0;n=0;
	addsyn(add0_dict(curr)); /* Add to syn list or prep list, depending */
      }
      if (!isspace(*p))
	addsyn(-1); /* Mark the end of the list */
      if (*p==';' || *p=='.' || *p=='!') {
	if (*p==';') verbflag[vp]|=VERB_TAKEOBJ; 
	if (*p=='!') verbflag[vp]|=VERB_META;
	if (have_multiword) 
	  verb_multiword(vp);
	have_multiword=0;
	vp++;
	if (vp>=verb_count()) break;
	auxsyn[vp]=synptr;  /* The following words will be the syn list */
      }
      else if (*p==',')
	preplist[vp]=synptr; /* The following words will be the prep list */
    } 
    else if (*p=='&') {
      curr[n++]=' ';
      have_multiword=1;
    }
    else curr[n++]=*p;  
}


/* The number of verbs a definition string like verbdef[] holds: each ends
   in '.', ';' or '!' (enter_verbs) */
static int verb_entries(const char *s)
{
  int n=0;
  for(;*s!=0;s++)
    if (*s==';' || *s=='.' || *s=='!') n++;
  return n;
}

void init_dict(void)
{
  dict=NULL;verblist=NULL;syntbl=NULL;entering_builtin=0;
  auxsyn=NULL;preplist=NULL;verbflag=NULL;
  auxcomb=NULL;
  old_agt_verb=NULL;
  num_auxcomb=0;
}

static void set_verbflag(void)
{
  verbflag[VERB_THROW]|=VERB_MULTI;  /* throw */
  verbflag[VERB_PUT]|=VERB_MULTI;  /* put */
  verbflag[VERB_GET]|=VERB_MULTI;  /* get */
  verbflag[VERB_DROP]|=VERB_MULTI;  /* drop */
  verbflag[VERB_WEAR]|=VERB_MULTI;  /* wear */
  verbflag[VERB_REMOVE]|=VERB_MULTI;  /* remove */
}


/* The words for the game's own verbs: DUMMY_VERBn, or what the language
   has in their place, and SUBROUTINEn */
static void enter_dummy_verbs(void)
{
  char buff[16]; /* Needs to be big enough to hold dummy_verbNNN\0
		    or subroutineNNN\0 */
  int i;

  for(i=0;i<num_dummy;i++)
    {
      if (lang->num_extra_verbs>0 && i>=AGT_DUMMY_VERBS)
	snprintf(buff,sizeof(buff),"%s",lang->extra_verb[i-AGT_DUMMY_VERBS]);
      else snprintf(buff,sizeof(buff),"dummy_verb%d",i+1);
      auxsyn[i+BASE_VERB]=synptr;
      addsyn(add0_dict(buff));
      addsyn(-1);
    }
  for(i=0;i<num_sub;i++)
    {
      snprintf(buff,sizeof(buff),"subroutine%d",i+1);
      auxsyn[i+BASE_VERB+num_dummy]=synptr;
      addsyn( sub_name[i]=add0_dict(buff) ); 
      addsyn(-1);
    }
}

/* Set up old_agt_verb[] from the language's list */
static void init_old_verbs(void)
{
  const char *const *old_str=lang->old_verb_str;
  int i;

  for(i=0;old_str[i]!=NULL;i++);
  rfree(old_agt_verb);
  old_agt_verb=rmalloc(sizeof(word)*(i+1)); 
  for(i=0;old_str[i]!=NULL;i++) {
    old_agt_verb[i]=search_dict(old_str[i]);
    assert(old_agt_verb[i]!=-1);
  }
  old_agt_verb[i]=-1; /* Mark end of list */
}

/* Set up auxsyn[], preplist[] and verbflag[] and load the initial
   vocabulary into the dictionary: a new one, or with have_dict the one
   just read from an AGX file.  AGX files and saved games hold dictionary
   indices, so the words must keep going in in this order. */
void reinit_dict(rbool have_dict)
{ 
  int i;

  entering_builtin=1;

  auxsyn=rmalloc(sizeof(slist)*verb_count());
  auxcomb=NULL; num_auxcomb=0;
  preplist=rmalloc(sizeof(slist)*verb_count());
  memset(preplist, 0, sizeof(slist)*verb_count());
  verbflag=rmalloc(sizeof(uchar)*verb_count());

  if (have_dict) 
    rebuild_hash();
  else 
    init0_dict();

  for(i=0;i<verb_count();i++)
    verbflag[i]=0;

  auxsyn[0]=synptr;
  addsyn(-1);
  
  /* Every language names the same verbs in the same order, the order of
     verb_id (agility.h) */
  assert(verb_entries(lang->verbdef)==VERB_DIR_ADDR
	 && VERB_DIR_ADDR==BASE_VERB-1);
  enter_verbs(1,lang->verbdef);
  set_verbflag(); /* Do additional verbflag initialization */
  enter_dummy_verbs();
  entering_builtin=0;
  verblist=NULL;

  init_old_verbs();
}


void free_dict(void)
{
  rfree(dict);rfree(dictstr);rfree(verblist);rfree(syntbl);
  rfree(auxsyn);rfree(preplist);rfree(verbflag);
  rfree(auxcomb);num_auxcomb=0;  /* reinit_dict allocates these too */
  rfree(old_agt_verb);
}

word add_dict(const char *str)
{
  int i, j;
  char s[50];
  
  strncpy(s,str,48);
  s[48]=0;
  for(i=0;s[i]!=0 && rspace(s[i]);i++); 
  if (s[i]==0) return 0; /* If it's all whitespace, ignore. */
 /* i now points at first non-whitespace character */
 /* Eliminate leading whitespace and lowercase the string. */
  for(j=0;s[j+i]!=0;j++) s[j]=tolower(s[j+i]);
  s[j]=0; 
 /* Now eliminate trailing whitespace (j points to end of string) */
  for(j--;rspace(s[j]) && j>0; j--);
  s[j+1]=0;
 /* Okay, now make sure it isn't 'none' */
  if (strcmp(s,"none")==0) return 0;
 /* Finally, add it to the dictionary if it isn't already there */
  return add0_dict(s);
}

/* Adds w to dynamically grown synonym list */
void addsyn(word w)
{
  if (skip_syn()) return;
  if (w==0) return;
  if (w==-1) w=0;
  if (synptr>=syntbl_size) {
    syntbl_size+=SYN_GRAIN;
    if (syntbl_size>0x7FFF) 
      fatal("Too many synonyms.");
    syntbl=rrealloc(syntbl,((long)syntbl_size)*sizeof(word)); }
  syntbl[synptr++]=w;
}


/* Returns the given dictionary word with some checking for -1 */
const char *gdict(word w)
{
  assert(w>=-1 && w<dp);
  if (w==-1) return "___"; /* NONE */
  return dict[w];
}
