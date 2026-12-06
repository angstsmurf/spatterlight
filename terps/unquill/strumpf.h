/* strumpf.h: Die Strumpfovi's pictures (strumpf.c).
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_STRUMPF_H
#define UNQUILL_STRUMPF_H

#include "unquill.h"

#define STRUMPF_PIC_H 96	/* the frame and picture fill the top 12 rows */

int strumpf_detect(void);	/* the game draws its pictures this way */
int strumpf_render(uchar loc, uchar *scr);	/* into a 6912-byte Spectrum
						   screen; 0 if not a picture */

#endif /* UNQUILL_STRUMPF_H */
