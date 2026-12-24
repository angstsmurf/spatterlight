/*  debugcmd.c-- Built in debugging commands              */
/* Copyright (C) 1996-1999,2001  Robert Masenten          */
/* This program may be redistributed under the terms of the
   GNU General Public License, version 2; see agility.h for details. */
/*                                                                */
/* This is part of the source for AGiliTy, the (Mostly) Universal  */
/*       AGT Interpreter                                           */

#include <ctype.h>
#include <stddef.h>
#include "agility.h"
#include "interp.h"
#include "exec.h"

static void d_moveobj(int obj,int dest)
/* 1=the player, -1=unknown: ask */
{
  if (obj==-1) {
    writestr("Which object? ");
    obj=read_number();
    if (obj!=LOC_PLAYER && !tnoun(obj) && !tcreat(obj)) {
      writeln("Invalid object");
      return;
    }
  }
  if (dest==-1) {
    writestr("To where? ");
    dest=read_number();
    if (dest!=LOC_PLAYER && dest!=0 && !tnoun(dest) && !tcreat(dest) && !troom(dest)) {
      writeln("Invalid object");
      return;
    }
  }
  if (obj!=LOC_PLAYER)
    it_move(obj,dest);
  else  {
    if (!troom(dest)) {
      writeln("Player can only be moved to a room");
      return;
    }
    goto_room(dest-first_room);
  }
}


static int print_objid(int obj)
{
  char buff[10];  
  char *s;
  int n;

  snprintf(buff,sizeof(buff),"%4d: ",obj);
  writestr(buff);
  s=objname(obj);
  for(n=0;s[n]!=0;n++)
    if (s[n]<=8 || (uchar)s[n]==0xFF) s[n]=' '; /* Strip out format codes */
  writestr(s);
  n=strlen(s);
  rfree(s);
  return n;
}


static void d_listroom(void)
{
  int i;
  
  writeln("       ROOM");
  writeln("      ------");
  writeln("");
  for(i=0;i<room_count();i++) {
    print_objid(i+first_room);
    writeln("");
  }
}



#define SEPLENG 27  /* Width between beginning of object column and
		       location column */
	    

/* One line of d_listnoun or d_listcreat: obj, then [its location] */
static void d_listline(int obj, int location, const char *open)
{
  int len;

  len=SEPLENG-print_objid(obj);
  if (len>0) padout(len);
  writestr(open);
  print_objid(location);
  writeln("]");
}

static void d_listnoun(void)
{
  int i;
  int len;

  writestr("      NOUN ");padout(SEPLENG-6);writeln("     LOCATION ");
  writestr("     ------");padout(SEPLENG-6);writeln("    ----------");
  writeln("");
  len=SEPLENG-print_objid(1);
  padout(len);
  writestr("[");
  print_objid(loc+first_room);
  writeln("]");  

  nounloop(i)
    d_listline(i+first_noun,noun[i].location,"[");
}

static void d_listcreat(void)
{
  int i;

  writestr("        CREATURE ");padout(SEPLENG-11);writeln("     LOCATION ");
  writestr("       ----------");padout(SEPLENG-11);writeln("    ----------");
  writeln("");

  creatloop(i)
    d_listline(i+first_creat,creature[i].location,"    [");
}


static void writetbl(const char *s,int width)
/* This writes out s and then prints out any additional spaces needed
   to make the output string *width* wide. */
{
  writestr(s);
  width=width-strlen(s);
  if (width>0) padout(width);
}


/* The variables, the counters and the flags: how each is listed and
   changed */

static void fmt_var(char *buff, size_t size, int i)
{
  snprintf(buff,size,"[Var%3d]=%4ld",i,(long)agt_var[i]);
}

static void fmt_counter(char *buff, size_t size, int i)
{
  snprintf(buff,size,"[Cnt%3d]=%4ld",i,(long)agt_counter[i]);
}

