/*
 * emu_internal.h -- what the parts of the interpreter share: emu.c (the
 * upstream interpreter of the games' own code), emu_items.c (the item
 * windows and requests to the game), emu_undo.c (undo) and emu_native.c
 * (games in 68000 machine code). Nothing outside these files includes it.
 */

#ifndef EMU_INTERNAL_H
#define EMU_INTERNAL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "defs.h"
#include "m68k.h"

/* Where the code of a game in 68000 machine code (version 5) is put in
   memory, and how much is left free after it. */
#define NATIVE_BASE	 0x10000
#define NATIVE_SPARE	 0x100

/* The exits packet the game last sent: the room, how many exits, then a
   direction and a room for each and the byte after them. Undo takes the
   game back to a turn without its sending the packet again, so each level
   keeps the one that was current then and undo reports it anew. */
struct undo_exits
{
	type8 have, room, count, data[4 * MS_DIR_COUNT + 1];
};

/* emu.c: the state of the game and of the interpreter's processor */
extern type32 dreg[8], areg[8], i_count, pc, mem_size;
extern type16 properties, fp_size;
extern type8 cflag, running, version;
extern type8 *restart, *code, *dict;
extern type32 dict_length;
extern type32 undo_pc, undo_size;
extern const type8s undo_ok[], undo_fail[];
extern struct undo_exits exits_last, exits_top;
extern type8 picture_room, picture_wanted, picture_shown;

type32 read_l(type8 *ptr);
type16 read_w(type8 *ptr);
void write_l(type8 *ptr, type32 val);
void write_w(type8 *ptr, type16 val);
type32 rand_emu(void);
type32 read_reg(int i, int s);
void write_reg(int i, int s, type32 val);
void char_out(type8 c);
void write_string(void);
type16 output_text(const type8 *text);
void command_packet(type32 a1reg);

/* emu_items.c */
extern type8 item_stale;
extern type8 request_code, request_data[16];
extern type16 request_length;
void item_reset(void);
void item_name_char(type8 c);
void item_packet(int first, type16 value, const type8 *icon);
type8 game_request(type8 *data, type16 *length);
extern type16 room_exits[256];
void room_exits_clear(void);
void room_exits_report(const type8 *exits, type8 count, type8 room);

/* emu_undo.c */
extern type8 *undo_top;
void undo_clear(void);
void save_undo(void);
type8 ms_undo(void);

/* emu_native.c */
extern struct m68k native_cpu;
extern type8 native_amiga;
extern type32 native_properties, native_dictionary;
void native_setup(void);
void native_reset(void);
type8 native_run(void);

#endif
