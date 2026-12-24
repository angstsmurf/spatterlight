/*  agxfile.c-- the AGX file format, and functions to read */
/*              AGX files; agxwrite.c writes them          */
/*                                                        */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                                */
/* This is part of the source for both AGiliTy: the (Mostly) Universal */
/*       AGT Interpreter and for the Magx adventure game compiler.    */



/* NOTES ON CHANGING THE AGX FILE FORMAT 

     First of all, don't.  

     One of the benefits of adventure creation systems like this is
   that the same game files can be played on a variety of different
   platforms without any extra effort on the part of the game
   author.  If you change the file format, this is no longer true:  games
   created under the new format won't run on the old interpreters. 

     Even if you distribute a new interpreter with your game, there are two 
   problems:

     i) People on other platforms won't be able to play your game unless
    and until your modified interpreter is ported to their machine. Since
    I-F players as a group tend to use a wider range of different computers
    and operating systems than the population at large, this is bad.

     ii) Even for machines that you port your modified interpreter to,
    people will now need to maintain two interpreters: the original one
     (for most of the games) and your modified one (for your new game).
    This is not only a nuisance but it wastes disk space.


    If you *do* decide to change the file format anyhow, please adhere to 
  the following guidelines, to minimize confusion.
   
GUIDLINES FOR NEW FILE FORMAT VERSIONS

  File format version are labled by a series of four bytes near the
beginning of the file. (They are actually the fifth, sixth, seventh,
and eight bytes-- the first four bytes are the file format signature
that indicate the file is an AGX file and not, say, a PCX file)

  In order, they are the version owner id and number, and the
extension owner id and number.  In "vanilla" AGX, both owner id's are
'R', the version number is 2, and the extension number is 1 (the
extension associated with AGiliTy 1.0).  (There are AGX files with
version numbers 0 and 1 created by earlier releases of agt2agx.  In
fact, for downward compatibility, agt2agx will sometimes create a file
of version 1 and extnum 7 if later features aren't being used.)

  I will discuss the difference between "versions" and "extensions"
further below, but briefly: extensions are minor changes whereas versions
represent vast reoganizations of the file format.  The routines below
will still try to read in a file with an unrecognized extension, but
they will give up on an unrecognized version.

  If you create a new extension, then you should first change the
extension owner id to something else; the owner id is intended to
indicate who is responsible for defining this extension; 'R' indicates
Robert Masenten (the author of this file) and so shouldn't be used by anyone
else. The id isn't required to be a printable character.

  You can then define the extension number however you want. The
extension number is intended to differentiate between different
extensions defined by the same source (e.g. two extensions both
defined by me would have the same owner id but different extension
numbers). The extensions that I define are numbered sequentially
starting at 0, but you don't have to follow this convention if you 
don't want to. 

  Finally, send me an e-mail note telling me what you've done so I can
keep track of the different extensions and prevent conflicts between
owner-ids. 

  Creating a new version works the same way: change the version owner-id to
something no one is using and set the version number however you want.
If you're defining a new version, you can do whatever you want with
the two extension bytes.


EXTENSIONS AND VERSIONS

  For purposes of the file format, an 'extension' is a change to the
format that follows certain restrictions given below; a 'version' is one that
violates one or more of these restrictions. 

  If at all possible you should try to fit your changes to the format
within the limitations of an 'extension': it is more likely that other
programs will work with your new file format and it is also more
likely that your modified interpreter will still be able to understand
the original file format.

  An extension shouldn't change any of the existing data fields; nor
should it insert new data fields into the middle of records.  An
extension *may* add new fields onto the end of one or more of the
records and it can define new blocks.

  Examples of things that would be extensions (create a new extension
id and number, but keep the version the same):

--Adding a new field onto the end of the creature record, containing
	the code for a sound file that should be played whenever
	the creature is in the room.

--Adding a new block to the file containing debugging information for
	the new AGT compiler you've just written, numbered 35.


  Things that would *not* be extensions (create a new version id and
number; do what you want with the extension id and number) 

  --Going to 32-bit object numbers for everything. (There *are*
sneaky ways you could make this an extension; but not if you just do this
by converting all the int16 fields in the file to int32)

  --Changing metacommands to accept an arbitrary string of tokens
instead of just  ACTOR,VERB NOUN PREP OBJECT. 



A FEW NOTES ON BACKWARD COMPATIBILITY

  (These notes only apply if you are creating an extension; if you are
creating a new version, then anything goes)

  If you add a new field onto an existing record (like the creature
soundtrack example above) and read in an old-format file, then the new
data fields will be automatically initialized to zero so long as none
of them are individually longer than 81 bytes (if any *are* longer than
81 bytes then the file routines may break). (There is nothing magic
about 81 bytes; it just happens to be the length of the largest data
structure that shows up in 'vanilla' AGX files).

  If you add a new block, then you should check the extension number
of the file and if the block doesn't exists be prepared to either
initialize the data to something sensible or to exit cleanly with an
error message.

 */

/* AGX File format versions and corresponding versions of AGiliTy
   and Magx: (versions given as 'Version-Extension') 

 AGX  AGiliTy    Magx
 0-0    0.5
 0-1    0.7       0.1
 1-0    0.7.2     0.2
 1-1    0.8       
 1-2    0.8.1     0.3
 1-3    0.8.3     0.4
 1-4    0.8.5     
 1-5    0.8.6     0.5
 1-6    0.8.7     0.5.2
 1-7    0.8.8     0.6
 2-0    0.8.9     0.6.1
 2-1    1.0       0.6.3
 2-2    1.1       0.6.4
 */

/* Changes is AGX File format versions:
  0-0: Original format.
  0-1: Add 
    PURE_TIME, PURE_OBJ_DESC, exitmsg_base
    noun.related_name
    command.noun_adj, command.obj_adj 
  1-0: Change index file format, fixing a bug
  1-1: Add
      Multi-word verb block(28)
      Preposition block(29)
      (room|noun|creature).oclass
  1-2: Add (room|noun|creature).unused
  1-3: Add PURE_GRAMMAR
  1-4: Add (noun|creature).isglobal and (noun|creature).flagnum
       Add TWO_CYCLE
  1-5: Add min_ver
       Add PURE_AFTER
  1-6: Add (noun|creature).seen
  1-7: Add objflag and objprop blocks (with corrosponding
         support data in the gameinfo block).
  2-0: No change in file format; version upped to protect against
        a bug in early versions of the AGX file code.
  2-1: Added (noun|creature).proper	
  2-2: Added noun_obj and obj_obj to cmd header
       Added objflag.ystr, objflag.nstr, objprop.str_cnt, objprop.str_list
       Added propstr block.
       Added fallback_ext to file header.
*/
   
