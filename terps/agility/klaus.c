/* klaus.c -- Klaustrophobia's three parts, played as one game.

   Klaustrophobia (Bob Maples, 1993; IF Archive games/agt/klaus.zip) is
   three AGT games, KLAUS1-3.D$$, run one after another by KLAUS.BAT.  At
   the end of part 1 the game says to SAVE as DONE1 and QUIT; INTER1.EXE
   then merges DONE1.$AV into the author's KEEPME.$AV, a part 2 save, and
   writes START2.$AV, which part 2's Restoration Room says to RESTORE.  Part
   2 hands on to part 3 the same way (DONE2, INTER2.EXE, KEEPME2.$AV,
   START3).  Part 3 ends in the Winner's Circle, which says to save once
   more as CLAUSE; ENDGAME.EXE then reads CLAUSE.$AV and shows a tour of the
   house (klausend.c).

   AGiliTy plays the chain in one run, as UnQuill does with multi-part
   games:

     - A SAVE after the game has said which name to save under writes the
       position as a classic save (classicsave.c) to a part file in the
       Glk work folder, named after the game's folder, without a dialog.
     - QUIT then loads the next part in place (run_game, agil.c), or in
       part 3 shows the epilogue.
     - The first RESTORE in parts 2 and 3, after the Restoration Room has
       said to, takes the part file if it was saved at the end of the
       previous part in the same folder, converts it as INTER does, and
       restores it.  Otherwise the player is asked for a file, which may
       also be a DOS save (a START file, or a DONE file, converted).

   The parts are recognised by their size, their file name and the
   classic runtime.  Every file the game's folder supplies (KEEPME,
   KEEPME2, ENDGAME.EXE, the next part) is read with fopen, as UnQuill
   reads the other parts of a game. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "agility.h"
#include "filename.h"
#include "interp.h"
#include "classicsave.h"
#include "klaus.h"

/* The .D$$ size of each part in 81-byte records, which every save of the
   part repeats on line 2.  INTER does not check it; the runtime does. */
static const long part_dsize[4] = {0, 2998, 3609, 4519};

#define NO_ROOM (-1)

/* What the game has said about restoring, in parts 2 and 3 */
typedef enum {
  RESTORE_UNSAID,  /* Nothing yet */
  RESTORE_SAID,    /* The Restoration Room said to; restore_loc is it */
  RESTORE_DONE     /* The first RESTORE there has been made */
} restore_state;

typedef struct {
  int part;              /* 1..3 while playing Klaustrophobia, else 0 */
  int save_loc;          /* Where the game said to save, or NO_ROOM */
  restore_state restore;
  int restore_loc;       /* Where it said to restore */
  int kept_loc;          /* Where the position was kept, or NO_ROOM */
  long kept_dsize, kept_adj;  /* Its .D$$ size and score adjustment */
  char say_save[40];     /* The words that tell the player to save, */
  char say_restore[40];  /* and to restore */
} klaus_state;

static const klaus_state klaus_none =
  {0, NO_ROOM, RESTORE_UNSAID, NO_ROOM, NO_ROOM, 0, 0, "", ""};
static klaus_state ks;   /* Set by klaus_setup() */


/*-------------------------------------------------------------------*/
/*  Watching the text                                                */
/*-------------------------------------------------------------------*/

/* The game says where to save and restore in the text of a room:
     part 1 "Use the name DONE1 to save the file"
     part 2 "Use the name START2 to restore the file" ... "DONE2 to save"
     part 3 "Use the name START3 to restore the file", and in the
	    Winner's Circle "Try naming the file after Aunt Edna's cat." */
static void klaus_watch(const char *s)
{
  if (s == NULL) return;
  if (strstr(s, ks.say_save) != NULL
      || (ks.part == 3 && strstr(s, "after Aunt Edna's cat") != NULL))
    ks.save_loc = loc;
  /* Once the first RESTORE is made the room may be described again */
  if (ks.part > 1 && ks.restore != RESTORE_DONE
      && strstr(s, ks.say_restore) != NULL) {
    ks.restore = RESTORE_SAID;
    ks.restore_loc = loc;
  }
}


