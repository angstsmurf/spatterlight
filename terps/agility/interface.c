/*  interface.c-- high-level interface functions and misc. utilities */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                       */
/*                                                           */
/* This is part of the source for AGiliTy, the (Mostly) Universal  */
/*       AGT Interpreter                                           */

/* This module contains a miscellany of things that are somewhat */
/* system dependent but not enough so to justify being put in */
/* OS_<whatever>.c */
/* --writestr() and writeln().*/
/* --Hooks for sound, pictures, and fonts.  */
/* --yesno() and wait_return() */
/* --Some lower level file stuff */

#include <stdlib.h>
#include <ctype.h>
#include <errno.h>
#include <assert.h>

#include "agility.h"
#include "interp.h"
#include "dutch.h"
#include "klaus.h"


/* Warning for fontcmd, pictcmd, musiccmd:
  These all extract filenames from fontlist, pictlist, pixlist, songlist.
 Any of these are allowed to be NULL and this should be checked
 before accessing them.  */


void fontcmd(int cmd,int font)
/* 0=Load font, name is fontlist[font]  
   1=Restore original (pre-startup) font  
   2=Set startup font. (<gamename>.FNT)
*/
{
  return;
}

void pictcmd(int cmd,int pict)
/* 1=show global picture, name is pictlist[pict]
   2=show room picture, name is pixlist[pict]
   3=show startup picture <gamename>.P..  
  */
{
   return;
}


int musiccmd(int cmd,int song)
/* For cmd=1 or 2, the name of the song is songlist[song]
  The other commands don't take an additional argument.
   1=play song 
   2=repeat song
   3=end repeat
   4=end song
   5=suspend song
   6=resume song
   7=clean-up
   8=turn sound on
   9=turn sound off
   -1=Is a song playing? (0=false, -1=true)
   -2=Is the sound on?  (0=false, -1=true)
*/
{
  if (cmd==8) sound_on=1;
  else if (cmd==9) sound_on=0;
  return 0;
}


static char linebuff[100];
static int lp;  /* Line pointer */
static rbool savenl=0;
static rbool needfill; /* Used for paragraph filling */
static rbool quotemode=0; 


void debugout(const char *s)
{
  int i;

  if (DEBUG_OUT) fputs(s,debugfile);
  else {
    lp=0;
    for(;*s!=0;s++) {
      if (curr_x+lp>=screen_width || lp>80) {
	if (lp+curr_x>=screen_width)
	  lp=screen_width-curr_x-1;
	linebuff[lp]=0;
	agt_puts(linebuff);
	agt_newline();
	lp=0;
      }
      if (*s=='\n') 
	{linebuff[lp]=0;
	 agt_puts(linebuff);
	 agt_newline();
	 lp=0;}
      else if (*s=='\t') 
	{for(i=0;i<3;i++) linebuff[lp++]=' ';}
      else if (*s>=0 && *s<=9) linebuff[lp++]=' ';
      else linebuff[lp++]=*s;
    }
    linebuff[lp]=0;
    agt_puts(linebuff);
  }
}


int close_pfile(genfile f, int ft)
     /* ft=0 for script, 4 for log_in, 5 for log_out */
{
  if (ft==4)
    writeclose(f,NO_FILE_ID);
  else 
    readclose(f);
  return 0;
}


static char *get_log(void)
/* Read string from logfile_in */ 
{
  char *s;
  static int dead_log;

  if (!filevalid(log_in,fLOG)) {  /* We are finishing up */
    if (++dead_log>100) fatal("Internal error: LOG.");
    assert(BATCH_MODE);
    s=rmalloc(2);
    s[0]=' ';
    s[1]=0;
    return s;
  }

  s=rmalloc(1000);s[0]=' ';s[1]=0;
  readln(log_in,s,1000);
  if (texteof(log_in)) {  /* Reached end of logfile */
    close_pfile(log_in,1);
    log_in=BAD_TEXTFILE;
    if (BATCH_MODE) {
      writeln("");
      writeln("ERROR: Unexpected end of log file.");
      agt_quit(); /* This doesn't actually quit; it just sets things
		     up so we *will* quit. */
      dead_log=0;
    } else {
      logflag&=~2;    
      fast_replay=0;
      if (s[0]!=0) writestr(s);
    }
  } else { /* Need to delay or wait for keypress */
    if (logdelay==-1) agt_waitkey();
    else agt_delay(logdelay);
    if (s[0]!=0) writestr(s);
  }
  return s;
}


