/* output.c: printing a character (opch32, opgfx), the padding tracker
 * that turns a row padded with spaces into a line end, and probing what
 * a text would print.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include "unquill.h"
#include "display.h"

/* What opch32() last printed: a space, and how many line feeds in a row. */
int op_space = 0;
int op_linefeed = 0;

/* A text that starts at column 0 by xpos but goes on from text already on
 * the row: its leading space separates the two, so it is printed. Set by
 * oneitem(), cleared by the next character. */
int op_keep_space = 0;

/* While probing, opch32() and opgfx() print nothing and only note whether a
 * letter went by, and whether two graphics characters came one after the
 * other. */
static int probing = 0;
static int probe_letters = 0;
int probe_glyph_run = 0;
static int probe_last_glyph = 0;
int probe_set_in = 0;		/* its rows are set in (rows_set_in) */
static int probe_rows = 0;	/* rows of text */
static int probe_set_rows = 0;	/* those set in from both sides */
static int probe_chars = 0;	/* the columns from each row's first character to its last */
static int probe_row_lead = 0;	/* the row's spaces before its text */
static int probe_row_end = 0;	/* the column after its last character */

/* Whether a text of `text` rows, `set` of them set in from both sides (two
 * spaces or more before the text, which ends two columns or more before the
 * edge), is laid out as a page: two such rows or more, half the rows at
 * least, and the rows short, two thirds of the screen's columns on average
 * (`chars` in all). A paragraph centred row by row has long rows, and reads
 * better as running text (The Hollow's instructions). */
int rows_set_in(int text, int set, int chars)
{
    return set >= 2 && set * 2 >= text && chars * 3 <= text * SCREEN_COLS * 2;
}

/* A character at column `col` of the text probed, a line feed, or one that
 * takes a column: the rows are counted for rows_set_in(). */
static void probe_row(char ch, int col)
{
    if (ch != '\n' && ch != ' ')
    {
	if (!probe_row_end)
	    probe_row_lead = col;
	probe_row_end = col + 1;
    }
    if (ch == '\n' || col == SCREEN_COLS - 1)
    {
	if (probe_row_end)
	{
	    probe_rows++;
	    probe_chars += probe_row_end - probe_row_lead;
	    if (probe_row_lead >= 2 && probe_row_end <= SCREEN_COLS - 2)
		probe_set_rows++;
	}
	probe_row_end = probe_row_lead = 0;
    }
}

/* Run `print` on `n` printing nothing, with the output state as it was
 * afterwards, to see what it would print. */
void probe(void (*print)(uchar), uchar n)
{
    int x = xpos, space = op_space, linefeed = op_linefeed;
    int keep = op_keep_space;
    uchar attr = cap.attr;

    probing = 1;
    probe_letters = 0;
    probe_glyph_run = 0;
    probe_last_glyph = 0;
    probe_rows = probe_set_rows = probe_chars = 0;
    probe_row_end = probe_row_lead = 0;
    print(n);
    probe_row('\n', xpos);	/* its last row */
    probe_set_in = rows_set_in(probe_rows, probe_set_rows, probe_chars);
    probing = 0;
    xpos = x;
    op_space = space;
    op_linefeed = linefeed;
    op_keep_space = keep;
    cap.attr = attr;
}

/* Whether system message `n` has any letters. The Boggit's "press any key"
 * is cyan spaces and a flashing block graphic in the last column: a cursor
 * the Spectrum wiped when the key came, which here would stay in the story
 * as a stray block. Like Quengle, such a marker is left out; one with words
 * is printed. Only the Spectrum's text is probed: elsewhere this says
 * yes. */
int sysmess_has_letters(uchar n)
{
    if (arch != ARCH_SPECTRUM)
	return 1;
    probe(sysmess_text, n);
    return probe_letters;
}

