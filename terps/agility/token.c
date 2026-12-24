/*  token.c-- handles metacommand execution               */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                        */
/* This is part of the source for the AGiliTy             */

/* 

   This contains the code for actually executing each of the
   individual metacommand tokens as well as the routines for
   doing range checking to prevent a bad metacommand from crashing
   the interpreter.

*/


#include <assert.h>
#include <ctype.h>
#include <stdio.h>

#include "agility.h"
#include "interp.h"
#include "exec.h"


/* The turn number the TurnsEquals/GT/LT conditions test.  AGT 1.7's main
   loop (run.pas) counts a parsed command's turn before it runs the command's
   metacommands, so they see the turn being played; AGiliTy counts it after
   the command (increment_turn).  Checked in DOSBox-X against the 1.18,
   1.3, 1.35, 1.5 and 1.7 runtimes. */
static long cond_turns(void)
{
  if (agt_is_classic_runtime())
    return turncnt+1;
  return turncnt;
}

static void it_newdesc(integer item,descr_ptr *newdesc)
{
  descr_ptr *desc;

  if (tnoun(item)) desc=noun_ptr+(item-first_noun);
  else if (tcreat(item)) desc=creat_ptr+(item-first_creat);
  else if (item>=first_room && item<=maxroom)
    desc=room_ptr+(item-first_room);
  else {
    writeln("INTERNAL ERROR: it_newdesc called with invalid object");
    return;
  }
  desc->start=newdesc->start;
  desc->size=newdesc->size;
}

static void changepict(int old_pict,int new_pict)
/* Replace old_pict by new_pict */
{
  pictable[old_pict-1]=new_pict-1;
}


static const int antidir[NUM_DIRS]={1,0,3,2,7,6,5,4,9,8,11,10};

static void change_passage(int start,int dir,int newend)
/* dir is 1..12 */
/* START is a room number: i.e. starting at 0. */
/* NEWEND is an object number, so starts at first_room */
{
  int oldend, i;
   
  dir--;  /* Convert direction to 0..NUM_DIRS-1 scale */
  oldend=room[start].path[dir];
  room[start].path[dir]=newend;
  if (newend==0) {
    if (oldend>=first_room && room[oldend-first_room].path[antidir[dir]]==start+first_room)
      room[oldend-first_room].path[antidir[dir]]=0;
    else for(i=0;i<NUM_DIRS;i++)
      if (oldend>=first_room && room[oldend-first_room].path[i]==start+first_room)
	{room[oldend-first_room].path[i]=0;break;}
    }
  else if (newend>=first_room)
    room[newend-first_room].path[antidir[dir]]=start+first_room;
}


static long ask_for_number(int n1,int n2)
{
  char s[50];
  int n;

  if (n1!=n2)
    snprintf(s,sizeof(s),"Enter a number from %d to %d: ",n1,n2);
  else
    snprintf(s,sizeof(s),"Enter a number: ");
  for(;;) {
    writestr(s);
    n=read_number();
    if (!agt_is_magx())
      n=(integer)(n & 0xFFFF);
    if (n1==n2 || ( n>=n1 && n<=n2)) return n;
    writeln("");
  }   
}

/* Check if n1*n2 will fit in 32 bits and print an error message if not */
/* This errs on the side of caution */
static rbool mult_rangecheck(long n1, long n2)
{
  int cnt;

  if (n1==0 || n2==0) return 1;
  if (n1<0) n1=-n1;
  if (n2<0) n2=-n2;

  for(cnt=0;n1!=0;n1>>=1,cnt++);
  for(;n2!=0;n2>>=1,cnt++);
  cnt--;

  if (cnt<=31) return 1;  /* We're okay */

  if (!PURE_ERROR)
    writeln("GAME ERROR: Multiplication out of range.");
  return 0;
}

static rbool is_numeric(parse_rec *objrec)
{
  long n;

  if (objrec->num!=0 || objrec->info==D_NUM) return 1;
  if (objrec->adj!=0) return 0;
  if (objrec->noun<=0) return 0;
  return is_number_word(dict[objrec->noun],&n);
}

static void setcase(char *s, rbool up)
{
  for(;*s!=0;s++) 
    if (up) *s=toupper(*s);
    else *s=tolower(*s);
}


static void move_in_dir(int obj, int dir)
{
  int r;

  r=it_room(obj);
  if (!troom(r)) {writeln("GAME ERROR: Object not in a room."); return;}
  r=room[r-first_room].path[dir-1];
  if (!troom(r)) return; /* Can't go that way; Fail silently */
  if (obj==LOC_PLAYER) 
    goto_room(r);
  else 
    it_move(obj,r);
}


/* ------------------------------------------------------------------- */
/*  Stack routines:   Manipulating the expression stack                */
/* ------------------------------------------------------------------- */

static long *stack=NULL;
static int sp=0; /* Stack pointer */
static int stacksize=0; /* Actual space allocated to the stack */

/* User string i+1 = s, cut to fit */
static void set_userstr(int i, const char *s)
{
  rstrncpy(userstr[i],s,sizeof(tline));
}

