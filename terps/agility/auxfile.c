/*  auxfile.c--  Routines for reading and parsing the various secondary */
/*    data files:  OPT, VOC, TTL, INS, CFG                    */        
/* Copyright (C) 1996-1999,2001    Robert Masenten            */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                            */
/* This is part of the source for both AGiliTy: the (Mostly) Universal */
/*       AGT Interpreter and for the Magx adventure game compiler.    */

#include <assert.h>
#include <ctype.h>
#include "agility.h"

title_anim_t title_anim;  /* How to show the title; set by read_ttl() */
int title_tail;
title_credit_t title_credit[MAX_TITLE_CREDITS];
int title_credits;  /* How the original runner ends the title; see read_ttl() */


/* ------------------------------------------------------------------- */
/* Purity flag initialization                                          */
/*    Logically, these belong in gamedata.c, but I wanted to keep them */
/*    near the CFG reading routines.                                   */
/* ------------------------------------------------------------------- */
/*   The following are AGT 'purity' flags; they turn off features of */
/* my interpreter that are not fully consistent with the original AGT */
/* and so could break some games. Some of these are trivial improvements; */
/* some are more radical and should be used with caution. Several are */
/* only useful if a game was designed with them in mind. */
/*   In all cases, setting the flag to 1 more closely follows the */
/* behavior of the original interpreters */
/* WARNING: Many of these haven't been tested extenstivly in the non-default 
   state. */ 


rbool PURE_ANSWER=0; /* For ME questions, requires that AND-separated
			  answers be in the same order in the player's
			 answer as they are in the game file. According
			 to the AGT documentation, AND should ignore 
			 the order, but the original AGT interpreters
			 (at least the one I've tested) don't conform 
			 to this. */

rbool PURE_TIME=1; /* Set to 0 causes time to always be increased 
			    by delta_time rather than by a random amount
			between 0 and delta_time. Only really of any use
			to a game author who wanted to write a game
			explicitly for AGiliTy. */

rbool PURE_AND=1; /* increment the turn counter for each noun in a
 	            chain of <noun> AND <noun> AND ... If 0, the turn
		     counter will only be incremented by one in such a case. 
		     (need to do something about metacommands, as well...) */

rbool PURE_METAVERB=1; /* If set, ANY and AFTER commands are run even
			   if you type in a metaverb (SAVE, RESTORE,...
			   that is, any verb that doesn't cause time to
			   pass). Verb specific metacommands are _always_ 
			   run. */

rbool PURE_ROOMTITLE=1;  /* If 0, the interpreter will print out room
			   names before room descriptions even for 
			   pre-ME games */			 

rbool PURE_SYN=0; /* Treats synonyms as nouns when parsing: that is, they
		       must show up only as the last word and they have the
		       same priority as noun matches during disambiguation.
		      If this is 0, then synonyms can appear anywhere in 
		       the name the player types in but are still
		       disambiguated as nouns. */

rbool PURE_NOUN=0; /* _Requires_ a noun to end a word. This is only
			 imperfectly supported: if there are no other 
			 possible matches the parser will take the adjective-
			 only one anyhow. Frankly, I can't think of any reason
			 to set this to 1, but it's included for completeness
			 sake (and for any AGT Purists out there :-) ) */

rbool PURE_ADJ=1; /* Picks noun/syn-matches over pure adj matches
		       when disambiguating. This is redundant if PURE_NOUN=1
		       since in that case pure adjective matches will
		       be rejected anyhow. */

rbool PURE_DUMMY=0;  /* If set, the player can running dummy verbs
			 in the game by typing 'dummy_verb3'; otherwise,
			 this will produce an error message */

rbool PURE_SUBNAME=0; /* If set, the player can run subroutines from
			  the parse line by typing (e.g.) 'subroutine4' 
			  (yes, the original AGT interpreters actually
			  allow this). If cleared, this cheat isn't
			  available */