#include "agxfile.h"
#include <assert.h>
#include <ctype.h>
#include <stddef.h>

/* AGX File format:
  (This tends to lag a little behind the code below;
  you should double check against the actual file_info definitions
  below) 
All integer values stored little-endian.
desc_ptrs: int32 ofs, int32 leng (both in lines)
dictionary word: int16
slist ptr: int16
tline: char[81]
filename: char[10]
rbool values are packed into bytes, 1 bit per value, from lsb to msb.
cfgopt: 0=false, 1=true, 2=leave alone

Mandatory blocks are marked with astericks. 

*File header: 16  bytes
   uint 32 File ID [AGT_FILE_SIG, 4 bytes]
   byte Version owner: 'R'
   byte Version 0
   byte Extension owner 'R'
   byte Extension 0
   char[2]: '\n\r'  -- to catch download errors
   byte Extension fallback. For non-'R' extensions, this gives the
           'R' extension to fall back to.
   char[5] Reserved for future use (should be 0 right now)
*0-File index: 
   For each block (including itself): [16 bytes]
        uint32 starting offset
        uint32 block size
	uint32 number of records
	uint32 size of a record  (recsize*numrec == blocksize)	
11-Description strings (block of tline)
12-Command text (block of int16)
*1-Game header 
   uint16 AGT_version_code;  +1 for "big/soggy" games
   uint32 game_sig  (game signature, used to check save files and debug info)
   rbool debug_mode, freeze_mode, milltime_mode, bold_mode, 
         have_meta, mars_fix, intro_first, TWO_CYCLE;
   uchar score_mode, statusmode;
   uint16 max_lives
   uint32 max_score;
   uint16 start_time, delta_time;
   descr_ptr intro_ptr, title_ptr, ins_ptr;
   int16 start_room, treas_room, resurrect_room
   int16 first_room, first_noun, first_creat
   int16 maxflag, maxcounter, maxvar
   int16 BASE_VERB
   cfgopt PURE_ANSWER, PURE_TIME, PURE_ROOMTITLE;
   cfgopt PURE_AND, PURE_METAVERB;
   cfgopt PURE_SYN, PURE_NOUN, PURE_ADJ;
   cfgopt PURE_DUMMY, PURE_SUBNAME, PURE_PROSUB;
   cfgopt PURE_HOSTILE, PURE_GETHOSTILE;
   cfgopt PURE_DISAMBIG, PURE_ALL;
   cfgopt irun_mode, verboseflag;
   cfgopt PURE_GRAMMAR  (Extension R1-R3)
   rbool TWO_CYCLE (R1-R4)
   PURE_AFTER (R1-R5)
   int16 min_ver
   uchar font_status;
   int16 num_flags[OBJ_KINDS]
   int16 num_props[OBJ_KINDS]
2-Room data (room_rec format, pointers->int ref into static string)
   include help, desc, special ptrs
3-Noun data (noun_rec format)
   include noun, text, turn, push, pull, play ptrs
4-Creature data (creat_rec format)
   include creature, talk, ask ptrs
5-Command headers (cmd_rec format), pointers into command text
     must be in increasing order.
6-Standard error message ptrs (array of descptr
7-Message ptrs   (array of descptr)
8-Question pointers (array of descptr)
9-Answer pointers (array of descptr)
10-User strings  (array of tline)
*13-Static string block (block of chars)
14-Subroutine dictionary ids (array of word:int16)
*15-Synlist (for verbs) (array of slist:int16)
16-Pix names (array of word:int16 -- pointers into dictionary)
17-Global nouns (array of word:int16 -- ptrs into dictionary)
18-Flag nouns (array of word:int16)
*19-Syntbl (block of word:int16)
*20-Dictionary text (block of char)
*21-Dictionary 'index' (array of uint32)
22-OPT block (14 bytes)
23-Picture filename ptrs
24-Pix filename ptrs
25-Font filename ptrs
26-Sound filename ptrs
27-VOC block, an array of verbinfo_rec 
28-Multi-word verbs  (Extension R1-R1)
29-Prep table (Extension R1-R1)
30- ObjFlag Data (Extension R1-R7)
31- ObjProp Data (Extension R1-R7)
32- ObjFlag Lookup (Extension R1-R7)
33- ObjProp Lookup (Extension R1-R7)
34- ObjProp string pointers (array of FT_STR) (Extension R2-R2)
35- Variable itemization array  (Extension R2-R2)
36- Flag itemization array (Extension R2-R2)

*/

/* AGT version codes, indexed by aver; +1 for LARGE/SOGGY.  A file may
   also hold 01900 (v1.19, read as v1.20) or 08350 (read as v1.83). */
static const int agx_version[]={
  0,     /* unknown */
  0,     /* v1.0 */
  1800,  /* v1.18 */
  2000,  /* v1.20           ("Early Classic") */
  3200,  /* v1.32/COS */
  3500,  /* v1.35           ("Classic") */
  8200,  /* v1.82 */
  8300,  /* v1.83 */
  5000,  /* v1.5/H */
  5050,  /* v1.5/F (MDT) */
  5070,  /* v1.6   (PORK) */
  10000, /* ME/1.0 */
  10050, /* ME/1.0 (HURRY) */
  15000, /* ME/1.5 */
  15500, /* ME/1.55 */
  16000, /* ME/1.6 */
  20000  /* Magx/0.0 */
};
#define NUM_VERSIONS ((int)(sizeof(agx_version)/sizeof(agx_version[0])))
_Static_assert(sizeof(agx_version)/sizeof(agx_version[0])==AGX00+1,
	       "agx_version needs an entry for each aver");

int agx_version_code(int agtver, int size)
{
  int code=agx_version[agtver];
  if (size==2 || size==4) code+=1;
  return code;
}

int agx_decode_version(int vercode, int *size)
{
  int i, code;

  if (vercode&1) /* Large/Soggy */
    *size=(vercode==agx_version[AGTCOS]+1) ? 4 : 2;
  else
    *size=(vercode<agx_version[AGTME10]) ? 1 : 3;

  code=vercode&(~1);
  if (code==1900) return AGT12;
  if (code==8350) return AGT183;
  for(i=AGT10;i<NUM_VERSIONS;i++)
    if (agx_version[i]==code) return i;
  agtwarn("Unrecognized AGT version",0);
  return 0;
}