void read_userstr(int i)
{
  char *tmpstr;
  int j;

  tmpstr=agt_readline(INPUT_USERSTR);
  j=strlen(tmpstr)-1;
  if (j>0 && tmpstr[j]=='\n') tmpstr[j]=0;
  set_userstr(i,tmpstr);
  rfree(tmpstr);
}

void init_stack(void)
{
  rfree(stack);
  sp=0; stacksize=0;
}

/* This resets the stack to an empty state. */
void clear_stack(void)
{
  sp=0;
}

static void push_stack(long val)
{
  sp++;
  if (sp>stacksize) {
    stacksize+=10;
    stack=rrealloc(stack,stacksize*sizeof(long));
  }
  stack[sp-1]=val;
}

static long pop_stack(void)
{
  long n;
  if (sp==0) {
    writeln("GAME ERROR: Stack underflow.");
    return 0;
  }
  n=stack[--sp];
  if (sp+100<stacksize) {
    stacksize-=50;
    stack=rrealloc(stack,stacksize*sizeof(long));
  }
  return n;
}

long pop_expr_stack(void)
{
  return pop_stack();
}


/* Texts used by more than one metacommand.  DivideVariable and the stack's
   divide and modulo share one wording; ComputeRemainder has its own. */
static const char MSG_DIV_ZERO[]="GAME ERROR: Division by zero.";
static char MSG_NO_STDMSG[]  /* sysmsg takes char * */
  ="GAME ERROR: Standard message not defined.";
static const char MSG_SEE_PICTURE[]="Would you like to see the picture?";
static const char MSG_YES_OR_NO[]="Yes or no? ";

/* The stack opcodes, in their order from ACT_AddStack */
enum { STACK_ADD, STACK_SUB, STACK_MULT, STACK_DIV, STACK_MOD };

static void op_stack(int opnum) 
{
  long n1,n2;
  n1=pop_stack(); n2=pop_stack();
  switch(opnum) 
    {
    case STACK_ADD: n1=n1+n2; break;
    case STACK_SUB: n1=n1-n2; break;
    case STACK_MULT: 
      if (mult_rangecheck(n1,n2)) n1=n1*n2; 
      break;
    case STACK_DIV: 
      if (n2!=0) n1=n1/n2; 
      else writeln(MSG_DIV_ZERO);
      break;
    case STACK_MOD: 
      if (n2!=0) n1=n1%n2; 
      else writeln(MSG_DIV_ZERO);
      break;
    default: writeln("INTERNAL ERROR: Invalid stack operation.");
    }
  push_stack(n1);
}

/* This is called from the disassembler */
void print_tos(void)
{
  if (sp>0) 
    dbgprintf("TOS(%ld)",stack[sp-1]);
  else 
    debugout("TOS(xxx)");
}



/* ------------------------------------------------------------------- */
/* METACOMMAND ROUTINES  */
/*  Functions for scanning and decoding of metacommands */
/* ------------------------------------------------------------------- */

/* Where an item is for Together: like AGT 1.7's location(), an item
   inside an open container counts as being where the container is. */
static int open_loc(int item)
{
  int i;
  long steps;

  i=it_loc(item);
  steps=0;
  while(i>maxroom && i!=LOC_WORN && it_open(i) && tree_step_up(&i,&steps))
    ;
  return i;
}

/* The conditions that come in two forms, on a thing given as the
   argument and on the noun: one body for both. */
static int obj_cond(int opc, int obj, int arg)
{
  switch(opc) {
    case COND_Present: case COND_NOUNPresent:
      return in_scope_noflag(obj);
    case COND_IsWearing: case COND_NOUNIsWearing:
      return is_within(obj,LOC_WORN,1);
    case COND_IsCarrying: case COND_NOUNIsCarrying:
      return is_within(obj,LOC_PLAYER,1); 
    case COND_IsNowhere: case COND_NOUNIsNowhere:
      return it_loc(obj)==0;
    case COND_IsSomewhere: case COND_NOUNIsSomewhere:
      return it_loc(obj)!=0;
    case COND_InRoom: case COND_NOUNInRoom:
      return !player_has(obj) && in_scope(obj);
    case COND_IsLocated: case COND_NOUNIsLocated:
      return it_loc(obj)==arg;
    case COND_IsON: case COND_NOUNIsOn:
      return it_on(obj);
    case COND_IsOFF: case COND_NOUNIsOff:
      return !it_on(obj);
    case COND_IsOpen: case COND_NOUNIsOpen:
      return it_open(obj);
    case COND_IsClosed: case COND_NOUNIsClosed:
      return !it_open(obj);
    case COND_IsLocked: case COND_NOUNIsLocked:
      return tnoun(obj) && noun[obj-first_noun].locked;
    case COND_IsUnLocked: case COND_NOUNIsUnLocked:
      return !tnoun(obj) || !noun[obj-first_noun].locked;
    case COND_IsEdible: case COND_NOUNIsEdible:
      return tnoun(obj) && noun[obj-first_noun].edible;
    case COND_IsDrinkable: case COND_NOUNIsDrinkable:
      return tnoun(obj) && noun[obj-first_noun].drinkable;
    case COND_IsPoisonous: case COND_NOUNIsPoisonous:
      return tnoun(obj) && noun[obj-first_noun].poisonous;
    case COND_IsMovable: case COND_NOUNIsMovable:
      return tnoun(obj) && noun[obj-first_noun].movable;
    default:
      writeln("INTERNAL ERROR: Bad obj_cond value.");
      return 2;
  }
}


