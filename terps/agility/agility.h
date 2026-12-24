/*  agility.h-- Header for all AGiliTy files.             */
/* Copyright (C) 1996-99,2001  Robert Masenten          */
/* 
    This program is free software; you can redistribute it and/or modify
    it under the terms of version 2 of the GNU General Public License 
    as published by the Free Software Foundation.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  
    USA 
*/
/*                                                        */
/* This is part of the source for both AGiliTy: the (Mostly) Universal */
/*       AGT Interpreter and for the Magx adventure game compiler.    */

#ifndef AGILITY_H
#define AGILITY_H

/* This indicates the AGiliTy version code for the current version. */
/*  0=0.8.7 and the numbers are assigned sequentially from there.
    1=0.8.8
    2=1.0
    (pre-0.8.7 versions of AGiliTy don't have version codes) */
/* Don't touch this unless you know exactly what you're doing. */
#define AGIL_VERID 3

/*
    This is the master header file for all of the AGT stuff.
      It includes the global variables, the data types, etc.
      (everything that is read in from the game file).
    Variables not read in from the game file but used internally
      by the AGiliTy interpreter are declared in interp.h.
*/

/* Headers used by by all of the modules or by this header file */
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* For strcasecmp() and strncasecemp(). */
#include <strings.h>

/* Platform-specific configuration info */
#include "config.h"

/* The variables below are defined in globals.c, unless they say otherwise */


/* ------------------------------------------------------------------- */
/* DEFINITIONS OF SPECIAL DATA TYPES 				       */
/* These should by platform-independent.                               */
/* ------------------------------------------------------------------- */


/* General data types */
typedef unsigned char uchar;
typedef signed char schar;
typedef short integer;  /* Should be a 16+-bit signed numeric type */
                        /* For technical reasons, it must be big enough to
			   hold a value of type word (see below) */
/* At least 32 bits and unsigned: the AGX index records and the Master's
   Edition room flag and picture bit sets.  Unsigned long, so 64 bits on
   LP64 hosts, where agxfile.c's offset+size>fsize check cannot wrap. */
typedef unsigned long agt_ulong;
typedef uchar rbool;

#define WORD_LENG 25

/* Game-specific data type */
typedef char tline[81]; /* Both of these must include terminating null */
typedef char words[WORD_LENG]; /* ...23 in classic, 16 in master's */
typedef short word;     /* A pointer into the dictionary */
typedef short slist; /* Index into synlist marking beginning of this 
			synonym list.  [SYNCNT] 
			list of word pointers -- eg synonyms */
typedef char *descr_line; /* This is the type used to return descriptions.
			     They are actually returned as an array of
			     pointers to char, one for each line.
			     It is NULL terminated. */
typedef char *filename;  /* Datatype used for picture, sound, etc. names*/


typedef enum {fNONE,
              fDA1,fDA2,fDA3,fDA4,fDA5,fDA6,fDSS,
	      fOPT,fTTL,
	      fSAV,fSCR,fLOG,
	      fAGX,fINS,fVOC,fCFG} filetype;


/* ------------------------------------------------------------------- */
/* GLOBAL FLAGS                                                        */
/* Many of the following should be made into command line options      */
/* ------------------------------------------------------------------- */


/* The following are defaults that can be overridden from the command line */
/* The real variable has the name without the "def_"  */

#define def_DIAG 0   /* Print out diagnostic data? */
#define def_interp_arg 1  /* Decipher arguments to opcodes? */
#define def_debug_da1 0  /* used to analyse .DA1 files */
#define def_RAW_CMD_OUT 0  /*Print CMDs out raw, undecoded; sometimes useful
			when trying to understand new gamefile version */ 
#define def_ERR_LEVEL 2    /* Level of error reporting. */
                   /* 0== almost none */
                   /* 1== Report possibly serious conditions */
		   /* 2== Report any fall from perfection */


/* ------------------------------------------------------------------- */
/* DEFINES OF GLOBAL PARAMETERS                                        */
/* ------------------------------------------------------------------- */

#define FORMAT_CODE 0xFF  /* Character used for special formatting codes:
			     --in 1.8x games, it designates bold
			     --in AGX+ games, it will prefix format codes
			     --otherwise it designates black (replacing
			     0, which has obvious problems) */
#define LAST_TEXTCODE 8  /* Last ascii code to be used for text attributes */


#define MAX_PIX 31
#define MAX_FLAG_NOUN 31


/* The player as a location: things carried are at LOC_PLAYER (which is
   also "the player" or "self" as an object), things worn at LOC_WORN. */
#define LOC_PLAYER 1
#define LOC_WORN 1000

#define OLD_VERB 59    /* Number of built in verbs in original interpreters-- 
			  this number includes ANY, which is verb 0. */
#define DIR_ADDR_CODE VERB_DIR_ADDR  /* Verb ID used for direct address */
#define AUX_VERB 18    /* Additional verbs supported by the interpreter */
#define BASE_VERB (OLD_VERB+AUX_VERB)  /* Total number of built-in verbs */
/* A game file lists AGT_DUMMY_VERBS dummy verbs (Amiga AGT
   AM_AGT_DUMMY_VERBS) and, from the Master's Edition on, AGT_SUBROUTINES
   subroutines */
#define AGT_DUMMY_VERBS 50
#define AM_AGT_DUMMY_VERBS 48
#define AGT_SUBROUTINES 15
#define DUMB_VERB (DVERB+MAX_SUB)  /* Number of dummy verbs and subroutines */
#define TOTAL_VERB (BASE_VERB+DUMB_VERB)  /* Total count of verbs */

/* The built-in verbs, numbered as verbdef[] (language.c) lists them;
   0 is ANY.  The first OLD_VERB-1 are the original interpreters' own. */
typedef enum {
  VERB_ANY, VERB_NORTH, VERB_SOUTH, VERB_EAST, VERB_WEST, VERB_NORTHEAST,
  VERB_NORTHWEST, VERB_SOUTHEAST, VERB_SOUTHWEST, VERB_UP, VERB_DOWN,
  VERB_ENTER, VERB_EXIT, VERB_SPECIAL, VERB_THROW, VERB_OPEN, VERB_CLOSE,
  VERB_LOCK, VERB_UNLOCK, VERB_LOOK, VERB_EXAMINE, VERB_CHANGE_LOCATIONS,
  VERB_READ, VERB_EAT, VERB_DRINK, VERB_SCORE, VERB_ATTACK, VERB_WAIT,
  VERB_YELL, VERB_PUT, VERB_QUIT, VERB_TELL, VERB_INVENTORY, VERB_GET,
  VERB_ASK, VERB_TURN, VERB_PUSH, VERB_PULL, VERB_PLAY, VERB_LIST, VERB_SHOW,
  VERB_DROP, VERB_LISTEXIT, VERB_BRIEF, VERB_VERBOSE, VERB_SAVE, VERB_RESTORE,
  VERB_LIGHT, VERB_EXTINGUISH, VERB_FIRE, VERB_HELP, VERB_WEAR, VERB_REMOVE,
  VERB_SCRIPT, VERB_UNSCRIPT, VERB_MAGIC_WORD, VERB_VIEW, VERB_AFTER,
  VERB_INSTRUCTIONS, VERB_AGAIN, VERB_RESTART, VERB_OOPS, VERB_UNDO,
  VERB_NOTIFY, VERB_LISTEXIT_ON, VERB_LISTEXIT_OFF, VERB_AGILDEBUG, VERB_LOG,
  VERB_LOGOFF, VERB_REPLAY, VERB_REPLAY_STEP, VERB_MENU, VERB_REPLAY_FAST,
  VERB_SOUND_ON, VERB_SOUND_OFF, VERB_INTRODUCTION, VERB_DIR_ADDR
} verb_id;

