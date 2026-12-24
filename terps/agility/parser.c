/*  parser.c-- the parser and the menu manager.           */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                        */
/* This is part of the source for AGiliTy: the (Mostly)   */
/*    Universal AGT Interpreter                           */

/* 

   This is probably the ugliest and least readable of all of the
   source files.  The parser isn't really that complex in principle,
   but it has to deal with a lot of of special cases and also be
   downward-compatible with the original parsers (which sometimes did
   strange things) which adds a lot of additional code.  The noun parsing
   code is particularly convoluted.
   
   Also, there are a fair number of global variables in this module
   that are really local variables at heart but ended up global
   because they were needed in too many different places and I didn't
   want to complicate things even more by having to explicitly pass
   them all up and down through the parsing routines. (One of those
   times it would be convenient to have the ability to nest procedures
   and functions like Pascal.)

*/


#include <assert.h>
#include <ctype.h>
#include <stdio.h>

#include "agility.h"
#include "interp.h"
#include "exec.h"
#include "language.h"


/* These store the previous turn's values for use in disambiguation and
   implementing OOPS */
/* parse_ip saves the ip after parsing, ip_back saves it before. */
static word input_back[MAXINPUT];
static words in_text_back[MAXINPUT];
static int ip_back, parse_ip;

/* The command as parsed so far. These outlive parse() because when the
   player is asked which of several things was meant, the answer comes in
   as the next line, and parse() picks the command up from here. */
static int vnum;  /* Verb number from synonym scan */

/* Pointers to negative-terminated arrays of possible nouns */
static parse_rec *lactor=NULL, *lobj=NULL, *lnoun=NULL;

/* Which part of the command is being disambiguated (ambig_type,
   ambig_set), and in ambig_flag which part the last input left
   ambiguous, so that the player may be entering disambiguation info */
enum { AMBIG_FAILED=-1,  /* ambig_flag only: every choice was eliminated */
       AMBIG_NONE=0, AMBIG_ACTOR=1, AMBIG_NOUN=2, AMBIG_OBJECT=3 };

static int ambig_flag=AMBIG_NONE;

/* Where in the list disambig() got stuck, or one of these */
enum { STUCK_NOWHERE=-1,      /* Everything went OK */
       STUCK_NONE_LEFT=-2 };  /* All the choices were eliminated */
static int disambig_ofs;

static int max_disambig_score;  /* Of the nouns disambig_a_noun() is at */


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


/* Empty ALL error messages, for those verbs that have their own */
/* The message for each verb VERB_OPEN..VERB_DRINK when ALL is empty */
static const int all_err_msg[]={
  SM_OPEN_ALL_NONE, SM_CLOSE_ALL_NONE, SM_LOCK_ALL_NONE, SM_UNLOCK_ALL_NONE,
  SM_NOUN_UNCLEAR, SM_NOUN_UNCLEAR,  /* look, examine */
  SM_NOUN_UNCLEAR, SM_NOUN_UNCLEAR,  /* change_locations, read */
  SM_EAT_ALL_NONE, SM_DRINK_ALL_NONE};


/*-------------------------------------------------------------------*/
/* Tokeniser: Split input into words and look them up in dictionary  */
/*-------------------------------------------------------------------*/

static rbool noise_word(word w)
{
  if (w==ext_code[wthe] || w==ext_code[wa] || w==ext_code[wan]) return 1;
  if (w==ext_code[wmy]) return 1;
  if (agt_is_18x() && w==ext_code[wis]) return 1;
  return 0;
}


static rbool check_dot(char *prevtext, int prevcnt, char *lookahead)
     /* This routine is devoted to trying to figure out whether
	  we should treat '.' as punctuation or as a letter. */
     /* It returns true if '.' should be treated as punctuation. */
     /* prevtext=the current word, as far as it has been parsed.
	  prevcnt=the number of letters in prevtext 
	  [which is *not* 0 terminated] */
     /* lookahead=the rest of the current input line *after* the period. */
{
  int i, endword, restcnt;

  if (!PURE_DOT) return 1;  /* No words with periods in them, so it must
			       be punctuation. */
  /*  We just start scanning the dictionary to see if any of them
      are possible matches, looking ahead as neccessary. */

  /* Find the next unambiguous word end. This ignores possible
     word ends caused by periods. */
  for(endword=0;lookahead[endword]!=0;endword++)
    if (isspace(lookahead[endword]) ||
	lookahead[endword]==',' || lookahead[endword]==';')
      break;

  for(i=0;i<dp;i++) {
    if (i==ext_code[wp]) continue; /* Ignore matches with the word ".". */

    /* If it doesn't contain a '.' at the right location, there is no 
       point in continuing. */
    restcnt=strlen(dict[i]);
    if (restcnt<=prevcnt || dict[i][prevcnt]!='.') continue;

    /* Now make sure the previous characters are correct */
    if (strncasecmp(prevtext,dict[i],prevcnt)!=0) continue;
    
    /* Finally, compare the trailing text. This is complicated by
     the fact that the trailing text could itself contain ambiguous '.'s */
    restcnt-=prevcnt+1; /* Number of characters in dict entry after '.' */
    if (restcnt>endword) continue; /* Dictionary entry is longer than
				       following text */
    
    /* Check to see if the dictionary entry can be found in the lookahead 
       buffer */
    if (strncasecmp(lookahead,dict[i]+prevcnt+1,restcnt)!=0) continue;

    if (restcnt==endword) return 0; /* We have a match */
    /* At this point, we know that restcnt<endword and the dictionary
       entry matches as far as restcnt. */
    /* endword ignores '.', though, so it could be we have a match
       but are missing it because it is period-terminated. Check this. */
    if (lookahead[restcnt]=='.')  return 0; 

    /* Otherwise, no match... try again with the next word... */
  }
  return 1; /* No matches: treat it as punctuation. */
}


void tokenise(char *buff)
/* Convert input string into vocabulary codes */
/* 0 here denotes an unrecognized word and -1 marks the end. */
{
  int ipc,j, k;
  rbool punctuation;

  j=0;ipc=0;
  /* k=0; k is the character pointer */
  for(k=0;;k++) {
    /* If PURE_DOT is set, then there are periods in some of the dictionary
       words, so '.' could be a letter or punctuation-- we have to examine
       context to figure out which. */
    if (buff[k]=='.' && PURE_DOT) 
      punctuation=check_dot(in_text[ipc],j,buff+k+1);
    else 
      punctuation=(buff[k]==',' || buff[k]==';' || buff[k]=='.');
    if (buff[k]!=0 && !isspace(buff[k]) && !punctuation) {
	if (j<WORD_LENG-1) 
	  in_text[ipc][j++]=buff[k];
    } else if (j>0)  /* End of word: add it to input */
      {
	in_text[ipc][j]=0;
	input[ipc]=search_dict(in_text[ipc]);
	if (input[ipc]==-1) input[ipc]=0;
	else if (input[ipc]==0) input[ipc]=ext_code[w_any]; /* _Real_ 'ANY' */
        if (!noise_word(input[ipc])) ipc+=1; 
	     /* i.e. if not one of the four ignored words, advance */
	j=0;
      } /* If j=0 and not punct, then no new word; just skip the whitespace */
    if (punctuation) {
      in_text[ipc][0]=buff[k];in_text[ipc][1]=0;
      input[ipc]=search_dict(in_text[ipc]);
      if (input[ipc]==-1) input[ipc]=0;
      j=0;ipc++;    
    }
    if (ipc>=MAXINPUT-1) {
      writeln("Too many words in input; ignoring rest of line.");
      break;
    }
    if (buff[k]==0) break;
  } 
  input[ipc]=-1;
  in_text[ipc][0]=0;
}


/*-------------------------------------------------------------------*/
/* DEBUGGING OUTPUT FUNCTIONS & MISC UTILITIES                        */
/*-------------------------------------------------------------------*/

/* This routine frees the space used by the parsing data structures */
static void freeall(void)
{
  rfree(lnoun);rfree(lobj);
  lnoun=lobj=NULL;
}


/* Print out parse error message and abort the parse.  Returns 0, for the
   parse steps to return. */
static rbool parseerr(int msgid,char *s,int n)
{
  if (n>=0)
    gen_sysmsg(msgid,s,MSG_PARSE,in_text[n]);
  else
    gen_sysmsg(msgid,s,MSG_PARSE,"");
  freeall();
  ep=n;
  ip=-1;
  return 0;
}


/* Print out noun list; used for debugging the parser */
static void print_nlist(parse_rec *n)
{
  char *s;
  int c;
  char buff[100];

  if (!n)
      return;
  if (n->info==D_END)
    writestr("----");
  if (n->info==D_ALL) {
    writestr("ALL ");n++;}
  for(c=0;n->info!=D_END && c<20;n++,c++)
    if (n->info==D_AND) writestr(" AND ");
    else if (n->info==D_NUM) {  /* Number entered */
      snprintf(buff,sizeof(buff),"#%ld(%d); ",n->num,n->obj);
      writestr(buff);
    } else if (n->obj<0) {
      writestr(dict[-(n->obj)]);
      snprintf(buff,sizeof(buff),"(%d); ",n->obj);
      writestr(buff);
    } else {
      s=objname(n->obj);writestr(s);rfree(s);
      snprintf(buff,sizeof(buff),"(%d) ['%s %s']; ",n->obj,dict[n->adj],dict[n->noun]);
      writestr(buff);      
    }
  if (n->info!=D_END) writestr("///");
  writeln("");
}

