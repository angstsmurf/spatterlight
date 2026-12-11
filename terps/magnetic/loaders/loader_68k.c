/*
 * loader_68k.c -- the Amiga, Atari ST and Macintosh releases from before
 * Magnetic Windows, from images of their disks: .adf for the Amiga, .st or
 * .msa for the ST, .dsk, .img or .image for the Mac. The Mac's files are
 * taken loose as well.
 *
 * The table of releases is in loader_68k_games.c, the unpackers of the
 * packed programs in unpack_68k.c, and the Amiga's title pictures and
 * title music in amiga_title.c.
 *
 * Jinxter, and Corruption for the Amiga, the Atari ST and the Macintosh.
 * The Amiga disk of Jinxter has a small program (j1) that shows the title
 * picture, loads the game (j31) and undoes its scrambling: five passes
 * over the file, each replacing every byte with itself XOR the byte after
 * it. Cracked disks have the file already unscrambled.
 *
 * What comes out is an Atari ST style program (a 0x601a header, no
 * relocations: the code finds everything from the program counter and
 * from a4 and a6) with the game and the Amiga's side of it in one piece:
 * the game is the same 68000 code the other releases of that time carry
 * as data for an interpreter, and the rest opens the screen, draws the
 * text, reads the keyboard and the disk. The game reaches that rest in a
 * handful of places. The loader puts an unimplemented opcode at each, and
 * the emulator, which runs the whole program on the 68000 of m68k.c as a
 * version 5 game, does the work in its place: see native_amiga_call() in
 * emu_native_amiga.c for the calls and what they are given.
 *
 * The program is kept whole, header included, so that an address here is
 * an offset into the file j31 once unscrambled. In place of the header
 * goes a block for emu_native_amiga.c: "MSAO", then as longs where the game
 * starts, the value its registers a4 and a6 have there, and the addresses
 * of the flag that is set while the status line is printed, of the column
 * counter that the status line's code spaces up to, and of the buffer that
 * a line of input is read into, and the size in bytes of the column
 * counter.
 *
 * The ST game is the same thing built for the other machine, a program of
 * the same kind (JINXTER.REL) with the same game in it at other addresses
 * and the ST's screen, keyboard and disk code where the Amiga's was. Its
 * loader (JINXTER.TOS) reads the whole file to memory and jumps to its
 * first byte, and the program has data behind the text its header counts,
 * so there the whole file is kept. That is a cracked copy's. The original
 * disk is laid out as Corruption's (below): the program Huffman coded in
 * file 1 and its back part, the program's last 0x12F18 bytes, in file 7.
 * The ST code is the same once unpacked, but for the disk loader and a
 * few bytes, and the crack's patches fit it. Neither disk has pictures 5,
 * 9, 20 and 27, which the game never shows; the crack has lost 25 as well
 * (its directory names the file "1@") and has bad bytes in 14, 18 and 19,
 * where the original's are right.
 *
 * The pictures are files of their own, j3 to j30 and J73 on the Amiga,
 * each exactly one picture of a MaPi file, which is where that format
 * comes from. The game numbers them from 0 by a table of file names; the
 * picture file is built in that order. On the ST the file's name is the
 * number, two hexadecimal digits.
 *
 * The ST disk has one picture more, the last (1D), the title the ST
 * shows before the game; the game itself never asks for it. Its palette
 * is a dummy: the ST shows it with a palette of its own on each of its
 * 200 lines, which are in JINXTER.REL at 0x2CB18. Every ST game has such
 * a title, shown by the same code (Timer B, a movem.l to 0xFF8240 on each
 * line), with the table at the end of its program as it is in memory:
 * The Pawn's EQ.DAT (32 on the later disk), the Guild's 31, Corruption's
 * 28 and Fish!'s 29. The loader puts the palettes behind the picture
 * (ldr_add_mapi_line_palettes()), in the slot after the game's pictures,
 * and the interface shows it before the game starts.
 *
 * The Amiga's titles are HAM pictures, with more colours than the picture
 * file can hold; the loader gives them as RGB (amiga_ham_title(), in
 * amiga_title.c).
 *
 * Corruption 1.11 for the Amiga comes in three parts. The program that is
 * started (c1) shows the title and plays the music, then reads the game
 * (c2), unscrambles it and copies it over itself from offset 0x60C on,
 * reads another file (c15) to right after it, and jumps to 0x60C. The
 * loader builds the same thing, so an address here is one in c1 as it is
 * in memory by then, header included. The game's code is that of Jinxter
 * with the Amiga's side barely changed, and the places to patch were found
 * by matching against it. Its pictures are c16 to c41.
 *
 * Corruption for the ST (the disk says 1.9, the game 1.0) is on a disk of
 * its own layout that only an .ipf image holds: see own_disk_files(). Its
 * program is Huffman coded, with a second file after it as on the Amiga,
 * and is otherwise like Jinxter's; the pictures are the Amiga's. Fish!
 * 1.0 for the ST, from a Pasti (.stx) image, is on such a disk too, and
 * its game is the Amiga's: the same patches at other addresses. So is
 * The Guild of Thieves 1.0 for the ST, older code of the same kind: one
 * packed program with nothing after it, its variables at offsets from
 * its first instruction, and a question for a word from the
 * documentation that is cut short as in Fish!. The Amiga has the same
 * game in two releases, each one scrambled file in a drawer. The Pawn
 * 2.2 for the Amiga is laid out the same way, with the code that starts
 * the game in front of it in the one file. The Pawn 2.0 for the ST is
 * one plain program, THE_PAWN.TOS, with its pictures in a folder; 2.1
 * is nearly the same program, Huffman coded on a disk like Corruption's
 * (.stx). A second release of Corruption for the ST (the game says 1.11,
 * .stx) has the same interpreter and its own game data.
 *
 * Fish! 1.03 for the Amiga is put together like Corruption: f1 is the
 * program that is started, the game (f3) goes over it from offset 0x5BC
 * on and another file (f4) behind that. f3 is a whole program with a
 * header of its own once unscrambled, and cracked disks carry it plain;
 * f4 is read over its last ten bytes. The game asks for a word from the
 * documentation when it has been played for a while; that routine is cut
 * short. Its pictures are f14 to f40.
 *
 * A Mac game (Jinxter 1.2, Corruption 1.11) is an application and two
 * data files; the names here are Jinxter's, Corruption's are alike. The
 * program is in jinxter.ovr, behind 0x8C bytes that hold the code to
 * unscramble it (the same five passes) and with parts of it inverted,
 * every byte XOR 0xFF; the program lists them and turns them back when it
 * starts, and the loader does that here. The application is not needed:
 * the program reaches it through a table of routines for the file dialogs,
 * the pictures and quitting, and those are the places patched. It asks for
 * no file name, the application did that, so the load and save calls pass
 * none and the interface asks. The pictures are in one file, jinxter.pic:
 * a table of big-endian offsets, then the pictures, each as on the Amiga.
 * The disk is an HFS volume (mac_disk.c), or for Guild an MFS one. A
 * jinxter.ovr outside an image is the game too, with jinxter.pic from the
 * same folder. The archives the game is passed around in (.sit) are not
 * read.
 *
 * The Pawn 2.3 for the Mac is older: Pawn.Ovr is packed, not scrambled
 * (unpack_68k_mac), has no inverted parts, and is the Amiga's code at
 * other addresses. pawn.pic is as Jinxter's, the Amiga's pictures.
 *
 * The Guild of Thieves for the Mac is made as Jinxter there is: guild.ovr
 * scrambled and partly inverted, guild.pic with the Amiga's pictures. Its
 * disk is a 400K one, an MFS volume, which mac_disk.c reads too.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "st_disk.h"
#include "loader_internal.h"
#include "loader_68k.h"

#define MAX_DISK_SIZE 0x200000
#define MAC_PREFIX 0x8C  /* what is before the program in the Mac's file */

