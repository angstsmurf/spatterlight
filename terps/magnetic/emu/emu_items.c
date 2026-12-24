/*
 * emu_items.c -- the Magnetic Windows item windows and requests to the game
 *
 * See emu.c for the authors and the licence.
 */

#include "emu_internal.h"

/*
 * The item windows of a Magnetic Windows game. The game tells its
 * interpreter when the things carried or the things in the room have
 * changed, and the interpreter then asks for the list, with requests that
 * the game reads in place of a line:
 *   4, 3      choose the things carried or the things in the room
 *   0x26      send the list chosen: the game answers with command packet 9
 *             (the number of things) and a packet 8 for each (the object
 *             and the name of its icon)
 *   0x22      print a format, here "%n" and an object for its name, such
 *             as "grey dress"; the text comes on the channel for window
 *             titles
 * The same is done here, before the front end is asked for a line, and the
 * answers are kept for ms_items() and ms_item_name().
 */
enum
{
	REQUEST_ROOM = 3, REQUEST_CARRIED = 4,
	REQUEST_FORMAT = 0x22, REQUEST_LIST = 0x26
};

#define ITEM_LIST_MAX 64

/* The item windows to ask the game for again. */
enum { STALE_CARRIED = 1, STALE_ROOM = 2, STALE_BOTH = STALE_CARRIED | STALE_ROOM };

/* What is asked for next: which list it is, that the game list its things,
   or the names of the things in it. */
enum { STEP_WHICH, STEP_LIST, STEP_NAMES };

struct item
{
	type16 object;
	char name[48];
	char icon[9];
};

static struct
{
	struct item list[2][ITEM_LIST_MAX];	/* carried and in the room */
	type16 count[2];
	type8 stale, step, which;	/* which: the list being asked for */
	type16 asked, name_length;	/* the names asked for so far, and */
	type8 naming;			/* the one the game is printing now */
} items = {.stale = STALE_BOTH};

/* A request for the game that is not a line of text: see ms_request() in
   defs.h. It is handed over by the next read of the keyboard. */
static struct
{
	type8 code, data[REQUEST_DATA_SIZE];
	type16 length;
} request;

static struct
{
	struct room_exits exits;
	/* A room's picture comes with its description, so going back to a
	   room the game no longer describes (brief mode), or undoing a move,
	   leaves the picture of the room before up. Then the game is asked
	   for the room's picture before the next line, as the map's "View
	   graphic" does: picture_room is the room of the last exits packet,
	   picture_wanted one entered whose picture is still to come,
	   picture_shown says that a picture came since the last line. */
	type8 picture_room, picture_wanted, picture_shown;
} player_room;

/* Both item windows need asking for again. */
void items_all_stale(void)
{
	items.stale = STALE_BOTH;
}

/* Forgets the lists and any request not yet handed over. */
void item_reset(void)
{
	items.count[0] = items.count[1] = 0;
	items.stale = STALE_BOTH;
	items.step = STEP_WHICH;
	items.naming = 0;
	request.code = 0;
}

static type32 object_record(type16 obj)
{
	type32 offset = emu_game.properties + OBJECT_RECORD_SIZE * (type32)obj;

	if (!emu_game.properties || !obj || obj > emu_game.fp_size || offset + OBJECT_RECORD_SIZE > emu_game.mem_size)
		return 0;
	return offset;
}

/* A character of the name asked for */
void item_name_char(type8 c)
{
	if (items.naming && c >= 0x20 && items.name_length + 1 < sizeof(items.list[0][0].name))
		items.list[items.which][items.asked - 1].name[items.name_length++] = (char)c;
}

/* The game sends a list: count things are to follow, or here is one */
void item_packet(int first, type16 value, const type8 *icon)
{
	if (items.step != STEP_NAMES)
		return;
	if (first)
		items.count[items.which] = 0;
	else if (items.count[items.which] < ITEM_LIST_MAX)
	{
		char *name = items.list[items.which][items.count[items.which]].icon;
		int i;

		for (i = 0; i < 8 && icon[i] > 0x20 && icon[i] < 0x7f; i++)
			name[i] = (char)icon[i];
		name[i] = 0;
		items.list[items.which][items.count[items.which]].object = value;
		items.list[items.which][items.count[items.which]++].name[0] = 0;
	}
}

/* The next request to make of the game before it gets its line, with its
   data and length; 0 when the lists are up to date. */
