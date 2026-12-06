/* parts.h: a game's parts, and the files that hold them (parts.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_PARTS_H
#define UNQUILL_PARTS_H

#include "unquill.h"

int part_save(const uchar *buf, unsigned len);
int part_load(uchar *buf, unsigned len, char *from, size_t cap);
int part_kept(void);
char *next_part_file(void);	/* the next part, once this one has ended */
char *part_skipped(int *part);
char *first_part(void);		/* back to it, once the last has ended */
char **part_files(int *count);	/* every part's file, in order */
void part_text(char ch);	/* the text a part ends with */
int part_named(void);		/* the part it says to load */
enum {				/* what save_origin_read() returns */
    SAVED_UNKNOWN,		/* the file does not say */
    SAVED_HERE,			/* in this part, any release of it */
    SAVED_ELSEWHERE		/* in another part or game */
};
void save_origin_write(strid_t str);
int save_origin_read(strid_t str, char *from, size_t cap);

#endif /* UNQUILL_PARTS_H */
