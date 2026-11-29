/****************************************************************************\
*
* Magnetic - Magnetic Scrolls Interpreter.
*
* Written by Niclas Karlsson <nkarlsso@abo.fi>,
*            David Kinder <davidk@davidkinder.co.uk>,
*            Stefan Meier <Stefan.Meier@if-legends.org> and
*            Paul David Doherty <pdd@if-legends.org>
*
* Copyright (C) 1997-2023  Niclas Karlsson
*
*     This program is free software; you can redistribute it and/or modify
*     it under the terms of the GNU General Public License as published by
*     the Free Software Foundation; either version 2 of the License, or
*     (at your option) any later version.
*
*     This program is distributed in the hope that it will be useful,
*     but WITHOUT ANY WARRANTY; without even the implied warranty of
*     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*     GNU General Public License for more details.
*
*     You should have received a copy of the GNU General Public License
*     along with this program; if not, write to the Free Software
*     Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA 02111, USA.
*
* History:
*
* 0.1  123096 : Making the 68000 emulation work. Converting C64 6510 code to
*     -010297   C isn't all that much fun. Don't mention the word "BUG".
*
* 0.2  010397 : Debugging, debugging, debugging... Probably quite a lot left
*               as well. Haven't tried it out in practice yet.
*
* 0.3  010497 : String decoding now works. Trying out on the real thing - more
*               bugs, modest success. Implementing some very specialized
*               instructions. 0xA0FF gives the word nightmare a whole new
*               meaning.
*
* 0.4  010597 : Getting better... More specialized instructions coming up. The
*               output routines are up and running as well. Occasional
*               emulation bugs still show up due to my MS-style program
*               developing techniques ;-) First playable version [The Pawn].
*
* 0.5  010697 : Trying out with Jinxter. Sigh... Back to reverse engineering
*               (10+ new instructions, separate dictionary and two string
*               banks - these guys sure had some space problems).
*
* 0.6  010997 : Guild of Thieves seems to work now as well. Jinxter still has
*               a small problem with the parsing (I know of _one_ different
*               reaction) - probably due to the not-so-nice dict_lookup2().
*               Load/Save implemented.
*
* 0.7  011097 : The last (major) bug is now fixed (an 8-bit variable instead
*               of a 16-bit one messed up the adjectives). Small cleanup.
*
* 0.8  011397 : Now also runs Fish and Corruption. Small status-bar fix.
*
* 0.9  011497 : New single-file format. Improved user friendliness.
*
* 0.91 011597 : More cleaning. Random number range fixed. Other minor bugfixes.
*
* 0.92 011897 : Major dict_lookup() overhaul. Minor cleanups. <= 64K memory
*               blocks. Seems like the file format wasn't that great after all
*               (most suitable for one big block).
*
* 0.93 012097 : New file format. Fast restarts (no loading). UNDO implemented.
*               Subtle but fatal bug in Write_string() removed [Corruption].
*
* 0.94 012397 : Emulation bug (rotations) fixed. Prng slightly improved, or
*               at least changed. :-) Admode $xx(PC,[A|D]x) implemented.
*
* 0.95 012597 : Another one bites the dust - bit operations with register
*               source were broken. __MSDOS__ ifdef inserted (changes by
*               David Kinder). Error reporting improved (initiative by
*               Paul David Doherty).
*
* 0.96 012697 : No flag changes after MOVE xx,Ax (version>1) - Duhh...
*
* 0.97 020497 : Small output handling bug (0x7E-handling) for version>=3
*
* 0.98 040497 : Pain, agony... Another bit operation bug spotted and removed.
*               A difference between version 0 and the rest (MOVEM.W) caused
*               problems with Myth. Also, findproperties behaved badly with
*               bit 14 set (version 3 only?). dict_lookup() didn't recognise
*               composite words properly.
*
* 0.99 041697 : ADDQ/SUBQ xx,Ax doesn't set flags for (version>=3) [corruption]
*               Small dict_lookup() fix (must be checked thoroughly once more).
*               Difference between versions in findproperties caused problems
*               with Jinxter. [light match/unicorn]. Integrated gfx-handling.
*
* 0.9A 050397 : = instead of == caused problems. Sign error in do_findprop()
*               Stupid A0F1 quirk removed. SAVEMEM flag added.
*
* 0.9B 050997 : Small ms_showpic() modification.
*
* 0.9C 051297 : Fixes for running Magnetic Windows games.
*
* 0.9D 080297 : Minor improvements to save some memory. Bug fix: Last picture
*               couldn't be extracted when SAVEMEM was set. Use time() to get
*               initial random seed.
*
* 1.0  082897 : First public release.
*
* 2.0  081599 : [DK] Fixed Wonderland bug: ADDA and SUBA don't change
*               the condition codes.
*               [DK] Changed the A0EF line A opcode to do nothing, rather
*               than exit the interpreter. This opcode is used by the
*               PRINTER command available in some games.
*
* 2.0  082799 : [DK] Merged in Stefan Jokisch's MS-DOS changes.
*             : [DK] Changed MS-DOS ifdefs to also depend on __BORLANDC__.
*
* 2.0  092699 : [DK] ADDA and SUBA always operate on the entire address
*             : register, rather than using the opcode size.
*
* 2.0  101699 : [DK] Changed handling of string buffer to cope with
*             : MS-DOS limitations.
*
* 2.0  102399 : [DK] Fixed spurious capitalization and leading white
*               space problems.
*
* 2.0  102499 : [DK] Hopefully fixed problem in dict_lookup() with
*               dictionary words ending with a space character.
*
* 2.0  102699 : [SM] Added code to line_a DF for displaying pictures
*               in version 4 games. Also modified line_a E1 (readline)
*               for additional security check to avoid false DF actions
*
* 2.0  102799 : [SM] Changed line_a DF for game locations where the
*               picture request is not the first DF after keyboard input.
*
* 2.0  102999 : [SM] Another slight modification of DF for Collection games
*               compatibility
*
* 2.0  103099 : [DK] Fixed "#undo" for version 4 games.
*
* 2.0  110299 : [SM] One more fix to DF code for image indexing
*
* 2.0  110799 : [DK] Disabled calls to ms_statuschar() for version 4 games.
*               Disabled printing of spurious '@' characters to the status
*               bar (Spectrum Pawn 2.3)
*
* 2.0  110999 : [DK] Added an extra allowed return code to ms_getchar()
*               of 1, which means that the calling opcode should be
*               terminated immediately. This is needed to prevent possible
*               corruption of the game's memory in interpreters which
*               allow a new game to be loaded without restarting
*               (e.g. the Windows version).
*
* 2.0  112099 : [DK] Allowed all games to have a code segment greater than
*               65536 bytes. This is needed for Acorn Jinxter 1.3 to run.
*
* 2.0  112199 : [NK] Fixed dictionary code for Guild of Thieves 1.3.
*
* 2.0  112199 : [PDD] Made whether or not a game has a separate dictionary
*               independant of the version number.
*
* 2.0  121399 : [DK] Changed fix for spurious capitalization to apply to
*               all game versions.
*
* 2.0  011500 : [DK] Added support for a new graphics format for the
*               Magnetic Windows games.
*
* 2.0  012900 : [DK] Fixed a bug in ms_extract2 and tidied up ms_showpic
*               and ms_extract.
*
* 2.0  020500 : [DK] For v4, ms_showpic() is only called if pic_index > 0.
*
* 2.0  021100 : [DK] Updated #define for MSDOS to include lfopen().
*
* 2.0  022700 : [DK] A0E3 appears to be used to turn windows on and off.
*               If it is called with d1 == 0 then graphics are turned off.
*               [DK] Fixed a problem with v4 graphics not showing after
*               loading a new .mag file into the interpreter.
*
* 2.0  040900 : [DK] Completely changed the graphics format for v4 games.
*
* 2.0  041500 : [DK] ms_get_anim_frame() now returns a masking flag.
*
* 2.0  041700 : [SM] ms_get_anim_frame() now returns the frame mask. One bug
*               removed that messed up the frame sequence.
*
* 2.0  042200 : [DK] More animation work.
*
* 2.0  050400 : [SM] Even more animation work.
*
* 2.0  050500 : [SM] Oh no, more animation work.
*
* 2.0  050700 : [DK] A little tidying up.
*
* 2.0  060300 : [DK] More tidying and adding type casts to prevent
*               compiler warnings.
*
* 2.0  061800 : [DK] Merged in Stefan's latest animation changes.
*
* 2.0  070900 : [DK] Figured out what the final argument to the animation
*               command 0x01 means, with the result that nearly all the
*               animations in Wonderland play correctly.
*
* 2.0  072300 : [DK] Added an extra check to A0E3 to stop graphics being
*               accidentally turned off in the Collection Vol. 1 games.
*               Added animation command 0x00 (stop) for Corruption.
*
* 2.0  080600 : [SM] Minor change to A0DF code for preventing mysterious
*               crash in MW-Fish!
*
* 2.0  081700 : [SM] Adjusted lower code offsets for A0DF, now the missing 
*               Wonderland image comes up correctly.
*
* 2.0  081700 : [SM] Changed 03 animation command to act as "repeat comannd"
*               with Collection games and "Stop" for Wonderland.
*
* 2.0  081700 : [SM] Changes to the 0x05 animation command for "outpal"
*               picture.
*
* 2.0  082800 : [DK] Added ms_anim_is_repeating(), plus a few more minor
*               corrections.
*
* 2.0  092300 : [DK] Added a workaround for problems with Wonderland's
*               "catter" animation.
*
* 2.1  032002 : [SM] Added support for Magnetic Windows' online hints.
*
* 2.1  040202 : [SM] Added small A0DF workaround for non-supported functions.
*
* 2.1  042002 : [DK] Reset hint variables in ms_freemem().
*
* 2.2  020303 : [DK] Cleaned up hint code.
*
* 2.2  022303 : [DK] Added fallback hint support if ms_showhints() returns 0.
*               [DK] Added argument to ms_getchar() to indicate if #undo
*               should be translated.
*
* 2.2  022503 : [DK] Memory for hints is only allocated when needed.
*
* 2.2  031203 : [DK] Reduced the memory used for hints to about 45k, which
*               seems to be small enough for MS-DOS.
*
* 2.3  080722 : [SM] Added support for Wonderland music scores. The scores 
*               are identified by the accompanying picture name.
*
* 2.3  080723 : [SM] Added #sound control command to toggle sound support 
*               on interpreter level
*
* 2.3  080725 : [SM] Added isSoundEnabled to check sound status on game level
*
* 2.3  080804 : [SM] line_A DF code completely rewritten. SoundEnabled,
*               basetable and gfx_table removed 
*
* 2.3  080811 : [DK] Changed prototype for ms_sndextract and removed
*               memory leaks.
*
* 2.3  080811 : [SM] line_A DF rewrite broke hints support. Fixed.
*
* 2.3  080812 : [DK] Changed prototype for ms_playmusic and removed the
*               need for ms_sndextract as an externally visible function.
*
* 2.3.1 181223 : [DK] Fixed a buffer over-run problem.
*
* 2.4.0 261129 : Spatterlight: Magnetic Windows maps, item icons and
*                room pictures; the native dictionary of 68000 games.
*
\****************************************************************************/

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include "defs.h"
#include "m68k.h"

#if defined(__MSDOS__) && defined(__BORLANDC__)

#include <alloc.h>

#define fread(p,s,n,f) lfread(p,s,n,f)
#define fopen(f,m)	   lfopen(f,m)
#define malloc(s)	   farmalloc(s)
#define free(p)		   farfree(p)

extern long lfread(void far *, long, long, FILE far *);
extern FILE far * lfopen(const char far *, const char far *);

#endif

type32 dreg[8], areg[8], i_count, string_size, rseed = 0, pc, arg1i, mem_size;
type16 properties, fl_sub, fl_tab, fl_size, fp_tab, fp_size;
type8 zflag, nflag, cflag, vflag, byte1, byte2, regnr, admode, opsize;
type8 *arg1, *arg2, is_reversible, running = 0, tmparg[4] = {0, 0, 0, 0};
type8 lastchar = 0, version = 0, sd = 0;
type8 *decode_table, *restart = 0, *code = 0, *string = 0, *string2 = 0;
type8 *string3 = 0, *dict = 0;
static type32 dict_length = 0;
type8 quick_flag = 0, gfx_ver = 0, *gfx_buf = 0, *gfx_data = 0;
/* The length of a MaPi file, and the palettes of the lines of the picture
   last extracted, if it has them: see ms_line_palettes(). */
static type32 gfx1_size = 0;
static type16 *line_palettes = 0;
static type8 line_palettes_valid = 0;
static type16 line_palettes_top = 0;
type8 *gfx2_hdr = 0, *gfx2_buf = 0;
type8s *gfx2_name = 0;
type16 gfx2_hsize = 0;
type8 *snd_buf = 0, *snd_hdr = 0;
type16 snd_hsize = 0;

/* A data source that is either an open file or a block of memory. The
   graphics and sound sources stay open while the game runs, since pictures
   and music are read from them on demand. Memory sources come from
   ms_init_mem(); an owned buffer is freed when the stream is closed. */
struct ms_stream
{
	FILE *fp;
	type8 *mem;
	type32 size;
	type32 pos;
	type8 owned;
};

struct ms_stream gfx_stream = {0, 0, 0, 0, 0};
struct ms_stream snd_stream = {0, 0, 0, 0, 0};

static type8 ms_stream_is_open(const struct ms_stream *s)
{
	return (type8)(s->fp != 0 || s->mem != 0);
}

static type8 ms_stream_open_file(struct ms_stream *s, const type8s *name)
{
	memset(s, 0, sizeof(*s));
	if (name)
		s->fp = fopen((const char *)name, "rb");
	return ms_stream_is_open(s);
}

/* Wrap a memory block. With copy set, the stream keeps its own copy, so the
   caller's buffer need not outlive the call. */
static type8 ms_stream_open_mem(struct ms_stream *s, const type8 *data, type32 size, type8 copy)
{
	memset(s, 0, sizeof(*s));
	if (!data || !size)
		return 0;
	if (copy)
	{
		if (!(s->mem = malloc(size)))
			return 0;
		memcpy(s->mem, data, size);
		s->owned = 1;
	}
	else
		s->mem = (type8 *)data;
	s->size = size;
	return 1;
}

static void ms_stream_close(struct ms_stream *s)
{
	if (s->fp)
		fclose(s->fp);
	if (s->mem && s->owned)
		free(s->mem);
	memset(s, 0, sizeof(*s));
}

/* Returns the number of bytes read, like fread(buf, 1, n, fp). */
static type32 ms_stream_read(struct ms_stream *s, void *buf, type32 n)
{
	if (s->fp)
		return (type32)fread(buf, 1, n, s->fp);
	if (!s->mem || s->pos >= s->size)
		return 0;
	if (n > s->size - s->pos)
		n = s->size - s->pos;
	memcpy(buf, s->mem + s->pos, n);
	s->pos += n;
	return n;
}

/* Returns 0 on success, like fseek(fp, offset, SEEK_SET). */
static int ms_stream_seek(struct ms_stream *s, type32 offset)
{
	if (s->fp)
		return fseek(s->fp, offset, SEEK_SET);
	if (!s->mem || offset > s->size)
		return -1;
	s->pos = offset;
	return 0;
}

const type8s undo_ok[] = "\n[Previous turn undone.]";
const type8s undo_fail[] = "\n[You can't \"undo\" what hasn't been done!]";
type32 undo_pc, undo_size;

/* Undo goes back any number of turns, up to UNDO_LEVELS of them and
   UNDO_BYTES of storage. undo_top is a copy of the game's memory as it was
   when the game last asked for a command, if undo_have_top. Each level
   under it is kept as the parts of memory that differed from the state
   that came after it (see undo_diff()), which is little for most turns,
   with the registers that go with it. The levels are a ring: undo_first is
   the oldest of undo_count. */
enum { UNDO_LEVELS = 100 };
#define UNDO_BYTES (16L * 1024 * 1024)

struct undo_cpu
{
	type32 d[8], a[8], pc, i_count; /* i_count: versions before 5 */
	type32 other_sp;                /* this and sr: version 5 */
	type16 sr;
};

/* The exits packet the game last sent: the room, how many exits, then a
   direction and a room for each and the byte after them. Undo takes the
   game back to a turn without its sending the packet again, so each level
   keeps the one that was current then and undo reports it anew. */
struct undo_exits
{
	type8 have, room, count, data[4 * MS_DIR_COUNT + 1];
};
static struct undo_exits exits_last, exits_top;

/* A room's picture comes with its description, so going back to a room the
   game no longer describes (brief mode), or undoing a move, leaves the
   picture of the room before up. Then the game is asked for the room's
   picture before the next line, as the map's "View graphic" does:
   picture_room is the room of the last exits packet, picture_wanted one
   entered whose picture is still to come, picture_shown says that a
   picture came since the last line. */
static type8 picture_room, picture_wanted, picture_shown;

static struct undo_level
{
	type8 *diff;
	type32 size;
	struct undo_cpu cpu;
	struct undo_exits exits;
} undo_levels[UNDO_LEVELS];
static type8 *undo_top = 0, undo_have_top = 0;
static struct undo_cpu undo_top_cpu;
static int undo_first = 0, undo_count = 0;
static type32 undo_bytes = 0;
static void undo_clear(void);
static void item_reset(void);
type16 gfxtable = 0, table_dist = 0;
type16 v4_id = 0, next_table = 1;

struct picture
{
	type8 * data;
	type32 data_size;
	type16 width;
	type16 height;
	type16 wbytes;
	type16 plane_step;
	type8 * mask;
};

#ifndef NO_ANIMATION

struct lookup
{
	type16s flag;
	type16s count;
};

#define MAX_POSITIONS 20
#define MAX_ANIMS 200
#define MAX_FRAMES 20

struct picture anim_frame_table[MAX_ANIMS];
type16 pos_table_size = 0;
type16 pos_table_count[MAX_POSITIONS];
struct ms_position pos_table[MAX_POSITIONS][MAX_ANIMS];
type8 * command_table = 0;
type16s command_index = -1;
struct lookup anim_table[MAX_POSITIONS];
type16s pos_table_index = -1;
type16s pos_table_max = -1;
struct ms_position pos_array[MAX_FRAMES];
type8 anim_repeat = 0;

#endif

/* Hint support */
#define MAX_HINTS 260
#define MAX_HCONTENTS 30000
struct ms_hint* hints = 0;
type8* hint_contents = 0;
const type8s no_hints[] = "[Hints are not available.]\n";
const type8s not_supported[] = "[This function is not supported.]\n";

#if defined(LOGEMU) || defined(LOGGFX) || defined(LOGHNT)
FILE *dbg_log;
#ifndef LOG_FILE
#error LOG_FILE must be defined to be the name of the log file.
#endif
#endif

/* prototypes */
type32 read_reg(int, int);
void write_reg(int, int, type32);
static void command_packet(type32 a1reg);
static void native_setup(void);
static int native_amiga_setup(void);
static void native_reset(void);
static type8 native_run(void);

/* The processor of a game in 68000 machine code, and its registers for
   undo are in struct undo_cpu. */
static struct m68k native_cpu;
static type8 native_started;
static type8 native_amiga; /* see native_amiga_call() */



#if defined (SPATTERLIGHT)
type32 spatterlight_rseed(type32 seed);
#endif

#define MAX_STRING_SIZE	 0xFF00
/* Room for an MS-DOS picture (640x400), the largest there is */
#define MAX_PICTURE_SIZE 0x40000
#define MAX_MUSIC_SIZE	 0x4E20

/* Where the code of a game in 68000 machine code (version 5) is put in
   memory, and how much is left free after it. */
#define NATIVE_BASE	 0x10000
#define NATIVE_SPARE	 0x100

#ifdef LOGEMU
void out(char *format,...)
{
	va_list a;

	va_start(a, format);
	vfprintf(dbg_log, format, a);
	va_end(a);
}
#endif
#if defined(LOGGFX) || defined(LOGHNT)
void out2(char *format,...)
{
	va_list a;

	va_start(a, format);
	vfprintf(dbg_log, format, a);
	va_end(a);
	fflush(dbg_log);
}
#endif

/* Convert virtual pointer to effective pointer */
type8 *effective(type32 ptr)
{
	if ((version < 4) && (mem_size == 0x10000))
		return &(code[ptr & 0xffff]);
	if (ptr >= mem_size)
	{
		ms_fatal("Outside memory experience");
		return code;
	}
#if defined(__MSDOS__) && defined(__BORLANDC__)
	return (type8 *) (((type8 huge *) code) + ptr);
#else
	return &(code[ptr]);
#endif
}

type32 read_l(type8 * ptr)
{
	return (type32) ((type32) ptr[0] << 24 | (type32) ptr[1] << 16 | (type32) ptr[2] << 8 | (type32) ptr[3]);
}

type16 read_w(type8 * ptr)
{
	return (type16) (ptr[0] << 8 | ptr[1]);
}

void write_l(type8 * ptr, type32 val)
{
	ptr[3] = (type8) val;
	val >>= 8;
	ptr[2] = (type8) val;
	val >>= 8;
	ptr[1] = (type8) val;
	val >>= 8;
	ptr[0] = (type8) val;
}

void write_w(type8 * ptr, type16 val)
{
	ptr[1] = (type8) val;
	val >>= 8;
	ptr[0] = (type8) val;
}

type32 read_l2(type8 * ptr)
{
	return ((type32) ptr[1] << 24 | (type32) ptr[0] << 16 | (type32) ptr[3] << 8 | (type32) ptr[2]);
}

type16 read_w2(type8 * ptr)
{
	return (type16) (ptr[1] << 8 | ptr[0]);
}

/* Standard rand - for equal cross-platform behaviour */

void ms_seed(type32 seed)
{
#if defined(SPATTERLIGHT)
	rseed = spatterlight_rseed(seed);
#else
	rseed = seed;
#endif
}