rbool PURE_PROSUB=0;  /* If clear, then $you$ substitutions are done
			everywhere $$ substitutions are, even in 
			messages written by the game author.
			If set, these substitutions are only made
			in internal game messages */

rbool PURE_HOSTILE=1;  /* =0 Will allow you to leave a room with a hostile
			   creature if you go back the way you came */
rbool PURE_ALL=1;        /* =0 will cause the parser to expand ALL */
rbool PURE_DISAMBIG=1;   /* =0 will cause intelligent disambiguation */
rbool PURE_GETHOSTILE=1;  /* =0 will prevent the player from picking things
			    up in a room with a hostile creature */

rbool PURE_OBJ_DESC=1;    /* =0 prevents [providing light] messages
			  from being shown */

rbool PURE_ERROR=1;    /* =1 means no GAME ERROR messages will be printed
			 out */

rbool PURE_SIZE=1;  /* =0 eliminates size/weight limits on how many
		      things the player can wear or carry. (But it's
		      still impossible to pick things up that are 
		      in themselves larger than the player's capacity) */

rbool PURE_GRAMMAR=1; /* =0 prints error messages if the player uses a 
			built in verb with an extra object.
			(e.g. YELL CHAIR). Otherwise, the extra object
			will just be ignored. */

rbool PURE_SYSMSG=1; /* =0 causes AGiliTy to always use the default
		       messages even if the game file has its own
		       standard error messages. */

rbool PURE_AFTER=1; /* =0 causes LOOK and other end-of-turn events
		       to happen *before* AFTER commands run.  */

rbool PURE_PROPER=1; /* Don't automatically treat creatures as proper nouns */

rbool TWO_CYCLE=0;  /* AGT 1.83-style two-cycle metacommand execution. */
rbool FORCE_VERSION=0;  /* Load even if the version is wrong. */


/*-------------------------------------------------------------------------*/
/* .CFG reading routines                                                   */
/*-------------------------------------------------------------------------*/

/* The main interpreter handles configuration in this order:
   1) Global configuration file
   2) First pass through game specific CFG to get the settings for
       SLASH_BOLD and IBM_CHAR which we need to know _before_ reading
       in the game.
   3) Read in the game.
   4) Main pass through game specific CFG. Doing it here ensures that
      its settings will override those in the gamefile.
  Secondary programs (such as agt2agx) usually only call this once, for
  the game specific configuration file.
      */

#define opt(s) (strcasecmp(optstr[0],s)==0)

/* The configuration options that just set or clear one flag; see
   cfg_flag_def in agility.h.  agtout lists the CFG_STORED ones. */
const cfg_flag_def cfg_flags[]={
  {"slash_bold",&bold_mode,CFG_FIRSTPASS|CFG_STORED},
  {"irun",&irun_mode,CFG_STORED},
  {"block_hostile",&PURE_HOSTILE,CFG_STORED},
  {"get_hostile",&PURE_GETHOSTILE,CFG_STORED},
  {"pure_answer",&PURE_ANSWER,CFG_STORED},
  {"const_time",&PURE_TIME,CFG_INVERT|CFG_STORED},
  {"fix_multinoun",&PURE_AND,CFG_INVERT|CFG_STORED},
  {"fix_metaverb",&PURE_METAVERB,CFG_INVERT|CFG_STORED},
  {"roomtitle",&PURE_ROOMTITLE,CFG_INVERT|CFG_STORED},
  {"pure_synonym",&PURE_SYN,CFG_STORED},
  {"adj_noun",&PURE_ADJ,CFG_INVERT|CFG_STORED},
  {"pure_dummy",&PURE_DUMMY,CFG_STORED},
  {"pure_subroutine",&PURE_SUBNAME,CFG_STORED},
  {"pronoun_subs",&PURE_PROSUB,CFG_INVERT|CFG_STORED},
  {"verbose",&verboseflag,CFG_STORED},
  {"alt_any",&mars_fix,CFG_STORED},
  {"smart_disambig",&PURE_DISAMBIG,CFG_INVERT|CFG_STORED},
  {"expand_all",&PURE_ALL,CFG_INVERT|CFG_STORED},
  {"object_notes",&PURE_OBJ_DESC,CFG_STORED},
  {"error",&PURE_ERROR,CFG_INVERT},
  {"ignore_size",&PURE_SIZE,CFG_INVERT},
  {"check_grammar",&PURE_GRAMMAR,CFG_INVERT|CFG_STORED},
  {"default_errors",&PURE_SYSMSG,CFG_INVERT},
  {"pure_after",&PURE_AFTER,CFG_INVERT|CFG_STORED},
  {"proper_creature",&PURE_PROPER,CFG_INVERT},
  {NULL,NULL,0}
};

