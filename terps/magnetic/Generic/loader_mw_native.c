/*
 * loader_mw_native.c -- load the Amiga and Atari ST releases of the
 * Magnetic Windows games from their disk images.
 *
 * The Amiga and Atari ST releases of the Collection, as images of their
 * four disks: .adf for the Amiga, .st or .msa for the ST. The two have the
 * same files, on differently numbered disks.
 *
 * The resource sets are those of the MS-DOS release (see loader_mw.c),
 * with other names: a game's set is the three files <name>.1 (the four
 * bytes with the offset of the directory), <name>.2 (the resources) and
 * <name>.3 (the directory). The first and the last are on disk One with
 * the program, and the second is on a disk of its own: guild.2 on Two,
 * corr.2 on Three and fish.2 on Four (on the ST fish.2 on Two, guild.2 on
 * Three and corr.2 on Four). So the disk with the .2 file stands for the
 * game, and disk One must be in the same folder. Disk One opens the first
 * of the games whose disk is in its folder, in the order of the program's
 * menu: The Guild of Thieves, Corruption, Fish!. The ST's Corruption disk
 * had no room for the game's code and index: they are in all.rsc on disk
 * One, with the program's own resources.
 *
 * There is no dictionary resource, and the code is not the interpreted
 * code of the MS-DOS release but a program for the 68000 with a GEMDOS
 * header (even on the Amiga), which is position independent. It becomes a
 * version 5 .mag file: the header as for version 4, then the program's text
 * and data segments and room for its bss, then text and index.
 *
 * The code of the two releases is the same but for the question about a
 * word from the manual, which the Amiga one has had taken out. emu.c
 * takes it out of the ST one.
 *
 * Wonderland (version 1.27) is on four disks too, on both machines. Its
 * set is called all and has five parts: all.1 (the four bytes) and all.5
 * (the directory) on disk One, and all.2, all.3 and all.4 on disks Two,
 * Three and Four. The game's text is in a second set, more1: more1.1 and
 * more1.3 on disk One and more1.2, of which each of the other disks has
 * a copy. The map's tables and tiles are in more1 as well, and the
 * hotspots of the pictures in all, as in the MS-DOS release; both come out
 * the same as there. Any of the four disks opens the game, and all four
 * must be in the same folder; when the folder holds several copies of a
 * disk, the one whose name is most like that of the opened image is used.
 * This game asks for a word from the manual on both machines, once the
 * score passes 100, and emu.c takes that out as well.
 */

#include <ctype.h>
#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "loader_internal.h"
#include "loader_mw.h"
#include "amiga_disk.h"
#include "st_disk.h"


static const struct mw_amiga_game
{
	const char *set;
	const struct mw_game *game;
} mw_amiga_games[] = {
	{ "all", &mw_games[0] },
	{ "corr", &mw_games[1] },
	{ "guild", &mw_games[2] },
	{ "fish", &mw_games[3] },
};
#define AMIGA_GAME_COUNT (sizeof(mw_amiga_games) / sizeof(mw_amiga_games[0]))

#define ADF_SIZE 901120
#define MAX_DISK_SIZE 2000000

struct name_search
{
	const char *name;
	int found;
};

static int match_name(void *context, const char *name, int is_folder, type32 size)
{
	struct name_search *search = context;
	const char *a = name, *b = search->name;

	(void)size;
	while (*a && tolower((unsigned char)*a) == *b)
		a++, b++;
	if (!*a && !*b && !is_folder)
		search->found = 1;
	return !search->found;
}

static int disk_has_file(const struct ldr_buf *disk, const char *name)
{
	struct name_search search;

	search.name = name;
	search.found = 0;
	if (amiga_disk_valid(disk->p, disk->len))
		amiga_disk_list(disk->p, disk->len, "", match_name, &search);
	else
		st_disk_list(disk->p, disk->len, "", match_name, &search);
	return search.found;
}

static type8 *disk_read(const struct ldr_buf *disk, const char *name, type32 *length)
{
	if (amiga_disk_valid(disk->p, disk->len))
		return amiga_disk_read(disk->p, disk->len, name, length);
	return st_disk_read(disk->p, disk->len, name, length);
}

