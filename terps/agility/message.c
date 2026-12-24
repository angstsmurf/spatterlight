/*  message.c-- printing messages, and $ substitution in them */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                         */
/* This is part of the source for AGiliTy                 */

#include <ctype.h>
#include <stdio.h>

#include "agility.h"
#include "interp.h"
#include "language.h"
#include "exec.h"


/* ------------------------------------------------------------------- */ 
/* High level output functions, used for printing messages, error      */
/* messages, and everything else. They call the direct output functions */
/* in interface.c. They're here rather than there because they need to */
/* access item info in order to fill in the blanks */

static rbool builtin_text;  /* Printing the interpreter's own wording */

static word realverb=0; /* Name of current verb. (normally ~= input[vp])*/


void time_out(char *s, size_t size)
{
  int hr,min;
  
  hr=time_hours(curr_time);
  min=time_minutes(curr_time);

  if (milltime_mode)
    snprintf(s,size,"%02d:%02d",hr,min);
  else {
    if (hr>12) hr=hr-12;
    if (hr==0) hr=12;
    snprintf(s,size,"%2d:%02d %s",hr,min,(curr_time>=1200)?"pm":"am");
  }
}


/* --------------------------------------------------------------------	*/
/*  Message printing / $ substitution Routines                          */
/* --------------------------------------------------------------------	*/

#define FILL_SIZE 100


/* Tries to convert *pstr to a number, which it returns.
  If it fails, or if the number is not in the range 0..maxval,
  it returns -1. 
  It advances *pstr to point after the number and after the
  terminating character, if relevant.
  <term_char> is the terminating character; if this is 0, then
     the calling routine will worry about the terminating character.
  <maxval> of 0 indicates no upper bound
*/

static int extract_number(const char **pstr, int maxval, 
			  char term_char)
{
  const char *s;
  long n;  /* n holds the value to be returned; i holds 
	      the number of characters parsed. */
  n=0;
  s=*pstr;
  while(*s==' '||*s=='\t') s++;
  for(;*s!=0;s++) {
    if (*s<'0' || *s>'9') break;
    n=10*n + (*s-'0');
    if (maxval && n>maxval) return -1;
  }
  if (term_char) {
    if (*s==term_char) s++;
    else return -1;
  }
  *pstr=s;
  return n;
}

#define BAD_PROP (-1000)

/* This is used by #PROP[obj].[prop]# and $ATTR[obj].[attr]$, etc. */
/* isprop: Are we looking for a property (as opposed to an attribute)? */
static void extract_prop_val(const char **pstr, 
			     int *id, int *val, 
			     rbool isprop, const char term_char)
{
  const char *s;
  int v; /* object number / final value */
  int i; /* Attribute id */
  rbool builtin; /* Expect builtin property or attribute? */

  *id=i=BAD_PROP; *val=0; /* Failure case by default */
  builtin=0;
  s=*pstr; 
  if (match_str(&s,"NOUN")) v=dobj;
  else if (match_str(&s,"OBJECT")) v=iobj;
  else v=extract_number(&s,maxcreat,0); /* Must be object number */
  while(*s=='.') {
    s++;
    if (*s=='-') {
      builtin=1; s++;
    } else 
      builtin=0;
    i=extract_number(&s,0,0);
    if (!troom(v) && !tnoun(v) && !tcreat(v)) {i=-1;continue;}
    if (isprop || *s=='.')  /* Treat as property */
      v=builtin ? getprop(v,i) : op_objprop(OBJPROP_GET,v,i,0);
    else  /* Treat as attribute */
      v=builtin ? getattr(v,i) : op_objflag(OBJFLAG_GET,v,i);
  }
  if ( *s!=term_char) return;
  *pstr=s+1;
  if (i<0) return;
  *id=builtin ? -1 : i;
  *val=v;
}




