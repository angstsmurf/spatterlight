/* classicsave.h -- saves in the format of the original DOS runtimes
   (classicsave.c).  Used by Klaustrophobia (klaus.c) and the test
   harness's #classicsave / #classicrestore. */

#ifndef CLASSICSAVE_H
#define CLASSICSAVE_H

long classic_dsize(void);  /* .D$$ size in 81-byte records */
void classic_game_name(char *buf, size_t cap);  /* "GAME.DAT" */
long classic_score_adjustment(void);
char *classic_save_text(long *len);  /* rmalloc'd; NULL for AGT ME */
rbool classic_same_trimmed(const char *a, const char *b);
rbool classic_text_line(const char *text, long len, int n,
			char *buf, size_t cap);
rbool classic_restore_text(const char *text, long len); /* 0 if short */
void classic_restore_finish(void);  /* Look, tick, score */

#endif
