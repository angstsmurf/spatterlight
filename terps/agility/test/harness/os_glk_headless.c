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

/* agt_input is wrapped below, for the harness-only #classicsave command. */
#define agt_input gagt_harness_agt_input
#include "../../os_glk.c"
#undef agt_input

/*
 * "#classicsave NAME" writes the game state as a save file of the original
 * DOS runtimes (RUN.EXE 1.x, RUNF 1.5F), NAME.$AV in the current directory, so
 * a position reached in AGiliTy can be restored in DOSBox and compared with
 * the real thing.  It is not a turn and the game never sees it.
 *
 * The format is AGT 1.7's (saverest.pa4, Save): text, one value per CRLF
 * line, in a fixed order.  RUNF 1.5F writes the same.  The Master's Edition
 * runtime has a different save and is not covered.
 */
static void classic_save_bool(FILE *f, int b, const char *yes, const char *no)
{
    fprintf(f, "%s\r\n", b ? yes : no);
}

static int classic_save_count(int where)
{
    int i, n = 0;
    nounloop(i)
        if (noun[i].location == where) n++;
    return n;
}

static void classic_save(const char *arg)
{
    char name[256], *base, *p;
    genfile gf;
    char *err = NULL;
    long dsize = 0, adj;
    FILE *f;
    int i, d, nvars;

    if (aver >= AGTME10) {
        writeln("[#classicsave: Master's Edition saves are not supported]");
        return;
    }
    while (*arg == ' ') arg++;
    if (!*arg) {
        writeln("[#classicsave: give a name, e.g. #classicsave T1]");
        return;
    }
    snprintf(name, sizeof name, "%s", arg);
    for (p = name; *p; p++)
        if (*p == ' ' || *p == '\r' || *p == '\n') *p = 0;
    if (!strchr(name, '.')) {
        for (p = name; *p; p++) *p = toupper((unsigned char)*p);
        strncat(name, ".$AV", sizeof name - strlen(name) - 1);
    }

    /* The runtime checks the game's name and the .D$$ size in 81-byte
       records (FileSize of a file of String[80]). */
    gf = readopen(hold_fc, fDSS, &err);
    if (gf != NULL) {
        dsize = binsize(gf) / 81;
        readclose(gf);
    }

    /* Classic AGT scores ScoreAdjustment plus the points of the rooms seen
       and of the visible nouns and creatures (execsubs.pa4 ScoreValue);
       AGiliTy's tscore holds all three.  objscore is the object part. */
    adj = tscore - objscore;
    for (i = 0; i <= maxroom - first_room; i++)
        if (room[i].seen) adj -= room[i].points;

    f = fopen(name, "wb");
    if (f == NULL) {
        writeln("[#classicsave: cannot write the file]");
        return;
    }
    base = formal_name(hold_fc, fNONE);
    for (p = base; *p; p++) *p = toupper((unsigned char)*p);
    if ((p = strrchr(base, '/')) != NULL) base = p + 1;
    fprintf(f, "%s.DAT\r\n", base);
    fprintf(f, "%ld\r\n", dsize);
    fprintf(f, "%d\r\n", turncnt);
    fprintf(f, "1\r\n0\r\n");                 /* saves, restores */
    fprintf(f, "%ld\r\n", adj);
    fprintf(f, "%d\r\n", treas_room);
    fprintf(f, "%ld\r\n", max_score);
    fprintf(f, "%d\r\n", max_lives - curr_lives + 1);  /* lives used + 1 */
    fprintf(f, "%d\r\n", classic_save_count(1));
    fprintf(f, "%d\r\n", classic_save_count(1000));
    classic_save_bool(f, verboseflag, "verbose", "brief");
    fprintf(f, "%d\r\n", loc + first_room);
    for (i = 0; i <= 255; i++)
        classic_save_bool(f, i <= FLAG_NUM && flag[i], "TRUE", "FALSE");
    /* The small runtime (nouns from 200) keeps counters and variables
       0..25, the big one (nouns from 300) 0..50 (declare.pa3).  A counter
       that is off is -1 in AGiliTy and 0 in the original. */
    nvars = (first_noun < 300) ? 25 : 50;
    for (i = 0; i <= nvars; i++)
        fprintf(f, "%d\r\n", i <= CNT_NUM && agt_counter[i] > 0 ? agt_counter[i] : 0);
    for (i = 0; i <= nvars; i++)
        fprintf(f, "%ld\r\n", i <= VAR_NUM ? (long)agt_var[i] : 0L);
    for (i = 0; i <= maxroom - first_room; i++) {
        classic_save_bool(f, room[i].seen, "has", "has not");
        fprintf(f, "%d\r\n", classic_save_count(i + first_room));
        for (d = 0; d < 12; d++)
            fprintf(f, "%d\r\n", room[i].path[d]);
    }
    nounloop(i) {
        classic_save_bool(f, noun[i].open, "open", "closed");
        classic_save_bool(f, noun[i].on, "on", "off");
        classic_save_bool(f, noun[i].locked, "locked", "unlocked");
        classic_save_bool(f, noun[i].shootable, "can_shoot", "cant_shoot");
        fprintf(f, "%d\r\n", noun[i].num_shots);
        fprintf(f, "%d\r\n", noun[i].location);
        fprintf(f, "%d\r\n", classic_save_count(i + first_noun));
        fprintf(f, "%s\r\n", noun[i].position && noun[i].position[0]
                ? noun[i].position : "none");
    }
    creatloop(i) {
        fprintf(f, "%d\r\n", creature[i].location);
        fprintf(f, "%d\r\n", classic_save_count(i + first_creat));
        fprintf(f, "%d\r\n", creature[i].counter);
        fprintf(f, "%d\r\n", creature[i].timecounter);
        classic_save_bool(f, creature[i].groupmemb, "TRUE", "FALSE");
    }
    fclose(f);
    {
        char msg[300];
        snprintf(msg, sizeof msg, "[Classic save written to %s]", name);
        writeln(msg);
    }
}

char *agt_input(int in_type)
{
    for (;;) {
        char *s = gagt_harness_agt_input(in_type);
        if (in_type != 0 || s == NULL || strncasecmp(s, "#classicsave", 12) != 0)
            return s;
        classic_save(s + 12);
        free(s);
    }
}
