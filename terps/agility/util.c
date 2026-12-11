/* util.c-- wrappers around memory allocation and other misc. */
/*         utilities                                      */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                        */
/* This is part of the source for both AGiliTy: the (Mostly) Universal */
/*       AGT Interpreter and for the Magx adventure game compiler.    */

/* This includes wrappers for malloc, realloc, strdup, and free 
     that exit gracefully if we run out of memory. */
/* There are also various utilities:
    concdup:  Creates a new string that is concatation of two others.
    strcasecmp: case insensitive comparison of strings 
    strncasecmp: case insensitive compare of first n characters of strings 
    fixsign16, fixsign32: routines to assemble signed ints out of 
          individual bytes in an endian-free way. */
/* Also buffered file i/o routines and some misc. file utilites. */


#include <assert.h>
#include <stdlib.h>
#include <stdarg.h>
#include <ctype.h>
#include <errno.h>
#include <setjmp.h>
#include "agility.h"


long rangefix(long n)
{
  if (n>0) return n;
  return 0;
}

/*-------------------------------------------------------------------*/
/* Sign fixing routines, to build a signed 16- and 32-bit quantities */
/* out of their component bytes.                                     */
/*-------------------------------------------------------------------*/

/* Two's complement, little-endian. The sign bit is the top bit of the
   last byte, so 0x80 there is negative too: the old test was n>0x80,
   which only the wrap into a short made right for 16 bits. */
short fixsign16(uchar n1,uchar n2)
{
  long n=n1+(n2<<8);

  if (n2&0x80) n-=0x10000L;
  return (short)n;
}

static long fixsign32(uchar n1,uchar n2,uchar n3,uchar n4)
{
  long n;

  n=n1+(((long)n2)<<8)+(((long)n3)<<16)+(((long)(n4&0x7F))<<24);
  if (n4&0x80) n=n-0x7fffffffL-1L;
  return n;
}


/*----------------------------------------------------------------------*/
/* rprintf(), uses writestr for output           */
/*  This function is used mainly for diagnostic information */
/* There should be no newlines in the format string or in any of the */
/*  arguments as those could confuse writestr, except for the last */
/*  character in the string which can be a newline. */
/*----------------------------------------------------------------------*/

void rprintf(const char *fmt, ...)
{
  int i, n;
  char buf[200], *s;
  va_list args;

  va_start(args,fmt);
  n=vsnprintf(buf,sizeof(buf),fmt,args);
  va_end(args);
  s=buf;
  if (n>=(int)sizeof(buf)) {  /* Too long for buf: no silent truncation */
    s=rmalloc(n+1);
    va_start(args,fmt);
    vsnprintf(s,n+1,fmt,args);
    va_end(args);
  }
  i=strlen(s)-1;
  if (i>=0 && s[i]=='\n') {
    s[i]=0;
    writeln(s);
  } 
  else writestr(s);
  if (s!=buf) rfree(s);
}


/*----------------------------------------------------------------------*/
/* Memory allocation wrappers: All memory allocation should run through */
/* these routines, which trap error conditions and do accounting to     */
/* help track down memory leaks.                                        */
/*----------------------------------------------------------------------*/

rbool rm_trap=1;
 

void *rmalloc(long size)
{
  void *p;

  if (size>MAXSTRUC) {
    fatal("Memory allocation error: Over-sized structure requested.");
  }
  assert(size>=0);
  if (size==0) return NULL;
  p=malloc((size_t)size);
  if (p==NULL && rm_trap && size>0) 
    {
      fatal("Memory allocation error: Out of memory.");
    }
  if (rm_acct) ralloc_cnt++;
  return p;
}

void *rrealloc(void *old,long size)
{
  void *p;
  
  if (size>MAXSTRUC) {
    fatal("Memory reallocation error: Oversized structure requested.");
  }
  assert(size>=0);
  if (size==0) {
    r_free(old);
    return NULL;
  }
  if (rm_acct && old==NULL) ralloc_cnt++;
  p=realloc(old,(size_t)size);
  if (p==NULL && rm_trap && size>0)
    {
      fatal("Memory reallocation error: Out of memory.");
    }
  return p;
}

/* As rmalloc and rrealloc, but out of memory they return NULL rather
   than stop */
void *rmalloc_try(long size)
{
  void *p;
  rbool old_trap=rm_trap;

  rm_trap=0;
  p=rmalloc(size);
  rm_trap=old_trap;
  return p;
}

void *rrealloc_try(void *old,long size)
{
  void *p;
  rbool old_trap=rm_trap;

  rm_trap=0;
  p=rrealloc(old,size);
  rm_trap=old_trap;
  return p;
}

char *rstrdup(const char *s)
{
  char *t;

  if (s==NULL) return NULL;
  t=strdup(s);
  if (t==NULL)
    {
      if (rm_trap)
      {
        fatal("Memory duplication error: Out of memory.");
      }
      else
        return NULL;
    }
  if (rm_acct) ralloc_cnt++;
  return t;
}

void r_free(void *p)
{
  if (p==NULL) return;
  if (rm_acct) rfree_cnt++;
  free(p);
}


/*----------------------------------------------------------------------*/
/* String utilities: These are utilities to manipulate strings.         */
/*----------------------------------------------------------------------*/

/* rnstrncpy copies src to dest, copying at most (max-1) characters.
   Unlike ANSI strncpy, it doesn't fill extra space will nulls and 
   it always puts a terminating null. */
