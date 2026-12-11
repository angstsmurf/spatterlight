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
#include "classicsave.h"


/* A classic save always holds flags 0..CLASSIC_MAX_FLAG. */
#define CLASSIC_MAX_FLAG 255

/* The small runtime (nouns from 200) keeps counters and variables 0..25,
   the big one (nouns from 300) 0..50 (declare.pa3). */
static int classic_max_var(void)
{
  return (first_noun < 300) ? 25 : 50;
}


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

/* The text being written */
typedef struct {
  char *buf;
  long len, cap;
} writer;

static void out(writer *w, const char *fmt, ...) AGT_PRINTF(2, 3);

static void out(writer *w, const char *fmt, ...)
{
  char line[300];
  va_list args;
  int n;

  va_start(args, fmt);
  n = vsnprintf(line, sizeof line - 2, fmt, args);
  va_end(args);
  if (n < 0) n = 0;
  if (n > (int)sizeof line - 3) n = sizeof line - 3;
  line[n++] = '\r';
  line[n++] = '\n';
  if (w->len + n > w->cap) {
    w->cap = (w->len + n) * 2 + 4096;
    w->buf = rrealloc(w->buf, w->cap);
  }
  memcpy(w->buf + w->len, line, n);
  w->len += n;
}

static void out_bool(writer *w, int b, const char *yes, const char *no)
{
  out(w, "%s", b ? yes : no);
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
static long classic_score_adjustment(void)
{
  long adj;
  int i;

  adj = tscore - objscore;
  for (i = 0; i < room_count(); i++)
    if (room[i].seen) adj -= room[i].points;
  return adj;
}

/* The game's state as the text of a classic save, rmalloc'd; its length
   goes in *len.  NULL for a Master's Edition game. */
char *classic_save_text(long *len)
{
  writer wr = {NULL, 0, 0}, *w = &wr;
  char name[256];
  int i, d, nvars;

  if (agt_is_me()) return NULL;

  classic_game_name(name, sizeof name);
  out(w, "%s", name);
  out(w, "%ld", classic_dsize());
  /* In AGT 1.7 SAVE is an ordinary command: run.pas counts its turn before
     running it and saverest.pa4 writes that count, while the counters are
     written before the turn's Animate, as they stand now.  RUNB restoring
     a turn-1568 save and saving at once writes 1569. */
  out(w, "%d", turncnt + 1);
  out(w, "1");                                 /* saves */
  out(w, "0");                                 /* restores */
  out(w, "%ld", classic_score_adjustment());
  out(w, "%d", treas_room);
  out(w, "%ld", max_score);
  out(w, "%d", max_lives - curr_lives + 1);    /* lives used + 1 */
  out(w, "%d", count_at(LOC_PLAYER));
  out(w, "%d", count_at(LOC_WORN));
  out_bool(w, verboseflag, "verbose", "brief");
  out(w, "%d", loc + first_room);
  for (i = 0; i <= CLASSIC_MAX_FLAG; i++)
    out_bool(w, i <= FLAG_NUM && flag[i], "TRUE", "FALSE");
  /* A counter that is off is -1 in AGiliTy and 0 in the original. */
  nvars = classic_max_var();
  for (i = 0; i <= nvars; i++)
    out(w, "%d", i <= CNT_NUM && agt_counter[i] > 0 ? agt_counter[i] : 0);
  for (i = 0; i <= nvars; i++)
    out(w, "%ld", i <= VAR_NUM ? (long)agt_var[i] : 0L);
  for (i = 0; i < room_count(); i++) {
    out_bool(w, room[i].seen, "has", "has not");
    out(w, "%d", count_at(i + first_room));
    for (d = 0; d < NUM_DIRS; d++)
      out(w, "%d", room[i].path[d]);
  }
  nounloop(i) {
    out_bool(w, noun[i].open, "open", "closed");
    out_bool(w, noun[i].on, "on", "off");
    out_bool(w, noun[i].locked, "locked", "unlocked");
    out_bool(w, noun[i].shootable, "can_shoot", "cant_shoot");
    out(w, "%d", noun[i].num_shots);
    out(w, "%d", noun[i].location);
    out(w, "%d", count_at(i + first_noun));
    out(w, "%s", noun[i].position && noun[i].position[0]
        ? noun[i].position : "none");
  }
  creatloop(i) {
    out(w, "%d", creature[i].location);
    out(w, "%d", count_at(i + first_creat));
    out(w, "%d", creature[i].counter);
    out(w, "%d", creature[i].timecounter);
    out_bool(w, creature[i].groupmemb, "TRUE", "FALSE");
  }
  *len = w->len;
  return w->buf;
}


/*-------------------------------------------------------------------*/
/*  Reading                                                           */
/*-------------------------------------------------------------------*/

/* The text being read */
typedef struct {
  const char *p, *end;
  rbool short_text;  /* Set when a line past the end was asked for */
  char line[300];    /* The last line read */
} reader;

/* The next line, without its line end, in r->line; "" (and short_text
   set) past the end. */
static char *in_line(reader *r)
{
  size_t n = 0;

  if (r->p >= r->end) {
    r->short_text = 1;
    r->line[0] = 0;
    return r->line;
  }
  while (r->p < r->end && *r->p != '\n') {
    if (n < sizeof r->line - 1) r->line[n++] = *r->p;
    r->p++;
  }
  if (r->p < r->end) r->p++;
  while (n > 0 && r->line[n - 1] == '\r') n--;
  r->line[n] = 0;
  return r->line;
}

/* Pascal Val() on a line: the leading number, 0 if none. */
static long in_num(reader *r)
{
  return strtol(in_line(r), NULL, 10);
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
static int in_bool(reader *r, const char *yes)
{
  return classic_same_trimmed(in_line(r), yes);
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
  reader rd, *r = &rd;
  long adj, lives;
  int i, d, nvars, room_no;
  char *s;

  rd.p = text;
  rd.end = text + len;
  rd.short_text = 0;

  in_line(r);                              /* game name */
  in_num(r);                               /* .D$$ size */
  turncnt = (int)in_num(r);
  in_num(r);                               /* saves */
  in_num(r);                               /* restores */
  adj = in_num(r);
  treas_room = (int)in_num(r);
  max_score = in_num(r);
  lives = in_num(r);                       /* lives used + 1 */
  curr_lives = (int)(max_lives - lives + 1);
  if (curr_lives < 0) curr_lives = 0;
  in_num(r);                               /* items carried */
  in_num(r);                               /* items worn */
  verboseflag = in_bool(r, "verbose");
  room_no = (int)in_num(r);
  for (i = 0; i <= CLASSIC_MAX_FLAG; i++) {
    int b = in_bool(r, "TRUE");
    if (i <= FLAG_NUM) flag[i] = b;
  }
  nvars = classic_max_var();
  for (i = 0; i <= nvars; i++) {
    long c = in_num(r);
    if (i <= CNT_NUM) agt_counter[i] = (c > 0) ? (short)c : -1;
  }
  for (i = 0; i <= nvars; i++) {
    long v = in_num(r);
    if (i <= VAR_NUM) agt_var[i] = v;
  }
  for (i = 0; i < room_count(); i++) {
    room[i].seen = in_bool(r, "has");
    in_num(r);                             /* nouns inside */
    for (d = 0; d < NUM_DIRS; d++)
      room[i].path[d] = (integer)in_num(r);
  }
  nounloop(i) {
    noun[i].open = in_bool(r, "open");
    noun[i].on = in_bool(r, "on");
    noun[i].locked = in_bool(r, "locked");
    noun[i].shootable = in_bool(r, "can_shoot");
    noun[i].num_shots = (integer)in_num(r);
    noun[i].location = (integer)in_num(r);
    in_num(r);                             /* nouns inside */
    /* Kept verbatim: RUNB writes back the string it read, so a position
       INTER trimmed stays trimmed (" in your wallet " in KEEPME, "in
       your wallet" in START2 and in RUNB's later saves). */
    s = in_line(r);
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
    creature[i].location = (integer)in_num(r);
    in_num(r);                             /* nouns inside */
    creature[i].counter = (integer)in_num(r);
    creature[i].timecounter = (integer)in_num(r);
    creature[i].groupmemb = in_bool(r, "TRUE");
  }

  loc = room_no - first_room;
  if (loc < 0 || loc >= room_count()) loc = 0;
  /* A restore at the first prompt would otherwise keep the new game's
     pending state: NewLife true (games test it to set themselves up), the
     first-visit flags, and a look and autoverb still to run. */
  newlife_flag = first_visit_flag = room_firstdesc = 0;
  do_look = do_autoverb = 0;
  init_vals();                            /* contents lists, objscore=0 */
  tscore = adj;
  for (i = 0; i < room_count(); i++)
    if (room[i].seen) tscore += room[i].points;
  return !r->short_text;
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