/* --- Lines a description ends with spaces ------------------------------ *
 * A game may lay its text out by hand, padding a line out to the screen's
 * edge with spaces where it wants the next to start on a line of its own.
 * Blizzard Pass on the C64 lays out its introduction this way, and puts each
 * location's exits on a line of their own. While a description is captured,
 * such a row is noted, and the space it folds into in cap.text.buf becomes a line
 * end once the next row's first word is known: when the row ends a sentence,
 * or when that word and a space would have fitted in the padding with a
 * column to spare. Padding that only keeps a word whole leaves no room for
 * the next one, and a short word that only just fits is often a miscount:
 * The Big Sleaze's "a door led out" is padded with three spaces before "to
 * Velma's desk". The CPC's games pad every row by hand, as their runner does
 * not wrap words, and often a column or two short: Lords of Magic's "and
 * SOUTH" is padded with four spaces before "to a small stream". There only
 * a row that ends a sentence ends the line. It takes three spaces or more:
 * two are often only those after a full stop. A row of nothing but spaces
 * between text leaves a blank line. A row that is more than half full and
 * goes on with a word in lower case, not after a colon, goes on with the
 * sentence and doesn't end the line: most games pad a row before the word
 * that would have reached its end only roughly (Mindbender's "You are
 * wearing a uniform" / "and carry a coin", Kontrabant 2's "Sume su opasne,
 * hladne" / "i tamne..."). One less than half full is laid out by hand, as
 * Dodo and Damn's buttons are, a row each. */

static int pad_row_spaces = 0;	/* the current row's trailing spaces */
static int pad_row_text = 0;	/* whether it has anything else */
static char pad_row_last = 0;	/* its last character but a space */
static long pad_at = -1;	/* the space in cap.text.buf the noted row folded into */
static int pad_spaces = 0;	/* that row's padding */
static int pad_blank = 0;	/* a row of spaces after it */
static char pad_last = 0;	/* that row's last character but a space */
static int pad_word = 0;	/* the next word's length so far */
static char pad_first = 0;	/* its first character */

void pad_reset(void)
{
    pad_row_spaces = pad_row_text = 0;
    pad_at = -1;
}

/* The word after a noted row is known: end the line there, or not. */
static void pad_resolve(void)
{
    size_t at = (size_t)pad_at;

    pad_at = -1;
    if (at >= cap.text.len || cap.text.buf[at] != ' ')
	return;
    if (pad_last != '.' && pad_last != '!' && pad_last != '?')
    {
	if (!pad_blank && (pad_word + 2 > pad_spaces || arch == ARCH_CPC))
	    return;
	if (pad_last != ':' && pad_first >= 'a' && pad_first <= 'z'
	    && pad_spaces < SCREEN_COLS / 2)
	    return;	/* the sentence goes on */
    }
    cap.text.buf[at] = '\n';
    if (pad_blank)
    {
	sb_putc(&cap.text, '\n');	/* grow cap.text.buf by one, and open a gap at `at` */
	memmove(cap.text.buf + at + 1, cap.text.buf + at, cap.text.len - 1 - at);
    }
}

/* A character reached cap.text.buf's row at column `col`; `wrapped` if it filled
 * the row. */
static void pad_track(char ch, int col, int wrapped)
{
    if (!cap.on || ch == 8)
	return;
    if (ch == '\n')
    {
	pad_reset();		/* a line feed ends the line anyway */
	return;
    }
    if (col == 0)
	pad_row_spaces = pad_row_text = 0;
    if (pad_at >= 0)
    {
	if (ch != ' ')
	{
	    if (!pad_word++)
		pad_first = ch;
	}
	else if (pad_word)
	    pad_resolve();
    }
    if (ch == ' ')
	pad_row_spaces++;
    else
    {
	pad_row_spaces = 0;
	pad_row_text = 1;
	pad_row_last = ch;
    }
    if (!wrapped)
	return;
    if (!pad_row_text)
    {
	if (pad_at >= 0)
	    pad_blank = 1;
	else if (cap.text.len && cap.text.buf[cap.text.len - 1] == ' ')
	{
	    pad_at = (long)cap.text.len - 1;
	    pad_blank = 1;
	    pad_word = 0;
	}
    }
    else if (pad_row_spaces >= 3 && cap.text.len && cap.text.buf[cap.text.len - 1] == ' ')
    {
	pad_at = (long)cap.text.len - 1;
	pad_spaces = pad_row_spaces;
	pad_last = pad_row_last;
	pad_blank = 0;
	pad_word = 0;
    }
    pad_row_spaces = pad_row_text = 0;
}