enum { GENDER_THING=0, GENDER_WOMAN=1, GENDER_MAN=2 };

/* A room's exits: path[d] leads the way of the direction verb
   VERB_NORTH+d, north through exit, and path[DIR_SPECIAL] is SPECIAL */
#define NUM_DIRS 12
#define DIR_ENTER (VERB_ENTER-VERB_NORTH)
#define DIR_EXIT (VERB_EXIT-VERB_NORTH)
#define DIR_SPECIAL (VERB_SPECIAL-VERB_NORTH)


/* The following numbers refer to the ideal code we are translating into,
   not the parameters for the actual data file we're reading. */
#define MAX_COND 143     /* Last condition token id */
#define START_ACT 1000  /* First action code */
#define PREWIN_ACT 1161 /* Last action code before WinGame */
#define WIN_ACT 2000    /* Value of WinGame opcode */
#define END_ACT (WIN_ACT+2)  /* Lowest command-terminating action code */
#define MAX_ACT (WIN_ACT+4)  /* Highest action code */

/* The tokens by name: COND_AtLocation ... COND_CanGo, ACT_GoToRoom ...
   ACT_MoveInDirection, ACT_WinGame ... ACT_DoneWithTurn. */
#include "opcodes.h"

/* Note: the following values are used by Magx internally:
   3000-- Used to mark 'no entry' in the opcode hash table.
   8000-- Used for NEXT
   8001-- Used for PREV
 */

#define MAX_TOKEN_ID 250   /* Upper limit on legal (raw) token values
			      read from AGT files. Doesn't need to be exact. */

/* Number of built in properties and attributes. */
#define NUM_PROP 14
#define NUM_ATTR 26
/* A game may set proplist[0..NUM_WPROP-1], attrlist[0..NUM_WATTR-1] and
   attrlist[ATTR_SEEN] (gamedata.c); the rest are read-only. */
#define NUM_WPROP 6
#define NUM_WATTR 6
#define ATTR_SEEN 24




/* --------------------------------------------------------------------- */
/* DATA STRUCTURE DEFINITIONS                                            */
/*                                                                       */
/* All of the internal data structures used to store the contents of the */
/*   game file                                                           */
/* --------------------------------------------------------------------- */

/* First, pointers to game descriptions */
/*    start and size may be measured in units of characters or in units */
/*    of tline  */
typedef struct { 
  long start;
  long size;
} descr_ptr;


/* Entries in the opcode tables:  the name of the opcode, the number of
   arguments, and the types of those arguments */
typedef struct {
  char *opcode;
  integer argnum;
  integer arg1,arg2;
} opdef;  /* Opcode table entry */


/* ROOMS */
typedef struct {
  const char *name;  /* [31] */
  agt_ulong flag_noun_bits,PIX_bits;  /* Master's Ed. only */
  slist replacing_word;  /* List of words to be replaced */
  word replace_word;   /* Word that does replacing */
  word autoverb;     /* Verb automatically executed on entry to room */
  integer path[NUM_DIRS+1];
  integer key;
  integer contents;   /* Used internally by the interpreter; not read in
			 from the game file */
  integer points;
  integer light;  /* Object that lights room; 0=none needed, 1=any */
  integer pict,initdesc;
  integer oclass;
  rbool seen, locked_door;
  rbool end, win, killplayer;
  rbool unused; /* True if this room entry is unused */
} room_rec;


/* NOUNS */
typedef struct {
  const char *shortdesc; /* tline */
  const char *position; 
         /* 23 characters in position for classic ed, 31 for ME */
  const char *initpos; /*Starting value of position;used for RESTART/RESTORE*/
  int scratch;  /* Scratch space for use by various parser routines. */
  slist syns;   /* List of synonyms */
  word name, adj;
  word related_name;  /* Word that should appear on menu when this noun
			  is in scope */
  word pos_prep, pos_name;   /* Used internally by the interpreter */
                       /* pos_prep==-1 means use noun.position */
  integer nearby_noun; /* Noun this noun is behind */
  integer num_shots;
  integer points;
  integer weight, size;
  integer key;
  integer initdesc,pict;
  integer location;    /* 1=carried, 1000=worn */
  integer contents, next;   /* Used internally by the interpreter; not read in
		     from the game file */
  integer oclass;
  integer flagnum; /* Number of associated flag + 1. 0=no flag. */
  rbool scope;   /* Used internally by the interpreter */
  rbool isglobal; /* True if global object */
  uchar plural;
  rbool something_pos_near_noun;  /* Anybody behind us? */
  rbool has_syns;
  rbool pushable, pullable, turnable, playable, readable;
  rbool on, closable, open, lockable, locked, edible, wearable;
  rbool drinkable, poisonous, movable, light;
  rbool shootable;
  rbool win;
  rbool unused; /* True if this noun entry is unused */
  rbool seen;  /* True if this noun has been seen by the player */
  rbool proper;  /* True if noun's name is to be treated as proper noun. */
} noun_rec;


/* CREATURES */
typedef struct {
  const char *shortdesc; /* tline */
  int scratch;  /* Scratch space for use by various parser routines. */
  slist syns;
  word name;
  word adj;
  integer location;
  integer contents, next;   /* Used internally by the interpreter; not read in
			       from the game file */
  integer weapon;  /* Killed by this */
  integer points;
  integer counter;  /* How many times has player been nasty to it? */
  integer threshold, timethresh, timecounter;
  integer pict,initdesc;
  integer oclass;
  integer flagnum; /* Number of associated flag + 1. 0=no flag. */
  rbool scope; /* Used internally by the interpreter */
  rbool isglobal; /* True if global object */
  rbool has_syns;
  rbool groupmemb;
  rbool hostile;
  uchar gender;  /* GENDER_ */
  rbool unused; /* True if this creature entry is unused */
  rbool seen;  /* True if this creature has been seen by the player */
  rbool proper; /* True if this creature's name is to be treated as a proper
		   noun (i.e. not prepended with "the") */
} creat_rec;

