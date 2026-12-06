/* load_c64.c: the C64's .t64 tapes and .d64 disks.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "load.h"
#include "wedge.h"

/* The C64 programs on .T64 tapes and .D64 disks are unpacked and searched
 * in c64find.c; c64diskimage reads the disks. */
#include "../c64diskimage/c64diskimage.h"
#include "c64find.h"
#include "loaders.h"

/* --- C64 .T64 (crunched Quill tape image) loading ---------------------- *
 * A .T64 holds crunched, self-extracting C64 programs. c64find.c unpacks
 * one with the shared unp64 library and finds the Quill database; here the
 * image is shifted so its header sits at 0x804 (where the running C64 Quill
 * engine keeps it, and where our C64 reader expects it).
 * The decompressed image's pointer tables already contain final runtime
 * addresses, so the game's own startup copy-up is reproduced by the shift. */

/* Unpack a C64 program (`len` bytes, its 2-byte load address in front)
 * and, if a Quill database turns up in it, lay it down as C64 memory with
 * the database at C64_DB. Returns 0, changing nothing, if none does. */
static int c64_load_prg(const uchar *prg, long len)
{
    long addr, shift, moved;
    uchar *img = c64_find_quill(prg, len, &shift, &moved);

    if (!img)
	return 0;

    /* Lay the image down as C64 memory, shifted so the database is at
     * C64_DB. */
    arch     = ARCH_C64;
    mem_base = 0;
    mem_size = 0xFFFF;   /* mem_size is 16-bit; covers all RAM we touch (<0xD000) */
    dbver = DB_C64;
    memset(zxmemory, 0, sizeof(zxmemory));
    for (addr = 0x800; addr < 0x10000; addr++)
    {
	long si = addr - shift;
	if (si >= 0 && si < 0x10000)
	    zxmemory[addr] = img[si];
    }
    if (moved >= 0)
	memcpy(zxmemory + 0x800, img + moved, 0x100);
    free(img);
    return 1;
}

/* Count the program `prg` (which may be NULL) as a part if it holds a
 * database. Returns 1 if it is the one to play, as parts_add() does. */
static int c64_add_part(struct parts *p, const uchar *prg, long len)
{
    return prg && c64_load_prg(prg, len) && parts_add(p, C64_DB);
}

/* Each program on the tape is unpacked and searched. */
void load_t64(void)
{
    long filelen;
    uchar *raw = read_whole_file(".t64", &filelen);
    struct parts parts;
    int count, i, programs = 0;

    if (filelen < 96 || memcmp(raw, "C64", 3) != 0)
	die("'%s' is not a C64 .t64 tape image.", inname);

    parts_begin(&parts);
    count = c64_t64_entries(raw, filelen);
    for (i = 0; i < count; i++)
    {
	long prglen;
	uchar *prg = c64_t64_program(raw, filelen, i, &prglen);

	programs += prg != NULL;
	c64_add_part(&parts, prg, prg ? prglen : 0);
	free(prg);
    }
    free(raw);
    parts_end(&parts, "tape");
    if (!programs)
	die("Bad file record in '%s'.", inname);
    if (!parts.found)
	die("No C64 Quill database found in '%s'.", inname);
    say(".t64 C64 Quill game loaded.\n");
    tell_part();
}

/* --- C64 .D64 (1541 disk image) loading -------------------------------- *
 * c64diskimage reads the disk. Each PRG file, in the order of the
 * directory, is unpacked and searched as a program on a .T64 is. Some
 * disks keep the database as the Quill saved it, loaded at 0x800 by a
 * loader of their own (Aussie Adventure, Staff of Power). */

/* A file name from the directory, made printable. PETSCII: shifted capitals
 * as capitals; codes some loaders put in front of a name to tell files
 * apart are left out. */
static void petscii_name(char *name)
{
    char *p = name, *q = name;

    for (; *p; p++)
    {
	uchar c = (uchar)*p;
	if (c >= 0xC1 && c <= 0xDA)
	    c -= 0x80;
	if (c >= 0x20 && c < 0x7F)
	    *q++ = (char)c;
    }
    *q = 0;
}

void load_d64(void)
{
    long filelen;
    uchar *raw = read_whole_file(".d64", &filelen);
    DiskImage *di = di_create_from_data(raw, (size_t)filelen);
    struct parts parts;
    char **names;
    int count, i, k, taken = 0;

    if (!di)
	die("'%s' is not a C64 disk image.", inname);
    parts_begin(&parts);
    names = di_get_all_file_names(di, &count);
    for (i = 0; i < count; i++)
    {
	size_t len;
	int type;
	uchar *prg = di_read_file_number(di, i, &len, &type);

	if (c64_add_part(&parts, type == 2 ? prg : NULL, (long)len))
	    taken = i;
	free(prg);
    }
    parts_end(&parts, "disk");
    for (i = 0; parts.found && i < count; i++)
    {
	/* Time Thief's text wedge: its files for the part (wedge.c) */
	size_t len;
	int type;
	uchar *prg;
	char name[32];

	snprintf(name, sizeof name, "%s", names[i]);
	petscii_name(name);
	if (strncmp(name, "TEXT.", 5) && strncmp(name, "DATA.", 5)
	    && strncmp(name, "POINTERS.", 9) && strncmp(name, "ADVWEDGE.", 9))
	    continue;
	prg = di_read_file_number(di, i, &len, &type);
	if (type == 2)
	    wedge_file(name, tape_part, prg, (long)len);
	free(prg);
    }
    if (parts.found)
    {
	petscii_name(names[taken]);
	if (!load_quiet)
	    glk_printf(".d64 C64 Quill game loaded from \"%s\".\n",
		       names[taken]);
    }
    for (k = 0; k < count; k++)
	free(names[k]);
    free(names);
    di_free(di);
    free(raw);
    if (!parts.found)
	die("No C64 Quill database found in '%s'.", inname);
    tell_part();
}