static const cfg_flag_def *find_cfg_flag(const char *name)
{
  const cfg_flag_def *f;

  for(f=cfg_flags;f->name!=NULL;f++)
    if (strcasecmp(name,f->name)==0) return f;
  return NULL;
}

static void cfg_option(int optnum,char *optstr[], rbool lastpass)
/* This is passed each of the options; it is responsible for parsing
   them or passing them on to the platform-specific option handler
   agt_option() */
/* lastpass is set if it is the last pass through this configuration
   file; it is false only on the first pass through the game specific
   configuration file during the run of the main interpreter */
{
  rbool setflag;
  const cfg_flag_def *f;

  if (optnum==0 || optstr[0]==NULL) return;

  if (strncasecmp(optstr[0],"no_",3)==0) {
    optstr[0]+=3;
    setflag=0;
  } else setflag=1;

  f=find_cfg_flag(optstr[0]);
  if (f!=NULL && (lastpass || (f->flags&CFG_FIRSTPASS)))
    *f->flag=(f->flags&CFG_INVERT) ? !setflag : setflag;
  else if (!lastpass) { 
    /* On the first pass, we ignore all but a few options */
    agil_option(optnum,optstr,setflag,lastpass); 
    return;
  }
  else if (opt("debug")) {
    if (!agx_file && aver<=AGTME10) debug_mode=setflag;
    if (setflag==0) debug_mode=0; /* Can always turn debugging support off */
  }
  else if (opt("fixed_font")) font_status=1+!setflag;
  else agil_option(optnum,optstr,setflag,lastpass);
}

#undef opt

#define MAX_CFG_TOKENS 50

/* Returns false if it there are too many tokens on the line */
static rbool parse_config_line(char *buff, rbool lastpass)
{
  /* Up to MAX_CFG_TOKENS+1 entries are set, and then the NULL after them */
  char *opt[MAX_CFG_TOKENS+2], *p;
  int optc;
  
  optc=0;
  opt[0]=NULL;
  for(p=buff;*p;p++) {
    if (isspace(*p)) {  /* Whitespace */
      if (opt[optc]!=NULL) {/*... which means this is the first whitespace */
	if (optc==MAX_CFG_TOKENS) return 0; /* Too many */
	opt[++optc]=NULL;
      }
      *p=0;
    } else  /* No whitespace */
      if (opt[optc]==NULL) /* ...this is the first non-whitespace */
	opt[optc]=p;
  }
  if (opt[optc]!=NULL) opt[++optc]=NULL;
  cfg_option(optc,opt,lastpass);
  return 1;
}


/* For the meaning of lastpass, see comments to cfg_option() above */
void read_config(genfile cfgfile, rbool lastpass)
{
  char buff[100];

  if (lastpass) {
    /* Default to smart disambiguation for 1.5 onwards */
    if (aver>=AGT15) PURE_DISAMBIG=0;
  }

  if (!filevalid(cfgfile,fCFG)) return;

  while(readln(cfgfile,buff,99)) {
    if (buff[0]=='#') continue; /* Comments */
    /* Now we parse the line into words, with opt[] pointing at the words
       and optc counting how many there are. */  
    if (!parse_config_line(buff,lastpass))
      rprintf("Too many tokens on configuration line.\n");
  }
  readclose(cfgfile);
}

