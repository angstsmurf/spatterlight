/*  agtread.c-- functions to read in AGT files and identify  */
/*              their version.                              */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                                */
/* This is part of the source for AGiliTy: the (Mostly) Universal  */
/*       AGT Interpreter                                           */


#include <assert.h>
#include <ctype.h>
#include "agility.h"
#include "language.h"

#define MAX_BADTOK 10  /* How many bad tokens to report before giving
			  up */


static void check_cmd_version(void);
static void build_cmd_table(void);
static void fixcmd(integer*,int);

/* This parses the block of integers of a command to standardize
   the command numbers */
static short *cmd_table;  /* Holds the command translation table used
			     by fixcmd */
static int topcmd;    /* The highest legal opcode in the current AGT version. */



static genfile fd_desc;  /* File pointer for description file. */
static long desc_size;  /* Size of description file. */

static int top_quest; /* Highest question actually referenced */
     /* This is computed by fixcmd */

static int SL_NAME,SL_TEXT,SL_ROOM,SL_WORD;
static integer MAX_CMD_SIZE;

static rbool encrypt_desc=1; /* Are descriptions encrypted? */

/* AGT files come in three layouts, set by readagt from the description
   file (see detect_layout).  agx files are always LAYOUT_DOS. */
enum agt_layout { LAYOUT_DOS, LAYOUT_ST, LAYOUT_AMIGA };

static const struct {
  int desc_rec;   /* Bytes per description line */
  int bool_size;  /* Bytes per boolean field */
  rbool bigend;   /* Integers are big-endian */
  rbool align;    /* Strings and integers start at an even offset */
} agt_layouts[]={
  {81,1,0,0},  /* LAYOUT_DOS */
  {82,2,1,0},  /* LAYOUT_ST */
  {80,1,1,1}   /* LAYOUT_AMIGA */
};

static enum agt_layout layout=LAYOUT_DOS;


/* ------------------------------------------------------------- */
/*  Opcode Translation Tables                                    */
/*    These convert opcode numbers from the various AGT versions */
/*    to a uniform coding.                                       */
/* ------------------------------------------------------------- */

/*NOTE this is being changed so that rather than the second term
  is an absolute offset of the first term. Still applies to ranges
  up until next one. Also incorporates the +1000 correction
  into the correction set itself. (to avoid further problems
  when including more opcodes, e.g. AGT 1.83).
   The last table entry is now marked by a new value of -1.*/

/* Versions of the command set:
    v1.21 apparantly has a compatible command set w/ 1.7 (!)
      [except that their maxcmd is apparantly 22, not 30]
    1.0 doesn't; it seems to have an EOC code of 154, as opposed to
    165 or so.
    1.18 seems to be slightly different from 1.7, but seemingly only
       by one opcode.
    [And of course both ME and 1.8 have their own extended command sets]
*/

/* This is the data type for opcode correction entries */
/*   These are used to translate the opcodes from the various versions */
/*   to a uniform internal format. */
typedef struct {
  integer told,tnew;  /* Old and new values. */
} cmd_fix_rec;

typedef const cmd_fix_rec *fix_array;

static const cmd_fix_rec FIX_ME[]=   /* No longer using this as baseline */
{ {0,0},
    {110,1000},  /* i.e. commands moved to start at opcode 1000 */
    {215,WIN_ACT},
    {220,-1}}; 

static const cmd_fix_rec FIX_ME0[]= 
/* 169 */
{ {0,0},
    {110,1000},
    {136,1028},  /* Skip ToggleMoveable and ChangeDescr */
    {156,1049},  /* Skip RePosition */
    {212,WIN_ACT},
    {217,-1}};

static const cmd_fix_rec FIX_ME0A[]= /* Pre-ME/1.0: */
/* 169 */
{ {0,0},
  {110,1000},
  {130,1021},  /* Skip PlayRandom */
  {135,1028},  /* Skip ToggleMoveable and ChangeDescr */
  {155,1049},  /* Skip RePosition */
  {211,WIN_ACT},
  {216,-1}};

static const cmd_fix_rec FIX_ME15[]= 
{ {0,0},
    {110,1000},  /* i.e. commands moved to start at opcode 1000 */
    {158,1049},   /* Skip the one opcode added in 1.56: RePosition */  
    {214,WIN_ACT},
    {219,-1}}; 

static const cmd_fix_rec FIX_135[]=    
{ {0,0},
    {3,12},
    {59,71},
    {88,106},
    {92,1000},
    {105,1039}, /* 149 */
    {114,1049}, /* 159 */
    {157,1095}, /* 205 */
    {167,WIN_ACT},
    {172,-1}};

static const cmd_fix_rec FIX_118[]=    
{ {0,0},
    {3,12},
    {59,71},
    {88,106},
    {92,1000},
    {105,1039}, /* 149 */
    {114,1049}, /* 159 */
    {118,1054}, /* Skip SendTreasuresToRoom */
    {156,1095}, /* 205 */
    {166,WIN_ACT},
    {171,-1}};


static const cmd_fix_rec FIX_182[]=
{ {0,0},
    {3,12},
    {53,110},  /* Shift BeforeCmd and AfterCmd */
    {55,62},
    {61,71},
    {90,106},
    {94,1000},
    {107,1039}, /* 149 */
    {116,1049}, /* 159 */
    {143,1105},   /* QUOTE-- need to move somewhere else */
    {144,1076},
    {160,1095}, /* 205 */
    {170,WIN_ACT},
    {175,-1}};


static const cmd_fix_rec FIX_183[]=
{ {0,0},
    {3,12},
    {55,110},  /* Shift BeforeCmd and AfterCmd */
    {57,64},
    {61,71},
    {90,106},
    {94,112},   /* Time condition tokens */
    {101,1000},          
    {114,1039}, 
    {123,1049}, 
    {158,1105},   /* QUOTE-- need to move somewhere else */
    {159,1084}, 
    {167,1095},  
    {169,1106},     /* Time Action Tokens */  
    {177,1097},
    {185,WIN_ACT},
    {190,-1}};

static const cmd_fix_rec FIX_10[]=  /* This *seems* to work */
{ {0,0},
    {3,12},
    {59,71},
    {80,95},
    {84,108},
    {86,1000},
    {88,1009},
    {92,1039},
    {101,1049},
    {105,1054},
    {115,1065},
    {142,1095},
    {152,WIN_ACT},
    {157,-1}};

static const cmd_fix_rec FIX_15[]=    /* This works */
{ {0,0},
    {3,12},     /* Skip 3-11 */
    {60,70},    /* Skip 69 */
    /* {61,72}, */   /* Skip 71 -- WRONG! */
    {90,106},   /* Skip 101-105 */
    {94,1000},   
    {107,1039},  /* skip 1013-1038 */
    {116,1049},  /* Skip 1048  */
    {172,WIN_ACT},
    {177,-1}};

static const fix_array FIX_LIST[]= /* An array of arrays, indexed by aver */
{FIX_135, /* Aver=0: unknown format, might as well assume Classic */
   FIX_10, FIX_118, FIX_135, FIX_135, FIX_135, FIX_182, FIX_183, 
   FIX_15, FIX_15, FIX_15, FIX_ME0, FIX_ME0A, FIX_ME15, FIX_ME15, FIX_ME};
/* One for each aver below AGX00: AGX files are not translated */
_Static_assert(sizeof(FIX_LIST)/sizeof(FIX_LIST[0])==AGX00,
	       "FIX_LIST needs an entry for each aver up to AGX00");


#define SS_GRAIN 1024  /* Granularity of size request for static string
			  array (to avoid calling rrealloc too often) */

static const char nonestr[5]={4,'n','o','n','e'};
static const char NONEstr[5]={4,'N','O','N','E'};

static long new_str(char *buff,int max_leng,rbool pasc)
/* Stores the (up to leng) characters of a string
  into our master string space (enlarging it if neccessary)
  and returns the offset into the array.
  pasc=1 ==> pascal-style string
  pasc=0 ==> C-style string; ignore max_leng and NONE strings 
  */
{
  int leng, i;
  long p;

  if (pasc) {
    leng=buff[0];
    if (leng>max_leng) leng=max_leng;
  } else 
    leng=strlen(buff);

  if (ss_size<ss_end+leng+1) {
    while (ss_size<ss_end+leng+1) ss_size+=SS_GRAIN;
    static_str=rrealloc(static_str,sizeof(char)*ss_size);
  }

  if (pasc)
    if (memcmp(buff,nonestr,5)==0 || memcmp(buff,NONEstr,5)==0) {
      /* "none" --> empty string */
      if (ss_end!=0) return (ss_end-1); /* Points to last \0 */
      else { /* Very first string */
	static_str[0]=0;ss_end=1;
	return 0;
      }
    }
  
  p=ss_end; /* Remember begining of string */
  for(i=0;i<leng;)
    static_str[ss_end++]=fixchar[(uchar)buff[pasc+(i++)]];
  static_str[ss_end++]=0;

  return p;
}


/* Atari ST AGT (The Artisan's Tomb, AGT 1.3) writes the same records as
   DOS AGT, but its 68000 Pascal pads every string field to an even
   length, stores every integer big-endian, and stores booleans as
   16-bit words.  Description lines are 82 bytes instead of 81.  The
   readers below go through these helpers so both layouts read alike. */
#define st_agt (layout==LAYOUT_ST)

/* Amiga AGT 1.3 (Harry L. Callesis's 1991 conversion) writes C structs
   from a 68000 C compiler: every string field is a NUL-terminated C
   string one byte shorter than the DOS Pascal string (no length byte),
   integers are big-endian, and both strings and integers start at an
   even offset, so a lone boolean before one is followed by a pad byte.
   Description lines are 80 bytes: a 79-character line and a NUL, the
   text complemented.  A few lines are plain text instead (the banner
   that opens the file, the "END OF FILE" that closes it, and in
   Oklib's Revenge two more), so am_repack decides line by line.  DA1
   is the DOS text with LF line ends. */
#define am_agt (layout==LAYOUT_AMIGA)

