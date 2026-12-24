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
 * file the position is kept in is named after the folder, so each folder
 * has one. Collections that
 * give each tape side a folder of its own ("Boggit _E_, The - Part 1" and
 * "... - Part 2") count as one folder: their names, too, only differ at the
 * part's number or letter (see part_folders). Like every save
 * file the kept one says which part saved it (see save_origin_write): a later part
 * only takes a position saved in another part, from a file named as another
 * part's. It is an ordinary save file, so the player can also load it
 * through the dialog.
 *
 * Such a part ends at its END, or when it saves a second time with no input
 * in between.
 *
 * When a part that kept its position ends, the next part starts at once,
 * in place of the old one, as Level 9's interpreter steps from one part's
 * file to the next: next_part_file() finds it in the same folder, or in
 * the next part's folder.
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
 * Before all that, a part that ends by naming the part to load ("LOAD GAME
 * 2", "Now load PART TWO") gets the one it names (see part_named), counted
 * through the game's files in order (see part_files): Robin of Sherlock's
 * part 3 goes back to part 2, and its part 2 back to part 1.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <ctype.h>
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "unquill.h"
#include "input.h"
#include "partflow.h"
#include "parts.h"
#include "play.h"
#include "screen.h"

#define SAVE_TAG "UnQuill"
#define SAVE_TAG_VERSION 1
#define PART_NAME_MAX 256
#define PART_FILES_MAX 16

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

/* Whether the name `later` (len_l characters) is a later part's than
 * `earlier` (len_e): ignoring case, the names are the same for at least
 * three characters, up to a digit or a part letter (A to H, not inside a
 * word), where later's is the greater. *at, if given, is set to where they
 * part. */
static int is_later_name_at(const char *earlier, size_t len_e,
			    const char *later, size_t len_l, size_t *at)
{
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

/* The same of two file names, without their extensions. */
static int is_later_part_at(const char *earlier, const char *later, size_t *at)
{
    const char *dot_e = strrchr(earlier, '.'), *dot_l = strrchr(later, '.');

    return is_later_name_at(earlier, dot_e ? (size_t)(dot_e - earlier) : strlen(earlier),
			    later, dot_l ? (size_t)(dot_l - later) : strlen(later), at);
}

static int is_later_part(const char *earlier, const char *later)
{
    return is_later_part_at(earlier, later, NULL);
}

/* The folders beside the game's whose names are another part's, as
 * collections that give each tape side a folder of its own have them: "Boggit
 * _E_, The - Part 1" and "... - Part 2", "Robin of Sherlock _E_ - Side A" and
 * "... - Side B". A name is a later part's as a file's is (is_later_part),
 * whole: folders have no extensions. */
#define PART_FOLDERS_MAX 8

struct folders
{
    char parent[1024];		/* the game folder's folder, with its '/' or
				 * empty for the current one */
    const char *name;		/* the game folder's name, in inname */
    size_t len;			/* and its length */
    int n;			/* how many others there are */
    char other[PART_FOLDERS_MAX][PART_NAME_MAX];
    int step[PART_FOLDERS_MAX];	/* how many parts each is after the game's
				 * (before it if less than 0) */
    size_t at;			/* where the names differ */
};

/* Find the folders of the other parts of the game whose file is path (see
 * struct folders). Returns how many there are. */
static int part_folders(const char *path, struct folders *f)
{
    const char *inname = path;	/* the file, not necessarily the game's */
    const char *base = base_name(inname), *p;
    struct dirent *ent;
    size_t plen, at;
    DIR *d;

    f->n = 0;
    if (base == inname)
	return 0;		/* in the current folder */
    for (p = base - 1; p > inname && p[-1] != '/'; p--)
	;
    f->name = p;
    f->len = (size_t)(base - 1 - p);
    plen = (size_t)(p - inname);
    if (!f->len || plen >= sizeof f->parent)
	return 0;
    memcpy(f->parent, inname, plen);
    f->parent[plen] = 0;
    if ((d = opendir(plen ? f->parent : ".")) == NULL)
	return 0;
    while ((ent = readdir(d)) != NULL && f->n < PART_FOLDERS_MAX)
    {
	size_t len = strlen(ent->d_name);
	int later;

	if (len >= PART_NAME_MAX)
	    continue;
	later = is_later_name_at(f->name, f->len, ent->d_name, len, &at);
	if (!later && !is_later_name_at(ent->d_name, len, f->name, f->len, &at))
	    continue;
	snprintf(f->other[f->n], PART_NAME_MAX, "%s", ent->d_name);
	f->step[f->n] = tolower((uchar)ent->d_name[at]) - tolower((uchar)f->name[at]);
	f->at = at;
	f->n++;
    }
    closedir(d);
    return f->n;
}

/* The file's name for the folder the game is in: "unquill-part-" and an
 * FNV-1a hash of the folder's path. When the game's parts have a folder
 * each (see part_folders), the part's number or letter in the folder's name
 * is left out of the hash, so that they all keep the position in one. */
static void part_file_name(char *buf, size_t cap)
{
    const char *base = base_name(inname);
    unsigned long hash = 0x811C9DC5UL;
    struct folders f;
    const char *p;
    int skip = part_folders(inname, &f);

    for (p = inname; p < base; p++)
	hash = ((hash ^ (uchar)(skip && p == f.name + f.at ? '?' : *p))
		* 0x01000193UL) & 0xFFFFFFFFUL;
    snprintf(buf, cap, "unquill-part-%08lx", hash);
}

static frefid_t part_fref(void)
{
    char name[40];

    part_file_name(name, sizeof name);
    return glk_fileref_create_by_name(fileusage_SavedGame | fileusage_BinaryMode,
				      name, 0);
}

/* An FNV-1a hash of the game's logic: its process and response tables, the
 * words and the conditions and actions of each entry. Every release of one
 * part has the same (a .tzx and a .z80 of it, say); two parts differ. */
static unsigned long logic_hash(void)
{
    unsigned long hash = FNV1A_BASIS;
    ushort tables[2], t, a, actions;
    int i, k;

#define MIX(b) (hash = fnv1a_byte(hash, (b)))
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
    if (parts_now.part > 1)
	snprintf(buf, cap, "%s#%d", base_name(inname), parts_now.part);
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
    return (*rest ? atoi(rest + 1) : 1) != parts_now.part;
}

/* After the position, the original runner's 0x104 bytes, a save file has
 * where it was saved: SAVE_TAG (with its 0), a version byte, the logic hash
 * of the part (4 bytes, most significant first), and the game file's name
 * with a 0. LOAD reads the position alone, so the runner's own save files,
 * which end there, load too. */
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

/* Whether ext (with its dot) is a Spectrum snapshot's extension. */
static int is_snapshot(const char *ext)
{
    return !strcasecmp(ext, ".sna") || !strcasecmp(ext, ".z80");
}

/* Whether a file name ends in the extension ext (with its dot), ignoring
 * case, or both are Spectrum snapshots: a set of parts may mix the two
 * kinds ("Boggit Disk 1.sna", "Boggit Disk 2.z80"). */
static int same_extension(const char *name, const char *ext)
{
    const char *dot = strrchr(name, '.');

    if (!dot || !ext)
	return !dot && !ext;
    return !strcasecmp(dot, ext) || (is_snapshot(dot) && is_snapshot(ext));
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
	skipped = strdup(inname);
	if (skipped)
	{
	    skipped_part = parts_now.part;
	    kept = 1;
	}
    }
    loaded_at = (unsigned long)-1;
    return kept;
}

/* The name of the next part's file in the folder dir (a path, with its
 * '/', or empty for the current folder) into best (PART_NAME_MAX bytes):
 * a file with the game's extension whose name is a later part's than base
 * (see is_later_part). Of several, the one whose part number or letter is
 * the next, then one whose name goes on as this one's does after it ("Part
 * 2.tzx" over "Part 2 - Alternate.tzx" after "Part 1.tzx"), then the
 * shortest name, then the first in order. Returns 0 if there is none. */
static int next_in(const char *dir, const char *base, char *best)
{
    const char *ext = strrchr(base, '.');
    int best_step = 0, best_same = 0, step, same;
    struct dirent *ent;
    size_t at = 0;
    DIR *d;

    *best = 0;
    if ((d = opendir(*dir ? dir : ".")) == NULL)
	return 0;
    while ((ent = readdir(d)) != NULL)
    {
	if (strlen(ent->d_name) >= PART_NAME_MAX || !same_extension(ent->d_name, ext)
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
	snprintf(best, PART_NAME_MAX, "%s", ent->d_name);
	best_step = step;
	best_same = same;
    }
    closedir(d);
    return *best != 0;
}

/* The name of the first part's file in the folder dir (as for next_in)
 * into best: the file with the game's extension whose name is an earlier
 * part's than base and every other's; of several, the shortest name.
 * Returns 0 if there is none. */
static int first_in(const char *dir, const char *base, char *best)
{
    const char *ext = strrchr(base, '.');
    struct dirent *ent;
    DIR *d;

    snprintf(best, PART_NAME_MAX, "%s", base);
    if ((d = opendir(*dir ? dir : ".")) != NULL)
    {
	while ((ent = readdir(d)) != NULL)
	    if (strlen(ent->d_name) < PART_NAME_MAX
		&& same_extension(ent->d_name, ext)
		&& (is_later_part(ent->d_name, best)
		    || (!is_later_part(best, ent->d_name)
			&& is_later_part(ent->d_name, base)
			&& strlen(ent->d_name) < strlen(best))))
		snprintf(best, PART_NAME_MAX, "%s", ent->d_name);
	closedir(d);
    }
    return strcmp(best, base) != 0;
}

/* dir and name joined, in memory to be freed, or NULL. */
static char *join_path(const char *dir, const char *name)
{
    size_t n = strlen(dir) + strlen(name) + 1;
    char *path = malloc(n);

    if (path)
	snprintf(path, n, "%s%s", dir, name);
    return path;
}

/* The folder of the file path, with its '/', into dir (cap bytes), or
 * empty. Returns 0 if it is too long. */
static int game_folder(const char *path, char *dir, size_t cap)
{
    size_t dirlen = (size_t)(base_name(path) - path);

    if (dirlen >= cap)
	return 0;
    memcpy(dir, path, dirlen);
    dir[dirlen] = 0;
    return 1;
}

/* The folder of the other parts of path's game (see part_folders) nearest
 * to its own in the direction of dir (1 later, -1 earlier), or the furthest
 * one if furthest is set, with its '/', into out (cap bytes). Returns 0 if
 * there is none. */
static int part_folder(const char *path, int dir, int furthest, char *out, size_t cap)
{
    struct folders f;
    int i, best = -1;

    if (!part_folders(path, &f))
	return 0;
    for (i = 0; i < f.n; i++)
	if (f.step[i] * dir > 0
	    && (best < 0 || (f.step[i] * dir < f.step[best] * dir) != furthest))
	    best = i;
    if (best < 0)
	return 0;
    snprintf(out, cap, "%s%s/", f.parent, f.other[best]);
    return 1;
}

/* The path of the part after the one in the file path, to be freed, or
 * NULL: in path's folder (see next_in), or, if there is none there, in the
 * next part's folder when the parts have a folder each (see part_folders). */
static char *next_after(const char *path)
{
    const char *base = base_name(path);
    char dir[1024], best[PART_NAME_MAX];

    if (!game_folder(path, dir, sizeof dir))
	return NULL;
    if (next_in(dir, base, best))
	return join_path(dir, best);
    if (part_folder(path, 1, 0, dir, sizeof dir) && next_in(dir, base, best))
	return join_path(dir, best);
    return NULL;
}

/* The path of the first part of the game in the file path, to be freed, or
 * NULL if path is it: in the folder of the first part, when the parts have
 * a folder each (see part_folders), or else in path's (see first_in). */
static char *first_of(const char *path)
{
    const char *base = base_name(path);
    char dir[1024], best[PART_NAME_MAX];

    if (part_folder(path, -1, 1, dir, sizeof dir) && first_in(dir, base, best))
	return join_path(dir, best);
    if (game_folder(path, dir, sizeof dir) && first_in(dir, base, best))
	return join_path(dir, best);
    return NULL;
}

/* The path of the next part's file, to be freed, once a part that kept its
 * position for the next one has ended (see part_kept); NULL if there is
 * none (see next_after). */
char *next_part_file(void)
{
    return next_after(inname);
}

/* The path of the part that was skipped (see part_kept), to be freed, and
 * its part on the tape into part, once a part that kept its position for
 * the next one has ended and there is no next part; otherwise NULL. */
char *part_skipped(int *part)
{
    char *path = skipped;

    if (!path || (!strcmp(path, inname) && skipped_part == parts_now.part))
	return NULL;
    *part = skipped_part;
    skipped = NULL;
    retried = 1;
    return path;
}

/* The path of the first part's file, to be freed, once the last part has
 * kept its position and there is no part after it (see part_skipped), or
 * NULL: once only (see first_of). A part on the same tape or disk is the
 * caller's to find: this says only whether to go back, as the path of the
 * file the game is in. */
char *first_part(void)
{
    char *path;

    if (returned)
	return NULL;
    returned = 1;
    path = first_of(inname);
    if (!path && parts_now.part > 1)
	path = strdup(inname);
    return path;
}

/* The files of the game's parts, in order, from the first: the game's file
 * among them. The list and each path are to be freed; *count says how many
 * there are. NULL if there is only the game's file. */
char **part_files(int *count)
{
    char **files = NULL, *path, *next;
    int n = 0, i;

    path = first_of(inname);
    if (!path)
    {
	if (!(path = strdup(inname)))
	    return NULL;
    }
    while (path && n < PART_FILES_MAX)
    {
	char **more = realloc(files, (n + 1) * sizeof *files);

	if (!more)
	    break;
	files = more;
	files[n++] = path;
	next = next_after(path);
	for (i = 0; next && i < n; i++)
	    if (!strcmp(files[i], next))
	    {
		free(next);
		next = NULL;
	    }
	path = next;
    }
    free(path);
    if (n < 2)
    {
	for (i = 0; i < n; i++)
	    free(files[i]);
	free(files);
	return NULL;
    }
    *count = n;
    return files;
}

/* The last of the text printed since the player last typed something, for
 * part_named. */
#define SAID_MAX 256
static char said[SAID_MAX];
static size_t said_len;
static unsigned long said_at;

/* Note a character of the game's text. */
void part_text(char ch)
{
    if (said_at != input_count)
    {
	said_len = 0;
	said_at = input_count;
    }
    if (said_len == SAID_MAX)
	memmove(said, said + 1, --said_len);
    said[said_len++] = ch;
}

/* The part the text since the player last typed names last, as a part
 * that ends names the one to load next: "LOAD GAME 2" (Robin of
 * Sherlock's part 3, which goes back to part 2), "This means going to part
 * 2", "Now load PART TWO". 0 if it names none. */
int part_named(void)
{
    static const char *const numbers[] = {
	"one", "two", "three", "four", "five", "six", "seven", "eight", "nine"
    };
    int named = 0, k;
    size_t i, j, n;

    if (said_at != input_count)
	return 0;
    for (i = 0; i + 6 <= said_len; i++)
    {
	if ((i && isalpha((uchar)said[i - 1]))
	    || (strncasecmp(said + i, "part", 4) && strncasecmp(said + i, "game", 4)))
	    continue;
	for (j = i + 4; j < said_len && said[j] == ' '; j++)
	    ;
	if (j == i + 4 || j == said_len)
	    continue;
	if (said[j] >= '1' && said[j] <= '9')
	{
	    if (j + 1 == said_len || !isalnum((uchar)said[j + 1]))
		named = said[j] - '0';
	    continue;
	}
	for (k = 0; k < 9; k++)
	{
	    n = strlen(numbers[k]);
	    if (j + n <= said_len && !strncasecmp(said + j, numbers[k], n)
		&& (j + n == said_len || !isalpha((uchar)said[j + n])))
		named = k + 1;
	}
    }
    return named;
}