/* Read the game's own <game>.CFG, if it has one */
void read_game_config(fc_type fc, rbool lastpass)
{
  read_config(openfile(fc,fCFG,NULL,0),lastpass);
}



/*-------------------------------------------------------------------------*/
/* Read OPT file                                                          */
/*  (most of these routines used to be in agil.c)                          */
/*-------------------------------------------------------------------------*/

/* .OPT reading routines */
/* I've put the comments on the format here because they don't really
   belong anywhere else. (Maybe in agility.h, but I don't want to further 
   clutter that already quite cluttered file with something as peripheral
   as this) */
/* OPT file format:  the .OPT file consists of OPT_SIZE (14) bytes. They are:
   0  Screen size(0=43/50 rows, 1=25 rows)
   1  Status line(1=top, 0=none, -1=bottom)
   2  Unknown, always seems to be 0
   3  Put box around status line?
   4  Sound on?
   5  Menus on?
   6  Fixed input line?
   7  Print transcript?
   8  Height of menus (3, 4, 5, 6, 7, or 8)
   9  Unknown, always seems to be 0
   10-13  Color scheme: output/status/input/menu, specified in DOS attribute
      format (Bbbbffff,  B=blink, b=backround, f=foreground, 
      MSB of foreground specifies intensity ("bold") ). */
/* The interpreter ignores almost all of this. */
   
void read_opt(fc_type fc)
{
  char *errstr;
  genfile optfile;

  have_opt=0;
  optfile=openfile(fc,fOPT,NULL,0); 
  if (filevalid(optfile,fOPT)) {
    if (!binread(optfile,opt_data,OPT_SIZE,1,&errstr)) 
      fatal("Invalid OPT file.");
    have_opt=1;
    readclose(optfile);
  }
}


/*-------------------------------------------------------------------------*/
/* Read and process TTL                                                    */
/*  (most of these routines used to be in agil.c)                          */
/*-------------------------------------------------------------------------*/

/* Shades of Gray uses a custom interpreter that prints out the names
   of the authors as the program loads. */
/* Normally I wouldn't bother with this, but Shades of Gray is probably
   the best known of all AGT games */

#define SOGCREDIT 7
static const char *sogauthor[SOGCREDIT]={
  "Mark \"Sam\" Baker",
  "Steve \"Aaargh\" Bauman",
  "Belisana \"The\" Magnificent",
  "Mike \"of Locksley\" Laskey",
  "Judith \"Teela Brown\" Pintar",
  "Hercules \"The Loyal\" SysOp",
  "Cindy \"Nearly Amelia\" Yans"
};

/* The 1997 re-release came with a newer interpreter (S_RUN.EXE) that
   prints plainer names, three columns apart, and a last line of its own.
   The two releases have the same title file, so the game is told by its
   signature. */

#define SOG97_SIG 0xE16CL
#define SOG97CREDIT 6
static const char *sog97author[SOG97CREDIT]={
  "Mark Baker",
  "Steve Bauman",
  "Liz Ellison",
  "Cindy Yans",
  "Mike Laskey",
  "Judith Pintar"
};
static const char *sog97last="and Hercules (a CIS GAMERS Forum SysOp)";

/* The 1997 re-release of Cosmoserve has an empty box for a title: its
   interpreter (C_RUN.EXE) types the title into the box itself, as if at a
   terminal, and corrects "BBS-Addicted" to "BBS-Enslaved" on the way.
   These are the lines it leaves behind; the Glk port replays the typing
   (GAGT_COSMOS97_TITLE in os_glk_cosmos97.h).  Positions are relative to the top
   left corner of the box, as there; these are the script's last state
   (its texts start one column early with a space, and it types each line
   on row 7 before moving it up).  Change the two together. */