/* The 32-bit FNV-1a hash of len bytes (klaus.c, klausend.c). */
unsigned long fnv1a(const void *data, size_t len)
{
  const uchar *p = data;
  unsigned long hash = 0x811C9DC5UL;

  while (len-- > 0)
    hash = ((hash ^ *p++) * 0x01000193UL) & 0xFFFFFFFFUL;
  return hash;
}

char *rstrncpy(char *dest,const char *src,int max)
{
  int i;
  for(i=0; i<max-1 && src[i];i++)
    dest[i]=src[i];
  dest[i]=0;
  return dest;
}

/* This does a case-insensitive match of the beginning of *pstr to match */
/* <match> must be all upper case */
/* *pstr is updated to point after the match, if it is succesful.
   Otherwise *pstr is left alone. */
rbool match_str(const char **pstr,const char *match)
{
  int i;
  const char *s;

  s=*pstr;
  for(i=0; match[i]!=0 && s[i]!=0;i++)
    if (toupper(s[i])!=match[i]) return 0;
  if (match[i]!=0) return 0;
  *pstr+=i;
  return 1;
}


/* Utility to concacate two strings with a space inserted */

char *concdup(const char *s1,const char *s2)
{
  int len1, len2;
  char *s;

  len1=len2=0;
  if (s1!=NULL) len1=strlen(s1);
  if (s2!=NULL) len2=strlen(s2);

  s=rmalloc(sizeof(char)*(len1+len2+2));
  if (s1!=NULL) 
    memcpy(s,s1,len1);
  memcpy(s+len1," ",1);
  if (s2!=NULL)
    memcpy(s+len1+1,s2,len2);
  s[len1+len2+1]=0;
  return s;
}


/* Misc. C utility functions that may be supported locally.
  If they are, use the local functions since they'll probably be faster
  and more efficiant. */


/*----------------------------------------------------------------------*/
/* Character utilities: Do character translation                        */
/*----------------------------------------------------------------------*/

/* The PC --> ASCII conversion table. This converts the 8th-bit
   PC characters to their nearest ASCII equivalent. */
const char trans_ibm[]=
"CueaaaaceeeiiiAA"   /* 80 */
"E@@ooouuyOUc$$pf"   /* 90 */
"aiounNao?....!<>"   /* A0 */
"###|++|+++|\\/++\\"   /* B0 */
"\\+++-+||\\/+++=+="   /* C0 */
"+=+++++++//@@@@@"   /* D0 */
"abGpSsmtFTOd.fe^"   /* E0 */
"=+><fj/=***/n2# ";  /* F0 */

/* fixchar[] cleans description text as agtread.c and read_ttl() load it;
   trans_ascii[] translates what the interpreter prints */
void build_fixchar(void)
{
  int i;
  for(i=0;i<256;i++) {
    if (i=='\r' || i=='\n') fixchar[i]=' ';
    else if (i=='\\' && bold_mode) fixchar[i]=FORMAT_CODE;
    else if (i>=0x80 && fix_ascii_flag)
      fixchar[i]=trans_ibm[i & 0x7f];
    else if (i==0)  /* Fix color and blink codes */
      fixchar[i]=FORMAT_CODE;  
    else fixchar[i]=i;
  }
}

void build_trans_ascii(void)
{
  int i;

  for(i=0;i<256;i++)
    trans_ascii[i]= (!fix_ascii_flag || i<0x80) ? i : trans_ibm[i&0x7f];  
  trans_ascii[0xFF]=0xFF; /* Preserve format character */
}


/* ------------------------------------------------------------------- */
/* Warning and error functions                                         */
/* ------------------------------------------------------------------- */

void agtwarn(const char *s,int elev)
{
  if (ERR_LEVEL>=elev) 
    rprintf("Warning: %s\n",s);
}

void agtnwarn(const char *s,int n,int elev)
{
  if (ERR_LEVEL>=elev) 
    rprintf("Warning: %s%d.\n",s,n);
}

/* If non-NULL, fatal() recovers via longjmp() instead of exit().  This lets
   the AGT reader be used in-process (e.g. by Spatterlight's importer, to
   compute a game's IFID directly from its .D$$/.DA1 files) without a malformed
   game taking down the host process.  The interactive interpreter never sets
   this, so its behaviour is unchanged.  See agtifid.c. */
jmp_buf *agt_fatal_jmp = NULL;

void fatal(const char *s)
{
  static rbool in_fatal=0;

  if (agt_fatal_jmp)
    longjmp(*agt_fatal_jmp, 1);  /* recoverable: bail back to the caller */
  /* The allocators call fatal() too; if printing the message runs out of
     memory, don't recurse. */
  if (in_fatal) exit(EXIT_FAILURE);
  in_fatal=1;
  /* Should really change this so it uses only low-level primitives,
     instead of rprintf (which depends on writestr, etc.) */
  rprintf("Fatal error: %s\n",s);
  close_interface();
  exit(EXIT_FAILURE);
}

/* fatal() with a formatted message. The buffer is static: under
   agt_fatal_jmp nothing allocated here could be freed. */
void fatalf(const char *fmt, ...)
{
  static char msg[1024];
  va_list args;

  if (agt_fatal_jmp)
    longjmp(*agt_fatal_jmp, 1);
  va_start(args,fmt);
  vsnprintf(msg,sizeof(msg),fmt,args);
  va_end(args);
  fatal(msg);
}


/*----------------------------------------------------------------------*/
/* File utilities: Utilities to manipulate files.                       */
/*----------------------------------------------------------------------*/

