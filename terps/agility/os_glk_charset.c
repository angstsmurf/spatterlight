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
 * Text for the screen goes out as Unicode (gagt_cp_to_uni, through
 * CP437_to_Unicode).  The Latin-1 table below is still used where bytes
 * are needed: the transcript file (gagt_cp_to_iso) and typed input, which
 * is mapped back to code page 437 before the game sees it (gagt_iso_to_cp).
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
 * The first entry of table comments below is the character's UNICODE value,
 * just in case it's useful at some future date.
 */
typedef const struct
{
  const unsigned char cp437;      /* Code page 437 character. */
  const unsigned char iso8859_1;  /* ISO 8859 Latin-1 character. */
} gagt_char_t;

static const glui32 CP437_to_Unicode[] =
{
  0x00C7,0x00FC,0x00E9,0x00E2,0x00E4,0x00E0,0x00E5,0x00E7,0x00EA,0x00EB,0x00E8,0x00EF,0x00EE,0x00EC,0x00C4,0x00C5,
  0x00C9,0x00E6,0x00C6,0x00F4,0x00F6,0x00F2,0x00FB,0x00F9,0x00FF,0x00D6,0x00DC,0x00A2,0x00A3,0x00A5,0x20A7,0x0192,
  0x00E1,0x00ED,0x00F3,0x00FA,0x00F1,0x00D1,0x00AA,0x00BA,0x00BF,0x2310,0x00AC,0x00BD,0x00BC,0x00A1,0x00AB,0x00BB,
  0x2591,0x2592,0x2593,0x2502,0x2524,0x2561,0x2562,0x2556,0x2555,0x2563,0x2551,0x2557,0x255D,0x255C,0x255B,0x2510,
  0x2514,0x2534,0x252C,0x251C,0x2500,0x253C,0x255E,0x255F,0x255A,0x2554,0x2569,0x2566,0x2560,0x2550,0x256C,0x2567,
  0x2568,0x2564,0x2565,0x2559,0x2558,0x2552,0x2553,0x256B,0x256A,0x2518,0x250C,0x2588,0x2584,0x258C,0x2590,0x2580,
  0x03B1,0x00DF,0x0393,0x03C0,0x03A3,0x03C3,0x00B5,0x03C4,0x03A6,0x0398,0x03A9,0x03B4,0x221E,0x03C6,0x03B5,0x2229,
  0x2261,0x00B1,0x2265,0x2264,0x2320,0x2321,0x00F7,0x2248,0x00B0,0x2219,0x00B7,0x221A,0x207F,0x00B2,0x25A0,0x00A0
};

typedef gagt_char_t *gagt_charref_t;

