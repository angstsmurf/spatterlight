/*
 * emu_load.c -- loading a game into the interpreter: the streams it is read
 * from, ms_init(), ms_init_mem() and ms_freemem().
 *
 * See emu.c for the authors and the licence:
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
 */

#include <time.h>
#include "emu_internal.h"

type8 ms_stream_is_open(const struct ms_stream *s)
{
	return (type8)(s->fp != 0 || s->mem != 0);
}

static type8 ms_stream_open_file(struct ms_stream *s, const char *name)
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

void ms_stream_close(struct ms_stream *s)
{
	if (s->fp)
		fclose(s->fp);
	if (s->mem && s->owned)
		free(s->mem);
	memset(s, 0, sizeof(*s));
}

/* Returns the number of bytes read, like fread(buf, 1, n, fp). */
type32 ms_stream_read(struct ms_stream *s, void *buf, type32 n)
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
int ms_stream_seek(struct ms_stream *s, type32 offset)
{
	if (s->fp)
		return fseek(s->fp, offset, SEEK_SET);
	if (!s->mem || offset > s->size)
		return -1;
	s->pos = offset;
	return 0;
}

void ms_freemem(void)
{
	static const struct emu_game no_game;

	free(emu_game.code);
	free(emu_game.strings);
	free(emu_game.dict);
	undo_clear();
	emu_room.exits_last.have = 0;
	emu_room.picture_room = emu_room.picture_wanted = emu_room.picture_shown = 0;
	undo_free();
	free(emu_game.restart);
	emu_game = no_game;
	media_free();
	char_out_reset();
	hints_free();
}

/* Opens the log of a logging build, once: ms_init() restarts with a null
   name. */
static void log_open(void)
{
#ifdef EMU_LOGGING
	if (!dbg_log)
		dbg_log = fopen(LOG_FILE, "wt");
#endif
}

/* Restart the loaded game. Returns 0 if no game is loaded. */
static type8 ms_restart(void)
{
	ms_stop();
	if (!emu_game.restart)
		return MS_INIT_FAILED;
	memcpy(emu_game.code, emu_game.restart, emu_game.undo_size);
	undo_clear();
	item_reset();
	room_exits_clear();
	ms_showpic(0, 0);

	reset_cpu();
	return (type8) (media_have_pictures() ? MS_INIT_GRAPHICS : MS_INIT_TEXT);	/* Restarted */
}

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
   test/scripts/ *.rec were recorded that way and type GRAPHICS themselves. */
type8 ms_graphics_at_start = 1;

static void ms_graphics_on_at_start(type8 have_gfx)
{
	size_t i;

	if (!have_gfx || !ms_graphics_at_start || emu_game.version < 4)
		return;
	if (emu_game.version == 5 && native_amiga)
		return; /* it shows its pictures unasked */
	if (emu_game.version == 5)
	{
		/* The 68000 code has its variables at a4, 0x7000 into the code.
		   Its GRAPHICS command is "pea ...(pc); jsr print(a4); message
		   number; lea flag(a4),a0; bsr ...; tst.b (a0); beq". */
		type8 *start = emu_game.code + NATIVE_BASE, *verb;
		type32 size = emu_game.mem_size - NATIVE_BASE - NATIVE_SPARE, flag;

		for (i = 10; i + 12 <= size; i += 2)
		{
			verb = start + i;
			if (read_w(verb) != 0x41EC || read_w(verb + 4) != 0x6100 ||
				read_w(verb + 8) != 0x4A10 || verb[10] != 0x67 ||
				read_w(verb - 10) != 0x487A || read_w(verb - 6) != 0x4EAC)
				continue;
			flag = A4_OFFSET + (type16s)read_w(verb + 2);
			if (flag < size)
				start[flag] = 0xff;
			return;
		}
		return;
	}
	for (i = 0; i < sizeof(gfx_flags) / sizeof(gfx_flags[0]); i++)
	{
		if (gfx_flags[i].undo_size == emu_game.undo_size &&
			gfx_flags[i].undo_pc == emu_game.undo_pc &&
			gfx_flags[i].flag < emu_game.undo_size)
			emu_game.code[gfx_flags[i].flag] = 0xff;
	}
}

/* Takes the sizes of the game's parts from its header. Returns 0 if the
   header can't be right. */
static int game_sizes(const struct ms_mag_header *h)
{
	type32 strings_size = h->string1 + h->string2;

	emu_game.version = h->version;
	emu_game.string_size = h->string1;
	emu_game.undo_size = h->undo_size;
	emu_game.undo_pc = h->undo_pc;

	if (emu_game.version > 5 || strings_size < h->string1)
		return 0;
	if ((emu_game.version < 4) && (h->code < 65536))
		emu_game.mem_size = 65536;
	else
		emu_game.mem_size = h->code;
	if (emu_game.version == 5)
	{
		/* 68000 code that runs on m68k.c: see native_setup(). All of its
		   memory is kept for undo and restart. */
		if (h->code > 0x800000)
			return 0;
		emu_game.mem_size = NATIVE_BASE + h->code + NATIVE_SPARE;
		emu_game.undo_size = emu_game.mem_size;
	}

	/* Some C libraries don't like malloc(0), so make
	   sure that undo_size is always positive. */
	if (emu_game.undo_size == 0)
		emu_game.undo_size = 8;
	return 1;
}

