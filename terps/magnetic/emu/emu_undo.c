/*
 * emu_undo.c -- multi-level undo
 *
 * See emu.c for the authors and the licence.
 */

#include "emu_internal.h"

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

static struct undo_level
{
	type8 *diff;
	type32 size;
	struct undo_cpu cpu;
	struct undo_exits exits;
	type16 room_exits[256];
} undo_levels[UNDO_LEVELS];
static type8 *undo_top = 0;
static type8 undo_have_top = 0;
static struct undo_cpu undo_top_cpu;
static struct undo_exits undo_top_exits;
static type16 undo_top_room_exits[256];
static int undo_first = 0, undo_count = 0;
static type32 undo_bytes = 0;

/* The copy of the game's memory, undo_size bytes, made with the game. */
type8 undo_alloc(void)
{
	return (undo_top = malloc(emu_game.undo_size)) != 0;
}

void undo_free(void)
{
	free(undo_top);
	undo_top = 0;
	undo_top_exits.have = 0;
}

/* Forgets every state kept for undo. */
void undo_clear(void)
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

	while (pos < emu_game.undo_size)
	{
		type32 same = pos, start, end, length;

		while (pos < emu_game.undo_size && older[pos] == newer[pos])
			pos++;
		if (pos == emu_game.undo_size)
			break;
		same = pos - same;
		start = end = pos;
		while (pos < emu_game.undo_size)
		{
			type32 run = pos;

			if (older[pos] != newer[pos])
			{
				end = ++pos;
				continue;
			}
			while (run < emu_game.undo_size && run - pos < 8 && older[run] == newer[run])
				run++;
			if (run - pos >= 8 || run == emu_game.undo_size)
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
		if (length > size - pos - 8 || at > emu_game.undo_size || length > emu_game.undo_size - at)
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
	struct undo_cpu saved;
	int i;

	memset(&saved, 0, sizeof saved);
	if (emu_game.version == 5)
	{
		for (i = 0; i < 8; i++)
		{
			saved.d[i] = native_cpu.d[i];
			saved.a[i] = native_cpu.a[i];
		}
		saved.pc = native_cpu.pc;
		saved.other_sp = native_cpu.other_sp;
		saved.sr = native_cpu.sr;
	}
	else
	{
		for (i = 0; i < 8; i++)
		{
			saved.d[i] = emu_cpu.dreg[i];
			saved.a[i] = emu_cpu.areg[i];
		}
		saved.i_count = emu_cpu.i_count;
		saved.pc = emu_cpu.pc;	/* status flags intentionally omitted */
	}

	if (undo_have_top)
	{
		/* The state before this one goes under it. */
		type32 size = undo_diff(undo_top, emu_game.code, 0);
		type8 *diff = malloc(size ? size : 1);

		if (!diff)
			undo_clear();
		else
		{
			struct undo_level *level;

			if (undo_count == UNDO_LEVELS)
				undo_drop();
			undo_diff(undo_top, emu_game.code, diff);
			level = &undo_levels[(undo_first + undo_count) % UNDO_LEVELS];
			level->diff = diff;
			level->size = size;
			level->cpu = undo_top_cpu;
			level->exits = undo_top_exits;
			memcpy(level->room_exits, undo_top_room_exits,
				sizeof(level->room_exits));
			undo_count++;
			undo_bytes += size;
			while (undo_count > 1 && undo_bytes > UNDO_BYTES)
				undo_drop();
		}
	}
	memcpy(undo_top, emu_game.code, emu_game.undo_size);
	undo_top_cpu = saved;
	undo_top_exits = emu_room.exits_last;
	memcpy(undo_top_room_exits, room_exits, sizeof(room_exits));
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

	item_stale = STALE_BOTH;
	level = &undo_levels[(undo_first + undo_count - 1) % UNDO_LEVELS];
	undo_patch(undo_top, level->diff, level->size);
	memcpy(emu_game.code, undo_top, emu_game.undo_size);
	free(level->diff);
	level->diff = 0;
	undo_bytes -= level->size;
	undo_count--;
	undo_have_top = 0;
	emu_room.exits_last = level->exits;
	memcpy(room_exits, level->room_exits, sizeof(room_exits));
	emu_room.picture_wanted = emu_room.picture_shown = 0;
	if (emu_room.exits_last.have)
	{
		ms_exits(emu_room.exits_last.data, emu_room.exits_last.count, emu_room.exits_last.room);
		emu_room.picture_room = emu_room.exits_last.room;
		if (emu_room.exits_last.data[2 * emu_room.exits_last.count])
			emu_room.picture_wanted = emu_room.exits_last.room;
	}

	if (emu_game.version == 5)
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
		emu_cpu.dreg[i] = level->cpu.d[i];
		emu_cpu.areg[i] = level->cpu.a[i];
	}
	emu_cpu.i_count = level->cpu.i_count;
	emu_cpu.pc = level->cpu.pc;	/* status flags intentionally omitted */
	return 1;
}