/* err with fname put in place of its first %s (it need not have one) */
static void print_error(const char *fname, const char *err, rbool ferr)
{
  const char *hole=strstr(err,"%s");
  int lead=hole ? (int)(hole-err) : (int)strlen(err);
  const char *tail=hole ? hole+2 : "";
  char *estring;
  size_t estrLen;

  if (!hole) fname="";
  if (ferr) fatalf("%.*s%s%s",lead,err,fname,tail);
  estrLen=strlen(err)+strlen(fname)+1;
  estring=rmalloc(estrLen);
  snprintf(estring,estrLen,"%.*s%s%s",lead,err,fname,tail);
  writeln(estring);
  rfree(estring);
}

/* Routine to open files with extensions and handle basic error conditions */

genfile openfile(fc_type fc,filetype ext,const char *err,rbool ferr)
/* Opens the file fname+ext, printing out err if something goes wrong.
  (unless err==NULL, in which case nothing will be printed) */
/* err can have one %s paramater in it, which will have the file name
   plugged in to it. */
/* If ferr is true, then on failure the routine will abort with a fatal
   error. */ 
{
  genfile f;  /* Actually, this may not be a text file anymore */
  char *errstr;
  char *fname;
  
  f=readopen(fc,ext,&errstr);
  if (errstr!=NULL && err!=NULL) {
    fname=formal_name(fc,ext);
    print_error(fname,err,ferr);
    rfree(fname);
  }
  rfree(errstr);
  return f;
}


/* This routine reads in a line from a 'text' file; it's designed to work
   regardless of the EOL conventions of the platform, at least up to a point. 
   It should work with files that have \n, \r, or \r\n termined lines.  */

#define READLN_GRAIN 64 /* Granularity of readln() rrealloc requests 
			    this needs to be at least the size of a tab 
			    character */
#define DOS_EOF 26    /* Ctrl-Z is the DOS end-of-file marker */

char *readln(genfile f, char *buff, int n)
     /* Reads first n characters of line, eliminates any newline,
	and truncates the rest of the line. 'n' does *not* include terminating
	null. */
     /* If we pass it BUFF=NULL,  then it will reallocate buff as needed and 
	pass it back as its return value.  n is ignored in this case */
     /* If it reaches EOF, it will return NULL */
     /* This routine recognizes lines terminated by \n, \r, or \r\n */
{
  int c;
  int i, j, csize;
  int buffsize; /* Current size of buff, if we are allocating it dynamically */

  if (buff==NULL) {
    buff=rrealloc(buff,READLN_GRAIN*sizeof(char));
    buffsize=READLN_GRAIN;
    n=buffsize-1;
  }
  else buffsize=-1;  /* So we know that we are using a fixed-size buffer */

  i=0;
  for(;;) {
    c=textgetc(f);

    if (c=='\n' || c=='\r' || c==EOF || c==DOS_EOF) break;

    csize= (c=='\t') ? 5 : 1;  /* Tabs are translated into five spaces */

    if (i+csize>=n && buffsize>=0) {
      buffsize+=READLN_GRAIN; n=buffsize-1;
      buff=rrealloc(buff,buffsize*sizeof(char));
    }

    if (c!=0) {
      if (c!='\t') {if (i<n) buff[i++]=c;}
      else for(j=0;j<5 && i<n;j++) buff[i++]=' '; 
    }

    /* We can't exit the loop if i>n since we still need to discard
       the rest of the line */
  } 

  buff[i]=0; 

  if (c=='\r') { /* Check for \r\n DOS-style newline  */
    char newc;
    newc=textgetc(f);   
    if (newc!='\n') textungetc(f,newc);
        /* Replace the character we just read. */
  } else if (c==DOS_EOF)  /* Ctrl-Z is the DOS EOF marker */
    textungetc(f,c);  /* So it will be the first character we see next time */

  if (i==0 && (c==EOF || c==DOS_EOF)) {/* We've hit the end of the file */
    if (buffsize>=0) rfree(buff);
    return NULL;
  }

  if (buffsize>=0) {  /* Shrink buffer to appropriate size */
    char *shrunk;
    buffsize=i+1;
    shrunk=rrealloc(buff,buffsize);
    if (shrunk!=NULL) buff=shrunk;  /* else the larger block still holds it */
  }

  return buff;
}


/*-------------------------------------------------------------------------*/
/* Buffered file Input: Routines to do buffered file I/O for files organized */
/*  into records.  These routines are highly non-reentrant: they use a     */
/*  global buffer and a global file id, so only they can only access one   */
/*  file at a time.                                                        */
/* buffopen() should not be called on a new file until buffclose has been  */
/*  called on the old one.                                                 */
/*-------------------------------------------------------------------------*/

/* The state of the one file these routines (and the writing ones below)
   have open, and of the memory buffer that RESTART reads and writes in
   its place (set_internal_buffer) */
static struct {
  genfile file;
  uchar *buffer;
  long buffsize;      /* How big the buffer is */
  long record_size;   /* Size of a record in the file */
  long buff_frame;    /* The file index corrosponding to buffer[0] */
  long buff_fcnt;     /* Number of records that can be held in the buffer */
  long real_buff_fcnt; /* Number of records actually held in buffer */
  long buff_rsize;    /* Minimum amount that must be read. */
  long block_size;    /* Size of the current block 
			 (for non-AGX files, this is just the filesize) */
  long block_offset;  /* Offset of current block in file (this should
			 be zero for non-AGX files) */

