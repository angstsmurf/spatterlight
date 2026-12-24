/*  agtout.c-- Program to test agtread.c */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                                */
/* This is part of the source for AGiliTy, the (Mostly) Universal */
/*       AGT Interpreter                                          */

/* This program was originally written to test agtread.c. */
/* It dumps all of the file information to stdout in a human readable */
/*  format and so will also be of use to game authors who want to know */
/*  how the AGT compiler translated their work, and of course to game */
/*  players who have gotten stuck... :-) */
/* It's not quite as polished as some of the other modules; in particular, */
/*  if your system doesn't support I/O redirection, you'll need to redirect */
/*  stdin yourself in main() (using freopen, say) or else replace all the */
/*  printf calls by  fprintf calls. */ 

#include <ctype.h>
#include <stddef.h>
#include "agility.h"
#include "filename.h"
#include "toolargs.h"

static rbool printmsg, printdict, sortflag;
static rbool dbg_msgrange; /* Print the range of messages for
			     RandomMessage (only checked if
			     dbg_nomsg isn't set) */
static rbool quick_rndmsg; /* Don't give RandomMessage special treatment. */

/* The most commands the version's compiler takes.  Unlike the number of
   messages, no file has this number, so the loaders don't need it. */
static long cmdcnt(int game_ver,int game_aver)
{
  switch(game_ver) {
    case 1:return 400;
    case 2:  if (game_aver==AGTCOS) return 1100; 
      else return 900; /* 700? */
    case 3:return 900;
    case 4:return 1500;
  }
  printf("INTERNAL ERROR: Invalid VER\n");
  return 0;


}

static long cmdsize(void)
{
  int i;
  long size;

  size=0;
  for(i=0;i<last_cmd;i++)
    size+=command[i].cmdsize;
  return size*sizeof(integer);
}


/* Print option s as set (opt=1), as NO_s (opt=0) or not at all (opt=2,
   undecided).  *col is the number of characters on the line so far, which
   is ended once it is past 60. */
static void printopt(const char *s, rbool opt, int *col)
{
  if (opt==2) return;
  if (opt==1) printf("%s  ",s);
  if (opt==0) {printf("NO_%s  ",s);*col+=3;}
  *col+=strlen(s);
  if (*col>60) {
    printf("\n");
    *col=0;
  }
}


static void settings_out(void)
{
  const cfg_flag_def *f;
  char name[40];
  int i, col;
  rbool val;

  printf("Settings:\n");
  col=0;
  printopt("INTRO_FIRST",intro_first,&col);
  for(f=cfg_flags;f->name!=NULL;f++) {
    if (!(f->flags&CFG_STORED)) continue;
    for(i=0;f->name[i]!=0 && i<(int)sizeof(name)-1;i++)
      name[i]=toupper(f->name[i]);
    name[i]=0;
    val=*f->flag;
    if ((f->flags&CFG_INVERT) && val!=2) val=!val;
    printopt(name,val,&col);
  }
  if (col>0) printf("\n");  /* (printopt may have just ended the line) */
}


