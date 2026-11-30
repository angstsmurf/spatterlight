/*
 * loader_68k.h -- what loader_68k.c shares with its table of releases
 * (loader_68k_games.c), its unpackers (unpack_68k.c) and the Amiga's
 * titles (amiga_title.c).
 */

#ifndef MAGNETIC_LOADER_68K_H
#define MAGNETIC_LOADER_68K_H

#include <stddef.h>
#include "defs.h"

enum { AMIGA, ATARI_ST, MAC };
enum { PACK_ICE = 2, PACK_MAC };

/* A place in the program that is changed: where, what must be there,
   what goes there instead. A cracked disk may have made the same change
   already, so what goes there may be there too. */
struct patch
{
	type32 at;
	type8 count;
	type8 old[4], new[4];
};

struct amiga_title
{
	const char *front, *picture;
	type16 skip;
	int music;      /* the program plays a tune: see amiga_music.h */
};

struct amiga_game
{
	const char *title, *ifid;
	int machine;
	const char *program;     /* the game's file */
	type32 program_size;
	type32 entry, base, status_flag, column, line_buffer;
	type32 column_bytes;     /* size of the column counter */
	type32 inverted;         /* a list of parts stored inverted, or 0 */
	const struct patch *patches;
	size_t patch_count;
	const char *const *pictures; /* file names in the game's order */
	size_t picture_count;
	/* For a program in parts: the file whose first bytes come before the
	   program, how many of them, and the file that comes after it. */
	const char *front;
	type32 front_size, front_kept;
	const char *back;
	type32 back_size;
	int packed;              /* the program's file is Huffman coded (1)
	                            or packed with Pack-Ice (PACK_ICE) or
	                            as the Mac's Pawn is (PACK_MAC) */
	type32 back_overlap;     /* bytes of the program's end that the back
	                            file is put over */
	int own_header;          /* the game's file has a header of its own
	                            once unscrambled, though it has a front */
	/* The ST's title picture, which the game shows before it starts,
	   never with the others, and where in the program the palettes of
	   its lines are; or 0. It comes after the game's pictures. */
	const char *title_picture;
	type32 title_palettes;
	const struct amiga_title *amiga_title;
};

extern const struct amiga_game amiga_games[];
extern const size_t amiga_game_count;

/* unpack_68k.c. Each frees what it is given, and returns 0 if it can't. */
type8 *unpack_68k_program(type8 *packed, type32 *length);
type8 *unpack_68k_mac(type8 *packed, type32 *length);
type8 *unpack_68k_ice(type8 *packed, type32 *length);

/* amiga_title.c */
unsigned int *amiga_ham_title(const type8 *front, type32 front_length,
	const type8 *picture, type32 picture_length, const struct amiga_title *t,
	type16 *width, type16 *height);

#endif
