/*
 * emu_undo.c -- multi-level undo
 *
 * See emu.c for the authors and the licence.
 */

#include "emu_internal.h"

/* Undo goes back any number of turns, up to UNDO_LEVELS of them and
   UNDO_BYTES of storage. undo.top is a copy of the game's memory as it was
   when the game last asked for a command, if undo.have_top. Each level
   under it is kept as the parts of memory that differed from the state
   that came after it (see undo_diff()), which is little for most turns,
   with the registers that go with it. The levels are a ring: undo.first is
   the oldest of undo.count. */
enum { UNDO_LEVELS = 100 };
#define UNDO_BYTES (16L * 1024 * 1024)

/* The state of the game at a turn, but for its memory. */
struct undo_state
{
	type32 d[8], a[8], pc, i_count; /* i_count: versions before 5 */
	type32 other_sp;                /* this and sr: version 5 */
	type16 sr;
	struct room_exits exits;
};

struct undo_level
{
	type8 *diff;
	type32 size;
	struct undo_state state;
};

static struct
{
	type8 *top;
	type8 have_top;
	struct undo_state top_state;
	struct undo_level levels[UNDO_LEVELS];
	int first, count;
	type32 bytes;	/* of all the diffs */
} undo;

static const char undo_ok[] = "\n[Previous turn undone.]";
static const char undo_fail[] = "\n[You can't \"undo\" what hasn't been done!]";

/* Say whether an undo was done. */
void undo_report(type8 done)
{
	output_text(done ? undo_ok : undo_fail);
}

/* The copy of the game's memory, undo_size bytes, made with the game. */
type8 undo_alloc(void)
{
	return (undo.top = malloc(emu_game.undo_size)) != 0;
}

void undo_free(void)
{
	free(undo.top);
	undo.top = 0;
}

/* Forgets the oldest state. */
static void undo_drop(void)
{
	struct undo_level *level = &undo.levels[undo.first];

	free(level->diff);
	level->diff = 0;
	undo.bytes -= level->size;
	undo.first = (undo.first + 1) % UNDO_LEVELS;
	undo.count--;
}

/* Forgets every state kept for undo. */
void undo_clear(void)
{
	while (undo.count)
		undo_drop();
	undo.first = 0;
	undo.have_top = 0;
}

/* Each stretch of a diff starts with two counts, DIFF_HEAD bytes. So it
   pays to end a stretch only where at least as many bytes are equal. */
enum { DIFF_HEAD = 8, DIFF_GAP = DIFF_HEAD };

/* Writes to out what it takes to make the older of two copies of memory
   from the newer: for each stretch that differs, the count of bytes before
   it that are the same, its length, and its bytes in the older copy. A
   stretch runs on over fewer than DIFF_GAP equal bytes, so that the result is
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
			while (run < emu_game.undo_size && run - pos < DIFF_GAP && older[run] == newer[run])
				run++;
			if (run - pos >= DIFF_GAP || run == emu_game.undo_size)
				break;
			pos = run;
		}
		length = end - start;
		if (out)
		{
			memcpy(out + size, &same, 4);
			memcpy(out + size + 4, &length, 4);
			memcpy(out + size + DIFF_HEAD, older + start, length);
		}
		size += DIFF_HEAD + length;
		pos = end;
	}
	return size;
}

/* Turns a copy of memory into the older one that a diff was made from. */
static void undo_patch(type8 *memory, const type8 *diff, type32 size)
{
	type32 pos = 0, at = 0;

	while (size - pos >= DIFF_HEAD)
	{
		type32 same, length;

		memcpy(&same, diff + pos, 4);
		memcpy(&length, diff + pos + 4, 4);
		at += same;
		if (length > size - pos - DIFF_HEAD || at > emu_game.undo_size || length > emu_game.undo_size - at)
			return;
		memcpy(memory + at, diff + pos + DIFF_HEAD, length);
		at += length;
		pos += DIFF_HEAD + length;
	}
}

/* Copies the state of the game but for its memory, and puts it back. The
   status flags of the versions before 5 are left out on purpose. */
static void state_keep(struct undo_state *state)
{
	int i, native = emu_game.version == 5;

	memset(state, 0, sizeof *state);
	for (i = 0; i < 8; i++)
	{
		state->d[i] = native ? native_cpu.d[i] : emu_cpu.dreg[i];
		state->a[i] = native ? native_cpu.a[i] : emu_cpu.areg[i];
	}
	if (native)
	{
		state->pc = native_cpu.pc;
		state->other_sp = native_cpu.other_sp;
		state->sr = native_cpu.sr;
	}
	else
	{
		state->i_count = emu_cpu.i_count;
		state->pc = emu_cpu.pc;
	}
	room_keep(&state->exits);
}

static void state_restore(const struct undo_state *state)
{
	if (emu_game.version == 5)
	{
		memcpy(native_cpu.d, state->d, sizeof state->d);
		memcpy(native_cpu.a, state->a, sizeof state->a);
		native_cpu.pc = state->pc;
		native_cpu.other_sp = state->other_sp;
		native_cpu.sr = state->sr;
	}
	else
	{
		memcpy(emu_cpu.dreg, state->d, sizeof state->d);
		memcpy(emu_cpu.areg, state->a, sizeof state->a);
		emu_cpu.i_count = state->i_count;
		emu_cpu.pc = state->pc;
	}
	room_restore(&state->exits);
}

/* Puts the state before the one now asked for under it, as the difference
   between the two. */
static void undo_push(void)
{
	struct undo_level *level;
	type32 size = undo_diff(undo.top, emu_game.code, 0);
	type8 *diff = malloc(size ? size : 1);

	if (!diff)
	{
		/* Undo then stops at this turn. */
		LOG(("\nNo memory for undo\n"));
		undo_clear();
		return;
	}
	if (undo.count == UNDO_LEVELS)
		undo_drop();
	undo_diff(undo.top, emu_game.code, diff);
	level = &undo.levels[(undo.first + undo.count) % UNDO_LEVELS];
	level->diff = diff;
	level->size = size;
	level->state = undo.top_state;
	undo.count++;
	undo.bytes += size;
	while (undo.count > 1 && undo.bytes > UNDO_BYTES)
		undo_drop();
}

/* Keeps the state of the game, which is about to ask for a command, for
   undo to come back to. */
void save_undo(void)
{
	if (undo.have_top)
		undo_push();
	memcpy(undo.top, emu_game.code, emu_game.undo_size);
	state_keep(&undo.top_state);
	undo.have_top = 1;
}

/* Takes the game back to where it asked for the command before the last
   one. It asks again from there, which keeps that state anew, so the state
   is taken off here and each further undo goes one turn further back. */
type8 undo_turn(void)
{
	struct undo_level *level;

	ms_flush();
	if (!undo.have_top || !undo.count)
		return 0;

	items_all_stale();
	level = &undo.levels[(undo.first + undo.count - 1) % UNDO_LEVELS];
	undo_patch(undo.top, level->diff, level->size);
	memcpy(emu_game.code, undo.top, emu_game.undo_size);
	free(level->diff);
	level->diff = 0;
	undo.bytes -= level->size;
	undo.count--;
	undo.have_top = 0;
	state_restore(&level->state);
	return 1;
}