static void info_out(void)
{
  integer creatcnt;
  long tmp;

  printf("\nGeneral Information:(ver=%d, aver=%d)\n",ver,aver);
  printf("Signature: %ld\n",game_sig);
  printf("AGT Version %s,  (Size:%s)\n",averstr[aver],verstr[ver]);
  printf("\tStart room: %d    Treas Room: %d    Resurrect Room: %d\n",
	 start_room,treas_room,resurrect_room);
  printf("\tLives: %d    Max Score: %ld\n",max_lives,max_score);
  printf("\t");
  if (debug_mode) printf("<DEBUG>\t");
  if (have_meta) printf("<META>\t");
  if (freeze_mode) printf("<FREEZE>\t");
  if (mars_fix) printf("<MARS>\t");
  printf("Status Mode %d    Score mode %d",statusmode,score_mode);
  printf("   Time %d+%d\n",start_time,delta_time);
  if (milltime_mode) printf("\t<MILITARY>");
  printf("\n");
  printf("Ranges--  Room: %d..%d   Noun: %d..%d   Creature: %d..%d\n",
	 first_room,maxroom,first_noun,maxnoun,first_creat,maxcreat);
  printf("     ExitMsg Base:%d\n",exitmsg_base);
  printf("Max--\tVars: %d    Counters: %d    Flags: %d   User Strings: %d\n",
	 maxvar, maxcounter, maxflag, num_userstr);
  printf("\tMetacommands: %ld     Subroutines: %d    Error Messages: %d\n",
	 last_cmd, num_sub, num_errmsg);
  if (aver>=AGTME10)
    printf("\tGlobal Nouns: %ld  Picts: %ld   RoomPIXs: %ld  Fonts: %ld   "
	   "Songs: %ld\n",
	   numglobal,maxpict,maxpix,maxfont,maxsong);
  if (aver>=AGTME10) {
    long i;

    /* The media file names, as the game gives them: usually without an
       extension, which MRUN chooses (.P13, .P16 and so on for pictures). */
    for(i=0;i<maxpict;i++)
      printf("\tPict %ld: %s\n",i+1,pictlist?pictlist[i]:"");
    for(i=0;i<maxpix;i++)
      printf("\tRoomPIX %ld: %s (%s)\n",i+1,pixlist?pixlist[i]:"",
	     pix_name[i]!=0?dict[pix_name[i]]:"");
    for(i=0;i<maxfont;i++)
      printf("\tFont %ld: %s\n",i+1,fontlist?fontlist[i]:"");
    for(i=0;i<maxsong;i++)
      printf("\tSong %ld: %s\n",i+1,songlist?songlist[i]:"");
  }
  if (aver>=AGX00) {
    printf("\tObject flags: %d/%d/%d \tObject Props: %d/%d/%d\n",
	   8*num_flags[OBJ_KIND_ROOM],8*num_flags[OBJ_KIND_NOUN],
	   8*num_flags[OBJ_KIND_CREATURE],
	   num_props[OBJ_KIND_ROOM],num_props[OBJ_KIND_NOUN],
	   num_props[OBJ_KIND_CREATURE]);
    printf("\t(Total ObjFlags: %d \tTotal ObjProps: %d )\n",
	   oflag_cnt,oprop_cnt);
  }
  printf("\tVocabulary: %ld\n",dp);
  printf("\n");
  printf("\nStatistics:\n");
  printf("  Static String Size: %6ld    Syntbl Size: %6ld\n",
	 ss_end,((long)synptr)*sizeof(word));
  if (maxcreat>=first_creat) creatcnt=creat_count();
     else creatcnt=0;
  printf("  Data size-- Room: %5ld   Noun: %5ld    Creat: %5ld\n",
       sizeof(room_rec)*(long)room_count(), 
	 sizeof(noun_rec)*(long)noun_count(),
	 sizeof(creat_rec)*(long)creatcnt);
  tmp=cmdsize();
  printf("      Commands: Headers: %5ld   Text: %5ld     Total: %5ld\n",
	 sizeof(cmd_rec)*last_cmd,tmp,sizeof(cmd_rec)*last_cmd+tmp);
  printf("      Dictionary:  Dict: %5ld       Text: %5ld(%5ld)    Tot: %5ld\n",
	 ((long)dp)*sizeof(char*),
	 dictstrptr,dictstrsize,dp*sizeof(char*)+dictstrptr);
  printf("\n");
  printf("  Num of Objs-- Room: %3d/%3d   Noun: %3d/%3d  Creat: %3d/%3d\n",
	 room_count(), first_noun-first_room,
	 noun_count(), first_creat-first_noun, 
	 creatcnt, last_obj-first_creat+1);
  printf("      Message: %3ld    Cmd: %4ld/%4ld\n",
	 last_message, last_cmd,cmdcnt(ver,aver));
  printf("\n");
  settings_out();
}



/* The doprint argument of print_descr().  A yes/no attribute will do for
   the first two. */
enum { DESCR_NEVER=0,
       DESCR_IF_ANY=1,   /* Unless it is empty */
       DESCR_ALWAYS=2 };