static int is_disk_name(const char *path)
{
	return ldr_has_extension(path, "adf") || ldr_has_extension(path, "st") ||
		ldr_has_extension(path, "msa");
}

/* Reads a disk image: an Amiga .adf, or an Atari ST .st or .msa. */
static int read_disk(const char *path, struct ldr_buf *disk)
{
	struct stat st;
	int ok = 0;

	memset(disk, 0, sizeof(*disk));
	if (!is_disk_name(path) || stat(path, &st) || st.st_size > MAX_DISK_SIZE ||
		!ldr_append_file(disk, path))
	{
		ldr_buf_free(disk);
		return 0;
	}
	if (ldr_has_extension(path, "adf"))
		ok = disk->len == ADF_SIZE && amiga_disk_valid(disk->p, disk->len);
	else
	{
		size_t length;
		type8 *sectors = st_disk_unpack_msa(disk->p, disk->len, &length);

		if (sectors)
		{
			ldr_buf_free(disk);
			memset(disk, 0, sizeof(*disk));
			ldr_buf_add(disk, sectors, length);
			free(sectors);
		}
		ok = !disk->failed && st_disk_valid(disk->p, disk->len);
	}
	if (!ok)
		ldr_buf_free(disk);
	return ok;
}

/* Which game the disk at path holds the resources of, or 0. The disk is
   left in *disk if there is one. Each of the four disks of Wonderland
   counts as the game; disk One of the Collection, which is shared by its
   three games, does not: see collection_game_disk(). */
static const struct mw_amiga_game *mw_amiga_game_of(const char *path, struct ldr_buf *disk)
{
	char name[16];
	size_t i;

	if (!read_disk(path, disk))
		return 0;
	for (i = 0; i < AMIGA_GAME_COUNT; i++)
	{
		snprintf(name, sizeof(name), "%s.2", mw_amiga_games[i].set);
		if (disk_has_file(disk, name))
			return &mw_amiga_games[i];
	}
	if (!disk_has_file(disk, "fish.3") && (disk_has_file(disk, "all.5") ||
		disk_has_file(disk, "all.3") || disk_has_file(disk, "all.4")))
		return &mw_amiga_games[0];
	ldr_buf_free(disk);
	return 0;
}

static int add_disk_file(struct ldr_buf *out, const struct ldr_buf *disk,
	const char *set, int part)
{
	char name[16];
	type8 *data;
	type32 length;

	snprintf(name, sizeof(name), "%s.%d", set, part);
	if (!(data = disk_read(disk, name, &length)))
		return 0;
	ldr_buf_add(out, data, length);
	free(data);
	return 1;
}

/* A set of one file. */
static int rset_from_disk(const struct ldr_buf *disk, const char *name, struct rset *r)
{
	struct ldr_buf b = {0, 0, 0, 0};
	type8 *data;
	type32 length;

	if (!(data = disk_read(disk, name, &length)))
		return 0;
	ldr_buf_add(&b, data, length);
	free(data);
	return mw_rset_parse(&b, r);
}

/* A part of a game: from its own set or, failing that, from the program's
   (the Atari ST disks keep the code and index of Corruption there, for
   want of room on its own disk). size is 0 for any. */
static const type8 *game_part(const struct rset *r, const struct rset *shell,
	const char *name, type32 size, type32 *length)
{
	int i;

	for (i = 0; i < 2; i++)
	{
		const struct rset *set = i ? shell : r;
		const struct rsc_entry *e = set ? mw_rset_find(set, name, 4) : 0;

		if (e && (!size || e->length == size))
		{
			*length = e->length;
			return set->data + e->offset;
		}
	}
	return 0;
}

