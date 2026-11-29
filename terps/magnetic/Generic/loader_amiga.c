/*
 * loader_amiga.c -- the Amiga, Atari ST and Macintosh releases from before
 * Magnetic Windows, from images of their disks: .adf for the Amiga, .st or
 * .msa for the ST, .dsk, .img or .image for the Mac. The Mac's files are
 * taken loose as well.
 *
 * Jinxter, and Corruption for the Amiga, the Atari ST and the Macintosh. The Amiga disk of Jinxter has a
 * small program (j1) that shows
 * the title picture, loads the game (j31) and undoes its scrambling: five
 * passes over the file, each replacing every byte with itself XOR the
 * byte after it. Cracked disks have the file already unscrambled.
 *
 * What comes out is an Atari ST style program (a 0x601a header, no
 * relocations: the code finds everything from the program counter and
 * from a4 and a6) with the game and the Amiga's side of it in one piece:
 * the game is the same 68000 code the other releases of that time carry
 * as data for an interpreter, and the rest opens the screen, draws the
 * text, reads the keyboard and the disk. The game reaches that rest in a
 * handful of places. The loader puts an unimplemented opcode at each, and
 * emu.c, which runs the whole program on the 68000 of m68k.c as a version
 * 5 game, does the work in its place: see native_amiga_call() there for
 * the calls and what they are given.
 *
 * The program is kept whole, header included, so that an address here is
 * an offset into the file j31 once unscrambled. In place of the header
 * goes a block for emu.c: "MSAO", then as longs where the game starts,
 * the value its registers a4 and a6 have there, and the addresses of the
 * flag that is set while the status line is printed, of the column
 * counter that the status line's code spaces up to, and of the buffer
 * that a line of input is read into, and the size in bytes of the column
 * counter.
 *
 * The ST game is the same thing built for the other machine, a program of
 * the same kind (JINXTER.REL) with the same game in it at other addresses
 * and the ST's screen, keyboard and disk code where the Amiga's was. Its
 * loader (JINXTER.TOS) reads the whole file to memory and jumps to its
 * first byte, and the program has data behind the text its header counts,
 * so there the whole file is kept. The one ST disk seen is a cracked copy
 * with four of its thirty pictures (5, 9, 20 and 27) missing and the game
 * changed not to ask for them; an original may not match the patches.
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
 * file can hold; the loader gives them as RGB (amiga_ham_title()).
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
 * its own layout that only an .ipf image holds: see ms_disk_files(). Its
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
 * The disk is an HFS volume (mac_disk.c). A jinxter.ovr outside an image
 * is the game too, with jinxter.pic from the same folder. The archives
 * the game is passed around in (.sit) are not read.
 *
 * The Pawn 2.3 for the Mac is older: Pawn.Ovr is packed, not scrambled
 * (unpack_mac), has no inverted parts, and is the Amiga's code at other
 * addresses. pawn.pic is as Jinxter's, the Amiga's pictures.
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "amiga_disk.h"
#include "amiga_music.h"
#include "st_disk.h"
#include "mac_disk.h"
#include "loader_internal.h"

#define PROGRAM_HEADER 0x1C
#define PIC_SLOTS 32
#define MAX_DISK_SIZE 0x200000
#define MAC_PREFIX 0x8C  /* what is before the program in the Mac's file */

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

/* Jinxter 1.0. The calls are A100 and up; A0FE and A0FF are emu.c's random
   numbers, as in the Magnetic Windows games. */
static const struct patch jinxter_patches[] = {
	/* Print the character in d1 */
	{ 0xDF34, 4, {0x60, 0x00, 0x01, 0xD6}, {0xA1, 0x00, 0x4E, 0x75} },
	/* Read a line */
	{ 0xDF38, 4, {0x60, 0x00, 0x9D, 0x7C}, {0xA1, 0x01, 0x4E, 0x75} },
	/* Wait for a key */
	{ 0x7D20, 4, {0x61, 0x00, 0x63, 0x48}, {0xA1, 0x02, 0x4E, 0x75} },
	/* Load and save a file */
	{ 0xDC08, 4, {0x61, 0x00, 0xFF, 0x2E}, {0xA1, 0x03, 0x4E, 0x75} },
	{ 0xDC20, 4, {0x61, 0x00, 0xFF, 0x42}, {0xA1, 0x04, 0x4E, 0x75} },
	/* Show picture d0 */
	{ 0xE070, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x05, 0x4E, 0x75} },
	/* "Please remove your disk and reset your machine", and an endless
	   loop */
	{ 0xEB1C, 2, {0x61, 0x00}, {0xA1, 0x06} },
	/* Switching between the text and the picture screen, and the
	   printer: nothing to do */
	{ 0x6D7E, 2, {0x48, 0xE7}, {0x4E, 0x75} },
	{ 0x6DD6, 2, {0x48, 0xE7}, {0x4E, 0x75} },
	{ 0x6DF4, 2, {0x2F, 0x00}, {0x4E, 0x75} },
	/* The game breaks lines at the screen's width itself: never */
	{ 0x10EC8, 2, {0x6D, 0x04}, {0x60, 0x04} },
	/* It prints the key it waited for: the interface has shown it */
	{ 0xEB08, 4, {0x4E, 0xAC, 0x05, 0xC4}, {0x4E, 0x71, 0x4E, 0x71} },
	{ 0xEB62, 2, {0x67, 0x04}, {0x60, 0x04} },
	/* Random numbers: one below d1, and a word */
	{ 0x122BA, 4, {0x3F, 0x00, 0x61, 0xA4}, {0xA0, 0xFF, 0x4E, 0x75} },
	{ 0x11FE2, 4, {0x61, 0x00, 0x02, 0x7E}, {0xA0, 0xFE, 0x4E, 0x71} },
	/* After a hundred moves, and after a restore, the game asks for a
	   word from the documentation, once. It is made to return instead,
	   as one of the cracked disks does. */
	{ 0xEBC4, 2, {0x4A, 0x2C}, {0x4E, 0x75} },
	/* Where the game reads a command */
	{ 0x1068C, 2, {0x61, 0x00}, {0xA1, 0x07} },
};

static const char *const jinxter_pictures[] = {
	"j3", "j4", "j5", "j6", "j7", "j8", "j9", "j10", "j11", "j12", "j13",
	"j14", "j15", "j16", "j17", "j18", "j19", "j20", "j21", "j22", "j23",
	"j24", "j25", "j26", "j27", "j28", "j29", "j30", "j73",
};

/* Jinxter for the Atari ST, the same calls. */
static const struct patch jinxter_st_patches[] = {
	/* Print the character in d1 */
	{ 0xA6D6, 4, {0x60, 0x00, 0x01, 0x3C}, {0xA1, 0x00, 0x4E, 0x75} },
	/* Read a line */
	{ 0xA6DA, 4, {0x60, 0x00, 0x9D, 0xE8}, {0xA1, 0x01, 0x4E, 0x75} },
	/* Wait for a key */
	{ 0x4528, 4, {0x61, 0x00, 0x62, 0xE2}, {0xA1, 0x02, 0x4E, 0x75} },
	/* Load and save a file */
	{ 0xA3F4, 4, {0x61, 0x00, 0xFF, 0x48}, {0xA1, 0x03, 0x4E, 0x75} },
	{ 0xA40A, 4, {0x61, 0x00, 0xFF, 0x4E}, {0xA1, 0x04, 0x4E, 0x75} },
	/* Show picture d0 */
	{ 0x9696, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x05, 0x4E, 0x75} },
	/* The message and the endless loop after a quit */
	{ 0xB328, 2, {0x61, 0x00}, {0xA1, 0x06} },
	/* The ends of the three routines that switch the picture, the small
	   text and the printer on and off, after they have changed their
	   flags, which the game looks at: return instead of redrawing */
	{ 0x20FC, 4, {0x4A, 0x2E, 0x99, 0x83}, {0x4C, 0xDF, 0x7F, 0xFF} },
	{ 0x2100, 2, {0x66, 0x0C}, {0x4E, 0x75} },
	/* Line breaks */
	{ 0xD77E, 2, {0x6D, 0x04}, {0x60, 0x04} },
	/* The echo of a key */
	{ 0xB314, 4, {0x4E, 0xAC, 0xCD, 0xD0}, {0x4E, 0x71, 0x4E, 0x71} },
	{ 0xB36E, 2, {0x67, 0x04}, {0x60, 0x04} },
	/* Random numbers */
	{ 0xEBC4, 4, {0x3F, 0x00, 0x61, 0xA4}, {0xA0, 0xFF, 0x4E, 0x75} },
	{ 0xE8E4, 4, {0x61, 0x00, 0x02, 0x86}, {0xA0, 0xFE, 0x4E, 0x71} },
	/* The word from the documentation */
	{ 0xB44E, 2, {0x4A, 0x2C}, {0x4E, 0x75} },
	/* Where the game reads a command */
	{ 0xCF2A, 2, {0x61, 0x00}, {0xA1, 0x07} },
};

static const char *const jinxter_st_pictures[] = {
	"00", "01", "02", "03", "04", "05", "06", "07", "08", "09", "0A", "0B",
	"0C", "0D", "0E", "0F", "10", "11", "12", "13", "14", "15", "16", "17",
	"18", "19", "1A", "1B", "1C",
};

/* Jinxter 1.2 for the Macintosh. Here the machine's side is not all in
   the program: for files and to end, it calls the application that loaded
   it, through a table it was given. Those calls are replaced whole. */
static const struct patch jinxter_mac_patches[] = {
	/* Print the character in d1 */
	{ 0xA376, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x00, 0x4E, 0x75} },
	/* Read a line */
	{ 0x419E, 4, {0x48, 0xE7, 0xFF, 0xBC}, {0xA1, 0x01, 0x4E, 0x75} },
	/* Wait for a key */
	{ 0x4202, 4, {0x61, 0x00, 0x60, 0xDC}, {0xA1, 0x02, 0x4E, 0x75} },
	/* Load and save a file. The application asks for its name, so there
	   is none here: a0 is cleared first. The X flag is cleared after:
	   the game scrambles what it saves with numbers that depend on the
	   flag, and unscrambles it after these calls. */
	{ 0x407E, 2, {0x48, 0xE7}, {0x91, 0xC8} },
	{ 0x4080, 4, {0xFE, 0xFE, 0x61, 0x00}, {0xA1, 0x03, 0x02, 0x3C} },
	{ 0x4084, 4, {0x62, 0x5C, 0x61, 0x00}, {0x00, 0xEF, 0x4E, 0x75} },
	{ 0x4034, 2, {0x48, 0xE7}, {0x91, 0xC8} },
	{ 0x4036, 4, {0xFE, 0xFE, 0x61, 0x00}, {0xA1, 0x04, 0x02, 0x3C} },
	{ 0x403A, 4, {0x62, 0xA6, 0x61, 0x00}, {0x00, 0xEF, 0x4E, 0x75} },
	/* Show picture d0 */
	{ 0xA2E6, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x05, 0x4E, 0x75} },
	/* The ends of the routines that switch the picture, the small text
	   and the printer on and off: return instead of redrawing */
	{ 0x3044, 4, {0x4A, 0x2E, 0x95, 0xFB}, {0x4C, 0xDF, 0x7F, 0xFF} },
	{ 0x3048, 2, {0x66, 0x0C}, {0x4E, 0x75} },
	/* Back to the application: the end */
	{ 0x3FFE, 4, {0x61, 0x00, 0x62, 0xE0}, {0xA1, 0x06, 0x4E, 0x75} },
	/* Line breaks */
	{ 0xCFD8, 2, {0x6D, 0x04}, {0x60, 0x04} },
	/* The echo of a key */
	{ 0xAC3C, 4, {0x4E, 0xAC, 0xC8, 0xDE}, {0x4E, 0x71, 0x4E, 0x71} },
	{ 0xAC9A, 2, {0x67, 0x04}, {0x60, 0x04} },
	/* Random numbers */
	{ 0xE434, 4, {0x3F, 0x00, 0x61, 0xA4}, {0xA0, 0xFF, 0x4E, 0x75} },
	{ 0xE152, 4, {0x61, 0x00, 0x02, 0x88}, {0xA0, 0xFE, 0x4E, 0x71} },
	/* The word from the documentation */
	{ 0xAD76, 2, {0x4A, 0x2C}, {0x4E, 0x75} },
	/* Where the game reads a command */
	{ 0xC790, 2, {0x61, 0x00}, {0xA1, 0x07} },
};

