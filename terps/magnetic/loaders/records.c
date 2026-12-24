/*
 * records.c -- the lookups of loaders.h that the front end makes during
 * play, in the map's tables and the pictures' hotspots: buffers of named
 * records, which loader_mw_media.c builds.
 */

#include <string.h>

#include "loader_internal.h"

/* The record with a name in a buffer of records: a name in 8 bytes, NUL
   padded, the length of the data as a big-endian long, and the data. */
static const type8 *find_record(const type8 *records, type32 size, const char *name,
	type32 *length)
{
	type32 pos = 0;

	while (records && size - pos >= 12)
	{
		type32 len = be32(records + pos + 8);

		if (len > size - pos - 12)
			break;
		if (!strncmp((const char *)records + pos, name, 8))
		{
			*length = len;
			return records + pos + 12;
		}
		pos += 12 + len;
	}
	*length = 0;
	return 0;
}

/* Map */

/* The map. Wonderland and the games of the Collection have one. The buffer
   is a run of records like the hotspots': a resource's name in 8 bytes, NUL
   padded, its length as a big-endian long, and the resource as the game has
   it.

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
             all but it; 5 gives it the thin border (a line with a shadow;
             what a pane has to begin with), 6 the fancy one (five frames,
             closer together towards the pane), 7 none; 8 puts it in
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
	type32 *length)
{
	return find_record(map, map_size, name, length);
}

int ms_map_picture(const type8 *map, type32 map_size, const char *name,
	struct ms_bitmap *picture)
{
	type32 length;
	const type8 *data = ms_map_table(map, map_size, name, &length);

	if (!data || length < 6)
		return 0;
	/* The third word is a length, but not of the same thing in every game. */
	picture->width = le16(data);
	picture->height = le16(data + 2);
	picture->stride = (picture->width + 7) / 8;
	picture->bits = data + 6;
	return picture->width && picture->height &&
		(type32)picture->stride * picture->height <= length - 6;
}

/* Hotspots */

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

   in little-endian words. */

int ms_hotspot_at(const type8 *hot, type32 hot_size, const char *picture,
	int x, int y, char *name, size_t name_size)
{
	type32 len, p;
	const type8 *t = find_record(hot, hot_size, picture, &len);
	long best = -1;

	if (!t || !name_size)
		return 0;

	for (p = 0; len - p >= 2; )
	{
		type32 nlen = le16(t + p), priority, count, i;
		const type8 *nm = t + p + 2;

		if (!nlen || nlen > len - p - 2 || len - p - 2 - nlen < 6)
			break;
		p += 2 + nlen;
		priority = le16(t + p);
		count = le16(t + p + 4);
		p += 6;
		if (count > (len - p) / 8)
			break;
		for (i = 0; i < count; i++, p += 8)
		{
			int x1 = (short)le16(t + p), y1 = (short)le16(t + p + 2);
			int x2 = (short)le16(t + p + 4), y2 = (short)le16(t + p + 6);

			if (x >= x1 && x < x2 && y >= y1 && y < y2 && (long)priority > best)
			{
				size_t n = nlen < name_size - 1 ? nlen : name_size - 1;

				memcpy(name, nm, n);
				name[n] = 0;
				best = (long)priority;
			}
		}
	}
	return best >= 0;
}