/* With UNQUILL_RAWLOG set to a file's path, every character of the game's
 * text as the game prints it, before it is reflowed, goes to that file, a
 * line each: the column it is printed at (xpos) and the character's code
 * point. test/wrapcheck.py compares it with the transcript, to find what
 * the reflowing got wrong. */
static FILE *raw_log_file(void)
{
    static FILE *log;
    static int tried;

    if (!tried)
    {
	const char *path = getenv("UNQUILL_RAWLOG");

	tried = 1;
	if (path)
	    log = fopen(path, "w");
	if (log)
	    fprintf(log, "# %d %d\n", SCREEN_COLS, runner.wraps);
    }
    return log;
}

void raw_log(char ch)
{
    FILE *log = raw_log_file();

    if (log)
	fprintf(log, "%d %lu\n", xpos, (unsigned long)char_uni((uchar)ch));
}

/* Note in the log what became of the text since the last mark: "begin"
 * where a description's capture starts, "screen" if it was printed laid out
 * as the screen (row by row, not reflowed). */
void raw_log_mark(const char *what)
{
    FILE *log = raw_log_file();

    if (log)
	fprintf(log, "# %s\n", what);
}

/* Output a character of the game's text. The text is reflowed: repeated
 * spaces and line feeds are dropped, as is a space at the start of a line, but
 * xpos still counts the screen's columns, so that a line the Spectrum wrapped
 * ends in a space and the padding tracker sees each row. */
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

static char edge_left[SCREEN_COLS_MAX];	/* the word so far on the row */
static int edge_left_len = 0;
static char edge_word_end[SCREEN_COLS_MAX];	/* the one that ended it */
static int edge_word_end_len = 0;
static char edge_left_before = 0;	/* the character before edge_left */
static char edge_word_before = 0;	/* and before edge_word_end */
static char edge_held[32];	/* letters after the row's end, held back */
static int edge_held_len = 0;
static int edge_holding = 0;	/* holding them, the space undecided */
/* and a hyphen before them, undecided: 1 at the row's end, 2 a column
 * before it, if a space at the end comes next */
static int edge_hyphen = 0;
static int edge_compound = 0;	/* a hyphen came before the word too */
static char edge_next = 0;	/* what ended the letters held */
static int edge_swallowed = 0;	/* a hyphen starting the next row left out */
static int edge_spaces = 0;	/* spaces left out after the hyphen */
static int edge_double = 0;	/* "--" came before the word */

static int is_letter(char ch)
{
    return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
}

/* Whether left is the first part of a word listed, broken where the row
 * ends, and if right is given, right the rest of it. */
static int edge_word(const char *left, int llen, const char *right, int rlen)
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
 * and all, if the hyphen is within a row and so the word's own. */
#define WORDS_SLOTS 16384
#define WORD_MAX 40
static char (*words)[WORD_MAX];
static uchar *word_flags;	/* of each: W_ROW, W_EDGE */
#define W_ROW 1		/* seen whole within a row */
#define W_EDGE 2	/* seen across a row's end: perhaps two words */
static uchar letter_alone[256];	/* letters seen as words of their own */
static int learning = 0;
static char learn_word[WORD_MAX];
static int learn_len = 0, learn_hyphen = 0;
static int learn_trail = 0;	/* the last character was a hyphen after it */
static int learn_fragment = 0;	/* it follows "word- ": "CON- " "CLUSA" */
static int learn_edge = 0;	/* it runs across a row's end */
static int learn_dash = -1;	/* where its one hyphen is; -2 for more */
static int learn_run = 0;	/* letters since the last character not one */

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

	if (!words[i][0]
	    || ((int)strlen(words[i]) == len && !memcmp(words[i], w, len)))
	    return i;
    }
    return -1;
}