/* The Mac game may also be its files in a folder, not on a disk image.
   Then they are gathered in the buffer where the image would be: this
   mark, then for each file its name, a zero, its length and its
   contents. */
static const char loose_mark[8] = "MSLoose";

static int same_name(const char *a, const char *b)
{
	return ms_same_name(a, strlen(a), b, strlen(b));
}

/* Adds the file of that name in the folder, whatever its case. */
static void loose_add(struct ldr_buf *disk, const char *dir, const char *name)
{
	const char *ext = strrchr(name, '.');
	char **list = 0;
	size_t count, i;
	struct stat info;

	count = ext ? ldr_list_files(dir, ext + 1, &list) : 0;
	for (i = 0; i < count; i++)
		if (same_name(ldr_base_name(list[i]), name) && !stat(list[i], &info) &&
			info.st_size <= MAX_DISK_SIZE)
		{
			type32 at;

			ldr_buf_add(disk, name, (type32)strlen(name) + 1);
			at = disk->len;
			ldr_buf_add_be32(disk, 0);
			if (!ldr_append_file(disk, list[i]))
				disk->failed = 1;
			if (!disk->failed)
				put_be32(disk->p + at, disk->len - at - 4);
			break;
		}
	ldr_free_list(list, count);
}

static type8 *loose_read(const struct ldr_buf *disk, const char *name, type32 *length)
{
	type32 at = sizeof(loose_mark);

	while (at < disk->len)
	{
		const char *file = (const char *)disk->p + at;
		type32 size;
		type8 *data;

		at += (type32)strlen(file) + 1;
		size = be32(disk->p + at);
		at += 4;
		if (same_name(file, name))
		{
			if (!(data = malloc(size ? size : 1)))
				return 0;
			memcpy(data, disk->p + at, size);
			*length = size;
			return data;
		}
		at += size;
	}
	return 0;
}

