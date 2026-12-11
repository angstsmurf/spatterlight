/* filename.c-- Low level file i/o and routines to deal  */
/*  with filename.                                       */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                       */
/* This is part of the source for both AGiliTy: the (Mostly) Universal */
/*       AGT Interpreter and for the Magx adventure game compiler.    */

/* Notes for docs:
   file_type_id must be a type that can be set to 0.
 */

#include <stdlib.h>
#include <errno.h>
#include <stdio.h>
#include <assert.h>
#include <ctype.h>

#include "agility.h"


/*----------------------------------------------------------------------*/
/*  Filetype Data                                                       */
/*----------------------------------------------------------------------*/
/* For each filetype, in enum order: its extension, and the fopen modes
   to read and to write it. A NULL write mode is never written. */
static const struct {
  const char *ext, *readmode, *writemode;
} ftinfo[]={
  {"",     "rb",NULL},  /* fNONE */
  {DA1,    "rb",NULL}, {DA2,"rb",NULL}, {DA3,"rb",NULL}, {DA4,"rb",NULL},
  {DA5,    "rb",NULL}, {DA6,"rb",NULL}, {DSS,"rb",NULL},
  {pHNT,   "rb",NULL}, {pOPT,"rb",NULL}, {pTTL,"rb",NULL},
  {pSAV,   "rb","wb"},
  {pSCR,   "r", "a"},   /* Written with "w" in batch and test modes */
  {pLOG,   "r", "w"},
  {pAGX,   "rb","wb"},
  {pINS,   "rb",NULL}, {pVOC,"rb",NULL}, {pCFG,"rb",NULL},
  {pAGT,   "rb",NULL}, {pDAT,"rb",NULL}, {pMSG,"rb",NULL},
  {pCMD,   "rb",NULL}, {pSTD,"rb",NULL},
  {AGTpSTD,"rb",NULL}   /* fAGT_STD */
};
_Static_assert(sizeof(ftinfo)/sizeof(ftinfo[0])==fAGT_STD+1,
	       "ftinfo needs an entry for each filetype");

#define extname(ft) (ftinfo[ft].ext)

/* This returns the options to use when opening the given file type */
/* rw is true if we are writing, false if we are reading. */
static const char *filetype_info(filetype ft, rbool rw)
{
  if (ft<fNONE || ft>fAGT_STD)
    fatal("INTERNAL ERROR: Invalid filetype.");
  if (!rw) return ftinfo[ft].readmode;
  if (ft==fSCR && (BATCH_MODE || make_test)) return "w";
  if (ftinfo[ft].writemode==NULL)
    fatal("INTERNAL ERROR: Writing a read-only filetype.");
  return ftinfo[ft].writemode;
}


/* Returns true if ft is a possible extension in general context ft_base */
static rbool compat_ext(filetype ft, filetype ft_base)
{
  if (ft_base==fNONE || ft_base==fDA1 || ft_base==fAGX) {  /* Game file */
    return ( ft>=fDA1 && ft<=fDSS)
      || ft==fOPT || ft==fTTL 
      || (ft>=fAGX && ft<=fCFG);
  }

  if (ft_base==fSAV || ft_base==fSCR || ft_base==fLOG)
    return (ft==ft_base);

  if (ft_base==fAGT) {  /* Source code */
    return (ft>=fAGT && ft<=fCMD) 
      || ft==fTTL || ft==fCFG;
  }

  fatal("INTERNAL ERROR: Invalid file class.");
  return 0;
}


/*----------------------------------------------------------------------*/
/*  Misc. utilities                                                     */
/*----------------------------------------------------------------------*/

static char *assemble_filename(const char *path, const char *root,
			       const char *ext)
{
  int len1, len2, len3;
  char *name;

  len1=len2=len3=0;
  if (path!=NULL) len1=strlen(path); 
  if (root!=NULL) len2=strlen(root); 
  if (ext!=NULL) len3=strlen(ext);
  name=rmalloc(len1+len2+len3+1);
  if (path!=NULL) memcpy(name,path,len1);
  if (root!=NULL) memcpy(name+len1,root,len2);
  if (ext!=NULL) memcpy(name+len1+len2,ext,len3);
  name[len1+len2+len3]=0;
  return name;
}


/*----------------------------------------------------------------------*/
/*  Taking Apart the Filename                                           */
/*----------------------------------------------------------------------*/

/* The folder is never split off: it stays in shortname, and game_base()
   and game_folder() below take it apart when something needs one half. */


/* Checks to see if the filename (which must be path-free)
   has an extension. Returns the length of the extensions
   and writes the extension type in pft */
static int search_for_ext(const char *name, filetype base_ft,
			  filetype *pft)
{
  filetype t;
  int xlen,len;

  *pft=fNONE;
  len=strlen(name);
  if (len==0) return 0;
  for(t=fNONE+1;t<=fSTD;t++) 
    if (compat_ext(t,base_ft)) {
      xlen=strlen(extname(t));
      if (xlen==0 || xlen>len) continue;
      if (fnamecmp(name+len-xlen,extname(t))==0)
	{
	  *pft=t;
	  return xlen;
	}
    }
  return 0;
}


