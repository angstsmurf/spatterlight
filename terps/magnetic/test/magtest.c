/*
 * magtest.c -- headless test driver for the Magnetic Scrolls emulator.
 *
 * Links the interpreter and the loaders with stub front-end callbacks.
 *
 *   magtest [options] game.mag [game.gfx [game.hnt]]
 *   magtest [options] --orig PATH      original media (see loaders/loaders.h)
 *
 * Options:
 *   --gfxcheck   decode every picture in the graphics file, run each
 *                animation to the end, print one line per picture with
 *                hashes of the pixels, palette and every animation frame.
 *   --hints      print the hint tree.
 *   --dump DIR   with --orig: write the extracted game.mag/.gfx/.hnt/.snd
 *                to DIR.
 *   --identify PATH  print the IFID and game file of original media.
 *   --mem        read the files into memory and load them with ms_init_mem().
 *   --exits      print an "[exits ROOM: n e ...]" line whenever a Magnetic
 *                Windows game reports the exits of the room, and a
 *                "[window N]" line when it asks for a window.
 *   --hotspots   with --orig: for every picture with hotspots, look up a
 *                grid of points and print how many land on each thing;
 *                then list the tables of the map with a checksum of each.
 *   --items      before each input line, print the lists of things carried,
 *                worn and in the room that have changed, as
 *                "[carried: 164=pear ...]", and the number of rooms the
 *                game has marked as visited when it changes.
 *   --gfx-off    leave a Magnetic Windows game's graphics off at the start,
 *                as the interpreter that recorded Scripts/ *.rec did; those
 *                scripts type GRAPHICS themselves.
 *
 * Without --gfxcheck/--hints the game runs with a fixed random seed, or the
 * one given with --seed N. Input lines come from stdin; a line "#seed N"
 * reseeds, a line "#undo" takes back a turn, and other '#' lines are
 * ignored. Game text goes to stdout; every ms_showpic() call prints a
 * "[pic NAME]" line so picture changes show up in transcript diffs.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "defs.h"
#include "emu_internal.h"
#include "loaders.h"

extern struct ms_hint *hints;
type32 rand_emu(void);
extern type8 ms_graphics_at_start;
type8 *ms_extract2(type8s *name, type16 *w, type16 *h, type16 *pal,
                   type8 *is_anim);

static type8 *save_slot = NULL;
static type16 save_size = 0;
static int print_pics = 1;

type8 ms_load_file(type8s *name, type8 *ptr, type16 size)
{
	(void)name;
	if (!save_slot || save_size != size)
		return 1;
	memcpy(ptr, save_slot, size);
	return 0;
}

type8 ms_save_file(type8s *name, type8 *ptr, type16 size)
{
	(void)name;
	free(save_slot);
	save_slot = malloc(size);
	if (!save_slot)
		return 1;
	memcpy(save_slot, ptr, size);
	save_size = size;
	return 0;
}

void ms_statuschar(type8 c) { (void)c; }
void ms_flush(void) { fflush(stdout); }

void ms_putchar(type8 c)
{
	if (c == 8)
		fputs("\b", stdout);
	else
		putchar(c);
}

static int print_items;
static void show_items(void);

type8 ms_getchar(type8 trans)
{
	static char buf[512];
	static size_t pos = 0, len = 0;

	(void)trans;
	while (pos >= len)
	{
		if (print_items)
			show_items();
		if (!fgets(buf, sizeof(buf) - 1, stdin))
		{
			ms_stop();
			return 1;
		}
		len = strlen(buf);
		while (len && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
			buf[--len] = 0;
		if (buf[0] == '#')
		{
			/* Scripts/ *.rec put the seed on the line after "#seed". */
			unsigned long seed;
			char next[64];
			if (sscanf(buf, "#seed %lu", &seed) == 1 ||
			    (!strcmp(buf, "#seed") && fgets(next, sizeof(next), stdin) &&
			     sscanf(next, "%lu", &seed) == 1))
			{
				/* The interpreter that recorded Scripts/ *.rec seeded
				   before the input call stirred the generator; ours
				   stirs first and then asks for input. One step makes
				   up the difference, and with it the recorded random
				   events repeat (Fish's cabinet combination, say). */
				ms_seed((type32)seed);
				rand_emu();
			}
			else if (trans && !strcmp(buf, "#undo"))
			{
				len = pos = 0;
				puts("#undo");
				return 0;
			}
			len = 0;
			continue;
		}
		buf[len++] = '\n';
		buf[len] = 0;
		pos = 0;
		fputs(buf, stdout);
	}
	return (type8)buf[pos++];
}

