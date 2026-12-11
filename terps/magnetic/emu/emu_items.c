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

static struct
{
	type16 object;
	char name[48];
	char icon[9];
} item_list[2][ITEM_LIST_MAX];
static type16 item_count[2] = {0, 0}, item_asked = 0, item_name_length = 0;
type8 item_stale = STALE_BOTH;
static type8 item_step = 0, item_which = 0, item_naming = 0;

void item_reset(void)
{
	item_count[0] = item_count[1] = 0;
	item_stale = STALE_BOTH;
	item_step = 0;
	item_naming = 0;
}

static type32 object_record(type16 obj)
{
	type32 table = emu_game.version == 5 ? native_properties : emu_game.properties;
	type32 offset = table + OBJECT_RECORD_SIZE * (type32)obj;

	if (!table || !obj || obj > emu_game.fp_size || offset + OBJECT_RECORD_SIZE > emu_game.mem_size)
		return 0;
	return offset;
}

/* A character of the name asked for */
void item_name_char(type8 c)
{
	if (item_naming && c >= 0x20 && item_name_length + 1 < sizeof(item_list[0][0].name))
		item_list[item_which][item_asked - 1].name[item_name_length++] = (char)c;
}

/* The game sends a list: count things are to follow, or here is one */
void item_packet(int first, type16 value, const type8 *icon)
{
	if (item_step != 2)
		return;
	if (first)
		item_count[item_which] = 0;
	else if (item_count[item_which] < ITEM_LIST_MAX)
	{
		char *name = item_list[item_which][item_count[item_which]].icon;
		int i;

		for (i = 0; i < 8 && icon[i] > 0x20 && icon[i] < 0x7f; i++)
			name[i] = (char)icon[i];
		name[i] = 0;
		item_list[item_which][item_count[item_which]].object = value;
		item_list[item_which][item_count[item_which]++].name[0] = 0;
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
	if (item_naming)
	{
		char *name = item_list[item_which][item_asked - 1].name;

		while (item_name_length && name[item_name_length - 1] == ' ')
			item_name_length--;
		name[item_name_length] = 0;
		item_naming = 0;
	}
	for (;;)
	{
		if (item_step == 0)
		{
			if (!item_stale)
				return 0;
			item_which = (type8)((item_stale & STALE_CARRIED) ? 0 : 1);
			item_stale &= (type8)~(1 << item_which);
			item_step = 1;
			return (type8)(item_which ? REQUEST_ROOM : REQUEST_CARRIED);
		}
		if (item_step == 1)
		{
			item_count[item_which] = 0;
			item_asked = 0;
			item_step = 2;
			return REQUEST_LIST;
		}
		if (item_asked < item_count[item_which])
		{
			type16 object = item_list[item_which][item_asked++].object;

			data[0] = '%';
			data[1] = 'n';
			data[2] = (type8)(object >> 8);
			data[3] = (type8)object;
			data[4] = 0;
			*length = 5;
			item_name_length = 0;
			item_naming = 1;
			return REQUEST_FORMAT;
		}
		item_step = 0;
	}
}

/* The request to make before the next line: first the item lists, then the
   picture of a room entered without one (see picture_room). */
type8 game_request(type8 *data, type16 *length)
{
	type8 kind = item_request(data, length), room = emu_room.picture_wanted;

	if (kind)
		return kind;
	emu_room.picture_wanted = 0;
	if (emu_room.picture_shown || !room || !ms_is_magwin())
	{
		emu_room.picture_shown = 0;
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
type16 ms_items(type8 list, type16 *items, type16 max)
{
	type16 i, count = 0;
	int which = list == MS_ITEMS_ROOM;

	if (emu_game.version < 4 || list > MS_ITEMS_ROOM)
		return 0;
	for (i = 0; i < item_count[which] && count < max; i++)
	{
		type16 obj = item_list[which][i].object;

		if (!which)
		{
			type32 offset = object_record(obj);
			int worn = offset
				&& emu_game.code[offset + 6] == 0x04;

			if (worn != (list == MS_ITEMS_WORN))
				continue;
		}
		items[count++] = obj;
	}
	return count;
}

/*
 * The name the game gave for a listed thing. Anything else, such as a room
 * of the map, gets its noun from the dictionary, which is a run of sections
 * that each end with 0x82. A word ends with a character that has bit 7 set;
 * 0x81 stands for a missing word. Section 6 has the nouns, in object order.
 */
type8 ms_item_icon(type16 item, char *name, type16 size)
{
	type16 i, j;

	if (size < 2)
		return 0;
	for (i = 0; i < 2; i++)
	{
		for (j = 0; j < item_count[i]; j++)
		{
			if (item_list[i][j].object == item && item_list[i][j].icon[0])
			{
				strncpy(name, item_list[i][j].icon, size - 1);
				name[size - 1] = 0;
				return 1;
			}
		}
	}
	return 0;
}

type8 ms_item_name(type16 item, char *name, type16 size)
{
	type32 i = 0, words_length = emu_game.dict_length;
	type16 section = 0, word = 1, length = 0;
	const type8 *words = emu_game.dict;

	if (emu_game.version < 4 || item == 0 || size < 2)
		return 0;
	for (i = 0; i < 2; i++)
	{
		for (word = 0; word < item_count[i]; word++)
		{
			if (item_list[i][word].object == item && item_list[i][word].name[0])
			{
				strncpy(name, item_list[i][word].name, size - 1);
				name[size - 1] = 0;
				return 1;
			}
		}
	}
	if (emu_game.version == 5 && native_dictionary)
	{
		words = emu_game.code + native_dictionary;
		words_length = emu_game.mem_size - NATIVE_SPARE - native_dictionary;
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
			if (c & 0x80)
			{
				name[length] = 0;
				return 1;
			}
		}
		else if (c & 0x80)
			word++;
	}
	return 0;
}

/* A request for the game that is not a line of text: see ms_request() in
   defs.h. It is handed over by the next read of the keyboard. */
static type8 request_code = 0, request_data[16];
static type16 request_length = 0;

type8 ms_request(type8 request, const type8 *data, type16 length)
{
	if (emu_game.version < 4 || !request || length > sizeof(request_data))
		return 0;
	request_code = request;
	request_length = length;
	if (length)
		memcpy(request_data, data, length);
	return 1;
}

type8 request_pending(void)
{
	return request_code;
}

/* Hands over the request, if there is one, and forgets it: returns its
   code and copies its data (up to 16 bytes) to data, or returns 0. */
type8 take_request(type8 *data, type16 *length)
{
	type8 code = request_code;

	if (!code)
		return 0;
	*length = request_length;
	if (request_length)
		memcpy(data, request_data, request_length);
	request_code = 0;
	return code;
}

/* Byte 4 of a room's record has bit 4 set once the player has been there.
   The bit means something else for other things, so byte 6 is checked to
   see that it is a room. */
type8 ms_room_visited(type16 room)
{
	type32 p = object_record(room);

	if (emu_game.version < 4 || !p)
		return 0;
	return (type8)((emu_game.code[p + 6] & 0x40) && (emu_game.code[p + 4] & 0x10));
}

/* What the game's exits packets (command packets 3 and 1) have said of
   each room since the game started or was restored; see ms_room_exits().
   It is not in the game's memory, so the undo levels keep copies of it. */
type16 room_exits[256];

void room_exits_clear(void)
{
	memset(room_exits, 0, sizeof(room_exits));
}

/* After the game has loaded a saved game, or failed to: the exits known
   were of the game left, and the side windows need asking again. */
void after_load(type8 failed)
{
	if (!failed)
		room_exits_clear();
	item_stale = STALE_BOTH;
}

/* The game says a side window is out of date: which is 2 for the carried
   items, 3 for the room's; anything else is ignored. */
void items_changed(type32 which)
{
	if (which == 2 || which == 3)
	{
		item_stale |= (type8)(which == 2 ? STALE_CARRIED : STALE_ROOM);
		ms_itemschanged((type8)(which == 2 ? MS_WINDOW_INVENTORY : MS_WINDOW_ROOM));
	}
}

/* Adds an exits packet: count pairs of a direction and a room, then the
   picture byte. The exits to the sides add up over the visits, and up and
   down are those of the latest packet, as in the original front end. */
void room_exits_report(const type8 *exits, type8 count, type8 room)
{
	int i;

	room_exits[room] &= 0xff;
	room_exits[room] |= MS_EXITS_KNOWN;
	if (exits[2 * count])
		room_exits[room] |= MS_EXITS_PICTURE;
	for (i = 0; i < count; i++)
	{
		if (exits[2 * i] <= MS_DIR_DOWN)
			room_exits[room] |= 1 << exits[2 * i];
	}
}

type16 ms_room_exits(type16 room)
{
	return room < 256 ? room_exits[room] : 0;
}