#define COSBOX_WIDTH 53
#define COSBOX_HEIGHT 16

static const struct {int row, col; const char *text;} coscredit[]={
  {5,17,"C O S M O S E R V E"},
  {6,7,"An Adventure Game for the BBS-Enslaved"},
  {7,15,"Written by Judith Pintar"},
  {10,7,"/EXIT"}
};

static void cosmos97_title(descr_line *buff, int height)
/* If the title is the empty box of Cosmoserve 97, fill it in */
{
  int top, left, i, j;
  size_t k;

  for(top=1;top<height;top++)  /* Line 0 is COLORS */
    if (strlen(buff[top])>1) break;
  if (top+COSBOX_HEIGHT>height+1) return;
  for(left=0;rspace(buff[top][left]);left++);
  for(i=2;i<COSBOX_HEIGHT-3;i++) {
    if (strlen(buff[top+i])<(size_t)left+COSBOX_WIDTH) return;
    for(j=4;j<COSBOX_WIDTH-5;j++)
      if (buff[top+i][left+j]!=' ') return;
  }
  for(k=0;k<sizeof(coscredit)/sizeof(coscredit[0]);k++)
    memcpy(buff[top+coscredit[k].row]+left+coscredit[k].col,
	   coscredit[k].text,strlen(coscredit[k].text));
  title_anim=TITLE_COSMOS97;
}

static void sog_credit(descr_line *buff, int row, int col, const char *text)
/* Put one name into line row of the title, and note it for the Glk port,
   which prints the names in turn as the interpreters did (TITLE_CREDITS) */
{
  if (strlen(text)+col>=strlen(buff[row])) return;
  memcpy(buff[row]+col,text,strlen(text));
  if (title_credits<MAX_TITLE_CREDITS) {
    title_credit[title_credits].row=row-1;  /* Line 0 is COLORS */
    title_credit[title_credits].col=col;
    title_credit[title_credits].text=text;
    title_credits++;
  }
  title_anim=TITLE_CREDITS;
}

static void sog_credits(descr_line *buff, int height)
/* Put the Shades of Gray authors' names into the title, as its
   interpreters print them while the game loads: the box first, then a
   name about every second and a quarter */
{
  int i;

  if (height<17) return;
  if (game_sig==SOG97_SIG) {
    for(i=0;i<SOG97CREDIT;i++) 
      sog_credit(buff,i+8,8+3*i,sog97author[i]);
    sog_credit(buff,15,6,sog97last);
  } else
    for(i=0;i<SOGCREDIT;i++) 
      sog_credit(buff,i+8,9+i,sogauthor[i]);
}

static void fix_title(descr_line *buff, int height)
/* What the games' own interpreters add to the title file's text.  (The
   1.8x '$' line is handled as the file is read, since it is dropped.) */
{
  if (agt_is_soggy_runtime()) sog_credits(buff,height);
  if (agt_is_cosmos_runtime()) cosmos97_title(buff,height);
}

static rbool check_dollar(char *s)
/* Determines if s consists of an empty string with a single dollar sign
 and possibly whitespace */
{
  rbool dfound;
  dfound=0;
  for(;*s!=0;s++)
    if (*s=='$' && !dfound) dfound=1;
    else if (!rspace(*s)) return 0;
  return dfound;
}

