/*  agil.c-- initialization and  the main execution loop  */
/* Copyright (C) 1996-1999,2001   Robert Masenten         */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                        */
/* This is part of the source for AGiliTy: the (Mostly)   */
/*    Universal AGT Interpreter */

/* This file contains the initialization and clean-up code
   as well as the interpreter's main loop. */

/* Overview of the source for AGiliTy:
 agil.c
  --initialization
  --tokeniser

 parser.c:
  --parser
  --disambiguation
  --menuing system

 exec.c 
  --verb execution wrapper
  --standard utilities for running actions

 runverb.c:
  --standard verbs and the main routine for executing the player's action.

 object.c
  --Utility functions for manipulating game objects (nouns, creatures, etc.)
    including scope routines.
 
 metacommand.c
  --metacommand execution: scan the metacommands and execute them
  in the proper order. The actual execution of each individual command
  is handled in token.c.

 token.c
  --this module contains the actual code to run each of the (several hundered)
  different metacommands; called from metacommand.c.


 random.c
  --the game's random numbers, from the shared erkyrath_random()

 debugcmd.c
  --Routines to execute debugging verb

 savegame.c
  --save and restore 
  --undo and restart 

 util.c
  --general utilities
  --memory management
  --buffered file i/o

 interface.c
  --high level input/output
  --general utilities

 disassemble.c
  --Metacommand debugging output

 classicsave.c
  --saves in the text format of the original DOS runtimes

 klaus.c, klausend.c
  --Klaustrophobia's three parts played as one game, and its epilogue

 dutch.c
  --the Dutch runtime's verbs, grammar words and messages (Querido)

 agtread.c, agxfile.c, gamedata.c, auxfile.c, filename.c
  --reading the game files (AGT and AGX), the dictionary and the
    secondary files; shared with the tools in Makefile.tools

 os_glk*.c
  --the Glk port: low level input/output, text layout, status line,
    pictures and music.  os_glk_internal.h lists its files.
*/


#include <ctype.h>
#include "agility.h"
#include "interp.h"
#include "exec.h"
#include "klaus.h"
#include "dutch.h"

/*   The following are AGT 'purity' flags; they turn off features of */
/* my interpreter that are not fully consistent with the original AGT */
/* and so could break some games. Some of these are trivial improvements; */
/* some are more radical and should be used with caution. Several are */
/* only useful if a game was designed with them in mind. */
/*   In all cases, setting the flag to 1 more closely follows the */
/* behavior of the original interpreters */
/* WARNING: Most of these haven't been tested in the non-default state. */
/* Most of these will eventually become variables settable by the user */
/*   or from a (possibly game-specific) configuration file */

rbool PURE_INPUT=1;  /* Is the input line bold? */

rbool PURE_TONE=0;  /* Is low level sound enabled? */


/*-------------------------------------------------------------------*/
/*  Misc. things to support the tokenizer and the dictionry.         */
/*-------------------------------------------------------------------*/

/* The following should not be changed without also changing the
   wtype enum statement in interp.h to match */
static const char* ext_voc[]=     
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


/*-------------------------------------------------------------------*/
/* Routines to read in and use various auxilary files.               */
/*   (.TTL, .INS, .VOC, .CFG)                                        */
/*-------------------------------------------------------------------*/

static rbool emptyline(unsigned char *s)
/* Check if s consists only of white space and control characters */
{
  unsigned char *p;
 
  for(p=s;*p!=0;p++)
    if (!rspace(*p) && *p>26) return 0;
  return 1;
}

/* No title file: the game's name and who made it */
static void print_plain_title(fc_type fc)
{
  char *s;

  writeln("");writeln("");
  s=formal_name(fc,fNONE);
  if (s!=NULL) {
    s[0]=toupper(s[0]);
    agt_center(1);
    agt_textcolor(AGT_EMPHASIS);
    writeln(s);
    agt_textcolor(AGT_DE_EMPHASIS);
    agt_center(0);
    rfree(s);
  }
  writeln("");writeln("");

  if (!agt_is_magx())
    writeln("This game was created with Malmberg and Welch's Adventure "
	    "Game Toolkit; it is being executed by");
  else writeln("This game is being executed by ");
  writeln("");
}

/* The title's TB_CENTER or TB_NOCENT. Boxed and Cosmoserve titles are
   centred; otherwise the title is centred unless most of its non-empty
   lines start with a space (that is, it was laid out by hand). */
