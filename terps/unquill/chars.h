/* chars.h: what a character is, for the display files and the words.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_CHARS_H
#define UNQUILL_CHARS_H

/* An em dash, for a hyphen at a row's end that is one: a byte no game's
 * text prints (its codes from 0x80 are graphics). */
#define EM_DASH 0x97
#define EM_DASH_STR "\x97"

/* Letters with a caron, which Latin-1 lacks (Eurorun is in Slovenian): they
 * take the codes of Latin-1 letters that accents.c makes of no glyph, Ð, Ø
 * and Þ, capital and small 0x20 apart like the rest. char_uni() gives the
 * letters they stand for. */
#define C_CARON 0xD0	/* Č; č is 0xF0 */
#define S_CARON 0xD8	/* Š; š is 0xF8 */
#define Z_CARON 0xDE	/* Ž; ž is 0xFE */

/* An ASCII letter. */
static inline int is_letter(char ch)
{
    return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
}

/* A letter of a word: an ASCII one, or an accented one (0xC0 up). */
static inline int is_word_char(char ch)
{
    return is_letter(ch) || (unsigned char)ch >= 0xC0;
}

/* Whether ch ends a sentence. */
static inline int ends_sentence(int ch)
{
    return ch == '.' || ch == '!' || ch == '?';
}

/* The row-join rule: whether the next row's first word, `word` columns
 * wide, and a space would have fitted in the `spare` columns a row ends
 * with, one being left over. If so, the row ended where the game wanted a
 * line to; if not, the row only ran out, and the text runs on. The padding
 * tracker (output.c), screen_print_prose (screen.c) and c64_row_wrap
 * (text.c) each add their own cases to it. */
static inline int word_would_fit(int word, int spare)
{
    return word + 2 <= spare;
}

/* An ASCII letter in lower case; any other character as it is. */
static inline int ascii_lower(char ch)
{
    return (ch >= 'A' && ch <= 'Z') ? ch + 32 : ch;
}

#endif /* UNQUILL_CHARS_H */
