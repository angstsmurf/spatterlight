/*  globals.c-- Storage for the variables agility.h declares     */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                        */
/* This is part of the source for AGiliTy: the (Mostly) Universal  */
/*       AGT Interpreter                                           */

/* The game data and options shared by the interpreter, the tools
   (agtout, agt2agx, agt_ifid) and the app's IFID reader.  Each is
   described where agility.h declares it; keep the two lists in step
   (the compiler checks the types, as this file includes the header). */

#include "agility.h"

uchar diag_mode, interp_arg, debug_da1, RAW_CMD_OUT;
int ERR_LEVEL;
rbool agx_file;
rbool dutch_agt;
rbool have_opt;
rbool no_auxsyn;
rbool BATCH_MODE, make_test;
rbool have_meta;
rbool debug_mode, freeze_mode, milltime_mode, bold_mode;
uchar score_mode, statusmode;
rbool intro_first;
rbool box_title;
rbool mars_fix;
rbool fix_ascii_flag;
rbool dbg_nomsg;
rbool irun_mode;
rbool verboseflag;
int font_status;
#define X(name, value, undecided) rbool name=value;
PURE_FLAGS(X)
#undef X
integer maxflag, maxcounter, maxvar;
integer num_userstr;
integer num_sub;
integer num_dummy;
integer num_errmsg;
integer num_flags[OBJ_KINDS], num_props[OBJ_KINDS];
integer oprop_cnt, oflag_cnt;
integer maxroom, maxnoun, maxcreat;
long num_question;
integer first_room, first_noun, first_creat, last_obj;
long last_message, last_cmd;
long numglobal;
long maxpict, maxpix, maxfont, maxsong;
long num_prep;
int num_auxcomb;
int num_comb;
integer exitmsg_base;
integer start_room, treas_room, resurrect_room, max_lives;
long max_score;
integer start_time, delta_time;
int ver,aver;
int title_tail;
const title_step_t *title_steps;
int title_step_count;
long game_sig;
int vm_size;
int min_ver;
room_rec *room;
creat_rec *creature;
noun_rec *noun;
cmd_rec *command;
unsigned char *objflag;
long *objprop;
attrdef_rec *attrtable;
propdef_rec *proptable;
vardef_rec *vartable;
flagdef_rec *flagtable;
char **propstr;
long propstr_size;
tline *userstr;
word *sub_name;
verbentry_rec *verbinfo;
short *verbptr,*verbend;
slist *synlist;
slist *comblist;
word *old_agt_verb;
slist *userprep;
word flag_noun[MAX_FLAG_NOUN],*globalnoun;
word pix_name[MAX_PIX];
filename *pictlist,*pixlist,*fontlist,*songlist;
uchar opt_data[OPT_SIZE];
slist *auxsyn;
slist *preplist;
uchar *verbflag;
slist *auxcomb;
descr_ptr intro_ptr;
descr_ptr title_ptr, ins_ptr;
descr_ptr *err_ptr;
descr_ptr *msg_ptr;
descr_ptr *help_ptr, *room_ptr, *special_ptr;
descr_ptr *noun_ptr, *text_ptr, *turn_ptr, *push_ptr, *pull_ptr, *play_ptr;
descr_ptr *talk_ptr, *ask_ptr, *creat_ptr;
descr_ptr *quest_ptr, *ans_ptr;
tline *question, *answer;
char **dict;
long dp;
char *dictstr;
long dictstrptr, dictstrsize;
char *static_str;
long ss_end;
long ss_size;
word *syntbl;
slist synptr;
long syntbl_size;
long *cmd_ptr;
long *room_name,*noun_sdesc,*noun_pos,*creat_sdesc;
long *t_pictlist, *t_pixlist, *t_songlist, *t_fontlist;
integer *room_inside, *noun_inside, *creat_inside;
uchar fixchar[256];
words *verblist;
const game_state *disasm_game;
uchar trans_ascii[256];
jmp_buf *agt_fatal_jmp;


/* ------------------------------------------------------------------- */
/* Starting values for the options above                               */
/* ------------------------------------------------------------------- */

void init_flags(void)
{
  diag_mode=def_DIAG; interp_arg=def_interp_arg;
  debug_da1=def_debug_da1; RAW_CMD_OUT=def_RAW_CMD_OUT;
  ERR_LEVEL=def_ERR_LEVEL;
  irun_mode=0;
  fix_ascii_flag=fix_ascii;
  bold_mode=0;
  dbg_nomsg=0; /* Print out MSG arguments to metacommands */
  debug_mode=0;
  disasm_game=NULL;
  no_auxsyn=0;
  BATCH_MODE=make_test=0;
  font_status=FONT_STATUS_UNKNOWN;
}

/* init_flags() for the tools that read a game without playing it (agt2agx,
   agt_ifid): no auxiliary synonyms, no character-set translation, and every
   purity setting left "undecided" (2) for the game's config file to settle
   or to be written to the AGX file as it is. */
void init_converter_flags(void)
{
  init_flags();
  no_auxsyn=1;
  fix_ascii_flag=0;  /* We don't want to translate the character
			set when we're converting files */

#define X(name, value, undecided) if (undecided) name=2;
  PURE_FLAGS(X)
#undef X
  irun_mode=verboseflag=2;

  build_trans_ascii();
}