static unsigned long title_centering(descr_line *buff,int first)
{
  int i, indented;

  if (box_title || aver==AGTCOS) return TB_CENTER;
  indented=0;  /* Lines starting with a space, less those that don't */
  for(i=first;buff[i]!=NULL;i++)
    if (!emptyline((uchar*)buff[i])) {
      if (rspace(buff[i][0])) indented++;
      else indented--;
    }
  return (indented<=0) ? TB_CENTER : TB_NOCENT;  /* includes aver==AGT135 */
}

/* Prints the title from buff; returns its height in lines */
static int print_title_text(descr_line *buff)
{
  int height;
  int skip_line; /* Skip first line: it has COLORS */

  skip_line=(buff[0]!=NULL && strncasecmp(buff[0],"COLORS",6)==0);
  for(height=0;buff[height]!=NULL;height++);

  if (!bold_mode) agt_textcolor(AGT_EMPHASIS);
  agt_clrscr();
  /* The runners that box the title (RUNF and MRUN) draw the box growing
     out from the middle of the screen; the port shows that if it can,
     from the title as it stands in the file. */
  if (!box_title || !agt_titlebox(buff,agx_file ? 0 : title_tail))
    textbox(buff+skip_line,height-skip_line,title_centering(buff,skip_line)|
	    ( bold_mode ? 0: TB_BOLD) | TB_TTL |
	    ( box_title ? TB_BORDER : 0));
  if (!bold_mode) agt_textcolor(AGT_DE_EMPHASIS); /* Bold off */
  return height;
}

/* Whether n lines are left below a title height lines tall */
static rbool lines_left(int height,int n)
{
  return height<=screen_height-n;
}

/* AGiliTy's own lines under the title, as many as fit */
static void print_credits(int height,rbool had_title)
{
  char *s;

  agt_textcolor(AGT_NORMAL);
  agt_center(1);
  if (had_title) {
    if (!agt_is_magx() && lines_left(height,6))
      writeln("[Created with Malmberg and Welch's Adventure Game Toolkit]");
    if (lines_left(height,9)) writeln("");
    if (lines_left(height,5)) writeln("This game is being executed by");
  }
  agt_textcolor(AGT_EMPHASIS);
  s=rmalloc(80);
  if (lines_left(height,5))
    snprintf(s,80,"AGiliTy: "
	    "The (Mostly) Universal AGT Interpreter  %s",version_str);
  else 
    snprintf(s,80,"Being run by AGiliTy  %s, "
	    "Copyright (C) 1996-99,2001 Robert Masenten",
	    version_str);
  writeln(s);
  rfree(s);
  agt_textcolor(AGT_DE_EMPHASIS);
  if (lines_left(height,5))
    writeln("Copyright (C) 1996-99,2001 by Robert Masenten"); 
  if (lines_left(height,3)) writeln(portstr);
  if (lines_left(height,10)) writeln("");
  agt_center(0);
}

static void print_title(fc_type fc)
{
  int height;
  descr_line *buff;
  rbool had_title;

  if (agx_file)
    buff=read_descr(title_ptr.start,title_ptr.size);
  else
    buff=read_ttl(fc);

  if (buff==NULL) {
    print_plain_title(fc);
    height=0;
  } else
    height=print_title_text(buff);
  had_title=(buff!=NULL);

  if (agx_file)
    free_descr(buff);
  else 
    free_ttl(buff);

  print_credits(height,had_title);
}



/* .INS reading routines -------------------------------------- */

void print_instructions(fc_type fc)
{
  char *buffer;
  uchar *s;

  writeln("INSTRUCTIONS:");
  if (open_ins_file(fc,1)) {   /* Instruction file exists */   
    while ( NULL!=(buffer=read_ins_line()) ) {
      for(s=(uchar*)buffer;*s!=0;s++) *s=trans_ascii[*s];
      writeln(buffer);
    }
  }
  writeln("");
}

/* Routines to build the verb menu from the .VOC information */

