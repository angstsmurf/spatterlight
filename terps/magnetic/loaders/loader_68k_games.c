/*
 * loader_68k_games.c -- the releases loader_68k.c knows: for each, where
 * its files are, the places in its program to patch, and its pictures.
 * See loader_68k.c for what the patches do.
 */

#include <stddef.h>

#include "loader_internal.h"
#include "loader_68k.h"

/* What the patches put in: a call of emu_native.c (A1nn), its random
   numbers (A0FF: one below d1, A0FE: a word), and RTS and NOP. */
#define CALL(n) 0xA1, n
#define RANDOM_BELOW 0xA0, 0xFF
#define RANDOM_WORD 0xA0, 0xFE
#define RTS 0x4E, 0x75
#define NOP LDR_NOP

/* The original disks of the Atari ST have numbers for names (see
   own_disk_files()), picture n in file n + 2. How many of these are a
   game's is in its row of m68k_games. On Jinxter's disk, file 7, picture
   5's, is the second part of the program, and 9, 20 and 27 are as missing
   as on the cracked disk. */
static const char *const st_numbered_pictures[] = {
	"2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14",
	"15", "16", "17", "18", "19", "20", "21", "22", "23", "24", "25", "26",
	"27", "28", "29", "30", "31",
};

/* Jinxter 1.0. The calls are A100 and up; A0FE and A0FF are emu_native.c's
   random numbers, as in the Magnetic Windows games. */
static const struct ldr_patch jinxter_patches[] = {
	/* Print the character in d1 */
	{ 0xDF34, 4, {0x60, 0x00, 0x01, 0xD6}, {CALL(0x00), RTS}, 0 },
	/* Read a line */
	{ 0xDF38, 4, {0x60, 0x00, 0x9D, 0x7C}, {CALL(0x01), RTS}, 0 },
	/* Wait for a key */
	{ 0x7D20, 4, {0x61, 0x00, 0x63, 0x48}, {CALL(0x02), RTS}, 0 },
	/* Load and save a file */
	{ 0xDC08, 4, {0x61, 0x00, 0xFF, 0x2E}, {CALL(0x03), RTS}, 0 },
	{ 0xDC20, 4, {0x61, 0x00, 0xFF, 0x42}, {CALL(0x04), RTS}, 0 },
	/* Show picture d0 */
	{ 0xE070, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x05), RTS}, 0 },
	/* "Please remove your disk and reset your machine", and an endless
	   loop */
	{ 0xEB1C, 2, {0x61, 0x00}, {CALL(0x06)}, 0 },
	/* Switching between the text and the picture screen, and the
	   printer: nothing to do */
	{ 0x6D7E, 2, {0x48, 0xE7}, {RTS}, 0 },
	{ 0x6DD6, 2, {0x48, 0xE7}, {RTS}, 0 },
	{ 0x6DF4, 2, {0x2F, 0x00}, {RTS}, 0 },
	/* The game breaks lines at the screen's width itself: never */
	{ 0x10EC8, 2, {0x6D, 0x04}, {0x60, 0x04}, 0 },
	/* It prints the key it waited for: the interface has shown it */
	{ 0xEB08, 4, {0x4E, 0xAC, 0x05, 0xC4}, {NOP, NOP}, 0 },
	{ 0xEB62, 2, {0x67, 0x04}, {0x60, 0x04}, 0 },
	/* Random numbers: one below d1, and a word */
	{ 0x122BA, 4, {0x3F, 0x00, 0x61, 0xA4}, {RANDOM_BELOW, RTS}, 0 },
	{ 0x11FE2, 4, {0x61, 0x00, 0x02, 0x7E}, {RANDOM_WORD, NOP}, 0 },
	/* After a hundred moves, and after a restore, the game asks for a
	   word from the documentation, once. It is made to return instead,
	   as one of the cracked disks does. */
	{ 0xEBC4, 2, {0x4A, 0x2C}, {RTS}, 0 },
	/* Where the game reads a command */
	{ 0x1068C, 2, {0x61, 0x00}, {CALL(0x07)}, 0 },
};

static const char *const jinxter_pictures[] = {
	"j3", "j4", "j5", "j6", "j7", "j8", "j9", "j10", "j11", "j12", "j13",
	"j14", "j15", "j16", "j17", "j18", "j19", "j20", "j21", "j22", "j23",
	"j24", "j25", "j26", "j27", "j28", "j29", "j30", "j73",
};

/* Jinxter for the Atari ST, the same calls. */
static const struct ldr_patch jinxter_st_patches[] = {
	/* Print the character in d1 */
	{ 0xA6D6, 4, {0x60, 0x00, 0x01, 0x3C}, {CALL(0x00), RTS}, 0 },
	/* Read a line */
	{ 0xA6DA, 4, {0x60, 0x00, 0x9D, 0xE8}, {CALL(0x01), RTS}, 0 },
	/* Wait for a key */
	{ 0x4528, 4, {0x61, 0x00, 0x62, 0xE2}, {CALL(0x02), RTS}, 0 },
	/* Load and save a file */
	{ 0xA3F4, 4, {0x61, 0x00, 0xFF, 0x48}, {CALL(0x03), RTS}, 0 },
	{ 0xA40A, 4, {0x61, 0x00, 0xFF, 0x4E}, {CALL(0x04), RTS}, 0 },
	/* Show picture d0 */
	{ 0x9696, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x05), RTS}, 0 },
	/* The message and the endless loop after a quit */
	{ 0xB328, 2, {0x61, 0x00}, {CALL(0x06)}, 0 },
	/* The ends of the three routines that switch the picture, the small
	   text and the printer on and off, after they have changed their
	   flags, which the game looks at: return instead of redrawing */
	{ 0x20FC, 4, {0x4A, 0x2E, 0x99, 0x83}, {0x4C, 0xDF, 0x7F, 0xFF}, 0 },
	{ 0x2100, 2, {0x66, 0x0C}, {RTS}, 0 },
	/* Line breaks */
	{ 0xD77E, 2, {0x6D, 0x04}, {0x60, 0x04}, 0 },
	/* The echo of a key */
	{ 0xB314, 4, {0x4E, 0xAC, 0xCD, 0xD0}, {NOP, NOP}, 0 },
	{ 0xB36E, 2, {0x67, 0x04}, {0x60, 0x04}, 0 },
	/* Random numbers */
	{ 0xEBC4, 4, {0x3F, 0x00, 0x61, 0xA4}, {RANDOM_BELOW, RTS}, 0 },
	{ 0xE8E4, 4, {0x61, 0x00, 0x02, 0x86}, {RANDOM_WORD, NOP}, 0 },
	/* The word from the documentation */
	{ 0xB44E, 2, {0x4A, 0x2C}, {RTS}, 0 },
	/* Where the game reads a command */
	{ 0xCF2A, 2, {0x61, 0x00}, {CALL(0x07)}, 0 },
};

static const char *const jinxter_st_pictures[] = {
	"00", "01", "02", "03", "04", "05", "06", "07", "08", "09", "0A", "0B",
	"0C", "0D", "0E", "0F", "10", "11", "12", "13", "14", "15", "16", "17",
	"18", "19", "1A", "1B", "1C",
};

/* Jinxter 1.2 for the Macintosh. Here the machine's side is not all in
   the program: for files and to end, it calls the application that loaded
   it, through a table it was given. Those calls are replaced whole. */
