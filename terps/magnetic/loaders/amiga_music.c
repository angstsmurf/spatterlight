/*
 * amiga_music.c -- the title music of the early Amiga releases.
 *
 * See amiga_music.h for what the music is. Nothing of the score's format is
 * known here. The front program is run from its start, as the boot program
 * of the disk would run it, with just enough of the Amiga under it:
 *
 *   exec      OpenLibrary, AddIntServer, RemIntServer, SetIntVector,
 *             AllocMem; whatever else is called returns 0
 *   dos       Open, Close, Read, Write, Output, with the files read from
 *             the disk image
 *   others    libraries open and their calls return 0
 *   Paula     the four sound channels and their interrupts
 *
 * The program loads its samples, adds its player to the vertical blank
 * interrupt, puts up the picture and reads a key from the console. That is
 * as far as it gets: from there on the player is called fifty times a
 * second, and the sound channels' interrupt routines when a channel asks
 * for one, and what the channels put out is written down, until the tune
 * comes round to where it has been before.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "amiga_music.h"
#include "amiga_disk.h"
#include "m68k.h"

enum
{
	MEMORY = 0x100000,
	LIBRARIES = 0x1000,     /* the stand-in libraries, each LIBRARY_SIZE */
	LIBRARY_SIZE = 0x1000,
	LIBRARY_BASE = 0x800,   /* of which this much is the jump table */
	MAX_LIBRARIES = 8,
	RETURN_TO_HOST = 0x800, /* where a routine called from here returns to */
	STACK = 0xf000,
	HEAP = 0x10000,         /* for AllocMem; up to PROGRAM */
	PROGRAM = 0x40000,
	MAX_FILES = 8,
	CONSOLE = 1,            /* the file handle of the console */

	CUSTOM = 0xdff000,      /* the chips' registers */
	DMACONR = 0x02, INTENAR = 0x1c, INTREQR = 0x1e,
	DMACON = 0x96, INTENA = 0x9a, INTREQ = 0x9c,
	AUD0 = 0xa0,            /* 16 bytes for each channel: */
	AUD_LCH = 0, AUD_LCL = 2, AUD_LEN = 4, AUD_PER = 6, AUD_VOL = 8,
	INT_AUDIO = 7,          /* the bit of channel 0 in the interrupt registers */
	INT_MASTER = 0x4000,

	RATE = 22050,
	/* Paula counts in colour clocks, half the processor's. A PAL machine. */
	CLOCK = 3546895,
	FRAME = CLOCK / 50,
	/* Nothing heard for this long: the tune has finished. The Pawn rests
	   for five seconds before it starts again. */
	SILENCE = 10 * 50,
	MAX_FRAMES = 6 * 60 * 50,
	SEEN = 32768,           /* a power of two, more than MAX_FRAMES */
	STARTUP_LIMIT = 40000000
};

struct channel
{
	/* The registers */
	type32 pointer;
	type32 length, period, volume;
	/* What the channel is doing */
	int on;
	type32 at, left;        /* the byte being played and how many follow */
	type32 wait;            /* colour clocks until the next one */
	int level;              /* the byte, a signed sample */
};

struct file
{
	type8 *data;
	type32 length, at;
};

struct music
{
	struct m68k cpu;
	const type8 *disk;
	size_t disk_size;
	const char *folder;

	type32 libraries, dos, heap;
	struct file files[MAX_FILES];
	type32 blank_code, blank_data;      /* the vertical blank server */
	type32 audio_code[4], audio_data[4];
	int waiting;                        /* the program reads the console */
	int returned;                       /* a routine called from here has */
	int failed;

	struct channel channels[4];
	type32 dmacon, intena, intreq;
	int in_audio;                       /* in a channel's interrupt */
	type32 pending;                     /* colour clocks run but not played */
	unsigned long played;               /* colour clocks played in all */

	/* The sound so far: RATE frames a second of left and right */
	short *sound;
	size_t frames, room;
	type32 into;                        /* colour clocks into the next frame */
	type32 frame_length, frame_error;   /* its length; see next_frame() */
	long sum[2];                        /* of level times clocks, so far */
	long quiet;                         /* frames since anything sounded */
	int sounded;