static void build_verbmenu(void)
{
  int i, n;
  char *p;
  
  verbmenu=rmalloc(vm_size*sizeof(menuentry));
  vm_width=0;
  for(i=0;i<vm_size;i++) {
    p=verbmenu[i];
    if (verbinfo[i].prep!=0)  /* "Put In" */
      snprintf(p,MENU_WIDTH,"%s %s",dict[verbinfo[i].verb],
	       dict[verbinfo[i].prep]);
    else
      snprintf(p,MENU_WIDTH,"%s",dict[verbinfo[i].verb]);
    p[0]=toupper(p[0]);
    if (verbinfo[i].prep!=0) {
      p=strchr(p,' ');
      if (p!=NULL) p[1]=toupper(p[1]);
    }
    n=strlen(verbmenu[i]);
    if (n>vm_width) vm_width=n;
  }
}

/* .CFG reading routines  -------------------------------------------- */

#define opt(s) (strcasecmp(optstr[0],s)==0)

/* These are the interpreter specific options; this is called
   from cfg_option in auxfile.c. */
void agil_option(int optnum,char *optstr[], rbool setflag, rbool lastpass)
{
  if (opt("ibm_char")) fix_ascii_flag=!setflag;
  else if (!lastpass) return; /* On the first pass through the game specific
				 file, we ignore all but the above options */
  else if (opt("tone")) PURE_TONE=setflag;
  else if (opt("input_bold")) PURE_INPUT=setflag;
  else if (opt("force_load")) FORCE_VERSION=setflag;
  else if (opt("stable_random")) stable_random=setflag;
  else if (!agt_option(optnum,optstr,setflag)) /* Platform specific options */
    rprintf("Invalid option %s\n",optstr[0]);
}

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






static void tokenise(char *buff)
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
/* Main game loop: Get player input and call the parser.             */
/*-------------------------------------------------------------------*/

/* The question after the game ends: the Dutch runtime's own, or one
   naming only the choices there is memory for */
static void ask_after_end(void)
{
  if (dutch_agt) {
    writestr(runtime_str(RS_END_ASK));
    return;
  }
  writestr("Would you like to ");
  if (restart_state!=NULL) writestr("restart, ");
  writestr("restore");
  if (undo_state!=NULL && can_undo)
    writestr(", undo,");
  else if (restart_state!=NULL) writestr(",");
  writestr(" or quit? ");
}

/* Offers a resurrection when the player has died with lives left;
   returns true if the player is back in the game. */
static rbool offer_resurrection(void)
{
  /* The classic runtimes resurrect the player MAX_LIVES times, so
     MAX_LIVES 1 still gives one second chance (AGT 1.7 EXECSUBS.PA4:
     Current_Life starts at 1 and Resurrect asks while it is no more
     than Max_Lives; RUN.PAS skips it only for Max_Lives 0).  AGT 1.35
     RUN.EXE does this with Magic Mansion.  The Master's Edition counts
     lives, the last of which is final.  Games of 1.8x never resurrect:
     finish_read() gives them one life. */
  int last_life = agt_is_classic_runtime() ? 0 : 1;

  if (curr_lives<=last_life) {
    if (max_lives>last_life) 
      gen_sysmsg(153,"$You$'ve used up all of $your$ lives.",MSG_MAIN,NULL);
    return 0;
  }
  if (curr_lives==max_lives)
    gen_sysmsg(151,"Hmmm.... so $you$'ve gotten $your$self killed. "
	       "Would you like me to try a resurrection?",MSG_MAIN,NULL);
  else gen_sysmsg(152,"<Sigh>  $You$'ve died *again*. "
		  "Would you like me to try another resurrection?",
		  MSG_MAIN,NULL);
  if (!yesno("? ")) {
    writeln(runtime_str(RS_AS_YOU_WISH));
    return 0;
  }
  curr_lives--;
  quitflag=deadflag=0;
  gen_sysmsg(154,
	     "$You$ emerge coughing from a cloud of dark green smoke.",
	     MSG_MAIN,NULL);
  writeln("");
  loc=resurrect_room-first_room;
  newlife_flag=1;
  set_statline();
  do_look=do_autoverb=1; 
  newroom();
  return 1;
}

/* One answer to "restart, restore, undo or quit?"; returns true once
   the game has been left one way or another. */
