/*  agxwrite.h-- writing an AGX file (agxwrite.c), for agt2agx     */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                                */
/* This is part of the source for AGiliTy: the (Mostly) Universal  */
/*       AGT Interpreter                                           */

#ifndef AGXWRITE_H
#define AGXWRITE_H

#include "agility.h"

/* These are in the order they should be called */
void agx_create(fc_type fc);
void write_descr(descr_ptr *dp,descr_line *txt);
void agx_write(void);
void agx_wclose(void);

#endif /* AGXWRITE_H */