static void put_log(const char *s)
/* Write s to logfile_out */
{
  textputs(log_out,s);
  if (s[strlen(s)-1]!='\n')
    textputs(log_out,"\n");
}


char *agt_readline(int in_type)
{
  char *s;

  if (PURE_INPUT) agt_textcolor(AGT_EMPHASIS);
  if (logflag&2) {
    s=get_log();
    agt_newline();
  } else  
    s=agt_input(in_type);
  if (PURE_INPUT) agt_textcolor(AGT_DE_EMPHASIS);

  if (logflag&1)
    put_log(s);
  
  return s;
}

char agt_getchar(void)
{
  char c, *s, buff[2];

  if (PURE_INPUT) agt_textcolor(AGT_EMPHASIS);
  if (logflag&2) {
    s=get_log();
    c=s[0];
    rfree(s);
  } else 
    c=agt_getkey(1);
  if (PURE_INPUT) agt_textcolor(AGT_DE_EMPHASIS);
  if (logflag&1) {
    buff[0]=c;buff[1]=0;
    put_log(buff);
  }
  return c;
}

void agt_center(rbool b) 
/* 1=turn on text centering, 0=turn off */
/* At the moment, this is only used for game end messages */
/* When it is on, text output with writeln() should be 'centered'; */
/* it is up to the interface to decide what that means. */
/* writestr() should not be called while centering is on. */
{
  center_on=b;
}

void agt_par(rbool b) 
/* This has been added for the sake of anyone trying to get this to */
/*  work on less-than-80 column screens. My personal opinion is that this */
/* is probably hopeless; many AGT games assume 80-column format for   */
/* creating tables and ascii graphics. Nevertheless... */
/*  Text between an agt_par(1) and an agt_par(0) is logically connected */
/* (all part of one description) and so it *might* be possible to reformat */
/* it, treating multiple lines as being one paragraph. */ 
/*    At the very least, you should look for blank lines and indentation */
/* since a single section of text could contain multiple paragraphs. */
/* Sections of text _not_ between an agt_par(1) and an agt_par(0) should */
/* be treated as though each line were a new paragraph */
{
  par_fill_on=b;
  if (b==0 && savenl) agt_newline();
  savenl=0;needfill=0;
}

/* This handles the various format code. They all show up after
   '\r'; unrecogonized codes are just ignored */
static uchar xlat_format_code(uchar c)
{
  if (c==0xFF) {
    if (fix_ascii) return trans_ibm[0xFF-0x80];
    else return 0xFF;   
  }
  return 0;
}

#define FMT_CODE_CNT 15

static void run_format_code(uchar c)
{
  if (c<FMT_CODE_CNT) 
    agt_textcolor(c-3);  /* \r code c is agt_textcolor value c-3 */
}

#define format_code(c) ((c>0 && c<=LAST_TEXTCODE)||((uchar)c==FORMAT_CODE))  

