/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  scott_input.h
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 */

#ifndef scott_input_h
#define scott_input_h

int YesOrNo(void);
void HitEnter(void);
int SelectGameFromMenu(const char *intro, const char **titles, int count);

#endif /* scott_input_h */
