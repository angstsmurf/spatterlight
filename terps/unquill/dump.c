/* dump.c -- print a game's tables, for working out a walkthrough.
 *
 * "unquill_cli -t GAME" loads the game as for play, prints what is here
 * and stops: the header, the vocabulary, the response and process tables
 * with their words named, the locations with their exits, the objects with
 * where they start and the word that names them, the messages and the
 * system messages. The texts go through the interpreter's own decoders, so
 * they read as the game prints them, on every machine and database layout.
 *
 * An entry is printed as "number  VERB NOUN  conditions | actions"; a word
 * a table holds as 255 matches any word ("_"). The process table's entries
 * run whatever was typed, so their words are left out. Flag numbers past
 * 36 are object positions (see flags[] in unquill.h).
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 */

#include "unquill.h"
#include "display.h"
#include "savefile.h"

int dump_wanted = 0;

static const char *const cond_names[16] = {
    "AT", "NOTAT", "ATGT", "ATLT", "PRESENT", "ABSENT", "WORN", "NOTWORN",
    "CARRIED", "NOTCARR", "CHANCE", "ZERO", "NOTZERO", "EQ", "GT", "LT"
};

/* The first word of the vocabulary with number n, in buf, or the number. */
static const char *word_name(uchar n, char *buf)
{
    ushort entry;
    int i, len;

    if (n == 0xFF)
	return "_";
    for (entry = vocab; zmem(entry); entry += 5)
	if (zmem(entry + 4) == n)
	{
	    for (i = len = 0; i < 4; i++)
	    {
		buf[i] = (char)((0xFF - zmem(entry + i)) & 0x7F);
		if (buf[i] != ' ')
		    len = i + 1;
	    }
	    buf[len] = 0;
	    return buf;
	}
    snprintf(buf, 8, "%d", n);
    return buf;
}

/* A text, as the game prints it, on lines of its own. */
static void dump_text(void (*print)(uchar), uchar n)
{
    xpos = 0;
    print(n);
    op_flush();
    glk_put_string("\n");
}

static void print_location(uchar n) { oneitem(loctab, n); }
static void print_object(uchar n) { oneitem(objtab, n); }
static void print_msg(uchar n) { oneitem(msgtab, n); }

static void dump_table(const char *title, ushort table, int words)
{
    char vb[8], nb[8];
    ushort t, c, a;
    int i, k, ops;
    uchar code;

    glk_printf("\n%s (at %04x)\n", title, table);
    for (t = table, i = 0; zmem(t); t += 4, i++)
    {
	if (words)
	    glk_printf("%3d  %-4s %-4s ", i, word_name(zmem(t), vb),
		       word_name(zmem(t + 1), nb));
	else
	    glk_printf("%3d ", i);
	for (c = zword(t + 2); (code = zmem(c)) != 0xFF && code < 16;
	     c += code >= 13 ? 3 : 2)
	{
	    if (code >= 13)
		glk_printf(" %s %d %d;", cond_names[code], zmem(c + 1), zmem(c + 2));
	    else
		glk_printf(" %s %d;", cond_names[code], zmem(c + 1));
	}
	glk_printf(" |");
	for (a = cond_end(zword(t + 2)); (code = zmem(a)) != 0xFF; a += ops + 1)
	{
	    if ((ops = act_operands(code)) < 0)
	    {
		glk_printf(" ?%d", code);	/* not an action: stop here */
		break;
	    }
	    glk_printf(" %s", act_name(code));
	    for (k = 1; k <= ops; k++)
		glk_printf(" %d", zmem(a + k));
	    glk_printf(";");
	}
	glk_printf("\n");
    }
}

void dump_tables(void)
{
    static const char *const machines[] = { "Spectrum", "CPC", "C64" };
    char vb[8];
    ushort entry, conn;
    uchar n, where;
    int i, count;

    glk_printf("%s, %s database: %d objects, %d locations, %d messages, "
	       "%d system messages; carries %d\n",
	       machines[(int)arch], dbver ? "later" : "early", nobj, nloc,
	       nmsg, dbver ? nsys : 0, maxcar);
    glk_printf("vocabulary %04x, response %04x, process %04x, objects %04x, "
	       "locations %04x, messages %04x, system %04x, connections %04x, "
	       "positions %04x, object words %04x\n",
	       vocab, resptab, proctab, objtab, loctab, msgtab, sysbase,
	       conntab, postab, objmap);
    if (arch == ARCH_C64)
    {
	int found;
	ushort addr = c64_save_addr(&found);

	if (found)
	    glk_printf("the runtime saves its flags from %04x\n", addr);
	else
	    glk_printf("no runtime SAVE found in memory\n");
    }

    glk_printf("\nVocabulary\n");
    for (entry = vocab, count = 0; zmem(entry); entry += 5)
    {
	for (i = 0; i < 4; i++)
	    vb[i] = (char)((0xFF - zmem(entry + i)) & 0x7F);
	vb[4] = 0;
	glk_printf("%3d %s%s", zmem(entry + 4), vb, ++count % 8 ? "  " : "\n");
    }
    glk_printf("\n");

    dump_table("Response table", resptab, 1);
    dump_table("Process table", proctab, 0);

    glk_printf("\nLocations\n");
    for (n = 0; n < nloc; n++)
    {
	glk_printf("-- location %d; exits:", n);
	for (conn = zword(2 * n + conntab); zmem(conn) != 0xFF; conn += 2)
	    glk_printf(" %s %d", word_name(zmem(conn), vb), zmem(conn + 1));
	glk_printf("\n");
	dump_text(print_location, n);
    }

    glk_printf("\nObjects\n");
    for (n = 0; n < nobj; n++)
    {
	where = zmem(postab + n);
	glk_printf("-- object %d, word %s, starts ", n,
		   dbver ? word_name(zmem(objmap + n), vb) : "-");
	if (where == LOC_CARRIED) glk_printf("carried\n");
	else if (where == LOC_WORN) glk_printf("worn\n");
	else if (where == LOC_DESTROYED) glk_printf("nowhere\n");
	else glk_printf("at %d\n", where);
	dump_text(print_object, n);
    }

    glk_printf("\nMessages\n");
    for (i = 0; i < nmsg; i++)
    {
	glk_printf("-- message %d\n", i);
	dump_text(print_msg, (uchar)i);
    }

    glk_printf("\nSystem messages\n");
    for (i = 0; i < (dbver ? nsys : 29); i++)
    {
	glk_printf("-- system message %d\n", i);
	dump_text(sysmess_text, (uchar)i);
    }
}
