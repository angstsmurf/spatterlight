/* AGT2AGX, AGT to AGX file converter                        */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                           */
/* This is part of the source for AGiliTy, the (Mostly) Universal */
/*       AGT Interpreter                                          */

#include <ctype.h>

#include "agility.h"
#include "agxwrite.h"
#include "filename.h"
#include "toolargs.h"



/* The highest number of each kind that the commands use.  We can't count
   messages because they can be referenced by variable. */
typedef struct {
  long var, flag, counter, question, userstr, sub;
} used_ids;

static void note_arg(used_ids *used, integer argtype, integer arg)
{
  long *highest;

  if (argtype & AGT_VAR) argtype=AGT_VAR;
  switch(argtype) 
    {
    case AGT_VAR: highest=&used->var; break;
    case AGT_FLAG: highest=&used->flag; break;
    case AGT_CNT: highest=&used->counter; break;
    case AGT_QUEST: highest=&used->question; break;
    case AGT_STR: highest=&used->userstr; break;
    case AGT_SUB: highest=&used->sub; break;
    default: return;
    }
  if (arg>*highest) *highest=arg;
}

/* AGT stores a lot of junk in the command blocks.  Returns the real length
   of one, found by scanning for the end marker, or its present length if
   something is wrong with it.  Notes what its arguments use on the way. */
static int scan_cmd(const cmd_rec *cmd, used_ids *used)
{
  int j;
  const opdef *opdata;

  j=0;
  while(j<cmd->cmdsize) {
    if (cmd->data[j]>=END_ACT) return j+1;
    opdata=get_opdef(cmd->data[j++]);
    if (opdata==&illegal_def) {
      agtwarn("Illegal opcode found.",1);
      break;
    }
    if (j+opdata->argnum>cmd->cmdsize) {
      agtwarn("Command block overrun",0);
      break;
    }
    if (opdata->argnum>=1) note_arg(used,opdata->arg1,cmd->data[j++]);
    if (opdata->argnum>=2) note_arg(used,opdata->arg2,cmd->data[j++]);
  }
  return cmd->cmdsize;
}

/* Lower the game's limits to what its commands use */
static void clamp_limits(const used_ids *used)
{
  if (maxvar>used->var) maxvar=used->var;
  if (maxflag>used->flag) maxflag=used->flag;
  if (maxcounter>used->counter) maxcounter=used->counter;
  if (num_userstr>used->userstr) num_userstr=used->userstr;
  if (num_sub>used->sub) num_sub=used->sub;
  if (num_question>used->question) num_question=used->question;
}

/* Leave out what the game has room for but doesn't use */
static void trim_game(void)
{
  int i;
  used_ids used={0,0,0,0,0,0};

  for(i=0;i<last_cmd;i++)
    command[i].cmdsize=scan_cmd(&command[i],&used);
  clamp_limits(&used);
}


/* This transfers <num> descriptions from an AGT D$$ file to our AGX file */
/* Note that this overwrites the descr_ptr it is sent */
static void copydesc(descr_ptr *descp,int num)
{
  int i;
  descr_line *txt;

  if (num<=0 || descp==NULL) return;
  for(i=0;i<num;i++) {
    txt=read_descr(descp[i].start,descp[i].size);
    write_descr(&descp[i],txt);
    free_descr(txt);
  }
}

/* Convert a tline array into an array of description pointers,
   writing the line out to a file */
static descr_ptr *convert_qa(tline *qa)
{
  int i;
  descr_ptr *qa_ptr;
  descr_line txt[2];

  qa_ptr=rmalloc(sizeof(descr_ptr)*num_question);
  txt[1]=NULL;
  if (qa!=NULL) 
    for(i=0;i<num_question;i++) {
      txt[0]=qa[i];
      write_descr(&qa_ptr[i],txt);
    }
  else 
    for(i=0;i<num_question;i++) {
      qa_ptr[i].start=0;
      qa_ptr[i].size=0;
    }
  return qa_ptr;
}

/* This converts titles and instructions to descriptions and
   writes them to the AGX file */
static void copy_misc(fc_type fc)
{
  descr_line *txt;
  
  txt=read_ttl(fc);
  write_descr(&title_ptr,txt);
  free_line_list(txt);

  txt=read_ins(fc);
  write_descr(&ins_ptr,txt);
  free_line_list(txt);
}


/* Routine to write descriptions to AGX file */
static void descr_out(fc_type fc)
{
  open_descr(fc);
  copydesc(&intro_ptr,1);
  copydesc(err_ptr,num_errmsg);
  copydesc(msg_ptr,last_message);
  copydesc(help_ptr,room_count());
  copydesc(room_ptr,room_count());
  copydesc(special_ptr,room_count());
  copydesc(noun_ptr,noun_count());
  copydesc(text_ptr,noun_count());
  copydesc(turn_ptr,noun_count());
  copydesc(push_ptr,noun_count());
  copydesc(pull_ptr,noun_count());
  copydesc(play_ptr,noun_count());
  copydesc(talk_ptr,creat_count());
  copydesc(ask_ptr,creat_count());
  copydesc(creat_ptr,creat_count());

  if (quest_ptr!=NULL) copydesc(quest_ptr,num_question);
  else quest_ptr=convert_qa(question);

  if (ans_ptr!=NULL) copydesc(ans_ptr,num_question);
  else ans_ptr=convert_qa(answer);

  close_descr(); 

  copy_misc(fc);
}


static void helpmsg(void)
{
  printf("Syntax: agt2agx <options> <game name>\n");
  printf("Options:\n");
  printf("(all of these can be turned off by putting a - after the option)\n");
  printf("-h  Print this help message.\n");
  printf("-o <filename>  Specify output file root.\n");
}

static char *outname; /* Name of output file */

/* Take one option letter; see tool_args() */
static tool_opt take_option(char **opt, char *next)
{
  switch(tolower(**opt)) {
    case 'i': diag_mode=tool_flag(opt); return TOOL_OPT_LETTER;
    case 'o':
      if ((*opt)[1]!=0) {
	outname=*opt+1;
	return TOOL_OPT_WORD;
      }
      if (next==NULL) {
	printf("-o requires a file name\n");
	exit(EXIT_FAILURE);
      }
      outname=next;
      return TOOL_OPT_NEXT;
    default: return TOOL_OPT_UNKNOWN;
  }
}


int main(int argc,char *argv[])
{
  char *gamefile;
  fc_type fc, fc_out;

  init_converter_flags();

  tool_banner("agt2agx: Convert AGT game files into AGX files");
  outname=NULL;
  gamefile=tool_args(argc,argv,helpmsg,take_option);
  if (outname==NULL)
    outname=gamefile; /* By default use gamefile name for output name */

  fc=init_file_context(gamefile,fDA1);
  fc_out=init_file_context(outname,fAGX);
  printf("Reading AGT file...\n");
  if (!read_for_conversion(fc))
    fatal("Unable to open info (DA1) or AGX file.");
  read_game_config(fc,1);

  sort_cmd();
  trim_game();

  printf("Opening AGX file and copying description text...\n");
  agx_create(fc_out);
  descr_out(fc);
  printf("Writing AGX file...\n");
  agx_write();
  agx_wclose();

  free_all_agtread();

  return 0;
}
