/*  language.c -- the English runtimes' words, and the choice of language */
/* See language.h. */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                        */
/* This is part of the source for AGiliTy: the (Mostly) Universal  */
/*       AGT Interpreter                                           */

#include "agility.h"
#include "interp.h"
#include "language.h"
#include "dutch.h"


/* ------------------------------------------------------------- */
/* Verblist is the  array of canonical forms of all the verbs    */
/* ------------------------------------------------------------- */
/* The following long string defines all the built in AGT verbs, in the 
   following format:  
  verb syn syn syn , prep prep ; next_verb ....
  except that if a verb takes no objects at all, it should be period
  terminated and if it is a metaverb it should be terminated by '!'. */
static const char verbdef[]= 
"north n. south s. east e. west w." 
"northeast ne. northwest nw. southeast se. southwest sw."
"up u. down d."
"enter in inside go&in go&into go&in&to get&in get&into get&in&to."
"exit leave out go&out get&out get&out&of. special."
"throw cast dump, at to in into across inside;"
"open , with; close shut; lock, with; unlock, with;"
"look l. examine x ex check inspect look&at look&in;"
"change_locations change_location;"
"read; eat; drink; score! attack kill fight hit, with;"
"wait z. yell shout scream."
"put place, in with inside into near behind over under on;"
"quit q! tell talk talk&to talk&with, to about;"
"inventory inv i. get take pick pick&up; ask, about for;"
"turn, on off; push touch press, with; pull; play;"
"list. show, to; drop;"
"listexit listexits list_exits list&exits show&exits."
"brief! verbose! save! restore!"
"light; extinguish ext put&out; fire shoot, at with;"
"help h. wear put&on; remove take&off;"
"script script&on! unscript script&off! magic_word. view; after."
"instructions ins!"   /* INSTRUCTIONS is "1.83 only" */
/* The following are not defined in the original AGT */
"again g. restart! oops; undo. notify!"
"listexit_on listexit&on listexits&on!"
"listexit_off listexit&off listexits&off!"
"agildebug agtdebug! log! logoff log&off log&close! replay!"
"replay_step replay&step! menu! replay_fast replay&fast."
"sound sound_on sound&on! sound_off sound&off! introduction intro!"
"dir_addr.";

/* 1.83: Removes listexit; adds instructions after remove. */

/* Then come the dummy verbs */
/* Dummy verb n ==> n-55     105,122
    Dummy_verb1...Dummy_Verb50        */	      
 	 
/* Possible extension to verb definitons (not implemented): 
   If it _requires_ a prep, use : ? 
   If it takes a prep and no dobj, use | ? 
*/

/* These are alternative (that is, non-canonical) forms of verbs that
   were present in the original AGT interpreters.  They have the property
   that they have no effect if used in a dummy_verb declaration. */
/* Their dictionary indices are stored in old_agt_verb, which is 
   initialized by reinit_dict. */
/* PICK, GO */
static const char *const old_verb_str[]={
  "n","s","e","w","ne","nw","se","sw","u","d","in","inside","leave",
  "cast","dump","shut","l","ex","inspect","check","kill","fight","hit",
  "shout","scream","place","q","talk","i","take","touch","ext",
  "shoot","h","ins",NULL};	      

/* The following should not be changed without also changing the
   wtype enum statement in interp.h to match */
static const char *const ext_voc[]=     
{"the","my","a","an",  /* These 4 are ignored in canonical AGT */
    "then",".",";","and", "," , "its", "all","undo", "look","g",
    "pick","go","exits","talk","take","door","again","but","except",
   "scene","everything","listexit","listexits","close",
   "verb","noun","adjective","prep","object","name","step",
   " any","either","both","everyone","everybody",
   "he","she","it","they","him","her","them","is","are","oops",
   "was","were","scream",
 /* Everything between 'in' and 'about' should be a preposition */
   "in","out", "into","at","to","across","inside","with","near","for",
   "of","behind", "beside", "on", "off", "under", "from","through",
   "toward", "towards", "between", "around", "upon", "thru", 
   "by", "over", "up", "down", 
   "about"};
typedef char ext_voc_size_check[(sizeof ext_voc/sizeof ext_voc[0])
				==wabout+1 ? 1 : -1];
 /* 'about' must be the last element of this list */

/* For LISTEXIT; exitname[] (gamedata.c) has the short forms */
static const char *const directions[NUM_DIRS]={
  "north","south","east","west",
  "northeast","northwest","southeast","southwest",
  "up","down","in","out"};

/* By runtime_str_id */
static const char *const strs[RS_COUNT]={
  [RS_AS_YOU_WISH]="As you wish...",
  [RS_DO_YOU_MEAN]="Do you mean",
  [RS_COMMA_OR]=", or",
  [RS_OR]=" or",
  [RS_THE]=" the ",
  [RS_YES_OR_NO]="Please answer <y>es or <n>o. ",
  [RS_END_ASK]=NULL
};

const runtime_lang english_lang={
  .verbdef=verbdef,
  .num_extra_verbs=0,
  .extra_verb=NULL,
  .old_verb_str=old_verb_str,
  .voc=ext_voc,
  .directions=directions,
  .strs=strs,
  .yes_key='y',
  .quit_key='q',
  .abbreviations=1,
  .sysmsg=NULL,
  .print_score=NULL,
  .fix_command=NULL
};

const runtime_lang *lang=&english_lang;

void set_language(rbool dutch)
{
  dutch_agt=dutch;
  lang=dutch ? &dutch_lang : &english_lang;
}

/* The string for id in the game's runtime language, or the English one if
   it has none */
const char *runtime_str(runtime_str_id id)
{
  return (lang->strs[id]!=NULL) ? lang->strs[id] : english_lang.strs[id];
}
