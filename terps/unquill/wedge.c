/* wedge.c -- the text wedge of Time Thief (C64).
 *
 * Time Thief (Don Macleod, Big Sky Software, 1988; GameBase64's
 * TIMETHIE.D64) is a C64 Quill game in two parts, Shadows & Light and
 * Ironhand, whose databases hold only room names ("Hilltop") and a
 * placeholder message 0. The prose is in files of its own, loaded beside
 * the runner by the boot program TIME_THIEF_P.n, with a machine code
 * "ADVWEDGE.n" at 0x6000 that the runner on the disk is patched to call:
 *
 *   TEXT.n      the texts, at 0x0801 and moved to 0xA001 by MOVER
 *   DATA.n      a dictionary, at 0x6A6E
 *   POINTERS.n  two banks of 256 text addresses at 0x8400-0x87FF: bank 1
 *               lo 0x8400 hi 0x8600, bank 2 lo 0x8500 hi 0x8700
 *
 * The runner's action table sends DESC to 0x64DF and MESSAGE to 0x64C8,
 * and a move through a connection ends in 0x64DF too (by way of 0x632B;
 * GOTO, at 0x6321, only snapshots the game for the RAM save the wedge also
 * has). At 0x64DF:
 *
 *   flag 0 set     print bank 2 text number flag 0, clear flags 0 and 23,
 *                  and go on with the entry;
 *   flag 23 set    the same with bank 1 text number flag 23;
 *   flag 21 set    describe the room: bank 1 text number of the location
 *                  in place of the database's, then flag 2 = 0 and the
 *                  objects as the runner lists them;
 *   else           the runner's own description.
 *
 * MESSAGE prints the flag 0 or flag 23 text in place of its message when
 * either is set (the message number is not looked at), and otherwise is the
 * runner's own. The game sets flag 21 at its start and never clears it.
 * Flag 0 is not the darkness flag here: it never reaches a description.
 *
 * The wedge's other parts are left out: its RAM save (flag 4 as a command
 * channel), colours on the function keys, and an interrupt that patches
 * the runner on the first turn.
 *
 * A text ends in '*' (0x2A). Its bytes (decoder at 0x659E):
 *   0x01-0x1A, 0x41-0x5A  a small or a capital letter, as C64 screen codes;
 *   0x81-0x9A, 0xC1-0xDA  the same letter, ending a word;
 *   ! " ' ( ) , - . : ; ?  punctuation; '/' a paragraph break; a '?'
 *                         at the start of a word where a capital is due
 *                         is not printed, and keeps the letter small;
 *   0xF1-0xF4, k          word k (from 1) of dictionary section 1-4;
 *   anything else         an entry of the dictionary's code table.
 * The dictionary is in sections, each starting with its byte F1-F4, of
 * words of a fixed length that "F0 len" sets (10 at first). The code table
 * begins at the first "F0 len" whose next byte is 0x1B: each entry is its
 * code and len - 1 bytes, len again set by F0 bytes.
 *
 * The printer (0x637E on) lays the words out in 40 columns. After . ! ?
 * the next letter is a capital (as at the start of a text and after an
 * opening quote); after a word or a , ) : ; comes a space, unless what
 * follows is punctuation that goes on with the word. */

#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "output.h"
#include "runner.h"
#include "screen.h"
#include "text.h"
#include "wedge.h"

#define WEDGE_DICT	0x6A6E
#define WEDGE_POINTERS	0x8400
#define WEDGE_TEXT_MOVE	0x9800	/* MOVER: 0x0801 to 0xA001 */
#define WEDGE_TEXT_MAX	2048	/* bytes a text may expand to */

static uchar *wmem;	/* the wedge's memory, apart from the database's */
static int wedge_files;	/* WEDGE_ALL once all three are in */

enum { W_TEXT = 1, W_DATA = 2, W_POINTERS = 4, WEDGE_ALL = 7, W_CODE = 8 };

static uchar wpeek(unsigned addr)
{
    return wmem[addr & 0xFFFF];
}

int wedge_wants(const char *name, int part)
{
    static const char *const kinds[] = {
	"TEXT", "DATA", "POINTERS", "ADVWEDGE"
    };
    size_t n;
    int k;

    for (k = 0; k < 4; k++)
    {
	n = strlen(kinds[k]);
	if (!strncmp(name, kinds[k], n) && name[n] == '.'
	    && atoi(name + n + 1) == part && name[n + 1] >= '0'
	    && name[n + 1] <= '9')
	    return k;
    }
    return -1;
}

/* Take one of the wedge's files, by its name on the disk ("TEXT.1"), if
 * it is one of the part's. */
