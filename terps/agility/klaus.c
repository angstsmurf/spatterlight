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
#include "interp.h"

#ifdef GLK
#include "glk.h"
#endif

#define FC(x) ((file_context_rec*)(x))

/* The .D$$ size of each part in 81-byte records, which every save of the
   part repeats on line 2.  INTER does not check it; the runtime does. */
static const long part_dsize[4] = {0, 2998, 3609, 4519};

/* A classic save of Klaustrophobia (RUNB, nouns 300..499) has this many
   lines.  See convert() for where they are. */
#define NLINES 6643

static int save_loc = -1;     /* Where the game said to save, or -1 */
static int restore_loc = -1;  /* Where it said to restore, until the first
				 RESTORE there */
static int kept_loc = -1;     /* Where the position was kept, or -1 */
static long kept_dsize, kept_adj;  /* Lines 2 and 6 of the kept save */


/*-------------------------------------------------------------------*/
/*  Recognising the parts                                            */
/*-------------------------------------------------------------------*/

/* The game's folder, with its separator, "" for the current one, and its
   file name without the extension.  Without PATH_SEP (the Unix and Glk
   builds) filename.c leaves the folder in the short name. */
static char folder_buf[1024];

static const char *game_base(void)
{
  const char *name = FC(hold_fc)->shortname, *slash;

  if (name == NULL) return "";
  slash = strrchr(name, '/');
  return slash ? slash + 1 : name;
}

static const char *game_folder(void)
{
  const char *name = FC(hold_fc)->shortname;
  size_t n;

  snprintf(folder_buf, sizeof folder_buf, "%s",
	   FC(hold_fc)->path ? FC(hold_fc)->path : "");
  if (name != NULL) {
    n = strlen(folder_buf);
    if (game_base() - name < (long)(sizeof folder_buf - n)) {
      memcpy(folder_buf + n, name, game_base() - name);
      folder_buf[n + (game_base() - name)] = 0;
    }
  }
  return folder_buf;
}

void klaus_setup(void)
{
  const char *name = game_base();
  long dsize;
  int n;

  klaus_part = 0;
  save_loc = restore_loc = kept_loc = -1;
  if (aver >= AGTME10 || first_noun != 300
      || strlen(name) != 6 || strncasecmp(name, "KLAUS", 5) != 0)
    return;
  n = name[5] - '0';
  if (n < 1 || n > 3) return;
  dsize = classic_dsize();
  if (dsize != part_dsize[n]) return;
  klaus_part = n;
}

/* The game says where to save and restore in the text of a room:
     part 1 "Use the name DONE1 to save the file"
     part 2 "Use the name START2 to restore the file" ... "DONE2 to save"
     part 3 "Use the name START3 to restore the file", and in the
	    Winner's Circle "Try naming the file after Aunt Edna's cat." */
void klaus_watch(const char *s)
{
  char want[40];

  if (!klaus_part || s == NULL) return;
  snprintf(want, sizeof want, "Use the name DONE%d to save", klaus_part);
  if (strstr(s, want) != NULL
      || (klaus_part == 3 && strstr(s, "after Aunt Edna's cat") != NULL))
    save_loc = loc;
  snprintf(want, sizeof want, "Use the name START%d to restore", klaus_part);
  /* -2: the first RESTORE has been made; the room may be described again */
  if (klaus_part > 1 && restore_loc != -2 && strstr(s, want) != NULL)
    restore_loc = loc;
}


/*-------------------------------------------------------------------*/
/*  The part file                                                    */
/*-------------------------------------------------------------------*/

/* "agility-part-" and an FNV-1a hash of the game's folder: one file per
   folder, so another copy of the game elsewhere never sees it. */
static void part_file_name(char *buf, size_t cap)
{
  unsigned long hash = 0x811C9DC5UL;
  const char *p;

  for (p = game_folder(); *p; p++)
    hash = ((hash ^ (uchar)*p) * 0x01000193UL) & 0xFFFFFFFFUL;
  snprintf(buf, cap, "agility-part-%08lx", hash);
}

static rbool part_write(const char *text, long len)
{
  char name[40];
#ifdef GLK
  frefid_t fref;
  strid_t str;

  part_file_name(name, sizeof name);
  fref = glk_fileref_create_by_name(fileusage_SavedGame | fileusage_BinaryMode,
				    name, 0);
  if (fref == NULL) return 0;
  str = glk_stream_open_file(fref, filemode_Write, 0);
  glk_fileref_destroy(fref);
  if (str == NULL) return 0;
  glk_put_buffer_stream(str, (char *)text, (glui32)len);
  glk_stream_close(str, NULL);
  return 1;
#else
  FILE *f;

  part_file_name(name, sizeof name);
  f = fopen(name, "wb");
  if (f == NULL) return 0;
  fwrite(text, 1, len, f);
  fclose(f);
  return 1;
#endif
}

