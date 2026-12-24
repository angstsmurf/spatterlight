/*  metacommand.c-- handles metacommand execution         */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                        */
/* This is part of the source for the AGiliTy             */

/* This contains the code for scanning and running metacommands.
   Note that while the code here deals with all of the flow-of-execution
   details, the code for executing individual tokens is actually
   in token.c (With a few exceptions for commands that impact
   the order of execution).  */


#include <assert.h>
#include <ctype.h>
#include <stdio.h>

#include "agility.h"
#include "interp.h"
#include "exec.h"


#define MAX_REDIR 50000L  /* Maximum number of redirects, to catch
			    infinite loops. If this is 0, allow infinitely
			    many */

#define MAX_SUBCALL 2047  /* Maximum number of subroutine calls.
			     If this is 0, no limit (except for the 
			     program's stack size). */


/* scan_metacommand and run_metacommand return a meta_result; see
   exec.h for what each value means. */


/* ====================================================================*/
/*  RUN METACOMMAND: The following are the routines used to execute */
/*   a single metacommand block.  run_metacommand is invoked by */
/*   scan_metacommand, which is further down in this file.  */
/* ====================================================================*/

/* ------------------------------------------------------------------- */
/*  TYPE CHECKING ROUTINES        */
/*  Routines used to do type checking for metacommands. */
/* ------------------------------------------------------------------- */


rbool argvalid(int argtype,int arg)
{
  if (argtype&AGT_VAR) {  /* We have a variable */
    /* First, verify that arg actually indexes a variable */
    if (arg<0 || arg>VAR_NUM) return 0;  /* Nope */ 

    if (argtype==AGT_VAR) return 1;  /* Pure variable; contents don't matter */

    /* Next, verify its contents, using the rest of this routine */
    arg=agt_var[arg];
    argtype&=~AGT_VAR;  /* Mask off AGT_VAR */
  } 

  if (argtype<AGT_NUM) {  /* The types that mix */
    if (tnoun(arg)) return (argtype&AGT_ITEM)!=0;
    if (troom(arg)) return (argtype&AGT_ROOM)!=0;
    if (arg==0) return (argtype&AGT_NONE)!=0;
    if (arg==LOC_PLAYER) return (argtype&AGT_SELF)!=0;
    if (tcreat(arg)) return (argtype&AGT_CREAT)!=0;
    if (arg==LOC_WORN) return (argtype&AGT_WORN)!=0;
    return 0;
  }
  else switch(argtype) 
    {
    case AGT_NUM:return 1;
    case AGT_DIR:return (arg>=1 && arg<=12);
    case AGT_FLAG:return (arg>=0 && arg<=FLAG_NUM);
    case AGT_CNT:return (arg>=0 && arg<=CNT_NUM);
    case AGT_QUEST:return (arg>=1 && arg<=MaxQuestion);
    case AGT_MSG:return (arg>=1 && arg<=last_message);
    case AGT_ERR:return (arg>=1 && arg<=NUM_ERR);
    case AGT_STR:return (arg>=1 && arg<=MAX_USTR);
    case AGT_SUB:return (arg>=1 && arg<=MAX_SUB);
    case AGT_PIC:return (arg>=1 && arg<=maxpict);
    case AGT_PIX:return (arg>=1 && arg<=maxpix);
    case AGT_FONT:return (arg>=1 && arg<=maxfont);
    case AGT_SONG:return (arg>=1 && arg<=maxsong);
    case AGT_ROOMFLAG:return (arg>=1 && arg<=32);
    case AGT_EXIT: return ( argvalid(AGT_ROOM|AGT_NONE,arg)
			    || argvalid(AGT_MSG,arg-exitmsg_base) 
			    || (arg<0 && agt_is_magx()) ); /* Treat as verb */
    case AGT_OBJFLAG: return (arg>=0 && arg<oflag_cnt); 
    case AGT_OBJPROP: return(arg>=0 && arg<oprop_cnt);
    case AGT_ATTR:  /* ATTR and PROP are type-checked elsewhere */
    case AGT_PROP:
      return 1;
    default:writeln("INTERNAL ERROR:Unrecognized type specifier.");
  }
  return 0;
}

/* <special> is set true for NOUN, OBJECT, NAME variables that are 0 */
/* (In this case, some error handling is suppressed) */

static rbool argfix(int argtype, int *arg, int optype, rbool *special)
{
  *special=0;
  switch(optype) 
    {
    case ARG_DIRECT:break;
    case ARG_VARIABLE:
      if (*arg==-1) { /* Top-of-stack */
	*arg=pop_expr_stack();
	break;
      }
      if (!argvalid(AGT_VAR,*arg)) return 0;
      *arg=(int)agt_var[*arg];
      break;
    case ARG_NOUN: *arg=dobj; *special=(dobj==0); break;
    case ARG_OBJECT: *arg=iobj; *special=(iobj==0); break;
    default: rprintf("Internal error: Invalid optype.");
      return 0;
  }
  if (!(optype&ARG_IMPLIED)) { 
    /* i.e. we have direct or variable type */
    /* The noun and object types below are useless for direct use,
       but may be useful when used as values of variables. */
    if (argtype<AGT_VAR) {
      if (*arg==-1) /* NAME */
	{*arg=actor; *special=(actor==0);}
      else if (*arg==-2) /* NOUN */
	{*arg=dobj; *special=(dobj==0);}
      else if (*arg==-3) /* OBJECT */
	{*arg=iobj; *special=(iobj==0);}
    }
  }
  return argvalid(argtype,*arg);
}


/* These are handled in the order ARG2 then ARG1 so that 
   top-of-stack references will pop the stack in that order
   (so that the push-order will corrospond to the argument order) */   
/* <grammer_arg> is true if "bad" argument is NOUN/OBJECT/etc. and
   is 0. */
static rbool argok(const opdef *opdata,int *arg1,int *arg2, int optype,
		 rbool *grammer_arg)
{
  if ( (opdata->argnum)>1 && !argfix(opdata->arg2,arg2,OPTYPE_ARG2(optype),grammer_arg) )
    return 0;
  if ( (opdata->argnum)>0 && !argfix(opdata->arg1,arg1,OPTYPE_ARG1(optype),grammer_arg) )
    return 0;
  return 1;
}

/* ------------------------------------------------------------------- */
/*  INSTRUCTION DECODING ROUTINES  */
/*  Routines for decoding opcodes and their arguments */
/* ------------------------------------------------------------------- */

static int decode_instr(op_rec *oprec, const integer *data, int maxleng)
{
  integer opc;
  int optype;
  int leng;
  rbool special_arg1;  /* Is the first argument a special 0-length argument? */

  oprec->negate=oprec->failmsg=oprec->disambig=0;
  oprec->errmsg=NULL;
  oprec->op=-1;
  oprec->opdata=&illegal_def;
  oprec->argcnt=0;
  oprec->endor=1; 

  special_arg1=0;

  if (maxleng<=0) {
    oprec->errmsg="GAME ERROR: Unexpected end of token sequence.";
    return 1;
  }
  opc=data[0];
  if (opc<0) {
    oprec->errmsg="GAME ERROR: Negative token found.";
    return 1;
  }
  oprec->optype=optype=OP_TYPE(opc); /* Split op into operand proper and optype */
  oprec->op=opc=OP_CODE(opc);
  oprec->opdata=get_opdef(opc);

  if (oprec->opdata==&illegal_def) {
    if (opc<START_ACT)
      oprec->errmsg="GAME ERROR: Illegal condition token encountered.";
    else
      oprec->errmsg="GAME ERROR: Illegal action token encountered.";
    return 1;
  }

  if (opc<START_ACT) oprec->endor=0; /* Conditional tokens don't end OR block */

  /* Recall that oprec->disambig is initialized to 0 */
  switch(opc) 
    {
    case COND_VariableChance: case COND_Chance: case COND_PromptForYES:
    case COND_PromptForNO:
      oprec->disambig=1; break; /* YesNo and Chance */
    case ACT_WinGame: case ACT_EndGame:  
      oprec->disambig=1; break; /* WinGame, EndGame */

    case ACT_DoSubroutine: case ACT_Return:
    case ACT_RedirectTo: case ACT_SetDisambigPriority:
    case ACT_AND:
    case ACT_Goto: case ACT_OnFailGoto:
    case ACT_EndDisambig:
    case ACT_XRedirect:
      break;   /* Accept default of 0: these tokens don' trigger disambig */

    case ACT_PushStack: case ACT_AddStack: case ACT_SubStack:
    case ACT_MultStack: case ACT_DivStack:
    case ACT_ModStack: case ACT_DupStack: case ACT_DiscardStack:
    case ACT_PushProp: case ACT_PushObjProp:
      oprec->endor=0;
      break;  /* Operations that only affect the stack don't 
		 stop disambiguation, either. They also
		 don't mark the end of an OR block */

    default: 
      /* Aside from the above exceptions, all actions will stop
	 disambiguation (with success) and all conditions will let it
	 continue. */
      oprec->disambig=(opc>=START_ACT && opc<WIN_ACT);
    }

  if (opc>=ACT_FailMessage && opc<=ACT_ErrStdMessage)  /* FailMessage group */
    oprec->failmsg=1;

  leng=oprec->opdata->argnum+1;
  if (optype!=0) { /* Correct leng for NOUN and OBJECT args */
    special_arg1= (OPTYPE_ARG1(optype)&ARG_IMPLIED)!=0;
    leng-= special_arg1 + ((OPTYPE_ARG2(optype)&ARG_IMPLIED)!=0);
    if (leng<1) {
      oprec->errmsg="GAME ERROR: Token list corrupted.";
      return 1;
    }
  }
  if (leng>maxleng) {
    oprec->errmsg="GAME ERROR: Unexpected end of token sequence";
    return 1;
  }

  if (opc==COND_NOT) {
    leng=1+decode_instr(oprec,data+1,maxleng-1);
    oprec->negate=!oprec->negate;
    return leng;
  }
  oprec->argcnt=leng-1;
  oprec->arg1=oprec->arg2=0;
  if (leng>=2) {
    if (special_arg1) {
      assert(leng==2);
      oprec->arg2=data[1]; 
      oprec->arg1=0;
    } else oprec->arg1=data[1];
  }
  if (leng>=3) oprec->arg2=data[2];
  if (leng>=4) writeln("INTERNAL ERROR: Too many token arguments.");
  return leng;
}


/* The trace argument of the scan_metacommand that is running */
static rbool scan_trace=1;

/* Is metacommand execution being traced? */
static rbool tracing(void)
{
  return DEBUG_AGT_CMD && scan_trace;
}

/* decode_args checks and decodes the arguments to metacommand tokens */
/* Returns false on an error */
static rbool decode_args(int ipc,op_rec *oprec)
{
  rbool grammer_arg; /* Have NOUN/OBJECT that is 0 and so failed argok tests */

  if (oprec->errmsg!=NULL) {
    if (!PURE_ERROR)
      writeln(oprec->errmsg);
    return 0;
  }
  if (tracing()) {
    if (oprec->negate) { /* Output NOT */
      debug_cmd_out(ipc,COND_NOT,0,0,0);
      ipc++;
    }
  }

  if (tracing())
    debug_cmd_out(ipc,oprec->op,oprec->arg1,oprec->arg2,oprec->optype);
  
  /* This checks and translates the arguments */
  if (!argok(oprec->opdata,&(oprec->arg1),&(oprec->arg2),
	     oprec->optype,&grammer_arg)) {
    /* Don't report errors for null NOUN/OBJECT/ACTOR arguments
       used in conditional tokens */
    if (grammer_arg && oprec->op<=MAX_COND)
      return 0;
    if (!PURE_ERROR) {
      if (tracing()) debugout("\n");
      writeln("GAME ERROR: Invalid argument to metacommand token.");  
    }
    return 0;
  }
  return 1;
}




/* ------------------------------------------------------------------- */
/*  Subroutine Call Stack routines                                     */
/* ------------------------------------------------------------------- */
/* A subroutine call is pushed in two halves and popped in two, because
   its state belongs to two routines: run_metacommand knows where it was
   in its command, scan_metacommand which grammar it was matching.
   scan_metacommand treats a call much like RedirectTo.

    run_metacommand hits a DoSubroutine token and does push_subcall,
      saving cnum, ip, fail_addr and the subroutine id, and returns
      META_SUBCALL to scan_metacommand.
    scan_metacommand saves its grammar in the same entry with
      push_subcall_grammar and starts scanning SUBROUTINEnn, nn the id
      from the entry.

    Many tokens are executed.

    run_metacommand hits Return.  It returns META_RETURN.
    scan_metacommand runs pop_subcall_grammar, which restores the
      caller's grammar and command number, and backs up one command so
      that the caller's command runs again.
    run_metacommand is told that it is resuming, and pops the rest (ip
      and fail_addr) with pop_subcall.
    Things continue as usual.
    */



typedef struct {
    /* run_metacommand state */
  short cnum, ip, failaddr;
  integer subid;  /* The subroutine called: 1 for SUBROUTINE1 */
    /* scan_metacommand state */
  integer mactor, mdobj, miobj;
  word mprep;
  short vcode;
    /* Global state (is this really saved?) */
  short vb;
  word prep;
} subcall_rec;


static subcall_rec *substack=NULL;
static short subcnt=0;
static short subsize=0;


/* Empty the stack, as each scan starts. */
static void clear_subcalls(void)
{
  rfree(substack); subcnt=0; subsize=0;
}


static rbool push_subcall(int cnum, int ipc, int failaddr, integer subid)
{
  subcall_rec *newstack;

  if (MAX_SUBCALL!=0 && ++subcnt>MAX_SUBCALL)
    return 0;
  if (subcnt>subsize) {
    newstack=rrealloc_try(substack,(subsize+5)*sizeof(subcall_rec));
    if (newstack==NULL) /* out of memory */
      return 0;
    subsize+=5;
    substack=newstack;
  }
  substack[subcnt-1].cnum=cnum;
  substack[subcnt-1].ip=ipc;
  substack[subcnt-1].failaddr=failaddr;
  substack[subcnt-1].subid=subid;
  return 1;
}


/* pop_subcall_grammar is called before this */
static void pop_subcall(int *rcnum, int *rip, int *rfailaddr)
{
  assert(*rcnum==substack[subcnt-1].cnum); 
  /* *rcnum=substack[subcnt-1].cnum; */
  *rip=substack[subcnt-1].ip;  
  *rfailaddr=substack[subcnt-1].failaddr;
  subcnt--;
}

/* Where scan_metacommand is: the grammar it matches commands against
   (the m_<word>s, which have no *neccessary* connection to dobj, iobj,
   etc.), and the commands it is scanning. */
typedef struct {
  integer actor;
  int vcode;
  integer dobj;
  word prep;
  integer iobj;
  word verb;          /* syntbl[auxsyn[vcode]] */
  int i;              /* The command being looked at */
  int end;            /* One past the last command to look at */
  rbool any_scan;     /* Scanning ANY commands (see classic_redirect_obj) */
  long redirect_count;  /* This is a safety measure: this keeps track of
			   how many redirections have occured on a single
			   turn, and if there are "too many" it will issue
			   an error message and stop. This is to prevent the
			   system from getting into a redirection loop. The
			   number should be set high enough not to prevent
			   deliberate loops, however. */
  redir_kind *redirected;    /* See scan_metacommand */
} scan_state;


/* This is called after push_subcall */
static void push_subcall_grammar(const scan_state *sc)
{
 /* run_metacommand should already have pushed cnum on the stack */
  substack[subcnt-1].vb=vb;
  substack[subcnt-1].prep=prep;
  substack[subcnt-1].mactor=sc->actor;
  substack[subcnt-1].vcode=sc->vcode;
  substack[subcnt-1].mdobj=sc->dobj;
  substack[subcnt-1].mprep=sc->prep;
  substack[subcnt-1].miobj=sc->iobj;
}

/* Return false if something goes wrong-- such as stack underflow. */
/* This is called *before* pop_subcall; sc->i is the caller's command */
static rbool pop_subcall_grammar(scan_state *sc)
{
  if (subcnt==0) return 0;
  vb=substack[subcnt-1].vb;
  prep=substack[subcnt-1].prep;
  sc->i=substack[subcnt-1].cnum;
  sc->actor=substack[subcnt-1].mactor;
  sc->vcode=substack[subcnt-1].vcode;
  sc->dobj=substack[subcnt-1].mdobj;
  sc->prep=substack[subcnt-1].mprep;
  sc->iobj=substack[subcnt-1].miobj;
  return 1;
}




/* ------------------------------------------------------------------- */
/*  Run Metacommand                                                    */
/* ------------------------------------------------------------------- */

/* A fail_addr past the end of any command: failing falls off the end */
#define FAIL_TO_END 32000

/* Where run_metacommand is in an OR group */
typedef struct {
  rbool orflag;    /* Are we in an OR group? */
  rbool ortrue;    /* Is current OR group true? */
  rbool blocktrue; /* Is current block w/in OR true? */
} or_state;

/* Fold the last token's *fail into the OR group, as token tok starts */
static void or_update(or_state *ors, const op_rec *tok, rbool *fail)
{
  if (tok->op==COND_OR) {
    if (!ors->orflag) { /* First OR; set things up */
      ors->orflag=1;
      ors->ortrue=0;      
      ors->blocktrue=1; 
    }
    ors->blocktrue=ors->blocktrue && !*fail; /* Was the previous token true? */
    *fail=0;
    ors->ortrue=ors->ortrue||ors->blocktrue;  /* OR in last block */
    ors->blocktrue=1;  /* New block starts out true. */     
  }
  else if (ors->orflag) {  /* we're in the middle of a block */
    ors->blocktrue=ors->blocktrue&&!*fail;  /* Add in previous token */
    *fail=0;
    if (tok->endor) {  /* i.e. not a conditional token */
      ors->orflag=0;                  /* End of OR block */
      ors->ortrue=ors->ortrue||ors->blocktrue;  /* OR in last block */
      *fail=!ors->ortrue;  /* Success of whole group */
    }
  }
}

/* A Fail... token reached after a failure, in disambiguation: FailMessage
   counts as an action token; ErrMessage and ErrStdMessage set the
   disambiguation score and end the turn. */
static meta_result disambig_failmsg(int oip, op_rec *tok)
{
  if (tok->op==ACT_ErrMessage || tok->op==ACT_ErrStdMessage) {
    if (decode_args(oip,tok))
      disambig_score=tok->arg1;
    return META_END_TURN;
  }
  return META_DISAMBIG_HIT;
}

/* What special_token tells run_metacommand to do */
typedef enum {
  SPECIAL_NONE,  /* Not one of them: run the token as usual */
  SPECIAL_NEXT,  /* Go on to the next token */
  SPECIAL_EXIT   /* Return *result */
} special_result;

/* The tokens run_metacommand handles itself: OR, DoSubroutine, Return,
   Goto and OnFailGoto.  ipc is where the next token starts. */
static special_result special_token(const op_rec *tok, int cnum, int *ipc,
				    int *fail_addr, meta_result *result)
{
  switch(tok->op) {
  case COND_OR:
    if (tracing()) debug_newline(tok->op,0);
    return SPECIAL_NEXT; /* OR: skip further processing */
  case ACT_DoSubroutine:
    if (!push_subcall(cnum,*ipc,*fail_addr,tok->arg1)) {
      writeln("GAME ERROR: Subroutine stack overflow.");
      *result=META_END_TURN;
      return SPECIAL_EXIT;
    }
    if (tracing()) debugout("--> Call\n");
    *result=META_SUBCALL;
    return SPECIAL_EXIT;
  case ACT_Return:
    if (tracing()) debugout("--> Return\n");
    *result=META_RETURN;
    return SPECIAL_EXIT;
  case ACT_Goto:
    *ipc=tok->arg1;
    if (tracing()) debugout("\n");
    return SPECIAL_NEXT;
  case ACT_OnFailGoto:
    *fail_addr=tok->arg1;
    if (tracing()) debugout("\n");
    return SPECIAL_NEXT;
  default:
    return SPECIAL_NONE;
  }
}

static meta_result run_metacommand(int cnum, rbool resuming,
				   int *redir_offset)
/* cnum=command number to run. */
/* resuming=take it up again after the subroutine it called. */
/* *redir_offset=offset of redirect header, if we exit with redirection. */
/* Returns a meta_result (exec.h). */
{
  int ipc, oip;  /* ipc=Instruction pointer, oip=Old instruction pointer */
  int fail_addr;  /* What address to jump to on failure */
  rbool fail;    /* Last token was a conditional token that failed */
  or_state ors;
  op_rec currop;          /* Information on the current token and its args */
  meta_result result;
  
  fail_addr=FAIL_TO_END; /* Fall off the end when we fail */
  fail=0;
  ipc=0;
  ors.orflag=ors.blocktrue=ors.ortrue=0;
  *redir_offset=1;  /* Default: This is what RedirectTo does.
		       Only XRedirect can send a different value */

  if (resuming)  /* finish up Return from subroutine */
    pop_subcall(&cnum,&ipc,&fail_addr);

  if (tracing()) {
    debug_head(cnum);
    if (resuming) debugout("   (Resuming after subroutine)\n");
  }

  /* ==========  Main Loop ================= */
  while(ipc<command[cnum].cmdsize) {

    oip=ipc;
    ipc+=decode_instr(&currop,command[cnum].data+ipc,command[cnum].cmdsize-ipc);

    /* -------  OR Logic --------------- */
    or_update(&ors,&currop,&fail);

    /* ------------  FAILMESSAGE handling ------------- */
    if (currop.failmsg) {  /* Is the current token a Fail... token? */
      if (!fail) continue;  /* Skip it; look at next instruction */
      if (do_disambig) return disambig_failmsg(oip,&currop);
      /* Then run the failmessage, skipping the following step... */
    } 
    /* -------- Failure routines -------------------- */
    else if (fail) {  /* ... and not failmessage */
      /* consequences of failure */
      fail=0;  /* In case fail_addr doesn't point off the edge of the world */
      ipc=fail_addr;
      fail_addr=FAIL_TO_END; /* Reset fail_addr */
      continue; /* Usually fail_addr will fall off the end, causing this to
		   return META_NEXT */
    }

    /* - Finish decoding arguments and print out debugging message - */
    if (!decode_args(oip,&currop)) {
      if (currop.op<START_ACT) fail=currop.negate ? 0 : 1;
      continue;
      /* return META_END_TURN;*/
    }

    /* -------- Commands that need to be handled specially -------------- */
    switch(special_token(&currop,cnum,&ipc,&fail_addr,&result)) {
    case SPECIAL_NEXT: continue;
    case SPECIAL_EXIT: return result;
    case SPECIAL_NONE: break;
    }

    if (currop.op==ACT_XRedirect)
      *redir_offset=currop.arg1;

    /* ---------- Disambiguation Success -------------- */
    if (do_disambig && currop.disambig) {
      if (tracing()) debugout("==> ACTION\n");
      return META_DISAMBIG_HIT;
    }

    /* ---------- Run normal metacommands -------------- */
    switch(exec_instr(&currop,&result)) 
      {
      case INSTR_OK:  /* Normal action token or successful conditional token */
	if (tracing()) debug_newline(currop.op,0);
	continue;
      case INSTR_FAIL: /* Conditional token: fail */
	if (tracing()) {
	  if (ors.orflag) debugout("  (-->FAIL)\n");
	  else debugout("--->FAIL\n");
	}
	fail=1;
	continue;
      case INSTR_STOP: /* Return explicit value */
	if (tracing()) {
	  if (result==META_REDIRECT) debugout("-->Redirect\n");
	  else debugout("==> END\n");
	}
	return result;
      }
  }
  return META_NEXT;
}



/* ====================================================================*/
/*  SCAN METACOMMAND: These are the routines that scan through the  */
/*    metacommand headers and find the appropriate ones to execute */
/*    Redirection is also handled at this level  */
/* ====================================================================*/


/* ------------------------------------------------------------------- */
/*  Support routines for extracting object information */
/* ------------------------------------------------------------------- */

/* For $ strings. Returns object number if there is one, or negative
   the dictionary index. 
   This is used by the metacommand redirection routines */

static integer expand_redirect(word w)
{
  assert(w!=-1);  /* <*NONE*> object shouldn't make it this far */
  if (w==0) return -w;
  if (w==ext_code[wdverb]) return -syntbl[auxsyn[vb]];
  if (w==ext_code[wdnoun]) return dobj;
  if (w==ext_code[wdobject]) return iobj;
  if (w==ext_code[wdname]) return actor; 
  if (w==ext_code[wdadjective]) return -it_adj(dobj);
  if (w==ext_code[wdprep]) return -prep;
  return -w;
}


static int extract_actor(int actnum)
{
  if (actnum<0) actnum=-actnum;  /* Erase redirection stuff */
  if (tcreat(actnum)) return actnum;
  else return 0;
}

/* Basically, we need to find an object with a matching noun
   and adj to our choice. */
static int extract_obj(word name, word adj)
{
  int i,obj;

  /* We just take the first one. We split this into separate noun and
   creature loops for performance reaons */

  if (name==-1) /* <*NONE*> */
    return 0;

  obj=expand_redirect(name);
  adj=it_name(expand_redirect(adj));

  if (obj>0) {  /* $noun$, $object$, or $name$ */
    if (adj==0 || adj==it_adj(obj))
      return obj; /* We're done */
    name=it_name(obj);
  } else 
    name=-obj;

  if (adj==0) return -name;  /* Adjectives required for CLASS redirect */
  nounloop(i) 
    if (noun[i].name==name && noun[i].adj==adj) return i+first_noun;
  creatloop(i)
    if (creature[i].name==name && creature[i].adj==adj)
      return i+first_creat;
  /* Hmm... just hope it's an internal noun. */
  writeln("GAME ERROR: Redirect statement with bad object name.");   
  return -name;
}


/* ------------------------------------------------------------------- */
/*  Redirection Routines     */
/* ------------------------------------------------------------------- */


/* 'real_obj' below is the dobj_obj/iobj_obj field; it takes
   precedence over anything else if it is nonzero. 
   It represents an *explicitly* declared object in
   the header */

static void fix_objnum(integer *objnum, word match, 
		       int real_obj,
		       int who, int dob, int iob)
{
  if (real_obj) *objnum=real_obj; 
  else if (match==ext_code[wdobject]) *objnum=iob;
  else if (match==ext_code[wdnoun]) *objnum=dob;
  else if (match==ext_code[wdname]) *objnum=who;
}

/* Returns TRUE if we changed *objrec, FALSE otherwise */
/*  (This is needed for memory allocation purposes) */
static rbool fix_objrec(parse_rec **objrec, word match, 
		       int real_obj,
		       parse_rec *actrec, parse_rec *dobjrec, 
		       parse_rec *iobjrec)
{
  if (real_obj) *objrec=make_parserec(real_obj,NULL);
  else if (match==ext_code[wdobject]) *objrec=copy_parserec(iobjrec);
  else if (match==ext_code[wdnoun]) *objrec=copy_parserec(dobjrec);
  else if (match==ext_code[wdname]) *objrec=copy_parserec(actrec);
  else return 0; /* *objrec unchanged */

  return 1;  /* *objrec changed */
}

/* Classic AGT (before 1.5) redirects by words: the redirected verb,
   noun and object words replace the player's, and the built-in verb
   that runs afterwards looks the noun word up again (AGT 1.7
   ReDirectTo, then Check_If_Here/Execute_cmd via Noun_Number).
   Noun_Number keeps the player's own object when there is one, so this
   only matters when the player named no object or a number (Space
   Mule's "push 4" -> "read console").  The ANY pass redirects copies of
   the words, so it never changes the player's objects.  Take a visible
   noun or creature with the header's name, else the first one.  Returns
   0 when the old object stays.  any_scan: the scan began as an ANY
   scan (scan_metacommand with vcode 0). */
static int classic_redirect_obj(word w, int oldobj, rbool any_scan)
{
  int i, first;

  if (!agt_pre_15() || w<=0 || oldobj!=0 || any_scan) return 0;
  if (w==ext_code[wdverb] || w==ext_code[wdnoun] || w==ext_code[wdobject]
      || w==ext_code[wdname] || w==ext_code[wdadjective]
      || w==ext_code[wdprep])
    return 0;
  first=0;
  nounloop(i)
    if (noun[i].name==w) {
      if (visible(i+first_noun)) return i+first_noun;
      if (!first) first=i+first_noun;
    }
  creatloop(i)
    if (creature[i].name==w) {
      if (visible(i+first_creat)) return i+first_creat;
      if (!first) first=i+first_creat;
    }
  return first;
}

static void objcode_fix(const cmd_rec *cmd, rbool any_scan)
/* For $ strings. Fixes object redirection if neccessary */
{
  int actorword;
  word nounword, objword;
  int dobj_obj, iobj_obj;
  int savedobj, saveactor;  
  parse_rec *savedrec, *saveactrec, *saveirec;
  rbool achange, dchange, ichange; /* Did the given _rec ptr change? */

  /* dobj_obj/iobj_obj take precedence over anything else */
  actorword=cmd->actor;  nounword=cmd->nouncmd;  objword=cmd->objcmd;
  dobj_obj=cmd->noun_obj; iobj_obj=cmd->obj_obj;
  if (!dobj_obj) dobj_obj=classic_redirect_obj(nounword,dobj,any_scan);
  if (!iobj_obj) iobj_obj=classic_redirect_obj(objword,iobj,any_scan);

  /* Make temporary copies of things for when more than one thing is
     being shuffled around; we don't need to save iobj since
     it's processed last */
  saveactor=actor; saveactrec=actor_rec;
  savedobj=dobj; savedrec=dobj_rec;
  saveirec=iobj_rec; /* Saved only so it can be freed */

  /* Fix object numbers... */
  fix_objnum(&actor,actorword,0,saveactor,savedobj,iobj);
  fix_objnum(&dobj,nounword,dobj_obj,saveactor,savedobj,iobj);
  fix_objnum(&iobj,objword,iobj_obj,saveactor,savedobj,iobj);

  /* ... and records */
  achange=fix_objrec(&actor_rec,actorword,0,saveactrec,savedrec,iobj_rec);
  dchange=fix_objrec(&dobj_rec,nounword,dobj_obj,saveactrec,savedrec,iobj_rec);
  ichange=fix_objrec(&iobj_rec,objword,iobj_obj,saveactrec,savedrec,iobj_rec);

  /* Free up whatever needs freeing */
  if (achange) rfree(saveactrec);
  if (dchange) rfree(savedrec);
  if (ichange) rfree(saveirec);
}


/* Redirection is very superficial-- normally all it does is */
/* change the matching pattern, not the underlying objects */
/* The one exception is when we use the special redirection tokens */
/* NOUN or OBJECT */

/* Sets sc's grammar from the header cmd.  The verb is the exception: the
   command's own, vb, changes along with it, and so may dobj and iobj. */
static void redirect_exec(const cmd_rec *cmd, scan_state *sc)
{
  sc->actor=extract_actor(cmd->actor);
  sc->vcode=verb_code(it_name(expand_redirect(cmd->verbcmd)));
  vb=sc->vcode;
  sc->dobj=extract_obj(cmd->nouncmd,cmd->noun_adj);  
  if (cmd->prep==-1)
    sc->prep=0;
  else 
    sc->prep=it_name(expand_redirect(cmd->prep)); 
  sc->iobj=extract_obj(cmd->objcmd,cmd->obj_adj);
  
  /* This shuffles the _real_ objects if $noun$ forms are being
     used */
  objcode_fix(cmd,sc->any_scan);
}




/* ------------------------------------------------------------------- */
/*  Scan Metacommand and the matching function it uses                 */
/* ------------------------------------------------------------------- */

/* This is used to match the elements of metacommand trigger patterns */
/* Sees if w2 matches COMMMAND pattern word w1; w1==0 corresponds to ANY */
#define cmatch(w1,w2) ((w1)==0 || (w1)==(w2) || ((w1)==-1 && (w2)==0))

/* The creature an actor stands for: creat_fix[] makes duplicate creatures
   one.  Anything else (2 for EVERYBODY, -1 for a REDIRECT data line)
   stands for itself, rather than indexing creat_fix out of bounds. */
static integer actor_class(integer who)
{
  return tcreat(who) ? creat_fix[who-first_creat] : who;
}

static rbool cm_actor(int actnum,int who)
     /* cmd: actnum,  player entry: actor */
{
  if (!agt_is_magx()) return 1; /* Bit of AGT brain-deadness. */
  if (actnum==CMD_ACTOR_PLAYER) return who==0;
  if (tcreat(actnum))
    return actor_class(who)==actor_class(actnum);
  if (actnum==CMD_ACTOR_ANYBODY) return (who!=0);
  return (who==0);
}


/* Check that the explicit object matches */
static rbool cm_x_obj(int x_obj,int real_obj)
{
  if (x_obj==0) return 1; /* No explicit object; automatically match. */
  /* Explicit object case */
  /* In this case, we match against the _real_ object */
  /* However, we also require a "normal" match */
  do {
    if (x_obj==real_obj) return 1;
    real_obj=it_class(real_obj);
  } while (real_obj!=0);
  return 0;
}

/* Does [obj] match <adj> <noun> [x_obj]? */
/*  --[obj] must match up with <adj> <noun> */
/*  --If x_obj(the explicit object) is defined, it must match with
      the "real" object-- that is, the global dobj or iobj value. */
static rbool cm_obj(word name, word adj, int x_obj, int obj, int real_obj)
{
  if (name==-1) return (obj==0); /* <NONE> */

  if (x_obj && !cm_x_obj(x_obj,real_obj)) return 0;
  
  /* (Note that ANY does not match ALL) */
  if (obj==-ext_code[wall])
    return(name==ext_code[wall] && adj==0);
  
  do {  /* Work our way up the class hierarchy */
    if (cmatch(name,it_name(obj)) && cmatch(adj,it_adj(obj)))
      return 1;
    obj=it_class(obj);
  } while(obj!=0);
 
  return 0;
}



static void scan_dbg(int vcode)
{
  char buff[220];
  word w;

  if (vcode>=BASE_VERB && vcode<BASE_VERB+DUMB_VERB
      && syntbl[synlist[vcode]]!=0) 
    w=syntbl[synlist[vcode]];
  else w=syntbl[auxsyn[vcode]];

  if (strlen(dict[w])>200) return;  /* Just in case... */
  snprintf(buff,sizeof(buff),"+++++Scanning %s\n",dict[w]);
  debugout(buff);
}

#define not_any(n,a) (n!=0 || a!=0)

/* This returns true if we redirect from VERB OBJ {PREP OBJ}
   to something that has fewer objects or no (explicit) preposition.
   This is less perfect than I would like since there is currently 
   no way of distinguishing between ANY and an empty slot unless
   the new "NOMATCH" extension is used. */

static rbool redir_narrows_grammar(cmd_rec *cmd1, cmd_rec *cmd2)
{
  /* Check inward from obj to prep to noun; if in any of these
     fields cmd2 has ANY and cmd1 doesn't, return 1. 
     Stop as soon as we find a non-ANY field in either one. */

  /* If we *are* using the new extension, we can just use that info */
  if (cmd2->objcmd==-1) {
    if (cmd1->objcmd!=-1) return 1;
    if (cmd2->prep==-1) {
      if (cmd1->prep!=-1) return 1;
      if (cmd2->nouncmd==-1 && cmd1->nouncmd!=-1) return 1;
    }
  }
  if (nomatch_aware) return 0; /* If we are using nomatch, don't need
				  to go through the rest of this nonsense. */

  if (not_any(cmd2->objcmd,cmd2->obj_adj)) return 0;
  if (not_any(cmd1->objcmd,cmd1->obj_adj)) return 1;
  
  if (cmd2->prep!=0) return 0;
  if (cmd1->prep!=0) return 1;

  if (not_any(cmd2->nouncmd,cmd2->noun_adj)) return 0;
  if (not_any(cmd1->nouncmd,cmd1->noun_adj)) return 1;

  return 0; /* They are both all ANY. */
}



static rbool cm_command(cmd_rec *cmd,
		       integer m_actor, int m_verb,
		       integer m_dobj, word m_prep, integer m_iobj)
{
  if (cmd->verbcmd==0) { /* ANY */
    if (cmd->actor==0 && agt_is_magx())
      return (m_verb==0); /* ANY command: rest of line ignored */
    /* Else ANY matchs; go on to test other things. */
  } else 
    if (cmd->verbcmd!=m_verb) return 0;
  
  return 
    cm_actor(cmd->actor,m_actor)
    && cm_obj(cmd->nouncmd,cmd->noun_adj,cmd->noun_obj,m_dobj,dobj) 
    && cmatch(cmd->prep,m_prep)
    && cm_obj(cmd->objcmd,cmd->obj_adj,cmd->obj_obj,m_iobj,iobj);
}



static void scan_for_actor(integer m_actor, int *start, int *end)
{
  int i;

  assert(m_actor!=0);

  if (agt_is_magx()) {
    if (start!=NULL) *start=verbptr[DIR_ADDR_CODE];
    *end=verbend[DIR_ADDR_CODE];
    return;
  }
  /* verbend[] is one past the last command, so scan from verbend-1
     down to verbptr inclusive; *end is exclusive. */
  for(i=verbend[DIR_ADDR_CODE]-1;i>=verbptr[DIR_ADDR_CODE];i--)
    if (actor_class(command[i].actor)==actor_class(m_actor))
      break;
  *end=i+1;

  if (start==NULL) return;

  for(i=verbptr[DIR_ADDR_CODE];i<*end;i++) 
    if (actor_class(command[i].actor)==actor_class(m_actor)) 
      break;
  *start=i;
}


/* The verb word the scan matches against */
static void set_scan_verb(scan_state *sc)
{
  sc->verb=syntbl[auxsyn[sc->vcode]];
}

/* Set the scan range from (actor, vcode), and the verb word.  The end
   always; the start, in sc->i, only with from_top. */
static void set_scan_range(scan_state *sc, rbool from_top)
{
  set_scan_verb(sc);
  if (sc->actor==0) {
    if (from_top) sc->i=verbptr[sc->vcode];
    sc->end=verbend[sc->vcode];
  } else
    scan_for_actor(sc->actor,from_top ? &sc->i : NULL,&sc->end);
}


/* -------- REDIRECTION  ------------ */
/* This handles RedirectTo tokens: the header redir_offset on from the
   command that ran gives the new grammar.  Returns 0 to stop scanning,
   with *result what scan_metacommand returns. */
static rbool scan_redirect(scan_state *sc, int redir_offset,
			   meta_result *result)
{
  int oldi;

  oldi=sc->i;
  sc->i+=redir_offset;
  if (sc->i==last_cmd || command[sc->i].actor>0) {
    if (!PURE_ERROR) writeln("GAME ERROR: Invalid REDIRECT token.");
    *result=META_END_TURN;
    return 0;
  }
  if (MAX_REDIR!=0 && ++sc->redirect_count>MAX_REDIR) {
    if (!PURE_ERROR) writeln("GAME ERROR: Infinite REDIRECT loop.");
    /* The original runtimes hang here (Quest for the Black
       Pearl, ATTACK SMYTHE with no doctor about: its command 130
       redirects ATTACK DOCTOR to itself).  The commands have had
       their say; leave the turn to the built-in verb rather
       than end it without a word. */
    *result=META_NEXT;
    return 0;
  }
  if (tracing()) {
    debugout("   ==>");
    debug_head(sc->i);
  }

  /* REDIRECT :If we do a redirect from a broader grammar to a
     narrower grammer, it will be noted so that certain types
     of grammer checking can be disabled. */
  if (sc->redirected!=NULL) {
    if (*sc->redirected!=REDIR_NARROWED
	&& redir_narrows_grammar(&command[oldi],&command[sc->i]))
      *sc->redirected=REDIR_NARROWED;

    if (*sc->redirected==REDIR_NONE) *sc->redirected=REDIR_ANY;
  }

  /* REDIRECT: Do the actual redirection, building the new command
     header and shuffling around nouns and verbs as 
     neccessary */
  redirect_exec(&command[sc->i],sc);

  /* REDIRECT: Start scanning again from the beginning.  So when i is
     incremented, we start back at the correct start: i.e.  we start
     scanning again from the beginning. It's even possible to use
     REDIRECT to run verb commands from an AFTER command, although it
     precludes other AFTER commands from running. */
  if (mars_fix) /* In MARS, we *don't* go back to the top */
    set_scan_verb(sc);
  else {
    set_scan_range(sc,1);
    sc->i--; /* Back up one so that the following i++ we'll
		be at the right location */
  }
  return 1;
}


/* -------- SUBROUTINE CALL  ------------ */
/* Subroutine Call -- same idea as RedirectTo, but less complicated */
static void scan_subcall(scan_state *sc)
{
  push_subcall_grammar(sc);
  sc->vcode=verb_code(sub_name[substack[subcnt-1].subid-1]);
  sc->actor=sc->dobj=sc->iobj=0; sc->prep=0;

  /* In MARS, we *don't* go back to the top */
  set_scan_range(sc,!mars_fix);
  if (!mars_fix) sc->i--;
}


/* -------- RETURN  ------------ */
/* Return: pop grammar state, then rerun the caller's command, at which
   point run_metacommand will pop the rest of the stack.  Returns 0 if
   there was no call to return from. */
static rbool scan_return(scan_state *sc)
{
  if (!pop_subcall_grammar(sc)) {
    writeln("GAME ERROR: Return without DoSubroutine.");
    return 0;
  }
  set_scan_range(sc,0);
  sc->i--; /* Cause the last command to restart */
  return 1;
}


/* Run the commands in sc's range that match its grammar, following
   redirections, calls and returns */
static meta_result scan_commands(scan_state *sc)
{
  int redir_offset;   /* Used for multiple redirects in the same
			 metacommand (which can occur in AGATE-style
			 commands)-- this is used to hold the offset
			 of the given redirect. */
  rbool resuming=0;   /* A Return has popped the grammar; the next
			 run_metacommand pops the rest */
  rbool resume_now;
  meta_result result;

  for(;sc->i<sc->end;sc->i++) {
    if (command[sc->i].actor<0) continue; /* REDIRECT data; skip over it */
    if (!cm_command(&command[sc->i],sc->actor,sc->verb,sc->dobj,sc->prep,
		    sc->iobj))
      continue;
    resume_now=resuming;
    resuming=0;
    switch (result=run_metacommand(sc->i,resume_now,&redir_offset))
      {
      case META_DISAMBIG_HIT: /* We are doing disambiguation and reached
				 an action token */
      case META_END_CMDS:     /* Done with metacommands */
      case META_END_TURN:     /* Done with turn */
	return result;
      case META_NEXT:break; /* Go onto next metacommand */
      case META_REDIRECT: 
	if (!scan_redirect(sc,redir_offset,&result)) return result;
	break;
      case META_SUBCALL:
	scan_subcall(sc);
	break;       
      case META_RETURN:
	if (!scan_return(sc)) return META_END_TURN;
	resuming=1;
	break;
      }
  }
  return META_NEXT; /* Done with this cycle of metacommands */
}


meta_result scan_metacommand(integer m_actor,int vcode,
		     integer m_dobj, word m_prep, integer m_iobj,
		     redir_kind *redirected, rbool trace)
/* Returns META_NEXT (end of this cycle), META_END_CMDS (end of all
   commands), META_END_TURN, or in disambiguation META_DISAMBIG_HIT; see
   meta_result in exec.h. */
/* If redirected is non-NULL, it is raised when redirection occurs. */
/* trace is false to keep this scan out of the DEBUG_AGT_CMD trace. */
{
  scan_state sc;
  meta_result result;

  clear_subcalls();
  scan_trace=trace;

  if (mars_fix)
    if (vcode==0 || m_actor==CMD_ACTOR_ANYBODY) return META_NEXT; 
     /* Don't explicity scan ANY metacommands if MARS fix is active. */
  if (m_actor==-ext_code[weverybody]) m_actor=CMD_ACTOR_ANYBODY;


  if (tracing()) scan_dbg(vcode);

  sc.actor=m_actor;
  sc.vcode=vcode;
  sc.dobj=m_dobj;
  sc.prep=m_prep;
  sc.iobj=m_iobj;
  sc.any_scan=(vcode==0);
  sc.redirect_count=0;
  sc.redirected=redirected;
  set_scan_range(&sc,1);

  result=scan_commands(&sc);
  rfree(substack);
  return result;
}

/* ====================================================================*/


/* Except in AGX (Master's Edition) games, a command addressed to an
   actor runs the ANYBODY metacommands first. Clears the stack; returns
   META_NEXT if there is nothing to scan. */
meta_result scan_anybody_first(int verbid,int dob,word prp,int iob,
				      rbool trace)
{
  clear_stack();
  if (actor==0 || agt_is_magx()) return META_NEXT;
  if (trace && DEBUG_AGT_CMD)
    debugout("*** Scanning: ANYBODY metacommands ****\n");
  return scan_metacommand(CMD_ACTOR_ANYBODY,verbid,dob,prp,iob,NULL,trace);
}