/*-------------------------------------------------------------------*/
/*  The part file                                                    */
/*-------------------------------------------------------------------*/

/* "agility-part-" and an FNV-1a hash of the game's folder: one file per
   folder, so another copy of the game elsewhere never sees it. */
static void part_file_name(char *buf, size_t cap)
{
  char *folder = game_folder(hold_fc);

  snprintf(buf, cap, "agility-part-%08lx", fnv1a(folder, strlen(folder)));
  rfree(folder);
}

static rbool part_write(const char *text, long len)
{
  char name[40];

  part_file_name(name, sizeof name);
  return agt_write_named_file(name, text, len);
}

/* The part file's bytes, rmalloc'd, or NULL if there is none. */
static char *part_read(long *len)
{
  char name[40];

  part_file_name(name, sizeof name);
  return agt_read_named_file(name, len);
}

/*-------------------------------------------------------------------*/
/*  INTER1 and INTER2                                                */
/*-------------------------------------------------------------------*/

/* Frees the first n lines, and returns 0. */
static int free_lines(char **line, int n)
{
  while (n > 0) rfree(line[--n]);
  return 0;
}

/* A save's lines as QuickBASIC's INPUT # reads them: spaces at either end
   left out.  Returns the number of lines, or 0 if the text has one INPUT #
   would read differently (a comma, a quote, a bare CR, an empty line),
   which AGT saves never have. */
static int qb_lines(const char *text, long len, char **line, int max)
{
  const char *p = text, *end = text + len, *a;
  long l;
  int n = 0;

  while ((a = classic_next_line(&p, end, &l)) != NULL) {
    if (l == 1 && *a == 0x1A && p >= end) break;  /* DOS EOF mark */
    while (l > 0 && *a == ' ') a++, l--;
    while (l > 0 && a[l - 1] == ' ') l--;
    if (l == 0 || memchr(a, ',', l) || memchr(a, '"', l)
	|| memchr(a, '\r', l))
      return free_lines(line, n);
    if (n == max) return free_lines(line, n);
    line[n] = rmalloc(l + 1);
    memcpy(line[n], a, l);
    line[n][l] = 0;
    n++;
  }
  return n;
}

/* QuickBASIC's VAL for the plain numbers found here ("01", "1000.0",
   "1e3" and "1d3" all read as numbers). */
static double qb_val(const char *s)
{
  char buf[64], *p;
  snprintf(buf, sizeof buf, "%s", s);
  for (p = buf; *p; p++)
    if (*p == 'd' || *p == 'D') *p = 'e';
  return strtod(buf, NULL);
}

/* Lines are numbered from 1, as in classicsave.h. */
static void take_line(char **to, char **from, int line)
{
  rfree(to[line - 1]);
  to[line - 1] = rstrdup(from[line - 1]);
}

/* What INTER1 (part 1) or INTER2 (part 2) writes: the template save from
   the game's folder (KEEPME or KEEPME2, a save of the next part) with these
   lines from the DONE save, the save of the part that ended:

     lines 3..13      turns .. player location (not the name or size)
     flags            14..20 and 255, and for INTER1 also 81, 242 and 243
     variables        0..6 and 20
     noun locations   of each noun whose DONE location is 1 (carried) or
		      1000 (worn); its other lines stay the template's

   Both saves have as many lines as a save of the part being played, since
   the three parts are the same size.  Found by running the real
   EXEs in DOSBox on crafted saves; the output was the same byte for byte
   on the game's own DONE1 and DONE2.  The text is rmalloc'd, NULL if
   either save is not a Klaustrophobia save of the expected shape. */