/* These records are used to hold reference information for
   user-defined flags and properties */
/* These give the base index offset in objflag/objprop of each flag/prop
 for rooms, nouns, and creatures.  The flag record also contains the 
 bit offset in the given byte. */
/* This approach allows for a single property to be located in different
   places for each of the three types of objects. */
/* A value of -1 for any of the three fields indicates that this
   property doesn't exist for the given type of object. */

typedef struct {
  long r,n,c;   
  long str_cnt;  /* values from 0..(str_cnt-1) have assoc strings */
  long str_list; /* Index into propstr[] array */
} propdef_rec;

typedef struct {
  long r,n,c;
  char rbit,nbit,cbit;
  const char *ystr, *nstr; /* Yes and no strings */
} attrdef_rec;

typedef struct {
  long str_cnt;
  long str_list;
} vardef_rec;


typedef struct {
  const char *ystr, *nstr;
} flagdef_rec;

/*  Metacommand headers and a pointer to the actual sequence of tokens
    to execute if the metacommand is run. */
typedef struct {  
  integer actor;  /* The actor's object number, or one of the
		       CMD_ACTOR_ codes below.  It is multiplied by
		       negative one for redirected commands */
  /* 0 in any of the following word variables denotes ANY;
     -1 denotes <*none*> and will only occur in Magx-generated files.
     (verbcmd cannot be equal to -1).  Support for -1 is still experimental */
  word verbcmd, nouncmd, objcmd, prep;  /* prep only in ME games */
  word noun_adj, obj_adj;  /* Adjectives for noun and obj; not
			      supported in original AGT games */
  integer noun_obj, obj_obj; /* Actual object numbers, 
				or 0 if none specified */
  integer *data; /* MaxSizeCommand */
  integer cmdsize; /* Number of commands */
/*  integer ptr; */ /* In ME games-- see below for replacement */
} cmd_rec;

/* cmd_rec.actor below the first creature, and scan_metacommand()'s
   m_actor when it scans for ANYBODY */
enum { CMD_ACTOR_PLAYER=1,     /* no explicit actor */
       CMD_ACTOR_ANYBODY=2,
       CMD_ACTOR_EVERYBODY=3 };


/* FRS=file record size; these are the sizes to be allocated to the buffer
   used to read in the various records from the files; they should be at
   least as big as the worst case scenario. */
#define FRS_ROOM 220
#define FRS_NOUN 310
#define FRS_CREAT 240
#define FRS_CMD 150


/* This is the record used to hold menu information for verbs */
typedef struct {  /*verb menu entry */
  word verb; /* Verb word */
  word prep; /* Associated preposition */
  short objnum; /* Number of objects */
} verbentry_rec;




/* This is the data type used to hold information about
   built-in attributes and properties */
typedef struct {
  char *name; /* Property name. */
  int room,noun,creature; /* Offsets for the various object types. */
} prop_struct;


/* The following data structure is used to store info on fields of a struct 
   that may need to be read from/written to a file. */
/* They are used by both the AGX and the Savefile routines */
/* They should be organized in ftype==0 terminated arrays,
   in the order they occur in the file (the file is assumed to have 
   no padding, so we don't need file offsets: they can be computed) */
/* The following is used for both global variables and fields in
   structures. For global variables, ptr is set to point at the variable
   and offset is 0. For fields, offset is set to the offset of the field
   in the structure and ptr is set internally */
typedef struct {
  int ftype; /* Type in file */
  int dtype; /* Data type of field in memory; often ignored */
  void *ptr;   /* Pointer to variable */
  size_t offset; /* Offset of field in structure */ 
} file_info;


/* This contains all of the information needed to find files. */
typedef struct {
  char *gamename;   /* Name as entered by user */
  char *shortname;  /* The filename w/o extension; the folder stays in it */
  char *ext;        /* The preexisting extension */
  filetype ft;      /* The filetype corresponding to ext */
} file_context_rec;

typedef file_context_rec *fc_type;


/* ------------------------------------------------------------------- */
/* GLOBAL VARIABLES                                                    */
/* ------------------------------------------------------------------- */

/* ------------------------------------------------------------------- */
/* Flags used internally by the interpreter and reading routines */

extern uchar DIAG, interp_arg, debug_da1, RAW_CMD_OUT;
extern int ERR_LEVEL;

extern rbool agx_file;  /* Are we reading an AGX file? */
extern rbool dutch_agt; /* Dutch-translated runtime (see
			   language.h); set by set_language() */
extern rbool have_opt;      /* Do we have an OPT file? */
extern rbool skip_descr; /* Causes read_filerec() to skip over description
			   pointers without actually reading them in.
			   Used to support RESTORE for multi-part games
			   such as Klaustrophobia */
extern rbool no_auxsyn; /* Prevents building of auxsyn and preplist 
		  synonym lists; used by agt2agx. */


extern rbool BATCH_MODE, make_test;
/* These indicates we are in testing mode: 
     -- The random number generator should be set to a standard state.
     -- Automatically send output to <gamename>.scr
     -- Automatically read/write input from <gamename>.log
      (depending on whether we are in BATCH_MODE or make_test mode,
      respectivly).
*/


/* ------------------------------------------------------------------- */
/* Flags reflecting game version and configuration */

extern rbool have_meta; /* Do we have any metacommands? */
extern rbool debug_mode, freeze_mode, milltime_mode, bold_mode;
extern uchar score_mode, statusmode;  /* score_mode: see print_score() */
/* statusmode: what the right of the status line shows.  These are the
   Master's Edition codes; agtread.c translates the 1.8x ones. */
enum { STATUS_SCORE_MOVES=0, STATUS_SCORE_TIME=1, STATUS_MOVES=2,
       STATUS_TIME=3,
       STATUS_NONE=4,  /* 'Trinity style': room name only */
       STATUS_SCORE=5 };
extern rbool intro_first;
extern rbool box_title;
extern rbool mars_fix;
extern rbool fix_ascii_flag;  /* Translate IBM characters? 
			       Defaults to fix_ascii in config.h */
extern rbool dbg_nomsg;  /* Causes printing of <msg> arguments by
			   debug disassembler to be supressed */

extern rbool irun_mode;  /* If true, all messages will be in 1st person */
extern rbool verboseflag;

extern int font_status; /* 0=unknown; 1=force fixed font,
			   2=allow proportional font. */


/*   The following are AGT 'purity' flags; they turn off features of
   my interpreter that are not fully consistent with the original AGT
   and so could break some games. Some of these are trivial improvements;
   some are more radical and should be used with caution. Several are
   only useful if a game was designed with them in mind.
     In all cases, setting the flag to 1 more closely follows the
   behavior of the original interpreters.
     WARNING: Many of these haven't been tested extensively in the
   non-default state.
     X(name, default, undecided) for each, in no particular order.
   undecided is 1 if init_converter_flags() leaves the flag at 2, for the
   game's config file to settle or to go into the AGX file as it is.
   The words that set the flags in a CFG file are in cfg_flags
   (auxfile.c); PURE_INPUT, PURE_TONE and PURE_DOT, which only the
   interpreter has, are in interp.h. */
