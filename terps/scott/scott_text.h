/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  scott_text.h
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 */

#ifndef scott_text_h
#define scott_text_h

#include "glk.h"

/* A game string as Unicode, in the game's character set. The caller frees
   the result. */
glui32 *ToUnicode(const char *string);

/* A typed word folded to ASCII for dictionary matching: diacritics become
   their base letters or digraphs, and lone punctuation becomes "and". The
   caller frees the result. */
char *FromUnicode(const glui32 *unicode_string, int origlength);

#endif /* scott_text_h */