/* One file with all the pictures. */
static const char *const jinxter_mac_pictures[] = { "jinxter.pic" };

/* Corruption 1.11 for the Amiga, the same calls. */
static const struct patch corruption_patches[] = {
	/* Print the character in d1 */
	{ 0x9AF8, 4, {0x60, 0x00, 0x01, 0x3A}, {0xA1, 0x00, 0x4E, 0x75} },
	/* Read a line */
	{ 0x9AFC, 4, {0x60, 0x00, 0xA9, 0x7E}, {0xA1, 0x01, 0x4E, 0x75} },
	/* Wait for a key */
	{ 0x44E6, 4, {0x61, 0x00, 0x57, 0x46}, {0xA1, 0x02, 0x4E, 0x75} },
	/* Load and save a file */
	{ 0x972A, 4, {0x61, 0x00, 0xFE, 0xBC}, {0xA1, 0x03, 0x4E, 0x75} },
	{ 0x9744, 4, {0x61, 0x00, 0xFF, 0x38}, {0xA1, 0x04, 0x4E, 0x75} },
	/* Show picture d0 */
	{ 0x8864, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x05, 0x4E, 0x75} },
	/* The last message and the endless loop after a quit */
	{ 0xA654, 2, {0x4E, 0xAC}, {0xA1, 0x06} },
	/* Switching between the text and the picture screen, and the
	   printer: nothing to do */
	{ 0x30B2, 2, {0x48, 0xE7}, {0x4E, 0x75} },
	{ 0x310A, 2, {0x48, 0xE7}, {0x4E, 0x75} },
	{ 0x3128, 2, {0x2F, 0x00}, {0x4E, 0x75} },
	/* Line breaks */
	{ 0xC4FE, 2, {0x6D, 0x04}, {0x60, 0x04} },
	/* The echo of a key */
	{ 0xA640, 4, {0x4E, 0xAC, 0xC9, 0x7C}, {0x4E, 0x71, 0x4E, 0x71} },
	{ 0xA69A, 2, {0x67, 0x04}, {0x60, 0x04} },
	/* A random number below d1 */
	{ 0xE784, 4, {0x3F, 0x00, 0x61, 0xA4}, {0xA0, 0xFF, 0x4E, 0x75} },
	/* Where the game reads a command */
	{ 0xBC0E, 2, {0x61, 0x00}, {0xA1, 0x07} },
};

static const char *const corruption_pictures[] = {
	"c16", "c17", "c18", "c19", "c20", "c21", "c22", "c23", "c24", "c25",
	"c26", "c27", "c28", "c29", "c30", "c31", "c32", "c33", "c34", "c35",
	"c36", "c37", "c41", "c38", "c39", "c40",
};

/* Corruption 1.11 for the Macintosh, as Jinxter there. It has no random
   number call of the second kind and asks for no word. */
static const struct patch corruption_mac_patches[] = {
	/* Print the character in d1 */
	{ 0x7BB2, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x00, 0x4E, 0x75} },
	/* Read a line */
	{ 0x26C0, 4, {0x48, 0xE7, 0xFF, 0xBC}, {0xA1, 0x01, 0x4E, 0x75} },
	/* Wait for a key */
	{ 0x2724, 4, {0x61, 0x00, 0x54, 0x86}, {0xA1, 0x02, 0x4E, 0x75} },
	/* Load and save a file */
	{ 0x1E34, 2, {0x48, 0xE7}, {0x91, 0xC8} },
	{ 0x1E36, 4, {0xFE, 0xFE, 0x61, 0x00}, {0xA1, 0x03, 0x02, 0x3C} },
	{ 0x1E3A, 4, {0x5D, 0x72, 0x61, 0x00}, {0x00, 0xEF, 0x4E, 0x75} },
	{ 0x1DEA, 2, {0x48, 0xE7}, {0x91, 0xC8} },
	{ 0x1DEC, 4, {0xFE, 0xFE, 0x61, 0x00}, {0xA1, 0x04, 0x02, 0x3C} },
	{ 0x1DF0, 4, {0x5D, 0xBC, 0x61, 0x00}, {0x00, 0xEF, 0x4E, 0x75} },
	/* Show picture d0 */
	{ 0x6AA8, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x05, 0x4E, 0x75} },
	/* The ends of the routines that switch modes */
	{ 0x0CFC, 4, {0x4A, 0x2E, 0x96, 0x23}, {0x4C, 0xDF, 0x7F, 0xFF} },
	{ 0x0D00, 2, {0x66, 0x0C}, {0x4E, 0x75} },
	/* Back to the application: the end */
	{ 0x1DD0, 4, {0x61, 0x00, 0x5D, 0xDA}, {0xA1, 0x06, 0x4E, 0x75} },
	/* Line breaks */
	{ 0xA316, 2, {0x6D, 0x04}, {0x60, 0x04} },
	/* The echo of a key */
	{ 0x84A2, 4, {0x4E, 0xAC, 0xB1, 0xCC}, {0x4E, 0x71, 0x4E, 0x71} },
	{ 0x8500, 2, {0x67, 0x04}, {0x60, 0x04} },
	/* Random numbers */
	{ 0xC59E, 4, {0x3F, 0x00, 0x61, 0xA4}, {0xA0, 0xFF, 0x4E, 0x75} },
	/* Where the game reads a command */
	{ 0x9A26, 2, {0x61, 0x00}, {0xA1, 0x07} },
};

static const char *const corruption_mac_pictures[] = { "Corruption.pic" };

/* Corruption 1.9 for the Atari ST, as Jinxter there. */
static const struct patch corruption_st_patches[] = {
	/* Print the character in d1 */
	{ 0x89CA, 4, {0x60, 0x00, 0x01, 0x3A}, {0xA1, 0x00, 0x4E, 0x75} },
	/* Read a line */
	{ 0x89CE, 4, {0x60, 0x00, 0xAA, 0xCE}, {0xA1, 0x01, 0x4E, 0x75} },
	/* Wait for a key */
	{ 0x3502, 4, {0x61, 0x00, 0x55, 0xFC}, {0xA1, 0x02, 0x4E, 0x75} },
	/* Load and save a file */
	{ 0x864A, 4, {0x61, 0x00, 0xFF, 0x48}, {0xA1, 0x03, 0x4E, 0x75} },
	{ 0x8664, 4, {0x61, 0x00, 0xFF, 0x4A}, {0xA1, 0x04, 0x4E, 0x75} },
	/* Show picture d0 */
	{ 0x78AE, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x05, 0x4E, 0x75} },
	/* The call after a quit that does not return */
	{ 0x9614, 2, {0x4E, 0xAC}, {0xA1, 0x06} },
	/* The ends of the routines that switch modes */
	{ 0x1012, 4, {0x4A, 0x2E, 0x99, 0xA3}, {0x4C, 0xDF, 0x7F, 0xFF} },
	{ 0x1016, 2, {0x66, 0x0C}, {0x4E, 0x75} },
	/* Line breaks */
	{ 0xB51E, 2, {0x6D, 0x04}, {0x60, 0x04} },
	/* The echo of a key */
	{ 0x9600, 4, {0x4E, 0xAC, 0xBF, 0xAA}, {0x4E, 0x71, 0x4E, 0x71} },
	{ 0x965A, 2, {0x67, 0x04}, {0x60, 0x04} },
	/* Random numbers */
	{ 0xD7B4, 4, {0x3F, 0x00, 0x61, 0xA4}, {0xA0, 0xFF, 0x4E, 0x75} },
	/* Where the game reads a command */
	{ 0xAC2E, 2, {0x61, 0x00}, {0xA1, 0x07} },
};

/* The disk has numbers for names: see ms_disk_files(). */
static const char *const corruption_st_pictures[] = {
	"2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14",
	"15", "16", "17", "18", "19", "20", "21", "22", "23", "24", "25", "26",
	"27",
};

/* Fish! 1.03 for the Amiga. */
static const struct patch fish_patches[] = {
	/* Print the character in d1 */
	{ 0xD9BA, 4, {0x60, 0x00, 0x01, 0x86}, {0xA1, 0x00, 0x4E, 0x75} },
	/* Read a line */
	{ 0xD9BE, 4, {0x60, 0x00, 0xE8, 0xAC}, {0xA1, 0x01, 0x4E, 0x75} },
	/* Wait for a key */
	{ 0xC2D6, 4, {0x61, 0x00, 0x14, 0x80}, {0xA1, 0x02, 0x4E, 0x75} },
	/* Load and save a file */
	{ 0xD2B6, 4, {0x61, 0x00, 0xFE, 0xBC}, {0xA1, 0x03, 0x4E, 0x75} },
	{ 0xD2D0, 4, {0x61, 0x00, 0xFF, 0x38}, {0xA1, 0x04, 0x4E, 0x75} },
	/* Show picture d0 */
	{ 0xCAEC, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x05, 0x4E, 0x75} },
	/* The last message and the endless loop after a quit */
	{ 0xF824, 2, {0x4E, 0xAC}, {0xA1, 0x06} },
	/* Switching between the text and the picture screen, and the
	   printer: nothing to do */
	{ 0x8B6E, 2, {0x48, 0xE7}, {0x4E, 0x75} },
	{ 0x8BC6, 2, {0x48, 0xE7}, {0x4E, 0x75} },
	{ 0x8BE4, 2, {0x2F, 0x00}, {0x4E, 0x75} },
	/* Line breaks */
	{ 0x10868, 2, {0x6D, 0x04}, {0x60, 0x04} },
	/* The echo of a key */
	{ 0xF810, 4, {0x4E, 0xAC, 0x4F, 0xD6}, {0x4E, 0x71, 0x4E, 0x71} },
	{ 0xE402, 2, {0x67, 0x04}, {0x60, 0x04} },
	/* Random numbers: one below d1, and a word */
	{ 0x11EE0, 4, {0x3F, 0x00, 0x61, 0xA4}, {0xA0, 0xFF, 0x4E, 0x75} },
	{ 0x11AB4, 4, {0x61, 0x00, 0x03, 0xD2}, {0xA0, 0xFE, 0x4E, 0x71} },
	/* The word from the documentation */
	{ 0xE464, 2, {0x4A, 0x2C}, {0x4E, 0x75} },
	/* Where the game reads a command */
	{ 0xF966, 2, {0x61, 0x00}, {0xA1, 0x07} },
};