descr_line *read_ttl(fc_type fc)
{
  genfile ttlfile;
  int i, j, height, raw, blank;
  rbool endmark;
  descr_line *buff; 

  ttlfile=openfile(fc,fTTL,NULL,0);
		   /* "Warning: Could not open title file '%s'." */ 
  title_anim=TITLE_STILL;
  title_tail=0;
  title_credits=0;
  if (!filevalid(ttlfile,fTTL)) return NULL;
  build_fixchar();

  buff=rmalloc(sizeof(descr_line));
  i=0;
  endmark=0;
  while( NULL!=(buff[i]=readln(ttlfile,NULL,0)) ) {
    if (strncmp(buff[i],"END OF FILE",11)==0) {endmark=1; break;}
    /* The Atari ST release of The Artisan's Tomb ships a .TTL that is a
       binary scratch file of the compiler's, opening with the banner the
       compiler writes to its data files; it holds no title. */
    else if (i==0 && strstr(buff[i],">> Temporary data file of strings")!=NULL)
      break;
    else if (agt_is_18x() && check_dollar(buff[i]))
      statusmode=STATUS_NONE;
    else {
      for(j=0;buff[i][j]!=0;j++) 
	buff[i][j]=fixchar[(uchar)buff[i][j]];
      /* Advance i and set the next pointer to NULL */
      buff=rrealloc(buff,sizeof(descr_line)*(++i + 1));
      buff[i]=NULL;
    }
    rfree(buff[i]); 
  }  
  readclose(ttlfile);

  /* The original runners read the title a line ahead and stop at the end
     of the file without printing the line they have just read, so they
     never show its last line (which is why so many titles end in a line of
     asterisks); an "END OF FILE" line is the one left out when there is
     one.  A ^Z is the end of the file to them.  Before the blank lines at
     the end are discarded below, record what the box of the runners that
     draw one (box_title) ends with: title_tail blank lines after the last
     line kept here, or, at -1, without that line. */
  for(raw=0;raw<i;raw++)
    if (buff[raw][0]==0x1A) break;
  for(blank=0;blank<raw && strlen(buff[raw-1-blank])<=1;blank++);
  if (endmark) title_tail=blank;
  else title_tail=(blank>0) ? blank-1 : -1;

  rfree(buff[i]);
  while(buff[i]==NULL || strlen(buff[i])<=1) { /* Discard 'empty' lines */
    if (i==0) break;
    rfree(buff[i]);
    i--;
  } 
  height=i;

  fix_title(buff,height);
  return buff;
}

void free_line_list(descr_line *lines)
{
  int i;
  if (lines==NULL) return;
  for(i=0;lines[i]!=NULL;i++)
    rfree(lines[i]);
  rfree(lines);
}


/*-------------------------------------------------------------------------*/
/* Read and convert VOC                                                    */
/*  (most of these routines used to be in agil.c)                          */
/*-------------------------------------------------------------------------*/


static char *newvoc[]={"1 Menu","1 Restart","1 Undo"};
static int newindex=0; /* Points into newvoc */

static void add_verbrec(char *verbline,rbool addnew)
{
  char s[3],*p;

  while(rspace(*verbline)) verbline++;
  if (*verbline==0 || verbline[0]=='!') return; /* Comment or empty line */

  /* The following guarentees automatic initialization of the
     verbrec structures */
  if (!addnew) 
    while (newindex<3 && strcasecmp(verbline+2,newvoc[newindex]+2)>0) 
      add_verbrec(newvoc[newindex++],1);
  
  verbinfo=rrealloc(verbinfo,(vm_size+1)*sizeof(verbentry_rec));

  s[0]=verbline[0];s[1]=0;
  verbinfo[vm_size].objnum=strtol(s,NULL,10)-1;

  verbline+=2; /* Skip over number */

  verbinfo[vm_size].verb=verbinfo[vm_size].prep=0;
  p=verbline;
  if (*p!=0) {
    while(*p && !rspace(*p)) p++;
    if (*p!=0) {
      *p=0;
      p++;
    }
    verbinfo[vm_size].verb=search_dict(verbline);
    if (verbinfo[vm_size].verb==-1) {
      verbinfo[vm_size].verb=0;return;}
    if (*p!=0) {
      verbinfo[vm_size].prep=search_dict(p);
      if (verbinfo[vm_size].prep==-1) 
	verbinfo[vm_size].prep=0;
    }
  }
  vm_size++;
}

