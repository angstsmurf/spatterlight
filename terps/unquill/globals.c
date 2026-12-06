/* globals.c: the loaded game, which unquill.h describes: its memory, the
 * database header read from it, which part of the file it is, and the
 * state that a save, an undo and a restart copy (flags, object positions,
 * RAM save). A variable of one module's, read by others (the status
 * window, the input count, the CPC inks, the font's symbols, the C64 save
 * option), is defined in that module and declared beside its functions.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include "unquill.h"

uchar zxmemory[0x10000];
ushort mem_base;
ushort mem_size;
char *inname;
FILE *infile;

char arch = ARCH_SPECTRUM;
char dbver = 0;
int early_counts[3];
ushort vocab, dict;
ushort loctab, objtab, msgtab;
uchar screen_colours;
ushort sysbase;
ushort udgbase;
ushort conntab;
ushort postab;
ushort objmap;
ushort proctab, resptab;
uchar nobj, nloc, nmsg, nsys;
uchar maxcar;

uchar flags[NFLAGS + NOBJPOS];	/* the object positions after them */
uchar *const objpos = flags + NFLAGS;
uchar maxcar1;
uchar alsosee = SYS_ALSO_SEE;
uchar fileid = 0xFF;
uchar ramsave[STATE_LEN];
uchar ramsaved;
uchar estop;
char xpos = 0;

int tape_part = 1;	/* which part of a tape with several is loaded */
int tape_parts = 1;	/* how many parts the game's tape holds */
const char *parts_medium = "tape";	/* or "disk": what holds them */
int part_wanted;	/* the part #part asked for, or 0 */