static gagt_char_t GAGT_CHAR_TABLE[] = {
  /*
   * Low characters -- those below 0x20.   These are the really odd code
   * page 437 characters, rarely used by AGT games.  Low characters are
   * omitted from the reverse lookup, and participate only in the forwards
   * lookup from code page 437 to ISO 8859 Latin-1.
   */
  {0x01,  '@'},     /* 263a White smiling face */
  {0x02,  '@'},     /* 263b Black smiling face */
  {0x03,  '?'},     /* 2665 Black heart suit */
  {0x04,  '?'},     /* 2666 Black diamond suit */
  {0x05,  '?'},     /* 2663 Black club suit */
  {0x06,  '?'},     /* 2660 Black spade suit */
  {0x07, 0xb7},     /* 2022 Bullet */
  {0x08, 0xb7},     /* 25d8 Inverse bullet */
  {0x09, 0xb7},     /* 25e6 White bullet */
  {0x0a, 0xb7},     /* 25d9 Inverse white circle */
  {0x0b,  '?'},     /* 2642 Male sign */
  {0x0c,  '?'},     /* 2640 Female sign */
  {0x0d,  '?'},     /* 266a Eighth note */
  {0x0e,  '?'},     /* 266b Beamed eighth notes */
  {0x0f, 0xa4},     /* 263c White sun with rays */
  {0x10,  '>'},     /* 25b6 Black right-pointing triangle */
  {0x11,  '<'},     /* 25c0 Black left-pointing triangle */
  {0x12, 0xa6},     /* 2195 Up down arrow */
  {0x13,  '!'},     /* 203c Double exclamation mark */
  {0x14, 0xb6},     /* 00b6 Pilcrow sign */
  {0x15, 0xa7},     /* 00a7 Section sign */
  {0x16,  '#'},     /* 25ac Black rectangle */
  {0x17, 0xa6},     /* 21a8 Up down arrow with base */
  {0x18,  '^'},     /* 2191 Upwards arrow */
  {0x19,  'v'},     /* 2193 Downwards arrow */
  {0x1a,  '>'},     /* 2192 Rightwards arrow */
  {0x1b,  '<'},     /* 2190 Leftwards arrow */
  {0x1c,  '?'},     /* 2310 Reversed not sign */
  {0x1d,  '-'},     /* 2194 Left right arrow */
  {0x1e,  '^'},     /* 25b2 Black up-pointing triangle */
  {0x1f,  'v'},     /* 25bc Black down-pointing triangle */

  /*
   * High characters -- those above 0x7f.  These are more often used by AGT
   * games, particularly for box drawing.
   */
  {0x80, 0xc7},     /* 00c7 Latin capital letter c with cedilla */
  {0x81, 0xfc},     /* 00fc Latin small letter u with diaeresis */
  {0x82, 0xe9},     /* 00e9 Latin small letter e with acute */
  {0x83, 0xe2},     /* 00e2 Latin small letter a with circumflex */
  {0x84, 0xe4},     /* 00e4 Latin small letter a with diaeresis */
  {0x85, 0xe0},     /* 00e0 Latin small letter a with grave */
  {0x86, 0xe5},     /* 00e5 Latin small letter a with ring above */
  {0x87, 0xe7},     /* 00e7 Latin small letter c with cedilla */
  {0x88, 0xea},     /* 00ea Latin small letter e with circumflex */
  {0x89, 0xeb},     /* 00eb Latin small letter e with diaeresis */
  {0x8a, 0xe8},     /* 00e8 Latin small letter e with grave */
  {0x8b, 0xef},     /* 00ef Latin small letter i with diaeresis */
  {0x8c, 0xee},     /* 00ee Latin small letter i with circumflex */
  {0x8d, 0xec},     /* 00ec Latin small letter i with grave */
  {0x8e, 0xc4},     /* 00c4 Latin capital letter a with diaeresis */
  {0x8f, 0xc5},     /* 00c5 Latin capital letter a with ring above */
  {0x90, 0xc9},     /* 00c9 Latin capital letter e with acute */
  {0x91, 0xe6},     /* 00e6 Latin small ligature ae */
  {0x92, 0xc6},     /* 00c6 Latin capital ligature ae */
  {0x93, 0xf4},     /* 00f4 Latin small letter o with circumflex */
  {0x94, 0xf6},     /* 00f6 Latin small letter o with diaeresis */
  {0x95, 0xf2},     /* 00f2 Latin small letter o with grave */
  {0x96, 0xfb},     /* 00fb Latin small letter u with circumflex */
  {0x97, 0xf9},     /* 00f9 Latin small letter u with grave */
  {0x98, 0xff},     /* 00ff Latin small letter y with diaeresis */
  {0x99, 0xd6},     /* 00d6 Latin capital letter o with diaeresis */
  {0x9a, 0xdc},     /* 00dc Latin capital letter u with diaeresis */
  {0x9b, 0xa2},     /* 00a2 Cent sign */
  {0x9c, 0xa3},     /* 00a3 Pound sign */
  {0x9d, 0xa5},     /* 00a5 Yen sign */
  {0x9e,  'p'},     /* 20a7 Peseta sign */
  {0x9f,  'f'},     /* 0192 Latin small letter f with hook */
  {0xa0, 0xe1},     /* 00e1 Latin small letter a with acute */
  {0xa1, 0xed},     /* 00ed Latin small letter i with acute */
  {0xa2, 0xf3},     /* 00f3 Latin small letter o with acute */
  {0xa3, 0xfa},     /* 00fa Latin small letter u with acute */
  {0xa4, 0xf1},     /* 00f1 Latin small letter n with tilde */
  {0xa5, 0xd1},     /* 00d1 Latin capital letter n with tilde */
  {0xa6, 0xaa},     /* 00aa Feminine ordinal indicator */
  {0xa7, 0xba},     /* 00ba Masculine ordinal indicator */
  {0xa8, 0xbf},     /* 00bf Inverted question mark */
  {0xa9,  '.'},     /* 2310 Reversed not sign */
  {0xaa, 0xac},     /* 00ac Not sign */
  {0xab, 0xbd},     /* 00bd Vulgar fraction one half */
  {0xac, 0xbc},     /* 00bc Vulgar fraction one quarter */
  {0xad, 0xa1},     /* 00a1 Inverted exclamation mark */
  {0xae, 0xab},     /* 00ab Left-pointing double angle quotation mark */
  {0xaf, 0xbb},     /* 00bb Right-pointing double angle quotation mark */
  {0xb0,  '#'},     /* 2591 Light shade */
  {0xb1,  '#'},     /* 2592 Medium shade */
  {0xb2,  '#'},     /* 2593 Dark shade */
  {0xb3,  '|'},     /* 2502 Box light vertical */
  {0xb4,  '+'},     /* 2524 Box light vertical and left */
  {0xb5,  '+'},     /* 2561 Box vertical single and left double */
  {0xb6,  '|'},     /* 2562 Box vertical double and left single */
  {0xb7,  '+'},     /* 2556 Box down double and left single */
  {0xb8,  '+'},     /* 2555 Box down single and left double */
  {0xb9,  '+'},     /* 2563 Box double vertical and left */
  {0xba,  '|'},     /* 2551 Box double vertical */
  {0xbb, '\\'},     /* 2557 Box double down and left */
  {0xbc,  '/'},     /* 255d Box double up and left */
  {0xbd,  '+'},     /* 255c Box up double and left single */
  {0xbe,  '+'},     /* 255b Box up single and left double */
  {0xbf, '\\'},     /* 2510 Box light down and left */
  {0xc0, '\\'},     /* 2514 Box light up and right */
  {0xc1,  '+'},     /* 2534 Box light up and horizontal */
  {0xc2,  '+'},     /* 252c Box light down and horizontal */
  {0xc3,  '+'},     /* 251c Box light vertical and right */
  {0xc4,  '-'},     /* 2500 Box light horizontal */
  {0xc5,  '+'},     /* 253c Box light vertical and horizontal */
  {0xc6,  '|'},     /* 255e Box vertical single and right double */
  {0xc7,  '|'},     /* 255f Box vertical double and right single */
  {0xc8, '\\'},     /* 255a Box double up and right */
  {0xc9,  '/'},     /* 2554 Box double down and right */
  {0xca,  '+'},     /* 2569 Box double up and horizontal */
  {0xcb,  '+'},     /* 2566 Box double down and horizontal */
  {0xcc,  '+'},     /* 2560 Box double vertical and right */
  {0xcd,  '='},     /* 2550 Box double horizontal */
  {0xce,  '+'},     /* 256c Box double vertical and horizontal */
  {0xcf,  '='},     /* 2567 Box up single and horizontal double */
  {0xd0,  '+'},     /* 2568 Box up double and horizontal single */
  {0xd1,  '='},     /* 2564 Box down single and horizontal double */
  {0xd2,  '+'},     /* 2565 Box down double and horizontal single */
  {0xd3,  '+'},     /* 2559 Box up double and right single */
  {0xd4,  '+'},     /* 2558 Box up single and right double */
  {0xd5,  '+'},     /* 2552 Box down single and right double */
  {0xd6,  '+'},     /* 2553 Box down double and right single */
  {0xd7,  '+'},     /* 256b Box vertical double and horizontal single */
  {0xd8,  '+'},     /* 256a Box vertical single and horizontal double */
  {0xd9,  '/'},     /* 2518 Box light up and left */
  {0xda,  '/'},     /* 250c Box light down and right */
  {0xdb,  '@'},     /* 2588 Full block */
  {0xdc,  '@'},     /* 2584 Lower half block */
  {0xdd,  '@'},     /* 258c Left half block */
  {0xde,  '@'},     /* 2590 Right half block */
  {0xdf,  '@'},     /* 2580 Upper half block */
  {0xe0,  'a'},     /* 03b1 Greek small letter alpha */
  {0xe1, 0xdf},     /* 00df Latin small letter sharp s */
  {0xe2,  'G'},     /* 0393 Greek capital letter gamma */
  {0xe3,  'p'},     /* 03c0 Greek small letter pi */
  {0xe4,  'S'},     /* 03a3 Greek capital letter sigma */
  {0xe5,  's'},     /* 03c3 Greek small letter sigma */
  {0xe6, 0xb5},     /* 00b5 Micro sign */
  {0xe7,  't'},     /* 03c4 Greek small letter tau */
  {0xe8,  'F'},     /* 03a6 Greek capital letter phi */
  {0xe9,  'T'},     /* 0398 Greek capital letter theta */
  {0xea,  'O'},     /* 03a9 Greek capital letter omega */
  {0xeb,  'd'},     /* 03b4 Greek small letter delta */
  {0xec,  '.'},     /* 221e Infinity */
  {0xed,  'f'},     /* 03c6 Greek small letter phi */
  {0xee,  'e'},     /* 03b5 Greek small letter epsilon */
  {0xef,  '^'},     /* 2229 Intersection */
  {0xf0,  '='},     /* 2261 Identical to */
  {0xf1, 0xb1},     /* 00b1 Plus-minus sign */
  {0xf2,  '>'},     /* 2265 Greater-than or equal to */
  {0xf3,  '<'},     /* 2264 Less-than or equal to */
  {0xf4,  'f'},     /* 2320 Top half integral */
  {0xf5,  'j'},     /* 2321 Bottom half integral */
  {0xf6, 0xf7},     /* 00f7 Division sign */
  {0xf7,  '='},     /* 2248 Almost equal to */
  {0xf8, 0xb0},     /* 00b0 Degree sign */
  {0xf9, 0xb7},     /* 2219 Bullet operator */
  {0xfa, 0xb7},     /* 00b7 Middle dot */
  {0xfb,  '/'},     /* 221a Square root */
  {0xfc,  'n'},     /* 207f Superscript latin small letter n */
  {0xfd, 0xb2},     /* 00b2 Superscript two */
  {0xfe,  '#'},     /* 25a0 Black square */
  {0xff, 0xa0},     /* 00a0 No-break space */
  {0, 0}            /* 0000 [END OF TABLE] */
};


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
      gagt_charref_t entry;

      /*
       * Create a lookup entry for each code in the main table.  Fill in gaps
       * for 7-bit characters with their ASCII equivalent values.  Any
       * remaining codes not represented in the main table will map to zeroes
       * in the lookup table, as static variables are initialized to zero.
       */
      for (entry = GAGT_CHAR_TABLE; entry->cp437; entry++)
        {
          cp437 = entry->cp437;
          iso8859_1 = entry->iso8859_1;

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
  int length = strlen((const char *)from_string);
  int i;
  for (i = 0; i < length; i++) {
    to_string[i] = from_string[i] & 0xff;
    if (from_string[i] >= 0x80)
    {
      to_string[i] = CP437_to_Unicode[from_string[i] - 0x80];
    }
  }

  to_string[length] = 0;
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
      gagt_charref_t entry;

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
      for (entry = GAGT_CHAR_TABLE; entry->iso8859_1; entry++)
        {
          cp437 = entry->cp437;
          iso8859_1 = entry->iso8859_1;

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
