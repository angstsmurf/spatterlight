/*  interp.h-- Header file for interpreter data structures     */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                        */
/* This is part of the source for AGiliTy: the (Mostly) Universal  */
/*       AGT Interpreter                                           */

#ifndef INTERP_H
#define INTERP_H

/* This file contains variables and data structures used  
    by the interpreter but not read in from the gamefile.
   For the rest of the data structures, see agility.h and
    gamedata.c */

/* The variables below are defined in globals_interp.c */

/* --------------------------------------------------------------------	*/
/* The following are debugging and diagnostic flags. 		       	*/
/* They are mainly intended for debugging the interpreter, but 		*/
/*  they could concievable be used for debugging games under the 	*/
/* interpreter 								*/
/* --------------------------------------------------------------------	*/

extern rbool stable_random;
      /* --Force random numbers to be repeatable. */


extern rbool debug_parse; /* Prints out long parse diagnostic information
		     after the sentence has been parse but before
		     disambiguation */
extern rbool DEBUG_EXEC_VERB; /* This prints out a line indicating each command
			 that exec_verb() is asked to run */
extern rbool show_disambig; /* Print out dismabiguation debugging info */
extern rbool DEBUG_SMSG;    /* Print out STANDARD message info */
extern rbool DEBUG_AGT_CMD; /* This sends metacommand execution information
			to either the screen or debugfile, depending on 
			whether DEBUG_OUT is true or false. */

extern rbool trace_disambig, debug_any;
	/* These determine if metacommands are traced during disambiguation 
	 or during the scanning of ANY commands */

extern rbool DEBUG_OUT; /* True if debugging output is redirected somewhere
			other than the screen */
extern FILE *debugfile; /* Where debugging output should be sent */


/* --------------------------------------------------------------------	*/
/* The following are AGT 'purity' flags; they turn off features of 	*/
/*   my interpreter that are not fully consistent with the original AGT.*/
/* More are defined in agility.h, and you should look there for general */
/*  notes 								*/
/* --------------------------------------------------------------------	*/

extern rbool PURE_INPUT;  /* Is the input line bold? */
extern rbool PURE_TONE;   /* Is low level sound enabled? */

extern rbool PURE_DOT; /* Treats period as a letter-character and not
		      as punctuation. This should be set automatically
		      during initialization based on whether any words
		      in the dictionary have dots. */

/* --------------------------------------------------------------------	*/
/*  Variables and Flags related to Metaverbs 				*/
/* --------------------------------------------------------------------	*/

extern rbool notify_flag, listexit_flag, menu_mode;

extern rbool cmd_saveable; /* set indicates that this command can be repeated
		     with AGAIN. */
extern rbool can_undo;  /* Can we UNDO the last turn? */

extern uchar *restart_state, *undo_state; /* Store old game states for 
				     RESTART and UNDO */
/* What the main loop has been asked to do once the current command is
   over.  Anything but PENDING_NONE also cuts the command short. */
typedef enum {
  PENDING_NONE = 0,
  PENDING_RESTORE,   /* RESTORE */
  PENDING_RESTART,   /* RESTART */
  PENDING_NEWGAME,   /* agt_newgame(): run another game (Klaustrophobia) */
  PENDING_QUIT       /* a test log ended early: leave the program */
} pending_action;
extern pending_action pending;

extern rbool do_look;  /* True if we should print a room description */
extern rbool do_autoverb; /* True if we should run the autoexec verb 
			  for the current room */

/* The following are used for scripting and logging */
extern rbool script_on;
extern genfile scriptfile;
extern signed char logflag; /* LOG_WRITING and LOG_REPLAYING bits */
enum { LOG_WRITING=1, LOG_REPLAYING=2 };
extern int logdelay; /* -1=wait for keypress, >=0 is numerical delay */
extern genfile log_in, log_out;

extern rbool fast_replay; /* If true, don't print MORE prompts. */

extern rbool sound_on; /* Manipulated by music_cmd; can be used by interface 
			 to determine if a tone should be made */

extern integer *pictable; /* Used to decode picture numbers */
extern fc_type hold_fc; /* Needed to print instructions on demand */

extern unsigned short compass_rose; /* Used to pass compass info to
					the os layer */


