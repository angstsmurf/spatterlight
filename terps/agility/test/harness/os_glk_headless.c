/*
 * os_glk_headless.c -- the shipping Glk port of AGiliTy (../../os_glk*.c),
 * linked against CheapGlk for the walkthrough suite.
 *
 * This file is a wrapper, not a second frontend: it supplies the handful of
 * Spatterlight/Gargoyle symbols the port calls and that CheapGlk lacks, and
 * the Makefile links the port's own files beside it, so every transcript in
 * ../goldens is produced by the same text layer (paragraph reflow, the title
 * screen, the command escapes, the yes/no and "press a key" handling) the
 * app runs.  The status window is the one thing that cannot appear: CheapGlk
 * refuses a text grid, and the port already copes with having none.
 *
 * Built with the defines of the Xcode "agility" target: GLK, __unix, GARGLK
 * and SPATTERLIGHT (which selects the port's pictures and music).
 * The constructor below installs the port's gagt_input_filter hook for the
 * harness-only #classicsave and #classicrestore commands.
 */

#include <stdio.h>
#include <stdlib.h>
#include "glk.h"
#include "cheapglk.h"
#include "os_glk_internal.h"   /* declares the symbols supplied below */

/* Gargoyle/Spatterlight extensions (glkimp's glk.h). Nothing to name here. */
void garglk_set_program_name(const char *name) { (void)name; }
void garglk_set_program_info(const char *info) { (void)info; }
void garglk_set_story_name(const char *name) { (void)name; }
static int zcolors_trace(void)
{
    static int trace = -1;
    if (trace < 0) {
        const char *value = getenv("AGIL_ZCOLORS_TRACE");
        trace = value && *value;
    }
    return trace;
}

/* With AGIL_ZCOLORS_TRACE set, the game's colours start on (in the app
   they start off, until "glk colours on") and go into the transcript as
   {fg/bg}, for checking them by hand; else they go nowhere. */
void garglk_set_zcolors(glui32 fg, glui32 bg)
{
    if (zcolors_trace())
    {
        char tag[32];
        snprintf(tag, sizeof tag, "{%06x/%06x}", (unsigned)fg & 0xffffff,
                 (unsigned)bg & 0xffffff);
        glk_put_string(tag);
    }
}

/* Spatterlight's glkstart.h gives this; CheapGlk keeps the name in the
   fileref itself. */
char *glkunix_fileref_get_filename(frefid_t fref)
{
    return fref ? fref->filename : NULL;
}

/* Spatterlight front-end globals the port reads.  gli_determinism comes from
   CheapGlk (cgmisc.c); the constructor below turns it on. */
int gli_sa_delays = 0;              /* the "slow draw / delays" option: off */
void win_beep_freq(int frequency, int millisecs)
{
    (void)frequency; (void)millisecs;
}

/* glkimp's picture registration.  Never reached: CheapGlk cannot draw, so
   os_glk_pictures.c looks for no picture at all. */
glui32 gli_add_resource_from_path(glui32 usage, const char *path,
                                  glui32 offset, glui32 length)
{
    (void)usage; (void)path; (void)offset; (void)length;
    return 0;
}

/* glkimp's session temp folder: none here. */
char tempdir[1024] = "";
void gettempdir(void) {}

/* Key presses out of a command script the way the app's CommandScriptHandler
   types them (cgmisc.c): a "press any key" or yes/no prompt takes one key,
   and a line request that arrives while a script line is half-typed gets the
   whole line again.  The commands are echoed, so they show in the transcript. */
extern int gli_script_keys;

static int classic_filter(const char *line);

__attribute__((constructor)) static void agil_headless_setup(void)
{
    /* The RNG (random.c get_random -> erkyrath_random) is seeded 1234 under
       determinism, exactly as in the app with the Determinism option on.
       Without it every run is clock-seeded and nothing can be diffed. */
    gli_determinism = 1;
    gli_script_keys = 1;
    gagt_input_filter = classic_filter;
    if (zcolors_trace())
        gagt_settings.colours = 1;
}

#include <ctype.h>
#include <string.h>
#include <strings.h>
#include "classicsave.h"
#include "filename.h"

/* The name a #classic command gives, upper-cased, with .$AV unless it
   has an extension; a path may name a folder. */