void ms_showpic(type32 c, type8 mode)
{
	if (!print_pics || mode == 0)
		return;
	if (ms_is_magwin())
		printf("[pic %.8s]\n", (char *)(emu_game.code + c));
	else
		printf("[pic %u]\n", (unsigned)c);
}

void ms_fatal(type8s *txt)
{
	fprintf(stderr, "Fatal error: %s\n", txt);
	exit(1);
}

type8 ms_showhints(struct ms_hint *h)
{
	(void)h;
	printf("[hints]\n");
	return 1;
}

static int print_exits;
static type8 current_room;

void ms_exits(const type8 *exits, type8 count, type8 room)
{
	static const char *const names[MS_DIR_COUNT] = {
		"n", "ne", "e", "se", "s", "sw", "w", "nw", "u", "d", "in", "out"
	};
	int i;

	current_room = room;
	if (!print_exits)
		return;
	printf("[exits %u:", room);
	for (i = 0; i < count; i++)
		if (exits[2 * i] < MS_DIR_COUNT)
			printf(" %s>%u", names[exits[2 * i]], exits[2 * i + 1]);
		else
			printf(" ?%u>%u", exits[2 * i], exits[2 * i + 1]);
	printf("]\n");
}

type8 ms_openwindow(type8 window)
{
	if (!print_exits)
		return 0;
	printf("[window %u]\n", window);
	return 1;
}

void ms_itemschanged(type8 window)
{
	(void)window;
}

/* Before each input line, print the item lists that have changed. */
static void show_items(void)
{
	static const char *const titles[3] = {"carried", "worn", "room"};
	static char last[3][2048];
	type16 items[64];
	int list;

	for (list = 0; list < 3; list++)
	{
		char line[2048], name[64], icon[16];
		size_t used = 0;
		type16 i, count = ms_items((type8)list, items, 64);

		line[0] = 0;
		for (i = 0; i < count && used + 80 < sizeof(line); i++)
		{
			if (!ms_item_name(items[i], name, sizeof(name)))
				strcpy(name, "?");
			used += (size_t)snprintf(line + used, sizeof(line) - used,
			                         " %u=%s", items[i], name);
			if (ms_item_icon(items[i], icon, sizeof(icon)))
				used += (size_t)snprintf(line + used, sizeof(line) - used,
				                         " (%s)", icon);
		}
		if (strcmp(line, last[list]))
		{
			strcpy(last[list], line);
			printf("[%s:%s]\n", titles[list], line);
		}
	}

	/* The rooms the map would show: those the game has marked as seen. */
	{
		static int last_visited = 0;
		int room, visited = 0;

		for (room = 1; room < 256; room++)
			visited += ms_room_visited((type16)room);
		if (visited != last_visited)
		{
			last_visited = visited;
			printf("[visited: %d]\n", visited);
		}
	}
}

void ms_playmusic(type8 *midi_data, type32 length, type16 tempo)
{
	static int playing = 0;

	if (midi_data)
		printf("[music %u bytes, tempo %u]\n", (unsigned)length, (unsigned)tempo);
	else if (playing)
		printf("[music off]\n");
	playing = midi_data != NULL;
}

static type32 fnv(const type8 *p, type32 n, type32 h)
{
	type32 i;
	for (i = 0; i < n; i++)
		h = (h ^ p[i]) * 16777619u;
	return h;
}