/* --------------------------------------------------------------------	*/
/*  Game State					 			*/  
/* --------------------------------------------------------------------	*/

extern rbool quitflag, deadflag, winflag, endflag;
extern rbool first_visit_flag, newlife_flag, room_firstdesc;

extern rbool start_of_turn; /* True if running the command on the first
			      noun in the list */
extern rbool end_of_turn;  /* True if running command on last noun in 
			      the list. */

extern rbool actor_in_scope; /* Used to determine if the actor was in 
			       scope when the command was originally
			       given */

extern integer loc;   /* Player's location */
extern integer player_contents, player_worn; /* Worn and carried objects*/

extern long totwt, totsize; /* Size and wt player is carrying around */

extern integer curr_lives; /* Number of lives left. */

extern long tscore, old_score; /* Total score */
extern long objscore;  /* Portion of tscore that comes from the POINTS
			field of nouns and creatures. */

extern integer turncnt;  /* Number of turns that have passed */
extern integer curr_time;   /* The time in the game; in the format
			   1243==12:43 */

extern rbool *flag; /* AGT Flags */
extern short *agt_counter; /* AGT counters */
extern long *agt_var; /* AGT variables */

extern long agt_number; /* The number entered by the player */
extern rbool agt_answer; /* Did the player get the answer to the last question
		    right? */

extern tline l_stat, r_stat;  /* Left and right parts of status line */
                /* If r_stat is the empty string, l_stat should be 
		   centered to create a Trinity-like status line */

extern rbool nomatch_aware;  /* Does the game use the nomatch extension
			       to the metacommand format? 
			       (which allow <none> and ANY to be 
			       distingused) */

extern rbool smart_look;  /* If true, then LOOK <object> will be converted
			    to EXAMINE. This is set automatically in agil.c,
			    based on whether the game file uses 
			    LOOK <object> in any of the metacommands; if it
			    does, then smart_look is set to 0. */

/* --------------------------------------------------------------------	*/
/* Menu data structures 						*/ 
/* --------------------------------------------------------------------	*/

#define MENU_WIDTH 50
typedef char menuentry[MENU_WIDTH];

extern int  vm_width; /* Width of widest element */
extern menuentry *verbmenu;



/* --------------------------------------------------------------------	*/
/* Parser Data Structures 						*/
/*  This also includes "parser-related" variables like dobj and iobj    */
/* --------------------------------------------------------------------	*/

/* This extracts the object number from a parse rec */
#define p_obj(objrec) ((objrec) ? (objrec)->obj : 0)

/* The following data structures are used for disambiguation of nouns */
typedef struct {
  long num;     /* Numeric value of object; 0 if object doesn't have one */
  int obj;     /* Object number; negative values point into the dictionary */
  int info;    /* Disambiguation info */
       /* -1=last record; ignore obj field. */
  word noun, adj;  /* Used for printing out error messages */
  short score;   /* Disambiguation score */
} parse_rec; /* Stores objects that have been found during parse */


/* In an ideal world, the following would all be local variables. */
/*   Unfortunately, they're used in too many different places for this 
     to be practical */

extern int vb;
extern integer actor, dobj, iobj;
extern parse_rec *actor_rec, *dobj_rec, *iobj_rec;
extern word prep;
extern parse_rec *curr_creat_rec;
                /* Creature currently behaving in a hostile way:
		   used to fill in $c_name$ messages */

extern int disambig_score; /* Used to rank objects during disambiguation */

#define DISAMBIG_SUCC 1000   /* Score given to an object that triggers a
				built-in verb or an action token */
#define DISAMBIG_PLAUSIBLE 500  /* At or above this, ALL takes the object in,
				   and a global verb accepts it out of sight */
#define DISAMBIG_HELD 499  /* GET of a noun the player already holds: just
			      short of DISAMBIG_PLAUSIBLE */


#define MAXINPUT 200   /* Max number of words input */

extern word input[MAXINPUT];  /* 200 words of input should be enough */
extern words in_text[MAXINPUT];
        /* The corrospoinding strings, for error reporting purposes */

extern short ip,ep;  /* input pointer and error pointer */
extern short ap,vp,np,pp,op; /* Points to first word in actor, verb, noun, 
			and object resp. */



