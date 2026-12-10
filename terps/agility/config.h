/* config.h-- Configuration information for AGiliTy. */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*
   Build configuration.  AGiliTy once had an arm here for each platform it
   ran on; every build in this repository (the interpreter, the app's
   importer and the tools in Makefile.tools) is the Glk one, so only its
   settings are left.  upstream/porting.txt describes the old scheme. */

/* fix_ascii: 1 to translate the IBM character set in the core, 0 not to.
   The Glk port translates code page 437 itself, in os_glk_charset.c. */
#define fix_ascii	0

/* BUFF_SIZE is the largest buffer to use when reading in files.  It is
   never made bigger than the file being read nor smaller than one record,
   so 0 always uses the smallest buffer. */
#define BUFF_SIZE	0

/* CBUF_SIZE is the size, in tokens, of the buffer for reading Master's
   Edition DA6 files; each token is two bytes. */
#define CBUF_SIZE	(5000L)

/* MAXSTRUC is the largest single data structure, in bytes.  32K is too
   small for several games (Soggy among them). */
#define MAXSTRUC	(1024L*1024L)

/* DESCR_BUFFSIZE is the largest description text block kept in memory;
   bigger ones are read from disk during play.  This affects AGX games
   only; original AGT games always use the disk. */
#define DESCR_BUFFSIZE 0

/* HASHBITS sets the dictionary hash table to (2^HASHBITS) entries; it must
   be at least as large as the dictionary. */
#define HASHBITS 13   /* 8K entries */

/* PORTSTR names this port. */
#define PORTSTR		"Glk version"

/* fnamecmp compares file names; case-insensitive here. */
#define fnamecmp	strcasecmp


/* ---------------------------------------------------------------------- */
/* FILENAME EXTENSIONS 						          */
/* These are the various filename extensions for the different data files.*/
/* ---------------------------------------------------------------------- */

/* The following are only used by the interpreter, agtout, and agt2agx */
#ifndef DA1
#define DA1 ".da1"   /* General info (text file) */
#define DA2 ".da2"   /* Rooms */
#define DA3 ".da3"   /* Items */
#define DA4 ".da4"   /* Creatures */
#define DA5 ".da5"   /* Commands, headers */
#define DA6 ".da6"   /* Commands, code (Master's Ed only) */
#define DSS ".d$$"   /* Description strings */
#define pHNT ".hnt"  /* Popup hint file; not used yet. */
#define pOPT ".opt"  /* Interface specification file */
#endif

/* The following are only used by the Magx compiler */
#ifndef pAGT
#define pAGT ".agt"
#define pDAT ".dat"
#define pMSG ".msg"
#define pCMD ".cmd"
#define pSTD ".std"
#define AGTpSTD "agt.std"  /* Default error message file */
#endif

/* The following are used by both the interpreter and the compiler */
#ifndef pAGX
#define pAGX ".agx"  /* Extension for new Adventure Game eXecutable format */
#define pTTL ".ttl"  /* Title file */
#define pINS ".ins"  /* Instruction file */
#define pVOC ".voc"  /* Menu vocabulary file */
#define pCFG ".cfg"  /* Game configuration file */
#define pEXT "."  /* Separator between extension and base of filename */
#endif


#ifndef pSAV
#define pSAV ".sav"  /* Extension for save files */
#endif

#ifndef pSCR
#define pSCR ".scr"  /* Script file */
#endif

#ifndef pLOG
#define pLOG ".log"  /* LOG/REPLAY file */
#endif


/* Finally, two potentially platform dependent type defintions, 
   for binary and text files respectively.  Don't change these
   unless you are also changing filename.c */

typedef FILE* genfile;
typedef char* file_id_type;  /* i.e. the filename */

#define NO_FILE_ID NULL
#define BAD_TEXTFILE NULL
#define BAD_BINFILE  NULL

#define textgetc(f) fgetc(f)
#define textungetc(f,c) ungetc(c,f)
#define textgets(f,s,n) fgets(s,n,f)
#define texteof(f) feof(f)
#define textputs(f,s) fputs(s,f)


