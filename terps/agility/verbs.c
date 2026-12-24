/*  verbs.c-- verb synonyms, and the order of the commands by verb */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                       */
/* This is part of the source for both AGiliTy: the (Mostly) Universal */
/*       AGT Interpreter and for the Magx adventure game compiler.    */

#include "agility.h"


/* This is also called by agtout */
void build_verblist(void)
{
  int i;

  verblist=rmalloc(sizeof(words)*verb_count());
  for(i=0;i<verb_count();i++) {
    strncpy(verblist[i],dict[syntbl[auxsyn[i]]],sizeof(words));
    verblist[i][sizeof(words)-1]=0;
  }
}

/* Whether w is in the synonym list starting at list */
static rbool in_synlist(slist list, word w)
{
  for(;syntbl[list]!=0;list++)
    if (syntbl[list]==w) return 1;
  return 0;
}

/* Search auxsyn for verb: that is, check built in synonyms */
int verb_builtin(word w)
{
  int i;

  for(i=1;i<verb_count();i++)
    if (in_synlist(auxsyn[i],w)) return i;

 /* Failed to find a match */
  return 0;
}

/* Check the game's own synonyms */
int verb_authorsyn(word w)
{
  int i;

  /* Scan in reverse so later synonyms will override earlier ones */
  if (aver<AGX00) {
    for(i=verb_count()-1;i>=BASE_VERB+num_dummy;i--)
      if (in_synlist(synlist[i],w)) return i;
    /* In AGT the dummy verbs are laid out in memory in a non-obvious
       order:
         DUMMY_VERB1
         DUMMY_VERB26
         DUMMY_VERB2
         DUMMY_VERB27
         ...
       For a few games this is relevant (e.g. SIGNAL in Shades of Gray),
       as the same synonym occurs in multiple dummy verbs, so we scan
       the dummy verb synonyms here in the same order as original AGT. */
    for(i=num_dummy-1;i>=0;i--) {
      int vp=BASE_VERB+(((i%2)==0) ? i/2 : (i+num_dummy-1)/2);
      if (in_synlist(synlist[vp],w)) return vp;
    }
    i=BASE_VERB-1;
  } else
    i=verb_count()-1;
  for(;i>0;i--)
    if (in_synlist(synlist[i],w)) return i;
  return 0;
}


int verb_code(word w)
/* Given a word w, searches auxsyn and returns the verb id */
{
  int canon, tmp;

  /* Expand author-defined synonyms */
  tmp=verb_authorsyn(w);
  if (tmp!=0) return tmp;

  /* Expand built-in synonyms */
  canon=verb_builtin(w);
  if (canon!=0) {
    /* Allow built-in verbs to be overridden */
    tmp=verb_authorsyn(syntbl[auxsyn[canon]]);
    if (tmp!=0) return tmp;  
  }
  
  return canon; /* No new synonyms; return canonical match if it exists */
}


/* This is a faster version of the above  for use in the special case of 
   command headers where the verb word is much more restricted; it should
   be the first auxsyn entry and it should never by a synlist entry. */
static int cmdverb_code(word w)
{
  int i;

  for(i=0;i<verb_count();i++)
    if (syntbl[auxsyn[i]]==w) return i;
  /* Hmm... that failed. Search the rest of the auxsyns in case the
     order of auxsyns has changed or something */
  agtwarn("Header verb not in canonical form.",1);
  i=verb_builtin(w);
  if (i!=0) return i;
  agtwarn("Header verb not in internal list.",1);
  return verb_code(w);
}


/* ------------------------------------------------------------------- */
/*  Routines to sort the command array and construct verbptr           */ 
/* ------------------------------------------------------------------- */


/* What a command sorts by */
typedef struct {
  word verb;
  int index;  /* Its place in command[]; keeps the sort stable */
} cmd_key;

static int cmp_cmd(const void *cmd1, const void *cmd2)
{
  const cmd_key *c1=cmd1, *c2=cmd2;

  if (c1->verb!=c2->verb) return (c1->verb<c2->verb) ? -1 : +1;
  return (c1->index>c2->index)-(c1->index<c2->index);
}

/* The verb to sort command[i] by.  key[] holds those of the commands
   before it. */
static word sort_verb(int i, const cmd_key *key)
{
  int j;

  if (command[i].actor>CMD_ACTOR_PLAYER)  /* i.e. there _is_ an actor */
    return syntbl[auxsyn[DIR_ADDR_CODE]];
  if (command[i].actor>=0) return command[i].verbcmd;

  /* The object of a redirection stays with the command that owns it */
  for(j=i;j>0 && command[j].actor<0;j--);
  if (command[j].actor>0) return key[j].verb;
  agtwarn("First command header is REDIRECT object!",0);
  return (i==0) ? command[0].verbcmd : 0;
}

/* Sort the commands by verb.  Which of a verb's commands fires depends on
   their order, so that must not change, and "redirection headers" must
   stay right after the command they belong to. */
static void sort_by_verb(void)
{
  int i;
  cmd_key *key;
  cmd_rec *sorted;

  key=rmalloc(last_cmd*sizeof(cmd_key));
  for(i=0;i<last_cmd;i++) {
    key[i].verb=sort_verb(i,key);
    key[i].index=i;
  }
  qsort(key,last_cmd,sizeof(cmd_key),cmp_cmd);

  sorted=rmalloc(last_cmd*sizeof(cmd_rec));
  for(i=0;i<last_cmd;i++) {
    sorted[i]=command[key[i].index];
    if (sorted[i].actor<0) {  /* A redirection has no tokens of its own */
      rfree(sorted[i].data);
      sorted[i].cmdsize=0;
    }
  }
  memcpy(command,sorted,last_cmd*sizeof(cmd_rec));
  rfree(sorted);
  rfree(key);
}


