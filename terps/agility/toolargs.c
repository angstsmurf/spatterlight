/*  toolargs.c-- the command lines of agtout and agt2agx              */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                                */
/* This is part of the source for AGiliTy: the (Mostly) Universal  */
/*       AGT Interpreter                                           */

#include <ctype.h>
#include "toolargs.h"

void tool_banner(const char *title)
{
  printf("%s\n",title);
  printf("%s\n",version_str);
  printf("  Copyright (C) 1996-1999,2001 Robert Masenten\n");
  printf("[%s]\n\n",portstr);
}


rbool tool_flag(char **opt)
{
  if ((*opt)[1]=='+') {(*opt)++;return 1;}
  if ((*opt)[1]=='-') {(*opt)++;return 0;}
  return 1;
}


/* Take the options in one word, without its -.  Returns whether they used
   the next word too. */
static rbool take_word(char *opt, char *next, void (*helpmsg)(void),
		       tool_opt (*take_option)(char **opt, char *next))
{
  for(;*opt!=0;opt++) {
    if (*opt=='?' || tolower(*opt)=='h') {
      helpmsg();
      exit(EXIT_SUCCESS);
    }
    switch(take_option(&opt,next)) {
      case TOOL_OPT_LETTER: break;
      case TOOL_OPT_WORD: return 0;
      case TOOL_OPT_NEXT: return 1;
      case TOOL_OPT_UNKNOWN:
	printf("Do not recognize option %c\n",*opt);
	helpmsg();
	exit(EXIT_FAILURE);
    }
  }
  return 0;
}


char *tool_args(int argc, char *argv[], void (*helpmsg)(void),
		tool_opt (*take_option)(char **opt, char *next))
{
  int i;
  char *gamefile;
  rbool end_options;  /* Set by --: the rest are names */

  gamefile=NULL;
  end_options=0;
  for(i=1;i<argc;i++)
    if (argv[i][0]=='-' && !end_options) {
      if (strcmp(argv[i],"--")==0) end_options=1;
      else if (take_word(argv[i]+1,argv[i+1],helpmsg,take_option)) i++;
    } else if (gamefile==NULL)
      gamefile=argv[i];
    else {helpmsg();exit(EXIT_FAILURE);}
  if (gamefile==NULL)
    {helpmsg();exit(EXIT_FAILURE);}
  return gamefile;
}