#define BIGEND (agt_layouts[layout].bigend)
#define DESC_REC (agt_layouts[layout].desc_rec)
#define BSZ (agt_layouts[layout].bool_size)
/* The bytes a string field of leng takes: padded to even on the ST, one
   less (no length byte) on the Amiga */
#define FLD(leng) (st_agt ? (((leng)+1)&~1) : am_agt ? (leng)-1 : (leng))

static long get16(const uchar *p)  /* unsigned */
{
  return BIGEND ? (p[1] | (p[0]<<8)) : (p[0] | (p[1]<<8));
}

static integer sget16(const uchar *p)  /* signed */
{
  return BIGEND ? fixsign16(p[1],p[0]) : fixsign16(p[0],p[1]);
}

/* A string field as the Pascal string the readers expect: the field
   itself, or for Amiga AGT its C string copied behind a length byte */
static uchar *pfld(uchar *p, int leng)
{
  static uchar pb[82];
  int n;
  if (!am_agt) return p;
  for(n=0;n<leng-1 && n<81 && p[n]!=0;n++) pb[n+1]=p[n];
  pb[0]=n;
  return pb;
}

static uchar getb(const uchar *p)
{
  return st_agt ? p[1] : p[0];
}

/* Turn nrec Amiga description lines (80 bytes, see am_agt) into DOS
   Pascal lines at the 81-byte stride, in place: buff must have room
   for nrec*81 bytes.  Works backwards since the lines grow. */
static void am_repack(uchar *buff, long nrec)
{
  long i;
  int j,n,hi;
  uchar *d;
  for(i=nrec-1;i>=0;i--) {
    d=buff+i*81;
    memmove(d+1,buff+i*80,80);
    /* Complemented lines are padded with ~' ', plain ones with spaces,
       so most of a complemented line has the high bit set.  (Its first
       byte alone is no guide: a line may start with a complemented £.) */
    for(hi=0,j=1;j<=79;j++) hi+=(d[j]>=0x80);
    if (2*hi>79)
      for(j=1;j<=79;j++) d[j]=~d[j];
    for(n=0;n<79 && d[n+1]!=0;n++);
    d[0]=n;
  }
}

/* Repack ST description lines (82 bytes) into the DOS stride (81) */
static void st_repack(uchar *buff, long nrec)
{
  long i;
  for(i=1;i<nrec;i++)
    memmove(buff+i*81,buff+i*82,81);
}


/* This translates v1.8 status mode codes into ME statue mode codes */
static const uchar agt18_statmode[]={STATUS_SCORE_MOVES,STATUS_NONE,
				       STATUS_TIME,STATUS_SCORE_TIME};


/*-------------------------------------------------------------------------*/
/* Utilities to convert strings, do ASCII translation, etc. and to add     */
/*   words to the dictionary (the actual dictionary routines are in        */
/*   gamedata.c; these routines here are just wrappers that prepare words  */
/*   to be added).                                                         */
/*-------------------------------------------------------------------------*/ 



/* A damaged code file. The name is copied and freed first, so that it
   does not leak when fatal() longjmps back to agt_fatal_jmp. */
static void bad_code_file(rbool overrun, char *fullname)
{
  char name[256];

  snprintf(name,sizeof(name),"%s",fullname);
  rfree(fullname);
  if (overrun) fatalf("Code file overrun(%s)",name);
  else fatalf("Code file %s is the wrong size.",name);
}


static word add_dic1(uchar *buff, int n)
{
  char nbuff[100];

  int i;
  if (n>(int)sizeof(nbuff)-1) n=sizeof(nbuff)-1;
  for(i=0;i<buff[0] && i<n;i++)
    nbuff[i]=buff[i+1];
  nbuff[i]=0;
  return add_dict(nbuff);
}


/* Add each blank-separated word of the len characters at s to the
   synonym list, and end the list. add_dict() keeps 48 characters of a
   word. */
static slist add_words(const char *s, int len)
{
  slist start_ptr;
  char nbuff[100];
  int j,k;

  start_ptr=synptr;
  k=0;
  for(j=0;j<len;j++)
    if (!rspace(s[j])) {
      if (k<(int)sizeof(nbuff)-1) nbuff[k++]=s[j];
    } else if (k>0) {
      nbuff[k]=0;
      addsyn(add_dict(nbuff));
      k=0;
    }
  if (k>0) {
    nbuff[k]=0;
    addsyn(add_dict(nbuff));
  }
  addsyn(-1);  /* End of list marker */
  return start_ptr;
}

/* A synonym list from a Pascal string (a record field) */
static slist add_slist(uchar *buff)
{
  if (buff[0]>80) fatal("Invalid game file format");
  return add_words((char*)buff+1,buff[0]);
}




/*-------------------------------------------------------------------------*/
/* Description file manipulation routines: routines to open and close the  */
/*   description file and read in individual descriptions.                 */
/*-------------------------------------------------------------------------*/

/* Count a few common English words in the first lines of the description
   file, read as plain text (*wp) and as encrypted (*we). */
static void count_descr_words(int *wp, int *we)
{
  static const char *const words[]={"the","you","and","of","to","is","a",
				     "in","are","it",NULL};
  uchar b[82];
  char dec[2][82];
  char *errstr=NULL;
  int line,k,j,n,w;

  *wp=*we=0;
  binseek(fd_desc,DESC_REC);
  for(line=0;line<400;line++) {
    if (!binread(fd_desc,b,DESC_REC,1,&errstr)) {rfree(errstr);break;}
    n=b[0];
    if (n>80) continue;
    for(j=0;j<n;j++) {
      dec[0][j]=tolower(b[j+1]);
      dec[1][j]=(b[j+1]==' ') ? ' ' : tolower((b[j+1]-(j+1))&0xFF);
    }
    dec[0][n]=dec[1][n]=0;
    for(k=0;k<2;k++)
      for(j=0;j<n;j++) {
	if (j>0 && isalpha((uchar)dec[k][j-1])) continue;
	for(w=0;words[w]!=NULL;w++) {
	  int len=strlen(words[w]);
	  if (strncmp(dec[k]+j,words[w],len)==0
	      && !isalpha((uchar)dec[k][j+len])) {
	    if (k==0) (*wp)++; else (*we)++;
	    break;
	  }
	}
      }
  }
  if (errstr!=NULL) rfree(errstr);
}

static void convert_agt_descr(uchar *s)
     /* Convert encrypted pascal string into plaintext C string */
{
  int j,n;

  n=s[0];
  if (n>80) {
    s[0]=0;
    return;
  }
  
  if (encrypt_desc) 
    for(j=0;j<n;j++) 
      if(s[j+1]!=' ') 
	s[j]=fixchar[(s[j+1] - (j+1) + 0x100 )&0xFF];
      else s[j]=' ';
  else 
    for(j=0;j<n;j++) 
      s[j]=fixchar[s[j+1]];

  s[n]=0;  
}


/* Guess from a sample of description lines whether they are plain text.
   *alpha and *cnt are what the DIAG line prints: the answer, then the
   non-blank count, or 0 when the word test settled it. */
static rbool descr_looks_plain(int *alpha_out, int *cnt_out)
{
  char *errstr;
  int i;
  int alpha=0, cnt=0;
  char buff[82];  /* signed, as the tline it replaces: the test below
		     skips lines with high-bit bytes */
  int wp, we;

  /* Throw away the first line; if it is missing, so is the next one */
  if (!binread(fd_desc,buff,DESC_REC,1,&errstr)) rfree(errstr);
  while(cnt<300)
    {
      if (!binread(fd_desc,buff,DESC_REC,1,&errstr)) /* EOF */
	{
	  rfree(errstr);
	  writeln("");
	  agtwarn("EOF while analyzing descriptions",0);
	  rprintf("......assuming type ");
	  break;
	}
      if (buff[0]>0 && buff[1]!=' ' && buff[1]>0) /* To avoid "banner" 
						     lines */
	{
	  for(i=1;i<=buff[0] && i<DESC_REC;i++)
	    {
	      if (buff[i]>='A' && buff[i]<='z') alpha++;
	      if (buff[i]!=' ') cnt++;
	    }
	}
    }
  /* Position-shifted letters are mostly still letters, so the count
     above can go either way: it takes The Tomb of the Ancient Pharaohs
     for plain text and the Atari ST Sir Ramic Hobbs for encrypted.
     Common English words under each reading settle it when they can. */
  count_descr_words(&wp,&we);
  if (wp!=we) {
    *alpha_out=(wp>we); *cnt_out=0;
    return wp>we;
  }
  *alpha_out=(3*cnt<4*alpha); *cnt_out=cnt;
  return 3*cnt<4*alpha;
}

/* Set encrypt_desc. A plain-text AGT135 game is taken to be AGT12. */
static void detect_descr_encryption(void)
{
  int alpha=0,cnt=0;

  if (am_agt)
    encrypt_desc=0;  /* Complemented, not encrypted; am_repack undoes it */
  else if (aver>AGT135 || aver==AGTCOS)
    encrypt_desc=1;
  else if (descr_looks_plain(&alpha,&cnt)) {
    encrypt_desc=0;
    if (aver==AGT135) aver=AGT12;
  }
  else encrypt_desc=1;
  if (DIAG) {
    if (encrypt_desc) rprintf(" [encrypted]\n"); 
    else rprintf("  [plaintext: %d/%d]\n",alpha,cnt);}
}

void open_descr(fc_type fc)
{
  char *errstr;

  fd_desc=readopen(fc,fDSS,&errstr);
  if (errstr!=NULL)  fatal(errstr);
  desc_size=binsize(fd_desc);
  if (DIAG) {
    char *s;
    s=formal_name(fc,fDSS);
    rprintf("Opened file %s (size:%ld)\n",s,desc_size);
    rfree(s);
  }
  detect_descr_encryption();
}


void close_descr(void)
{
  readclose(fd_desc);
  fd_desc=NULL;
}


