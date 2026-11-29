/*
 * loaders.h -- build a Magnetic Scrolls game from original media.
 *
 * The emulator plays games in the .mag/.gfx/.hnt/.snd formats made by the
 * old extraction tools. The loaders here read the files the games shipped
 * as and build the same data in memory, to be passed to ms_init_mem().
 *
 * Supported so far:
 *   Magnetic Windows, MS-DOS: Wonderland and the Magnetic Scrolls
 *   Collection Volume 1 (Corruption, Fish!, Guild of Thieves). These are a
 *   set of resource files ONE, TWO.RSC, THREE.RSC ... (Wonderland) or
 *   CONE.RSC, CTWO.RSC ... with a one-letter game prefix (Collection).
 *   (loader_mw.c)
 *
 *   Magnetic Windows, Amiga and Atari ST: Wonderland and the Magnetic
 *   Scrolls Collection Volume 1, as images of their four disks (.adf for
 *   the Amiga, .st or .msa for the ST), which must be in the same folder.
 *   The game is a program for the 68000 and becomes a version 5 .mag file,
 *   which emu.c runs with the processor in m68k.c. (loader_mw.c)
 *
 *   The earlier MS-DOS releases: The Pawn, The Guild of Thieves, Jinxter,
 *   Corruption, Fish! and Myth. These are numbered files PAWN1, PAWN2 ...
 *   (GUILD, JINX, CORR, FILE) and the pictures in DISK1.PIX and DISK2.PIX.
 *   (loader_msdos.c)
 *
 *   The Commodore 64 releases of the same six games, as .d64 disk images.
 *   All but Myth are on two disk sides, whose images must be in the same
 *   folder. (loader_c64.c)
 *
 *   The Amstrad CPC releases, as .dsk disk images of the two disk sides:
 *   The Pawn, The Guild of Thieves and Jinxter; Corruption and Fish! are
 *   untested. The Spectrum +3 releases, one .dsk each and text only: The
 *   Pawn, Jinxter, Corruption and Fish!. (loader_cpc.c)
 *
 *   The Atari 8-bit releases, as .atr disk images of the two disk sides:
 *   The Pawn; The Guild of Thieves and Jinxter are untested.
 *   (loader_atari8.c)
 *
 *   The Apple II releases, as .woz or .nib disk images: The Pawn and The
 *   Guild of Thieves, from their first disk side, and Jinxter, from two
 *   sides, all without pictures; and Corruption, from two sides, with
 *   its double high resolution pictures if the third side is there as
 *   well. (loader_apple2.c)
 *
 *   The Acorn Archimedes releases, as .adf disk images: Corruption and
 *   Fish!; The Pawn, The Guild of Thieves and Jinxter are untested.
 *   (loader_archimedes.c)
 *
 *   Corruption for the Amiga (.adf), the Atari ST (.ipf or .stx) and the
 *   Macintosh, Fish! for the Amiga (.adf) and the Atari ST (.stx), The
 *   Guild of Thieves for the Amiga (.adf) and the Atari ST (.stx), The
 *   Pawn for the Amiga (.adf), the Atari ST (.st or .stx) and the Macintosh,
 *   Myth for the
 *   Amiga (.adf), and
 *   Jinxter as it was before Magnetic Windows for the Amiga (.adf), the
 *   Atari ST (.st or .msa) and the Macintosh (a disk image, .dsk, .img or
 *   .image, or the game's .ovr file with its .pic file beside it). These
 *   carry no story for an interpreter: the game is 68000 code in one
 *   program with the machine's side of it, and that program is what
 *   runs. (loader_amiga.c)
 */

#ifndef MAGNETIC_LOADERS_H
#define MAGNETIC_LOADERS_H

#include <stddef.h>

#include "defs.h"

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

void ms_free_loaded_game(struct ms_loaded_game *game);

