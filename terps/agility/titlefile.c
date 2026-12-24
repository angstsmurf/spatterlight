/*  titlefile.c-- Reading the title file (TTL), and what the games' own   */
/*    interpreters add to it                                  */
/* Copyright (C) 1996-1999,2001    Robert Masenten            */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                            */
/* This is part of the source for AGiliTy: the (Mostly) Universal */
/*       AGT Interpreter                                      */

#include "agility.h"
#include "filename.h"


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

/* Their names go in one at a time: the box first, then a name every 1.25
   seconds. */
#define SOG_DELAY 1250
#define MAX_SOG_STEPS 8
static title_step_t sog_steps[MAX_SOG_STEPS];

static void sog_credit(descr_line *buff, int row, int col, const char *text)
/* Put one name into line row of the title, and note the step */
{
  title_step_t *step;

  if (strlen(text)+col>=strlen(buff[row])) return;
  memcpy(buff[row]+col,text,strlen(text));
  if (title_step_count<MAX_SOG_STEPS) {
    step=&sog_steps[title_step_count++];
    step->delay=SOG_DELAY;
    step->row=row-1;  /* Line 0 is COLORS */
    step->column=col;
    step->text=text;
  }
  title_steps=sog_steps;
}

static void sog_credits(descr_line *buff, int height)
/* Put the Shades of Gray authors' names into the title, as its
   interpreters print them while the game loads */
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

#include "cosmos97.h"  /* cosmos97_steps[] */

#define COSBOX_WIDTH 53
#define COSBOX_HEIGHT 16

static void cosmos97_title(descr_line *buff, int height)
/* The 1997 re-release of Cosmoserve has an empty box for a title: its
   interpreter (C_RUN.EXE) types the title into the box itself.  If this is
   that box, fill it in with what the typing leaves behind. */
{
  int top, left, i, j;
  size_t k, c, len;

  for(top=1;top<height;top++)  /* Line 0 is COLORS */
    if (strlen(buff[top])>1) break;
  if (top+COSBOX_HEIGHT>height+1) return;
  for(left=0;rspace(buff[top][left]);left++);
  for(i=2;i<COSBOX_HEIGHT-3;i++) {
    if (strlen(buff[top+i])<(size_t)left+COSBOX_WIDTH) return;
    for(j=4;j<COSBOX_WIDTH-5;j++)
      if (buff[top+i][left+j]!=' ') return;
  }

  title_steps=cosmos97_steps;
  title_step_count=sizeof(cosmos97_steps)/sizeof(cosmos97_steps[0]);
  for(k=0;k<(size_t)title_step_count;k++) {
    descr_line line=buff[top+title_steps[k].row];
    len=strlen(line);
    c=left+title_steps[k].column;
    for(i=0;title_steps[k].text[i]!=0 && c<len;i++,c++)
      line[c]=title_steps[k].text[i];
  }
}

static void fix_title(descr_line *buff, int height)
/* What the games' own interpreters add to the title file's text.  (The
   1.8x '$' line is dropped as the file is read; see read_ttl().) */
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

/* Whether line, the first of the file, is the banner that the compiler
   writes to its data files.  The Atari ST release of The Artisan's Tomb
   ships a .TTL that is a scratch file of the compiler's and holds no
   title. */
static rbool compiler_scratch(const char *line)
{
  return strstr(line,">> Temporary data file of strings")!=NULL;
}

/* Read the lines of the title into a NULL-terminated array, and their
   number into *count.  *endmark is set if an "END OF FILE" line ended them,
   and *dollar if there was a 1.8x '$' line, which is left out. */
static descr_line *read_title_lines(genfile ttlfile, int *count,
				    rbool *endmark, rbool *dollar)
{
  descr_line *buff;
  char *line, *s;
  int n=0;

  *endmark=*dollar=0;
  buff=rmalloc(sizeof(descr_line));
  while( NULL!=(line=readln(ttlfile,NULL,0)) ) {
    *endmark=(strncmp(line,"END OF FILE",11)==0);
    if (*endmark || (n==0 && compiler_scratch(line))) {
      rfree(line);
      break;
    }
    if (agt_is_18x() && check_dollar(line)) {
      *dollar=1;
      rfree(line);
      continue;
    }
    for(s=line;*s!=0;s++)
      *s=fixchar[(uchar)*s];
    buff=rrealloc(buff,sizeof(descr_line)*(n+2));
    buff[n++]=line;
  }
  buff[n]=NULL;
  *count=n;
  return buff;
}

/* The original runners read the title a line ahead and stop at the end
   of the file without printing the line they have just read, so they
   never show its last line (which is why so many titles end in a line of
   asterisks); an "END OF FILE" line is the one left out when there is
   one.  A ^Z is the end of the file to them.  This is what the box of the
   runners that draw one (box_title) ends with: that many blank lines after
   the last line that isn't blank, or, at -1, without that line. */
static int find_title_tail(descr_line *buff, int count, rbool endmark)
{
  int raw, blank;

  for(raw=0;raw<count;raw++)
    if (buff[raw][0]==0x1A) break;
  for(blank=0;blank<raw && strlen(buff[raw-1-blank])<=1;blank++);
  if (endmark) return blank;
  return (blank>0) ? blank-1 : -1;
}

/* Free the 'empty' lines at the end (but not the first line of all), and
   return the number of the last line left */
static int drop_blank_tail(descr_line *buff, int count)
{
  int last=count;

  while(last>0 && (buff[last]==NULL || strlen(buff[last])<=1)) {
    rfree(buff[last]);
    last--;
  }
  return last;
}

descr_line *read_ttl(fc_type fc)
{
  genfile ttlfile;
  descr_line *buff;
  int count;
  rbool endmark, dollar;

  title_tail=0;
  title_steps=NULL;
  title_step_count=0;
  ttlfile=openfile(fc,fTTL,NULL,0);
  if (ttlfile==NULL) return NULL;
  build_fixchar();
  buff=read_title_lines(ttlfile,&count,&endmark,&dollar);
  readclose(ttlfile);

  if (dollar) statusmode=STATUS_NONE;  /* What the '$' line asks for */
  title_tail=find_title_tail(buff,count,endmark);
  fix_title(buff,drop_blank_tail(buff,count));
  return buff;
}
