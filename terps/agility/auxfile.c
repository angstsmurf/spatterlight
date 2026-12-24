/*  auxfile.c--  Routines for reading and parsing the various secondary */
/*    data files:  CFG, OPT, VOC, INS                         */
/* Copyright (C) 1996-1999,2001    Robert Masenten            */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                            */
/* This is part of the source for both AGiliTy: the (Mostly) Universal */
/*       AGT Interpreter and for the Magx adventure game compiler.    */

#include <assert.h>
#include <ctype.h>
#include "agility.h"
#include "filename.h"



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

  /* Below this, and in agil_option(), the option goes by its name without
     the NO_ */
  setflag=(strncasecmp(optstr[0],"no_",3)!=0);
  if (!setflag) optstr[0]+=3;

  f=find_cfg_flag(optstr[0]);
  if (f!=NULL && (lastpass || (f->flags&CFG_FIRSTPASS)))
    *f->flag=(f->flags&CFG_INVERT) ? !setflag : setflag;
  else if (!lastpass) { 
    /* On the first pass, we ignore all but a few options */
    agil_option(optnum,optstr,setflag,lastpass); 
    return;
  }
  /* The two that do more than set a flag */
  else if (strcasecmp(optstr[0],"debug")==0) {
    if (!agx_file && aver<=AGTME10) debug_mode=setflag;
    if (setflag==0) debug_mode=0; /* Can always turn debugging support off */
  }
  else if (strcasecmp(optstr[0],"fixed_font")==0)
    font_status=setflag ? FONT_STATUS_FIXED : FONT_STATUS_ANY;
  else agil_option(optnum,optstr,setflag,lastpass);
}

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

  if (cfgfile==NULL) return;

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
  if (optfile!=NULL) {
    if (!binread(optfile,opt_data,OPT_SIZE,1,&errstr)) {
      rfree(errstr);
      fatal("Invalid OPT file.");
    }
    have_opt=1;
    readclose(optfile);
  }
}


/*-------------------------------------------------------------------------*/
/* Read and convert VOC                                                    */
/*-------------------------------------------------------------------------*/


/* The verbs of the menu that no VOC file lists, in alphabetical order */
static const char *const added_verbs[]={"Menu","Restart","Undo"};
#define NUM_ADDED ((int)(sizeof(added_verbs)/sizeof(added_verbs[0])))

/* Add verb, and prep if it isn't "", to the menu, unless the verb is not
   in the dictionary.  objnum is the number of objects the entry takes. */
static void add_verbrec(int objnum, const char *verb, const char *prep)
{
  verbentry_rec *v;
  
  verbinfo=rrealloc(verbinfo,(vm_size+1)*sizeof(verbentry_rec));
  v=&verbinfo[vm_size];
  v->objnum=objnum;
  v->verb=v->prep=0;
  if (*verb!=0) {
    v->verb=search_dict(verb);
    if (v->verb==-1) {
      v->verb=0;return;}
  }
  if (*prep!=0) {
    v->prep=search_dict(prep);
    if (v->prep==-1)
      v->prep=0;
  }
  vm_size++;
}

/* Add the added_verbs[] from *next on that belong before verb, or all the
   rest of them if verb is NULL */
static void add_added_verbs(int *next, const char *verb)
{
  while (*next<NUM_ADDED
	 && (verb==NULL || strcasecmp(verb,added_verbs[*next])>0))
    add_verbrec(0,added_verbs[(*next)++],"");
}

/* A line of a VOC file is a digit (one more than the number of objects),
   a space, a verb and perhaps a preposition */
static void add_voc_line(char *line, int *next)
{
  char digit[2], *verb, *p;

  while(rspace(*line)) line++;
  if (*line==0 || line[0]=='!') return; /* Comment or empty line */

  digit[0]=line[0];digit[1]=0;
  verb=line+(line[1]==0 ? 1 : 2);
  add_added_verbs(next,verb);

  for(p=verb;*p!=0 && !rspace(*p);p++);
  if (*p!=0) *p++=0;
  add_verbrec(strtol(digit,NULL,10)-1,verb,p);
}


void read_voc(fc_type fc)
{
  char linbuf[80];
  genfile vocfile;
  int next=freeze_mode ? 1 : 0;  /* Of added_verbs[]; don't include the MENU
				    option if we can't use it. */

  verbinfo=NULL;
  vm_size=0;
  vocfile=openfile(fc,fVOC,NULL,0); 
  if (vocfile!=NULL) {  /* Vocabulary file exists */  
    while(readln(vocfile,linbuf,79))
      add_voc_line(linbuf,&next);
    readclose(vocfile);
    add_added_verbs(&next,NULL);
  }
}



/*-------------------------------------------------------------------------*/
/* Read INS file                                                           */
/*-------------------------------------------------------------------------*/


/* The instructions while they are open: from an AGX file (descr is set) or
   an INS file (file is set) */
static struct {
  genfile file;
  char *buff;          /* The last line read from file */
  descr_line *descr;
  int line;            /* The next line of descr */
} ins;


/* Return 1 on success, 0 on failure */
rbool open_ins_file(fc_type fc, rbool report_error)
{
  ins.buff=NULL;
  ins.line=0;

  if (ins.descr!=NULL) return 1;

  if (ins.file!=NULL) {
    textrewind(ins.file);
    return 1;
  }

  if (agx_file) {
    ins.descr=read_descr(ins_ptr.start,ins_ptr.size);
    if (ins.descr!=NULL) return 1;

    /* Note that if the AGX file doesn't contain an INS block, we 
       don't immediatly give up but try opening <fname>.INS */
  }

  ins.file=openfile(fc, fINS,
		   report_error  
   		     ? "Sorry, Instructions aren't available for this game" 
		     : NULL,
		   0);
  return(ins.file!=NULL);
}

char *read_ins_line(void)
{
  if (ins.descr) {
    if (ins.descr[ins.line]!=NULL)
      return ins.descr[ins.line++];
    else return NULL;
  } else {
    rfree(ins.buff);
    ins.buff=readln(ins.file,NULL,0);
    return ins.buff;
  }
}

void close_ins_file(void)
{
  if (ins.descr) {
    free_descr(ins.descr);
    ins.descr=NULL;
  } else if (ins.file!=NULL) {
    rfree(ins.buff);
    readclose(ins.file);
    ins.file=NULL;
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
      txt=rrealloc(txt,sizeof(descr_line)*(i+2)); 
      txt[i++]=rstrdup(buff);
    }
    if (txt!=NULL)
      txt[i]=0; /* There is space for this since we used (i+2) above */
    close_ins_file();
  }
  return txt;
}

void free_line_list(descr_line *lines)
{
  int i;
  if (lines==NULL) return;
  for(i=0;lines[i]!=NULL;i++)
    rfree(lines[i]);
  rfree(lines);
}