static const struct ldr_patch jinxter_mac_patches[] = {
	/* Print the character in d1 */
	{ 0xA376, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x00), RTS}, 0 },
	/* Read a line */
	{ 0x419E, 4, {0x48, 0xE7, 0xFF, 0xBC}, {CALL(0x01), RTS}, 0 },
	/* Wait for a key */
	{ 0x4202, 4, {0x61, 0x00, 0x60, 0xDC}, {CALL(0x02), RTS}, 0 },
	/* Load and save a file. The application asks for its name, so there
	   is none here: a0 is cleared first. The X flag is cleared after:
	   the game scrambles what it saves with numbers that depend on the
	   flag, and unscrambles it after these calls. */
	{ 0x407E, 2, {0x48, 0xE7}, {0x91, 0xC8}, 0 },
	{ 0x4080, 4, {0xFE, 0xFE, 0x61, 0x00}, {CALL(0x03), 0x02, 0x3C}, 0 },
	{ 0x4084, 4, {0x62, 0x5C, 0x61, 0x00}, {0x00, 0xEF, RTS}, 0 },
	{ 0x4034, 2, {0x48, 0xE7}, {0x91, 0xC8}, 0 },
	{ 0x4036, 4, {0xFE, 0xFE, 0x61, 0x00}, {CALL(0x04), 0x02, 0x3C}, 0 },
	{ 0x403A, 4, {0x62, 0xA6, 0x61, 0x00}, {0x00, 0xEF, RTS}, 0 },
	/* Show picture d0 */
	{ 0xA2E6, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x05), RTS}, 0 },
	/* The ends of the routines that switch the picture, the small text
	   and the printer on and off: return instead of redrawing */
	{ 0x3044, 4, {0x4A, 0x2E, 0x95, 0xFB}, {0x4C, 0xDF, 0x7F, 0xFF}, 0 },
	{ 0x3048, 2, {0x66, 0x0C}, {RTS}, 0 },
	/* Back to the application: the end */
	{ 0x3FFE, 4, {0x61, 0x00, 0x62, 0xE0}, {CALL(0x06), RTS}, 0 },
	/* Line breaks */
	{ 0xCFD8, 2, {0x6D, 0x04}, {0x60, 0x04}, 0 },
	/* The echo of a key */
	{ 0xAC3C, 4, {0x4E, 0xAC, 0xC8, 0xDE}, {NOP, NOP}, 0 },
	{ 0xAC9A, 2, {0x67, 0x04}, {0x60, 0x04}, 0 },
	/* Random numbers */
	{ 0xE434, 4, {0x3F, 0x00, 0x61, 0xA4}, {RANDOM_BELOW, RTS}, 0 },
	{ 0xE152, 4, {0x61, 0x00, 0x02, 0x88}, {RANDOM_WORD, NOP}, 0 },
	/* The word from the documentation */
	{ 0xAD76, 2, {0x4A, 0x2C}, {RTS}, 0 },
	/* Where the game reads a command */
	{ 0xC790, 2, {0x61, 0x00}, {CALL(0x07)}, 0 },
};

/* One file with all the pictures. */
static const char *const jinxter_mac_pictures[] = { "jinxter.pic" };

/* Corruption 1.11 for the Amiga, the same calls. */
static const struct ldr_patch corruption_patches[] = {
	/* Print the character in d1 */
	{ 0x9AF8, 4, {0x60, 0x00, 0x01, 0x3A}, {CALL(0x00), RTS}, 0 },
	/* Read a line */
	{ 0x9AFC, 4, {0x60, 0x00, 0xA9, 0x7E}, {CALL(0x01), RTS}, 0 },
	/* Wait for a key */
	{ 0x44E6, 4, {0x61, 0x00, 0x57, 0x46}, {CALL(0x02), RTS}, 0 },
	/* Load and save a file */
	{ 0x972A, 4, {0x61, 0x00, 0xFE, 0xBC}, {CALL(0x03), RTS}, 0 },
	{ 0x9744, 4, {0x61, 0x00, 0xFF, 0x38}, {CALL(0x04), RTS}, 0 },
	/* Show picture d0 */
	{ 0x8864, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x05), RTS}, 0 },
	/* The last message and the endless loop after a quit */
	{ 0xA654, 2, {0x4E, 0xAC}, {CALL(0x06)}, 0 },
	/* Switching between the text and the picture screen, and the
	   printer: nothing to do */
	{ 0x30B2, 2, {0x48, 0xE7}, {RTS}, 0 },
	{ 0x310A, 2, {0x48, 0xE7}, {RTS}, 0 },
	{ 0x3128, 2, {0x2F, 0x00}, {RTS}, 0 },
	/* Line breaks */
	{ 0xC4FE, 2, {0x6D, 0x04}, {0x60, 0x04}, 0 },
	/* The echo of a key */
	{ 0xA640, 4, {0x4E, 0xAC, 0xC9, 0x7C}, {NOP, NOP}, 0 },
	{ 0xA69A, 2, {0x67, 0x04}, {0x60, 0x04}, 0 },
	/* A random number below d1 */
	{ 0xE784, 4, {0x3F, 0x00, 0x61, 0xA4}, {RANDOM_BELOW, RTS}, 0 },
	/* Where the game reads a command */
	{ 0xBC0E, 2, {0x61, 0x00}, {CALL(0x07)}, 0 },
};

static const char *const corruption_pictures[] = {
	"c16", "c17", "c18", "c19", "c20", "c21", "c22", "c23", "c24", "c25",
	"c26", "c27", "c28", "c29", "c30", "c31", "c32", "c33", "c34", "c35",
	"c36", "c37", "c41", "c38", "c39", "c40",
};

/* Corruption 1.11 for the Macintosh, as Jinxter there. It has no random
   number call of the second kind and asks for no word. */
static const struct ldr_patch corruption_mac_patches[] = {
	/* Print the character in d1 */
	{ 0x7BB2, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x00), RTS}, 0 },
	/* Read a line */
	{ 0x26C0, 4, {0x48, 0xE7, 0xFF, 0xBC}, {CALL(0x01), RTS}, 0 },
	/* Wait for a key */
	{ 0x2724, 4, {0x61, 0x00, 0x54, 0x86}, {CALL(0x02), RTS}, 0 },
	/* Load and save a file */
	{ 0x1E34, 2, {0x48, 0xE7}, {0x91, 0xC8}, 0 },
	{ 0x1E36, 4, {0xFE, 0xFE, 0x61, 0x00}, {CALL(0x03), 0x02, 0x3C}, 0 },
	{ 0x1E3A, 4, {0x5D, 0x72, 0x61, 0x00}, {0x00, 0xEF, RTS}, 0 },
	{ 0x1DEA, 2, {0x48, 0xE7}, {0x91, 0xC8}, 0 },
	{ 0x1DEC, 4, {0xFE, 0xFE, 0x61, 0x00}, {CALL(0x04), 0x02, 0x3C}, 0 },
	{ 0x1DF0, 4, {0x5D, 0xBC, 0x61, 0x00}, {0x00, 0xEF, RTS}, 0 },
	/* Show picture d0 */
	{ 0x6AA8, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x05), RTS}, 0 },
	/* The ends of the routines that switch modes */
	{ 0x0CFC, 4, {0x4A, 0x2E, 0x96, 0x23}, {0x4C, 0xDF, 0x7F, 0xFF}, 0 },
	{ 0x0D00, 2, {0x66, 0x0C}, {RTS}, 0 },
	/* Back to the application: the end */
	{ 0x1DD0, 4, {0x61, 0x00, 0x5D, 0xDA}, {CALL(0x06), RTS}, 0 },
	/* Line breaks */
	{ 0xA316, 2, {0x6D, 0x04}, {0x60, 0x04}, 0 },
	/* The echo of a key */
	{ 0x84A2, 4, {0x4E, 0xAC, 0xB1, 0xCC}, {NOP, NOP}, 0 },
	{ 0x8500, 2, {0x67, 0x04}, {0x60, 0x04}, 0 },
	/* Random numbers */
	{ 0xC59E, 4, {0x3F, 0x00, 0x61, 0xA4}, {RANDOM_BELOW, RTS}, 0 },
	/* Where the game reads a command */
	{ 0x9A26, 2, {0x61, 0x00}, {CALL(0x07)}, 0 },
};

