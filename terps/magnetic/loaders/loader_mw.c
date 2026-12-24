/*
 * loader_mw.c -- load the MS-DOS Magnetic Windows games from their resource
 * files: Wonderland and the Magnetic Scrolls Collection Volume 1.
 *
 * A game is a set of files named after numbers: ONE, TWO.RSC, THREE.RSC ...
 * for Wonderland, CONE.RSC, CTWO.RSC ... for Corruption, with F for Fish!,
 * G for Guild of Thieves and S for the Collection's shell. Joined in order
 * they are a resource set: see loader_mw_rset.c.
 *
 * The game's code, text, text index and dictionary are type 4 resources.
 * They become a .mag file as XtractMW (David Kinder, Stefan Jokisch and
 * Niclas Karlsson) builds it. The pictures, hints, map and music are built
 * in loader_mw_media.c.
 *
 * Wonderland's folder also has TITLE.VGA, the picture GAME.EXE shows before
 * the game (TITLE.EGA for EGA, left out): width and height (320, 200) as
 * big-endian u16s, a byte 0xff, a palette of 256 RGB triples of 8 bits and
 * the pixels, one byte each, row by row. GAME.EXE plays the tune t-madt
 * under it, once.
 *
 * The Amiga and Atari ST releases hold the same sets on their disks; their
 * loader is in loader_mw_native.c.
 */

#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "loader_mw.h"

/* Games */

/* From XtractMW. */
const struct mw_game mw_games[MW_GAMES] = {
	[MW_WONDERLAND] = { LDR_WONDERLAND, "code", "text", "index", "wtab",
	  0x1523C, 0x13C2C, 0x103A, 0x2FA0, 0x10000, 0x3900, 0x75F2, 0x6778 },
	[MW_CORRUPTION] = { LDR_CORRUPTION, "ccode", "ctext", "cindex", "cwtab",
	  0x12560, 0x161C3, 0xF4C, 0x1D88, 0x10000, 0x2500, 0x6624, 0 },
	[MW_GUILD] = { LDR_GUILD, "gcode", "gtext", "gindex", "gwtab",
	  0x107F8, 0xF394, 0xDA0, 0x2070, 0xE000, 0x3400, 0x6528, 0 },
	[MW_FISH] = { LDR_FISH, "fcode", "ftext", "findex", "fwtab",
	  0x124C4, 0x14E17, 0xE48, 0x2098, 0x10000, 0x2A00, 0x583A, 0 },
};

static const struct rsc_entry *find_sized(const struct rset *r, const char *name, type32 size)
{
	const struct rsc_entry *e = mw_rset_find(r, name, 4);

	return (e && e->length == size) ? e : 0;
}

static const struct mw_game *identify(const struct rset *r, const struct rsc_entry **parts)
{
	type32 i;

	for (i = 0; i < LDR_COUNT(mw_games); i++)
	{
		const struct mw_game *g = &mw_games[i];

		parts[0] = find_sized(r, g->code, g->code_size);
		parts[1] = find_sized(r, g->text, g->text_size);
		parts[2] = find_sized(r, g->index, g->index_size);
		parts[3] = find_sized(r, g->dict, g->dict_size);
		if (parts[0] && parts[1] && parts[2] && parts[3])
			return g;
	}
	return 0;
}

/* The .mag layout: header, code, text (split in two string sections at
   string_split, the second continuing into the index, whose start is the
   decoding table), dictionary. */