static void fmt_flag(char *buff, size_t size, int i)
{
  snprintf(buff,size,"%3d%c",i,flag[i]?'t':'f');
}

static void change_var(int i)
{
  rprintf("[Var%d]=%ld; new value = ",i,(long)agt_var[i]);
  agt_var[i]=read_number();
}

static void change_counter(int i)
{
  long n;

  rprintf("[Cnt%d]=%ld (-1 means it's off); new value = ",
	  i,(long)agt_counter[i]);
  n=read_number();
  if (n<-1 || n>(((long)1)<<15)-1 )
    writeln("Invalid value for a counter.");
  else agt_counter[i]=n;
}

static void change_flag(int i)
{
  flag[i]=!flag[i];
}

typedef struct {
  const char *title;
  const char *prompt;
  int width;  /* Of one entry in the table */
  void (*format)(char *buff, size_t size, int i);
  void (*change)(int i);
} var_kind;

static const var_kind edit_vars={
  "Variables","Variable to change",20,fmt_var,change_var};
static const var_kind edit_counters={
  "Counters (-1 means the counter is off)","Counter to change",20,
  fmt_counter,change_counter};
static const var_kind edit_flags={
  "Flags ( f=false [OFF]  and t=true [ON] )","Flag to toggle",5,
  fmt_flag,change_flag};

/* imax is the highest index there is */
static void var_edit(const var_kind *kind, int imax)
{
  int i;
  char sbuff[40];

  for(;;) {
    agt_clrscr();
    writeln("");
    writeln(kind->title);
    writeln("");
    for(i=0;i<=imax;i++) {
      kind->format(sbuff,sizeof(sbuff),i);
      writetbl(sbuff,kind->width);
    }
    writeln("");writeln("");
    for(;;) {
      writestr(kind->prompt);
      writestr(" (-1 to quit): ");
      i=read_number();
      if (i<0) return;
      if (i<=imax) break;
      writeln("Invalid index.");
    }
    kind->change(i);
  }
}

/* Routines to edit user strings */
static void edit_str(void)
{
  int i;
  char buff[10];

  if (num_userstr==0 || userstr==NULL) {
    writeln("This game doesn't contain any user strings");
    return;
  }
  for(;;) {
    agt_clrscr();
    writeln("User Definable Strings");
    writeln("");
    for(i=0;i<num_userstr;i++) {
      snprintf(buff,sizeof(buff),"%2d:",i+1);
      writestr(buff);
      writeln(userstr[i]);
    }
    writestr(" (0 to quit): ");
    i=read_number();
    if (i==0) return;
    if (i>0 && i<=num_userstr) {
      writeln("Enter new string:");
      read_userstr(i-1);
    } else writeln("Invalid string number");
  }
}

static void writeattr(const char *attrname,rbool attrval)
{
  writestr(attrname);
  padout(15-strlen(attrname));
  if (attrval) writestr("yes"); else writestr("no ");
}

static void writegender(const char *gendername, uchar genderval)
{
  writestr(gendername);
  padout(15-strlen(gendername)-3);
  switch(genderval) 
    {
    case GENDER_MAN: writestr("Male  ");break;
    case GENDER_WOMAN: writestr("Female");break;
    case GENDER_THING: writestr("Thing");break;
    }
}

static void writeprop(const char *propname,int obj)
{
  writestr(propname);
  writestr(" [");
  print_objid(obj);
  writeln("]");
}

static int writedir(int index,int dir,int obj)
{
  char sbuff[40];

  snprintf(sbuff,sizeof(sbuff),"%2d.%-2s %d",index,exitname[dir],obj);
  writestr(sbuff);
  return strlen(sbuff);
}

static void writenum(const char *propname,int n)
{
  char sbuff[20];

  writestr(propname);
  snprintf(sbuff,sizeof(sbuff),"%4d",n);
  writeln(sbuff);
}
   
