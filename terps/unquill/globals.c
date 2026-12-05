/* globals.c: the interpreter's global variables, which unquill.h describes.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include "unquill.h"

winid_t mainwin = 0;

/* Full 64K, so that the C64 path (mem_base 0) can hold a whole RAM image:
 * larger C64 games such as Blizzard Pass use memory up past 0xC000. */
uchar zxmemory[0x10000];
ushort mem_base;
ushort mem_size;
char *inname;
FILE *infile;

char arch = ARCH_SPECTRUM;
char dbver = 0;
int early_counts[3];
uchar zx_clock = 0, zx_clock_hour = 0, zx_clock_day = 0, zx_clock_frames = 0;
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
uchar alsosee = 1;
char pause_functions = 0;
char extra_nouns = 0;
char cpc_ink_pen = 0;
char cpc_runner_inks = 0;
int load_quiet = 0;	/* load_game_file says nothing */
char cpc_ram_pause = 0;
uchar fileid = 0xFF;
uchar ramsave[STATE_LEN];
uchar ramsaved;
uchar estop;
char xpos = 0;

int tape_part = 1;	/* which part of a tape with several is loaded */
int tape_parts = 1;	/* how many parts the game's tape holds */
const char *parts_medium = "tape";	/* or "disk": what holds them */
int part_wanted;	/* the part #part asked for, or 0 */