static void print_descr(char *name,descr_ptr d, int doprint)
{
  int j;
  descr_line *txt;

  if (doprint==DESCR_NEVER) return;
  if (doprint==DESCR_IF_ANY && d.size==0) return;
  
  printf("%s (%ld,%ld)\n",name,d.start,d.size);
  txt=read_descr(d.start,d.size);
  if (txt!=NULL)
    for(j=0;txt[j]!=NULL;j++)
      printf("%s\n",txt[j]);
  free_descr(txt);
}


static void dump_attr(int t, int objnum)
     /* t is an OBJ_KIND_ */
     /* objnum is the object index */
{
  int i, line;
  char ofs;

  if (num_oattrs(t,1)>0) { /* List flags */
    printf("  FLAGS:\n");
    line=0;
    for(i=0;i<oflag_cnt;i++) 
      if (lookup_objflag(i,t,&ofs)!=-1) {
	if (line==0) printf("    ");
	printf("Flag %2d: %s     ",i,op_objflag(OBJFLAG_GET,objnum,i)?"Yes":"No ");
	if (++line==4) {
	  printf("\n");
	  line=0;
	}
      }
    if (line!=0) printf("\n");
  }
  if (num_oattrs(t,0)>0) { /* List properties */
    printf("  PROPS:\n");
    line=0;
    for(i=0;i<oprop_cnt;i++)
      if (lookup_objprop(i,t)!=-1) {
	if (line==0) printf("    ");
	printf("Prop %2d=%6ld       ",i,op_objprop(OBJPROP_GET,objnum,i,0));
	if (++line==2) {
	  printf("\n");
	  line=0;
	}
      }
    if (line!=0) printf("\n");
  }
}
  


static void print_slist(slist sp)
{
  while(syntbl[sp]!=0) {
    printf("%s",dict[syntbl[sp++]]);
    if (syntbl[sp]!=0) printf(", ");
  }
}

 
/* A yes/no field of a room, noun or creature and what to call it */
typedef struct {
  const char *label;
  size_t offset;   /* Of the rbool in the record */
} flag_label;

/* Print the names of those in list, ended by a NULL label, that rec has */
static void flags_out(const void *rec, const flag_label *list)
{
  for(;list->label!=NULL;list++)
    if (*((const rbool*)rec+list->offset)) printf(" %s ",list->label);
}

#define RF(field) offsetof(room_rec,field)
#define NF(field) offsetof(noun_rec,field)
#define CF(field) offsetof(creat_rec,field)

static const flag_label room_flags[]={
  {"seen",RF(seen)}, {"lck door",RF(locked_door)}, {"WIN",RF(win)},
  {"END",RF(end)}, {"DIE",RF(killplayer)}, {NULL,0}};

static const flag_label noun_flags[]={
  {"in_front",NF(something_pos_near_noun)}, {"WIN",NF(win)},
  {"syns",NF(has_syns)}, {NULL,0}};

static const flag_label noun_uses[]={
  {"push",NF(pushable)}, {"pull",NF(pullable)}, {"turn",NF(turnable)},
  {"play",NF(playable)}, {"read",NF(readable)}, {"close",NF(closable)},
  {"lock",NF(lockable)}, {"eat",NF(edible)}, {"wear",NF(wearable)},
  {"drink",NF(drinkable)}, {"move",NF(movable)}, {NULL,0}};

static const flag_label noun_states[]={
  {"on",NF(on)}, {"open",NF(open)}, {"locked",NF(locked)},
  {"poison",NF(poisonous)}, {"light",NF(light)}, {"shoot",NF(shootable)},
  {"global",NF(isglobal)}, {NULL,0}};

static const flag_label creat_flags[]={
  {"grp",CF(groupmemb)}, {"hostile",CF(hostile)}, {NULL,0}};

static const flag_label creat_flags2[]={  /* After the gender */
  {"syns",CF(has_syns)}, {"global",CF(isglobal)}, {NULL,0}};

#undef RF
#undef NF
#undef CF


