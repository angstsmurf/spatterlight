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
 *   which emu_native.c runs with the processor in m68k.c. (loader_mw.c)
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
	/* A title picture that the game doesn't show itself, to show before
	   it starts, if has_title_picture is 1 */
	int has_title_picture;
	type32 title_picture;
	/* A title that is no picture of the graphics file, as the Amiga's,
	   which are HAM: 0x00RRGGBB per pixel, row by row, or 0. Each pixel
	   is as wide as two rows are high. */
	unsigned int *title_rgb;
	type16 title_width, title_height;
	/* What ms_title_music() plays the Amiga's title music from: the disk
	   and the path on it of the program that plays it, or 0 */
	type8 *music_disk;
	type32 music_disk_size;
	const char *music_program;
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
type8 *ms_title_music(const struct ms_loaded_game *game, type32 *length,
	type32 *repeat);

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

/* The map. Wonderland and the games of the Collection have one. The buffer
   is a run of records like the hotspots': a resource's name in 8 bytes, NUL
   padded, its length as a big-endian long, and the resource as the game has
   it. ms_map_table() finds one by name and returns it, or 0.

   The Collection names its tables after the game, "guiorg", "assorg" and
   "fisorg" for "maporg" and so on; the loader gives them Wonderland's
   names. Its tiles are "map<n>" as in Wonderland.

   Rooms are numbered from 1 and room n has entry n - 1 of each table. Words
   are little-endian. Positions are in pixels of one large sheet that all
   levels share; rooms stand 36 apart and are 24 square. What the tables
   mean was read from the Atari ST program of Wonderland (file WIN) and the
   Amiga one of the Collection.

     maporg  per room: u16 x, u16 y of the top left of its tile; 0xffff for
             a room that isn't on the map
     maplev  per room: a byte, its level; 0xff for a room on none. Each
             level is a window on the sheet, a pane, the size of the
             rectangle around its rooms and the names of its areas plus a
             tile's width. It is made when the player first comes to the
             level, and put in front of the others each time they do
     maplca  the level change actions: for each level a list of pairs of an
             action and a level, ending with 0xff, run when the player
             comes to that level, before its own pane is put up. 1 shows
             the pane of the level named, 2 all but it, 3 hides it, 4 hides
             all but it; 5 gives it the fancy border (five frames, closer
             together towards the pane), 6 the thin one (a line with a
             shadow; what a pane has to begin with), 7 none; 8 puts it in
             front of the others, 9 behind them. Guild keeps level 0
             without a border under the pane of whichever other level the
             player is on, Wonderland level 1 (and level 2 under level
             3's); Corruption stacks the floors of a building; Fish! shows
             one world at a time, with panes for the places in it
     maptok  per room: the number n of the tile "map<n>" drawn for it, a
             byte in Wonderland (0xff none) and a word in the Collection
     map<n>  a picture: u16 width, u16 height, u16 length (of the rows in
             Wonderland, of the whole picture in the Collection), then rows of
             (width + 7) / 8 bytes, the leftmost pixel in bit 0 of the
             first; a set bit is ink. The tiles of rooms are 24 x 24. Tiles
             2, 5 and 6 in Wonderland, and 900, 902 and 901 in the
             Collection, are stairs up, both ways and down: a room for
             which the game reports an exit up or down is drawn with one of
             them in place of its own tile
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
             ever; 4: 12 x 5, an arrow to the right). One that begins with
             5 is kind, flags, n, x, y and draws the picture "map<n>" at
             x, y; only the Collection has these (Guild's one names a
             picture that isn't there)
     mapcdt  names of the areas, NUL separated. In the Collection a name
             that begins with the byte 1 is the name of a picture to draw
             in place of text: the streets of Corruption, the railway of
             Fish!
     mapcdr  per area: s16 area number, the rooms that have its name drawn
             with them, -1; a further -1 ends the list
     mapcdo  per area: u16 x, u16 y of where its name is written
     mapltr  names of levels ("Level 0" to "Level 5"), NUL separated. A
             leftover in Wonderland: the original programs never load it */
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