static int lower(char ch)
{
    return (ch >= 'A' && ch <= 'Z') ? ch + 32 : ch;
}

/* The flags of the word, in any case, if the game has it. */
static int word_flag(const char *w, int len)
{
    char low[WORD_MAX];
    int i;

    if (!words || len <= 0 || len >= WORD_MAX)
	return 0;
    for (i = 0; i < len; i++)
	low[i] = (char)lower(w[i]);
    i = word_slot(low, len);
    return i >= 0 && words[i][0] ? word_flags[i] : 0;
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

static int is_word_char(char ch)
{
    return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z')
	|| (uchar)ch >= 0xC0;
}

/* The word learned so far is done. */
static void learn_end(void)
{
    int i;

    if (learn_len && !learn_hyphen && !learn_fragment && learn_len < WORD_MAX
	&& (i = word_slot(learn_word, learn_len)) >= 0)
    {
	memcpy(words[i], learn_word, learn_len);
	words[i][learn_len] = 0;
	word_flags[i] |= learn_edge ? W_EDGE : W_ROW;
    }
    else if (learn_dash > 0 && learn_dash < learn_len && !learn_edge
	     && !learn_fragment && learn_len + 1 < WORD_MAX)
    {
	/* "left-right" within a row */
	char pair[WORD_MAX];

	memcpy(pair, learn_word, learn_dash);
	pair[learn_dash] = '-';
	memcpy(pair + learn_dash + 1, learn_word + learn_dash,
	       learn_len - learn_dash);
	if ((i = word_slot(pair, learn_len + 1)) >= 0)
	{
	    memcpy(words[i], pair, learn_len + 1);
	    words[i][learn_len + 1] = 0;
	    word_flags[i] |= W_ROW;
	}
    }
    if (learn_len)
	learn_fragment = 0;
    learn_len = learn_hyphen = learn_edge = 0;
    learn_dash = -1;
}

/* A character of a text being learned, while probing. */
static void learn_ch(char ch)
{
    int fragment = learn_trail && ch == ' ';

    if (ch == 8)
	return;
    learn_trail = ch == '-' && learn_len;
    if (is_word_char(ch))
	learn_run++;
    else
    {
	if (learn_run == 1)
	    letter_alone[(uchar)learn_word[learn_len - 1]] = 1;
	learn_run = 0;
    }
    if (is_word_char(ch))
    {
	if (learn_len && xpos == 0)
	    learn_edge = 1;
	if (learn_len < WORD_MAX - 1)
	    learn_word[learn_len++] = (char)lower(ch);
	else
	    learn_hyphen = 1;	/* too long: left out */
    }
    else if (ch == '-' && learn_len)
    {
	learn_dash = learn_hyphen ? -2 : learn_len;
	learn_hyphen = 1;
    }
    else
	learn_end();
    if (fragment)
	learn_fragment = 1;
}

static void learn_done(void)
{
    if (learn_run == 1 && learn_len)
	letter_alone[(uchar)learn_word[learn_len - 1]] = 1;
    learn_run = 0;
    learn_end();
    learn_trail = learn_fragment = 0;
}

static void learn_loc(uchar n) { oneitem(loctab, n); learn_done(); }
static void learn_msg(uchar n) { oneitem(msgtab, n); learn_done(); }
static void learn_obj(uchar n) { oneitem(objtab, n); learn_done(); }
static void learn_sys(uchar n) { sysmess_text(n); learn_done(); }

/* Learn the words of the game's locations, messages, objects and (in a
 * later game, which says how many there are) system messages. */
void learn_words(void)
{
    if (!words && !(words = calloc(WORDS_SLOTS, WORD_MAX)))
	return;
    if (!word_flags && !(word_flags = calloc(WORDS_SLOTS, 1)))
    {
	free(words);
	words = NULL;
	return;
    }
    memset(words, 0, (size_t)WORDS_SLOTS * WORD_MAX);
    memset(word_flags, 0, WORDS_SLOTS);
    memset(letter_alone, 0, sizeof letter_alone);
    learning = 1;
    for (int n = 0; n < nloc; n++)
	probe(learn_loc, (uchar)n);
    for (int n = 0; n < nmsg; n++)
	probe(learn_msg, (uchar)n);
    for (int n = 0; n < nobj; n++)
	probe(learn_obj, (uchar)n);
    for (int n = 0; dbver && n < nsys; n++)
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
    "knobs|made", "ledge|masonry", "love|sorry", "marshons|small",
    "panel|unfortunately", "places|but", "ready|whereupon", "road|being",
    "ship|eastwards", "then|abracadabra", "zodiac|for",
};
static const char *const hyphen_keeps[] = {	/* "left-right" */
    "*|coloured", "*|covered", "*|faced", "*|haired", "*|headed", "*|hearted",
    "*|legged", "*|like", "*|lookin", "*|looking", "*|made", "*|shaped",
    "*|sized", "*|soaked", "*|staffed", "*|strewn", "air|lock",
    "audio|visual", "barbed|wire", "bin|men", "bird|song", "black|topped",
    "blood|filled", "bluish|white", "breath|taking", "brief|case",
    "burnt|out", "bye|bye", "cheap|skate", "dimly|lit", "double|doors",
    "elf|boy", "ever|bungling", "fast|moving", "floor|board", "force|field",
    "four|poster", "free|ware", "full|blown", "full|scale", "half|*",
    "hand|lettered", "hay|fever", "high|tail", "ill|gotten", "jerry|built",
    "key|pad", "life|size", "market|place", "middle|distance", "moon|wind",
    "much|used", "never|ending", "night|club", "oft|trodden", "potato|head",
    "pressure|mat", "prize|winning", "prop|forward", "ram|load",
    "reception|room", "rock|face", "seed|stocks", "self|*", "self|lighting",
    "service|stations", "slow|moving", "snow|plough", "stair|well",
    "store|yard", "stream|bed", "three|legged", "touch|sensitive",
    "treasure|hunter", "tumble|down", "two|pit", "water|gasping",
    "water|hole", "well|*", "whole|wheat", "window|sill", "wing|tip",
    "wooden|backed", "work|weary",
};

static int hyphen_listed(const char *const *list, size_t n,
			 const char *left, int llen, const char *right, int rlen)
{
    for (size_t i = 0; i < n; i++)
    {
	const char *w = list[i], *bar = strchr(w, '|');
	int wl = (int)(bar - w), wr = (int)strlen(bar + 1), k;

	if (!(wl == 1 && *w == '*'))
	{
	    if (wl != llen)
		continue;
	    for (k = 0; k < llen && lower(left[k]) == w[k]; k++)
		;
	    if (k < llen)
		continue;
	}
	if (!(wr == 1 && bar[1] == '*'))
	{
	    if (wr != rlen)
		continue;
	    for (k = 0; k < rlen && lower(right[k]) == bar[1 + k]; k++)
		;
	    if (k < rlen)
		continue;
	}
	return 1;
    }
    return 0;
}

#define LISTED(list) hyphen_listed(list, sizeof list / sizeof *list, \
				   left, llen, right, rlen)