static char *inter_convert(int part, const char *done, long done_len,
			   long *out_len)
{
  static const int flags1[] = {14,15,16,17,18,19,20,81,242,243,255,-1};
  static const int flags2[] = {14,15,16,17,18,19,20,255,-1};
  static const int vars[] = {0,1,2,3,4,5,6,20,-1};
  char **d, **k, *keep, *res;
  long keep_len, n;
  const int *f;
  int i, nd, nk;
  const int nlines = classic_num_lines();

  keep = game_folder_read(hold_fc, part == 1 ? "KEEPME.$AV" : "KEEPME2.$AV",
			  &keep_len);
  if (keep == NULL) return NULL;
  d = rmalloc(sizeof(char*) * nlines);
  k = rmalloc(sizeof(char*) * nlines);
  nd = qb_lines(done, done_len, d, nlines);
  nk = qb_lines(keep, keep_len, k, nlines);
  rfree(keep);
  res = NULL;
  if (nd == nlines && nk == nlines) {
    for (i = CSAVE_TURNS; i <= CSAVE_ROOM; i++) take_line(k, d, i);
    for (f = (part == 1 ? flags1 : flags2); *f >= 0; f++)
      take_line(k, d, classic_flag_line(*f));
    for (f = vars; *f >= 0; f++) take_line(k, d, classic_var_line(*f));
    for (i = 0; i < noun_count(); i++) {
      int line = classic_noun_loc_line(i);
      double v = qb_val(d[line - 1]);
      if (v == LOC_PLAYER || v == LOC_WORN) take_line(k, d, line);  /* carried or worn */
    }
    for (n = 0, i = 0; i < nlines; i++) n += strlen(k[i]) + 2;
    res = rmalloc(n + 1);
    for (n = 0, i = 0; i < nlines; i++) {
      size_t l = strlen(k[i]);
      memcpy(res + n, k[i], l);
      n += l;
      res[n++] = '\r';
      res[n++] = '\n';
    }
    *out_len = n;
  }
  for (i = 0; i < nd; i++) rfree(d[i]);
  for (i = 0; i < nk; i++) rfree(k[i]);
  rfree(d);
  rfree(k);
  return res;
}

/* Which part a classic save is of (from its name and size), or 0. */
static int save_part(const char *text, long len)
{
  char name[100], want[20];
  long dsize;
  int n;

  classic_save_id(text, len, name, sizeof name, &dsize);
  for (n = 1; n <= 3; n++) {
    snprintf(want, sizeof want, "KLAUS%d.DAT", n);
    if (strcmp(name, want) == 0 && dsize == part_dsize[n]) return n;
  }
  return 0;
}

/* Restores a classic save of this part, or of the part before, converted.
   0 if it is neither, or the conversion failed. */
static rbool restore_classic(const char *text, long len)
{
  int from = save_part(text, len);
  char *conv = NULL;
  long conv_len = 0;
  rbool ok;

  if (from == ks.part - 1 && from > 0) {
    conv = inter_convert(from, text, len, &conv_len);
    if (conv == NULL) return 0;
    text = conv;
    len = conv_len;
  } else if (from != ks.part)
    return 0;
  ok = classic_restore_text(text, len);
  rfree(conv);
  ks.restore = RESTORE_DONE;
  ks.save_loc = ks.kept_loc = NO_ROOM;
  if (!ok) writeln("[The save ended early; the position may be incomplete.]");
  return 1;
}


/*-------------------------------------------------------------------*/
/*  SAVE, RESTORE and QUIT                                           */
/*-------------------------------------------------------------------*/

/* SAVE; returns 1 if it kept the position for the next part */
static rbool klaus_save(void)
{
  char *text;
  long len;

  if (ks.save_loc != loc) return 0;
  text = classic_save_text(&len);
  if (text == NULL) return 0;
  if (!part_write(text, len)) {
    rfree(text);
    return 0;  /* Let the player save the usual way */
  }
  ks.kept_dsize = classic_dsize();
  ks.kept_adj = classic_score_adjustment();
  rfree(text);
  ks.kept_loc = loc;
  writeln(ks.part == 3 ? "[The position is kept for the ending.]"
	  : "[The position is kept for the next part.]");
  return 1;
}

