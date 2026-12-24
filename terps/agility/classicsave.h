/* classicsave.h -- saves in the format of the original DOS runtimes
   (classicsave.c).  Used by Klaustrophobia (klaus.c) and the test
   harness's #classicsave / #classicrestore. */

#ifndef CLASSICSAVE_H
#define CLASSICSAVE_H

/* The lines of a save, numbered from 1.  classic_save_text() checks that
   it writes them where these say. */
enum {
  CSAVE_NAME=1,     /* "GAME.DAT" */
  CSAVE_DSIZE,      /* .D$$ size in 81-byte records */
  CSAVE_TURNS,
  CSAVE_SAVES, CSAVE_RESTORES,
  CSAVE_ADJ,        /* Score adjustment */
  CSAVE_TREAS_ROOM,
  CSAVE_MAX_SCORE,
  CSAVE_LIVES,      /* Lives used, plus 1 */
  CSAVE_CARRIED, CSAVE_WORN,
  CSAVE_VERBOSE,
  CSAVE_ROOM,       /* Where the player is */
  CSAVE_FLAG0       /* Flag 0; then the rest of the flags, the counters,
		       the variables, the rooms, the nouns and the
		       creatures, as below */
};
int classic_flag_line(int f);
int classic_var_line(int v);
int classic_noun_loc_line(int n);  /* The location of noun[n] */
int classic_num_lines(void);       /* In a save of the current game */

long classic_dsize(void);             /* Line CSAVE_DSIZE for this game */
long classic_score_adjustment(void);  /* Line CSAVE_ADJ as things stand */
void classic_game_name(char *buf, size_t cap);  /* "GAME.DAT" */
char *classic_save_text(long *len);  /* rmalloc'd; NULL for AGT ME */

/* The next line of a save's text at *p, and its length without the line
   end; moves *p past it.  NULL at the end. */
const char *classic_next_line(const char **p, const char *end, long *len);
/* The game a save is of: its name, without spaces at either end, and its
   .D$$ size.  "" and -1 for a line that is not there. */
void classic_save_id(const char *text, long len, char *name, size_t cap,
		     long *dsize);

rbool classic_restore_text(const char *text, long len); /* 0 if short */
void classic_restore_finish(void);  /* Look, tick, score */

#endif