/* Corruption for the ST is not on a disk the ST's system can read. Track
   0 is: a small volume with a program that reads the rest. Tracks 79
   down to 1 of side 0 each have five sectors of 1024 bytes, numbered
   from the track's number plus 172, and together, in that order, they
   are one run of bytes. It starts with a table of 64 offsets into itself,
   as many as are in use and then -1: file n is what is between offset n
   and the next. The program on track 0 loads file 0 and starts it, and
   that loads the game, files 1 and 29. The rest are the pictures. */
#define OWN_TRACKS 79
#define OWN_SECTORS 5
#define OWN_SECTOR_SIZE 1024
#define OWN_FIRST_ID 172
#define OWN_SIZE (OWN_TRACKS * OWN_SECTORS * OWN_SECTOR_SIZE)
#define OWN_TABLE 64

struct own_disk
{
	type8 *bytes;
	type8 have[OWN_TRACKS * OWN_SECTORS];
};

static int own_disk_sector(void *context, int track, int side, const type8 *id,
	const type8 *data, size_t length)
{
	struct own_disk *t = context;
	int number = id[2] - (track + OWN_FIRST_ID);

	if (side == 0 && track >= 1 && track <= OWN_TRACKS && length == OWN_SECTOR_SIZE &&
		number >= 0 && number < OWN_SECTORS)
	{
		number += (OWN_TRACKS - track) * OWN_SECTORS;
		memcpy(t->bytes + number * OWN_SECTOR_SIZE, data, length);
		t->have[number] = 1;
	}
	return 1;
}

/* If the buffer holds an .ipf or .stx image of such a disk, puts its files
   there instead, as loose files named by their numbers, and returns 1. */