/* Conditions on things: rooms' contents, nouns, creatures and their
   flags, attributes and classes.  Anything else leaves *handled 0. */
static int cond_object(int opc, int arg1, int arg2, rbool *handled)
{
  int i;

  switch(opc)
    {
    case COND_IsCarryingTreasure:          /* CarryTreas */
      contloop(i,LOC_PLAYER)
	if (tnoun(i) && noun[i-first_noun].points>=arg1) return 1;
      contloop(i,LOC_WORN)
	if (tnoun(i) && noun[i-first_noun].points>=arg1) return 1;	
      return 0;
    case COND_Present: case COND_IsWearing: case COND_IsCarrying:
    case COND_IsNowhere: case COND_IsSomewhere: case COND_InRoom:
    case COND_IsLocated: case COND_IsON: case COND_IsOFF:
    case COND_IsOpen: case COND_IsClosed: case COND_IsLocked:
    case COND_IsUnLocked: case COND_IsEdible: case COND_IsDrinkable:
    case COND_IsPoisonous: case COND_IsMovable:
      return obj_cond(opc,arg1,arg2);
    case COND_Together:return open_loc(arg1)==open_loc(arg2);
    case COND_IsGroupMember:return it_group(arg1);
    case COND_NOUNPresent: case COND_NOUNIsWearing: case COND_NOUNIsCarrying:
    case COND_NOUNIsNowhere: case COND_NOUNIsSomewhere: case COND_NOUNInRoom:
    case COND_NOUNIsLocated: case COND_NOUNIsOn:
    case COND_NOUNIsOff: case COND_NOUNIsOpen: case COND_NOUNIsClosed:
    case COND_NOUNIsLocked: case COND_NOUNIsUnLocked: case COND_NOUNIsEdible:
    case COND_NOUNIsDrinkable: case COND_NOUNIsPoisonous:
    case COND_NOUNIsMovable:
      return obj_cond(opc,dobj,arg1);
    case COND_NOUNpointsEquals:return tnoun(dobj) && noun[dobj-first_noun].points==arg1;
    case COND_NOUNpointsGT:return tnoun(dobj) && noun[dobj-first_noun].points>arg1;
    case COND_NOUNpointsLT:return tnoun(dobj) && noun[dobj-first_noun].points<arg1;
    case COND_NOUNweightEquals:return tnoun(dobj) && noun[dobj-first_noun].weight==arg1;
    case COND_NOUNweightGT:return tnoun(dobj) && noun[dobj-first_noun].weight>arg1;
    case COND_NOUNweightLT:return tnoun(dobj) && noun[dobj-first_noun].weight<arg1;
    case COND_SomethingInside:return it_contents(arg1)!=0;
    case COND_NOUNIsCreature:return tcreat(dobj);
    case COND_NOUNIsMan:return tcreat(dobj) && creature[dobj-first_creat].gender==GENDER_MAN; /* man */
    case COND_NOUNIsWoman:return tcreat(dobj) && creature[dobj-first_creat].gender==GENDER_WOMAN; /* woman */
    case COND_NOUNIsThing:return tcreat(dobj) && creature[dobj-first_creat].gender==GENDER_THING; /* thing */
    case COND_OBJECTIsMan:return tcreat(iobj) && creature[iobj-first_creat].gender==GENDER_MAN;
    case COND_OBJECTIsWoman:return tcreat(iobj) && creature[iobj-first_creat].gender==GENDER_WOMAN; /* woman */
    case COND_OBJECTIsThing:return tcreat(iobj) && creature[iobj-first_creat].gender==GENDER_THING; /* thing */      
    case COND_ObjectIsCreature:return do_disambig==DISAMBIG_NOUN || tcreat(iobj);
    case COND_ObjectPresent:return (do_disambig==DISAMBIG_NOUN || obj_cond(COND_Present,iobj,0));
      /* OR and NOT are handled higher up. */
      /* The following are all v1.8x metacommands */
    case COND_IsHostile:return tcreat(arg1) && creature[arg1-first_creat].hostile;
    case COND_HostilePresent:
      return first_hostile_here()!=0;
    case COND_IsClass:
      return arg2==0 || matchclass(arg1,arg2);
    case COND_AttrOn: return getattr(arg1,arg2); /* IsSet */
    case COND_HasSeen: return it_seen(arg1);
    case COND_ObjFlagON: return op_objflag(OBJFLAG_GET,arg1,arg2);
    case COND_ObjFlagOFF: return !op_objflag(OBJFLAG_GET,arg1,arg2);
    case COND_CanGo: 
      i=it_room(arg1);
      return troom(i) && troom(room[i-first_room].path[arg2-1]);
    default: *handled=0; return 0;
    }
}

/* Every other condition: where the player is, what they carry, the
   command, time, flags, counters, variables, score and strings. */
