/*
 * loader_internal.h -- shared by the loaders behind loaders.h.
 */

#ifndef MAGNETIC_LOADER_INTERNAL_H
#define MAGNETIC_LOADER_INTERNAL_H

#include "loaders.h"
#include "ms_bytes.h"

/* Who frees what, in all the loaders:
   - a function that is given a struct ldr_buf to fill, or a pointer to
     store in, fills it for its caller, who frees it, also after a failure
     unless the comment says it is left empty;
   - a function that returns a type8 * or a char * returns a malloc'ed
     block that the caller frees;
   - only the unpackers of unpack_68k.c, and join_parts() and open_image()
     of loader_68k.c, take a block or a buffer over from the caller, and
     free it if they return 0. */

/* Growable byte buffer. Once an allocation fails, failed is set and
   further additions do nothing. */
struct ldr_buf
{
	type8 *p;
	type32 len, cap;
	int failed;
};

/* An empty buffer, as ldr_buf_free leaves one:
   struct ldr_buf b = LDR_BUF_INIT; */
#define LDR_BUF_INIT {0, 0, 0, 0}

void ldr_buf_reserve(struct ldr_buf *b, type32 n);
void ldr_buf_add(struct ldr_buf *b, const void *data, type32 n);
void ldr_buf_add_zeros(struct ldr_buf *b, type32 n);
void ldr_buf_add_le16(struct ldr_buf *b, type32 v);
void ldr_buf_add_be16(struct ldr_buf *b, type32 v);
void ldr_buf_add_be32(struct ldr_buf *b, type32 v);
void ldr_buf_free(struct ldr_buf *b);

/* Appends the contents of a file. Returns 0 if it can't be read. */
int ldr_append_file(struct ldr_buf *b, const char *path);

/* Disk images of the 68000 machines, read with amiga_disk.c, st_disk.c
   and mac_disk.c: an Amiga .adf, an Atari ST .st (or an .msa, once
   unpacked), a Macintosh HFS or MFS disk. */
enum { LDR_AMIGA, LDR_ATARI_ST, LDR_MAC };

/* If the buffer holds an ST .msa, replaces it with the sectors it packs. */
void ldr_disk_unpack_msa(struct ldr_buf *image);

/* Returns 1 if the image is a disk of that machine that can be read. */
int ldr_disk_valid(int machine, const struct ldr_buf *image);

/* Reads a file from the disk, as amiga_disk_read() and the others do. */
type8 *ldr_disk_read(int machine, const struct ldr_buf *image, const char *name,
	type32 *length);

/* Calls visit() for every entry of a folder of an Amiga or ST disk, as
   amiga_disk_list() and st_disk_list() do. Returns 0 for a Mac disk. */
typedef int (*ldr_disk_visitor)(void *context, const char *name,
	int is_folder, type32 size);
int ldr_disk_list(int machine, const struct ldr_buf *image, const char *path,
	ldr_disk_visitor visit, void *context);

/* Hands a built game over: mag, and gfx if have_gfx, else frees gfx
   (which may then be 0). */
void ldr_set_game(struct ms_loaded_game *game, struct ldr_buf *mag, struct ldr_buf *gfx,
	int have_gfx, const char *title, const char *ifid);

void ldr_set_error(char *err, size_t err_size, const char *fmt, ...);

/* What an identify function reports for the game it found: its IFID and
   title, and path as the file to open it with (or, if path is 0, what the
   loader has already put in game_path). Returns 0 if they didn't fit. */
int ldr_report_identity(char *ifid, size_t ifid_size, char *game_path,
	size_t game_path_size, const char **title, const char *game_ifid,
	const char *game_title, const char *path);
/* Whether two names are the same but for case */
int ldr_same_name(const char *a, const char *b);
const char *ldr_base_name(const char *path);

/* The folder path is in: path itself if it is a folder. Returns a
   malloc'ed string and sets *is_dir, or returns 0 if path doesn't exist. */
char *ldr_folder_of(const char *path, int *is_dir);

/* Whether path ends with a dot and ext (lower case), ignoring case. */
int ldr_has_extension(const char *path, const char *ext);

/* The first file in dir, in the order the system lists them, whose name
   match() accepts, as a malloc'ed path; 0 if there is none. */
