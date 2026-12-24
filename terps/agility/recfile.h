/*  recfile.h-- the record files: how the AGX and save file        */
/*              routines describe, read and write them (util.c)    */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                                */
/* This is part of the source for AGiliTy: the (Mostly) Universal  */
/*       AGT Interpreter                                           */

#ifndef RECFILE_H
#define RECFILE_H

#include "agility.h"

/* ------------------------------------------------------------------ */
/* SYMBOLIC CONSTANTS: FILE DATA TYPES                                */
/*   Data type specifiers for file i/o routines                       */
/*   The FT_* constants specify file data types                       */
/*   The DT_* constants specify internal data types                   */
/* ------------------------------------------------------------------ */

enum {
  FT_END=0,  /* End of list of fields/variables in file */
  FT_INT16=1,  /* DT_SHORT */
  FT_UINT16=2,  /* DT_LONG */
  FT_INT32=3,  /* DT_LONG */
  FT_UINT32=4,
  FT_BYTE=5,  /* aka uchar; DT_UCHAR */
  FT_VERSION=6,  /* Game version */
  FT_BOOL=7,  /* DT_BOOL. Adjacent rbooleans are packed */
  FT_DESCPTR=8,  /* DT_DESCPTR */
  FT_STR=9,  /* Integer pointer into static string array */
  FT_SLIST=10,  /* Synonym list index */
  FT_WORD=FT_INT16,  /* Index into dictionary */
  FT_PATHARRAY=11,  /* 13 integers in an array of directions */
  FT_CMDPTR=12,  /* Pointer into command block */
  FT_DICTPTR=13,  /* Pointer into dictionary text */
  FT_TLINE=14,  /* TextLine */
  FT_CHAR=15,  /* Characters. */
  FT_CFG=16, /* Configuration byte; 0=false, 1=true,
			  2=none (don't change) */
  FT_COUNT  /* Number of file data types */
};

enum {
  DT_DEFAULT=0,  /* Default internal type for <ftype> */
  DT_LONG=1,
  DT_DESCPTR=2,  /* Description pointer, which are treated specially */
  DT_CMDPTR=3  /* Command block pointer, also treated specially */
};

/* This is the end marker for the file definitions used by the file I/O
   routines */
#define endrec {FT_END,0,NULL,0}


/* The following data structure is used to store info on fields of a struct 
   that may need to be read from/written to a file. */
/* They are used by both the AGX and the Savefile routines */
/* They should be organized in ftype==0 terminated arrays,
   in the order they occur in the file (the file is assumed to have 
   no padding, so we don't need file offsets: they can be computed) */
/* The following is used for both global variables and fields in
   structures. For global variables, ptr is set to point at the variable
   and offset is 0. For fields, offset is set to the offset of the field
   in the structure and ptr is set internally */
typedef struct {
  int ftype; /* Type in file */
  int dtype; /* Data type of field in memory; often ignored */
  void *ptr;   /* Pointer to variable */
  size_t offset; /* Offset of field in structure */ 
} file_info;


/* A block of records in memory */
typedef struct {
  uchar *data;
  long recsize;   /* The size of a record in the file */
  long used;      /* How much of that the reader knows: the rest of a
		     longer record is never looked at */
  long stride;    /* From one record to the next in data */
} rec_block;

/* Read a whole file of recnum records, of which the reader wants the first
   want bytes; stops the program if it can't.  rectype="noun","room",etc. */
void load_records(rec_block *b, fc_type fc, filetype ext, long want,
		  const char *rectype, long recnum);
uchar *block_record(const rec_block *b, long index);
void free_records(rec_block *b);

/* The AGX file; only one can be open. */
long recfile_open(fc_type fc, filetype ext); /* For reading; returns its
						size, or 0 if it can't be */
void recfile_close(void);
void recfile_create(fc_type fc, filetype ext); /* For writing */
void recfile_finish(void);

/* "Universal" file routines */
extern const size_t ft_leng[FT_COUNT];  /* File lengths of the data types */
long compute_recsize(const file_info *recinfo);
void *read_recblock(void *base,int ftype,long numrec, long offset,
		    long blocksize);
     /* Only works for FT_BYTE, FT_SLIST, FT_WORD, FT_DICTPTR, FT_INT16 */
void *read_recarray(void *base, long eltsize, long numelts,
		   file_info *field_info, const char *rectype,
		   long file_offset,long file_blocksize);
void read_globalrec(file_info *global_info, const char *rectype,
		    long file_offset, long file_blocksize);

long write_recarray(void *base, long eltsize, long numelts, 
		    file_info *field_info, long file_offset);
long write_globalrec(file_info *global_info, long file_offset);
long write_recblock(void *base,int ftype,long numrec, long offset);

void set_internal_buffer(void *p);
/* Causes all of the above routines to write to the block of memory pointed 
   at by p instead of to a file */

#endif /* RECFILE_H */
