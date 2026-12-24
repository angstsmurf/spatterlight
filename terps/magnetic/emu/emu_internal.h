/*
 * emu_internal.h -- what the parts of the interpreter share: emu.c (the
 * interpreter of the games' own code), emu_text.c (the game's text),
 * emu_parser.c (the calls of line A: input, the dictionary, command
 * packets), emu_items.c (the item windows and requests to the game),
 * emu_undo.c (undo), emu_native.c (games in 68000 machine code) and
 * emu_native_amiga.c (the machine's side of the early Amiga and ST ones),
 * with emu_load.c, emu_stream.c, emu_media.c and emu_hints.c. Nothing
 * outside these files and test/magtest.c includes it.
 */

#ifndef EMU_INTERNAL_H
#define EMU_INTERNAL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "defs.h"
#include "m68k.h"
#include "ms_bytes.h"

/* Where the code of a game in 68000 machine code (version 5) is put in
   memory, and how much is left free after it. */
#define NATIVE_BASE	 0x10000
#define NATIVE_SPARE	 0x100

/* The rooms a game can have: their numbers are bytes. */
#define ROOM_COUNT 256

/* emu_items.c: what the game's exits packets have said. It is not in the
   game's memory, so undo keeps a copy with each turn. */
struct room_exits
{
	/* The packet last sent, if have is set: the room, how many exits,
	   then a direction and a room for each and the byte after them. Undo
	   takes the game back to a turn without its sending the packet
	   again, so room_restore() reports it anew. */
	struct
	{
		type8 have, room, count, data[4 * MS_DIR_COUNT + 1];
	} last;
	/* What packets 3 and 1 have said of each room since the game started
	   or was restored; see ms_room_exits() */
	type16 reported[ROOM_COUNT];
};

/* The most data a request to the game can have; see ms_request(). */
#define REQUEST_DATA_SIZE 16

/* emu.c: the interpreter's processor. The registers, the instruction
   count, the four flags, and whether the game is running. */
struct emu_cpu
{
	type32 dreg[8], areg[8], pc, i_count;
	type8 zflag, nflag, cflag, vflag;
	type8 running;
};

/* emu.c: the game as loaded (see ms_init_streams()) */
struct emu_game
{
	type8 version;
	/* Its memory, of mem_size bytes, of which the first undo_size are
	   kept for undo and restart; restart holds them as loaded */
	type8 *code, *restart;
	type32 mem_size, undo_size;
	/* Where the game ends a turn, to save the undo state */
	type32 undo_pc;
	/* The text: the strings of the .mag's two string sections, the
	   first string_size bytes long and both strings_length, and the
	   decoding table in them */
	type8 *strings, *decode_table;
	type32 string_size, strings_length;
	/* The dictionary, if the game has a separate one; otherwise 0 and
	   the dictionary is in the code */
	type8 *dict;
	type32 dict_length;
	/* Where the table of the records of the objects and rooms is in
	   memory, or 0, and the number of the last one. The game gives it
	   with line A; in 68000 code native_find_properties() finds it. */
	type32 properties;
	type16 fp_size;
	/* Where 68000 code has its dictionary, among the program's data, or
	   0; see native_find_dictionary() */
	type32 native_dictionary;
	/* The tables line A 0xA0FD gives: the shortcut routine and the
	   table of line F shortcuts (fl_tab, of fl_size entries) that
	   emu.c's ops_f0_ff jumps through, and fp_tab of do_findprop */
	type16 fl_sub, fl_tab, fl_size, fp_tab;
};

extern struct emu_cpu emu_cpu;
extern struct emu_game emu_game;

/* The game's numbers are big-endian; the graphics and hints files'
   little-endian. */
static inline type32 read_l(const type8 *ptr)
{
	return be32(ptr);
}

static inline type16 read_w(const type8 *ptr)
{
	return (type16)be16(ptr);
}

static inline type16 read_w2(const type8 *ptr)
{
	return (type16)le16(ptr);
}

static inline void write_l(type8 *ptr, type32 val)
{
	put_be32(ptr, val);
}