	/* For each fiftieth of a second: what the program's memory held, in
	   short, and how much sound there was by then; and the frames by what
	   the memory held, to find one quickly */
	unsigned long long state[MAX_FRAMES];
	size_t sound_at[MAX_FRAMES];
	int frame_of[SEEN];                 /* a frame + 1, or 0 */
	/* The program's memory as it was at the frame before, and its hash */
	type8 *before;
	unsigned long long hash;
};

/* ---- Paula ----------------------------------------------------------- */

static void channel_fetch(struct music *m, struct channel *c)
{
	c->level = (signed char)m68k_peek8(&m->cpu, c->at);
	c->wait = c->period ? c->period : 0x10000;
	/* The chip can't keep up with less. */
	if (c->wait < 124)
		c->wait = 124;
}

static void channel_start(struct music *m, int n)
{
	struct channel *c = &m->channels[n];

	c->on = 1;
	c->at = c->pointer;
	c->left = (c->length ? c->length : 0x10000) * 2;
	m->intreq |= 1u << (INT_AUDIO + n);
	channel_fetch(m, c);
}

static int interrupt_due(const struct music *m)
{
	return !m->in_audio && (m->intena & INT_MASTER) &&
		(m->intena & m->intreq & (0xf << INT_AUDIO));
}

static void add_frame(struct music *m)
{
	long left = m->sum[0] / (long)m->frame_length;
	long right = m->sum[1] / (long)m->frame_length;
	/* Channels 0 and 3 are on the left and 1 and 2 on the right, and
	   nothing of one side is heard on the other: hard on the ears through
	   headphones. Each side gets a third of the other. A channel at full
	   volume is 127 * 64, and two of them and the third fit in 16 bits. */
	long l = (left * 3 + right) / 2, r = (right * 3 + left) / 2;

	if (m->frames == m->room)
	{
		size_t room = m->room ? m->room * 2 : RATE * 60;
		short *sound = realloc(m->sound, room * 2 * sizeof(short));

		if (!sound)
		{
			m->failed = 1;
			return;
		}
		m->sound = sound;
		m->room = room;
	}
	m->sound[m->frames * 2] = (short)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
	m->sound[m->frames * 2 + 1] = (short)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
	m->frames++;
}

/* A frame of output is 160 colour clocks, or 161 where the fraction
   left over from the frames before adds up to one: 160.85 on average.
   With 160 for all, the tunes were half a percent slow and flat. */
static void next_frame(struct music *m)
{
	m->frame_length = CLOCK / RATE;
	m->frame_error += CLOCK % RATE;
	if (m->frame_error >= RATE)
	{
		m->frame_error -= RATE;
		m->frame_length++;
	}
}

/* Plays up to clocks colour clocks, stopping short when a channel asks for
   an interrupt that is to be taken. Returns how many it played. */
static type32 play(struct music *m, type32 clocks)
{
	static const int side[4] = {0, 1, 1, 0};
	type32 done = 0;
	int n;

	while (done < clocks && !interrupt_due(m) && !m->failed)
	{
		/* Up to the next thing that happens: the end of the frame of
		   output, or a channel's next byte. */
		type32 step = clocks - done;
		type32 frame = m->frame_length - m->into;
		int audible = 0;

		if (step > frame)
			step = frame;
		for (n = 0; n < 4; n++)
			if (m->channels[n].on && m->channels[n].wait < step)
				step = m->channels[n].wait;
		for (n = 0; n < 4; n++)
		{
			struct channel *c = &m->channels[n];

			m->sum[side[n]] += (long)c->level * (long)c->volume * (long)step;
			if (!c->on)
				continue;
			if (c->volume)
				audible = 1;
			c->wait -= step;
			if (c->wait)
				continue;
			c->at++;
			if (!--c->left)
			{
				/* The end of the sample: begin again with what the
				   registers say now, and tell the program. */
				c->at = c->pointer;
				c->left = (c->length ? c->length : 0x10000) * 2;
				m->intreq |= 1u << (INT_AUDIO + n);
			}
			channel_fetch(m, c);
		}
		done += step;
		m->played += step;
		m->into += step;
		if (m->into == m->frame_length)
		{
			add_frame(m);
			next_frame(m);
			m->into = 0;
			m->sum[0] = m->sum[1] = 0;
			if (audible)
			{
				m->quiet = 0;
				m->sounded = 1;
			}
			else
				m->quiet++;
		}
	}
	return done;
}

