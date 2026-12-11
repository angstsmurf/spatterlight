/* vi: set ts=2 shiftwidth=2 expandtab:
 *
 * Copyright (C) 2002-2006  Simon Baldwin, simon_baldwin@yahoo.com
 * Mac portions Copyright (C) 2002  Ben Hines
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of version 2 of the GNU General Public License
 * as published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301
 * USA
 */

/*
 * os_glk_charset.c -- Code page 437 to Unicode and ISO 8859 Latin-1.
 *
 * Text for the screen goes out as Unicode (gagt_cp_to_uni).  The Latin-1
 * values in the same table are used where bytes are needed: the transcript
 * file (gagt_cp_to_iso) and typed input, which is mapped back to code page
 * 437 before the game sees it (gagt_iso_to_cp).
 */

#include "os_glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Code page 437 to ISO 8859 Latin-1 translations                     */
/*---------------------------------------------------------------------*/

/*
 * AGiliTy uses IBM code page 437 characters, and Glk works in ISO 8859
 * Latin-1.  There's some good news, in that a number of the characters,
 * especially international ones, in these two sets are the same.  The bad
 * news is that, for codes above 127 (that is, beyond 7-bit ASCII), or for
 * codes below 32, they live in different places.  So, here is a table of
 * conversions for codes not equivalent to 7-bit ASCII, and a pair of
 * conversion routines.
 *
 * Note that some code page 437 characters don't have ISO 8859 Latin-1
 * equivalents.  Predominantly, these are the box-drawing characters, which
 * is a pity, because these are the ones that are used the most.  Anyway,
 * in these cases, the table substitutes an approximated base ASCII char-
 * acter in its place.
 *
 * Screen text goes out as Unicode, from the same table.  gagt_cp_to_uni()
 * uses the Unicode values of the high characters only, and passes everything
 * under 0x80 through unchanged; the low characters' Unicode values are here
 * for reference.  The Latin-1 conversions map both.
 */
typedef const struct
{
  const unsigned char cp437;      /* Code page 437 character. */
  const glui32 unicode;           /* Unicode code point. */
  const unsigned char iso8859_1;  /* ISO 8859 Latin-1 character. */
} gagt_char_t;

