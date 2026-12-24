/*  agxwrite.c-- functions to write AGX files; only agt2agx does  */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                                */
/* This is part of the source for both AGiliTy: the (Mostly) Universal */
/*       AGT Interpreter and for the Magx adventure game compiler.    */

/* To write a file, call agx_create(), then write_descr() for every
   description, then agx_write() and agx_wclose().  Read the notes at the
   top of agxfile.c before changing what is written. */

#include <assert.h>
#include "agxfile.h"
#include "agxwrite.h"

static index_rec *gindex;

static void write_index(index_rec *index)  /* NULL writes zeros */
{
  write_recarray(index,sizeof(index_rec),AGX_NUMBLOCK,
		 agx_blocks[AGX_BLK_INDEX].fi,AGX_HEADER_SIZE);
}

/* This writes the file header; it needs to be called near the 
   end */
static void write_header(void)
{
  int i;
  rbool simple;
  file_head_rec filehead;

  filehead.fileid=AGT_FILE_SIG;
  filehead.ver_own=filehead.ext_own='R';
  /* The following will be converted to 1-7 if advanced features aren't
     being used. */
  filehead.version=2;  
  filehead.extnum=2;
  filehead.fallback_ext=2; /* 'R' extension to fall back to;
			      only meaningful if ext_own is *not* 'R' */
  filehead.eol_chk1='\n'; 
  filehead.eol_chk2='\r';
  filehead.res1=0;
  filehead.res2=0;

  /* This automatically patches the block descriptions to create
     pre-AGiliTy-0.8.8 compatible files.  If it can't (because the
     file uses 0.8.8+ features) then it leaves the version at 2;
     otherwise the version is reduced to 1. */
  /* The files thus created are actually hybrid files-- they
     have some 0.8.8+ features, just not the ones that might
     break pre-0.8.8 interpreters. */
  simple=1;
  for(i=AGX_BLK_OBJFLAG;i<AGX_NUMBLOCK;i++)
    if (gindex[i].numrec!=0) simple=0;
  if (simple) {
    /* 0.8.7 compatibility: no blocks from ObjFlag on */
    gindex[AGX_BLK_INDEX].numrec=AGX_BLK_OBJFLAG;
    gindex[AGX_BLK_INDEX].blocksize=
      gindex[AGX_BLK_INDEX].recsize*gindex[AGX_BLK_INDEX].numrec;
    filehead.version=1;
    filehead.extnum=7;
  }
  write_recarray(&filehead,sizeof(file_head_rec),1,fi_header,0);
}


static void agx_compute_index(void)
     /* This computes the blocksize and offset values for all blocks */
{
  int i;

  for(i=0;i<AGX_NUMBLOCK;i++) 
      gindex[i].blocksize=gindex[i].recsize*gindex[i].numrec;
  /* The file order is Index, Description Text, Command Tokens, Game
     Info, then the rest in index order */
  gindex[AGX_BLK_INDEX].file_offset=AGX_HEADER_SIZE;
  gindex[AGX_BLK_DESCR].file_offset=
      gindex[AGX_BLK_INDEX].file_offset+gindex[AGX_BLK_INDEX].blocksize;
  gindex[AGX_BLK_CMDTOKENS].file_offset=
      gindex[AGX_BLK_DESCR].file_offset+gindex[AGX_BLK_DESCR].blocksize;
  gindex[AGX_BLK_GAMEINFO].file_offset=
      gindex[AGX_BLK_CMDTOKENS].file_offset+gindex[AGX_BLK_CMDTOKENS].blocksize;
  for(i=AGX_BLK_ROOM;i<=AGX_NUMBLOCK-1;i++)
    if (i==AGX_BLK_STATICSTR)
      gindex[AGX_BLK_STATICSTR].file_offset=
	  gindex[AGX_BLK_USERSTR].file_offset+gindex[AGX_BLK_USERSTR].blocksize;
    else if (i!=AGX_BLK_DESCR && i!=AGX_BLK_CMDTOKENS)
      gindex[i].file_offset=gindex[i-1].file_offset+gindex[i-1].blocksize;
}


