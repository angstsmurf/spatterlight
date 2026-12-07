/* settings.h: the player's settings (settings.c), and the Glk library's.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_SETTINGS_H
#define UNQUILL_SETTINGS_H

#include "unquill.h"

int setting_graphics(void);	/* pictures are on */
int setting_delays(void);	/* pauses are on */
int setting_slowdraw(void);	/* draw pictures slowly, as the original */
int voiceover(void);		/* VoiceOver is running */
int setting_determinism(void);	/* testing: clock and dice repeat */

/* The Glk library's settings. */
#ifdef SPATTERLIGHT
extern glui32 gli_determinism;	/* deterministic, for tests */
extern int gli_enable_graphics;	/* pictures are on */
extern int gli_slowdraw;	/* draw pictures slowly, as the original */
extern int gli_sa_delays;	/* pauses are on */
extern int gli_voiceover_on;	/* VoiceOver is running */
extern float gcellw, gcellh;	/* the grid font's cell */
glui32 gli_add_resource_from_path(glui32 usage, const char *path,
				  glui32 offset, glui32 length);
extern char tempdir[];		/* the session's own temp folder, or "" */
void gettempdir(void);		/* make tempdir; it goes at glk_exit() */
#endif

#endif /* UNQUILL_SETTINGS_H */