/* ------------------------------------------------------------- */
/*        AGX Block Descriptions                                 */
/* ------------------------------------------------------------- */


integer old_base_verb;

/* AGX file info blocks */

#define g(ft,dt,var) {ft,dt,&var,0}
#define r(ft,dt,str,f) {ft,dt,NULL,offsetof(str,f)}
#define dptype {FT_DESCPTR,DT_DESCPTR,NULL,0}
#define xx DT_DEFAULT
#define u32 FT_UINT32
#define bb  FT_BOOL
#define i16 FT_INT16

static file_info fi_gameinfo[]={
  /* 0  */
  g(FT_VERSION,xx,aver), /* FT_VERSION converter also sets ver */
  g(u32,DT_LONG,game_sig),
  /* 6 */
  g(bb,xx,debug_mode), g(bb,xx,freeze_mode), g(bb,xx,milltime_mode),
  g(bb,xx,bold_mode), g(bb,xx,have_meta), g(bb,xx,mars_fix),
  g(bb,xx,intro_first),g(bb,xx,box_title),
  /* 7 */
  g(FT_BYTE,xx,score_mode), g(FT_BYTE,xx,statusmode),
  g(i16,xx,max_lives), g(u32,DT_LONG,max_score),
  /* 15 */
  g(i16,xx,start_time),g(i16,xx,delta_time),
  /* 19 */
  g(FT_DESCPTR,xx,intro_ptr), g(FT_DESCPTR,xx,title_ptr),
  g(FT_DESCPTR,xx,ins_ptr),
  /* 43 */
  g(i16,xx,treas_room),
  g(i16,xx,start_room),g(i16,xx,resurrect_room),
  g(i16,xx,first_room),  g(i16,xx,first_noun),
  g(i16,xx,first_creat), g(i16,xx,maxflag),
  g(i16,xx,maxcounter), g(i16,xx,maxvar),
  g(i16,xx,old_base_verb),
  /* 63 */
  g(FT_CFG,xx,PURE_ANSWER), g(FT_CFG,xx,PURE_ROOMTITLE),
  g(FT_CFG,xx,PURE_AND), g(FT_CFG,xx,PURE_METAVERB),
  g(FT_CFG,xx,PURE_SYN), g(FT_CFG,xx,PURE_NOUN), g(FT_CFG,xx,PURE_ADJ),
  g(FT_CFG,xx,PURE_DUMMY), g(FT_CFG,xx,PURE_SUBNAME), 
  g(FT_CFG,xx,PURE_PROSUB), g(FT_CFG,xx,PURE_HOSTILE), 
  g(FT_CFG,xx,PURE_GETHOSTILE), g(FT_CFG,xx,PURE_DISAMBIG), 
  g(FT_CFG,xx,PURE_ALL),
  g(FT_CFG,xx,irun_mode),g(FT_CFG,xx,verboseflag),
  g(FT_CFG,xx,PURE_TIME),      /* Ext R0-1 */
  g(FT_CFG,xx,PURE_OBJ_DESC), /* Ext R0-1 */
  /* 81 */
  g(i16,xx,exitmsg_base),           /* Ext R0-1 */
  /* 83 */
  g(FT_CFG,xx,PURE_GRAMMAR),     /* Ext R1-3 */
  g(bb,xx,TWO_CYCLE),            /* Ext R1-4 */
  g(bb,xx,PURE_AFTER),           /* Ext R1-5 */
  g(i16,xx,min_ver),             /* Ext R1-5 */
  g(FT_BYTE,xx,font_status),     /* Ext R1-5 */  
  g(i16,xx,num_flags[OBJ_KIND_ROOM]),g(i16,xx,num_flags[OBJ_KIND_NOUN]),
  g(i16,xx,num_flags[OBJ_KIND_CREATURE]),/* Ext R1-7 */
  g(i16,xx,num_props[OBJ_KIND_ROOM]),g(i16,xx,num_props[OBJ_KIND_NOUN]),
  g(i16,xx,num_props[OBJ_KIND_CREATURE]),/* Ext R1-7 */
  endrec
};

static file_info fi_room[]={
  dptype, /* help */
  dptype, /* desc */
  dptype, /* special */
  r(FT_STR,xx,room_rec,name),
  r(FT_INT32,xx,room_rec,flag_noun_bits),
  r(FT_INT32,xx,room_rec,PIX_bits),
  r(FT_SLIST,xx,room_rec,replacing_word),
  r(FT_WORD,xx,room_rec,replace_word),
  r(FT_WORD,xx,room_rec,autoverb),
  r(FT_PATHARRAY,xx,room_rec,path),
  r(FT_INT16,xx,room_rec,key),
  r(FT_INT16,xx,room_rec,points),
  r(FT_INT16,xx,room_rec,light),
  r(FT_INT16,xx,room_rec,pict),
  r(FT_INT16,xx,room_rec,initdesc),
  r(bb,xx,room_rec,seen), r(bb,xx,room_rec,locked_door),
  r(bb,xx,room_rec,end),r(bb,xx,room_rec,win),r(bb,xx,room_rec,killplayer),
  r(bb,xx,room_rec,unused),       /* Ext R1-2: Can add here since rbool */
  r(FT_INT16,xx,room_rec,oclass),  /* Ext R1-1 */
  endrec
};