/* Output the parser's analysis of the current input line; used
   for debugging */
static void parse_out(parse_rec *actrec,int v,parse_rec *nounrec,int prp,
	      parse_rec *objrec) 
{
  writeln("ANALYSIS:");
  writestr("Actor: ");print_nlist(actrec);
  writestr("Verb:");writeln(dict[ syntbl[auxsyn[v]] ]);
  writestr("DObj: ");print_nlist(nounrec);
  writestr("Prep: ");
  if (prp!=0) writeln(dict[prp]); else writeln("---");
  writestr("IObj: ");print_nlist(objrec); 
}


static void save_input(void)
{
  int i;

  for(i=0;input[i]!=-1 && i<MAXINPUT;i++) {
    input_back[i]=input[i];
    strncpy(in_text_back[i],in_text[i],sizeof(words));
    }
  input_back[i]=-1;
  ip_back=ip;
}

static void restore_input(void)
{
  int i;

  for(i=0;input_back[i]!=-1 && i<MAXINPUT;i++) {
    input[i]=input_back[i];
    strncpy(in_text[i],in_text_back[i],sizeof(words));
    }
  input[i]=-1;
  ip=ip_back;
}


/*-------------------------------------------------------------------*/
/* Misc. Parsing Routines (includes parsing of verbs and preps)      */
/*-------------------------------------------------------------------*/

static rbool w_and(word w)
{
  return w==ext_code[wand] || w==ext_code[wc];
}

static rbool w_but(word w)
{
  return w==ext_code[wbut] || w==ext_code[wexcept];
}

/* Does w end a noun phrase or a command? */
static rbool w_isterm(word w)
{
  return w==ext_code[wp] || w==ext_code[wthen] || w==ext_code[wsc]
    || w_and(w) || w==-1;
}


static word check_comb(int combptr)
{
  int k;
  word w;

  if (combptr==0) return 0;
  w=syntbl[combptr];
  for(combptr+=1, k=ip;syntbl[combptr]!=0;combptr++,k++)
    if (syntbl[combptr]!=input[k]) break;
  if (syntbl[combptr]==0) {
    ip=k-1;
    return w;
  }
  return 0;
}


static int comb_verb(void)
/* This eliminates two-word verbs */
{
  int i;
  word w;

  for(i=0;i<num_comb;i++) {
    w=check_comb(comblist[i]);
    if (w!=0) return w;
  }
   
  if (input[ip]==ext_code[wgo] && verb_authorsyn(ext_code[wgo])==0) { 
    /* GO <dir> --> <dir> */
    w=input[ip+1];
    if (w!=0) i=verb_builtin(w);
    else i=0;
    if (i!=0) {
      ip++;
      return w;
    }
  }

  for(i=0;i<num_auxcomb;i++) {
    if (classic_get_comb(auxcomb[i])) continue;
    w=check_comb(auxcomb[i]);
    if (w!=0) return w;    
  }
   
  return input[ip];
}


/* This return true if the word in question is in the list
   of original AGT verbs, but is not the canonical verb.  
   This is needed because verbs on this list
   are not overridden by dummy_verbs in pre-Magx games. */
static rbool orig_agt_verb(word w)
{
  int i;
  if (aver<=AGT10 && w==ext_code[wg]) return 0; /* AGT 1.0 didn't have AGAIN */
  /* SOGGY overrides SCREAM with a dummy_verb, earlier versions too? */
  if (aver<=AGTCOS && w==ext_code[wscream]) return 0;
  for(i=0;old_agt_verb[i]!=-1 && old_agt_verb[i]!=w;i++);
  return(old_agt_verb[i]==w);
}

/* A few comments on id_verb: 
   The sequence is as follows:
     i) Convert built-in synonyms to the base form (TAKE-->GET, for example)
        _unless_ there is an author-defined synonym. (The original AGT
	didn't have this 'unless'.)
     ii) Check room-synonyms
     iii) ID the verb based first on game-specific synonyms and then
        falling back to the built-in ones.
	(AGT gave the built-in ones higher priority than the game-specific
	ones, but this causes problems and is generally a bad idea.)
 */

/* Whether w is one of this room's verb synonyms (its replacing_word list) */
static rbool is_room_synonym(word w)
{
  int j;

  for(j=room[loc].replacing_word;syntbl[j]!=0;j++)
    if (w==syntbl[j]) return 1;
  return 0;
}

static int id_verb(void)
/* Identify verb at ip=i ; return verb id if found, 0 otherwise */
{
  word w;
  int canon_word, tmp;

  w=comb_verb();  /* Combine 2-word verbs */
  if (w==0) return 0;

  /* Room-specific synonyms see the word as typed first: in a room whose
     synonyms are "read=talk, call", TALK SIGN reads the sign in AGT 1.35's
     RUN.EXE, while canonizing first would turn TALK into TELL and miss. */
  if (is_room_synonym(w))
    w=room[loc].replace_word;
  else {
    /* Pre-Canonization of w: see if w has any built-in synonyms */
    canon_word=verb_builtin(w);
    if (canon_word!=0) {
      if (!agt_is_magx() && orig_agt_verb(w))
	/* In orig AGT, author-defined verbs don't override builtin syns */
	tmp=0;
      else
	tmp=verb_authorsyn(w);  /* Author-defined verbs override built-in ones */
      if (tmp==0 || tmp==canon_word)
	w=syntbl[auxsyn[canon_word]];
    }

    /* Now check room-specific synonyms (being the most localized,
       they have the highest priority) */
    if (is_room_synonym(w))
      w=room[loc].replace_word;
  }

/* Next check to see if we already have the canonical form of the verb. */
 /* and go through the built-in list of synonyms */
  canon_word=verb_code(w);
  if (!PURE_DUMMY && canon_word==VERB_AFTER) canon_word=0;
  return canon_word;
}


/* Whether the words at ip are c1 c2; if so ip moves past them */
static rbool match_two_words(wtype c1, wtype c2)
{
  if (ext_code[c1]==input[ip] && ext_code[c2]==input[ip+1]) {
    ip+=2;
    return 1;
  }
  return 0;
}

/* Eventually should add support for the handful of two word preps */
/* (eg IN TO, OUT OF,...); otherwise, this is pretty trivial. */
static int parse_prep(void)
{
  wtype i;
  int j,k;
  
  for(j=0;j<num_prep;j++) { /* Scan user-defined prepositions */
    /* This table is formatted like the multi-verb table:
         end-prep prep-word1 prepword2 etc. */
    for(k=0;syntbl[userprep[j]+k+1]!=0;k++)
      if (syntbl[userprep[j]+k+1]!=input[ip+k]) break;
    if (syntbl[userprep[j]+k+1]==0) {
      ip+=k;
      return syntbl[userprep[j]];
    }
  }
  if (match_two_words(win,wto)) return ext_code[winto];
  if (match_two_words(wout,wof)) return ext_code[wfrom];
  for(i=win;i<=wabout;i++)
    if (ext_code[i]==input[ip]) return input[ip++];
  return 0;
}


/* What noun_syn() found the word to be */
enum { SYN_NONE=0, SYN_ADJ=1,
       SYN_SYNONYM=2,  /* only if PURE_SYN is false */
       SYN_NOUN=3 };

static int noun_syn(word w,int obj)
/* Is the word w  a synonym for the object obj? */
/* obj is encoded as ususal. */
{
  int i;
  word name, adj;
  rbool has_syns;
  slist syns;

  if (w<=0) return SYN_NONE;

  if (obj>=first_noun && obj<=maxnoun) {
    obj=obj-first_noun;
    name=noun[obj].name; adj=noun[obj].adj;
    has_syns=noun[obj].has_syns; syns=noun[obj].syns;
  } else if (obj>=first_creat && obj<=maxcreat) {
    obj=obj-first_creat;
    name=creature[obj].name; adj=creature[obj].adj;
    has_syns=creature[obj].has_syns; syns=creature[obj].syns;
  } else 
    return SYN_NONE; /* If the object doesn't exist, can't have synonyms */

  if (w==name) return SYN_NOUN;
  if (has_syns) 
    for(i=syns;syntbl[i]!=0;i++)
      if (w==syntbl[i]) return (PURE_SYN ? SYN_NOUN : SYN_SYNONYM);
  if (w==adj) return SYN_ADJ;
  return SYN_NONE;
}


/*-------------------------------------------------------------------*/
/*   Noun-list manipulation functions.                               */
/*-------------------------------------------------------------------*/

/* Make rec the record that ends a list */
static void end_rec(parse_rec *rec)
{
  tmpobj(rec);
  rec->info=D_END;
  rec->score=0;
}

/* The number of records in list, not counting the D_END one */
static int list_len(const parse_rec *list)
{
  int n;

  for(n=0;list[n].info!=D_END;n++);
  return n;
}

static parse_rec *new_list(void)
{
  parse_rec *list;

  list=rmalloc(sizeof(parse_rec));
  end_rec(&list[0]);
  return list;
}

static parse_rec *add_w_rec(parse_rec *pold,int obj0,long num0,int info0,
			    word adj0, word noun0)
{
  parse_rec *pnew;
  int n;

  n=list_len(pold);
  pnew=rrealloc(pold,(n+2)*sizeof(parse_rec));
  pnew[n].obj=obj0;
  pnew[n].num=num0;
  pnew[n].info=info0;
  pnew[n].adj=adj0;
  pnew[n].noun=noun0;
  pnew[n].score=0;
  end_rec(&pnew[n+1]);
  return pnew;
}

