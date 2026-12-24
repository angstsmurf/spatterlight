/* words.c: the game's words, and what joins two halves of a word that a
 * row's end broke. A word run across the row's end, with a hyphen or
 * without, is one word or two by the lists here and by what the game's
 * own texts show, learned when it is loaded (learn_words). The padding
 * tracker (output.c) asks for what is printed as it comes, and
 * screen_print_prose() (screen.c) for a screen laid out.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "chars.h"
#include "probe.h"
#include "text.h"
#include "words.h"

/* --- Words a game runs across the row's end ----------------------------- *
 * A word that ends at the last column has a space added after it, as the
 * game went on from the next row: The Quill's runner does not wrap words,
 * and most games are laid out so that rows end between words. Some run a
 * word on across the row's end anyway, where the screen showed it broken:
 * Castle Thade Revisited's "possibl" / "e 250", Soap Land's "wa" / "lls".
 * A word that ends a row runs into the next in its text just as a broken
 * one does, so the game's other texts are asked (edge_joins): a word the
 * game has whole within a row elsewhere is taken as broken. The broken
 * words found in the walkthroughs (test/wrapcheck.py) that this misses are
 * listed here, broken where the row's end breaks them, and get no space.
 * Only splits that can't be two words: not "a" / "cross". */
static const char *const edge_words[] = {
    "After|wards", "ALON|E", "anticlock|wise", "ar|chitecture", "a|ppears",
    "a|htchoo", "bonde|d", "cours|e", "cr|unching", "c|ontrol", "c|onverts",
    "decorat|ed", "directi|ons", "EN|TER", "en|ters", "ex|istent", "E|XITS",
    "forbidd|en", "f|ootpath", "in|flate", "I|S", "K|ITCHEN", "leavin|g",
    "lette|rs", "me|ter", "M|ortimer", "mo|torbike", "m|otor", "nor|th",
    "numeric|al", "over|powering", "pictur|e", "platfor|m", "possibl|e",
    "practicall|y", "sh|aking", "sta|re", "s|urrounded", "ti|cking",
    "to|wards", "T|URN", "up|wards", "wo|rks", "w|olf",
};

/* Whether the `len` characters at s, in lower case, are those of the
 * lower-case `word`. */
static int lower_is(const char *s, int len, const char *word)
{
    for (int k = 0; k < len; k++)
	if (ascii_lower(s[k]) != word[k])
	    return 0;
    return 1;
}

/* Whether left is the first part of a word listed, broken where the row
 * ends, and if right is given, right the rest of it. Unlike the lists
 * below, case counts: "EN|TER" is a heading's, "en|ters" a sentence's. */
int edge_word(const char *left, int llen, const char *right, int rlen)
{
    for (size_t i = 0; i < sizeof edge_words / sizeof *edge_words; i++)
    {
	const char *w = edge_words[i], *bar = strchr(w, '|');

	if (bar - w != llen || strncmp(w, left, llen))
	    continue;
	if (!right || ((int)strlen(bar + 1) == rlen
		       && !strncmp(bar + 1, right, rlen)))
	    return 1;
    }
    return 0;
}

/* The words of the game's texts, learned when it is loaded (learn_words),
 * in lower case, to tell a word broken at the row's end, with a hyphen or
 * without, from two words. Each text is laid out from column 0 as it is
 * when printed (oneitem), so a word seen within a row (W_ROW) is known to
 * be one word; one that runs across a row's end may be two (W_EDGE). A
 * word with a hyphen in it is left out, but "left-right" is kept, hyphen
 * and all, if the hyphen is within a row and so the word's own.
 *
 * A slot of the hash table holds where its word starts in `word_pool`
 * (from 1; 0 for an empty slot), its length and its flags. */
#define WORDS_SLOTS 16384
#define WORD_MAX 40
static struct word_entry
{
    uint32_t at;
    uchar len, flags;		/* flags: W_ROW, W_EDGE */
} *words;
static char *word_pool;
static size_t word_pool_len, word_pool_size;
#define W_ROW 1		/* seen whole within a row */
#define W_EDGE 2	/* seen across a row's end: perhaps two words */
static uchar letter_alone[256];	/* letters seen as words of their own */
static int learning = 0;	/* learn_words() is probing */
static struct {
    char word[WORD_MAX];	/* the word being probed */
    int len;
    int hyphen;		/* it has a hyphen, or is too long: left out */
    int trail;		/* the last character was a hyphen after it */
    int fragment;	/* it follows "word- ": "CON- " "CLUSA" */
    int edge;		/* it runs across a row's end */
    int dash;		/* where its one hyphen is; -2 for more */
    int run;		/* letters since the last character not one */
} learn = { .dash = -1 };