#define PURE_FLAGS(X)                                                        \
  /* For ME questions, requires that AND-separated answers be in the same    \
     order in the player's answer as they are in the game file. According    \
     to the AGT documentation, AND should ignore the order, but the          \
     original AGT interpreters (at least the one I've tested) don't          \
     conform to this. */                                                     \
  X(PURE_ANSWER, 0, 1)                                                       \
  /* Set to 0 causes time to always be increased by delta_time rather        \
     than by a random amount between 0 and delta_time. Only really of any    \
     use to a game author who wanted to write a game explicitly for          \
     AGiliTy. */                                                             \
  X(PURE_TIME, 1, 1)                                                         \
  /* Increment the turn counter for each noun in a chain of <noun> AND       \
     <noun> AND ... If 0, the turn counter will only be incremented by       \
     one in such a case. (need to do something about metacommands, as        \
     well...) */                                                             \
  X(PURE_AND, 1, 1)                                                          \
  /* If set, ANY and AFTER commands are run even if you type in a            \
     metaverb (SAVE, RESTORE,... that is, any verb that doesn't cause        \
     time to pass). Verb specific metacommands are _always_ run. */          \
  X(PURE_METAVERB, 1, 1)                                                     \
  /* If 0, the interpreter will print out room names before room             \
     descriptions even for pre-ME games */                                   \
  X(PURE_ROOMTITLE, 1, 1)                                                    \
  /* Treats synonyms as nouns when parsing: that is, they must show up       \
     only as the last word and they have the same priority as noun           \
     matches during disambiguation. If this is 0, then synonyms can          \
     appear anywhere in the name the player types in but are still           \
     disambiguated as nouns. */                                              \
  X(PURE_SYN, 0, 1)                                                          \
  /* _Requires_ a noun to end a word. This is only imperfectly supported:    \
     if there are no other possible matches the parser will take the         \
     adjective-only one anyhow.  Frankly, I can't think of any reason to     \
     set this to 1, but it's included for completeness sake (and for any     \
     AGT Purists out there :-) ) */                                          \
  X(PURE_NOUN, 0, 1)                                                         \
  /* Picks noun/syn-matches over pure adj matches when disambiguating.       \
     This is redundant if PURE_NOUN=1 since in that case pure adjective      \
     matches will be rejected anyhow. */                                     \
  X(PURE_ADJ, 1, 1)                                                          \
  /* If set, the player can run dummy verbs     in the game by typing        \
     'dummy_verb3'; otherwise, this will produce an error message */         \
  X(PURE_DUMMY, 0, 1)                                                        \
  /* If set, the player can run subroutines from the parse line by typing    \
     (e.g.) 'subroutine4' (yes, the original AGT interpreters actually       \
     allow this). If cleared, this cheat isn't available */                  \
  X(PURE_SUBNAME, 0, 1)                                                      \
  /* If clear, then $you$ substitutions are done everywhere $$               \
     substitutions are, even in messages written by the game author. If      \
     set, these substitutions are only made in internal game messages */     \
  X(PURE_PROSUB, 0, 1)                                                       \
  /* =0 Will allow you to leave a room with a hostile creature if you go     \
     back the way you came */                                                \
  X(PURE_HOSTILE, 1, 1)                                                      \
  /* =0 will cause the parser to expand ALL */                               \
  X(PURE_ALL, 1, 1)                                                          \
  /* =0 will cause intelligent disambiguation */                             \
  X(PURE_DISAMBIG, 1, 1)                                                     \
  /* =0 will prevent the player from picking things up in a room with a      \
     hostile creature */                                                     \
  X(PURE_GETHOSTILE, 1, 1)                                                   \
  /* =0 prevents [providing light] messages from being shown */              \
  X(PURE_OBJ_DESC, 1, 0)                                                     \
  /* =1 means no GAME ERROR messages will be printed out */                  \
  X(PURE_ERROR, 1, 0)                                                        \
  /* =0 eliminates size/weight limits on how many things the player can      \
     wear or carry. (But it's still impossible to pick things up that are    \
     in themselves larger than the player's capacity) */                     \
  X(PURE_SIZE, 1, 0)                                                         \
  /* =0 prints error messages if the player uses a built in verb with an     \
     extra object. (e.g. YELL CHAIR). Otherwise, the extra object will       \
     just be ignored. */                                                     \
  X(PURE_GRAMMAR, 1, 0)                                                      \
  /* =0 causes AGiliTy to always use the default messages even if the        \
     game file has its own standard error messages. */                       \
  X(PURE_SYSMSG, 1, 0)                                                       \
  /* =0 causes LOOK and other end-of-turn events to happen *before* AFTER    \
     commands run. */                                                        \
  X(PURE_AFTER, 1, 0)                                                        \
  /* Don't automatically treat creatures as proper nouns */                  \
  X(PURE_PROPER, 1, 0)                                                       \
  /* AGT 1.83-style two-cycle metacommand execution. */                      \
  X(TWO_CYCLE, 0, 0)                                                         \
  /* Load even if the version is wrong. */                                   \
  X(FORCE_VERSION, 0, 0)

#define X(name, value, undecided) extern rbool name;
PURE_FLAGS(X)
#undef X

/* ------------------------------------------------------------------- */
/*  Variables containing limits and counts of objects  */

extern integer FLAG_NUM, CNT_NUM, VAR_NUM;  /* (255, 50, 50) */
extern integer MAX_USTR;  /* Maximum number of user strings (25)  */
extern integer MAX_SUB;   /* Number of subroutines (AGT_SUBROUTINES) */
extern integer DVERB;     /* Number of real dummy_verbs (AGT_DUMMY_VERBS,
			     more in Dutch games) */
extern integer NUM_ERR;  /* For ME is 185 */

/* Number of objflags and objprops for each type of object */
/*  The flag counts are for groups of 8 flags. */
extern integer num_rflags, num_nflags, num_cflags; 
extern integer num_rprops, num_nprops, num_cprops;
extern integer oprop_cnt, oflag_cnt; /* Size of flag and property tables */

extern integer maxroom, maxnoun, maxcreat;
extern long MaxQuestion;
extern integer first_room, first_noun, first_creat, last_obj;

/* How many rooms, nouns and creatures the game has. A damaged file can make
   these negative; wrap them in rangefix() where that matters. */
static inline int room_count(void) { return maxroom-first_room+1; }
static inline int noun_count(void) { return maxnoun-first_noun+1; }
static inline int creat_count(void) { return maxcreat-first_creat+1; }
extern long last_message, last_cmd;
extern long numglobal; /* Number of global nouns */
extern long maxpict, maxpix, maxfont, maxsong;
extern long num_prep; /* Number of user-defined prepositions */
extern int num_auxcomb;
extern int num_comb;