static file_info fi_noun[]={
  dptype, /* Noun */
  dptype, /* Text */
  dptype, dptype, dptype, dptype, /* Turn, push, pull, play */
  r(FT_STR,xx,noun_rec,shortdesc),
  r(FT_STR,xx,noun_rec,position),
  r(FT_SLIST,xx,noun_rec,syns),
  r(FT_WORD,xx,noun_rec,name),  r(FT_WORD,xx,noun_rec,adj),
  /* r(FT_WORD,xx,noun_rec,pos_prep),  r(FT_WORD,xx,noun_rec,pos_name),*/
  r(FT_INT16,xx,noun_rec,nearby_noun),
  r(FT_INT16,xx,noun_rec,num_shots), r(FT_INT16,xx,noun_rec,points),
  r(FT_INT16,xx,noun_rec,weight), r(FT_INT16,xx,noun_rec,size),
  r(FT_INT16,xx,noun_rec,key),
  r(FT_INT16,xx,noun_rec,initdesc), r(FT_INT16,xx,noun_rec,pict),
  r(FT_INT16,xx,noun_rec,location),
  r(bb,xx,noun_rec,plural),
  r(bb,xx,noun_rec,something_pos_near_noun),
  r(bb,xx,noun_rec,has_syns),
  r(bb,xx,noun_rec,pushable),  r(bb,xx,noun_rec,pullable),  
  r(bb,xx,noun_rec,turnable),  r(bb,xx,noun_rec,playable),
  r(bb,xx,noun_rec,readable),  r(bb,xx,noun_rec,on),
  r(bb,xx,noun_rec,closable),  r(bb,xx,noun_rec,open),
  r(bb,xx,noun_rec,lockable),  r(bb,xx,noun_rec,locked),
  r(bb,xx,noun_rec,edible),  r(bb,xx,noun_rec,wearable),
  r(bb,xx,noun_rec,drinkable),  r(bb,xx,noun_rec,poisonous),
  r(bb,xx,noun_rec,movable),  r(bb,xx,noun_rec,light),
  r(bb,xx,noun_rec,shootable),  r(bb,xx,noun_rec,win),
  r(bb,xx,noun_rec,unused),     /* Ext R1-2: Can add here since packed rbool*/
  r(bb,xx,noun_rec,isglobal),   /* Ext R1-4: ditto (&room for 1 more). */  
  r(FT_WORD,xx,noun_rec,related_name),  /* Ext R0-1 */
  r(FT_INT16,xx,noun_rec,oclass),  /* Ext R1-1 */
  r(FT_INT16,xx,noun_rec,flagnum), /* Ext R1-4 */
  r(bb,xx,noun_rec,seen),          /* Ext R1-6 */
  r(bb,xx,noun_rec,proper),        /* Ext R2-1 */
  endrec
};

static file_info fi_creat[]={
  dptype,  /* Creature */
  dptype, dptype,  /* Talk, ask */
  r(FT_STR,xx,creat_rec,shortdesc),
  r(FT_SLIST,xx,creat_rec,syns),
  r(FT_WORD,xx,creat_rec,name),r(FT_WORD,xx,creat_rec,adj),
  r(FT_INT16,xx,creat_rec,location),
  r(FT_INT16,xx,creat_rec,weapon), r(FT_INT16,xx,creat_rec,points),
  r(FT_INT16,xx,creat_rec,counter), r(FT_INT16,xx,creat_rec,threshold), 
  r(FT_INT16,xx,creat_rec,timethresh), r(FT_INT16,xx,creat_rec,timecounter),
  r(FT_INT16,xx,creat_rec,pict), r(FT_INT16,xx,creat_rec,initdesc),
  r(bb,xx,creat_rec,has_syns), r(bb,xx,creat_rec,groupmemb),
  r(bb,xx,creat_rec,hostile), 
  r(bb,xx,creat_rec,unused),       /* Ext R1-2: Can add since packed rbool */
  r(bb,xx,creat_rec,isglobal),     /* Ext R1-4: ditto (& space for 3 more) */
  r(FT_BYTE,xx,creat_rec,gender),
  r(FT_INT16,xx,creat_rec,oclass),  /* Ext R1-1 */
  r(FT_INT16,xx,creat_rec,flagnum), /* Ext R1-4 */
  r(bb,xx,creat_rec,seen),          /* Ext R1-6 */
  r(bb,xx,creat_rec,proper),        /* Ext R2-1 */
  endrec
};

static file_info fi_cmdhead[]={
  {FT_CMDPTR,DT_CMDPTR,NULL,0},  
  r(FT_INT16,xx,cmd_rec,actor),
  r(FT_WORD,xx,cmd_rec,verbcmd), r(FT_WORD,xx,cmd_rec,nouncmd),  
  r(FT_WORD,xx,cmd_rec,objcmd), r(FT_WORD,xx,cmd_rec,prep),
  r(FT_INT16,xx,cmd_rec,cmdsize),
  r(FT_WORD,xx,cmd_rec,noun_adj), r(FT_WORD,xx,cmd_rec,obj_adj), /* Ext R0-1*/
  r(FT_INT16,xx,cmd_rec,noun_obj),  /* Ext R2-2 */
  r(FT_INT16,xx,cmd_rec,obj_obj),   /* Ext R2-2 */
  endrec
};

static file_info fi_verbentry[]={
  r(FT_WORD,xx,verbentry_rec,verb),
  r(FT_WORD,xx,verbentry_rec,prep),
  r(FT_INT16,xx,verbentry_rec,objnum),
  endrec
};


static file_info fi_descptr[]={
  r(FT_INT32,xx,descr_ptr,start),
  r(FT_INT32,xx,descr_ptr,size),
  endrec
};

static file_info fi_tline[]={
  {FT_TLINE,xx,NULL,0},
  endrec
};

static file_info fi_attrrec[]={  /* Ext R1-R7 */
  r(FT_INT32,xx,attrdef_rec,start[OBJ_KIND_ROOM]),
  r(FT_INT32,xx,attrdef_rec,start[OBJ_KIND_NOUN]),
  r(FT_INT32,xx,attrdef_rec,start[OBJ_KIND_CREATURE]),
  r(FT_BYTE,xx,attrdef_rec,bit[OBJ_KIND_ROOM]),
  r(FT_BYTE,xx,attrdef_rec,bit[OBJ_KIND_NOUN]),
  r(FT_BYTE,xx,attrdef_rec,bit[OBJ_KIND_CREATURE]),
  r(FT_STR,xx,attrdef_rec,ystr),  /* Ext R2-R2 */
  r(FT_STR,xx,attrdef_rec,nstr),  /* Ext R2-R2 */
  endrec
};

static file_info fi_proprec[]={     /* Ext R1-R7 */
  r(FT_INT32,xx,propdef_rec,start[OBJ_KIND_ROOM]),
  r(FT_INT32,xx,propdef_rec,start[OBJ_KIND_NOUN]),
  r(FT_INT32,xx,propdef_rec,start[OBJ_KIND_CREATURE]),
  r(FT_INT32,xx,propdef_rec,str_cnt),  /* Ext R2-R2 */
  r(FT_INT32,xx,propdef_rec,str_list), /* Ext R2-R2 */
  endrec
};

static file_info fi_varrec[]={          /* Ext R2-R2 */  
  r(FT_INT32,xx,vardef_rec,str_cnt),  
  r(FT_INT32,xx,vardef_rec,str_list), 
  endrec
};