/* The version 5 .mag: see above. */
static int build_native_mag(const struct rset *r, const struct rset *shell,
	const struct mw_game *g, struct ldr_buf *out, char *err, size_t err_size)
{
	type32 code_length = 0;
	const type8 *program = game_part(r, shell, g->code, 0, &code_length);
	type32 text_size = 0, index_size = 0;
	const type8 *text = game_part(r, shell, g->text, 0, &text_size);
	const type8 *index = game_part(r, shell, g->index, 0, &index_size);
	type8 header[42];
	struct ms_mag_header h = {0};
	type32 image, bss;

	if (!program || !text || !index || code_length < 0x1C ||
		text_size + index_size <= g->string_split)
	{
		ldr_set_error(err, err_size, "This is not the %s the loader knows", g->title);
		return 0;
	}
	image = be32(program + 2) + be32(program + 6);
	bss = be32(program + 10);
	/* It must be a program that needs no relocation. */
	if (be16(program) != 0x601A || image < be32(program + 2) ||
		image > code_length - 0x1C || bss > 0x100000 ||
		(be32(program + 14) <= code_length - 0x1C - image &&
		 code_length - 0x1C - image - be32(program + 14) >= 4 &&
		 be32(program + 0x1C + image + be32(program + 14)) != 0))
	{
		ldr_set_error(err, err_size, "The code of %s is not a program this can run", g->title);
		return 0;
	}

	h.version = 5;
	h.total = 42 + image + bss + text_size + index_size;
	h.code = image + bss;
	h.string1 = g->string_split;
	h.string2 = text_size + index_size - g->string_split;
	h.decode = text_size;
	ms_put_mag_header(header, &h);

	ldr_buf_add(out, header, 42);
	ldr_buf_add(out, program + 0x1C, image);
	ldr_buf_add_zeros(out, bss);
	ldr_buf_add(out, text, text_size);
	ldr_buf_add(out, index, index_size);
	if (out->failed)
	{
		ldr_set_error(err, err_size, "Out of memory");
		return 0;
	}
	return 1;
}

static void keep(struct ldr_buf *b, type8 **data, type32 *size)
{
	if (!b->failed && b->len)
	{
		*data = b->p;
		*size = b->len;
	}
	else
		ldr_buf_free(b);
}

/* How alike two file names are: the disks of one set are named the same
   but for the number. */
static size_t name_likeness(const char *a, const char *b)
{
	size_t la = strlen(a), lb = strlen(b), n = 0, m = 0;

	while (n < la && n < lb && a[n] == b[n])
		n++;
	while (m < la - n && m < lb - n && a[la - 1 - m] == b[lb - 1 - m])
		m++;
	return n + m;
}

/* Finds, among the disk images in the folder of path, one with each of
   the count files in names. If several have a file, takes the one whose
   name is most like path's, since a folder may hold more than one copy of
   a game. Returns 1 if all were found, with the disks in out; else they
   are freed. */
static int find_disks(const char *path, const char *const *names, int count,
	struct ldr_buf *out)
{
	static const char *const kinds[3] = { "adf", "st", "msa" };
	size_t best[4] = {0, 0, 0, 0}, files, i;
	int have[4] = {0, 0, 0, 0}, is_dir, kind, n, all = 1;
	char *dir = ldr_folder_of(path, &is_dir), **list = 0;
	const char *base = ldr_base_name(path);

	for (kind = 0; dir && kind < 3; kind++)
	{
		files = ldr_list_files(dir, kinds[kind], &list);
		for (i = 0; i < files; i++)
		{
			struct ldr_buf disk;
			size_t likeness = name_likeness(base, ldr_base_name(list[i])) + 1;
			int wanted = 0;

			for (n = 0; n < count; n++)
				if (likeness > best[n])
					wanted = 1;
			if (!wanted || !read_disk(list[i], &disk))
				continue;
			wanted = 0;
			for (n = 0; n < count; n++)
			{
				if (likeness <= best[n] || !disk_has_file(&disk, names[n]))
					continue;
				if (have[n])
					ldr_buf_free(&out[n]);
				memset(&out[n], 0, sizeof(out[n]));
				ldr_buf_add(&out[n], disk.p, disk.len);
				have[n] = !out[n].failed;
				best[n] = likeness;
			}
			ldr_buf_free(&disk);
		}
		ldr_free_list(list, files);
		list = 0;
	}
	free(dir);
	for (n = 0; n < count; n++)
		if (!have[n])
			all = 0;
	for (n = 0; n < count && !all; n++)
		if (have[n])
			ldr_buf_free(&out[n]);
	return all;
}

/* For disk One of the Collection, which has the program and belongs to
   all three games: the path of the disk of a game in the same folder, to
   be freed, or 0. It is that of the first game on the program's menu that
   is there, The Guild of Thieves, then Corruption, then Fish!; of several
   copies, the one named most like path. 0 as well if path is no such
   disk. */