descr_line *agt_read_descr(long start,long len)
{
  tline *d;
  descr_line *lines;
  long i;
  char *errstr;

  if (len==-1 || start==-1) return NULL;
  lines=rmalloc(sizeof(descr_line)*(len+1));

  d=rmalloc(82*len);  /* Room for the widest (ST) line, and for
			  Amiga lines once am_repack has grown them */
  binseek(fd_desc,start*DESC_REC);
  binread(fd_desc,d,DESC_REC,len,&errstr);
  if (errstr!=NULL) fatal(errstr);
  if (st_agt) st_repack((uchar*)d,len);
  if (am_agt) am_repack((uchar*)d,len);
  for(i=0;i<len;i++) {
    lines[i]=(char*)(d+i);
    convert_agt_descr((uchar*)(d+i));
  }
  lines[len]=NULL; /* Mark end of array */
  return lines;
}



/*-------------------------------------------------------------------------*/
/* Read DA2: The Room File.                                                */
/*-------------------------------------------------------------------------*/


/* A read position in one fixed-size record of DA2, DA3 or DA4.  Each
   cur_ function reads the next field and steps past it, aligning first
   where the layout puts that field on an even offset. */
typedef struct {
  uchar *buff;
  long bp;
} rec_cursor;

static void cur_align(rec_cursor *c)
{
  c->bp+=(agt_layouts[layout].align && (c->bp&1));
}

static long cur_i16(rec_cursor *c)  /* unsigned */
{
  long v;
  cur_align(c);
  v=get16(c->buff+c->bp);
  c->bp+=2;
  return v;
}

static integer cur_si16(rec_cursor *c)  /* signed */
{
  integer v;
  cur_align(c);
  v=sget16(c->buff+c->bp);
  c->bp+=2;
  return v;
}

/* Always little-endian and never aligned: 32-bit fields are read only
   from AGT 1.5 on (aver>=AGT15), and the ST and Amiga ports are AGT 1.2
   and 1.3. */
static agt_ulong cur_u32(rec_cursor *c)
{
  const uchar *p=c->buff+c->bp;
  c->bp+=4;
  return p[0] | (p[1]<<8) | (p[2]<<16) | ((agt_ulong)p[3]<<24);
}

static uchar cur_bool(rec_cursor *c)
{
  uchar v=getb(c->buff+c->bp);
  c->bp+=BSZ;
  return v;
}

/* Step past a string field of leng, returning it as a Pascal string */
static uchar *cur_field(rec_cursor *c, int leng)
{
  cur_align(c);
  c->bp+=FLD(leng);
  return pfld(c->buff+c->bp-FLD(leng),leng);
}

static long cur_str(rec_cursor *c, int leng)
{
  return new_str((char*)cur_field(c,leng),leng,1);
}

static word cur_dict(rec_cursor *c, int leng)
{
  return add_dic1(cur_field(c,leng),leng);
}

static slist cur_slist(rec_cursor *c)
{
  return add_slist(cur_field(c,sizeof(tline)));
}

/* Whether the string field at the cursor reads "none": an unused entry */
static rbool cur_none(rec_cursor *c, int leng)
{
  return memcmp(pfld(c->buff+c->bp,leng),nonestr,5)==0;
}

/* A noun's or creature's name, or 0 with *unused set if it is "none";
   the field is skipped unaligned in that case */
static word cur_name(rec_cursor *c, rbool *unused)
{
  if (cur_none(c,SL_NAME)) {
    c->bp+=FLD(SL_NAME);
    *unused=1;
    return 0;
  }
  *unused=0;
  return cur_dict(c,SL_NAME);
}

/* Zero the noun or creature fields that only AGX games have */
#define clear_agx_only(r) \
  ((r).oclass=0, (r).isglobal=0, (r).flagnum=0, (r).seen=0, (r).proper=0)


/* The game signature, which goes into the IFID and into saved games: the
   sum, modulo 65536, of the bytes of every record in the DA2 (rooms), DA3
   (nouns), DA4 (creatures) and DA5 (commands) files that we read.  Only
   the first FRS_* bytes of a record count, or all of it if it is shorter
   (Amiga commands: see read_da5).  Published IFIDs depend on this, so it
   must not change, whatever else the readers do. */
static void sign_records(const rec_block *b, long recnum)
{
  long i, j;

  for(i=0;i<recnum;i++) {
    const uchar *rec=block_record(b,i);
    for(j=0;j<b->used;j++)
      game_sig=(game_sig+rec[j]) & 0xFFFF;
  }
}


static void read_da2(fc_type fc)
{
  int i, j, numroom;
  rec_cursor c;
  rec_block recs;
  room_rec *r;

  numroom=room_count();
  if (numroom<0) return;
  room_name=rmalloc(numroom*sizeof(long));

  load_records(&recs,fc,fDA2,FRS_ROOM,"room",numroom);
  sign_records(&recs,numroom);

  c.bp=0;
  for(i=0;i<numroom;i++)
    {
      r=&room[i];
      c.buff=block_record(&recs,i);
      c.bp=0;
      r->unused=cur_none(&c,SL_ROOM);
      room_name[i]=cur_str(&c,SL_ROOM);
      r->replace_word=cur_dict(&c,SL_WORD);
      r->replacing_word=cur_slist(&c);
      for(j=0;j<NUM_DIRS;j++) r->path[j]=cur_i16(&c);

      /* Menu flags */
      r->flag_noun_bits=(aver>=AGT15) ? cur_u32(&c) : 0;
      r->PIX_bits=(aver>=AGTME10) ? cur_u32(&c) : 0;

      r->path[DIR_SPECIAL]=cur_i16(&c);

      /* There's a small possibility that the 1.5/Hotel flag_noun_bits
	 goes here, rather than above; 1.5/F is known to go above */

      r->seen=cur_bool(&c);
      r->key=cur_i16(&c);
      r->locked_door=cur_bool(&c);
      /* The Dutch 1.2 runtime's rooms, 4 bytes shorter, have neither the
	 noun count nor points: light follows locked_door.  Querido's
	 170-byte records keep its oil lamp (noun 341) there, and its own
	 RUN.EXE starts in darkness when the start room's record names the
	 lamp at that offset.  Reading the English layout took end, win and
	 killplayer from past the record. */
      if (dutch_agt && aver<AGT15) {
	if (room_inside!=NULL) room_inside[i]=0;
	r->points=0;
	r->light=cur_i16(&c);
      } else {
	integer inside=cur_si16(&c);  /* # of nouns in this room */
	if (room_inside!=NULL) room_inside[i]=inside;
	r->points=cur_i16(&c);
	r->light=cur_i16(&c);
      }
      r->end=cur_bool(&c);
      r->win=cur_bool(&c);
      /* AGT 1.0 has no KILL_PLAYER: its rooms are GAME_END or GAME_WIN,
	 and the 1988 RUN.EXE ends An Underground Adventure in a GAME_END
	 room with the score alone, no word of death. */
      r->killplayer=(aver!=AGT10) ? cur_bool(&c) : 0;

      if (aver>=AGTME10) {
	r->initdesc=cur_i16(&c);
	r->pict=cur_i16(&c);
      } else {
	r->initdesc=0;
	r->pict=0;
      }
      r->autoverb=(aver>=AGTME15) ? cur_dict(&c,SL_WORD) : 0;
      r->oclass=0;
      r->seen=0;
    }
  if (DIAG)
    rprintf("   Internal:%ld\n",c.bp);
  free_records(&recs);
}



/*-------------------------------------------------------------------------*/
/* Read DA3: The Noun File.                                                */
/*-------------------------------------------------------------------------*/

static void read_da3(fc_type fc)
{
  int i, numnoun;
  rec_cursor c;
  rec_block recs;
  noun_rec *n;

  numnoun=noun_count();
  if (numnoun<0) return;
  noun_sdesc=rmalloc(numnoun*sizeof(long));
  noun_pos=rmalloc(numnoun*sizeof(long));
  
  load_records(&recs,fc,fDA3,FRS_NOUN,"noun",numnoun);
  sign_records(&recs,numnoun);
  if (aver==AGT15 && recs.recsize>263) aver=AGT15F;

  c.bp=0;
  for(i=0;i<numnoun;i++)
    {
      integer inside;
      n=&noun[i];
      c.buff=block_record(&recs,i);
      c.bp=0;
      n->name=cur_name(&c,&n->unused);
      noun_sdesc[i]=cur_str(&c,SL_TEXT);
      n->adj=cur_dict(&c,SL_NAME);

      n->initdesc=(aver>=AGT15F) ? cur_i16(&c) : 0;

      n->plural=cur_bool(&c);
      /* The following is a guess for ME games */
      noun_pos[i]=cur_str(&c,(ver==3)?SL_ROOM:SL_NAME);
      n->something_pos_near_noun=cur_bool(&c); /* These may not be valid */
      n->nearby_noun=cur_i16(&c);              /* in masters ed. */

      n->has_syns=cur_bool(&c);
      n->syns=cur_slist(&c);
      n->related_name=(aver>=AGT15) ? cur_dict(&c,SL_NAME) : 0;
      n->location=cur_i16(&c);
      n->weight=cur_i16(&c);
      n->size=cur_i16(&c);
      n->key=cur_i16(&c);
/* All of following flags known to be valid except
   pullable, on, and win */
      n->pushable=cur_bool(&c);
      n->pullable=cur_bool(&c);
      n->turnable=cur_bool(&c);
      n->playable=cur_bool(&c);
      n->readable=cur_bool(&c);
      n->on=cur_bool(&c);
      n->closable=cur_bool(&c);
      n->open=cur_bool(&c);
      n->lockable=cur_bool(&c);
      n->locked=cur_bool(&c);
      n->edible=cur_bool(&c);
      n->wearable=cur_bool(&c);
      n->drinkable=cur_bool(&c);
      n->poisonous=cur_bool(&c);
      n->movable=cur_bool(&c);
      n->light=cur_bool(&c);
      n->shootable=cur_bool(&c);
      n->num_shots=cur_i16(&c);
      n->points=cur_i16(&c);
      inside=cur_si16(&c);  /* # of nouns contained in this one */
      if (noun_inside!=NULL) noun_inside[i]=inside;
      n->win=cur_bool(&c);
      n->pict=(ver==3) ? cur_i16(&c) : 0;
      clear_agx_only(*n);  /* AGT games don't support classes */
    }
  if (DIAG)
    rprintf("   Internal:%ld\n",c.bp);
  free_records(&recs);
}



