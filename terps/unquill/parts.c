/* parts.c -- carrying the position from one part of a game to the next.
 *
 * A Quill game in several parts hands its position on through a saved
 * game. The last turn of a part runs SAVE from the process table (Very Big
 * Cave Adventure part 1: AT 14 ZERO 26 SET 26 SAVE; Robin of Sherlock, The
 * Big Sleaze), and the next part's process table runs LOAD before the
 * player has typed anything (Very Big Cave part 2: AT 50 LOAD; Robin of
 * Sherlock part 2: ANYKEY LOAD). On tape the player saved, changed tapes
 * and loaded. Here the SAVE at the end of a part goes to a file of its own
 * with no dialog. The LOAD at the start of a later part takes that file,
 * also with no dialog, as long as it was saved by another part of the
 * same game.
 *
 * Some parts end at the player's command instead: a way out of the map
 * asks "are you sure?" and saves from the response table (Slack Bladder,
 * The Boggit's part 3), and some parts say to type LOAD when coming back
 * from a later one. A SAVE from the response table after a movement word
 * keeps the position the same way, and the part ends before the next
 * command; the player's first LOAD in a part takes a position another part
 * kept. Any other LOAD or SAVE the player asks for (a response table
 * entry, or #save and #restore) opens the dialog.
 *
 * The parts' files are the same game when they are in the same folder and
 * their names only differ at the part's number or letter: "Very Big Cave
 * Disk 1.z80" and "...Disk 2.z80", "SLEAZE1.SNA" and "SLEAZE2.SNA", "Side
 * A" and "Side B", "BugsyPart1.tap" and "BugsyPart2-TheCrimelord.tap". The
 * file is named after the folder, so each folder has one. Like every save
 * file it says which part saved it (see save_origin_write): a later part
 * only takes a position saved in another part, from a file named as another
 * part's. It is an ordinary save file, so the player can also load it
 * through the dialog.
 *
 * Such a part ends at its END, or when it saves a second time with no input
 * in between.
 *
 * When a part that kept its position ends, the next part starts at once,
 * in place of the old one, as Level 9's interpreter steps from one part's
 * file to the next: next_part_file() finds it in the same folder.
 *
 * The parts need not be played in the order of their names. A part that
 * ends as soon as it has loaded the position, before the player has typed
 * anything, was the wrong one: it passes the position on to the part after
 * it, and is played once that one has kept its own. The Big Sleaze goes
 * SLEAZE1, SLEAZE3, SLEAZE2 (and on its tapes and disks part 1, part 3,
 * part 2): SLEAZE2, loaded after SLEAZE1, only says to load part 3.
 *
 * A last part that keeps its position goes back to the first, once: The
 * Boggit's part 3 says to load part 1 and reload the position there, where
 * the player types LOAD.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "unquill.h"

#define SAVE_TAG "UnQuill"
#define SAVE_TAG_VERSION 1
#define PART_NAME_MAX 256

/* Set when a SAVE at the end of a part has kept the position. */
static int position_kept;

/* input_count when this part last loaded the kept position, or -1. */
static unsigned long loaded_at = (unsigned long)-1;

/* A part that ended as soon as it loaded the kept position (see
 * part_kept), to be played once a later part has kept another: its file,
 * or NULL if none, and its part on the file's tape. retried is set once
 * it has been. */
static char *skipped;
static int skipped_part, retried;

/* Set once the last part has gone back to the first (see first_part). */
static int returned;

/* The last component of a path, which may be the whole path. */
static const char *base_name(const char *path)
{
    const char *slash = strrchr(path, '/');

    return slash ? slash + 1 : path;
}

/* The file's name for the folder the game is in: "unquill-part-" and an
 * FNV-1a hash of the folder's path. */
static void part_file_name(char *buf, size_t cap)
{
    const char *base = base_name(inname);
    unsigned long hash = 0x811C9DC5UL;
    const char *p;

    for (p = inname; p < base; p++)
	hash = ((hash ^ (uchar)*p) * 0x01000193UL) & 0xFFFFFFFFUL;
    snprintf(buf, cap, "unquill-part-%08lx", hash);
}

static frefid_t part_fref(void)
{
    char name[40];

    part_file_name(name, sizeof name);
    return glk_fileref_create_by_name(fileusage_SavedGame | fileusage_BinaryMode,
				      name, 0);
}

