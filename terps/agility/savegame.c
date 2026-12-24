/*  savegame.c-- Routines for saving and restoring games */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                        */
/* This is part of the source for AGiliTy                 */

#include <assert.h>
#include <stdio.h>
#include <stddef.h>

#include "agility.h"
#include "filename.h"
#include "recfile.h"
#include "interp.h"
#include "exec.h"

static long state_size;


/*-------------------------------------------------------------------*/
/*  ROUTINES TO SAVE/RESTORE THE GAME STATE */
/* These are used by RESTART and UNDO as well as SAVE and RESTORE */

/* Game State format: */ 
/* The first four bytes give the length of the block (unsigned; older
   save files have two, and loadgame() widens them). */ 
/* The next two bytes indicate the game file somehow (so we don't try to */
/* restore to a different game). */
/* After this comes the game information itself. */
/* All values are still little-endian (that is, LSB first) */

/* These are the macros for writing game information to the state block */
/* There is no difference between signed and unsigned when storing them;
 there will be problems when recovering them again. */

#define g(ft,var) {ft,DT_DEFAULT,&var,0}
#define r(ft,str,f) {ft,DT_DEFAULT,NULL,offsetof(str,f)}
#define dptype   {FT_DESCPTR,DT_DESCPTR,NULL,0}

static long base_score; /* tscore without objscore, which can be recomputed */

static file_info fi_savehead[]={
  g(FT_INT16,loc), g(FT_INT32,base_score), g(FT_INT16,turncnt),
  g(FT_BYTE,statusmode),
  g(FT_BOOL,first_visit_flag), g(FT_BOOL,newlife_flag),
  g(FT_BOOL,room_firstdesc), g(FT_BOOL,verboseflag),
  g(FT_BOOL,notify_flag), g(FT_BOOL,listexit_flag),
  g(FT_BOOL,menu_mode), g(FT_BOOL,sound_on),
  g(FT_BOOL,agt_answer),g(FT_INT32,agt_number),
  g(FT_INT16,curr_time),g(FT_INT16,curr_lives),
  g(FT_INT16,delta_time),
  endrec
};

static file_info fi_saveroom[]={
  dptype,
  r(FT_BOOL,room_rec,seen),
  r(FT_BOOL,room_rec,locked_door),
  r(FT_INT16,room_rec,oclass),
  r(FT_INT16,room_rec,points),
  r(FT_INT16,room_rec,light),
  r(FT_PATHARRAY,room_rec,path),
  r(FT_UINT32,room_rec,flag_noun_bits),
  endrec
};

static file_info fi_savenoun[]={
  dptype,
  r(FT_INT16,noun_rec,location),
  r(FT_INT16,noun_rec,nearby_noun),
  r(FT_INT16,noun_rec,num_shots),
  r(FT_INT16,noun_rec,initdesc),
  r(FT_INT16,noun_rec,oclass),
  r(FT_INT16,noun_rec,points),
  r(FT_INT16,noun_rec,weight),
  r(FT_INT16,noun_rec,size),
  r(FT_BOOL,noun_rec,on),
  r(FT_BOOL,noun_rec,open),
  r(FT_BOOL,noun_rec,locked),
  r(FT_BOOL,noun_rec,movable),
  r(FT_BOOL,noun_rec,seen),
  r(FT_WORD,noun_rec,pos_prep),
  r(FT_WORD,noun_rec,pos_name),
  endrec
};

static file_info fi_savecreat[]={
  dptype,
  r(FT_INT16,creat_rec,location),
  r(FT_INT16,creat_rec,counter),
  r(FT_INT16,creat_rec,timecounter),
  r(FT_INT16,creat_rec,initdesc),
  r(FT_INT16,creat_rec,oclass),
  r(FT_INT16,creat_rec,points),
  r(FT_BOOL,creat_rec,groupmemb),
  r(FT_BOOL,creat_rec,hostile),
  r(FT_BOOL,creat_rec,seen),
  endrec
};

static file_info fi_saveustr[]={
  {FT_TLINE,DT_DEFAULT,NULL,0},
  endrec
};
#undef g
#undef r
#undef dptype



/* The length in a state block's first four bytes */
static long state_length(const uchar *gs)
{
  return gs[0]+(((long)gs[1])<<8)+(((long)gs[2])<<16)+(((long)gs[3])<<24);
}

/* What walk_state() does with each section.  STATE_READ_OTHER reads the
   state of another part of a multi-part game: all but the pointers to the
   descriptions, which would point into the other part's file. */
