/* UnQuill: SAVE, LOAD and RAMSAVE's state (savefile.c). */

#ifndef UNQUILL_SAVEFILE_H
#define UNQUILL_SAVEFILE_H

#include "unquill.h"

int savegame(void);		/* 1: the part is over */
void loadgame(void);
void pack_state(uchar *buf);		/* STATE_LEN bytes */
void unpack_state(const uchar *buf);
ushort c64_save_addr(int *found);	/* the C64 runtime's flags */
extern int c64_saves;		/* a C64 game saves as its runtime does */

/* Handing the position from one part of a game to the next. */
extern int in_process_table;	/* set by playgame() while it runs */
void save_parts_reset(void);	/* a new game */
int save_part_over(void);	/* the response table kept the position */

#endif /* UNQUILL_SAVEFILE_H */