static void writeflags(const char *flagname, agt_ulong flags)
{
  int i;
  char sbuff[5];

  writestr(flagname);
  for(i=0;i<32;i++) {
    if (flags & 1) { 
      snprintf(sbuff,sizeof(sbuff),"%2d ",i);
      writestr(sbuff);
    } else
      writestr("   ");
    flags>>=1;
    if (i%12==11) { 
      writeln(""); 
      padout(strlen(flagname)); 
    }
  }
  writeln("");
}


static void readflags(agt_ulong *flags)
{
  long n;

  writestr("Room flag to toggle (0-31)? ");
  n=read_number();
  if (n<=31 && n>=0) 
    *flags^=( ((long)1) << n );
}

static long readval(const char *prompt,int type)
{
  long val;

  for(;;) {
    writestr(prompt);
    writestr(" ");
    val=read_number();
    if (argvalid(type,val)) return val;
    writeln("Invalid value.");
  }
}


static uchar readgender(void)
{
  char c;

  writestr("Gender (M/F/N): ");
  for(;;) {
    c=tolower(agt_getchar());
    switch(c) 
      {
      case 'm': return GENDER_MAN;
      case 'w':  
      case 'f': return GENDER_WOMAN;
      case 'n': 
      case 't': return GENDER_THING;
      default: ;/* Do nothing */
      }
  } 
}


/* The nth (from 1) of the cnt flags or properties that obj has */
static int nth_objattr(int kind, int cnt, int obj, int n)
{
  int i;

  for(i=0;i<cnt;i++)
    if (have_objattr(kind,obj,i) && --n==0) break;
  return i;
}

static void edit_objattr(int obj)
{
  int i,k, kprop, n;
  long v;

  for(;;) {
    k=1;
    agt_clrscr();
    print_objid(obj);  
    writeln("");
    if (oflag_cnt>0) {
      writeln("ObjFlags:");
      for(i=0;i<oflag_cnt;i++)
	if (have_objattr(OBJATTR_FLAG,obj,i)) {
	  v=op_objflag(OBJFLAG_GET,obj,i);
	  rprintf("%2d. ObjFlag%2d:%c %-40s\n", k++, i, (v ? '+' : '-'),
		  get_objattr_str(AGT_OBJFLAG,i,v));      
	}
      writeln("");
    }
    kprop=k;
    if (oprop_cnt>0) {
      writeln("ObjProps:");
      for(i=0;i<oprop_cnt;i++)
	if (have_objattr(OBJATTR_PROP,obj,i)) {
	  v=op_objprop(OBJPROP_GET,obj,i,0);
	  rprintf("%2d. ObjProp%2d: [%3ld] %-40s\n", k++, i, v,
		  get_objattr_str(AGT_OBJPROP,i,v));      
	}
      writeln("");
    }
    writestr("Field to change (0 to return to main view)? ");
    n=read_number();
    if (n==0) return;
    if (n<1 || n>=k) continue;
    if (n<kprop)
      op_objflag(OBJFLAG_TOGGLE,obj,
		 nth_objattr(OBJATTR_FLAG,oflag_cnt,obj,n));
    else {
      i=nth_objattr(OBJATTR_PROP,oprop_cnt,obj,n-kprop+1);
      op_objprop(OBJPROP_SET,obj,i,readval("New value:",AGT_NUM));
    }
  }
}


/* The fields of a room, noun or creature that the editors below can
   change.  Each editor has a table of them in the order they are numbered,
   so that field n is entry n-1; the yes/no fields (and a creature's
   gender) come first and are shown in columns. */
typedef enum { FLD_BOOL, FLD_GENDER, FLD_NUM, FLD_OBJ } field_kind;

typedef struct {
  const char *label;  /* With its number; * if it isn't in saved games */
  field_kind kind;    /* An rbool, a uchar, or an integer that is a number
			 or names an object */
  size_t offset;      /* In room_rec, noun_rec or creat_rec */
  const char *prompt; /* For a new value; the last two kinds only */
  int argtype;        /* What it can be (AGT_), likewise */
} edit_field;