/* Whether the file named later is a later part than the one named earlier:
 * the names, without their extensions and ignoring case, are the same up to
 * a digit or a part letter (A to H, not inside a word), where later's is
 * the greater. */
static int is_later_part_at(const char *earlier, const char *later, size_t *at)
{
    const char *dot_e = strrchr(earlier, '.'), *dot_l = strrchr(later, '.');
    size_t len_e = dot_e ? (size_t)(dot_e - earlier) : strlen(earlier);
    size_t len_l = dot_l ? (size_t)(dot_l - later) : strlen(later);
    size_t i;
    int e, l;

    for (i = 0; i < len_e && i < len_l; i++)
	if (tolower((uchar)earlier[i]) != tolower((uchar)later[i]))
	    break;
    if (i < 3 || i == len_e || i == len_l)
	return 0;
    if (at)
	*at = i;
    e = tolower((uchar)earlier[i]);
    l = tolower((uchar)later[i]);
    if (isdigit(e) && isdigit(l))
	return l > e;
    if (e >= 'a' && e <= 'h' && l >= 'a' && l <= 'h' && !isalpha((uchar)earlier[i - 1])
	&& (i + 1 == len_e || !isalpha((uchar)earlier[i + 1]))
	&& (i + 1 == len_l || !isalpha((uchar)later[i + 1])))
	return l > e;
    return 0;
}

static int is_later_part(const char *earlier, const char *later)
{
    return is_later_part_at(earlier, later, NULL);
}

/* An FNV-1a hash of the game's logic: its process and response tables, the
 * words and the conditions and actions of each entry. Every release of one
 * part has the same (a .tzx and a .z80 of it, say); two parts differ. */
static unsigned long logic_hash(void)
{
    unsigned long hash = 0x811C9DC5UL;
    ushort tables[2], t, a, actions;
    int i, k;

#define MIX(b) (hash = ((hash ^ (uchar)(b)) * 0x01000193UL) & 0xFFFFFFFFUL)
    tables[0] = proctab;
    tables[1] = resptab;
    for (i = 0; i < 2; i++)
	for (t = tables[i]; zmem(t); t += 4)
	{
	    MIX(zmem(t));
	    MIX(zmem(t + 1));
	    actions = cond_end(zword(t + 2));
	    for (a = zword(t + 2); a < actions; a++)
		MIX(zmem(a));
	    while (zmem(a) != 0xFF && (k = act_operands(zmem(a))) >= 0)
		for (k++; k > 0; k--, a++)
		    MIX(zmem(a));
	    MIX(0xFF);
	}
#undef MIX
    return hash;
}

/* The name a part is saved under: the file's, and "#2" and so on after it
 * for the later parts on one tape. */
static void part_name(char *buf, size_t cap)
{
    if (tape_part > 1)
	snprintf(buf, cap, "%s#%d", base_name(inname), tape_part);
    else
	snprintf(buf, cap, "%s", base_name(inname));
}

/* Whether the part saved under the name from is another part of this game:
 * one before or after it on the same tape, or a file whose name is an
 * earlier or a later part's. A later one counts, as The Big Sleaze's parts
 * are not played in the order of their names: SLEAZE1, SLEAZE3, SLEAZE2. */
static int is_other_part(const char *from)
{
    const char *base = base_name(inname), *rest;
    size_t n = strlen(base);

    if (strncmp(from, base, n) || (from[n] && from[n] != '#'))
	return is_later_part(from, base) || is_later_part(base, from);
    rest = from + n;
    return (*rest ? atoi(rest + 1) : 1) != tape_part;
}

/* After the position, the original runner's 0x102 bytes, a save file has
 * where it was saved: SAVE_TAG (with its 0), a version byte, the logic hash
 * of the part (4 bytes, most significant first), and the game file's name
 * with a 0. LOAD reads the position alone, so the runner's own save files
 * (and UnQuill's from before this) still load. */
void save_origin_write(strid_t str)
{
    char name[PART_NAME_MAX];
    unsigned long hash = logic_hash();
    char head[sizeof SAVE_TAG + 5];

    memcpy(head, SAVE_TAG, sizeof SAVE_TAG);
    head[sizeof SAVE_TAG] = SAVE_TAG_VERSION;
    head[sizeof SAVE_TAG + 1] = (char)(hash >> 24);
    head[sizeof SAVE_TAG + 2] = (char)(hash >> 16);
    head[sizeof SAVE_TAG + 3] = (char)(hash >> 8);
    head[sizeof SAVE_TAG + 4] = (char)hash;
    glk_put_buffer_stream(str, head, sizeof head);
    part_name(name, sizeof name);
    glk_put_buffer_stream(str, name, (glui32)strlen(name) + 1);
}

