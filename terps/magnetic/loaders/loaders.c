/*
 * loaders.c -- the entry points of loaders.h that load a game: which
 * loader takes a file. What the loaders share is in loader_util.c and
 * loader_mapi.c; the lookups the front end makes during play in tables.c.
 */

#include <stdlib.h>
#include <string.h>

#include "loader_internal.h"

/* Every loader recognises its games by their contents and passes anything
   else on (see struct ms_loader), so the order is only the order in which
   they are tried. Two loaders do take the same files: 68k and cpc both
   claim .dsk, and tell a Mac image from a CPC one by its contents; the
   suite passes with this list reversed. */
static const struct ms_loader *const loaders[] = {
	&ms_loader_mw,
	&ms_loader_mw_amiga,
	&ms_loader_68k,
	&ms_loader_msdos,
	&ms_loader_c64, &ms_loader_cpc, &ms_loader_atari8, &ms_loader_apple2, &ms_loader_archimedes,
};

int ms_original_name_matches(const char *path)
{
	size_t i;

	for (i = 0; i < LDR_COUNT(loaders); i++)
		if (loaders[i]->name_matches(path))
			return 1;
	return 0;
}

int ms_load_original(const char *path, struct ms_loaded_game *game,
	char *err, size_t err_size)
{
	size_t i;

	for (i = 0; i < LDR_COUNT(loaders); i++)
	{
		int result;

		memset(game, 0, sizeof(*game));
		if ((result = loaders[i]->load(path, game, err, err_size)) >= 0)
			return result;
	}
	ldr_set_error(err, err_size, "No Magnetic Scrolls game found at %s", path);
	return 0;
}

int ms_identify_original(const char *path, char *ifid, size_t ifid_size,
	char *game_path, size_t game_path_size, const char **title)
{
	size_t i;

	for (i = 0; i < LDR_COUNT(loaders); i++)
	{
		int result = loaders[i]->identify(path, ifid, ifid_size, game_path,
			game_path_size, title);

		if (result >= 0)
			return result;
	}
	return 0;
}

int ms_identify_image(const void *data, size_t size, const char **ifid,
	const char **title)
{
	size_t i;

	for (i = 0; i < LDR_COUNT(loaders); i++)
		if (loaders[i]->image && loaders[i]->image(data, size, ifid, title))
			return 1;
	return 0;
}

void ms_free_loaded_game(struct ms_loaded_game *game)
{
	free(game->mag);
	free(game->gfx);
	free(game->hnt);
	free(game->snd);
	free(game->hot);
	free(game->map);
	free(game->title_screen.rgb);
	free(game->title_tune.disk);
	memset(game, 0, sizeof(*game));
}