static file_info fi_flagrec[]={  /* Ext R2-R2 */
  r(FT_STR,xx,flagdef_rec,ystr),
  r(FT_STR,xx,flagdef_rec,nstr),
  endrec
};

#undef g
#undef r
#undef xx
#undef u32
#undef bb
#undef i16
#undef dptype

/* ------------------------------------------------------------- */

/* This is done for the sake of downward compatibility.
   It *does* mean that the first string in static_str cannot
   be an attribute's yes/no string. */

/* "0" pointers in this case will actually be equal to static_str
   (since that is the base point for all pointers to static strings.) */

static const char base_yesstr[]="yes";
static const char base_nostr[]="no";

static void conv_fstr(const char **s, rbool yes, rbool to_intern) 
{
  if (to_intern) {  /* Convert to internal form */
    assert(*s!=NULL);
    if (*s==static_str) *s= yes ? base_yesstr : base_nostr;
  } else { /* convert to external form */
    if (*s==NULL || *s== base_yesstr || *s==base_nostr)
      *s=static_str;
  }
}

void fix_objflag_str(rbool to_intern)
{
  int i;
  for(i=0;i<oflag_cnt;i++) {
      conv_fstr(&attrtable[i].ystr,1,to_intern);
      conv_fstr(&attrtable[i].nstr,0,to_intern);
  }
  if (flagtable)
    for(i=0;i<=maxflag;i++) {
      conv_fstr(&flagtable[i].ystr,1,to_intern);
      conv_fstr(&flagtable[i].nstr,0,to_intern);
    }
}

static descr_ptr **const room_descs[]={&help_ptr,&room_ptr,&special_ptr};
static descr_ptr **const noun_descs[]={&noun_ptr,&text_ptr,&turn_ptr,
				       &push_ptr,&pull_ptr,&play_ptr};
static descr_ptr **const creat_descs[]={&creat_ptr,&talk_ptr,&ask_ptr};

/* cnt: the number of descriptor fields fi begins with
   numrec: the number of records to allocate them for, or -1 */
static void set_descs(file_info *fi, descr_ptr **const *descs, int cnt,
		      long numrec)
{
  int i;

  for(i=0;i<cnt;i++) {
    if (numrec>=0) *descs[i]=rmalloc(sizeof(descr_ptr)*numrec);
    fi[i].ptr=*descs[i];
  }
}

void agx_set_descptrs(rbool alloc)
{
  set_descs(fi_room,room_descs,3,alloc ? room_count() : -1);
  set_descs(fi_noun,noun_descs,6,alloc ? noun_count() : -1);
  set_descs(fi_creat,creat_descs,3,alloc ? creat_count() : -1);
  if (alloc) cmd_ptr=rmalloc(sizeof(long)*last_cmd);
  fi_cmdhead[0].ptr=cmd_ptr;
}


static file_info fi_index[]={
  {FT_UINT32, DT_DEFAULT, NULL, offsetof(index_rec,file_offset)},
  {FT_UINT32, DT_DEFAULT, NULL, offsetof(index_rec,blocksize)},
  {FT_UINT32, DT_DEFAULT, NULL, offsetof(index_rec,numrec)},
  {FT_UINT32, DT_DEFAULT, NULL, offsetof(index_rec,recsize)},
  endrec
};

file_info fi_header[]={
  {FT_UINT32, DT_LONG, NULL, offsetof(file_head_rec,fileid)}, /* File ID */
  {FT_BYTE, DT_DEFAULT, NULL, offsetof(file_head_rec,ver_own)},  /* Owner */
  {FT_BYTE, DT_DEFAULT, NULL, offsetof(file_head_rec,version)},  /* Version */
  {FT_BYTE, DT_DEFAULT, NULL, offsetof(file_head_rec,ext_own)},  /*Ext owner*/
  {FT_BYTE, DT_DEFAULT, NULL, offsetof(file_head_rec,extnum)},  /* Ext vers */
  {FT_BYTE, DT_DEFAULT, NULL, offsetof(file_head_rec,eol_chk1)},
  {FT_BYTE, DT_DEFAULT, NULL, offsetof(file_head_rec,eol_chk2)},
  {FT_BYTE, DT_DEFAULT, NULL, offsetof(file_head_rec,fallback_ext)},
  {FT_BYTE, DT_DEFAULT, NULL, offsetof(file_head_rec,res2)},
  {FT_UINT32, DT_DEFAULT, NULL, offsetof(file_head_rec,res1)},
  endrec
};

#define RECORDS(name,fi,var) {name,fi,FT_END,sizeof(*var),&var,NULL,0}
#define VALUES(name,ft,var)  {name,NULL,ft,sizeof(*var),&var,NULL,0}
#define FIXED(name,ft,var,n) {name,NULL,ft,sizeof(*var),NULL,var,n}
#define APART(name,fi,ft)    {name,fi,ft,0,NULL,NULL,0}