/* End a line with how many nouns are in thing i, if they were counted */
static void inside_out(const integer *inside, long i)
{
  if (inside!=NULL) printf("   #Nouns=%d",inside[i]);
  printf("\n");
}

static void syns_out(rbool has_syns, slist syns)
{
  if (!has_syns) return;
  printf("  Syns:");
  print_slist(syns);
  printf("\n");
}


static void rooms_out(void)
{
  long i,j;

  printf("\nRoom List:");
  for(i=0;i<room_count();i++)
    {
      if (room[i].unused) continue;
      printf("\nROOM %ld:%-15s",i+first_room,room[i].name);
      if (room[i].oclass!=0) 
	printf("  (Class:%d)",room[i].oclass);
      printf("\n  ATTR:");
      flags_out(&room[i],room_flags);
      printf("\n");
      printf("  Key=%d   Light=%d   Points=%d",
	     room[i].key,room[i].light,room[i].points);
      inside_out(room_inside,i);
      for(j=0;j<NUM_DIRS;j++)
	printf("  %s:%d",exitname[j],room[i].path[j]);
      printf("\n  SPECIAL:%d\n",room[i].path[DIR_SPECIAL]);
      printf("  SYN %s=",dict[room[i].replace_word]);
      print_slist(room[i].replacing_word);
      printf("\n");
      if (ver==3) {
	printf("  Initial=%d   Picture=%d    Flags=%08lx  PIX=%08lx\n",
	       room[i].initdesc,room[i].pict,room[i].flag_noun_bits,
	       room[i].PIX_bits);
	printf("  Autoexec=%s\n",dict[room[i].autoverb]);
      }
      dump_attr(OBJ_KIND_ROOM,i+first_room);
      print_descr("DESCR:",room_ptr[i],DESCR_ALWAYS);
      print_descr("HELP:",help_ptr[i],DESCR_IF_ANY);
      print_descr("SPECIAL:",special_ptr[i],DESCR_IF_ANY);
    }
}

static void nouns_out(void)
{
  long i;

  printf("\n\nNoun List:");
  for(i=0;i<noun_count();i++)
    {
      if (noun[i].unused) continue;
      printf("\n\nNOUN %ld:%s %s",i+first_noun,dict[noun[i].adj],
	     dict[noun[i].name]);
      if (noun[i].oclass!=0) 
	printf("   (Class:%d)",noun[i].oclass);
      if (noun[i].flagnum!=0) 
	printf("  [flag %d]",noun[i].flagnum);
      printf("\n%s\n",noun[i].shortdesc);
      printf("  Pos:%s\n",(noun[i].position==NULL)?"<none>":noun[i].position);
      printf("  Location:%d (behind %d)   Points:%d",
	     noun[i].location,noun[i].nearby_noun,noun[i].points);
      inside_out(noun_inside,i);
      printf("  Wt=%d  Size=%d  Key:%d   #Shots=%d\n",
	     noun[i].weight,noun[i].size,noun[i].key,noun[i].num_shots);
      printf("  ATTR:");
      if (noun[i].plural) printf(" pl ");
	else printf(" sing ");
      flags_out(&noun[i],noun_flags);
      printf("\n  CAN:");
      flags_out(&noun[i],noun_uses);
      printf("\n  ATT2:");
      flags_out(&noun[i],noun_states);
      printf("\n");
      syns_out(noun[i].has_syns,noun[i].syns);
      if (ver==3)
	printf("  Initial=%d    Picture=%d    Related->%d\n",
	       noun[i].initdesc,noun[i].pict,noun[i].related_name);
      dump_attr(OBJ_KIND_NOUN,i+first_noun);
      print_descr("DESCR:",noun_ptr[i],DESCR_ALWAYS);
      print_descr("TEXT:",text_ptr[i],noun[i].readable);
      print_descr("PUSH:",push_ptr[i],noun[i].pushable);
      print_descr("PULL:",pull_ptr[i],noun[i].pullable);
      print_descr("TURN:",turn_ptr[i],noun[i].turnable);
      print_descr("PLAY:",play_ptr[i],noun[i].playable);
    }
}