static const char *const fish_pictures[] = {
	"f14", "f15", "f16", "f17", "f18", "f19", "f20", "f21", "f22", "f23", "f24",
	"f25", "f26", "f27", "f28", "f29", "f30", "f31", "f32", "f33", "f34",
	"f35", "f36", "f37", "f38", "f39", "f40",
};

/* Myth 1.0 for the Amiga: Fish!'s code, in one plain file. It has no
   question for a word from the documentation, and its only other use of
   the random numbers is to decipher part of itself as it starts, which
   is left to run. */
static const struct patch myth_patches[] = {
	/* Print the character in d1 */
	{ 0xBAFA, 4, {0x60, 0x00, 0x01, 0x88}, {0xA1, 0x00, 0x4E, 0x75} },
	/* Read a line */
	{ 0xBAFE, 4, {0x60, 0x00, 0xE8, 0xD0}, {0xA1, 0x01, 0x4E, 0x75} },
	/* Wait for a key */
	{ 0xA43A, 4, {0x61, 0x00, 0x13, 0xE8}, {0xA1, 0x02, 0x4E, 0x75} },
	/* Load and save a file */
	{ 0xB33A, 4, {0x61, 0x00, 0xFE, 0xBC}, {0xA1, 0x03, 0x4E, 0x75} },
	{ 0xB354, 4, {0x61, 0x00, 0xFF, 0x38}, {0xA1, 0x04, 0x4E, 0x75} },
	/* Show picture d0 */
	{ 0xAC4C, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x05, 0x4E, 0x75} },
	/* The last message and the endless loop after a quit */
	{ 0xDBC4, 2, {0x4E, 0xAC}, {0xA1, 0x06} },
	/* Switching between the text and the picture screen, and the
	   printer: nothing to do */
	{ 0x7912, 2, {0x48, 0xE7}, {0x4E, 0x75} },
	{ 0x796A, 2, {0x48, 0xE7}, {0x4E, 0x75} },
	{ 0x7988, 2, {0x2F, 0x00}, {0x4E, 0x75} },
	/* Line breaks */
	{ 0xE982, 2, {0x6D, 0x04}, {0x60, 0x04} },
	/* The echo of a key */
	{ 0xDBB0, 4, {0x4E, 0xAC, 0x36, 0xF8}, {0x4E, 0x71, 0x4E, 0x71} },
	{ 0xC5EE, 2, {0x67, 0x04}, {0x60, 0x04} },
	/* Random numbers: one below d1 */
	{ 0xFEBC, 4, {0x3F, 0x00, 0x61, 0xA4}, {0xA0, 0xFF, 0x4E, 0x75} },
	/* Where the game reads a command */
	{ 0xDCD6, 2, {0x61, 0x00}, {0xA1, 0x07} },
};

static const char *const myth_pictures[] = { "m16", "m17", "m18", "m19" };

/* Fish! 1.0 for the Atari ST, on a disk like Corruption's. */
static const struct patch fish_st_patches[] = {
	/* Print the character in d1 */
	{ 0x9D4A, 4, {0x60, 0x00, 0xF9, 0xD0}, {0xA1, 0x00, 0x4E, 0x75} },
	/* Read a line */
	{ 0x9D4E, 4, {0x60, 0x00, 0x07, 0x6C}, {0xA1, 0x01, 0x4E, 0x75} },
	/* Wait for a key */
	{ 0xA520, 4, {0x61, 0x00, 0xF1, 0xF2}, {0xA1, 0x02, 0x4E, 0x75} },
	/* Load and save a file */
	{ 0x94A8, 4, {0x61, 0x00, 0xFF, 0x48}, {0xA1, 0x03, 0x4E, 0x75} },
	{ 0x94C2, 4, {0x61, 0x00, 0xFF, 0x4A}, {0xA1, 0x04, 0x4E, 0x75} },
	/* Show picture d0 */
	{ 0x88C2, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x05, 0x4E, 0x75} },
	/* The call after a quit that does not return */
	{ 0xBC20, 2, {0x4E, 0xAC}, {0xA1, 0x06} },
	/* The ends of the routines that switch modes */
	{ 0x25A8, 4, {0x4A, 0x2E, 0x99, 0x83}, {0x4C, 0xDF, 0x7F, 0xFF} },
	{ 0x25AC, 2, {0x66, 0x0C}, {0x4E, 0x75} },
	/* Line breaks */
	{ 0xCBC6, 2, {0x6D, 0x04}, {0x60, 0x04} },
	/* The echo of a key */
	{ 0xBC0C, 4, {0x4E, 0xAC, 0xCD, 0xF0}, {0x4E, 0x71, 0x4E, 0x71} },
	{ 0xA466, 2, {0x67, 0x04}, {0x60, 0x04} },
	/* Random numbers */
	{ 0xE26C, 4, {0x3F, 0x00, 0x61, 0xA4}, {0xA0, 0xFF, 0x4E, 0x75} },
	{ 0xDE38, 4, {0x61, 0x00, 0x03, 0xDA}, {0xA0, 0xFE, 0x4E, 0x71} },
	/* The question for a word from the documentation */
	{ 0xA792, 2, {0x4A, 0x2C}, {0x4E, 0x75} },
	/* Where the game reads a command */
	{ 0xBD5E, 2, {0x61, 0x00}, {0xA1, 0x07} },
};

static const char *const fish_st_pictures[] = {
	"2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14",
	"15", "16", "17", "18", "19", "20", "21", "22", "23", "24", "25", "26",
	"27", "28",
};

/* The Pawn 2.2 for the Amiga. The game and the code that starts it are
   one scrambled file; the game begins further in. */
static const struct patch pawn_patches[] = {
	/* Print the character in d1 */
	{ 0x3F4A, 4, {0x60, 0x00, 0xD3, 0x7C}, {0xA1, 0x00, 0x4E, 0x75} },
	/* Read a line */
	{ 0x3F4E, 4, {0x60, 0x00, 0xD8, 0x3C}, {0xA1, 0x01, 0x4E, 0x75} },
	/* Wait for a key */
	{ 0x17F2, 4, {0x4D, 0xFA, 0xE8, 0x28}, {0xA1, 0x02, 0x4E, 0x75} },
	/* Load and save a file */
	{ 0x7C1E, 4, {0x61, 0x00, 0xFF, 0x2E}, {0xA1, 0x03, 0x4E, 0x75} },
	{ 0x7C36, 4, {0x61, 0x00, 0xFF, 0x42}, {0xA1, 0x04, 0x4E, 0x75} },
	/* Show picture d0 */
	{ 0x73BC, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x05, 0x4E, 0x75} },
	/* The call after a quit, before an endless loop */
	{ 0x7EC4, 2, {0x61, 0x00}, {0xA1, 0x06} },
	/* Switching between the text and the picture screen, and the
	   colour of the pointer: nothing to do */
	{ 0x426, 2, {0x48, 0xE7}, {0x4E, 0x75} },
	{ 0x47E, 2, {0x48, 0xE7}, {0x4E, 0x75} },
	{ 0x49C, 2, {0x2F, 0x00}, {0x4E, 0x75} },
	/* Line breaks */
	{ 0x8672, 2, {0x6D, 0x04}, {0x60, 0x04} },
	/* The echo of a key */
	{ 0x7EA8, 4, {0x61, 0x00, 0x07, 0xE4}, {0x4E, 0x71, 0x4E, 0x71} },
	{ 0x7FBA, 2, {0x67, 0x04}, {0x60, 0x04} },
	/* Random numbers: one below d1, and a word */
	{ 0x7340, 4, {0x3F, 0x00, 0x61, 0xA4}, {0xA0, 0xFF, 0x4E, 0x75} },
	{ 0xBF3E, 4, {0x61, 0x00, 0xB3, 0xA8}, {0xA0, 0xFE, 0x4E, 0x71} },
	/* The word from the documentation */
	{ 0x88AE, 2, {0x4A, 0x2C}, {0x4E, 0x75} },
	/* Where the game reads a command */
	{ 0xB4BE, 2, {0x61, 0x00}, {0xA1, 0x07} },
};

#define PAWN_DIR "ThePawn/"
static const char *const pawn_pictures[] = {
	PAWN_DIR "Pawn1", PAWN_DIR "Pawn2", PAWN_DIR "Pawn3", PAWN_DIR "Pawn4",
	PAWN_DIR "Pawn5", PAWN_DIR "Pawn6", PAWN_DIR "Pawn7", PAWN_DIR "Pawn8",
	PAWN_DIR "Pawn9", PAWN_DIR "Pawn10", PAWN_DIR "Pawn11", PAWN_DIR "Pawn12",
	PAWN_DIR "Pawn13", PAWN_DIR "Pawn14", PAWN_DIR "Pawn15",
	PAWN_DIR "Pawn17", PAWN_DIR "Pawn18", PAWN_DIR "Pawn19",
	PAWN_DIR "Pawn20", PAWN_DIR "Pawn21", PAWN_DIR "Pawn23",
	PAWN_DIR "Pawn24", PAWN_DIR "Pawn25", PAWN_DIR "Pawn27",
	PAWN_DIR "Pawn28", PAWN_DIR "Pawn29", PAWN_DIR "Pawn30",
	PAWN_DIR "Pawn32", PAWN_DIR "Pawn33", PAWN_DIR "Pawn34",
};

/* The Pawn for the Atari ST: older code than the Amiga's 2.2, one plain
   program. Its picture routine deciphers part of itself before it runs;
   it is replaced whole. EQ.DAT, the title picture, is not one the game
   shows. One cracked disk has the same program packed with Pack-Ice. */
static const struct patch pawn_st_patches[] = {
	/* Print the character in d1 */
	{ 0x3F40, 4, {0x60, 0x00, 0xC2, 0x52}, {0xA1, 0x00, 0x4E, 0x75} },
	/* Read a line */
	{ 0x3F44, 4, {0x60, 0x00, 0xE3, 0x36}, {0xA1, 0x01, 0x4E, 0x75} },
	/* Wait for a key */
	{ 0x22DC, 4, {0x4D, 0xFA, 0xDD, 0x3E}, {0xA1, 0x02, 0x4E, 0x75} },
	/* Load and save a file */
	{ 0x718E, 4, {0x61, 0x00, 0xFF, 0x48}, {0xA1, 0x03, 0x4E, 0x75} },
	{ 0x71A4, 4, {0x61, 0x00, 0xFF, 0x4E}, {0xA1, 0x04, 0x4E, 0x75} },
	/* Show picture d0 */
	{ 0xDC8, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x05, 0x4E, 0x75} },
	/* What is done after a quit */
	{ 0x827A, 2, {0x4D, 0xEC}, {0xA1, 0x06} },
	/* Line breaks */
	{ 0x7E4A, 2, {0x6D, 0x04}, {0x60, 0x04} },
	/* The echo of a key */
	{ 0x8266, 4, {0x61, 0x00, 0xFB, 0xFE}, {0x4E, 0x71, 0x4E, 0x71} },
	{ 0x8402, 2, {0x67, 0x04}, {0x60, 0x04} },
	/* Random numbers: one below d1, and a word */
	{ 0x7414, 4, {0x3F, 0x00, 0x61, 0xA4}, {0xA0, 0xFF, 0x4E, 0x75} },
	{ 0xBC1E, 4, {0x61, 0x00, 0xB7, 0x9C}, {0xA0, 0xFE, 0x4E, 0x71} },
	/* Where the game reads a command */
	{ 0xB19E, 2, {0x61, 0x00}, {0xA1, 0x07} },
};