extern integer exitmsg_base; /* Number added to messages used as 
			 "illegal direction" messages */


/* ------------------------------------------------------------------- */
/*   Miscellaneous other variables read in from the game file */

extern integer start_room, treas_room, resurrect_room, max_lives;
extern long max_score;
extern integer start_time, delta_time;

/* ver contains the size of the game, aver indicates its version */
/*  See the #define's below for details */
/* How the title screen is shown */
typedef enum {
  TITLE_STILL,     /* All at once */
  TITLE_COSMOS97,  /* Cosmoserve 97: its interpreter typed the title out
		      letter by letter (GAGT_COSMOS97_TITLE, os_glk_cosmos97.h) */
  TITLE_CREDITS    /* Shades of Gray: its interpreters printed the names in
		      title_credit[] into the box one at a time */
} title_anim_t;

/* Text read_ttl() put into the title for a TITLE_CREDITS title, in the
   order it is to appear: row counted from the first line after COLORS,
   column from the start of the line. */
typedef struct {
  int row, col;
  const char *text;
} title_credit_t;
#define MAX_TITLE_CREDITS 8
extern int ver,aver;  /* ver: 0=unknown, 1=small, 2=big, 4=masters1.5 */
extern title_anim_t title_anim;  /* How to show the title */
extern int title_tail;  /* How the original runner ends the title */
extern title_credit_t title_credit[MAX_TITLE_CREDITS];
extern int title_credits;  /* Entries used in title_credit */
/* read_ttl() sets these four. */
extern long game_sig; /* 2-byte quantity used to identify game files */
                   /* (It's declared long to avoid overflow problems when
		      computing it) */
extern int vm_size;  /* Size of verb menu */ 

extern int min_ver;  /* Lowest version of AGiliTy this will run on. */

/* ------------------------------------------------------------------- */
/*  Miscellaneous Game Data Structures */

/* All of the following are allocated dynamically */
extern room_rec *room; /* [MAX_ROOM]; */
extern creat_rec *creature; /* [MAX_CREAT]; */
extern noun_rec *noun; /* [MAX_NOUN]; */
extern cmd_rec *command;

extern unsigned char *objflag; 
extern long *objprop;

/* Next we have tables linking abstract flag/property values to
   the indices with the objflag/objprop arrays. */
extern attrdef_rec *attrtable; 
extern propdef_rec *proptable;
extern vardef_rec *vartable; /* For itemized variables */
extern flagdef_rec *flagtable;

/* Output strings associated with various property values. */
/*    See propdef_rec */
extern char **propstr;
extern long propstr_size;

extern tline *userstr; /*[MAX_USTR];*/
extern word *sub_name;  /* [MAX_SUB] Dictionary id's of all subroutines */

/* Verb information */
extern verbentry_rec *verbinfo; /* Verb information */
extern short *verbptr,*verbend; /* [TOTAL_VERB] */
extern slist *synlist;  /* [MAX_VERBS+1];*/
extern slist *comblist; /* Global combination list */
extern word *old_agt_verb; /* List of non-canonical verb synonyms in the
			      original AGT; these are not allowed to be
			      expanded as dummy verbs. */


extern slist *userprep; /* Array of user-defined prepositions */

extern word flag_noun[MAX_FLAG_NOUN],*globalnoun;
extern word pix_name[MAX_PIX];
extern filename *pictlist,*pixlist,*fontlist,*songlist;

#define OPT_SIZE 14
extern uchar opt_data[OPT_SIZE];  /* Contents of OPT file. For the format
				     of this block, see the comments to
				     read_opt() in auxfile.c */

/* These are built by reinit_dict */

extern slist *auxsyn; /* [TOTAL_VERB]  Built-in synonym list */
extern slist *preplist;  /* [TOTAL_VERB] */
extern uchar *verbflag;  /* [TOTAL_VERB]  Verb flags; see below */
extern slist *auxcomb; /* Built-in combination lists (for multi-word
			  verbs) */


/* ------------------------------------------------------------------- */
/*  Description Pointers   */


extern descr_ptr intro_ptr;
extern descr_ptr title_ptr, ins_ptr; /* Only defined if agx_file is true */
extern descr_ptr *err_ptr; /* [NUM_ERR];*/

extern descr_ptr *msg_ptr; /* [MAX_MSG];*/
extern descr_ptr *help_ptr, *room_ptr, *special_ptr; /*[ROOM] */
extern descr_ptr *noun_ptr, *text_ptr, *turn_ptr, /* [NOUN] */
            *push_ptr, *pull_ptr, *play_ptr;
extern descr_ptr *talk_ptr, *ask_ptr, *creat_ptr; /* [CREAT] */

extern descr_ptr *quest_ptr, *ans_ptr; /* [MAX_QUEST] */
extern tline *question, *answer; /* [MAX_QUEST] */


/* ------------------------------------------------------------------------ */
/* Dynamically allocated data blocks (which are pointed to from elsewhere)  */

extern char **dict;  /* dict[n] points to the nth dictionary word */
extern long dp;  /* Dictionary pointer: number of words in dict */

extern char *dictstr;  /* Pointer to memory block containing dict words */
extern long dictstrptr, dictstrsize;
   /* dictstrptr points to the first unused byte in dictstr.
      dictstrsize points to the end of the space currently allocated for
         dictstr.
   */

extern char *static_str; /*Static string space */
extern long ss_end; /* Pointer to end of used space in above */
extern long ss_size; /* Current size of static string space */

extern word *syntbl;  /* Synonym list space */
extern slist synptr; /* Points to end of used space */
extern long syntbl_size; /* Long so we can catch overflows */



/* ------------------------------------------------------------------------ */
/*  Data structures used internally by agtread.c   */

/*The following are all set to NULL after agtread finishes. */
extern long *cmd_ptr; /* ME only;Points to cmd start locs in gamefile.*/
extern long *room_name,*noun_sdesc,*noun_pos,*creat_sdesc;
extern long *t_pictlist, *t_pixlist, *t_songlist, *t_fontlist;

/* These are only used by agtout (to allow the AGT reading routines to 
   pass back the count of nouns inside the given object) */
extern integer *room_inside, *noun_inside, *creat_inside;
   
/* This is used to translate ASCII codes */
extern uchar fixchar[256];



/* ------------------------------------------------------------------ */
/* SYMBOLIC CONSTANTS: VERSION CODES                                  */
/*   These are the values stored in the variable 'aver'.              */
/* ------------------------------------------------------------------ */

