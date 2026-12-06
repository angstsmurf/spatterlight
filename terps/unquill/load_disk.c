/* load_disk.c: Spectrum and CPC disks: the CPC's and the +3's .dsk, the
 * +D's .mgt and TR-DOS's .trd.
 *
 * The files on them are read and searched with zxfind.c and cpcfind.c;
 * here the game found is handed to the interpreter.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include "unquill.h"

#include "decompressz80.h"	/* ZX_SCREEN_SIZE */
#include "codescan.h"
#include "cpcfind.h"
#include "load.h"
#include "loaders.h"

/* A disk's file that is no AMSDOS binary file: a +3DOS CODE file is tried
 * as a Spectrum game, whose database must fit the file at its address, and
 * a file with no header as a headerless tape block: the Zenobi disks of
 * April 7th and others hold the game as such a file, beside banks for a
 * 128K runner, whose database points outside its file. */
static int dsk_other(void *ctx, uchar *img, const uchar *data, size_t n,
		     size_t size)
{
    if (!data)
    {
	/* Zenobi's 128K build, its database in the 48K from 0x4000. */
	ushort sig = zx_find_signature(img);

	if (sig < 0x4000
	    || !zx_db_fits(img + 0x4000, 0xC000, sig - 0x4000, 0x4000))
	    return 0;
	zx_take(img);
    }
    else if (!memcmp(data, "PLUS3DOS\x1a", 9))
    {
	unsigned at = data[18] | data[19] << 8;
	size_t flen = (size_t)(data[16] | data[17] << 8);
	ushort sig;

	if (data[15] != 3 || flen > n - 128)
	    return 0;
	img_put(img, at, data + 128, flen);
	sig = zx_find_signature(img);
	if (!sig || sig < at || !zx_db_fits(img + at, flen, sig - at, at))
	    return 0;
	zx_take(img);
    }
    else if (size <= n && zx_mf3_unpack(img, data, size))
	zx_take(img);
    else if (size <= n && (memset(img, 0, 0x10000),
	     zx_place_code(img, data, size)))
	/* A file with no header, which the game's own loader reads to
	 * where it belongs: April 7th's APRILC. It is placed as a
	 * headerless tape block is. */
	zx_take(img);
    else
	return 0;
    parts_add(ctx, zx_find_signature(img) + 13u);
    return 1;
}

/* A CPC or +3 disk: see cpcfind.c. */
void load_dsk(void)
{
    long filelen;
    uchar *raw = read_whole_file(".dsk", &filelen);
    struct parts parts;
    int n;

    parts_begin(&parts);
    n = cpc_dsk_find(raw, (size_t)filelen, cpc_found, dsk_other, &parts);
    free(raw);
    if (n < 0)
	die("'%s' is not a CPC or +3 .dsk disk image.", inname);
    parts_end(&parts, "disk");
    if (!parts.found)
	die("No Quill database found in '%s'.", inname);
    say(".dsk disk image loaded.\n");
    tell_part();
}

void load_mgt(void)
{
    long filelen;
    uchar *raw = read_whole_file(".mgt", &filelen);
    uchar *img, *snap;
    int n, found = 0, wanted;

    if (filelen != MGT_SIZE)
	die("'%s' is not an MGT disk image.", inname);
    img = calloc(0x10000, 1);
    snap = calloc(0x10000, 1);
    if (!img || !snap)
	die("Out of memory loading '%s'.", inname);

    /* The parts are the snapshots that hold a database, in directory order;
     * a snapshot of pictures alone (Bulbo) is none. */
    wanted = tape_part < 1 ? 1 : tape_part;
    for (n = 0; n < MGT_ENTRIES && found < TAPE_PARTS_MAX; n++)
    {
	int type = zx_mgt_entry(raw, n)[0] & 0x3F;

	if (type == MGT_SNAP48 && zx_mgt_file(raw, n, snap + 0x4000, MGT_RAM)
	    && zx_find_signature(snap))
	{
	    if (++found == 1 || found == wanted)
		memcpy(img, snap, 0x10000);
	}
	else if (type == MGT_SCREEN && !loaded_screen())
	{
	    uchar file[9 + ZX_SCREEN_SIZE];

	    if (zx_mgt_file(raw, n, file, sizeof file))
		loadscreen_keep(file + 9);
	}
    }
    free(snap);
    free(raw);
    if (!found)
	die("No Quill database found in '%s'.", inname);
    tape_parts = found;
    tape_part = wanted > found ? 1 : wanted;
    parts_medium = "disk";
    zx_take(img);
    free(img);
    say(".mgt disk image loaded.\n");
    tell_part();
}

/* --- TR-DOS (Beta Disk) disk images -------------------------------------- *
 * A .trd holds its tracks one after another, 16 sectors of 256 bytes each.
 * The catalogue is the first eight sectors: 16-byte entries of name (8),
 * type ('B' BASIC, 'C' code...), start address, length, sector count, and
 * the first sector and track. Each CODE file is put at its address, as the
 * BASIC loader would. If that finds no database, a BASIC boot that reads
 * the rest of the disk itself and unpacks it is followed, statically
 * (trd_boot_image() in zxfind.c: CDINEUSU.TRD). */

#define TRD_SECTOR	256
#define TRD_ENTRIES	128

/* No system variables are loaded from a disk, so CHARS is set as the
 * runner's own start-up sets it, LD HL,nn; LD (CHARS),HL (Diamond, at its
 * entry 0x61A2, for its Cyrillic font), or else to the ROM's font. */
static void trd_set_chars(uchar *img)
{
    static const short set[] = { 0x21, ANY, ANY, 0x22, 0x36, 0x5C };
    long a = code_find(img, 0x10000, 0x5C00, set, PAT_LEN(set));
    unsigned chars = a < 0 ? 0x3C00 : le16(img + a + 1);

    img[0x5C36] = chars & 0xFF;
    img[0x5C37] = chars >> 8;
}

void load_trd(void)
{
    long filelen;
    uchar *raw = read_whole_file(".trd", &filelen);
    uchar *img = calloc(0x10000, 1);
    size_t end = (size_t)filelen;
    ushort sig;
    int n;

    if (!img)
	die("Out of memory loading '%s'.", inname);
    if (end < 9 * TRD_SECTOR || raw[8 * TRD_SECTOR + 0xE7] != 0x10)
	die("'%s' is not a TR-DOS disk image.", inname);
    for (n = 0; n < TRD_ENTRIES; n++)
    {
	const uchar *e = raw + n * 16;
	size_t at, len;

	if (e[0] == 0)
	    break;	/* the end of the catalogue */
	if (e[0] == 1 || e[8] != 'C')
	    continue;	/* deleted, or not code */
	at = (size_t)(e[15] * 16 + e[14]) * TRD_SECTOR;
	len = (size_t)(e[11] | e[12] << 8);
	if (at >= end)
	    continue;
	if (len > end - at)
	    len = end - at;
	img_put(img, e[9] | e[10] << 8, raw + at, len);
    }
    sig = zx_find_signature(img);
    if (!sig && trd_boot_image(raw, end, img))
	sig = zx_find_signature(img);
    free(raw);
    if (!sig || !zx_db_fits(img + 0x5C00, 0xA400, sig - 0x5C00, 0x5C00))
	die("No Quill database found in '%s'.", inname);
    trd_set_chars(img);
    zx_take(img);
    free(img);
    say(".trd disk image loaded.\n");
}