  /* Writing only: first and last record in buffer written to.  This is
     relative to the beginning of the buffer; bw_last points just beyond
     the last one written to */
  long bw_first, bw_last;
  file_id_type bw_fileid;

  /* If int_buff is not NULL, it is used instead of a file */
  uchar *int_buff;
  long ibuff_ofs, ibuff_rsize;
} rf;


static void buff_setrecsize(long recsize)
{
  char *errstr;

  rf.record_size=recsize;
  if (rf.record_size == 0)
    return;
  rf.real_buff_fcnt=rf.buff_fcnt=rf.buffsize/rf.record_size;
  rf.buff_frame=0;
    
  /* Note that real_buff_cnt==buff_fcnt in this case because
     the buffer will have already been resized to be <=
     the block size-- so we don't need to worry about the 
     buffer being larger than the data we're reading in. */

  binseek(rf.file,rf.block_offset);
  if (!binread(rf.file,rf.buffer,rf.record_size,rf.real_buff_fcnt,&errstr))
    fatal(errstr);
}


/* Point the reader at a block of recnum records of bl_size bytes in all,
   starting f_ofs bytes into the file, of which we look at the first
   file_recsize bytes of each; (re)allocate the buffer to suit and fill it.
   Returns the size of each record in the file.  what ("file" or "block")
   and rectype only go into the warning for a block that does not divide
   evenly. */
static long buff_setblock(long f_ofs, long bl_size, long file_recsize,
			  long recnum, const char *what, const char *rectype)
{
  char ebuff[200];
  long recsize;

  rf.block_offset=f_ofs;   /* Offset of this block */
  rf.block_size=bl_size;   /* Size of the entire block (all records) */
  if (rf.block_size % recnum !=0) {
    /* Check that the number of records divides the block size evenly */
    snprintf(ebuff,sizeof(ebuff),"Fractional record count in %s %s.",
	     rectype,what);
    agtwarn(ebuff,0);
  }
  rf.buff_rsize=recsize=rf.block_size/recnum;
  if (rf.buff_rsize>file_recsize) rf.buff_rsize=file_recsize;
  /* recsize is the size of each record in the file.
     buff_rsize is the internal size of each record (the part
     we actually look at, which may be smaller than recsize) */

  /* No point in having a buffer bigger than the block size */
  rf.buffsize=BUFF_SIZE;
  if (rf.block_size<rf.buffsize) rf.buffsize=rf.block_size; 

  /* The buffer needs to be at least as big as one block, so
     we have space to both read it in and so we can look at the
     block without having to worry about how big it really is */
  if (rf.buffsize<file_recsize) rf.buffsize=file_recsize;
  if (rf.buffsize<recsize) rf.buffsize=recsize;

  rfree(rf.buffer);
  rf.buffer=rmalloc(rf.buffsize);

  buff_setrecsize(recsize); /* Set up remaining stats */
  return recsize;
}


long buffopen(fc_type fc,filetype ext,long minbuff,char *rectype,long recnum,
	      long *filesize_out)
     /* Returns record size; print out error and halt on failure  */
     /* rectype="noun","room", etc.  recnum=number of records expected */
     /* If rectype==NULL, buffopen() will return 0 on failure instead of
	halting */
     /* If filesize_out isn't NULL, the size of the file goes there (0 on
	failure) */
     /* For AGX files, recsize should be set to minbuff... but
	buff_setblock will be called before any major file activity 
	(in particular, recnum should be 1) */
{
  long filesize;
  long recsize;
  char *errstr;

  assert(rf.buffer==NULL); /* If not, it means these routines have been 
			   called by someone else who isn't done yet */

  if (filesize_out!=NULL) *filesize_out=0;
  rf.file=readopen(fc,ext,&errstr);
  if (errstr!=NULL) {
    if (rectype==NULL) 
      { rfree(errstr); return 0;}
    else
      fatal(errstr);
  }

  filesize=binsize(rf.file);
  if (filesize_out!=NULL) *filesize_out=filesize;

  recsize=buff_setblock(0,agx_file ? minbuff /* Just for the beginning */
			           : filesize,
			minbuff,recnum,"file",rectype);
  if (!agx_file && DIAG) {
    char *s;    
    s=formal_name(fc,ext);
    rprintf("Reading %s file %s (size:%ld)\n",rectype,s,filesize);
    rfree(s);
    rprintf("  Record size=  Formal:%ld    File:%ld",minbuff,recsize);
  }
  return recsize;
}


/* Compute the game signature: a checksum of relevant parts of the file */

static void compute_sig(uchar *buff)
{ 
  long bp;
  for(bp=0;bp<rf.buff_rsize;bp++) 
    game_sig=( game_sig+buff[bp] ) & 0xFFFF;
}

uchar *buffread(long index)
{
  uchar *bptr;
  char *errstr;

  assert(rf.buff_rsize<=rf.record_size);
  if (index>=rf.buff_frame && index<rf.buff_frame+rf.real_buff_fcnt)
    bptr=rf.buffer+(index-rf.buff_frame)*rf.record_size;
  else {
    binseek(rf.file,rf.block_offset+index*rf.record_size);
    rf.real_buff_fcnt=rf.block_size/rf.record_size-index;  /* How many records 
						     could we read in? */
    if (rf.real_buff_fcnt>rf.buff_fcnt) 
      rf.real_buff_fcnt=rf.buff_fcnt;  /* Don't overflow buffer */
    if (!binread(rf.file,rf.buffer,rf.record_size,rf.real_buff_fcnt,&errstr))
      fatal(errstr);
    rf.buff_frame=index;
    bptr=rf.buffer;
  }
  if (!agx_file) compute_sig(bptr);
  return bptr;
}