enum {
  AGT10=1,  /* SPA */
  AGT118=2,  /* TAMORET, PORK II  */
  AGT12=3,  /* SOS,... */
  AGTCOS=4,  /* COSMOS and SOGGY: enhanced versions of 1.3x */
  AGT135=5,  /* By far the most common version; includes practically
		      every version of Classic AGT from 1.19 to 1.7 */
  AGT182=6,
  AGT183=7,
  AGT15=8,  /* HOTEL */
  AGT15F=9,  /* MDTHIEF */
  AGT16=10,  /* PORK  */
  AGTME10=11,  /* CLIFF2, ELF20  */
  AGTME10A=12,  /* HURRY */
  AGTME15=13,  /* WOK */
  AGTME155=14,  /* TJA */
  AGTME16=15,  /* also includes v1.56 and 1.7 */
  AGX00=16  /* Tenative */
};

#define AGTMAST AGTME16
#define AGTCLASS AGT16  /* Dividing line between master's ed and classic */
#define AGT18 AGT182  /* Defines lowest 1.8x version */
#define AGT18MAX AGT183 /* Defines the highest 1.8x version */
#define AGTSTD AGT135  /* "Default" version of AGT */

/* Version predicates.  The codes above are not in release order: 1.82 and
   1.83 (AGT182, AGT183) sit between 1.35 and 1.5, so "classic" taken as
   aver<=AGTCLASS includes them. */
#define agt_is_18x() (aver>=AGT18 && aver<=AGT18MAX)
#define agt_is_classic() (aver<=AGTCLASS)
/* Master's Edition 1.0 and later, Magx included. */
#define agt_is_me() (aver>=AGTME10)
/* Compiled by Magx, the AGX compiler, rather than by AGT. */
#define agt_is_magx() (aver>=AGX00)
/* Classic AGT whose behaviour we take from the AGT 1.7 Pascal source and
   the original RUN.EXEs tried in DOSBox-X (1.0 to 1.7, and the Cosmoserve
   and Shades of Gray runtimes).  The 1.8x versions are left out: neither
   their source nor a runtime to try was at hand, so they keep AGiliTy's
   own (Master's Edition-like) rules. */
#define agt_is_classic_runtime() (agt_is_classic() && !agt_is_18x())
/* Before 1.5.  Some rules read in the AGT 1.7 source were checked only
   against runtimes older than 1.5 (the 1.35 RUN.EXE, Space Mule's), and
   AGiliTy's own behaviour was kept for 1.5, 1.5F and 1.6 (Hotel, MDThief,
   PORK), where nothing contradicted it.  So 1.5 is where the evidence
   stops, not a boundary seen in a runtime.  By code order this includes
   the 1.8x versions. */
#define agt_pre_15() (aver<AGT15)
/* AGTCOS covers two runtimes: Shades of Gray's (ver 4) and Cosmoserve's. */
#define agt_is_soggy_runtime() (aver==AGTCOS && ver==4)
#define agt_is_cosmos_runtime() (aver==AGTCOS && ver!=4)


/* ------------------------------------------------------------------ */
/* SYMBOLIC CONSTANTS: ARGUMENT TYPES                                 */
/*   These are used to encode the argument types of metacommands for  */
/*   opcode tables.                                                   */
/* ------------------------------------------------------------------ */

enum {
  AGT_UNK=0,  /* Unknown argument type */

  /* The following can all mix and match in various ways and so are
   put together as powers of two. */
  AGT_NONE=1,  /* 0 is allowed */
  AGT_SELF=2,  /* 1 is allowed */
  AGT_WORN=4,  /* 1000 is allowed */
  AGT_ROOM=8,  /* A room # is allowed */
  AGT_ITEM=16,  /* An item # is allowed */
  AGT_CREAT=32,  /* A creature # is allowed */

  /* AGT_VAR is special, since it is always combined with another type--
   the type that the variable is expected to be */
  AGT_VAR=64,

  /* The rest of the values are always distinct; they never mix and so
   they can be given simple consecutive indices */
  AGT_NUM=128,
  AGT_FLAG=129,
  AGT_QUEST=130,  /* Question */
  AGT_MSG=131,  /* Message */
  AGT_STR=132,  /* String */
  AGT_CNT=133,  /* Counter */
  AGT_DIR=134,  /* Direction */
  AGT_SUB=135,  /* Subroutine */
  AGT_PIC=136,  /* Picture */
  AGT_PIX=137,  /* Room picture */
  AGT_FONT=138,
  AGT_SONG=139,
  AGT_ROOMFLAG=140,
  AGT_TIME=141,
  AGT_ERR=142,
  AGT_OBJFLAG=143,  /* User defined object flags */
  AGT_OBJPROP=144,  /* User defined object properties */
  AGT_ATTR=145,  /* Built-in attribute */
  AGT_PROP=146,  /* Built-in property */


  /* These next three may not occur as operand types */
  AGT_EXIT=147  /* Valid values for an exit: room, msg+msgbase, 0 */
};

/* ------------------------------------------------------------------ */
/* Verb flags for verbflag[]; these should be powers of 2 */

#define VERB_TAKEOBJ 1  
#define VERB_META 2
#define VERB_MULTI 4  /* Can the verb take mulitple objects? */
#define VERB_GLOBAL 8  /* Does the verb have global scope? */

/* ------------------------------------------------------------------ */
/* SYMBOLIC CONSTANTS: FILE DATA TYPES                                */
/*   Data type specifiers for file i/o routines                       */
/*   The FT_* constants specify file data types                       */
/*   The DT_* constants specify internal data types                   */
/* ------------------------------------------------------------------ */

enum {
  FT_END=0,  /* End of list of fields/variables in file */
  FT_INT16=1,  /* DT_SHORT */
  FT_UINT16=2,  /* DT_LONG */
  FT_INT32=3,  /* DT_LONG */
  FT_UINT32=4,
  FT_BYTE=5,  /* aka uchar; DT_UCHAR */
  FT_VERSION=6,  /* Game version */
  FT_BOOL=7,  /* DT_BOOL. Adjacent rbooleans are packed */
  FT_DESCPTR=8,  /* DT_DESCPTR */
  FT_STR=9,  /* Integer pointer into static string array */
  FT_SLIST=10,  /* Synonym list index */
  FT_WORD=FT_INT16,  /* Index into dictionary */
  FT_PATHARRAY=11,  /* 13 integers in an array of directions */
  FT_CMDPTR=12,  /* Pointer into command block */
  FT_DICTPTR=13,  /* Pointer into dictionary text */
  FT_TLINE=14,  /* TextLine */
  FT_CHAR=15,  /* Characters. */
  FT_CFG=16, /* Configuration byte; 0=false, 1=true,
			  2=none (don't change) */
  FT_COUNT  /* Number of file data types */
};

enum {
  DT_DEFAULT=0,  /* Default internal type for <ftype> */
  DT_LONG=1,
  DT_DESCPTR=2,  /* Description pointer, which are treated specially */
  DT_CMDPTR=3  /* Command block pointer, also treated specially */
};

/* This is the end marker for the file definitions used by the file I/O
   routines */