static int own_disk_files(struct ldr_buf *disk)
{
	struct own_disk t;
	struct ldr_buf files;
	type32 n, from, to;
	char name[12];
	int complete;

	memset(&t, 0, sizeof(t));
	memset(&files, 0, sizeof(files));
	if (!(t.bytes = malloc(OWN_SIZE)))
		return 0;
	complete = st_disk_ipf_sectors(disk->p, disk->len, own_disk_sector, &t) ||
		st_disk_stx_sectors(disk->p, disk->len, own_disk_sector, &t);
	for (n = 0; n < OWN_TRACKS * OWN_SECTORS; n++)
		complete = complete && t.have[n];
	if (complete)
	{
		ldr_buf_add(&files, loose_mark, sizeof(loose_mark));
		for (n = 0; n + 1 < OWN_TABLE; n++)
		{
			from = be32(t.bytes + 4 * n);
			to = be32(t.bytes + 4 * n + 4);
			if (from < 4 * OWN_TABLE || from >= to || to > OWN_SIZE)
				break;
			snprintf(name, sizeof(name), "%u", (unsigned)n);
			ldr_buf_add(&files, name, (type32)strlen(name) + 1);
			ldr_buf_add_be32(&files, to - from);
			ldr_buf_add(&files, t.bytes + from, to - from);
		}
		complete = n > 0 && !files.failed;
	}
	free(t.bytes);
	if (!complete)
	{
		ldr_buf_free(&files);
		return 0;
	}
	ldr_buf_free(disk);
	*disk = files;
	return 1;
}

static int is_loose(const struct ldr_buf *disk)
{
	return disk->len >= sizeof(loose_mark) &&
		!memcmp(disk->p, loose_mark, sizeof(loose_mark));
}

static type8 *disk_read(const struct ldr_buf *disk, const struct m68k_game *g,
	const char *name, type32 *length)
{
	const char *slash;
	type8 *p;

	if (g->machine != AMIGA)
		return is_loose(disk) ? loose_read(disk, name, length) :
			ldr_disk_read(g->machine, disk, name, length);
	p = ldr_disk_read(AMIGA, disk, name, length);
	/* A cracked disk may have the drawer's files in its root. */
	if (!p && (slash = strrchr(name, '/')))
		p = ldr_disk_read(AMIGA, disk, slash + 1, length);
	return p;
}

/* Parts of the Mac program are stored with every bit inverted, and the
   program puts them right when it starts: a list of pairs of first
   address and end, counted from the base, that ends with -1. */
static int invert_parts(type8 *p, type32 length, const struct m68k_game *g)
{
	type32 at, from, to;

	for (at = g->inverted; at + 8 <= length && be32(p + at) != 0xFFFFFFFF; at += 8)
	{
		from = be32(p + at) + g->base;
		to = be32(p + at + 4) + g->base;
		if (from > to || to > length || (at < to && at + 8 > from))
			return 0;
		for (; from < to; from++)
			p[from] ^= 0xFF;
	}
	return at + 8 <= length;
}

/* Puts the start of the front file before the program and the back file
   after it, as the front file, which is the program that is started, does
   in memory. The header is the front file's, changed to count all of it.
   Frees the program if that fails. */