static gagt_char_t gagt_char_table[] = {
  /*
   * Low characters -- those below 0x20.   These are the really odd code
   * page 437 characters, rarely used by AGT games.  Low characters are
   * omitted from the reverse lookup, and participate only in the forwards
   * lookup from code page 437 to ISO 8859 Latin-1.
   */
  {0x01, 0x263a,  '@'},  /* White smiling face */
  {0x02, 0x263b,  '@'},  /* Black smiling face */
  {0x03, 0x2665,  '?'},  /* Black heart suit */
  {0x04, 0x2666,  '?'},  /* Black diamond suit */
  {0x05, 0x2663,  '?'},  /* Black club suit */
  {0x06, 0x2660,  '?'},  /* Black spade suit */
  {0x07, 0x2022, 0xb7},  /* Bullet */
  {0x08, 0x25d8, 0xb7},  /* Inverse bullet */
  {0x09, 0x25e6, 0xb7},  /* White bullet */
  {0x0a, 0x25d9, 0xb7},  /* Inverse white circle */
  {0x0b, 0x2642,  '?'},  /* Male sign */
  {0x0c, 0x2640,  '?'},  /* Female sign */
  {0x0d, 0x266a,  '?'},  /* Eighth note */
  {0x0e, 0x266b,  '?'},  /* Beamed eighth notes */
  {0x0f, 0x263c, 0xa4},  /* White sun with rays */
  {0x10, 0x25b6,  '>'},  /* Black right-pointing triangle */
  {0x11, 0x25c0,  '<'},  /* Black left-pointing triangle */
  {0x12, 0x2195, 0xa6},  /* Up down arrow */
  {0x13, 0x203c,  '!'},  /* Double exclamation mark */
  {0x14, 0x00b6, 0xb6},  /* Pilcrow sign */
  {0x15, 0x00a7, 0xa7},  /* Section sign */
  {0x16, 0x25ac,  '#'},  /* Black rectangle */
  {0x17, 0x21a8, 0xa6},  /* Up down arrow with base */
  {0x18, 0x2191,  '^'},  /* Upwards arrow */
  {0x19, 0x2193,  'v'},  /* Downwards arrow */
  {0x1a, 0x2192,  '>'},  /* Rightwards arrow */
  {0x1b, 0x2190,  '<'},  /* Leftwards arrow */
  {0x1c, 0x2310,  '?'},  /* Reversed not sign */
  {0x1d, 0x2194,  '-'},  /* Left right arrow */
  {0x1e, 0x25b2,  '^'},  /* Black up-pointing triangle */
  {0x1f, 0x25bc,  'v'},  /* Black down-pointing triangle */

  /*
   * High characters -- those above 0x7f.  These are more often used by AGT
   * games, particularly for box drawing.
   */
  {0x80, 0x00c7, 0xc7},  /* Latin capital letter c with cedilla */
  {0x81, 0x00fc, 0xfc},  /* Latin small letter u with diaeresis */
  {0x82, 0x00e9, 0xe9},  /* Latin small letter e with acute */
  {0x83, 0x00e2, 0xe2},  /* Latin small letter a with circumflex */
  {0x84, 0x00e4, 0xe4},  /* Latin small letter a with diaeresis */
  {0x85, 0x00e0, 0xe0},  /* Latin small letter a with grave */
  {0x86, 0x00e5, 0xe5},  /* Latin small letter a with ring above */
  {0x87, 0x00e7, 0xe7},  /* Latin small letter c with cedilla */
  {0x88, 0x00ea, 0xea},  /* Latin small letter e with circumflex */
  {0x89, 0x00eb, 0xeb},  /* Latin small letter e with diaeresis */
  {0x8a, 0x00e8, 0xe8},  /* Latin small letter e with grave */
  {0x8b, 0x00ef, 0xef},  /* Latin small letter i with diaeresis */
  {0x8c, 0x00ee, 0xee},  /* Latin small letter i with circumflex */
  {0x8d, 0x00ec, 0xec},  /* Latin small letter i with grave */
  {0x8e, 0x00c4, 0xc4},  /* Latin capital letter a with diaeresis */
  {0x8f, 0x00c5, 0xc5},  /* Latin capital letter a with ring above */
  {0x90, 0x00c9, 0xc9},  /* Latin capital letter e with acute */
  {0x91, 0x00e6, 0xe6},  /* Latin small ligature ae */
  {0x92, 0x00c6, 0xc6},  /* Latin capital ligature ae */
  {0x93, 0x00f4, 0xf4},  /* Latin small letter o with circumflex */
  {0x94, 0x00f6, 0xf6},  /* Latin small letter o with diaeresis */
  {0x95, 0x00f2, 0xf2},  /* Latin small letter o with grave */
  {0x96, 0x00fb, 0xfb},  /* Latin small letter u with circumflex */
  {0x97, 0x00f9, 0xf9},  /* Latin small letter u with grave */
  {0x98, 0x00ff, 0xff},  /* Latin small letter y with diaeresis */
  {0x99, 0x00d6, 0xd6},  /* Latin capital letter o with diaeresis */
  {0x9a, 0x00dc, 0xdc},  /* Latin capital letter u with diaeresis */
  {0x9b, 0x00a2, 0xa2},  /* Cent sign */
  {0x9c, 0x00a3, 0xa3},  /* Pound sign */
  {0x9d, 0x00a5, 0xa5},  /* Yen sign */
  {0x9e, 0x20a7,  'p'},  /* Peseta sign */
  {0x9f, 0x0192,  'f'},  /* Latin small letter f with hook */
  {0xa0, 0x00e1, 0xe1},  /* Latin small letter a with acute */
  {0xa1, 0x00ed, 0xed},  /* Latin small letter i with acute */
  {0xa2, 0x00f3, 0xf3},  /* Latin small letter o with acute */
  {0xa3, 0x00fa, 0xfa},  /* Latin small letter u with acute */
  {0xa4, 0x00f1, 0xf1},  /* Latin small letter n with tilde */
  {0xa5, 0x00d1, 0xd1},  /* Latin capital letter n with tilde */
  {0xa6, 0x00aa, 0xaa},  /* Feminine ordinal indicator */
  {0xa7, 0x00ba, 0xba},  /* Masculine ordinal indicator */
  {0xa8, 0x00bf, 0xbf},  /* Inverted question mark */
  {0xa9, 0x2310,  '.'},  /* Reversed not sign */
  {0xaa, 0x00ac, 0xac},  /* Not sign */
  {0xab, 0x00bd, 0xbd},  /* Vulgar fraction one half */
  {0xac, 0x00bc, 0xbc},  /* Vulgar fraction one quarter */
  {0xad, 0x00a1, 0xa1},  /* Inverted exclamation mark */
  {0xae, 0x00ab, 0xab},  /* Left-pointing double angle quotation mark */
  {0xaf, 0x00bb, 0xbb},  /* Right-pointing double angle quotation mark */
  {0xb0, 0x2591,  '#'},  /* Light shade */
  {0xb1, 0x2592,  '#'},  /* Medium shade */
  {0xb2, 0x2593,  '#'},  /* Dark shade */
  {0xb3, 0x2502,  '|'},  /* Box light vertical */
  {0xb4, 0x2524,  '+'},  /* Box light vertical and left */
  {0xb5, 0x2561,  '+'},  /* Box vertical single and left double */
  {0xb6, 0x2562,  '|'},  /* Box vertical double and left single */
  {0xb7, 0x2556,  '+'},  /* Box down double and left single */
  {0xb8, 0x2555,  '+'},  /* Box down single and left double */
  {0xb9, 0x2563,  '+'},  /* Box double vertical and left */
  {0xba, 0x2551,  '|'},  /* Box double vertical */
  {0xbb, 0x2557, '\\'},  /* Box double down and left */
  {0xbc, 0x255d,  '/'},  /* Box double up and left */
  {0xbd, 0x255c,  '+'},  /* Box up double and left single */
  {0xbe, 0x255b,  '+'},  /* Box up single and left double */
  {0xbf, 0x2510, '\\'},  /* Box light down and left */
  {0xc0, 0x2514, '\\'},  /* Box light up and right */
  {0xc1, 0x2534,  '+'},  /* Box light up and horizontal */
  {0xc2, 0x252c,  '+'},  /* Box light down and horizontal */
  {0xc3, 0x251c,  '+'},  /* Box light vertical and right */
  {0xc4, 0x2500,  '-'},  /* Box light horizontal */
  {0xc5, 0x253c,  '+'},  /* Box light vertical and horizontal */
  {0xc6, 0x255e,  '|'},  /* Box vertical single and right double */
  {0xc7, 0x255f,  '|'},  /* Box vertical double and right single */
  {0xc8, 0x255a, '\\'},  /* Box double up and right */
  {0xc9, 0x2554,  '/'},  /* Box double down and right */
  {0xca, 0x2569,  '+'},  /* Box double up and horizontal */
  {0xcb, 0x2566,  '+'},  /* Box double down and horizontal */
  {0xcc, 0x2560,  '+'},  /* Box double vertical and right */
  {0xcd, 0x2550,  '='},  /* Box double horizontal */
  {0xce, 0x256c,  '+'},  /* Box double vertical and horizontal */
  {0xcf, 0x2567,  '='},  /* Box up single and horizontal double */
  {0xd0, 0x2568,  '+'},  /* Box up double and horizontal single */
  {0xd1, 0x2564,  '='},  /* Box down single and horizontal double */
  {0xd2, 0x2565,  '+'},  /* Box down double and horizontal single */
  {0xd3, 0x2559,  '+'},  /* Box up double and right single */
  {0xd4, 0x2558,  '+'},  /* Box up single and right double */
  {0xd5, 0x2552,  '+'},  /* Box down single and right double */
  {0xd6, 0x2553,  '+'},  /* Box down double and right single */
  {0xd7, 0x256b,  '+'},  /* Box vertical double and horizontal single */
  {0xd8, 0x256a,  '+'},  /* Box vertical single and horizontal double */
  {0xd9, 0x2518,  '/'},  /* Box light up and left */
  {0xda, 0x250c,  '/'},  /* Box light down and right */
  {0xdb, 0x2588,  '@'},  /* Full block */
  {0xdc, 0x2584,  '@'},  /* Lower half block */
  {0xdd, 0x258c,  '@'},  /* Left half block */
  {0xde, 0x2590,  '@'},  /* Right half block */
  {0xdf, 0x2580,  '@'},  /* Upper half block */
  {0xe0, 0x03b1,  'a'},  /* Greek small letter alpha */
  {0xe1, 0x00df, 0xdf},  /* Latin small letter sharp s */
  {0xe2, 0x0393,  'G'},  /* Greek capital letter gamma */
  {0xe3, 0x03c0,  'p'},  /* Greek small letter pi */
  {0xe4, 0x03a3,  'S'},  /* Greek capital letter sigma */
  {0xe5, 0x03c3,  's'},  /* Greek small letter sigma */
  {0xe6, 0x00b5, 0xb5},  /* Micro sign */
  {0xe7, 0x03c4,  't'},  /* Greek small letter tau */
  {0xe8, 0x03a6,  'F'},  /* Greek capital letter phi */
  {0xe9, 0x0398,  'T'},  /* Greek capital letter theta */
  {0xea, 0x03a9,  'O'},  /* Greek capital letter omega */
  {0xeb, 0x03b4,  'd'},  /* Greek small letter delta */
  {0xec, 0x221e,  '.'},  /* Infinity */
  {0xed, 0x03c6,  'f'},  /* Greek small letter phi */
  {0xee, 0x03b5,  'e'},  /* Greek small letter epsilon */
  {0xef, 0x2229,  '^'},  /* Intersection */
  {0xf0, 0x2261,  '='},  /* Identical to */
  {0xf1, 0x00b1, 0xb1},  /* Plus-minus sign */
  {0xf2, 0x2265,  '>'},  /* Greater-than or equal to */
  {0xf3, 0x2264,  '<'},  /* Less-than or equal to */
  {0xf4, 0x2320,  'f'},  /* Top half integral */
  {0xf5, 0x2321,  'j'},  /* Bottom half integral */
  {0xf6, 0x00f7, 0xf7},  /* Division sign */
  {0xf7, 0x2248,  '='},  /* Almost equal to */
  {0xf8, 0x00b0, 0xb0},  /* Degree sign */
  {0xf9, 0x2219, 0xb7},  /* Bullet operator */
  {0xfa, 0x00b7, 0xb7},  /* Middle dot */
  {0xfb, 0x221a,  '/'},  /* Square root */
  {0xfc, 0x207f,  'n'},  /* Superscript latin small letter n */
  {0xfd, 0x00b2, 0xb2},  /* Superscript two */
  {0xfe, 0x25a0,  '#'},  /* Black square */
  {0xff, 0x00a0, 0xa0},  /* No-break space */
};
#define GAGT_CHAR_COUNT ((int) (sizeof (gagt_char_table) \
                                / sizeof (gagt_char_table[0])))