static parse_rec *add_rec(parse_rec *old,int obj0,long num0,int info0)
{
  word w;

  if (obj0<0) w=-obj0;  /* The NOUN field of literal words will just be
			   that word */
  else w=0;
  return add_w_rec(old,obj0,num0,info0,0,w);
}


static parse_rec *kill_rec(parse_rec *old,int index)
/* Remove record old[index] */
{
  int n;

  n=list_len(old);  /* old[n] is the D_END record, which moves down too */
  memmove(old+index,old+index+1,(n-index)*sizeof(parse_rec));
  return rrealloc(old,n*sizeof(parse_rec)); /* Shrink it by one */
}

static parse_rec *concat_list(parse_rec *dest,parse_rec *src)
{ 
  int i,j;

  i=list_len(dest);  /* Put i at end of first list */
  j=list_len(src);   /* j marks end of the second list */
  dest=rrealloc(dest,sizeof(parse_rec)*(i+j+1));
  memcpy(dest+i,src,(j+1)*sizeof(parse_rec));
  return dest;
}

static parse_rec *purge_list(parse_rec *list)
/* It should be possible to make this more efficiant */
{
  int i;
  
  for(i=0;list[i].info!=D_END;) 
    if ( (list[i].info & D_MARK) != 0) 
      list=kill_rec(list,i);
    else i++;      /* (Note: we only increment i if we _don't_ kill) */
  return list;
}

static void clean_list(parse_rec *list)
{
  for(;list->info!=D_END;list++)
    list->info&=~D_MARK; /* Clear mark */
}


static parse_rec *copy_list(parse_rec *list)
{
  parse_rec *cpy;
  int i;

  i=list_len(list);
  cpy=rmalloc(sizeof(parse_rec)*(i+1));
  memcpy(cpy,list,(i+1)*sizeof(parse_rec));
  return cpy;
}


/* Among other things, this is used to add disambiguation information */
static int scan_rec(int item,int num,parse_rec *list)
{
  int i;

  for(i=0;list[i].info!=D_END && list[i].info!=D_AND;i++)
    if (list[i].obj==item && list[i].num==num) 
      return i;      
  return -1;
}

static rbool scan_andrec(int item,parse_rec *list)
{
  for(;list->info!=D_END;list++)
    if (list->obj==item && list->info!=D_AND
	&& list->info!=D_ALL) return 1;
  return 0;
}

static rbool multinoun(parse_rec *list)  
/* Determines if LIST refers to a multiple object */
{
  if (list->info==D_ALL) return 1;
  for(;list->info!=D_END;list++) 
    if (list->info==D_AND) return 1;
  return 0;
}

/* This updates the adj and noun fields of a record and also
   updates the disambiguation priority */
/* We are already either D_ADJ or D_SYN; this just handles
   possible promotion */
static void add_words_to_rec(parse_rec *nrec, word w, int tmp)
{
  word w2;

  if (tmp==SYN_SYNONYM || tmp==SYN_NOUN) {
    w2=nrec->noun;
    nrec->noun=w;
    w=w2;
  }
  if (nrec->adj==0)
    nrec->adj=w;
  if (tmp==SYN_SYNONYM) nrec->info=D_SYN;
  else if (tmp==SYN_NOUN) nrec->info=D_NOUN;
}

/* This updates nrec with the information in newobj; this routine
   is called while adding disambiguation information; newobj is from
   what the player just typed in to clarify the ambiguity */
static void update_rec_words(parse_rec *nrec, parse_rec *newobj)
{
  int tmp;

  if (nrec->adj==0) nrec->adj=newobj->adj;
  if (newobj->info==D_ADJ) tmp=SYN_ADJ;
  else if (newobj->info==D_SYN) tmp=SYN_SYNONYM;
  else if (newobj->info==D_NOUN) tmp=SYN_NOUN;
  else return;
  add_words_to_rec(nrec,newobj->noun,tmp);
}


static rbool ident_objrec(parse_rec *p1, parse_rec *p2)
{
  if (p1->obj==p2->obj) return 1;
  if (p1->obj<=0 || p2->obj<=0) return 0;
  if (!tnoun(p1->obj) && !tcreat(p1->obj)) return 0;
  if (!tnoun(p2->obj) && !tcreat(p2->obj)) return 0;
  return (it_name(p1->obj)==it_name(p2->obj) 
	  && it_adj(p1->obj)==it_adj(p2->obj));
}

/*-------------------------------------------------------------------*/
/*  Disambiguation and ALL expansion routines                        */
/*-------------------------------------------------------------------*/

/* Eliminate non-creatures and non-present creatures from list. */
/* Very similar to disambig below, but simpler. */
static parse_rec *fix_actor(parse_rec *alist)
{
  int i, cnt;
  
  assert(alist!=NULL);
  if (alist[0].info==D_ALL) { /* ALL?! */
    rfree(alist);
    return new_list();}

  /* Start by eliminating non-creatures */
  cnt=0;
  for(i=0;alist[i].info!=D_END;i++) 
    if ( (alist[i].obj<first_creat || alist[i].obj>maxcreat)
	 && alist[i].obj!=-ext_code[weverybody]) {
      if (alist[i].info!=D_AND)
	alist[i].info|=D_MARK;
    } else cnt++;
  alist=purge_list(alist);
  if (cnt<=1) return alist;

  /* Now eliminate those not present */
  cnt=0;
  for(i=0;alist[i].info!=D_END;i++) 
    if (!genvisible(&alist[i])) {
      if (alist[i].info!=D_AND)
	alist[i].info|=D_MARK;
    } else cnt++;

  if (cnt==0) alist[0].info&=~D_MARK;
	
  return purge_list(alist);
}


/* Convert disambig list to all list, moving things up. */
static parse_rec *convert_to_all(parse_rec *list, int *ofsref)
{
  int i;
  int cnt;

  for(i=*ofsref;list[i].info!=D_AND && list[i].info!=D_END;i++);
  cnt=i-*ofsref;  /* Number of objects. We will add cnt-1 ANDs */

  while(list[i].info!=D_END) i++;
  list=rrealloc(list,(i+cnt)*sizeof(parse_rec));
  memmove(list+*ofsref+2*cnt-1,list+*ofsref+cnt,
	  (i+1-cnt-*ofsref)*sizeof(parse_rec));
  for(i=cnt-1;i>=0;i--) {
    int k;
    list[*ofsref+2*i]=list[*ofsref+i];
    if (i==0) break;
    k=*ofsref+2*i-1;
    list[k].obj=0;
    list[k].num=0;
    list[k].adj=list[k].noun=0;
    list[k].info=D_AND;
  }
  /* *ofsref+=2*cnt-1; */
  return list;
}