/*-------------------------------------------------------------------------*/
/* Read DA4: The Creature File.                                            */
/*-------------------------------------------------------------------------*/

static void read_da4(fc_type fc)
{
  int i, numcreat;
  rec_cursor c;
  rec_block recs;
  creat_rec *cr;

  numcreat=creat_count();
  if (numcreat<=0) return;
  creat_sdesc=rmalloc(numcreat*sizeof(long));

  load_records(&recs,fc,fDA4,FRS_CREAT,"creature",numcreat);
  sign_records(&recs,numcreat);

  c.bp=0;
  for(i=0;i<numcreat;i++)
    {
      integer inside;
      cr=&creature[i];
      c.buff=block_record(&recs,i);
      c.bp=0;
      cr->name=cur_name(&c,&cr->unused);
      creat_sdesc[i]=cur_str(&c,SL_TEXT);
      cr->adj=cur_dict(&c,SL_NAME);
      cr->initdesc=(ver==3) ? cur_i16(&c) : 0;
      cr->has_syns=cur_bool(&c);
      cr->syns=cur_slist(&c);
      cr->groupmemb=cur_bool(&c);
      cr->location=cur_i16(&c);
      cr->weapon=cur_i16(&c);
      cr->hostile=cur_bool(&c);
      cr->points=cur_i16(&c);
      inside=cur_si16(&c);  /* # of nouns the creature is carrying */
      if (creat_inside!=NULL) creat_inside[i]=inside;
      cr->counter=cur_i16(&c);
      cr->threshold=cur_i16(&c);
      cr->timethresh=cur_i16(&c);
      cr->timecounter=cur_i16(&c);
      cr->gender=cur_bool(&c);
      cr->pict=(ver==3) ? cur_i16(&c) : 0;
      clear_agx_only(*cr);  /* AGT games don't support classes */
    }
  if (DIAG)
    rprintf("   Internal:%ld\n",c.bp);
  free_records(&recs);
}




/*-------------------------------------------------------------------------*/
/* Read Commands (DA5 and DA6) and convert them to a uniform internal      */
/*   format.                                                               */
/*-------------------------------------------------------------------------*/


static int translate_vnum(int vnum)
/* actor is a numerical index occuring at the beginning of each command.
 In general, it contains the verb number of the verb associated with
   this command; because of AGiliTy's dictionary organization, we don't
   really need this (the verb itself will be converted to a number anyhow),
   but the field contains other useful information as well:
 i)If this command header is really the object of a redirection command,
   then the actor will have 1000 or 2000 added to it, depending on 
   AGT version.
 ii)If this command is directed at an actor, then the creature number
   will be in this field instead of the verb number. 
     Commands directed to ANYBODY have one plus the maximum verb number
   in this field (a hassle since the maximum verb number depends on 
   AGT version: Classic:106, Master's:123); EVERYONE is the next
   code after ANYBODY.
 What this routine does is rationalize the differences between AGT versions.
  --Verb values (ie. not referring to creatures) are converted to
          CMD_ACTOR_PLAYER.
  --Redirections are marked by multiplying by negative one and setting
          cmdsize to 0.
  --ANYBODY is set to CMD_ACTOR_ANYBODY
  --EVERYBODY is set to CMD_ACTOR_EVERYBODY
*/
{
  rbool redir; /* Is this command redirected? */
  integer anycode;
  int redir_val;

  /* Earlier games use 1000 as redirect value, later games use 2000: */
  /* We strip it off, but remember whether it was there or not so we 
     can restore this information later. */
  redir_val=(aver<=AGT18MAX ? 1000 : 2000);
  if (vnum>=redir_val) {
    vnum=vnum%redir_val;
    redir=1;
  } else redir=0;

  anycode=(aver<=AGT18MAX) ? 106 : 123;
  anycode+=lang->num_extra_verbs;

  /* Now to correct ANYBODY to something consistent and set verb
     references to 1 since we don't need them and they just confuse things */ 
  if (vnum<anycode) vnum=CMD_ACTOR_PLAYER;
  else if (vnum==anycode) vnum=CMD_ACTOR_ANYBODY;
  else if (vnum==anycode+1) vnum=CMD_ACTOR_EVERYBODY;
  
  /* Finally restore redirection info. We now use the sign of vnum
     to indicate this.*/
  if (redir) vnum=-vnum;

  return vnum;
}


/* The longest Amiga command, in tokens */
#define AM_MAX_CMD_TOKENS 100

static long badtokcnt;

/* The size of a DA6 code file, in words */
#define DA6_WORDS_15 5000
#define DA6_WORDS_16 10000
#define DA6_WORDS_ME 20000

static void read_da5(fc_type fc)
{
  long i, j;
  rec_cursor c;
  rec_block recs;

  if (!have_meta) return;
  if (last_cmd<=0)
    fatal("Bogus last_cmd");

  if (am_agt) {
    /* Amiga commands come in two sizes: 30 tokens (128-byte records,
       as Crusade's Compile writes) or 100 (268 bytes, as Oklib's
       Revenge and Humongous Cave have).  The record size tells. */
    load_records(&recs,fc,fDA5,2+3*FLD(SL_WORD)+2*AM_MAX_CMD_TOKENS,
		 "command",last_cmd);
    MAX_CMD_SIZE=(recs.recsize-2-3*FLD(SL_WORD))/2;
    if (MAX_CMD_SIZE>AM_MAX_CMD_TOKENS) MAX_CMD_SIZE=AM_MAX_CMD_TOKENS;
  } else
    load_records(&recs,fc,fDA5,FRS_CMD,"command",last_cmd);
  sign_records(&recs,last_cmd);

  if (aver>=AGT15F) cmd_ptr=rmalloc(sizeof(long)*last_cmd);
    else cmd_ptr=NULL;

  c.bp=0;
  for(i=0;i<last_cmd;i++)
    {
      c.buff=block_record(&recs,i);
      c.bp=0;
      command[i].actor=translate_vnum(cur_i16(&c));
      command[i].verbcmd=cur_dict(&c,SL_WORD);
      command[i].nouncmd=cur_dict(&c,SL_WORD);
      command[i].prep=(aver>=AGTME10) ? cur_dict(&c,SL_WORD) : 0;
      command[i].objcmd=cur_dict(&c,SL_WORD);
      command[i].noun_adj=command[i].obj_adj=0; 
      command[i].noun_obj=command[i].obj_obj=0;
      if (aver<AGT15F) {
	command[i].data=rmalloc(MAX_CMD_SIZE*sizeof(integer));
	for(j=0;j<MAX_CMD_SIZE;j++)
	  command[i].data[j]=cur_si16(&c);
	command[i].cmdsize=MAX_CMD_SIZE;
      }
      else
	cmd_ptr[i]=cur_i16(&c);
    }
  if (DIAG)
    rprintf("     Internal:%ld\n",c.bp);
  free_records(&recs);
}

/* Translate every command's opcodes into AGiliTy's own numbering */
static void translate_commands(void)
{
  long i;

  check_cmd_version();  /* This uses the opcodes to check gamefile
		       version information and change it if neccesary. */
  build_cmd_table();   /* Create the command translation table for
			 this version of AGT. */

  badtokcnt=0;
  if (!RAW_CMD_OUT)
    for(i=0;i<last_cmd;i++)
      fixcmd(command[i].data,command[i].cmdsize);
  rfree(cmd_table);
  if (badtokcnt>MAX_BADTOK)
    agtnwarn("Total number of bad opcodes:",badtokcnt,1);
}



static void read_da6(fc_type fc)
/* This will only be called for versions with a DA6 file--
   i.e. Master's Edition and proto-ME games. */
{
  genfile fda6;
  char *fullname, *errstr;
  long fsize; /* Size of the file */
  long cfile_size;  /* The size it should be, in tokens */
  uchar *code;      /* All of it */
  long i, j;
  long cmdstart, cmdend;   /* Marks the start and end of the current command */
  long ip;  /* Points to instruction in cmd.data[] that we are writing to */
 
  fda6=openfile(fc,fDA6,"Could not open code file '%s'.",1);
  fsize=binsize(fda6);
  fullname=formal_name(fc,fDA6);
  if (DIAG) rprintf("Reading code file %s (size:%ld)\n",fullname,fsize);

  /* The code file holds a fixed number of 16-bit words */
  if (aver==AGT15F && fsize==2*DA6_WORDS_16) aver=AGT16;
  if (aver>=AGTME10) cfile_size=DA6_WORDS_ME;
  else if (aver==AGT16) cfile_size=DA6_WORDS_16;
  else cfile_size=DA6_WORDS_15;

  if (fsize!=2*cfile_size)
    bad_code_file(0,fullname);

  code=rmalloc(2*cfile_size);
  if (!binread(fda6,code,2,cfile_size,&errstr)) fatal(errstr);
  readclose(fda6);

  for(i=0;i<last_cmd;i++)
    if (cmd_ptr[i]>=2) {
      for(j=i+1;j<last_cmd && cmd_ptr[j]<=cmd_ptr[i];j++);
      if (j<last_cmd) cmdend=cmd_ptr[j];
      else cmdend=cfile_size;
      if (cmdend>cfile_size) bad_code_file(1,fullname);
      --cmdend;
      cmdstart=cmd_ptr[i]-1;
      command[i].cmdsize=cmdend-cmdstart;
      command[i].data=rmalloc(command[i].cmdsize*sizeof(integer));
      
      for(ip=0;ip<command[i].cmdsize;ip++)
	command[i].data[ip]=sget16(code+2*(cmdstart+ip));
    }
    else { 
      command[i].data=NULL;
      command[i].cmdsize=0;
    }
  rfree(code);
  rfree(fullname);
}