#define PAWN_ST_DIR "MOUSI/"
static const char *const pawn_st_pictures[] = {
	PAWN_ST_DIR "AP.DAT", PAWN_ST_DIR "BP.DAT", PAWN_ST_DIR "CP.DAT",
	PAWN_ST_DIR "DP.DAT", PAWN_ST_DIR "EP.DAT", PAWN_ST_DIR "FP.DAT",
	PAWN_ST_DIR "GP.DAT", PAWN_ST_DIR "HP.DAT", PAWN_ST_DIR "IP.DAT",
	PAWN_ST_DIR "JP.DAT", PAWN_ST_DIR "KP.DAT", PAWN_ST_DIR "LP.DAT",
	PAWN_ST_DIR "MP.DAT", PAWN_ST_DIR "NP.DAT", PAWN_ST_DIR "OP.DAT",
	PAWN_ST_DIR "PP.DAT", PAWN_ST_DIR "QP.DAT", PAWN_ST_DIR "RP.DAT",
	PAWN_ST_DIR "SP.DAT", PAWN_ST_DIR "TP.DAT", PAWN_ST_DIR "UP.DAT",
	PAWN_ST_DIR "VP.DAT", PAWN_ST_DIR "WP.DAT", PAWN_ST_DIR "XP.DAT",
	PAWN_ST_DIR "YP.DAT", PAWN_ST_DIR "ZP.DAT", PAWN_ST_DIR "AQ.DAT",
	PAWN_ST_DIR "BQ.DAT", PAWN_ST_DIR "CQ.DAT", PAWN_ST_DIR "DQ.DAT",
};

/* The Pawn 2.3 for the Macintosh: the Amiga's code with the Mac's
   screen under it, and calls to the application for files and to end,
   as in Jinxter there. The program's file is packed in a way of its
   own, see unpack_mac(). */
static const struct patch pawn_mac_patches[] = {
	/* Print the character in d1 */
	{ 0x34CA, 4, {0x60, 0x00, 0xD1, 0x38}, {0xA1, 0x00, 0x4E, 0x75} },
	/* Read a line */
	{ 0x34CE, 4, {0x60, 0x00, 0xDB, 0x34}, {0xA1, 0x01, 0x4E, 0x75} },
	/* Wait for a key */
	{ 0x1068, 4, {0x4D, 0xFA, 0xEF, 0xB2}, {0xA1, 0x02, 0x4E, 0x75} },
	/* Load and save a file, as Jinxter for the Mac does: the application
	   asks for the name */
	{ 0x753C, 2, {0x48, 0xE7}, {0x91, 0xC8} },
	{ 0x753E, 4, {0xFE, 0xFE, 0x4D, 0xFA}, {0xA1, 0x03, 0x02, 0x3C} },
	{ 0x7542, 4, {0x8A, 0xDA, 0x61, 0x00}, {0x00, 0xEF, 0x4E, 0x75} },
	{ 0x74F2, 2, {0x48, 0xE7}, {0x91, 0xC8} },
	{ 0x74F4, 4, {0xFE, 0xFE, 0x4D, 0xFA}, {0xA1, 0x04, 0x02, 0x3C} },
	{ 0x74F8, 4, {0x8B, 0x24, 0x61, 0x00}, {0x00, 0xEF, 0x4E, 0x75} },
	/* Show picture d0 */
	{ 0x6888, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x05, 0x4E, 0x75} },
	/* Back to the application: the end */
	{ 0x70E4, 4, {0x60, 0x00, 0x03, 0xDE}, {0xA1, 0x06, 0x4E, 0x75} },
	/* The ends of the routines that switch modes */
	{ 0x09C6, 4, {0x61, 0x00, 0x00, 0x42}, {0x4C, 0xDF, 0x7F, 0xFF} },
	{ 0x09CA, 2, {0x30, 0x2E}, {0x4E, 0x75} },
	/* Line breaks */
	{ 0x7A32, 2, {0x6D, 0x04}, {0x60, 0x04} },
	/* The echo of a key */
	{ 0x70C8, 4, {0x61, 0x00, 0x09, 0x84}, {0x4E, 0x71, 0x4E, 0x71} },
	{ 0x7216, 2, {0x67, 0x04}, {0x60, 0x04} },
	/* Random numbers: one below d1, and a word */
	{ 0x680C, 4, {0x3F, 0x00, 0x61, 0xA4}, {0xA0, 0xFF, 0x4E, 0x75} },
	{ 0xCF5A, 4, {0x61, 0x00, 0x98, 0x58}, {0xA0, 0xFE, 0x4E, 0x71} },
	/* The word from the documentation */
	{ 0x7BBE, 2, {0x4A, 0x2C}, {0x4E, 0x75} },
	/* Where the game reads a command */
	{ 0xA7FA, 2, {0x61, 0x00}, {0xA1, 0x07} },
};

static const char *const pawn_mac_pictures[] = { "pawn.pic" };

/* The Guild of Thieves for the Amiga: the ST's game, in one scrambled
   file. This is the release whose disk calls itself version 1.01. */
static const struct patch guild_patches[] = {
	/* Print the character in d1 */
	{ 0x7696, 4, {0x60, 0x00, 0x0F, 0x94}, {0xA1, 0x00, 0x4E, 0x75} },
	/* Read a line */
	{ 0x769A, 4, {0x60, 0x00, 0x11, 0xCC}, {0xA1, 0x01, 0x4E, 0x75} },
	/* Wait for a key */
	{ 0x88D2, 4, {0x61, 0x00, 0xF5, 0x0C}, {0xA1, 0x02, 0x4E, 0x75} },
	/* Load and save a file */
	{ 0xAF0A, 4, {0x61, 0x00, 0xFF, 0x2E}, {0xA1, 0x03, 0x4E, 0x75} },
	{ 0xAF22, 4, {0x61, 0x00, 0xFF, 0x42}, {0xA1, 0x04, 0x4E, 0x75} },
	/* Show picture d0 */
	{ 0xBA30, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x05, 0x4E, 0x75} },
	/* The call after a quit that does not return */
	{ 0xA942, 2, {0x61, 0x00}, {0xA1, 0x06} },
	/* Switching between the text and the picture screen, and the
	   colour of the pointer: nothing to do */
	{ 0x7088, 2, {0x48, 0xE7}, {0x4E, 0x75} },
	{ 0x70E0, 2, {0x48, 0xE7}, {0x4E, 0x75} },
	{ 0x70FE, 2, {0x2F, 0x00}, {0x4E, 0x75} },
	/* Line breaks */
	{ 0xB9D0, 2, {0x6D, 0x04}, {0x60, 0x04} },
	/* The echo of a key */
	{ 0xA92E, 4, {0x61, 0x00, 0x10, 0xBC}, {0x4E, 0x71, 0x4E, 0x71} },
	{ 0xAA28, 2, {0x67, 0x04}, {0x60, 0x04} },
	/* Random numbers: one below d1, and a word */
	{ 0xB018, 4, {0x3F, 0x00, 0x61, 0xA4}, {0xA0, 0xFF, 0x4E, 0x75} },
	{ 0xE80C, 4, {0x61, 0x00, 0xC7, 0xB2}, {0xA0, 0xFE, 0x4E, 0x71} },
	/* The word from the documentation */
	{ 0x855A, 2, {0x4A, 0x2C}, {0x4E, 0x75} },
	/* Where the game reads a command */
	{ 0x10BF0, 2, {0x61, 0x00}, {0xA1, 0x07} },
};

/* The release before it, whose disk has no version. */
static const struct patch guild_old_patches[] = {
	{ 0x768A, 4, {0x60, 0x00, 0x0F, 0xE0}, {0xA1, 0x00, 0x4E, 0x75} },
	{ 0x768E, 4, {0x60, 0x00, 0x12, 0x18}, {0xA1, 0x01, 0x4E, 0x75} },
	{ 0x8912, 4, {0x61, 0x00, 0xF4, 0xC0}, {0xA1, 0x02, 0x4E, 0x75} },
	{ 0xAF4A, 4, {0x61, 0x00, 0xFF, 0x2E}, {0xA1, 0x03, 0x4E, 0x75} },
	{ 0xAF62, 4, {0x61, 0x00, 0xFF, 0x42}, {0xA1, 0x04, 0x4E, 0x75} },
	{ 0xBA70, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x05, 0x4E, 0x75} },
	{ 0xA982, 2, {0x61, 0x00}, {0xA1, 0x06} },
	{ 0x707A, 2, {0x48, 0xE7}, {0x4E, 0x75} },
	{ 0x70D2, 2, {0x48, 0xE7}, {0x4E, 0x75} },
	{ 0x70F0, 2, {0x2F, 0x00}, {0x4E, 0x75} },
	{ 0xBA10, 2, {0x6D, 0x04}, {0x60, 0x04} },
	{ 0xA96E, 4, {0x61, 0x00, 0x10, 0xBC}, {0x4E, 0x71, 0x4E, 0x71} },
	{ 0xAA68, 2, {0x67, 0x04}, {0x60, 0x04} },
	{ 0xB058, 4, {0x3F, 0x00, 0x61, 0xA4}, {0xA0, 0xFF, 0x4E, 0x75} },
	{ 0xE84C, 4, {0x61, 0x00, 0xC7, 0xB2}, {0xA0, 0xFE, 0x4E, 0x71} },
	{ 0x859A, 2, {0x4A, 0x2C}, {0x4E, 0x75} },
	{ 0x10C30, 2, {0x61, 0x00}, {0xA1, 0x07} },
};

#define GUILD_DIR "The Guild Of Thieves/"
static const char *const guild_pictures[] = {
	GUILD_DIR "guild4", GUILD_DIR "guild5", GUILD_DIR "guild6",
	GUILD_DIR "guild7", GUILD_DIR "guild8", GUILD_DIR "guild9",
	GUILD_DIR "guild10", GUILD_DIR "guild11", GUILD_DIR "guild12",
	GUILD_DIR "guild13", GUILD_DIR "guild14", GUILD_DIR "guild15",
	GUILD_DIR "guild16", GUILD_DIR "guild17", GUILD_DIR "guild18",
	GUILD_DIR "guild19", GUILD_DIR "guild20", GUILD_DIR "guild21",
	GUILD_DIR "guild22", GUILD_DIR "guild23", GUILD_DIR "guild24",
	GUILD_DIR "guild25", GUILD_DIR "guild26", GUILD_DIR "guild27",
	GUILD_DIR "guild28", GUILD_DIR "guild29", GUILD_DIR "guild30",
	GUILD_DIR "guild31", GUILD_DIR "guild32",
};