static int build_mag(const struct rset *r, const struct mw_game *g,
	const struct rsc_entry **parts, struct ldr_buf *out)
{
	type8 header[MS_MAG_HEADER_SIZE];
	struct ms_mag_header h = {0};
	type32 code_start;

	h.version = 4;
	h.total = MS_MAG_HEADER_SIZE + g->code_size + g->text_size + g->index_size + g->dict_size;
	h.code = g->code_size;
	h.string1 = g->string_split;
	h.string2 = g->text_size + g->index_size - g->string_split;
	h.dict = g->dict_size;
	h.decode = g->text_size;
	h.undo_size = g->undo_size;
	h.undo_pc = g->undo_pc;
	ms_put_mag_header(header, &h);

	ldr_buf_add(out, header, MS_MAG_HEADER_SIZE);
	code_start = out->len;
	ldr_buf_add(out, r->data + parts[0]->offset, g->code_size);
	ldr_buf_add(out, r->data + parts[1]->offset, g->text_size);
	ldr_buf_add(out, r->data + parts[2]->offset, g->index_size);
	ldr_buf_add(out, r->data + parts[3]->offset, g->dict_size);
	if (out->failed)
		return 0;

	/* Skip the password check by returning from it straight away (rts),
	   if the code there is what XtractMW expects. */
	if (g->protection)
	{
		struct ldr_patch rts = { 0, 2, { 0xA6, 0x2C }, { 0x4E, 0x75 }, 0 };

		rts.at = g->protection;
		ldr_apply_patch(out->p + code_start, g->code_size, &rts);
	}
	return 1;
}

/* Entry points */

/* BOOT.RSC and USER.RSC are the program's own resources, outside the
   numbered sets: one of each beside Wonderland's set, and one BOOT.RSC
   for the three games of the Collection. They stand for the game, or the
   first game, in their folder. */
static int is_program_resource(const char *base)
{
	static const char *const names[] = { "BOOT.RSC", "USER.RSC" };
	size_t i;

	for (i = 0; i < LDR_COUNT(names); i++)
		if (ms_same_name(base, strlen(base), names[i], strlen(names[i])))
			return 1;
	return 0;
}

static int mw_name_matches(const char *path)
{
	char prefix[8];
	int number;
	const char *base = ldr_base_name(path);

	return mw_parse_set_name(base, prefix, &number) || is_program_resource(base);
}

/* For a folder, picks the one set in it that holds a game. Returns -1 if
   there is none. With several, as in the Collection, it is an error,
   unless first is set: then it is the first on the program's menu, The
   Guild of Thieves (G), Corruption (C), Fish! (F). */
static int prefix_for_folder(const char *dir, char *prefix, int first,
	char *err, size_t err_size)
{
	DIR *d;
	struct dirent *de;
	char found[8][8];
	int count = 0, i;

	if (!(d = opendir(dir)))
		return -1;
	while ((de = readdir(d)) && count < 8)
	{
		char p[8];
		int n, dup = 0;

		/* The shell (S) of the Collection has no game of its own. */
		if (!mw_parse_set_name(de->d_name, p, &n) || n != 1 || !strcmp(p, "S"))
			continue;
		for (i = 0; i < count; i++)
			dup |= !strcmp(found[i], p);
		if (!dup)
			strcpy(found[count++], p);
	}
	closedir(d);
	if (count == 1)
	{
		strcpy(prefix, found[0]);
		return 1;
	}
	if (!count)
		return -1;
	if (first)
	{
		static const char *const order[3] = { "G", "C", "F" };
		int k;

		for (k = 0; k < 3; k++)
			for (i = 0; i < count; i++)
				if (!strcmp(found[i], order[k]))
				{
					strcpy(prefix, found[i]);
					return 1;
				}
		strcpy(prefix, found[0]);
		return 1;
	}
	ldr_set_error(err, err_size, "%s holds more than one game; open one of its .RSC files", dir);
	return 0;
}

/* Works out the folder and set prefix that path belongs to. Returns 1 with
   a malloc'ed folder path in *dir, 0 with err set, or -1 if path is not
   part of a Magnetic Windows game. */
static int resolve_set(const char *path, char **dir, char *prefix, char *err, size_t err_size)
{
	int is_dir, number, result = 1;

	if (!(*dir = ldr_folder_of(path, &is_dir)))
		return -1;
	if (is_dir)
		result = prefix_for_folder(path, prefix, 0, err, err_size);
	else if (is_program_resource(ldr_base_name(path)))
		result = prefix_for_folder(*dir, prefix, 1, err, err_size);
	else if (!mw_parse_set_name(ldr_base_name(path), prefix, &number))
		result = -1;
	if (result != 1)
	{
		free(*dir);
		*dir = 0;
	}
	return result;
}

static int is_title_vga(const char *name, const void *context)
{
	(void)context;
	return !strcasecmp(name, "TITLE.VGA");
}