/* The part file's bytes, rmalloc'd, or NULL if there is none. */
static char *part_read(long *len)
{
  char name[40];
  char *buf = NULL;
  long n = 0, cap = 0;
#ifdef GLK
  frefid_t fref;
  strid_t str;
  char chunk[4096];
  glui32 got;

  part_file_name(name, sizeof name);
  fref = glk_fileref_create_by_name(fileusage_SavedGame | fileusage_BinaryMode,
				    name, 0);
  if (fref == NULL) return NULL;
  if (!glk_fileref_does_file_exist(fref)) {
    glk_fileref_destroy(fref);
    return NULL;
  }
  str = glk_stream_open_file(fref, filemode_Read, 0);
  glk_fileref_destroy(fref);
  if (str == NULL) return NULL;
  while ((got = glk_get_buffer_stream(str, chunk, sizeof chunk)) > 0) {
    if (n + (long)got > cap) {
      cap = (n + got) * 2;
      buf = rrealloc(buf, cap);
    }
    memcpy(buf + n, chunk, got);
    n += got;
  }
  glk_stream_close(str, NULL);
#else
  FILE *f;
  char chunk[4096];
  size_t got;

  part_file_name(name, sizeof name);
  f = fopen(name, "rb");
  if (f == NULL) return NULL;
  while ((got = fread(chunk, 1, sizeof chunk, f)) > 0) {
    if (n + (long)got > cap) {
      cap = (n + got) * 2;
      buf = rrealloc(buf, cap);
    }
    memcpy(buf + n, chunk, got);
    n += got;
  }
  fclose(f);
#endif
  *len = n;
  return buf;
}

/* A file in the game's folder, as it is named or in lower case; its
   bytes, rmalloc'd, or NULL.  Also used for the Master's Edition order
   form (agil.c). */
char *game_folder_read(const char *file, long *len)
{
  char path[1024], lower[64];
  FILE *f;
  char *buf;
  long n;
  int i;

  snprintf(path, sizeof path, "%s%s", game_folder(), file);
  f = fopen(path, "rb");
  if (f == NULL) {
    for (i = 0; file[i] && i < (int)sizeof lower - 1; i++)
      lower[i] = tolower((uchar)file[i]);
    lower[i] = 0;
    snprintf(path, sizeof path, "%s%s", game_folder(), lower);
    f = fopen(path, "rb");
  }
  if (f == NULL) return NULL;
  fseek(f, 0, SEEK_END);
  n = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (n <= 0 || n > 0x100000) {
    fclose(f);
    return NULL;
  }
  buf = rmalloc(n);
  if (fread(buf, 1, n, f) != (size_t)n) {
    fclose(f);
    rfree(buf);
    return NULL;
  }
  fclose(f);
  *len = n;
  return buf;
}


/*-------------------------------------------------------------------*/
/*  INTER1 and INTER2                                                */
/*-------------------------------------------------------------------*/

/* A save's lines as QuickBASIC's INPUT # reads them: spaces at either end
   left out.  Returns the number of lines, or 0 if the text has one INPUT #
   would read differently (a comma, a quote, an empty line), which AGT saves
   never have. */