/* Set verbptr[] and verbend[] to the range of commands each verb is
   scanned over, and VERB_MULTI for the verbs with a command for ALL */
static void find_verb_ranges(void)
{
  int i;
  word curr_vb;
  word all_word;

  for(i=0;i<verb_count();i++) {
    verbptr[i]=last_cmd; 
    verbend[i]=0;
  }

  all_word=search_dict("all");
  if (all_word==0) all_word=-1; /* This means none of the metacommands
				   used ALL, so prevent ANY matches */

  for(i=0;i<last_cmd;i++) {
    if (command[i].actor<0) continue; /* Redirection */
    if (command[i].nouncmd==all_word)  
      /* Detect multinoun accepting verbs by ALL */
      verbflag[cmdverb_code(command[i].verbcmd)]|=VERB_MULTI;
    if (command[i].actor>CMD_ACTOR_PLAYER) 
      curr_vb=DIR_ADDR_CODE;
    else 
      curr_vb=cmdverb_code(command[i].verbcmd);
    if (i<verbptr[curr_vb]) verbptr[curr_vb]=i;
    if (i>verbend[curr_vb]) verbend[curr_vb]=i;
  }

  for(i=0;i<verb_count();i++)
    if (verbptr[i]==last_cmd)  /* No occurences of this verb */
      verbend[i]=last_cmd;
    else verbend[i]++; /* Point *after* last occurance */
}

/* A synonym list ending in GLOBAL_SCOPE sets VERB_GLOBAL and loses that
   word */
static void strip_global_scope(void)
{
  int i, j;
  word global_word;

  global_word=search_dict("global_scope");
  if (global_word==0) global_word=-1;  /* Not used: prevent ANY matches */

  for(i=0;i<verb_count();i++) {
    j=synlist[i];
    if (syntbl[j]==0) continue;
    while(syntbl[j]!=0) j++;
    j--;
    if (syntbl[j]==global_word) { /* Ends with global_scope */
      verbflag[i]|=VERB_GLOBAL;
      syntbl[j]=0;
    }
  }
}


void sort_cmd(void)
{
  int i;

  verbptr=rmalloc(sizeof(short)*verb_count());
  verbend=rmalloc(sizeof(short)*verb_count());

  if (mars_fix) {  /* Don't bother if mars scanning is active */
    for(i=0;i<verb_count();i++) {
      verbptr[i]=0;         /* That is, scan the whole space for all verbs */
      verbend[i]=last_cmd;}
    return;
  }

  /* Classic AGT (1.0 through 1.83) leaves the commands in file order:
     each verb is scanned from its first to its last command, and ANY
     commands in that range run there too (AGT 1.7 PERFORM_Special_CMDS;
     confirmed against the 1.35 RUN.EXE with a test game). Pyramids of
     Mars depends on it: "pull lever" opens the TARDIS doors, then an ANY
     command between the lever commands opens the passage and ends the
     turn before the next lever command can close them again. */
  if (!agt_pre_15())
    sort_by_verb();

  if (no_auxsyn) return; /* Used by agt2agx */

  find_verb_ranges();
  strip_global_scope();
}

static word comb_matches_cmd(int combptr, int verb, int n)
/* The synonym at combptr if it is exactly VERB NOUN, else 0.  (parser.c
   has check_comb, which matches the player's input instead.) */
{
  word w;

  if (combptr==0) return 0;
  w=syntbl[combptr];
  if (syntbl[combptr+1]!=verb) return 0;
  if (syntbl[combptr+2]!=n) return 0;
  if (syntbl[combptr+3]==0) return w;
  return 0;
}

/* True for a built-in multi-word synonym that starts with GET (GET IN,
   GET OUT and so on) in a game for a DOS runtime.  Those runtimes keep GET
   as the verb: AGT 1.7's parse.pa4 folds only GO IN/GO INTO into ENTER, and
   RUNB 1.35 and MRUN 1.56 do the same, so the game's own GET commands run
   (Witchfinder's GET OUT ANY at the pool, Shape Shifter's GET CAR IN CAR).
   AGiliTy's GET IN/GET OUT synonyms of ENTER/EXIT are for AGX games only. */
rbool classic_get_comb(int combptr)
{
  return aver<AGX00 && combptr!=0 && syntbl[combptr+1]==search_dict("get");
}

/* For metacommands that apply to built-in two-word synonyms (e.g. GET OUT),
change the command to apply to the canonical form. */
void cmds_syns_canon(void)
{
  int i, j, vb;
  word w;

  for(i=0;i<last_cmd;i++) {
    /* VERB NOUN only */
    if(command[i].verbcmd>0 && command[i].nouncmd>0 &&
      command[i].prep==0 && command[i].objcmd==0) {
      for(j=0;j<num_auxcomb;j++) {
        if (classic_get_comb(auxcomb[j])) continue;
        w=comb_matches_cmd(auxcomb[j],command[i].verbcmd,command[i].nouncmd);
        if (w>0) {
          vb = verb_builtin(w);
          if(vb>0) {
            command[i].verbcmd=syntbl[auxsyn[vb]];
            command[i].nouncmd=0;
          }
        }
      }
    }
  }
}