static int cond_state(int opc, int arg1, int arg2)
{
  switch(opc)
    {
    case COND_AtLocation: return loc+first_room==arg1;  /* AtLoc(Room) */
    case COND_AtLocationGT: return loc+first_room>arg1; 
    case COND_AtLocationLT: return loc+first_room<arg1; 
    case COND_SongPlaying: return musiccmd(MUSIC_IS_PLAYING,-1);
    case COND_SoundIsOn: return musiccmd(MUSIC_SOUND_IS_ON,-1);
    case COND_DirectionOK: return is_direction_verb(vb) && 
		 room[loc].path[vb-1]>=first_room;/*DirOK*/
    case COND_DirectionIs: return vb==arg1;
    case COND_BetweenRooms: return loc+first_room>=arg1 && 
		 loc+first_room<=arg2; /* BetweenRooms  ?? */
    case COND_HasVisitedRoom: return room[arg1-first_room].seen;
    case COND_EnteredObject:  /* Entered Object? i.e. is iobj valid */
      return do_disambig==DISAMBIG_NOUN || iobj>0; 
    case COND_TimeGT: return curr_time>arg1;
    case COND_TimeLT: return curr_time<arg1;
    case COND_FirstVisitToRoom: return first_visit_flag;
    case COND_NewLife: return newlife_flag;
    case COND_IsCarryingSomething: return player_contents!=0;  /* CarrySome */
    case COND_IsCarryingNothing: return player_contents==0; /* CarryNo */
    case COND_IsWearingSomething: return player_worn!=0;  /* WearSome */
    case COND_IsWearingNothing: return player_worn==0; /* WearNo */
    case COND_LoadWeightEquals:return load_weight()==arg1;
    case COND_LoadWeightGT:return load_weight()>arg1;
    case COND_LoadWeightLT:return load_weight()<arg1;
    case COND_LightPresent:return islit();
    case COND_RoomNeedsLight:return room[loc].light!=0;
    case COND_FlagON:return flag[arg1];
    case COND_FlagOFF:return !flag[arg1];
    case COND_RoomFlagOn:return room[loc].flag_noun_bits & (1 << (arg1-1) );
    case COND_RoomFlagOff:
      return !(room[loc].flag_noun_bits & (1 << (arg1-1) ) );
    case COND_Room_PixHere:
      return room[loc].PIX_bits & (1 << (arg1-1) ); /* Room Pix here? */
    case COND_ScoreEquals:return tscore==arg1;
    case COND_ScoreGT:return tscore>arg1;
    case COND_ScoreLT:return tscore<arg1;
    case COND_NumberEquals:return agt_number==arg1;
    case COND_NumberGT:return agt_number>arg1;
    case COND_NumberLT:return agt_number<arg1;
    case COND_AnswerIsCorrect:return agt_answer;
    case COND_AnswerIsWrong:return !agt_answer;
    case COND_TurnsEquals:return cond_turns()==arg1;
    case COND_TurnsGT:return cond_turns()>arg1;
    case COND_TurnsLT:return cond_turns()<arg1;
    case COND_CounterEquals:return cnt_val(agt_counter[arg1])==arg2;
    case COND_CounterGT:return cnt_val(agt_counter[arg1])>arg2;
    case COND_CounterLT:return cnt_val(agt_counter[arg1])<arg2;
	
    case COND_VariableEquals:return agt_var[arg1]==arg2;
    case COND_VariableGT:return agt_var[arg1]>arg2;
    case COND_VariableLT:return agt_var[arg1]<arg2;
    case COND_CompareVariables:return agt_var[arg1]<agt_var[arg2];      
    case COND_VariableChance:return agt_var[arg1]<get_random(1,arg2);
    case COND_NamePresent:return (actor!=0) && (it_loc(actor)==loc+first_room);
    case COND_NameIsNumber:return actor==arg1;
    case COND_NOUNIsNumber:return dobj==arg1;
    case COND_ObjectIsNumber:return do_disambig==DISAMBIG_NOUN || iobj==arg1;
    case COND_Chance:return get_random(1,100)<=arg1;
    case COND_PromptForYES:return yesno(MSG_YES_OR_NO);
    case COND_PromptForNO:return !yesno(MSG_YES_OR_NO);
    /* The Dutch RUN.EXE does not count ENTER/EXIT with a noun as a direction */
    case COND_VerbIsDirection:
      return is_direction_verb(vb) && !(dutch_agt && (vb==VERB_ENTER || vb==VERB_EXIT) && dobj>0);
    case COND_BeforeCommand:return beforecmd;   
    case COND_AfterCommand:return !beforecmd; 
    case COND_HourEquals:return time_hours(curr_time)==arg1; /* HoursEqual */
    case COND_HourGT:return time_hours(curr_time)>arg1;  
    case COND_HourLT:return time_hours(curr_time)<arg1;
    case COND_MinuteEq:return time_minutes(curr_time)==arg1; /* MinutesEqual */
    case COND_MinuteGT:return time_minutes(curr_time)>arg1;
    case COND_MinuteLT:return time_minutes(curr_time)<arg1;
    case COND_IsAM:return curr_time<1200;

    case COND_OnDisambig:return do_disambig;
    case COND_NameWasPresent: return actor_in_scope;
    case COND_OncePerTurn:
      if (beforecmd)
	return start_of_turn;  
      else 
	return end_of_turn;
    case COND_NumericNOUN: return is_numeric(dobj_rec);
    case COND_NumericOBJECT: return is_numeric(iobj_rec);
    case COND_Equal: return arg1==arg2;
    case COND_GT: return arg1>arg2;
    case COND_LT: return arg1<arg2;
    case COND_GE: return arg1>=arg2;
    case COND_LE: return arg1<=arg2;
    case COND_CaseCompareStrings:
      return strcmp(userstr[arg1-1],userstr[arg2-1])==0;
    case COND_CaseStringBefore:
      return strcmp(userstr[arg1-1],userstr[arg2-1])<0;
    case COND_CaseStringAfter: return strcmp(userstr[arg1-1],userstr[arg2-1])>0;
    case COND_CompareStrings:
      return strcasecmp(userstr[arg1-1],userstr[arg2-1])==0;
    case COND_StringBefore:
      return strcasecmp(userstr[arg1-1],userstr[arg2-1])<0;
    case COND_StringAfter: return strcasecmp(userstr[arg1-1],userstr[arg2-1])>0;
    case COND_StringIsAnswer:
      return match_answer(rstrdup(userstr[arg1-1]),arg2-1);
      /* Note that match_answer rfrees it's first argument */
    default: writeln("INTERNAL ERROR: Condition token not supported.");
	rprintf("Condition #%d",opc);
	writeln(""); 
	return 0;
          }
}