enum { STATE_SIZE, STATE_WRITE, STATE_READ, STATE_READ_OTHER };
#define is_reading(mode) ((mode)==STATE_READ || (mode)==STATE_READ_OTHER)

/* One section of n values of ft at bp; returns its length */
static long state_block(int mode, void *data, int ft, long n, long bp)
{
  if (mode==STATE_WRITE) return write_recblock(data,ft,n,bp);
  if (is_reading(mode)) read_recblock(data,ft,n,bp,0);
  return ft_leng[ft]*n;
}

/* One section of n records laid out by fi at bp; returns its length */
static long state_array(int mode, void *data, long eltsize, long n,
			file_info *fi, long bp)
{
  if (mode==STATE_WRITE) return write_recarray(data,eltsize,n,fi,bp);
  if (is_reading(mode)) read_recarray(data,eltsize,n,fi,0,bp,0);
  return compute_recsize(fi)*n;
}

/* Size, write or read every section of a state block after its six-byte
   header, through the internal buffer for writing and reading; returns
   the block's length */
static long walk_state(int mode)
{
  long bp=6;
  descr_ptr *unwanted=NULL;  /* Where STATE_READ_OTHER puts the pointers */

  if (mode==STATE_READ_OTHER) {
    long n=rangefix(room_count());
    if (n<rangefix(noun_count())) n=rangefix(noun_count());
    if (n<rangefix(creat_count())) n=rangefix(creat_count());
    unwanted=rmalloc((n+1)*sizeof(descr_ptr));
  }
  fi_saveroom[0].ptr=(unwanted!=NULL) ? unwanted : room_ptr;
  fi_savenoun[0].ptr=(unwanted!=NULL) ? unwanted : noun_ptr;
  fi_savecreat[0].ptr=(unwanted!=NULL) ? unwanted : creat_ptr;

  if (mode==STATE_WRITE) write_globalrec(fi_savehead,bp);
  else if (is_reading(mode)) read_globalrec(fi_savehead,0,bp,0);
  bp+=compute_recsize(fi_savehead);
  bp+=state_block(mode,flag,FT_BYTE,maxflag+1,bp);
  bp+=state_block(mode,agt_counter,FT_INT16,maxcounter+1,bp);
  bp+=state_block(mode,agt_var,FT_INT32,maxvar+1,bp);
  bp+=state_array(mode,room,sizeof(room_rec),rangefix(room_count()),
		  fi_saveroom,bp);
  bp+=state_array(mode,noun,sizeof(noun_rec),rangefix(noun_count()),
		  fi_savenoun,bp);
  bp+=state_array(mode,creature,sizeof(creat_rec),
		  rangefix(creat_count()),fi_savecreat,bp);
  if (userstr!=NULL)
    bp+=state_array(mode,userstr,sizeof(tline),num_userstr,fi_saveustr,bp);
  /* The size has always counted these two, present or not */
  if (objflag!=NULL || mode==STATE_SIZE)
    bp+=state_block(mode,objflag,FT_BYTE,objextsize(OBJATTR_FLAG),bp);
  if (objprop!=NULL || mode==STATE_SIZE)
    bp+=state_block(mode,objprop,FT_INT32,objextsize(OBJATTR_PROP),bp);
  rfree(unwanted);
  return bp;
}


uchar *getstate(uchar *gs) 
/* Returns block containing game state.  
  If gs!=NULL, uses that space as a buffer; 
  if gs==NULL, we malloc a new block and return it */
{
  rbool new_block; /* True if we allocate a new block */
  long bp;

  if (gs==NULL) {
    gs=rmalloc_try(state_size); /* This should be enough. */
    if (gs==NULL) /* Out of memory: no exit */
      return NULL;
    new_block=1;
  } else new_block=0;

  /* First four bytes reserved for block size, which we don't know yet.*/
  gs[4]=game_sig&0xFF;
  gs[5]=(game_sig>>8)&0xFF;

  base_score=tscore-objscore;  /* Only include "permanent" part of score;
				  objscore we can recompute on RESTORE */
  
  set_internal_buffer(gs);
  bp=walk_state(STATE_WRITE);
  set_internal_buffer(NULL);
  gs[0]=bp & 0xFF;
  gs[1]=(bp>>8) & 0xFF;
  gs[2]=(bp>>16) & 0xFF;
  gs[3]=(bp>>24) & 0x7F;  /* Don't trust top bit */
  if (new_block)
    gs=rrealloc(gs,bp); 
  return gs;
}