static rbool end_answer(const char *s)
{
  if (strncasecmp(s,"RESTART",7)==0) {
    if (restart_state==NULL) {
      writeln("Sorry, I'm unable to do that because of limited memory.");
      return 0;
    }
    restart_game();
    return 1;
  }
  if (strncasecmp(s,"RESTORE",7)==0) {
    if (loadgame()) return 1;
    writeln("(RESTORE failed)");
    return 0;
  }
  if (strncasecmp(s,"UNDO",4)==0) {
    if (!can_undo || undo_state==NULL) {
      writeln("Insufficiant memory to support UNDO");
      return 0;
    }
    putstate(undo_state);
    return 1;
  }
  if (toupper(s[0])=='Q' || (dutch_agt && toupper(s[0])=='E')) {
    quitflag=1;
    return 1;
  }
  return 0;
}

static void game_end(void)
{
  rbool done_flag;
  char *s;

  if (winflag || deadflag) {
    writeln("");writeln("");agt_center(1);
    if (winflag) 
      gen_sysmsg(148,"***** $You$ have won! *****",MSG_MAIN,NULL);
    if (deadflag)
      gen_sysmsg(147,"***** $You$ have died! *****",MSG_MAIN,NULL);
    writeln("");writeln("");agt_center(0);
  }
  if (deadflag && !endflag && offer_resurrection())
    return;
  writeln("");
  print_score();
  writeln("");
  done_flag=quitflag;  /* If player has QUIT, don't ask again */
  while (!done_flag && !quitflag) {
    ask_after_end();
    s=agt_readline(INPUT_GAME_OVER);
    done_flag=end_answer(s);
    rfree(s);
  }
  set_statline();
}


static void parse_loop(void)
/* This exists to deal with THEN lists; parse() handles the indiviudual
 commands */
{
  for(ip=0;ip>=0 && ip<MAXINPUT && input[ip]!=-1; ) {
    if (!parse() || quitflag || winflag || deadflag ||endflag) break;
    if (pending) break;
    if (ip>=0 && ip<MAXINPUT && input[ip]!=-1)
      writeln(""); /* Insert blank lines between commands when dealing
		      with THEN lists */
  }
}


/* Every original runtime, classic and Master's Edition, has one command
   that no game defines: PRINT ORDER FORM, typed as the whole line; from
   1.6 on, PRINT FORM too.  It sends ORDERFRM.AGT from the game's folder
   to the printer, showing it on the screen as it goes, clears the screen
   and adds 10 to the score, every time and whether or not the file is
   there.  It takes no turn.  The classic runtimes then describe the room
   again.  Adventure in Humongous Cave counts these 10 points in its 1000.
   The messages are the runtimes' own; here the form is only shown. */
/* Is s, the whole input line, the order form command? */
static rbool order_form_command(const char *s)
{
  static const char *const cmd[]={"PRINT ORDER FORM","PRINT FORM"};
  int ncmd=(aver>=AGT16) ? 2 : 1;  /* PRINT FORM from 1.6 on */
  int c, n;
  long i;

  if (aver>AGTME16) return 0;
  while (*s==' ') s++;
  for(c=0;c<ncmd;c++) {
    for(n=0;cmd[c][n] && toupper((uchar)s[n])==cmd[c][n];n++);
    if (cmd[c][n]==0) {
      for(i=n;s[i]==' ' || s[i]=='\r' || s[i]=='\n';i++);
      if (s[i]==0) return 1;
    }
  }
  return 0;
}

/* Show ORDERFRM.AGT line by line up to the DOS end of file mark, or the
   runtimes' message when it is missing */
static void show_order_form(void)
{
  char *form, line[256];
  long len, i;
  int n;

  form=game_folder_read(hold_fc,"ORDERFRM.AGT",&len);
  if (form==NULL) {
    writeln("THE ORDER FORM FILE (ORDERFRM.AGT) IS NOT ON THE DISK.");
    writeln("Write or call Softworks for information on ordering the");
    writeln("Adventure Game Toolket (AGT) and its associated Adventure "
	    "games.");
    writeln("");
    return;
  }
  writeln("OK");
  for(i=0,n=0;i<=len;i++) {
    if (i==len || form[i]=='\n' || form[i]==26) { /* 26: DOS end of file */
      line[n]=0;
      if (i<len || n>0) writeln(line);
      n=0;
      if (i<len && form[i]==26) break;
    } else if (form[i]!='\r' && n<(int)sizeof(line)-1)
      line[n++]=form[i];
  }
  rfree(form);
  agt_clrscr();
}