static inline void write_w(type8 *ptr, type16 val)
{
	put_be16(ptr, val);
}

type32 rand_emu(void);
type8 rand_byte(void);
type32 rand_below(type32 n);
void reset_cpu(void);
/* The registers as read_reg() and write_reg() number them, and the operand
   sizes they and the decoder (opsize) use. */
enum
{
	REG_D0, REG_D1, REG_D2, REG_D3, REG_D4, REG_D5, REG_D6, REG_D7,
	REG_A0, REG_A1, REG_A2, REG_A3, REG_A5 = 13, REG_A6, REG_A7
};
enum { SIZE_BYTE, SIZE_WORD, SIZE_LONG };

/* The game's records of its objects and rooms are 14 bytes each. What is
   known of them: */
#define OBJECT_RECORD_SIZE 14
enum
{
	OBJECT_FLAGS = 4,	/* byte: OBJECT_VISITED, if it is a room */
	OBJECT_LISTED = 5,	/* byte: bit 0 keeps it out of the inventory */
	OBJECT_PLACED = 6,	/* byte: how it is placed, 0 for a thing in its
				   parent, or one of the bits below */
	OBJECT_PARENT = 8,	/* word: the object it is in, 0 the player */
	OBJECT_LAST = 12	/* word: see line_a_scan_objects() */
};
enum { OBJECT_VISITED = 0x10 };
enum { OBJECT_WORN = 0x04, OBJECT_ROOM = 0x40,
	OBJECT_NOT_CARRIED = 0xcc };	/* worn, bodypart, room, hidden */

/* The bits of a word that are the number of an object. */
#define OBJECT_NUMBER 0x3fff

/* In the dictionary a word ends with a byte that has bit 7 set; these two
   bytes are markers: a missing word (dict_lookup() stops at the first),
   and the end of a section. */
enum { DICT_WORD_END = 0x80, DICT_NO_WORD = 0x81, DICT_SECTION_END = 0x82 };

type8 *effective(type32 ptr);
type32 pop(void);
type32 read_reg(int i, int s);
void write_reg(int i, int s, type32 val);

/* emu_text.c */
/* Writes a character of the game's text: to the status line or the
   window title if channel isn't 0, else to the text window. no_plural
   makes '@' print nothing rather than 's'. The line-A calls take them
   from D3 and D2. */
void char_out(type8 c, int channel, int no_plural);
void write_string(int channel, int no_plural);
type16 output_text(const char *text);
void char_out_reset(void);

/* The kinds of command packet (see command_packet()). */
enum
{
	PACKET_ROOM_EXITS = 1,	/* a room's exits for the map, as PACKET_EXITS */
	PACKET_EXITS = 3,	/* the player's room, how many exits, then pairs
				   of direction and the room it leads to */
	PACKET_PICTURE = 7,	/* a picture's name */
	PACKET_ITEM = 8,	/* a thing of a list: the object, then the name
				   of its icon */
	PACKET_LIST = 9,	/* a list of things follows: how many */
	PACKET_WINDOW = 10,	/* open window MS_WINDOW_*, or PACKET_HINTS */
	PACKET_MUSIC = 13	/* a tune's name, or none to stop */
};
#define PACKET_HINTS 4

/* emu_parser.c: do_line_a() makes the call (0xdd-0xff) of the line A
   instruction 0xA0nn */
void command_packet(type32 a1reg);
void do_line_a(type8 call);

/* emu_items.c */
void items_all_stale(void);
type8 request_pending(void);
type8 take_request(type8 *data, type16 *length);
void item_reset(void);
void item_name_char(type8 c);
void item_packet(int first, type16 value, const type8 *icon);
type8 game_request(type8 *data, type16 *length);
void room_reset(void);
void room_exits_clear(void);
void room_entered(const type8 *exits, type8 count, type8 room);
void room_picture_shown(void);
void room_keep(struct room_exits *kept);
void room_restore(const struct room_exits *kept);
type8 game_file(int load, const char *name, type8 *memory, type16 length);
void items_changed(type32 which);
void room_exits_report(const type8 *exits, type8 count, type8 room);

