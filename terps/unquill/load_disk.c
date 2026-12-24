/* load_disk.c: Spectrum and CPC disks: the CPC's and the +3's .dsk, the
 * +D's .mgt and TR-DOS's .trd.
 *
 * The files on them are read and searched with zxfind.c and cpcfind.c;
 * here the game found is handed to the interpreter.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "codescan.h"
#include "cpcfind.h"
#include "decompressz80.h"	/* ZX_SCREEN_SIZE */
#include "load.h"
#include "loaders.h"

/* What a .dsk is searched with: the parts, and the CHARS POKEs of the +3
 * BASIC loaders on it (low and high byte, -1 where one makes none). */
struct dsk_search
{
    struct parts parts;		/* first: cpc_found() is given this */
    int chars[ZX_TAPE_PARTS_MAX][2];
    int nchars;
};

/* A disk's file that is no AMSDOS binary file: a +3DOS CODE file is tried
 * as a Spectrum game, whose database must fit the file at its address, and
 * a file with no header as a headerless tape block: the Zenobi disks of
 * April 7th and others hold the game as such a file, beside banks for a
 * 128K runner, whose database points outside its file. A +3DOS BASIC file
 * has its POKEs of CHARS noted. */
static int dsk_other(void *ctx, uchar *img, const uchar *data, size_t n,
		     size_t size)
{
    struct dsk_search *s = ctx;

    if (data && n >= 128 && !memcmp(data, "PLUS3DOS\x1a", 9) && data[15] == 0
	&& s->nchars < ZX_TAPE_PARTS_MAX)
    {
	size_t len = data[16] | data[17] << 8;
	int *chars = s->chars[s->nchars];

	if (len > n - 128)
	    len = n - 128;
	chars[0] = chars[1] = -1;
	zx_basic_chars(data + 128, len, data[20] | data[21] << 8, chars);
	if (chars[0] >= 0 || chars[1] >= 0)
	    s->nchars++;
	return 0;
    }
    if (!zx_plus3_file(img, data, n, size))
	return 0;
    parts_add(&s->parts, ARCH_SPECTRUM, img, zx_find_signature(img) + 13u);
    return 1;
}

/* A CPC or +3 disk: see cpcfind.c. A disk gives no system variables, so a
 * +3 game's CHARS is set as a BASIC loader on the disk POKEs it, the one
 * that points it at a font in this part's memory: Bored of the Rings has a
 * loader and a font for each of its three parts. */
void load_dsk(struct loading *ld)
{
    long filelen;
    uchar *raw = read_whole_file(ld, ".dsk", &filelen);
    struct dsk_search s;
    uchar *img = ld->game->img;
    int n, k;

    parts_begin(&s.parts, ld);
    s.nchars = 0;
    n = cpc_dsk_find(raw, (size_t)filelen, cpc_found, dsk_other, &s);
    free(raw);
    if (n < 0)
	die("'%s' is not a CPC or +3 .dsk disk image.", ld->name);
    parts_end(&s.parts, "disk");
    if (!s.parts.found)
	die("No Quill database found in '%s'.", ld->name);
    for (k = 0; k < s.nchars && ld->game->arch == ARCH_SPECTRUM; k++)
    {
	unsigned chars = (unsigned)(s.chars[k][1] < 0 ? 0x3C : s.chars[k][1]) << 8
	    | (unsigned)(s.chars[k][0] < 0 ? 0 : s.chars[k][0]);

	if (zx_font_fits(img, chars))
	{
	    zx_set_chars(img, chars);
	    break;
	}
    }
    loaded_say(ld->game, ".dsk disk image loaded.\n");
}

/* A +D .mgt disk: its 48K snapshots that hold a database are the parts, and
 * its first SCREEN$ file the loading screen. */
void load_mgt(struct loading *ld)
{
    long filelen;
    uchar *raw = read_whole_file(ld, ".mgt", &filelen);
    uchar *snap;
    struct parts parts;
    int n;

    if (filelen != MGT_SIZE)
	die("'%s' is not an MGT disk image.", ld->name);
    snap = calloc(IMAGE_SIZE, 1);
    if (!snap)
	die("Out of memory loading '%s'.", ld->name);

    /* The parts are the snapshots that hold a database, in directory order;
     * a snapshot of pictures alone (Bulbo) is none. */
    parts_begin(&parts, ld);
    for (n = 0; n < MGT_ENTRIES; n++)
    {
	int type = zx_mgt_entry(raw, n)[0] & 0x3F;
	ushort sig;

	if (type == MGT_SNAP48 && zx_mgt_file(raw, n, snap + 0x4000, MGT_RAM)
	    && (sig = zx_find_signature(snap)) != 0)
	    parts_add(&parts, ARCH_SPECTRUM, snap, sig + 13u);
	else if (type == MGT_SCREEN && !ld->game->screen)
	{
	    uchar file[9 + ZX_SCREEN_SIZE];

	    if (zx_mgt_file(raw, n, file, sizeof file))
		loaded_screen_keep(ld->game, file + 9);
	}
    }
    free(snap);
    free(raw);
    parts_end(&parts, "disk");
    if (!parts.found)
	die("No Quill database found in '%s'.", ld->name);
    loaded_say(ld->game, ".mgt disk image loaded.\n");
}

/* --- TR-DOS (Beta Disk) disk images -------------------------------------- *
 * A .trd holds its tracks one after another, 16 sectors of 256 bytes each.
 * The catalogue is the first eight sectors: 16-byte entries of name (8),
 * type ('B' BASIC, 'C' code...), start address, length, sector count, and
 * the first sector and track. Each CODE file is put at its address, as the
 * BASIC loader would. If that finds no database, a BASIC boot that reads
 * the rest of the disk itself and unpacks it is followed, statically
 * (trd_boot_image() in zxfind.c: CDINEUSU.TRD). */

/* No system variables are loaded from a disk, so CHARS is set as the
 * runner's own start-up sets it, LD HL,nn; LD (CHARS),HL (Diamond, at its
 * entry 0x61A2, for its Cyrillic font), or else to the ROM's font. */
static void trd_set_chars(uchar *img)
{
    static const short set[] = { 0x21, ANY, ANY, 0x22, 0x36, 0x5C };
    long a = code_find(img, 0x10000, 0x5C00, set, PAT_LEN(set));
    unsigned chars = a < 0 ? 0x3C00 : le16(img + a + 1);

    zx_set_chars(img, chars);
}

void load_trd(struct loading *ld)
{
    long filelen;
    uchar *raw = read_whole_file(ld, ".trd", &filelen);
    uchar *img = ld->game->img;
    size_t end = (size_t)filelen;

    if (end < 9 * TRD_SECTOR || raw[8 * TRD_SECTOR + 0xE7] != 0x10)
	die("'%s' is not a TR-DOS disk image.", ld->name);
    if (!zx_trd_image(raw, end, img))
	die("No Quill database found in '%s'.", ld->name);
    free(raw);
    trd_set_chars(img);
    loaded_say(ld->game, ".trd disk image loaded.\n");
}