/* Extract root filename or extension  from
   pathless name, given that the extension is of length extlen. */
/* If isext is true, extract the extension. If isext is false, 
   then extrac the root. */
static char *extract_piece(const char *name, int extlen, rbool isext)
{
  char *piece;
  int rootlen, len;
  const char *start;

  rootlen=strlen(name)-extlen;
  start=isext ? name+rootlen : name;
  len=isext ? extlen : rootlen;
  if (len==0) return NULL;
  piece=rmalloc(len+1);
  memcpy(piece,start,len);
  piece[len]=0;
  return piece;
}


/*----------------------------------------------------------------------*/
/*  Basic routines for dealing with file contexts                       */
/*----------------------------------------------------------------------*/

/* formal_name is used to get filenames for diagnostic messages, etc. */
char *formal_name(fc_type fc, filetype ft)
{
  if (ft==fNONE)
    return rstrdup(fc->shortname);
  if (ft==fAGT_STD)
    return rstrdup(AGTpSTD);
  return assemble_filename("",fc->shortname,extname(ft));
}


/* This creates a new file context based on gamename. */
/* ft indicates the rough use it will be put towards:
     ft=fNONE indicates a name of no particular type.
     ft=pDA1 indicates that name refers to the game files.
     ft=pAGX indicates the name of the AGX file to be written to.
     ft=pSAV,pLOG,pSCR all indicate that name corresponds to the
         related type of file. */
fc_type init_file_context(const char *name,filetype ft)
{
  file_context_rec *fc;
  int x;  /* Extension length */

  fc=rmalloc(sizeof(file_context_rec));
  fc->gamename=rstrdup(name);  
  x=search_for_ext(fc->gamename,ft,&fc->ft);
  fc->shortname=extract_piece(fc->gamename,x,0);
  fc->ext=extract_piece(fc->gamename,x,1);

  return fc;
}


/* This creates new file contexts from old. */
/* This is used to create save/log/script filenames from the game name.
   With no name the new context has the game's short name, folder
   included. */
fc_type convert_file_context(fc_type fc,filetype ft,const char *name)
{
  file_context_rec *nfc;

  if (name!=NULL)
    return init_file_context(name,ft);
  nfc=rmalloc(sizeof(file_context_rec));
  nfc->gamename=NULL;
  nfc->shortname=rstrdup(fc->shortname);
  nfc->ext=NULL;
  nfc->ft=fNONE;
  return nfc;
}

void release_file_context(fc_type *pfc)
{
  file_context_rec *fc;
  fc=*pfc;
  rfree(fc->gamename);
  rfree(fc->shortname);
  rfree(fc->ext);
  rfree(fc);
}


/*----------------------------------------------------------------------*/
/*   Routines for Finding Files                                         */
/*----------------------------------------------------------------------*/


/* Open name, a path the caller may change, as it is or with its last
   component (not its folders) in upper case, then in lower case: DOS
   games name their files in either, and a case-sensitive volume cares. */
static FILE *fopen_any_case(char *name, const char *how)
{
  FILE *f;
  char *leaf, *s;
  int pass;

  f=fopen(name,how);
  leaf=strrchr(name,'/');
  leaf=(leaf==NULL) ? name : leaf+1;
  for(pass=0;f==NULL && pass<2;pass++) {
    for(s=leaf;*s!=0;s++)
      *s=(pass==0) ? toupper((uchar)*s) : tolower((uchar)*s);
    f=fopen(name,how);
  }
  return f;
}

static genfile try_open_file(const char *root, const char *ext,
			     const char *how)
{
  char *name;
  FILE *f;

  name=assemble_filename(NULL,root,ext);
  f=fopen_any_case(name,how);
  rfree(name);
  return f;
}


static genfile findread(file_context_rec *fc, filetype ft)
{
  genfile f;

  f=NULL;

  if (ft==fAGT_STD) {
    f=try_open_file(AGTpSTD,"",filetype_info(ft,0));
    return f;
  }
  if (ft==fAGX || ft==fNONE)  /* Try opening w/o added extension */
    f=try_open_file(fc->shortname,fc->ext,filetype_info(ft,0));
  if (f==NULL)
    f=try_open_file(fc->shortname,extname(ft),filetype_info(ft,0));
  return f;
}


/*----------------------------------------------------------------------*/
/*  File IO Routines                                                    */
/*----------------------------------------------------------------------*/

/* "Cannot open file NAME: REASON.", rmalloc'd, for the errno given */
static char *cannot_open(const char *name, int err)
{
  const char *s=strerror(err);
  size_t size=30+strlen(name)+strlen(s);
  char *msg=rmalloc(size);

  snprintf(msg,size,"Cannot open file %s: %s.",name,s);
  return msg;
}

genfile readopen(fc_type fc, filetype ft, char **errstr)
{
  genfile f;

  *errstr=NULL;
  f=findread(fc,ft);
  if (f==NULL) {
    int err=errno;
    char *t=formal_name(fc,ft);
    *errstr=cannot_open(t,err);
    rfree(t);
  }
  return f;
}