void wedge_file(const char *name, int part, const uchar *prg, long len)
{
    unsigned load;
    int k = wedge_wants(name, part);

    if (!prg || len < 3 || k < 0)
	return;
    if (!wmem && !(wmem = calloc(0x10000, 1)))
	return;
    load = prg[0] | prg[1] << 8;
    if (k == 0)
	load += WEDGE_TEXT_MOVE;
    if (load + (unsigned long)len - 2 > 0x10000)
	return;
    memcpy(wmem + load, prg + 2, (size_t)len - 2);
    wedge_files |= 1 << k;
}

/* Forget the part's files, before another part or game is loaded. */
void wedge_reset(void)
{
    wedge_files = 0;
    if (wmem)
	memset(wmem, 0, 0x10000);
}

int wedge_loaded(void)
{
    return (wedge_files & WEDGE_ALL) == WEDGE_ALL;
}

/* --- expanding a text ---------------------------------------------------- */

static int is_literal(uchar c)
{
    return c < 0x1B || (c >= 0x41 && c <= 0x5A) || (c >= 0x81 && c <= 0x9A)
	|| (c >= 0xC1 && c <= 0xDA) || strchr("!\"'(),-.:;?/", c) != NULL;
}

/* Word k (from 1) of section `sec` (0-3); sets *len. */
static unsigned section_word(int sec, int k, int *len)
{
    unsigned a = WEDGE_DICT, end = WEDGE_DICT + 0x2000;
    int l = 10, i = 1;

    while (a < end && wpeek(a) != 0xF1 + sec)
    {
	if (wpeek(a) > 0xF0)
	    a++;
	else if (wpeek(a) == 0xF0)
	    l = wpeek(a + 1), a += 2;
	else
	    a += l;
    }
    for (a++; a < end; )
    {
	if (wpeek(a) == 0xF0)
	{
	    l = wpeek(a + 1);
	    a += 2;
	    continue;
	}
	if (wpeek(a) > 0xF0)
	    break;
	if (i++ == k)
	{
	    *len = l;
	    return a;
	}
	a += l;
    }
    *len = 0;
    return 0;
}

/* The code table's entry for `code`; sets *len to its letters. */
static unsigned code_word(uchar code, int *len)
{
    unsigned a = WEDGE_DICT, end = WEDGE_DICT + 0x2000;
    int l;

    while (a < end && !(wpeek(a) == 0xF0 && wpeek(a + 2) == 0x1B))
	a++;
    for (l = 10; a < end; )
    {
	if (wpeek(a) == 0xF0)
	{
	    l = wpeek(a + 1);
	    a += 2;
	    continue;
	}
	if (l < 1)
	    break;
	if (wpeek(a) == code)
	{
	    *len = l - 1;
	    return a + 1;
	}
	a += l;
    }
    *len = 0;
    return 0;
}

static size_t expand(unsigned a, uchar *out, size_t cap)
{
    size_t n = 0;
    unsigned from;
    int len, guard = 0;

    while (wpeek(a) != '*' && n < cap && guard++ < 4096)
    {
	uchar c = wpeek(a++);

	if (c >= 0xF1 && c <= 0xF4)
	    from = section_word(c - 0xF1, wpeek(a++), &len);
	else if (is_literal(c))
	{
	    out[n++] = c;
	    continue;
	}
	else
	    from = code_word(c, &len);
	while (len-- > 0 && n < cap)
	    out[n++] = wpeek(from++);
    }
    return n;
}

/* --- printing it --------------------------------------------------------- */

/* Whether the space after a word or a punctuation mark is left out
 * before c: punctuation that goes on with the word, or after a mark a
 * bracket or a closing quote. */
static int goes_on(int after, uchar c, int quote)
{
    if (after == 1)
	return c && strchr("!')-,.:;?", c) != NULL;
    return c == ')' || (c == '"' && quote);
}

static void print_text(unsigned a)
{
    uchar t[WEDGE_TEXT_MAX];
    size_t n = expand(a, t, sizeof t), i;
    int cap = 1, space = 0, quote = 0;	/* space: 1 after a word, 2 a mark */
    int held = 0;			/* the letters of the word so far */
    char wraps = runner.wraps;

    /* The wedge lays out whole words: the text goes out as it is, and
     * the window wraps it. */
    runner.wraps = 1;
    for (i = 0; i < n; i++)
    {
	uchar c = t[i], letter;
	int ends = 0;

	if (c == '/')
	{
	    opch32('\n');
	    space = held = 0;
	    cap = 1;
	    continue;
	}
	/* A '?' starting a word where a capital is due (0x6604) is not
	 * printed, and the word keeps its small letter. */
	if (c == '?' && cap && held < 2)
	{
	    cap = 0;
	    continue;
	}
	letter = c & 0x7F;
	if (letter && letter < 0x1B)
	    letter += 'a' - 1;
	else if (letter >= 0x41 && letter <= 0x5A)
	    ;
	else
	    letter = 0;
	if (space && !goes_on(space, c, quote))
	    opch32(' ');
	space = 0;

	if (letter)
	{
	    if (cap && letter >= 'a' && letter <= 'z')
		letter -= 'a' - 'A';
	    cap = 0;
	    opch32((char)letter);
	    ends = c >= 0x80;
	}
	else
	{
	    opch32((char)c);
	    switch (c)
	    {
	    case '.': case '!': case '?':
		cap = 1;
		ends = 1;
		break;
	    case ',': case ':': case ';': case ')':
		ends = 1;
		break;
	    case '"':
		quote = !quote;
		if (quote)
		    cap = 1;
		else
		    ends = 1;
		break;
	    }
	}
	held++;
	if (ends)
	{
	    space = c >= 0x80 ? 1 : 2;
	    held = 0;
	}
    }
    opch32('\n');
    runner.wraps = wraps;
}