/* Hotspots: the things in a picture that can be clicked on. Wonderland is
   the only game that has them. The buffer is a run of records, one per
   picture: the picture's name in 8 bytes, NUL padded, the length of the
   table as a big-endian long, and the table as the game has it:

     u16  length of the name; 0 ends the table
     ...  the name of the thing, e.g. "pear tree"
     u16  priority: where things overlap the highest number is in front
     u16  0, or the number, from 1, of the entry whose rectangles this
          entry shares (then priority and count are 0): another name for
          the same place, such as the lanterns the pears turn into
     u16  number of rectangles
     ...  four s16 for each: left, top, right, bottom in picture pixels,
          right and bottom not included; left is -1 at the picture's edge

   in little-endian words.

   ms_hotspot_at() finds the thing at a point of a picture. It writes the
   name and returns 1, or returns 0 if there is nothing there. */
int ms_hotspot_at(const type8 *hot, type32 hot_size, const char *picture,
	int x, int y, char *name, size_t name_size);

/* The map. Wonderland is the only game that has one. The buffer is a run of
   records like the hotspots': a resource's name in 8 bytes, NUL padded, its
   length as a big-endian long, and the resource as the game has it.
   ms_map_table() finds one by name and returns it, or 0.

   Rooms are numbered from 1 and room n has entry n - 1 of each table. Words
   are little-endian. Positions are in pixels of one large sheet that all
   levels share; rooms stand 36 apart and are 24 square. What the tables
   mean was read from the Atari ST program of Wonderland (file WIN).

     maporg  per room: u16 x, u16 y of the top left of its tile; 0xffff for
             a room that isn't on the map
     maplev  per room: a byte, its level. The level whose rooms span the
             whole sheet (1 in Wonderland) is the map's main window. Each
             other level is a pane the size of the rectangle around its
             rooms plus a tile's width, laid over the main window at that
             place when the player enters the level
     maplca  the level change actions: for each level a list of pairs of an
             action and a level, ending with 0xff, run when the player
             comes to that level. 1 shows the pane of the level named, 2
             all but it, 3 hides it, 4 hides all but it (and never the main
             window), 5 to 9 send it window messages (redraw, to front and
             so on). Wonderland only uses 4 with 5, 6 or 7, so that level
             2's pane stays up under level 3's, and every other pane goes
             once the player leaves its level
     maptok  per room: a byte n, the tile "map<n>" drawn for it; 0xff none
     map<n>  a tile: u16 width (24), u16 height (24), u16 data length, then
             rows of 3 bytes, the leftmost pixel in bit 0 of the first; a
             set bit is ink. Tiles 2, 5 and 6 are stairs up, both ways and
             down: a room for which the game reports an exit up or down is
             drawn with one of them in place of its own tile
     mapsir  "stairs in room": rooms, ending with 0xff, whose own tile
             shows the stairs and is therefore kept
     mapdat  per room: 8 bytes, one for each of N NE E SE S SW W NW: the
             number of the record of mapexi that draws the exit that way,
             or 0. An exit is only drawn once the game has listed it in an
             exits message for the room
     mapexi  records up to a word of -1, numbered from 0. Record 0 is the
             single word 3, no exit. A record that begins with 0 is a
             line: 0, flags, n, then n + 1 points of s16 x, s16 y, joined
             in turn. One that begins with 1, 2 or 4 is a mark: kind,
             flags, x, y of the top left of a picture built into the
             program (1: 15 x 23, an arrow away to the north-east; 2:
             12 x 19, a stem with shortening bars, a way that goes on for
             ever; 4: 12 x 5, an arrow to the right). 5 would
             be kind, flags, n, x, y with the picture "map<n>"; unused
     mapcdt  names of the areas, NUL separated
     mapcdr  per area: s16 area number, the rooms that have its name drawn
             with them, -1; a further -1 ends the list
     mapcdo  per area: u16 x, u16 y of where its name is written
     mapltr  names of levels ("Level 0" to "Level 5"), NUL separated. A
             leftover: the original programs never load it */
const type8 *ms_map_table(const type8 *map, type32 map_size, const char *name,
	type32 *length);

/* Identifies the game path belongs to without converting it, for a game
   library. Writes the Treaty of Babel IFID (e.g. "MAGNETIC-7") and the path
   of the file that stands for the whole game, its TWO file, DISK1.PIX or
   the disk image whose name comes first: every file of a game gives the
   same one. If title isn't NULL, it gets the game's name, a static string.
   Returns 0 if path isn't part of a known game. */
int ms_identify_original(const char *path, char *ifid, size_t ifid_size,
	char *game_path, size_t game_path_size, const char **title);

#endif