static type8 *join_parts(const struct ldr_buf *disk, const struct m68k_game *g,
	type8 *program, type32 *length)
{
	type32 front_length = 0, back_length = 0, memory, total;
	type8 *front = g->front ? disk_read(disk, g, g->front, &front_length) : 0;
	type8 *back = disk_read(disk, g, g->back, &back_length);
	type8 *all = 0;

	if (g->back_overlap > *length)
	{
		free(program);
		return 0;
	}
	*length -= g->back_overlap;
	total = g->front_kept + *length + g->back_size;
	if (!g->front)
	{
		/* Only something after it, which its own header counts. */
		if (back && back_length == g->back_size && (all = malloc(total)))
		{
			memcpy(all, program, *length);
			memcpy(all + *length, back, back_length);
			*length = total;
		}
	}
	else if (front && back && front_length == g->front_size &&
		back_length == g->back_size && be16(front) == LDR_PROGRAM_MAGIC &&
		g->front_kept >= LDR_PROGRAM_HEADER && g->front_kept <= front_length &&
		be32(front + 10) <= LDR_PROGRAM_MAX_BSS && (all = malloc(total)))
	{
		memory = LDR_PROGRAM_HEADER + be32(front + 2) + be32(front + 6) + be32(front + 10);
		memcpy(all, front, g->front_kept);
		memcpy(all + g->front_kept, program, *length);
		memcpy(all + g->front_kept + *length, back, back_length);
		put_be32(all + 2, total - LDR_PROGRAM_HEADER);
		put_be32(all + 6, 0);
		put_be32(all + 10, memory > total ? memory - total : 0);
		*length = total;
	}
	free(front);
	free(back);
	free(program);
	return all;
}

/* Reads the game's program from the disk, unscrambled. Returns 0 if the
   disk hasn't got one that every patch fits. */
static type8 *read_program(const struct ldr_buf *disk, const struct m68k_game *g)
{
	type32 length, i;
	type8 *p;
	size_t k;
	int pass;

	if (!(p = disk_read(disk, g, g->program, &length)))
		return 0;
	if (length != g->program_size)
	{
		free(p);
		return 0;
	}
	if (g->machine == MAC && g->packed != PACK_MAC && length > MAC_PREFIX)
	{
		/* A header and the code that unscrambles the rest. */
		length -= MAC_PREFIX;
		memmove(p, p + MAC_PREFIX, length);
	}
	if (g->packed && !(p = g->packed == PACK_ICE ? unpack_68k_ice(p, &length)
			: g->packed == PACK_MAC ? unpack_68k_mac(p, &length)
			: unpack_68k_program(p, &length)))
		return 0;
	if (length < LDR_PROGRAM_HEADER)
	{
		free(p);
		return 0;
	}
	if (be16(p) != LDR_PROGRAM_MAGIC || (g->front && !g->own_header))
		for (pass = 0; pass < 5; pass++)
			for (i = 0; i + 1 < length; i++)
				p[i] ^= p[i + 1];
	if (g->back && !(p = join_parts(disk, g, p, &length)))
		return 0;
	if (length < LDR_PROGRAM_HEADER || be16(p) != LDR_PROGRAM_MAGIC ||
		be32(p + 2) + be32(p + 6) > length - LDR_PROGRAM_HEADER ||
		be32(p + 10) > LDR_PROGRAM_MAX_BSS)
	{
		free(p);
		return 0;
	}
	if (g->inverted && !invert_parts(p, length, g))
	{
		free(p);
		return 0;
	}
	for (k = 0; k < g->patch_count; k++)
	{
		const struct ldr_patch *patch = &g->patches[k];

		if (patch->at + patch->count > length ||
			(memcmp(p + patch->at, patch->old, patch->count) != 0 &&
			 memcmp(p + patch->at, patch->new, patch->count) != 0))
		{
			free(p);
			return 0;
		}
	}
	return p;
}

/* The files this reads: disk images, and the Mac game's own file. */
static const struct
{
	const char *extension;
	int machine;
} kinds[] = {
	{ "adf", AMIGA }, { "st", ATARI_ST }, { "msa", ATARI_ST }, { "ipf", ATARI_ST }, { "stx", ATARI_ST },
	{ "dsk", MAC }, { "img", MAC }, { "image", MAC }, { "ovr", MAC },
};

static int m68k_name_matches(const char *path)
{
	size_t i;

	for (i = 0; i < LDR_COUNT(kinds); i++)
		if (ldr_has_extension(path, kinds[i].extension))
			return 1;
	return 0;
}

/* Finds which game the image in disk is, an image of a disk of the
   machine, or the tracks of one if tracks is 1 (an .ipf or .stx image).
   Frees the image if it is none. */