/* Read where the position just read from str was saved, the name of the
 * file into from (cap bytes). Returns SAVED_UNKNOWN if the file doesn't
 * say, SAVED_HERE if in this part (any release of it), SAVED_ELSEWHERE if
 * in another part or game. */
int save_origin_read(strid_t str, char *from, size_t cap)
{
    char tail[sizeof SAVE_TAG + 5 + PART_NAME_MAX];
    const uchar *h = (const uchar *)tail + sizeof SAVE_TAG + 1;
    unsigned long hash;
    glui32 got = glk_get_buffer_stream(str, tail, sizeof tail - 1);

    tail[got] = 0;
    if (got <= sizeof SAVE_TAG + 5 || memcmp(tail, SAVE_TAG, sizeof SAVE_TAG)
	|| tail[sizeof SAVE_TAG] != SAVE_TAG_VERSION)
	return SAVED_UNKNOWN;
    snprintf(from, cap, "%s", tail + sizeof SAVE_TAG + 5);
    hash = (unsigned long)h[0] << 24 | (unsigned long)h[1] << 16
	   | (unsigned long)h[2] << 8 | h[3];
    return hash == logic_hash() ? SAVED_HERE : SAVED_ELSEWHERE;
}

/* Keep a position saved at the end of a part, buf (len bytes, the save
 * file's), for the next part. Returns 0 if it could not be written. */
int part_save(const uchar *buf, unsigned len)
{
    frefid_t fref = part_fref();
    strid_t str;

    if (!fref)
	return 0;
    str = glk_stream_open_file(fref, filemode_Write, 0);
    glk_fileref_destroy(fref);
    if (!str)
	return 0;
    glk_put_buffer_stream(str, (char *)buf, len);
    save_origin_write(str);
    glk_stream_close(str, NULL);
    position_kept = 1;
    return 1;
}

/* Read the position another part of this game kept into buf (len bytes,
 * the save file's), and the name of the file that saved it into from (cap
 * bytes). Returns 0, with buf undefined, if there is none: no file, or one
 * saved in this part, or in a file whose name is not another part's. */
int part_load(uchar *buf, unsigned len, char *from, size_t cap)
{
    frefid_t fref = part_fref();
    strid_t str;
    int origin = SAVED_UNKNOWN;

    if (!fref)
	return 0;
    if (!glk_fileref_does_file_exist(fref))
    {
	glk_fileref_destroy(fref);
	return 0;
    }
    str = glk_stream_open_file(fref, filemode_Read, 0);
    glk_fileref_destroy(fref);
    if (!str)
	return 0;
    if (glk_get_buffer_stream(str, (char *)buf, len) == len)
	origin = save_origin_read(str, from, cap);
    glk_stream_close(str, NULL);
    if (origin != SAVED_ELSEWHERE || !is_other_part(from))
	return 0;
    loaded_at = input_count;
    return 1;
}

/* Whether a file name ends in the extension ext (with its dot), ignoring
 * case. */
static int same_extension(const char *name, const char *ext)
{
    const char *dot = strrchr(name, '.');

    if (!dot || !ext)
	return !dot && !ext;
    for (; *dot && *ext; dot++, ext++)
	if (tolower((uchar)*dot) != tolower((uchar)*ext))
	    return 0;
    return !*dot && !*ext;
}

/* Whether a part that has just ended kept its position for the next one;
 * asking forgets it. A part that ended as soon as it loaded the position,
 * before the player typed anything, passes it on unchanged: The Big
 * Sleaze's SLEAZE2, loaded after SLEAZE1, only says to load part 3, which
 * is SLEAZE3. That part is skipped, and played after the next part has
 * kept its position (see part_skipped), once. */
int part_kept(void)
{
    int kept = position_kept;

    position_kept = 0;
    if (!kept && loaded_at == input_count && !skipped && !retried)
    {
	skipped = malloc(strlen(inname) + 1);
	if (skipped)
	{
	    strcpy(skipped, inname);
	    skipped_part = tape_part;
	    kept = 1;
	}
    }
    loaded_at = (unsigned long)-1;
    return kept;
}