/*
 * gagt_cp_to_iso()
 *
 * Convert a string from code page 437 into ISO 8859 Latin-1.  The input and
 * output buffers may be one and the same.
 */
void
gagt_cp_to_iso (const unsigned char *from_string, unsigned char *to_string)
{
  static int is_initialized = FALSE;
  static unsigned char table[UCHAR_MAX + 1];

  int index;
  unsigned char cp437, iso8859_1;
  assert (from_string && to_string);

  if (!is_initialized)
    {
      int i;

      /*
       * Create a lookup entry for each code in the main table.  Fill in gaps
       * for 7-bit characters with their ASCII equivalent values.  Any
       * remaining codes not represented in the main table will map to zeroes
       * in the lookup table, as static variables are initialized to zero.
       */
      for (i = 0; i < GAGT_CHAR_COUNT; i++)
        {
          cp437 = gagt_char_table[i].cp437;
          iso8859_1 = gagt_char_table[i].iso8859_1;

          assert (cp437 < 0x20 || (cp437 > SCHAR_MAX && cp437 <= UCHAR_MAX));
          table[cp437] = iso8859_1;
        }
      for (index = 0; index <= SCHAR_MAX; index++)
        {
          if (table[index] == 0)
            table[index] = index;
        }

      is_initialized = TRUE;
    }

  for (index = 0; from_string[index] != '\0'; index++)
    {
      cp437 = from_string[index];
      iso8859_1 = table[cp437];

    to_string[index] = iso8859_1 ? iso8859_1 : cp437;
  }

  to_string[index] = '\0';
}


