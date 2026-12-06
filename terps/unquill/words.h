/* words.h: the game's words, and where a word broken at a row's end
 * joins (words.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_WORDS_H
#define UNQUILL_WORDS_H

#include "unquill.h"

void learn_words(void);		/* the game's words, after loading */
void learn_ch(char ch);		/* a character probed, while learning them */

/* What goes between the halves of a word broken with a hyphen at the
 * row's end: "", "-" or an em dash; compound: 1 a hyphen before the left
 * half, 2 one after the right. */
const char *hyphen_join(const char *left, int llen, const char *right,
			int rlen, int compound);

/* Whether the first part of a word broken at the row's end, left, is
 * listed as such, and if right is given, right the rest of it. */
int edge_word(const char *left, int llen, const char *right, int rlen);

/* Whether the word that ends a row, left, and the letters that start the
 * next, right, are one word: `before` is the character before left,
 * `next` the one after right. */
int edge_joins(const char *left, int llen, const char *right, int rlen,
	       char before, char next);

#endif /* UNQUILL_WORDS_H */