static void init_verbrec(void)
/* Need to insert special verbs into verbinfo */
/* Fill in vnum field */
/* UNDO, RESTART, MENU  */
{
  verbinfo=NULL;
  vm_size=0;  
  newindex=0;
  if (freeze_mode) newindex=1;  /* Don't include MENU option if we can't
				   use it. */
}

static void finish_verbrec(void)
{
  for(;newindex<3;newindex++) add_verbrec(newvoc[newindex],1);
}


void read_voc(fc_type fc)
{
  char linbuf[80];
  genfile vocfile;

  init_verbrec();
  vocfile=openfile(fc,fVOC,NULL,0); 
  if (filevalid(vocfile,fVOC)) {  /* Vocabulary file exists */  
    while(readln(vocfile,linbuf,79))
      add_verbrec(linbuf,0);
    readclose(vocfile);
    finish_verbrec();
  }
}




/*-------------------------------------------------------------------------*/
/* Read INS file                                                           */
/*  (most of these routines used to be in agil.c)                          */
/*-------------------------------------------------------------------------*/


static genfile insfile=BAD_TEXTFILE;
static char *ins_buff;

static descr_line *ins_descr=NULL;
static int ins_line;  /* Current instruction line */


/* Return 1 on success, 0 on failure */
rbool open_ins_file(fc_type fc, rbool report_error)
{
  ins_buff=NULL;
  ins_line=0;

  if (ins_descr!=NULL) return 1;

  if (filevalid(insfile,fINS)) {
    textrewind(insfile);
    return 1;
  }

  if (agx_file) {
    ins_descr=read_descr(ins_ptr.start,ins_ptr.size);
    if (ins_descr!=NULL) return 1;

    /* Note that if the AGX file doesn't contain an INS block, we 
       don't immediatly give up but try opening <fname>.INS */
  }

  insfile=openfile(fc, fINS, 
		   report_error  
   		     ? "Sorry, Instructions aren't available for this game" 
		     : NULL,
		   0);
  return(filevalid(insfile,fINS));
}

char *read_ins_line(void)
{
  if (ins_descr) {
    if (ins_descr[ins_line]!=NULL)
      return ins_descr[ins_line++];
    else return NULL;
  } else {
    rfree(ins_buff);
    ins_buff=readln(insfile,NULL,0);
    return ins_buff;
  }
}

void close_ins_file(void)
{
  if (ins_descr) {
    free_descr(ins_descr);
    ins_descr=NULL;
  } else if (filevalid(insfile,fINS)) {
    rfree(ins_buff);
    readclose(insfile);
    insfile=BAD_TEXTFILE;
  }
}



descr_line *read_ins(fc_type fc)
{
  descr_line *txt;
  char *buff;
  int i;
  
  i=0;
  txt=NULL;
  if (open_ins_file(fc,0)) {   /* Instruction file exists */   
    while ( NULL!=(buff=read_ins_line()) ) {
      /* Enlarge txt; we use (i+2) here to leave space for the trailing \0 */
      txt=rrealloc(txt,sizeof(descr_ptr)*(i+2)); 
      txt[i++]=rstrdup(buff);
    }
    if (txt!=NULL)
      txt[i]=0; /* There is space for this since we used (i+2) above */
    close_ins_file();
  }
  return txt;
}




/* Character translation routines, used by agtread.c and read_ttl() */
void build_fixchar(void)
{
  int i;
  for(i=0;i<256;i++) {
    if (i=='\r' || i=='\n') fixchar[i]=' ';
    else if (i=='\\' && bold_mode) fixchar[i]=FORMAT_CODE;
    else if (i>=0x80 && fix_ascii_flag)
      fixchar[i]=trans_ibm[i & 0x7f];
    else if (i==0)  /* Fix color and blink codes */
      fixchar[i]=FORMAT_CODE;  
    else fixchar[i]=i;
  }
}