static uint32_t custom(struct m68k *cpu, uint32_t address, int size,
	uint32_t value, int write)
{
	struct music *m = cpu->user;
	type32 reg;
	int n;

	if (address < CUSTOM || address >= CUSTOM + 0x200)
		return write ? 0 : 0xffffffff; /* the CIAs: nothing pressed */
	reg = address - CUSTOM;
	if (size == 4)
	{
		type32 high = custom(cpu, address, 2, value >> 16, write);
		return high << 16 | custom(cpu, address + 2, 2, value & 0xffff, write);
	}
	if (!write)
	{
		value = reg == DMACONR ? m->dmacon : reg == INTENAR ? m->intena :
			reg == INTREQR ? m->intreq : 0;
		return size == 1 ? value >> 8 : value;
	}
	if (size == 1)
		return 0;

	/* What was played before this is played as things were. */
	play(m, m->pending);
	m->pending = 0;
	switch (reg)
	{
	case DMACON:
	{
		type32 before = m->dmacon;

		m->dmacon = value & 0x8000 ? m->dmacon | (value & 0x7fff) : m->dmacon & ~value;
		for (n = 0; n < 4; n++)
		{
			int on = (m->dmacon >> n) & 1;

			if (on && !((before >> n) & 1))
				channel_start(m, n);
			else if (!on)
				m->channels[n].on = 0;
		}
		break;
	}
	case INTENA:
		m->intena = value & 0x8000 ? m->intena | (value & 0x7fff) : m->intena & ~value;
		break;
	case INTREQ:
		m->intreq = value & 0x8000 ? m->intreq | (value & 0x7fff) : m->intreq & ~value;
		break;
	default:
		if (reg >= AUD0 && reg < AUD0 + 0x40)
		{
			struct channel *c = &m->channels[(reg - AUD0) / 16];

			switch (reg & 0xe)
			{
			case AUD_LCH: c->pointer = (c->pointer & 0xffff) | value << 16; break;
			case AUD_LCL: c->pointer = (c->pointer & 0xffff0000) | (value & 0xfffe); break;
			case AUD_LEN: c->length = value; break;
			case AUD_PER: c->period = value; break;
			case AUD_VOL: c->volume = value & 0x40 ? 64 : value & 0x3f; break;
			}
		}
	}
	return 0;
}

/* ---- The system ------------------------------------------------------ */

static type32 pop32(struct m68k *cpu)
{
	type32 value = m68k_peek32(cpu, cpu->a[7]);

	cpu->a[7] += 4;
	return value;
}

static void string_at(const struct m68k *cpu, type32 address, char *out, size_t size)
{
	size_t i;

	for (i = 0; i + 1 < size; i++)
		if (!(out[i] = (char)m68k_peek8(cpu, address + (type32)i)))
			break;
	out[i] = 0;
}

static type32 dos_open(struct music *m, type32 name_at)
{
	char name[64], path[128];
	const char *leaf;
	int n;

	string_at(&m->cpu, name_at, name, sizeof(name));
	if (!strncmp(name, "RAW:", 4) || !strncmp(name, "CON:", 4) || name[0] == '*')
		return CONSOLE;
	/* "df0:c3" and "c3" are the same file here. */
	leaf = strrchr(name, ':');
	leaf = leaf ? leaf + 1 : name;
	for (n = 0; n < MAX_FILES; n++)
		if (!m->files[n].data)
			break;
	if (n == MAX_FILES)
		return 0;
	m->files[n].data = amiga_disk_read(m->disk, m->disk_size, leaf, &m->files[n].length);
	if (!m->files[n].data && m->folder[0])
	{
		snprintf(path, sizeof(path), "%s/%s", m->folder, leaf);
		m->files[n].data = amiga_disk_read(m->disk, m->disk_size, path, &m->files[n].length);
	}
	if (!m->files[n].data)
		return 0;
	m->files[n].at = 0;
	return CONSOLE + 1 + (type32)n;
}