rbool fileexist(fc_type fc, filetype ft)
/* Whether readopen() would find the file; errno says why not. */
{
  genfile f;

  f=findread(fc,ft);
  if (f!=NULL) { /* File already exists */
    readclose(f);
    return 1;
  }
  return 0;
}


genfile writeopen(fc_type fc, filetype ft, 
		  file_id_type *pfileid, char **errstr)
{
  char *name;
  genfile f;

  *errstr=NULL;
  name=NULL;

  name=assemble_filename(NULL,fc->shortname,extname(ft));
  f=fopen(name,filetype_info(ft,1));
  if (f==NULL)
    *errstr=cannot_open(name,errno);
  if (pfileid==NULL)
    rfree(name);
  else 
    *pfileid=(void*)name;
  return f;
}


rbool filevalid(genfile f, filetype ft)
{
  return (f!=NULL);
}


void binseek(genfile f, long offset)
{
  assert(f!=NULL);
  assert(offset>=0);
  if (fseek(f,offset,SEEK_SET)!=0) 
    fatal(strerror(errno));
}


/* This returns the number of bytes read, or 0 if there was an error. */
static long varread(genfile f, void *buff, long recsize, long recnum, char **errstr)
{
  long num;

  *errstr=NULL;
  assert(f!=NULL);
  num=fread(buff,recsize,recnum,f);
  if (num!=recnum && ferror(f))
    *errstr=rstrdup(strerror(errno));
  num=num*recsize;
  return num;
}

rbool binread(genfile f, void *buff, long recsize, long recnum, char **errstr)
{
  long num;

  num=varread(f,buff,recsize,recnum,errstr);
  if (num<recsize*recnum && *errstr==NULL) 
    *errstr=rstrdup("Unexpected end of file.");
  return (*errstr==NULL);
}


rbool binwrite(genfile f, void *buff, long recsize, long recnum, rbool ferr)
{
  assert(f!=NULL);
  if (fwrite(buff,recsize,recnum,f)!=(size_t)recnum)
    {
    if (ferr) fatal(strerror(errno));
    return 0;
  }
  return 1;
}


void readclose(genfile f)
{
  assert(f!=NULL);
  if (fclose(f)==EOF)
    fatal(strerror(errno));
}

void writeclose(genfile f, file_id_type fileid)
{
  assert(f!=NULL);
  rfree(fileid);  
  fclose(f);
}

long binsize(genfile f)
/* Returns the size of a binary file */
{
  long pos, leng;

  assert(f!=NULL);
  pos=ftell(f);
  fseek(f,0,SEEK_END);
  leng=ftell(f);
  fseek(f,pos,SEEK_SET);
  return leng;
}

void textrewind(genfile f)
{
  assert(f!=NULL);
  rewind(f);
}


genfile badfile(filetype ft)
{
  return NULL;
}


/*----------------------------------------------------------------------*/
/* The game's folder, and whole files read from it                      */
/*----------------------------------------------------------------------*/

/* The game's file name without folder or extension.  The folder stays in
   the short name (see init_file_context). */
const char *game_base(fc_type fc)
{
  const char *name = fc->shortname, *slash;

  if (name == NULL) return "";
  slash = strrchr(name, '/');
  return slash ? slash + 1 : name;
}

/* The game's folder, with its separator; "" for the current folder.  The
   result is kept until the next call. */
const char *game_folder(fc_type fc)
{
  static char *folder_buf = NULL;
  const char *name = fc->shortname;
  size_t n = 0;

  if (name != NULL) n = game_base(fc) - name;
  rfree(folder_buf);
  folder_buf = rmalloc(n + 1);
  if (n > 0) memcpy(folder_buf, name, n);
  folder_buf[n] = 0;
  return folder_buf;
}

/* The rest of an open file, rmalloc'd; NULL if it is empty, longer than
   max bytes, or cannot be read.  The file is left open. */
char *read_whole_file(FILE *f, long max, long *len)
{
  char *buf;
  long start, n;

  start = ftell(f);
  if (start < 0 || fseek(f, 0, SEEK_END) != 0) return NULL;
  n = ftell(f) - start;
  fseek(f, start, SEEK_SET);
  if (n <= 0 || n > max) return NULL;
  buf = rmalloc(n);
  if (fread(buf, 1, n, f) != (size_t)n) {
    rfree(buf);
    return NULL;
  }
  *len = n;
  return buf;
}

/* A file in the game's folder, in any case fopen_any_case() tries: its
   bytes, rmalloc'd, or NULL.  Klaustrophobia reads its KEEPME saves and
   ENDGAME.EXE this way, and PRINT ORDER FORM the folder's ORDERFRM.AGT. */
char *game_folder_read(fc_type fc, const char *file, long *len)
{
  char path[1024];
  FILE *f;
  char *buf;

  snprintf(path, sizeof path, "%s%s", game_folder(fc), file);
  f = fopen_any_case(path, "rb");
  if (f == NULL) return NULL;
  buf = read_whole_file(f, 0x100000, len);
  fclose(f);
  return buf;
}