/* The Guild of Thieves 1.0 for the Atari ST, on a disk like Corruption's. */
static const struct patch guild_st_patches[] = {
	/* Print the character in d1 */
	{ 0x6776, 4, {0x60, 0x00, 0x1C, 0xFC}, {0xA1, 0x00, 0x4E, 0x75} },
	/* Read a line */
	{ 0x677A, 4, {0x60, 0x00, 0x20, 0x60}, {0xA1, 0x01, 0x4E, 0x75} },
	/* Wait for a key */
	{ 0x8840, 4, {0x61, 0x00, 0xF2, 0x62}, {0xA1, 0x02, 0x4E, 0x75} },
	/* Load and save a file */
	{ 0xAE6C, 4, {0x61, 0x00, 0xFF, 0x48}, {0xA1, 0x03, 0x4E, 0x75} },
	{ 0xAE82, 4, {0x61, 0x00, 0xFF, 0x4E}, {0xA1, 0x04, 0x4E, 0x75} },
	/* Show picture d0 */
	{ 0xB966, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x05, 0x4E, 0x75} },
	/* The message and the endless loop after a quit */
	{ 0xA3B2, 2, {0x61, 0x00}, {0xA1, 0x06} },
	/* The ends of the routines that switch modes */
	{ 0x7190, 4, {0x4A, 0x2E, 0x00, 0xDF}, {0x4C, 0xDF, 0x7F, 0xFF} },
	{ 0x7194, 2, {0x66, 0x0C}, {0x4E, 0x75} },
	/* Line breaks */
	{ 0xB8E4, 2, {0x6D, 0x04}, {0x60, 0x04} },
	/* The echo of a key */
	{ 0xA39E, 4, {0x61, 0x00, 0x15, 0x60}, {0x4E, 0x71, 0x4E, 0x71} },
	{ 0xA50C, 2, {0x67, 0x04}, {0x60, 0x04} },
	/* Random numbers */
	{ 0xAF2C, 4, {0x3F, 0x00, 0x61, 0xA4}, {0xA0, 0xFF, 0x4E, 0x75} },
	{ 0xE7B4, 4, {0x61, 0x00, 0xC7, 0x1E}, {0xA0, 0xFE, 0x4E, 0x71} },
	/* The question for a word from the documentation */
	{ 0x8D52, 2, {0x4A, 0x2C}, {0x4E, 0x75} },
	/* Where the game reads a command */
	{ 0x10BA4, 2, {0x61, 0x00}, {0xA1, 0x07} },
};

static const char *const guild_st_pictures[] = {
	"2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14",
	"15", "16", "17", "18", "19", "20", "21", "22", "23", "24", "25", "26",
	"27", "28", "29", "30",
};

/* The Pawn 2.1 for the Atari ST on a disk like Corruption's: a later
   build, with four more bytes of code before the last of these. */
static const struct patch pawn_st_disk_patches[] = {
	/* Print the character in d1 */
	{ 0x3F40, 4, {0x60, 0x00, 0xC2, 0x52}, {0xA1, 0x00, 0x4E, 0x75} },
	/* Read a line */
	{ 0x3F44, 4, {0x60, 0x00, 0xE3, 0x36}, {0xA1, 0x01, 0x4E, 0x75} },
	/* Wait for a key */
	{ 0x22DC, 4, {0x4D, 0xFA, 0xDD, 0x3E}, {0xA1, 0x02, 0x4E, 0x75} },
	/* Load and save a file */
	{ 0x718E, 4, {0x61, 0x00, 0xFF, 0x48}, {0xA1, 0x03, 0x4E, 0x75} },
	{ 0x71A4, 4, {0x61, 0x00, 0xFF, 0x4E}, {0xA1, 0x04, 0x4E, 0x75} },
	/* Show picture d0 */
	{ 0xDC8, 4, {0x48, 0xE7, 0xFF, 0xFE}, {0xA1, 0x05, 0x4E, 0x75} },
	/* What is done after a quit */
	{ 0x827E, 2, {0x4D, 0xEC}, {0xA1, 0x06} },
	/* Line breaks */
	{ 0x7E4A, 2, {0x6D, 0x04}, {0x60, 0x04} },
	/* The echo of a key */
	{ 0x826A, 4, {0x61, 0x00, 0xFB, 0xFA}, {0x4E, 0x71, 0x4E, 0x71} },
	{ 0x8406, 2, {0x67, 0x04}, {0x60, 0x04} },
	/* Random numbers: one below d1, and a word */
	{ 0x7414, 4, {0x3F, 0x00, 0x61, 0xA4}, {0xA0, 0xFF, 0x4E, 0x75} },
	{ 0xBC22, 4, {0x61, 0x00, 0xB7, 0x98}, {0xA0, 0xFE, 0x4E, 0x71} },
	/* Where the game reads a command */
	{ 0xB1A2, 2, {0x61, 0x00}, {0xA1, 0x07} },
};

static const char *const pawn_st_disk_pictures[] = {
	"2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14",
	"15", "16", "17", "18", "19", "20", "21", "22", "23", "24", "25", "26",
	"27", "28", "29", "30", "31",
};

/* The Amiga's titles: the program that shows one, the picture and how
   many bytes of each of its rows of a plane go unshown. See
   amiga_ham_title(). */
static const struct amiga_title jinxter_title = { "j1", "j2", 0, 1 };
static const struct amiga_title corruption_title = { "c1", "c14", 0, 1 };
static const struct amiga_title fish_title = { "f1", "f2", 0, 1 };
static const struct amiga_title guild_title =
	{ GUILD_DIR "guild1", GUILD_DIR "guild2", 10, 0 };
static const struct amiga_title pawn_title =
	{ PAWN_DIR "Pawn16", PAWN_DIR "Pawn26", 10, 1 };

static const struct amiga_game amiga_games[] = {
	{ "Jinxter", "MAGNETIC-3", AMIGA, "j31", 197800,
	  0xE822, 0x701C, 0x701C + 0x32AA, 0x701C - 0x66D6, 0x701C + 0x638E, 2, 0,
	  jinxter_patches, sizeof(jinxter_patches) / sizeof(jinxter_patches[0]),
	  jinxter_pictures, sizeof(jinxter_pictures) / sizeof(jinxter_pictures[0]),
	  .packed = 0, .amiga_title = &jinxter_title },
	{ "Jinxter", "MAGNETIC-3", ATARI_ST, "JINXTER.REL", 209234,
	  0xB074, 0x701C, 0x701C - 0x53E, 0x701C - 0x6484, 0x701C + 0x2C8E, 1, 0,
	  jinxter_st_patches, sizeof(jinxter_st_patches) / sizeof(jinxter_st_patches[0]),
	  jinxter_st_pictures, sizeof(jinxter_st_pictures) / sizeof(jinxter_st_pictures[0]),
	  .packed = 0, .title_picture = "1D", .title_palettes = 0x2CB18 },
	{ "Jinxter", "MAGNETIC-3", MAC, "jinxter.ovr", 182140,
	  0xA9CA, 0x701C, 0x701C - 0x86C, 0x701C - 0x672C, 0x701C + 0x2882, 2, 0x701C - 0x6706,
	  jinxter_mac_patches, sizeof(jinxter_mac_patches) / sizeof(jinxter_mac_patches[0]),
	  jinxter_mac_pictures, 1,
	  .packed = 0 },
	{ "Corruption", "MAGNETIC-4", AMIGA, "c2", 160000,
	  0xA26A, 0x7628, 0x7628 - 0x112C, 0x7628 - 0x5BE8, 0x7628 + 0x17F6, 2, 0,
	  corruption_patches, sizeof(corruption_patches) / sizeof(corruption_patches[0]),
	  corruption_pictures, sizeof(corruption_pictures) / sizeof(corruption_pictures[0]),
	  .front = "c1", .front_size = 41608, .front_kept = 0x60C, .back = "c15",
	  .back_size = 34220, .packed = 0, .amiga_title = &corruption_title },
	{ "Corruption", "MAGNETIC-4", MAC, "Corruption.ovr", 200140,
	  0x813C, 0x701C, 0x701C - 0x28DC, 0x701C - 0x6708, 0x701C + 0x76, 2, 0x701C - 0x66E2,
	  corruption_mac_patches, sizeof(corruption_mac_patches) / sizeof(corruption_mac_patches[0]),
	  corruption_mac_pictures, 1,
	  .packed = 0 },
	{ "Corruption", "MAGNETIC-4", ATARI_ST, "1", 96632,
	  0x9274, 0x701C, 0x701C - 0x1AF8, 0x701C - 0x6424, 0x701C + 0xEAC, 1, 0,
	  corruption_st_patches, sizeof(corruption_st_patches) / sizeof(corruption_st_patches[0]),
	  corruption_st_pictures, sizeof(corruption_st_pictures) / sizeof(corruption_st_pictures[0]),
	  .back = "29", .back_size = 81536, .packed = 1, .title_picture = "28",
	  .title_palettes = 0x1AC2C },
	/* The release that calls itself 1.11: the same interpreter. */
	{ "Corruption", "MAGNETIC-4", ATARI_ST, "1", 96634,
	  0x9274, 0x701C, 0x701C - 0x1AF8, 0x701C - 0x6424, 0x701C + 0xEAC, 1, 0,
	  corruption_st_patches, sizeof(corruption_st_patches) / sizeof(corruption_st_patches[0]),
	  corruption_st_pictures, sizeof(corruption_st_pictures) / sizeof(corruption_st_pictures[0]),
	  .back = "29", .back_size = 81536, .packed = 1, .title_picture = "28",
	  .title_palettes = 0x1AC3E },
	{ "Fish!", "MAGNETIC-5", AMIGA, "f3", 160000,
	  0xCD42, 0x75D8, 0x75D8 + 0x2144, 0x75D8 - 0x4150, 0x75D8 + 0x4B90, 2, 0,
	  fish_patches, sizeof(fish_patches) / sizeof(fish_patches[0]),
	  fish_pictures, sizeof(fish_pictures) / sizeof(fish_pictures[0]),
	  .front = "f1", .front_size = 37120, .front_kept = 0x5BC, .back = "f4",
	  .back_size = 41600, .packed = 0, .back_overlap = 10, .own_header = 1,
	  .amiga_title = &fish_title },
	{ "Myth", "MAGNETIC-6", AMIGA, "m1", 140288,
	  0xAE08, 0x701C, 0x701C + 0x138E, 0x701C - 0x41D6, 0x701C + 0x32AE, 2, 0,
	  myth_patches, sizeof(myth_patches) / sizeof(myth_patches[0]),
	  myth_pictures, sizeof(myth_pictures) / sizeof(myth_pictures[0]),
	  .packed = 0 },
	{ "Fish!", "MAGNETIC-5", ATARI_ST, "1", 98386,
	  0xA1A8, 0x701C, 0x701C - 0xDEC, 0x701C - 0x6484, 0x701C + 0x1EC2, 1, 0,
	  fish_st_patches, sizeof(fish_st_patches) / sizeof(fish_st_patches[0]),
	  fish_st_pictures, sizeof(fish_st_pictures) / sizeof(fish_st_pictures[0]),
	  .back = "30", .back_size = 75392, .packed = 1, .title_picture = "29",
	  .title_palettes = 0x2DD68 },
	{ "The Guild of Thieves", "MAGNETIC-2", ATARI_ST, "1", 143914,
	  0x7F44, 0x1C, 0x1C + 0x2A3A, 0x1C + 0x32E, 0x1C + 0x5F7E, 1, 0,
	  guild_st_patches, sizeof(guild_st_patches) / sizeof(guild_st_patches[0]),
	  guild_st_pictures, sizeof(guild_st_pictures) / sizeof(guild_st_pictures[0]),
	  .packed = 1, .title_picture = "31", .title_palettes = 0x23F00 },
	{ "The Pawn", "MAGNETIC-1", AMIGA, PAWN_DIR "Pawn22", 142080,
	  0x7350, 0x1C, 0x1C + 0x42CC, 0x1C + 0x1EB4, 0x1C + 0x6BB0, 2, 0,
	  pawn_patches, sizeof(pawn_patches) / sizeof(pawn_patches[0]),
	  pawn_pictures, sizeof(pawn_pictures) / sizeof(pawn_pictures[0]),
	  .packed = 0, .amiga_title = &pawn_title },
	{ "The Pawn", "MAGNETIC-1", ATARI_ST, "THE_PAWN.TOS", 124256,
	  0x7424, 0x1C, 0x1C + 0x42C4, 0x1C + 0x1B70, 0x1C + 0x6B9C, 1, 0,
	  pawn_st_patches, sizeof(pawn_st_patches) / sizeof(pawn_st_patches[0]),
	  pawn_st_pictures, sizeof(pawn_st_pictures) / sizeof(pawn_st_pictures[0]),
	  .packed = 0, .title_picture = PAWN_ST_DIR "EQ.DAT", .title_palettes = 0x1CC5C },
	{ "The Pawn", "MAGNETIC-1", ATARI_ST, "AUTO/PAWN.PRG", 92468,
	  0x7424, 0x1C, 0x1C + 0x42C4, 0x1C + 0x1B70, 0x1C + 0x6B9C, 1, 0,
	  pawn_st_patches, sizeof(pawn_st_patches) / sizeof(pawn_st_patches[0]),
	  pawn_st_pictures, sizeof(pawn_st_pictures) / sizeof(pawn_st_pictures[0]),
	  .packed = PACK_ICE, .title_picture = PAWN_ST_DIR "EQ.DAT",
	  .title_palettes = 0x1CC5C },
	{ "The Pawn", "MAGNETIC-1", ATARI_ST, "1", 109738,
	  0x7424, 0x1C, 0x1C + 0x42C4, 0x1C + 0x1B70, 0x1C + 0x6B9C, 1, 0,
	  pawn_st_disk_patches, sizeof(pawn_st_disk_patches) / sizeof(pawn_st_disk_patches[0]),
	  pawn_st_disk_pictures, sizeof(pawn_st_disk_pictures) / sizeof(pawn_st_disk_pictures[0]),
	  .packed = 1, .title_picture = "32", .title_palettes = 0x1CC60 },
	{ "The Pawn", "MAGNETIC-1", MAC, "Pawn.ovr", 107392,
	  0x681C, 0x1C, 0x1C + 0x364E, 0x1C + 0x1806, 0x1C + 0x5F5C, 2, 0,
	  pawn_mac_patches, sizeof(pawn_mac_patches) / sizeof(pawn_mac_patches[0]),
	  pawn_mac_pictures, 1,
	  .packed = PACK_MAC },
	{ "The Guild of Thieves", "MAGNETIC-2", AMIGA, GUILD_DIR "guild3", 168064,
	  0x8228, 0x1C, 0x1C + 0x2F00, 0x1C + 0x38E, 0x1C + 0x6446, 2, 0,
	  guild_patches, sizeof(guild_patches) / sizeof(guild_patches[0]),
	  guild_pictures, sizeof(guild_pictures) / sizeof(guild_pictures[0]),
	  .packed = 0, .amiga_title = &guild_title },
	{ "The Guild of Thieves", "MAGNETIC-2", AMIGA, GUILD_DIR "guild3", 168064,
	  0x821C, 0x1C, 0x1C + 0x2EFE, 0x1C + 0x38E, 0x1C + 0x6442, 2, 0,
	  guild_old_patches, sizeof(guild_old_patches) / sizeof(guild_old_patches[0]),
	  guild_pictures, sizeof(guild_pictures) / sizeof(guild_pictures[0]),
	  .packed = 0, .amiga_title = &guild_title },
};
#define GAME_COUNT (sizeof(amiga_games) / sizeof(amiga_games[0]))