/* emu_undo.c */
type8 undo_alloc(void);
void undo_free(void);
void undo_clear(void);
void save_undo(void);
type8 undo_turn(void);
void undo_report(type8 done);

/* emu_native.c */
extern struct m68k native_cpu;
void native_setup(void);
void native_graphics_on(void);
void native_reset(void);
type8 *native_range(type32 address, type32 length);
type8 native_run(void);
int native_get_line(type8 line[256], type32 *line_length, type32 *line_kind,
	int command);

/* emu_native_amiga.c: the releases from before Magnetic Windows that are
   one program for the machine. native_amiga is set if the game is one. */
extern type8 native_amiga;
int native_amiga_setup(void);
int native_amiga_call(struct m68k *cpu, int number, int *stop);
void native_amiga_reset(type32 stack);

/* emu_stream.c: a data source that is either an open file or a block of
   memory. The graphics and sound sources stay open while the game runs,
   since pictures and music are read from them on demand. Memory sources
   come from ms_init_mem(); an owned buffer is freed when the stream is
   closed. */
struct ms_stream
{
	FILE *fp;
	type8 *mem;
	type32 size;
	type32 pos;
	type8 owned;
};

type8 stream_is_open(const struct ms_stream *s);
type8 stream_open_file(struct ms_stream *s, const char *name);
type8 stream_open_mem(struct ms_stream *s, const type8 *data, type32 size, type8 copy);
void stream_close(struct ms_stream *s);
type32 stream_read(struct ms_stream *s, void *buf, type32 n);
int stream_seek(struct ms_stream *s, type32 offset);

/* emu_load.c turns a game's pictures on at the start if this is set; see
   there */
extern type8 graphics_at_start;

/* emu_media.c */
void media_open_snd(struct ms_stream *snd);
type8 media_open_gfx(struct ms_stream *gfx);
type8 media_have_pictures(void);
type8 media_picture_version(void);
type16 media_picture_count(void);
void media_picture_name(type16 pic, char name[9]);
type8 *media_extract_name(const char *name, type16 *w, type16 *h, type16 *pal, type8 *is_anim);
void media_free(void);

/* emu_hints.c: the hints read, or 0 */
extern struct ms_hint *hints;
void init_hints(struct ms_stream *hnt);
void hints_free(void);
void hints_show(void);

/* Debugging logs, to the file LOG_FILE: LOG((format, ...)) writes to it
   in a LOGEMU build (the instructions run), LOG_GFX in a LOGGFX one (the
   pictures asked for), LOG_GFX_EXT in a LOGGFX_EXT one (the animations),
   LOG_HNT in a LOGHNT one (the hints read) and LOG_SND in a LOGSND one
   (the music). Each is nothing in a build without its flag. */
#if defined(LOGEMU) || defined(LOGGFX) || defined(LOGGFX_EXT) || defined(LOGHNT) || \
	defined(LOGSND)
#define EMU_LOGGING
/* Opens the log once: ms_init() restarts with a null name. */
void log_open(void);
#define LOG_OPEN() log_open()
void out(char *format,...);
void out2(char *format,...); /* and flushes the file */
#else
#define LOG_OPEN() ((void) 0)
#endif
#ifdef LOGEMU
#define LOG(args) out args
#else
#define LOG(args) ((void) 0)
#endif
#ifdef LOGGFX
#define LOG_GFX(args) out2 args
#else
#define LOG_GFX(args) ((void) 0)
#endif
#ifdef LOGGFX_EXT
#define LOG_GFX_EXT(args) out2 args
#else
#define LOG_GFX_EXT(args) ((void) 0)
#endif
#ifdef LOGHNT
#define LOG_HNT(args) out2 args
#else
#define LOG_HNT(args) ((void) 0)
#endif
#ifdef LOGSND
#define LOG_SND(args) out2 args
#else
#define LOG_SND(args) ((void) 0)
#endif

#endif
