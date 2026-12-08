/* classicsave.c -- saves in the format of the original DOS runtimes.

   AGT 1.7's runtimes (RUN.EXE 1.x, RUNB, RUNF 1.5F) save the game as text,
   one value per CRLF line, in a fixed order (saverest.pa4, Save and
   Restore).  AGiliTy has its own binary saves; this file writes and reads
   the old text form for the two places that need it:

     - Klaustrophobia (klaus.c), whose three parts hand the game on through
       such saves, converted between parts by the author's INTER programs;
     - the test harness's #classicsave and #classicrestore commands, which
       move a position between AGiliTy and the real runtime in DOSBox.

   The Master's Edition runtime saves differently and is not covered. */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "agility.h"
#include "interp.h"
#include "exec.h"


/*-------------------------------------------------------------------*/
/*  The game's name and size, as the runtime checks them              */
/*-------------------------------------------------------------------*/

/* The .D$$ size in 81-byte records (FileSize of a file of String[80]),
   which the runtime keeps in line 2 of a save; 0 if there is no .D$$. */
long classic_dsize(void)
{
  genfile gf;
  char *err = NULL;
  long n = 0;

  gf = readopen(hold_fc, fDSS, &err);
  if (gf != NULL) {
    n = binsize(gf) / 81;
    readclose(gf);
  }
  return n;
}

/* Line 1 of a save: the game's file name, upper case, with .DAT. */
void classic_game_name(char *buf, size_t cap)
{
  char *name, *base, *p;

  name = formal_name(hold_fc, fNONE);
  base = strrchr(name, '/');
  base = base ? base + 1 : name;
  snprintf(buf, cap, "%s.DAT", base);
  for (p = buf; *p; p++) *p = toupper((unsigned char)*p);
  rfree(name);
}


/*-------------------------------------------------------------------*/
/*  Writing                                                           */
/*-------------------------------------------------------------------*/

static char *out_buf;
static long out_len, out_cap;

static void out(const char *fmt, ...)
{
  char line[300];
  va_list ap;
  int n;

  va_start(ap, fmt);
  n = vsnprintf(line, sizeof line - 2, fmt, ap);
  va_end(ap);
  if (n < 0) n = 0;
  if (n > (int)sizeof line - 3) n = sizeof line - 3;
  line[n++] = '\r';
  line[n++] = '\n';
  if (out_len + n > out_cap) {
    out_cap = (out_len + n) * 2 + 4096;
    out_buf = rrealloc(out_buf, out_cap);
  }
  memcpy(out_buf + out_len, line, n);
  out_len += n;
}

static void out_bool(int b, const char *yes, const char *no)
{
  out("%s", b ? yes : no);
}

static int count_at(int where)
{
  int i, n = 0;
  nounloop(i)
    if (noun[i].location == where) n++;
  return n;
}

/* The score adjustment the runtime saves (line 6).  Classic AGT scores the
   adjustment plus the points of the rooms seen and of the visible nouns and
   creatures (execsubs.pa4 ScoreValue); AGiliTy's tscore holds all three,
   and objscore is the object part. */
long classic_score_adjustment(void)
{
  long adj;
  int i;

  adj = tscore - objscore;
  for (i = 0; i <= maxroom - first_room; i++)
    if (room[i].seen) adj -= room[i].points;
  return adj;
}

/* The game's state as the text of a classic save, rmalloc'd; its length
   goes in *len.  NULL for a Master's Edition game. */