static word it_pronoun(int item, rbool ind_form)
/* Return the correct pronoun to go with item; 
   ind_form is 1 if we want the object form, 0 if we want the
   subject form */
{
  if (it_plur(item)) 
    return (ind_form ? ext_code[wthem] : ext_code[wthey]);
  if (tcreat(item)) 
    switch (creature[item-first_creat].gender) {
      case GENDER_THING:return ext_code[wit];
      case GENDER_WOMAN:return (ind_form ? ext_code[wher] : ext_code[wshe]);
      case GENDER_MAN:return (ind_form ? ext_code[whim] : ext_code[whe]);
      }
  return ext_code[wit];
}

/* This sets the value of "The" for the given noun. */
/* (In particular, proper nouns shouldn't have a "the") */
static void theset(char *buff, int item)
{		   
  if (it_proper(item))
    strncpy(buff,"",FILL_SIZE);
  else
    strncpy(buff,"the ",FILL_SIZE);
}


static void num_name_func(parse_rec *obj_rec,char *fill_buff, word prev_adj)
/* This is a subroutine to wordcode_match. */
/* It gives either a noun name or a number, depending. */
/* prev_adj is a word if this was preceded by its associated $adjective$;
   the goal is to avoid having $adjective$ $noun$ expand to (e.g.)
   'silver silver' when the player types in "get silver" to pick up
   a magic charm with synonym 'silver'. */
{
  word w;

  if (obj_rec==NULL) {
    strncpy(fill_buff,"",FILL_SIZE);
    return;
  }

  w=0;
  if (obj_rec->noun!=0) w=obj_rec->noun;
  if ( (w==0 || w==prev_adj) && obj_rec->obj!=0)  
    w=it_name(obj_rec->obj);

  if (w==0) {
    if (obj_rec->info==D_NUM) snprintf(fill_buff,FILL_SIZE,"%ld",(long)obj_rec->num);
    else strncpy(fill_buff,"",FILL_SIZE);
    return;
  }

  if (w==prev_adj) /* ... and prev_adj!=0 but we don't need to explicity
		      test that since w!=0 */
    fill_buff[0]=0; /* i.e. an empty string */
  else {
    rstrncpy(fill_buff,dict[w],FILL_SIZE);
    if (it_proper(obj_rec->obj)) fill_buff[0]=toupper(fill_buff[0]);
  }
}

static word get_adj( parse_rec *obj_rec, char *buff)
{
  word w;

  if (obj_rec==NULL) { /* e.g. a room description before any command */
    buff[0]=0;
    return 0;
  }

  if (obj_rec->adj!=0) w=obj_rec->adj;
  else w=it_adj(obj_rec->obj);

  if (w==0) strncpy(buff,"",FILL_SIZE);
  else {
    rstrncpy(buff,dict[w],FILL_SIZE);
    if (it_proper(obj_rec->obj)) buff[0]=toupper(buff[0]);
  }
  
  return w;
}



/* Fill the buffer with s, and say that the $word$ matched */
static int fill_str(char *fill_buff, const char *s)
{
  rstrncpy(fill_buff,s,FILL_SIZE);
  return 1;
}

static int fill_num_name(char *fill_buff, parse_rec *obj_rec, word prev_adj)
{
  num_name_func(obj_rec,fill_buff,prev_adj);
  return 1;
}

/* $OPENn$, $ONn$, $LOCKEDn$: the state of noun n */
typedef enum { NS_OPEN, NS_ON, NS_LOCKED } noun_state;
static const struct {
  const char *prefix;
  noun_state state;
  const char *yes, *no;
} wordcode_noun_state[]={
  {"OPEN",NS_OPEN,"open","closed"},
  {"ON",NS_ON,"on","off"},
  {"LOCKED",NS_LOCKED,"locked","unlocked"},
  {NULL,NS_OPEN,NULL,NULL}
};

/* The first person, used when the runtime prints its own messages (or
   PURE_PROSUB is off): what irun_mode says, "I" or "you" */
static const struct {
  const char *name, *me, *you;
} wordcode_person[]={
  {"YOU$","I","you"}, {"ARE$","am","are"}, {"YOU_OBJ$","me","you"},
  {"YOUR$","my","your"}, {"YOU'RE$","i'm","you're"},
  {NULL,NULL,NULL}
};