static int classic_arg(const char *arg, char *name, size_t cap)
{
    char *p, *base;

    while (*arg == ' ') arg++;
    snprintf(name, cap, "%s", arg);
    for (p = name; *p; p++)
        if (*p == ' ' || *p == '\r' || *p == '\n') *p = 0;
    if (!*name) return 0;
    base = strrchr(name, '/');
    base = base ? base + 1 : name;
    if (!strchr(base, '.')) {
        for (p = base; *p; p++) *p = toupper((unsigned char)*p);
        strncat(name, ".$AV", cap - strlen(name) - 1);
    }
    return 1;
}

/* What both commands begin with: the file name arg gives, or a complaint
   and 0. */
static int classic_begin(const char *cmd, const char *example,
                         const char *arg, char *name, size_t cap)
{
    char msg[120];

    if (aver >= AGTME10)
        snprintf(msg, sizeof msg,
                 "[%s: Master's Edition saves are not supported]", cmd);
    else if (!classic_arg(arg, name, cap))
        snprintf(msg, sizeof msg, "[%s: give a name, e.g. %s %s]",
                 cmd, cmd, example);
    else
        return 1;
    writeln(msg);
    return 0;
}

/*
 * "#classicsave NAME" writes the game state as a save file of the original
 * DOS runtimes (RUN.EXE 1.x, RUNB, RUNF 1.5F), NAME.$AV in the current
 * directory, so a position reached in AGiliTy can be restored in DOSBox and
 * compared with the real thing.  It is not a turn and the game never sees
 * it.  The format is in ../../classicsave.c.
 */
static void classic_save(const char *arg)
{
    char name[256], msg[300];
    char *text;
    long len;
    FILE *f;

    if (!classic_begin("#classicsave", "T1", arg, name, sizeof name))
        return;
    text = classic_save_text(&len);
    f = fopen(name, "wb");
    if (f == NULL || text == NULL) {
        writeln("[#classicsave: cannot write the file]");
        if (f) fclose(f);
        rfree(text);
        return;
    }
    fwrite(text, 1, len, f);
    fclose(f);
    rfree(text);
    snprintf(msg, sizeof msg, "[Classic save written to %s]", name);
    writeln(msg);
}

/*
 * "#classicrestore NAME" is the inverse: it reads NAME.$AV, a save of the
 * original DOS runtimes, into AGiliTy's state as the runtime's own Restore
 * does, and describes the room.  Like RUNB's RESTORE it is followed by the
 * end-of-command counter tick (see classic_restore_finish); the turn count
 * is the file's.  The runtime refuses a save of another game or another
 * .D$$ size; this only warns.
 */
static void classic_restore(const char *arg)
{
    char name[256], gamename[256], savename[100], msg[400];
    char *text;
    long len, dsize;
    FILE *f;

    if (!classic_begin("#classicrestore", "START2", arg, name, sizeof name))
        return;
    f = fopen(name, "rb");
    if (f == NULL) {
        writeln("[#classicrestore: cannot open the file]");
        return;
    }
    text = read_whole_file(f, 0x100000, &len);
    fclose(f);
    if (text == NULL) {
        writeln("[#classicrestore: cannot read the file]");
        return;
    }

    classic_game_name(gamename, sizeof gamename);
    classic_save_id(text, len, savename, sizeof savename, &dsize);
    if (strcmp(savename, gamename) != 0) {
        snprintf(msg, sizeof msg,
                 "[#classicrestore: saved from game \"%s\"; restoring anyway]", savename);
        writeln(msg);
    }
    if (dsize != classic_dsize())
        writeln("[#classicrestore: the .D$$ size differs; restoring anyway]");
    if (!classic_restore_text(text, len))
        writeln("[#classicrestore: the file is too short; state is partial]");
    rfree(text);
    snprintf(msg, sizeof msg, "[Classic save %s restored]", name);
    writeln(msg);
    classic_restore_finish();
}

/* gagt_input_filter: run a #classic command line, which the engine then
   never sees; agt_input() calls this for command lines only. */
static int classic_filter(const char *line)
{
    if (strncasecmp(line, "#classicsave", 12) == 0)
        classic_save(line + 12);
    else if (strncasecmp(line, "#classicrestore", 15) == 0)
        classic_restore(line + 15);
    else
        return 0;
    return 1;
}