/* The path of the next part's file, to be freed, once a part that kept its
 * position for the next one has ended (see part_kept); NULL if there is
 * none. It is a file in the game's folder, with the game's extension,
 * whose name is a later part's (see is_later_part). Of several, the one whose part number or letter is
 * the next, then one whose name goes on as this one's does after it ("Part
 * 2.tzx" over "Part 2 - Alternate.tzx" after "Part 1.tzx"), then the
 * shortest name, then the first in order. */
char *next_part_file(void)
{
    const char *base = base_name(inname), *ext = strrchr(base, '.');
    size_t dirlen = (size_t)(base - inname), at = 0;
    char dir[1024], best[PART_NAME_MAX] = "", *path;
    int best_step = 0, best_same = 0, step, same;
    struct dirent *ent;
    DIR *d;

    if (dirlen >= sizeof dir)
	return NULL;
    if (dirlen)
	memcpy(dir, inname, dirlen);
    else
	dir[dirlen++] = '.';
    dir[dirlen] = 0;
    d = opendir(dir);
    if (!d)
	return NULL;
    while ((ent = readdir(d)) != NULL)
    {
	if (strlen(ent->d_name) >= sizeof best || !same_extension(ent->d_name, ext)
	    || !is_later_part_at(base, ent->d_name, &at))
	    continue;
	step = tolower((uchar)ent->d_name[at]) - tolower((uchar)base[at]);
	same = !strcasecmp(ent->d_name + at + 1, base + at + 1);
	if (*best)
	{
	    if (step != best_step ? step > best_step
		: same != best_same ? !same
		: strlen(ent->d_name) != strlen(best) ? strlen(ent->d_name) > strlen(best)
		: strcmp(ent->d_name, best) > 0)
		continue;
	}
	snprintf(best, sizeof best, "%s", ent->d_name);
	best_step = step;
	best_same = same;
    }
    closedir(d);
    if (!*best || !(path = malloc(dirlen + strlen(best) + 2)))
	return NULL;
    if (base == inname)
	snprintf(path, dirlen + strlen(best) + 2, "%s", best);
    else
	snprintf(path, dirlen + strlen(best) + 2, "%.*s%s", (int)dirlen, inname, best);
    return path;
}

/* The path of the part that was skipped (see part_kept), to be freed, and
 * its part on the tape into part, once a part that kept its position for
 * the next one has ended and there is no next part; otherwise NULL. */
char *part_skipped(int *part)
{
    char *path = skipped;

    if (!path || (!strcmp(path, inname) && skipped_part == tape_part))
	return NULL;
    *part = skipped_part;
    skipped = NULL;
    retried = 1;
    return path;
}

/* The path of the first part's file, to be freed, once the last part has
 * kept its position and there is no part after it (see part_skipped), or
 * NULL: once only. The first is the file in the game's folder, with its
 * extension, whose name is an earlier part's than every other's; of
 * several, the shortest name. A part on the same tape or disk is the
 * caller's to find: this says only whether to go back, as the path of
 * the file the game is in. */
char *first_part(void)
{
    const char *base = base_name(inname), *ext = strrchr(base, '.');
    size_t dirlen = (size_t)(base - inname);
    char dir[1024], best[PART_NAME_MAX] = "", *path;
    struct dirent *ent;
    DIR *d;

    if (returned || dirlen >= sizeof dir)
	return NULL;
    returned = 1;
    snprintf(best, sizeof best, "%s", base);
    if (dirlen)
	memcpy(dir, inname, dirlen);
    else
	dir[dirlen++] = '.';
    dir[dirlen] = 0;
    if ((d = opendir(dir)) != NULL)
    {
	while ((ent = readdir(d)) != NULL)
	    if (strlen(ent->d_name) < sizeof best
		&& same_extension(ent->d_name, ext)
		&& (is_later_part(ent->d_name, best)
		    || (!is_later_part(best, ent->d_name)
			&& is_later_part(ent->d_name, base)
			&& strlen(ent->d_name) < strlen(best))))
		snprintf(best, sizeof best, "%s", ent->d_name);
	closedir(d);
    }
    if ((!strcmp(best, base) && tape_part <= 1)
	|| !(path = malloc(dirlen + strlen(best) + 2)))
	return NULL;
    if (base == inname)
	snprintf(path, dirlen + strlen(best) + 2, "%s", best);
    else
	snprintf(path, dirlen + strlen(best) + 2, "%.*s%s", (int)dirlen, inname, best);
    return path;
}