static const struct m68k_game *open_image(int machine, int tracks,
	struct ldr_buf *disk, type8 **program)
{
	size_t i;

	if (tracks)
	{
		if (disk->failed || !own_disk_files(disk))
			disk->failed = 1;
	}
	else if (machine == ATARI_ST)
		ldr_disk_unpack_msa(disk);
	if (!disk->failed &&
		((machine != AMIGA && is_loose(disk)) || ldr_disk_valid(machine, disk)))
		for (i = 0; i < m68k_game_count; i++)
			if (m68k_games[i].machine == machine &&
				(*program = read_program(disk, &m68k_games[i])))
				return &m68k_games[i];
	ldr_buf_free(disk);
	return 0;
}

/* Reads the image at path and finds which game it is. */
static const struct m68k_game *open_disk(const char *path, struct ldr_buf *disk,
	type8 **program)
{
	size_t i;

	int machine = -1;
	struct stat info;

	for (i = 0; i < LDR_COUNT(kinds); i++)
		if (ldr_has_extension(path, kinds[i].extension))
			machine = kinds[i].machine;

	memset(disk, 0, sizeof(*disk));
	if (machine < 0 || stat(path, &info) || info.st_size > MAX_DISK_SIZE ||
		(!ldr_has_extension(path, "ovr") && !ldr_append_file(disk, path)))
	{
		ldr_buf_free(disk);
		return 0;
	}
	if (ldr_has_extension(path, "ovr"))
	{
		/* The game's file: take the games' files from its folder. */
		int is_dir;
		char *dir = ldr_folder_of(path, &is_dir);

		ldr_buf_add(disk, loose_mark, sizeof(loose_mark));
		for (i = 0; dir && i < m68k_game_count; i++)
			if (m68k_games[i].machine == MAC &&
				same_name(ldr_base_name(path), m68k_games[i].program))
			{
				loose_add(disk, dir, m68k_games[i].program);
				loose_add(disk, dir, m68k_games[i].pictures[0]);
			}
		free(dir);
	}
	else if (is_loose(disk))
		/* A file that only looks like what is built here. */
		disk->failed = 1;
	return open_image(machine, ldr_has_extension(path, "ipf") ||
		ldr_has_extension(path, "stx"), disk, program);
}

/* The same for a file or a folder: the first image of a folder that is a
   game. Writes the image's path if game_path isn't 0. */
static const struct m68k_game *find_disk(const char *path, struct ldr_buf *disk,
	type8 **program, char *game_path, size_t game_path_size)
{
	const struct m68k_game *g = 0;
	char *dir, **list = 0;
	size_t count, i;
	int is_dir;
	size_t kind;

	if (!(dir = ldr_folder_of(path, &is_dir)))
		return 0;
	if (!is_dir)
	{
		if ((g = open_disk(path, disk, program)) && game_path)
			snprintf(game_path, game_path_size, "%s", path);
	}
	else
	{
		for (kind = 0; kind < LDR_COUNT(kinds) && !g; kind++)
		{
			count = ldr_list_files(dir, kinds[kind].extension, &list);
			for (i = 0; i < count && !g; i++)
				if ((g = open_disk(list[i], disk, program)) && game_path)
					snprintf(game_path, game_path_size, "%s", list[i]);
			ldr_free_list(list, count);
		}
	}
	free(dir);
	return g;
}

/* Builds the version 5 story file: the header, the program with its
   patches and with the interpreter's block where its own header was, the
   memory it expects to be clear after it, and two string sections of two
   bytes that nothing reads, as the game's text is in the program. */