static int exec_cond(int opc, int arg1, int arg2)
{
  rbool handled=1;
  int result;

  result=cond_object(opc,arg1,arg2,&handled);
  return handled ? result : cond_state(opc,arg1,arg2);
}


/* Open, close, lock and unlock, on a thing or on the noun */
static void obj_act(int opc,int obj)
{
  switch(opc) {
    case ACT_OpenIt: case ACT_OpenNOUN:
    case ACT_CloseIt: case ACT_CloseNOUN:
      if (tnoun(obj))
	noun[obj-first_noun].open=(opc==ACT_OpenIt || opc==ACT_OpenNOUN);
      break;
    case ACT_LockIt: case ACT_LockNOUN:
    case ACT_UnlockIt: case ACT_UnlockNOUN:
      if (tnoun(obj))
	noun[obj-first_noun].locked=(opc==ACT_LockIt || opc==ACT_LockNOUN);
    }
}


/* Actions that move the player or things, or change a thing.  Each
   family returns 0 for an action not its own. */
static rbool act_move(int opc, int arg1, int arg2)
{
  int i; int j;

  switch(opc)
    {
    case ACT_GoToRoom:goto_room(arg1-first_room);break;
    case ACT_GoToRandomRoom:goto_room(get_random(arg1,arg2)-first_room);break;
    case ACT_GoToVariableRoom:goto_room(agt_var[arg1]-first_room);break;
    case ACT_SendToVariableRoom:it_move(arg1,agt_var[arg2]);break;
    case ACT_GetVariableIt:get_obj(agt_var[arg1]);break;
    case ACT_GetIt:get_obj(arg1);break;
    case ACT_WearIt:get_obj(arg1);it_move(arg1,LOC_WORN);break;
    case ACT_DropIt:drop_obj(arg1);break;
    case ACT_RemoveIt:
      if (it_loc(arg1)==LOC_WORN) drop_obj(arg1);
      break;
    case ACT_ToggleMovable: 
      if (tnoun(dobj)) 
	noun[dobj-first_noun].movable=!noun[dobj-first_noun].movable;
      break;
    case ACT_ChangeDescr: it_newdesc(arg1,&msg_ptr[arg2-1]); break;
    case ACT_ChangePoints: 
      if (tnoun(arg1)) noun[arg1-first_noun].points=arg2;
      else if (tcreat(arg1)) creature[arg1-first_creat].points=arg2;
      else if (troom(arg1)) room[arg1-first_room].points=arg2;
      break;
    case ACT_DestroyOBJECT:it_destroy(iobj);break;
    case ACT_GetNOUN:get_obj(dobj);break;
    case ACT_WearNOUN:it_move(dobj,LOC_WORN);break;
    case ACT_DropNOUN:drop_obj(dobj);break;
    case ACT_RemoveNOUN:
      if (it_loc(dobj)==LOC_WORN) it_move(dobj,LOC_PLAYER);
      break;
    case ACT_DropEverything: /* drop all */
      safecontloop(i,j,LOC_PLAYER) drop_obj(i);
      break;
    case ACT_RemoveEverything: /* remove all */
      safecontloop(i,j,LOC_WORN) drop_obj(i);
      break;
    case ACT_PutInCurrentRoom:it_move(arg1,loc+first_room);break;
    case ACT_SendToRoom:it_move(arg1,arg2);break;
    case ACT_RePosition:it_reposition(arg1,arg2,1);break;
    case ACT_PutNOUNInCurrentRoom:it_move(dobj,loc+first_room);break;
    case ACT_SendNOUNToRoom:it_move(dobj,arg1);break;
    case ACT_SendAllToRoom:
      /* SendAllToRoom: only what the player carries; worn things stay
	 worn (as in AGT 1.35 RUN.EXE) */
      safecontloop(i,j,LOC_PLAYER) it_move(i,arg1);
      break;
    case ACT_SendTreasuresToRoom:
      nounloop(i)
	if (player_has(i+first_noun) && noun[i].points>arg2)
	  it_move(i+first_noun,arg1);
      break;
    case ACT_RelocateAll:
      safecontloop(i,j,arg1) 
	if (tnoun(i)) it_move(i,arg2);
      break;
    case ACT_Destroy:it_destroy(arg1);break;
    case ACT_DestroyNOUN:it_destroy(dobj);break;
    case ACT_SwapLocations:i=it_loc(arg1);
      /* SwapLocations <item> 0 sends the item nowhere: AGT 1.7 takes
	 ImmediateLocation(0), which is 0 (Grassy Knoll's push camera and
	 give cooler, CMD 105/106). */
      it_move(arg1,it_loc(arg2));
      if (arg2!=0) it_move(arg2,i);
      break;
    case ACT_SendToItem:it_move(arg1,it_loc(arg2));break;
    case ACT_SendNOUNtoItem:it_move(dobj,it_loc(arg2));break;
    case ACT_AddToGroup: case ACT_RemoveFromGroup:
      /* Add to/remove from group */
      if (tcreat(arg1))
	creature[arg1-first_creat].groupmemb=(opc==ACT_AddToGroup);
      break;
    case ACT_MoveTheGroup:   /* Move group */
      safecontloop(i,j,loc+first_room)
	if (it_group(i)) it_move(i,arg1);
      break; 
      /* RedirectTo is handled further down, with the ending tokens */
    case ACT_OpenIt: case ACT_CloseIt: case ACT_LockIt: case ACT_UnlockIt: 
      obj_act(opc,arg1);break;
    case ACT_OpenNOUN: case ACT_CloseNOUN: case ACT_LockNOUN:
    case ACT_UnlockNOUN:
      obj_act(opc,dobj);break;
    case ACT_ChangePassageway:change_passage(loc,arg1,arg2);break;
    case ACT_SetClass:
      if (troom(arg1)) room[arg1-first_room].oclass=arg2;
      else if (tnoun(arg1)) noun[arg1-first_noun].oclass=arg2;
      else if (tcreat(arg1)) creature[arg1-first_creat].oclass=arg2;
      break;
    case ACT_MoveInDirection: move_in_dir(arg1,arg2); break;
    default: return 0;
    }
  return 1;
}