static int check_endcmd(void)  
/* What is the most common last byte for metacommands? Except
 under very abnormal situations, this should be the EndCmd opcode */
{
  int count[MAX_TOKEN_ID+1];
  int i, tok, maxcnt, maxtok;
  /* int nextcnt; */

  for(i=0;i<=MAX_TOKEN_ID;i++) count[i]=0;
  for(i=0;i<last_cmd;i++)
    if (command[i].cmdsize>0) {
      tok=command[i].data[command[i].cmdsize-1];
      if (tok>=0 && tok<=MAX_TOKEN_ID) count[tok]++;
    }
  maxcnt=maxtok=0; /* nextcnt=0;*/
  for(i=0;i<=MAX_TOKEN_ID;i++)
    if (count[i]>=maxcnt) {
/*      nextcnt=maxcnt; */
      maxcnt=count[i];
      maxtok=i;}
  return maxtok;
}

static int compute_endcode(int v)
/* Computes the correct endcode for a given gamefile version  */
{
  int i;

  for(i=0;FIX_LIST[v][i].tnew!=-1;i++);
  return (FIX_LIST[v][i].told-3);  /* -3 to get to EndCmd */
}


static void check_cmd_version(void)
/* Run through the commands looking at the last legal byte. This is
   normally the EndCmd token code, which can give us info on which
   token encoding scheme is being used. */
{
  int endcode;

  endcode=check_endcmd();
  if (DIAG) rprintf("  (EndCmd=%d)\n",endcode);
  if (endcode<150) return; /* No metacommands, or something else is wrong. */
  if (endcode==compute_endcode(aver)) return; /* We're okay */

 /* Check for the special cases we know about */
  if (aver==AGT135) {
    if (endcode==compute_endcode(AGT182)) {aver=AGT182;return;}
    else if (endcode==compute_endcode(AGT118)) {aver=AGT118; return;}
  }
  if (aver==AGTME10)
    if (endcode==compute_endcode(AGTME10A)) {aver=AGTME10A;return;}
  if (aver==AGTMAST)
    if (endcode==compute_endcode(AGTME155)) {aver=AGTME155;return;}
  
  /* If we still haven't fixed the problem, print out a warning and
   pray. */
  agtnwarn("Game has invalid EndCmd: ",endcode,1);
}



static void build_cmd_table(void)
{
  int told,tnew,fp;
  const cmd_fix_rec *fixtbl;

  topcmd=compute_endcode(aver)+3;
  cmd_table=rmalloc(sizeof(short)*topcmd);

  fixtbl=FIX_LIST[aver];  
  fp=0;  /* Pointer into fix table */
  tnew=0;  /* This shouldn't be neccessary */
  for(told=0;told<topcmd;) {
    if (told==fixtbl[fp].told) tnew=fixtbl[fp++].tnew;
    cmd_table[told++]=tnew++;
  }
}



static void badtokerr(char *s, int tok)
{
  if (++badtokcnt<=MAX_BADTOK) agtnwarn(s,tok,1);
}

static void fixcmd(integer *clist,int cnt)
/* Okay, we need to go through the elements of clist (which is an array,
  actually), figure out which ones are commands (as opposed to arguments)
  and tweak them to hide version differences. */
{
  long ip;

  /* Now need to go through and adjust opcodes. */
  for(ip=0;ip<cnt;ip++)
    if (clist[ip]>=topcmd || clist[ip]<0) 
      badtokerr("Invalid token found: ",clist[ip]);
    else { 

      clist[ip]=cmd_table[clist[ip]]; /* Translate */

     /* Now increment ip by the length of the instruction */ 
     /* Remember that we are already incrementing by one automatically */
      
      if (clist[ip]>=END_ACT) break; /* CMD end marker */
      if (clist[ip]<=MAX_COND)   
	ip+=cond_def[clist[ip]].argnum;
      else if (clist[ip]<WIN_ACT) {
	if (clist[ip]==ACT_AskQuestion && ip+1<cnt) /* AskQuestion: Adjust top_quest */
	  if (top_quest<clist[ip+1]) top_quest=clist[ip+1];
	ip+=act_def[clist[ip]-START_ACT].argnum;	  
      }
      /* else do nothing */
    }
}





/*-------------------------------------------------------------------------*/
/* DA1 Reading Utilites: routines to read the various lines of the DA1 file */
/*-------------------------------------------------------------------------*/

static void chop_newline(char *s)
/* Remove trailing \r,\n, etc. characters */
{
  char *t;

  for(t=s;*t!=0;t++); /* Find the end of the string */
  for(;t>=s && (*t==0 || *t=='\r'|| *t=='\n');t--);
  *(t+1)=0;
}

static void fix_answer(char *s)
/* Put answer s into standard format: all lower case and with trailing/
   following whitespace removed */
{
  char *t, *p;

  for(t=s;*t!=0;t++)
    *t=tolower(*t);
 /* Eliminate trailing space and newlines */
  for(;t>=s && (*t==0 || rspace(*t)); t--);
  *(t+1)=0;
 /* Eliminate leading space and newlines */ 
  for(t=s;rspace(*t);t++);
  if (t!=s) {
    for(p=s;*t!=0;)
      *(p++)=*(t++);
    *p=0;
  }
}


/* The DA1 line reader: the file, its last line, and whether that line is
   held back to be read again (by isbool and isnum, which only look). */
static struct {
  genfile fd;
  char line[81];
  int hold;
  int linenum;
  rbool unexpected_eof;
} da1;

static void read_line(char *typestr)
/* Read a line into buffer, unless da1.hold is set, in which case we want
   to use the last line read */
{
  if (da1.hold==0)
    { 
      readln(da1.fd,da1.line,80);
      if (da1.line[0]==0 && texteof(da1.fd)) {
	da1.unexpected_eof=1;
	strcpy(da1.line,">End Of File<");} 
      else chop_newline(da1.line);
      da1.linenum++;
    }
  if (debug_da1 && typestr!=NULL) 
    {
      rprintf("%s %4d:%s",typestr,da1.linenum,da1.line);
      if (da1.hold) rprintf("     *");
      writeln("");
    }
  da1.hold=0;
}


static void report(char *s)
{
  if (DIAG) rprintf("REPORT:%s at %d\n",s,da1.linenum);
}

static int isbool(void)
{
  read_line(NULL);
  da1.hold=1;
  return (strncasecmp(da1.line,"TRUE",4)==0 ||
	  strncasecmp(da1.line,"FALSE",5)==0);
}

static int isnum(void)
{
  char *errstr;

  read_line(NULL);
  da1.hold=1;
  strtol(da1.line,&errstr,10);
  while (*errstr=='\n' || *errstr=='\r') errstr++;
  if (debug_da1)
    rprintf("NUMCHK: %s==>%c\n",da1.line,*errstr);
  return (*errstr=='\0');
}

static rbool readrbool(void)
{
  read_line("BOOL");
  return (strncasecmp(da1.line,"TRUE",4)==0);
}


static long readnum(void)
{
  read_line("NUM ");
  return strtol(da1.line,NULL,10);
}


static void readptr(descr_ptr *desc)
{
  read_line("PTR ");
  desc->start=strtol(da1.line,NULL,10);
  read_line("LEN");
  desc->size=strtol(da1.line,NULL,10);
}


static void readjunk(void)
{
  read_line("JUNK");
}

static void readtext(tline s)
{
  read_line("TEXT");
  strncpy((char*)s,da1.line,80);
  s[80]=0;
}

static long readfname(void)
{
  read_line("FILE");
  return new_str(da1.line,0,0);
  /* Copy filename string to static string space and return index */
}

static word readdict(void)
{
  read_line("DICT");
  return add_dict(da1.line);
}


static slist readslist(void)  /* Read in synonym list line */
{
  int j;

  read_line("SYN ");
/* Need to see if it is none or * terminated.  */
  for(j=0;da1.line[j]!=0 && da1.line[j]!='*';j++);
  da1.line[j]=0;
  return add_words(da1.line,j);
}



/*-------------------------------------------------------------------------*/
/* Version analysis: Utilities to analyse the file format version and      */
/*   deduce sizes.                                                         */
/*-------------------------------------------------------------------------*/

static int soggy_test(fc_type fc)
{
  genfile fda3;
  long fsize;

  if (DIAG) {
    char *s;
    s=formal_name(fc,fDA3);
    rprintf("Testing %s for abnormal noun organization....",s);
    rfree(s);
  }
  fda3=openfile(fc,fDA3,"Could not find noun file '%s'.",1);
  fsize=binsize(fda3);
  readclose(fda3);

  if (fsize % (maxnoun-300+1)!=0) {
    if (DIAG) rprintf("FOUND!\n");
    return 1;
  }
  if (fsize / (maxnoun-300+1) > 300) {
    if (DIAG) rprintf("FOUND!\n");
    return 1;
  }
  if (DIAG) rprintf("nope.\n");
  return 0;	       
}


/* Guess ver, unless it was forced, from the counts of rooms, nouns and
   creatures. */
static void deduce_ver(fc_type fc)
{
  if (ver==0) {
    ver=1;
    if (maxroom>=200) ver=2;
    else if (maxnoun!=0) 
      if (maxnoun<300) 
	if (maxcreat!=0)
	  if (maxcreat>=500) ver=4; /* SOGGY */
	  else ver=1;    /* Small */ 
	else if (aver==AGTCOS) ver=4; /* SOGGY */
	else ver=1;  /* Small */
      else if (aver!=AGTCOS) ver=2;    /* Large */
      else if (soggy_test(fc)) ver=4;
      else ver=2;
    else if (maxcreat!=0) 
      if (maxcreat>=500) 
	if (aver!=AGTCOS) ver=2; /* Large */
	else if (soggy_test(fc)) ver=4;  /* Either large or SOGGY */
        else ver=2;
      else ver=1;  /* Small */
    else 
      agtwarn("No nouns or creatures: unable to determine version."
              "\nAssuming AGT Small",0);
  }
}

/* Set the limits that follow from ver and aver: object numbering, counts
   of questions, messages and error messages, string lengths. */