/* The $word$s that say something about the noun (N), the object (O) or
   the actor (NAME), in the order wordcode_match() tries them. */
typedef enum { W_DOBJ, W_IOBJ, W_ACTOR } wordcode_who;
typedef enum { W_PRO, W_INDIR, W_IS, W_WAS, W_THE } wordcode_rule;
static const struct {
  const char *name;
  wordcode_who who;
  wordcode_rule rule;
} wordcode_obj[]={
  {"N_PRO$",W_DOBJ,W_PRO}, {"O_PRO$",W_IOBJ,W_PRO}, {"NAME_PRO$",W_ACTOR,W_PRO},
  {"N_INDIR$",W_DOBJ,W_INDIR}, {"O_INDIR$",W_IOBJ,W_INDIR},
  {"NAME_INDIR$",W_ACTOR,W_INDIR},
  {"N_IS$",W_DOBJ,W_IS}, {"O_IS$",W_IOBJ,W_IS}, {"NAME_IS$",W_ACTOR,W_IS},
  {"N_WAS$",W_DOBJ,W_WAS}, {"O_WAS$",W_IOBJ,W_WAS}, 
  {"NAME_WAS$",W_ACTOR,W_WAS},
  {"THE_N$",W_DOBJ,W_THE}, {"THE_O$",W_IOBJ,W_THE}, {"THE_NAME$",W_ACTOR,W_THE},
  {NULL,W_DOBJ,W_PRO}
};

static word just_seen_adj;  /* This determines if we just saw $adjective$; if so,
		      this is set to it, otherwise it is zero. See 
		      num_name_func above. */

/* Put the text for value val of variable, flag, attribute or property id
   in fill_buff; nothing if there is no such property.  Returns 1, for a
   match. */
static int fill_objattr(char *fill_buff, int dtype, int id, int val)
{
  if (id!=BAD_PROP)
    rstrncpy(fill_buff,get_objattr_str(dtype,id,val),FILL_SIZE);
  return 1;
}

static int wordcode_match(const char **pvarname,char *fill_buff,
			  int context,const char *pword) 
/* Check <*p*pvarname> for a match; put subs text in fill_buf
   <context> indicates who called us; this determines
      what substitutions are valid. See interp.h for possible
      values.  Move *p*pvarname after whatever is matched.
   <pword> contains the parse word when context is MSG_PARSE. */
/* $ forms: 
   $verb$, $noun$, $adjective$, $prep$, $object$, $name$, 
   $n_pro$, $o_pro$, $n_indir$, $o_indir$,
      $name_pro$, $name_indir$
   $n_is$, $o_is$, $name_is$ 
   $c_name$ 
   $n_was$, $o_was$, $name_was$
   $the_n$, $the_o$, $the_name$
   */