/* Variables, flags, counters, time, score, the stack, user strings,
   properties and attributes. */
static rbool act_vars(int opc, int arg1, int arg2)
{
  switch(opc)
    {
    case ACT_MakeVarRoomNum:agt_var[arg1]=loc+first_room;break;
    case ACT_MakeVarNounNum:agt_var[arg1]=dobj;break;
    case ACT_MakeVarObjectNum:agt_var[arg1]=iobj;break;
    case ACT_GetVariable:agt_var[arg1]=read_number();break;
    case ACT_SetVariableToTime:agt_var[arg1]=curr_time;break;
    case ACT_SetTimeToVariable:curr_time=normalize_time(agt_var[arg1]);break; 
    case ACT_SetTime:curr_time=normalize_time(arg1); break;
    case ACT_AddToTime:add_time(arg1);break; 
    case ACT_SetDeltaTime:delta_time=arg1;break;
      /* DoSubroutine and Return are handled by run_metacommand */
    case ACT_PlusScore: tscore+=arg1;break;
    case ACT_MinusScore: tscore-=arg1;break;
    case ACT_TurnFlagOn:flag[arg1]=1;break;
    case ACT_TurnFlagOff:flag[arg1]=0;break;
    case ACT_ToggleFlag:flag[arg1]=!flag[arg1];break;
    case ACT_TurnRoomFlagOn:room[loc].flag_noun_bits|=(1 << (arg1-1) );
      break; /* Roomflag on */ 
    case ACT_TurnRoomFlagOff:
      room[loc].flag_noun_bits&=~(1 << (arg1-1) );break; /* Off */ 
    case ACT_ToggleRoomFlag:
      room[loc].flag_noun_bits^=(1 << (arg1-1) );break; /* Toggle */
    case ACT_TurnCounterOn: /* if (agt_counter[arg1]==-1)*/
      agt_counter[arg1]=1;break;
    case ACT_TurnCounterOff:agt_counter[arg1]=-1;break;
    case ACT_SetVariableTo:agt_var[arg1]=arg2;break;
    case ACT_AddToVariable:agt_var[arg1]+=arg2;break;
    case ACT_SubtractFromVariable:agt_var[arg1]-=arg2;break;
    case ACT_AddVariables:agt_var[arg1]+=agt_var[arg2];break;
    case ACT_SubtractVariables:agt_var[arg1]-=agt_var[arg2];break;
    case ACT_RandomVariable:agt_var[arg1]=get_random(0,arg2);break;
    case ACT_NounToVariable:agt_var[arg1]=dobj_rec->num;break;
    case ACT_ObjectToVariable:agt_var[arg1]=iobj_rec->num;break;
      
      /* The following are v1.8x specific */
    case ACT_TimePlus:add_time(arg1);break;
    case ACT_TimeMinus:add_time(-arg1);break;
    case ACT_SetHour:curr_time=time_make(arg1,time_minutes(curr_time));break;
    case ACT_SetMinute:curr_time=time_make(time_hours(curr_time),arg1);break;
    case ACT_TimePlusVariable:add_time(agt_var[arg1]);break;
    case ACT_TimeMinusVariable:add_time(-agt_var[arg1]);break;
    case ACT_SetHourToVariable:
      curr_time=time_make(agt_var[arg1],time_minutes(curr_time));break;
    case ACT_SetMinutesToVariable:
      curr_time=time_make(time_hours(curr_time),agt_var[arg1]);break;

      /* Now for the AGX additions */
    case ACT_SubtractFromTime:
      add_time(-arg1);break; /* ME-style SubtractFromTime */
    case ACT_SetDisambigPriority: disambig_score=arg1; break;
    case ACT_SetVariableToDeltaTime:agt_var[arg1]=delta_time;break;
    case ACT_ChangeStatus:
      statusmode=arg1;
      break;
    case ACT_MultiplyVariable:
      if (!mult_rangecheck(agt_var[arg1],arg2)) break;
      agt_var[arg1]*=arg2;break;
    case ACT_DivideVariable:
      if (arg2==0) {
	if (!PURE_ERROR)
	  writeln(MSG_DIV_ZERO);
      } else agt_var[arg1]/=arg2;
      break;
    case ACT_ComputeRemainder:
      if (arg2==0) {
	if (!PURE_ERROR)
	  writeln("GAME ERROR: Attempt to divide by zero.");
      } else agt_var[arg1]%=arg2;
      break;
    case ACT_SetHE:last_he=arg1;break;
    case ACT_SetSHE:last_she=arg1;break;  
    case ACT_SetIT:last_it=arg1;break;
    case ACT_SetTHEY:last_they=arg1;break;
    case ACT_SetVariableToClass: agt_var[arg1]=it_class(arg2); break;
      
      /* Stack commands */
    case ACT_PushStack: push_stack(arg1); break;
    case ACT_PopStack: agt_var[arg1]=pop_stack(); break;
    case ACT_AddStack: case ACT_SubStack: case ACT_MultStack:
    case ACT_DivStack: case ACT_ModStack:
      op_stack(opc-ACT_AddStack);
      break;
    case ACT_DupStack: {
      long n;
      n=pop_stack();
      push_stack(n);
      push_stack(n);
      break;
    }    
    case ACT_DiscardStack: pop_stack();break; /* Discard TOS */
    case ACT_SetVariableToInput: agt_var[arg1]=agt_number;break;
    case ACT_TurnAttrOn: setattr(arg1,arg2,1); break; /* Set */
    case ACT_TurnAttrOff: setattr(arg1,arg2,0); break; /* Clear */
    case ACT_PushProp: push_stack(getprop(arg1,arg2));break;
    case ACT_PopProp: setprop(arg1,arg2,pop_stack());break;
      /* Goto and OnFailGoto are handled by run_metacommand; EndDisambig
	 and XRedirect further down, with the ending tokens */
    case ACT_CopyString: set_userstr(arg1-1,userstr[arg2-1]);break;
    case ACT_UpcaseString: setcase(userstr[arg1-1],1); break;
    case ACT_DowncaseString: setcase(userstr[arg1-1],0);break;
    case ACT_TurnObjFlagON: op_objflag(OBJFLAG_SET,arg1,arg2);break;
    case ACT_TurnObjFlagOFF: op_objflag(OBJFLAG_CLEAR,arg1,arg2);break;
    case ACT_ToggleObjFlag: op_objflag(OBJFLAG_TOGGLE,arg1,arg2);break;
    case ACT_PushObjProp: push_stack(op_objprop(OBJPROP_GET,arg1,arg2,0)); break;
    case ACT_PopObjProp: op_objprop(OBJPROP_SET,arg1,arg2,pop_stack()); break;
    default: return 0;
    }
  return 1;
}