static void set_version_limits(void)
{
  if (aver<AGTME15) 
    MaxQuestion=25; 
  else
    MaxQuestion=100; /* This is a guess. */
  if (aver==AGTCOS) 
    MaxQuestion=10;
  if (aver==AGT15 || aver==AGT15F) 
    MaxQuestion=41;
  first_room=2;
  if (ver==1)
    {
      first_noun=200;
      first_creat=300;
      last_obj=399;
      last_message=250;
    }
  else /* ver 2 or 3 or 4 */ 
    {
      if (ver!=4) 
	first_noun=300;
      else first_noun=200;
      first_creat=500;
      last_obj=699;
      if (aver<=AGT12) last_message=500;
      else if (aver<AGTME155) last_message=600;
      else last_message=800;
    }
  if (aver==AGTCOS) { 
    if (ver==4) last_obj=610;
    else last_obj=599;
    if (ver==4) last_message=810; /* Soggy case */
    else last_message=700;
  }

  if (agt_is_18x()) {
    bold_mode=1;
    build_fixchar();
    fixchar['\\']=FORMAT_CODE;
  }
  
  if (aver<AGTME10) 
    { SL_TEXT=81;SL_NAME=SL_WORD=23;SL_ROOM=31;}
  else 
    { SL_TEXT=81;SL_NAME=SL_WORD=16;SL_ROOM=31;}
  if (aver==AGT15 || aver==AGT15F) SL_NAME=SL_WORD=16;

  if (aver>=AGTME10) {
    MAX_USTR=25;
    MAX_SUB=AGT_SUBROUTINES;
  }
  else MAX_SUB=MAX_USTR=0;

  if (aver>=AGT15)
    NUM_ERR=185; /* Number of standard error messages */
  else 
    NUM_ERR=0;

  DVERB=AGT_DUMMY_VERBS;
  DVERB+=lang->num_extra_verbs;
  FLAG_NUM=255;
  CNT_NUM=VAR_NUM=50;
  exitmsg_base=1000;

  num_rflags=num_nflags=num_cflags=0;
  num_rprops=num_nprops=num_cprops=0;
  objflag=NULL; objprop=NULL;
  attrtable=NULL; proptable=NULL;
  oflag_cnt=0; oprop_cnt=0;
  propstr=NULL; propstr_size=0;
  vartable=NULL;  flagtable=NULL; 
}

/* Allocate space for all of the 'immortal' data structures.  We do this
   all at once to avoid fragmentation; all of the following will be around
   for the life of the program (unless we restart) and so should be
   allocated first.  If diag is true, we will also allocate space for noun
   inside information; this is used by agtout */
static void alloc_game_arrays(rbool diag)
{
  synlist=rmalloc(sizeof(slist)*TOTAL_VERB);
  comblist=NULL; /* The original AGT didn't support multi-word verbs */
  num_comb=0;
  userprep=NULL; /* ... nor did it allow user-defined prepositions */
  num_prep=0;

  if (numglobal>0)
    globalnoun=rmalloc(numglobal*sizeof(word));

  if (aver<AGTME15 && aver!=AGT10) {
    question=rmalloc(MaxQuestion*sizeof(tline));
    answer=rmalloc(MaxQuestion*sizeof(tline));
  } 
  else if (aver>=AGTME15) {
    quest_ptr=rmalloc(MaxQuestion*sizeof(descr_ptr));
    ans_ptr=rmalloc(MaxQuestion*sizeof(descr_ptr));}
  msg_ptr=rmalloc((last_message)*sizeof(descr_ptr));

  if (maxroom>=first_room) {
    room=rmalloc(room_count()*sizeof(room_rec)); 
    room_ptr=rmalloc(room_count()*sizeof(descr_ptr));
    help_ptr=rmalloc(room_count()*sizeof(descr_ptr));
    special_ptr=rmalloc(room_count()*sizeof(descr_ptr));
    if (diag) room_inside=rmalloc(room_count()*sizeof(integer));
  }
    
  if (maxnoun>=first_noun) {
    noun=rmalloc(noun_count()*sizeof(noun_rec));
    noun_ptr=rmalloc(noun_count()*sizeof(descr_ptr));
    push_ptr=rmalloc(noun_count()*sizeof(descr_ptr));
    pull_ptr=rmalloc(noun_count()*sizeof(descr_ptr));
    text_ptr=rmalloc(noun_count()*sizeof(descr_ptr));
    turn_ptr=rmalloc(noun_count()*sizeof(descr_ptr));
    play_ptr=rmalloc(noun_count()*sizeof(descr_ptr));
    if (diag) noun_inside=rmalloc(noun_count()*sizeof(integer));
  }

  if (maxcreat>=first_creat) {
    creature=rmalloc(creat_count()*sizeof(creat_rec));
    creat_ptr=rmalloc(creat_count()*sizeof(descr_ptr));
    ask_ptr=rmalloc(creat_count()*sizeof(descr_ptr));
    talk_ptr=rmalloc(creat_count()*sizeof(descr_ptr));
    if (diag) creat_inside=rmalloc(creat_count()*sizeof(integer));
  }

  if (aver>=AGTME10) {
    userstr=rmalloc(MAX_USTR*sizeof(tline));
    sub_name=rmalloc(MAX_SUB*sizeof(word));
  }
  command=rmalloc(sizeof(cmd_rec)*last_cmd);

  if (aver>=AGT15)
    err_ptr=rmalloc(NUM_ERR*sizeof(descr_ptr));


  reinit_dict(0); /* The dictionary grows dynamically so we want to 
		    allocate it AFTER we have allocated all the permenent
		    things */
}

static void deduce_sizes(fc_type fc, rbool diag)
{
  deduce_ver(fc);
  set_version_limits();
  alloc_game_arrays(diag);
}




/*-------------------------------------------------------------------------*/
/* Read DA1: The Info file; this is a text file containing a miscellany of */
/*   game information that wouldn't fit elsewhere                          */
/*-------------------------------------------------------------------------*/

/* try_read_da1's results other than a version to try next */
#define DA1_READ_OK 0      /* The file read as the current aver */
#define DA1_IS_DUTCH (-1)  /* Same aver again, now with dutch_agt set */

/* The DA1 reader is in sections, read in turn.  Each returns 0 to go on
   to the next, or else what try_read_da1 returns: an aver to try instead,
   or DA1_IS_DUTCH. */

/* Game settings, counts of rooms, nouns, creatures and metacommands, and
   the introduction.  Tells Master's Edition and AGT 1.0 files apart. */
static int da1_read_header(void)
{
  MAX_CMD_SIZE=30;
  maxpict=maxpix=maxfont=maxsong=0;
  da1.linenum=0;da1.hold=0;
  game_sig=0;
  da1.unexpected_eof=0;

  if (aver==0 && isbool()) aver=AGTMAST;
 /* From this point on can assume ME detected */

  freeze_mode=0;  /* The default values */
  if (aver>=AGTME10) {  /* 2 rbool */
    debug_mode=readrbool(); /* DEBUG */ 
    if (aver>=AGTME15) {
      if (!isbool()) aver=AGTME10;
      else freeze_mode=readrbool(); } /* FREEZE */ 
    ver=3;
  }

  start_room=readnum();  
  treas_room=readnum();
  if (aver!=AGT10) resurrect_room=readnum();
    else resurrect_room=start_room; 
  if (aver>=AGTME10) {  /* 4 int */ 
    score_mode=readnum();  /* Score option */
    statusmode=readnum();  /* Status option */
    start_time=readnum(); /* Starting time */
    delta_time=readnum(); /* Delta_time */
  } else
    {
      statusmode=STATUS_SCORE_MOVES; score_mode=0;
      start_time=delta_time=0;
    }
  max_lives=readnum();
  if (aver!=AGT10) max_score=readnum();
    else max_score=0;
  maxroom=readnum();
  maxnoun=readnum();
  maxcreat=readnum();
  if (aver>=AGTME10) numglobal=readnum();/* # of global nouns? */
    else numglobal=0;
  last_cmd=readnum();
  readjunk();  /* Number of items being carried */
  readjunk();  /* Number of items being worn */
  if (isbool()) return AGT10; /* AGT v1.0 */
       /* From this point on, can assume AGT v1.0 is detected. */
  readptr(&intro_ptr);
  return 0;
}

/* Flag nouns, and in the Master's Edition global nouns. */
static void da1_read_flag_nouns(void)
{
  int i;

  if (aver>=AGTME10)  {     
       
    (void)readdict();  /* ?!?! Not sure what this is */  

    report("Reading global and flag nouns");

    for(i=0;i<MAX_FLAG_NOUN;i++) 
      flag_noun[i]=readdict();  /* Read in flag nouns; may be NONE */  
    for(;i<32;i++)
      readjunk();
    
    for(i=0;i<numglobal;i++)
      globalnoun[i]=readdict();  /* Global nouns */
  } else if (aver>=AGT15) {

    (void)readdict();

    report("Reading flag nouns");
    for(i=0;i<MAX_FLAG_NOUN;i++)
      flag_noun[i]=readdict();
  } else
    for(i=0;i<MAX_FLAG_NOUN;i++)
      flag_noun[i]=0;
}

/* Questions and answers: their text before the Master's Edition 1.5,
   description pointers from it on. */
static void da1_read_questions(void)
{
  int i;

  report("Reading questions and junk");
  
  if (aver<AGTME15 && aver!=AGT10) {
    for(i=0;i<MaxQuestion;i++)
      {
	readtext(question[i]); /* Question[i]== question #(i+1) */
	chop_newline(question[i]);
	readtext(answer[i]);
	fix_answer(answer[i]);
      }
  } else if (aver>=AGTME15) {
    /* There are 400 lines of description pointers, meaning 
       200 descriptions. I'm guessing they're all questions and
       answers, which means that there are 100 questions here. */
    for(i=0;i<MaxQuestion;i++) 
      {
	readptr(&quest_ptr[i]);
	readptr(&ans_ptr[i]);
      }
  }
}

/* Whether there are metacommands; the line must be a boolean, or the
   file is some other version. */
