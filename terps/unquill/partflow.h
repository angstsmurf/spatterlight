/* partflow.h: playing a game from part to part (partflow.c), and the
 * database loading it calls on (unquill.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_PARTFLOW_H
#define UNQUILL_PARTFLOW_H

/* partflow.c */
void run_game(void);		/* play until the player quits */

/* unquill.c */
void reset_database(void);	/* load the game file in infile anew */
void reload_database(void);	/* the same, with its loading screen */
void load_tape_part(int n);	/* part n of the game's tape or disk */

#endif /* UNQUILL_PARTFLOW_H */
