/* klaus.h -- Klaustrophobia's three parts played as one game (klaus.c)
   and its epilogue (klausend.c). */

#ifndef KLAUS_H
#define KLAUS_H

/* After a game is loaded: installs the hooks (interp.h) if it is one of
   the parts, and takes them out if not */
void klaus_setup(void);

/* In KLAUSEND.C.  dsize and adj are the .D$$ size and score adjustment of
   the final save. */
void klaus_endgame(long dsize, long adj);

#endif