static rbool print_order_form(const char *s)
{
  if (!order_form_command(s)) return 0;

  cmd_saveable=0;
  show_order_form();
  writeln("You just received 10 extra points for printing the order form.");
  tscore+=10;
  old_score=tscore;
  if (agt_is_classic()) {
    writeln("");
    look_room();
  }
  set_statline();
  return 1;
}


static void mainloop(void)
{
  char *s;

  pending=PENDING_NONE;
  while(!quitflag)
    {
      prompt_out(PROMPT_COMMAND);  /* In menu mode the menu follows the prompt */
      if (menu_mode) 
	s=menu_cmd();  /* NULL unless a command was typed at the menu */
      else
	s=agt_readline(INPUT_COMMAND);
      if (s!=NULL) {
	if (dutch_agt && !pending) dutch_split_verbs(s);
	if (!pending && print_order_form(s)) {
	  rfree(s);
	  continue;
	}
	if (!pending) tokenise(s);   /* Tokenizes into input */
	rfree(s);
	if (!pending) parse_loop();
      } 
      if (pending) {
	if (pending==PENDING_RESTORE) loadgame();
	else if (pending==PENDING_RESTART) restart_game();
	else if (pending==PENDING_NEWGAME || pending==PENDING_QUIT) 
	  return; /* Quit or New game requested */
	pending=PENDING_NONE;	
      }
      if (winflag || deadflag || endflag || quitflag) 
	game_end(); 
    }
}


/*-------------------------------------------------------------------*/
/* Start up and shut down: Routines to initialise the game state and */
/*   clean up after the game ends.                                   */
/*-------------------------------------------------------------------*/

/* nomatch_aware: some metacommand header uses NOMATCH (-1).
   smart_look: no game command is LOOK with a noun, so LOOK <x> may
   be taken as EXAMINE <x>. */
static void scan_command_headers(void)
{
  int i;

  nomatch_aware=0; /* By default, not aware. */
  smart_look=1;  /*  By default, LOOK <x> --> EXAMINE */
  for(i=0;i<last_cmd;i++) {
    if (command[i].nouncmd==-1 || command[i].objcmd==-1 
	|| command[i].noun_adj==-1 || command[i].obj_adj==-1
	|| command[i].prep==-1) 
      nomatch_aware=1;
    if (command[i].verbcmd==ext_code[wlook] &&
	(command[i].nouncmd>0 || command[i].noun_adj>0
	 || command[i].objcmd>0 || command[i].obj_adj>0
	 || command[i].prep>0) )
      smart_look=0;
  }
}

/* Sets up undo_state and restart_state if memory allows, keeping
   MEM_MARGIN in hand; returns whether there is room to save at all. */
static int alloc_states(void)
{
  uchar *margin, *probe;
  int can_save;

  margin=rmalloc(MEM_MARGIN);  /* Preserve some work space */
  probe=getstate(NULL); /* Make sure we have space to save */
  can_save=(probe!=NULL);
  undo_state=(probe!=NULL) ? getstate(NULL) : NULL;
  restart_state=(undo_state!=NULL) ? getstate(NULL) : NULL;
  rfree(margin);
  rfree(probe);
  return can_save;
}

static int init(void)
{
  int i;

  init_vals();
  init_creat_fix();
  if (!agx_file) dict[0][0]=0;  /*  Turn "ANY" into "" */
  l_stat[0]=r_stat[0]=0; /* Clear the status line */
/*  lactor=lobj=lnoun=NULL;*/
  tscore=old_score=objscore=0;
  turncnt=0;
  curr_time=start_time;
  loc=start_room-first_room;
  cmd_saveable=0;
  first_visit_flag=newlife_flag=room_firstdesc=1;
  curr_lives=max_lives;

  /* Note: flag[0] is the debugging flag and is set elsewhere */
  if (FLAG_NUM<0) FLAG_NUM=0;
  dbgflagptr=flag=rrealloc(flag,sizeof(rbool)*(FLAG_NUM+1)); 
  for(i=1;i<=FLAG_NUM;i++) 
    flag[i]=0;
  dbgcntptr=agt_counter=rmalloc(sizeof(short)*(CNT_NUM+1));
  for(i=0;i<=CNT_NUM;i++)
    {agt_counter[i]=-1;}
  dbgvarptr=agt_var=rmalloc(sizeof(*agt_var)*(VAR_NUM+1));
  for(i=0;i<=VAR_NUM;i++)
    agt_var[i]=0;

  for(i=0;i<=maxnoun-first_noun;i++) {
    if (noun[i].position==NULL || noun[i].position[0]=='\0') 
      noun[i].pos_prep=0;
    else noun[i].pos_prep=-1;
    noun[i].pos_name=0;
    noun[i].initpos=noun[i].position;
  }

  scan_command_headers();

  pictable=rmalloc(sizeof(int)*maxpict);
  for(i=0;i<maxpict;i++) pictable[i]=i;
  init_state_sys(); /* Initialize the system for saving and restoring
		       game states */
  return alloc_states();
}