/* What a particular game adds to the interpreter.  hooks is NULL for all
   but Klaustrophobia (klaus.c), whose klaus_setup() sets it. */
typedef struct {
  void (*text)(const char *s);   /* Sees each string before it is printed */
  rbool (*save)(void);           /* 1 if it did the SAVE itself */
  rbool (*restore)(void);        /* 1 if it did the RESTORE itself */
  rbool (*restore_bytes)(const uchar *buf, long size);
				 /* 1 if it restored the file's contents */
  fc_type (*next_part)(void);    /* At the end of the game: the game to go
				    on to, or NULL */
} game_hooks;
extern const game_hooks *hooks;

/* The following needs to be kept consistent with ext_voc[] in
   language.c and dutch_voc[] in dutch.c */
typedef enum{wthe,wmy,wa,wan,wthen,wp,wsc,wand,wc,wits,wall,wundo,wlook,wg,
	       wpick,wgo,wexits,wtalk,wtake,wdoor,wagain,wbut,wexcept,
	       wscene,weverything,wlistexit,wlistexits,wclose,
	       wdverb,wdnoun,wdadjective,wdprep,wdobject,wdname,
	       wstep,w_any,weither,wboth,weveryone,weverybody,
	       whe,wshe,wit,wthey,whim,wher,wthem,wis,ware,woops,
	       wwas,wwere,wscream,
	       win,wout,winto,wat,wto,wacross,winside,wwith,wnear,wfor,
	       wof,wbehind,wbeside,won,woff,wunder,wfrom, wthrough,
	       wtoward, wtowards, wbetween, waround, wupon, wthru,
	       wby, wover, wup, wdown, 
	       wabout} wtype;
extern word ext_code[wabout+1];  /* Codes for the above */
extern short last_he, last_she, last_it, last_they;
     /* Used for pronoun support */



/* --------------------------------------------------------------------	*/
/* Noun List Data structures and constants				*/
/* --------------------------------------------------------------------	*/


/* The following are used in noun lists */
#define AND_MARK (-ext_code[wand])
#define ALL_MARK (-ext_code[wall])

enum {
  D_END=50,  /* Marks end of disambiguation list */
  D_AND=51,  /* Used to seperate multiple objects during disambig */
  D_NOUN=0,  /* Noun match */
  D_SYN=1,  /* Adjective/synonym only match */
  D_ADJ=2,  /* Adj only match */
  D_FLAG=3,  /* Flag noun */
  D_GLOBAL=4,  /* Global noun */
  D_PIX=5,  /* PIX name */
  D_PRO=6,  /* Pronoun */
  D_ALL=7,  /* ALL, or a header to an ALL EXCEPT _ AND _ ... list */
  D_INTERN=8,  /* Internal nouns: DOOR, SCENE */
  D_NUM=9,  /* A number, value is in obj */
  D_EITHER=10  /* EITHER or ANY, used only to resolve disambiguation */
};

#define D_MARK 0x80   /* Used as a temporary marker, usually to indicate
			 this noun is being considered for elimination */



/* --------------------------------------------------------------------	*/
/* These are used for text boxes (quotes and the title)                 */
/* --------------------------------------------------------------------	*/
enum {
  TB_TTL=1,  /* We're printing the title */
  TB_BOLD=2,  /* Print it bold */
  TB_BORDER=4,  /* Give it a border */
  TB_CENTER=8,  /* Center the text inside */
  TB_NOCENT=16  /* Don't center the whole box */
};


/* --------------------------------------------------------------------	*/
/* In AGIL.C 								*/
/* --------------------------------------------------------------------	*/
void print_instructions(fc_type fc);
void run_game(fc_type fc);
fc_type new_game(void);  /* The game agt_newgame() named */
void agt_newgame(fc_type fc);
void set_default_options(void); /* Mandatory first call */
void set_test_mode(fc_type fc); 
    /* This sets up scripting and replaying for testing mode */
void script(uchar); /* 0=turn off, 1=turn on */
void logon(void);  /* Turn on logging */
void replay(int delay); /* REPLAY */