/* RESTORE; returns 1 if it restored the position kept at the end of the
   part before, 0 if the player should be asked for a file */
static rbool klaus_restore(void)
{
  char *text;
  long len;

  if (ks.part < 2 || ks.restore != RESTORE_SAID || ks.restore_loc != loc)
    return 0;
  ks.restore = RESTORE_DONE;  /* Only the first RESTORE */
  text = part_read(&len);
  if (text == NULL) return 0;
  if (save_part(text, len) != ks.part - 1 || !restore_classic(text, len)) {
    rfree(text);
    return 0;
  }
  rfree(text);
  {
    char msg[80];
    snprintf(msg, sizeof msg,
	     "[The position saved at the end of part %d is loaded.]",
	     ks.part - 1);
    writeln(msg);
  }
  classic_restore_finish();
  return 1;
}

/* A file the player chose: a DOS save of this part or of the one before
   (a START or DONE file) is restored.  0 if it is not one. */
static rbool klaus_restore_bytes(const uchar *buf, long size)
{
  if (size < 6 || strncasecmp((const char*)buf, "KLAUS", 5) != 0)
    return 0;
  if (!restore_classic((const char*)buf, size)) return 0;
  classic_restore_finish();
  return 1;
}

/* Called when the game has ended.  If the player saved where the game said
   to and then quit, this is the end of the part: returns the next part's
   file context, or in part 3 shows the epilogue and returns NULL. */
static fc_type klaus_next_part(void)
{
  char *path, *leaf;
  fc_type nfc;
  genfile gf;
  char *err = NULL;
  char msg[300];
  int part = ks.part;

  if (!quitflag || ks.kept_loc != loc) return NULL;
  if (part == 3) {
    klaus_endgame(ks.kept_dsize, ks.kept_adj);
    return NULL;
  }
  /* KLAUS1 -> KLAUS2, in the same folder; readopen finds the .D$$ as it
     did for this part */
  path = formal_name(hold_fc, fNONE);
  leaf = path + strlen(path) - strlen(game_base(hold_fc));
  leaf[5] = '0' + part + 1;
  nfc = init_file_context(path, fDA1);
  gf = readopen(nfc, fDSS, &err);
  if (gf == NULL) {
    rfree(err);
    rfree(path);
    release_file_context(&nfc);
    snprintf(msg, sizeof msg, "[The next part, KLAUS%d, is not in the "
	     "game's folder.]", part + 1);
    writeln("");
    writeln(msg);
    return NULL;
  }
  readclose(gf);
  snprintf(msg, sizeof msg, "[The next part, %s, is loaded.]", leaf);
  rfree(path);
  writeln("");
  writeln(msg);
  writeln("");
  return nfc;
}


/*-------------------------------------------------------------------*/
/*  Recognising the parts                                            */
/*-------------------------------------------------------------------*/

static const game_hooks klaus_hooks = {
  .text = klaus_watch,
  .save = klaus_save,
  .restore = klaus_restore,
  .restore_bytes = klaus_restore_bytes,
  .next_part = klaus_next_part
};

void klaus_setup(void)
{
  const char *name = game_base(hold_fc);
  int n;

  ks = klaus_none;
  hooks = NULL;
  if (agt_is_me() || first_noun != 300
      || strlen(name) != 6 || strncasecmp(name, "KLAUS", 5) != 0)
    return;
  n = name[5] - '0';
  if (n < 1 || n > 3) return;
  if (classic_dsize() != part_dsize[n]) return;
  ks.part = n;
  snprintf(ks.say_save, sizeof ks.say_save, "Use the name DONE%d to save", n);
  snprintf(ks.say_restore, sizeof ks.say_restore,
	   "Use the name START%d to restore", n);
  hooks = &klaus_hooks;
}