/* Also $STRn$, $FLAGn$, $ONn$, $OPENn$, $LOCKEDn$ */
/*  Support for FLAG, ON, OPEN, and LOCKED added by Mitch Mlinar */
/* Return 0 if no match, 1 if there is  */
{
  int hold_val, hold_id, i, obj;

  fill_buff[0]=0; /* By default, return "\0" string */
  if (match_str(pvarname,"STR")) { /* String variable */
    hold_id=extract_number(pvarname,num_userstr,'$');
    if (hold_id<1) return 0;    
    rstrncpy(fill_buff,userstr[hold_id-1],FILL_SIZE);
    return 1;
  }
  else if (match_str(pvarname,"VAR")) {
    hold_id=extract_number(pvarname,maxvar,'$');
    if (hold_id<0) return 0;
    return fill_objattr(fill_buff,AGT_VAR,hold_id,agt_var[hold_id]);
  } else if (match_str(pvarname,"FLAG")) {
    hold_id=extract_number(pvarname,maxflag,'$');
    if (hold_id<0) return 0;
    return fill_objattr(fill_buff,AGT_FLAG,hold_id,flag[hold_id]);
  } else if (match_str(pvarname,"ATTR")) {
    extract_prop_val(pvarname,&hold_id,&hold_val,0,'$');
    return fill_objattr(fill_buff,AGT_OBJFLAG,hold_id,hold_val);
  } else if (match_str(pvarname,"PROP")) {
    extract_prop_val(pvarname,&hold_id,&hold_val,1,'$');
    return fill_objattr(fill_buff,AGT_OBJPROP,hold_id,hold_val);
  }
  for(i=0;wordcode_noun_state[i].prefix!=NULL;i++) {
    rbool val=0;
    if (!match_str(pvarname,wordcode_noun_state[i].prefix)) continue;
    hold_val = extract_number(pvarname,maxnoun,'$');
    switch(wordcode_noun_state[i].state) {
    case NS_OPEN: val=it_open(hold_val); break;
    case NS_ON: val=it_on(hold_val); break;
    case NS_LOCKED: val=it_locked(hold_val,0); break;
    }
    return fill_str(fill_buff, val ? wordcode_noun_state[i].yes
		    : wordcode_noun_state[i].no);
  }

  if (context==MSG_PARSE) {
    /* The only special subsitution allowed is $word$. */
    if (match_str(pvarname,"WORD$")) {
      if (pword==NULL) fill_buff[0]=0;
      else rstrncpy(fill_buff,pword,FILL_SIZE);
      return 1;
    } else return 0;
  }

  if (context!=MSG_MAIN) {
    if (match_str(pvarname,"NOUN$"))
      return fill_num_name(fill_buff,dobj_rec,just_seen_adj);
    just_seen_adj=0; /* It doesn't matter. */
    if (match_str(pvarname,"VERB$")) 
      return fill_str(fill_buff,dict[realverb]);  /* auxsyn[vb][0] */ 
    if (match_str(pvarname,"OBJECT$"))
      return fill_num_name(fill_buff,iobj_rec,0);
    if (match_str(pvarname,"NAME$"))
      return fill_num_name(fill_buff,actor_rec,0);
    if (match_str(pvarname,"ADJECTIVE$")) {
      just_seen_adj=get_adj(dobj_rec,fill_buff);
      return 1;
    }
    if (match_str(pvarname,"PREP$")
	|| match_str(pvarname,"PREPOSITION$")) /* AGT 1.7 describe.pa4 */
      return fill_str(fill_buff,dict[prep]);
    for(i=0;wordcode_obj[i].name!=NULL;i++) {
      if (!match_str(pvarname,wordcode_obj[i].name)) continue;
      obj=(wordcode_obj[i].who==W_DOBJ) ? dobj
	: (wordcode_obj[i].who==W_IOBJ) ? iobj : actor;
      switch(wordcode_obj[i].rule) {
      case W_PRO: return fill_str(fill_buff,dict[it_pronoun(obj,0)]);
      case W_INDIR: return fill_str(fill_buff,dict[it_pronoun(obj,1)]);
      case W_IS:
	return fill_str(fill_buff,dict[ext_code[it_plur(obj) ? ware : wis]]);
      case W_WAS:
	return fill_str(fill_buff,dict[ext_code[it_plur(obj) ? wwere : wwas]]);
      case W_THE: theset(fill_buff,obj); return 1;
      }
    }
    if (match_str(pvarname,"THE_C$"))
      {theset(fill_buff,curr_creat_rec ? curr_creat_rec->obj : 0); return 1;}
    if (match_str(pvarname,"C_NAME$")) 
      return fill_num_name(fill_buff,curr_creat_rec,0);
    if (match_str(pvarname,"TIME$")) 
      {time_out(fill_buff,FILL_SIZE);return 1;}
  }

  if (builtin_text || !PURE_PROSUB)
    for(i=0;wordcode_person[i].name!=NULL;i++)
      if (match_str(pvarname,wordcode_person[i].name))
	return fill_str(fill_buff, irun_mode ? wordcode_person[i].me
			: wordcode_person[i].you);
  return 0;  /* Don't recognize $word$ */
}