static void ext_dict(void)
/* Enter the vocabulary extensions into the dictionary */
{
  wtype i;
  for(i=wthe;i<=wabout;i++)
    ext_code[i]=add_dict(dutch_agt ? dutch_voc[i] : ext_voc[i]);
}


static void fix_dummy(void)
{
  int i;

 /* At this point, all occurances in the game file of the dictionary
    words have been converted to dictionary indices, and so as long as
    we don't change the dictionary index values, we can change the contents
    without interfering with the metacommand scanner (since it compares 
    dictionary indices, not actual strings) */

  if (!PURE_DUMMY) {
    for(i=0;i<DUMB_VERB && i<50+MAX_SUB;i++)
      dict[ syntbl[auxsyn[i+BASE_VERB]] ][5]=' ';
	   /* Convert underscores into spaces: 
	      i.e. 'dummy_verb5' -> 'dummy verb5' */
    dict[ syntbl[auxsyn[VERB_CHANGE_LOCATIONS]] ][6]=' '; /* change_locations */
    dict[ syntbl[auxsyn[VERB_MAGIC_WORD]] ][5]=' '; /* magic_word */
  }

  if (!PURE_SUBNAME)     /* Replace the 'e' by a space */
    for(i=0;i<MAX_SUB;i++)
      snprintf(dict[sub_name[i]],25,"subroutin %d",i+1);
  /* This must be no longer than 25 characters with the terminating null */
  
  /* Now set PURE_DOT based on whether any dictionary word 
     contains a period. */
  if (agt_is_18x()) PURE_DOT=0;
  else {
    PURE_DOT=FORCE_PURE_DOT;
    for(i=0;i<dp && !PURE_DOT;i++)
      if (strchr(dict[i],'.')!=NULL &&    /* i.e. dict[i] contains period */
	  i!=ext_code[wp])   /* The period itself _is_ a dictionary word:
				avoid this false match */
	PURE_DOT=1;
  }
}


/* char *v */