static int da1_read_have_meta(void)
{
  int i;

  if (!isbool()) {  /* Something is wrong... */
    if (aver==AGTMAST)
      return AGTME10;
    else if (aver!=AGTCOS && aver!=AGT15 && aver!=AGT15F) return AGTCOS;
    else return AGT15;
  }
  report("Reading have_meta");
  have_meta=readrbool();

  if (have_meta) {
    for(i=0;i<=last_obj;i++) {  /* i.e. iterate over all objects */
      readjunk();
      readjunk();
    }
  } 

  /* The Master's Edition apparently _always_ sets have_meta,
     even if there are no metacommands. The only way to determine
     if there are really metacommands is to check last_cmd */  
  if (aver>=AGTME10 && last_cmd==0) have_meta=0;
  return 0;
}

/* Verb synonyms.  An early file with something other than a number
   after them is Dutch, and is read again from the start. */
static int da1_read_synonyms(void)
{
  int i;

  report("Reading synonyms");

  for(i=0;i<TOTAL_VERB;i++)
    synlist[i]=synptr;  /* Is this correct? */
  addsyn(-1); /* Put an end-of-list marker in place */

  for(i=0;i<VERB_VIEW;i++)
    synlist[i]=readslist();   /* May read <none> */

  if (aver>=AGTME10) { /* Unknown verbs */
    synlist[VERB_VIEW]=readslist();
    synlist[VERB_AFTER]=synlist[VERB_THROW];
    synlist[VERB_THROW]=readslist();
  }

  if (aver==AGT183) {
    /* Eliminate LIST_EXITS and add INSTRUCTIONS */
    synlist[VERB_INSTRUCTIONS]=synlist[VERB_REMOVE];
       /* 1.83 lists INSTRUCTIONS where we have REMOVE; move it up
	  to where it belongs */
    for(i=VERB_REMOVE;i>VERB_LISTEXIT;i--)  /* REMOVE down to BRIEF */
      synlist[i]=synlist[i-1];
    synlist[VERB_LISTEXIT]=synptr;  /* LIST_EXITS, which doesn't exist
				      in 1.83 and so can't have synonyms */
    addsyn(-1);
  }

  if (am_agt) {
    /* Amiga AGT has two more built-in verbs after these, numbered 56
       and 57 in DA5 (which therefore numbers DUMMY_VERB1 58, not 56),
       and two fewer dummy verbs.  What the two are is unknown: every
       Amiga game seen leaves their synonym lines "none". */
    readjunk();
    readjunk();
  }

  report("Starting dummy verbs"); 
  if (am_agt) {
    /* 48 dummy verbs, listed in pairs (DUMMY_VERBi+1, DUMMY_VERBi+25);
       DUMMY_VERB49 and 50 keep the empty list. */
    for(i=0;i<AM_AGT_DUMMY_VERBS/2;i++) {
      synlist[i+BASE_VERB]=readslist();
      synlist[i+BASE_VERB+AM_AGT_DUMMY_VERBS/2]=readslist();
    }
  } else
  for(i=0;i<AGT_DUMMY_VERBS/2;i++) {
    if (i!=0 || aver<AGTME10) 
      synlist[i+BASE_VERB]=readslist();
    synlist[i+BASE_VERB+AGT_DUMMY_VERBS/2]=readslist();
    }
  if (aver>=AGTME10) {
    synlist[BASE_VERB]=readslist();
    for(i=0;i<AGT_SUBROUTINES;i++)
      synlist[i+BASE_VERB+AGT_DUMMY_VERBS]=readslist();
  }
  /* The Dutch runtime has extra verbs here, where the description pointers
     (all numbers) would otherwise start.  Start over if we find them. */
  if (dutch_agt)
    for(i=0;i<lang->num_extra_verbs;i++)
      synlist[i+BASE_VERB+AGT_DUMMY_VERBS]=readslist();
  else if (aver<AGT15) {
    read_line(NULL);
    da1.hold=1;
    if (!da1.unexpected_eof && da1.line[0]!='-' 
	&& !(da1.line[0]>='0' && da1.line[0]<='9')) {
      set_language(1);
      return DA1_IS_DUTCH;
    }
  }
  return 0;
}

/* Description pointers: error messages, messages, rooms, nouns and
   creatures.  Where they run out tells the early versions apart. */
static int da1_read_descptrs(void)
{
  int i;

  report("Reading DESC ptrs"); 
  if (aver>=AGT15)
    for(i=0;i<NUM_ERR;i++) 
      readptr(&err_ptr[i]); /* Read in "standard" error messages. */
  else /* Otherwise need to initialize them to nothing */
    for(i=0;i<NUM_ERR;i++)
      { err_ptr[i].start=0;err_ptr[i].size=-1;}

  report("Reading messages");
  if (DIAG) rprintf("  MSGS:1..%ld [%ld]\n",last_message,last_message);
  for(i=0;i<last_message;i++)  
    readptr(&msg_ptr[i]);

  report("Reading room descs");
  for(i=0;i<room_count();i++) {
    readptr(&room_ptr[i]);
    readptr(&help_ptr[i]);
    readptr(&special_ptr[i]);
  }

  report("Reading noun descs");
  for(i=0;i<noun_count();i++) {
    readptr(&noun_ptr[i]);
    readptr(&push_ptr[i]);
    readptr(&pull_ptr[i]);
    readptr(&text_ptr[i]);
    readptr(&turn_ptr[i]);
    readptr(&play_ptr[i]);
    }

  report("Reading creatures");
  if (maxcreat>=first_creat) {
    for(i=0;i<creat_count();i++) {
      readptr(&creat_ptr[i]);
      if (aver!=0 && aver<=AGTCLASS) {
	ask_ptr[i].start=talk_ptr[i].start=0;
	ask_ptr[i].size=talk_ptr[i].size=-1;
      }
      else{
	readptr(&talk_ptr[i]);
	readptr(&ask_ptr[i]);
	if (aver==0 && (talk_ptr[i].size==0 || ask_ptr[i].size==0 ||
			da1.unexpected_eof)) return AGT135;
      }
    }
  }
  if (aver==AGT135 && da1.unexpected_eof) return AGT12;
  return 0;
}

/* The Master's Edition's picture, PIX, sound and font files, and its
   user strings. */
static int da1_read_media(void)
{
  int i;

  if (aver>=AGTME10)
    {
      if (aver>=AGTME155 && !isnum()) return AGTME15;

      maxpict=rangefix(readnum()); /* Number of pictures */
      maxpix=rangefix(readnum()); /* Numper of PIXs */
      maxsong=rangefix(readnum()); /* Number of sounds */
      maxfont=rangefix(readnum()); /* Number of fonts. */

      if (maxpix>MAX_PIX) {
	rprintf("Invalid MAXPIX value?!?\n");
	maxpix=MAX_PIX;
      }

      t_pictlist=rmalloc(sizeof(long)*maxpict);
      t_pixlist=rmalloc(sizeof(long)*maxpix);
      t_songlist=rmalloc(sizeof(long)*maxsong);      
      t_fontlist=rmalloc(sizeof(long)*maxfont);

      for(i=0;i<maxpict;i++) 
	t_pictlist[i]=readfname(); /* picture file names */
      for(i=0;i<maxpix;i++) 
	pix_name[i]=readdict(); /* PIX names */
      for(i=0;i<maxpix;i++) 
	t_pixlist[i]=readfname(); /* PIX filenames */
      for(i=0;i<maxsong;i++) 
	t_songlist[i]=readfname(); /* Sound filenames */
      for(i=0;i<maxfont;i++) 
	t_fontlist[i]=readfname(); /* Font filenames */

      for(i=0;i<MAX_USTR;i++) 
	readtext(userstr[i]); /* This is just a guess-- should be 
				 tested. */
    } else {
      for(i=0;i<MAX_PIX;i++) pix_name[i]=0;
      maxpict=maxpix=maxsong=maxfont=0;
    }
  return 0;
}

/* AGT 1.83's status line and clock settings, after the pointers. */
static int da1_read_183_trailer(void)
{
  if ((aver==AGT135 || aver==0) && isnum()) return AGT183;
  if (aver==AGT183) {
    long tval;
    tval=readnum();  /* Needs to be translated */
    if (tval>=1 && tval<=4)
      statusmode=agt18_statmode[tval-1];
    else statusmode=STATUS_SCORE_MOVES;
    tval=readnum();       /* Hours */
    start_time=readnum(); /* Minutes */
    tval+=start_time/60; start_time=(start_time%60)+100*tval;
    if (readrbool() && start_time<1200) 
      start_time+=1200;
    milltime_mode=readrbool(); /* Military time */
    delta_time=readnum();
  }
  return 0;
}

static int try_read_da1(fc_type fc,genfile fda1,rbool diag)
/* Returns new aver value to try, DA1_IS_DUTCH, or DA1_READ_OK. */
/* diag determines if noun inside info will be read */
/* VER values: 1=Small
               2=Large
	       3=Master's Edition
	       4="Soggy Large", with a larger last_room
*/
/* AVER values: see agility.h for the current values */
/* NOTE:  This routine is allowed to set *ver*, but is not allowed to 
   change *aver*; should it be neccessary to change *aver*, then the routine
   should return the new *aver* value.  
  (The only exception to this is in the very beginning-- and that may get
     changed) 
  [This is done to allow the user to force a version number]
*/ 
{
  int result;

  da1.fd=fda1;
  if ((result=da1_read_header())!=0) return result;
  deduce_sizes(fc,diag);
  da1_read_flag_nouns();
  da1_read_questions();
  if ((result=da1_read_have_meta())!=0) return result;
  if ((result=da1_read_synonyms())!=0) return result;
  if ((result=da1_read_descptrs())!=0) return result;
  if ((result=da1_read_media())!=0) return result;
  if ((result=da1_read_183_trailer())!=0) return result;
  if (DIAG) rprintf("Read in  %d lines\n",da1.linenum);
  return DA1_READ_OK;
}



/* The arrays try_read_da1 allocates (or new_str grows, for static_str),
   which a restart frees.  Not all of them are allocated in every
   version; the rest stay NULL. */