static type8 item_request(type8 *data, type16 *length)
{
	*length = 0;
	/* Only a Magnetic Windows game knows of requests */
	if (!ms_is_magwin())
		return 0;
	if (items.naming)
	{
		char *name = items.list[items.which][items.asked - 1].name;

		while (items.name_length && name[items.name_length - 1] == ' ')
			items.name_length--;
		name[items.name_length] = 0;
		items.naming = 0;
	}
	for (;;)
	{
		if (items.step == STEP_WHICH)
		{
			if (!items.stale)
				return 0;
			items.which = (type8)((items.stale & STALE_CARRIED) ? 0 : 1);
			items.stale &= (type8)~(items.which ? STALE_ROOM : STALE_CARRIED);
			items.step = STEP_LIST;
			return (type8)(items.which ? REQUEST_ROOM : REQUEST_CARRIED);
		}
		if (items.step == STEP_LIST)
		{
			items.count[items.which] = 0;
			items.asked = 0;
			items.step = STEP_NAMES;
			return REQUEST_LIST;
		}
		if (items.asked < items.count[items.which])
		{
			type16 object = items.list[items.which][items.asked++].object;

			data[0] = '%';
			data[1] = 'n';
			data[2] = (type8)(object >> 8);
			data[3] = (type8)object;
			data[4] = 0;
			*length = 5;
			items.name_length = 0;
			items.naming = 1;
			return REQUEST_FORMAT;
		}
		items.step = STEP_WHICH;
	}
}

/* The request to make before the next line: first the item lists, then the
   picture of a room entered without one (see picture_room). */
type8 game_request(type8 *data, type16 *length)
{
	type8 kind = item_request(data, length), room = player_room.picture_wanted;

	if (kind)
		return kind;
	player_room.picture_wanted = 0;
	if (player_room.picture_shown || !room || !ms_is_magwin())
	{
		player_room.picture_shown = 0;
		return 0;
	}
	data[0] = 0;
	data[1] = room;
	data[2] = 0;
	*length = 3;
	return MS_REQUEST_VIEW_GRAPHIC;
}

/*
 * The things the game lists as carried include the clothes worn. To tell
 * them apart the object's record is read: records are 14 bytes each, and
 * byte 6 says how the object is placed (0x04: worn by the player). If
 * the records can't be found, everything counts as carried.
 */
type16 ms_items(type8 list, type16 *objects, type16 max)
{
	type16 i, count = 0;
	int which = list == MS_ITEMS_ROOM;

	if (!ms_is_magwin() || list > MS_ITEMS_ROOM)
		return 0;
	for (i = 0; i < items.count[which] && count < max; i++)
	{
		type16 obj = items.list[which][i].object;

		if (!which)
		{
			type32 offset = object_record(obj);
			int worn = offset
				&& emu_game.code[offset + OBJECT_PLACED] == OBJECT_WORN;

			if (worn != (list == MS_ITEMS_WORN))
				continue;
		}
		objects[count++] = obj;
	}
	return count;
}

/* Copies a name or an icon's name for the front end, cut to size bytes.
   Returns 0 if it is empty. */
static type8 give_name(char *to, const char *from, type16 size)
{
	if (!from[0])
		return 0;
	strncpy(to, from, size - 1);
	to[size - 1] = 0;
	return 1;
}

type8 ms_item_icon(type16 item, char *name, type16 size)
{
	type16 i, j;

	if (size < 2)
		return 0;
	for (i = 0; i < 2; i++)
	{
		for (j = 0; j < items.count[i]; j++)
		{
			if (items.list[i][j].object == item && give_name(name, items.list[i][j].icon, size))
				return 1;
		}
	}
	return 0;
}

/*
 * The name the game gave for a listed thing. Anything else, such as a room
 * of the map, gets its noun from the dictionary, which is a run of sections
 * that each end with 0x82. A word ends with a character that has bit 7 set;
 * 0x81 stands for a missing word. Section 6 has the nouns, in object order.
 */
type8 ms_item_name(type16 item, char *name, type16 size)
{
	type32 i = 0, words_length = emu_game.dict_length;
	type16 section = 0, word = 1, length = 0;
	const type8 *words = emu_game.dict;

	if (!ms_is_magwin() || item == 0 || size < 2)
		return 0;
	for (i = 0; i < 2; i++)
	{
		for (word = 0; word < items.count[i]; word++)
		{
			if (items.list[i][word].object == item && give_name(name, items.list[i][word].name, size))
				return 1;
		}
	}
	if (emu_game.native_dictionary)
	{
		words = emu_game.code + emu_game.native_dictionary;
		words_length = emu_game.mem_size - NATIVE_SPARE - emu_game.native_dictionary;
	}
	if (!words)
		return 0;
	i = 0;
	word = 1;
	while (i < words_length && section < 6)
	{
		if (words[i++] == DICT_SECTION_END)
			section++;
	}
	for (; i < words_length && words[i] != DICT_SECTION_END; i++)
	{
		type8 c = words[i];

		if (word == item)
		{
			if (c == DICT_NO_WORD)
				return 0;
			if (length + 1 < size)
				name[length++] = (char)((c & 0x7f) == '_' ? ' ' : (c & 0x7f));
			if (c & DICT_WORD_END)
			{
				name[length] = 0;
				return 1;
			}
		}
		else if (c & DICT_WORD_END)
			word++;
	}
	return 0;
}