static char *collection_game_disk(const char *path)
{
	static const char *const kinds[3] = { "adf", "st", "msa" };
	static const char *const wanted[3] = { "guild.2", "corr.2", "fish.2" };
	struct ldr_buf disk;
	char *found[3] = {0, 0, 0}, *dir, **list = 0, *result = 0;
	size_t best[3] = {0, 0, 0}, files, i;
	const char *base = ldr_base_name(path);
	int is_dir, kind, n;

	if (!read_disk(path, &disk))
		return 0;
	n = disk_has_file(&disk, "fish.3") && !disk_has_file(&disk, "fish.2") &&
		!disk_has_file(&disk, "guild.2") && !disk_has_file(&disk, "corr.2");
	ldr_buf_free(&disk);
	if (!n)
		return 0;

	dir = ldr_folder_of(path, &is_dir);
	for (kind = 0; dir && kind < 3; kind++)
	{
		files = ldr_list_files(dir, kinds[kind], &list);
		for (i = 0; i < files; i++)
		{
			size_t likeness = name_likeness(base, ldr_base_name(list[i])) + 1;

			if ((likeness <= best[0] && likeness <= best[1] && likeness <= best[2]) ||
				!read_disk(list[i], &disk))
				continue;
			for (n = 0; n < 3; n++)
			{
				char *copy;

				if (likeness <= best[n] || !disk_has_file(&disk, wanted[n]) ||
					!(copy = malloc(strlen(list[i]) + 1)))
					continue;
				strcpy(copy, list[i]);
				free(found[n]);
				found[n] = copy;
				best[n] = likeness;
			}
			ldr_buf_free(&disk);
		}
		ldr_free_list(list, files);
		list = 0;
	}
	free(dir);
	for (n = 0; n < 3; n++)
	{
		if (!result)
			result = found[n];
		else
			free(found[n]);
	}
	return result;
}