/* print_license's text after the heading, one entry to a line */
static const char *const license_text[]={
  "",
  "  This is an interpreter for game files created with Malmberg and "
   "Welch's _Adventure Game Toolkit_. AGiliTy is universal in the "
   "sense that it understands and interprets most of the many versions "
   "of the AGT game file format.",
  "  It is *not* a port of the original interpreters but rather a "
   "completely new interpreter built around the game file format; "
   "while it follows the original interpreters on most things, there "
   "are some differences which are described in the file "
   "'readme.agility' which should have come with this program.",
  "",
  "  This software is copyright 1996-1999,2001 by Robert Masenten ",
  "  This program is free software; you can redistribute it and/or "
   "modify it under the terms of version 2 of the GNU General "
   "Public License as published by the Free Software Foundation.",
  "  This program is distributed in the hope that it will be useful, "
   "but WITHOUT ANY WARRANTY; without even the implied warranty of "
   "MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the "
   "GNU General Public License for more details.",
  "  You should have received a copy of the GNU General Public "
   "License along with this program; if not, write to the Free "
   "Software Foundation, Inc., 59 Temple Place, Suite 330, "
   "Boston, MA  02111-1307  USA",
  "",
  "  Bugs can be reported at this project's GitHub page at "
   "https://github.com/DavidKinder/Windows-AGiliTy/",
  "",
  "ACKNOWLEDGMENTS",
  "Thanks to Jay Goemmer, who has sent me pages and pages of "
   "comments and bug reports; "
   "David Kinder, responsible for the Amiga and Windows ports and a "
   "source of much valuble feedback; "
   "David Youd, who has uncovered many subtle and complex bugs in "
   "both AGiliTy and Magx; "
   "Mitch Mlinar, who has contributed several patches and other "
   "suggestions; "
   "all of those who have sent me suggestions and bug reports, "
   "including "
   "Audrey DeLisle (responsible for the red smoke), David Doherty,"
   "Al Golden, "
   "John Hartnup, Walter Isaac, Sami Kivela, Alexander Lehmann, "
   "Grant E. Metcalf, "
   "Paul Mikell, Adam Myrow, Olav Nielsen, "
   "D.J. Picton, Kevin Soucy, Ben Straub, \"Grand Moff Tarkin\", "
   "Adam Thornton, "
   "Mark Tilford, David Turpin, and Gil Williamson; "
   "Volker Blasius,"
   " original maintainer of the Interactive Fiction Archive; "
   "Robert Pelak, who suggested the name \"AGiliTy\"; "
   "and to everyone on Rec.arts.int-fiction who suggested names for "
   "my interpreter.",
  "",
  "SPECIAL VERBS RECOGNIZED",
  "These are all of the special verbs recognized by the interpreter:",
  "  SCORE  Print out your score.",
  "  NOTIFY Turn score notification on and off.",
  "  INSTRUCTIONS or INS  Display the instructions for the game.",
  "  INTRODUCTION or INTRO  Repeat the introduction of the game.",
  "  VIEW <picture>  Views an illustration. (Not supported on all "
   "platforms.)",
  "  BRIEF   Don't print room descriptions for rooms you've seen.",
  "  VERBOSE  Print room descriptions even  for rooms you've already "
   "seen.",
  "  LIST EXITS  List the exits from a room.",
  "  LISTEXIT ON/OFF  Turn on/off automatic listing of exits.",
  "  SCRIPT  Start sending a transcript to a file.",
  "  UNSCRIPT  Stop creating a transcript.",
  "  SOUND ON, OFF  Turn sound on/off.",
  "  LOG  Start sending all of your commands to a file.",
  "  REPLAY <number>  Replay your commands from a file, "
   "executing one every <number> seconds.",
  "  REPLAY FAST  Replay your commands from a file without waiting "
   "for you to read the scrolling text.",
  "  REPLAY STEP  Replay your commands from a file, "
   "one for every keypress.",
  "  AGILDEBUG  Access debugging commands.",
  "  MENU  Toggle menu mode on or off.",
  "  OOPS  Correct a word you just mistyped; must be the first "
   "command on a line.",
  "  UNDO  Undo your last move; must be the first command on a line.",
  "  SAVE  Save the game.",
  "  RESTORE  Restore the game.",
  "  RESTART  Restart the game.",
  "  QUIT  Quit.",
  ""
};

static void print_license(void)
{
  size_t i;

  writeln("AGiliTy");
  writestr("The (Mostly) Universal AGT Interpreter, ");
  writeln(version_str);
  writeln("  Copyright (C) 1996-1999,2001 by Robert Masenten");
  writestr("[");writestr(portstr);writeln("]");
  writeln("-----------------------------------------------------------");
  for(i=0;i<sizeof(license_text)/sizeof(license_text[0]);i++)
    writeln(license_text[i]);
}


/* This is a hack to get rid of the "What Now?" prompt. */
static void fix_prompt(void)
{
  descr_line *d;

  if (err_ptr==NULL) return;
  d=read_descr(err_ptr[0].start,err_ptr[0].size);
  if (d==NULL) return;
  if (strncasecmp(d[0],"What Now?",9)==0)
    err_ptr[0].size=err_ptr[0].start=0;
  free_descr(d);
}


static void close_game(void); /* Called by setup_game, and so needs
				 to be defined here. */

/* The options and modes a game starts with, before any configuration
   file is read */
static void reset_options(fc_type fc)
{
  bold_mode=0;
  rm_acct=1;rm_trap=1;  
  ralloc_cnt=rfree_cnt=0;
  mars_fix=0; no_auxsyn=0;
  debug_disambig=0;debug_any=1;
  dbg_nomsg=1; /* Supress output of MSG arguments to metacommands */
  textbold=0;debug_mode=0;aver=0;
  verboseflag=1;notify_flag=0;logflag=0;menu_mode=0;
  fast_replay=0;
  stable_random=BATCH_MODE || make_test;
  if (make_test) BATCH_MODE=0;
  hold_fc=fc;
  set_default_filenames(fc);
}