/* Restores the game state.  Returns 0, with the reason printed and
   nothing changed, if gs is for another game. */
rbool putstate(uchar *gs)
{
  long i;
  rbool other_game=0;  /* From another part of a multi-part game */

  if (state_length(gs)!=state_size) {
    writeln("Size difference in save files!");
    agt_delay(3);
    return 0;
  }
  /* klaus.c carries a player from one part of Klaustrophobia to the next
     as its own files do.  This is the general way, for a save file made
     here in another part, and needs the two to be of the same size. */
  if (gs[4]+(((long)gs[5])<<8)!=game_sig) {
    writestr("This appears to be a save file for a different game. Is this"
	     " from an earlier chapter in a multi-part game such as"
	     " Klaustrophobia");     
    if (yesno("?")) 
      other_game=1;
    else {
      writestr("Do you want to try using it anyhow (WARNING: This could"
	       " crash the interpreter)");
      if (!(yesno("?"))) {
	writeln("Command cancelled!");
	agt_delay(3);
	return 0;
      }
    }
  }


  set_internal_buffer(gs);
  walk_state(other_game ? STATE_READ_OTHER : STATE_READ);
  tscore=base_score;
  set_internal_buffer(NULL);

  if (other_game)   /* Need to "fix" position information. This is a hack. */
    /* Basically, this sets the position of each object to its default */
    /* The problem here is that the usual position info is invalid-- we've
       changed games, and hence dictionaries */
    nounloop(i) default_position(i);
  else   /* Rebuild position information */
    nounloop(i) 
      if (noun[i].pos_prep==-1)
	noun[i].position=noun[i].initpos;
      else
	noun[i].position=NULL;

  init_vals();
/* Now do some simple consistency checking on major variables */
  if (loc>maxroom || loc<0 || turncnt<0 || 
      curr_lives<0 || curr_lives>max_lives) {
    fatal("Save file inconsistent.");
  }
  return 1;
}

void init_state_sys(void)
/* Initializes the state saving mechanisms */
/* Mainly it just computes the size of a state block */
{
  state_size=walk_state(STATE_SIZE);
}


/*-------------------------------------------------------------------*/
/*  SAVE FILE ROUTINES    */

void savegame(void)
{
  genfile savefile;
  uchar *gs;
  rbool written;

  if (hooks!=NULL && hooks->save()) return;
  gs=getstate(NULL);
  if (gs==NULL) {
    writeln("Insufficient memory to support SAVE.");
    return;
  }
  savefile=get_user_file(AGT_SAVE);
  if (savefile==NULL) {
    writeln("That is not a valid save file.");
    rfree(gs);
    return;
  }
  written=binwrite(savefile,gs,state_length(gs),1,0);
  rfree(gs);
  if (!writeclose(savefile) || !written)
    writeln("Error writing save file.");
}


rbool loadgame(void)
/* 1=success, 0=failure */
{
  genfile loadfile;
  long size;
  uchar *gs;
  char *errstr;
  rbool ok;

  if (hooks!=NULL && hooks->restore()) return 1;
  loadfile=get_user_file(AGT_RESTORE);
  if (loadfile==NULL) {
    writeln("Unable to open file.");
    return 0;
  }
  size=binsize(loadfile);
  if (size==-1) {
    writeln("Could not access file.");
    readclose(loadfile);
    return 0;
  }
  gs=rmalloc(size);
  if (!binread(loadfile,gs,size,1,&errstr)) {
    writeln("Error reading file.");
    rfree(gs);readclose(loadfile);
    return 0;
  }
  readclose(loadfile);
  if (hooks!=NULL && hooks->restore_bytes(gs,size)) {
    rfree(gs);
    return 1;
  }
  if (size!=state_length(gs)) {
    if (size==gs[0]+(((long)gs[1])<<8)) { 
      /* Old save file format; patch to look like new format */
      gs=rrealloc(gs,size+2);
      memmove(gs+4,gs+2,size-2);
      gs[2]=gs[3]=0;
    } else {
      writeln("Save file corrupted or invalid.");
      rfree(gs);
      return 0;
    }
  }
  ok=putstate(gs);
  rfree(gs);
  if (!ok) return 0;
  set_statline();
  look_room();
  return 1;
}

void restart_game(void)
{
  putstate(restart_state);
  reset_random();
  agt_clrscr();	
  set_statline();
  do_look=do_autoverb=1;
  if (show_intro()) agt_clrscr();
  newroom();
}