/* Reads the title picture of TITLE.VGA in dir, if there is one, into
   title: as RGB with each row twice, since the struct's pixels are as
   wide as two rows are high and VGA's 320x200 ones are about square. */
static void read_title(const char *dir, struct ms_title_screen *title)
{
	enum { WIDTH = 320, HEIGHT = 200, HEADER = 5, PALETTE = 768 };
	struct ldr_buf b = LDR_BUF_INIT;
	char *path = ldr_find_file(dir, is_title_vga, 0);
	unsigned int *rgb;
	size_t x, y;

	if (!path)
		return;
	if (!ldr_read_file(path, HEADER + PALETTE + WIDTH * HEIGHT,
			HEADER + PALETTE + WIDTH * HEIGHT, &b) ||
		be16(b.p) != WIDTH || be16(b.p + 2) != HEIGHT ||
		!(rgb = malloc(sizeof(*rgb) * WIDTH * HEIGHT * 2)))
	{
		ldr_buf_free(&b);
		free(path);
		return;
	}
	for (y = 0; y < HEIGHT; y++)
		for (x = 0; x < WIDTH; x++)
		{
			const type8 *c = b.p + HEADER + 3 * b.p[HEADER + PALETTE + y * WIDTH + x];
			unsigned int color = (unsigned int)c[0] << 16 | (unsigned int)c[1] << 8 | c[2];

			rgb[(2 * y) * WIDTH + x] = color;
			rgb[(2 * y + 1) * WIDTH + x] = color;
		}
	title->rgb = rgb;
	title->width = WIDTH;
	title->height = 2 * HEIGHT;
	ldr_buf_free(&b);
	free(path);
}

static int mw_load(const char *path, struct ms_loaded_game *game,
	char *err, size_t err_size)
{
	struct rset r, shell;
	struct ldr_buf mag = LDR_BUF_INIT;
	const struct rsc_entry *parts[4];
	const struct mw_game *g;
	char *dir, prefix[8];
	int result, have_shell;

	if ((result = resolve_set(path, &dir, prefix, err, err_size)) != 1)
		return result;
	if (!mw_rset_load(dir, prefix, &r, err, err_size))
	{
		free(dir);
		return 0;
	}
	if (!(g = identify(&r, parts)))
	{
		ldr_set_error(err, err_size, "Unknown Magnetic Windows game (resource set %s)",
			prefix[0] ? prefix : "without prefix");
		mw_rset_free(&r);
		free(dir);
		return 0;
	}
	if (!build_mag(&r, g, parts, &mag))
	{
		ldr_error_memory(err, err_size);
		ldr_buf_free(&mag);
		mw_rset_free(&r);
		free(dir);
		return 0;
	}
	/* The Collection keeps its hints in the shell. */
	have_shell = prefix[0] && mw_rset_load(dir, "S", &shell, 0, 0);
	mw_build_all(&r, have_shell ? &shell : 0, game);
	if (have_shell)
		mw_rset_free(&shell);
	mw_rset_free(&r);
	read_title(dir, &game->title_screen);
	free(dir);
	/* Only Wonderland has a title and music. */
	if (game->title_screen.rgb && game->snd)
		game->title_tune.name = "t-madt";

	ldr_set_game(game, &mag, 0, 0, g->title, g->ifid);
	return 1;
}

static int mw_identify(const char *path, char *ifid, size_t ifid_size,
	char *game_path, size_t game_path_size, const char **title)
{
	struct rset r;
	const struct rsc_entry *parts[4];
	const struct mw_game *g;
	char *dir, *two, prefix[8];
	int ok = 0, result;

	if ((result = resolve_set(path, &dir, prefix, 0, 0)) != 1)
		return result;
	if (mw_rset_load(dir, prefix, &r, 0, 0))
	{
		if ((g = identify(&r, parts)) && (two = mw_find_member(dir, prefix, 1)))
		{
			ok = ldr_report_identity(ifid, ifid_size, game_path, game_path_size,
				title, g->ifid, g->title, two);
			free(two);
		}
		mw_rset_free(&r);
	}
	free(dir);
	return ok;
}

const struct ms_loader ms_loader_mw = { mw_name_matches, mw_load, mw_identify, 0 };