#define endrec {FT_END,0,NULL,0}


/* ------------------------------------------------------------------- */
/* Date type macros                                                    */
/* ------------------------------------------------------------------- */
#define troom(x) ((x)>=first_room && (x)<=maxroom) 
#define tnoun(x) ((x)>=first_noun && (x)<=maxnoun)
#define tcreat(x) ((x)>=first_creat && (x)<=maxcreat)


/* ------------------------------------------------------------------- */
/* FUNCTION PROTOTYPES AND INITIALIZED TABLES                          */
/* ------------------------------------------------------------------- */

/* This is intended for removing whitespace in AGT data files. */
#define rspace(c) ((c)==' ' || (c)=='\t')

/* ------------------------------------------------------------------- */
/* In GAMEDATA.C                                                       */
/* This module contains the major initialized data structures and      */
/*  routines to manipulate game data structures, in particular the     */
/*  game's dictionary 						       */
/* ------------------------------------------------------------------- */

void init_dict(void);
void build_verblist(void);  /* Creates verblist */
void reinit_dict(rbool have_dict);
void free_dict(void);
word search_dict(const char*);
rbool classic_get_comb(int combptr);
word add_dict(const char*);
const char *gdict(word w);  /* Almost equivalent to dict[w], but with
			       some error checking and handling for 
			       the w==-1 case. */

int verb_code(word);
int verb_builtin(word);
int verb_authorsyn(word);
void addsyn(word);

/* Commands to manipulate object flags */
/* The kind of object, as the ObjFlag and ObjProp tables index it */
enum { OBJ_KIND_ROOM=0, OBJ_KIND_NOUN=1, OBJ_KIND_CREATURE=2 };
enum { OBJATTR_FLAG=0, OBJATTR_PROP=1 };  /* objflag[] or objprop[] */
long objextsize(rbool prop);
enum { OBJPROP_SET=1, OBJPROP_GET=2 };  /* op_objprop's op */
long op_objprop(int op, int obj, int propid, long val);
/* op_objflag's op: two bits <ab>, giving <flagbit>=(<flagbit>&<a>)^<b> */
enum { OBJFLAG_CLEAR=0, OBJFLAG_SET=1, OBJFLAG_GET=2, OBJFLAG_TOGGLE=3 };
rbool op_objflag(int op, integer obj, int flagid);
long lookup_objflag(int id, int t, char *ofs);
long lookup_objprop(int id, int t);
rbool have_objattr(rbool prop,integer obj,int id);
int num_oattrs(int t, rbool isflag);
const char *get_objattr_str(int dtype,int id,long val);
    

const opdef *get_opdef(integer op);
char *objname(int);
void sort_cmd(void);
void cmds_syns_canon(void);

void agtwarn(const char*,int elev);
void agtnwarn(const char*,int,int elev);

void init_flags(void);
void init_converter_flags(void);

/* printf-style checking of a function's format and arguments */
#ifdef __GNUC__
#define AGT_PRINTF(fmt, args) __attribute__((format(printf, fmt, args)))
#else
#define AGT_PRINTF(fmt, args)
#endif

void fatal(const char*);
void fatalf(const char *fmt, ...) AGT_PRINTF(1, 2);

#include <setjmp.h>
/* If non-NULL, fatal() recovers via longjmp() instead of exit().  This lets
   the AGT reader be used in-process (e.g. by Spatterlight's importer, to
   compute a game's IFID directly from its .D$$/.DA1 files) without a malformed
   game taking down the host process.  The interactive interpreter never sets
   this, so its behaviour is unchanged.  See agtifid.c. */
extern jmp_buf *agt_fatal_jmp;

descr_line *read_descr(long start,long size);
void free_descr(descr_line *p);

extern const char trans_ibm[];

/* Tables of opcodes */  
extern const opdef cond_def[], act_def[], end_def[], illegal_def;

/* Table of built in properties and attributes */
extern const prop_struct proplist[NUM_PROP];
extern const prop_struct attrlist[NUM_ATTR];

extern words *verblist; /* List of prexisting words, intialized by init_dict */
extern const char *exitname[NUM_DIRS+1];
extern const char *verstr[], *averstr[];
extern const char *version_str,*portstr;


/* ------------------------------------------------------------------- */
/* In AGTREAD.C                                                        */
/* Routines to read in AGT data files                                  */
/* ------------------------------------------------------------------- */

void open_descr(fc_type fc);  
void close_descr(void);
descr_line *agt_read_descr(long start,long len);
rbool readagt(fc_type fc, rbool diag);
void free_all_agtread(void); /* Cleans up everything allocated in agtread
			      should only be called at the very end of
			      the program */


/* ------------------------------------------------------------------- */
/* In AGXFILE.C                                         	       */
/*   Routines to read and write AGX files  			       */
/* ------------------------------------------------------------------- */

int read_agx(fc_type fc, rbool diag);
descr_line *agx_read_descr(long start,long size);
void agx_close_descr(void);

/* The following are in the order they should be called */
void agx_create(fc_type fc);
void write_descr(descr_ptr *dp,descr_line *txt);
void agx_write(void);
void agx_wclose(void);

/* ------------------------------------------------------------------- */
/*  In AUXFILE.C                                                       */
/*    Routines to read VOC, OPT, CFG, TTL, INS, etc. files             */
/* ------------------------------------------------------------------- */
void read_opt(fc_type fc);
void read_config(genfile cfgfile, rbool lastpass);
void read_game_config(fc_type fc, rbool lastpass);

/* A configuration option that sets a flag (the NO_ form clears it) */
typedef struct {
  const char *name;  /* As written in a CFG file, lower case */
  rbool *flag;
  int flags;         /* CFG_* below */
} cfg_flag_def;
#define CFG_INVERT 1     /* The option sets the flag to false */
#define CFG_FIRSTPASS 2  /* Takes effect on the first pass as well */
#define CFG_STORED 4     /* Stored in the game file (agtout lists it) */
extern const cfg_flag_def cfg_flags[];  /* Ends with a NULL name */

/* read_ttl and read_ins return NULL-terminated arrays of separately
   allocated lines: free them with free_line_list(), not free_descr() */
descr_line *read_ttl(fc_type fc);
void free_line_list(descr_line *lines);

void read_voc(fc_type fc);

descr_line *read_ins(fc_type fc);
rbool open_ins_file(fc_type fc, rbool report_error);
char *read_ins_line(void); /* Reuses buffer, so return value should be copied
			  if it needs to be used past the next call to
			  read_ins_line or close_ins_file */
void close_ins_file(void);

void build_fixchar(void);

/* ------------------------------------------------------------------- */
/* In or used by DISASSEMBLE.C         				       */
/*   Routines to disassemble metacommands (used by the interpreter for */
/*   tracing and by agtout to produce the metacommand output).         */
/* ------------------------------------------------------------------- */