/* --------------------------------------------------------------------	*/
/* In PARSER.C 								*/
/* --------------------------------------------------------------------	*/
rbool parse(void);  /* Returns true unless there is ambiguity */
char *menu_cmd(void);  /* A typed command line to run, or NULL */
void tokenise(char *buff);  /* The line into input[] and in_text[] */
rbool is_number_word(const char *s, long *val);
  /* All of s is a base-10 number */
void tmpobj(parse_rec *objrec); 
parse_rec *make_parserec(int obj,parse_rec *rec);


/* --------------------------------------------------------------------	*/
/* In MESSAGE.C 								*/
/* --------------------------------------------------------------------	*/

/* Legal values for gen_sysmsg context; they indicate who is calling it */
enum {
  MSG_PARSE=0,  /* The parser */
  MSG_MAIN=1,  /* The main execution loop */
  MSG_RUN=2,  /* The routines that execute the player's commands */
  MSG_DESC=3  /* Printing out description. */
};

#include "stdmsg.h"  /* The STANDARD message numbers, SM_ */
void gen_sysmsg(int msgid,const char *s,int context,const char *pword);
/* Prints either STANDARD message <msgid> or default msg <s>;
   <context> determines what $$ substitutions are meaningful
   <parseword> gives the $pword$ substitution for MSG_PARSE messages */
void print_descr(descr_ptr dp,rbool nl);
void quote(int msgnum);


/* --------------------------------------------------------------------	*/
/* In EXEC.C 								*/
/* --------------------------------------------------------------------	*/

void exec(parse_rec *actor,int vnum, parse_rec *lnoun,
	  word prep, parse_rec *iobj);
void set_statline(void);
rbool show_intro(void);  /* 0 if the game has none */
void newroom(void); 
void print_score(void);
long read_number(void);


/* --------------------------------------------------------------------	*/
/* In TOKEN.C 							        */
/* --------------------------------------------------------------------	*/
void init_stack(void);  /* Set up expression stack */
void clear_stack(void);  /* Set stack back to empty state */
rbool peek_stack(long *val);  /* The top of the stack, left there */
void read_userstr(int i);  /* User string i+1 = a line the player types */

/* --------------------------------------------------------------------	*/
/* In RANDOM.C 							        */
/* --------------------------------------------------------------------	*/
void reset_random(void);  /* Reset random number generator state */
int get_random(int a,int b); /* Return random number from a to b, inclusive */

/* --------------------------------------------------------------------	*/
/* In OBJECT.C 								*/
/* --------------------------------------------------------------------	*/
rbool player_has(int item);
long load_weight(void); /* Weight the LoadWeight conditions test */
rbool visible(int item);
rbool genvisible(parse_rec *dobj);
int *get_nouns(void);  /* Returns list of in scope nouns */
void compute_scope(void); /* Sets scope flags for all of the objects */
void compute_seen(void);  /* Determine HAS_SEEN flag for nouns and creatures */

void init_vals(void);  /* Compute dependent variables
			  such as totwt, totsize, etc. */
void init_creat_fix(void);
void default_position(int i); /* pos_prep from the position text of noun
				 index i */
void free_creat_fix(void);
int take_list_line(void); /* Whether the line being ended
			     belongs to an entry of an object list:
			     LIST_ENTRY_START for an entry's first line,
			     which the front end may keep on a line of its
			     own, LIST_ENTRY_MORE for the rest of a wrapped
			     entry, 0 for a line outside any list.
			     print_obj() marks the lines; this reads and
			     clears the mark, so call it once as each line
			     ends (os_glk_buffer.c). */
#define LIST_ENTRY_START 1
#define LIST_ENTRY_MORE 2

/* ------------------------------------------------------------------- 	*/
/* The following are intended as building blocks to construct macros  	*/
/*  to extract information about general objects, regardless of whether	*/
/*  they are nouns, creatures, or virtual nouns with no associated	*/
/*  data structure. 							*/
/* ------------------------------------------------------------------- 	*/
/* nounattr(item,attr) -- returns 0 if not noun.
   creatattr(item,attr) -- returns 0 if not creature
   objattr(item,attr) -- Returns attribute for noun or creature, 0 otherwise
   anyattr(item,attr) -- Returns attribute for noun, creature, or room, 
                            0 otherwise. 
*/

