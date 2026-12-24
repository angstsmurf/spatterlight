/*  disassemble.c-- Metacommand debugging output                */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                         */
/* This is part of the source for AGiliTy: the (Mostly) Universal  */
/*       AGT Interpreter                                           */

/* This contains the disassembler used by AGiliTY and AGTOut. */

#include <stdarg.h>
#include <ctype.h>
#include "agility.h"
#include "interp.h"


void dbgprintf(const char *fmt,...)
{
  va_list args;
  char buff[300];
  
  va_start(args,fmt);
  vsnprintf(buff,sizeof(buff),fmt,args);
  va_end(args);

  debugout(buff);
}


static void print_msg(descr_ptr dptr)
{
  int j;
  descr_line *txt;

  txt=read_descr(dptr.start,dptr.size);
  if (txt!=NULL) {
    for(j=0;txt[j]!=NULL;j++)
      {
	dbgprintf("\n");
	debugout(txt[j]);
      }
  }
  free_descr(txt);
}


static char *getname(int inum)
/* Name should be 20 chars or less */
{
  if (inum==0) return rstrdup("* 0 *");
  return objname(inum);
}



/* NOUN, OBJECT or NAME, and what it is now; obj is NULL if that isn't
   known */
static void print_special_obj(const char *name, const integer *obj)
{
  char *s;

  dbgprintf("%s",name);
  if (obj==NULL) return;
  s=getname(*obj);
  dbgprintf("(%d:%s)",*obj,s);
  rfree(s);
}

#define LIVE_OBJ(which) (disasm_game==NULL ? NULL : disasm_game->which)


/* The top of the stack, and its value if there is a game running */
static void print_tos(void)
{
  long val;

  if (disasm_game==NULL) dbgprintf("TOS");
  else if (disasm_game->stack_top(&val)) dbgprintf("TOS(%ld)",val);
  else dbgprintf("TOS(xxx)");
}


/* Start [Var12=34], or print all of [Var12] if there are no values.  A game
   can name one it doesn't have; that shows as [Var220=?].  True if the
   caller has a value to print, with print_value(). */
static rbool print_index(const char *name, int index, int max)
{
  dbgprintf("[%s%d",name,index);
  if (disasm_game==NULL) dbgprintf("]");
  else if (index<0 || index>max) dbgprintf("=?]");
  else return 1;
  return 0;
}

static void print_value(long val)
{
  dbgprintf("=%ld]",val);
}


static void print_item(int dtype, int item)
{
  char *s;

  if (item==-1) {
    print_special_obj("NAME",LIVE_OBJ(actor));
    return;
  }
  s=getname(item);
  if (dtype&(AGT_ITEM|AGT_CREAT|AGT_SELF|AGT_WORN))
    dbgprintf("<%d:%s>",item,s);
  else
    dbgprintf("{%d:%s}",item,s);
  rfree(s);
}


/* Message msgnum of the cnt in list, which is NULL if there are none */
static void print_numbered_msg(const char *name, int msgnum,
			       const descr_ptr *list, long cnt)
{
  if (msgnum>cnt || msgnum<1 || list==NULL)
    dbgprintf("ILLEGAL MESSAGE");
  else {
    dbgprintf("(%s%d)",name,msgnum);
    if (!dbg_nomsg)
      print_msg(list[msgnum-1]);
  }
}


/* The question and its answer, from wherever the game keeps them */
static void print_question(int q)
{
  if (q<1 || q>num_question) return;
  if (question!=NULL) {
    dbgprintf("\nQ%d:%s\n",q,question[q-1]);
    dbgprintf("[A:%s]",answer[q-1]);
  } else if (quest_ptr!=NULL) {
    dbgprintf("\nQ%d: ",q);
    print_msg(quest_ptr[q-1]);
    dbgprintf("[A:");
    print_msg(ans_ptr[q-1]);
  }
}


/* Print an argument of type dtype (AGT_).  dval is its operand, which is
   not looked at if argkind says there is none.  Returns the number of
   operands used, 0 or 1. */