static void creat_out(void)
{
  int i;
  printf("\n\nCreature List:");
  for(i=0;i<creat_count();i++)
    {
      if (creature[i].unused) continue;
      printf("\nCREATURE: %d:%s %s",i+first_creat,
	     dict[creature[i].adj],dict[creature[i].name]);
      if (creature[i].oclass!=0) 
	printf("  (Class:%d)",creature[i].oclass);
      if (creature[i].flagnum!=0) 
	printf("  [flag %d]",creature[i].flagnum);
      printf("\n%s\n",creature[i].shortdesc);
      printf("  ATTR:");
      flags_out(&creature[i],creat_flags);
      if (creature[i].gender==GENDER_THING) printf(" thing ");
      else if (creature[i].gender==GENDER_WOMAN) printf(" woman ");
      else printf(" man ");
      flags_out(&creature[i],creat_flags2);
      printf("\n");
      printf("  Loc=%d   Weap=%d   Points=%d",
	     creature[i].location,creature[i].weapon,creature[i].points);
      inside_out(creat_inside,i);
      printf("  Thres=%d(%d)  TimeThres=%d(%d)\n",
	     creature[i].threshold,creature[i].counter,creature[i].timethresh,
	     creature[i].timecounter);
      syns_out(creature[i].has_syns,creature[i].syns);
      if (ver==3) printf("  Initial=%d    Pict=%d\n",
			 creature[i].initdesc,creature[i].pict);
      dump_attr(OBJ_KIND_CREATURE,i+first_creat);
      print_descr("DESCR:",creat_ptr[i],DESCR_ALWAYS);
      print_descr("TALK:",talk_ptr[i],DESCR_IF_ANY);
      print_descr("ASK:",ask_ptr[i],DESCR_IF_ANY);
    }
}

static void fake_noun_out(void) 
{
  int i;

  if (globalnoun!=NULL && numglobal>0) {
    printf("\n\nGLOBAL NOUNS:\n");
    for(i=0;i<numglobal;i++)
      printf("  %s\n",dict[globalnoun[i]]);
  }
  for(i=0;i<MAX_FLAG_NOUN && flag_noun[i]==0;i++);
  if (i<MAX_FLAG_NOUN) {
    printf("\n\nFLAG NOUNS:\n");
    for(;i<MAX_FLAG_NOUN;i++)
      if (flag_noun[i]!=0) 
	printf("  %2d: %-25s(%08lx)\n",i,dict[flag_noun[i]],1L<<i);
  }
}


static void print_message_range(int msg1,int msg2)
{
  int i;
  if (msg1<1) return;
  if (msg1>last_message) return;
  for(i=msg1;i<=msg2;i++) {
    printf("\n\t");
    argout(AGT_MSG,i,0);
  }
}

static void cmd_codes_out(integer *clist,int cnt)
{
  int ip,j;
  const opdef *opdata;
  rbool endflag;
  int op, optype;

  ip=0;endflag=0;
  while(ip<cnt && !endflag) {
    op=OP_CODE(clist[ip]);
    optype=OP_TYPE(clist[ip]);
    opdata=disasm_op_start(ip,op);
    ip++;
    if (opdata!=NULL) {
      /* Magx games support Goto commands, so we can't stop just
	 because we hit an end code-- it might be possible to jump
	 beyond it. */
      if (op>=END_ACT && aver<AGX00) endflag=1;
      for(j=0;j<opdata->argnum;j++) {
	int argkind=j==0 ? OPTYPE_ARG1(optype) : OPTYPE_ARG2(optype);

	printf("\t");
	if (ip<cnt || (argkind&ARG_IMPLIED))
	  ip+=disasm_arg(opdata,op,optype,j,ip<cnt ? clist[ip] : 0,
			 quick_rndmsg);
      }
      if (op==ACT_RandomMessage && !quick_rndmsg && dbg_msgrange
	  && optype==0 && !dbg_nomsg && ip>=2)
	print_message_range(clist[ip-2],clist[ip-1]);
      printf("\n");
    }
  }
}