static int build_mag(const struct m68k_game *g, type8 *program, struct ldr_buf *out)
{
	type32 image = LDR_PROGRAM_HEADER + be32(program + 2) + be32(program + 6);
	type32 bss = be32(program + 10);
	/* The ST's own loader and the Mac application read the whole file,
	   and the program has data behind what its header counts. */
	type32 size = g->program_size - (g->machine == MAC ? MAC_PREFIX : 0);
	type32 extra = g->machine != AMIGA && size > image ? size - image : 0;
	type8 header[MS_MAG_HEADER_SIZE];
	struct ms_mag_header h = {0};
	size_t k;

	for (k = 0; k < g->patch_count; k++)
		memcpy(program + g->patches[k].at, g->patches[k].new, g->patches[k].count);
	memset(program, 0, LDR_PROGRAM_HEADER);
	memcpy(program, "MSAO", 4);
	put_be32(program + 4, g->entry);
	put_be32(program + 8, g->base);
	put_be32(program + 12, g->status_flag);
	put_be32(program + 16, g->column);
	put_be32(program + 20, g->line_buffer);
	put_be32(program + 24, g->column_bytes);

	h.version = 5;
	h.total = MS_MAG_HEADER_SIZE + image + bss + 4;
	h.code = image + bss;
	h.string1 = 2;
	h.string2 = 2;
	ms_put_mag_header(header, &h);

	ldr_buf_add(out, header, MS_MAG_HEADER_SIZE);
	ldr_buf_add(out, program, image + extra);
	ldr_buf_add_zeros(out, bss + 4 - (extra < bss ? extra : bss));
	return !out->failed;
}

/* A picture file: one picture of a MaPi file. */
static int is_picture(const type8 *p, type32 length)
{
	return length > 0x44 && be16(p + 4) > be16(p + 2) &&
		be16(p + 4) - be16(p + 2) <= 640 && be16(p + 6) && be16(p + 6) <= 400 &&
		be16(p + 0x3C) < 0x100;
}

/* Builds a MaPi file: "MaPi", the file size, an offset for each of the 32
   picture numbers and a zero, then the pictures. A number without a
   picture gets a single black pixel, since the emulator doesn't check.
   The title, if there is one, gets the palettes of its lines from the
   program. Returns 0 if there are no pictures. */
static int build_gfx(const struct m68k_game *g, const struct ldr_buf *disk,
	const type8 *program, struct ldr_buf *out)
{
	type32 slot, length, pictures = 0;
	type32 all_length = 0, count = 0;
	type32 image = LDR_PROGRAM_HEADER + be32(program + 2) + be32(program + 6);
	type8 *file, *all = 0;

	if (g->machine == MAC)
	{
		/* One file: the offset of each picture and of the end, then the
		   pictures. */
		all = disk_read(disk, g, g->pictures[0], &all_length);
		if (all && all_length >= 8 && be32(all) <= all_length)
			count = be32(all) / 4;
	}

	ldr_mapi_begin(out);
	for (slot = 0; slot < LDR_MAPI_SLOTS && !out->failed; slot++)
	{
		ldr_mapi_slot(out, slot);
		file = 0;
		if (g->machine == MAC)
		{
			type32 from = slot + 1 < count ? be32(all + 4 * slot) : 0;
			type32 to = slot + 1 < count ? be32(all + 4 * slot + 4) : 0;

			if (from < to && to <= all_length && (file = malloc(to - from)))
				memcpy(file, all + from, length = to - from);
		}
		else if (slot < g->picture_count)
			file = disk_read(disk, g, g->pictures[slot], &length);
		else if (slot == g->picture_count && g->title_picture)
			file = disk_read(disk, g, g->title_picture, &length);
		if (file && is_picture(file, length))
		{
			ldr_buf_add(out, file, length);
			/* The emulator looks one byte ahead. */
			ldr_buf_add_zeros(out, 1);
			if (g->title_picture && slot == g->picture_count &&
				g->title_palettes + 32 * be16(file + 6) <= image)
				ldr_add_mapi_line_palettes(out, program + g->title_palettes,
					be16(file + 6));
			pictures++;
		}
		else
			ldr_add_mapi_blank(out);
		free(file);
	}
	free(all);
	return ldr_mapi_end(out, pictures);
}