static unsigned pointer(int bank, uchar n)
{
    unsigned lo = WEDGE_POINTERS + (bank == 2 ? 0x100 : 0);

    return wpeek(lo + n) | wpeek(lo + 0x200 + n) << 8;
}

/* DESC and MESSAGE with flag 0 or 23 set: print that text, clear both and
 * return 1. */
int wedge_note(void)
{
    if (!wedge_loaded() || !(flags[0] || flags[23]))
	return 0;
    print_text(flags[0] ? pointer(2, flags[0]) : pointer(1, flags[23]));
    flags[0] = flags[23] = 0;
    return 1;
}

/* A description with flag 21 set: the room's text, in place of the
 * database's. Returns 1 if printed. */
int wedge_room(void)
{
    if (!wedge_loaded() || !flags[21])
	return 0;
    print_text(pointer(1, CURLOC));
    flags[2] = 0;
    return 1;
}

/* --- the objects, as the wedge lists them --------------------------------- */

/* Whether object n's text has a ':' (0x63B5 marks it, and no comma follows
 * it in a list). The wedge looks ahead to the end of each word, and stops
 * at the text's end, 0 here. */
static int has_colon(uchar n)
{
    ushort a = zword(objtab + 2 * n);
    int i;

    for (i = 0; i < 256 && (uchar)~zmem(a) != 0x1F && (uchar)~zmem(a) != 0;
	 i++, a++)
	if ((uchar)~zmem(a) == ':')
	    return 1;
    return 0;
}

/* One object of a list: ", " between them (0x6420, 0x649A). The lists
 * are printed as the wedge's texts are, with runner.wraps set: oneitem()
 * starts each text at column 0, where a space (as " which you are
 * wearing" starts with) would be dropped. */
static void list_item(uchar n, int *count, int *colon)
{
    if ((*count)++ && !*colon)
	opch32(',');
    opch32(' ');
    oneitem(objtab, n);
    *colon = has_colon(n);
}

/* The objects below this one are sentences of their own, until the list
 * starts: ADVWEDGE's CPY # at 0x6408, 21 in part 1 and 27 in part 2. */
static int wedge_sentences(void)
{
    if ((wedge_files & W_CODE) && wpeek(0x6408) == 0xC0)
	return wpeek(0x6409);
    return 21;
}

/* The objects in the room, once the process table has run (0x63E6, from
 * 0x90D1): only if flag 2 is 0, which it then sets to 1. Objects below
 * wedge_sentences() are sentences of their own until the list starts; the
 * others follow "You can see" in a list, with commas and a full stop. */
void wedge_objects(void)
{
    int count = 0, colon = 0, sentences = wedge_sentences();
    uchar n;

    char wraps = runner.wraps;

    if (!wedge_loaded() || flags[2])
	return;
    flags[2] = 1;
    runner.wraps = 1;
    for (n = 0; n < nobj; n++)
    {
	if (objpos[n] != CURLOC)
	    continue;
	if (!count && n < sentences)
	{
	    oneitem(objtab, n);
	    opch32('\n');
	    continue;
	}
	if (!count)
	    sysmess(SYS_ALSO_SEE);
	list_item(n, &count, &colon);
    }
    if (count)
    {
	opch32('.');
	opch32('\n');
    }
    runner.wraps = wraps;
}

/* INVEN (0x649A, 0x6480): "You have" and the objects in a list. Returns 1
 * if it printed it; with nothing carried the runner's own message is left
 * to INVEN. */
int wedge_inventory(void)
{
    int count = 0, colon = 0;
    char wraps = runner.wraps;
    uchar n;

    if (!wedge_loaded())
	return 0;
    runner.wraps = 1;
    for (n = 0; n < nobj; n++)
    {
	if (objpos[n] != LOC_CARRIED && objpos[n] != LOC_WORN)
	    continue;
	if (!count)
	    sysmess(SYS_CARRYING);
	list_item(n, &count, &colon);
	if (objpos[n] == LOC_WORN)
	    sysmess(SYS_WORN);
    }
    if (count)
    {
	opch32('.');
	opch32('\n');
    }
    runner.wraps = wraps;
    return count != 0;
}
