/* klaus.h -- Klaustrophobia's three parts played as one game (klaus.c)
   and its epilogue (klausend.c). */

#ifndef KLAUS_H
#define KLAUS_H

void klaus_setup(void);    /* After a game is loaded */
void klaus_watch(const char *s);  /* Text the game prints */
rbool klaus_save(void);    /* 1 if SAVE kept the position for the next part */
rbool klaus_restore(void); /* 1 restored, 0 not handled (ask the player) */
rbool klaus_restore_bytes(const uchar *buf, long size); /* 0 not one */
fc_type klaus_next_part(void);  /* At the end of a game: the next part */

/* In KLAUSEND.C */
void klaus_endgame(long turns, long base);

#endif
