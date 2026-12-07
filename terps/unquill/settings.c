/* settings.c: the player's settings, as the Glk library has them. In
 * Spatterlight they are the app's preferences; built for any other Glk,
 * graphics and pauses are on, and slow drawing, VoiceOver and testing mode
 * are off. The rest of UnQuill asks here, so that it has no #ifdefs for
 * them.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include "unquill.h"
#include "settings.h"

/* Whether pictures are shown: the loading screen, and the Illustrator's. */
int setting_graphics(void)
{
#ifdef SPATTERLIGHT
    return gli_enable_graphics;
#else
    return 1;
#endif
}

/* Whether the game's pauses are kept. */
int setting_delays(void)
{
#ifdef SPATTERLIGHT
    return gli_sa_delays;
#else
    return 1;
#endif
}

/* Whether pictures are drawn slowly, as on the machine. Elsewhere the
 * loading screen is shown at once, as it always was. */
int setting_slowdraw(void)
{
#ifdef SPATTERLIGHT
    return gli_slowdraw;
#else
    return 0;
#endif
}

/* Whether the library is in testing mode: then the clock and the random
 * numbers repeat from run to run. */
int setting_determinism(void)
{
#ifdef SPATTERLIGHT
    return gli_determinism != 0;
#else
    return 0;
#endif
}

/* Whether VoiceOver is running: then letters stay text, which it can read,
 * even inside a picture. */
int voiceover(void)
{
#ifdef SPATTERLIGHT
    return gli_voiceover_on;
#else
    return 0;
#endif
}