static unsigned word_hash(const char *w, int len)
{
    unsigned h = 2166136261u;

    for (int i = 0; i < len; i++)
	h = (h ^ (uchar)w[i]) * 16777619u;
    return h;
}

/* The slot word w (lower case) is in, or the empty one it would go in;
 * -1 if the table is full. */
static int word_slot(const char *w, int len)
{
    unsigned h = word_hash(w, len);

    for (int k = 0; k < WORDS_SLOTS; k++)
    {
	int i = (h + k) % WORDS_SLOTS;

	if (!words[i].at || (words[i].len == len
			     && !memcmp(word_pool + words[i].at - 1, w, len)))
	    return i;
    }
    return -1;
}

/* Put word w (lower case, shorter than WORD_MAX) in slot i, if it is
 * empty, and give it `flag`. */
static void word_put(int i, const char *w, int len, uchar flag)
{
    if (!words[i].at)
    {
	if (word_pool_len + len > word_pool_size)
	{
	    size_t size = word_pool_size ? word_pool_size * 2 : 16384;
	    char *pool = realloc(word_pool, size);

	    if (!pool)
		return;
	    word_pool = pool;
	    word_pool_size = size;
	}
	memcpy(word_pool + word_pool_len, w, len);
	words[i].at = (uint32_t)word_pool_len + 1;
	words[i].len = (uchar)len;
	word_pool_len += len;
    }
    words[i].flags |= flag;
}

/* The flags of the word, in any case, if the game has it. */
static int word_flag(const char *w, int len)
{
    char low[WORD_MAX];
    int i;

    if (!words || len <= 0 || len >= WORD_MAX)
	return 0;
    for (i = 0; i < len; i++)
	low[i] = (char)ascii_lower(w[i]);
    i = word_slot(low, len);
    return i >= 0 && words[i].at ? words[i].flags : 0;
}

/* Whether the game has the word, in any case. */
static int word_known(const char *w, int len)
{
    return word_flag(w, len) != 0;
}

/* Whether it has it whole within a row, where it can't be two words that
 * meet at the row's end. */
static int word_in_row(const char *w, int len)
{
    return word_flag(w, len) & W_ROW;
}

/* Whether it has "left-right" within a row, where the hyphen is the
 * word's own. */
static int pair_in_row(const char *left, int llen, const char *right, int rlen)
{
    char w[WORD_MAX];

    if (llen + rlen + 1 >= WORD_MAX)
	return 0;
    memcpy(w, left, llen);
    w[llen] = '-';
    memcpy(w + llen + 1, right, rlen);
    return word_in_row(w, llen + rlen + 1);
}

/* The word learned so far is done. */
static void learn_end(void)
{
    int i;

    if (learn.len && !learn.hyphen && !learn.fragment && learn.len < WORD_MAX
	&& (i = word_slot(learn.word, learn.len)) >= 0)
	word_put(i, learn.word, learn.len, learn.edge ? W_EDGE : W_ROW);
    else if (learn.dash > 0 && learn.dash < learn.len && !learn.edge
	     && !learn.fragment && learn.len + 1 < WORD_MAX)
    {
	/* "left-right" within a row */
	char pair[WORD_MAX];

	memcpy(pair, learn.word, learn.dash);
	pair[learn.dash] = '-';
	memcpy(pair + learn.dash + 1, learn.word + learn.dash,
	       learn.len - learn.dash);
	if ((i = word_slot(pair, learn.len + 1)) >= 0)
	    word_put(i, pair, learn.len + 1, W_ROW);
    }
    if (learn.len)
	learn.fragment = 0;
    learn.len = learn.hyphen = learn.edge = 0;
    learn.dash = -1;
}

/* A character of a text being learned, while probing. */
void learn_ch(char ch)
{
    if (!learning)
	return;
    int fragment = learn.trail && ch == ' ';

    if (ch == 8)
	return;
    learn.trail = ch == '-' && learn.len;
    if (is_word_char(ch))
	learn.run++;
    else
    {
	if (learn.run == 1)
	    letter_alone[(uchar)learn.word[learn.len - 1]] = 1;
	learn.run = 0;
    }
    if (is_word_char(ch))
    {
	if (learn.len && xpos == 0)
	    learn.edge = 1;
	if (learn.len < WORD_MAX - 1)
	    learn.word[learn.len++] = (char)ascii_lower(ch);
	else
	    learn.hyphen = 1;	/* too long: left out */
    }
    else if (ch == '-' && learn.len)
    {
	learn.dash = learn.hyphen ? -2 : learn.len;
	learn.hyphen = 1;
    }
    else
	learn_end();
    if (fragment)
	learn.fragment = 1;
}