char *ldr_find_file(const char *dir,
	int (*match)(const char *name, const void *context), const void *context);

/* Lists the files with an extension in a folder as malloc'ed paths,
   sorted by name. Returns how many. */
size_t ldr_list_files(const char *dir, const char *ext, char ***list);
void ldr_free_list(char **list, size_t count);

/* Reads a whole file of min to max bytes into b. Returns 0, and b empty,
   if it can't be read or is of another size. */
int ldr_read_file(const char *path, long min, long max, struct ldr_buf *b);

/* No disk image of an Amiga, an Atari ST or a Macintosh, nor a file of a
   game for one, is larger than this. */
#define LDR_MAX_DISK_SIZE 0x200000

/* Finds the disks of the game path belongs to, path being a disk image or
   a folder with one. The images are the files with one of the extensions
   (a list that ends with 0) in path's folder.

   first() is offered path, or for a folder each image in turn until it
   takes one, and returns 1 if it does. Then, while more() returns 1,
   other() is offered the other images of the folder, those whose name
   differs from the taken one's in one character (PAWN0.D64, PAWN1.D64)
   before the rest, in order of name within each. other() takes those it wants.
   Returns 1 if first() took a disk. */
struct ldr_disk_search
{
	const char *const *extensions;
	int (*first)(void *ctx, const char *path, int given);
	int (*more)(void *ctx);
	void (*other)(void *ctx, const char *path);
};

int ldr_find_disks(const char *path, const struct ldr_disk_search *search, void *ctx);

/* Of two paths, the one whose file name sorts first, ignoring case; either
   may be 0. */
const char *ldr_first_name(const char *a, const char *b);

/* Reads bits from the top of each byte down. */
struct ldr_bit_reader
{
	const type8 *p, *end;
	type8 mask, byte;
};

/* Returns the next bit, or -1 at the end. */
static inline int ldr_next_bit(struct ldr_bit_reader *r)
{
	if (!(r->mask >>= 1))
	{
		if (r->p >= r->end)
			return -1;
		r->byte = *r->p++;
		r->mask = 0x80;
	}
	return (r->byte & r->mask) != 0;
}

static inline void ldr_bits_at(struct ldr_bit_reader *r, const type8 *p, const type8 *end)
{
	r->p = p;
	r->end = end;
	r->mask = 0;
	r->byte = 0;
}

/* A Huffman tree of node pairs: from node n, a 1 bit takes entry 2n and a
   0 bit entry 2n + 1. An entry is a leaf if bit 7 is set (or clear, with
   LDR_TREE_BRANCH_HIGH); its low seven bits are the symbol or the next
   node. */
#define LDR_TREE_BRANCH_HIGH 1

struct ldr_tree
{
	const type8 *nodes;
	type32 size;
	int flags;
};

/* Returns the next symbol, or -1 at the end or on an entry past the
   tree. */
int ldr_tree_symbol(struct ldr_bit_reader *r, const struct ldr_tree *t);

/* Reads four symbols into three bytes: the first three, masked, with the
   fourth's bits giving their top two bits, two by two from the low end.
   Returns 0 if a symbol is missing. */
int ldr_tree_triple(struct ldr_bit_reader *r, const struct ldr_tree *t, type8 mask, type8 out[3]);

/* Zero runs, packed as a zero followed by the number of zeros it stands
   for. The count is at least 1 in every known release; a count of 0
   gives no zeros, and a zero at the end of the stream is dropped. */
struct ldr_zero_runs
{
	int after_zero;
};

void ldr_zero_runs_add(struct ldr_zero_runs *z, struct ldr_buf *out, type8 byte);

/* Unpacks a packed game file: a table size, the table, a big-endian
   count of byte triplets, then a bit stream of six-bit symbols. A symbol
   is found by following the tree in the table from node 0, taking the
   second branch on a 0 bit, to a leaf (bit 7 set). Four symbols make
   three bytes, the fourth holding their top two bits. Code that starts
   with a LEA instruction is not packed and is copied. */
int ldr_unpack(const type8 *in, type32 in_len, struct ldr_buf *out);

/* A decoded picture, to be written as a MaPi record. */
struct ldr_picture
{
	type32 width, height; /* in pixels */
	type16 palette[16];   /* 0x0RGB, three bits each */
	type8 *pixels;        /* one byte each, 0-15 */
};