static parse_rec *add_disambig_info(parse_rec *ilist, int ofs, 
				    parse_rec *truenoun)
     /* Basically, try to find interesection of tmp and truenoun,
	or failing that, between ilist and truenoun */
     /*  truenoun is what the player just typed in to resolve
	 the ambiguity */
{
  int i, n;

  for(i=ofs;ilist[i].info!=D_AND && ilist[i].info!=D_END;i++) {
    if (truenoun[0].info==D_EITHER) {
      /* Mark all but the first for deletion */
      if (i>ofs) ilist[i].info|=D_MARK;
    } else {
      n=scan_rec(ilist[i].obj,ilist[i].num,truenoun);
      if (n==-1)
	ilist[i].info|=D_MARK;
      else  /* Add any new information to the words */
	update_rec_words(&ilist[i],&truenoun[n]); 
    }
  }
  ilist=purge_list(ilist);
  end_rec(&truenoun[0]); /* Truenoun no longer useful */
  return ilist;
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


/* Run the metacommands for one candidate. Returns true if they settle its
   score, which goes in *score; if not, the built-in verbs decide. */
static rbool objcheck_cycle(int *score, parse_rec *act, int verbid,
			    parse_rec *dorec, word prp, parse_rec *iorec)
{
  meta_result result;

  /* The xobj_rec don't really matter */
  set_cmd_objects(act,dorec,iorec);

  result=scan_anybody_first(verbid,dobj,prp,iobj,trace_disambig);
  if (result!=META_END_TURN && result!=META_DISAMBIG_HIT) {
    clear_stack();
    result=scan_metacommand(actor,verbid,dobj,prp,iobj,NULL,trace_disambig);
  }
  free_all_parserec();

  switch (result)
    {
    case META_DISAMBIG_HIT:  /* We matched with something */
      *score=DISAMBIG_SUCC;
      return 1;
    case META_END_TURN:  /* End of turn, no match */
      *score=disambig_score;
      return 1;
    case META_NEXT:
    case META_END_CMDS:  /* Nothing matched */
      return 0;
    default:
      writeln("INTERNAL ERROR: Invalid scan_metacommand return value.");      
      return 0;
    }
}


/* The score a built-in verb gives the candidate in dobj/dorec or, when
   do_disambig is DISAMBIG_OBJECT, iobj/iorec; 0 if it would refuse it.
   The tests are looser than the verbs' own in runverb.c: enough to choose
   between two things of the same name. */
static int builtin_score(int verbid, parse_rec *dorec, word prp,
			 parse_rec *iorec)
{
  switch(verbid) {
      case VERB_THROW: /* dobj prep iobj */
      case VERB_PUT: /* dobj prep iobj */
	if (do_disambig==DISAMBIG_OBJECT && genvisible(iorec)) return DISAMBIG_SUCC;
	/* ... fall through to next case ... */ 
      case VERB_DROP:
	if (do_disambig==DISAMBIG_NOUN && it_possess(dobj)) return DISAMBIG_SUCC;
	break;
	
      case VERB_FIRE: /* SHOOT ... AT or WITH ... */
	if (prp==ext_code[wwith]) {
	  if (do_disambig==DISAMBIG_NOUN && tcreat(dobj) ) return DISAMBIG_SUCC;
	  else if (do_disambig==DISAMBIG_OBJECT && it_possess(iobj) && tnoun(iobj) 
		   && noun[iobj-first_noun].shootable )
	    return DISAMBIG_SUCC;
	} else {         /* prep!=wwith */
	  if (do_disambig==DISAMBIG_OBJECT && tcreat(iobj)) return DISAMBIG_SUCC;
	  else if (do_disambig==DISAMBIG_NOUN && it_possess(dobj) && tnoun(dobj) 
		   && noun[dobj-first_noun].shootable) 
	    return DISAMBIG_SUCC;
	}
	break;
	
      case VERB_ATTACK: /* ... WITH ... */
	if (do_disambig==DISAMBIG_OBJECT && it_possess(iobj)) return DISAMBIG_SUCC;
	if (do_disambig==DISAMBIG_NOUN && tcreat(dobj) && visible(dobj)) 
	  return DISAMBIG_SUCC;
	break;
	
      case VERB_WEAR:
	if (do_disambig==DISAMBIG_NOUN)
	  if (tnoun(dobj) && visible(dobj) && noun[dobj-first_noun].wearable
	      && it_loc(dobj)!=LOC_WORN)
	    return DISAMBIG_SUCC;
	break;
      case VERB_GET:
	if (do_disambig==DISAMBIG_NOUN && tnoun(dobj) 
	    && visible(dobj) 
	    && noun[dobj-first_noun].location!=LOC_PLAYER
	    && noun[dobj-first_noun].movable) 
	  return (player_has(dobj)) ? DISAMBIG_HELD : DISAMBIG_SUCC;
	break;
      case VERB_REMOVE:
	if (do_disambig==DISAMBIG_NOUN && it_loc(dobj)==LOC_WORN) return DISAMBIG_SUCC;
	break;
	
      /* The following could be better, but I don't want to give
	 away puzzles by accident */
      case VERB_OPEN:
      case VERB_LOCK:
      case VERB_UNLOCK:
	if (do_disambig==DISAMBIG_OBJECT && it_possess(iobj)) return DISAMBIG_SUCC;
	/* ... fall through ... */
      default: /* All other verbs just use visibility check */
	if (do_disambig==DISAMBIG_NOUN && genvisible(dorec)) return DISAMBIG_SUCC;
	if (do_disambig==DISAMBIG_OBJECT && genvisible(iorec)) return DISAMBIG_SUCC;
  }
  return 0;
}


static int check_obj(parse_rec *act, int verbid,
	       parse_rec *dorec, word prp, parse_rec *iorec)
{
  int score;

  if (iorec==NULL)
    do_disambig=DISAMBIG_NOUN;
  else
    do_disambig=DISAMBIG_OBJECT;

  disambig_score=0;
  if (have_meta) {
    beforecmd=1;
    if (objcheck_cycle(&score,act,verbid,dorec,prp,iorec)) return score;
  }

  if (verbid<BASE_VERB) {
    score=builtin_score(verbid,dorec,prp,iorec);
    if (score!=0) return score;
  }
  
  if (have_meta && TWO_CYCLE) {
    beforecmd=0;
    if (objcheck_cycle(&score,act,verbid,dorec,prp,iorec)) return score;
  }

  return disambig_score; /* Failed to find a match */
}


static int score_disambig(parse_rec *rec, int ambig_type)
/* This is just a wrapper for check_obj */
/* We can assume that the earlier bits have already been disambiguated */
/*  Parse of current command in lactor, vnum, lnoun, prep, and lobj */
{
  if (ambig_type==AMBIG_ACTOR)
    return DISAMBIG_SUCC;
  else if (ambig_type==AMBIG_NOUN)
    return check_obj(lactor,vnum,rec,prep,NULL);
  else if (ambig_type==AMBIG_OBJECT)
    return check_obj(lactor,vnum,lnoun,prep,rec);
  else fatal("Invalid ambig_type!");
  return 0;
}


/* This routine does all expansion: it returns a list of ALL objects in the
 current context (lactor, vnum, <ALL>, prep, lobj) */
/* lnoun is assumed to be a list of exceptions, which needs to be freed
   at the end. (i.e. we want to expand to ALL EXCEPT <lnoun>) */
static parse_rec *expand_all(parse_rec *nounrec)
{
  parse_rec *list;
  int i, j;
  rbool prev_obj; /* Is there a previous object on the list? */
  rbool kill_obj; /* Don't put current object on ALL list after all */
  parse_rec temp_obj; /* Used to pass object info to disambiguation routine */

  if (debug_parse) {
    writestr("ALL BUT:");
    print_nlist(nounrec);
  }
  tmpobj(&temp_obj);
  nounloop(i)
    noun[i].scratch=0;
  creatloop(i)
    creature[i].scratch=0;
  objloop(i)
    if ( ( (verbflag[vnum]&VERB_GLOBAL)!=0 || visible(i) )
	&& (nounrec==NULL || !scan_andrec(i,nounrec))) {
      temp_obj.obj=i;
      if (score_disambig(&temp_obj,AMBIG_NOUN)>=DISAMBIG_PLAUSIBLE) {
	if (tnoun(i)) noun[i-first_noun].scratch=1;
	else if (tcreat(i)) creature[i-first_creat].scratch=1;
	else writeln("INTERNAL ERROR: Invalid object type in expand_all().");
      }
    }

  /* The following ensures that if an object and it's container
     are both selected, only the container will actually make it 
     onto the list.*/
  list=new_list();
  prev_obj=0;
  objloop(i)
    if (it_scratch(i)) {
      kill_obj=0;
      for(j=it_loc(i);tnoun(j)||tcreat(j);j=it_loc(j)) 
	if (it_scratch(j)) {kill_obj=1;break;}
      if (kill_obj) continue;
      /* Now actually add object to list. */
      if (prev_obj) list=add_rec(list,0,0,D_AND);
      list=add_rec(list,i,0,D_SYN);
      prev_obj=1;
    }
 
  if (debug_parse) {
    writestr("ALL==>");
    print_nlist(list);
  }
  rfree(nounrec);
  return list;
}


/* disambig check checks for the various things that can eliminate a noun 
     from the list. The higher dlev is, the more things that are bad */
/* Returns 1 if we should keep it, 0 if we should kill it */
/* The elimination order is based on AGT:  
  0-Eliminate adjective matches if PURE_NOUN is set and
      out-of-scope adjectives that are not at the head of the list. 
  1-Eliminate adj matches if the adjective is out-of-scope.
  2-eliminate SCENE and DOOR (D_INTERN)
  3-eliminate out-of-scope nouns that are not at the head of the list
  4-eliminate out-of-scope nouns
  5-eliminate numbers that don't have associated dictionary words
  6-eliminate adj only matches (i.e. noun-free) [only if PURE_ADJ]
  7-eliminate pronouns (D_PRO)
   -eliminate ALL (D_ALL)
   -eliminate numbers
 (Never eliminated: FLAG,GLOBAL,PIX,SYN,NOUN)
*/    

/* The schemes, in the order they are tried */
enum { DSCH_SYNTAX,   /* By the kind of match, before looking at scope */
       DSCH_SCOPE,    /* By what the verb and COMMANDs make of it */
       DSCH_KIND,     /* By the kind again, more strictly */
       DSCH_FIRST,    /* Take the first */
       DSCH_COUNT };
#define MAX_DLEV 2

/* Each of these returns whether rec survives level dlev of its scheme.
   We can assume that the earlier bits have already been disambiguated.
   Parse of current command in lactor, vnum, lnoun, prep, and lobj */

static rbool syntax_check(const parse_rec *rec, int dlev)
{
  switch(dlev) {
  case 0: return (!PURE_ADJ || rec->info!=D_ADJ);
  case 1: return (rec->info!=D_INTERN);   /* Elim SCENE and DOOR */
  default: return (rec->info!=D_NUM || rec->obj!=0); /* Eliminate numbers w/o
						corresponding word matches */
  }
}

static rbool scope_level_check(parse_rec *rec, int dlev, int ambig_type)
{
  switch(dlev) {
  case 0:
    /* Just compute the scores, but don't eliminate anything yet */
    /* if PURE_DISAMBIG, no intel dismbig */
    if (PURE_DISAMBIG || rec->info==D_NUM)
      rec->score=DISAMBIG_SUCC;
    else rec->score=score_disambig(rec,ambig_type);
    if (rec->score>=max_disambig_score)
      max_disambig_score=rec->score;
    return 1;
  case 1: return (rec->score==max_disambig_score);
  default:
    return (rec->info==D_NUM
	    || ( (verbflag[vnum]&VERB_GLOBAL)!=0 && rec->score>=DISAMBIG_PLAUSIBLE )
	    || ( tnoun(rec->obj) && noun[rec->obj-first_noun].scope )
	    || ( tcreat(rec->obj) && creature[rec->obj-first_creat].scope ));
  }
}

static rbool kind_check(const parse_rec *rec, int dlev)
{
  switch(dlev) {
  case 0: return 1; /* Reserved for alternative adjective checking */
  case 1: return (rec->info!=D_PRO && rec->info!=D_ALL &&
		  rec->info!=D_INTERN && rec->info!=D_NUM);
  default: return 0;
  }
}

/* pick_one is used to select the first noun in the case that all of
   them get eliminated during visibility testing (if none of the nouns
   are visible, we don't want to ask disambiguation questions) */
static rbool disambig_check(parse_rec *rec, int dsch, int dlev, 
			   int ambig_type, rbool pick_one)
{
  switch(dsch) {
  case DSCH_SYNTAX: return syntax_check(rec,dlev);
  case DSCH_SCOPE: return scope_level_check(rec,dlev,ambig_type);
  case DSCH_KIND: return kind_check(rec,dlev);
  default: return pick_one;
  }
}
 

/* disambig_a_noun does disambiguation for a single AND-terminated block */
/* *list* contains the list of possible objects,                      */
/*    *ofs* is our starting offset within the list (since with ANDs we */
/*    may not be starting at list[0]) */

static parse_rec *disambig_a_noun(parse_rec *list, int ofs, int ambig_type)
/* We can assume that the earlier bits have already been disambiguated */
/*  Parse of current command in lactor, vnum, lnoun, prep, and lobj */
{
  int i,cnt;  /* cnt keeps track of how many nouns we've let through */
  int dsch; /* Dismabiguation scheme; we run through these in turn,
	       pushing dlev as high as possible for each scheme */
  int dlev; /* Disambiguation level: how picky do we want to be?
	       We keep raising this until we get a unique choice 
	       or until we reach MAX_DLEV and have to give up */
  rbool one_in_scope; /* True if at least one noun is visible; if no nouns
			are visible then we never ask for disambiguation
			from the player (to avoid giving things away) but 
			just take the first one. */

/*  cnt=2; Arbitrary number > 1 */
  one_in_scope=0;
  max_disambig_score=-1000;  /* Nothing built in returns anything lower than 0,
				but some game author might come up with a 
				clever application of negative scores */
  for(dsch=0;dsch<DSCH_COUNT;dsch++)
    for(dlev=0;dlev<=MAX_DLEV;dlev++) {
      if (show_disambig)
	rprintf("\nDISAMBIG%c%d:%d: ",(dsch==DSCH_SCOPE?'*':' '),dsch,dlev);
      cnt=0;
      for(i=ofs;list[i].info!=D_END && list[i].info!=D_AND;i++)
	if ( disambig_check( &list[i], dsch, dlev, ambig_type,
			     one_in_scope || (i==ofs)) 
	     ) 
	  {
	    cnt++;
	    if (show_disambig)
	      rprintf("+%d ",list[i].obj);
	  } else {
	    if (show_disambig)
	      rprintf("-%d ",list[i].obj);
	    list[i].info|=D_MARK;  /* Mark it for deletion */
	  }
      if (cnt!=0) {
	list=purge_list(list);  /* Delete marked items */
	if (cnt==1) return list;
	if (dsch==DSCH_SCOPE && dlev==MAX_DLEV)
	  one_in_scope=1;
      } else {
	clean_list(list); /* Remove marks; we're not purging */
	break;
      } 
  }
  /* Check to make sure we don't have a list of multiple identical items */
  for(i=ofs;list[i].info!=D_END && list[i].info!=D_AND;i++) {
    if (!ident_objrec(&list[i],&list[ofs])) break;
    list[i].info|=D_MARK;
  }
  if (list[i].info==D_END || list[i].info==D_AND) {
    /* If all of the items are identical, just pick the first */
    if (one_in_scope) writeln("(Picking one at random)");
    list[0].info&=~D_MARK;
    list=purge_list(list);
  } else clean_list(list);
  if (show_disambig) rprintf("\n");
  return list;
}


/* "Do you mean the X, the Y, or the Z?" */
static void ask_which(const parse_rec *list)
{
  int i;
  char *s;

  writestr(runtime_str(RS_DO_YOU_MEAN));
  for(i=0;list[i].info!=D_END && list[i].info!=D_AND;i++) {
    if (list[i+1].info==D_END || list[i+1].info==D_AND)
      if (i>1) writestr(runtime_str(RS_COMMA_OR));
      else writestr(runtime_str(RS_OR));
    else if (i>0) writestr(",");
    writestr(runtime_str(RS_THE));
    if (list[i].info!=D_NUM || list[i].obj!=0)
      s=objname(list[i].obj);
    else {
      s=rmalloc(30*sizeof(char));
      snprintf(s,30,"%ld",list[i].num);
    }
    writestr(s);
    rfree(s);
  }
  writeln("?");
}

/* Note that this routine must be _restartable_, when new input comes in. */
/* Truenoun is 0 or else the "correct" noun for where disambig first
   got stuck. */
/* Returns the offset at which it got stuck, or one of the STUCK_ values */
/* *tn_ofs* contains the offset where truenoun is supposed to be used */

static int disambig_phrase(parse_rec **ilist,parse_rec *truenoun,int tn_ofs,
			   int ambig_type)
/* Note that ilist is double dereferenced: this is so we can realloc it */
/* We can assume that the earlier bits have already been disambiguated */
{
  int ofs;
  parse_rec *list;  /* *ilist, written back whenever it moves */

  list=*ilist;
  ofs=0;
  if (list[0].info==D_END) return STUCK_NOWHERE; /* No nouns, so no ambiguity */
  if (list[0].info==D_ALL) ofs=1;  /* might have ALL EXCEPT construction */

  while(list[ofs].info!=D_END) { /* Go through each AND block */
    if (ofs==tn_ofs) {
      if (truenoun[0].info==D_ALL) /* Convert to ALL list */
	*ilist=list=convert_to_all(list,&ofs);
      else {
	*ilist=list=add_disambig_info(list,ofs,truenoun);
	if ( list[ofs].info==D_END) {  /* We have eliminated all matches */
	  gen_sysmsg(SM_ANSWER_UNCLEAR,"In that case, I don't know what you mean.",
		     MSG_PARSE,"");
	  return STUCK_NONE_LEFT;
	}
      }
    }
    *ilist=list=disambig_a_noun(list,ofs,ambig_type); 
    assert(list[ofs].info!=D_END && list[ofs].info!=D_AND);
    if (list[ofs+1].info!=D_END &&  list[ofs+1].info!=D_AND)
            /* Disambiguation failed */
      {
	ask_which(&list[ofs]);
	return ofs;
      }
    /* Skip forward to next AND  */
    while(list[ofs].info!=D_END && list[ofs].info!=D_AND)
      ofs++; 
    if (list[ofs].info==D_AND) ofs++;
  }
  return STUCK_NOWHERE;
}

/* ambig_flag stores what we were disambiguating the last time this
   routine was called: it tells us where we failed so that if the 
   player enters new disambiguation information, we can figure out where
   it should go */

static parse_rec *disambig(int ambig_set, parse_rec *list, parse_rec *truenoun)
{
  if (ambig_flag==ambig_set || ambig_flag==AMBIG_NONE) /* restart where we left off...*/
    {
      if (truenoun==NULL || truenoun[0].info==D_END) disambig_ofs=STUCK_NOWHERE;
      disambig_ofs=disambig_phrase(&list,truenoun,disambig_ofs,ambig_set);
      if (disambig_ofs==STUCK_NOWHERE) ambig_flag=AMBIG_NONE;  /* Success */
      else if (disambig_ofs==STUCK_NONE_LEFT) ambig_flag=AMBIG_FAILED;
      else ambig_flag=ambig_set;
  }
  return list;
}


/*-------------------------------------------------------------------*/
/*   Noun parsing routines                                           */
/*-------------------------------------------------------------------*/


/* PARSE_A_NOUN(), parses a single noun, leaves ip pointing after it. */
/*   Just be greedy: grab as many of the input words as possible */
/* Leave ip pointing _after_ last word we get. */
/*   Return list of all possible objects */
/*   Go to some difficullty to make sure "all the kings men" will
     not be accidentally parsed as "all" + "the kings men" */
/*   (Yes, yes, I know -- you can't have an AGT object with a name as
     complex as 'all the king's men'-- but you could try to simulate it using
     synonyms) */ 
/*   May also want to use more intellegence along the adj--noun distinction */
/*   all_ok indicates whether ALL is acceptable */

/* Whether s is, all of it, a base-10 number; if so *val is set */
rbool is_number_word(const char *s, long *val)
{
  char *end;
  long n;

  n=strtol(s,&end,10);
  if (end==s || *end!=0) return 0;
  *val=n;
  return 1;
}

/* The tokeniser didn't know the word at ip: a number, or nothing */
static parse_rec *parse_unknown_word(parse_rec *nlist)
{
  long n;
  int numval;

  if (!is_number_word(in_text[ip],&n)) return nlist; /* May want to be less
							picky */
  numval=n;
  nlist=add_rec(nlist,0,numval,D_NUM);
  ip++;
  return nlist;
}

/* Every object the word at ip could name; *num is how many */
static parse_rec *match_first_word(parse_rec *nlist, int *num)
{
  int i, tmp, numval;
  long n;

  *num=0;
  objloop(i) 
    if ((tmp=noun_syn(input[ip],i))!=SYN_NONE) {
      /* Is it a number, too?  Only accept perfectly formed numbers */
      numval=is_number_word(in_text[ip],&n) ? n : 0;
      nlist=add_w_rec(nlist,i,numval,
		      (tmp==SYN_ADJ) ? D_ADJ : (tmp==SYN_SYNONYM ? D_SYN : D_NOUN),
		      (tmp==SYN_ADJ) ? input[ip] : 0,   /* Adjective */
		      (tmp==SYN_ADJ) ? 0 : input[ip]);  /* Noun */       
      (*num)++;
    }
  return nlist;
}

/* Now we need to try to match more words and reduce our list. */
/*   Basically, we keep advancing ip until we get no matches at all. */
/*   Note that nouns may only come at the end, so if we find one we know */
/*   we are done.  Synonyms and adjectives can come anywhere */
/* (If PURE_SYN is set, then we won't see any synonyms-- they */
/*   get converted into nouns by noun_syn() */
/* *num* is used to keep track of how many matches we have so we know */
/*    when to stop. */
static parse_rec *match_more_words(parse_rec *nlist, int num)
{
  int i, tmp;

  /* compare against the next word in the queue */
  while(num>0 && input[ip]!=-1 && ip<MAXINPUT) {
    ip++;
    if (input[ip]==-1) break;
    num=0;
    for(i=0;nlist[i].info!=D_END;i++) /* Which nouns match the new word? */
      if (nlist[i].info==D_NOUN)        /* Nothing can come after a noun */
	nlist[i].info|=D_MARK;
      else if ( (tmp=noun_syn(input[ip],nlist[i].obj))==SYN_NONE)  
	nlist[i].info|=D_MARK; /* Mark this noun to be eliminated */
      else {  /* Noun _does_ match */
	num++;  /* Count them up */
	add_words_to_rec(&nlist[i], input[ip], tmp); 
      }
    /* If we had any matches, kill the nouns that didn't match */    
    if (num!=0) {
      nlist=purge_list(nlist);
      for(i=0;nlist[i].info!=D_END;i++)
	nlist[i].num=0;   /* Multi-word nouns can't be numbers */
    }
    else /* num==0; we need to clear all of the marks */
      clean_list(nlist);
  }
  return nlist;
}

/* The built-in words: DOOR, SCENE, ALL, pronouns, EVERYONE, directions */
static parse_rec *add_builtin_noun(parse_rec *nlist, word w)
{
  int i;

  /* (aver<=AGX00 holds for every version; object.c says there are no
     doors under Magx, so <AGX00 may have been meant.  No Magx game is
     known to test it.) */
  if ( (w==ext_code[wdoor] && aver<=AGX00)
       || w==ext_code[wscene]) 
    nlist=add_rec(nlist,-w,0,D_INTERN);
  else if (w==ext_code[wall] || 
	   w==ext_code[weverything]) 
    nlist=add_rec(nlist,ALL_MARK,0,D_ALL);
  else if (w==ext_code[whe] || w==ext_code[whim])
    nlist=add_rec(nlist,last_he,0,D_PRO);   
  else if (w==ext_code[wshe] || w==ext_code[wher])
    nlist=add_rec(nlist,last_she,0,D_PRO);
  else if (w==ext_code[wit])
    nlist=add_rec(nlist,last_it,0,D_PRO);
  else if (w==ext_code[wthey] || w==ext_code[wthem])
    nlist=add_rec(nlist,last_they,0,D_PRO);
  else if (w==ext_code[weveryone] || 
	   w==ext_code[weverybody])
    nlist=add_rec(nlist,-ext_code[weverybody],0,D_INTERN);
  else for (i=0;i<NUM_DIRS-2;i++)    /* Match direction names, but for
					  IN and OUT */
    if (w==syntbl[auxsyn[i]]) 
      nlist=add_rec(nlist,-syntbl[auxsyn[i]],0,D_INTERN);
  return nlist;
}

/* A number that is also an object's name or synonym names that
   object, even out of sight: MDThief's mystery object has the
   synonym 2471, and AGT 1.5's RUNF answers "get 2471" with "There
   isn't any object here." (the object record carries the number
   too, for commands that want it).  An adjective doesn't count:
   The Jeweled Arena's "enter 212" is a number although 212 is the
   warrant's adjective. */
static parse_rec *add_number_word(parse_rec *nlist, int wp)
{
  int i, numval;
  long n;

  if (!is_number_word(in_text[wp],&n)) return nlist;
  numval=n;
  for(i=0;nlist[i].info!=D_END;i++)
    if (nlist[i].info==D_NOUN || nlist[i].info==D_SYN) break;
  if (nlist[i].info==D_END)
    nlist=add_rec(nlist,-input[wp],numval,D_NUM);
  return nlist;
}

/* Global nouns, flag nouns and the PIX names of this room */
static parse_rec *add_special_nouns(parse_rec *nlist, word w)
{
  int i;

  if (globalnoun!=NULL) 
    for(i=0;i<numglobal;i++)
      if (w==globalnoun[i]) 
	nlist=add_rec(nlist,-w,0,D_GLOBAL);
  for(i=0;i<MAX_FLAG_NOUN;i++)
    if (flag_noun[i]!=0 && w==flag_noun[i])
      nlist=add_rec(nlist,-w,0,D_FLAG);       

  for(i=0;i<MAX_PIX;i++)
    if (pix_name[i]!=0 && w==pix_name[i] && room_pix_on(i+1))
      nlist=add_rec(nlist,-w,0,D_PIX);         
  return nlist;
}

/* A word that names no object but appears as a noun in some
   COMMAND header (e.g. Grassy Knoll's ASK NAME) is still accepted
   as a noun by the original runtimes, so the metacommand can
   match it.  Only when nothing else matched. */
static parse_rec *add_header_noun(parse_rec *nlist, word w)
{
  int i;

  if (nlist[0].info==D_END && w>0 && !w_isterm(w))
    for(i=0;i<last_cmd;i++)
      if (command[i].nouncmd==w || command[i].objcmd==w) {
	nlist=add_rec(nlist,-w,0,D_INTERN);
	break;
      }
  return nlist;
}

static parse_rec *parse_a_noun(void)
/* Returns a list of parse_rec's containing the various possible
   nouns.  */
{
   parse_rec *nlist; 
   int num, oip;

   nlist=new_list();
   oip=ip; /* Save starting input pointer value */

   if (input[ip]==-1)  /* End of input */ 
     return nlist;
   if (input[ip]==0)  /* i.e. tokeniser threw up its hands */
     return parse_unknown_word(nlist);

 /* Basic strategy: try to match nouns. If all matches are of length<=1,
    then go looking for flag nouns, global nouns, ALL, DOOR, etc. */ 
   nlist=match_first_word(nlist,&num);
   nlist=match_more_words(nlist,num);
     
   /* So at this point num is zero-- that is we have reached the limit
      of our matches. */
   /* If ip==oip is 0 (meaning no matches so far) or ip==oip+1 
      (meaning we have a one-word match) then we need to check for 
      flag nouns, global nouns, ALL, DOOR, pronouns, etc. 
      and add them to the list if neccessary */

   if (ip==oip || ip==oip+1) {
     nlist=add_builtin_noun(nlist,input[oip]);
     nlist=add_number_word(nlist,oip);
     nlist=add_special_nouns(nlist,input[oip]);
     nlist=add_header_noun(nlist,input[oip]);
     if (nlist[0].info!=D_END) ip=oip+1;
   }
   return nlist;
}
 
static parse_rec *parse_noun(int is_actor)
     /* handles multiple nouns */
{
  parse_rec *next, *nounrec;
  int saveinfo;
  rbool all_except;

  all_except=0;
  next=nounrec=parse_a_noun();   
  saveinfo=next[0].info;

  /* We need to explicitly handle the actor case here because
     the comma after an actor can be confused with the comma
     used to separate multiple objects */
  if (is_actor) return nounrec; /* If no ANDs allowed, stop here. */

  if (nounrec[0].info==D_ALL && w_but(input[ip])) /* ALL EXCEPT ... */
    all_except=1; /* This will cause us to skip over EXCEPT and
		     start creating an AND list */

 /* Now, itereate over <noun> AND <noun> AND ... */
  while ( (all_except || w_and(input[ip])) && 
	 saveinfo!=D_END)  /* && saveinfo!=D_ALL */
    {
      ip++; /* Skip over AND or EXCEPT */
      next=parse_a_noun(); saveinfo=next[0].info;
      if (next[0].info!=D_END) {            /* We found a word */
	if (!all_except) nounrec=add_rec(nounrec,AND_MARK,0,D_AND);
	nounrec=concat_list(nounrec,next); 
      } else ip--; /* We hit trouble: back up to the AND  */
      all_except=0; /* Only skip EXCEPT once */
      rfree(next);  
    }
  /* ALL AND <noun>: ALL covers the noun, and what follows ALL in the list
     is what it leaves out */
  if (nounrec[0].info==D_ALL && nounrec[1].info==D_AND)
    end_rec(&nounrec[1]);
  return nounrec;
 }


static parse_rec *parse_disambig_answer(void)
{
  parse_rec *temp;

  if (input[ip+1]==-1) {
    if (input[ip]==ext_code[wall] || input[ip]==ext_code[weverything]
	|| input[ip]==ext_code[wboth]) {
      temp=new_list();
      ip++;
      return add_rec(temp,ALL_MARK,0,D_ALL);
    }
    if (input[ip]==ext_code[weither] || input[ip]==ext_code[w_any]) {
      temp=new_list();
      ip++;
      return add_rec(temp,0,0,D_EITHER);
    }
  }
  return parse_noun(0);
}


/*-------------------------------------------------------------------*/
/*      Main parsing routines                                        */
/*-------------------------------------------------------------------*/
 

/* parse_cmd's first step: an actor, if the command starts with one, and
   the verb.  Returns 0 after an error message. */
static rbool parse_actor_and_verb(void)
{
  rbool new_actor; /* Set if this command names its own actor, rather
		     than inheriting one from a previous command in a
		     multiple statement */

 /* First go looking for an actor. */
  ap=ip;
  new_actor=0;
  if (lactor==NULL) {
    new_actor=1;
    lactor=parse_noun(1);
    /* Check that actor is a creature. */
    if (lactor[0].info!=D_END) {
      lactor=fix_actor(lactor); /* eliminate non-creatures */
      if (lactor[0].info==D_END) {   /* Not a creature. */
	/* print intelligent error message */
	if (input[ip]==ext_code[wc]) /* ie there is a comma */
	  return parseerr(SM_UNKNOWN_ACTOR,"Who is this '$word$' you are addressing?",ap);
	else ip=ap; /* Otherwise, assume we shouldn't have parsed it as
		       an actor-- it may be a verb. */
      }}
    if (lactor[0].info!=D_END && input[ip]==ext_code[wc])
      ip++;  /* this skips over a comma after an actor. */
  }
  /* Now onwards... */ 
  vp=ip;
  vnum=id_verb(); /* May increment ip (ip will point at last word in verb) */
  if (vnum==0 && new_actor && lactor[0].info!=D_END) 
    { /* maybe actor is messing us up. */
      ip=ap; /* restart from beginning */
      vnum=id_verb();
      if (vnum==0) /* if it's still bad, probably we really have an actor */
	ip=vp;
      else {  /* no actor; really a verb */
	end_rec(&lactor[0]);
	vp=ap; 
      }
    }
  return 1;
}


/* parse_cmd's scan for noun, preposition and object after the verb, in
   the standard grammar: verb noun prep obj */
static void parse_verb_args(void)
{
  prep=0;
  np=++ip;  /* ip now points just _after_ verb */
  lnoun=parse_noun(0);
		    /* leaves ip pointing just after it.; 
		       lnoun[0].info==D_END means no noun. */
  pp=ip;prep=parse_prep();  /* Should be trivial */
  op=ip;lobj=parse_noun(0);
}


/* The rewrite rules parse_cmd applies, in order, to the scanned command. */

/* TELL <actor> TO <verb> ... becomes <actor>, <verb> ...  Returns true if
   it rewrote the command, which then has to be scanned again from the
   new verb. */
static rbool rule_tell_to(void)
{
  int save_ip;
  int newverb;

  if (!(lactor[0].info==D_END && lnoun[0].info!=D_END && 
	vnum==VERB_TELL && prep==ext_code[wto] && !multinoun(lnoun)))
    return 0;
  save_ip=ip;
  ip=op; /* Back up */
  newverb=id_verb(); /* May increment ip (ip points at last word in verb) */
  /* TELL <actor> TO <noun> stays as it is.  The classic parser
     (AGT 1.7 PARSE.PA4) knows nothing of actors: it wants a noun
     after the preposition, and Andkara supplies them, with nouns
     named SIT, ATTACK, OPEN and ENTER for its TELL ANY TO ...
     metacommands.  And there is nothing for an actor to do with a
     word that is not a verb. */
  if (newverb==0 || (agt_is_classic() && lobj[0].info!=D_END)) {
    ip=save_ip;
    return 0;
  }
  rfree(lactor);rfree(lobj);
  lactor=lnoun;lnoun=NULL;
  vp=op;  /* Replace TELL with new verb */
  vnum=newverb;
  return 1;
}

/* TURN <noun> ON becomes TURN ON <noun> */
static void rule_turn_noun_on(void)
{
  parse_rec *tmp;
  int tp;

  if ( vnum==VERB_TURN && (prep==ext_code[won] || prep==ext_code[woff])
	        && lobj[0].info==D_END )
	{
	  tmp=lobj; lobj=lnoun; lnoun=tmp;
	  tp=np; np=op; op=tp;
	}
}

/* Pre-Magx AGT (parse.pa4) tries the word after the verb as a noun
   and, failing that, as a preposition.  We accept direction words and
   bare adjectives as nouns, so "CLIMB UP THE TREE" comes out as
   <verb> <noun> <noun>, with "up" as the first noun (and "down" as
   the drawbridge in Squynchia).  Two nouns with no preposition
   between them can only be this, so reparse as <verb> <prep> <noun>. */
static void rule_premagx_noun_as_prep(void)
{
  int save_ip;
  word w;

  if (!(!agt_is_magx() && prep==0 && lnoun[0].info!=D_END 
	&& lobj[0].info!=D_END))
    return;
  save_ip=ip;
  ip=np;
  w=parse_prep();
  if (w!=0) {
    rfree(lnoun);rfree(lobj);
    lnoun=new_list();
    prep=w; pp=np;
    op=ip;lobj=parse_noun(0);
  } else ip=save_ip;
}

/* For pre-Magx versions of AGT, 
      convert <verb> <prep> <noun>  ==>  <verb> <noun> <prep> <noun> */
static void rule_premagx_copy_object(void)
{
  if (!agt_is_magx() && lnoun[0].info==D_END && lobj[0].info!=D_END)
      {       
	rfree(lnoun);      
	lnoun=copy_list(lobj);
	np=op;
      }
}

/* SHOOT <weapon> AT <target> is left as typed: metacommands must
   match it in that form (AGT 1.35 RUN.EXE does not swap it to
   SHOOT <target> WITH <weapon>), and the built-in SHOOT in runverb.c
   handles both the AT and WITH forms itself. */

/* SHOW <*nothing*> becomes SHOW EXITS; LOOK <something> becomes
   EXAMINE <something> if smart_look is on */
static void rule_show_and_look(void)
{
  if (vnum==VERB_SHOW && prep==0 && lnoun[0].info==D_END && lobj[0].info==D_END)
    vnum=VERB_LISTEXIT;
  if (smart_look && vnum==VERB_LOOK && lnoun[0].info!=D_END) vnum=VERB_EXAMINE;
}


/* parse_cmd's last step: what is left that the verb cannot take.
   Returns 0 after an error message, 1 if the command is good. */
static rbool check_parsed_cmd(void)
{
  /* need better error msgs */
  if ( (verbflag[vnum]&VERB_MULTI)==0 && multinoun(lnoun) ) {
    /* Multiple objects when they are not allowed */
    int msgnum;
    if (vnum==VERB_TELL) msgnum=SM_TELL_NO_ALL; /* TALK */
    else if (vnum==VERB_ASK) msgnum=SM_ASK_NO_ALL; /* ASK */
    else msgnum=SM_NO_MULTIPLE_NOUNS;
    return parseerr(msgnum,
		    "The verb '$word$' doesn't take multiple objects.",vp);
  } else if ( multinoun(lobj) )
    return parseerr(SM_NO_MULTIPLE_OBJECTS,"You can't use multiple indirect objects.",op);
  else if (lnoun[0].info==D_END && !w_isterm(input[np]) && np!=pp)  
    /* i.e. invalid noun */
    return parseerr(SM_UNKNOWN_NOUN,"I don't understand the word '$word$' as a noun.",np);
  else if (lnoun[0].obj==0 && lnoun[0].info==D_PRO)
    return parseerr(SM_UNKNOWN_NOUN_PRONOUN,"I don't know to what '$word$' refers.",np);
  else if (lobj[0].info==D_END && !w_isterm(input[op]))  
    /* i.e. invalid object */
    return parseerr(SM_UNKNOWN_OBJECT,"I don't understand the word '$word$' as a noun.",op);
  else if (lobj[0].obj==0 && lobj[0].info==D_PRO)
    return parseerr(SM_UNKNOWN_OBJECT_PRONOUN,"I don't know to what '$word$' refers.",op);
  else if (!w_isterm(input[ip]))
    return parseerr(SM_EXTRA_INPUT,"Extra input found: \"$word$...\"",ip);
  
  return 1;
}


static rbool parse_cmd(void)
/* Parse entered text and execute it, one statement at a time */
/* Needs to leave ip pointing at beginning of next statement */
/* Returns 0 after an error message. */
{
  if (!parse_actor_and_verb()) return 0;
  do {
    if (vnum==0)
      return parseerr(SM_UNKNOWN_VERB,"I don't understand '$word$' as a verb.",ip);
    parse_verb_args();
  } while (rule_tell_to());  /* Rescan from the verb after TELL x TO */
  rule_turn_noun_on();
  rule_premagx_noun_as_prep();
  rule_premagx_copy_object();
  rule_show_and_look();
  return check_parsed_cmd();
}


/* OOPS <word>, alone on a line, puts word in place of the one the last
   parse error was about (ep) and parses that line again */
static void apply_oops(void)
{
  int fixword;

  if (ip==0 && input[0]==ext_code[woops] && input[1]>0 && 
      input[2]==-1 && ep>-1) {
    fixword=input[ip+1];
    restore_input();
    input[ep]=fixword;
    ambig_flag=AMBIG_NONE;
  }
  ep=-1;
}

/* Whether the line answers the last disambiguation question.  This is
   only the case if
    i)ambig_flag is set
    ii)ip=0 (no multiple command nonsense)
    iii)there is only one noun on the line.
   If it does, the answer's nouns are returned and the question's line
   restored; if not, NULL, and parsing starts afresh. */
static parse_rec *take_disambig_answer(void)
{
  parse_rec *currnoun;

  if (ip!=0) ambig_flag=AMBIG_NONE;
  if (!ambig_flag) return NULL;
  currnoun=parse_disambig_answer();
  if (input[ip]==-1 && currnoun[0].info!=D_END) {
    restore_input();ip=parse_ip;   /* Yep, we're disambiguaing. */
    return currnoun;
  }
  /* nope; it's a new command */
  ip=0;
  ambig_flag=AMBIG_NONE;
  rfree(currnoun);
  freeall();
  return NULL;
}

/* Expand ALL in lnoun; 0 (with the message printed) if it comes to
   nothing */
static rbool expand_all_nouns(void)
{
  int msgnum;

  if (PURE_ALL || lnoun[0].info!=D_ALL) return 1;
  lnoun=expand_all(lnoun);
  if (lnoun[0].info!=D_END) return 1;
  /* ALL expands to nothing */
  if (vnum>=VERB_OPEN && vnum<=VERB_DRINK)
    msgnum=all_err_msg[vnum-VERB_OPEN];
  else 
    msgnum=SM_NOUN_UNCLEAR;
  parseerr(msgnum,"I don't know what you are referring to.",np);
  return 0;
}

/* Keep the state as it is before a command, for UNDO */
static void snapshot_undo(void)
{
  if (undo_state!=NULL) {
    undo_state=getstate(undo_state);
    can_undo=1;
  }
}

/* UNDO, and leave ip where parse_loop goes on from (1) or stops (-1) */
static void undo_line(void)
{
  ip=v_undo() ? 1 : -1;
}


rbool parse(void)
/* Wrapper around parse_cmd to handle disambiguation, etc */
/* It returns 1 if everything is okay; 0 if there is ambiguity */
{
  parse_rec *currnoun;
  int start_ip;

  start_ip=ip;
  /* First, we need to see if someone has issued an OOPS command.
     OOPS commands are always assumed to stand alone. (i.e. no
     THEN nonsense). OOPS commands are always of the form
     OOPS <word> */
  apply_oops();

 /* Next, we need to determine if someone is trying to do 
    disambiguation. */
  currnoun=take_disambig_answer();

 /* Next we go looking for UNDO; again, this must be the first
  thing on an empty line. */
  if (ip==0 && input[0]==ext_code[wundo] && input[1]==-1)
    {
      undo_line();
      return 1;
    }

  save_input();

  /* If starting a new line, clear out old the old actor */
  if (ip==0) { 
    actor_in_scope=0; /* Clear this */
    rfree(lactor); /* This resets lactor to NULL  */
  }

  if (!ambig_flag) 
    if (!parse_cmd())
      return 1;  /* error condition */

  parse_ip=ip; 

  if (debug_parse)
    parse_out(lactor,vnum,lnoun,prep,lobj);

/*Disambiguation routines; do it here instead of earlier to get
 error messages in the right place (it's silly and annoying to ask the 
 player for disambiguation and then die on a parse error after they've 
 provided it) */
  compute_scope(); /* The disambig routines use this information */
  lactor=disambig(AMBIG_ACTOR,lactor,currnoun);
  lnoun=disambig(AMBIG_NOUN,lnoun,currnoun);
  lobj=disambig(AMBIG_OBJECT,lobj,currnoun);  
  rfree(currnoun);
  if (ambig_flag>AMBIG_NONE) return 0;  /* We need to get disambig info */
  if (ambig_flag==AMBIG_FAILED) {ambig_flag=AMBIG_NONE;return 1;}
     /* We got rid of too much */

/* Next, expand ALL if neccessary */
  if (!expand_all_nouns()) return 1;

/* Now that we know that we have an executable command, 
   we save the undo state before executing if this is the first command
   in a sequence. (That is, UNDO undoes whole lines of commands,
   not just individual commands) */
  if (start_ip==0) snapshot_undo();

/* Now to actually execute the command that has been parsed. */
/* Remember: disambiguation has been done by this time. */
 
  exec(&lactor[0],vnum,lnoun,prep,&lobj[0]);
  rfree(lobj);

 /* exec is responsible for freeing or whatever lnoun (this is for AGAIN) */

/* Now we clear lnoun and lobj; lactor is handled elsewhere since
   we might have FRED, GET ROCK THEN GO NORTH */
  lnoun=lobj=NULL;

/* Finally check for THENs */
 
 if (ip!=-1 && w_and(input[ip]) && input[ip+1]==ext_code[wthen])
    ip++;  /* AND THEN construction */
  if (ip!=-1 && input[ip]!=-1) ip++;
  return 1;
}


/* The parse record for a noun menu entry, built as the parser would build
   it for the same word: get_nouns() lists objects by number and global and
   flag nouns as negated words, which the parser reads as D_GLOBAL (first)
   and D_FLAG records whose noun is that word. */
static void menu_noun_rec(int item, parse_rec *rec)
{
  int i;

  if (item>0) {
    make_parserec(item,rec);
  } else {
    rec->obj=item;
    rec->num=0;
    rec->noun=-item;
    rec->adj=0;
    rec->info=D_FLAG;
    if (globalnoun!=NULL)
      for(i=0;i<numglobal;i++)
	if (-item==globalnoun[i]) {rec->info=D_GLOBAL;break;}
  }
  rec->score=0;
}

/* A command being put together from the menus */
typedef struct {
  char cmd[4*MENU_WIDTH];  /* The choices so far, as text */
  menuentry *nounmenu;
  int *nounval;            /* Object id's for the menu entries */
  int nm_size, nm_width;   /* Size and width of noun menu */
} menu_state;

/* Add w, after a space unless it is the first word */
static void menu_add_word(menu_state *ms, const char *w)
{
  size_t n=strlen(ms->cmd);

  snprintf(ms->cmd+n,sizeof(ms->cmd)-n,"%s%s",(n>0) ? " " : "",w);
}

/* List what is in scope; returns 0, with a message, if nothing is */
static rbool build_noun_menu(menu_state *ms)
{
  int i, n;
  char *name;

  ms->nounval=get_nouns();
  for(n=0;ms->nounval[n]!=0;n++);
  ms->nm_size=n;
  if (n==0) {
    gen_sysmsg(SM_NOUN_UNCLEAR,"I don't know what you are referring to.",
	       MSG_PARSE,"");
    return 0;
  }
  ms->nounmenu=rmalloc(n*sizeof(menuentry));
  for(i=0;i<ms->nm_size;i++) {
    name=objname(ms->nounval[i]);
    snprintf(ms->nounmenu[i],MENU_WIDTH,"%s",name);
    rfree(name);
    n=strlen(ms->nounmenu[i]);
    if (n>ms->nm_width) ms->nm_width=n;
  }
  return 1;
}

/* Ask for the next noun and put it in rec; returns 0 if none was chosen,
   with *typed as agt_menu() sets it */
static rbool menu_choose_noun(menu_state *ms, parse_rec *rec, char **typed)
{
  int choice;

  choice=agt_menu(ms->cmd,ms->nm_size,ms->nm_width,ms->nounmenu,typed);
  if (choice<0 || pending) return 0;
  menu_noun_rec(ms->nounval[choice],rec);
  menu_add_word(ms,ms->nounmenu[choice]);
  return 1;
}

/* Ask for the nouns v takes: VERB PREP OBJ, VERB OBJ or VERB OBJ PREP OBJ */
static rbool menu_nouns(menu_state *ms, const verbentry_rec *v,
			parse_rec *nrec, parse_rec *orec, char **typed)
{
  if (v->objnum<1) return 1;
  if (!build_noun_menu(ms)) return 0;
  if (v->objnum==1)
    return menu_choose_noun(ms,(v->prep!=0) ? orec : nrec,typed);
  if (!menu_choose_noun(ms,nrec,typed)) return 0;
  menu_add_word(ms,dict[v->prep]);
  return menu_choose_noun(ms,orec,typed);
}

/* Returns a command typed in place of a choice, or NULL */
char *menu_cmd(void)
{
  int choice;
  char *typed;
  int vn;  /* Verb number */
  rbool chosen;
  const verbentry_rec *v;
  parse_rec actrec, mobj;
  menu_state ms;

  /* Get verb+prep */
  choice=agt_menu("",vm_size,vm_width,verbmenu,&typed);
  if (choice==MENU_TYPED) return typed;
  if (choice==-1 || pending) return NULL; 
  v=&verbinfo[choice];

  ms.cmd[0]=0;
  ms.nounmenu=NULL;ms.nounval=NULL;
  ms.nm_size=ms.nm_width=0;

  /* Now identify the verb */
  ip=0;
  input[0]=v->verb;input[1]=input[2]=-1;
  menu_add_word(&ms,dict[v->verb]);
  if (v->objnum<=1 && v->prep!=0) {
    input[1]=v->prep;
    menu_add_word(&ms,dict[v->prep]);
  }
  vn=id_verb();    

  lnoun=rmalloc(sizeof(parse_rec)*2);
  end_rec(&lnoun[0]);
  end_rec(&lnoun[1]);
  end_rec(&mobj);
  chosen=menu_nouns(&ms,v,&lnoun[0],&mobj,&typed);
  rfree(ms.nounmenu);rfree(ms.nounval);
  if (!chosen) {
    rfree(lnoun);
    return typed;
  }

  /* The original runtime echoes the chosen command after the prompt */
  writeln(ms.cmd);

  if (vn==VERB_UNDO) {
    undo_line();
    return NULL;
  }
  
  snapshot_undo();

  /* Now to actually execute the command that has been selected. */
  end_rec(&actrec);
  exec(&actrec,vn,lnoun,v->prep,&mobj);
  lnoun=NULL;  /* exec() is responsible for freeing lnoun */
  return NULL;
}