type32 rand_emu(void)
{
	rseed = 1103515245L * rseed + 12345L;
	return rseed & 0x7fffffffL;
}

void ms_freemem(void)
{
	if (code)
		free(code);
	if (string)
		free(string);
	if (string2)
		free(string2);
	if (string3)
		free(string3);
	if (dict)
		free(dict);
	undo_clear();
	exits_last.have = exits_top.have = 0;
	picture_room = picture_wanted = picture_shown = 0;
	if (undo_top)
		free(undo_top);
	if (restart)
		free(restart);
	code = string = string2 = string3 = dict = undo_top = restart = 0;
	if (gfx_data)
		free(gfx_data);
	if (gfx_buf)
		free(gfx_buf);
	if (gfx2_hdr)
		free(gfx2_hdr);
	if (gfx2_buf)
		free(gfx2_buf);
	ms_stream_close(&gfx_stream);
	gfx_data = gfx_buf = gfx2_hdr = gfx2_buf = 0;
	free(line_palettes);
	line_palettes = 0;
	line_palettes_valid = 0;
	gfx1_size = 0;
	gfx2_name = 0;
	gfx_ver = 0;
	gfxtable = table_dist = 0;
#ifndef NO_ANIMATION
	pos_table_size = 0;
	command_index = 0;
	anim_repeat = 0;
	pos_table_index = -1;
	pos_table_max = -1;
#endif
	lastchar = 0;
	if (hints)
		free(hints);
	if (hint_contents)
		free(hint_contents);
	hints = 0;
	hint_contents = 0;
	if (snd_hdr)
		free(snd_hdr);
	if (snd_buf)
		free(snd_buf);
	snd_hdr = 0;
	snd_hsize = 0;
	snd_buf = 0;
	ms_stream_close(&snd_stream);
}

type8 ms_is_running(void)
{
	return running;
}

type8 ms_is_magwin(void)
{
	/* Not a version 5 game that is one of the earlier ones run from its
	   Amiga program: see native_amiga_call(). */
	return (version >= 4 && !native_amiga) ? 1 : 0;
}

void ms_stop(void)
{
	running = 0;
}