/* Pictures, music and sound. */
static rbool act_media(int opc, int arg1, int arg2)
{
  switch(opc)
    {
    case ACT_LoadFont:break;  /* Fonts are not supported */
    case ACT_ShowPicture:pictcmd(PICT_SHOW,pictable[arg1-1]);break;  /* Show picture */
    case ACT_ChangePicture:changepict(arg1,arg2);break;
    case ACT_IfYShowPicture: if (agt_picture_available(PICT_SHOW,pictable[arg1-1]) && 
		     yesno(MSG_SEE_PICTURE))
      pictcmd(PICT_SHOW,pictable[arg1-1]);
      break;
    case ACT_ShowRoom_Pix:pictcmd(PICT_ROOM,arg1-1);break;  /* Show room pix */
    case ACT_IfYShowRoom_Pix: if (agt_picture_available(PICT_ROOM,arg1-1) && 
		   yesno(MSG_SEE_PICTURE))
      pictcmd(PICT_ROOM,arg1-1);
      break;
    case ACT_PlaySong:musiccmd(MUSIC_PLAY,arg1-1);break;
    case ACT_PlayRandom:musiccmd(MUSIC_PLAY,get_random(arg1,arg2)-1);break;
    case ACT_RepeatSong:musiccmd(MUSIC_REPEAT,arg1-1);break;
    case ACT_EndRepeatSong:musiccmd(MUSIC_END_REPEAT,-1); break;  /* Stop Repeat */
    case ACT_StopSong:musiccmd(MUSIC_STOP,-1); break;  /* Stop song */
    case ACT_SuspendSong:musiccmd(MUSIC_SUSPEND,-1); break;  /* Suspend song */
    case ACT_ResumeSong:musiccmd(MUSIC_RESUME,-1);break;   /* Resume song */
    case ACT_Tone:if (PURE_TONE && sound_on) 
	       agt_tone(arg1,arg2); /* Tone */
      break;
    default: return 0;
    }
  return 1;
}