/* Decode every picture named in the MaP2 header and run its animation. */
static int gfx_check(void)
{
	type16 pos;
	int pictures = 0, animated = 0, failures = 0;

	if (media_picture_version() == 1)
	{
		type32 pic, last = media_picture_count();

		for (pic = 0; pic < last; pic++)
		{
			type16 w, h, pal[16];
			type8 is_anim = 0, *pix = ms_extract(pic, &w, &h, pal, &is_anim);

			if (!pix)
				continue;
			pictures++;
			printf("%2u %3ux%-3u pic %08x", (unsigned)pic, w, h,
			       (unsigned)fnv((type8 *)pal, sizeof(pal),
			                     fnv(pix, (type32)w * h, 2166136261u)));
			if (ms_line_palettes())
				printf(" lines %08x",
				       (unsigned)fnv((type8 *)ms_line_palettes(),
				                     32 * (type32)h, 2166136261u));
			printf("\n");
		}
		printf("%d pictures\n", pictures);
		return pictures ? 0 : 1;
	}
	if (media_picture_version() != 2)
	{
		printf("gfxcheck: no graphics loaded\n");
		return 1;
	}
	for (pos = 0; pos < media_picture_count(); pos++)
	{
		type8s name[9];
		type16 w, h, pal[16];
		type8 is_anim = 0, *pix;
		type32 ph, fh = 2166136261u;
		int frames = 0, steps = 0;

		media_picture_name(pos, name);
		pix = ms_extract2(name, &w, &h, pal, &is_anim);
		pictures++;
		if (!pix)
		{
			printf("%-8s FAILED\n", name);
			failures++;
			continue;
		}
		ph = fnv(pix, (type32)w * h, 2166136261u);
		ph = fnv((type8 *)pal, sizeof(pal), ph);
		if (is_anim)
		{
			struct ms_position *positions;
			type16 count, i;

			animated++;
			while (ms_animate(&positions, &count) && steps < 5000)
			{
				steps++;
				for (i = 0; i < count; i++)
				{
					type16 fw, fhgt;
					type8 *mask = NULL, *f;

					f = ms_get_anim_frame(positions[i].number, &fw, &fhgt, &mask);
					fh = fnv((type8 *)&positions[i].x, 2, fh);
					fh = fnv((type8 *)&positions[i].y, 2, fh);
					if (f)
					{
						frames++;
						fh = fnv(f, (type32)fw * fhgt, fh);
						if (mask)
							fh = fnv(mask, (type32)fhgt * ((((fw - 1) / 8) + 2) & ~1), fh);
					}
				}
				if (ms_anim_is_repeating())
					break;
			}
		}
		printf("%-8s %3ux%-3u pic %08x", name, w, h, (unsigned)ph);
		if (is_anim)
			printf(" anim steps %d frames %d hash %08x", steps, frames,
			       (unsigned)fh);
		printf("\n");
	}
	printf("%d pictures, %d animated, %d failures\n", pictures, animated,
	       failures);
	return failures ? 1 : 0;
}

/* The hint array has no count (and is not zeroed), so walk it from the
   root block through the folder links. */
static void print_hint_block(int i, int depth, unsigned char *seen)
{
	const type8 *s;
	int j;

	if (i < 0 || i >= 260 || seen[i])
		return;
	seen[i] = 1;
	s = hints[i].content;
	for (j = 0; j < hints[i].elcount; j++)
	{
		printf("%*s%s\n", depth * 2, "", (const char *)s);
		if (hints[i].nodetype == 1 && j < MAX_HITEMS)
			print_hint_block(hints[i].links[j], depth + 1, seen);
		s += strlen((const char *)s) + 1;
	}
}

static void print_hints(void)
{
	unsigned char seen[260] = {0};

	if (!hints)
	{
		printf("no hints\n");
		return;
	}
	print_hint_block(0, 0, seen);
}

static type8 *read_file(const char *name, type32 *size)
{
	FILE *f;
	long n;
	type8 *p;

	*size = 0;
	if (!name || !(f = fopen(name, "rb")))
		return NULL;
	fseek(f, 0, SEEK_END);
	n = ftell(f);
	fseek(f, 0, SEEK_SET);
	p = malloc(n ? n : 1);
	if (p && fread(p, 1, n, f) != (size_t)n)
	{
		free(p);
		p = NULL;
	}
	fclose(f);
	if (p)
		*size = (type32)n;
	return p;
}

static int write_file(const char *dir, const char *name, const type8 *p,
                      type32 n)
{
	char path[1024];
	FILE *f;

	if (!p)
		return 0;
	snprintf(path, sizeof(path), "%s/%s", dir, name);
	if (!(f = fopen(path, "wb")) || fwrite(p, 1, n, f) != n)
	{
		fprintf(stderr, "can't write %s\n", path);
		return 1;
	}
	fclose(f);
	return 0;
}

/* The checksum of the map's tables and the title music. */
static type32 checksum(const type8 *p, type32 n)
{
	type32 i, sum = 0;

	for (i = 0; i < n; i++)
		sum = sum * 31 + p[i];
	return sum;
}

/* Writes the title of a game whose title is RGB to dir/name, a PPM. */
static int write_ppm(const char *dir, const char *name,
                     const struct ms_title_screen *title)
{
	char path[1024];
	FILE *f;
	type32 k, n = (type32)title->width * title->height;

	snprintf(path, sizeof(path), "%s/%s", dir, name);
	if (!(f = fopen(path, "wb")))
	{
		perror(path);
		return 1;
	}
	fprintf(f, "P6\n%u %u\n255\n", title->width, title->height);
	for (k = 0; k < n; k++)
	{
		unsigned int c = title->rgb[k];

		putc(c >> 16 & 0xff, f);
		putc(c >> 8 & 0xff, f);
		putc(c & 0xff, f);
	}
	fclose(f);
	return 0;
}

