/*
 * amiga_music.h -- the title music of the early Amiga releases.
 *
 * The Pawn, Jinxter, Corruption and Fish! for the Amiga play a tune by John
 * Molloy while their title picture is up. It is in no format that anything
 * else plays: the front program of each game (Pawn16, j1, c1, f1) holds a
 * player for the four channels of the Amiga's sound chip and the score, and
 * the instruments are samples in files of their own beside it.
 *
 * So the player is what plays it here too. The front program is run on the
 * 68000 of m68k.c, with enough of an Amiga around it to load its samples
 * and to call it fifty times a second, and what it does to the sound chip
 * is turned into sound.
 */

#ifndef MAGNETIC_AMIGA_MUSIC_H
#define MAGNETIC_AMIGA_MUSIC_H

#include <stddef.h>

#include "defs.h"

/* Plays the title music of a game. disk is the image of its disk, folder
   the folder on it the game's files are in ("" for the root), and front the
   front program, read from the disk. Returns the tune as a WAV file in a
   malloc'ed buffer, and its length, or 0 if the program has no music or
   doesn't run as expected.

   The tunes have no end: they go back to somewhere near the start. What
   is from repeat, an offset in the file, to its end is to be played over
   and over after what comes before it. repeat is at the quietest moment
   of the tune, so that a gap where the one part follows the other isn't
   heard; for that the file holds once and a bit of the tune. It may be the
   start of the sound, at 44. It is 0 for a tune that ends, or one that had
   not gone back within six minutes. */
type8 *amiga_title_music(const type8 *disk, size_t disk_size,
	const char *folder, const type8 *front, type32 front_length,
	type32 *length, type32 *repeat);

#endif