const agx_block_info agx_blocks[AGX_NUMBLOCK]={
  [AGX_BLK_INDEX]=     APART("Index",fi_index,FT_END),
  [AGX_BLK_GAMEINFO]=  APART("Game Info",fi_gameinfo,FT_END),
  [AGX_BLK_ROOM]=      RECORDS("Room(DA2)",fi_room,room),
  [AGX_BLK_NOUN]=      RECORDS("Noun(DA3)",fi_noun,noun),
  [AGX_BLK_CREATURE]=  RECORDS("Creature(DA4)",fi_creat,creature),
  [AGX_BLK_CMDHEAD]=   RECORDS("Command Header(DA5)",fi_cmdhead,command),
  [AGX_BLK_ERRMSG]=    RECORDS("Error Message(STD)",fi_descptr,err_ptr),
  [AGX_BLK_MESSAGE]=   RECORDS("Message",fi_descptr,msg_ptr),
  [AGX_BLK_QUESTION]=  RECORDS("Question",fi_descptr,quest_ptr),
  [AGX_BLK_ANSWER]=    RECORDS("Answer",fi_descptr,ans_ptr),
  [AGX_BLK_USERSTR]=   RECORDS("User String",fi_tline,userstr),
  [AGX_BLK_DESCR]=     APART("Description Text(D$$)",NULL,FT_CHAR),
  [AGX_BLK_CMDTOKENS]= APART("Command Tokens(DA6)",NULL,FT_INT16),
  [AGX_BLK_STATICSTR]= VALUES("Static String",FT_CHAR,static_str),
  [AGX_BLK_SUBNAME]=   VALUES("Subroutine ID",FT_WORD,sub_name),
  [AGX_BLK_VERBSYN]=   VALUES("Verb Synonym",FT_SLIST,synlist),
  [AGX_BLK_ROOMPIX]=   FIXED("RoomPIX",FT_WORD,pix_name,MAX_PIX),
  [AGX_BLK_GLOBALNOUN]=VALUES("Global Noun",FT_WORD,globalnoun),
  [AGX_BLK_FLAGNOUN]=  FIXED("Flag Noun",FT_WORD,flag_noun,MAX_FLAG_NOUN),
  [AGX_BLK_SYNTBL]=    VALUES("Word Lists(Syntbl)",FT_WORD,syntbl),
  [AGX_BLK_DICTTEXT]=  VALUES("Dictionary Text",FT_CHAR,dictstr),
  [AGX_BLK_DICTINDEX]= VALUES("Dictionary Index",FT_DICTPTR,dict),
  [AGX_BLK_OPT]=       FIXED("OPT",FT_BYTE,opt_data,OPT_SIZE),
  [AGX_BLK_PICTFILE]=  VALUES("Picture Filename",FT_STR,pictlist),
  [AGX_BLK_PIXFILE]=   VALUES("RoomPIX Filename",FT_STR,pixlist),
  [AGX_BLK_FONTFILE]=  VALUES("Font Filename",FT_STR,fontlist),
  [AGX_BLK_SONGFILE]=  VALUES("Sound Filename",FT_STR,songlist),
  [AGX_BLK_MENU]=      RECORDS("Menu(VOC)",fi_verbentry,verbinfo),
  [AGX_BLK_COMBVERB]=  VALUES("Multi-word Verb",FT_SLIST,comblist),
  [AGX_BLK_PREP]=      VALUES("Preposition",FT_SLIST,userprep),
  [AGX_BLK_OBJFLAG]=   VALUES("ObjFlag",FT_BYTE,objflag),
  [AGX_BLK_OBJPROP]=   VALUES("ObjProp",FT_INT32,objprop),
  [AGX_BLK_ATTRTABLE]= RECORDS("Attrtable",fi_attrrec,attrtable),
  [AGX_BLK_PROPTABLE]= RECORDS("PropTable",fi_proprec,proptable),
  [AGX_BLK_PROPSTR]=   VALUES("PropStr",FT_STR,propstr),
  [AGX_BLK_VARTABLE]=  RECORDS("Itemized Variables",fi_varrec,vartable),
  [AGX_BLK_FLAGTABLE]= RECORDS("Itemized Flags",fi_flagrec,flagtable)
};

#undef RECORDS
#undef VALUES
#undef FIXED
#undef APART

long agx_block_recsize(int blk)
{
  if (agx_blocks[blk].fi!=NULL) return compute_recsize(agx_blocks[blk].fi);
  return ft_leng[agx_blocks[blk].ftype];
}

/* The globals are pointers of several types, so they are copied here
   rather than read as a void* */
void *agx_block_data(int blk)
{
  void *data;

  if (agx_blocks[blk].table==NULL) return agx_blocks[blk].array;
  memcpy(&data,agx_blocks[blk].table,sizeof(data));
  return data;
}


/* ------------------------------------------------------------- */
/*        AGX Reading Code                                       */
/* ------------------------------------------------------------- */


/* Where the description block starts in the AGX file, which stays open
   during play; -1 if the block is empty */
static long descr_ofs;

void agx_close_descr(void)
{
  recfile_close(); /* This closes the whole AGX file */
}

descr_line *agx_read_descr(long start,long size)
{
  long i, line, len;
  descr_line *txt;
  char *buff;

  if (size<=0 || descr_ofs==-1) return NULL;

  buff=read_recblock(NULL,FT_CHAR,size,
		     descr_ofs+start, size*ft_leng[FT_CHAR]);

  len=0;
  for(i=0;i<size;i++)   /* Count the number of lines */
    if (buff[i]==0) len++;
  txt=rmalloc(sizeof(descr_line)*(len+1));
  txt[0]=buff;
  i=0;
  for(line=1;line<len;)  /* Determine where each of the lines is */ 
    if (buff[i++]==0)  
      txt[line++]=buff+i;
  txt[len]=NULL;  /* Mark the end of the array */
  return txt;
}


/* We need to read in command text and use cmd_rec[] values to
   rebuild command[].data. We are guaranteed that cmd_rec[] is in
   increasing order */

static void read_command(long cmdofs, rbool for_dump)
{  
  long i;

  for(i=0;i<last_cmd;i++) {
    command[i].data=rmalloc(sizeof(integer)*command[i].cmdsize);
    read_recblock(command[i].data,FT_INT16,command[i].cmdsize,
		  cmdofs+2*cmd_ptr[i],2*command[i].cmdsize);
  }
  if (!for_dump) rfree(cmd_ptr);
}


/* Correct for differences between old_base_verb and BASE_VERB.
   This means that the interpreter's set of built-inv verbs has changed
   since the file was created. */
static void correct_synlist(void)
{
  int i;
  if (BASE_VERB==old_base_verb) return; /* Nothing needs to be done */

  /* Need to move everything >= old_base_verb to BASE_VERB */
  memmove(synlist+BASE_VERB,synlist+old_base_verb,
	  sizeof(slist)*(num_dummy+num_sub) );

  if (BASE_VERB<old_base_verb) /* We've _lost_ verbs */
    agtwarn("Missing built-in verbs.",0);

  /* Now we need to give the "new" verbs empty synonym lists */
  for(i=old_base_verb;i<BASE_VERB;i++)
    synlist[i]=synptr;
  addsyn(-1);
}



/* Read one block of the file, as listed in the index, into the globals.
   What does not fit in a fixed array is left out; what the file does not
   fill becomes zero. */
static void read_block(const index_rec *index, int blk)
{
  const agx_block_info *b=&agx_blocks[blk];
  const index_rec *ix=&index[blk];
  long numrec=ix->numrec;
  void *data;

  if (b->array!=NULL) {
    if (numrec>b->max) numrec=b->max;
    memset(b->array,0,b->max*b->eltsize);
    if (numrec==0) return;
  }
  if (b->fi!=NULL)
    data=read_recarray(NULL,b->eltsize,numrec,b->fi,b->name,
		       ix->file_offset,ix->blocksize);
  else
    data=read_recblock(b->array,b->ftype,numrec,ix->file_offset,
		       numrec*ix->recsize);
  if (b->table!=NULL) memcpy(b->table,&data,sizeof(data));
}