extern rbool *dbgflagptr;
extern long *dbgvarptr;
extern short  *dbgcntptr;

void dbgprintf(const char *fmt,...) AGT_PRINTF(1, 2);
void debugout(const char *s);
int argout(int dtype, int dval, int argkind);  /* argkind: ARG_ */

/* How an instruction gives one of its arguments.  OP_TYPE() holds this for
   both, the first argument's in bits 2 and 3 and the second's in 0 and 1. */
enum { ARG_DIRECT=0,    /* The operand is the value */
       ARG_VARIABLE=1,  /* The operand is a variable; -1 pops the stack */
       ARG_NOUN=2,      /* The player's noun; no operand */
       ARG_OBJECT=3 };  /* The player's object; no operand */
#define ARG_IMPLIED 2   /* The bit that says there is no operand */
#define OPTYPE_ARG1(optype) ((optype)/4)
#define OPTYPE_ARG2(optype) ((optype)%4)
const opdef *disasm_op_start(int ipc, integer opc);
void cmd_head_out(int i, rbool annotate);

/* The current command's noun, object and actor: interp.h in the
   interpreter, agtout.c for the stand-alone disassembler. */
extern integer dobj, iobj, actor;

/* ------------------------------------------------------------------- */
/* In INTERFACE.C, AGIL.C and/or AGILSTUB.C                            */
/*   agilstub.c provides minimal versions of these routines for use by */
/*   programs other than the interpreter       			       */
/* ------------------------------------------------------------------- */

void writeln(const char *s);
void writestr(const char *s);
void agil_option(int optnum,char *optstr[], rbool setflag, rbool lastpass);
void close_interface(void);

void print_tos(void); /* Called by the disassembler; in either TOKEN.C
			 or AGTOUT.C */


/* ------------------------------------------------------------------- */
/* In UTIL.C 							       */
/*   Low-level utilites, including memory allocation, string manip.,   */
/*   and buffered file I/O.					       */
/* ------------------------------------------------------------------- */

extern uchar trans_ascii[256];  /* Table to translate ascii values read
				   in from file */

void build_trans_ascii(void); /* Set up the above table. */

int agx_version_code(int agtver, int size); /* aver and ver as the AGX
                                               header and the IFID encode
                                               them */

void rprintf(const char *fmt, ...) AGT_PRINTF(1, 2); /* General output routine, mainly used
				       for diagnostics. There can be a newline
				       at the end, but there shouldn't be
				       one in the middle of the string */


/* Memory management routines.  rfree() clears the pointer it is given,
   which must be a variable. */

void *rmalloc(long size);
void r_free(void *p);
#define rfree(p) (r_free(p),p=NULL)
void *rrealloc(void *p,long size);
void *rmalloc_try(long size);  /* NULL when out of memory */
void *rrealloc_try(void *p,long size);
char *rstrdup(const char *s);


/* String utilities */

char *concdup(const char *s1,const char *s2); /* Concacate and duplicate */
char *rstrncpy(char *dest,const char *src,int max);
  /* Copy at most max-1 characters */
unsigned long fnv1a(const void *data, size_t len); /* 32-bit FNV-1a hash */
rbool match_str(const char **pstr,const char *match);


/* The fixsign.. routines put together unsigned bytes to form signed ints */

short fixsign16(uchar n1,uchar n2);


/* Miscellaneous */
long rangefix(long n);

/* File routines */
genfile openfile(fc_type fc,filetype ext,const char *err,rbool ferr);

char *readln(genfile f, char *buff, int n); 
  /* Read a line from a 'text' file */

/* A block of records in memory */
typedef struct {
  uchar *data;
  long recsize;   /* The size of a record in the file */
  long used;      /* How much of that the reader knows: the rest of a
		     longer record is never looked at */
  long stride;    /* From one record to the next in data */
} rec_block;

/* Read a whole file of recnum records, of which the reader wants the first
   want bytes; stops the program if it can't.  rectype="noun","room",etc. */
void load_records(rec_block *b, fc_type fc, filetype ext, long want,
		  const char *rectype, long recnum);
uchar *block_record(const rec_block *b, long index);
void free_records(rec_block *b);

/* The AGX file; only one can be open. */
long recfile_open(fc_type fc, filetype ext); /* For reading; returns its
						size, or 0 if it can't be */
void recfile_close(void);
void recfile_create(fc_type fc, filetype ext); /* For writing */
void recfile_finish(void);

/* "Universal" file routines */
extern const size_t ft_leng[FT_COUNT];  /* File lengths of the data types */
long compute_recsize(const file_info *recinfo);
void *read_recblock(void *base,int ftype,long numrec, long offset,
		    long blocksize);
     /* Only works for FT_BYTE, FT_SLIST, FT_WORD, FT_DICTPTR, FT_INT16 */
void *read_recarray(void *base, long eltsize, long numelts,
		   file_info *field_info, const char *rectype,
		   long file_offset,long file_blocksize);
void read_globalrec(file_info *global_info, const char *rectype,
		    long file_offset, long file_blocksize);

long write_recarray(void *base, long eltsize, long numelts, 
		    file_info *field_info, long file_offset);
long write_globalrec(file_info *global_info, long file_offset);
long write_recblock(void *base,int ftype,long numrec, long offset);

void set_internal_buffer(void *p);
/* Causes all of the above routines to write to the block of memory pointed 
   at by p instead of to a file */



/* ------------------------------------------------------------------- */
/* In FILENAME.C 						       */
/*   The low-level file routines                                       */
/* ------------------------------------------------------------------- */


fc_type init_file_context(const char *game_name, filetype ft);
/* This sets up the filename system, based around a game with name
   "gamename".  Must be called before any of the following are called
   with relative filetypes (all filetypes that depend on the game's
   name and location-- everything but the global config file.)  */
/* ft indicates the file type class. At the moment, it can be
   fAGX, fSAV, fSCR, fLOG
      */
void release_file_context(fc_type *pfc);


char *formal_name(fc_type fc, filetype ft); /* Used for messages */
rbool fileexist(fc_type fc, filetype ft);

genfile readopen(fc_type fc, filetype ft, char **errstr);
genfile writeopen(fc_type fc, filetype ft, char **errstr);
void readclose(genfile f);
void writeclose(genfile f);

void binseek(genfile f, long offset);
rbool binread(genfile f, void *buff, long recsize, long recnum, char **errstr);
rbool binwrite(genfile f, void *buff, long recsize, long recnum, rbool ferr);
long binsize(genfile f); /* Size of an open binary file */

void textrewind(genfile f);


const char *game_base(fc_type fc);   /* File name, no folder or extension */
const char *game_folder(fc_type fc); /* Folder with separator; kept until the next call */
char *read_whole_file(FILE *f, long max, long *len); /* rmalloc'd or NULL */
char *game_folder_read(fc_type fc, const char *file, long *len);

#endif /* AGILITY_H */