static type32 dos_read(struct music *m, type32 handle, type32 to, type32 length)
{
	struct file *f;
	type32 i;

	if (handle == CONSOLE)
	{
		/* The key that never comes. */
		m->waiting = 1;
		m68k_stop(&m->cpu);
		return 0;
	}
	if (handle < CONSOLE + 1 || handle > CONSOLE + MAX_FILES || !m->files[handle - CONSOLE - 1].data)
		return 0xffffffff;
	f = &m->files[handle - CONSOLE - 1];
	if (length > f->length - f->at)
		length = f->length - f->at;
	for (i = 0; i < length; i++)
		m68k_poke8(&m->cpu, to + i, f->data[f->at + i]);
	f->at += length;
	return length;
}

static void dos_close(struct music *m, type32 handle)
{
	if (handle > CONSOLE && handle <= CONSOLE + MAX_FILES)
	{
		free(m->files[handle - CONSOLE - 1].data);
		m->files[handle - CONSOLE - 1].data = 0;
	}
}

/* A call to a library lands on a line A opcode in its jump table. */
static int system_call(struct m68k *cpu, int vector)
{
	struct music *m = cpu->user;
	type32 library, offset, result = 0;
	char name[32];

	if (vector == M68K_LINE_A && cpu->pc == RETURN_TO_HOST)
	{
		m->returned = 1;
		m68k_stop(cpu);
		return 1;
	}
	if (vector != M68K_LINE_A || cpu->pc < LIBRARIES ||
		cpu->pc >= LIBRARIES + MAX_LIBRARIES * LIBRARY_SIZE)
	{
		/* Anything else is the program going wrong. */
		m->failed = 1;
		m68k_stop(cpu);
		return 1;
	}
	library = (cpu->pc - LIBRARIES) / LIBRARY_SIZE;
	offset = LIBRARY_BASE - (cpu->pc - LIBRARIES) % LIBRARY_SIZE;
	if (library == 0)
	{
		switch (offset)
		{
		case 0x228: /* OpenLibrary(a1 = name) */
		case 0x198: /* OldOpenLibrary */
			if (m->libraries < MAX_LIBRARIES)
			{
				string_at(cpu, cpu->a[1], name, sizeof(name));
				result = LIBRARIES + m->libraries * LIBRARY_SIZE + LIBRARY_BASE;
				if (!strcmp(name, "dos.library"))
					m->dos = m->libraries;
				m->libraries++;
			}
			break;
		case 0xa8: /* AddIntServer(d0 = which, a1 = interrupt) */
			if (cpu->d[0] == 5)
			{
				m->blank_data = m68k_peek32(cpu, cpu->a[1] + 14);
				m->blank_code = m68k_peek32(cpu, cpu->a[1] + 18);
			}
			break;
		case 0xae: /* RemIntServer */
			if (cpu->d[0] == 5)
				m->blank_code = 0;
			break;
		case 0xa2: /* SetIntVector(d0 = which, a1 = interrupt) */
			if (cpu->d[0] >= INT_AUDIO && cpu->d[0] < INT_AUDIO + 4)
			{
				type32 n = cpu->d[0] - INT_AUDIO;

				m->audio_data[n] = cpu->a[1] ? m68k_peek32(cpu, cpu->a[1] + 14) : 0;
				m->audio_code[n] = cpu->a[1] ? m68k_peek32(cpu, cpu->a[1] + 18) : 0;
			}
			break;
		case 0xc6: /* AllocMem(d0 = size) */
			if (cpu->d[0] <= PROGRAM - m->heap)
			{
				result = m->heap;
				m->heap += (cpu->d[0] + 7) & ~7u;
			}
			break;
		}
	}
	else if (library == m->dos)
	{
		switch (offset)
		{
		case 0x1e: result = dos_open(m, cpu->d[1]); break;
		case 0x24: dos_close(m, cpu->d[1]); break;
		case 0x2a: result = dos_read(m, cpu->d[1], cpu->d[2], cpu->d[3]); break;
		case 0x30: result = cpu->d[3]; break; /* Write */
		case 0x36: /* Input */
		case 0x3c: result = CONSOLE; break;   /* Output */
		}
	}
	cpu->d[0] = result;
	cpu->pc = pop32(cpu);
	return 1;
}

