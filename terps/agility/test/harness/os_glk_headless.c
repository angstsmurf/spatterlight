/*
 * os_glk_headless.c -- the shipping Glk port of AGiliTy (../../os_glk.c),
 * compiled against CheapGlk for the walkthrough suite.
 *
 * This file is a wrapper, not a second frontend: it supplies the handful of
 * Spatterlight/Gargoyle symbols os_glk.c calls and that CheapGlk lacks, and then
 * #includes os_glk.c itself, so every transcript in ../goldens is produced by the
 * same text layer (paragraph reflow, the title screen, the command escapes, the
 * yes/no and "press a key" handling) the app runs.  The status window is the one
 * thing that cannot appear: CheapGlk refuses a text grid, and os_glk.c already
 * copes with having none.
 *
 * Built with the defines of the Xcode "agility" target: GLK, __unix, GARGLK.
 */

/* os_glk.c has a "Glk linkage relevant only to the Mac platform" section
   guarded by #ifdef TARGET_OS_MAC, written for the classic MacGlk.  The macOS
   SDK defines TARGET_OS_MAC (to 1) through TargetConditionals.h, which CheapGlk's
   system headers pull in.  Include it first, so its include guard holds, and
   take the macro away again. */
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif
#undef TARGET_OS_MAC

#include <stdio.h>
#include <stdlib.h>
#include "glk.h"
#include "cheapglk.h"

/* Gargoyle/Spatterlight extensions (glkimp's glk.h). Nothing to name here. */
void garglk_set_program_name(const char *name) { (void)name; }
void garglk_set_program_info(const char *info) { (void)info; }
void garglk_set_story_name(const char *name) { (void)name; }

/* Spatterlight's glkstart.h gives this; CheapGlk keeps the name in the
   fileref itself. */
char *glkunix_fileref_get_filename(frefid_t fref)
{
    return fref ? fref->filename : NULL;
}

/* Spatterlight front-end globals os_glk.c reads.  gli_determinism comes from
   CheapGlk (cgmisc.c); the constructor below turns it on. */
int gli_sa_delays = 0;              /* the "slow draw / delays" option: off */
void win_beep_freq(int frequency, int millisecs)
{
    (void)frequency; (void)millisecs;
}

/* glui32 to match os_glk.c's own declaration; CheapGlk defines it int, the
   same width, so the two link. */
extern glui32 gli_determinism;
/* Key presses out of a command script the way the app's CommandScriptHandler
   types them (cgmisc.c): a "press any key" or yes/no prompt takes one key,
   and a line request that arrives while a script line is half-typed gets the
   whole line again.  The commands are echoed, so they show in the transcript. */
extern int gli_script_keys;

__attribute__((constructor)) static void agil_headless_setup(void)
{
    /* The RNG (token.c get_random -> erkyrath_random) is seeded 1234 under
       determinism, exactly as in the app with the Determinism option on.
       Without it every run is clock-seeded and nothing can be diffed. */
    gli_determinism = 1;
    gli_script_keys = 1;
}

#include "../../os_glk.c"