void writestr(const char *s)
{
  int i, j;
  char c;
  int endmark, old_x;

  klaus_watch(s);
  if (savenl) {
    assert(par_fill_on);
    if (!isalnum(s[0])) agt_newline();
    else agt_puts(" "); 
    /* If combining two lines, insert a space between them. */
  }
  savenl=0;
  i=0;lp=0;

  while(s[i]!=0) {
    for(;s[i]!=0 && lp<90 && curr_x+lp<screen_width;i++)
      if (s[i]=='\t') 
	for(j=0;j<TAB_SIZE && curr_x+lp<screen_width;j++) linebuff[lp++]=' ';
      else if (format_code(s[i])) {linebuff[lp++]=' ';break;}  /* Color code */
      else if (s[i]=='\r') { /* New format code */
	if (s[i+1]==0) continue; /* Bogus format code */
	if ( ((uchar)s[i+1])<FMT_CODE_CNT) break;
	c=(char)xlat_format_code((uchar)s[++i]);
	if (c!=0) linebuff[lp++]=c;
      }
      else if (s[i]=='\n') { break;}
      else linebuff[lp++]=s[i];

    linebuff[lp]=0;

    /* Backtrack to last space; in case of formatting codes, we should
     already have one */
    endmark=lp;
    
    if (!isspace(s[i]) && !format_code(s[i]) && s[i]!=0)
      {/* If we aren't conveniently at a break...*/
	do {    /* Find last space */
	  endmark--;
	} while(endmark>0 && !isspace(linebuff[endmark]));
      }

    if (endmark==0 && !isspace(linebuff[endmark])) { /* Can't find a break */
      if (curr_x+lp<screen_width)  /* Not a line break */
	endmark=lp; /* Break at end; it doesn't matter that much */
      else  /* We _need_ a line break but are having trouble finding one */ 
	if (curr_x>0)  /* already stuff on this line printed previously */
	  endmark=0;  /* i.e. print out nothing; move it to next line */
	else   /* We have a single word that is longer than our line */
	  endmark=screen_width;   /* Give up */
    }

    c=linebuff[endmark];
    linebuff[endmark]=0;
    old_x=curr_x;

    agt_puts(linebuff);

    linebuff[endmark]=c;

    if (old_x+lp>=screen_width)
      /* Need to insert line break and skip any spaces */
      {
	if (!quotemode) agt_newline(); 
	else return; /* In quote mode, just truncate */

	/* Now set up beginning of next line: skip over whitespace */
	while(endmark<lp && isspace(linebuff[endmark])) 
	  endmark++;  /* Eliminate EOL whitespace */
	if (endmark==lp) {/* Nothing left; eliminate whitespace at beginning
			    of next line */
	  while(isspace(s[i]) && s[i]!='\r') i++;
	  lp=endmark=0;
	}
	needfill=1;
	if (endmark==lp && s[i]==0) {
	  needfill=2;
	  return; /* If only spaces left, don't print them */
	}
      }

    /* Now copy remaining text */
    for(j=0;endmark<lp;j++,endmark++) linebuff[j]=linebuff[endmark];
    lp=j;

    /* Now to deal with format codes */
    if ((unsigned char)s[i]==FORMAT_CODE) { 
      i++;
      if (bold_mode)  /* Translate as BOLD toggle */
	{
	  if (textbold)
	    agt_textcolor(AGT_DE_EMPHASIS);  /* Turn bold off */
	  else agt_textcolor(AGT_EMPHASIS); /* Turn bold on */
	  textbold=!textbold;
	}
      else /* translate as BLACK */
	agt_textcolor(AGT_BLACK);
    }
    else if (s[i]>0 && s[i]<=LAST_TEXTCODE) 
      agt_textcolor(s[i++]);
    else if (s[i]=='\r') {
      run_format_code((uchar)s[i+1]);
      i+=2;
    }
    else if (s[i]=='\n') {
      i+=1;
      agt_newline();
    }
  }
}


void writeln(const char *s)
{
  int i,pad;
  char *padstr;

  if (center_on && strlen(s)+curr_x<screen_width) {
    pad=(screen_width-strlen(s))/2;
    padstr=rmalloc((pad+1)*sizeof(char));
    for(i=0;i<pad;i++) padstr[i]=' ';
    padstr[i]=0;
    agt_puts(padstr);
    rfree(padstr);
  }
  writestr(s);
  /* needfill=2 if writestr ended with a line that wrapped only
     because of excess spaces (which have been discarded); needfill==1
     if writestr wrapped a line for any reason */
  /* If needfill==2, we've already issued a new-line, so don't issue a 
     second one. */
  /* If needfill==1, set savenl rather than wrapping (writestr will
     then decide to wrap or not depending on whether the next line starts
     with text or nontext), *unless* we are version magx, in which case
     the game author presumably knew what they were doing, so honor their
     wishes. */
  if (par_fill_on && needfill==1)
    if (aver>=AGX00) agt_newline();
    else savenl=1;
  else if (needfill!=2)
    agt_newline();
  needfill=0;
}
 

static char fixstatchar(uchar c) 
/* Eliminate formating characters in the status line */
{
  if (c=='\t' || c<=LAST_TEXTCODE || 
      (c==FORMAT_CODE) || c=='\r' || c=='\n')
    return ' ';
  return c;
}