void buffclose(void)
{
  readclose(rf.file);  
  rfree(rf.buffer);
}




/*-------------------------------------------------------------------------*/
/* Buffered file output: Routines to buffer output  for files organized    */
/*  into records.  These routines are highly non-reentrant: they use a     */
/*  global buffer and a global file id, so only they can only access one   */
/*  file at a time.                                                        */
/* This routine uses the same buffer and data structures as the reading    */
/*  routines above, so  both sets of routines should not be used           */
/*  concurrently                                                           */
/*-------------------------------------------------------------------------*/



/* Unlike is reading counterpart, this doesn't actually allocate
   a buffer; that's done by bw_setblock() which should be called before
   any I/O */
void bw_open(fc_type fc,filetype ext)
{
  char *errstr;

  assert(rf.buffer==NULL);

  rf.file=writeopen(fc,ext,&rf.bw_fileid,&errstr);
  if (errstr!=NULL) fatal(errstr);
  rf.bw_last=0;
  rf.buffsize=0;
  rf.buffer=NULL;
}

static void bw_seek(long offset)
{
  binseek(rf.file,offset);
}


static void bw_flush(void)
{
  if (rf.bw_first==rf.bw_last) return; /* Nothing to do */
  rf.bw_first+=rf.buff_frame; 
  rf.bw_last+=rf.buff_frame;
  bw_seek(rf.block_offset+rf.bw_first*rf.record_size);
  binwrite(rf.file,rf.buffer,rf.record_size,rf.bw_last-rf.bw_first,1);
  rf.bw_first=rf.bw_last=0;
}


static void bw_setblock(long fofs, long recnum, long rsize)
     /* Set parameters for current block */
{
  /* First, flush old block if neccessary */
  if (rf.buffer!=NULL) {
      bw_flush();
      rfree(rf.buffer);
  }
  rf.block_size=rsize*recnum;
  rf.block_offset=fofs;
  rf.record_size=rsize;
  rf.buff_frame=0;rf.bw_first=rf.bw_last=0;
  rf.buffsize=BUFF_SIZE;
  if (rf.buffsize>rf.block_size) rf.buffsize=rf.block_size;
  if (rf.buffsize<rsize) rf.buffsize=rsize;
  if (rsize==0)
    return;
  rf.buff_fcnt=rf.buffsize/rsize;
  rf.buffsize=rf.buff_fcnt*rsize;
  rf.buffer=rmalloc(rf.buffsize);
}

/* This routine returns a buffer of the current recsize and with
 the specified index into the file */
/* The buffer will be written to disk after the next call to
   bw_getbuff() or bw_closebuff() */
static uchar *bw_getbuff(long index)
{
  index-=rf.buff_frame;
  if (index<rf.bw_first || index>rf.bw_last || index>=rf.buff_fcnt) {
    bw_flush();
    rf.bw_first=rf.bw_last=0;
    rf.buff_frame=rf.buff_frame+index;
    index=0;
  }
  if (index==rf.bw_last) rf.bw_last++;
  return rf.buffer+rf.record_size*index;
}


/* This flushes all buffers to disk and closes all files */
void bw_close(void)
{
  bw_flush();
  rfree(rf.buffer);
  writeclose(rf.file,rf.bw_fileid);
}


/*-------------------------------------------------------------------------*/
/* Block reading and writing code and support for internal buffers         */
/*-------------------------------------------------------------------------*/


/* If the internal buffer is not NULL, it is used instead of a file */
/* (This is used by RESTART, etc. to save state to memory rather than
   to a file) */

void set_internal_buffer(void *buff)
{
  rf.int_buff=(uchar*)buff;
}

static void set_ibuff(long offset, long rsize)
{
  rf.ibuff_ofs=offset;
  rf.record_size=rf.ibuff_rsize=rsize;
}

static uchar *get_ibuff(long index)
{
  return rf.int_buff+rf.ibuff_ofs+index*rf.ibuff_rsize;
}

/* This does a block write to the currently buffered file.
   At the moment this itself does no buffering at all; it's intended
   for high speed reading of blocks of chars for which we've already
   allocated the space. */
static void buff_blockread(void *buff,long size,long offset)
{
  char *errstr;

  if (rf.int_buff!=NULL)
    memcpy((char*)buff,rf.int_buff+offset,size);
  else {
    binseek(rf.file,offset);
    if (!binread(rf.file,buff,size,1,&errstr)) fatal(errstr);
  }
}


/* This writes buff to disk. */
static void bw_blockwrite(char *buff,long size,long offset)
{
  if (rf.int_buff!=NULL)
    memcpy(rf.int_buff+offset,(char*)buff,size);
  else {
    bw_flush();
    bw_seek(offset);
    binwrite(rf.file,buff,size,1,1);
  }
}


/*-------------------------------------------------------------------------*/
/* Platform-independent record-based file I/O: Routines to read and write  */
/*   files according to the file_info data structures.                     */
/* These routines use the buffered I/O routines above                      */
/*-------------------------------------------------------------------------*/

 /* Length of file datatypes */