/* A palette entry from red, green and blue of 0 to max, each rounded to
   the nearest of the emulator's eight levels. */
type16 ldr_palette_entry(type32 red, type32 green, type32 blue, type32 max);

/* A MaPi file: "MaPi", its size, the offsets of LDR_MAPI_SLOTS pictures
   and a zero, then the pictures. ldr_mapi_begin starts one in out;
   ldr_mapi_slot is called before the picture of each slot is added (and
   for every slot, as the emulator reads the offsets of all of them);
   ldr_mapi_end sets the size and returns 0 if pictures is 0 or out has
   failed. */
#define LDR_MAPI_SLOTS 32
void ldr_mapi_begin(struct ldr_buf *out);
void ldr_mapi_slot(struct ldr_buf *out, type32 slot);
int ldr_mapi_end(struct ldr_buf *out, type32 pictures);

/* Appends a single black pixel to a MaPi file being built, for a picture
   number that has no picture. */
void ldr_add_mapi_blank(struct ldr_buf *out);

/* Builds a whole MaPi file in out from decoded pictures: decode() is
   asked for the picture of each slot and returns 1 with pic filled in
   (its pixels malloc'ed, freed here) or 0 for a blank. Returns as
   ldr_mapi_end. */
typedef int (*ldr_slot_decoder)(void *context, type32 slot, struct ldr_picture *pic);
int ldr_build_mapi(struct ldr_buf *out, ldr_slot_decoder decode, void *context);

/* Ends the picture just added with a palette for each of its lines:
   palettes is height times 16 big-endian words, 0x0RGB as in a picture's
   header. emu_media.c finds them by the four bytes "LPal" they are followed
   by at the very end of the picture (see ms_line_palettes()). */
void ldr_add_mapi_line_palettes(struct ldr_buf *out, const type8 *palettes,
	type32 height);

/* The header of the .mag file is written with ms_put_mag_header() (see
   ms_bytes.h). */

/* The Pawn's code is one piece on the 8-bit machines; this much of it is
   data that changes during play. */
#define LDR_PAWN_UNDO_SIZE 0x3C00

/* The number of elements of the array a. */
#define LDR_COUNT(a) (sizeof(a) / sizeof((a)[0]))

/* A GEMDOS program, as the Atari ST runs and Magnetic Windows' native
   code is: a header of LDR_PROGRAM_HEADER bytes, starting with
   LDR_PROGRAM_MAGIC and then the sizes of its text, data and bss, and
   after the header the text and data. No game needs more bss than
   LDR_PROGRAM_MAX_BSS, which a damaged header might ask for. */
enum { LDR_PROGRAM_HEADER = 0x1C, LDR_PROGRAM_MAGIC = 0x601A };
#define LDR_PROGRAM_MAX_BSS 0x100000

/* The two bytes of a NOP, for a patch that takes an instruction out. */
#define LDR_NOP 0x4E, 0x71

/* Whether the two bytes at p are LEA (PC), the first instruction of every
   game's code. */
static inline int ldr_starts_with_lea(const type8 *p)
{
	return p[0] == 0x49 && p[1] == 0xFA;
}

/* Whether the code of the .mag being built in mag, after its header,
   starts as every game's does: with LEA (PC). */
int ldr_mag_code_starts_ok(const struct ldr_buf *mag);

/* What the code of a game looks like at the places that matter, where
   they aren't known as addresses: patterns for ldr_find_pattern(), either
   of which may be 0. */
struct ldr_code_patterns
{
	/* Undo snapshots are taken LDR_UNDO_PATTERN_TO_PC bytes past where
	   this is found. (The size of the .mag header is 42 too, but this is
	   a distance in the code.) */
	const char *undo_pc;
	/* The question about a word of the documentation, and the offset
	   from there of the two bytes to take out */
	const char *protection;
	type8 protection_at;
};

enum { LDR_UNDO_PATTERN_TO_PC = 42 };

/* Finishes a .mag: sets h->undo_pc from where the undo pattern is found in
   the code, writes the header and takes out the copy protection: if its
   pattern is found once, the two bytes there become a NOP. h->code must be
   set. */
void ldr_finish_mag(struct ldr_buf *mag, struct ms_mag_header *h,
	const struct ldr_code_patterns *patterns);