/* Allocates the game's memory, strings, restart copy, dictionary and undo
   buffers. Returns 0 if out of memory, with some of them allocated. */
static int game_alloc(const struct ms_mag_header *h)
{
	return (emu_game.code = malloc(emu_game.mem_size)) &&
		(emu_game.strings = malloc(h->string1 + h->string2)) &&
		(emu_game.restart = malloc(emu_game.undo_size)) &&
		(!h->dict || (emu_game.dict = malloc(h->dict))) &&
		undo_alloc();
}

/* Reads the code, strings and dictionary that follow the header, turning
   the graphics on as ms_graphics_on_at_start() says before the code is
   copied for restarts. Returns 0 if the story is too short. */
static int game_read(struct ms_stream *fp, const struct ms_mag_header *h,
	type8 have_gfx)
{
	type32 strings_size = h->string1 + h->string2;

	if (emu_game.version == 5)
	{
		memset(emu_game.code, 0, emu_game.mem_size);
		if (ms_stream_read(fp, emu_game.code + NATIVE_BASE, h->code) != h->code)
			return 0;
		native_setup();
	}
	else if (ms_stream_read(fp, emu_game.code, h->code) != h->code)
		return 0;
	ms_graphics_on_at_start(have_gfx);
	memcpy(emu_game.restart, emu_game.code, emu_game.undo_size);	/* fast restarts */
	if (ms_stream_read(fp, emu_game.strings, strings_size) != strings_size)
		return 0;
	if (h->dict && ms_stream_read(fp, emu_game.dict, h->dict) != h->dict)
		return 0;
	emu_game.dict_length = h->dict;
	emu_game.decode_table = emu_game.strings + h->decode;
	return 1;
}

/* Loads a game from its story, graphics, hint and sound sources and resets
   the emulator. Takes ownership of all four streams: the story and hint
   streams are closed before returning, and the graphics and sound streams
   are handed to emu_media.c (which closes them if they are unusable). Streams
   that are not open are skipped. Returns as ms_init(). */
static type8 ms_init_streams(struct ms_stream *fp, struct ms_stream *gfx,
	struct ms_stream *hnt, struct ms_stream *snd)
{
	type8 header[MS_MAG_HEADER_SIZE];
	struct ms_mag_header h;

	ms_stop();
	undo_clear();
	item_reset();
	room_exits_clear();
	ms_seed((type32)time(0));

	if ((ms_stream_read(fp, header, MS_MAG_HEADER_SIZE) != MS_MAG_HEADER_SIZE) ||
		!ms_read_mag_header(header, &h))
		goto fail;

	ms_freemem();
	native_amiga = 0;
	if (!game_sizes(&h))
		goto fail;
	if (!game_alloc(&h) || !game_read(fp, &h, ms_stream_is_open(gfx)))
		goto fail_free;
	ms_stream_close(fp);

	reset_cpu();

	if (emu_game.version >= 4)
	{
		/* Try loading the hints */
		if (ms_stream_is_open(hnt))
			init_hints(hnt);

		/* Try loading the music */
		media_open_snd(snd);
	}
	ms_stream_close(hnt);
	ms_stream_close(snd);

	return media_open_gfx(gfx);

fail_free:
	ms_freemem();
fail:
	ms_stream_close(fp);
	ms_stream_close(gfx);
	ms_stream_close(hnt);
	ms_stream_close(snd);
	return MS_INIT_FAILED;
}

/* zero all registers and flags and load the game */

type8 ms_init(const char *name, const char *gfxname, const char *hntname,
	const char *sndname)
{
	struct ms_stream fp, gfx, hnt, snd;

	log_open();
	if (!name)
		return ms_restart();

	ms_stop();
	if (!ms_stream_open_file(&fp, name))
		return MS_INIT_FAILED;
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

	log_open();
	if (!mag)
		return ms_restart();

	ms_stop();
	if (!ms_stream_open_mem(&fp, mag, mag_size, 0))
		return MS_INIT_FAILED;
	ms_stream_open_mem(&gfx, gfxdata, gfx_size, 1);
	ms_stream_open_mem(&hnt, hntdata, hnt_size, 0);
	ms_stream_open_mem(&snd, snddata, snd_size, 1);
	return ms_init_streams(&fp, &gfx, &hnt, &snd);
}