int argout(int dtype, int dval, int argkind)
{
  if (dtype&AGT_VAR) dtype=AGT_VAR;

  if (argkind==ARG_VARIABLE)
    dtype=AGT_VAR;
  if (argkind&ARG_IMPLIED) {
    if (dtype>=AGT_VAR && dtype!=AGT_NUM) 
      dbgprintf("ILL:");
    if (argkind==ARG_NOUN)
      print_special_obj("NOUN",LIVE_OBJ(noun));
    else 
      print_special_obj("OBJECT",LIVE_OBJ(object));
    return 0;
  }

  if (!interp_arg) 
    dbgprintf("%d",dval);
  else {
    if (dtype<AGT_VAR)
      print_item(dtype,dval);
    else if (dtype==AGT_VAR) {
      if (dval==-1) 
	print_tos();
      else if (print_index("Var",dval,maxvar))
	print_value(disasm_game->var[dval]);
    } else switch(dtype) 
      {
      case AGT_TIME:
	dbgprintf("%2d:%2d",dval/100,dval%100);break;
      case AGT_NUM:  /* Numeric */
        dbgprintf("%d",dval);break;
      case AGT_FLAG:  /* Flag */
	if (print_index("Flg",dval,maxflag))
	  print_value(disasm_game->flag[dval]);
	break;
      case AGT_ROOMFLAG: /* Roomflag */
        dbgprintf("RoomFlag%d",dval);break;
      case AGT_QUEST:  /* Question */
	print_question(dval);
	break;
      case AGT_MSG: /* Message */
	print_numbered_msg("Msg",dval,msg_ptr,last_message);
	break;
      case AGT_ERR: /* Standard message */
	print_numbered_msg("Std",dval,err_ptr,num_errmsg);
	break;
      case AGT_STR: /* String */
	if (dval<1 || dval>num_userstr || userstr==NULL)
	  dbgprintf("ILLEGAL STRING");
	else 
	  dbgprintf("\nStr%d:%s",dval,userstr[dval-1]);
	break;
      case AGT_CNT: /* Counter */
	if (print_index("Cnt",dval,maxcounter))
	  print_value(disasm_game->counter[dval]);
	break;
      case AGT_DIR: /* Direction */
	if (dval>=1 && dval<=NUM_DIRS+1)
	  dbgprintf("%s",exitname[dval-1]);
	else dbgprintf("ILL_DIR(%d)",dval);
	break;
      case AGT_SUB: /* Subroutine */
	dbgprintf("Subroutine %d",dval);break;
      case AGT_PIC: /* Picture */
      case AGT_PIX:
	dbgprintf("Picture #%d",dval);break;
      case AGT_FONT: /* Font */
	dbgprintf("Font #%d",dval);break;
      case AGT_SONG:  /* Song */
	dbgprintf("Song #%d",dval);break;
      case AGT_OBJFLAG: 
	dbgprintf("ObjFlag%d",dval);break;
      case AGT_OBJPROP: 
	dbgprintf("ObjProp%d",dval);break;
      case AGT_ATTR:
	if (dval<0 || dval>=NUM_ATTR) 
	  dbgprintf("UnkownAttr%d",dval);
	else 
	  dbgprintf("%s",attrlist[dval].name);
	break;
      case AGT_PROP:
	if (dval<0 || dval>=NUM_PROP)
	  dbgprintf("UnknownProp%d",dval);
	else 
	  dbgprintf("%s",proplist[dval].name);
	break;
      case AGT_EXIT:
	if (dval>=exitmsg_base) 
	  argout(AGT_MSG,dval-exitmsg_base,0);
	else 
	  argout(AGT_ROOM,dval,0);
	break;
      default:
	dbgprintf("?+%d",dval);
      }
  }
  return 1;
}


void debug_newline(integer opc, rbool first_nl)
{
  rbool early_nl;

  if (!dbg_nomsg) return;
  early_nl=(opc==ACT_PrintVariableMessage||opc==ACT_ChangeDescr||opc==ACT_PrintMessage||opc==ACT_Quote
	    ||(opc>=ACT_PrintMessageNoNL&&opc<=ACT_ErrStdMessage));
  if (early_nl==first_nl)
    debugout("\n");
}


/* Print the start of token opc at position ipc of a command: the position,
   then ILLEGAL and a newline, or the token's name marked ! if it ends the
   command or ? if it is a condition.  Returns the token's definition, or
   NULL if it is illegal.  agtout's listing and the runtime trace below
   both start each token with this. */
