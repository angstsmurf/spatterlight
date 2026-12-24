/*  filename.h-- finding, opening and closing the game's files     */
/*               (filename.c)                                      */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                                */
/* This is part of the source for AGiliTy: the (Mostly) Universal  */
/*       AGT Interpreter                                           */

#ifndef FILENAME_H
#define FILENAME_H

#include "agility.h"

fc_type init_file_context(const char *game_name, filetype ft);
/* This sets up the filename system, based around a game with name
   "gamename".  Must be called before any of the following are called
   with relative filetypes (all filetypes that depend on the game's
   name and location-- everything but the global config file.)  */
/* ft indicates the file type class. At the moment, it can be
   fAGX, fSAV, fSCR, fLOG
      */
void release_file_context(fc_type *pfc); /* Also sets *pfc to NULL */


char *formal_name(fc_type fc, filetype ft); /* Used for messages */
rbool fileexist(fc_type fc, filetype ft);

genfile readopen(fc_type fc, filetype ft, char **errstr);
genfile writeopen(fc_type fc, filetype ft, char **errstr);
void readclose(genfile f);
rbool writeclose(genfile f); /* False if the last of it wasn't written */

void binseek(genfile f, long offset);
rbool binread(genfile f, void *buff, long recsize, long recnum, char **errstr);
rbool binwrite(genfile f, void *buff, long recsize, long recnum, rbool ferr);
long binsize(genfile f); /* Size of an open binary file */

void textrewind(genfile f);


const char *game_base(fc_type fc);   /* File name, no folder or extension */
char *game_folder(fc_type fc);       /* Folder with separator; rmalloc'd */
char *read_whole_file(FILE *f, long max, long *len); /* rmalloc'd or NULL */
char *game_folder_read(fc_type fc, const char *file, long *len);

#endif /* FILENAME_H */