/* Lists the map's tables and tiles with their lengths and a checksum. */
static void map_check(const struct ms_loaded_game *game)
{
	type32 pos = 0;

	if (!game->map)
	{
		printf("map: none\n");
		return;
	}
	while (game->map_size - pos >= 12)
	{
		const type8 *rec = game->map + pos, *data;
		type32 len, sum;
		char name[9];

		memcpy(name, rec, 8);
		name[8] = 0;
		data = ms_map_table(game->map, game->map_size, name, &len);
		if (!data)
			break;
		sum = checksum(data, len);
		printf("map %s: %lu bytes, %08lx\n", name, (unsigned long)len,
		       (unsigned long)(sum & 0xffffffff));
		pos += 12 + ((type32)rec[8] << 24 | (type32)rec[9] << 16 |
		             (type32)rec[10] << 8 | rec[11]);
	}
}

/* Looks up every fourth point of each picture that has hotspots and prints
   the things found with the number of points on each, in order of first
   appearance. */
static void hotspot_check(const struct ms_loaded_game *game)
{
	type32 pos = 0;

	if (!game->hot)
	{
		printf("hotspots: none\n");
		return;
	}
	while (game->hot_size - pos >= 12)
	{
		const type8 *rec = game->hot + pos;
		char pic[9], names[64][40], name[40];
		int hits[64], count = 0, x, y, i;

		memcpy(pic, rec, 8);
		pic[8] = 0;
		for (y = 0; y < 200; y += 4)
			for (x = 0; x < 320; x += 4)
			{
				if (!ms_hotspot_at(game->hot, game->hot_size, pic, x, y, name, sizeof(name)))
					continue;
				for (i = 0; i < count && strcmp(names[i], name); i++)
					;
				if (i == count)
				{
					if (count == 64)
						continue;
					strcpy(names[count], name);
					hits[count++] = 0;
				}
				hits[i]++;
			}
		printf("%s:", pic);
		for (i = 0; i < count; i++)
			printf(" %s=%d", names[i], hits[i]);
		printf("\n");
		pos += 12 + ((type32)rec[8] << 24 | (type32)rec[9] << 16 | (type32)rec[10] << 8 | rec[11]);
	}
}

struct options
{
	const char *files[3], *orig, *dump;
	int gfxcheck, showhints, mem, hotspots;
	unsigned long seed;
};

/* Reads the options into o, and the ones that are about the front end's
   stubs into their statics. Returns -1 to go on, or the exit status: 2 for
   a usage error, and --identify's answer. */
static int parse_args(int argc, char **argv, struct options *o)
{
	int i, nfiles = 0;

	memset(o, 0, sizeof(*o));
	o->seed = 1234;
	for (i = 1; i < argc; i++)
	{
		if (!strcmp(argv[i], "--seed") && i + 1 < argc)
			o->seed = strtoul(argv[++i], NULL, 10);
		else if (!strcmp(argv[i], "--gfxcheck"))
			o->gfxcheck = 1;
		else if (!strcmp(argv[i], "--exits"))
			print_exits = 1;
		else if (!strcmp(argv[i], "--items"))
			print_items = 1;
		else if (!strcmp(argv[i], "--hotspots"))
			o->hotspots = 1;
		else if (!strcmp(argv[i], "--gfx-off"))
			ms_graphics_at_start = 0;
		else if (!strcmp(argv[i], "--mem"))
			o->mem = 1;
		else if (!strcmp(argv[i], "--hints"))
			o->showhints = 1;
		else if (!strcmp(argv[i], "--orig") && i + 1 < argc)
			o->orig = argv[++i];
		else if (!strcmp(argv[i], "--identify") && i + 1 < argc)
		{
			char ifid[32], path[1024];

			if (!ms_identify_original(argv[++i], ifid, sizeof(ifid), path, sizeof(path), 0))
			{
				printf("not identified\n");
				return 1;
			}
			printf("%s %s\n", ifid, path);
			return 0;
		}
		else if (!strcmp(argv[i], "--dump") && i + 1 < argc)
			o->dump = argv[++i];
		else if (nfiles < 3)
			o->files[nfiles++] = argv[i];
	}
	if (!o->orig && !o->files[0])
	{
		fprintf(stderr, "usage: magtest [--gfxcheck] [--hints] [--seed N] "
		        "(game.mag [gfx [hnt]] | --orig PATH [--dump DIR])\n");
		return 2;
	}
	return -1;
}