/* Read and check the file header.  Returns 0 if the file is not an AGX
   file; otherwise sets where the index starts and the size of its
   records, which differ in version 0. */
static rbool agx_read_header(file_head_rec *filehead, int *index_start,
			     int *index_recsize)
{
  read_recarray(filehead,sizeof(file_head_rec),1,fi_header,
		"File Header",0,compute_recsize(fi_header));
  if (filehead->fileid!=AGT_FILE_SIG)
    return 0;
  if (diag_mode) {
    rprintf("AGX file format");
    if (isprint(filehead->ver_own) && isprint(filehead->ext_own) )
      rprintf("   Version:%c%d\tExtension:%c%d\n",
	      filehead->ver_own,filehead->version,
	      filehead->ext_own,filehead->extnum);
    else 
      rprintf("   Version:%d:%d\tExtension:%d:%d\n",
	      filehead->ver_own,filehead->version,
	      filehead->ext_own,filehead->extnum);	
  }
  if (filehead->ver_own!='R' || filehead->version>2) {
    rprintf("Unsupported AGX file version.\n");
    rprintf("  Either the file is corrupted or or you need a more recent "
	    "version of AGiliTy.\n");
    rprintf("\n");
    fatal("Can't read AGX file.");
  }

  *index_recsize=compute_recsize(fi_index);
  if (filehead->version==0) {
    if (debug_da1)
      rprintf("[AGX version 0: obsolete.]\n");
    *index_recsize+=8; /* Extra junk block in version 0. */
    *index_start=AGX0_HEADER_SIZE;
  } else {
    *index_start=AGX_HEADER_SIZE;
    if (filehead->eol_chk1!='\n' || filehead->eol_chk2!='\r') 
      fatal("File apparently downloaded as non-binary file.");
  }
  if (filehead->ext_own!='R' 
      || (filehead->version==0 && filehead->extnum>1)
      || (filehead->version==1 && filehead->extnum>7) 
      || (filehead->version==2 && filehead->extnum>2) )
    agtwarn("Unrecognized extension to AGX file format.",0);
  if (filehead->ext_own!='R') {  /* Assume lowest common denomenator */
    if (filehead->version<2)
      fatal("Extensions of AGX beta versions not supported.");
    if (filehead->fallback_ext<1) filehead->fallback_ext=1;
  }
  return 1;
}

/* Read the master index, and check it against the file's size. */
static index_rec *agx_read_index(int index_start, int index_recsize,
				 long fsize)
{
  index_rec *index;
  long i;

  /* This assumes that the file is long enough to absorb any
     'extra' blocks we read in in early versions with fewer blocks. */
  /* (Right now, this must be true: the next block alone is big enough) */
  index=read_recarray(NULL,sizeof(index_rec),AGX_NUMBLOCK,
		      fi_index, "File Index",index_start, 
		      index_recsize*AGX_NUMBLOCK);

  /* Zero index entries for any blocks that are beyond the bounds of the 
     file's index */
  if (AGX_NUMBLOCK>index[AGX_BLK_INDEX].numrec)
    memset(index+index[AGX_BLK_INDEX].numrec,0,
	   (AGX_NUMBLOCK-index[AGX_BLK_INDEX].numrec)*sizeof(index_rec));
    
  if (diag_mode) {
    rprintf("\n");
    rprintf("File Index:\n");
    rprintf("    Offset   Size   NumRec  RecSz\n");
    rprintf("    ------  ------  ------  ------\n");
    for(i=0;i<AGX_NUMBLOCK;i++)
      rprintf("%2ld: %6lu  %6lu  %6lu  %6lu   %s\n", i,
	      index[i].file_offset, index[i].blocksize,
	      index[i].numrec, index[i].recsize, agx_blocks[i].name);
  }
  if (index[AGX_BLK_INDEX].file_offset!=(agt_ulong)index_start)
    fatal("File header corrupted.");

  for(i=0;i<AGX_NUMBLOCK;i++) { /* Error checking */
    if (index[i].recsize*index[i].numrec!=index[i].blocksize)
      fatal("File header corrupted.");
    if (index[i].file_offset+index[i].blocksize>(agt_ulong)fsize)
      fatal("File index points past end of file.");
  }
 
  /* Check for mandatory fields */
  if (!index[AGX_BLK_INDEX].numrec    /* File index */
      || !index[AGX_BLK_GAMEINFO].numrec /* Game header */
      || !index[AGX_BLK_STATICSTR].numrec /* Static string block */
      || !index[AGX_BLK_VERBSYN].numrec /* Synonym list */
      || !index[AGX_BLK_SYNTBL].numrec /* Syntbl */
      || !index[AGX_BLK_DICTTEXT].numrec /* Dictionary text */
      || !index[AGX_BLK_DICTINDEX].numrec /* Dictionary index */
      ) 
    fatal("AGX file missing mandatory block.");
  return index;
}

/* Read the game info block, then set what the older AGX versions left
   out of it. */
static void agx_read_gameinfo(const index_rec *index, file_head_rec *filehead)
{
  read_globalrec(fi_gameinfo,"Game Info",index[AGX_BLK_GAMEINFO].file_offset,
		 index[AGX_BLK_GAMEINFO].blocksize);
  if (filehead->version==0 && filehead->extnum==0) {
    exitmsg_base=1000;
    if (aver>=AGT15) 
      box_title=1;
  }
  if (index[AGX_BLK_GAMEINFO].blocksize==83 && filehead->version==1
      && filehead->extnum>=5) {
    /* Detect 0.8-compatibility hack */
    filehead->extnum=2;
  }
  if (filehead->version==0 || (filehead->version==1 && filehead->extnum<5)) {
    if (agt_is_18x()) 
      {if (filehead->extnum<4) TWO_CYCLE=1;}
    else 
      PURE_AFTER=1;
  }
}

/* Set the globals that count the records of a block, most of which are not
   stored anywhere else, and check those that are. */