/*
 * gagt_cp_to_uni()
 *
 * Convert a string from code page 437 into UTF-32.
 */
void
gagt_cp_to_uni (const unsigned char *from_string, glui32 *to_string)
{
  static int is_initialized = FALSE;
  static glui32 table[UCHAR_MAX + 1];

  int index;
  assert (from_string && to_string);

  if (!is_initialized)
    {
      int i;

      for (index = 0; index <= UCHAR_MAX; index++)
        table[index] = index;
      for (i = 0; i < GAGT_CHAR_COUNT; i++)
        {
          if (gagt_char_table[i].cp437 > SCHAR_MAX)
            table[gagt_char_table[i].cp437] = gagt_char_table[i].unicode;
        }

      is_initialized = TRUE;
    }

  for (index = 0; from_string[index] != '\0'; index++)
    to_string[index] = table[from_string[index]];

  to_string[index] = 0;
}


/*
 * gagt_iso_to_cp()
 *
 * Convert a string from ISO 8859 Latin-1 to code page 437.  The input and
 * output buffers may be one and the same.
 */
void
gagt_iso_to_cp (const unsigned char *from_string, unsigned char *to_string)
{
  static int is_initialized = FALSE;
  static unsigned char table[UCHAR_MAX + 1];

  int index;
  unsigned char iso8859_1, cp437;
  assert (from_string && to_string);

  if (!is_initialized)
    {
      int i;

      /*
       * Create a reverse lookup entry for each code in the main table,
       * overriding all of the low table entries (that is, anything under
       * 128) with their ASCII no matter what the table contained.
       *
       * Any codes not represented in the main table will map to zeroes in
       * the reverse lookup table, since static variables are initialized to
       * zero.  The first 128 characters are equivalent to ASCII.  Moreover,
       * some ISO 8859 Latin-1 entries are faked as base ASCII; where an
       * entry is already occupied, the main table entry is skipped, so the
       * match, which is n:1 in the reverse direction, works in first-found
       * mode.
       */
      for (i = 0; i < GAGT_CHAR_COUNT; i++)
        {
          cp437 = gagt_char_table[i].cp437;
          iso8859_1 = gagt_char_table[i].iso8859_1;

          assert (iso8859_1 <= UCHAR_MAX);
          if (table[iso8859_1] == 0)
            table[iso8859_1] = cp437;
        }
      for (index = 0; index <= SCHAR_MAX; index++)
        table[index] = index;

      is_initialized = TRUE;
    }

  for (index = 0; from_string[index] != '\0'; index++)
    {
      iso8859_1 = from_string[index];
      cp437 = table[iso8859_1];

      to_string[index] = cp437 ? cp437 : iso8859_1;
    }

  to_string[index] = '\0';
}