/* Every other action: messages, input, and the rest. */
static void act_misc(int opc, int arg1, int arg2)
{
  switch(opc)
    {
    case ACT_PrintVariableMessage:msgout(agt_var[arg1],1);break;
    case ACT_GetString: read_userstr(arg1-1); break;
    case ACT_KillPlayer:deadflag=1;break;
    case ACT_RandomMessage:msgout(get_random(arg1,arg2),1);break;
    case ACT_ShowContents:show_contents(arg1);break;
    case ACT_ShowScore:print_score();break;
    case ACT_ShowInventory:v_inventory();break;
    case ACT_WaitForReturn:wait_return();break;
    case ACT_TimePasses:writeln("Time passes...");break;
    case ACT_Delay:agt_delay(arg1);break;
    case ACT_ClearScreen:agt_clrscr();break;
    case ACT_DescribeThing:it_describe(arg1);break;
    case ACT_LookAtRoom:look_room();break;   /* LOOK */
    case ACT_PrintMessage:msgout(arg1,1);break;
    case ACT_BlankLine:writeln("");break;
    case ACT_GetNumberInput:agt_number=ask_for_number(arg1,arg2);break;
    case ACT_AskQuestion:agt_answer=ask_question(arg1);break;
    case ACT_Quote:quote(arg1);break;
    case ACT_WaitForKey:agt_waitkey();break;
    case ACT_PrintMessageNoNL:msgout(arg1,0);break;
    case ACT_StandardMessage:
      if (!PURE_ERROR)
	sysmsg(arg1,MSG_NO_STDMSG);
      break;
    case ACT_FailMessage: msgout(arg1,1);break;
    case ACT_FailStdMessage:  /* StdMessage */
      sysmsg(arg1,MSG_NO_STDMSG);
      break;
    case ACT_ErrMessage: msgout(arg2,1);break;
    case ACT_ErrStdMessage: /* StdErrMessage */
      sysmsg(arg1,MSG_NO_STDMSG);
      break;
    case ACT_AND:
      break;  /* These don't do anything under normal circumstances */
    default: 
      writeln("INTERNAL ERROR: Action token not supported.");
      rprintf("Action #%d",opc);   
      writeln(""); 
        }
}

static void exec_action(int opc,int arg1,int arg2)
{
  if (!act_move(opc,arg1,arg2) && !act_vars(opc,arg1,arg2)
      && !act_media(opc,arg1,arg2))
    act_misc(opc,arg1,arg2);
}


static instr_result stop_command(meta_result *result, meta_result how)
{
  *result=how;
  return INSTR_STOP;
}

instr_result exec_instr(op_rec *oprec, meta_result *result)
/* This routine is responsible for executing all conditions and action
   tokens. Remember action tokens are numbered from 1000. */
/* instr_result is in exec.h; *result is set with INSTR_STOP: META_NEXT for
   the next metacommand, META_END_CMDS to run no more of them,
   META_END_TURN, or META_REDIRECT. */
{
  rbool r;

  if (oprec->op<START_ACT) {
    r=(exec_cond(oprec->op,oprec->arg1,oprec->arg2)!=0); /* Bit tests */
    return (oprec->negate ? r : !r) ? INSTR_FAIL : INSTR_OK; /* Is it prefixed by NOT? */
  }
  switch(oprec->op)
    {
    case ACT_EndDisambig: /* EndDisambig <num> */
      if (do_disambig) {
	disambig_score=oprec->arg1;
	return stop_command(result,META_END_TURN);  /* "End turn" if disambiguating */
      }
      return INSTR_OK;  /* ... otherwise do nothing */
    case ACT_RedirectTo: case ACT_XRedirect:
      return stop_command(result,META_REDIRECT); /* Redirect */	 	    
    case ACT_WinGame: winflag=1; return INSTR_OK;  /* win game */
    case ACT_EndGame: endflag=1; return stop_command(result,META_END_TURN); /* end game */
    case ACT_QuitThisCMD: return stop_command(result,META_NEXT); /* end this command */
    case ACT_QuitAllCMDs:
      return stop_command(result,META_END_CMDS); /* end all commands */
    case ACT_DoneWithTurn: return stop_command(result,META_END_TURN); /* end turn */
    default: 
      exec_action(oprec->op,oprec->arg1,oprec->arg2);
      if (oprec->failmsg) return stop_command(result,META_END_TURN);
      else return INSTR_OK;
    }
}