/* Entry points */

static int m68k_load(const char *path, struct ms_loaded_game *game,
	char *err, size_t err_size)
{
	struct ldr_buf disk, mag = LDR_BUF_INIT, gfx = LDR_BUF_INIT;
	const struct m68k_game *g;
	type8 *program;
	int ok;

	if (!(g = find_disk(path, &disk, &program, 0, 0)))
		return -1;
	if ((ok = build_mag(g, program, &mag)))
	{
		int have_gfx = build_gfx(g, &disk, program, &gfx);

		ldr_set_game(game, &mag, &gfx, have_gfx, g->title, g->ifid);
		if (have_gfx && g->title_picture)
		{
			game->title_screen.has_picture = 1;
			game->title_screen.picture = (type32)g->picture_count;
		}
		if (g->amiga_title)
		{
			type32 front_length, picture_length;
			type8 *front = disk_read(&disk, g, g->amiga_title->front,
				&front_length);
			type8 *picture = disk_read(&disk, g, g->amiga_title->picture,
				&picture_length);

			if (front && picture)
				game->title_screen.rgb = amiga_ham_title(front,
					front_length, picture, picture_length, g->amiga_title,
					&game->title_screen.width, &game->title_screen.height);
			free(front);
			free(picture);
			if (front && g->amiga_title->music)
			{
				/* The disk is kept, for ms_title_music(). */
				game->title_tune.disk = disk.p;
				game->title_tune.disk_size = (type32)disk.len;
				game->title_tune.program = g->amiga_title->front;
				disk.p = 0;
				disk.len = 0;
			}
		}
	}
	else
	{
		ldr_buf_free(&mag);
		ldr_set_error(err, err_size, "Out of memory");
	}
	free(program);
	ldr_buf_free(&disk);
	return ok;
}

static int m68k_identify(const char *path, char *ifid, size_t ifid_size,
	char *game_path, size_t game_path_size, const char **title)
{
	struct ldr_buf disk;
	const struct m68k_game *g;
	type8 *program;

	if (!(g = find_disk(path, &disk, &program, game_path, game_path_size)))
		return -1;
	free(program);
	ldr_buf_free(&disk);
	/* find_disk has put the path in game_path already. */
	return ldr_report_identity(ifid, ifid_size, game_path, game_path_size, title,
		g->ifid, g->title, 0);
}

/* Every game is on one disk. Which machine's it is, is told by what is on
   it, as a name would tell it: an .ipf or .stx image (an ST's) by its
   first bytes, the others by which machine's disk it can be read as. */
static int m68k_image(const type8 *data, size_t size, const char **ifid,
	const char **title)
{
	static const int machines[] = { AMIGA, ATARI_ST, MAC };
	int tracks = size >= 4 && (!memcmp(data, "CAPS", 4) || !memcmp(data, "RSY", 4));
	const struct m68k_game *g = 0;
	size_t i;

	if (size > MAX_DISK_SIZE || (size >= sizeof(loose_mark) &&
		!memcmp(data, loose_mark, sizeof(loose_mark))))
		return 0;
	for (i = 0; i < LDR_COUNT(machines) && !g; i++)
	{
		struct ldr_buf disk = LDR_BUF_INIT;
		type8 *program;

		if (tracks && machines[i] != ATARI_ST)
			continue;
		ldr_buf_add(&disk, data, (type32)size);
		if ((g = open_image(machines[i], tracks, &disk, &program)))
		{
			free(program);
			ldr_buf_free(&disk);
		}
	}
	if (!g)
		return 0;
	*ifid = g->ifid;
	*title = g->title;
	return 1;
}

const struct ms_loader ms_loader_68k = {
	m68k_name_matches, m68k_load, m68k_identify, m68k_image
};