char *classic_save_text(long *len)
{
  char name[256];
  int i, d, nvars;
  char *res;

  if (aver >= AGTME10) return NULL;
  out_buf = NULL;
  out_len = out_cap = 0;

  classic_game_name(name, sizeof name);
  out("%s", name);
  out("%ld", classic_dsize());
  /* In AGT 1.7 SAVE is an ordinary command: run.pas counts its turn before
     running it and saverest.pa4 writes that count, while the counters are
     written before the turn's Animate, as they stand now.  RUNB restoring
     a turn-1568 save and saving at once writes 1569. */
  out("%d", turncnt + 1);
  out("1");                                 /* saves */
  out("0");                                 /* restores */
  out("%ld", classic_score_adjustment());
  out("%d", treas_room);
  out("%ld", max_score);
  out("%d", max_lives - curr_lives + 1);    /* lives used + 1 */
  out("%d", count_at(1));
  out("%d", count_at(1000));
  out_bool(verboseflag, "verbose", "brief");
  out("%d", loc + first_room);
  for (i = 0; i <= 255; i++)
    out_bool(i <= FLAG_NUM && flag[i], "TRUE", "FALSE");
  /* The small runtime (nouns from 200) keeps counters and variables
     0..25, the big one (nouns from 300) 0..50 (declare.pa3).  A counter
     that is off is -1 in AGiliTy and 0 in the original. */
  nvars = (first_noun < 300) ? 25 : 50;
  for (i = 0; i <= nvars; i++)
    out("%d", i <= CNT_NUM && agt_counter[i] > 0 ? agt_counter[i] : 0);
  for (i = 0; i <= nvars; i++)
    out("%ld", i <= VAR_NUM ? (long)agt_var[i] : 0L);
  for (i = 0; i <= maxroom - first_room; i++) {
    out_bool(room[i].seen, "has", "has not");
    out("%d", count_at(i + first_room));
    for (d = 0; d < 12; d++)
      out("%d", room[i].path[d]);
  }
  nounloop(i) {
    out_bool(noun[i].open, "open", "closed");
    out_bool(noun[i].on, "on", "off");
    out_bool(noun[i].locked, "locked", "unlocked");
    out_bool(noun[i].shootable, "can_shoot", "cant_shoot");
    out("%d", noun[i].num_shots);
    out("%d", noun[i].location);
    out("%d", count_at(i + first_noun));
    out("%s", noun[i].position && noun[i].position[0]
        ? noun[i].position : "none");
  }
  creatloop(i) {
    out("%d", creature[i].location);
    out("%d", count_at(i + first_creat));
    out("%d", creature[i].counter);
    out("%d", creature[i].timecounter);
    out_bool(creature[i].groupmemb, "TRUE", "FALSE");
  }
  res = out_buf;
  *len = out_len;
  out_buf = NULL;
  return res;
}


/*-------------------------------------------------------------------*/
/*  Reading                                                           */
/*-------------------------------------------------------------------*/

static const char *in_p, *in_end;
static rbool in_short;

/* The next line, without its line end; "" (and in_short set) past the
   end. */
static char *in_line(void)
{
  static char buf[300];
  size_t n = 0;

  if (in_p >= in_end) {
    in_short = 1;
    buf[0] = 0;
    return buf;
  }
  while (in_p < in_end && *in_p != '\n') {
    if (n < sizeof buf - 1) buf[n++] = *in_p;
    in_p++;
  }
  if (in_p < in_end) in_p++;
  while (n > 0 && buf[n - 1] == '\r') n--;
  buf[n] = 0;
  return buf;
}

/* Pascal Val() on a line: the leading number, 0 if none. */
static long in_num(void)
{
  return strtol(in_line(), NULL, 10);
}

/* Whether a and b are the same once spaces at either end are left out. */
rbool classic_same_trimmed(const char *a, const char *b)
{
  size_t la, lb;
  while (*a == ' ') a++;
  while (*b == ' ') b++;
  la = strlen(a);
  lb = strlen(b);
  while (la > 0 && a[la - 1] == ' ') la--;
  while (lb > 0 && b[lb - 1] == ' ') lb--;
  return la == lb && strncmp(a, b, la) == 0;
}

/* The runtime tests st = 'TRUE' and so on.  INTER's output has no spaces
   around words, and the runtime's own saves none either. */
static int in_bool(const char *yes)
{
  return classic_same_trimmed(in_line(), yes);
}

/* Line n (from 1) of a classic save's text, into buf; 0 if it is short. */
rbool classic_text_line(const char *text, long len, int n,
			char *buf, size_t cap)
{
  const char *p = text, *end = text + len, *q;
  size_t k;

  for (; n > 1; n--) {
    while (p < end && *p != '\n') p++;
    if (p >= end) return 0;
    p++;
  }
  if (p >= end) return 0;
  for (q = p; q < end && *q != '\n' && *q != '\r'; q++);
  k = q - p;
  if (k >= cap) k = cap - 1;
  memcpy(buf, p, k);
  buf[k] = 0;
  return 1;
}

/* Reads a classic save's text into AGiliTy's state, as the runtime's own
   Restore does.  It does not check the game's name or the .D$$ size (the
   runtime refuses a save of another game; the callers check or warn).  The
   item counts the save keeps (carried, worn, and the contents of each room
   and noun) are left out: AGiliTy works them out from locations.  Returns 0
   if the text ended early, leaving the state partly read.

   classic_restore_finish() then describes the room. */