static void learn_done(void)
{
    if (learn.run == 1 && learn.len)
	letter_alone[(uchar)learn.word[learn.len - 1]] = 1;
    learn.run = 0;
    learn_end();
    learn.trail = learn.fragment = 0;
}

static void learn_loc(uchar n) { oneitem(loctab, n); learn_done(); }
static void learn_msg(uchar n) { oneitem(msgtab, n); learn_done(); }
static void learn_obj(uchar n) { oneitem(objtab, n); learn_done(); }
static void learn_sys(uchar n) { sysmess_text(n); learn_done(); }

/* Learn the words of the game's locations, messages, objects and (in a
 * later game, which says how many there are) system messages. */
void learn_words(void)
{
    if (!words && !(words = calloc(WORDS_SLOTS, sizeof *words)))
	return;
    memset(words, 0, WORDS_SLOTS * sizeof *words);
    word_pool_len = 0;
    memset(letter_alone, 0, sizeof letter_alone);
    learning = 1;
    for (int n = 0; n < nloc; n++)
	probe(learn_loc, (uchar)n);
    for (int n = 0; n < nmsg; n++)
	probe(learn_msg, (uchar)n);
    for (int n = 0; n < nobj; n++)
	probe(learn_obj, (uchar)n);
    for (int n = 0; dbver > DB_EARLY && n < nsys; n++)
	probe(learn_sys, (uchar)n);
    learning = 0;
}

/* Words broken with a hyphen at the row's end that hyphen_join() would
 * get wrong, found in the walkthroughs: "left|right", in lower case, with
 * "*" for any word. */
static const char *const hyphen_joins[] = {	/* joined */
    "any|way", "bed|room", "black|board", "con|sentirti", "every|one",
    "green|which", "g\xe5r|den", "grass|land", "over|head", "per|che",
    "per|messo", "some|body", "some|thing", "some|where", "sun|light",
    "thome|thing", "under|ground", "your|self",
};
static const char *const hyphen_dashes[] = {	/* an em dash between */
    "broken|and", "carros|isto", "dig|even", "down|i", "ending|savvy",
    "however|miraculously", "knobs|made", "ledge|masonry", "lid|inside",
    "little|oops", "love|sorry", "marshons|small", "panel|unfortunately",
    "places|but", "ready|whereupon", "road|being", "r|his",
    "ship|eastwards", "then|abracadabra", "vault|coffins", "zodiac|for",
};
static const char *const hyphen_keeps[] = {	/* "left-right" */
    "*|bottomed", "*|carpeted", "*|carved", "*|ceilinged", "*|coloured",
    "*|controlled", "*|covered", "*|doored", "*|encrusted", "*|eyed",
    "*|faced", "*|floored", "*|haired", "*|headed", "*|hearted",
    "*|infested", "*|legged", "*|like", "*|lookin", "*|looking", "*|made",
    "*|maintained", "*|panelled", "*|panneled", "*|shaped", "*|sized",
    "*|smelling", "*|soaked", "*|staffed", "*|strewn", "*|topped",
    "*|walled", "*|winning", "absent|mindedly", "air|lock", "an|hour",
    "arch|enemy", "arrow|maker", "audio|visual", "auto|arm",
    "barbed|wire", "bin|men", "bird|song", "black|topped",
    "blood|curdling", "blood|filled", "blue|distanced", "bluish|white",
    "breath|taking", "brief|case", "burnt|out", "bye|bye", "cheap|skate",
    "cloud|punctuated", "de|arm", "dimly|lit", "double|decker",
    "double|doors", "double|glazing", "dressing|room", "east|westerly",
    "elf|boy", "ever|bungling", "fast|flowing", "fast|moving",
    "fast|running", "fever|pitch", "filing|cabinets", "flap|window",
    "flesh|creeping", "floor|board", "force|field", "four|penneth",
    "four|poster", "free|ware", "full|blown", "full|length", "full|scale",
    "fuse|carrier", "giant|killer", "goat|track", "hack|gameshow",
    "hairdressing|salon", "half|*", "hand|grenade", "hand|lettered",
    "hay|fever", "high|explosive", "high|tail", "ill|fitting",
    "ill|gotten", "jerry|built", "jimmy|boy", "key|pad", "landing|stage",
    "life|jacket", "life|size", "lip|gloss", "magic|land", "many|faceted",
    "market|place", "mega|cool", "memory|engine", "meta|galactic",
    "middle|distance", "mirror|effect", "moon|wind", "moth|eaten",
    "much|used", "multi|colour", "musty|stenched", "narrow|gauge",
    "never|ending", "night|club", "non|*", "number|plates", "oft|trodden",
    "over|friendly", "over|secretly", "partially|wrecked",
    "partly|worked", "potato|head", "pressure|mat", "prize|winning",
    "prop|forward", "ram|load", "razor|spiked", "reception|room",
    "re|entry", "rock|face", "rust|marks", "saver|special", "seed|stocks",
    "self|*", "self|lighting", "semi|recumbent", "service|stations",
    "sewing|needle", "short|sightedly", "shrinking|shutting",
    "silver|wolf", "sleep|inducing", "slow|flowing", "slow|moving",
    "snow|plough", "space|cramped", "stair|well", "store|yard",
    "stream|bed", "sun|shafted", "three|legged", "top|security",
    "touch|sensitive", "treasure|chamber", "treasure|hunter",
    "tumble|down", "two|pit", "upside|down", "used|toilet",
    "voice|actived", "waiting|room", "water|gasping", "water|hole",
    "well|*", "westward|flowing", "whole|wheat", "window|sill",
    "wine|racks", "wing|tip", "wooden|backed", "wood|pigeons",
    "work|surfaces", "work|weary", "yellow|green", "y|you", "zig|zag",
};