static void raw_cmd_codes_out(integer *clist,int cnt)
{
  int j,col;

  printf("    "); col=5;
  for(j=0;j<cnt;j++)
    {
      if (col>70) {
	if (j>200) break;
	printf("\n    ");
	col=5;
      }
      printf("  %04d",clist[j]);col+=6;
    }
  printf("\n");
  if (j!=cnt)
    printf("  .... <Continues for %d more tokens> ....\n",cnt-j);
}

static void commands_out(void)
{
  int i;

  printf("\nCommands:\n");
  if (last_cmd==0) {
    printf("<None>\n");
    return;
  }
  for(i=0;i<last_cmd;i++)
    {
      cmd_head_out(i,1);
      if (ver==3 ||agx_file) printf(" ===> %lx (%lx) [%d]\n",cmd_ptr[i],
			 cmd_ptr[i]*2-2,command[i].cmdsize);
      else
	printf("\n");
      if (!RAW_CMD_OUT)
	cmd_codes_out(command[i].data,command[i].cmdsize);
      else
	raw_cmd_codes_out(command[i].data,command[i].cmdsize);
    }
}


static void strings_out(void)
{
  int i;
  printf("\n\nStrings:\n");
  if (userstr!=NULL)
    for(i=0;i<num_userstr;i++)
      printf("%d:%s\n",i+1,userstr[i]);
  else printf(" <Not defined in this version of AGT>\n");
  printf("\n");
}

static void msg_out(void)
{
  int i;
  char s[50];

  printf("\n\nMessages:\n");
  for(i=0;i<last_message;i++) {
    snprintf(s,sizeof(s),"MSG %d",i+1);
    print_descr(s,msg_ptr[i],DESCR_ALWAYS);
  }
}


static void stdmsg_out(void)
{
  int i;
  char s[50];

  printf("\n\nStandard Error Messages:\n");
  if (err_ptr==NULL) {
    printf("<Not defined in this version of AGT>\n");
    return;
  }
  for(i=0;i<num_errmsg;i++) {
    snprintf(s,sizeof(s),"STD MSG %d",i+1);
    print_descr(s,err_ptr[i],DESCR_IF_ANY);
  }
}

static void syn_out(void)
{
  int i;
  int num_verb;

  num_verb=BASE_VERB+num_dummy;
  if (aver>=AGTME10) num_verb+=num_sub;

  build_verblist();

  printf("\nSynonyms:\n");
  for(i=0;i<num_verb;i++) {
    printf("%s--",verblist[i]);
    print_slist(synlist[i]);
    printf("\n");
  }
}

static void prep_out(void)
{
  int i;
  if (num_prep==0) return;
  printf("\nPrepositions:\n");
  for(i=0;i<num_prep;i++) {
    printf("%s ( ",dict[syntbl[userprep[i]]]);
    print_slist(userprep[i]+1);
    printf(" )\n");
  }
}

static void dict_out(void)
{
  int i;

  printf("\n\nDICTIONARY:\n");
  for(i=0;i<dp;i++)
    printf("%d: %s\n",i,dict[i]);
}


static void propstr_out(long ptr, long cnt)
{
  int i;
  printf("%ld[%ld]",ptr,cnt);
  if (cnt==0) return;
  printf(": ");
  for(i=0;i<cnt;i++)
    printf("\"%s\"  ",propstr[ptr+i]);
}


static void propetc_out(void)
{
  int i;
  if (proptable) {
    printf("\n\nObjProps:\n");
    for(i=0;i<oprop_cnt;i++) {
      printf("%2d:  ",i);
      propstr_out(proptable[i].str_list,proptable[i].str_cnt);
      printf("\n");
    }
  }
  if (attrtable) {
    printf("\n\nObjFlags:\n");
    for(i=0;i<oflag_cnt;i++) {
      printf("%2d:   ",i);
      printf("\"%s\" / \"%s\"",attrtable[i].ystr,attrtable[i].nstr);
      printf("\n");
    }
  }
  if (vartable) {
    printf("\n\nItemized Variables:\n");
    for(i=0;i<=maxvar;i++) {
      printf("%3d: ",i);
      if (vartable[i].str_cnt>0) {
	propstr_out(vartable[i].str_list,vartable[i].str_cnt);
	printf("\n");
      }
    }
  }
  if (flagtable) {
    printf("\n\nItemized Flags:\n");
    for(i=0;i<=maxflag;i++) {
      printf("%3d: ",i);
      if (flagtable[i].ystr!=NULL || flagtable[i].nstr!=NULL) {
	printf("\"%s\" / \"%s\"",flagtable[i].ystr,flagtable[i].nstr);
	printf("\n");
      }
    }
  }
}