#define FLD_COUNT(table) ((int)(sizeof(table)/sizeof((table)[0])))
#define FLD_SIZE(str,f) sizeof(((str*)0)->f)
_Static_assert(sizeof(rbool)==1 && FLD_SIZE(noun_rec,plural)==1
	       && FLD_SIZE(creat_rec,gender)==1,
	       "yes/no and gender fields are one byte");

static void show_field(const edit_field *fld, const void *rec)
{
  const uchar *p=(const uchar*)rec+fld->offset;

  switch(fld->kind) {
  case FLD_BOOL: writeattr(fld->label,*p);break;
  case FLD_GENDER: writegender(fld->label,*p);break;
  case FLD_NUM: writenum(fld->label,*(const integer*)p);break;
  case FLD_OBJ: writeprop(fld->label,*(const integer*)p);break;
  }
}

/* The first n fields, down cols columns */
static void show_field_columns(const edit_field *fields, int n, int cols,
			       const void *rec)
{
  int rows, row, col, i;

  rows=(n+cols-1)/cols;
  for(row=0;row<rows;row++)
    for(col=0;col<cols;col++) {
      i=col*rows+row;
      if (i>=n) continue;
      show_field(&fields[i],rec);
      if (col==cols-1) writeln("");
      else padout(10);
    }
}

/* Fields number first to last, a line each */
static void show_fields(const edit_field *fields, int first, int last,
			const void *rec)
{
  int n;

  for(n=first;n<=last;n++) show_field(&fields[n-1],rec);
}

static void change_field(const edit_field *fld, void *rec)
{
  uchar *p=(uchar*)rec+fld->offset;

  switch(fld->kind) {
  case FLD_BOOL: *p=!*p;break;
  case FLD_GENDER: *p=readgender();break;
  case FLD_NUM:
  case FLD_OBJ: *(integer*)p=readval(fld->prompt,fld->argtype);break;
  }
}


static const edit_field room_fields[]={
  {"1.*WinGame:",FLD_BOOL,offsetof(room_rec,win),NULL,0},
  {"2.*EndGame:",FLD_BOOL,offsetof(room_rec,end),NULL,0},
  {"3.*Die:",FLD_BOOL,offsetof(room_rec,killplayer),NULL,0},
  {"4. Seen:",FLD_BOOL,offsetof(room_rec,seen),NULL,0},
  {"5. LockedDoor:",FLD_BOOL,offsetof(room_rec,locked_door),NULL,0},
  {"6.*Key    =",FLD_OBJ,offsetof(room_rec,key),
   "Key = ",AGT_ITEM|AGT_NONE},
  {"7. Light  =",FLD_OBJ,offsetof(room_rec,light),
   "Light = ",AGT_ITEM|AGT_NONE|AGT_SELF},
  {"8. Points =",FLD_NUM,offsetof(room_rec,points),
   "Points = ",AGT_NUM},
  {"9. Class = ",FLD_OBJ,offsetof(room_rec,oclass),
   "Class = ",AGT_ROOM|AGT_NONE},
};
#define ROOM_FLAGS 5  /* The yes/no ones */
/* Fields after those in the table */
enum { ROOM_EXIT1=FLD_COUNT(room_fields)+1,  /* One for each direction */
       ROOM_SPECIAL=ROOM_EXIT1+NUM_DIRS, ROOM_FLAGBITS, ROOM_OBJATTR };
_Static_assert(ROOM_SPECIAL==22,"room_edit's labels have the numbers in");