static void agx_set_counts(const index_rec *index)
{
  maxroom=first_room+index[AGX_BLK_ROOM].numrec-1;
  maxnoun=first_noun+index[AGX_BLK_NOUN].numrec-1;
  last_obj=maxcreat=first_creat+index[AGX_BLK_CREATURE].numrec-1;  
  last_cmd=index[AGX_BLK_CMDHEAD].numrec;  

  num_errmsg=index[AGX_BLK_ERRMSG].numrec;
  last_message=index[AGX_BLK_MESSAGE].numrec;
  num_question=index[AGX_BLK_QUESTION].numrec;
  if (index[AGX_BLK_ANSWER].numrec!=index[AGX_BLK_QUESTION].numrec)
    fatal("File corrupted: questions and answers don't match.");
  num_userstr=index[AGX_BLK_USERSTR].numrec;
  num_sub=index[AGX_BLK_SUBNAME].numrec;
  numglobal=index[AGX_BLK_GLOBALNOUN].numrec;

  ss_size=ss_end=index[AGX_BLK_STATICSTR].numrec;
  synptr=syntbl_size=index[AGX_BLK_SYNTBL].numrec;
  dictstrsize=dictstrptr=index[AGX_BLK_DICTTEXT].numrec;
  dp=index[AGX_BLK_DICTINDEX].numrec;
  num_dummy=index[AGX_BLK_VERBSYN].numrec-old_base_verb-num_sub;
  num_comb=index[AGX_BLK_COMBVERB].numrec;
  num_prep=index[AGX_BLK_PREP].numrec;
  vm_size=index[AGX_BLK_MENU].numrec;
  have_opt=(index[AGX_BLK_OPT].numrec!=0);

  /* The writer gives ROOMPIX and PIXFILE the same count; never let the PIX
     file list raise the count of ROOMPIX, which read_block() limits. */
  maxpix=MAX_PIX;
  if (index[AGX_BLK_ROOMPIX].numrec<(agt_ulong)maxpix)
    maxpix=index[AGX_BLK_ROOMPIX].numrec;
  if (index[AGX_BLK_PIXFILE].numrec<(agt_ulong)maxpix)
    maxpix=index[AGX_BLK_PIXFILE].numrec;
  maxpict=index[AGX_BLK_PICTFILE].numrec;
  maxfont=index[AGX_BLK_FONTFILE].numrec;
  maxsong=index[AGX_BLK_SONGFILE].numrec;

  oflag_cnt=index[AGX_BLK_ATTRTABLE].numrec;
  oprop_cnt=index[AGX_BLK_PROPTABLE].numrec;
  propstr_size=index[AGX_BLK_PROPSTR].numrec;
  if ((long)index[AGX_BLK_OBJFLAG].numrec != objextsize(OBJATTR_FLAG))
    fatal("Object flag block not of the correct size.");
  if ((long)index[AGX_BLK_OBJPROP].numrec != objextsize(OBJATTR_PROP))
    fatal("Object property block not of the correct size.");  
  if (index[AGX_BLK_VARTABLE].numrec
      && index[AGX_BLK_VARTABLE].numrec!=(agt_ulong)(maxvar+1))
    fatal("AGX file corrupted: variable itemization table size mismatch.");
  if (index[AGX_BLK_FLAGTABLE].numrec
      && index[AGX_BLK_FLAGTABLE].numrec!=(agt_ulong)(maxflag+1))
    fatal("AGX file corrupted: flag itemization table size mismatch.");
}

/* Read every block of the game but the descriptions and the command
   tokens.  nonstandard: the file has an extension of the format that is
   not AGiliTy's own, with no fallback, so what the 'R' extensions after
   2-1 added is not read: it may be something else. */
static void agx_read_blocks(index_rec *index, rbool nonstandard)
{
  int i;

  if (nonstandard) {
    index[AGX_BLK_PROPSTR].numrec=index[AGX_BLK_PROPSTR].blocksize=0;
    index[AGX_BLK_VARTABLE].numrec=index[AGX_BLK_VARTABLE].blocksize=0;
    index[AGX_BLK_FLAGTABLE].numrec=index[AGX_BLK_FLAGTABLE].blocksize=0;
  }
  agx_set_counts(index);
  agx_set_descptrs(1);
  question=answer=NULL;

  /* The other blocks have pointers into these two */
  read_block(index,AGX_BLK_STATICSTR);
  read_block(index,AGX_BLK_DICTTEXT);
  for(i=AGX_BLK_ROOM;i<AGX_NUMBLOCK;i++)
    if (i!=AGX_BLK_DESCR && i!=AGX_BLK_CMDTOKENS
	&& i!=AGX_BLK_STATICSTR && i!=AGX_BLK_DICTTEXT)
      read_block(index,i);

  if (nonstandard) {
    for(i=0;i<last_cmd;i++)
      command[i].noun_obj=command[i].obj_obj=0;
    for(i=0;i<oflag_cnt;i++)  /* The standard ones, in external form */
      attrtable[i].ystr=attrtable[i].nstr=static_str;
    for(i=0;i<oprop_cnt;i++)
      proptable[i].str_cnt=0;
  }

  correct_synlist();
  fix_objflag_str(1); /* Convert flags and objflags to internal form */
}

/* Block 11 is description block; it doesn't get read in by agxread() but
   during play. */
static void agx_open_descr(const index_rec *index)
{
  if (index[AGX_BLK_DESCR].blocksize==0) descr_ofs=-1;
  else descr_ofs=index[AGX_BLK_DESCR].file_offset;
}

/* Return 0 on failure, 1 on success */
int read_agx(fc_type fc, rbool for_dump)
{
  file_head_rec filehead;
  long fsize;
  index_rec *index;
  int index_recsize;
  int index_start;
  
  agx_file=1;
  fsize=recfile_open(fc,fAGX);
  if (fsize==0) {
    agx_file=0;
    return 0;
  }

  if (!agx_read_header(&filehead,&index_start,&index_recsize)) {
    agx_file=0;
    recfile_close();
    return 0;
  }
  index=agx_read_index(index_start,index_recsize,fsize);
  agx_read_gameinfo(index,&filehead);
  agx_read_blocks(index,
		  filehead.ext_own!='R' && filehead.fallback_ext<=1);

  /* Block 12: Command text */
  read_command(index[AGX_BLK_CMDTOKENS].file_offset, for_dump);

  agx_open_descr(index);

  /* As apply_version_quirks() does for AGT files, whatever the file says */
  if (aver>=AGT15) PURE_DISAMBIG=0;

  reinit_dict(1);
  cmds_syns_canon();
  return 1;
}