static const char *const corruption_mac_pictures[] = { "Corruption.pic" };

/* Corruption 1.9 for the Atari ST, as Jinxter there. */
static const struct ldr_patch corruption_st_patches[] = {
	/* Print the character in d1 */
	{ 0x89CA, 4, {0x60, 0x00, 0x01, 0x3A}, {CALL(0x00), RTS}, 0 },
	/* Read a line */
	{ 0x89CE, 4, {0x60, 0x00, 0xAA, 0xCE}, {CALL(0x01), RTS}, 0 },
	/* Wait for a key */
	{ 0x3502, 4, {0x61, 0x00, 0x55, 0xFC}, {CALL(0x02), RTS}, 0 },
	/* Load and save a file */
	{ 0x864A, 4, {0x61, 0x00, 0xFF, 0x48}, {CALL(0x03), RTS}, 0 },
	{ 0x8664, 4, {0x61, 0x00, 0xFF, 0x4A}, {CALL(0x04), RTS}, 0 },
	/* Show picture d0 */
	{ 0x78AE, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x05), RTS}, 0 },
	/* The call after a quit that does not return */
	{ 0x9614, 2, {0x4E, 0xAC}, {CALL(0x06)}, 0 },
	/* The ends of the routines that switch modes */
	{ 0x1012, 4, {0x4A, 0x2E, 0x99, 0xA3}, {0x4C, 0xDF, 0x7F, 0xFF}, 0 },
	{ 0x1016, 2, {0x66, 0x0C}, {RTS}, 0 },
	/* Line breaks */
	{ 0xB51E, 2, {0x6D, 0x04}, {0x60, 0x04}, 0 },
	/* The echo of a key */
	{ 0x9600, 4, {0x4E, 0xAC, 0xBF, 0xAA}, {NOP, NOP}, 0 },
	{ 0x965A, 2, {0x67, 0x04}, {0x60, 0x04}, 0 },
	/* Random numbers */
	{ 0xD7B4, 4, {0x3F, 0x00, 0x61, 0xA4}, {RANDOM_BELOW, RTS}, 0 },
	/* Where the game reads a command */
	{ 0xAC2E, 2, {0x61, 0x00}, {CALL(0x07)}, 0 },
};

/* The disk has numbers for names: see own_disk_files(). */
/* Fish! 1.03 for the Amiga. */
static const struct ldr_patch fish_patches[] = {
	/* Print the character in d1 */
	{ 0xD9BA, 4, {0x60, 0x00, 0x01, 0x86}, {CALL(0x00), RTS}, 0 },
	/* Read a line */
	{ 0xD9BE, 4, {0x60, 0x00, 0xE8, 0xAC}, {CALL(0x01), RTS}, 0 },
	/* Wait for a key */
	{ 0xC2D6, 4, {0x61, 0x00, 0x14, 0x80}, {CALL(0x02), RTS}, 0 },
	/* Load and save a file */
	{ 0xD2B6, 4, {0x61, 0x00, 0xFE, 0xBC}, {CALL(0x03), RTS}, 0 },
	{ 0xD2D0, 4, {0x61, 0x00, 0xFF, 0x38}, {CALL(0x04), RTS}, 0 },
	/* Show picture d0 */
	{ 0xCAEC, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x05), RTS}, 0 },
	/* The last message and the endless loop after a quit */
	{ 0xF824, 2, {0x4E, 0xAC}, {CALL(0x06)}, 0 },
	/* Switching between the text and the picture screen, and the
	   printer: nothing to do */
	{ 0x8B6E, 2, {0x48, 0xE7}, {RTS}, 0 },
	{ 0x8BC6, 2, {0x48, 0xE7}, {RTS}, 0 },
	{ 0x8BE4, 2, {0x2F, 0x00}, {RTS}, 0 },
	/* Line breaks */
	{ 0x10868, 2, {0x6D, 0x04}, {0x60, 0x04}, 0 },
	/* The echo of a key */
	{ 0xF810, 4, {0x4E, 0xAC, 0x4F, 0xD6}, {NOP, NOP}, 0 },
	{ 0xE402, 2, {0x67, 0x04}, {0x60, 0x04}, 0 },
	/* Random numbers: one below d1, and a word */
	{ 0x11EE0, 4, {0x3F, 0x00, 0x61, 0xA4}, {RANDOM_BELOW, RTS}, 0 },
	{ 0x11AB4, 4, {0x61, 0x00, 0x03, 0xD2}, {RANDOM_WORD, NOP}, 0 },
	/* The word from the documentation */
	{ 0xE464, 2, {0x4A, 0x2C}, {RTS}, 0 },
	/* Where the game reads a command */
	{ 0xF966, 2, {0x61, 0x00}, {CALL(0x07)}, 0 },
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
static const struct ldr_patch myth_patches[] = {
	/* Print the character in d1 */
	{ 0xBAFA, 4, {0x60, 0x00, 0x01, 0x88}, {CALL(0x00), RTS}, 0 },
	/* Read a line */
	{ 0xBAFE, 4, {0x60, 0x00, 0xE8, 0xD0}, {CALL(0x01), RTS}, 0 },
	/* Wait for a key */
	{ 0xA43A, 4, {0x61, 0x00, 0x13, 0xE8}, {CALL(0x02), RTS}, 0 },
	/* Load and save a file */
	{ 0xB33A, 4, {0x61, 0x00, 0xFE, 0xBC}, {CALL(0x03), RTS}, 0 },
	{ 0xB354, 4, {0x61, 0x00, 0xFF, 0x38}, {CALL(0x04), RTS}, 0 },
	/* Show picture d0 */
	{ 0xAC4C, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x05), RTS}, 0 },
	/* The last message and the endless loop after a quit */
	{ 0xDBC4, 2, {0x4E, 0xAC}, {CALL(0x06)}, 0 },
	/* Switching between the text and the picture screen, and the
	   printer: nothing to do */
	{ 0x7912, 2, {0x48, 0xE7}, {RTS}, 0 },
	{ 0x796A, 2, {0x48, 0xE7}, {RTS}, 0 },
	{ 0x7988, 2, {0x2F, 0x00}, {RTS}, 0 },
	/* Line breaks */
	{ 0xE982, 2, {0x6D, 0x04}, {0x60, 0x04}, 0 },
	/* The echo of a key */
	{ 0xDBB0, 4, {0x4E, 0xAC, 0x36, 0xF8}, {NOP, NOP}, 0 },
	{ 0xC5EE, 2, {0x67, 0x04}, {0x60, 0x04}, 0 },
	/* Random numbers: one below d1 */
	{ 0xFEBC, 4, {0x3F, 0x00, 0x61, 0xA4}, {RANDOM_BELOW, RTS}, 0 },
	/* Where the game reads a command */
	{ 0xDCD6, 2, {0x61, 0x00}, {CALL(0x07)}, 0 },
};