typedef enum { CAP_NONE, CAP_ALL, CAP_FIRST } cap_state;

/* How the name of a $word$ variable is written, as its value will be */
static cap_state capstate(const char *varname)
{
  if (islower(varname[0])) return CAP_NONE; /* $word$ */
  if (islower(varname[1])) return CAP_FIRST; /* $Word$ */
  if (!isalpha(varname[1]) && varname[1]!=0 
      && islower(varname[2])) return CAP_FIRST;
  return CAP_ALL; /* $WORD$ */
}

/* Returns fill_buff (FILL_SIZE bytes) filled in, or NULL for no match */
static char *wordvar_match(char *fill_buff, const char **pvarname,
			   char match_type, int context, const char *pword)
     /* Match_type=='#' for variables, '$' for parsed words */
     /* Possible # forms: #VARn#, #CNTn# */ 
     /* See above for $ forms */ 
     /* Moves *pvarname to point after matched object */
{
  int i, hold_val, hold_prop;
  const char *start;

  start=*pvarname;
  if (match_type=='$') {
    i=wordcode_match(pvarname,fill_buff,context,pword);
    if (i==0) return NULL;
    /* Now need to fix capitalization */
    switch (capstate(start)) {
      case CAP_NONE:break; /* $word$ */
      case CAP_ALL:  /* $WORD$ */
	for(i=0;fill_buff[i]!='\0';i++) 
	  fill_buff[i]=toupper(fill_buff[i]);
	break;
      case CAP_FIRST: /* $Word$ */
	fill_buff[0]=toupper(fill_buff[0]);
	break;
      }
  } else {  /* So match type is '#' */
    if (match_str(pvarname,"VAR")) {
      hold_val=extract_number(pvarname,maxvar,'#');
      if (hold_val<0) return NULL;
      hold_val=agt_var[hold_val];
    } 
    else if (match_str(pvarname,"CNT")|| 
	     match_str(pvarname,"CTR")) {
      hold_val=extract_number(pvarname,maxcounter,'#');
      if (hold_val<0) return NULL;
      hold_val=cnt_val(agt_counter[hold_val]);
    }
    else if (match_str(pvarname,"PROP")) {
      extract_prop_val(pvarname,&hold_prop,&hold_val,1,'#');
      if (hold_prop==BAD_PROP) hold_val=0;
    }
    else
      return NULL;
    
   /* Now to convert hold_val into a string */ 
    snprintf(fill_buff,FILL_SIZE,"%d",hold_val);

  }
  return fill_buff;
}

static char  *format_line(const char *s,int context,const char *pword) 
/* Do $word$ substituations; return the result */
{
  char *t; /* The new string after all the substitutions. */
  int t_size; /* How much space has been allocated for it. */
  const char *p, *oldp;  /* Pointer to the original string */
  int i;
  char fill_buff[FILL_SIZE];
  char *fill_word, *q; /* Word used to fill in the blanks, and a pointer
			used to iterate through it*/
  char fill_type; /* '#'=#variable#, '$'=$word$ */

 /* Need to do subsitutions and also correct for tabs */
  t_size=200;
  t=rmalloc(t_size+FILL_SIZE+10);
  just_seen_adj=0;

 /* Note that I leave some margin here: t is 310 characters, but i will never 
    be allowed above around 200. This is to avoid having to put special 
    checking code throughout the following to make sure t isn't overrun */ 
  for(p=s,i=0;*p!='\0';p++) {
    if (i>=t_size) {
      t_size=i+100;
      t=rrealloc(t,t_size+FILL_SIZE+10);
    }
    if (!rspace(*p) && *p!='$') 
      just_seen_adj=0;
    if (*p=='$' || *p=='#')  {  
      /* Read in $word$ or #var# and do substitution */
      fill_type=*p;
      oldp=p++;  /* Save old value in case we are wrong and then 
		  increment p */
      fill_word=wordvar_match(fill_buff,&p,fill_type,context,pword);
      if (fill_word==NULL) {
        /*i.e. no match-- so just copy it verbatim */ 
	t[i++]=fill_type;
	just_seen_adj=0;
	p=oldp;   /* Go back and try again... */
      } else { /* Fill in word */
	p--;
	if (fill_word[0]=='\0') { /* Empty string */
	  /* We need to eliminate a 'double space' in this case */
	  if ( ( oldp==s || rspace(*(oldp-1)) ) && rspace(*(p+1))) 
	    p++;
	} else  /* Normal case */
	  for(q=fill_word;*q!='\0';)
	    t[i++]=*q++;
      }
    } /* End $/# matcher */
    else
      t[i++]=*p;
  } /* End scanning loop */

  if (!agt_is_magx() && i>0 && t[i-1]==' ') {
    /* For pre-Magx, delete trailing spaces */
    do 
      i--;
    while(i>0 && t[i]==' ');
    i++;    
  }
  t[i]=0;
  t=rrealloc(t,i+1);
  return t;
}

