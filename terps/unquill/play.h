/* UnQuill: the play loop (playgame.c), the conditions and actions it runs
 * (condact.c), and what it has beside it: the undo ring (undo.c), the
 * meta-commands and the end-of-game prompt (meta.c), and the early
 * runners' clock (clock.c). */

#ifndef UNQUILL_PLAY_H
#define UNQUILL_PLAY_H

#include "unquill.h"

/* playgame.c */
void initgame(void);		/* the game's starting state */
void playgame(void);		/* until the game ends or the player leaves */
int running_process_table(void);	/* and not the response table */
char present(uchar obj);	/* carried, worn or here */
void listat(uchar loc);		/* the objects at loc */
uchar autobj(uchar noun);	/* the object AUTOx means, or 0xFF */

/* condact.c */
uchar condtrue(ushort);		/* an entry's conditions hold */
ushort cond_end(ushort);	/* past the 0xFF ending the conditions */
/* What running an entry's actions (runact) or a whole table (doproc) says
 * the play loop does next. */
enum run_result {
    RUN_ON,			/* runact: go on to the next entry; doproc:
				 * no entry ran, the table fell off its end */
    RUN_DONE,			/* DONE, or what ends a turn the same way */
    RUN_DESC,			/* describe the location (DESC, LOAD, ...) */
    RUN_END			/* the game is over (END) */
};
enum run_result runact(ushort, uchar);
int act_operands(uchar);	/* -1: no action, as dbver numbers them */
const char *act_name(uchar);	/* its name, or NULL */
const char *cond_name(uchar);	/* a condition's name, or NULL */

/* undo.c */
void save_undo(void);		/* once per prompt */
int restore_undo(void);		/* #undo: 1 if a move was undone */
int undo_fatal_move(void);	/* the same, at the end-of-game prompt */
void undo_reset(void);		/* a new game has no history */

/* meta.c */
#define LINE_LEN 255		/* a typed line, with its terminator */
void read_line(char *buf, int cap);	/* answering *F and *O itself */
enum { LINE_PARSE, LINE_AGAIN, LINE_LEAVE };	/* what handle_meta() says
						 * the play loop does next */
int handle_meta(const char *line, uchar *desc);
/* End-of-game prompt outcomes */
#define END_QUIT  0	/* stop playing */
#define END_AGAIN 1	/* start a new game */
#define END_UNDO  2	/* undo the fatal move and resume the same game */
int end_game_prompt(void);

/* clock.c */
void clock_start(void);		/* at the start of a game */
void clock_tick(void);		/* after each command */
void clock_after_tape(long frames);	/* after SAVE or LOAD */
void clock_status(void);	/* Bajke's TURNS */
void clock_turns(void);		/* the countdown runner's TURNS */

#endif /* UNQUILL_PLAY_H */