const opdef *disasm_op_start(int ipc, integer opc)
{
  const opdef *opdata;

  dbgprintf("  %2d:",ipc);
  opdata=get_opdef(opc);
  if (opdata==&illegal_def) {
    dbgprintf("ILLEGAL %d\n",opc);
    return NULL;
  }
  if (opc>=END_ACT) dbgprintf("!"); /* "Terminal" Actions */
  else if (opc<=MAX_COND) dbgprintf("?"); /* Condition */
  dbgprintf("%s",opdata->opcode);
  return opdata;
}


/* Print argument argnum (0 or 1) of token opc, whose definition is opdata,
   with argout(), and return the number of operands that used.
   RandomMessage's two are the first and last of a range, so the texts of
   just those are left out unless full_random is set. */
int disasm_arg(const opdef *opdata, integer opc, int optype, int argnum,
	       int dval, rbool full_random)
{
  rbool save_dbg_nomsg;
  int used;

  save_dbg_nomsg=dbg_nomsg;
  if (opc==ACT_RandomMessage && !full_random) dbg_nomsg=1;
  used=argout(argnum==0 ? opdata->arg1 : opdata->arg2, dval,
	      argnum==0 ? OPTYPE_ARG1(optype) : OPTYPE_ARG2(optype));
  dbg_nomsg=save_dbg_nomsg;
  return used;
}


void debug_cmd_out(int ipc,integer opc,int arg1,int arg2, int optype)
{
  int j;
  const opdef *opdata;

  opdata=disasm_op_start(ipc,opc);
  if (opdata!=NULL)
    for(j=0;j<opdata->argnum;j++) {
      dbgprintf("\t");
      disasm_arg(opdata,opc,optype,j,j==0 ? arg1 : arg2,0);
    }
  debug_newline(opc,1);
}


/* Print the head of command i, without a newline: CMD (or REDIR), the
   actor, and the words the command matches, a dummy verb replaced by its
   first synonym.  annotate is for agtout's listing: it first prints a
   NONCANONICAL HEADER line if the header's verb word isn't the verb's
   canonical one (then giving the verb's number after the word), and
   gives the numbers of the noun and object where the command names them. */
void cmd_head_out(int i, rbool annotate)
{
  int v, w, a;
  rbool noncanon; /* Header verb-code != verb-word */

  v=verb_code(command[i].verbcmd);
  w=command[i].verbcmd;
  noncanon=annotate && (w!=syntbl[auxsyn[v]]);
  if (noncanon && v!=0) {
    dbgprintf("NONCANONICAL HEADER:");
    dbgprintf("  %d:%s instead of %d:%s\n",w,dict[w],syntbl[auxsyn[v]],
	      dict[syntbl[auxsyn[v]]]);
  }
  if (v>=BASE_VERB && v<BASE_VERB+dummy_count() && syntbl[synlist[v]]!=0)
    w=syntbl[synlist[v]];  /* Replace dummy verbs with their first 
			      synonyms */
  if (command[i].actor>0) {
    dbgprintf("CMD %d: ",i);
    a=command[i].actor;
  } else {
    dbgprintf("REDIR: ");
    a=-command[i].actor;
  }

  if (a==2) 
    dbgprintf("anybody, ");
  else if (a>2) {
    char *name;
    name=objname(a);
    name[0]=toupper(name[0]);
    dbgprintf("%s, ",name);
    rfree(name);
  }

  /* Now the command to be matched */
  dbgprintf("%s", w==0 ? "any" : dict[w]);
  if (noncanon) dbgprintf("[%d]",v);
  dbgprintf(" ");
  if (command[i].noun_adj!=0)
    dbgprintf("%s ",gdict(command[i].noun_adj) );
  dbgprintf("%s",gdict(command[i].nouncmd));
  if (annotate && command[i].noun_obj!=0)
    dbgprintf("[%d]",command[i].noun_obj);
  dbgprintf(" %s ",(ver==3) ? gdict(command[i].prep) : "->");
  if (command[i].obj_adj!=0)
    dbgprintf("%s ",gdict(command[i].obj_adj) );
  dbgprintf("%s",gdict(command[i].objcmd) );
  if (annotate && command[i].obj_obj!=0)
    dbgprintf("[%d]",command[i].obj_obj);
}


void debug_head(int i)
{
  cmd_head_out(i,0);
  dbgprintf("\n");
}