static const char *const myth_pictures[] = { "m16", "m17", "m18", "m19" };

/* Fish! 1.0 for the Atari ST, on a disk like Corruption's. */
static const struct ldr_patch fish_st_patches[] = {
	/* Print the character in d1 */
	{ 0x9D4A, 4, {0x60, 0x00, 0xF9, 0xD0}, {CALL(0x00), RTS}, 0 },
	/* Read a line */
	{ 0x9D4E, 4, {0x60, 0x00, 0x07, 0x6C}, {CALL(0x01), RTS}, 0 },
	/* Wait for a key */
	{ 0xA520, 4, {0x61, 0x00, 0xF1, 0xF2}, {CALL(0x02), RTS}, 0 },
	/* Load and save a file */
	{ 0x94A8, 4, {0x61, 0x00, 0xFF, 0x48}, {CALL(0x03), RTS}, 0 },
	{ 0x94C2, 4, {0x61, 0x00, 0xFF, 0x4A}, {CALL(0x04), RTS}, 0 },
	/* Show picture d0 */
	{ 0x88C2, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x05), RTS}, 0 },
	/* The call after a quit that does not return */
	{ 0xBC20, 2, {0x4E, 0xAC}, {CALL(0x06)}, 0 },
	/* The ends of the routines that switch modes */
	{ 0x25A8, 4, {0x4A, 0x2E, 0x99, 0x83}, {0x4C, 0xDF, 0x7F, 0xFF}, 0 },
	{ 0x25AC, 2, {0x66, 0x0C}, {RTS}, 0 },
	/* Line breaks */
	{ 0xCBC6, 2, {0x6D, 0x04}, {0x60, 0x04}, 0 },
	/* The echo of a key */
	{ 0xBC0C, 4, {0x4E, 0xAC, 0xCD, 0xF0}, {NOP, NOP}, 0 },
	{ 0xA466, 2, {0x67, 0x04}, {0x60, 0x04}, 0 },
	/* Random numbers */
	{ 0xE26C, 4, {0x3F, 0x00, 0x61, 0xA4}, {RANDOM_BELOW, RTS}, 0 },
	{ 0xDE38, 4, {0x61, 0x00, 0x03, 0xDA}, {RANDOM_WORD, NOP}, 0 },
	/* The question for a word from the documentation */
	{ 0xA792, 2, {0x4A, 0x2C}, {RTS}, 0 },
	/* Where the game reads a command */
	{ 0xBD5E, 2, {0x61, 0x00}, {CALL(0x07)}, 0 },
};

/* The Pawn 2.2 for the Amiga. The game and the code that starts it are
   one scrambled file; the game begins further in. */
static const struct ldr_patch pawn_patches[] = {
	/* Print the character in d1 */
	{ 0x3F4A, 4, {0x60, 0x00, 0xD3, 0x7C}, {CALL(0x00), RTS}, 0 },
	/* Read a line */
	{ 0x3F4E, 4, {0x60, 0x00, 0xD8, 0x3C}, {CALL(0x01), RTS}, 0 },
	/* Wait for a key */
	{ 0x17F2, 4, {0x4D, 0xFA, 0xE8, 0x28}, {CALL(0x02), RTS}, 0 },
	/* Load and save a file */
	{ 0x7C1E, 4, {0x61, 0x00, 0xFF, 0x2E}, {CALL(0x03), RTS}, 0 },
	{ 0x7C36, 4, {0x61, 0x00, 0xFF, 0x42}, {CALL(0x04), RTS}, 0 },
	/* Show picture d0 */
	{ 0x73BC, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x05), RTS}, 0 },
	/* The call after a quit, before an endless loop */
	{ 0x7EC4, 2, {0x61, 0x00}, {CALL(0x06)}, 0 },
	/* Switching between the text and the picture screen, and the
	   colour of the pointer: nothing to do */
	{ 0x426, 2, {0x48, 0xE7}, {RTS}, 0 },
	{ 0x47E, 2, {0x48, 0xE7}, {RTS}, 0 },
	{ 0x49C, 2, {0x2F, 0x00}, {RTS}, 0 },
	/* Line breaks */
	{ 0x8672, 2, {0x6D, 0x04}, {0x60, 0x04}, 0 },
	/* The echo of a key */
	{ 0x7EA8, 4, {0x61, 0x00, 0x07, 0xE4}, {NOP, NOP}, 0 },
	{ 0x7FBA, 2, {0x67, 0x04}, {0x60, 0x04}, 0 },
	/* Random numbers: one below d1, and a word */
	{ 0x7340, 4, {0x3F, 0x00, 0x61, 0xA4}, {RANDOM_BELOW, RTS}, 0 },
	{ 0xBF3E, 4, {0x61, 0x00, 0xB3, 0xA8}, {RANDOM_WORD, NOP}, 0 },
	/* The word from the documentation */
	{ 0x88AE, 2, {0x4A, 0x2C}, {RTS}, 0 },
	/* Where the game reads a command */
	{ 0xB4BE, 2, {0x61, 0x00}, {CALL(0x07)}, 0 },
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
static const struct ldr_patch pawn_st_patches[] = {
	/* Print the character in d1 */
	{ 0x3F40, 4, {0x60, 0x00, 0xC2, 0x52}, {CALL(0x00), RTS}, 0 },
	/* Read a line */
	{ 0x3F44, 4, {0x60, 0x00, 0xE3, 0x36}, {CALL(0x01), RTS}, 0 },
	/* Wait for a key */
	{ 0x22DC, 4, {0x4D, 0xFA, 0xDD, 0x3E}, {CALL(0x02), RTS}, 0 },
	/* Load and save a file */
	{ 0x718E, 4, {0x61, 0x00, 0xFF, 0x48}, {CALL(0x03), RTS}, 0 },
	{ 0x71A4, 4, {0x61, 0x00, 0xFF, 0x4E}, {CALL(0x04), RTS}, 0 },
	/* Show picture d0 */
	{ 0xDC8, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x05), RTS}, 0 },
	/* What is done after a quit */
	{ 0x827A, 2, {0x4D, 0xEC}, {CALL(0x06)}, 0 },
	/* Line breaks */
	{ 0x7E4A, 2, {0x6D, 0x04}, {0x60, 0x04}, 0 },
	/* The echo of a key */
	{ 0x8266, 4, {0x61, 0x00, 0xFB, 0xFE}, {NOP, NOP}, 0 },
	{ 0x8402, 2, {0x67, 0x04}, {0x60, 0x04}, 0 },
	/* Random numbers: one below d1, and a word */
	{ 0x7414, 4, {0x3F, 0x00, 0x61, 0xA4}, {RANDOM_BELOW, RTS}, 0 },
	{ 0xBC1E, 4, {0x61, 0x00, 0xB7, 0x9C}, {RANDOM_WORD, NOP}, 0 },
	/* Where the game reads a command */
	{ 0xB19E, 2, {0x61, 0x00}, {CALL(0x07)}, 0 },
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
   own, see unpack_68k_mac(). */