/* The Mac game may also be its files in a folder, not on a disk image.
   Then they are gathered in the buffer where the image would be: this
   mark, then for each file its name, a zero, its length and its
   contents. */
static const char loose_mark[8] = "MSLoose";

static int same_name(const char *a, const char *b)
{
	while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b))
		a++, b++;
	return !*a && !*b;
}

/* Whether the n bytes at p are name, but for case. */
static int same_name_n(const type8 *p, const char *name, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++)
		if (tolower(p[i]) != tolower((unsigned char)name[i]))
			return 0;
	return 1;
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
#define MS_TRACKS 79
#define MS_SECTORS 5
#define MS_SECTOR_SIZE 1024
#define MS_FIRST_ID 172
#define MS_SIZE (MS_TRACKS * MS_SECTORS * MS_SECTOR_SIZE)
#define MS_TABLE 64

struct ms_tracks
{
	type8 *bytes;
	type8 have[MS_TRACKS * MS_SECTORS];
};

static int ms_sector(void *context, int track, int side, const type8 *id,
	const type8 *data, size_t length)
{
	struct ms_tracks *t = context;
	int number = id[2] - (track + MS_FIRST_ID);

	if (side == 0 && track >= 1 && track <= MS_TRACKS && length == MS_SECTOR_SIZE &&
		number >= 0 && number < MS_SECTORS)
	{
		number += (MS_TRACKS - track) * MS_SECTORS;
		memcpy(t->bytes + number * MS_SECTOR_SIZE, data, length);
		t->have[number] = 1;
	}
	return 1;
}

/* If the buffer holds an .ipf or .stx image of such a disk, puts its files there
   instead, as loose files named by their numbers, and returns 1. */