/* Whether left "-" right is in the "left|right" list, in any case; a
 * half that is "*" stands for any word. */
static int hyphen_listed(const char *const *list, size_t n,
			 const char *left, int llen, const char *right, int rlen)
{
    for (size_t i = 0; i < n; i++)
    {
	const char *w = list[i], *bar = strchr(w, '|');
	int wl = (int)(bar - w), wr = (int)strlen(bar + 1);

	if (!(wl == 1 && *w == '*')
	    && (wl != llen || !lower_is(left, llen, w)))
	    continue;
	if (!(wr == 1 && bar[1] == '*')
	    && (wr != rlen || !lower_is(right, rlen, bar + 1)))
	    continue;
	return 1;
    }
    return 0;
}

#define LISTED(list) hyphen_listed(list, sizeof list / sizeof *list, \
				   left, llen, right, rlen)

/* Whether w is a point of the compass, one the game has among its words. */
static int compass(const char *w, int len)
{
    static const char *const points[] = { "north", "south", "east", "west",
	"nord", "sud", "est", "ovest" };

    for (size_t i = 0; i < sizeof points / sizeof *points; i++)
	if ((int)strlen(points[i]) == len && word_known(points[i], len)
	    && lower_is(w, len, points[i]))
	    return 1;
    return 0;
}

/* What goes between the halves of a word broken with a hyphen at the row's
 * end, left "-" right: "" to join them, "-" to keep the hyphen, EM_DASH for
 * a dash. `compound` has 1 for a hyphen before left ("skull-and-"
 * "crossbones"), 2 for one after right. Listed words go as hyphen_joins and
 * the lists after it say; a word the game has with its hyphen within a row
 * elsewhere, and not whole, keeps it ("air-conditioning"); one of a
 * compound keeps its hyphen, unless the
 * game has the word whole or the right half is a short ending not a word
 * ("disgruntled-look-" "ing"), as do two
 * points of the compass ("south-east") and halves of which the second
 * starts with a capital after a small letter ("Shopping-Precinct").
 * Otherwise the hyphen goes if the game has the word whole ("drawbridge"),
 * and stays if both halves are its words of three letters or more
 * ("half-closed"); else it goes ("mira-culously"). */