static int mw_amiga_load(const char *path, struct ms_loaded_game *game,
	char *err, size_t err_size)
{
	struct ldr_buf disk, others[4], set = {0, 0, 0, 0}, more = {0, 0, 0, 0};
	struct ldr_buf mag = {0, 0, 0, 0}, gfx = {0, 0, 0, 0}, hnt = {0, 0, 0, 0};
	struct ldr_buf hot = {0, 0, 0, 0}, map = {0, 0, 0, 0};
	struct ldr_buf snd = {0, 0, 0, 0};
	const struct mw_amiga_game *ag;
	const struct ldr_buf *one = &others[0], *two = &disk;
	struct rset r, shell;
	char name[16];
	const char *names[4];
	int have_shell, wonderland, count, i, ok;

	if (!(ag = mw_amiga_game_of(path, &disk)))
	{
		/* The Collection's program disk on its own is no game. */
		if (read_disk(path, &disk))
		{
			int collection = disk_has_file(&disk, "fish.3");

			ldr_buf_free(&disk);
			if (collection)
			{
				/* It opens the first of the games in its folder. */
				char *other = collection_game_disk(path);

				if (other)
				{
					int result = mw_amiga_load(other, game, err, err_size);

					free(other);
					return result;
				}
				ldr_set_error(err, err_size, "This is the program disk of the "
					"Magnetic Scrolls Collection. The image of the disk of a "
					"game, Two, Three or Four, must be in the same folder");
				return 0;
			}
		}
		return -1;
	}
	wonderland = ag->game == &mw_games[0];

	/* Disk One is the one with the set's directory. Wonderland's
	   resources go on over disks Three and Four, and the disk opened may
	   be any of the four, so disk Two is looked for as well. */
	if (wonderland)
	{
		names[0] = "all.5";
		names[1] = "all.3";
		names[2] = "all.4";
		names[3] = "all.2";
		count = 4;
		two = &others[3];
	}
	else
	{
		snprintf(name, sizeof(name), "%s.3", ag->set);
		names[0] = name;
		count = 1;
	}
	if (!find_disks(path, names, count, others))
	{
		ldr_buf_free(&disk);
		ldr_set_error(err, err_size, wonderland ?
			"The images of all four disks of Wonderland must be in the same folder" :
			"The image of disk One of the Magnetic Scrolls Collection must be "
			"in the same folder");
		return 0;
	}

	if (wonderland)
		ok = add_disk_file(&set, one, "all", 1) && add_disk_file(&set, two, "all", 2) &&
			add_disk_file(&set, &others[1], "all", 3) &&
			add_disk_file(&set, &others[2], "all", 4) &&
			add_disk_file(&set, one, "all", 5);
	else
		ok = add_disk_file(&set, one, ag->set, 1) && add_disk_file(&set, &disk, ag->set, 2) &&
			add_disk_file(&set, one, ag->set, 3);
	if (!ok || !mw_rset_parse(&set, &r))
	{
		ldr_buf_free(&set);
		ldr_buf_free(&disk);
		for (i = 0; i < count; i++)
			ldr_buf_free(&others[i]);
		ldr_set_error(err, err_size, "Can't read the files of the set %s from the disks",
			ag->set);
		return 0;
	}

	/* The program's own resources: for Wonderland the set more1, which
	   has the game's text. */
	if (wonderland)
		have_shell = add_disk_file(&more, one, "more1", 1) &&
			add_disk_file(&more, two, "more1", 2) &&
			add_disk_file(&more, one, "more1", 3) && mw_rset_parse(&more, &shell);
	else
		have_shell = rset_from_disk(one, "all.rsc", &shell);
	if (wonderland && !have_shell)
		ldr_buf_free(&more);
	ldr_buf_free(&disk);
	for (i = 0; i < count; i++)
		ldr_buf_free(&others[i]);

	if (!build_native_mag(&r, have_shell ? &shell : 0, ag->game, &mag, err, err_size))
	{
		ldr_buf_free(&mag);
		mw_rset_free(&r);
		if (have_shell)
			mw_rset_free(&shell);
		return 0;
	}
	mw_build_gfx(&r, &gfx);
	mw_build_hotspots(&r, &hot);
	/* Wonderland's map is with the program, in more1. */
	mw_build_map(&r, &map);
	if (!map.len && have_shell)
		mw_build_map(&shell, &map);
	/* The hints are with the program. */
	if (!mw_hints_from_set(&r, &hnt) && have_shell)
		mw_hints_from_set(&shell, &hnt);
	mw_build_snd(&r, &snd);
	if (!snd.len && have_shell)
		mw_build_snd(&shell, &snd);
	if (have_shell)
		mw_rset_free(&shell);
	mw_rset_free(&r);

	game->mag = mag.p;
	game->mag_size = mag.len;
	keep(&gfx, &game->gfx, &game->gfx_size);
	keep(&hnt, &game->hnt, &game->hnt_size);
	keep(&hot, &game->hot, &game->hot_size);
	keep(&map, &game->map, &game->map_size);
	keep(&snd, &game->snd, &game->snd_size);
	game->title = ag->game->title;
	game->ifid = ag->game->ifid;
	return 1;
}

static int mw_amiga_identify(const char *path, char *ifid, size_t ifid_size,
	char *game_path, size_t game_path_size, const char **title)
{
	struct ldr_buf disk;
	const struct mw_amiga_game *ag = mw_amiga_game_of(path, &disk);

	if (!ag)
	{
		/* Disk One of the Collection stands for the first of its games:
		   the library gets that game, with its own disk as its file. */
		char *other = collection_game_disk(path);
		int result = -1;

		if (other)
		{
			result = mw_amiga_identify(other, ifid, ifid_size, game_path,
				game_path_size, title);
			free(other);
		}
		return result;
	}
	ldr_buf_free(&disk);
	snprintf(ifid, ifid_size, "%s", ag->game->ifid);
	snprintf(game_path, game_path_size, "%s", path);
	if (title)
		*title = ag->game->title;
	return strlen(ag->game->ifid) < ifid_size && strlen(path) < game_path_size;
}

static int mw_amiga_name_matches(const char *path)
{
	return is_disk_name(path);
}

const struct ms_loader ms_loader_mw_amiga = {
	mw_amiga_name_matches, mw_amiga_load, mw_amiga_identify
};
