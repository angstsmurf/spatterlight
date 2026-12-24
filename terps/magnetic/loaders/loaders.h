/*
 * loaders.h -- build a Magnetic Scrolls game from original media.
 *
 * The emulator plays games in the .mag/.gfx/.hnt/.snd formats made by the
 * old extraction tools. The loaders here read the files the games shipped
 * as and build the same data in memory, to be passed to ms_init_mem().
 *
 * The releases they read are listed in the README; each loader's own
 * header says more.
 */

#ifndef MAGNETIC_LOADERS_H
#define MAGNETIC_LOADERS_H

#include <stddef.h>

#include "defs.h"

/* The title a game shows before it starts, if the game doesn't show it
   itself. */
struct ms_title_screen
{
	/* A picture of the graphics file, if has_picture is 1 */
	int has_picture;
	type32 picture;
	/* Or a title that is no picture of the graphics file, as the Amiga's,
	   which are HAM, or the CPC's, which are in two colours: 0x00RRGGBB per pixel, row by row, or 0. Each pixel is
	   as wide as two rows are high. */
	unsigned int *rgb;
	type16 width, height;
};

/* The music a game plays under its title. Either what ms_title_music()
   plays the Amiga's title music from: the disk and the path on it of the
   program that plays it, or 0. Or name, a tune of the game's music that
   ms_playtune() plays: MS-DOS Wonderland's GAME.EXE plays "t-madt" once
   under TITLE.VGA, and stops it when a key is pressed. Or neither. */
struct ms_title_tune
{
	type8 *disk;
	type32 disk_size;
	const char *program;
	const char *name;             /* static string, or 0 */
};

struct ms_loaded_game
{
	type8 *mag, *gfx, *hnt, *snd; /* any but mag may be 0 */
	type32 mag_size, gfx_size, hnt_size, snd_size;
	type8 *hot;                   /* hotspots of the pictures, or 0 */
	type32 hot_size;
	type8 *map;                   /* tables and tiles of the map, or 0 */
	type32 map_size;
	const char *title;            /* static string, e.g. "Wonderland" */
	const char *ifid;             /* static string, e.g. "MAGNETIC-7" */
	struct ms_title_screen title_screen;
	struct ms_title_tune title_tune;
};

/* Returns 1 if path looks like a file this module can load from, going by
   its name. A numbered MS-DOS file is opened to see that it isn't a .mag
   file. */
int ms_original_name_matches(const char *path);

/* Loads the game that path belongs to. path may be any file of the game,
   or a folder holding exactly one game. On failure returns 0 and
   writes a message to err. Free the result with ms_free_loaded_game(). */
int ms_load_original(const char *path, struct ms_loaded_game *game,
	char *err, size_t err_size);

/* The tune that The Pawn, Jinxter, Corruption and Fish! for the Amiga play
   under their title picture, as a WAV file in a malloc'ed buffer, or 0 if
   the game has none. It takes a second or so to make: see amiga_music.h.
   The tunes have no end. The file ends where the tune first goes back, and
   repeat is the offset in the file of the sound it goes back to, 44 if
   that is the start, or 0 if the tune ends after all. */
type8 *ms_title_music(const struct ms_title_tune *tune, type32 *length,
	type32 *repeat);

void ms_free_loaded_game(struct ms_loaded_game *game);

/* Hotspots: the things in a picture that can be clicked on (Wonderland
   only); their format is described in records.c. ms_hotspot_at() finds the
   thing at a point of a picture. It writes the name and returns 1, or
   returns 0 if there is nothing there. */
int ms_hotspot_at(const type8 *hot, type32 hot_size, const char *picture,
	int x, int y, char *name, size_t name_size);

/* The map, which Wonderland and the games of the Collection have; its
   format is described in records.c. ms_map_table() finds a table by name and
   returns it, or 0. */
const type8 *ms_map_table(const type8 *map, type32 map_size, const char *name,
	type32 *length);

/* A picture of that buffer: a tile of the map, or the icon of a thing. Each
   row is stride bytes at bits, the leftmost pixel in the lowest bit of the
   first; a set bit is ink. ms_map_picture() returns 0 if there is no such
   picture or it isn't all there. */
struct ms_bitmap
{
	const type8 *bits;
	int width, height, stride;
};
int ms_map_picture(const type8 *map, type32 map_size, const char *name,
	struct ms_bitmap *picture);

/* Identifies the game path belongs to without converting it, for a game
   library. Writes the Treaty of Babel IFID (e.g. "MAGNETIC-7") and the path
   of the file that stands for the whole game, its TWO file, DISK1.PIX or
   the disk image whose name comes first: every file of a game gives the
   same one. If title isn't NULL, it gets the game's name, a static string.
   Returns 0 if path isn't part of a known game. */
int ms_identify_original(const char *path, char *ifid, size_t ifid_size,
	char *game_path, size_t game_path_size, const char **title);

/* Identifies a disk image from its bytes alone, as the Treaty of Babel
   module does, which isn't told where the file is: an image that holds a
   whole game by itself. These are the Amiga, Atari ST, Macintosh and
   Archimedes disks, the Spectrum +3 ones, the Commodore 64 disk of Myth
   and the Apple II sides of The Pawn and The Guild of Thieves. Sets the
   IFID and the title, static strings, and returns 1; returns 0 for
   anything else, one side of a game on several among them. */
int ms_identify_image(const void *data, size_t size, const char **ifid,
	const char **title);

#endif
