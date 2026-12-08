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

/*
 * "#classicrestore NAME" is the inverse: it reads NAME.$AV, a save of the
 * original DOS runtimes in the format above, into AGiliTy's state, as the
 * runtime's own Restore (saverest.pa4) does, and describes the room.  Like
 * #classicsave it is not a turn.  It exists for Klaustrophobia, whose parts 2
 * and 3 start from START2.$AV and START3.$AV, made by the game's own INTER1
 * and INTER2 converters (see klaus_inter.py) and not loadable otherwise.
 *
 * The runtime refuses a save of another game or another .D$$ size; this only
 * warns.  The item counts the save keeps (carried, worn, and the contents of
 * each room and noun) are left out: AGiliTy works them out from locations.
 */
void look_room(void);         /* exec.h */
void recompute_score(void);

static FILE *classic_in;
static int classic_line_no;

static char *classic_line(void)
{
    static char buf[300];
    size_t n;
    if (fgets(buf, sizeof buf, classic_in) == NULL) {
        buf[0] = 0;
        classic_line_no = -1;
        return buf;
    }
    if (classic_line_no >= 0) classic_line_no++;
    n = strlen(buf);
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r'))
        buf[--n] = 0;
    return buf;
}

/* Pascal Value() on a line: the leading number, 0 if none. */
static long classic_num(void)
{
    return strtol(classic_line(), NULL, 10);
}

static int classic_same_trimmed(const char *a, const char *b);

/* The runtime tests st = 'TRUE' and so on; INTER's output has no spaces
   around words, and the runtime's own saves none either. */
static int classic_bool(const char *yes)
{
    return classic_same_trimmed(classic_line(), yes);
}

static int classic_same_trimmed(const char *a, const char *b)
{
    size_t la, lb;
    while (*a == ' ') a++;
    while (*b == ' ') b++;
    la = strlen(a);
    lb = strlen(b);
    while (la > 0 && a[la - 1] == ' ') la--;
    while (lb > 0 && b[lb - 1] == ' ') lb--;
    return la == lb && strncmp(a, b, la) == 0;
}

static void classic_restore(const char *arg)
{
    char name[256], gamename[256], *base, *p, *s;
    genfile gf;
    char *err = NULL;
    long dsize = 0, fsize, adj, lives;
    int i, d, nvars, room_no;

    if (aver >= AGTME10) {
        writeln("[#classicrestore: Master's Edition saves are not supported]");
        return;
    }
    while (*arg == ' ') arg++;
    if (!*arg) {
        writeln("[#classicrestore: give a name, e.g. #classicrestore START2]");
        return;
    }
    snprintf(name, sizeof name, "%s", arg);
    for (p = name; *p; p++)
        if (*p == ' ' || *p == '\r' || *p == '\n') *p = 0;
    /* A path may name a folder; only the file name gets .$AV. */
    base = strrchr(name, '/');
    base = base ? base + 1 : name;
    if (!strchr(base, '.')) {
        for (p = base; *p; p++) *p = toupper((unsigned char)*p);
        strncat(name, ".$AV", sizeof name - strlen(name) - 1);
    }
    classic_in = fopen(name, "rb");
    if (classic_in == NULL) {
        writeln("[#classicrestore: cannot open the file]");
        return;
    }
    classic_line_no = 0;

    gf = readopen(hold_fc, fDSS, &err);
    if (gf != NULL) {
        dsize = binsize(gf) / 81;
        readclose(gf);
    }
    base = formal_name(hold_fc, fNONE);
    for (p = base; *p; p++) *p = toupper((unsigned char)*p);
    if ((p = strrchr(base, '/')) != NULL) base = p + 1;
    snprintf(gamename, sizeof gamename, "%s.DAT", base);

    s = classic_line();
    if (!classic_same_trimmed(s, gamename)) {
        char msg[400];
        snprintf(msg, sizeof msg,
                 "[#classicrestore: saved from game \"%s\"; restoring anyway]", s);
        writeln(msg);
    }
    fsize = classic_num();
    if (fsize != dsize)
        writeln("[#classicrestore: the .D$$ size differs; restoring anyway]");

    turncnt = (int)classic_num();
    classic_num();                          /* saves */
    classic_num();                          /* restores */
    adj = classic_num();
    treas_room = (int)classic_num();
    max_score = classic_num();
    lives = classic_num();                  /* lives used + 1 */
    curr_lives = (int)(max_lives - lives + 1);
    if (curr_lives < 0) curr_lives = 0;
    classic_num();                          /* items carried */
    classic_num();                          /* items worn */
    verboseflag = classic_bool("verbose");
    room_no = (int)classic_num();
    for (i = 0; i <= 255; i++) {
        int b = classic_bool("TRUE");
        if (i <= FLAG_NUM) flag[i] = b;
    }
    nvars = (first_noun < 300) ? 25 : 50;
    for (i = 0; i <= nvars; i++) {
        long c = classic_num();
        if (i <= CNT_NUM) agt_counter[i] = (c > 0) ? (short)c : -1;
    }
    for (i = 0; i <= nvars; i++) {
        long v = classic_num();
        if (i <= VAR_NUM) agt_var[i] = v;
    }
    for (i = 0; i <= maxroom - first_room; i++) {
        room[i].seen = classic_bool("has");
        classic_num();                      /* nouns inside */
        for (d = 0; d < 12; d++)
            room[i].path[d] = (integer)classic_num();
    }
    nounloop(i) {
        noun[i].open = classic_bool("open");
        noun[i].on = classic_bool("on");
        noun[i].locked = classic_bool("locked");
        noun[i].shootable = classic_bool("can_shoot");
        noun[i].num_shots = (integer)classic_num();
        noun[i].location = (integer)classic_num();
        classic_num();                      /* nouns inside */
        /* Kept verbatim: RUNB writes back the string it read, so a position
           INTER trimmed stays trimmed (" in your wallet " in KEEPME, "in
           your wallet" in START2 and in RUNB's later saves). */
        s = classic_line();
        if (classic_same_trimmed(s, "none") || classic_same_trimmed(s, "")) {
            noun[i].position = NULL;
            noun[i].pos_prep = 0;
        } else if (noun[i].initpos != NULL
                   && strcmp(s, noun[i].initpos) == 0) {
            noun[i].position = noun[i].initpos;
            noun[i].pos_prep = -1;
        } else {
            noun[i].position = rstrdup(s);
            noun[i].pos_prep = -1;
        }
        noun[i].pos_name = 0;
    }
    creatloop(i) {
        creature[i].location = (integer)classic_num();
        classic_num();                      /* nouns inside */
        creature[i].counter = (integer)classic_num();
        creature[i].timecounter = (integer)classic_num();
        creature[i].groupmemb = classic_bool("TRUE");
    }
    fclose(classic_in);
    if (classic_line_no < 0) {
        writeln("[#classicrestore: the file is too short; state is partial]");
    }

    loc = room_no - first_room;
    if (loc < 0 || loc > maxroom - first_room) loc = 0;
    /* A restore at the first prompt would otherwise keep the new game's
       pending state: NewLife true (games test it to set themselves up), the
       first-visit flags, and a look and autoverb still to run. */
    newlife_flag = first_visit_flag = room_firstdesc = 0;
    do_look = do_autoverb = 0;
    init_vals();                            /* contents lists, objscore=0 */
    tscore = adj;
    for (i = 0; i <= maxroom - first_room; i++)
        if (room[i].seen) tscore += room[i].points;
    {
        char msg[300];
        snprintf(msg, sizeof msg, "[Classic save %s restored]", name);
        writeln(msg);
    }
    look_room();
    recompute_score();
    old_score = tscore;
    set_statline();
}