#define creatattr2(item,attr,op3) (tcreat(item)? \
				   creature[(item)-first_creat].attr:\
				   (op3))
#define creatattr(item,attr) creatattr2(item,attr,0)
#define nounattr2(item,attr,alt) (tnoun(item)? \
                                  noun[(item)-first_noun].attr:(alt))
#define nounattr(item,attr) nounattr2(item,attr,0)
#define objattr(item,attr) nounattr2(item,attr,creatattr(item,attr))
#define objattr2(item,attr,op3) nounattr2(item,attr,creatattr2(item,attr,op3))
#define roomattr2(item,attr,op3) (troom(item)?\
                                  room[(item)-first_room].attr:(op3))
#define anyattr(item,attr) roomattr2(item,attr,objattr(item,attr))

#define it_scratch(item) objattr(item,scratch)
#define it_loc(item) objattr2(item,location,\
			      (tdoor(item)) ? loc+first_room : 0)


/* --------------------------------------------------------------------	*/
/* In RUNVERB.C 							*/
/* --------------------------------------------------------------------	*/
rbool v_undo(void);


/* --------------------------------------------------------------------	*/
/* In DISASSEMBLE.C 							*/
/* --------------------------------------------------------------------	*/
void debug_cmd_out(int ip,integer op,int arg1,int arg2,int optype);
void debug_head(int);
void debug_newline(integer op, rbool first_nl);

/* --------------------------------------------------------------------	*/
/* In SAVEGAME.C 							*/
/* --------------------------------------------------------------------	*/
void savegame(void);
rbool loadgame(void);
void init_state_sys(void);  /* Must be called before either of the following */
uchar *getstate(uchar *gs); 
    /* Returns malloc'd block containing game state. */
rbool putstate(uchar *gs); /* Restores the game state; 0 if it can't */
void restart_game(void);


/* --------------------------------------------------------------------	*/
/* In OS_GLK.C and the other os_glk_*.c files (the variables are in	*/
/*  GLOBALS_INTERP.C, like the rest)					*/
/* --------------------------------------------------------------------	*/
extern volatile int screen_width, status_width;
extern int screen_height;
extern volatile int curr_x;  

void init_interface(void);
void start_interface(fc_type fc);
void close_interface(void);
/* What a line of input is for (agt_input's and agt_readline's in_type) */
enum agt_input_kind {
  INPUT_COMMAND=0, INPUT_NUMBER=1, INPUT_QUESTION=2, INPUT_USERSTR=3,
  INPUT_FILENAME=4,
  INPUT_GAME_OVER=5  /* the RESTART, RESTORE, UNDO or QUIT answer */
};
char *agt_input(int in_type); /* read line, return malloc'd string */
char agt_getkey(rbool echo_char); 
void agt_clrscr(void);
/* The values agt_textcolor() takes: a colour (0-9; 7 is normal text), a
   font, or bold on and off.  Format codes in game text are these numbers
   plus 3 (interface.c run_format_code). */
enum {
  AGT_BLACK = 0,
  AGT_BLUE = 1,
  AGT_GREEN = 2,
  AGT_CYAN = 3,
  AGT_RED = 4,
  AGT_MAGENTA = 5,
  AGT_BROWN = 6,
  AGT_NORMAL = 7,
  AGT_BLINKING = 8,
  AGT_WHITE = 9,
  AGT_FIXED_FONT = 10,
  AGT_VARIABLE_FONT = 11,
  AGT_EMPHASIS = -1,
  AGT_DE_EMPHASIS = -2
};
void agt_textcolor(int c);
void agt_delay(int n); /* n in seconds */
rbool agt_deterministic(void); /* The host's testing mode: fixed seeds */
void agt_newline(void); 
void agt_puts(const char *s); /* Output string */
void agt_statline(const char *s); /* Prints s out on status line */
void agt_tone(int hz,int ms);  
void agt_makebox(int width,int height,unsigned long flags);
void agt_qnewline(void);
void agt_endbox(void);
/* Show the title the way the runners that box it do, from the lines of
   the title file (the first may be COLORS); tail says how the original
   ends the box (title_tail).  Returns 0 if the port leaves it to textbox. */
rbool agt_titlebox(char *title[],int tail);
/* The title file's first line, if it is a COLORS line, else NULL: the
   colour scheme the runners take from it (before the title is shown). */