static void call(struct music *m, type32 code, type32 data, long limit);

/* A channel's interrupt, if one is due. */
static void interrupt(struct music *m)
{
	int n;

	if (!interrupt_due(m))
		return;
	for (n = 0; n < 4; n++)
		if ((m->intena & m->intreq & (1u << (INT_AUDIO + n))) && m->audio_code[n])
		{
			m->in_audio = 1;
			call(m, m->audio_code[n], m->audio_data[n], 100000);
			m->in_audio = 0;
			return;
		}
	/* Nobody to take it. */
	m->intreq &= ~(m->intena & (0xf << INT_AUDIO));
}

/* After every instruction: time has passed. The processor doesn't count
   it, so an instruction is 12 cycles, 6 colour clocks, for one and all,
   but for the two the player idles with: it waits in loops of NOP and DBRA
   for a channel to fall silent, and fades a channel out in another. */
static void after(struct m68k *cpu)
{
	struct music *m = cpu->user;
	type32 opcode = cpu->opcode;

	m->pending += opcode == 0x4e71 ? 2 : (opcode & 0xfff8) == 0x51c8 ? 5 : 6;
	if (m->pending >= 64)
	{
		play(m, m->pending);
		m->pending = 0;
	}
	interrupt(m);
}

/* Calls an interrupt routine as exec does, and puts the processor back as
   it was. */
static void call(struct music *m, type32 code, type32 data, long limit)
{
	struct m68k saved = m->cpu;
	struct m68k *cpu = &m->cpu;

	cpu->state = M68K_RUNNING;
	cpu->a[7] -= 4;
	m68k_poke32(cpu, cpu->a[7], RETURN_TO_HOST);
	cpu->a[0] = CUSTOM;
	cpu->a[1] = data;
	cpu->a[5] = code;
	cpu->a[6] = LIBRARIES + LIBRARY_BASE;
	cpu->d[1] = m->intena & m->intreq;
	cpu->pc = code;
	m->returned = 0;
	m68k_run(cpu, limit);
	if (!m->returned)
		m->failed = 1;
	m->returned = 0;
	m->cpu = saved;
}

/* What a byte at an offset in the program adds to the hash of it. */
static unsigned long long byte_hash(type32 at, type8 value)
{
	unsigned long long z = ((unsigned long long)at << 8 | value) + 0x9e3779b97f4a7c15ull;

	z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
	z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
	return z ^ (z >> 31);
}

/* The hash of the program's memory: the sum of what each byte adds, so
   that from one frame to the next only the bytes that changed, a few,
   need hashing again. Hashing it all fifty times a second was most of
   the time making a tune took. Returns 0 if out of memory. */
static int state_of(struct music *m, const type8 *p, type32 length,
	unsigned long long *state)
{
	enum { CHUNK = 256 };
	type32 at, i;

	if (!m->before)
	{
		m->before = malloc(length ? length : 1);
		if (!m->before)
			return 0;
		memcpy(m->before, p, length);
		for (at = 0; at < length; at++)
			m->hash += byte_hash(at, p[at]);
	}
	else
		for (at = 0; at < length; at += CHUNK)
		{
			type32 end = length - at < CHUNK ? length : at + CHUNK;

			if (!memcmp(m->before + at, p + at, end - at))
				continue;
			for (i = at; i < end; i++)
				if (m->before[i] != p[i])
				{
					m->hash += byte_hash(i, p[i]) - byte_hash(i, m->before[i]);
					m->before[i] = p[i];
				}
		}
	*state = m->hash;
	return 1;
}

/* ---- The whole ------------------------------------------------------- */

static void put16(type8 *p, type32 v)
{
	p[0] = (type8)v;
	p[1] = (type8)(v >> 8);
}

static void put32(type8 *p, type32 v)
{
	put16(p, v & 0xffff);
	put16(p + 2, v >> 16);
}

/* Makes the first frames of m->sound a WAV file, in the same block, which
   it takes from m: the tunes are tens of megabytes, and a copy would
   double that. */