void raw_lineout(const char *s, rbool do_repl, int context, const char *pword)
{
  char *outstr;
  
  if (do_repl) {
    outstr=format_line(s,context,pword);
    writestr(outstr);
    rfree(outstr);
  } else
    writestr(s);
}


static void lineout(const char *s, rbool nl,int context,const char *pword)
{
  raw_lineout(s,1,context,pword);
  if (nl) writeln("");
  else writestr(" ");
}

static void gen_print_descr(descr_ptr dptr,rbool nl,
			    int context,const char *pword)
{
  int j;
  descr_line *txt;

  agt_textcolor(AGT_NORMAL);
  textbold=0;
  agt_par(1);
  txt=read_descr(dptr.start,dptr.size);
  if (txt!=NULL) 
    for(j=0;txt[j]!=NULL;j++)  
      lineout(txt[j], nl || (txt[j+1]!=NULL), context,pword);
  free_descr(txt);
  agt_par(0);
  agt_textcolor(AGT_NORMAL);
  textbold=0;
}

void print_descr(descr_ptr dptr,rbool nl)
{
  gen_print_descr(dptr,nl,MSG_DESC,NULL);
}

void quote(int msgnum)
{
  char **qptr;
  descr_line *txt;
  int i;
  int len;

  txt=read_descr(msg_ptr[msgnum-1].start, msg_ptr[msgnum-1].size);
  if (txt!=NULL) {
    for(len=0;txt[len]!=NULL;len++);
    qptr=rmalloc(len*sizeof(char*));
    for(i=0;i<len;i++)     
      qptr[i]=format_line(txt[i],MSG_DESC,NULL); 
    free_descr(txt);
    textbox(qptr,len,TB_BORDER|TB_CENTER);
    for(i=0;i<len;i++) rfree(qptr[i]);
    rfree(qptr);
  }
}


void msgout(int msgnum,rbool add_nl)
{
  print_descr(msg_ptr[msgnum-1],add_nl);
}