static void helpmsg(void)
{
  printf("Syntax: agtout <options> <game name>\n");
  printf("Options:\n");
  printf("(all of these can be turned off by putting a - after the option)\n");
  printf("-v Verbose: equivalent to -dmia\n");
  printf("-i Print basic diagnostic information\n");
  printf("-d Print out dictionary\n");
  printf("-m Dump messages\n");
  printf("-s Show all possible messages printed out by RandomMessage.\n");
  printf("-q Quick RandomMessage printout (only show actual arguments).\n");
  printf("-u Leave commands unsorted.\n");
  printf("-x Examine .DA1 file as it is read (implies -i).\n");
  printf("-a Interpret arguments to metacommands (implies -r-).\n");
  printf("-r Raw command out: don't disassemble metacommands (implies -a-)\n");
}

/* Take one option letter; see tool_args() */
static tool_opt take_option(char **opt, char *next)
{
  switch(tolower(**opt)) {
    case 'v':
      printdict=1; printmsg=1; diag_mode=1;
      interp_arg=1;
      break;
    case 'd': printdict=tool_flag(opt); break;
    case 's': dbg_msgrange=tool_flag(opt); break;
    case 'q': quick_rndmsg=tool_flag(opt); break;
    case 'm': printmsg=tool_flag(opt); break;
    case 'i': diag_mode=tool_flag(opt); break;
    case 'a':
      interp_arg=tool_flag(opt);
      if (interp_arg) RAW_CMD_OUT=0;
      break;
    case 'x':
      debug_da1=tool_flag(opt);
      if (debug_da1) diag_mode=1;
      break;
    case 'r':
      RAW_CMD_OUT=tool_flag(opt);
      if (RAW_CMD_OUT) interp_arg=0;
      break;
    case 'u': sortflag=!tool_flag(opt); break;
    default: return TOOL_OPT_UNKNOWN;
  }
  return TOOL_OPT_LETTER;
}


int main(int argc,char *argv[])
{
  char *gamefile;
  fc_type fc;

  init_flags();
  debug_mode=1;  /* Unless something turns it off explictly */
  build_trans_ascii();

  printmsg=printdict=0;
  sortflag=1;
  dbg_msgrange=0; /* Don't print out message range for RandomMessage */
  quick_rndmsg=0; /* Don't print out arguments to RandomMessage 
		   (except perhaps the range above) */

  tool_banner("AGTOut: Prints contents of AGT files in human readable form");
  gamefile=tool_args(argc,argv,helpmsg,take_option);

  fc=init_file_context(gamefile,fDA1);
  if (!read_agx(fc,1) && !readagt(fc,1))
    fatal("Unable to open game file.");
  if (!debug_mode) 
    fatal("Disassembly blocked by game author.");

  if (sortflag && !agx_file) sort_cmd();
  if (!agx_file)
    open_descr(fc);
  info_out();
  rooms_out();
  nouns_out();
  creat_out();
  fake_noun_out(); /* Global and flag nouns */
  printf("\n\n");

  print_descr("INTRO:",intro_ptr,DESCR_ALWAYS);
  commands_out();
  if (printmsg) msg_out();
  syn_out();
  prep_out();
  propetc_out();
  strings_out();
  if (printmsg) stdmsg_out();

  if (agx_file)
    agx_close_descr();
  else
    close_descr();

  if (printdict) dict_out();
  free_all_agtread();
  return 0;
}