static type8 *wave(struct music *m, size_t frames, type32 *length)
{
	size_t bytes = frames * 4, i;
	type8 *out = realloc(m->sound, 44 + bytes);

	if (!out)
		return 0;
	m->sound = 0;
	m->room = 0;
	memmove(out + 44, out, bytes);
	memcpy(out, "RIFF", 4);
	put32(out + 4, (type32)(36 + bytes));
	memcpy(out + 8, "WAVEfmt ", 8);
	put32(out + 16, 16);
	put16(out + 20, 1);          /* PCM */
	put16(out + 22, 2);          /* channels */
	put32(out + 24, RATE);
	put32(out + 28, RATE * 4);   /* bytes a second */
	put16(out + 32, 4);          /* bytes a frame */
	put16(out + 34, 16);         /* bits a sample */
	memcpy(out + 36, "data", 4);
	put32(out + 40, (type32)bytes);
	/* Little-endian, whatever the order of the host. */
	for (i = 0; i < frames * 2; i++)
	{
		short sample;

		memcpy(&sample, out + 44 + i * 2, sizeof(sample));
		put16(out + 44 + i * 2, (type32)(unsigned short)sample);
	}
	*length = (type32)(44 + bytes);
	return out;
}

/* The sound from repeat_from to the end is the part that goes round, and
   any moment of it can be where it starts: what follows the end is again
   what follows repeat_from. The player of the tune is told to play the
   other part once and then this one over and over, and it may leave a
   gap between the two, so where it goes from one to the other is moved to
   the quietest moment of the part, past the first note of the Pawn's tune
   to the rest before it begins again: the sound from repeat_from up to
   there is added at the end. Returns the new start of the part. */
static size_t quietest_seam(struct music *m, size_t repeat_from)
{
	enum { BLOCK = RATE / 50 };
	size_t end = m->frames, at, best = repeat_from, run = 0, best_run = 0;
	int quietest = 65536;

	if (end - repeat_from < 2 * BLOCK)
		return repeat_from;
	/* The loudest sample of each fiftieth of a second, and the longest
	   stretch of the quietest ones. */
	for (at = repeat_from; at + BLOCK <= end; at += BLOCK)
	{
		int peak = 0;
		size_t i;

		for (i = at * 2; i < (at + BLOCK) * 2; i++)
			if (abs(m->sound[i]) > peak)
				peak = abs(m->sound[i]);
		if (peak < quietest)
		{
			quietest = peak;
			run = 0;
			best_run = 0;
		}
		if (peak == quietest)
		{
			run++;
			if (run > best_run)
			{
				best_run = run;
				/* The middle of the stretch. */
				best = at - (run - 1) / 2 * BLOCK;
			}
		}
		else
			run = 0;
	}
	if (best == repeat_from)
		return repeat_from;
	if (end + (best - repeat_from) > m->room)
	{
		short *sound = realloc(m->sound, (end + (best - repeat_from)) * 2 * sizeof(short));

		if (!sound)
			return repeat_from;
		m->sound = sound;
		m->room = end + (best - repeat_from);
	}
	memcpy(m->sound + end * 2, m->sound + repeat_from * 2,
		(best - repeat_from) * 2 * sizeof(short));
	m->frames = end + (best - repeat_from);
	return best;
}

/* Puts the front program in memory, with the libraries and the return to
   the host, and gets the processor ready to start it. */
static void load_front(struct music *m, type8 *memory, const type8 *front,
	type32 text)
{
	type32 i;

	next_frame(m);
	/* Exec turns the interrupts' master switch on at boot. The Pawn's
	   player reads INTENAR, turns the audio interrupts off while it
	   starts its notes and writes back what it read: without the master
	   bit in it the channels' interrupts, which move each instrument on
	   from its attack to its loop, would never come. */
	m->intena = INT_MASTER;
	memcpy(memory + PROGRAM, front + 28, text);
	for (i = 0; i < MAX_LIBRARIES * LIBRARY_SIZE; i += 2)
	{
		memory[LIBRARIES + i] = 0xa0;
		if (i % LIBRARY_SIZE >= LIBRARY_BASE)
			memory[LIBRARIES + i] = 0;
	}
	memory[RETURN_TO_HOST] = 0xa0;
	m68k_init(&m->cpu, memory, MEMORY);
	m->cpu.user = m;
	m->cpu.hook = system_call;
	m->cpu.io = custom;
	m->cpu.after = after;
	m68k_poke32(&m->cpu, 4, LIBRARIES + LIBRARY_BASE);
	m68k_set_sr(&m->cpu, 0);
	m->cpu.a[7] = STACK;
	m->cpu.pc = PROGRAM;
}