static void room_edit(int i)
{
  int n, j;

  for(;;) {
    agt_clrscr();
    writestr("ROOM ");
    print_objid(i+first_room);
    writeln("");
    writeln("");
    show_field_columns(room_fields,ROOM_FLAGS,2,&room[i]);
    writeln("");writeln("");
    show_fields(room_fields,ROOM_FLAGS+1,FLD_COUNT(room_fields),&room[i]);
    writeln("");
    writeln("EXITS:");
    for(j=0;j<NUM_DIRS;j++) {
      n=writedir(ROOM_EXIT1+j,j,room[i].path[j]);
      if (j%4==3) writeln(""); else padout(15-n);
    }
    writeprop("22. SPECIAL:",room[i].path[DIR_SPECIAL]);
    writeflags("23. Room Flags:",room[i].flag_noun_bits);
    writeln("24. Object properties and attributes.");
    writeln("");
    writeln("(Fields marked with an * are not saved or restored.)");
    writestr("Field to change (0 to exit)? ");
    n=read_number();
    if (n==0) return;
    if (n>=1 && n<=FLD_COUNT(room_fields))
      change_field(&room_fields[n-1],&room[i]);
    else if (n>=ROOM_EXIT1 && n<ROOM_SPECIAL)
      room[i].path[n-ROOM_EXIT1]=readval(exitname[n-ROOM_EXIT1],AGT_NUM);
    else if (n==ROOM_SPECIAL)
      room[i].path[DIR_SPECIAL]=readval("SPECIAL: ",AGT_NUM);
    else if (n==ROOM_FLAGBITS) readflags(&room[i].flag_noun_bits);
    else if (n==ROOM_OBJATTR) edit_objattr(i+first_room);
    else writeln("Invalid field");
  }
}


static const edit_field noun_fields[]={
  {" 1.*Pushable:",FLD_BOOL,offsetof(noun_rec,pushable),NULL,0},
  {" 2.*Pullable:",FLD_BOOL,offsetof(noun_rec,pullable),NULL,0},
  {" 3.*Turnable:",FLD_BOOL,offsetof(noun_rec,turnable),NULL,0},
  {" 4.*Playable:",FLD_BOOL,offsetof(noun_rec,playable),NULL,0},
  {" 5.*Readable:",FLD_BOOL,offsetof(noun_rec,readable),NULL,0},
  {" 6.*Wearable:",FLD_BOOL,offsetof(noun_rec,wearable),NULL,0},
  {" 7.*Closable:",FLD_BOOL,offsetof(noun_rec,closable),NULL,0},
  {" 8.*Lockable:",FLD_BOOL,offsetof(noun_rec,lockable),NULL,0},
  {" 9.*Light:",FLD_BOOL,offsetof(noun_rec,light),NULL,0},
  {"10.*Plural:",FLD_BOOL,offsetof(noun_rec,plural),NULL,0},
  {"11. Movable:",FLD_BOOL,offsetof(noun_rec,movable),NULL,0},
  {"12.*Shootable:",FLD_BOOL,offsetof(noun_rec,shootable),NULL,0},
  {"13. On:",FLD_BOOL,offsetof(noun_rec,on),NULL,0},
  {"14.*Edible:",FLD_BOOL,offsetof(noun_rec,edible),NULL,0},
  {"15.*Drinkable:",FLD_BOOL,offsetof(noun_rec,drinkable),NULL,0},
  {"16.*Poisonous:",FLD_BOOL,offsetof(noun_rec,poisonous),NULL,0},
  {"17. Open:",FLD_BOOL,offsetof(noun_rec,open),NULL,0},
  {"18. Locked:",FLD_BOOL,offsetof(noun_rec,locked),NULL,0},
  {"19.*Win Game:",FLD_BOOL,offsetof(noun_rec,win),NULL,0},
  {"20.*Global:",FLD_BOOL,offsetof(noun_rec,isglobal),NULL,0},
  {"21.*Proper:",FLD_BOOL,offsetof(noun_rec,proper),NULL,0},
  {"22. Shots  =",FLD_NUM,offsetof(noun_rec,num_shots),
   "Shots =",AGT_NUM},
  {"23. Points =",FLD_NUM,offsetof(noun_rec,points),
   "Points =",AGT_NUM},
  {"24. Weight =",FLD_NUM,offsetof(noun_rec,weight),
   "Weight =",AGT_NUM},
  {"25. Size   =",FLD_NUM,offsetof(noun_rec,size),
   "Size =",AGT_NUM},
  {"26.*Key    =",FLD_OBJ,offsetof(noun_rec,key),
   "Key =",AGT_ITEM|AGT_NONE},
  {"27. Class  =",FLD_OBJ,offsetof(noun_rec,oclass),
   "Class =",AGT_ITEM|AGT_NONE},
  {"28. Flag   =",FLD_NUM,offsetof(noun_rec,flagnum),
   "Flag Number=",AGT_ROOMFLAG},
};
#define NOUN_FLAGS 21  /* The yes/no ones */