void print_statline(void)
/* Use strings in l_stat and r_stat */
{
  int i,j;
  char *s, *t;
  static rbool lastline=0; /* Was a non-empty status line printed  last time? */

  /* If both strings empty, don't print the status line */
  if (l_stat[0]==0 && r_stat[0]==0 && !lastline) return;
  lastline=(l_stat[0] || r_stat[0]);

  s=rmalloc((status_width+1)*sizeof(char));

  i=status_width-strlen(l_stat)-strlen(r_stat);

  j=0;
  if (r_stat[0]==0) {/* Center the status line */
    while(j<i/2) s[j++]=' ';
    i-=j;
  } else if (i>6) {s[j++]=' ';i-=2;}  /* If statline is wide enough, put a 
				       space on each side */

  if (strlen(l_stat)<status_width)    /* Copy left side of status line into s*/
    for(t=l_stat;*t!=0;t++) s[j++]=fixstatchar(*t); 

  for(;i>0;i--) s[j++]=' ';  /* Insert space between left and right sides */

  if (j+strlen(r_stat)<=status_width) /*Copy right side into s */
    for(t=r_stat;*t!=0;t++) s[j++]=fixstatchar(*t);

  while(j<status_width) s[j++]=' '; /* Pad any extra width with spaces */
  s[j]=0;  /* Put end of string marker */
  agt_statline(s); /* Output it */
  rfree(s);
}


void padout(int padleng)
{
  int i;
  char *pstr;
  
  if (padleng<=0) return;
  pstr=rmalloc(padleng+1);
  for(i=0;i<padleng;i++) pstr[i]=' ';
  pstr[padleng]=0;
  writestr(pstr);
  free(pstr);
}

static int textwidth(char *s)
{
  int n;

  n=0;
  for(;*s!=0;s++) n+=(*s=='\t') ? TAB_SIZE : 1;
  return n;
}

void textbox(char *(txt[]),int len,unsigned long flags)
/* TB_TTL, TB_BOLD, TB_BORDER, TB_CENTER */
{
  int i, width, padwidth;
  int *linewidth;

  agt_textcolor(AGT_NORMAL);
  if (flags & TB_BOLD) agt_textcolor(AGT_EMPHASIS);
  else agt_textcolor(AGT_DE_EMPHASIS);

  linewidth=rmalloc(len*sizeof(int));

  width=0;  /* This contains the maximum width of any line */
  for(i=0;i<len;i++) {
    linewidth[i]=textwidth(txt[i]);
    if (linewidth[i]>width) width=linewidth[i];
  }

  agt_makebox(width,len,flags&~(TB_BOLD|TB_CENTER));
  quotemode=1;  /* So newlines will cause truncation rather than a 
		   real newline */
  for(i=0;i<len;i++) {
    padwidth=width-linewidth[i]; /* Amount of padding we need */
    if (flags&TB_CENTER)
      {  padout(padwidth/2);padwidth-=padwidth/2;}
    writestr(txt[i]);
    padout(padwidth);
    if (i!=len-1) agt_qnewline();
  }
  agt_endbox();
  quotemode=0; /* Back to normal */
  rfree(linewidth);

  agt_textcolor(AGT_NORMAL);
  textbold=0;
}


#ifndef REPLACE_MENU

int agt_menu(char *header,int size,int width,menuentry *menu,char **typed)
/* This is _very_ minimal as it stands.  Returns the entry chosen, -1 if
   nothing was, or MENU_TYPED with *typed set to the (malloc'd) line when
   the player types something that isn't a number: a game that starts in
   menu mode may have no Menu entry to leave it by, and a typed command
   is the way out. */
{
  int i,j;
  char sbuff[10];
  int numcol, colheight;
  char *s, *p, *err;
  long n;

  *typed=NULL;
  if (size==0) return 0;

  width=width+5;
  numcol=screen_width/width;
  colheight=size/numcol;
  if (size%numcol!=0) colheight++;
      
  writeln(header);  
  for(i=0;i<colheight;i++) {
    for(j=0;j<numcol;j++) {
      if (j*colheight+i>=size) break;
      snprintf(sbuff,sizeof(sbuff),"%2d.",j*colheight+i+1);
      writestr(sbuff);
      writestr(menu[j*colheight+i]);
      if (j<numcol-1) padout(width-3-strlen(menu[j*colheight+i]));
    }
    writeln("");
  }
  do {
    writestr("Choice:");
    s=agt_readline(1);
    for(p=s;isspace(*p);p++);
    if (*p==0) n=0;
    else {
      n=strtol(p,&err,10);
      while(isspace(*err)) err++;
      if (err==p || *err!=0) {  /* Not a number: a command */
	*typed=s;
	return MENU_TYPED;
      }
    }
    rfree(s);
    i=(n>=1 && n<=size) ? (int)(n-1) : -1;
    if (i<0) 
      writeln("Please choose an option from the menu.");
  } while (!quitflag && !pending && i<0);
  return i;
}

