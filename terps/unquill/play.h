/* UnQuill: what the play loop (playgame.c) has beside it: the undo ring
 * (undo.c), the meta-commands and the end-of-game prompt (meta.c), and the
 * early runners' clock (clock.c). */

#ifndef UNQUILL_PLAY_H
#define UNQUILL_PLAY_H

#include "unquill.h"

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

#endif /* UNQUILL_PLAY_H */