static void noun_edit(int i)
{
  int n;

  for(;;) {
    agt_clrscr();
    writestr("NOUN       ");
    print_objid(i+first_noun);
    writeprop("      Location=",noun[i].location);
    writeln("");
    show_field_columns(noun_fields,NOUN_FLAGS,3,&noun[i]);
    writeln("");
    show_fields(noun_fields,NOUN_FLAGS+1,FLD_COUNT(noun_fields),&noun[i]);
    writeln("");
    writeln("29. Object properties and attributes.");
    writeln("");
    writeln("(Fields marked with an * are not saved or restored.)");
    writestr("Field to change (0 to exit)? ");
    n=read_number();
    if (n==0) return;
    if (n>=1 && n<=FLD_COUNT(noun_fields))
      change_field(&noun_fields[n-1],&noun[i]);
    else if (n==FLD_COUNT(noun_fields)+1) edit_objattr(i+first_noun);
    else writeln("Invalid field");
  }
}


static const edit_field creat_fields[]={
  {" 1. Hostile:",FLD_BOOL,offsetof(creat_rec,hostile),NULL,0},
  {" 2. Grp member:",FLD_BOOL,offsetof(creat_rec,groupmemb),NULL,0},
  {" 3.*Gender:",FLD_GENDER,offsetof(creat_rec,gender),NULL,0},
  {" 4. Global:",FLD_BOOL,offsetof(creat_rec,isglobal),NULL,0},
  {" 5.*Proper:",FLD_BOOL,offsetof(creat_rec,proper),NULL,0},
  {" 6.*Weapon = ",FLD_OBJ,offsetof(creat_rec,weapon),
   "Weapon =",AGT_ITEM|AGT_NONE},
  {" 7. Points = ",FLD_NUM,offsetof(creat_rec,points),
   "Points =",AGT_NUM},
  {" 8.*Attack Threshold  = ",FLD_NUM,offsetof(creat_rec,threshold),
   "Threshold =",AGT_NUM},
  {" 9.   Attack counter  = ",FLD_NUM,offsetof(creat_rec,counter),
   "Attack counter =",AGT_NUM},
  {"10.*Attack Time Limit = ",FLD_NUM,offsetof(creat_rec,timethresh),
   "Time limit =",AGT_NUM},
  {"11.   Attack timer    = ",FLD_NUM,offsetof(creat_rec,timecounter),
   "Timer =",AGT_NUM},
  {"12. Class  = ",FLD_OBJ,offsetof(creat_rec,oclass),
   "Class =",AGT_ITEM|AGT_NONE},
  {"13. Flag   = ",FLD_NUM,offsetof(creat_rec,flagnum),
   "Flag Number=",AGT_ROOMFLAG},
};
#define CREAT_FLAGS 5  /* The yes/no ones and the gender */