static const struct ldr_patch pawn_mac_patches[] = {
	/* Print the character in d1 */
	{ 0x34CA, 4, {0x60, 0x00, 0xD1, 0x38}, {CALL(0x00), RTS}, 0 },
	/* Read a line */
	{ 0x34CE, 4, {0x60, 0x00, 0xDB, 0x34}, {CALL(0x01), RTS}, 0 },
	/* Wait for a key */
	{ 0x1068, 4, {0x4D, 0xFA, 0xEF, 0xB2}, {CALL(0x02), RTS}, 0 },
	/* Load and save a file, as Jinxter for the Mac does: the application
	   asks for the name */
	{ 0x753C, 2, {0x48, 0xE7}, {0x91, 0xC8}, 0 },
	{ 0x753E, 4, {0xFE, 0xFE, 0x4D, 0xFA}, {CALL(0x03), 0x02, 0x3C}, 0 },
	{ 0x7542, 4, {0x8A, 0xDA, 0x61, 0x00}, {0x00, 0xEF, RTS}, 0 },
	{ 0x74F2, 2, {0x48, 0xE7}, {0x91, 0xC8}, 0 },
	{ 0x74F4, 4, {0xFE, 0xFE, 0x4D, 0xFA}, {CALL(0x04), 0x02, 0x3C}, 0 },
	{ 0x74F8, 4, {0x8B, 0x24, 0x61, 0x00}, {0x00, 0xEF, RTS}, 0 },
	/* Show picture d0 */
	{ 0x6888, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x05), RTS}, 0 },
	/* Back to the application: the end */
	{ 0x70E4, 4, {0x60, 0x00, 0x03, 0xDE}, {CALL(0x06), RTS}, 0 },
	/* The ends of the routines that switch modes */
	{ 0x09C6, 4, {0x61, 0x00, 0x00, 0x42}, {0x4C, 0xDF, 0x7F, 0xFF}, 0 },
	{ 0x09CA, 2, {0x30, 0x2E}, {RTS}, 0 },
	/* Line breaks */
	{ 0x7A32, 2, {0x6D, 0x04}, {0x60, 0x04}, 0 },
	/* The echo of a key */
	{ 0x70C8, 4, {0x61, 0x00, 0x09, 0x84}, {NOP, NOP}, 0 },
	{ 0x7216, 2, {0x67, 0x04}, {0x60, 0x04}, 0 },
	/* Random numbers: one below d1, and a word */
	{ 0x680C, 4, {0x3F, 0x00, 0x61, 0xA4}, {RANDOM_BELOW, RTS}, 0 },
	{ 0xCF5A, 4, {0x61, 0x00, 0x98, 0x58}, {RANDOM_WORD, NOP}, 0 },
	/* The word from the documentation */
	{ 0x7BBE, 2, {0x4A, 0x2C}, {RTS}, 0 },
	/* Where the game reads a command */
	{ 0xA7FA, 2, {0x61, 0x00}, {CALL(0x07)}, 0 },
};

static const char *const pawn_mac_pictures[] = { "pawn.pic" };

/* The Guild of Thieves for the Macintosh, on a 400K MFS disk: scrambled
   and partly inverted as Jinxter there, and calling the application the
   same way. */
static const struct ldr_patch guild_mac_patches[] = {
	/* Print the character in d1 */
	{ 0x6722, 4, {0x60, 0x00, 0x13, 0xBC}, {CALL(0x00), RTS}, 0 },
	/* Read a line */
	{ 0x6726, 4, {0x60, 0x00, 0x15, 0x44}, {CALL(0x01), RTS}, 0 },
	/* Wait for a key */
	{ 0x7CD0, 4, {0x61, 0x00, 0xF8, 0xEE}, {CALL(0x02), RTS}, 0 },
	/* Load and save a file, as Jinxter for the Mac does */
	{ 0x6BBC, 2, {0x48, 0xE7}, {0x91, 0xC8}, 0 },
	{ 0x6BBE, 4, {0xFE, 0xFE, 0x61, 0x00}, {CALL(0x03), 0x02, 0x3C}, 0 },
	{ 0x6BC2, 4, {0x09, 0xFE, 0x61, 0x00}, {0x00, 0xEF, RTS}, 0 },
	{ 0x6B72, 2, {0x48, 0xE7}, {0x91, 0xC8}, 0 },
	{ 0x6B74, 4, {0xFE, 0xFE, 0x61, 0x00}, {CALL(0x04), 0x02, 0x3C}, 0 },
	{ 0x6B78, 4, {0x0A, 0x48, 0x61, 0x00}, {0x00, 0xEF, RTS}, 0 },
	/* Show picture d0 */
	{ 0xAAAC, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x05), RTS}, 0 },
	/* The ends of the routines that switch modes */
	{ 0x6FE0, 4, {0x4A, 0x2E, 0x01, 0xB3}, {0x4C, 0xDF, 0x7F, 0xFF}, 0 },
	{ 0x6FE4, 2, {0x66, 0x0C}, {RTS}, 0 },
	/* Back to the application: the end */
	{ 0x9C4E, 4, {0x60, 0x00, 0xCE, 0xF4}, {CALL(0x06), RTS}, 0 },
	/* Line breaks */
	{ 0xAA4C, 2, {0x6D, 0x04}, {0x60, 0x04}, 0 },
	/* The echo of a key */
	{ 0x9C3A, 4, {0x61, 0x00, 0x0E, 0x2C}, {NOP, NOP}, 0 },
	{ 0x9D84, 2, {0x67, 0x04}, {0x60, 0x04}, 0 },
	/* Random numbers */
	{ 0xA094, 4, {0x3F, 0x00, 0x61, 0xA4}, {RANDOM_BELOW, RTS}, 0 },
	{ 0xD87C, 4, {0x61, 0x00, 0xC7, 0xBE}, {RANDOM_WORD, NOP}, 0 },
	/* The word from the documentation */
	{ 0x7A0E, 2, {0x4A, 0x2C}, {RTS}, 0 },
	/* Where the game reads a command */
	{ 0xFC50, 2, {0x61, 0x00}, {CALL(0x07)}, 0 },
};

static const char *const guild_mac_pictures[] = { "guild.pic" };

/* The Guild of Thieves for the Amiga: the ST's game, in one scrambled
   file. This is the release whose disk calls itself version 1.01. */