type8 init_gfx1(type8* header)
{
#ifdef SAVEMEM
	type32 i;
#endif

	if (!(gfx_buf = malloc(MAX_PICTURE_SIZE)))
	{
		ms_stream_close(&gfx_stream);
		return 1;
	}
#ifdef SAVEMEM
	if (!(gfx_data = malloc(128)))
	{
#else
	if (!(gfx_data = malloc(read_l(header + 4) - 8)))
	{
#endif
		free(gfx_buf);
		ms_stream_close(&gfx_stream);
		gfx_buf = 0;
		return 1;
	}
#ifdef SAVEMEM
	if (ms_stream_read(&gfx_stream, gfx_data, 128) != 128)
	{
#else
	if (ms_stream_read(&gfx_stream, gfx_data, read_l(header + 4) - 8) != read_l(header + 4) - 8)
	{
#endif
		free(gfx_data);
		free(gfx_buf);
		ms_stream_close(&gfx_stream);
		gfx_data = gfx_buf = 0;
		return 1;
	}

#ifdef SAVEMEM
	for (i = 0; i < 128; i += 4)
		if (!read_l(gfx_data + i))
			write_l(gfx_data + i, read_l(header + 4));
#else
	ms_stream_close(&gfx_stream);
#endif

	gfx1_size = read_l(header + 4);
	gfx_ver = 1;
	return 2;
}

type8 init_gfx2(type8* header)
{
	if (!(gfx_buf = malloc(MAX_PICTURE_SIZE)))
	{
		ms_stream_close(&gfx_stream);
		return 1;
	}

	gfx2_hsize = read_w(header + 4);
	if (!(gfx2_hdr = malloc(gfx2_hsize)))
	{
		free(gfx_buf);
		ms_stream_close(&gfx_stream);
		gfx_buf = 0;
		return 1;
	}

	if (ms_stream_seek(&gfx_stream, 6) != 0 ||
		ms_stream_read(&gfx_stream, gfx2_hdr, gfx2_hsize) != gfx2_hsize)
	{
		free(gfx_buf);
		free(gfx2_hdr);
		ms_stream_close(&gfx_stream);
		gfx_buf = 0;
		gfx2_hdr = 0;
		return 1;
	}

	gfx_ver = 2;
	return 2;
}

type8 init_snd(type8* header)
{
	if (!(snd_buf = malloc(MAX_MUSIC_SIZE)))
	{
		ms_stream_close(&snd_stream);
		return 1;
	}

	snd_hsize = read_w(header + 4);
	if (!(snd_hdr = malloc(snd_hsize)))
	{
		free(snd_buf);
		ms_stream_close(&snd_stream);
		snd_buf = 0;
		return 1;
	}

	if (ms_stream_seek(&snd_stream, 6) != 0 ||
		ms_stream_read(&snd_stream, snd_hdr, snd_hsize) != snd_hsize)
	{
		free(snd_buf);
		free(snd_hdr);
		ms_stream_close(&snd_stream);
		snd_buf = 0;
		snd_hdr = 0;
		return 1;
	}

	return 2;
}

/* Reads a MaHt hint file into hints[] and hint_contents. */
static void init_hints(struct ms_stream *hnt)
{
	type8 header3[4], buf[8];
	type16 i, j, blkcnt, elcnt, ntype, elsize, conidx;

	if (ms_stream_read(hnt, header3, 4) != 4 || read_l(header3) != 0x4D614874)
		return;

	/* Allocate memory for hints */
	hints = malloc(MAX_HINTS * sizeof(struct ms_hint));
	hint_contents = malloc(MAX_HCONTENTS);
	if ((hints == 0) || (hint_contents == 0))
	{
		if (hints)
			free(hints);
		if (hint_contents)
			free(hint_contents);
		hints = 0;
		hint_contents = 0;
		return;
	}

	/* Read number of blocks */
	ms_stream_read(hnt, buf, 2);
	blkcnt = read_w2(buf);
#ifdef LOGHNT
	out2("Blocks: %d\n",blkcnt);
#endif
	conidx = 0;
	for (i = 0; i < blkcnt && i < MAX_HINTS; i++)
	{
#ifdef LOGHNT
		out2("\nBlock No. %d\n",i);
#endif
		/* Read number of elements */
		ms_stream_read(hnt, buf, 2);
		elcnt = read_w2(buf);
#ifdef LOGHNT
		out2("Elements: %d\n",elcnt);
#endif
		hints[i].elcount = elcnt;

		/* Read node type */
		ms_stream_read(hnt, buf, 2);
		ntype = read_w2(buf);
#ifdef LOGHNT
		if (ntype == 1)
			out2("Type: Node\n");
		else
			out2("Type: Leaf\n");
#endif
		hints[i].nodetype = ntype;
		hints[i].content = hint_contents+conidx;
#ifdef LOGHNT
		out2("Elements:\n");
#endif
		for (j = 0; j < elcnt; j++)
		{
			ms_stream_read(hnt, buf, 2);
			elsize = read_w2(buf);
			if (elsize == 0 || (type32)conidx + elsize > MAX_HCONTENTS)
			{
				/* Corrupt or oversized hint data: drop the hints. */
				free(hints);
				free(hint_contents);
				hints = 0;
				hint_contents = 0;
				return;
			}
			ms_stream_read(hnt, hint_contents+conidx, elsize);
			hint_contents[conidx+elsize-1] = '\0';
#ifdef LOGHNT
			out2("%s\n",hint_contents+conidx);
#endif
			conidx += elsize;
		}

		/* Do we need a jump table? */
		if (ntype == 1)
		{
#ifdef LOGHNT
			out2("Jump to block:\n");
#endif
			for (j = 0; j < elcnt; j++)
			{
				ms_stream_read(hnt, buf, 2);
				if (j < MAX_HITEMS)
					hints[i].links[j] = read_w2(buf);
#ifdef LOGHNT
				out2("%d\n",hints[i].links[j]);
#endif
			}
		}

		/* Read the parent block */
		ms_stream_read(hnt, buf, 2);
		hints[i].parent = read_w2(buf);
#ifdef LOGHNT
		out2("Parent: %d\n",hints[i].parent);
#endif
	}
}

/* Restart the loaded game. Returns 0 if no game is loaded. */
static type8 ms_restart(void)
{
	type32 i;

	ms_stop();
	if (!restart)
		return 0;
	memcpy(code, restart, undo_size);
	undo_clear();
	item_reset();
	ms_showpic(0, 0);

	for (i = 0; i < 8; i++)
		dreg[i] = areg[i] = 0;
	write_reg(8 + 7, 2, 0xfffe);	/* Stack-pointer, -2 due to MS-DOS segments */
	pc = 0;
	zflag = nflag = cflag = vflag = 0;
	i_count = 0;
	running = 1;
	if (version == 5)
		native_reset();
	return (type8) (gfx_buf ? 2 : 1);	/* Restarted */
}

/* Loads a game from its story, graphics, hint and sound sources and resets
   the emulator. Takes ownership of all four streams: the story and hint
   streams are closed before returning, and the graphics and sound streams
   become gfx_stream and snd_stream (or are closed if unusable). Streams
   that are not open are skipped. Returns as ms_init(). */
/* The Magnetic Windows games keep a "graphics on" flag in game memory,
   which the GRAPHICS command toggles and which is clear in the story file.
   Nothing in the game code sets it at start, so left alone the first
   picture only appears after the player types GRAPHICS. The original
   interpreter evidently set it; do the same when there are pictures to
   show. The flag was found by diffing game memory around GRAPHICS.
   Entries are keyed on the header's undo size and undo pc. */
static const struct
{
	type32 undo_size, undo_pc, flag;
} gfx_flags[] =
{
	{ 0x2500, 0x6624, 0x876 },	/* Corruption v1.12 (Magnetic Windows) */
	{ 0x2a00, 0x583a, 0x92c },	/* Fish v1.10 (Magnetic Windows) */
	{ 0x3400, 0x6528, 0x9e6 },	/* Guild v1.3 (Magnetic Windows) */
	{ 0x3900, 0x75f2, 0xb86 },	/* Wonderland v1.21 (Magnetic Windows) */
};

/* Clear this before ms_init() to leave the flag as the story file has it.
   Scripts/ *.rec were recorded that way and type GRAPHICS themselves. */
type8 ms_graphics_at_start = 1;

static void ms_graphics_on_at_start(type8 have_gfx)
{
	size_t i;

	if (!have_gfx || !ms_graphics_at_start || version < 4)
		return;
	if (version == 5 && native_amiga)
		return; /* it shows its pictures unasked */
	if (version == 5)
	{
		/* The 68000 code has its variables at a4, 0x7000 into the code.
		   Its GRAPHICS command is "pea ...(pc); jsr print(a4); message
		   number; lea flag(a4),a0; bsr ...; tst.b (a0); beq". */
		type8 *start = code + NATIVE_BASE, *verb;
		type32 size = mem_size - NATIVE_BASE - NATIVE_SPARE, flag;

		for (i = 10; i + 12 <= size; i += 2)
		{
			verb = start + i;
			if (read_w(verb) != 0x41EC || read_w(verb + 4) != 0x6100 ||
				read_w(verb + 8) != 0x4A10 || verb[10] != 0x67 ||
				read_w(verb - 10) != 0x487A || read_w(verb - 6) != 0x4EAC)
				continue;
			flag = 0x7000 + (type16s)read_w(verb + 2);
			if (flag < size)
				start[flag] = 0xff;
			return;
		}
		return;
	}
	for (i = 0; i < sizeof(gfx_flags) / sizeof(gfx_flags[0]); i++)
	{
		if (gfx_flags[i].undo_size == undo_size &&
			gfx_flags[i].undo_pc == undo_pc &&
			gfx_flags[i].flag < undo_size)
			code[gfx_flags[i].flag] = 0xff;
	}
}

static type8 ms_init_streams(struct ms_stream *fp, struct ms_stream *gfx,
	struct ms_stream *hnt, struct ms_stream *snd)
{
	type8 header[42], header2[8];
	type32 i, dict_size, string2_size, code_size, dec;
	type8 ok = 0;

	ms_stop();
	undo_clear();
	item_reset();
	ms_seed((type32)time(0));

	if ((ms_stream_read(fp, header, 42) != 42) || (read_l(header) != 0x4d615363) ||
		(read_l(header + 8) != 42))
		goto fail;

	ms_freemem();
	native_amiga = 0;
	version = header[13];
	code_size = read_l(header + 14);
	string_size = read_l(header + 18);
	string2_size = read_l(header + 22);
	dict_size = read_l(header + 26);
	undo_size = read_l(header + 34);
	undo_pc = read_l(header + 38);

	if (version > 5)
		goto fail;
	if ((version < 4) && (code_size < 65536))
		mem_size = 65536;
	else
		mem_size = code_size;
	if (version == 5)
	{
		/* 68000 code that runs on m68k.c: see native_setup(). All of its
		   memory is kept for undo and restart. */
		if (code_size > 0x800000)
			goto fail;
		mem_size = NATIVE_BASE + code_size + NATIVE_SPARE;
		undo_size = mem_size;
	}

	/* Some C libraries don't like malloc(0), so make
	   sure that undo_size is always positive. */
	if (undo_size == 0)
		undo_size = 8;

	sd = (type8)((dict_size != 0L) ? 1 : 0); /* if (sd) => separate dict */

	if (!(code = malloc(mem_size)) || !(string2 = malloc(string2_size)) ||
			!(restart = malloc(undo_size)) || (sd &&
			!(dict = malloc(dict_size))))
		goto fail_free;
	if (string_size > MAX_STRING_SIZE)
	{
		if (!(string = malloc(MAX_STRING_SIZE)) ||
			!(string3 = malloc(string_size - MAX_STRING_SIZE)))
			goto fail_free;
	}
	else
	{
		if (!(string = malloc(string_size)))
			goto fail_free;
	}
	if (!(undo_top = malloc(undo_size)))
		goto fail_free;
	if (version == 5)
	{
		memset(code, 0, mem_size);
		if (ms_stream_read(fp, code + NATIVE_BASE, code_size) != code_size)
			goto fail_free;
		native_setup();
	}
	else if (ms_stream_read(fp, code, code_size) != code_size)
		goto fail_free;
	ms_graphics_on_at_start(ms_stream_is_open(gfx));
	memcpy(restart, code, undo_size);	/* fast restarts */
	if (string_size > MAX_STRING_SIZE)
	{
		if (ms_stream_read(fp, string, MAX_STRING_SIZE) != MAX_STRING_SIZE)
			goto fail_free;
		if (ms_stream_read(fp, string3, string_size - MAX_STRING_SIZE) != string_size - MAX_STRING_SIZE)
			goto fail_free;
	}
	else
	{
		if (ms_stream_read(fp, string, string_size) != string_size)
			goto fail_free;
	}
	if (ms_stream_read(fp, string2, string2_size) != string2_size)
		goto fail_free;
	if (sd && ms_stream_read(fp, dict, dict_size) != dict_size)
		goto fail_free;
	dict_length = sd ? dict_size : 0;
	dec = read_l(header + 30);
	if (dec >= string_size)
		decode_table = string2 + dec - string_size;
	else
	{
		if (dec >= MAX_STRING_SIZE)
			decode_table = string3 + dec - MAX_STRING_SIZE;
		else
			decode_table = string + dec;
	}
	ms_stream_close(fp);

	for (i = 0; i < 8; i++)
		dreg[i] = areg[i] = 0;
	write_reg(8 + 7, 2, 0xfffe);	/* Stack-pointer, -2 due to MS-DOS segments */
	pc = 0;
	zflag = nflag = cflag = vflag = 0;
	i_count = 0;
	running = 1;
	if (version == 5)
		native_reset();

	if (version >= 4)
	{
		/* Try loading the hints */
		if (ms_stream_is_open(hnt))
			init_hints(hnt);

		/* Try loading the music */
		if (ms_stream_is_open(snd))
		{
			snd_stream = *snd;
			memset(snd, 0, sizeof(*snd));
			if (ms_stream_read(&snd_stream, header2, 8) != 8)
				ms_stream_close(&snd_stream);
			else if (read_l(header2) == 0x4D615364) /* MaSd */
			{
				init_snd(header2);
#ifdef LOGSND
				out2("Sound file loaded.\n");
#endif
			}
		}
	}
	ms_stream_close(hnt);
	ms_stream_close(snd);

	if (!ms_stream_is_open(gfx))
		return 1;
	gfx_stream = *gfx;
	memset(gfx, 0, sizeof(*gfx));
	if (ms_stream_read(&gfx_stream, header2, 8) != 8)
	{
		ms_stream_close(&gfx_stream);
		return 1;
	}

	if (!ms_is_magwin() && read_l(header2) == 0x4D615069) /* MaPi */
		return init_gfx1(header2);
	else if (ms_is_magwin() && read_l(header2) == 0x4D615032) /* MaP2 */
		return init_gfx2(header2);
	ms_stream_close(&gfx_stream);
	return 1;

fail_free:
	ms_freemem();
fail:
	ms_stream_close(fp);
	ms_stream_close(gfx);
	ms_stream_close(hnt);
	ms_stream_close(snd);
	return ok;
}

/* zero all registers and flags and load the game */

type8 ms_init(type8s * name, type8s * gfxname, type8s * hntname, type8s * sndname)
{
	struct ms_stream fp, gfx, hnt, snd;

#if defined(LOGEMU) || defined(LOGGFX) || defined(LOGHNT)
	dbg_log = fopen(LOG_FILE, "wt");
#endif
	if (!name)
		return ms_restart();

	ms_stop();
	if (!ms_stream_open_file(&fp, name))
		return 0;
	ms_stream_open_file(&gfx, gfxname);
	ms_stream_open_file(&hnt, hntname);
	ms_stream_open_file(&snd, sndname);
	return ms_init_streams(&fp, &gfx, &hnt, &snd);
}

/* As ms_init(), but the four files are given as memory blocks, which the
   emulator copies where it needs to keep them. mag == 0 restarts. */
type8 ms_init_mem(const type8 * mag, type32 mag_size, const type8 * gfxdata, type32 gfx_size,
	const type8 * hntdata, type32 hnt_size, const type8 * snddata, type32 snd_size)
{
	struct ms_stream fp, gfx, hnt, snd;

#if defined(LOGEMU) || defined(LOGGFX) || defined(LOGHNT)
	dbg_log = fopen(LOG_FILE, "wt");
#endif
	if (!mag)
		return ms_restart();

	ms_stop();
	if (!ms_stream_open_mem(&fp, mag, mag_size, 0))
		return 0;
	ms_stream_open_mem(&gfx, gfxdata, gfx_size, 1);
	ms_stream_open_mem(&hnt, hntdata, hnt_size, 0);
	ms_stream_open_mem(&snd, snddata, snd_size, 1);
	return ms_init_streams(&fp, &gfx, &hnt, &snd);
}

type8 is_blank(type16 line, type16 width)
{
	type32s i;

	for (i = line * width; i < (line + 1) * width; i++)
		if (gfx_buf[i])
			return 0;
	return 1;
}

/* Extracts and decompresses a version 1-3 (MaPi format) picture.
   The image data uses Huffman-coded run-length encoding with vertical
   XOR delta obfuscation — the same scheme used by Infocom's V6 graphics
   (see bocfel/z6/decompress_amiga.cpp for a closely related implementation).

   Parameters:
     pic - picture number (index into the graphics offset table)
     w   - receives the image width in pixels
     h   - receives the image height in pixels (trimmed of blank rows)
     pal - receives the 16-entry RGB palette (each entry is a type16)

   Returns a pointer into gfx_buf containing the decompressed pixel data,
   offset past any leading blank scanlines. Returns 0 on failure.

   The picture's binary layout (at the offset found in gfx_data):
     +0x02: left edge       +0x04: right edge (width = right - left)
     +0x06: height
     +0x1C: 16-word palette (32 bytes)
     +0x3C: Huffman tree size (number of interior nodes)
     +0x42: Huffman decode table (tablesize * 2 bytes)
     After table: compressed bitstream data

   A picture may end with a palette for each of its lines, as height times
   16 words, followed by the four bytes "LPal". It is then drawn with those
   in place of the one at 0x1C; see ms_line_palettes(). */
type8 *ms_extract1(type8 pic, type16 * w, type16 * h, type16 * pal)
{
	type8 *decode_table, *bitstream, *pic_buffer;
	type8 bit_position, color_index, tree_node, leaf_value;
	type16 tree_root, remaining_runs;
	type32 pixel_index, byte_offset, datasize, pixel_count, pic_offset;
	type32 pic_end, i;

	/* Look up this picture's offset in the graphics data index table, and
	   where it ends: at the next one's, or at the end of the file */
	pic_offset = read_l(gfx_data + 4 * pic);
	pic_end = pic + 1 < 32 ? read_l(gfx_data + 4 * (pic + 1)) : 0;
	if (pic_end <= pic_offset || pic_end > gfx1_size)
		pic_end = gfx1_size;
#ifdef SAVEMEM
	/* In SAVEMEM mode, seek to the picture in the file and read it
	   into a temporary buffer rather than keeping all graphics in memory */
	if (ms_stream_seek(&gfx_stream, pic_offset) != 0)
		return 0;
	datasize = pic_end - pic_offset;
	if (!(pic_buffer = malloc(datasize)))
		return 0;
	if (ms_stream_read(&gfx_stream, pic_buffer, datasize) != datasize)
	{
		free(pic_buffer);
		return 0;
	}
#else
	/* Otherwise, point directly into the in-memory graphics data.
	   The -8 accounts for the 8-byte "MaPi" file header. */
	pic_buffer = gfx_data + pic_offset - 8;
	datasize = pic_end - pic_offset;
#endif

	/* Read the 16-entry palette from the picture header */
	for (i = 0; i < 16; i++)
		pal[i] = read_w(pic_buffer + 0x1c + 2 * i);
	w[0] = (type16)(read_w(pic_buffer + 4) - read_w(pic_buffer + 2));
	h[0] = read_w(pic_buffer + 6);

	/* Locate the Huffman decode table and the compressed bitstream that
	   follows it. Each interior node has two children (2 bytes each). */
	tree_root = read_w(pic_buffer + 0x3c);
	decode_table = pic_buffer + 0x42;
	bitstream = decode_table + tree_root * 2 + 2;
	pixel_count = h[0] * w[0];

	if (pixel_count > MAX_PICTURE_SIZE)
	{
#ifdef SAVEMEM
		free(pic_buffer);
#endif
		return 0;
	}

	/* Decode the Huffman/RLE bitstream into palette-indexed pixels.
	   Walk the Huffman tree bit by bit: a 1-bit follows the left child
	   (decode_table[2*node]), a 0-bit follows the right child
	   (decode_table[2*node+1]). Leaf nodes have bit 7 set (>= 0x80).
	   Leaf values >= 0x10 encode a run length (repeat current color),
	   values < 0x10 set a new color index with an implicit count of 1. */
	remaining_runs = 0;
	color_index = 0;
	bit_position = 7;
	byte_offset = 0;

	for (pixel_index = 0; pixel_index < pixel_count; pixel_index++, remaining_runs--)
	{
		if (!remaining_runs)
		{
			tree_node = (type8)tree_root;
			while (tree_node < 0x80)
			{
				if (bitstream[byte_offset] & (1 << bit_position))
					tree_node = decode_table[2 * tree_node];
				else
					tree_node = decode_table[2 * tree_node + 1];
				if (!bit_position)
					byte_offset++;
				bit_position = (type8)(bit_position ? bit_position - 1 : 7);
			}
			leaf_value = tree_node & 0x7f;
			if (leaf_value >= 0x10)
				remaining_runs = leaf_value - 0x10;
			else
			{
				color_index = (type8)leaf_value;
				remaining_runs = 1;
			}
		}
		gfx_buf[pixel_index] = color_index;
	}

	/* Delta decode: XOR each pixel with the one directly above it.
	   The first scanline is stored literally. */
	for (pixel_index = w[0]; pixel_index < pixel_count; pixel_index++)
		gfx_buf[pixel_index] ^= gfx_buf[pixel_index - w[0]];

	/* Palettes for the lines, at the end */
	if (datasize >= 0x42 + 32 * (type32)h[0] + 4 &&
		!memcmp(pic_buffer + datasize - 4, "LPal", 4))
	{
		type8 *from = pic_buffer + datasize - 4 - 32 * h[0];
		type16 *to = realloc(line_palettes, 32 * h[0]);

		if (to)
		{
			line_palettes = to;
			for (i = 0; i < 16 * (type32)h[0]; i++)
				line_palettes[i] = read_w(from + 2 * i);
			line_palettes_valid = 1;
		}
	}

#ifdef SAVEMEM
	free(pic_buffer);
#endif
	/* Trim blank (all-zero) scanlines from the bottom and top of the
	   image, adjusting the height and returning a pointer past any
	   leading blank rows. */
	for (; h[0] > 0 && is_blank((type16)(h[0] - 1), w[0]); h[0]--);
	for (i = 0; h[0] > 0 && is_blank((type16)i, w[0]); h[0]--, i++);
	line_palettes_top = (type16)i;
	return gfx_buf + i * w[0];
}

type16s find_name_in_header(type8s * name, type8 upper)
{
	type16s header_pos = 0;
	type8s pic_name[8];
	type8 i;

	for (i = 0; i < 8; i++)
		pic_name[i] = 0;
	strncpy(pic_name,name,6);
	if (upper)
	{
		for (i = 0; i < 8; i++)
			pic_name[i] = (type8s)toupper(pic_name[i]);
	}

	while (header_pos < gfx2_hsize)
	{
		type8s* hname = (type8s*)(gfx2_hdr + header_pos);
		if (strncmp(hname,pic_name,6) == 0)
			return header_pos;
		header_pos += 16;
	}
	return -1;
}

void extract_frame(struct picture * pic)
{
	type32 i, x, y, bit_x, mask, ywb, yw, value, values[4];

	if (pic->width * pic->height > MAX_PICTURE_SIZE)
	{
		ms_fatal("picture too large");
		return;
	}

	for (y = 0; y < pic->height; y++)
	{
		ywb = y * pic->wbytes;
		yw = y * pic->width;

		for (x = 0; x < pic->width; x++)
		{
			if ((x % 8) == 0)
			{
				for (i = 0; i < 4; i++)
					values[i] = pic->data[ywb + (x / 8) + (pic->plane_step * i)];
			}

			bit_x = 7 - (x & 7);
			mask = 1 << bit_x;
			value = ((values[0] & mask) >> bit_x) << 0|
					((values[1] & mask) >> bit_x) << 1|
					((values[2] & mask) >> bit_x) << 2|
					((values[3] & mask) >> bit_x) << 3;
			value &= 15;

			gfx_buf[yw + x] = (type8)value;
		}
	}
}

type8 *ms_extract2(type8s * name, type16 * w, type16 * h, type16 * pal, type8 * is_anim)
{
	struct picture main_pic;
	type32 offset = 0, length = 0, i;
	type16s header_pos = -1;
#ifndef NO_ANIMATION
	type8* anim_data;
	type32 j;
#endif

	if (is_anim != 0)
		*is_anim = 0;
	gfx2_name = name;

#ifndef NO_ANIMATION
	pos_table_size = 0;
#endif

#ifdef NO_ANIMATION
	/* Find the uppercase (no animation) version of the picture first. */
	header_pos = find_name_in_header(name,1);
#endif
	if (header_pos < 0)
		header_pos = find_name_in_header(name,0);
	if (header_pos < 0)
		return 0;

	offset = read_l(gfx2_hdr + header_pos + 8);
	length = read_l(gfx2_hdr + header_pos + 12);

	if (offset != 0)
	{
		if (gfx2_buf)
		{
			free(gfx2_buf);
			gfx2_buf = 0;
		}

		gfx2_buf = malloc(length);
		if (!gfx2_buf)
			return 0;

		if (ms_stream_seek(&gfx_stream, offset) != 0)
		{
			free(gfx2_buf);
			gfx2_buf = 0;
			return 0;
		}

		if (ms_stream_read(&gfx_stream, gfx2_buf, length) != length)
		{
			free(gfx2_buf);
			gfx2_buf = 0;
			return 0;
		}

		for (i = 0; i < 16; i++)
			pal[i] = read_w2(gfx2_buf + 4 + (2 * i));

		main_pic.data = gfx2_buf + 48;
		main_pic.data_size = read_l2(gfx2_buf + 38);
		main_pic.width = read_w2(gfx2_buf + 42);
		main_pic.height = read_w2(gfx2_buf + 44);
		main_pic.wbytes = (type16)(main_pic.data_size / main_pic.height);
		main_pic.plane_step = (type16)(main_pic.wbytes / 4);
		main_pic.mask = (type8*)0;
		extract_frame(&main_pic);

		*w = main_pic.width;
		*h = main_pic.height;

#ifndef NO_ANIMATION
		/* Check for an animation */
		anim_data = gfx2_buf + 48 + main_pic.data_size;
		if ((anim_data[0] != 0xD0) || (anim_data[1] != 0x5E))
		{
			type8 *current;
			type16 frame_count, command_count;
			type16 value1, value2;

			if (is_anim != 0)
				*is_anim = 1;

			current = anim_data + 6;
			frame_count = read_w2(anim_data + 2);
			if (frame_count > MAX_ANIMS)
			{
				ms_fatal("animation frame array too short");
				return 0;
			}

			/* Loop through each animation frame */
			for (i = 0; i < frame_count; i++)
			{
				anim_frame_table[i].data = current + 10;
				anim_frame_table[i].data_size = read_l2(current);
				anim_frame_table[i].width = read_w2(current + 4);
				anim_frame_table[i].height = read_w2(current + 6);
				anim_frame_table[i].wbytes = (type16)(anim_frame_table[i].data_size / anim_frame_table[i].height);
				anim_frame_table[i].plane_step = (type16)(anim_frame_table[i].wbytes / 4);
				anim_frame_table[i].mask = (type8*)0;

				current += anim_frame_table[i].data_size + 12;
				value1 = read_w2(current - 2);
				value2 = read_w2(current);

				/* Get the mask */
				if ((value1 == anim_frame_table[i].width) && (value2 == anim_frame_table[i].height))
				{
					type16 skip;

					anim_frame_table[i].mask = (type8*)(current + 4);
					skip = read_w2(current + 2);
					current += skip + 6;
				}
			}

			/* Get the positioning tables */
			pos_table_size = read_w2(current - 2);
			if (pos_table_size > MAX_POSITIONS)
			{
				ms_fatal("animation position array too short");
				return 0;
			}

#ifdef LOGGFX_EXT
			out2("POSITION TABLE DUMP\n");
#endif
			for (i = 0; i < pos_table_size; i++)
			{
				pos_table_count[i] = read_w2(current + 2);
				current += 4;

				if (pos_table_count[i] > MAX_ANIMS)
				{
					ms_fatal("animation position array too short");
					return 0;
				}

				for (j = 0; j < pos_table_count[i]; j++)
				{
					pos_table[i][j].x = read_w2(current);
					pos_table[i][j].y = read_w2(current + 2);
					pos_table[i][j].number = read_w2(current + 4) - 1;
					current += 8;
#ifdef LOGGFX_EXT
					out2("Position entry: Table: %d  Entry: %d  X: %d Y: %d Frame: %d\n",
						i,j,pos_table[i][j].x,pos_table[i][j].y,pos_table[i][j].number);
#endif
				}
			}

			/* Get the command sequence table */
			command_table = current + 2;

			for (i = 0; i < MAX_POSITIONS; i++)
			{
				anim_table[i].flag = -1;
				anim_table[i].count = -1;
			}
			command_index = 0;
			anim_repeat = 0;
			pos_table_index = -1;
			pos_table_max = -1;
		}
#endif
		return gfx_buf;
	}
	return 0;
}

/*
 * The item windows of a Magnetic Windows game. The game tells its
 * interpreter when the things carried or the things in the room have
 * changed, and the interpreter then asks for the list, with requests that
 * the game reads in place of a line:
 *   4, 3      choose the things carried or the things in the room
 *   0x26      send the list chosen: the game answers with command packet 9
 *             (the number of things) and a packet 8 for each (the object
 *             and the name of its icon)
 *   0x22      print a format, here "%n" and an object for its name, such
 *             as "grey dress"; the text comes on the channel for window
 *             titles
 * The same is done here, before the front end is asked for a line, and the
 * answers are kept for ms_items() and ms_item_name().
 */
#define ITEM_LIST_MAX 64

static struct
{
	type16 object;
	char name[48];
	char icon[9];
} item_list[2][ITEM_LIST_MAX];
static type16 item_count[2] = {0, 0}, item_asked = 0, item_name_length = 0;
static type8 item_stale = 3, item_step = 0, item_which = 0, item_naming = 0;

static void item_reset(void)
{
	item_count[0] = item_count[1] = 0;
	item_stale = 3;
	item_step = 0;
	item_naming = 0;
}

/* Where the record of an object or a room is in memory, or 0. Records are
   14 bytes each. A game that is a program for the Amiga or the Atari ST
   has its table where native_find_properties() found it. */
static type32 native_properties;

/* Where a version 5 game, native 68000 code, has its dictionary: it isn't
   in a file of its own but among the program's data. 0 if not found; see
   native_find_dictionary(). */
static type32 native_dictionary;

static type32 object_record(type16 obj)
{
	type32 table = version == 5 ? native_properties : properties;
	type32 offset = table + 14 * (type32)obj;

	if (!table || !obj || obj > fp_size || offset + 14 > mem_size)
		return 0;
	return offset;
}

/* A character of the name asked for */
static void item_name_char(type8 c)
{
	if (item_naming && c >= 0x20 && item_name_length + 1 < sizeof(item_list[0][0].name))
		item_list[item_which][item_asked - 1].name[item_name_length++] = (char)c;
}

/* The game sends a list: count things are to follow, or here is one */
static void item_packet(int first, type16 value, const type8 *icon)
{
	if (item_step != 2)
		return;
	if (first)
		item_count[item_which] = 0;
	else if (item_count[item_which] < ITEM_LIST_MAX)
	{
		char *name = item_list[item_which][item_count[item_which]].icon;
		int i;

		for (i = 0; i < 8 && icon[i] > 0x20 && icon[i] < 0x7f; i++)
			name[i] = (char)icon[i];
		name[i] = 0;
		item_list[item_which][item_count[item_which]].object = value;
		item_list[item_which][item_count[item_which]++].name[0] = 0;
	}
}

/* The next request to make of the game before it gets its line, with its
   data and length; 0 when the lists are up to date. */
static type8 item_request(type8 *data, type16 *length)
{
	*length = 0;
	/* Only a Magnetic Windows game knows of requests */
	if (version < 4 || native_amiga)
		return 0;
	if (item_naming)
	{
		char *name = item_list[item_which][item_asked - 1].name;

		while (item_name_length && name[item_name_length - 1] == ' ')
			item_name_length--;
		name[item_name_length] = 0;
		item_naming = 0;
	}
	for (;;)
	{
		if (item_step == 0)
		{
			if (!item_stale)
				return 0;
			item_which = (type8)((item_stale & 1) ? 0 : 1);
			item_stale &= (type8)~(1 << item_which);
			item_step = 1;
			return (type8)(item_which ? 3 : 4);
		}
		if (item_step == 1)
		{
			item_count[item_which] = 0;
			item_asked = 0;
			item_step = 2;
			return 0x26;
		}
		if (item_asked < item_count[item_which])
		{
			type16 object = item_list[item_which][item_asked++].object;

			data[0] = '%';
			data[1] = 'n';
			data[2] = (type8)(object >> 8);
			data[3] = (type8)object;
			data[4] = 0;
			*length = 5;
			item_name_length = 0;
			item_naming = 1;
			return 0x22;
		}
		item_step = 0;
	}
}

/* The request to make before the next line: first the item lists, then the
   picture of a room entered without one (see picture_room). */
static type8 game_request(type8 *data, type16 *length)
{
	type8 kind = item_request(data, length), room = picture_wanted;

	if (kind)
		return kind;
	picture_wanted = 0;
	if (picture_shown || !room || version < 4 || native_amiga)
	{
		picture_shown = 0;
		return 0;
	}
	data[0] = 0;
	data[1] = room;
	data[2] = 0;
	*length = 3;
	return MS_REQUEST_VIEW_GRAPHIC;
}

/*
 * The things the game lists as carried include the clothes worn. To tell
 * them apart the object's record is read: records are 14 bytes each, and
 * byte 6 says how the object is placed (0x04: worn by the player). If
 * the records can't be found, everything counts as carried.
 */
type16 ms_items(type8 list, type16 *items, type16 max)
{
	type16 i, count = 0;
	int which = list == MS_ITEMS_ROOM;

	if (version < 4 || list > MS_ITEMS_ROOM)
		return 0;
	for (i = 0; i < item_count[which] && count < max; i++)
	{
		type16 obj = item_list[which][i].object;

		if (!which)
		{
			type32 offset = object_record(obj);
			int worn = offset
				&& code[offset + 6] == 0x04;

			if (worn != (list == MS_ITEMS_WORN))
				continue;
		}
		items[count++] = obj;
	}
	return count;
}

/*
 * The name the game gave for a listed thing. Anything else, such as a room
 * of the map, gets its noun from the dictionary, which is a run of sections
 * that each end with 0x82. A word ends with a character that has bit 7 set;
 * 0x81 stands for a missing word. Section 6 has the nouns, in object order.
 */
type8 ms_item_icon(type16 item, char *name, type16 size)
{
	type16 i, j;

	if (size < 2)
		return 0;
	for (i = 0; i < 2; i++)
	{
		for (j = 0; j < item_count[i]; j++)
		{
			if (item_list[i][j].object == item && item_list[i][j].icon[0])
			{
				strncpy(name, item_list[i][j].icon, size - 1);
				name[size - 1] = 0;
				return 1;
			}
		}
	}
	return 0;
}

type8 ms_item_name(type16 item, char *name, type16 size)
{
	type32 i = 0, words_length = dict_length;
	type16 section = 0, word = 1, length = 0;
	const type8 *words = dict;

	if (version < 4 || item == 0 || size < 2)
		return 0;
	for (i = 0; i < 2; i++)
	{
		for (word = 0; word < item_count[i]; word++)
		{
			if (item_list[i][word].object == item && item_list[i][word].name[0])
			{
				strncpy(name, item_list[i][word].name, size - 1);
				name[size - 1] = 0;
				return 1;
			}
		}
	}
	if (version == 5 && native_dictionary)
	{
		words = code + native_dictionary;
		words_length = mem_size - NATIVE_SPARE - native_dictionary;
	}
	if (!words)
		return 0;
	i = 0;
	word = 1;
	while (i < words_length && section < 6)
	{
		if (words[i++] == 0x82)
			section++;
	}
	for (; i < words_length && words[i] != 0x82; i++)
	{
		type8 c = words[i];

		if (word == item)
		{
			if (c == 0x81)
				return 0;
			if (length + 1 < size)
				name[length++] = (char)((c & 0x7f) == '_' ? ' ' : (c & 0x7f));
			if (c & 0x80)
			{
				name[length] = 0;
				return 1;
			}
		}
		else if (c & 0x80)
			word++;
	}
	return 0;
}

/* Byte 4 of a room's record has bit 4 set once the player has been there.
   The bit means something else for other things, so byte 6 is checked to
   see that it is a room. */
/* A request for the game that is not a line of text: see ms_request() in
   defs.h. It is handed over by the next read of the keyboard. */
static type8 request_code = 0, request_data[16];
static type16 request_length = 0;

type8 ms_request(type8 code, const type8 *data, type16 length)
{
	if (version < 4 || !code || length > sizeof(request_data))
		return 0;
	request_code = code;
	request_length = length;
	if (length)
		memcpy(request_data, data, length);
	return 1;
}

type8 ms_room_visited(type16 room)
{
	type32 p = object_record(room);

	if (version < 4 || !p)
		return 0;
	return (type8)((code[p + 6] & 0x40) && (code[p + 4] & 0x10));
}

/* The width that the pictures of a Magnetic Windows game are scaled for,
   read from the header of each picture; 0 for other games, or if none can
   be read. In Wonderland it is that of the picture of the first room, the
   river bank (262; most are narrower and a few wider, up to 289). The
   games of the Collection have nearly all their pictures at one width, 256
   or a few pixels more, and there it is that of the widest. */
type16 ms_picture_standard_width(void)
{
	type32 pos;
	type16 widest = 0;
	int i;

	if (gfx_ver != 2 || !gfx2_hdr)
		return 0;
	for (pos = 0; pos + 16 <= gfx2_hsize; pos += 16)
	{
		type32 offset = read_l(gfx2_hdr + pos + 8);
		type32 length = read_l(gfx2_hdr + pos + 12);
		type8 size[4];
		type16 width;

		if (offset == 0 || length < 48)
			continue;
		if (ms_stream_seek(&gfx_stream, offset + 42) != 0 ||
			ms_stream_read(&gfx_stream, size, 4) != 4)
			continue;
		width = read_w2(size);
		if (width == 0 || width > 1024 || read_w2(size + 2) == 0)
			continue;
		for (i = 0; i < 5; i++)
		{
			if (tolower(gfx2_hdr[pos + i]) != "bank"[i])
				break;
		}
		if (i == 5)
			return width;
		if (width > widest)
			widest = width;
	}
	return widest;
}

const char *ms_picture_name(type32 pic)
{
	if (gfx_buf && gfx_ver == 2 && pic < mem_size)
		return (const char *)(code + pic);
	return 0;
}

const type16 *ms_line_palettes(void)
{
	if (!line_palettes_valid)
		return 0;
	return line_palettes + 16 * line_palettes_top;
}

type8 *ms_extract(type32 pic, type16 * w, type16 * h, type16 * pal, type8 * is_anim)
{
	if (is_anim)
		*is_anim = 0;
	line_palettes_valid = 0;

	if (gfx_buf)
	{
		switch (gfx_ver)
		{
		case 1:
			return ms_extract1((type8)pic,w,h,pal);
		case 2:
			return ms_extract2((type8s*)(code + pic),w,h,pal,is_anim);
		}
	}
	return 0;
}

type8 ms_animate(struct ms_position ** positions, type16 * count)
{
#ifndef NO_ANIMATION
	type8 got_anim = 0;
	type16 i, j, ttable;

	if ((gfx_buf == 0) || (gfx2_buf == 0) || (gfx_ver != 2))
		return 0;
	if ((pos_table_size == 0) || (command_index < 0))
		return 0;

	*count = 0;
	*positions = (struct ms_position*)0;

	while (got_anim == 0)
	{
		if (pos_table_max >= 0)
		{
			if (pos_table_index < pos_table_max)
			{
				for (i = 0; i < pos_table_size; i++)
				{
					if (anim_table[i].flag > -1)
					{
						if (*count >= MAX_FRAMES)
						{
							ms_fatal("returned animation array too short");
							return 0;
						}

						pos_array[*count] = pos_table[i][anim_table[i].flag];
#ifdef LOGGFX_EXT
						out2("Adding frame %d to buffer\n",pos_array[*count].number);
#endif
						(*count)++;

						if (anim_table[i].flag < (pos_table_count[i]-1))
							anim_table[i].flag++;
						if (anim_table[i].count > 0)
							anim_table[i].count--;
						else
							anim_table[i].flag = -1;
					}
				}
				if (*count > 0)
				{
					*positions = pos_array;
					got_anim = 1;
				}
				pos_table_index++;
			}
		}

		if (got_anim == 0)
		{
			type8 command = command_table[command_index];
			command_index++;

			pos_table_max = -1;
			pos_table_index = -1;

			switch (command)
			{
			case 0x00:
				command_index = -1;
				return 0;
			case 0x01:
#ifdef LOGGFX_EXT
				out2("Load Frame Table: %d  Start at: %d  Count: %d\n",
					command_table[command_index],command_table[command_index+1],
					command_table[command_index+2]);
#endif
				ttable = command_table[command_index];
				command_index++;

				if (ttable-1 >= MAX_POSITIONS)
				{
					ms_fatal("animation table too short");
					return 0;
				}

				anim_table[ttable-1].flag = (type16s)(command_table[command_index]-1);
				command_index++;
				anim_table[ttable-1].count = (type16s)(command_table[command_index]-1);
				command_index++;

				/* Workaround for Wonderland "catter" animation */
				if (v4_id == 0)
				{
					if (strcmp(gfx2_name,"catter") == 0)
					{
						if (command_index == 96)
							anim_table[ttable-1].count = 9;
						if (command_index == 108)
							anim_table[ttable-1].flag = -1;
						if (command_index == 156)
							anim_table[ttable-1].flag = -1;
					}
				}
				break;
			case 0x02:
#ifdef LOGGFX_EXT
				out2("Animate: %d\n", command_table[command_index]);
#endif
				pos_table_max = command_table[command_index];
				pos_table_index = 0;
				command_index++;
				break;
			case 0x03:
#ifdef LOGGFX_EXT
				out2("Stop/Repeat Param: %d\n", command_table[command_index]);
				command_index = -1;
				return 0;
#else
				if (v4_id == 0)
				{
					command_index = -1;
					return 0;
				}
				else
				{
					command_index = 0;
					anim_repeat = 1;
					pos_table_index = -1;
					pos_table_max = -1;
					for (j = 0; j < MAX_POSITIONS; j++)
					{
						anim_table[j].flag = -1;
						anim_table[j].count = -1;
					}
				}
				break;
#endif
			case 0x04:
#ifdef LOGGFX_EXT
				out2("Unknown Command: %d Prop1: %d  Prop2: %d WARNING:not parsed\n", command,
					command_table[command_index],command_table[command_index+1]);
#endif
				command_index += 3;
				return 0;
			case 0x05:
				ttable = next_table;
				command_index++;

				anim_table[ttable-1].flag = 0;
				anim_table[ttable-1].count = command_table[command_index];

				pos_table_max = command_table[command_index];
				pos_table_index = 0;
				command_index++;
				command_index++;
				next_table++;
				break;
			default:
				ms_fatal("unknown animation command");
				command_index = -1;
				return 0;
			}
		}
	}
#ifdef LOGGFX_EXT
	out2("ms_animate() returning %d frames\n",*count);
#endif
	return got_anim;
#else
	return 0;
#endif
}

type8 * ms_get_anim_frame(type16s number, type16 * width, type16 * height, type8 ** mask)
{
#ifndef NO_ANIMATION
	if (number >= 0)
	{
		extract_frame(anim_frame_table + number);
		*width = anim_frame_table[number].width;
		*height = anim_frame_table[number].height;
		*mask = anim_frame_table[number].mask;
		return gfx_buf;
	}
#endif
	return 0;
}

type8 ms_anim_is_repeating(void)
{
#ifndef NO_ANIMATION
	return anim_repeat;
#else
	return 0;
#endif
}

type16s find_name_in_sndheader(type8s * name)
{
	type16s header_pos = 0;

	while (header_pos < snd_hsize)
	{
		type8s* hname = (type8s*)(snd_hdr + header_pos);
		if (strcmp(hname,name) == 0)
			return header_pos;
		header_pos += 18;
	}
	return -1;
}

type8 *sound_extract(type8s * name, type32 * length, type16 * tempo)
{
	type32 offset = 0;
	type16s header_pos = -1;

	if (header_pos < 0)
		header_pos = find_name_in_sndheader(name);
	if (header_pos < 0)
		return 0;

	*tempo = read_w(snd_hdr + header_pos + 8);
	offset = read_l(snd_hdr + header_pos + 10);
	*length = read_l(snd_hdr + header_pos + 14);

	if (offset != 0)
	{
		if (!snd_buf)
			return 0;
		if (ms_stream_seek(&snd_stream, offset) != 0)
			return 0;
		if (*length > MAX_MUSIC_SIZE ||
			ms_stream_read(&snd_stream, snd_buf, *length) != *length)
			return 0;
		return snd_buf;
	}
	return 0;
}

/* Forgets every state kept for undo. */
static void undo_clear(void)
{
	while (undo_count)
	{
		free(undo_levels[undo_first].diff);
		undo_levels[undo_first].diff = 0;
		undo_first = (undo_first + 1) % UNDO_LEVELS;
		undo_count--;
	}
	undo_first = 0;
	undo_bytes = 0;
	undo_have_top = 0;
}

/* Forgets the oldest state. */
static void undo_drop(void)
{
	free(undo_levels[undo_first].diff);
	undo_levels[undo_first].diff = 0;
	undo_bytes -= undo_levels[undo_first].size;
	undo_first = (undo_first + 1) % UNDO_LEVELS;
	undo_count--;
}

/* Writes to out what it takes to make the older of two copies of memory
   from the newer: for each stretch that differs, the count of bytes before
   it that are the same, its length, and its bytes in the older copy. A
   stretch runs on over fewer than eight equal bytes, so that the result is
   never much larger than the memory. Returns the size; without out only
   that. */
static type32 undo_diff(const type8 *older, const type8 *newer, type8 *out)
{
	type32 pos = 0, size = 0;

	while (pos < undo_size)
	{
		type32 same = pos, start, end, length;

		while (pos < undo_size && older[pos] == newer[pos])
			pos++;
		if (pos == undo_size)
			break;
		same = pos - same;
		start = end = pos;
		while (pos < undo_size)
		{
			type32 run = pos;

			if (older[pos] != newer[pos])
			{
				end = ++pos;
				continue;
			}
			while (run < undo_size && run - pos < 8 && older[run] == newer[run])
				run++;
			if (run - pos >= 8 || run == undo_size)
				break;
			pos = run;
		}
		length = end - start;
		if (out)
		{
			memcpy(out + size, &same, 4);
			memcpy(out + size + 4, &length, 4);
			memcpy(out + size + 8, older + start, length);
		}
		size += 8 + length;
		pos = end;
	}
	return size;
}

/* Turns a copy of memory into the older one that a diff was made from. */
static void undo_patch(type8 *memory, const type8 *diff, type32 size)
{
	type32 pos = 0, at = 0;

	while (size - pos >= 8)
	{
		type32 same, length;

		memcpy(&same, diff + pos, 4);
		memcpy(&length, diff + pos + 4, 4);
		at += same;
		if (length > size - pos - 8 || at > undo_size || length > undo_size - at)
			return;
		memcpy(memory + at, diff + pos + 8, length);
		at += length;
		pos += 8 + length;
	}
}

/* Keeps the state of the game, which is about to ask for a command, for
   undo to come back to. */
void save_undo(void)
{
	struct undo_cpu cpu;
	int i;

	memset(&cpu, 0, sizeof cpu);
	if (version == 5)
	{
		for (i = 0; i < 8; i++)
		{
			cpu.d[i] = native_cpu.d[i];
			cpu.a[i] = native_cpu.a[i];
		}
		cpu.pc = native_cpu.pc;
		cpu.other_sp = native_cpu.other_sp;
		cpu.sr = native_cpu.sr;
	}
	else
	{
		for (i = 0; i < 8; i++)
		{
			cpu.d[i] = dreg[i];
			cpu.a[i] = areg[i];
		}
		cpu.i_count = i_count;
		cpu.pc = pc;	/* status flags intentionally omitted */
	}

	if (undo_have_top)
	{
		/* The state before this one goes under it. */
		type32 size = undo_diff(undo_top, code, 0);
		type8 *diff = malloc(size ? size : 1);

		if (!diff)
			undo_clear();
		else
		{
			struct undo_level *level;

			if (undo_count == UNDO_LEVELS)
				undo_drop();
			undo_diff(undo_top, code, diff);
			level = &undo_levels[(undo_first + undo_count) % UNDO_LEVELS];
			level->diff = diff;
			level->size = size;
			level->cpu = undo_top_cpu;
			level->exits = exits_top;
			undo_count++;
			undo_bytes += size;
			while (undo_count > 1 && undo_bytes > UNDO_BYTES)
				undo_drop();
		}
	}
	memcpy(undo_top, code, undo_size);
	undo_top_cpu = cpu;
	exits_top = exits_last;
	undo_have_top = 1;
}

/* Takes the game back to where it asked for the command before the last
   one. It asks again from there, which keeps that state anew, so the state
   is taken off here and each further undo goes one turn further back. */
type8 ms_undo(void)
{
	struct undo_level *level;
	int i;

	ms_flush();
	if (!undo_have_top || !undo_count)
		return 0;

	item_stale = 3;
	level = &undo_levels[(undo_first + undo_count - 1) % UNDO_LEVELS];
	undo_patch(undo_top, level->diff, level->size);
	memcpy(code, undo_top, undo_size);
	free(level->diff);
	level->diff = 0;
	undo_bytes -= level->size;
	undo_count--;
	undo_have_top = 0;
	exits_last = level->exits;
	picture_wanted = picture_shown = 0;
	if (exits_last.have)
	{
		ms_exits(exits_last.data, exits_last.count, exits_last.room);
		picture_room = exits_last.room;
		if (exits_last.data[2 * exits_last.count])
			picture_wanted = exits_last.room;
	}

	if (version == 5)
	{
		for (i = 0; i < 8; i++)
		{
			native_cpu.d[i] = level->cpu.d[i];
			native_cpu.a[i] = level->cpu.a[i];
		}
		native_cpu.pc = level->cpu.pc;
		native_cpu.other_sp = level->cpu.other_sp;
		native_cpu.sr = level->cpu.sr;
		return 1;
	}
	for (i = 0; i < 8; i++)
	{
		dreg[i] = level->cpu.d[i];
		areg[i] = level->cpu.a[i];
	}
	i_count = level->cpu.i_count;
	pc = level->cpu.pc;	/* status flags intentionally omitted */
	return 1;
}

#ifdef LOGEMU
void log_status(void)
{
	int j;

	fprintf(dbg_log, "\nD0:");
	for (j = 0; j < 8; j++)
		fprintf(dbg_log, " %8.8x", read_reg(j, 3));
	fprintf(dbg_log, "\nA0:");
	for (j = 0; j < 8; j++)
		fprintf(dbg_log, " %8.8x", read_reg(8 + j, 3));
	fprintf(dbg_log, "\nPC=%5.5x (%8.8x) ZCNV=%d%d%d%d - %d instructions\n\n",
		pc, code, zflag & 1, cflag & 1, nflag & 1, vflag & 1, i_count);
}
#endif

void ms_status(void)
{
	int j;

	fprintf(stderr, "D0:");
	for (j = 0; j < 8; j++)
		fprintf(stderr, " %8.8lx", (long) read_reg(j, 3));
	fprintf(stderr, "\nA0:");
	for (j = 0; j < 8; j++)
		fprintf(stderr, " %8.8lx", (long) read_reg(8 + j, 3));
	fprintf(stderr, "\nPC=%5.5lx ZCNV=%d%d%d%d - %ld instructions\n",
		(long) pc, zflag & 1, cflag & 1, nflag & 1, vflag & 1, (long) i_count);
}

type32 ms_count(void)
{
	return i_count;
}

/* align register pointer for word/byte accesses */

type8 *reg_align(type8 * ptr, type8 size)
{
	if (size == 1)
		ptr += 2;
	if (size == 0)
		ptr += 3;
	return ptr;
}

type32 read_reg(int i, int s)
{
	type8 *ptr;

	if (i > 15)
	{
		ms_fatal("invalid register in read_reg");
		return 0;
	}
	if (i < 8)
		ptr = (type8 *) & dreg[i];
	else
		ptr = (type8 *) & areg[i - 8];

	switch (s)
	{
	case 0:
		return reg_align(ptr, 0)[0];
	case 1:
		return read_w(reg_align(ptr, 1));
	default:
		return read_l(ptr);
	}
}

void write_reg(int i, int s, type32 val)
{
	type8 *ptr;

	if (i > 15)
	{
		ms_fatal("invalid register in write_reg");
		return;
	}
	if (i < 8)
		ptr = (type8 *) & dreg[i];
	else
		ptr = (type8 *) & areg[i - 8];

	switch (s)
	{
	case 0:
		reg_align(ptr, 0)[0] = (type8)val;
		break;
	case 1:
		write_w(reg_align(ptr, 1), (type16)val);
		break;
	default:
		write_l(ptr, val);
		break;
	}
}

/* [35c4] */

void char_out(type8 c)
{
	static type8 big = 0, period = 0, pipe = 0;

	if (c == 0xff)
	{
		big = 1;
		return;
	}
	c &= 0x7f;
	if (read_reg(3, 0))
	{
		if (c == 0x5f || c == 0x40)
			c = 0x20;
		if (version >= 4)
			item_name_char(c);
		if ((c >= 'a') && (c <= 'z'))
			c &= 0xdf;
		if (version < 4)
			ms_statuschar(c);
		return;
	}
	if (c == 0x5e)
		c = 0x0a;
	if (c == 0x40)
	{
		if (read_reg(2, 0))
			return;
		else
			c = 0x73;
	}
	if (version < 3 && c == 0x7e)
	{
		lastchar = 0x7e;
		c = 0x0a;
	}
	if (((c > 0x40) && (c < 0x5b)) || ((c > 0x60) && (c < 0x7b)))
	{
		if (big)
		{
			c &= 0xdf;
			big = 0;
		}
		if (period)
			char_out(0x20);
	}
	period = 0;
	if (version < 4)
	{
		if ((c == 0x2e) || (c == 0x3f) || (c == 0x21) || (c == 0x0a))
			big = 1;
		else if (c == 0x22)
			big = 0;
	}
	else
	{
		if ((c == 0x20) && (lastchar == 0x0a))
			return;
		if ((c == 0x2e) || (c == 0x3f) || (c == 0x21) || (c == 0x0a))
			big = 1;
		else if (c == 0x22)
			big = 0;
	}
	if (((c == 0x20) || (c == 0x0a)) && (c == lastchar))
		return;
	if (version < 3)
	{
		if (pipe)
		{
			pipe = 0;
			return;
		}
		if (c == 0x7c)
		{
			pipe = 1;
			return;
		}
	}
	else
	{
		if (c == 0x7e)
		{
			c = 0x0a;
			if (lastchar != 0x0a)
				char_out(0x0a);
		}
	}
	lastchar = c;
	if (c == 0x5f)
		c = 0x20;
	if ((c == 0x2e) || (c == 0x2c) || (c == 0x3b) || (c == 0x3a) || (c == 0x21) || (c == 0x3f))
		period = 1;
	ms_putchar(c);
}


/* extract addressing mode information [1c6f] */

void set_info(type8 b)
{
	regnr = (type8)(b & 0x07);
	admode = (type8)((b >> 3) & 0x07);
	opsize = (type8)(b >> 6);
}

/* read a word and increase pc */

void read_word(void)
{
	type8 *epc;

	epc = effective(pc);
	byte1 = epc[0];
	byte2 = epc[1];
	pc += 2;
}

/* get addressing mode and set arg1 [1c84] */

void set_arg1(void)
{
	type8 tmp[2], l1c;

	is_reversible = 1;
	switch (admode)
	{
	case 0:
		arg1 = reg_align((type8 *) & dreg[regnr], opsize);	/* Dx */
		is_reversible = 0;
#ifdef LOGEMU
		out(" d%.1d", regnr);
#endif
		break;
	case 1:
		arg1 = reg_align((type8 *) & areg[regnr], opsize);	/* Ax */
		is_reversible = 0;
#ifdef LOGEMU
		out(" a%.1d", regnr);
#endif
		break;
	case 2:
		arg1i = read_reg(8 + regnr, 2);		/* (Ax) */
#ifdef LOGEMU
		out(" (a%.1d)", regnr);
#endif
		break;
	case 3:
		arg1i = read_reg(8 + regnr, 2);		/* (Ax)+ */
		write_reg(8 + regnr, 2, read_reg(8 + regnr, 2) + (1 << opsize));
#ifdef LOGEMU
		out(" (a%.1d)+", regnr);
#endif
		break;
	case 4:
		write_reg(8 + regnr, 2, read_reg(8 + regnr, 2) - (1 << opsize));
		arg1i = read_reg(8 + regnr, 2);		/* -(Ax) */
#ifdef LOGEMU
		out(" -(a%.1d)", regnr);
#endif
		break;
	case 5:
		{
			type16s i = (type16s) read_w(effective(pc));
			arg1i = read_reg(8 + regnr, 2) + i;
			pc += 2;	/* offset.w(Ax) */
#ifdef LOGEMU
			out(" %X(a%.1d)", i, regnr);
#endif
		}
		break;
	case 6:
		tmp[0] = byte1;
		tmp[1] = byte2;
		read_word();	/* offset.b(Ax, Dx/Ax) [1d1c] */
#ifdef LOGEMU
		out(" %.2X(a%.1d,", (int) byte2, regnr);
#endif
		arg1i = read_reg(regnr + 8, 2) + (type8s) byte2;
#ifdef LOGEMU
		if ((byte1 >> 4) > 8)
			out("a%.1d", (byte1 >> 4) - 8);
		else
			out("d%.1d", byte1 >> 4);
#endif
		if (byte1 & 0x08)
		{
#ifdef LOGEMU
			out(".l)");
#endif
			arg1i += (type32s) read_reg((byte1 >> 4), 2);
		}
		else
		{
#ifdef LOGEMU
			out(".w)");
#endif
			arg1i += (type16s) read_reg((byte1 >> 4), 1);
		}
		byte1 = tmp[0];
		byte2 = tmp[1];
		break;
	case 7:		/* specials */
		switch (regnr)
		{
		case 0:
			arg1i = read_w(effective(pc));	/* $xxxx.W */
			pc += 2;
#ifdef LOGEMU
			out(" %.4X.w", arg1i);
#endif
			break;
		case 1:
			arg1i = read_l(effective(pc));	/* $xxxx */
			pc += 4;
#ifdef LOGEMU
			out(" %.4X", arg1i);
#endif
			break;
		case 2:
			arg1i = (type16s) read_w(effective(pc)) + pc;	/* $xxxx(PC) */
			pc += 2;
#ifdef LOGEMU
			out(" %.4X(pc)", arg1i);
#endif
			break;
		case 3:
			l1c = effective(pc)[0];		/* $xx(PC,A/Dx) */
#ifdef LOGEMU
			out(" ???2", arg1i);
#endif
			if (l1c & 0x08)
				arg1i = pc + (type32s) read_reg((l1c >> 4), 2);
			else
				arg1i = pc + (type16s) read_reg((l1c >> 4), 1);
			l1c = effective(pc)[1];
			pc += 2;
			arg1i += (type8s) l1c;
			break;
		case 4:
			arg1i = pc;	/* #$xxxx */
			if (opsize == 0)
				arg1i += 1;
			pc += 2;
			if (opsize == 2)
				pc += 2;
#ifdef LOGEMU
			out(" #%.4X", arg1i);
#endif
			break;
		}
		break;
	}
	if (is_reversible)
		arg1 = effective(arg1i);
}

/* get addressing mode and set arg2 [1bc5] */

void set_arg2_nosize(int use_dx, type8 b)
{
	if (use_dx)
		arg2 = (type8 *) dreg;
	else
		arg2 = (type8 *) areg;
	arg2 += (b & 0x0e) << 1;
}

void set_arg2(int use_dx, type8 b)
{
	set_arg2_nosize(use_dx, b);
	arg2 = reg_align(arg2, opsize);
}

/* [1b9e] */

void swap_args(void)
{
	type8 *tmp;

	tmp = arg1;
	arg1 = arg2;
	arg2 = tmp;
}

/* [1cdc] */

void push(type32 c)
{
	write_reg(15, 2, read_reg(15, 2) - 4);
	write_l(effective(read_reg(15, 2)), c);
}

/* [1cd1] */

type32 pop(void)
{
	type32 c;

	c = read_l(effective(read_reg(15, 2)));
	write_reg(15, 2, read_reg(15, 2) + 4);
	return c;
}

/* check addressing mode and get argument [2e85] */

void get_arg(void)
{
#ifdef LOGEMU
	out(" %.4X", pc);
#endif
	set_info(byte2);
	arg2 = effective(pc);
	pc += 2;
	if (opsize == 2)
		pc += 2;
	if (opsize == 0)
		arg2 += 1;
	set_arg1();
}

void set_flags(void)
{
	type16 i;
	type32 j;

	zflag = nflag = 0;
	switch (opsize)
	{
	case 0:
		if (arg1[0] > 127)
			nflag = 0xff;
		if (arg1[0] == 0)
			zflag = 0xff;
		break;
	case 1:
		i = read_w(arg1);
		if (i == 0)
			zflag = 0xff;
		if ((i >> 15) > 0)
			nflag = 0xff;
		break;
	case 2:
		j = read_l(arg1);
		if (j == 0)
			zflag = 0xff;
		if ((j >> 31) > 0)
			nflag = 0xff;
		break;
	}
}

/* [263a] */

int condition(type8 b)
{
	switch (b & 0x0f)
	{
	case 0:
		return 0xff;
	case 1:
		return 0x00;
	case 2:
		return (zflag | cflag) ^ 0xff;
	case 3:
		return (zflag | cflag);
	case 4:
		return cflag ^ 0xff;
	case 5:
		return cflag;
	case 6:
		return zflag ^ 0xff;
	case 7:
		return zflag;
	case 8:
		return vflag ^ 0xff;
	case 9:
		return vflag;
	case 10:
	case 12:
		return nflag ^ 0xff;
	case 11:
	case 13:
		return nflag;
	case 14:
		return (zflag | nflag) ^ 0xff;
	case 15:
		return (zflag | nflag);
	}
	return 0x00;
}

/* [26dc] */

void branch(type8 b)
{
	if (b == 0)
		pc += (type16s) read_w(effective(pc));
	else
		pc += (type8s) b;
#ifdef LOGEMU
	out(" %.4X", pc);
#endif
}

/* [2869] */

void do_add(type8 adda)
{
	if (adda)
	{
		if (opsize == 0)
			write_l(arg1, read_l(arg1) + (type8s) arg2[0]);
		if (opsize == 1)
			write_l(arg1, read_l(arg1) + (type16s) read_w(arg2));
		if (opsize == 2)
			write_l(arg1, read_l(arg1) + (type32s) read_l(arg2));
	}
	else
	{
		cflag = 0;
		if (opsize == 0)
		{
			arg1[0] += arg2[0];
			if (arg2[0] > arg1[0])
				cflag = 0xff;
		}
		if (opsize == 1)
		{
			write_w(arg1, (type16)(read_w(arg1) + read_w(arg2)));
			if (read_w(arg2) > read_w(arg1))
				cflag = 0xff;
		}
		if (opsize == 2)
		{
			write_l(arg1, read_l(arg1) + read_l(arg2));
			if (read_l(arg2) > read_l(arg1))
				cflag = 0xff;
		}
		if (version < 3 || !quick_flag)
		{
			/* Corruption onwards */
			vflag = 0;
			set_flags();
		}
	}
}

/* [2923] */

void do_sub(type8 suba)
{
	if (suba)
	{
		if (opsize == 0)
			write_l(arg1, read_l(arg1) - (type8s) arg2[0]);
		if (opsize == 1)
			write_l(arg1, read_l(arg1) - (type16s) read_w(arg2));
		if (opsize == 2)
			write_l(arg1, read_l(arg1) - (type32s) read_l(arg2));
	}
	else
	{
		cflag = 0;
		if (opsize == 0)
		{
			if (arg2[0] > arg1[0])
				cflag = 0xff;
			arg1[0] -= arg2[0];
		}
		if (opsize == 1)
		{
			if (read_w(arg2) > read_w(arg1))
				cflag = 0xff;
			write_w(arg1, (type16)(read_w(arg1) - read_w(arg2)));
		}
		if (opsize == 2)
		{
			if (read_l(arg2) > read_l(arg1))
				cflag = 0xff;
			write_l(arg1, read_l(arg1) - read_l(arg2));
		}
		if (version < 3 || !quick_flag)
		{
			/* Corruption onwards */
			vflag = 0;
			set_flags();
		}
	}
}

/* [283b] */

void do_eor(void)
{
	if (opsize == 0)
		arg1[0] ^= arg2[0];
	if (opsize == 1)
		write_w(arg1, (type16)(read_w(arg1) ^ read_w(arg2)));
	if (opsize == 2)
		write_l(arg1, read_l(arg1) ^ read_l(arg2));
	cflag = vflag = 0;
	set_flags();
}

/* [280d] */

void do_and(void)
{
	if (opsize == 0)
		arg1[0] &= arg2[0];
	if (opsize == 1)
		write_w(arg1, (type16)(read_w(arg1) & read_w(arg2)));
	if (opsize == 2)
		write_l(arg1, read_l(arg1) & read_l(arg2));
	cflag = vflag = 0;
	set_flags();
}

/* [27df] */

void do_or(void)
{
	if (opsize == 0)
		arg1[0] |= arg2[0];
	if (opsize == 1)
		write_w(arg1, (type16)(read_w(arg1) | read_w(arg2)));
	if (opsize == 2)
		write_l(arg1, read_l(arg1) | read_l(arg2));
	cflag = vflag = 0;
	set_flags();	/* [1c2b] */
}

/* [289f] */

void do_cmp(void)
{
	type8 *tmp;

	tmp = arg1;
	tmparg[0] = arg1[0];
	if (opsize != 0)
		tmparg[1] = arg1[1];
	if (opsize == 2)
	{
		tmparg[2] = arg1[2];
		tmparg[3] = arg1[3];
	}
	arg1 = tmparg;
	quick_flag = 0;
	do_sub(0);
	arg1 = tmp;
}

/* [2973] */

void do_move(void)
{

	if (opsize == 0)
		arg1[0] = arg2[0];
	if (opsize == 1)
		write_w(arg1, read_w(arg2));
	if (opsize == 2)
		write_l(arg1, read_l(arg2));
	if (version < 2 || admode != 1)
	{
		/* Jinxter: no flags if destination Ax */
		cflag = vflag = 0;
		set_flags();
	}
}

type8 do_btst(type8 a)
{
	a &= admode ? 0x7 : 0x1f;
	while (admode == 0 && a >= 8)
	{
		a -= 8;
		arg1 -= 1;
	}
	zflag = 0;
	if ((arg1[0] & (1 << a)) == 0)
		zflag = 0xff;
	return a;
}

/* bit operation entry point [307c] */

void do_bop(type8 b, type8 a)
{
#ifdef LOGEMU
	out("bop (%.2x,%.2x) ", (int) b, (int) a);
#endif
	b = b & 0xc0;
	a = do_btst(a);
#ifdef LOGEMU
	if (b == 0x00)
		out("no bop???");
#endif
	if (b == 0x40)
	{
		arg1[0] ^= (1 << a);	/* bchg */
#ifdef LOGEMU
		out("bchg");
#endif
	}
	if (b == 0x80)
	{
		arg1[0] &= ((1 << a) ^ 0xff);	/* bclr */
#ifdef LOGEMU
		out("bclr");
#endif
	}
	if (b == 0xc0)
	{
		arg1[0] |= (1 << a);	/* bset */
#ifdef LOGEMU
		out("bset");
#endif
	}
}

void check_btst(void)
{
#ifdef LOGEMU
	out("btst");
#endif
	set_info((type8)(byte2 & 0x3f));
	set_arg1();
	set_arg2(1, byte1);
	do_bop(byte2, arg2[0]);
}

void check_lea(void)
{
#ifdef LOGEMU
	out("lea");
#endif
	if ((byte2 & 0xc0) == 0xc0)
	{
		set_info(byte2);
		opsize = 2;
		set_arg1();
		set_arg2(0, byte1);
		write_w(arg2, 0);
		if (is_reversible)
			write_l(arg2, arg1i);
		else
			ms_fatal("illegal addressing mode for LEA");
	}
	else
	{
		ms_fatal("unimplemented instruction CHK");
	}
}

/* [33cc] */

void check_movem(void)
{
	type8 l1c;

#ifdef LOGEMU
	out("movem");
#endif
	set_info((type8)(byte2 - 0x40));
	read_word();
	for (l1c = 0; l1c < 8; l1c++)
	{
		if (byte2 & 1 << l1c)
		{
			set_arg1();
			if (opsize == 2)
				write_l(arg1, read_reg(15 - l1c, 2));
			if (opsize == 1)
				write_w(arg1, (type16)read_reg(15 - l1c, 1));
		}
	}
	for (l1c = 0; l1c < 8; l1c++)
	{
		if (byte1 & 1 << l1c)
		{
			set_arg1();
			if (opsize == 2)
				write_l(arg1, read_reg(7 - l1c, 2));
			if (opsize == 1)
				write_w(arg1, (type16)read_reg(7 - l1c, 1));
		}
	}
}

/* [3357] */

void check_movem2(void)
{
	type8 l1c;

#ifdef LOGEMU
	out("movem (2)");
#endif
	set_info((type8)(byte2 - 0x40));
	read_word();
	for (l1c = 0; l1c < 8; l1c++)
	{
		if (byte2 & 1 << l1c)
		{
			set_arg1();
			if (opsize == 2)
				write_reg(l1c, 2, read_l(arg1));
			if (opsize == 1)
				write_reg(l1c, 1, read_w(arg1));
		}
	}
	for (l1c = 0; l1c < 8; l1c++)
	{
		if (byte1 & 1 << l1c)
		{
			set_arg1();
			if (opsize == 2)
				write_reg(8 + l1c, 2, read_l(arg1));
			if (opsize == 1)
				write_reg(8 + l1c, 1, read_w(arg1));
		}
	}
}

/* [30e4] in Jinxter, ~540 lines of 6510 spaghetti-code */
/* The mother of all bugs, but hey - no gotos used :-) */

void dict_lookup(void)
{
	type16 dtab, doff, output, output_bak, bank, word, output2;
	type16 tmp16, i, obj_adj, adjlist, adjlist_bak;
	type8 c, c2, c3, flag, matchlen, longest, flag2;
	type8 restart = 0, accept = 0;

/*
   dtab=A5.W                    ;dict_table offset <L22>
   output=output_bak=A2.W       ;output <L24>
   A5.W=A6.W                    ;input word
   doff=A3.W                    ;lookup offset (doff) <L1C>
   adjlist=A0.W ;adjlist <L1E>
 */

	dtab = (type16)read_reg(8 + 5, 1);	/* used by version>0 */
	output = (type16)read_reg(8 + 2, 1);
	write_reg(8 + 5, 1, read_reg(8 + 6, 1));
	doff = (type16)read_reg(8 + 3, 1);
	adjlist = (type16)read_reg(8 + 0, 1);

	bank = (type16)read_reg(6, 0);	/* l2d */
	flag = 0;		/* l2c */
	word = 0;		/* l26 */
	matchlen = 0;		/* l2e */
	longest = 0;		/* 30e2 */
	write_reg(0, 1, 0);	/* apostroph */

	while ((c = sd ? dict[doff] : effective(doff)[0]) != 0x81)
	{
		if (c >= 0x80)
		{
			if (c == 0x82)
			{
				flag = matchlen = 0;
				word = 0;
				write_reg(8 + 6, 1, read_reg(8 + 5, 1));
				bank++;
				doff++;
				continue;
			}
			c3 = c;
			c &= 0x5f;
			c2 = effective(read_reg(8 + 6, 1))[0] & 0x5f;
			if (c2 == c)
			{
				write_reg(8 + 6, 1, read_reg(8 + 6, 1) + 1);
				c = effective(read_reg(8 + 6, 1))[0];
				if ((!c) || (c == 0x20) || (c == 0x27) || (!version && (matchlen > 6)))
				{
					if (c == 0x27)
					{
						write_reg(8 + 6, 1, read_reg(8 + 6, 1) + 1);
						write_reg(0, 1, 0x200 + effective(read_reg(8 + 6, 1))[0]);
					}
					if ((version < 4) || (c3 != 0xa0))
						accept = 1;
				}
				else
					restart = 1;
			}
			else if (!version && matchlen > 6 && !c2)
				accept = 1;
			else
				restart = 1;
		}
		else
		{
			c &= 0x5f;
			c2 = effective(read_reg(8 + 6, 1))[0] & 0x5f;
			if ((c2 == c && c) || (version && !c2 && (c == 0x5f)))
			{
				if (version && !c2 && (c == 0x5f))
					flag = 0x80;
				matchlen++;
				write_reg(8 + 6, 1, read_reg(8 + 6, 1) + 1);
				doff++;
			}
			else if (!version && matchlen > 6 && !c2)
				accept = 1;
			else
				restart = 1;
		}
		if (accept)
		{
			effective(read_reg(8 + 2, 1))[0] = (version) ? flag : 0;
			effective(read_reg(8 + 2, 1))[1] = (type8)bank;
			write_w(effective(read_reg(8 + 2, 1) + 2), word);
			write_reg(8 + 2, 1, read_reg(8 + 2, 1) + 4);
			if (matchlen >= longest)
				longest = matchlen;
			restart = 1;
			accept = 0;
		}
		if (restart)
		{
			write_reg(8 + 6, 1, read_reg(8 + 5, 1));
			flag = matchlen = 0;
			word++;
			if (sd)
				while (dict[doff++] < 0x80);
			else
				while (effective(doff++)[0] < 0x80);
			restart = 0;
		}
	}
	write_w(effective(read_reg(8 + 2, 1)), 0xffff);

	if (version)
	{
		/* version > 0 */
		output_bak = output;	/* check synonyms */
		while ((c = effective(output)[1]) != 0xff)
		{
			if (c == 0x0b)
			{
				if (sd)
					tmp16 = read_w(&dict[dtab + read_w(effective(output + 2)) * 2]);
				else
					tmp16 = read_w(effective(dtab + read_w(effective(output + 2)) * 2));
				effective(output)[1] = tmp16 & 0x1f;
				write_w(effective(output + 2), (type16)(tmp16 >> 5));
			}
			output += 4;
		}
		output = output_bak;
	}

/* l22 = output2,     l1e = adjlist, l20 = obj_adj, l26 = word, l2f = c2 */
/* l1c = adjlist_bak, 333C = i,      l2d = bank,    l2c = flag, l30e3 = flag2 */

	write_reg(1, 1, 0);	/* D1.W=0  [32B5] */
	flag2 = 0;
	output_bak = output;
	output2 = output;
	while ((bank = effective(output2)[1]) != 0xff)
	{
		obj_adj = (type16)read_reg(8 + 1, 1);	/* A1.W - obj_adj, ie. adjs for this word */
		write_reg(1, 0, 0);	/* D1.B=0 */
		flag = effective(output2)[0];	/* flag */
		word = read_w(effective(output2 + 2));	/* wordnumber */
		output2 += 4;	/* next match */
		if ((read_w(effective(obj_adj))) && (bank == 6))
		{
			/* Any adjectives? */
			if ((i = word) != 0)
			{
				/* Find list of valid adjs */
				do
				{
					while (effective(adjlist++)[0]);
				}
				while (--i > 0);
			}
			adjlist_bak = adjlist;
			do
			{
				adjlist = adjlist_bak;
				c2 = effective(obj_adj)[1];	/* given adjective */
				if ((tmp16 = read_w(effective(obj_adj))) != 0)
				{
					obj_adj += 2;
					while ((c = effective(adjlist++)[0]) && (c - 3 != c2));
					if (c - 3 != c2)
						write_reg(1, 0, 1);	/* invalid adjective */
				}
			}
			while (tmp16 && !read_reg(1, 0));
			adjlist = (type16)read_reg(8 + 0, 1);
		}
		if (!read_reg(1, 0))
		{
			/* invalid_flag */
			flag2 |= flag;
			effective(output)[0] = flag2;
			effective(output)[1] = (type8)bank;
			write_w(effective(output + 2), word);
			output += 4;
		}
	}
	write_reg(8 + 2, 1, output);
	output = output_bak;

	if (flag2 & 0x80)
	{
		tmp16 = output;
		output -= 4;
		do
		{
			output += 4;
			c = effective(output)[0];
		}
		while (!(c & 0x80));
		write_l(effective(tmp16), read_l(effective(output)) & 0x7fffffff);
		write_reg(8 + 2, 2, tmp16 + 4);
		if (longest > 1)
		{
			write_reg(8 + 5, 1, read_reg(8 + 5, 1) + longest - 2);
		}
	}
	write_reg(8 + 6, 1, read_reg(8 + 5, 1) + 1);
}

/* A0=findproperties(D0) [2b86], properties_ptr=[2b78] A0FE */

void do_findprop(void)
{
	type16 tmp;

	if ((version > 2) && ((read_reg(0, 1) & 0x3fff) > fp_size))
	{
		tmp = (type16)(((fp_size - (read_reg(0, 1) & 0x3fff)) ^ 0xffff) << 1);
		tmp += fp_tab;
		tmp = read_w(effective(tmp));
	}
	else
	{
		if (version < 2)
			write_reg(0, 2, read_reg(0, 2) & 0x7fff);
		else
			write_reg(0, 1, read_reg(0, 1) & 0x7fff);
		tmp = (type16)read_reg(0, 1);
	}
	tmp &= 0x3fff;
	write_reg(8 + 0, 2, tmp * 14 + properties);
}

void write_string(void)
{
	static type32 offset_bak;
	static type8 mask_bak;
	type8 c, b, mask;
	type16 ptr;
	type32 offset;

	if (!cflag)
	{
		/* new string */
		ptr = (type16)read_reg(0, 1);
		if (!ptr)
			offset = 0;
		else
		{
			offset = read_w(&decode_table[0x100 + 2 * ptr]);
			if (read_w(&decode_table[0x100]))
			{
				if (ptr >= read_w(&decode_table[0x100]))
					offset += string_size;
			}
		}
		mask = 1;
	}
	else
	{
		offset = offset_bak;
		mask = mask_bak;
	}
	do
	{
		c = 0;
		while (c < 0x80)
		{
			if (offset >= string_size)
				b = string2[offset - string_size];
			else
			{
				if (offset >= MAX_STRING_SIZE)
					b = string3[offset - MAX_STRING_SIZE];
				else
					b = string[offset];
			}
			if (b & mask)
				c = decode_table[0x80 + c];
			else
				c = decode_table[c];
			mask <<= 1;
			if (!mask)
			{
				mask = 1;
				offset++;
			}
		}
		c &= 0x7f;
		if (c && ((c != 0x40) || (lastchar != 0x20)))
			char_out(c);
	}
	while (c && ((c != 0x40) || (lastchar != 0x20)));
	cflag = c ? 0xff : 0;
	if (c)
	{
		if (version == 5)
		{
			/* The Amiga and Atari ST interpreters read one more
			   character before they stop. */
			c = 0;
			while (c < 0x80)
			{
				if (offset >= string_size)
					b = string2[offset - string_size];
				else if (offset >= MAX_STRING_SIZE)
					b = string3[offset - MAX_STRING_SIZE];
				else
					b = string[offset];
				c = decode_table[(b & mask) ? 0x80 + c : c];
				mask <<= 1;
				if (!mask)
				{
					mask = 1;
					offset++;
				}
			}
		}
		offset_bak = offset;
		mask_bak = mask;
	}
}

void output_number(type16 number)
{
	type16 tens = number / 10;

	if (tens > 0)
		ms_putchar('0'+tens);
	number -= (tens*10);
	ms_putchar('0'+number);
}

type16 output_text(const type8* text)
{
	type16 i;

	for (i = 0; text[i] != 0; i++)
		ms_putchar(text[i]);
	return i;
}

type16s hint_input(void)
{
	type8 c1, c2, c3;

	output_text(">>");
	ms_flush();

	do
	{
		c1 = ms_getchar(0);
	}
	while (c1 == '\n');
	if (c1 == 1)
		return -1; /* New game loaded, abort hints */

	c2 = ms_getchar(0);
	if (c2 == 1)
		return -1;

	/* Get and discard any remaining characters */
	c3 = c2;
	while (c3 != '\n')
	{
		c3 = ms_getchar(0);
		if (c3 == 1)
			return -1;
	}
	ms_putchar('\n');

	if ((c1 >= '0') && (c1 <= '9'))
	{
		type16 number = c1 - '0';
		if ((c2 >= '0') && (c2 <= '9'))
		{
			number *= 10;
			number += c2 - '0';
		}
		return number;
	}

	if ((c1 >= 'A') && (c1 <= 'Z'))
		c1 = 'a' + (c1 - 'A');
	if ((c1 >= 'a') && (c1 <= 'z'))
	{
		switch (c1)
		{
		case 'e':
			return -2; /* End hints */
		case 'n':
			return -3; /* Next hint */
		case 'p':
			return -4; /* Show parent hint list */
		}
	}
	return 0;
}

type16 show_hints_text(struct ms_hint* hints, type16 index)
{
	type16 i = 0, j = 0;
	type16s input;
	struct ms_hint* hint = hints+index;

	while (1)
	{
		switch (hint->nodetype)
		{

		case 1: /* folders */
			output_text("Hint categories:\n");
			for (i = 0, j = 0; i < hint->elcount; i++)
			{
				output_number(i+1);
				output_text(". ");
				j += output_text(hint->content+j)+1;
				ms_putchar('\n');
			}
			output_text("Enter hint category number, ");
			if (hint->parent != 0xffff)
				output_text("P for the parent hint menu, ");
			output_text("or E to end hints.\n");

			input = hint_input();
			switch (input)
			{
			case -1: /* A new game is being loaded */
				return 1;
			case -2: /* End hints */
				return 1;
			case -4: /* Show parent hint list */
				if (hint->parent != 0xffff)
					return 0;
			default:
				if ((input > 0) && (input <= hint->elcount))
				{
					if (show_hints_text(hints,hint->links[input-1]) == 1)
						return 1;
				}
				break;
			}
			break;

		case 2: /* hints */
			if (i < hint->elcount)
			{
				output_number(i+1);
				output_text(". ");
				j += output_text(hint->content+j)+1;

				if (i == hint->elcount-1)
				{
					output_text("\nNo more hints.\n");
					return 0; /* Last hint */
				}
				else
				{
					output_text("\nEnter N for the next hint, ");
					output_text("P for the parent hint menu, ");
					output_text("or E to end hints.\n");
				}

				input = hint_input();
				switch (input)
				{
				case -1: /* A new game is being loaded */
					return 1;
				case -2: /* End hints */
					return 1;
				case -3:
					i++;
					break;
				case -4: /* Show parent hint list */
					return 0;
				}
			}
			else
				return 0;
			break;
		}
	}
	return 0;
}

void do_line_a(void)
{
	type8 l1c;
	type8s *str;
	type16 ptr, ptr2, tmp16;
	type32 tmp32;

#ifdef LOGGFX
/*
	if (((byte2-0xdd) == 4) || ((byte2-0xdd) == 13))
		out2("--> %d\n",byte2-0xdd);
	else
		out2("LINE A %d\n",byte2-0xdd);
 */
#endif
	if ((byte2 < 0xdd) || (version < 4 && byte2 < 0xe4) || (version < 2 && byte2 < 0xed))
	{
		ms_flush();	/* flush output-buffer */
		rand_emu();	/* Increase game randomness */
		l1c = ms_getchar(1);	/* 0 means UNDO */
		if (l1c == 1)
			return;
		if (l1c)
			write_reg(1, 2, l1c);	/* d1=getkey() */
		else
		{
			if ((l1c = ms_undo()) != 0)
				output_text(undo_ok);
			else
				output_text(undo_fail);
			if (!l1c)
				write_reg(1, 2, '\n');
		}
	}
	else
		switch (byte2 - 0xdd)
		{

		case 0:	/* A0DD - Won't probably be needed at all */
			break;

		case 1:	/* A0DE */
			write_reg(1, 0, 1);	/* Should remove the manual check */
			break;

		case 2:	/* A0DF */
			command_packet((type32)read_reg(9,2));
			break;

		case 3:	/* A0E0 */
			/* Magnetic Windows: d1 = 2 or 3 says that the carried items or
			   the room items window is out of date (d0 = the object that
			   moved). */
			if (version == 4 && (read_reg(1, 2) == 2 || read_reg(1, 2) == 3))
			{
				item_stale |= (type8)(read_reg(1, 2) == 2 ? 1 : 2);
				ms_itemschanged((type8)(read_reg(1, 2) == 2 ?
					MS_WINDOW_INVENTORY : MS_WINDOW_ROOM));
			}
			break;

		case 4:	/* A0E1 Read from keyboard to (A1), status in D1 (0 for ok) */
			tmp32 = read_reg(8 + 1, 2);
			str = (type8s*)effective(tmp32);
			{
				/* First the questions about the item lists and the picture */
				type8 data[16], kind;

				if ((kind = game_request(data, &tmp16)) != 0)
				{
					if (tmp16)
						memcpy(str, data, tmp16);
					write_reg(8 + 1, 2, tmp32 + tmp16);
					write_reg(1, 2, kind);
					break;
				}
			}
			ms_flush();
			rand_emu();
			tmp16 = 0;
			do
			{
				l1c = ms_getchar(1);
				if (request_code)
					break;
				if (!l1c)
				{
					if ((l1c = ms_undo()) != 0)
						output_text(undo_ok);
					else
						output_text(undo_fail);
					if (!l1c)
					{
						tmp16 = 0;
						str[tmp16++] = '\n';
						l1c = '\n';
						output_text("\n>");
					}
					else
					{
						ms_putchar('\n');
						return;
					}
				}
				else
				{
					if (l1c == 1)
						return;
					str[tmp16++] = l1c;
#ifdef LOGGFX
					out2("%c",l1c);
#endif
				}
			}
			while (l1c != '\n' && tmp16 < 256);
			if (request_code)
			{
				/* As the original interpreters do it: the data goes to
				   (A1) with its last byte cleared, A1 is moved past it
				   and D1 has the kind of request, where 0 is a line. */
				if (request_length)
				{
					memcpy(str, request_data, request_length);
					str[request_length - 1] = 0;
				}
				write_reg(8 + 1, 2, tmp32 + request_length);
				write_reg(1, 2, request_code);
				request_code = 0;
				break;
			}
			write_reg(8 + 1, 2, tmp32 + tmp16 - 1);
			if (tmp16 != 256 && tmp16 != 1)
				write_reg(1, 1, 0);
			else
				write_reg(1, 1, 1);
			break;

		case 5:	/* A0E2 */
			/* printf("A0E2 stubbed\n"); */
			break;

		case 6:	/* A0E3 */
			if (read_reg(1, 2) == 0)
			{
				if ((version < 4) || (read_reg(6, 2) == 0))
					ms_showpic(0, 0);
			}
			/* printf("\nMoves: %u\n",read_reg(0,1)); */
			break;

		case 7:	/* A0E4 sp+=4, RTS */
			write_reg(8 + 7, 1, read_reg(8 + 7, 1) + 4);
			pc = pop();
			break;

		case 8:	/* A0E5 set z, RTS */
		case 9:	/* A0E6 clear z, RTS */
			pc = pop();
			zflag = (byte2 == 0xe5) ? 0xff : 0;
			break;

		case 10: /* A0E7 set z */
			zflag = 0xff;
			break;

		case 11: /* A0E8 clear z */
			zflag = 0;
			break;

		case 12: /* A0E9 [3083 - j] */
			ptr = (type16)read_reg(8 + 0, 1);
			ptr2 = (type16)read_reg(8 + 1, 1);
			do
			{
				l1c = dict[ptr2++];
				effective(ptr++)[0] = l1c;
			}
			while ((l1c & 0x80) == 0);
			write_reg(8 + 0, 1, ptr);
			write_reg(8 + 1, 1, ptr2);
			break;

		case 13: /* A0EA A1=write_dictword(A1,D1=output_mode) */
			ptr = (type16)read_reg(8 + 1, 1);
			tmp32 = read_reg(3, 0);
			write_reg(3, 0, read_reg(1, 0));
			do
			{
				l1c = dict[ptr++];
				char_out(l1c);
			}
			while (l1c < 0x80);
			write_reg(8 + 1, 1, ptr);
			write_reg(3, 0, tmp32);
			break;

		case 14: /* A0EB [3037 - j] */
			dict[read_reg(8 + 1, 1)] = (type8)read_reg(1, 0);
			break;

		case 15: /* A0EC */
			write_reg(1, 0, dict[read_reg(8 + 1, 1)]);
			break;

		case 16:
			ms_stop();	/* infinite loop A0ED */
			break;
		case 17:
			if (!ms_init(0, 0, 0, 0))
				ms_stop();	/* restart game ie. pc, sp etc. A0EE */
			break;
		case 18:	/* printer A0EF */
			break;
		case 19:
			ms_showpic(read_reg(0, 0), (type8)read_reg(1, 0));	/* Do_picture(D0) A0F0 */
			picture_shown = 1;
			break;
		case 20:
			ptr = (type16)read_reg(8 + 1, 1);	/* A1=nth_string(A1,D0) A0F1 */
			tmp32 = read_reg(0, 1);
			while (tmp32-- > 0)
			{
				while (effective(ptr++)[0]);
			}
			write_reg(8 + 1, 1, ptr);
			break;

		case 21: /* [2a43] A0F2 */
			cflag = 0;
			write_reg(0, 1, read_reg(2, 1));
			do_findprop();
			ptr = (type16)read_reg(8 + 0, 1);
			while (read_reg(2, 1) > 0)
			{
				if (read_w(effective(ptr + 12)) & 0x3fff)
				{
					cflag = 0xff;
					break;
				}
				if (read_reg(2, 1) == (read_reg(4, 1) & 0x7fff))
				{
					cflag = 0xff;
					break;
				}
				ptr -= 0x0e;
				write_reg(2, 1, read_reg(2, 1) - 1);
			}
			break;

		case 22:
			char_out((type8)read_reg(1, 0));	/* A0F3 */
			break;

		case 23: /* D7=Save_(filename A0) D1 bytes starting from A1  A0F4 */
			str = (version < 4) ? (type8s*)effective(read_reg(8 + 0, 1)) : 0;
			write_reg(7, 0, ms_save_file(str, effective(read_reg(8 + 1, 1)),
				(type16)read_reg(1, 1)));
			break;

		case 24: /* D7=Load_(filename A0) D1 bytes starting from A1  A0F5 */
			str = (version < 4) ? (type8s*)effective(read_reg(8 + 0, 1)) : 0;
			write_reg(7, 0, ms_load_file(str, effective(read_reg(8 + 1, 1)),
				(type16)read_reg(1, 1)));
			item_stale = 3;
			break;

		case 25: /* D1=Random(0..D1-1) [3748] A0F6 */
			l1c = (type8)read_reg(1, 0);
			write_reg(1, 1, rand_emu() % (l1c ? l1c : 1));
			break;

		case 26: /* D0=Random(0..255) [3742] A0F7 */
			tmp16 = (type16)rand_emu();
			write_reg(0, 0, tmp16 + (tmp16 >> 8));
			break;

		case 27: /* write string [D0] [2999] A0F8 */
			write_string();
			break;

		case 28: /* Z,D0=Get_inventory_item(D0) [2a9e] A0F9 */
			zflag = 0;
			ptr = (type16)read_reg(0, 1);
			do
			{
				write_reg(0, 1, ptr);
				do
				{
					do_findprop();
					ptr2 = (type16)read_reg(8 + 0, 1);	/* object properties */
					if ((effective(ptr2)[5]) & 1)
						break;	/* is_described or so */
					l1c = effective(ptr2)[6];	/* some_flags */
					tmp16 = read_w(effective(ptr2 + 8));	/* parent_object */
					if (!l1c)
					{
						/* ordinary object? */
						if (!tmp16)
							zflag = 0xff;	/* return if parent()=player */
						break;	/* otherwise try next */
					}
					if (l1c & 0xcc)
						break;	/* skip worn, bodypart, room, hidden */
					if (tmp16 == 0)
					{
						/* return if parent()=player? */
						zflag = 0xff;
						break;
					}
					write_reg(0, 1, tmp16);	/* else look at parent() */
				}
				while (1);
				ptr--;
			}
			while ((!zflag) && ptr);
			write_reg(0, 1, ptr + 1);
			break;

		case 29: /* [2b18] A0FA */
			ptr = (type16)read_reg(8, 1);
			do
			{
				if (read_reg(5, 0))
				{
					l1c = ((type32)((read_w(effective(ptr)) & 0x3fff)) == read_reg(2, 1));
				}
				else
				{
					l1c = (effective(ptr)[0] == read_reg(2, 0));
				}
				if (read_reg(3, 1) == read_reg(4, 1))
				{
					cflag = 0;
					write_reg(8, 1, ptr);
				}
				else
				{
					write_reg(3, 1, read_reg(3, 1) + 1);
					ptr += 0x0e;
					if (l1c)
					{
						cflag = 0xff;
						write_reg(8, 1, ptr);
					}
				}
			}
			while ((!l1c) && (read_reg(3, 1) != read_reg(4, 1)));
			break;

		case 30: /* [2bd1] A0FB */
			ptr = (type16)read_reg(8 + 1, 1);
			do
			{
				if (dict)
					while (dict[ptr++] < 0x80);
				else
					while (effective(ptr++)[0] < 0x80);
				write_reg(2, 1, read_reg(2, 1) - 1);
			}
			while (read_reg(2, 1));
			write_reg(8 + 1, 1, ptr);
			break;

		case 31: /* [2c3b] A0FC */
			ptr = (type16)read_reg(8 + 0, 1);
			ptr2 = (type16)read_reg(8 + 1, 1);
			do
			{
				if (dict)
					while (dict[ptr++] < 0x80);
				else
					while (effective(ptr++)[0] < 0x80);
				while (effective(ptr2++)[0]);
				write_reg(0, 1, read_reg(0, 1) - 1);
			}
			while (read_reg(0, 1));
			write_reg(8 + 0, 1, ptr);
			write_reg(8 + 1, 1, ptr2);
			break;

		case 32: /* Set properties pointer from A0 [2b7b] A0FD */
			properties = (type16)read_reg(8 + 0, 1);
			if (version > 0)
				fl_sub = (type16)read_reg(8 + 3, 1);
			if (version > 1)
			{
				fl_tab = (type16)read_reg(8 + 5, 1);
				fl_size = (type16)read_reg(7, 1) + 1;
				/* A3 [routine], A5 [table] and D7 [table-size] */
			}
			if (version > 2)
			{
				fp_tab = (type16)read_reg(8 + 6, 1);
				fp_size = (type16)read_reg(6, 1);
			}
			break;

		case 33: /* A0FE */
			do_findprop();
			break;

		case 34: /* Dictionary_lookup A0FF */
			dict_lookup();
			break;
		}
}

/* emulate an instruction [1b7e] */

/* A command packet from the game to its windows: at a1reg a length word,
   then the kind of packet and its data. */
static void command_packet(type32 a1reg)
{
	type8 dtype;

	if (a1reg + 5 >= mem_size)
		return;
	dtype = (code+a1reg+2)[0];

	switch (dtype)
	{
	case 7: /* Picture */
#ifdef LOGGFX
		out2("PICTURE IS %s\n", code + a1reg + 3);
#endif
		/* gfx mode = normal, df is not called if graphics are off */
		ms_showpic(a1reg + 3, 2);
		picture_shown = 1;
		break;

	case 3: /* Exits: room, count, then pairs of direction and
	           the room it leads to */
		{
			type8 count = (code+a1reg+4)[0];
			if (count > 2 * MS_DIR_COUNT)
				count = 2 * MS_DIR_COUNT;
			if (a1reg + 5 + 2 * (type32)count < mem_size)
			{
				exits_last.have = 1;
				exits_last.room = (code+a1reg+3)[0];
				exits_last.count = count;
				memcpy(exits_last.data, code + a1reg + 5, 2 * (size_t)count + 1);
				/* A room entered that has a picture */
				if (exits_last.room != picture_room)
					picture_wanted = (code+a1reg+5)[2 * count] ? exits_last.room : 0;
				picture_room = exits_last.room;
			}
			ms_exits(code + a1reg + 5, count, (code+a1reg+3)[0]);
		}
		break;

	case 1: /* A room's exits for the map, laid out as in 3 */
		{
			type8 count = (code+a1reg+4)[0];
			if (count > 2 * MS_DIR_COUNT)
				count = 2 * MS_DIR_COUNT;
			if (a1reg + 5 + 2 * (type32)count < mem_size)
				ms_mapexits(code + a1reg + 5, count, (code+a1reg+3)[0]);
		}
		break;

	case 9: /* A list of things follows: how many */
		item_packet(1, 0, 0);
		break;

	case 8: /* A thing of the list: the object, then the name of its icon */
		item_packet(0, read_w(code + a1reg + 4), code + a1reg + 6);
		break;

	case 10: /* Open window commands */
		switch ((code+a1reg+3)[0])
		{
		case 4: /* Help/Hints */
			if (hints != 0)
			{
				if (ms_showhints(hints) == 0)
					show_hints_text(hints,0);
			}
			else
				output_text(no_hints);
			break;
		case 0: /* Carried items */
		case 1: /* Room items */
		case 2: /* Map */
		case 3: /* Compass */
			if (!ms_openwindow((code+a1reg+3)[0]))
				output_text(not_supported);
			break;
		}
		break;

	case 13: /* Music */
		switch ((code+a1reg+3)[0])
		{
		case 0: /* stop music */
			ms_playmusic(0,0,0);
			break;
		default: /* play music */
#ifdef LOGSND
			out2("MUSIC IS %s\n", code + a1reg + 3);
#endif
			{
				type32 length = 0;
				type16 tempo = 0;
				type8* midi = sound_extract(code + a1reg + 3,&length,&tempo);
				if (midi != NULL)
					ms_playmusic(midi,length,tempo);
			}
			break;
		}
		break;
	}
}

/*
 * Magnetic Windows on the Amiga and the Atari ST.
 *
 * There the game is not the subset of 68000 code that the rest of this
 * file interprets but an ordinary program for the machine's processor
 * (m68k.c runs it), and it doesn't reach its interpreter through line A
 * opcodes. Instead it is called with a pointer to a block on the stack.
 * The block starts with the addresses of thirteen functions of the
 * interpreter, which the game calls with every register saved; arguments
 * and results are passed in the rest of the block:
 *
 *   0x34 long  address of a line buffer or a command packet
 *   0x38 long  kind of request read; which side window is out of date
 *   0x3c long  address  \
 *   0x40 long  length    > of memory to save, load or read again
 *   0x44 long  offset in the code, for reading again
 *   0x48 long  seed for the random numbers, set before the game starts
 *   0x4c long  message number
 *   0x50 byte  0xff to go on with the last message; set to 0xff if the
 *              message stopped at " @"
 *   0x51 byte  result of saving or loading: 0 done, 0xff failed
 *   0x53 byte  character to print
 *   0x54 byte  not 0 to leave out the plural "s" that "@" stands for
 *   0x55 byte  where the output goes
 *   0x56, 0x57 bytes  flags, see native_call()
 *
 * This was read from the Amiga interpreter of the Magnetic Scrolls
 * Collection (the file "game"). Here the functions are single line A
 * opcodes, placed below the game, which the hook catches.
 *
 * Wonderland is older and knows only the first eleven functions, so
 * everything after them is 8 bytes nearer the start of its block: its
 * line buffer is at 0x2c and its seed at 0x40. native_shift is that
 * distance, and native_block() is the block's address less it, so that
 * the offsets above hold for both.
 */

#define NATIVE_BLOCK	0x400	/* the block */
#define NATIVE_STUBS	0x500	/* the functions: an opcode and rts each */
#define NATIVE_STACK	0xF000	/* top of the stack */
#define NATIVE_CALLS	13

static type32 native_shift;

/* Where the offsets of the Collection's block are counted from. */
static type8 *native_block(void)
{
	return code + NATIVE_BLOCK - native_shift;
}

static type32 native_long(type32 offset)
{
	return read_l(native_block() + offset);
}

/* Which block the game expects is told from where it fetches the seed as
   it starts: `movea.l -$6fe4(a4),a0` / `move.l $48(a0),...`, or $40 in
   Wonderland. */
static void native_find_shift(void)
{
	static const type8 fetch[] = {0x20, 0x6c, 0x90, 0x1c, 0x29, 0x68, 0x00};
	type32 i;

	native_shift = 0;
	for (i = NATIVE_BASE; i + 8 <= mem_size - NATIVE_SPARE; i += 2)
	{
		if (memcmp(code + i, fetch, sizeof(fetch)) == 0)
		{
			if (code[i + 7] == 0x40)
				native_shift = 8;
			return;
		}
	}
}

/* The game makes its own random numbers, from the seed in the block. The
   games in the subset of 68000 code ask the interpreter for them instead,
   with the opcodes A0F6 and A0F7, and so does this game once its two
   routines are replaced by an opcode each: the same game with the same
   seed and commands then goes the same way whichever release it is played
   from, which is what makes one script of commands test them all.

   There are three routines. In the other releases they are

     first:   rts                    stirs the seed: nothing to do
     second:  A0F7 / asl.w #8,d0 / A0F7 / rts     a random word in D0
     third:   A0F6 / rts             D1 = a number from 0 to D1 - 1

   The routines are found by the third one, which is the same in every
   game: it calls the second and scales the number to the range in D1.

     move.w d0,-(sp) / bsr.s second / mulu d0,d1 / swap d1 /
     andi.w #$ff,d1 / move.w (sp)+,d0 / rts

   The first is the code before the second that takes the address of the
   same variables. */
#define NATIVE_RANDOM_WORD	0xA0FE
#define NATIVE_RANDOM_RANGE	0xA0FF

static type8 native_random_patched;

static void native_patch_random(void)
{
	static const type8 range[] = {0xc2, 0xc0, 0x48, 0x41, 0x02, 0x41,
		0x00, 0xff, 0x30, 0x1f, 0x4e, 0x75};
	type32 i, j, word, variables;

	native_random_patched = 0;
	for (i = NATIVE_BASE; i + 16 <= mem_size - NATIVE_SPARE; i += 2)
	{
		if (read_w(code + i) != 0x3f00 || code[i + 2] != 0x61 ||
			!(code[i + 3] & 0x80) || (code[i + 3] & 1) ||
			memcmp(code + i + 4, range, sizeof(range)))
			continue;
		word = i + 4 - (0x100 - code[i + 3]);
		/* The first routine begins by saving registers. */
		if (word < NATIVE_BASE || read_w(code + word) != 0x48e7)
			continue;
		if (read_w(code + word + 4) != 0x4dfa) /* lea variables(pc),a6 */
			continue;
		variables = word + 6 + read_w(code + word + 6);
		for (j = word - 2; j >= NATIVE_BASE && j + 0x80 > word; j -= 2)
			if (read_w(code + j) == 0x4dfa &&
				j + 2 + read_w(code + j + 2) == variables)
				break;
		if (j < NATIVE_BASE || j + 0x80 <= word)
			continue;
		write_w(code + j, 0x4E75);
		write_w(code + word, NATIVE_RANDOM_WORD);
		write_w(code + word + 2, 0x4E75);
		write_w(code + i, NATIVE_RANDOM_RANGE);
		write_w(code + i + 2, 0x4E75);
		native_random_patched = 1;
		return;
	}
}

/* The Atari ST release asks for a word from the manual a few moves into
   the game; the Amiga release is the same code with the question taken
   out. This takes it out the same way, as the loaders do for the other
   releases that ask. The routine is

     tst.b asked(a4) / bne.s done / movem.l d0-d7/a0-a6,-(sp) /
     bsr check / tst.b d1 / bne.s right / lea place(a4),a0 /
     bsr.s print / bsr ask / right: st asked(a4) / ...

   and the Amiga one has nops from the first bsr up to the st. */
static void native_patch_password(void)
{
	static const type8 ask[] = {0x4a, 0x01, 0x66, 0x0a, 0x41, 0xec};
	type32 i, j;

	for (i = NATIVE_BASE; i + 24 <= mem_size - NATIVE_SPARE; i += 2)
	{
		if (read_l(code + i) != 0x48e7fffe || read_w(code + i + 4) != 0x6100 ||
			memcmp(code + i + 8, ask, sizeof(ask)) ||
			read_w(code + i + 16) != 0x610e || read_w(code + i + 18) != 0x6100 ||
			read_w(code + i + 22) != 0x50ec)
			continue;
		for (j = i + 4; j < i + 22; j += 2)
			write_w(code + j, 0x4E71);
		return;
	}
	/* Wonderland asks once, when the score first passes 100:
	   `cmpi.w #100,score` / `bhi.b` over an `rts` / `tst.b asked` /
	   `bne.b` back to the rts / `st asked`. The cracked copies take out
	   the first branch, but restoring a game comes in after it, at the
	   `tst.b`, and asks if this game hasn't yet. So the `bne.b` becomes a
	   `bra.b`: neither way asks. */
	for (i = NATIVE_BASE; i + 20 <= mem_size - NATIVE_SPARE; i += 2)
	{
		if (read_l(code + i) == 0x0c6c0064 && read_l(code + i + 6) == 0x62024e75 &&
			read_w(code + i + 10) == 0x4a2c && read_w(code + i + 14) == 0x66f8 &&
			read_w(code + i + 16) == 0x50ec)
		{
			write_w(code + i + 14, 0x60f8);
			return;
		}
	}
}

/* The table of object records is found from the routine that looks one
   up: `cmp.w #count,d0` ... `mulu.w #14,d0` / `lea table(a4),a0` /
   `adda.l d0,a0`, where a4 is 0x7000 past the start of the code. Guild in
   the Collection has no comparison, only the `andi.l #$3fff,d0` that goes
   before the multiplication, so there any number that fits counts. */
static void native_find_properties(void)
{
	type32 i, j;

	native_properties = 0;
	for (i = NATIVE_BASE + 32; i + 8 <= mem_size - NATIVE_SPARE; i += 2)
	{
		if (read_l(code + i) != 0xc0fc000e || read_w(code + i + 4) != 0x41ec ||
			read_w(code + i + 8) != 0xd1c0)
			continue;
		for (j = i - 4; j >= i - 32; j -= 2)
		{
			if (read_w(code + j) == 0xb07c)
			{
				fp_size = read_w(code + j + 2);
				native_properties = NATIVE_BASE + 0x7000 +
					(type32)(type16s)read_w(code + i + 6);
				return;
			}
		}
		if (read_l(code + i - 6) == 0x02800000 && read_w(code + i - 2) == 0x3fff)
		{
			fp_size = 0x3fff;
			native_properties = NATIVE_BASE + 0x7000 +
				(type32)(type16s)read_w(code + i + 6);
			return;
		}
	}
}

/* The dictionary, for the names of the rooms on the map (ms_item_name()),
   is found by its look: the longest run of the program's bytes that could
   all be in it, letters with or without bit 7 set (which ends a word),
   0x81 (no word) and 0x82 (end of a section), at least 1024 bytes long
   with at least 6 sections. In Wonderland (Amiga and ST) and the Amiga
   games of the Collection there is one such run, which starts with the
   first section, "THE A SOME AN FEW MOST THIS". */
static void native_find_dictionary(void)
{
	type32 i = NATIVE_BASE, end = mem_size - NATIVE_SPARE, best = 0,
		best_length = 0;

	native_dictionary = 0;
	while (i < end)
	{
		type32 start = i, sections = 0;

		while (i < end && (((code[i] & 0x7f) >= 0x20 && (code[i] & 0x7f) < 0x7f) ||
			code[i] == 0x81 || code[i] == 0x82))
		{
			if (code[i++] == 0x82)
				sections++;
		}
		if (i - start >= 1024 && sections >= 6 && i - start > best_length)
		{
			best = start;
			best_length = i - start;
		}
		if (i == start)
			i++;
	}
	native_dictionary = best;
}

/* Writes the block and the functions into memory. Done once, before the
   copy of memory for restarting is taken. */
static void native_setup(void)
{
	type32 i;

	native_properties = 0;
	native_find_dictionary();
	if (native_amiga_setup())
		return;
	native_find_shift();
	for (i = 0; i < NATIVE_CALLS - native_shift / 4; i++)
	{
		write_l(code + NATIVE_BLOCK + 4 * i, NATIVE_STUBS + 4 * i);
		write_w(code + NATIVE_STUBS + 4 * i, (type16)(0xA000 + i));
		write_w(code + NATIVE_STUBS + 4 * i + 2, 0x4E75);
	}
	native_patch_random();
	native_patch_password();
	native_find_properties();
}

/* Reads a line for the game, or a request that takes a line's place: then
   kind isn't 0. The length counts the end of a line. Returns 0 if the game
   must stop where it is, with the call still to be made: either the
   interface wants to leave, or an undo has taken the game back to an
   earlier call of this. Without command the line is no command, a file's
   name for one: no turn starts there for an undo to come back to. */
static int native_get_line(type8 line[256], type32 *line_length, type32 *line_kind,
	int command)
{
	type32 length = 0, kind = 0;
	type8 c;

	if (command)
	{
		/* First the questions about the item lists and the picture */
		type16 size;

		if ((kind = game_request(line, &size)) != 0)
		{
			*line_length = size;
			*line_kind = kind;
			return 1;
		}
	}
	ms_flush();
	rand_emu();
	/* The state to come back to is that of the game about to ask for
	   the line before this one. */
	if (command)
		save_undo();
	for (;;)
	{
		c = ms_getchar(1);
		if (request_code)
			break;
		if (c == 1)
			return 0;
		if (c == 0)
		{
			if (command && ms_undo())
			{
				output_text(undo_ok);
				output_text("\n>");
				return 0;
			}
			output_text(undo_fail);
			output_text("\n>");
			length = 0;
			continue;
		}
		if (c == '\n')
			break;
		if (length < 255)
			line[length++] = c;
	}
	if (request_code)
	{
		kind = request_code;
		length = request_length;
		memcpy(line, request_data, length);
		request_code = 0;
	}
	else
		length++; /* the end of the line */
	*line_length = length;
	*line_kind = kind;
	return 1;
}

static int native_read_line(void)
{
	type8 line[256];
	type32 buffer = native_long(0x34), length, kind;

	if (!native_get_line(line, &length, &kind, 1))
		return 0;
	/* The data with its last byte cleared; the pointer is moved past it. */
	if (buffer >= mem_size || length > mem_size - buffer)
	{
		ms_fatal("Line buffer outside memory");
		return 1;
	}
	if (length)
	{
		memcpy(code + buffer, line, length);
		code[buffer + length - 1] = 0;
	}
	write_l(native_block() + 0x34, buffer + length);
	write_l(native_block() + 0x38, kind);
	return 1;
}

/* One of the thirteen functions. Returns 0 if the call is to be made
   again when the game next runs. */
static int native_call(int number)
{
	type8 *block = native_block();
	type32 address = native_long(0x3c), length = native_long(0x40);
	type32 offset, d2 = read_reg(2, 2), d3 = read_reg(3, 2);
	type8 c, result;

	switch (number)
	{
	case 0:	/* Print a character */
	case 1:	/* Print a message */
		/* Output to 2 is collected for a window's title and 0xff is
		   thrown away; anything else is the text window. */
		write_reg(2, 0, block[0x54]);
		write_reg(3, 0, block[0x55] == 2 || block[0x55] == 0xff);
		if (number == 0 || native_long(0x4c) >= 0x800)
		{
			c = number ? block[0x4f] : block[0x53];
			/* 0x7f: the next letter is a capital */
			char_out((type8)((c & 0x7f) == 0x7f ? 0xff : c));
		}
		else
		{
			write_reg(0, 1, native_long(0x4c));
			cflag = block[0x50] ? 0xff : 0;
			write_string();
			block[0x50] = cflag;
		}
		write_reg(2, 2, d2);
		write_reg(3, 2, d3);
		break;

	case 2:	/* Load a saved game */
	case 3:	/* Save the game */
		length &= 0xffff;
		if (address >= mem_size || length > mem_size - address)
			result = 1;
		else if (number == 2)
		{
			result = ms_load_file(0, code + address, (type16)length);
			item_stale = 3;
		}
		else
			result = ms_save_file(0, code + address, (type16)length);
		block[0x51] = result ? 0xff : 0;
		break;

	case 4:	/* Read part of the code again as it was at the start */
		offset = native_long(0x44);
		if (address < mem_size && length <= mem_size - address &&
			offset < mem_size - NATIVE_BASE &&
			length <= mem_size - NATIVE_BASE - offset)
			memcpy(code + address, restart + NATIVE_BASE + offset, length);
		break;

	case 5:	/* Quit */
		ms_flush();
		ms_stop();
		break;

	case 6:	/* Give the interpreter time: only asked for with 0x52 set */
		break;

	case 7:	/* Read a line */
		return native_read_line();

	case 8:	/* A side window is out of date */
		if (native_long(0x38) == 2 || native_long(0x38) == 3)
		{
			item_stale |= (type8)(native_long(0x38) == 2 ? 1 : 2);
			ms_itemschanged((type8)(native_long(0x38) == 2 ?
				MS_WINDOW_INVENTORY : MS_WINDOW_ROOM));
		}
		break;

	case 9:	/* Command packet */
		command_packet(native_long(0x34));
		break;

	case 10: /* Switch something of the interpreter's on or off, and say
	            how it is now: there is no such thing here */
		block[0x56] = 0;
		break;

	case 11: /* Two questions about the interpreter */
	case 12:
		block[0x57] = 0;
		break;
	}
	return 1;
}

/*
 * The Amiga and Atari ST releases from before Magnetic Windows
 * (loader_amiga.c) are one program, the game and the machine's side of it
 * together, and have no block of functions. The loader has put opcodes
 * 0xA100 and up where the game calls for the machine, each followed by a
 * return, and a block at the program's start that says where the game
 * begins, where three of its variables are and whether the column counter
 * is a byte (the ST) or a word:
 *
 *   A100  print the character in d1. The game has done its own
 *         capitals and spacing by then, as char_out() does for the
 *         others. While the status flag is set the character belongs to
 *         the status line: the room, spaces up to a column the game
 *         compares with the column counter, the score and a new line
 *         (the Amiga) or spaces up to the screen's width (the ST).
 *         The counter is kept, and the spaces become the tab that the
 *         interface puts the score to the right with
 *   A101  read a line into the line buffer, end it with a zero and leave
 *         a1 past that
 *   A102  wait for a key and give it in d1: a line is read and its first
 *         character is the key
 *   A103  load d1 bytes at a1 from the file named at a0; d7 is 0 if that
 *         worked. A104 saves them. With a0 zero there is no name and the
 *         interface asks for one (the Mac)
 *   A105  show picture d0
 *   A106  the game is over
 *   A107  in place of the first word of the BSR to the game's line input
 *         where it reads a command: the call is made, and the line that
 *         A101 reads next is one that an undo can come back to
 */
#define NATIVE_AMIGA_MAGIC 0x4D53414F /* MSAO */

static type32 amiga_status_flag, amiga_column, amiga_line_buffer;
static type8 amiga_column_byte, amiga_status_open;
static type8 amiga_spaces, amiga_key, amiga_command;

/* Reads the block. Returns 0 if this isn't such a game. */
static int native_amiga_setup(void)
{
	type8 *block = code + NATIVE_BASE;
	type32 size = mem_size - NATIVE_BASE - NATIVE_SPARE;

	native_amiga = 0;
	if (size < 0x400 || read_l(block) != NATIVE_AMIGA_MAGIC)
		return 0;
	amiga_status_flag = read_l(block + 12);
	amiga_column = read_l(block + 16);
	amiga_line_buffer = read_l(block + 20);
	amiga_column_byte = read_l(block + 24) == 1;
	if (read_l(block + 4) >= size || read_l(block + 8) >= size ||
		amiga_status_flag >= size || amiga_column >= size - 1 ||
		amiga_line_buffer >= size - 0x100)
		return 0;
	amiga_status_flag += NATIVE_BASE;
	amiga_column += NATIVE_BASE;
	amiga_line_buffer += NATIVE_BASE;
	native_amiga = 1;
	/* Its random numbers come from here: see native_hook(). */
	native_random_patched = 1;
	return 1;
}

/* The Atari ST's status line has no new line at its end: it is over when
   something else is printed or read. */
static void amiga_end_status(void)
{
	if (amiga_status_open)
		ms_statuschar('\n');
	amiga_status_open = 0;
}

/* Returns 0 if the call is to be made again when the game next runs. */
static int native_amiga_call(struct m68k *cpu, int number)
{
	type8 line[256];
	type32 length, kind, name, address;
	type8 c, failed;

	switch (number)
	{
	case 0:
		c = (type8)(cpu->d[1] & 0x7f);
		if (code[amiga_status_flag])
		{
			if (c >= ' ' && amiga_column_byte)
				code[amiga_column]++;
			else if (c >= ' ')
				write_w(code + amiga_column, (type16)(read_w(code + amiga_column) + 1));
			if (c == ' ')
			{
				if (amiga_spaces < 2)
					amiga_spaces++;
				break;
			}
			if (amiga_spaces && c != '\n')
				ms_statuschar((type8)(amiga_spaces > 1 ? '\t' : ' '));
			amiga_spaces = 0;
			if (c >= ' ' || c == '\n')
			{
				ms_statuschar(c);
				amiga_status_open = c != '\n';
			}
			break;
		}
		amiga_end_status();
		if (c >= ' ' || c == '\n' || c == 8)
			ms_putchar(c);
		break;

	case 1:
		amiga_end_status();
		if (!native_get_line(line, &length, &kind, amiga_command))
			return 0;
		amiga_command = 0;
		if (kind)
			length = 1; /* a request for the Magnetic Windows games */
		memcpy(code + amiga_line_buffer, line, length);
		code[amiga_line_buffer + length - 1] = 0;
		cpu->a[1] = amiga_line_buffer + length;
		break;

	case 2:
		amiga_end_status();
		ms_flush();
		for (;;)
		{
			c = ms_getchar(1);
			if (c == 1)
				return 0;
			if (c == '\n')
				break;
			if (c && !amiga_key)
				amiga_key = c;
		}
		cpu->d[1] = (cpu->d[1] & 0xffffff00) | (amiga_key ? amiga_key : '\n');
		amiga_key = 0;
		break;

	case 3:
	case 4:
		name = cpu->a[0];
		address = cpu->a[1];
		length = cpu->d[1] & 0xffff;
		failed = 1;
		if (name < mem_size && memchr(code + name, 0, mem_size - name) &&
			address < mem_size && length <= mem_size - address)
		{
			type8s *file = name && code[name] ? (type8s *)(code + name) : 0;

			if (number == 3)
			{
				failed = ms_load_file(file, code + address, (type16)length);
				item_stale = 3;
			}
			else
				failed = ms_save_file(file, code + address, (type16)length);
		}
		cpu->d[7] = failed ? 0xffffffff : 0;
		break;

	case 5:
		ms_showpic(cpu->d[0] & 0xffff, 1);
		break;

	case 6:
		ms_flush();
		ms_stop();
		break;

	case 7:
		amiga_command = 1;
		cpu->a[7] -= 4;
		m68k_poke32(cpu, cpu->a[7], cpu->pc + 4);
		cpu->pc += (type32)(type16s)m68k_peek16(cpu, cpu->pc + 2);
		break;

	default:
		return -1;
	}
	return 1;
}

static int native_hook(struct m68k *cpu, int vector)
{
	type32 number = (cpu->pc - NATIVE_STUBS) / 4;

	if (native_amiga && vector == M68K_LINE_A && (cpu->opcode & 0xff00) == 0xA100)
	{
		int done = native_amiga_call(cpu, cpu->opcode & 0xff);

		if (done >= 0)
		{
			if (done)
				cpu->pc += 2;
			/* As below, but not for every character. */
			if (cpu->opcode != 0xA100 && cpu->opcode != 0xA107)
				m68k_stop(cpu);
			return 1;
		}
	}
	if (!native_amiga && vector == M68K_LINE_A && cpu->pc >= NATIVE_STUBS &&
		number < NATIVE_CALLS && !(cpu->pc & 3))
	{
		if (native_call((int)number))
			cpu->pc += 2;
		/* Leave m68k_run(): the game may have ended, been replaced by
		   another or been taken back by an undo. */
		m68k_stop(cpu);
		return 1;
	}
	if (vector == M68K_LINE_A && native_random_patched &&
		cpu->pc >= NATIVE_BASE)
	{
		/* As A0F7 and A0F6 in ms_rungame() */
		if (cpu->opcode == NATIVE_RANDOM_WORD)
		{
			type32 high = rand_emu(), low;

			high = (high + (high >> 8)) & 0xff;
			low = rand_emu();
			low = (low + (low >> 8)) & 0xff;
			cpu->d[0] = (cpu->d[0] & 0xffff0000) | high << 8 | low;
			cpu->pc += 2;
			return 1;
		}
		if (cpu->opcode == NATIVE_RANDOM_RANGE)
		{
			type32 range = cpu->d[1] & 0xff;

			cpu->d[1] = (cpu->d[1] & 0xffff0000) |
				rand_emu() % (range ? range : 1);
			cpu->pc += 2;
			return 1;
		}
	}
	ms_fatal("The game's code went wrong");
	ms_stop();
	m68k_stop(cpu);
	return 1;
}

/* Starts the game from its beginning. */
static void native_reset(void)
{
	m68k_init(&native_cpu, code, mem_size);
	native_cpu.hook = native_hook;
	/* Corruption asks for the exits of room 0 when the player leaves the
	   ambulance, and reads them from far outside its memory. */
	native_cpu.empty_reads = 1;
	/* The game is entered at its first byte with a return address, which
	   it throws away, and the address of the block on the stack. */
	native_cpu.a[7] = NATIVE_STACK - 8;
	write_l(code + NATIVE_STACK - 8, NATIVE_STUBS + 4 * 5);
	write_l(code + NATIVE_STACK - 4, NATIVE_BLOCK);
	native_cpu.pc = NATIVE_BASE;
	native_started = 0;
	if (native_amiga)
	{
		native_cpu.a[7] = NATIVE_STACK;
		native_cpu.pc = NATIVE_BASE + read_l(code + NATIVE_BASE + 4);
		native_cpu.a[4] = native_cpu.a[6] = NATIVE_BASE + read_l(code + NATIVE_BASE + 8);
		amiga_spaces = amiga_key = amiga_command = amiga_status_open = 0;
	}
}

static type8 native_run(void)
{
	if (!native_started)
	{
		/* Not sooner: the interface may set the seed after ms_init().
		   A game that gets its random numbers from here makes no use
		   of it. */
		if (!native_random_patched)
			write_l(native_block() + 0x48, rand_emu());
		native_started = 1;
	}
	native_cpu.state = M68K_RUNNING;
	if (m68k_run(&native_cpu, 2000) == M68K_HALTED && running)
	{
		ms_fatal("The game's code went wrong");
		ms_stop();
	}
	i_count++;
	return running;
}

type8 ms_rungame(void)
{
	type8 l1c;
	type16 ptr;
	type32 tmp32;
#ifdef LOGEMU
	static int stat = 0;
#endif

	if (!running)
		return running;
	if (version == 5)
		return native_run();
	if (pc == undo_pc)
		save_undo();

#ifdef LOGEMU
	if (pc == 0x0000)
		stat = 0;
	if (stat)
	{
		log_status();
		fflush(dbg_log);
	}

	fprintf(dbg_log, "%.8X: ", pc);
#endif
	i_count++;
	read_word();
	switch (byte1 >> 1)
	{

/* 00-0F */
	case 0x00:
		if (byte1 == 0x00)
		{
			if (byte2 == 0x3c || byte2 == 0x7c)
			{
				/* OR immediate to CCR (30D9) */
				read_word();
#ifdef LOGEMU
				out("or_ccr #%.2x", byte2);
#endif
				if (byte2 & 0x01)
					cflag = 0xff;
				if (byte2 & 0x02)
					vflag = 0xff;
				if (byte2 & 0x04)
					zflag = 0xff;
				if (byte2 & 0x08)
					nflag = 0xff;
			}
			else
			{
				/* OR [27df] */
#ifdef LOGEMU
				out("or");
#endif
				get_arg();
				do_or();
			}
		}
		else
			check_btst();
		break;

	case 0x01:
		if (byte1 == 0x02)
		{
			if (byte2 == 0x3c || byte2 == 0x7c)
			{
				/* AND immediate to CCR */
				read_word();
#ifdef LOGEMU
				out("and_ccr #%.2x", byte2);
#endif
				if (!(byte2 & 0x01))
					cflag = 0;
				if (!(byte2 & 0x02))
					vflag = 0;
				if (!(byte2 & 0x04))
					zflag = 0;
				if (!(byte2 & 0x08))
					nflag = 0;
			}
			else
			{
				/* AND */
#ifdef LOGEMU
				out("and");
#endif
				get_arg();
				do_and();
			}
		}
		else
			check_btst();
		break;

	case 0x02:
		if (byte1 == 0x04)
		{
			/* SUB */
#ifdef LOGEMU
			out("sub");
#endif
			get_arg();
			do_sub(0);
		}
		else
			check_btst();
		break;

	case 0x03:
		if (byte1 == 0x06)
		{
			/* ADD */
#ifdef LOGEMU
			out("addi");
#endif
			get_arg();
			do_add(0);
		}
		else
			check_btst();
		break;

	case 0x04:
		if (byte1 == 0x08)
		{
			/* bit operations (immediate) */
			set_info((type8)(byte2 & 0x3f));
			l1c = (effective(pc))[1];
			pc += 2;
			set_arg1();
			do_bop(byte2, l1c);
		}
		else
			check_btst();
		break;

	case 0x05:
		if (byte1 == 0x0a)
		{
			if (byte2 == 0x3c || byte2 == 0x7c)
			{
				/* EOR immediate to CCR */
				read_word();
#ifdef LOGEMU
				out("eor_ccr #%.2X", byte2);
#endif
				if (byte2 & 0x01)
					cflag ^= 0xff;
				if (byte2 & 0x02)
					vflag ^= 0xff;
				if (byte2 & 0x04)
					zflag ^= 0xff;
				if (byte2 & 0x08)
					nflag ^= 0xff;
			}
			else
			{
				/* EOR */
#ifdef LOGEMU
				out("eor");
#endif
				get_arg();
				do_eor();
			}
		}
		else
			check_btst();
		break;

	case 0x06:
		if (byte1 == 0x0c)
		{
			/* CMP */
#ifdef LOGEMU
			out("cmp");
#endif
			get_arg();
			do_cmp();
		}
		else
			check_btst();
		break;

	case 0x07:
		check_btst();
		break;

/* 10-1F [3327] MOVE.B */
	case 0x08: case 0x09: case 0x0a: case 0x0b:
	case 0x0c: case 0x0d: case 0x0e: case 0x0f:

#ifdef LOGEMU
		out("move.b");
#endif
		set_info((type8)(byte2 & 0x3f));
		set_arg1();
		swap_args();
		l1c = (byte1 >> 1 & 0x07) | (byte2 >> 3 & 0x18) | (byte1 << 5 & 0x20);
		set_info(l1c);
		set_arg1();
		do_move();
		break;

/* 20-2F [32d1] MOVE.L */
	case 0x10: case 0x11: case 0x12: case 0x13:
	case 0x14: case 0x15: case 0x16: case 0x17:

#ifdef LOGEMU
		out("move.l");
#endif
		set_info((type8)((byte2 & 0x3f) | 0x80));
		set_arg1();
		swap_args();
		l1c = (byte1 >> 1 & 0x07) | (byte2 >> 3 & 0x18) | (byte1 << 5 & 0x20);
		set_info((type8)(l1c | 0x80));
		set_arg1();
		do_move();
		break;

/* 30-3F [3327] MOVE.W */
	case 0x18: case 0x19: case 0x1a: case 0x1b:
	case 0x1c: case 0x1d: case 0x1e: case 0x1f:

#ifdef LOGEMU
		out("move.w");
#endif
		set_info((type8)((byte2 & 0x3f) | 0x40));
		set_arg1();
		swap_args();
		l1c = (byte1 >> 1 & 0x07) | (byte2 >> 3 & 0x18) | (byte1 << 5 & 0x20);
		set_info((type8)(l1c | 0x40));
		set_arg1();
		do_move();
		break;

/* 40-4F various commands */

	case 0x20:
		if (byte1 == 0x40)
		{
			/* [31d5] */
			ms_fatal("unimplemented instructions NEGX and MOVE SR,xx");
		}
		else
			check_lea();
		break;

	case 0x21:
		if (byte1 == 0x42)
		{
			/* [3188] */
			if ((byte2 & 0xc0) == 0xc0)
			{
				ms_fatal("unimplemented instruction MOVE CCR,xx");
			}
			else
			{
				/* CLR */
#ifdef LOGEMU
				out("clr");
#endif
				set_info(byte2);
				set_arg1();
				if (opsize == 0)
					arg1[0] = 0;
				if (opsize == 1)
					write_w(arg1, 0);
				if (opsize == 2)
					write_l(arg1, 0);
				nflag = cflag = 0;
				zflag = 0xff;
			}
		}
		else
			check_lea();
		break;

	case 0x22:
		if (byte1 == 0x44)
		{
			/* [31a0] */
			if ((byte2 & 0xc0) == 0xc0)
			{
				/* MOVE to CCR */
#ifdef LOGEMU
				out("move_ccr");
#endif
				zflag = nflag = cflag = vflag = 0;
				set_info((type8)(byte2 & 0x7f));
				set_arg1();
				byte2 = arg1[1];
				if (byte2 & 0x01)
					cflag = 0xff;
				if (byte2 & 0x02)
					vflag = 0xff;
				if (byte2 & 0x04)
					zflag = 0xff;
				if (byte2 & 0x08)
					nflag = 0xff;
			}
			else
			{
#ifdef LOGEMU
				out("neg");
#endif
				set_info(byte2);	/* NEG */
				set_arg1();
				cflag = 0xff;
				if (opsize == 0)
				{
					arg1[0] = (-arg1[0]);
					cflag = arg1[0] ? 0xff : 0;
				}
				if (opsize == 1)
				{
					write_w(arg1, (type16)(-1 * read_w(arg1)));
					cflag = read_w(arg1) ? 0xff : 0;
				}
				if (opsize == 2)
				{
					write_l(arg1, -1 * read_l(arg1));
					cflag = read_l(arg1) ? 0xff : 0;
				}
				vflag = 0;
				set_flags();
			}
		}
		else
			check_lea();
		break;

	case 0x23:
		if (byte1 == 0x46)
		{
			if ((byte2 & 0xc0) == 0xc0)
			{
				ms_fatal("unimplemented instruction MOVE xx,SR");
			}
			else
			{
#ifdef LOGEMU
				out("not");
#endif
				set_info(byte2);	/* NOT */
				set_arg1();
				tmparg[0] = tmparg[1] = tmparg[2] = tmparg[3] = 0xff;
				arg2 = tmparg;
				do_eor();
			}
		}
		else
			check_lea();
		break;

	case 0x24:
		if (byte1 == 0x48)
		{
			if ((byte2 & 0xf8) == 0x40)
			{
#ifdef LOGEMU
				out("swap");
#endif
				opsize = 2;	/* SWAP */
				admode = 0;
				regnr = byte2 & 0x07;
				set_arg1();
				tmp32 = read_w(arg1);
				write_w(arg1, read_w(arg1 + 2));
				write_w(arg1 + 2, (type16)tmp32);
				set_flags();
			}
			else if ((byte2 & 0xf8) == 0x80)
			{
#ifdef LOGEMU
				out("ext.w");
#endif
				opsize = 1;	/* EXT.W */
				admode = 0;
				regnr = byte2 & 0x07;
				set_arg1();
				if (arg1[1] > 0x7f)
					arg1[0] = 0xff;
				else
					arg1[0] = 0;
				set_flags();
			}
			else if ((byte2 & 0xf8) == 0xc0)
			{
#ifdef LOGEMU
				out("ext.l");
#endif
				opsize = 2;	/* EXT.L */
				admode = 0;
				regnr = byte2 & 0x07;
				set_arg1();
				if (read_w(arg1 + 2) > 0x7fff)
					write_w(arg1, 0xffff);
				else
					write_w(arg1, 0);
				set_flags();
			}
			else if ((byte2 & 0xc0) == 0x40)
			{
#ifdef LOGEMU
				out("pea");
#endif
				set_info((type8)((byte2 & 0x3f) | 0x80));	/* PEA */
				set_arg1();
				if (is_reversible)
					push(arg1i);
				else
					ms_fatal("illegal addressing mode for PEA");
			}
			else
			{
				check_movem();	/* MOVEM */
			}
		}
		else
			check_lea();
		break;

	case 0x25:
		if (byte1 == 0x4a)
		{
			/* [3219] TST */
			if ((byte2 & 0xc0) == 0xc0)
			{
				ms_fatal("unimplemented instruction TAS");
			}
			else
			{
#ifdef LOGEMU
				out("tst");
#endif
				set_info(byte2);
				set_arg1();
				cflag = vflag = 0;
				set_flags();
			}
		}
		else
			check_lea();
		break;

	case 0x26:
		if (byte1 == 0x4c)
			check_movem2();		/* [3350] MOVEM.L (Ax)+,A/Dx */
		else
			check_lea();	/* LEA */
		break;

	case 0x27:
		if (byte1 == 0x4e)
		{
			/* [3290] */
			if (byte2 == 0x75)
			{
				/* RTS */
#ifdef LOGEMU
				out("rts\n");
#endif
				pc = pop();
			}
			else if (byte2 == 0x71)
			{
				/* NOP */
#ifdef LOGEMU
				out("nop");
#endif
			}
			else if ((byte2 & 0xc0) == 0xc0)
			{
				/* indir JMP */
#ifdef LOGEMU
				out("jmp");
#endif
				set_info((type8)(byte2 | 0xc0));
				set_arg1();
				if (is_reversible)
					pc = arg1i;
				else
					ms_fatal("illegal addressing mode for JMP");
			}
			else if ((byte2 & 0xc0) == 0x80)
			{
#ifdef LOGEMU
				out("jsr");
#endif
				set_info((type8)(byte2 | 0xc0));		/* indir JSR */
				set_arg1();
				push(pc);
				if (is_reversible)
					pc = arg1i;
				else
					ms_fatal("illegal addressing mode for JSR");
			}
			else
			{
				ms_fatal("unimplemented instructions 0x4EXX");
			}
		}
		else
			check_lea();	/* LEA */
		break;

/* 50-5F [2ed5] ADDQ/SUBQ/Scc/DBcc */
	case 0x28: case 0x29: case 0x2a: case 0x2b:
	case 0x2c: case 0x2d: case 0x2e: case 0x2f:

		if ((byte2 & 0xc0) == 0xc0)
		{
			set_info((type8)(byte2 & 0x3f));
			set_arg1();
			if (admode == 1)
			{
				/* DBcc */
#ifdef LOGEMU
				out("dbcc");
#endif
				if (condition(byte1) == 0)
				{
					arg1 = (arg1 - (type8 *) areg) + (type8 *) dreg - 1;
					write_w(arg1, (type16)(read_w(arg1) - 1));
					if (read_w(arg1) != 0xffff)
						branch(0);
					else
						pc += 2;
				}
				else
					pc += 2;
			}
			else
			{
				/* Scc */
#ifdef LOGEMU
				out("scc");
#endif
				arg1[0] = condition(byte1) ? 0xff : 0;
			}
		}
		else
		{
			set_info(byte2);
			set_arg1();
			quick_flag = (admode == 1) ? 0xff : 0;
			l1c = byte1 >> 1 & 0x07;
			tmparg[0] = tmparg[1] = tmparg[2] = 0;
			tmparg[3] = l1c ? l1c : 8;
			arg2 = reg_align(tmparg, opsize);
			{
#ifdef LOGEMU
				type32s outnum = 0;
				switch (opsize)
				{
				case 0:
					outnum = (type8s) arg2[0];
					break;
				case 1:
					outnum = (type16s) read_w(arg2);
					break;
				case 2:
					outnum = (type32s) read_l(arg2);
					break;
				}
#endif
				if ((byte1 & 0x01) == 1)
				{
#ifdef LOGEMU
					out("subq #%.8X", outnum);
#endif
					do_sub(0);	/* SUBQ */
				}
				else
				{
#ifdef LOGEMU
					out("addq #%.8X", outnum);
#endif
					do_add(0);	/* ADDQ */
				}
			}
		}
		break;

/* 60-6F [26ba] Bcc */

	case 0x30:
		if (byte1 == 0x61)
		{
			/* BRA, BSR */
#ifdef LOGEMU
			out("bsr");
#endif
			if (byte2 == 0)
				push(pc + 2);
			else
				push(pc);
		}
#ifdef LOGEMU
		else
			out("bra");
#endif
		if ((byte1 == 0x60) && (byte2 == 0xfe))
		{
			ms_flush();	/* flush stdout */
			ms_stop();	/* infinite loop - just exit */
		}
		branch(byte2);
		break;

	case 0x31: case 0x32: case 0x33: case 0x34:
	case 0x35: case 0x36: case 0x37:

		if (condition(byte1) == 0)
		{
#ifdef LOGEMU
			out("beq.s");
#endif
			if (byte2 == 0)
				pc += 2;
		}
		else
		{
#ifdef LOGEMU
			out("bra");
#endif
			branch(byte2);
		}
		break;

/* 70-7F [260a] MOVEQ */
	case 0x38: case 0x39: case 0x3a: case 0x3b:
	case 0x3c: case 0x3d: case 0x3e: case 0x3f:

#ifdef LOGEMU
		out("moveq");
#endif
		arg1 = (type8 *) & dreg[byte1 >> 1 & 0x07];
		if (byte2 > 127)
			nflag = arg1[0] = arg1[1] = arg1[2] = 0xff;
		else
			nflag = arg1[0] = arg1[1] = arg1[2] = 0;
		arg1[3] = byte2;
		zflag = byte2 ? 0 : 0xff;
		break;

/* 80-8F [2f36] */
	case 0x40: case 0x41: case 0x42: case 0x43:
	case 0x44: case 0x45: case 0x46: case 0x47:

		if ((byte2 & 0xc0) == 0xc0)
		{
			ms_fatal("unimplemented instructions DIVS and DIVU");
		}
		else if (((byte2 & 0xf0) == 0) && ((byte1 & 0x01) != 0))
		{
			ms_fatal("unimplemented instruction SBCD");
		}
		else
		{
#ifdef LOGEMU
			out("or?");
#endif
			set_info(byte2);
			set_arg1();
			set_arg2(1, byte1);
			if ((byte1 & 0x01) == 0)
				swap_args();
			do_or();
		}
		break;

/* 90-9F [3005] SUB */
	case 0x48: case 0x49: case 0x4a: case 0x4b:
	case 0x4c: case 0x4d: case 0x4e: case 0x4f:

#ifdef LOGEMU
		out("sub");
#endif
		quick_flag = 0;
		if ((byte2 & 0xc0) == 0xc0)
		{
			if ((byte1 & 0x01) == 1)
				set_info((type8)(byte2 & 0xbf));
			else
				set_info((type8)(byte2 & 0x7f));
			set_arg1();
			set_arg2_nosize(0, byte1);
			swap_args();
			do_sub(1);
		}
		else
		{
			set_info(byte2);
			set_arg1();
			set_arg2(1, byte1);
			if ((byte1 & 0x01) == 0)
				swap_args();
			do_sub(0);
		}
		break;

/* A0-AF various special commands [LINE_A] */

	case 0x50: case 0x56: case 0x57:		/* [2521] */
		do_line_a();
#ifdef LOGEMU
		out("LINE_A A0%.2X", byte2);
#endif
		break;

	case 0x51:
#ifdef LOGEMU
		out("rts\n");
#endif
		pc = pop();	/* RTS */
		break;

	case 0x52:
#ifdef LOGEMU
		out("bsr");
#endif
		if (byte2 == 0)
			push(pc + 2);	/* BSR */
		else
			push(pc);
		branch(byte2);
		break;

	case 0x53:
		if ((byte2 & 0xc0) == 0xc0)
		{
			/* TST [321d] */
			ms_fatal("unimplemented instructions LINE_A #$6C0-#$6FF");
		}
		else
		{
#ifdef LOGEMU
			out("tst");
#endif
			set_info(byte2);
			set_arg1();
			cflag = vflag = 0;
			set_flags();
		}
		break;

	case 0x54:
		check_movem();
		break;

	case 0x55:
		check_movem2();
		break;

/* B0-BF [2fe4] */
	case 0x58: case 0x59: case 0x5a: case 0x5b:
	case 0x5c: case 0x5d: case 0x5e: case 0x5f:

		if ((byte2 & 0xc0) == 0xc0)
		{
#ifdef LOGEMU
			out("cmp");
#endif
			if ((byte1 & 0x01) == 1)
				set_info((type8)(byte2 & 0xbf));
			else
				set_info((type8)(byte2 & 0x7f));
			set_arg1();
			set_arg2(0, byte1);
			swap_args();
			do_cmp();	/* CMP */
		}
		else
		{
			if ((byte1 & 0x01) == 0)
			{
#ifdef LOGEMU
				out("cmp");
#endif
				set_info(byte2);
				set_arg1();
				set_arg2(1, byte1);
				swap_args();
				do_cmp();	/* CMP */
			}
			else
			{
#ifdef LOGEMU
				out("eor");
#endif
				set_info(byte2);
				set_arg1();
				set_arg2(1, byte1);
				do_eor();	/* EOR */
			}
		}
		break;

/* C0-CF [2f52] EXG, AND */
	case 0x60: case 0x61: case 0x62: case 0x63:
	case 0x64: case 0x65: case 0x66: case 0x67:

		if ((byte1 & 0x01) == 0)
		{
			if ((byte2 & 0xc0) == 0xc0)
			{
				ms_fatal("unimplemented instruction MULU");
			}
			else
			{
				/* AND */
#ifdef LOGEMU
				out("and");
#endif
				set_info(byte2);
				set_arg1();
				set_arg2(1, byte1);
				if ((byte1 & 0x01) == 0)
					swap_args();
				do_and();
			}
		}
		else
		{
			if ((byte2 & 0xf8) == 0x40)
			{
#ifdef LOGEMU
				out("exg (dx)");
#endif
				opsize = 2;	/* EXG Dx,Dx */
				set_arg2(1, (type8)(byte2 << 1));
				swap_args();
				set_arg2(1, byte1);
				tmp32 = read_l(arg1);
				write_l(arg1, read_l(arg2));
				write_l(arg2, tmp32);
			}
			else if ((byte2 & 0xf8) == 0x48)
			{
				opsize = 2;	/* EXG Ax,Ax */
#ifdef LOGEMU
				out("exg (ax)");
#endif
				set_arg2(0, (type8)(byte2 << 1));
				swap_args();
				set_arg2(0, byte1);
				tmp32 = read_l(arg1);
				write_l(arg1, read_l(arg2));
				write_l(arg2, tmp32);
			}
			else if ((byte2 & 0xf8) == 0x88)
			{
				opsize = 2;	/* EXG Dx,Ax */
#ifdef LOGEMU
				out("exg (dx,ax)");
#endif
				set_arg2(0, (type8)(byte2 << 1));
				swap_args();
				set_arg2(1, byte1);
				tmp32 = read_l(arg1);
				write_l(arg1, read_l(arg2));
				write_l(arg2, tmp32);
			}
			else
			{
				if ((byte2 & 0xc0) == 0xc0)
				{
					ms_fatal("unimplemented instruction MULS");
				}
				else
				{
					set_info(byte2);
					set_arg1();
					set_arg2(1, byte1);
					if ((byte1 & 0x01) == 0)
						swap_args();
					do_and();
				}
			}
		}
		break;

/* D0-DF [2fc8] ADD */
	case 0x68: case 0x69: case 0x6a: case 0x6b:
	case 0x6c: case 0x6d: case 0x6e: case 0x6f:

#ifdef LOGEMU
		out("add");
#endif
		quick_flag = 0;
		if ((byte2 & 0xc0) == 0xc0)
		{
			if ((byte1 & 0x01) == 1)
				set_info((type8)(byte2 & 0xbf));
			else
				set_info((type8)(byte2 & 0x7f));
			set_arg1();
			set_arg2_nosize(0, byte1);
			swap_args();
			do_add(1);
		}
		else
		{
			set_info(byte2);
			set_arg1();
			set_arg2(1, byte1);
			if ((byte1 & 0x01) == 0)
				swap_args();
			do_add(0);
		}
		break;

/* E0-EF [3479] LSR ASL ROR ROL */
	case 0x70: case 0x71: case 0x72: case 0x73:
	case 0x74: case 0x75: case 0x76: case 0x77:

#ifdef LOGEMU
		out("lsr,asl,ror,rol");
#endif
		if ((byte2 & 0xc0) == 0xc0)
		{
			set_info((type8)(byte2 & 0xbf));		/* OP Dx */
			set_arg1();
			l1c = 1;	/* steps=1 */
			byte2 = (byte1 >> 1) & 0x03;
		}
		else
		{
			set_info((type8)(byte2 & 0xc7));
			set_arg1();
			if ((byte2 & 0x20) == 0)
			{
				/* immediate */
				l1c = (byte1 >> 1) & 0x07;
				if (l1c == 0)
					l1c = 8;
			}
			else
			{
				l1c = (type8)read_reg(byte1 >> 1 & 0x07, 0);
			}
			byte2 = (byte2 >> 3) & 0x03;
		}
		if ((byte1 & 0x01) == 0)
		{
			/* right */
			while (l1c-- > 0)
			{
				if (opsize == 0)
				{
					cflag = arg1[0] & 0x01 ? 0xff : 0;
					arg1[0] >>= 1;
					if (cflag && (byte2 == 3))
						arg1[0] |= 0x80;
				}
				if (opsize == 1)
				{
					cflag = read_w(arg1) & 0x01 ? 0xff : 0;
					write_w(arg1, (type16)(read_w(arg1) >> 1));
					if (cflag && (byte2 == 3))
						write_w(arg1, (type16)(read_w(arg1) | ((type16) 1 << 15)));
				}
				if (opsize == 2)
				{
					cflag = read_l(arg1) & 0x01 ? 0xff : 0;
					write_l(arg1, read_l(arg1) >> 1);
					if (cflag && (byte2 == 3))
						write_l(arg1, read_l(arg1) | ((type32) 1 << 31));
				}
			}
		}
		else
		{
			/* left */
			while (l1c-- > 0)
			{
				if (opsize == 0)
				{
					cflag = arg1[0] & 0x80 ? 0xff : 0;	/* [3527] */
					arg1[0] <<= 1;
					if (cflag && (byte2 == 3))
						arg1[0] |= 0x01;
				}
				if (opsize == 1)
				{
					cflag = read_w(arg1) & ((type16) 1 << 15) ? 0xff : 0;
					write_w(arg1, (type16)(read_w(arg1) << 1));
					if (cflag && (byte2 == 3))
						write_w(arg1, (type16)(read_w(arg1) | 0x01));
				}
				if (opsize == 2)
				{
					cflag = read_l(arg1) & ((type32) 1 << 31) ? 0xff : 0;
					write_l(arg1, read_l(arg1) << 1);
					if (cflag && (byte2 == 3))
						write_l(arg1, read_l(arg1) | 0x01);
				}
			}
		}
		set_flags();
		break;

/* F0-FF [24f3] LINE_F */
	case 0x78: case 0x79: case 0x7a: case 0x7b:
	case 0x7c: case 0x7d: case 0x7e: case 0x7f:

		if (version == 0)
		{
			/* hardcoded jump */
			char_out((type8)read_reg(1, 0));
		}
		else if (version == 1)
		{
			/* single programmable shortcut */
			push(pc);
			pc = fl_sub;
		}
		else
		{
			/* programmable shortcuts from table */
#ifdef LOGEMU
			out("LINK: %.2X,%.2X", byte1, byte2);
#endif
			ptr = (byte1 & 7) << 8 | byte2;
			if (ptr >= fl_size)
			{
				if ((byte1 & 8) == 0)
					push(pc);
				ptr = byte1 << 8 | byte2 | 0x0800;
				ptr = fl_tab + 2 * (ptr ^ 0xffff);
				pc = (type32) ptr + (type16s) read_w(effective(ptr));
			}
			else
			{
				push(pc);
				pc = fl_sub;
			}
		}
		break;

	default:
		ms_fatal("Constants aren't and variables don't");
		break;
	}
#ifdef LOGEMU
	fprintf(dbg_log, "\n");
#endif
	return running;
}