static int qb_lines(const char *text, long len, char **line, int max)
{
  const char *p = text, *end = text + len, *q, *a, *b;
  int n = 0;

  while (p < end) {
    for (q = p; q < end && *q != '\r' && *q != '\n'; q++);
    a = p;
    b = q;
    p = q;
    if (p < end && *p == '\r') p++;
    if (p < end && *p == '\n') p++;
    if (b - a == 1 && *a == 0x1A && p >= end) break;  /* DOS EOF mark */
    while (a < b && *a == ' ') a++;
    while (b > a && b[-1] == ' ') b--;
    if (a == b || memchr(a, ',', b - a) || memchr(a, '"', b - a)) return 0;
    if (n == max) return 0;
    line[n] = rmalloc(b - a + 1);
    memcpy(line[n], a, b - a);
    line[n][b - a] = 0;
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

/* What INTER1 (part 1) or INTER2 (part 2) writes: the template save from
   the game's folder (KEEPME or KEEPME2, a save of the next part) with these
   lines from the DONE save, the save of the part that ended:

     lines 3..13      turns .. player location (not the name or size)
     flags            14..20 and 255, and for INTER1 also 81, 242 and 243
     variables        0..6 and 20
     noun locations   of each noun whose DONE location is 1 (carried) or
		      1000 (worn); its other lines stay the template's

   Lines are numbered from 1 here; flag f is line 14+f, variable v line
   321+v, and noun n's location line 4544+8n+5.  Found by running the real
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

  keep = game_folder_read(part == 1 ? "KEEPME.$AV" : "KEEPME2.$AV", &keep_len);
  if (keep == NULL) return NULL;
  d = rmalloc(sizeof(char*) * NLINES);
  k = rmalloc(sizeof(char*) * NLINES);
  nd = qb_lines(done, done_len, d, NLINES);
  nk = qb_lines(keep, keep_len, k, NLINES);
  rfree(keep);
  res = NULL;
  if (nd == NLINES && nk == NLINES) {
#define TAKE(line) (rfree(k[(line)-1]), k[(line)-1]=rstrdup(d[(line)-1]))
    for (i = 3; i <= 13; i++) TAKE(i);
    for (f = (part == 1 ? flags1 : flags2); *f >= 0; f++) TAKE(14 + *f);
    for (f = vars; *f >= 0; f++) TAKE(321 + *f);
    for (i = 0; i < 200; i++) {
      double v = qb_val(d[4544 + 8*i + 5 - 1]);
      if (v == 1 || v == 1000) TAKE(4544 + 8*i + 5);
    }
#undef TAKE
    for (n = 0, i = 0; i < NLINES; i++) n += strlen(k[i]) + 2;
    res = rmalloc(n + 1);
    for (n = 0, i = 0; i < NLINES; i++) {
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
  char line[100], want[20];
  int n;

  if (!classic_text_line(text, len, 1, line, sizeof line)) return 0;
  for (n = 1; n <= 3; n++) {
    snprintf(want, sizeof want, "KLAUS%d.DAT", n);
    if (classic_same_trimmed(line, want)) break;
  }
  if (n > 3) return 0;
  if (!classic_text_line(text, len, 2, line, sizeof line)
      || strtol(line, NULL, 10) != part_dsize[n])
    return 0;
  return n;
}

/* Restores a classic save of this part, or of the part before, converted.
   0 if it is neither, or the conversion failed. */
static rbool restore_classic(const char *text, long len)
{
  int from = save_part(text, len);
  char *conv = NULL;
  long conv_len = 0;
  rbool ok;

  if (from == klaus_part - 1 && from > 0) {
    conv = inter_convert(from, text, len, &conv_len);
    if (conv == NULL) return 0;
    text = conv;
    len = conv_len;
  } else if (from != klaus_part)
    return 0;
  ok = classic_restore_text(text, len);
  rfree(conv);
  restore_loc = -2;
  save_loc = kept_loc = -1;
  if (!ok) writeln("[The save ended early; the position may be incomplete.]");
  return 1;
}


/*-------------------------------------------------------------------*/
/*  SAVE, RESTORE and QUIT                                           */
/*-------------------------------------------------------------------*/

rbool klaus_save(void)
{
  char *text, line[40];
  long len;

  if (!klaus_part || save_loc != loc) return 0;
  text = classic_save_text(&len);
  if (text == NULL) return 0;
  if (!part_write(text, len)) {
    rfree(text);
    return 0;  /* Let the player save the usual way */
  }
  classic_text_line(text, len, 2, line, sizeof line);
  kept_dsize = strtol(line, NULL, 10);
  classic_text_line(text, len, 6, line, sizeof line);
  kept_adj = strtol(line, NULL, 10);
  rfree(text);
  kept_loc = loc;
  writeln(klaus_part == 3 ? "[The position is kept for the ending.]"
	  : "[The position is kept for the next part.]");
  return 1;
}

int klaus_restore(void)
{
  char *text;
  long len;

  if (klaus_part < 2 || restore_loc != loc) return 0;
  restore_loc = -2;  /* Only the first RESTORE */
  text = part_read(&len);
  if (text == NULL) return 0;
  if (save_part(text, len) != klaus_part - 1 || !restore_classic(text, len)) {
    rfree(text);
    return 0;
  }
  rfree(text);
  {
    char msg[80];
    snprintf(msg, sizeof msg,
	     "[The position saved at the end of part %d is loaded.]",
	     klaus_part - 1);
    writeln(msg);
  }
  classic_restore_finish();
  return 1;
}

/* A file the player chose: a DOS save of this part or of the one before
   (a START or DONE file) is restored.  -1 if it is not one, else 1. */
int klaus_restore_bytes(const uchar *buf, long size)
{
  if (!klaus_part || size < 6 || strncasecmp((const char*)buf, "KLAUS", 5) != 0)
    return -1;
  if (!restore_classic((const char*)buf, size)) return -1;
  classic_restore_finish();
  return 1;
}

/* Called when the game has ended.  If the player saved where the game said
   to and then quit, this is the end of the part: returns the next part's
   file context, or in part 3 shows the epilogue and returns NULL. */
fc_type klaus_next_part(void)
{
  char path[1100];
  fc_type nfc;
  genfile gf;
  char *err = NULL;
  char msg[300];
  int part = klaus_part;

  klaus_part = 0;
  if (!part || !quitflag || kept_loc != loc) return NULL;
  if (part == 3) {
    klaus_endgame(game_folder(), kept_dsize, kept_adj);
    return NULL;
  }
  /* KLAUS1 -> KLAUS2, in the same folder; readopen finds the .D$$ as it
     did for this part */
  snprintf(path, sizeof path, "%s%s", game_folder(), game_base());
  path[strlen(game_folder()) + 5] = '0' + part + 1;
  nfc = init_file_context(path, fDA1);
  gf = readopen(nfc, fDSS, &err);
  if (gf == NULL) {
    rfree(err);
    release_file_context(&nfc);
    snprintf(msg, sizeof msg, "[The next part, KLAUS%d, is not in the "
	     "game's folder.]", part + 1);
    writeln("");
    writeln(msg);
    return NULL;
  }
  readclose(gf);
  snprintf(msg, sizeof msg, "[The next part, %s, is loaded.]",
	   path + strlen(game_folder()));
  writeln("");
  writeln(msg);
  writeln("");
  return nfc;
}