/* Plays the tune frame by frame until it starts again, ends in silence or
   is too long. Returns 1 if it goes round, with *repeat_from the frame of
   the sound it goes back to. */
static int record_tune(struct music *m, const type8 *program, type32 text,
	size_t *repeat_from)
{
	long frames;
	type32 i;

	m->frames = 0;
	m->quiet = 0;
	m->sounded = 0;
	for (frames = 0; frames < MAX_FRAMES && !m->failed; frames++)
	{
		unsigned long end = m->played + FRAME;
		type32 left;

		/* The tunes go round for ever. The player keeps all it knows
		   in the program, so when that is as it was once before, it
		   is about to play again what it played from then on. */
		if (!state_of(m, program, text, &m->state[frames]))
		{
			m->failed = 1;
			break;
		}
		m->sound_at[frames] = m->frames;
		for (i = (type32)m->state[frames] & (SEEN - 1); m->frame_of[i];
			i = (i + 1) & (SEEN - 1))
			if (m->state[m->frame_of[i] - 1] == m->state[frames])
				break;
		if (m->frame_of[i])
		{
			*repeat_from = m->sound_at[m->frame_of[i] - 1];
			return 1;
		}
		m->frame_of[i] = (int)frames + 1;
		call(m, m->blank_code, m->blank_data, 2000000);
		left = end > m->played ? (type32)(end - m->played) : 0;
		/* The rest of the frame, with the processor idle. */
		while (left && !m->failed)
		{
			left -= play(m, left);
			interrupt(m);
		}
		if (m->sounded && m->quiet > (long)SILENCE * (RATE / 50))
			break;
	}
	return 0;
}

type8 *amiga_title_music(const type8 *disk, size_t disk_size,
	const char *folder, const type8 *front, type32 front_length,
	type32 *length, type32 *repeat)
{
	struct music *m;
	size_t repeat_from = 0;
	int repeats;
	type32 text, bss;
	type8 *memory, *out = 0;
	int n;

	*repeat = 0;
	/* The front programs are in the format of the Atari ST, where they
	   were written: a header of 28 bytes with the lengths of the code and
	   of the memory to clear after it. They need no relocating. */
	if (front_length < 28 || front[0] != 0x60 || front[1] != 0x1a)
		return 0;
	text = (type32)front[2] << 24 | (type32)front[3] << 16 | (type32)front[4] << 8 | front[5];
	bss = (type32)front[10] << 24 | (type32)front[11] << 16 | (type32)front[12] << 8 | front[13];
	if (text > front_length - 28 || bss > MEMORY || text > MEMORY - PROGRAM - bss)
		return 0;
	m = calloc(1, sizeof(*m));
	memory = calloc(1, MEMORY);
	if (!m || !memory)
	{
		free(m);
		free(memory);
		return 0;
	}
	m->disk = disk;
	m->disk_size = disk_size;
	m->folder = folder ? folder : "";
	m->libraries = 1; /* exec is open */
	m->dos = MAX_LIBRARIES;
	m->heap = HEAP;
	load_front(m, memory, front, text);

	/* Up to where it waits for a key. */
	m68k_run(&m->cpu, STARTUP_LIMIT);
	if (m->waiting && !m->failed && m->blank_code)
	{
		repeats = record_tune(m, memory + PROGRAM, text, &repeat_from);
		if (!m->failed && m->sounded)
		{
			/* Keep a second of the silence at the end. */
			size_t keep = m->frames;

			if (!repeats && m->quiet > RATE)
				keep -= (size_t)(m->quiet - RATE);
			if (repeats)
			{
				repeat_from = quietest_seam(m, repeat_from);
				keep = m->frames;
			}
			out = wave(m, keep, length);
			if (out && repeats)
				*repeat = (type32)(44 + repeat_from * 4);
		}
	}
	for (n = 0; n < MAX_FILES; n++)
		free(m->files[n].data);
	free(m->sound);
	free(m->before);
	free(memory);
	free(m);
	return out;
}