const size_t ft_leng[FT_COUNT]={
  [FT_END]=0,
  [FT_INT16]=2, [FT_UINT16]=2,
  [FT_INT32]=4, [FT_UINT32]=4,
  [FT_BYTE]=1,
  [FT_VERSION]=2,
  [FT_BOOL]=0,        /* packed eight to a byte; see compute_recsize */
  [FT_DESCPTR]=8,     /* start and size */
  [FT_STR]=4,         /* offset into static_str */
  [FT_SLIST]=2,
  [FT_PATHARRAY]=26,  /* 13 int16s */
  [FT_CMDPTR]=4,
  [FT_DICTPTR]=4,     /* offset into dictstr */
  [FT_TLINE]=81,      /* 80 characters and a NUL */
  [FT_CHAR]=1,
  [FT_CFG]=1
};


long compute_recsize(file_info *recinfo)
{
  long cnt, bcnt;

  cnt=0;
  for(;recinfo->ftype!=FT_END;recinfo++)
    if (recinfo->ftype==FT_BOOL) {
      for(bcnt=0;recinfo->ftype==FT_BOOL;recinfo++,bcnt++);
      recinfo--;
      cnt+=(bcnt+7)/8;   /* +7 is to round up */
    } else 
      cnt+=ft_leng[recinfo->ftype];
  return cnt;
}

static const int agx_version[]={0,0000,1800,2000,3200,3500,8200,8300,
		   5000,5050,5070,10000,10050,15000,15500,16000,20000};

/* The version code an AGX file stores (FT_VERSION), and the one the IFID
   carries: the internal version, plus one for a "large" or "soggy" game. */
int agx_version_code(int agtver, int size)
{
  int code=agx_version[agtver];
  if (size==2 || size==4) code+=1;
  return code;
}

static int agx_decode_version(int vercode)
{
  if (vercode&1) /* Large/Soggy */
    if (vercode==3201) ver=4;
    else ver=2;
  else 
    if (vercode<10000) ver=1;
    else ver=3;
  switch(vercode&(~1)) 
    {
    case 0000: return AGT10;
    case 1800: return AGT118;
    case 1900: return AGT12;
    case 2000: return AGT12;
    case 3200: return AGTCOS;
    case 3500: return AGT135;
    case 5000: return AGT15;
    case 5050: return AGT15F;
    case 5070: return AGT16;
    case 8200: return AGT182;
    case 8300: return AGT183;
    case 8350: return AGT183;
    case 10000:return AGTME10;
    case 10050:return AGTME10A;
    case 15000:return AGTME15;
    case 15500:return AGTME155;
    case 16000:return AGTME16;
    case 20000:return AGX00;
    default:agtwarn("Unrecognized AGT version",0);
      return 0;
    }
}

/* The following reads a section of a file into variables, doing
   the neccessary conversions. It is the foundation of all the generic
   file reading code */

/* Text in AGX files (FT_CHAR, FT_TLINE) is stored XORed with this key */
#define AGX_TEXT_KEY 'r'

/* Little-endian fields: the readers sign-extend as fixsign16/32 do */
#define get_le16(d)  fixsign16((d)[0],(d)[1])
#define get_le32(d)  fixsign32((d)[0],(d)[1],(d)[2],(d)[3])
#define get_u16(d)   ( ((long)(d)[0])|( ((long)(d)[1])<<8 ))

static void put_le16(uchar *d, long n)
{
  d[0]=n&0xFF;
  d[1]=(n>>8)&0xFF;
}

static void put_le32(uchar *d, long n)
{
  d[0]=n&0xFF;
  d[1]=(n>>8)&0xFF;
  d[2]=(n>>16)&0xFF;
  d[3]=(n>>24)&0xFF;
}

#define p(t)  ((t*)(rec_desc->ptr))

/* This is as large as the largest data structure we could run into */
static const uchar zero_block[81]={0};

static void read_filerec(const file_info *rec_desc, const uchar *filedata)
{
  uchar mask;
  rbool past_eob; /* Are we past the end of block? */
  const uchar *filebase;

  mask=1;
  past_eob=0;
  filebase=filedata;
  for(;rec_desc->ftype!=FT_END;rec_desc++) {
    if (mask!=1 && rec_desc->ftype!=FT_BOOL) { /* Just finished rboolean */
      mask=1;
      filedata+=1;
    }
    if (filebase==NULL || (filedata-filebase)>=rf.record_size ) {
      /* We're past the end of the block; read in zeros for the rest
	 of entries. */
      past_eob=1;
      filedata=zero_block;
      filebase=NULL;
    }
    switch(rec_desc->ftype) 
      {
      case FT_INT16:
	if (rec_desc->dtype==DT_LONG)
	  *p(long)=get_le16(filedata);
	else 
	  *p(integer)=get_le16(filedata);
	break;
      case FT_UINT16: 
	*p(long)=get_u16(filedata);
	break;              
      case FT_CMDPTR: /* cmd ptr */
      case FT_INT32: 
	*p(long)=get_le32(filedata);
	break;
      case FT_UINT32:
	if (filedata[3]&0x80) 
	  agtwarn("File value out of range",0);
	*p(long)=fixsign32(filedata[0],filedata[1],
			   filedata[2],filedata[3]&0x7F);
	break;
      case FT_BYTE: *p(uchar)=filedata[0];break;
      case FT_CHAR: 
	*p(uchar)=trans_ascii[filedata[0]^AGX_TEXT_KEY];
	break;
      case FT_VERSION:
	*p(int)=agx_decode_version(get_u16(filedata));
	break;
      case FT_CFG:
	if (filedata[0]!=2 && !past_eob)
	  *p(rbool)=filedata[0];
	break;
      case FT_BOOL: 
	*p(rbool)=( (filedata[0]&mask)!=0);
	if (mask==0x80) {
	  filedata++; mask=1;
	} else
	  mask<<=1;
	break;
      case FT_DESCPTR:
	if (skip_descr) break; 
	p(descr_ptr)->start=get_le32(filedata);
	p(descr_ptr)->size=get_le32(filedata+4);
	break;
      case FT_STR:  /* ss_string ptr */
	*p(char*)=static_str+get_le32(filedata);
	break;
      case FT_SLIST: 
	*p(slist)=get_le16(filedata);
	break;
      case FT_PATHARRAY: /* integer array[13] */ 
	{ 
	  int i;
	  for(i=0;i<13;i++)
	    p(integer)[i]=get_le16(filedata+2*i);
	  break;
	}
      case FT_TLINE: { /* string of length at most 80 characters +null */
	uchar *s;
	int i;
	s=(uchar*)*p(tline);
	for(i=0; i<80; i++) 
	  s[i]=trans_ascii[filedata[i]^AGX_TEXT_KEY];
	s[80]=0;
	break;
      }
      case FT_DICTPTR: /* ptr into dictstr */
	*p(char*)=dictstr+get_le32(filedata);
	break;
      default:fatal("Unrecognized field type");
    }
    filedata+=ft_leng[rec_desc->ftype];
  }
}