/* Reads the configuration files and the game and gets its tables ready */
static void load_game(fc_type fc)
{
  init_stack();
  read_config(agt_globalfile(0),1);   /* Global configuration file */

  read_game_config(fc,0); /* First pass through game specific config file */
  build_trans_ascii();
  writeln("Loading game...");
  if (!read_agx(fc,0) && !readagt(fc,0)) 
    fatal("Unable to load game.");
  if (have_opt) 
    menu_mode=opt_data[5];   /* See agtread.c for discussion of OPT file
				format */
  read_game_config(fc,1); /* Second pass, now the game is loaded */
  if (min_ver>AGIL_VERID) {
    if (FORCE_VERSION) 
      agtwarn("This game requires a later version of AGiliTy.",0);
    else
      fatal("This game requires a later version of AGiliTy.");
  }
  sort_cmd();
  ext_dict(); 
  build_verbmenu(); 
  fix_dummy(); /* Prevent player from calling dummy verbs or subroutines by 
		    typing 'Subroutine n' on the command line */
  klaus_setup();
}

/* The intro (before or after the title, as the game asks), the title and
   the instructions/information menu */
static void show_opening(fc_type fc)
{
  char choice;
  rbool have_ins;

  if (intro_first && intro_ptr.size>0) {
    agt_clrscr();
    print_descr(intro_ptr,1);
    wait_return();
  }
  if (agt_is_me()) {
    musiccmd(MUSIC_REPEAT_OWN,0); /* MRUN plays <game>.MUC on repeat from the start */
    pictcmd(PICT_TITLE,0); /* Show title image, if there is one */
  }
  print_title(fc);
  have_ins=open_ins_file(fc,0);
  do {
    if (have_ins) 
      writestr("Choose <I>nstructions, <A>GiliTy Information, "
	       "or <other> to start the game");
    else 
      writestr("Choose <A>GiliTy Information or <other> to start the game");
    choice=tolower(agt_getchar());  /* Wait for keypress */
    agt_clrscr();
    if (have_ins && choice=='i') print_instructions(fc);
    else if (choice=='a') print_license();
  } while ( (choice=='i' && have_ins) || choice=='a');
  close_ins_file();
  if (!intro_first && intro_ptr.size>0) {
    print_descr(intro_ptr,1);
    wait_return();
    agt_clrscr();
  }
}

static fc_type setup_game(fc_type fc)
/* game_name is the common filename of the AGT game files */
{
  int can_save;

  reset_options(fc);
  load_game(fc);
  can_save=init();
  if (!agx_file) open_descr(fc);
  fix_prompt(); /* Kill off 'What Now?' prompt. */
  if (BATCH_MODE || make_test) 
    set_test_mode(fc);
  start_interface(fc);
  show_opening(fc);
  if (maxroom<first_room) {close_game();exit(EXIT_SUCCESS);}
  set_statline();
  if (can_save==0) {
    writeln("[Insufficiant memory to support SAVE, RESTORE, or UNDO]");
  }
  else if (undo_state==NULL) 
    writeln("[Insufficiant memory to support UNDO]");
  do_look=do_autoverb=1;
  newroom();  
  rm_acct=1; /* Turn on memory allocation accounting */
  return fc;
}


static void close_game(void)
{
  if (agx_file)
    agx_close_descr();
  else
    close_descr();
  musiccmd(MUSIC_CLEANUP,-1);  /* Clean up */
  close_interface();

 /* Now free everything in sight; this _shouldn't_ be necessary,
    but why take chances? */
  free_all_agtread();
  rfree(restart_state);rfree(undo_state);
  rfree(pictable);rfree(save_lnoun);
  rfree(verbptr);rfree(verbend);
  rfree(agt_counter);rfree(agt_var);
  free_creat_fix();
  flag=rrealloc(flag,sizeof(rbool)); /* Preserve the debugging flag */
}


void run_game(fc_type fc)
{
  fc_type next=NULL;

  pending=PENDING_NONE;
  do {
    if (pending==PENDING_NEWGAME) {
      release_file_context(&fc);
      if (next!=NULL)
	reset_random();  /* Klaustrophobia: as if the next part were a new run */
      fc=setup_game(new_game());
    }
    else setup_game(fc);
    pending=PENDING_NONE;
    mainloop();
    next=klaus_next_part();  /* Klaustrophobia goes on to its next part */
    close_game();
    if (next!=NULL) agt_newgame(next);
  } while (pending==PENDING_NEWGAME);
  release_file_context(&fc);
}


