/*  toolargs.h-- the command lines of agtout and agt2agx (toolargs.c) */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                                */
/* This is part of the source for AGiliTy: the (Mostly) Universal  */
/*       AGT Interpreter                                           */

#ifndef TOOLARGS_H
#define TOOLARGS_H

#include "agility.h"

/* What a tool did with an option letter */
typedef enum {
  TOOL_OPT_UNKNOWN,
  TOOL_OPT_LETTER,  /* Took it; go on with the next letter of the word */
  TOOL_OPT_WORD,    /* Took the rest of the word as well */
  TOOL_OPT_NEXT     /* Took the next word as well */
} tool_opt;

void tool_banner(const char *title);

/* Read the command line and return the game's name.  take_option() is given
   each option letter but -h and -?, which print the help: *opt points at
   it, and next is the word after this one or NULL.  Anything wrong prints
   the help and ends the program. */
char *tool_args(int argc, char *argv[], void (*helpmsg)(void),
		tool_opt (*take_option)(char **opt, char *next));

/* For an option that can be turned off: false if a - follows the letter at
   *opt.  Moves *opt past that or a +. */
rbool tool_flag(char **opt);

#endif /* TOOLARGS_H */