static const char *hyphen_join(const char *left, int llen, const char *right,
			int rlen, int compound)
{
    char w[2 * WORD_MAX];

    if (LISTED(hyphen_joins))
	return "";
    if (LISTED(hyphen_dashes))
	return EM_DASH_STR;
    memcpy(w, left, llen);
    memcpy(w + llen, right, rlen);
    if (!compound && pair_in_row(left, llen, right, rlen)
	&& !word_known(w, llen + rlen))
	return "-";	/* the game has "air-conditioning" within a row */
    if (compound && rlen > 2 && word_known(w, llen + rlen))
	return "";	/* "dou-" "ble-agent" */
    if (compound == 1 && rlen > 2 && rlen <= 4 && !word_known(right, rlen))
	return "";	/* "disgruntled-look-" "ing" */
    if (compound == 2 && !word_known(left, llen))
	return "";	/* "dou-" "ble-agent" */
    if (compound || LISTED(hyphen_keeps) || llen + rlen >= WORD_MAX
	|| (compass(left, llen) && compass(right, rlen))
	|| (left[llen - 1] >= 'a' && left[llen - 1] <= 'z'
	    && right[0] >= 'A' && right[0] <= 'Z'))
	return "-";
    if (word_known(w, llen + rlen))
	return "";
    return llen > 2 && rlen > 2 && word_known(left, llen)
	&& word_known(right, rlen) ? "-" : "";
}

/* A hyphen that ends a row, as op_flush() and screen_print_prose() print it.
 * Both leave out a hyphen that starts the next row, and give what it says of
 * the two rows in `facts`. Two of these only one of them knows, and the other
 * prints as it did without:
 *
 *   - HYPHEN_DOUBLE is op_flush()'s: "OPTIONS--SEARCH-" "-WAIT" is a list
 *     of words with "--" between them;
 *   - HYPHEN_TO_GRAPHIC is screen_print_prose()'s: a letter drawn as a
 *     graphic comes next, not a dash. In the stream it is a dash.
 *
 * op_flush() settles first what a row of cells shows by itself: a hyphen
 * before padding, or before a line feed. */
const char *hyphen_at_row_end(const char *left, int llen, const char *right,
			      int rlen, unsigned facts)
{
    if (!rlen && (facts & HYPHEN_TWICE) && (facts & HYPHEN_AFTER))
	return EM_DASH_STR " -";	/* "out-" "---UM." */
    if (!rlen)			/* "ZX-" "-80"; "watch-" "11.45pm" */
	return facts & (HYPHEN_TWICE | HYPHEN_TO_GRAPHIC) ? "-" : EM_DASH_STR;
    if ((facts & HYPHEN_TWICE) && (facts & HYPHEN_DOUBLE))
	return "--";
    return hyphen_join(left, llen, right, rlen,
		       (int)(facts & (HYPHEN_BEFORE | HYPHEN_AFTER)));
}

/* A single letter that is no word in most languages. */
static int is_consonant(char ch, int len)
{
    return len == 1 && is_letter(ch) && !strchr("aeiouyAEIOUY", ch);
}

/* Whether the word that ends a row, left, and the letters that start the
 * next, right, are one word, with no space between them: `before` is the
 * character before left, `next` the one after right. They are if listed in
 * edge_words, and by what the game's own texts show (learn_words):
 *
 * - the game has the joined word whole within a row, and not both halves
 *   as words too ("in" "to" stays two). If it has one half, the other must
 *   be too short to be a word it only happens not to use elsewhere (three
 *   letters: "open" "ing", but not "drag" "on" for a game with a dragon),
 *   or the half it has must be a lone consonant ("picture" "s");
 * - or one half is a single small letter that the game nowhere has as a
 *   word of its own ("l" "id", "blade" "d").
 *
 * Not next to an accented letter, which is_letter() ends the halves at. */
int edge_joins(const char *left, int llen, const char *right, int rlen,
		      char before, char next)
{
    char w[2 * SCREEN_COLS_MAX];
    int lk, rk;

    if (edge_word(left, llen, right, rlen))
	return 1;
    if (!words || !rlen || is_word_char(before) || is_word_char(next)
	|| before == '\'' || before == '-')
	return 0;
    memcpy(w, left, llen);
    memcpy(w + llen, right, rlen);
    lk = word_in_row(left, llen) != 0;
    rk = word_in_row(right, rlen) != 0;
    if (word_in_row(w, llen + rlen) && !(lk && rk)
	&& (lk == rk || (lk ? rlen : llen) <= 3
	    || is_consonant(*left, llen) || is_consonant(*right, rlen)))
	return 1;
    if (llen == 1 && rlen > 1 && *left >= 'a' && *left <= 'z'
	&& *right >= 'a' && *right <= 'z' && !letter_alone[(uchar)*left])
	return 1;
    if (rlen == 1 && llen > 1 && *right >= 'a' && *right <= 'z'
	&& left[llen - 1] >= 'a' && left[llen - 1] <= 'z' && next != '\''
	&& !letter_alone[(uchar)*right])
	return 1;
    return 0;
}
