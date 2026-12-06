/* dump.h: -t prints the game's tables (dump.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_DUMP_H
#define UNQUILL_DUMP_H

#include "unquill.h"

void dump_tables(void);
extern int dump_wanted;		/* -t was given */

#endif /* UNQUILL_DUMP_H */