/* With --gfxcheck, prints checksums of the title picture and the title
   music of a game that has them; with --dump, writes them as title.ppm and
   title.wav. Returns nonzero if a file can't be written. */
static int title_check(const struct options *o, const struct ms_loaded_game *game)
{
	if (game->title_screen.rgb && (o->gfxcheck || o->dump))
	{
		type32 n = (type32)game->title_screen.width *
		           game->title_screen.height, k;
		type32 sum = 0;

		/* Like checksum(), of the pixels rather than their bytes. */
		for (k = 0; k < n; k++)
			sum = sum * 31 + game->title_screen.rgb[k];
		if (o->gfxcheck)
			printf("title %ux%u rgb %08lx\n", game->title_screen.width,
			       game->title_screen.height, (unsigned long)(sum & 0xffffffff));
		if (o->dump && write_ppm(o->dump, "title.ppm", &game->title_screen))
			return 1;
	}
	if (game->title_tune.disk && (o->gfxcheck || o->dump))
	{
		type32 length, repeat;
		type8 *wav = ms_title_music(&game->title_tune, &length, &repeat);
		int failed = 0;

		if (o->gfxcheck)
			printf("title music %u bytes, repeats from %u, %08lx\n",
			       length, repeat,
			       (unsigned long)(checksum(wav, length) & 0xffffffff));
		if (o->dump && wav && write_file(o->dump, "title.wav", wav, length))
			failed = 1;
		free(wav);
		if (failed)
			return 1;
	}
	return 0;
}

/* --orig: loads the original media, dumps and checks what --dump,
   --gfxcheck and --hotspots ask for, and starts the game unless it was
   --hotspots. Returns -1 to go on with *status set, or the exit status. */
static int init_from_original(const struct options *o, type8 *status)
{
	struct ms_loaded_game game;
	char err[256];

	if (!ms_load_original(o->orig, &game, err, sizeof(err)))
	{
		fprintf(stderr, "load failed: %s\n", err);
		return 1;
	}
	if (o->dump && (write_file(o->dump, "game.mag", game.mag, game.mag_size) ||
	                write_file(o->dump, "game.gfx", game.gfx, game.gfx_size) ||
	                write_file(o->dump, "game.hnt", game.hnt, game.hnt_size) ||
	                write_file(o->dump, "game.snd", game.snd, game.snd_size)))
		return 1;
	if (title_check(o, &game))
		return 1;
	if (o->hotspots)
	{
		hotspot_check(&game);
		map_check(&game);
		ms_free_loaded_game(&game);
		return 0;
	}
	*status = ms_init_mem(game.mag, game.mag_size, game.gfx, game.gfx_size,
	                      game.hnt, game.hnt_size, game.snd, game.snd_size);
	ms_free_loaded_game(&game);
	return -1;
}

/* --mem: reads the files given and starts the game from memory. */
static type8 init_from_memory(const struct options *o)
{
	type8 *b[3], status;
	type32 n[3];
	int i;

	for (i = 0; i < 3; i++)
		b[i] = read_file(o->files[i], &n[i]);
	status = ms_init_mem(b[0], n[0], b[1], n[1], b[2], n[2], NULL, 0);
	for (i = 0; i < 3; i++)
		free(b[i]);
	return status;
}

int main(int argc, char **argv)
{
	struct options o;
	type8 status;
	int rv;

	rv = parse_args(argc, argv, &o);
	if (rv >= 0)
		return rv;

	if (o.orig)
	{
		rv = init_from_original(&o, &status);
		if (rv >= 0)
			return rv;
	}
	else if (o.mem)
		status = init_from_memory(&o);
	else
		status = ms_init((type8s *)o.files[0], (type8s *)o.files[1],
		                 (type8s *)o.files[2], NULL);

	if (!status)
	{
		fprintf(stderr, "ms_init failed\n");
		return 1;
	}
	if (o.gfxcheck || o.showhints)
	{
		rv = 0;
		if (o.gfxcheck)
			rv = gfx_check();
		if (o.showhints)
			print_hints();
		ms_freemem();
		return rv;
	}

	ms_seed(o.seed);
	while (ms_rungame())
		;
	ms_freemem();
	free(save_slot);
	return 0;
}