/* The title and IFID of each game, for the loaders' tables. */
#define LDR_PAWN "The Pawn", "MAGNETIC-1"
#define LDR_GUILD "The Guild of Thieves", "MAGNETIC-2"
#define LDR_JINXTER "Jinxter", "MAGNETIC-3"
#define LDR_CORRUPTION "Corruption", "MAGNETIC-4"
#define LDR_FISH "Fish!", "MAGNETIC-5"
#define LDR_MYTH "Myth", "MAGNETIC-6"
#define LDR_WONDERLAND "Wonderland", "MAGNETIC-7"

/* Patterns for ldr_finish_mag() that the 8-bit and Archimedes releases
   share: where undo snapshots are taken, and the question about a word of
   the documentation with the offset of the two bytes to take out. The
   LDR_PROTECTION ones are a pattern and an offset. */
#define LDR_UNDO_PAWN "ffb2397cffff"
#define LDR_UNDO_GUILD "a4003e??f3??303c0003"
#define LDR_UNDO_JINXTER "2f??700010186710b06c"
#define LDR_UNDO_CORRUPTION "62400c4100146308"
#define LDR_PROTECTION_PAWN "0c40????6cf2a406aadf7fff", 6
#define LDR_PROTECTION "a8e7fffe41ec????a406aadf7fff", 8

/* A place in a program that is changed: count bytes at offset at, which
   must be old[] unless unchecked is set, become new[]. A count of 0 is no
   patch. */
struct ldr_patch
{
	type32 at;
	type8 count;
	type8 old[4], new[4];
	type8 unchecked;
};

/* Applies patch to the len bytes at p if it fits in them and the bytes it
   replaces are what it expects. Returns whether it did. */
int ldr_apply_patch(type8 *p, type32 len, const struct ldr_patch *patch);

void ldr_error_memory(char *err, size_t err_size);

/* The errors of a game on disk images: "Out of memory" if mag has
   failed, else that the image of the game titled title is damaged; and
   that the other disk of a game on two is missing. */
void ldr_error_damaged(char *err, size_t err_size, const struct ldr_buf *mag,
	const char *title);
void ldr_error_other_disk(char *err, size_t err_size, const char *title);

/* The emulator only takes 64K in the first string section: whatever is
   past that is counted as the start of the second. */
void ldr_split_strings(type32 string1_size, type32 string2_size, type32 *string1,
	type32 *string2);

/* Finds the one place where the code matches a pattern of hex digits
   (lower case), ?? for any byte. Returns its offset, or 0 if there is
   none or more than one. */
type32 ldr_find_pattern(const type8 *code, type32 len, const char *pattern);

/* Undoes the scrambling of a block of size bytes, which depends on the
   block's number: the bytes are in reverse order, those before the pivot
   (number % 8) are XORed with it and those after it with the plain byte
   pivot + 1 places before them. The Apple II, Atari 8-bit and C64
   releases use it with 256-byte sectors. */
void ldr_descramble(const type8 *in, type8 *out, type32 size, type32 number);

/*
 * One loader per kind of original media.
 *
 * name_matches: whether a file name could belong to this kind.
 * load, identify: as ms_load_original() and ms_identify_original(), but
 * they return -1, leaving err alone, when path (a file or a folder) holds
 * nothing of this kind, so that the next loader gets a try.
 * image: as ms_identify_image(), for this kind; 0 for a kind no game
 * of which is on a single image.
 */
struct ms_loader
{
	int (*name_matches)(const char *path);
	int (*load)(const char *path, struct ms_loaded_game *game,
		char *err, size_t err_size);
	int (*identify)(const char *path, char *ifid, size_t ifid_size,
		char *game_path, size_t game_path_size, const char **title);
	int (*image)(const type8 *data, size_t size, const char **ifid,
		const char **title);
};

extern const struct ms_loader ms_loader_mw;
extern const struct ms_loader ms_loader_mw_amiga;
extern const struct ms_loader ms_loader_msdos;
extern const struct ms_loader ms_loader_c64;
extern const struct ms_loader ms_loader_cpc;
extern const struct ms_loader ms_loader_atari8;
extern const struct ms_loader ms_loader_apple2;
extern const struct ms_loader ms_loader_archimedes;
extern const struct ms_loader ms_loader_68k;

#endif