static const struct ldr_patch guild_patches[] = {
	/* Print the character in d1 */
	{ 0x7696, 4, {0x60, 0x00, 0x0F, 0x94}, {CALL(0x00), RTS}, 0 },
	/* Read a line */
	{ 0x769A, 4, {0x60, 0x00, 0x11, 0xCC}, {CALL(0x01), RTS}, 0 },
	/* Wait for a key */
	{ 0x88D2, 4, {0x61, 0x00, 0xF5, 0x0C}, {CALL(0x02), RTS}, 0 },
	/* Load and save a file */
	{ 0xAF0A, 4, {0x61, 0x00, 0xFF, 0x2E}, {CALL(0x03), RTS}, 0 },
	{ 0xAF22, 4, {0x61, 0x00, 0xFF, 0x42}, {CALL(0x04), RTS}, 0 },
	/* Show picture d0 */
	{ 0xBA30, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x05), RTS}, 0 },
	/* The call after a quit that does not return */
	{ 0xA942, 2, {0x61, 0x00}, {CALL(0x06)}, 0 },
	/* Switching between the text and the picture screen, and the
	   colour of the pointer: nothing to do */
	{ 0x7088, 2, {0x48, 0xE7}, {RTS}, 0 },
	{ 0x70E0, 2, {0x48, 0xE7}, {RTS}, 0 },
	{ 0x70FE, 2, {0x2F, 0x00}, {RTS}, 0 },
	/* Line breaks */
	{ 0xB9D0, 2, {0x6D, 0x04}, {0x60, 0x04}, 0 },
	/* The echo of a key */
	{ 0xA92E, 4, {0x61, 0x00, 0x10, 0xBC}, {NOP, NOP}, 0 },
	{ 0xAA28, 2, {0x67, 0x04}, {0x60, 0x04}, 0 },
	/* Random numbers: one below d1, and a word */
	{ 0xB018, 4, {0x3F, 0x00, 0x61, 0xA4}, {RANDOM_BELOW, RTS}, 0 },
	{ 0xE80C, 4, {0x61, 0x00, 0xC7, 0xB2}, {RANDOM_WORD, NOP}, 0 },
	/* The word from the documentation */
	{ 0x855A, 2, {0x4A, 0x2C}, {RTS}, 0 },
	/* Where the game reads a command */
	{ 0x10BF0, 2, {0x61, 0x00}, {CALL(0x07)}, 0 },
};

/* The release before it, whose disk has no version. */
static const struct ldr_patch guild_old_patches[] = {
	/* Print the character in d1 */
	{ 0x768A, 4, {0x60, 0x00, 0x0F, 0xE0}, {CALL(0x00), RTS}, 0 },
	/* Read a line */
	{ 0x768E, 4, {0x60, 0x00, 0x12, 0x18}, {CALL(0x01), RTS}, 0 },
	/* Wait for a key */
	{ 0x8912, 4, {0x61, 0x00, 0xF4, 0xC0}, {CALL(0x02), RTS}, 0 },
	/* Load and save a file */
	{ 0xAF4A, 4, {0x61, 0x00, 0xFF, 0x2E}, {CALL(0x03), RTS}, 0 },
	{ 0xAF62, 4, {0x61, 0x00, 0xFF, 0x42}, {CALL(0x04), RTS}, 0 },
	/* Show picture d0 */
	{ 0xBA70, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x05), RTS}, 0 },
	/* The call after a quit that does not return */
	{ 0xA982, 2, {0x61, 0x00}, {CALL(0x06)}, 0 },
	/* Switching between the text and the picture screen, and the
	   colour of the pointer: nothing to do */
	{ 0x707A, 2, {0x48, 0xE7}, {RTS}, 0 },
	{ 0x70D2, 2, {0x48, 0xE7}, {RTS}, 0 },
	{ 0x70F0, 2, {0x2F, 0x00}, {RTS}, 0 },
	/* Line breaks */
	{ 0xBA10, 2, {0x6D, 0x04}, {0x60, 0x04}, 0 },
	/* The echo of a key */
	{ 0xA96E, 4, {0x61, 0x00, 0x10, 0xBC}, {NOP, NOP}, 0 },
	{ 0xAA68, 2, {0x67, 0x04}, {0x60, 0x04}, 0 },
	/* Random numbers: one below d1, and a word */
	{ 0xB058, 4, {0x3F, 0x00, 0x61, 0xA4}, {RANDOM_BELOW, RTS}, 0 },
	{ 0xE84C, 4, {0x61, 0x00, 0xC7, 0xB2}, {RANDOM_WORD, NOP}, 0 },
	/* The word from the documentation */
	{ 0x859A, 2, {0x4A, 0x2C}, {RTS}, 0 },
	/* Where the game reads a command */
	{ 0x10C30, 2, {0x61, 0x00}, {CALL(0x07)}, 0 },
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
static const struct ldr_patch guild_st_patches[] = {
	/* Print the character in d1 */
	{ 0x6776, 4, {0x60, 0x00, 0x1C, 0xFC}, {CALL(0x00), RTS}, 0 },
	/* Read a line */
	{ 0x677A, 4, {0x60, 0x00, 0x20, 0x60}, {CALL(0x01), RTS}, 0 },
	/* Wait for a key */
	{ 0x8840, 4, {0x61, 0x00, 0xF2, 0x62}, {CALL(0x02), RTS}, 0 },
	/* Load and save a file */
	{ 0xAE6C, 4, {0x61, 0x00, 0xFF, 0x48}, {CALL(0x03), RTS}, 0 },
	{ 0xAE82, 4, {0x61, 0x00, 0xFF, 0x4E}, {CALL(0x04), RTS}, 0 },
	/* Show picture d0 */
	{ 0xB966, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x05), RTS}, 0 },
	/* The message and the endless loop after a quit */
	{ 0xA3B2, 2, {0x61, 0x00}, {CALL(0x06)}, 0 },
	/* The ends of the routines that switch modes */
	{ 0x7190, 4, {0x4A, 0x2E, 0x00, 0xDF}, {0x4C, 0xDF, 0x7F, 0xFF}, 0 },
	{ 0x7194, 2, {0x66, 0x0C}, {RTS}, 0 },
	/* Line breaks */
	{ 0xB8E4, 2, {0x6D, 0x04}, {0x60, 0x04}, 0 },
	/* The echo of a key */
	{ 0xA39E, 4, {0x61, 0x00, 0x15, 0x60}, {NOP, NOP}, 0 },
	{ 0xA50C, 2, {0x67, 0x04}, {0x60, 0x04}, 0 },
	/* Random numbers */
	{ 0xAF2C, 4, {0x3F, 0x00, 0x61, 0xA4}, {RANDOM_BELOW, RTS}, 0 },
	{ 0xE7B4, 4, {0x61, 0x00, 0xC7, 0x1E}, {RANDOM_WORD, NOP}, 0 },
	/* The question for a word from the documentation */
	{ 0x8D52, 2, {0x4A, 0x2C}, {RTS}, 0 },
	/* Where the game reads a command */
	{ 0x10BA4, 2, {0x61, 0x00}, {CALL(0x07)}, 0 },
};

/* The Pawn 2.1 for the Atari ST on a disk like Corruption's: a later
   build, with four more bytes of code before what follows a quit, the echo
   of a key, the random word and the command. */