#define v(t) (*(t*)(rec_desc->ptr))
/* Here is the corresponding routien for _writing_ to files */
/* This copies the contents of a record into a buffer */

static void write_filerec(const file_info *rec_desc, uchar *filedata)
{
  uchar mask;

  mask=1;
  for(;rec_desc->ftype!=FT_END;rec_desc++) {
    if (mask!=1 && rec_desc->ftype!=FT_BOOL) { /* Just finished rboolean */
      mask=1;
      filedata+=1;
    }
    switch(rec_desc->ftype) 
      {
      case FT_INT16:
	if (rec_desc->dtype==DT_LONG)
	  put_le16(filedata,v(long));
	else
	  put_le16(filedata,v(integer));
	break;
      case FT_UINT16: 
	put_le16(filedata,v(long));
	break;      
      case FT_CMDPTR: /* cmd ptr */        
      case FT_INT32:
      case FT_UINT32:
	put_le32(filedata,v(agt_ulong));
	break;
      case FT_BYTE: filedata[0]=v(uchar);break;
      case FT_CFG: filedata[0]=v(uchar);break;
      case FT_CHAR: filedata[0]=v(uchar)^AGX_TEXT_KEY;break;
      case FT_VERSION:
	{ 
	  put_le16(filedata,agx_version_code(v(int),ver));
	  break;
	}
      case FT_BOOL: 
	if (mask==1) filedata[0]=0;
	filedata[0]|=v(rbool)?mask:0;
	if (mask==0x80) {
	  filedata++; mask=1;
	} else
	  mask<<=1;
	break;
      case FT_DESCPTR:
	put_le32(filedata,p(descr_ptr)->start);
	put_le32(filedata+4,p(descr_ptr)->size);
	break;
      case FT_STR:  /* ss_string ptr */
	put_le32(filedata,v(char*)-static_str);
	break;
      case FT_SLIST:
	put_le16(filedata,v(slist));
	break;
      case FT_PATHARRAY: /* integer array[13] */ 
	{ 
	  int i;
	  for(i=0;i<13;i++)
	    put_le16(filedata+2*i,p(integer)[i]);
	  break;
	}
      case FT_TLINE: { /* string of length at most 80 characters +null */
	uchar *s;
	int i;
	s=(uchar*)v(tline);
	for(i=0; i<80; i++) 
	  filedata[i]=s[i]^AGX_TEXT_KEY;
	filedata[80]=0;
	break;
      }
      case FT_DICTPTR: /* ptr into dictstr */
	put_le32(filedata,v(char*)-dictstr);
	break;
      default:fatal("Unrecognized field type");
      }
    filedata+=ft_leng[rec_desc->ftype];
  }
}

#undef v
#undef p


/* This reads in a structure array */
/* base=the beginning of the array. If NULL, this is malloc'd and returned 
   eltsize = the size of each structure
   numelts = the number of elements in the array
   field_info = the arrangement of fields within the strucutre
   rectype = string to print out for error messages
   file_offset = the offset of the beginning of the array into the file 
   */
void *read_recarray(void *base, long eltsize, long numelts, 
		   file_info *field_info, char *rectype,
		   long file_offset, long file_blocksize) 
{
  long i;
  file_info *curr;
  uchar *file_data;

  if (numelts==0) return NULL;

  if (rf.int_buff)
    set_ibuff(file_offset,compute_recsize(field_info));
  else
    buff_setblock(file_offset, file_blocksize, compute_recsize(field_info),
		  numelts, "block", rectype);

  if (base==NULL)
    base=rmalloc(eltsize*numelts);

  for(curr=field_info;curr->ftype!=FT_END;curr++)
    if (curr->dtype!=DT_DESCPTR && curr->dtype!=DT_CMDPTR)
      curr->ptr=( (char*)base + curr->offset);

  for(i=0;i<numelts;i++) {
    if (!rf.int_buff)
      file_data=buffread(i);
    else
      file_data=get_ibuff(i);
    read_filerec(field_info,file_data);
    for(curr=field_info;curr->ftype!=FT_END;curr++) 
      if (curr->dtype==DT_DESCPTR)
	curr->ptr=(char*)(curr->ptr)+sizeof(descr_ptr);
      else if (curr->dtype==DT_CMDPTR)
	curr->ptr=(char*)(curr->ptr)+sizeof(long);
      else 
	curr->ptr=(char*)(curr->ptr)+eltsize;  
  }

  return base;
}