/* Create the preliminary gindex for the new file and set it up so we can
 write descriptions to the new file */
void agx_create(fc_type fc)
{
  int i;

  recfile_create(fc,fAGX);
  gindex=rmalloc(sizeof(index_rec)*AGX_NUMBLOCK);

  for(i=0;i<AGX_NUMBLOCK;i++) {
    gindex[i].numrec=0;
    gindex[i].recsize=agx_block_recsize(i);
  }
  gindex[AGX_BLK_INDEX].numrec=AGX_NUMBLOCK;

  /* This writes zeros to the file; their only purpose
     is to prevent problems with seeking beyond the end of file */
  assert(compute_recsize(fi_header)==AGX_HEADER_SIZE);
  write_recarray(NULL,sizeof(file_head_rec),1,fi_header,0);
  write_index(NULL);

  old_base_verb=BASE_VERB; /* This will be constant for any given version
			      of the interpreter, but may change across
			      versions of the interpreter */

  agx_compute_index(); /* The important thing is to get the offset of the
     description text block, so write_descr() can write to it; those of the
     blocks after it are not right yet. */
}


/* Fill in the number of records of every block but the description text and
   the command tokens, which have been written */
static void agx_finish_index(void)
{
  gindex[AGX_BLK_GAMEINFO].numrec=1; 
  gindex[AGX_BLK_ROOM].numrec=rangefix(room_count());
  gindex[AGX_BLK_NOUN].numrec=rangefix(noun_count());
  gindex[AGX_BLK_CREATURE].numrec=rangefix(creat_count());
  gindex[AGX_BLK_CMDHEAD].numrec=last_cmd;
  gindex[AGX_BLK_ERRMSG].numrec=num_errmsg;
  gindex[AGX_BLK_MESSAGE].numrec=last_message;
  gindex[AGX_BLK_QUESTION].numrec=gindex[AGX_BLK_ANSWER].numrec=num_question;
  if (userstr!=NULL) 
    gindex[AGX_BLK_USERSTR].numrec=num_userstr;
  else gindex[AGX_BLK_USERSTR].numrec=0;
  gindex[AGX_BLK_STATICSTR].numrec=ss_end;
  gindex[AGX_BLK_SUBNAME].numrec=num_sub;
  gindex[AGX_BLK_VERBSYN].numrec=verb_count();  
  gindex[AGX_BLK_ROOMPIX].numrec=maxpix;
  gindex[AGX_BLK_GLOBALNOUN].numrec=numglobal;
  gindex[AGX_BLK_SYNTBL].numrec=synptr;
  gindex[AGX_BLK_DICTTEXT].numrec=dictstrptr;
  gindex[AGX_BLK_DICTINDEX].numrec=dp;
  gindex[AGX_BLK_PICTFILE].numrec=maxpict;
  gindex[AGX_BLK_PIXFILE].numrec=maxpix;
  gindex[AGX_BLK_FONTFILE].numrec=maxfont;
  gindex[AGX_BLK_SONGFILE].numrec=maxsong;
  gindex[AGX_BLK_MENU].numrec=vm_size;
  gindex[AGX_BLK_COMBVERB].numrec=num_comb;
  gindex[AGX_BLK_PREP].numrec=num_prep;
  gindex[AGX_BLK_OBJFLAG].numrec=objextsize(OBJATTR_FLAG);
  gindex[AGX_BLK_OBJPROP].numrec=objextsize(OBJATTR_PROP);
  gindex[AGX_BLK_ATTRTABLE].numrec=oflag_cnt;
  gindex[AGX_BLK_PROPTABLE].numrec=oprop_cnt;
  gindex[AGX_BLK_PROPSTR].numrec=propstr_size;
  gindex[AGX_BLK_VARTABLE].numrec= ( vartable ?  maxvar+1 : 0 );
  gindex[AGX_BLK_FLAGTABLE].numrec= ( flagtable ? maxflag+1 : 0 );

  /* These may also be zero (?) */
  gindex[AGX_BLK_OPT].numrec= have_opt ? OPT_SIZE : 0;
  gindex[AGX_BLK_FLAGNOUN].numrec=MAX_FLAG_NOUN;

  agx_compute_index();
}
 