rbool classic_restore_text(const char *text, long len)
{
  long adj, lives;
  int i, d, nvars, room_no;
  char *s;

  in_p = text;
  in_end = text + len;
  in_short = 0;

  in_line();                              /* game name */
  in_num();                               /* .D$$ size */
  turncnt = (int)in_num();
  in_num();                               /* saves */
  in_num();                               /* restores */
  adj = in_num();
  treas_room = (int)in_num();
  max_score = in_num();
  lives = in_num();                       /* lives used + 1 */
  curr_lives = (int)(max_lives - lives + 1);
  if (curr_lives < 0) curr_lives = 0;
  in_num();                               /* items carried */
  in_num();                               /* items worn */
  verboseflag = in_bool("verbose");
  room_no = (int)in_num();
  for (i = 0; i <= 255; i++) {
    int b = in_bool("TRUE");
    if (i <= FLAG_NUM) flag[i] = b;
  }
  nvars = (first_noun < 300) ? 25 : 50;
  for (i = 0; i <= nvars; i++) {
    long c = in_num();
    if (i <= CNT_NUM) agt_counter[i] = (c > 0) ? (short)c : -1;
  }
  for (i = 0; i <= nvars; i++) {
    long v = in_num();
    if (i <= VAR_NUM) agt_var[i] = v;
  }
  for (i = 0; i <= maxroom - first_room; i++) {
    room[i].seen = in_bool("has");
    in_num();                             /* nouns inside */
    for (d = 0; d < 12; d++)
      room[i].path[d] = (integer)in_num();
  }
  nounloop(i) {
    noun[i].open = in_bool("open");
    noun[i].on = in_bool("on");
    noun[i].locked = in_bool("locked");
    noun[i].shootable = in_bool("can_shoot");
    noun[i].num_shots = (integer)in_num();
    noun[i].location = (integer)in_num();
    in_num();                             /* nouns inside */
    /* Kept verbatim: RUNB writes back the string it read, so a position
       INTER trimmed stays trimmed (" in your wallet " in KEEPME, "in
       your wallet" in START2 and in RUNB's later saves). */
    s = in_line();
    if (classic_same_trimmed(s, "none") || classic_same_trimmed(s, "")) {
      noun[i].position = NULL;
      noun[i].pos_prep = 0;
    } else if (noun[i].initpos != NULL && strcmp(s, noun[i].initpos) == 0) {
      noun[i].position = noun[i].initpos;
      noun[i].pos_prep = -1;
    } else {
      noun[i].position = rstrdup(s);
      noun[i].pos_prep = -1;
    }
    noun[i].pos_name = 0;
  }
  creatloop(i) {
    creature[i].location = (integer)in_num();
    in_num();                             /* nouns inside */
    creature[i].counter = (integer)in_num();
    creature[i].timecounter = (integer)in_num();
    creature[i].groupmemb = in_bool("TRUE");
  }

  loc = room_no - first_room;
  if (loc < 0 || loc > maxroom - first_room) loc = 0;
  /* A restore at the first prompt would otherwise keep the new game's
     pending state: NewLife true (games test it to set themselves up), the
     first-visit flags, and a look and autoverb still to run. */
  newlife_flag = first_visit_flag = room_firstdesc = 0;
  do_look = do_autoverb = 0;
  init_vals();                            /* contents lists, objscore=0 */
  tscore = adj;
  for (i = 0; i <= maxroom - first_room; i++)
    if (room[i].seen) tscore += room[i].points;
  return !in_short;
}

/* After classic_restore_text(): describe the room, run the end-of-command
   counter tick, and settle the score. */
void classic_restore_finish(void)
{
  look_room();
  /* RUNB's Restore is a command like any other (execute.pa4), and the
     main loop (run.pas) follows every command with Animate, which moves
     each running counter on by one (animate.pa4).  A save holds the
     counters from before that, so a restored game is one tick on from
     the file: restoring QSAND (Cnt44 8) and saving at once writes Cnt44
     9, and the dinner gong (Cnt44 10) rings on the second command after
     the restore.  The turn count is the file's; RUNB counts the turn
     before running the command, and Restore overwrites it. */
  animate_turn();
  recompute_score();
  old_score = tscore;
  set_statline();
}