/* A NULL value means to write junk; we're just producing 
   a placeholder for systems that can't seek beyond the end-of-file */

long write_recarray(void *base, long eltsize, long numelts, 
		   file_info *field_info, long file_offset) 
{
  long i;
  file_info *curr;
  uchar *file_data;

  if (numelts==0) return 0;

  if (rf.int_buff)
    set_ibuff(file_offset,compute_recsize(field_info));
  else
    bw_setblock(file_offset, numelts, compute_recsize(field_info));

  if (base!=NULL)
    for(curr=field_info;curr->ftype!=FT_END;curr++)
      if (curr->dtype!=DT_DESCPTR && curr->dtype!=DT_CMDPTR)
	curr->ptr=( (char*)base + curr->offset);

  for(i=0;i<numelts;i++) {
    if (rf.int_buff)
      file_data=get_ibuff(i);
    else
      file_data=bw_getbuff(i);
    if (base!=NULL) {
      write_filerec(field_info,file_data);
      for(curr=field_info;curr->ftype!=FT_END;curr++) 
	if (curr->dtype==DT_DESCPTR)
	  curr->ptr=(char*)(curr->ptr)+sizeof(descr_ptr);
	else if (curr->dtype==DT_CMDPTR)
	  curr->ptr=(char*)(curr->ptr)+sizeof(long);
	else 
	  curr->ptr=(char*)(curr->ptr)+eltsize;  
    }
  }
  return compute_recsize(field_info)*numelts;
}


void read_globalrec(file_info *global_info, char *rectype,
		    long file_offset, long file_blocksize) 
{
  uchar *file_data;

  if (rf.int_buff) {
    set_ibuff(file_offset,compute_recsize(global_info));
    file_data=get_ibuff(0);
  } else {
    buff_setblock(file_offset, file_blocksize, compute_recsize(global_info),
		  1, "block", rectype);
    file_data=buffread(0);
  }
  read_filerec(global_info,file_data);
}


long write_globalrec(file_info *global_info, long file_offset) 
{
  uchar *file_data;

  if (rf.int_buff) {
    set_ibuff(file_offset,compute_recsize(global_info));
    file_data=get_ibuff(0);
  } else {
    bw_setblock(file_offset, 1, compute_recsize(global_info));
    file_data=bw_getbuff(0);
  }
  write_filerec(global_info,file_data);
  return compute_recsize(global_info);
}


static file_info fi_temp[]={
  {0,DT_DEFAULT,NULL,0},
  endrec
};

/* The in-memory size of one element of an array read_recblock reads or
   write_recblock writes (FT_CHAR and FT_BYTE are handled apart) */
static int recblock_elt_size(int ftype, const char *caller)
{
  switch(ftype)
    {
    case FT_SLIST: return sizeof(slist);
    case FT_INT16: return sizeof(integer);
    case FT_UINT16:
    case FT_INT32: return sizeof(long);
    case FT_STR:
    case FT_DICTPTR: return sizeof(char*);
    default:
      {
	char ebuff[80];
	snprintf(ebuff,sizeof(ebuff),"Invalid argument to %s.",caller);
	fatal(ebuff);
	return 0; /* Not reached */
      }
    }
}

/* This routine reads in an array of simple data */

void *read_recblock(void *base,int ftype,long numrec, 
		    long offset, long bl_size)
{
  int dsize;

  switch(ftype) 
    {
    case FT_CHAR: 
    case FT_BYTE: 
      if (base==NULL) base=rmalloc(numrec*sizeof(char));
      buff_blockread(base,numrec,offset);
      if (ftype==FT_CHAR) {
	long i;
	for(i=0;i<numrec;i++) 
	  ((uchar*)base)[i]=trans_ascii[ ((uchar*)base)[i]^AGX_TEXT_KEY ];
      }
      return base;
    default:
      dsize=recblock_elt_size(ftype,"read_recblock");
    } 

  fi_temp[0].ftype=ftype;
  return read_recarray(base, dsize, numrec, fi_temp, "", offset, bl_size);
}


long write_recblock(void *base,int ftype,long numrec, long offset)
{
  int dsize;

  if (numrec==0) return 0;
  switch(ftype) 
    {
    case FT_CHAR: {
      /* Encrypt in place, write, then decrypt again: base is the
         caller's live text (static_str, dictstr). */
      long i;
      for(i=0;i<numrec;i++) 
	((uchar*)base)[i]=((uchar*)base)[i]^AGX_TEXT_KEY;
      bw_blockwrite(base,numrec,offset);
      for(i=0;i<numrec;i++) 
	((uchar*)base)[i]=((uchar*)base)[i]^AGX_TEXT_KEY;
      return numrec;
    }
    case FT_BYTE:
      bw_blockwrite(base,numrec,offset);
      return numrec;
    default:
      dsize=recblock_elt_size(ftype,"write_recblock");
    } 
  
  fi_temp[0].ftype=ftype;
  return write_recarray(base, dsize, numrec, fi_temp, offset);
}