static const struct ldr_patch pawn_st_disk_patches[] = {
	/* Print the character in d1 */
	{ 0x3F40, 4, {0x60, 0x00, 0xC2, 0x52}, {CALL(0x00), RTS}, 0 },
	/* Read a line */
	{ 0x3F44, 4, {0x60, 0x00, 0xE3, 0x36}, {CALL(0x01), RTS}, 0 },
	/* Wait for a key */
	{ 0x22DC, 4, {0x4D, 0xFA, 0xDD, 0x3E}, {CALL(0x02), RTS}, 0 },
	/* Load and save a file */
	{ 0x718E, 4, {0x61, 0x00, 0xFF, 0x48}, {CALL(0x03), RTS}, 0 },
	{ 0x71A4, 4, {0x61, 0x00, 0xFF, 0x4E}, {CALL(0x04), RTS}, 0 },
	/* Show picture d0 */
	{ 0xDC8, 4, {0x48, 0xE7, 0xFF, 0xFE}, {CALL(0x05), RTS}, 0 },
	/* What is done after a quit */
	{ 0x827E, 2, {0x4D, 0xEC}, {CALL(0x06)}, 0 },
	/* Line breaks */
	{ 0x7E4A, 2, {0x6D, 0x04}, {0x60, 0x04}, 0 },
	/* The echo of a key */
	{ 0x826A, 4, {0x61, 0x00, 0xFB, 0xFA}, {NOP, NOP}, 0 },
	{ 0x8406, 2, {0x67, 0x04}, {0x60, 0x04}, 0 },
	/* Random numbers: one below d1, and a word */
	{ 0x7414, 4, {0x3F, 0x00, 0x61, 0xA4}, {RANDOM_BELOW, RTS}, 0 },
	{ 0xBC22, 4, {0x61, 0x00, 0xB7, 0x98}, {RANDOM_WORD, NOP}, 0 },
	/* Where the game reads a command */
	{ 0xB1A2, 2, {0x61, 0x00}, {CALL(0x07)}, 0 },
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

const struct m68k_game m68k_games[] = {
	{ LDR_JINXTER, .machine = LDR_AMIGA,
	  .program = "j31", .program_size = 197800,
	  .entry = 0xE822, .base = 0x701C, .status_flag = 0x701C + 0x32AA,
	  .column = 0x701C - 0x66D6, .line_buffer = 0x701C + 0x638E,
	  .column_bytes = 2,
	  .patches = jinxter_patches, .patch_count = LDR_COUNT(jinxter_patches),
	  .pictures = jinxter_pictures, .picture_count = LDR_COUNT(jinxter_pictures),
	  .packed = M68K_PACK_NONE, .amiga_title = &jinxter_title },
	{ LDR_JINXTER, .machine = LDR_ATARI_ST,
	  .program = "JINXTER.REL", .program_size = 209234,
	  .entry = 0xB074, .base = 0x701C, .status_flag = 0x701C - 0x53E,
	  .column = 0x701C - 0x6484, .line_buffer = 0x701C + 0x2C8E,
	  .column_bytes = 1,
	  .patches = jinxter_st_patches, .patch_count = LDR_COUNT(jinxter_st_patches),
	  .pictures = jinxter_st_pictures, .picture_count = LDR_COUNT(jinxter_st_pictures),
	  .packed = M68K_PACK_NONE, .title_picture = "1D", .title_palettes = 0x2CB18 },
	/* The original disk, laid out as Corruption's (.stx) */
	{ LDR_JINXTER, .machine = LDR_ATARI_ST,
	  .program = "1", .program_size = 90258,
	  .entry = 0xB074, .base = 0x701C, .status_flag = 0x701C - 0x53E,
	  .column = 0x701C - 0x6484, .line_buffer = 0x701C + 0x2C8E,
	  .column_bytes = 1,
	  .patches = jinxter_st_patches, .patch_count = LDR_COUNT(jinxter_st_patches),
	  .pictures = st_numbered_pictures, .picture_count = 29,
	  .back = "7", .back_size = 77592, .packed = M68K_PACK_HUFFMAN, .title_picture = "31",
	  .title_palettes = 0x2CB18 },
	{ LDR_JINXTER, .machine = LDR_MAC,
	  .program = "jinxter.ovr", .program_size = 182140,
	  .entry = 0xA9CA, .base = 0x701C, .status_flag = 0x701C - 0x86C,
	  .column = 0x701C - 0x672C, .line_buffer = 0x701C + 0x2882,
	  .column_bytes = 2, .inverted = 0x701C - 0x6706,
	  .patches = jinxter_mac_patches, .patch_count = LDR_COUNT(jinxter_mac_patches),
	  .pictures = jinxter_mac_pictures, .picture_count = 1,
	  .packed = M68K_PACK_NONE },
	{ LDR_CORRUPTION, .machine = LDR_AMIGA,
	  .program = "c2", .program_size = 160000,
	  .entry = 0xA26A, .base = 0x7628, .status_flag = 0x7628 - 0x112C,
	  .column = 0x7628 - 0x5BE8, .line_buffer = 0x7628 + 0x17F6,
	  .column_bytes = 2,
	  .patches = corruption_patches, .patch_count = LDR_COUNT(corruption_patches),
	  .pictures = corruption_pictures, .picture_count = LDR_COUNT(corruption_pictures),
	  .front = "c1", .front_size = 41608, .front_kept = 0x60C, .back = "c15",
	  .back_size = 34220, .packed = M68K_PACK_NONE, .amiga_title = &corruption_title },
	{ LDR_CORRUPTION, .machine = LDR_MAC,
	  .program = "Corruption.ovr", .program_size = 200140,
	  .entry = 0x813C, .base = 0x701C, .status_flag = 0x701C - 0x28DC,
	  .column = 0x701C - 0x6708, .line_buffer = 0x701C + 0x76,
	  .column_bytes = 2, .inverted = 0x701C - 0x66E2,
	  .patches = corruption_mac_patches, .patch_count = LDR_COUNT(corruption_mac_patches),
	  .pictures = corruption_mac_pictures, .picture_count = 1,
	  .packed = M68K_PACK_NONE },
	{ LDR_CORRUPTION, .machine = LDR_ATARI_ST,
	  .program = "1", .program_size = 96632,
	  .entry = 0x9274, .base = 0x701C, .status_flag = 0x701C - 0x1AF8,
	  .column = 0x701C - 0x6424, .line_buffer = 0x701C + 0xEAC,
	  .column_bytes = 1,
	  .patches = corruption_st_patches, .patch_count = LDR_COUNT(corruption_st_patches),
	  .pictures = st_numbered_pictures, .picture_count = 26,
	  .back = "29", .back_size = 81536, .packed = M68K_PACK_HUFFMAN, .title_picture = "28",
	  .title_palettes = 0x1AC2C },
	/* The release that calls itself 1.11: the same interpreter. */
	{ LDR_CORRUPTION, .machine = LDR_ATARI_ST,
	  .program = "1", .program_size = 96634,
	  .entry = 0x9274, .base = 0x701C, .status_flag = 0x701C - 0x1AF8,
	  .column = 0x701C - 0x6424, .line_buffer = 0x701C + 0xEAC,
	  .column_bytes = 1,
	  .patches = corruption_st_patches, .patch_count = LDR_COUNT(corruption_st_patches),
	  .pictures = st_numbered_pictures, .picture_count = 26,
	  .back = "29", .back_size = 81536, .packed = M68K_PACK_HUFFMAN, .title_picture = "28",
	  .title_palettes = 0x1AC3E },
	{ LDR_FISH, .machine = LDR_AMIGA,
	  .program = "f3", .program_size = 160000,
	  .entry = 0xCD42, .base = 0x75D8, .status_flag = 0x75D8 + 0x2144,
	  .column = 0x75D8 - 0x4150, .line_buffer = 0x75D8 + 0x4B90,
	  .column_bytes = 2,
	  .patches = fish_patches, .patch_count = LDR_COUNT(fish_patches),
	  .pictures = fish_pictures, .picture_count = LDR_COUNT(fish_pictures),
	  .front = "f1", .front_size = 37120, .front_kept = 0x5BC, .back = "f4",
	  .back_size = 41600, .packed = M68K_PACK_NONE, .back_overlap = 10, .own_header = 1,
	  .amiga_title = &fish_title },
	{ LDR_MYTH, .machine = LDR_AMIGA,
	  .program = "m1", .program_size = 140288,
	  .entry = 0xAE08, .base = 0x701C, .status_flag = 0x701C + 0x138E,
	  .column = 0x701C - 0x41D6, .line_buffer = 0x701C + 0x32AE,
	  .column_bytes = 2,
	  .patches = myth_patches, .patch_count = LDR_COUNT(myth_patches),
	  .pictures = myth_pictures, .picture_count = LDR_COUNT(myth_pictures),
	  .packed = M68K_PACK_NONE },
	{ LDR_FISH, .machine = LDR_ATARI_ST,
	  .program = "1", .program_size = 98386,
	  .entry = 0xA1A8, .base = 0x701C, .status_flag = 0x701C - 0xDEC,
	  .column = 0x701C - 0x6484, .line_buffer = 0x701C + 0x1EC2,
	  .column_bytes = 1,
	  .patches = fish_st_patches, .patch_count = LDR_COUNT(fish_st_patches),
	  .pictures = st_numbered_pictures, .picture_count = 27,
	  .back = "30", .back_size = 75392, .packed = M68K_PACK_HUFFMAN, .title_picture = "29",
	  .title_palettes = 0x2DD68 },
	{ LDR_GUILD, .machine = LDR_ATARI_ST,
	  .program = "1", .program_size = 143914,
	  .entry = 0x7F44, .base = 0x1C, .status_flag = 0x1C + 0x2A3A,
	  .column = 0x1C + 0x32E, .line_buffer = 0x1C + 0x5F7E,
	  .column_bytes = 1,
	  .patches = guild_st_patches, .patch_count = LDR_COUNT(guild_st_patches),
	  .pictures = st_numbered_pictures, .picture_count = 29,
	  .packed = M68K_PACK_HUFFMAN, .title_picture = "31", .title_palettes = 0x23F00 },
	{ LDR_PAWN, .machine = LDR_AMIGA,
	  .program = PAWN_DIR "Pawn22", .program_size = 142080,
	  .entry = 0x7350, .base = 0x1C, .status_flag = 0x1C + 0x42CC,
	  .column = 0x1C + 0x1EB4, .line_buffer = 0x1C + 0x6BB0,
	  .column_bytes = 2,
	  .patches = pawn_patches, .patch_count = LDR_COUNT(pawn_patches),
	  .pictures = pawn_pictures, .picture_count = LDR_COUNT(pawn_pictures),
	  .packed = M68K_PACK_NONE, .amiga_title = &pawn_title },
	{ LDR_PAWN, .machine = LDR_ATARI_ST,
	  .program = "THE_PAWN.TOS", .program_size = 124256,
	  .entry = 0x7424, .base = 0x1C, .status_flag = 0x1C + 0x42C4,
	  .column = 0x1C + 0x1B70, .line_buffer = 0x1C + 0x6B9C,
	  .column_bytes = 1,
	  .patches = pawn_st_patches, .patch_count = LDR_COUNT(pawn_st_patches),
	  .pictures = pawn_st_pictures, .picture_count = LDR_COUNT(pawn_st_pictures),
	  .packed = M68K_PACK_NONE, .title_picture = PAWN_ST_DIR "EQ.DAT", .title_palettes = 0x1CC5C },
	{ LDR_PAWN, .machine = LDR_ATARI_ST,
	  .program = "AUTO/PAWN.PRG", .program_size = 92468,
	  .entry = 0x7424, .base = 0x1C, .status_flag = 0x1C + 0x42C4,
	  .column = 0x1C + 0x1B70, .line_buffer = 0x1C + 0x6B9C,
	  .column_bytes = 1,
	  .patches = pawn_st_patches, .patch_count = LDR_COUNT(pawn_st_patches),
	  .pictures = pawn_st_pictures, .picture_count = LDR_COUNT(pawn_st_pictures),
	  .packed = M68K_PACK_ICE, .title_picture = PAWN_ST_DIR "EQ.DAT",
	  .title_palettes = 0x1CC5C },
	{ LDR_PAWN, .machine = LDR_ATARI_ST,
	  .program = "1", .program_size = 109738,
	  .entry = 0x7424, .base = 0x1C, .status_flag = 0x1C + 0x42C4,
	  .column = 0x1C + 0x1B70, .line_buffer = 0x1C + 0x6B9C,
	  .column_bytes = 1,
	  .patches = pawn_st_disk_patches, .patch_count = LDR_COUNT(pawn_st_disk_patches),
	  .pictures = st_numbered_pictures, .picture_count = LDR_COUNT(st_numbered_pictures),
	  .packed = M68K_PACK_HUFFMAN, .title_picture = "32", .title_palettes = 0x1CC60 },
	{ LDR_PAWN, .machine = LDR_MAC,
	  .program = "Pawn.ovr", .program_size = 107392,
	  .entry = 0x681C, .base = 0x1C, .status_flag = 0x1C + 0x364E,
	  .column = 0x1C + 0x1806, .line_buffer = 0x1C + 0x5F5C,
	  .column_bytes = 2,
	  .patches = pawn_mac_patches, .patch_count = LDR_COUNT(pawn_mac_patches),
	  .pictures = pawn_mac_pictures, .picture_count = 1,
	  .packed = M68K_PACK_MAC },
	{ LDR_GUILD, .machine = LDR_MAC,
	  .program = "guild.ovr", .program_size = 174208,
	  .entry = 0x7778, .base = 0x1C, .status_flag = 0x1C + 0x29E6,
	  .column = 0x1C + 0x300, .line_buffer = 0x1C + 0x5F2A,
	  .column_bytes = 2, .inverted = 0x342,
	  .patches = guild_mac_patches, .patch_count = LDR_COUNT(guild_mac_patches),
	  .pictures = guild_mac_pictures, .picture_count = 1,
	  .packed = M68K_PACK_NONE },
	{ LDR_GUILD, .machine = LDR_AMIGA,
	  .program = GUILD_DIR "guild3", .program_size = 168064,
	  .entry = 0x8228, .base = 0x1C, .status_flag = 0x1C + 0x2F00,
	  .column = 0x1C + 0x38E, .line_buffer = 0x1C + 0x6446,
	  .column_bytes = 2,
	  .patches = guild_patches, .patch_count = LDR_COUNT(guild_patches),
	  .pictures = guild_pictures, .picture_count = LDR_COUNT(guild_pictures),
	  .packed = M68K_PACK_NONE, .amiga_title = &guild_title },
	{ LDR_GUILD, .machine = LDR_AMIGA,
	  .program = GUILD_DIR "guild3", .program_size = 168064,
	  .entry = 0x821C, .base = 0x1C, .status_flag = 0x1C + 0x2EFE,
	  .column = 0x1C + 0x38E, .line_buffer = 0x1C + 0x6442,
	  .column_bytes = 2,
	  .patches = guild_old_patches, .patch_count = LDR_COUNT(guild_old_patches),
	  .pictures = guild_pictures, .picture_count = LDR_COUNT(guild_pictures),
	  .packed = M68K_PACK_NONE, .amiga_title = &guild_title },
};

const size_t m68k_game_count = LDR_COUNT(m68k_games);