void agt_screen_colors(const char *colors);
genfile agt_globalfile(int fid); /* When fid=0, return global config file */
/* A file of the port's own, by name, in its work folder (Klaustrophobia's
   part file): write all of data, or read all of it, rmalloc'd, NULL if
   there is none. */
rbool agt_write_named_file(const char *name, const char *data, long len);
char *agt_read_named_file(const char *name, long *len);
rbool agt_option(int optnum,char *optstr[],rbool setflag);

/* pictcmd is in os_glk_pictures.c and musiccmd in os_glk_music.c */
enum agt_pict_cmd {
  PICT_SHOW=1,   /* pictlist[pict]: ShowPicture, VIEW <thing> */
  PICT_ROOM=2,   /* pixlist[pict]: ShowRoom_Pix, VIEW <room pix> */
  PICT_TITLE=3   /* the game's own title picture, <game> */
};
void pictcmd(int cmd,int pict); /* an agt_pict_cmd */
rbool agt_picture_available(int cmd,int pict); /* pictcmd() would show it */
enum agt_music_cmd {
  MUSIC_SOUND_IS_ON=-2,  /* returns whether sound is on */
  MUSIC_IS_PLAYING=-1,   /* returns whether a song is playing */
  MUSIC_PLAY=1,          /* songlist[song] */
  MUSIC_REPEAT=2,        /* songlist[song], on repeat */
  MUSIC_END_REPEAT=3,    /* the song ends when it gets to its end */
  MUSIC_STOP=4,
  MUSIC_SUSPEND=5,
  MUSIC_RESUME=6,
  MUSIC_SOUND_ON=8,
  MUSIC_SOUND_OFF=9,
  MUSIC_REPEAT_OWN=10    /* the game's own song, <game>.MUC, on repeat */
};
int musiccmd(int cmd,int song); /* an agt_music_cmd */


/* --------------------------------------------------------------------	*/
/* In INTERFACE.C 							*/
/* --------------------------------------------------------------------	*/
/* init_interface() (in os_glk.c) is responsible for initializing these */
extern rbool par_fill_on, center_on;
extern rbool textbold;  /* Is the text currently bold? */

void wait_return(void);
void agt_waitkey(void);

void agt_center(rbool b); /* 1=turn on text centering, 0=turn off */
void agt_par(rbool b); /* 1=turn on "paragraph" mode, 0=turn off */
char *agt_readline(int in_type); /* Front end for agt_input */
char agt_getchar(void); /* Front end for some uses of agt_getkey */
enum { PROMPT_COMMAND=1, PROMPT_QUESTION=2 };
void prompt_out(int);  /* PROMPT_COMMAND or PROMPT_QUESTION */
/* The kinds of file get_user_file() asks for and close_pfile() closes. */
typedef enum {
  AGT_SCRIPT = 0,
  AGT_SAVE = 1,
  AGT_RESTORE = 2,
  AGT_LOG_READ = 3,
  AGT_LOG_WRITE = 4
} agt_file_kind;

genfile get_user_file(int ft); /* an agt_file_kind */
void set_default_filenames(fc_type fc);
void close_pfile(genfile f, int ft); /* an agt_file_kind */
rbool yesno(const char*);
void textbox(char *(txt[]),int len,unsigned long flags);
void padout(int padleng); /* Outputs padleng spaces */
#define MENU_TYPED (-2)  /* agt_menu: the player typed a command instead */
int agt_menu(char *header,int size,int width,menuentry *menu,char **typed);
/* These are intended to be called by the os layer */
void print_statline(void); 


/* --------------------------------------------------------------------	*/
/* Object manipulation macros 						*/
/* --------------------------------------------------------------------	*/
#define objloop(i) for(i=first_noun; i<=maxnoun || i<=maxcreat; \
	       (i<=maxnoun || i>=first_creat) ? (i++) : (i=first_creat) ) 
#define nounloop(i) for(i=0;i<=maxnoun-first_noun;i++)
#define creatloop(i) for(i=0;i<=maxcreat-first_creat;i++)

#define tdoor(x) ((x)==-ext_code[wdoor])

#endif /* INTERP_H */