#endif /* REPLACE_MENU */


void prompt_out(int n)
/* n=1 standard prompt
   n=2 question prompt */
{
  agt_textcolor(AGT_NORMAL);
  if (PURE_INPUT && n==1) agt_textcolor(AGT_EMPHASIS);
  if (n==1) {
    agt_newline();
    gen_sysmsg(1,">",MSG_MAIN,NULL);
  }
  if (n==2) agt_puts("? ");
  agt_textcolor(AGT_NORMAL);
}

void agt_waitkey(void)
{
  if (BATCH_MODE || fast_replay)
    return;
  agt_getkey(0);
}


void wait_return(void)
{
  writeln("          --- HIT ANY KEY ---");
  agt_waitkey();
}


rbool yesno(const char *s)
/* True for yes, false for no. */
{
  char c;

  writestr(s);writestr(" ");
  c='y';
  do {
    if (c!='y') 
      writestr(runtime_str(RS_YES_OR_NO));
    c=tolower(agt_getchar());
    if (dutch_agt && c=='j') c='y';
  } while (c!='y' && c!='n' && !quitflag);
  return (c=='y');
}


void set_test_mode(fc_type fc)
{
  char *errstr;

  log_in=readopen(fc,fLOG,&errstr);

  if (make_test) {
    if (errstr==NULL)
      fatal("Log file already exists.");    
    log_out=writeopen(fc,fLOG,NULL,&errstr);
    if (errstr!=NULL)
      fatal("Couldn't create log file.");    
    logflag=1;
    return;
  }

  logdelay=0;
  if (errstr!=NULL)
    fatal("Couldn't open log file.");
  logflag=2;

  script_on=1;
  scriptfile=writeopen(fc,fSCR,NULL,&errstr);
  if (errstr!=NULL)
    fatal("Couldn't open script file.");
}


void script(uchar onp)
{
  if (onp==script_on)
    if (onp==0) writeln("Scripting wasn't on.");
    else writeln("Scripting is already on.");
  else if (onp==1) {
    scriptfile=get_user_file(0);
    if (filevalid(scriptfile,fSCR)) script_on=1;
  } else if (filevalid(scriptfile,fSCR)) {    
    if (close_pfile(scriptfile,0))
      rprintf("Script file: %s",strerror(errno));
    scriptfile=BAD_TEXTFILE;
    script_on=0;
  }
}


void logon(void)
{
  if (logflag&1) {
    writeln("Already logging");
    return;}
  log_out=get_user_file(4);
  if (filevalid(log_out,fLOG))
    logflag|=1;
}

void replay(int delay)
{
  if (logflag&2) return; /* Nested replays are meaningless */
  log_in=get_user_file(3);
  if (filevalid(log_in,fLOG)) {
    logflag|=2;
    logdelay=delay;
  }
}


void agt_quit(void)
{
  pending=PENDING_QUIT;
}


/* This should be rmalloc'd */
static fc_type newgame_fc;

fc_type new_game(void)
{
  return newgame_fc;
}

void agt_newgame(fc_type fc)
{
  newgame_fc=fc;
  pending=PENDING_NEWGAME;
}

void set_default_options(void)
{
  init_flags();
  flag=rmalloc(sizeof(rbool));
  debug_parse=0;
  DEBUG_AGT_CMD=0;
  DEBUG_EXEC_VERB=0;
  DEBUG_DISAMBIG=0;
  DEBUG_SMSG=0;
}