type8 ms_request(type8 code, const type8 *data, type16 length)
{
	if (!ms_is_magwin() || !code || length > sizeof(request.data))
		return 0;
	request.code = code;
	request.length = length;
	if (length)
		memcpy(request.data, data, length);
	return 1;
}

type8 request_pending(void)
{
	return request.code;
}

/* Hands over the request, if there is one, and forgets it: returns its
   code and copies its data (up to 16 bytes) to data, or returns 0. */
type8 take_request(type8 *data, type16 *length)
{
	type8 code = request.code;

	if (!code)
		return 0;
	*length = request.length;
	if (request.length)
		memcpy(data, request.data, request.length);
	request.code = 0;
	return code;
}

/* Byte 4 of a room's record has bit 4 set once the player has been there.
   The bit means something else for other things, so byte 6 is checked to
   see that it is a room. */
type8 ms_room_visited(type16 room)
{
	type32 p = object_record(room);

	if (!ms_is_magwin() || !p)
		return 0;
	return (type8)((emu_game.code[p + OBJECT_PLACED] & OBJECT_ROOM) &&
		(emu_game.code[p + OBJECT_FLAGS] & OBJECT_VISITED));
}

/* Forgets all about the player's room and the exits known. */
void room_reset(void)
{
	memset(&player_room, 0, sizeof(player_room));
}

/* Forgets the exits known of the rooms. */
void room_exits_clear(void)
{
	memset(player_room.exits.reported, 0, sizeof(player_room.exits.reported));
}

/* Loads or saves, if load is 0, length bytes at memory: the game's saved
   games, all go through here. name is the file's, or 0 to have the
   interface ask. memory is 0 if the game gave a bad address. Returns 0 if
   it was done. After loading, or failing to, the side windows need asking
   again, and the exits known were of the game left. */
type8 game_file(int load, const char *name, type8 *memory, type16 length)
{
	type8 failed;

	if (!memory)
		return 1;
	if (!load)
		return ms_save_file(name, memory, length);
	failed = ms_load_file(name, memory, length);
	if (!failed)
		room_exits_clear();
	items_all_stale();
	return failed;
}

/* The game says a side window is out of date: which is 2 for the carried
   items, 3 for the room's; anything else is ignored. */
void items_changed(type32 which)
{
	if (which == 2 || which == 3)
	{
		items.stale |= (type8)(which == 2 ? STALE_CARRIED : STALE_ROOM);
		ms_itemschanged((type8)(which == 2 ? MS_WINDOW_INVENTORY : MS_WINDOW_ROOM));
	}
}

/* Adds an exits packet: count pairs of a direction and a room, then the
   picture byte. The exits to the sides add up over the visits, and up and
   down are those of the latest packet, as in the original front end. */
void room_exits_report(const type8 *exits, type8 count, type8 room)
{
	type16 *known = &player_room.exits.reported[room];
	int i;

	*known &= 0xff;
	*known |= MS_EXITS_KNOWN;
	if (exits[2 * count])
		*known |= MS_EXITS_PICTURE;
	for (i = 0; i < count; i++)
	{
		if (exits[2 * i] <= MS_DIR_DOWN)
			*known |= 1 << exits[2 * i];
	}
}

/* Notes whether the room of the last packet, just entered, has a picture
   that is still to come. */
static void room_picture_follow(void)
{
	type8 room = player_room.exits.last.room;

	if (room != player_room.picture_room)
		player_room.picture_wanted =
			player_room.exits.last.data[2 * player_room.exits.last.count] ? room : 0;
	player_room.picture_room = room;
}

/* The exits packet of the room the player is in, as for
   room_exits_report(). */
void room_entered(const type8 *exits, type8 count, type8 room)
{
	player_room.exits.last.have = 1;
	player_room.exits.last.room = room;
	player_room.exits.last.count = count;
	memcpy(player_room.exits.last.data, exits, 2 * (size_t)count + 1);
	room_picture_follow();
	room_exits_report(exits, count, room);
	ms_exits(exits, count, room);
}

/* The game has shown a picture. */
void room_picture_shown(void)
{
	player_room.picture_shown = 1;
}

/* For undo: copies what is known of the exits, and takes the game back to
   such a copy. */
void room_keep(struct room_exits *kept)
{
	*kept = player_room.exits;
}

void room_restore(const struct room_exits *kept)
{
	room_reset();
	player_room.exits = *kept;
	if (kept->last.have)
	{
		ms_exits(kept->last.data, kept->last.count, kept->last.room);
		room_picture_follow();
	}
}

type16 ms_room_exits(type16 room)
{
	return room < ROOM_COUNT ? player_room.exits.reported[room] : 0;
}

