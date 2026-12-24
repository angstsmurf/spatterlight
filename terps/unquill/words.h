/* words.h: the game's words, and where a word broken at a row's end
 * joins (words.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_WORDS_H
#define UNQUILL_WORDS_H

#include "unquill.h"

void learn_words(void);		/* the game's words, after loading */
void learn_ch(char ch);		/* a character probed, while learning them */

/* What goes for a hyphen at a row's end: `left`, the letters before it,
 * `right`, those the next row goes on with, if any, and what else is known
 * of the two rows. */
enum {
    HYPHEN_BEFORE = 1,		/* another comes before left */
    HYPHEN_AFTER = 2,		/* another comes after right */
    HYPHEN_TWICE = 4,		/* one starts the next row as well, left out
				 * of right */
    HYPHEN_DOUBLE = 8,		/* "--" comes before left */
    HYPHEN_TO_GRAPHIC = 16	/* the next row goes on with a graphic */
};
const char *hyphen_at_row_end(const char *left, int llen, const char *right,
			      int rlen, unsigned facts);

/* Whether the first part of a word broken at the row's end, left, is
 * listed as such, and if right is given, right the rest of it. */
int edge_word(const char *left, int llen, const char *right, int rlen);

/* Whether the word that ends a row, left, and the letters that start the
 * next, right, are one word: `before` is the character before left,
 * `next` the one after right. */
int edge_joins(const char *left, int llen, const char *right, int rlen,
	       char before, char next);

#endif /* UNQUILL_WORDS_H */
