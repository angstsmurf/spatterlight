/* partflow.h: playing a game from part to part (partflow.c). The loading
 * it calls on is unquill.c's (unquill.h).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_PARTFLOW_H
#define UNQUILL_PARTFLOW_H

/* partflow.c */
void run_game(void);		/* play until the player quits */

/* The parts of the game's tape or disk, and the one played. */
struct parts_now
{
    int part;			/* the part loaded, from 1 */
    int count;			/* how many parts the tape or disk holds */
    const char *medium;		/* "tape" or "disk": what holds them */
    int wanted;			/* the part #part asked for, or 0 */
};
extern struct parts_now parts_now;

/* Handing the position from one part of a game to the next. */
extern int in_process_table;	/* set by playgame() while it runs */
void handoff_reset(void);	/* a new game */
int handoff_over(void);		/* the response table kept the position */
int handoff_save_wanted(void);	/* a SAVE is the game's own, for the next part */
int handoff_kept(void);		/* it was kept: what savegame() returns */
int handoff_load_wanted(void);	/* a LOAD takes what another part kept */

#endif /* UNQUILL_PARTFLOW_H */