/* Fallback messages should always have msgid less than the original */
static const int stdmsg_fallback[SM_LAST-SM_LAST_OLD]={
#define FALLBACK(newmsg,oldmsg) [newmsg-SM_LAST_OLD-1]=oldmsg
  FALLBACK(SM_PUT_REFUSED,SM_PUT_ON_CREATURE),
  FALLBACK(SM_CANT_ENTER,SM_CANT_GO),
  FALLBACK(SM_CANT_EXIT,SM_CANT_GO),
  FALLBACK(SM_NO_ALL_AS_OBJECT,SM_NO_ALL),
  FALLBACK(SM_DROP_CANT,SM_PUT_NOT_A_NOUN),
  FALLBACK(SM_REMOVE_CANT,SM_PUT_NOT_A_NOUN),
  FALLBACK(SM_WEAR_CANT_MOVE,SM_PUT_CANT_MOVE),
  FALLBACK(SM_WEAR_CANT,SM_PUT_NOT_A_NOUN),
  FALLBACK(SM_COUNTERATTACK,SM_CREATURE_ATTACKS),
  FALLBACK(SM_THROW_NO_ROOM,SM_THROW_BOUNCES),
  FALLBACK(SM_ATTACK_WHAT,SM_SHOOT_NOT_CREATURE),
  FALLBACK(SM_UNLOCK_KEY_NOT_HERE,SM_UNLOCK_DONT_HAVE_KEY),
  FALLBACK(SM_LOCK_NO_KEY,SM_LOCK_BAD_PREP),
  FALLBACK(SM_TURN_ON_CANT,SM_LIGHT_CANT),
  FALLBACK(SM_TURN_OFF_CANT,SM_EXTINGUISH_CANT),
  FALLBACK(SM_TALK_TO_WHOM,SM_NO_NOUN),
  FALLBACK(SM_TALK_TO_ABSENT,SM_NOUN_NOT_HERE),
  FALLBACK(SM_REMOVE_NOT_WORN,SM_DONT_HAVE),
  FALLBACK(SM_NO_OBJECT,SM_CANT_DO_THAT),
  FALLBACK(SM_THROW_CANT_MOVE,SM_PUT_CANT_MOVE)
#undef FALLBACK
};

void gen_sysmsg(int msgid,const char *s,int context,const char *pword)
/* Prints either STANDARD message number <msgid> or default msg <s>;
   A <msgid> of 0 means there is no standard message counterpart.
   <context> determines what $$ substitutions are meaningful
   <parseword> gives the $pword$ substitution for MSG_PARSE messages 
   msgid 3 should probably *not* be redirected to avoid giving hints to
   the player as to what nouns exist in the game.
*/
{
  /* Use gamefile's redefined version of message? */
  rbool use_game_msg; 
  rbool nl; /* Should it be followed by a newline? */

  nl=1; /* By default, follow message with newline */

  /* The following msgids shouldn't be followed by newlines: */
  if (msgid==SM_PROMPT || msgid==SM_QUIT_ASK
      || (msgid>=SM_NUMBER_PROMPT && msgid<=SM_CLOSE_PAREN)
      || msgid==SM_EXITS)
    nl=0;

  if (DEBUG_SMSG) rprintf("\nSTD %d",msgid);
  
  use_game_msg=( (PURE_SYSMSG || s==NULL) 
		 && msgid!=0 && msgid<=num_errmsg
		 && err_ptr!=NULL );

  /* The Dutch runtime has its own standard messages */
  if (lang->sysmsg!=NULL) {
    const char *lang_s=lang->sysmsg(msgid);
    if (lang_s!=NULL) {
      s=lang_s;
      use_game_msg=0;
    }
  }

  if (use_game_msg) {
    /* Check for fall-back messages */
    if (err_ptr[msgid-1].size<=0 
	&& msgid>SM_LAST_OLD && msgid<=SM_LAST) {
      msgid=stdmsg_fallback[msgid-SM_LAST_OLD-1];
      if (DEBUG_SMSG) rprintf("==> %3d",msgid);
    }
    if (msgid!=0 && err_ptr[msgid-1].size>0) {
      if (DEBUG_SMSG) rprintf(" : From gamefile\n");
      gen_print_descr(err_ptr[msgid-1],nl,context,pword);
    } else use_game_msg=0;
  }
  
  if (DEBUG_SMSG && !use_game_msg) rprintf(" : Default\n");

  if (!use_game_msg) {
    /* Either the game doesn't redefine the message, or we're ignoring
       redefinitions */
    if (s==NULL) return;
    builtin_text=1;
    lineout(s,nl,context,pword);  
    builtin_text=0;
  }
}


void sysmsg(int msgid,const char *s)
{
  gen_sysmsg(msgid,s,MSG_RUN,NULL);
}


/* The word $verb$ prints */
void set_message_verb(word w)
{
  realverb=w;
}