static void creat_edit(int i)
{
  int n;

  for(;;) {
    agt_clrscr();
    writestr("CREATURE    ");
    print_objid(i+first_creat);
    writeln("");
    writeln("");
    writeprop("Location =",creature[i].location);
    writeln("");
    show_field_columns(creat_fields,CREAT_FLAGS,2,&creature[i]);
    writeln("");writeln("");
    show_fields(creat_fields,CREAT_FLAGS+1,FLD_COUNT(creat_fields),
		&creature[i]);
    writeln("");
    writeln("14. Object properties and attributes.");
    writeln("");
    writeln("(Fields marked with an * are not saved or restored.)");
    writeln("");
    writestr("Field to change (0 to exit)? ");
    n=read_number();
    if (n==0) return;
    if (n>=1 && n<=FLD_COUNT(creat_fields))
      change_field(&creat_fields[n-1],&creature[i]);
    else if (n==FLD_COUNT(creat_fields)+1) edit_objattr(i+first_creat);
    else writeln("Invalid field");
  }
}


static void obj_edit(void)
{
  int n;

  for(;;) {
    writeln("");
    do {
      writestr("Enter object number (0 to exit)? ");
      n=read_number();
      if (n<=0) return;
    } while (!troom(n) && !tnoun(n) && !tcreat(n));

    if (troom(n)) room_edit(n-first_room);
    else if (tnoun(n)) noun_edit(n-first_noun);
    else creat_edit(n-first_creat);
  }
}

static char *yesnostr[]={"No","Yes"};

static void set_debug_options(void)
{
  char buff[80];
  int n;

  for(;;) {
    agt_clrscr();
    writeln("DEBUGGING OPTIONS:");
    writeln("");
    snprintf(buff,sizeof(buff),"  1. Trace metacommands: %s",yesnostr[DEBUG_AGT_CMD]);
    writeln(buff);
    snprintf(buff,sizeof(buff),"  2. Trace ANY metacommands: %s",yesnostr[debug_any]);
    writeln(buff);
    snprintf(buff,sizeof(buff),"  3. Trace during disambiguation: %s",
	    yesnostr[trace_disambig]);
    writeln(buff);  
    writeln("");
    writeln("(<2> and <3> are ignored if <1> is not set; option <1> can"
	    " also be changed from the main debugging menu)");
    writeln("");
    writestr("Option to toggle (0 to exit): ");
    n=read_number();
    switch(n) 
      {
      case 0:return;
      case 1:DEBUG_AGT_CMD=!DEBUG_AGT_CMD;break;
      case 2:debug_any=!debug_any;break;
      case 3:trace_disambig=!trace_disambig;break;
      default:writeln("Not a valid option");
      }
  }
}


void get_debugcmd(void)
{
  int n;
  
  for(;;) {
    writeln("DEBUGGING COMMANDS");
    writeln("");
    writeln("1. Move player          8. List Rooms");
    writeln("2. Get Noun             9. List Nouns");
    writeln("3. Move object         10. List Creatures");
    writeln("4. View/Edit object    11. List/Set Flags");
    writeln("5. Toggle Trace        12. List/Set Variables");  
    writeln("6. Set Debug Options   13. List/Set Counters");
    writeln("7. Edit User Strings");
    writeln("");
    writestr("Enter choice (0 to exit): ");
    n=read_number();
    switch(n) 
      {
      case -1:
      case 0:return;
      case 1:d_moveobj(1,-1);break;
      case 2:d_moveobj(-1,1);break;
      case 3:d_moveobj(-1,-1);break;
      case 4:obj_edit();break;
      case 5:DEBUG_AGT_CMD=!DEBUG_AGT_CMD;break;
      case 6:set_debug_options();break;
      case 7:edit_str();break;
      case 8:d_listroom();break;
      case 9:d_listnoun();break;
      case 10:d_listcreat();break;
      case 11:var_edit(&edit_flags,maxflag);break;
      case 12:var_edit(&edit_vars,maxvar);break;
      case 13:var_edit(&edit_counters,maxcounter);break;
      default:writeln("Not a valid option");
      }
    writeln("");
  };
}
