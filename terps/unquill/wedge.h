/* wedge.h: Time Thief's text wedge (wedge.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_WEDGE_H
#define UNQUILL_WEDGE_H

#include "unquill.h"

void wedge_reset(void);
void wedge_file(const char *name, int part, const uchar *prg, long len);
int wedge_loaded(void);		/* the wedge is in */
int wedge_note(void);
int wedge_room(void);
void wedge_objects(void);
int wedge_inventory(void);

#endif /* UNQUILL_WEDGE_H */