static int compass(const char *w, int len)
{
    static const char *const points[] = { "north", "south", "east", "west",
	"nord", "sud", "est", "ovest" };

    for (size_t i = 0; i < sizeof points / sizeof *points; i++)
	if ((int)strlen(points[i]) == len && word_known(points[i], len))
	{
	    int k;

	    for (k = 0; k < len && lower(w[k]) == points[i][k]; k++)
		;
	    if (k == len)
		return 1;
	}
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
const char *hyphen_join(const char *left, int llen, const char *right,
			int rlen, int compound)
{
    char w[2 * WORD_MAX];

    if (LISTED(hyphen_joins))
	return "";
    if (LISTED(hyphen_dashes))
	return "\x97";	/* EM_DASH */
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
static int edge_joins(const char *left, int llen, const char *right, int rlen,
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

/* A space printed outside a captured description, held back until the
 * next character: a backspace and a letter may take it back (opch32). */
static int op_space_held = 0;

/* Print what was held back: a space; or the space at the row's end, unless
 * the letters after it finish the word listed, and then the letters. */
void op_flush(void)
{
    if (op_space_held)
    {
	op_space_held = 0;
	put_ch(' ');
    }
    if (!edge_holding)
	return;
    edge_holding = 0;
    if (edge_hyphen)
    {
	if (edge_hyphen == 2)
	    put_ch('-');	/* not at the row's end after all */
	else if (!edge_held_len && edge_swallowed && edge_next == '-')
	    put_ch(EM_DASH), put_ch(' '), put_ch('-');	/* "out-" "---UM." */
	else if (!edge_held_len && edge_swallowed)
	    put_ch('-');	/* Bimbles's "ZX-" "-80" */
	else if (!edge_held_len && (!edge_next || edge_next == '\n'))
	    put_ch('-'), put_ch(' ');	/* the line's end: Moron's "-U-D-" */
	else if (!edge_held_len)
	    put_ch(EM_DASH);	/* a dash: "watch-" "11.45pm" */
	else if (edge_swallowed && edge_double)
	    put_ch('-'), put_ch('-');	/* "OPTIONS--SEARCH-" "-WAIT" */
	else
	    for (const char *j = hyphen_join(edge_word_end, edge_word_end_len,
					     edge_held, edge_held_len,
					     edge_compound | (edge_next == '-') << 1);
		 *j; j++)
		put_ch(*j);
	edge_swallowed = 0;
	edge_spaces = 0;
	edge_hyphen = 0;
    }
    else if (!edge_joins(edge_word_end, edge_word_end_len, edge_held,
			 edge_held_len, edge_word_before, edge_next))
	put_ch(' ');
    edge_next = 0;
    for (int i = 0; i < edge_held_len; i++)
	put_ch(edge_held[i]);
    edge_held_len = 0;
}

static void op_put(char ch)
{
    if (edge_holding)
	edge_held[edge_held_len++] = ch;
    else if (ch == ' ' && !cap.on)
    {
	op_flush();
	op_space_held = 1;
    }
    else
	put_ch(ch);
}

/* The last two characters opch32() was given, for a backspace. */
static char op_prev = 0, op_prev2 = 0, op_prev3 = 0;
static int op_back_over_space = 0;

/* The letters of the word opch32() is printing, across rows. */
static char op_word[SCREEN_COLS_MAX];
static int op_word_len = 0;
static int op_word_compound = 0;	/* after a hyphen: "skull-and" */
static int op_word_double = 0;	/* after "--" */

void opch32(char ch)
{
    int space = op_space;
    int linefeed = op_linefeed;
    int col = xpos;
    int hyphen_edge, swallow;

    if (probing)
    {
	/* the columns are counted, to know where the rows end */
	if (learning)
	    learn_ch(ch);
	if (ch != 8)
	    probe_row(ch, xpos);
	if (ch == '\n')
	    xpos = 0;
	else if (ch == 8)
	    xpos -= xpos > 0;
	else
	    xpos = (xpos + 1) % SCREEN_COLS;
	if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z')
	    || (uchar)ch >= 0xC0)
	    probe_letters = 1;
	probe_last_glyph = 0;
	return;
    }
    if (cap.on)
	sb_putc(&cap.raw, ch);
    part_text(ch);
    raw_log(ch);
    /* A word broken with a hyphen at the row's end ("draw-" "bridge"), or
     * a column before it with a space after it (L'occhio del condor's
     * "CON- " "CLUSA"): the hyphen is held back with the letters after it
     * (edge_hyphen), and a hyphen that starts the next row as well
     * ("majest-" "-ically") is left out, as are that space and spaces
     * that start the next row (Regno di Ghorr's "appiso- " "  lato"), or
     * fill it (Tower of Despair's "Sun-", a blank row, "Steel"). */
    swallow = edge_hyphen && !edge_held_len
	&& ((edge_hyphen == 1 && xpos == 0 && ch == '-')
	    || (edge_hyphen == 1 && ch == ' ' && edge_spaces < SCREEN_COLS)
	    || (edge_hyphen == 2 && xpos == SCREEN_COLS - 1 && ch == ' '));
    if (swallow && edge_hyphen == 1 && ch == '-')
	edge_swallowed = 1;
    if (swallow && ch == ' ')
	edge_spaces++;
    if (swallow && edge_hyphen == 2)
	edge_hyphen = 1;
    if (edge_holding && !swallow
	&& (!(edge_hyphen ? is_word_char(ch) : is_letter(ch))
			 || edge_held_len == (int)sizeof edge_held))
    {
	edge_next = ch;
	op_flush();
    }
    hyphen_edge = ch == '-' && op_word_len && !runner.wraps && !edge_holding
	&& (xpos == SCREEN_COLS - 1 || xpos == SCREEN_COLS - 2);
    if (hyphen_edge)
    {
	memcpy(edge_word_end, op_word, op_word_len);
	edge_word_end_len = op_word_len;
	edge_hyphen = xpos == SCREEN_COLS - 1 ? 1 : 2;
	edge_compound = op_word_compound;
	edge_double = op_word_double;
	edge_holding = 1;	/* until the next row's word ends */
    }

    /* A backspace after a word and one space, then a character that isn't
     * a space: on the screen that character overwrites the space. Muren's
     * runner prints "J \bag kan \xe4ven se:" (translated from the "I \b can
     * also see" of others, where the space comes back). Outside a captured
     * description the space is still held back (op_put). */
    if (op_back_over_space && ch != ' ' && ch != '\n' && ch != 8)
    {
	if (op_space_held)
	{
	    op_space_held = 0;
	    space = 0;
	}
	else if (cap.on && !edge_holding && cap.text.len
		 && cap.text.buf[cap.text.len - 1] == ' '
		 && pad_at != (long)cap.text.len - 1)
	{
	    cap.text.len--;
	    space = 0;
	}
    }
    op_back_over_space = ch == 8 && op_prev == ' ' && op_prev2 != ' '
	&& op_prev2 != '\n' && op_prev2 != 0;
    op_prev3 = op_prev2;
    op_prev2 = op_prev;
    op_prev = ch;

    /* inhibit multiple spaces and linefeeds and spaces at the beginning of a
     * line. A backspace only moves the cursor left, onto a character the
     * next one overwrites: the space in the early games' "I \b can also
     * see", or the colon Bajke's runner prints after the day; here, where
     * nothing printed can be taken back, it prints nothing. */
    if (!(space && ch == ' ') && !(linefeed && ch == '\n')
	&& !(xpos == 0 && ch == ' ' && !op_keep_space
	     && (!runner.wraps || linefeed))
	&& !hyphen_edge && !swallow && ch != 8)
	op_put(ch);
    op_keep_space = 0;
    if (is_word_char(ch) && !op_word_len)
    {
	op_word_compound = op_prev2 == '-';
	op_word_double = op_prev2 == '-' && op_prev3 == '-';
    }
    if (is_word_char(ch) && op_word_len < SCREEN_COLS_MAX)
	op_word[op_word_len++] = ch;
    else if (ch != 8)
	op_word_len = 0;

    /* the word so far on the row, for the row's end */
    if (!is_letter(ch) || xpos == 0)
    {
	edge_left_len = 0;
	edge_left_before = is_letter(ch) ? op_prev2 : ch;
    }
    if (is_letter(ch) && edge_left_len < SCREEN_COLS_MAX)
	edge_left[edge_left_len++] = ch;

    /* count spaces; a backspace leaves the count alone */
    if (ch == ' ')
	space = 1;
    else if (ch != 8)
	space = 0;

    if (ch == '\n')
    {
	if (linefeed == 0)
	    put_ch('\n'); // an extra paragraph breaking space
	if (linefeed == 5)
	    put_ch('\n'); // a clear screen really ... just add some more space
	linefeed ++;
	xpos = 0;
    }

    else if (ch == 8)
    {
	if (xpos)
	    xpos--;
    }

    /* autowrap ... in the original output  */
    else if (xpos == SCREEN_COLS - 1)
    {
	/* ended line directly after a word, so we need an extra space,
	 * unless the runner would have moved the word down whole: then
	 * the row's end says nothing, as the text was not laid out
	 * for it */
	if (hyphen_edge)
	    ;			/* held back, with what comes next */
	else if (!space && !runner.wraps)
	{
	    if (is_letter(ch) && (!edge_holding
		    || edge_word(edge_left, edge_left_len, NULL, 0)))
	    {
		memcpy(edge_word_end, edge_left, edge_left_len);
		edge_word_end_len = edge_left_len;
		edge_word_before = edge_left_before;
		edge_holding = 1;	/* until the word ends */
	    }
	    else
		put_ch(' ');
	}
	xpos = 0;
	pad_track(ch, col, !runner.wraps);
	col = -1;
    }

    else
    {
	linefeed = 0;
	xpos++;
    }
    if (col >= 0)
	pad_track(ch, col, 0);
    op_space = space;
    op_linefeed = linefeed;
}

/* The rest of the row, as padding. To probe(), graphics on either side of
 * it still come one after the other: the rows of a frame, each ended so
 * (Sub Sunk's last message on the CPC). */
void op_pad_row(void)
{
    int last = probe_last_glyph;

    while (xpos)
	opch32(' ');
    if (probing)
	probe_last_glyph = last;
}

/* Output a graphics character: one of the Spectrum ROM's block graphics
 * (128-143), a user-defined graphic (144-164), or one of the C64's, drawn
 * inline as a picture of its 8x8 glyph where pictures can go, else as a
 * character (glyph_ascii). It takes a column as any
 * character does. */
void opgfx(uchar ch)
{
    uchar letter = glyph_letter(ch);

    if (letter)
    {
	opch32((char)letter);	/* an accented letter, as text */
	return;
    }
    if (probing)
    {
	if (glyph_drawable(ch))
	{
	    if (probe_last_glyph)
		probe_glyph_run = 1;
	    probe_last_glyph = 1;
	}
	probe_row('#', xpos);
	xpos = (xpos + 1) % SCREEN_COLS;
	return;
    }
    if (edge_holding)
	edge_next = 1;	/* not the line's end: a hyphen held is a dash */
    if (!cap.on)
	screen_flush();
    if (cap.on && glyph_drawable(ch))
    {
	sb_putc(&cap.text, CAP_GLYPH);
	sb_putc(&cap.text, (char)ch);
	sb_putc(&cap.raw, CAP_GLYPH);
	sb_putc(&cap.raw, (char)ch);
	cap.glyphs = 1;
    }
    else if (cap.on || !draw_glyph(ch))
    {
	opch32(glyph_ascii(ch));
	return;
    }
    op_space = 0;
    op_linefeed = 0;
    if (xpos == SCREEN_COLS - 1)
    {
	put_ch(' ');	/* the line wraps here, as opch32() does it */
	xpos = 0;
    }
    else
	xpos++;
}