/*
 * "#endgame NAME" plays Klaustrophobia's ending.  The Winner's Circle in part 3
 * says to save as CLAUSE and quit; KLAUS.BAT then runs ENDGAME.EXE, a
 * separate program that reads CLAUSE.$AV and shows a tour of the house.  The
 * script saves with #classicsave CLAUSE and then gives #endgame CLAUSE, which
 * prints the same text (klaus_endgame.h) without the keypress waits or the
 * music.
 *
 * Checked by running ENDGAME.EXE on edited saves:
 *   - It starts the score at the save's sixth line (the score adjustment)
 *     plus 9 and adds 110 over the tour, so 1381 ends at 1500 of 1500.
 *   - Its "turns" is the save's second line, the .D$$ size in records: 4519
 *     for KLAUS3 whatever the real turn count is.
 */
#include "klaus_endgame.h"

static void klaus_endgame(const char *arg)
{
    char name[256], *p, out[400];
    FILE *f;
    long turns = 0, base = 0;
    size_t i;
    int n;

    while (*arg == ' ') arg++;
    snprintf(name, sizeof name, "%s", *arg ? arg : "CLAUSE");
    for (p = name; *p; p++)
        if (*p == ' ' || *p == '\r' || *p == '\n') *p = 0;
    if (!strchr(name, '.')) {
        for (p = name; *p; p++) *p = toupper((unsigned char)*p);
        strncat(name, ".$AV", sizeof name - strlen(name) - 1);
    }
    f = fopen(name, "r");
    if (f == NULL) {
        snprintf(out, sizeof out, "[#endgame: cannot read %s]", name);
        writeln(out);
        return;
    }
    classic_in = f;
    classic_line_no = 0;
    for (n = 1; n <= 6; n++) {
        long v = classic_num();
        if (n == 2) turns = v;
        if (n == 6) base = v + 9;
    }
    fclose(f);
    classic_in = NULL;

    for (i = 0; i < sizeof klaus_endgame_text / sizeof *klaus_endgame_text; i++) {
        const char *s = klaus_endgame_text[i];
        char *o = out;
        while (*s && o < out + sizeof out - 16) {
            long add;
            char kind;
            if (*s == '@' && (s[1] == 'S' || s[1] == 's' || s[1] == 'T' || s[1] == 't')) {
                kind = s[1];
                s += 2;
                add = strtol(s, (char **)&s, 10);
                if (*s == '@') s++;
                o += sprintf(o, kind == 'S' ? "%4ld" : kind == 'T' ? "%5ld" : "%ld",
                             kind == 'S' || kind == 's' ? base + add : turns);
            } else
                *o++ = *s++;
        }
        *o = 0;
        writeln(out);
    }
}

char *agt_input(int in_type)
{
    for (;;) {
        char *s = gagt_harness_agt_input(in_type);
        if (in_type != 0 || s == NULL)
            return s;
        if (strncasecmp(s, "#classicsave", 12) == 0)
            classic_save(s + 12);
        else if (strncasecmp(s, "#classicrestore", 15) == 0)
            classic_restore(s + 15);
        else if (strncasecmp(s, "#endgame", 8) == 0)
            klaus_endgame(s + 8);
        else
            return s;
        free(s);
    }
}