/* The following routine writes a description to disk,
   and stores the size and length in dp */
void write_descr(descr_ptr *dptr,descr_line *txt)
{
  long i;
  long size;
  char *buff, *buffptr, *src;

  size=0;
  if (txt==NULL) {
    dptr->start=0;
    dptr->size=0;
    return;
  } 

  for(i=0;txt[i]!=NULL;i++) /* Compute size */
    size+=strlen(txt[i])+1;  /* Remember trailing \0 */
  buff=rmalloc(sizeof(char)*size);

  buffptr=buff;
  for(i=0;txt[i]!=NULL;i++) {
    for(src=txt[i];*src!=0;src++,buffptr++)
      *buffptr=*src;
    *buffptr++=0;
  }
  dptr->start=gindex[AGX_BLK_DESCR].numrec;
  dptr->size=size;
  gindex[AGX_BLK_DESCR].numrec+= write_recblock(buff,FT_CHAR,size,
      gindex[AGX_BLK_DESCR].file_offset+gindex[AGX_BLK_DESCR].numrec);
  rfree(buff);
}

/* Write command text to file and return number of bytes written. */
static long write_command(long cmdofs)
{
  long i, cnt;

  rfree(cmd_ptr);  /* agt2agx may have the offsets into the D$$ files */
  cmd_ptr=rmalloc(sizeof(long)*last_cmd);
  cnt=0;
  for(i=0;i<last_cmd;i++) {
    cmd_ptr[i]=cnt;
    write_recblock(command[i].data,FT_INT16,command[i].cmdsize,
		   cmdofs+2*cnt);
    cnt+=command[i].cmdsize;
  }
  return cnt;
}




static void write_block(int blk)
{
  const agx_block_info *b=&agx_blocks[blk];
  const index_rec *ix=&gindex[blk];

  if (b->fi!=NULL)
    write_recarray(agx_block_data(blk),b->eltsize,ix->numrec,b->fi,
		   ix->file_offset);
  else
    write_recblock(agx_block_data(blk),b->ftype,ix->numrec,ix->file_offset);
}

/* Write the bulk of the AGX file. This requires that the descriptions,
   etc. have already been written */
void agx_write(void) 
{
  int i;

  gindex[AGX_BLK_DESCR].blocksize=
      gindex[AGX_BLK_DESCR].numrec*gindex[AGX_BLK_DESCR].recsize;
  gindex[AGX_BLK_CMDTOKENS].file_offset=
      gindex[AGX_BLK_DESCR].file_offset+gindex[AGX_BLK_DESCR].blocksize;

  gindex[AGX_BLK_CMDTOKENS].numrec=
      write_command(gindex[AGX_BLK_CMDTOKENS].file_offset);

  agx_finish_index();

  /* The blocks have to be written in the order they have in the file, so
     that none of them starts beyond its end */
  write_globalrec(agx_blocks[AGX_BLK_GAMEINFO].fi,
		  gindex[AGX_BLK_GAMEINFO].file_offset);
  agx_set_descptrs(0);
  fix_objflag_str(0); /* Convert to external form */
  for(i=AGX_BLK_ROOM;i<AGX_NUMBLOCK;i++)
    if (i!=AGX_BLK_DESCR && i!=AGX_BLK_CMDTOKENS) write_block(i);
  fix_objflag_str(1); /* Restore to internal form */
}


/* Write header and master gindex and then close AGX file */
void agx_wclose(void)   
{
  write_header();
  write_index(gindex);
  recfile_finish();
  rfree(gindex);
}