static int ms_disk_files(struct ldr_buf *disk)
{
	struct ms_tracks t;
	struct ldr_buf files;
	type32 n, from, to;
	char name[12];
	int complete;

	memset(&t, 0, sizeof(t));
	memset(&files, 0, sizeof(files));
	if (!(t.bytes = malloc(MS_SIZE)))
		return 0;
	complete = st_disk_ipf_sectors(disk->p, disk->len, ms_sector, &t) ||
		st_disk_stx_sectors(disk->p, disk->len, ms_sector, &t);
	for (n = 0; n < MS_TRACKS * MS_SECTORS; n++)
		complete = complete && t.have[n];
	if (complete)
	{
		ldr_buf_add(&files, loose_mark, sizeof(loose_mark));
		for (n = 0; n + 1 < MS_TABLE; n++)
		{
			from = be32(t.bytes + 4 * n);
			to = be32(t.bytes + 4 * n + 4);
			if (from < 4 * MS_TABLE || from >= to || to > MS_SIZE)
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

/* The program of that disk is Huffman coded: the number of the tree's
   root, the length of what comes out, a tree of 256 nodes, the bits. A
   node is two words, where to go for a 1 and for a 0: a node's number,
   or a byte with 0x100 added. Frees what it is given. */
#define TREE_NODES 256

static type8 *unpack_program(type8 *packed, type32 *length)
{
	const type8 *tree = packed + 6, *bits = tree + 4 * TREE_NODES;
	type32 size = *length, out_size, at = 0, bit = 0, node;
	type8 *out = 0;

	if (size > 6 + 4 * TREE_NODES && (out_size = be32(packed + 2)) <= 0x100000 &&
		(out = malloc(out_size ? out_size : 1)))
	{
		size = (size - 6 - 4 * TREE_NODES) * 8;
		while (at < out_size)
		{
			for (node = be16(packed); node < TREE_NODES && bit < size; bit++)
				node = be16(tree + 4 * node +
					(bits[bit / 8] & (0x80 >> bit % 8) ? 0 : 2)) & 0x1FF;
			if (node < TREE_NODES)
				break;
			out[at++] = (type8)node;
		}
		if (at < out_size)
		{
			free(out);
			out = 0;
		}
		*length = out_size;
	}
	free(packed);
	return out;
}

/* The Pawn's program for the Macintosh is packed by code at its start.
   After that code: a count of bytes, the size of two tables, the tables,
   that many bytes of bits, and the rest of the program as it is. A bit
   picks a table, the one for a 1 first, and the table gives the next
   place in it or, below 0x80, six bits. Four of those make three bytes,
   the fourth holding the top two bits of each. That gives the program's
   first 64K. Frees what it is given. */
#define PM_START 0x118       /* where the count is, and where the program
                                is unpacked to */
#define PM_FIRST 0x10000     /* how much of the program is packed */
#define PM_REST 0xF001       /* how much the code copies after that, more
                                than the file has */

static type8 *unpack_mac(type8 *packed, type32 *length)
{
	type32 size = *length, count, nodes, i, at = 0, node = 0;
	const type8 *ones, *zeros, *bits;
	type8 six[4], *out = 0;
	int bit, k = 0;

	if (size > PM_START + 6)
	{
		count = be32(packed + PM_START);
		nodes = be16(packed + PM_START + 4);
		ones = packed + PM_START + 6;
		zeros = ones + nodes;
		bits = zeros + nodes;
		/* A place in a table is below 0x80, which may be past its end. */
		if (nodes <= 0x80 && count < size &&
			PM_START + 6 + 2 * 0x80 + count <= size &&
			(out = calloc(1, PM_FIRST + PM_REST)))
		{
			for (i = 0; i < count; i++)
				for (bit = 7; bit >= 0 && at < PM_FIRST; bit--)
				{
					node = (bits[i] >> bit & 1 ? ones : zeros)[node];
					if (node < 0x80)
					{
						six[k++] = (type8)node;
						node = 0;
						if (k == 4)
						{
							out[at++] = six[0] | (six[3] & 0x30) << 2;
							out[at++] = six[1] | (six[3] & 0x0C) << 4;
							out[at++] = six[2] | (six[3] & 0x03) << 6;
							k = 0;
						}
					}
					else
						node &= 0x7F;
				}
			/* The last byte comes from an unfinished four, whose
			   missing part is whatever was in memory: taken as 0. */
			if (k > 0 && at < PM_FIRST)
				out[at++] = six[0];
			size -= (type32)(bits + count - packed);
			if (at < PM_FIRST)
			{
				free(out);
				out = 0;
			}
			else
				memcpy(out + PM_FIRST, bits + count, size < PM_REST ? size : PM_REST);
			*length = PM_FIRST + PM_REST;
		}
	}
	free(packed);
	return out;
}

/* A cracked ST disk has its program packed with Pack-Ice: a program
   that unpacks what follows it, from the end backwards, over itself.
   What follows is bits, read a byte at a time, of runs of bytes as they
   are and of copies of what is already out; the tables for the lengths
   and distances are in the unpacking code. Frees what it is given. */
#define ICE_FIRST 0x1C6      /* where the packed bytes start */
#define ICE_DATA 0x232       /* what their length is counted from: where
                                the program is unpacked to */
#define ICE_RUNS 0x192       /* the end of the table of run lengths */
#define ICE_LENGTHS 0x1A6    /* the tables of copy lengths and distances */
#define ICE_DISTANCES 0x1B0

struct ice
{
	const type8 *p;
	type32 at, bits;
	int bad;
};

static type32 ice_byte(struct ice *s)
{
	if (s->at <= ICE_FIRST)
	{
		s->bad = 1;
		return 0;
	}
	return s->p[--s->at];
}

static type32 ice_bit(struct ice *s)
{
	type32 bit = s->bits >> 7, next;

	s->bits = (s->bits << 1) & 0xFF;
	if (!s->bits)
	{
		next = ice_byte(s);
		s->bits = ((next << 1) | bit) & 0xFF;
		bit = next >> 7;
	}
	return bit;
}

/* One bit more than the count: the code's loops are like that. */
static type32 ice_bits(struct ice *s, int count)
{
	type32 value = 0;

	for (; count >= 0; count--)
		value = (value << 1 | ice_bit(s)) & 0xFFFF;
	return value;
}

static type8 *unpack_ice(type8 *packed, type32 *length)
{
	type32 size = *length, in_size, out_size = 0, at, count, entry, from;
	type8 *out = 0;
	struct ice s;
	long distance;
	int pick, ok = 0;

	if (size > ICE_DATA && memcmp(packed + 0x1E, "Pack-Ice", 8) == 0 &&
		(in_size = be32(packed + 0x2E)) <= size - ICE_DATA &&
		(out_size = be32(packed + 0x36)) - 1 < 0x100000 && (out = malloc(out_size)))
	{
		s.p = packed;
		s.at = ICE_DATA + in_size;
		s.bad = 0;
		s.bits = ice_byte(&s);
		at = out_size;
		while (!s.bad)
		{
			if (ice_bit(&s))
			{
				count = 0;
				if (ice_bit(&s))
				{
					entry = ICE_RUNS;
					pick = 4;
					do
					{
						entry -= 4;
						count = ice_bits(&s, (int)be16(packed + entry + 2));
					}
					while (count == be16(packed + entry) && pick-- > 0);
					count += be32(packed + entry + 0x14);
				}
				if (++count > at)
					break;
				while (count--)
					out[--at] = (type8)ice_byte(&s);
			}
			if (!at)
			{
				ok = !s.bad;
				break;
			}
			for (pick = 3; ice_bit(&s) && pick-- > 0;)
				;
			count = 0;
			if (!(packed[ICE_LENGTHS + 1 + pick] & 0x80))
				count = ice_bits(&s, packed[ICE_LENGTHS + 1 + pick]);
			count += packed[ICE_LENGTHS + 6 + pick];
			if (!count)
				distance = ice_bit(&s) ? (long)ice_bits(&s, 8) + 0x3F
					: (long)ice_bits(&s, 5) - 1;
			else
			{
				for (pick = 1; ice_bit(&s) && pick-- > 0;)
					;
				distance = (long)ice_bits(&s, packed[ICE_DISTANCES + 1 + pick] & 0x7F);
				distance += (short)be16(packed + ICE_DISTANCES + 6 + 2 * pick);
				if (distance < 0)
					distance -= count;
			}
			count += 2;
			if (count > at || distance + (long)count < 1 ||
				distance + (long)count > (long)(out_size - at))
				break;
			from = at + count + (type32)distance;
			while (count--)
				out[--at] = out[--from];
		}
		if (!ok)
		{
			free(out);
			out = 0;
		}
		*length = out_size;
	}
	free(packed);
	return out;
}

static int is_loose(const struct ldr_buf *disk)
{
	return disk->len >= sizeof(loose_mark) &&
		!memcmp(disk->p, loose_mark, sizeof(loose_mark));
}

static type8 *disk_read(const struct ldr_buf *disk, const struct amiga_game *g,
	const char *name, type32 *length)
{
	const char *slash;
	type8 *p;

	if (g->machine == MAC)
		return is_loose(disk) ? loose_read(disk, name, length) :
			mac_disk_read(disk->p, disk->len, name, length);
	if (g->machine == ATARI_ST)
		return is_loose(disk) ? loose_read(disk, name, length) :
			st_disk_read(disk->p, disk->len, name, length);
	p = amiga_disk_read(disk->p, disk->len, name, length);
	/* A cracked disk may have the drawer's files in its root. */
	if (!p && (slash = strrchr(name, '/')))
		p = amiga_disk_read(disk->p, disk->len, slash + 1, length);
	return p;
}

/* Parts of the Mac program are stored with every bit inverted, and the
   program puts them right when it starts: a list of pairs of first
   address and end, counted from the base, that ends with -1. */
static int invert_parts(type8 *p, type32 length, const struct amiga_game *g)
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

/* Reads the game's program from the disk, unscrambled. Returns 0 if the
   disk hasn't got one that every patch fits. */
/* Puts the start of the front file before the program and the back file
   after it, as the front file, which is the program that is started, does
   in memory. The header is the front file's, changed to count all of it.
   Frees the program if that fails. */
static type8 *join_parts(const struct ldr_buf *disk, const struct amiga_game *g,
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
		back_length == g->back_size && be16(front) == 0x601A &&
		g->front_kept >= PROGRAM_HEADER && g->front_kept <= front_length &&
		be32(front + 10) <= 0x100000 && (all = malloc(total)))
	{
		memory = PROGRAM_HEADER + be32(front + 2) + be32(front + 6) + be32(front + 10);
		memcpy(all, front, g->front_kept);
		memcpy(all + g->front_kept, program, *length);
		memcpy(all + g->front_kept + *length, back, back_length);
		put_be32(all + 2, total - PROGRAM_HEADER);
		put_be32(all + 6, 0);
		put_be32(all + 10, memory > total ? memory - total : 0);
		*length = total;
	}
	free(front);
	free(back);
	free(program);
	return all;
}

static type8 *read_program(const struct ldr_buf *disk, const struct amiga_game *g)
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
	if (g->packed && !(p = g->packed == PACK_ICE ? unpack_ice(p, &length)
			: g->packed == PACK_MAC ? unpack_mac(p, &length)
			: unpack_program(p, &length)))
		return 0;
	if (be16(p) != 0x601A || (g->front && !g->own_header))
		for (pass = 0; pass < 5; pass++)
			for (i = 0; i + 1 < length; i++)
				p[i] ^= p[i + 1];
	if (g->back && !(p = join_parts(disk, g, p, &length)))
		return 0;
	if (be16(p) != 0x601A || be32(p + 2) + be32(p + 6) > length - PROGRAM_HEADER ||
		be32(p + 10) > 0x100000)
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
		const struct patch *patch = &g->patches[k];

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
#define KIND_COUNT (sizeof(kinds) / sizeof(kinds[0]))

static int amiga_name_matches(const char *path)
{
	size_t i;

	for (i = 0; i < KIND_COUNT; i++)
		if (ldr_has_extension(path, kinds[i].extension))
			return 1;
	return 0;
}

/* Reads the image at path and finds which game it is. */
static const struct amiga_game *open_disk(const char *path, struct ldr_buf *disk,
	type8 **program)
{
	size_t i;

	int machine = -1, valid;
	struct stat info;

	for (i = 0; i < KIND_COUNT; i++)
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
		for (i = 0; dir && i < GAME_COUNT; i++)
			if (amiga_games[i].machine == MAC &&
				same_name(ldr_base_name(path), amiga_games[i].program))
			{
				loose_add(disk, dir, amiga_games[i].program);
				loose_add(disk, dir, amiga_games[i].pictures[0]);
			}
		free(dir);
	}
	else if (is_loose(disk))
		/* A file that only looks like what is built here. */
		disk->failed = 1;
	if (ldr_has_extension(path, "ipf") || ldr_has_extension(path, "stx"))
	{
		if (disk->failed || !ms_disk_files(disk))
			disk->failed = 1;
	}
	else if (machine == ATARI_ST)
	{
		size_t length;
		type8 *sectors = st_disk_unpack_msa(disk->p, disk->len, &length);

		if (sectors)
		{
			ldr_buf_free(disk);
			memset(disk, 0, sizeof(*disk));
			ldr_buf_add(disk, sectors, length);
			free(sectors);
		}
	}
	valid = disk->failed ? 0 :
		machine == MAC ? is_loose(disk) || mac_disk_valid(disk->p, disk->len) :
		machine == ATARI_ST ? is_loose(disk) || st_disk_valid(disk->p, disk->len) :
		amiga_disk_valid(disk->p, disk->len);
	if (valid)
		for (i = 0; i < GAME_COUNT; i++)
			if (amiga_games[i].machine == machine &&
				(*program = read_program(disk, &amiga_games[i])))
				return &amiga_games[i];
	ldr_buf_free(disk);
	return 0;
}

/* The same for a file or a folder: the first image of a folder that is a
   game. Writes the image's path if game_path isn't 0. */
static const struct amiga_game *find_disk(const char *path, struct ldr_buf *disk,
	type8 **program, char *game_path, size_t game_path_size)
{
	const struct amiga_game *g = 0;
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
		for (kind = 0; kind < KIND_COUNT && !g; kind++)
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
   patches and with emu.c's block where its own header was, the memory it
   expects to be clear after it, and two string sections of two bytes that
   nothing reads, as the game's text is in the program. */
static int build_mag(const struct amiga_game *g, type8 *program, struct ldr_buf *out)
{
	type32 image = PROGRAM_HEADER + be32(program + 2) + be32(program + 6);
	type32 bss = be32(program + 10);
	/* The ST's own loader and the Mac application read the whole file,
	   and the program has data behind what its header counts. */
	type32 size = g->program_size - (g->machine == MAC ? MAC_PREFIX : 0);
	type32 extra = g->machine != AMIGA && size > image ? size - image : 0;
	type8 header[42];
	struct ldr_mag_header h = {0};
	size_t k;

	for (k = 0; k < g->patch_count; k++)
		memcpy(program + g->patches[k].at, g->patches[k].new, g->patches[k].count);
	memset(program, 0, PROGRAM_HEADER);
	memcpy(program, "MSAO", 4);
	put_be32(program + 4, g->entry);
	put_be32(program + 8, g->base);
	put_be32(program + 12, g->status_flag);
	put_be32(program + 16, g->column);
	put_be32(program + 20, g->line_buffer);
	put_be32(program + 24, g->column_bytes);

	h.version = 5;
	h.total = 42 + image + bss + 4;
	h.code = image + bss;
	h.string1 = 2;
	h.string2 = 2;
	ldr_put_mag_header(header, &h);

	ldr_buf_add(out, header, 42);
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
static int build_gfx(const struct amiga_game *g, const struct ldr_buf *disk,
	const type8 *program, struct ldr_buf *out)
{
	type32 slot, length, pictures = 0;
	type32 all_length = 0, count = 0;
	type32 image = PROGRAM_HEADER + be32(program + 2) + be32(program + 6);
	type8 *file, *all = 0;

	if (g->machine == MAC)
	{
		/* One file: the offset of each picture and of the end, then the
		   pictures. */
		all = disk_read(disk, g, g->pictures[0], &all_length);
		if (all && all_length >= 8 && be32(all) <= all_length)
			count = be32(all) / 4;
	}

	ldr_buf_add(out, "MaPi", 4);
	ldr_buf_add_zeros(out, 4 + 4 * (PIC_SLOTS + 1));
	for (slot = 0; slot < PIC_SLOTS && !out->failed; slot++)
	{
		put_be32(out->p + 8 + 4 * slot, out->len);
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
	if (out->failed || !pictures)
		return 0;
	put_be32(out->p + 4, out->len);
	return 1;
}

/* The Amiga's titles
 *
 * The program the Amiga starts first (j1, c1, f1, the Guild's guild1, the
 * Pawn's Pawn16) shows a title while it loads the game: a picture of its
 * own (j2, c14, f2, guild2, Pawn26), named in the program after "Nu".
 * It is in hold-and-modify (HAM), six planes, interlaced, of lines 240
 * pixels wide (Fish!'s 320), each row of the file the six planes of a
 * line in turn. The Guild and the Pawn read the first 10 bytes of each
 * plane's row over by the next 30, so their left 80 pixels go unshown.
 *
 * Each line has a palette of its own, set by the copper: two lists in the
 * program, one for the even rows and one for the odd, each a WAIT for a
 * line of the display and then COLOR00 to COLOR15. A HAM pixel is one of
 * those colours, or the pixel to its left with its red, green or blue
 * changed; a line starts from its COLOR00.
 *
 * Where the lists and the rest are is read from the code that sets them
 * up, found by the LEA of the picture's name, since the cracked copies
 * have it in other places: 24 moves of plane pointers into the lists
 * (move.w d7,d16(a6)), the last into each list 0x12 bytes past its start
 * counted from the program's first hunk, at 0x1C in its file; the count
 * of rows less one (move.w #n,d6); and the bytes of a plane's row
 * (moveq #n,d1, then moveq #5,d7). The display starts at the line in the
 * DIWSTRT that the first list sets and ends at line 256, which leaves out
 * the last rows of some pictures. */

#define TITLE_DISPLAY_LINES 256

/* Finds the code that shows the title named name in the program front.
   Returns 0 if it isn't there. */
static int find_title_code(const type8 *front, type32 length,
	const char *name, type32 list[2], type32 *rows, type32 *row_bytes)
{
	size_t name_length = strlen(name);
	type32 at, name_at = 0, code, end, moves[24];
	type32 move_count = 0, found_rows = 0, found_bytes = 0;

	if (length < name_length + 3)
		return 0;
	for (at = 2; at + name_length < length && !name_at; at++)
		if (front[at - 2] == 'N' && front[at - 1] == 'u' &&
			!front[at + name_length] && same_name_n(front + at, name, name_length))
			name_at = at;
	if (!name_at)
		return 0;
	for (code = 0; code + 4 <= length; code += 2)
		if (be16(front + code) == 0x41FA &&
			code + 2 + (type32)(int)(short)be16(front + code + 2) == name_at)
			break;
	if (code + 4 > length)
		return 0;
	end = code + 0x120 < length ? code + 0x120 : length;
	for (at = code; at + 4 <= end; at += 2)
	{
		type32 op = be16(front + at);

		if (op == 0x3D47 && move_count < 24)
			moves[move_count++] = be16(front + at + 2);
		else if (op == 0x3C3C && !found_rows)
			found_rows = be16(front + at + 2) + 1;
		else if ((op & 0xFF00) == 0x7200 && be16(front + at + 2) == 0x7E05 &&
			!found_bytes)
			found_bytes = op & 0xFF;
	}
	if (move_count < 24 || !found_rows || !found_bytes)
		return 0;
	list[0] = moves[23] + 0x1C - 0x12;
	list[1] = moves[11] + 0x1C - 0x12;
	*rows = found_rows;
	*row_bytes = found_bytes;
	return list[0] < length && list[1] < length;
}

/* Walks a copper list from at, filling in the 16 colours of each line of
   the display, 0x0RGB, until the list ends or goes back up the display. */
static void title_copper(const type8 *front, type32 length, type32 at,
	type16 palettes[TITLE_DISPLAY_LINES][16])
{
	type16 colours[16] = {0};
	char set[TITLE_DISPLAY_LINES] = {0};
	int line = -1, wait;

	for (; at + 4 <= length; at += 4)
	{
		type32 reg = be16(front + at), value = be16(front + at + 2);

		if (reg == 0xFFFF && value == 0xFFFE)
			break;
		if (reg & 1)
		{
			wait = reg >> 8;
			if (wait < line)
				break;
			if (line >= 0)
			{
				memcpy(palettes[line], colours, sizeof(colours));
				set[line] = 1;
			}
			line = wait;
		}
		else if (reg >= 0x180 && reg <= 0x19E)
			colours[(reg - 0x180) / 2] = value & 0xFFF;
	}
	if (line >= 0)
	{
		memcpy(palettes[line], colours, sizeof(colours));
		set[line] = 1;
	}
	/* A line without a WAIT of its own keeps the colours above it. */
	for (line = 1; line < TITLE_DISPLAY_LINES; line++)
		if (!set[line])
			memcpy(palettes[line], palettes[line - 1], sizeof(colours));
}

/* Shows the Amiga's title in 0x00RRGGBB pixels, from the program front
   and the picture. Returns 0 if it can't. */
static unsigned int *amiga_ham_title(const type8 *front, type32 front_length,
	const type8 *picture, type32 picture_length, const struct amiga_title *t,
	type16 *width, type16 *height)
{
	const char *name = strrchr(t->picture, '/');
	type16 (*palettes)[TITLE_DISPLAY_LINES][16];
	type32 list[2], rows, row_bytes, stride, at, x, y;
	unsigned int *rgb;
	int top = -1;

	if (!find_title_code(front, front_length, name ? name + 1 : t->picture,
		list, &rows, &row_bytes))
		return 0;
	for (at = list[1]; at + 4 <= front_length && at < list[1] + 200; at += 4)
		if (be16(front + at) == 0x8E)
		{
			top = be16(front + at + 2) >> 8;
			break;
		}
	if (top < 0 || top >= TITLE_DISPLAY_LINES)
		return 0;
	stride = 6 * (row_bytes + t->skip);
	if (rows > picture_length / stride)
		rows = picture_length / stride;
	if (rows > 2 * (type32)(TITLE_DISPLAY_LINES - top))
		rows = 2 * (TITLE_DISPLAY_LINES - top);
	if (!rows || !(palettes = calloc(2, sizeof(*palettes))))
		return 0;
	if (!(rgb = malloc(row_bytes * 8 * rows * sizeof(*rgb))))
	{
		free(palettes);
		return 0;
	}
	title_copper(front, front_length, list[0], palettes[0]);
	title_copper(front, front_length, list[1], palettes[1]);

	for (y = 0; y < rows; y++)
	{
		const type16 *colours = palettes[y & 1][top + y / 2];
		const type8 *row = picture + y * stride + t->skip;
		unsigned int *out = rgb + y * row_bytes * 8;
		type16 colour = colours[0];

		for (x = 0; x < row_bytes * 8; x++)
		{
			unsigned int pixel = 0, plane;

			for (plane = 0; plane < 6; plane++)
				if (row[plane * (row_bytes + t->skip) + x / 8] & (0x80 >> (x % 8)))
					pixel |= 1 << plane;
			switch (pixel >> 4)
			{
			case 0: colour = colours[pixel & 15]; break;
			case 1: colour = (colour & 0xFF0) | (pixel & 15); break;
			case 2: colour = (colour & 0x0FF) | ((pixel & 15) << 8); break;
			default: colour = (colour & 0xF0F) | ((pixel & 15) << 4); break;
			}
			out[x] = ((colour >> 8 & 15) * 0x11) << 16 |
				((colour >> 4 & 15) * 0x11) << 8 | (colour & 15) * 0x11;
		}
	}
	free(palettes);
	*width = (type16)(row_bytes * 8);
	*height = (type16)rows;
	return rgb;
}

/* Entry points */

static int amiga_load(const char *path, struct ms_loaded_game *game,
	char *err, size_t err_size)
{
	struct ldr_buf disk, mag = {0, 0, 0, 0}, gfx = {0, 0, 0, 0};
	const struct amiga_game *g;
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
			game->has_title_picture = 1;
			game->title_picture = (type32)g->picture_count;
		}
		if (g->amiga_title)
		{
			type32 front_length, picture_length;
			type8 *front = disk_read(&disk, g, g->amiga_title->front,
				&front_length);
			type8 *picture = disk_read(&disk, g, g->amiga_title->picture,
				&picture_length);

			if (front && picture)
				game->title_rgb = amiga_ham_title(front, front_length,
					picture, picture_length, g->amiga_title,
					&game->title_width, &game->title_height);
			free(front);
			free(picture);
			if (front && g->amiga_title->music)
			{
				/* The disk is kept, for ms_title_music(). */
				game->music_disk = disk.p;
				game->music_disk_size = (type32)disk.len;
				game->music_program = g->amiga_title->front;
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

static int amiga_identify(const char *path, char *ifid, size_t ifid_size,
	char *game_path, size_t game_path_size, const char **title)
{
	struct ldr_buf disk;
	const struct amiga_game *g;
	type8 *program;

	if (!(g = find_disk(path, &disk, &program, game_path, game_path_size)))
		return -1;
	free(program);
	ldr_buf_free(&disk);
	snprintf(ifid, ifid_size, "%s", g->ifid);
	if (title)
		*title = g->title;
	return strlen(g->ifid) < ifid_size && strlen(game_path) < game_path_size;
}

type8 *ms_title_music(const struct ms_loaded_game *game, type32 *length,
	type32 *repeat)
{
	char folder[32];
	const char *name = game->music_program, *slash;
	type8 *front, *music;
	type32 front_length;

	*length = *repeat = 0;
	if (!game->music_disk || !name)
		return 0;
	front = amiga_disk_read(game->music_disk, game->music_disk_size, name,
		&front_length);
	/* A cracked disk may have the drawer's files in its root. */
	slash = strrchr(name, '/');
	if (!front && slash)
		front = amiga_disk_read(game->music_disk, game->music_disk_size,
			slash + 1, &front_length);
	if (!front)
		return 0;
	folder[0] = 0;
	if (slash && (size_t)(slash - name) < sizeof(folder))
	{
		memcpy(folder, name, (size_t)(slash - name));
		folder[slash - name] = 0;
	}
	music = amiga_title_music(game->music_disk, game->music_disk_size, folder,
		front, front_length, length, repeat);
	free(front);
	return music;
}

const struct ms_loader ms_loader_amiga = { amiga_name_matches, amiga_load, amiga_identify };