#define DA1_ARRAYS(X) \
  X(static_str) X(synlist) X(command) X(globalnoun) \
  X(userstr) X(sub_name) X(err_ptr) X(msg_ptr) \
  X(question) X(answer) X(quest_ptr) X(ans_ptr) \
  X(room) X(room_ptr) X(help_ptr) X(special_ptr) X(room_inside) \
  X(noun) X(noun_ptr) X(push_ptr) X(pull_ptr) X(text_ptr) \
  X(turn_ptr) X(play_ptr) X(noun_inside) \
  X(creature) X(creat_ptr) X(ask_ptr) X(talk_ptr) X(creat_inside) \
  X(t_pictlist) X(t_pixlist) X(t_songlist) X(t_fontlist)

static void set_da1_null(void)
/* Set pointers that are malloc'd by try_read_da1 to NULL, to clear
 the way for free_da1_stuff to recover them */
{
#define X(p) p=NULL;
  DA1_ARRAYS(X)
#undef X
  ss_end=ss_size=0;
  cmd_ptr=NULL;
  pictlist=pixlist=fontlist=songlist=NULL;
}

static void free_da1_stuff(void)
     /* Free all data structures malloc'd by try_read_da1 */
     /* (This is neccessary since try_read_da1 may have to restart) */
     /* Note that if a pointer is NULL, rfree does nothing */
     /* Recall that rfree() is a macro that sets its argument to NULL */
     /* after freeing it */
{
#define X(p) rfree(p);
  DA1_ARRAYS(X)
#undef X
  ss_end=ss_size=0;
  free_dict();
}

static rbool read_da1(fc_type fc, rbool diag)
     /* diag is set by agtout to save extra diagnostic information */
     /* It has nothing to do with DIAG */
{
  genfile fda1;
  int i;

  ver=0;aver=0;
  top_quest=0; /* Highest question actually referenced; set by fixcmd */
  fda1=openfile(fc,fDA1,NULL,0);
  if (fda1==NULL) return 0;

  if (DIAG) {
    char *s;
    s=formal_name(fc,fDA1);
    rprintf("Reading info file %s\n",s);
    rfree(s);
  }
  set_da1_null();
  set_language(0);
  while( (i=try_read_da1(fc,fda1,diag))!=DA1_READ_OK)
    {
      if (i==DA1_IS_DUTCH) i=aver; /* Same version, but now Dutch */
      else if (aver==i) {
	rprintf("[Recoginiton loop: AVER=%d]\n",aver);
	fatal("AGT version not recognized\n");
      }
      aver=i;
      /* fseek(fda1,0,SEEK_SET);  Go back to beginning... */ 
      textrewind(fda1);
      if (DIAG) 
	rprintf("...Found incompatibility; restarting, w/ AVER=%d\n",aver);
      free_da1_stuff();
      /* set_da1_null();*/
      ver=0;
    }
  if (aver==0) aver=AGTSTD; /* i.e. if we didn't notice any differences from
			  standard format, it must be a standard file. */
  readclose(fda1);
  return 1; /* Success */
}



/*-------------------------------------------------------------------------*/
/* Miscellaneous routines to tie up loose ends and clean up afterwards.    */
/*-------------------------------------------------------------------------*/

/* Interpreter settings implied by the game's AGT version */
static void apply_version_quirks(void)
{
  if (agt_is_18x()) {
    intro_first=1;
    max_lives=1;
    TWO_CYCLE=1;
    PURE_AFTER=0;
  } else {
    intro_first=0;
    TWO_CYCLE=0;
    PURE_AFTER=1;
  }

  min_ver=0;  /* All original AGT games will run with any version of 
		 AGiliTy. */

  if (aver>=AGTME10)
    PURE_ROOMTITLE=0;

  if (aver>=AGT15)
    box_title=1;
  else box_title=0;
}

/* The sum of every object's points, unless the game gave max_score */
static void compute_max_score(void)
{
  int i;

  if (max_score!=0) return;
  for(i=0;i<room_count();i++)
    if (!room[i].unused) max_score+=room[i].points;
  for(i=0;i<noun_count();i++)
    if (!noun[i].unused) max_score+=noun[i].points;
  for(i=0;i<creat_count();i++)
    if (!creature[i].unused) max_score+=creature[i].points;
}

/* Turn the offsets into static_str into pointers, and free the offset
   arrays */
static void resolve_static_strings(void)
{
  int i;

  if (ss_end>0)
    static_str=rrealloc(static_str,sizeof(char)*ss_end);

  for(i=0;i<room_count();i++)
    room[i].name=static_str+room_name[i];
  for(i=0;i<noun_count();i++) {
    noun[i].shortdesc=static_str+noun_sdesc[i];
    noun[i].position=static_str+noun_pos[i];
  }
  for(i=0;i<creat_count();i++)
    creature[i].shortdesc=static_str+creat_sdesc[i];

  if (aver>=AGTME10) {
    pictlist=rmalloc(sizeof(filename)*maxpict);
    pixlist=rmalloc(sizeof(filename)*maxpix);
    songlist=rmalloc(sizeof(filename)*maxsong);      
    fontlist=rmalloc(sizeof(filename)*maxfont);
    
    for(i=0;i<maxpict;i++) 
      pictlist[i]=static_str+t_pictlist[i];
    for(i=0;i<maxpix;i++) 
      pixlist[i]=static_str+t_pixlist[i];
    for(i=0;i<maxsong;i++) 
      songlist[i]=static_str+t_songlist[i];
    for(i=0;i<maxfont;i++) 
      fontlist[i]=static_str+t_fontlist[i];
  }

  rfree(room_name);rfree(noun_sdesc);rfree(noun_pos);rfree(creat_sdesc);
  rfree(t_pictlist);rfree(t_pixlist);rfree(t_songlist);rfree(t_fontlist);
}

/* Shrink the questions and answers to the ones the commands use
   (top_quest is computed by fixcmd) */
static void trim_questions(void)
{
  if (RAW_CMD_OUT || top_quest>=MaxQuestion) return;
  MaxQuestion=top_quest;
  if (top_quest==0) 
    {rfree(question);rfree(answer);rfree(quest_ptr);rfree(ans_ptr);}
  else {
    if (question!=NULL) 
      question=rrealloc(question,top_quest*sizeof(tline));
    if (answer!=NULL)
      answer=rrealloc(answer,top_quest*sizeof(tline));
    if (quest_ptr!=NULL)
      quest_ptr=rrealloc(quest_ptr,top_quest*sizeof(descr_ptr));
    if (ans_ptr!=NULL)
      ans_ptr=rrealloc(ans_ptr,top_quest*sizeof(descr_ptr));
  }
}

/* Set the flag number for nouns mentioned in the flag_noun list */
static void assign_flag_nouns(void)
{
  int i, j;
  int flagnum=1;

  for(i=0;i<MAX_FLAG_NOUN;i++) {
    if(flag_noun[i]!=0) {
      for(j=0;j<noun_count();j++) {
        if(noun[j].name==flag_noun[i])
          noun[j].flagnum=flagnum;
      }
      flagnum++;
    }
  }
}

static void finish_read(rbool cleanup)
/* cleanup=0 means it will leave cmd_ptr, 1=it cleans up cmd_ptr */
/*  The only reason to set cleanup==0 is if we are writing a diagnostic
    program of some sort */
{
  apply_version_quirks();
  compute_max_score();
  if (cleanup) rfree(cmd_ptr); 
  resolve_static_strings();
  trim_questions();
  assign_flag_nouns();
  cmds_syns_canon();
}

void free_all_agtread(void)
{
  int i;

  if (!agx_file)
    for(i=0;i<last_cmd;i++)
      rfree(command[i].data);
  rfree(cmd_ptr);
  rfree(pictlist);rfree(pixlist);rfree(songlist);rfree(fontlist);
  free_da1_stuff();
  /* userstr, globalnoun, quest_ptr, ans_ptr, question, answer, msg_ptr,
     room_ptr, help_ptr, special_ptr, noun_ptr, push_ptr, pull_ptr,
     text_ptr, turn_ptr, play_ptr, creat_ptr, ask_ptr, talk_ptr,
     room_inside, noun_inside, creat_inside 
     pictlist, pixlist, songlist, fontlist,
     room, noun, creature, command, 
     dictionary data structures */
}

/* Which layout the description file (D$$) is in.

   An Atari ST description file is a whole number of 82-byte lines, the
   first being the same 46-character banner as on DOS.  DOS files are
   81-byte lines; for one that is a multiple of both, the ST layout would
   put the second line's length byte at 82, and DOS at 81.

   An Amiga description file is a whole number of 80-byte lines, the
   first being the banner " >> Temporary data file ..." in plain text
   with no length byte before it (DOS starts with the length, 46).

   ST is tested first. */
static enum agt_layout detect_layout(fc_type fc)
{
  genfile fd;
  char *errstr;
  long size;
  uchar b[83];
  rbool have_start=0;
  enum agt_layout found=LAYOUT_DOS;

  fd=readopen(fc,fDSS,&errstr);
  if (errstr!=NULL) { rfree(errstr); return LAYOUT_DOS; }
  size=binsize(fd);
  if (size>=160) {
    have_start=binread(fd,b,83,1,&errstr);
    if (!have_start) rfree(errstr);
  }
  if (size>=164 && size%82==0
      && (size%81!=0 || (have_start && b[81]>80 && b[82]<=80)))
    found=LAYOUT_ST;
  else if (size>=160 && size%80==0 && have_start
	   && memcmp(b," >> ",4)==0 && b[79]==0)
    found=LAYOUT_AMIGA;
  readclose(fd);
  return found;
}

rbool readagt(fc_type fc, rbool diag)
/* If diag==1, then extra diagnostic information is preserved */
{
  agx_file=0;
  build_fixchar();
  init_dict(); 
  layout=detect_layout(fc);
  if (!read_da1(fc,diag)) return 0; /* Couldn't open DA1 file */
  read_da2(fc);
  read_da3(fc); 
  read_da4(fc); 
  read_da5(fc);
  if (have_meta) {
    if (aver>=AGT15F) read_da6(fc);  /* The code file */
    translate_commands();
  }
  read_voc(fc);
  read_opt(fc);
  finish_read(!diag);
  return 1;
}

