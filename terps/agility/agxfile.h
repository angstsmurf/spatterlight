/*  agxfile.h-- the layout of an AGX file, shared by its reader   */
/*              (agxfile.c) and its writer (agxwrite.c)           */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                                */
/* This is part of the source for AGiliTy: the (Mostly) Universal  */
/*       AGT Interpreter                                           */

#ifndef AGXFILE_H
#define AGXFILE_H

#include "agility.h"
#include "recfile.h"

/* The AGX blocks, in index order (see agx_blocks[] and the format
   description in agxfile.c) */
enum agx_block {
  AGX_BLK_INDEX=0, AGX_BLK_GAMEINFO, AGX_BLK_ROOM, AGX_BLK_NOUN,
  AGX_BLK_CREATURE, AGX_BLK_CMDHEAD, AGX_BLK_ERRMSG, AGX_BLK_MESSAGE,
  AGX_BLK_QUESTION, AGX_BLK_ANSWER, AGX_BLK_USERSTR, AGX_BLK_DESCR,
  AGX_BLK_CMDTOKENS, AGX_BLK_STATICSTR, AGX_BLK_SUBNAME, AGX_BLK_VERBSYN,
  AGX_BLK_ROOMPIX, AGX_BLK_GLOBALNOUN, AGX_BLK_FLAGNOUN, AGX_BLK_SYNTBL,
  AGX_BLK_DICTTEXT, AGX_BLK_DICTINDEX, AGX_BLK_OPT, AGX_BLK_PICTFILE,
  AGX_BLK_PIXFILE, AGX_BLK_FONTFILE, AGX_BLK_SONGFILE, AGX_BLK_MENU,
  AGX_BLK_COMBVERB, AGX_BLK_PREP, AGX_BLK_OBJFLAG, AGX_BLK_OBJPROP,
  AGX_BLK_ATTRTABLE, AGX_BLK_PROPTABLE, AGX_BLK_PROPSTR, AGX_BLK_VARTABLE,
  AGX_BLK_FLAGTABLE, AGX_NUMBLOCK
};

/* What a block holds and where its contents live in memory.  A block is
   an array of records (fi) or of simple values (ftype).  In memory it is
   an allocated array (table) or a fixed one (array, of max elements).
   The blocks with neither are handled apart. */
typedef struct {
  const char *name;
  file_info *fi;     /* The fields of a record; NULL for simple values */
  int ftype;         /* Else the file type of a value */
  size_t eltsize;    /* Size of one element in memory */
  void *table;       /* The address of the global that points at the array */
  void *array;
  long max;
} agx_block_info;

extern const agx_block_info agx_blocks[AGX_NUMBLOCK];

long agx_block_recsize(int blk);  /* The size of one element in the file */
void *agx_block_data(int blk);    /* The array in memory */

typedef struct {  /* Entries in the index header of the AGX file */
  agt_ulong file_offset;
  agt_ulong blocksize;
  agt_ulong numrec; 
  agt_ulong recsize;
} index_rec;

/*
   uint32 File ID ['....' 4 bytes]
   byte Version owner: 'R'
   byte Version 0
   byte Extension owner 'R'
   byte Extension 0
   */

typedef struct {
  unsigned long fileid;
  unsigned long res1; /* Reserved for future use */
  uchar res2;
  uchar eol_chk1;  /* Catch non-binary upload errors */
  uchar eol_chk2;
  uchar ver_own;
  uchar version;
  uchar ext_own;
  uchar extnum;
  uchar fallback_ext;  /* For non-'R' extensions, this is the 'R' extension
			  to fall back to. */
} file_head_rec;

#define AGT_FILE_SIG 0x51C1C758L
#define AGX_HEADER_SIZE 16  /* In the file; the index starts right after */
#define AGX0_HEADER_SIZE 8  /* The same in version 0 of the format */

extern file_info fi_header[];

extern integer old_base_verb;  /* BASE_VERB of the program that wrote the
				  file */

/* Point the descriptor fields of the room, noun, creature and command
   records at the arrays they fill (reading) or come from (writing).
   alloc: allocate the arrays first. */
void agx_set_descptrs(rbool alloc);

/* In the file, the strings of a flag that has the standard "yes" and "no"
   are "0" pointers.  Convert them to (to_intern) or from the real ones. */
void fix_objflag_str(rbool to_intern);

#endif
