/* cli_glk.c - a minimal stdio-backed Glk for driving UnQuill headlessly.
 *
 * It implements just the subset of Glk that UnQuill uses, so that a test
 * can play a game from a script and compare what it printed:
 *
 *   - Text goes to stdout, whatever window it is printed in.
 *
 *   - Char and line input both read one line of stdin, so a script is
 *     always line-oriented: an empty line is a Return keypress, otherwise
 *     the first character is the key. At the end of stdin the program
 *     exits, and so it does when a game goes on printing (a megabyte)
 *     after stdin has ended without asking for input. A line read for
 *     line input is printed after the prompt, as a Glk library echoes
 *     what is typed, unless stdin is a terminal (which has shown it) or
 *     UNQUILL_CLI_NOECHO is set; a key press is not shown.
 *
 *   - Graphics windows are 512x384 pixels. What is drawn in one is hashed,
 *     and printed as "[pic HASH]" when the window is closed or before the
 *     next input, if anything was drawn since the last report.
 *
 *   - Built with SPATTERLIGHT (as make check does), the glkimp extras that
 *     UnQuill calls are stubs too: an image added from a file is hashed and
 *     printed as "[img HASH WxH]" where it is drawn, and a beep prints
 *     "[beep PITCH DURATION]". Delays, timers and VoiceOver are off. With
 *     UNQUILL_CLI_IMAGES set to a folder, each image is saved there too,
 *     named by its hash.
 *
 *   - With UNQUILL_CLI_PICTURES set to a folder, the game is loaded but not
 *     run: each location's picture is drawn with picture_render() and saved
 *     there as NNN.scr, a 6912-byte Spectrum screen, for the picture test
 *     (test/run_pictures.sh). Only the band the picture engine draws into
 *     is kept; the rest of the screen is zero, as test/mame/pictures.lua
 *     saves it.
 *
 *   - With UNQUILL_CLI_COLOURS set, and not empty, the game's colours
 *     start on, as after #colours on, so that the colour marks show.
 *
 *   - Saves go to "unquill-cli.sav" in the current folder, and a
 *     transcript to "unquill-cli.txt" (which stays empty: echo streams are
 *     not kept). Loading when there is no save file is a cancelled file
 *     dialog.
 *
 * test/Makefile builds it (make -C test unquill_cli); see test/run_tests.sh. Then:
 *
 *   printf '\n\n\nwest\ninventory\n' | test/build/unquill_cli GAME.t64
 */

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "unquill.h"
#include "decompressz80.h"
#include "glk.h"
#include "glkstart.h"
#include "input.h"
#include "picture.h"
#include "settings.h"
#include "colours.h"

glui32 gli_determinism = 1;   /* deterministic, for reproducible tests */
int gli_enable_graphics = 1;
int gli_slowdraw = 0;
int gli_sa_delays = 0;
int gli_voiceover_on = 0;
float gcellw = 8, gcellh = 16;

#define GFX_W 512
#define GFX_H 384

struct glk_window_struct {
    glui32 type;
    winid_t parent;
    unsigned long long hash;	/* of what was drawn in a graphics window */
    int drawn;			/* drawn in since the last report */
};

/* FNV-1a, 64 bits. */
static unsigned long long fnv(unsigned long long h, const void *data, size_t len)
{
    const unsigned char *p = data;
    if (!h)
	h = 0xcbf29ce484222325ULL;
    while (len--)
    {
	h ^= *p++;
	h *= 0x100000001b3ULL;
    }
    return h;
}

/* FNV's low bits mix poorly; the splitmix64 finaliser spreads them. */
static unsigned long long mix(unsigned long long h)
{
    h ^= h >> 30;
    h *= 0xbf58476d1ce4e5b9ULL;
    h ^= h >> 27;
    h *= 0x94d049bb133111ebULL;
    return h ^ (h >> 31);
}

static void report_drawing(winid_t win)
{
    if (win && win->type == wintype_Graphics && win->drawn)
    {
	printf("[pic %016llx]\n", mix(win->hash));
	win->drawn = 0;
    }
}

/* The open graphics windows, so their drawing can be reported before input. */
#define MAX_WINDOWS 16
static winid_t windows[MAX_WINDOWS];

static void report_all_drawing(void)
{
    int i;
    for (i = 0; i < MAX_WINDOWS; i++)
	report_drawing(windows[i]);
}

static void remove_tempdir(void);

void glk_exit(void)
{
    report_all_drawing();
    fflush(stdout);
    remove_tempdir();
    exit(0);
}

/* Text sent to a text grid (the status bar) is printed as one line,
 * "[status] text", when the game sets another window. */
static int in_grid = 0;

/* Some games end in a loop that prints for ever without reading input (The
 * Snow Queen's endings PAUSE and DESC again and again; on a Spectrum they
 * run until reset). With no timer here the pauses take no time, so once the
 * script is used up the loop would only stop at the file-size limit. So when
 * a megabyte has been printed since the last read, and stdin (a file or a
 * pipe, not a terminal) has nothing left, the program exits. */
#define OUTPUT_WITHOUT_READ_LIMIT (1L << 20)
static long output_since_read = 0;

static void count_output(size_t n)
{
    int c;

    output_since_read += (long)n;
    if (output_since_read < OUTPUT_WITHOUT_READ_LIMIT || isatty(0))
	return;
    output_since_read = 0;
    if ((c = getc(stdin)) != EOF)
    {
	ungetc(c, stdin);
	return;
    }
    fputs("\n[the game prints on without reading input; stdin has ended]\n",
	  stdout);
    glk_exit();
}

void glk_put_char(unsigned char ch) { putchar(ch); count_output(1); }
void glk_put_string(char *s) { fputs(s, stdout); count_output(strlen(s)); }

/* A character, as UTF-8. */
void glk_put_char_uni(glui32 ch)
{
    char b[4];
    int n;

    if (ch < 0x80)
	b[0] = (char)ch, n = 1;
    else if (ch < 0x800)
	b[0] = (char)(0xC0 | ch >> 6), b[1] = (char)(0x80 | (ch & 0x3F)), n = 2;
    else if (ch < 0x10000)
	b[0] = (char)(0xE0 | ch >> 12), b[1] = (char)(0x80 | (ch >> 6 & 0x3F)),
	b[2] = (char)(0x80 | (ch & 0x3F)), n = 3;
    else
	b[0] = (char)(0xF0 | ch >> 18), b[1] = (char)(0x80 | (ch >> 12 & 0x3F)),
	b[2] = (char)(0x80 | (ch >> 6 & 0x3F)),
	b[3] = (char)(0x80 | (ch & 0x3F)), n = 4;
    fwrite(b, 1, (size_t)n, stdout);
    count_output((size_t)n);
}
void glk_set_style(glui32 styl) { (void)styl; }

/* The window output goes to. Windows have no streams of their own here: a
 * window's stream is the window, under another name. */
static winid_t current_win = NULL;

strid_t glk_window_get_stream(winid_t win) { return (strid_t)(void *)win; }
strid_t glk_stream_get_current(void) { return (strid_t)(void *)current_win; }

/* Colours named for text, shown inline as {ink/paper} in hex, "-" for
 * the theme's (zcolor_Default), so that a golden shows each change. */
static void show_zcolor(glui32 c)
{
    if (c == zcolor_Default)
	fputs("-", stdout);
    else
	printf("%06x", (unsigned)c);
}

void garglk_set_zcolors_stream(strid_t str, glui32 fg, glui32 bg)
{
    (void)str;
    putchar('{');
    show_zcolor(fg);
    putchar('/');
    show_zcolor(bg);
    putchar('}');
}

void garglk_set_zcolors(glui32 fg, glui32 bg)
{
    garglk_set_zcolors_stream(glk_stream_get_current(), fg, bg);
}

void glk_set_window(winid_t win)
{
    int grid = win && win->type == wintype_TextGrid;

    current_win = win;
    if (in_grid && !grid)
	putchar('\n');
    else if (grid && !in_grid)
	fputs("[status] ", stdout);
    in_grid = grid;
}

winid_t glk_window_open(winid_t split, glui32 method, glui32 size,
			glui32 wintype, glui32 rock)
{
    int i;
    winid_t win;
    (void)method; (void)size; (void)rock;
    for (i = 0; i < MAX_WINDOWS && windows[i]; i++)
	;
    if (i == MAX_WINDOWS)
	return NULL;
    win = calloc(1, sizeof *win);
    if (!win)
	return NULL;
    win->type = wintype;
    win->parent = split;
    windows[i] = win;
    return win;
}

void glk_window_close(winid_t win, stream_result_t *result)
{
    int i;
    if (result)
    {
	result->readcount = 0;
	result->writecount = 0;
    }
    if (!win)
	return;
    report_drawing(win);
    for (i = 0; i < MAX_WINDOWS; i++)
    {
	if (windows[i] == win)
	    windows[i] = NULL;
	else if (windows[i] && windows[i]->parent == win)
	    windows[i]->parent = NULL;
    }
    if (current_win == win)
	current_win = NULL;
    free(win);
}

void glk_window_clear(winid_t win)
{
    if (win && win->type == wintype_Graphics)
    {
	win->hash = 0;
	win->drawn = 1;
    }
    else if (!win || win->type != wintype_TextGrid)
	fputs("\n", stdout);
}

/* A graphics window is GFX_W x GFX_H pixels. Text windows report no size:
 * the status grid has none in UnQuill anyway. */
void glk_window_get_size(winid_t win, glui32 *widthptr, glui32 *heightptr)
{
    int graphics = win && win->type == wintype_Graphics;
    if (widthptr)
	*widthptr = graphics ? GFX_W : 0;
    if (heightptr)
	*heightptr = graphics ? GFX_H : 0;
}

winid_t glk_window_get_parent(winid_t win) { return win ? win->parent : NULL; }
void glk_window_set_arrangement(winid_t win, glui32 method, glui32 size, winid_t keywin)
{ (void)win; (void)method; (void)size; (void)keywin; }
void glk_window_move_cursor(winid_t win, glui32 xpos, glui32 ypos)
{ (void)win; (void)xpos; (void)ypos; }

void glk_window_fill_rect(winid_t win, glui32 color, glsi32 left, glsi32 top,
			  glui32 width, glui32 height)
{
    glsi32 rect[5];
    if (!win)
	return;
    rect[0] = (glsi32)color;
    rect[1] = left;
    rect[2] = top;
    rect[3] = (glsi32)width;
    rect[4] = (glsi32)height;
    win->hash = fnv(win->hash, rect, sizeof rect);
    win->drawn = 1;
}

void glk_window_set_background_color(winid_t win, glui32 color)
{ (void)win; (void)color; }

glui32 glk_style_measure(winid_t win, glui32 styl, glui32 hint, glui32 *result)
{ (void)win; (void)styl; (void)hint; (void)result; return 0; }

glui32 glk_gestalt(glui32 sel, glui32 val)
{
    (void)val;
    switch (sel)
    {
    case gestalt_Graphics:
    case gestalt_DrawImage:
    case gestalt_Unicode:
	return 1;
    default:
	return 0;
    }
}

glui32 glk_gestalt_ext(glui32 sel, glui32 val, glui32 *arr, glui32 len)
{ (void)arr; (void)len; return glk_gestalt(sel, val); }

void glk_request_timer_events(glui32 millisecs) { (void)millisecs; }

/* --- glkimp extras that UnQuill calls when built with SPATTERLIGHT -------- */

void garglk_set_program_name(const char *name) { (void)name; }

void win_beep_spectrum(int pitch, int duration)
{
    printf("[beep %d %d]\n", pitch, duration);
}

/* The session's temp folder, as glkimp makes one: a new folder in TMPDIR,
 * removed with what is in it (the glyph file) at glk_exit(). */
char tempdir[1024];

void gettempdir(void)
{
    const char *folder = getenv("TMPDIR");

    if (tempdir[0])
	return;
    if (!folder || !folder[0])
	folder = "/tmp";
    snprintf(tempdir, sizeof tempdir, "%s%sunquill-cli.XXXXXX", folder,
	     folder[strlen(folder) - 1] == '/' ? "" : "/");
    if (!mkdtemp(tempdir))
	tempdir[0] = '\0';
    else
	atexit(remove_tempdir);
}

static void remove_tempdir(void)
{
    DIR *dir;
    struct dirent *entry;
    char path[2048];

    if (!tempdir[0] || !(dir = opendir(tempdir)))
	return;
    while ((entry = readdir(dir)))
	if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, ".."))
	{
	    snprintf(path, sizeof path, "%s/%s", tempdir, entry->d_name);
	    remove(path);
	}
    closedir(dir);
    rmdir(tempdir);
    tempdir[0] = '\0';
}

/* An image is known by the hash of its bytes, kept by resource number. */
#define MAX_IMAGES 1024
static unsigned long long image_hash[MAX_IMAGES];
static glui32 image_count;

glui32 gli_add_resource_from_path(glui32 usage, const char *path,
				  glui32 offset, glui32 length)
{
    FILE *f;
    unsigned char *data;
    glui32 id;
    (void)usage;

    if (image_count + 1 >= MAX_IMAGES)
    {
	/* Said once, in the transcript: a game that gets here is making
	 * the same pictures again (what drew "?" for Sub Sunk's glyphs). */
	static int said = 0;
	if (!said++)
	    printf("[too many images]\n");
	return 0;
    }
    if (!(f = fopen(path, "rb")))
	return 0;
    data = malloc(length ? length : 1);
    if (!data || fseek(f, (long)offset, SEEK_SET)
	|| fread(data, 1, length, f) != length)
    {
	free(data);
	fclose(f);
	return 0;
    }
    fclose(f);
    id = ++image_count;
    image_hash[id] = mix(fnv(0, data, length));
    if (getenv("UNQUILL_CLI_IMAGES"))
    {
	/* keep the image, to look at, as UNQUILL_CLI_IMAGES/HASH */
	char name[1024];
	snprintf(name, sizeof name, "%s/%016llx", getenv("UNQUILL_CLI_IMAGES"),
		 image_hash[id]);
	if ((f = fopen(name, "wb")))
	{
	    fwrite(data, 1, length, f);
	    fclose(f);
	}
    }
    free(data);
    return id;
}

glui32 glk_image_draw_scaled(winid_t win, glui32 image, glsi32 val1,
			     glsi32 val2, glui32 width, glui32 height)
{
    (void)win; (void)val2;
    if (!image || image > image_count)
	return 0;
    printf("[img %016llx %ux%u%s]", image_hash[image], width, height,
	   val1 == imagealign_MarginLeft ? " left"
	   : val1 == imagealign_MarginRight ? " right" : "");
    return 1;
}

/* A margin picture's end: the text goes on below it. */
void glk_window_flow_break(winid_t win)
{
    (void)win;
    printf("[break]");
}

/* --- input --------------------------------------------------------------- */

static int   pending_char = 0;
static int   pending_line = 0;
static char *line_buf = NULL;
static glui32 line_cap = 0;

void glk_request_char_event(winid_t win) { (void)win; pending_char = 1; }
void glk_cancel_char_event(winid_t win) { (void)win; pending_char = 0; }
void glk_request_line_event(winid_t win, char *buf, glui32 maxlen, glui32 initlen)
{ (void)win; (void)initlen; pending_line = 1; line_buf = buf; line_cap = maxlen; }

/* A line of Unicode: stdin is read as UTF-8 (a byte that isn't is taken as
 * Latin-1). */
static glui32 *line_ubuf = NULL;
void glk_request_line_event_uni(winid_t win, glui32 *buf, glui32 maxlen,
				glui32 initlen)
{
    (void)win; (void)initlen;
    pending_line = 1;
    line_ubuf = buf;
    line_cap = maxlen;
}

static glui32 decode_utf8(const char *s, glui32 *out, glui32 cap)
{
    const unsigned char *p = (const unsigned char *)s;
    glui32 n = 0;

    while (*p && n < cap)
    {
	glui32 c = *p, k = 0, i;
	if (c >= 0xF8)
	    k = 0;
	else if (c >= 0xF0)
	    k = 3, c &= 0x07;
	else if (c >= 0xE0)
	    k = 2, c &= 0x0F;
	else if (c >= 0xC0)
	    k = 1, c &= 0x1F;
	for (i = 1; i <= k; i++)
	    if ((p[i] & 0xC0) != 0x80)
		break;
	if (i <= k)	/* not UTF-8 */
	    k = 0, c = *p;
	for (i = 1; i <= k; i++)
	    c = c << 6 | (p[i] & 0x3F);
	out[n++] = c;
	p += k + 1;
    }
    return n;
}

/* Read one line of stdin, without its line feed. */
static int read_line(char *buf, size_t cap)
{
    size_t n;
    output_since_read = 0;
    if (!fgets(buf, (int)cap, stdin))
	return 0;
    n = strlen(buf);
    if (n && buf[n - 1] == '\n')
	buf[--n] = '\0';
    return 1;
}

/* Show the line a line input read, so a transcript has the commands. */
static void echo_line(const char *line)
{
    static int echo = -1;
    if (echo < 0)
	echo = !isatty(0) && !getenv("UNQUILL_CLI_NOECHO");
    if (echo)
	printf("%s\n", line);
}

void glk_select(event_t *event)
{
    memset(event, 0, sizeof(*event));
    report_all_drawing();

    if (pending_char)
    {
	char buf[256];
	pending_char = 0;
	if (!read_line(buf, sizeof(buf)))
	    glk_exit();
	event->type = evtype_CharInput;
	event->val1 = (buf[0] == '\0') ? keycode_Return : (glui32)(unsigned char)buf[0];
	return;
    }
    if (pending_line)
    {
	pending_line = 0;
	event->type = evtype_LineInput;
	if (line_ubuf)
	{
	    char buf[1024];
	    if (!read_line(buf, sizeof buf))
		glk_exit();
	    echo_line(buf);
	    event->val1 = decode_utf8(buf, line_ubuf, line_cap);
	    line_ubuf = NULL;
	    return;
	}
	if (!read_line(line_buf, line_cap))
	    glk_exit();
	echo_line(line_buf);
	event->val1 = (glui32)strlen(line_buf);
	return;
    }
    event->type = evtype_None;
}

/* --- file references and streams: a fixed file name for each use ------- */

#define SAVE_NAME "unquill-cli.sav"
#define TRANSCRIPT_NAME "unquill-cli.txt"

struct glk_fileref_struct {
    const char *name;
};
static struct glk_fileref_struct save_fref = { SAVE_NAME };
static struct glk_fileref_struct transcript_fref = { TRANSCRIPT_NAME };

/* Asking to read a file that isn't there is taken as the player cancelling
 * the dialog, as they would in the app: a game that asks for a saved
 * position until it gets one (Very Big Cave Adventure part 2) then ends. */
frefid_t glk_fileref_create_by_prompt(glui32 usage, glui32 fmode, glui32 rock)
{
    frefid_t fref;
    FILE *f;
    (void)rock;
    fref = (usage & fileusage_TypeMask) == fileusage_SavedGame
	       ? &save_fref : &transcript_fref;
    if (fmode == filemode_Read)
    {
	if (!(f = fopen(fref->name, "rb")))
	    return NULL;
	fclose(f);
    }
    return fref;
}
/* A named file is in the current folder, as the save file is. */
frefid_t glk_fileref_create_by_name(glui32 usage, char *name, glui32 rock)
{
    static char named[256];
    static struct glk_fileref_struct named_fref = { named };
    (void)usage; (void)rock;
    snprintf(named, sizeof named, "%s", name);
    return &named_fref;
}
glui32 glk_fileref_does_file_exist(frefid_t fref)
{
    FILE *f = fref ? fopen(fref->name, "rb") : NULL;
    if (f)
	fclose(f);
    return f != NULL;
}
void glk_fileref_destroy(frefid_t fref) { (void)fref; }

struct glk_stream_struct {
    FILE *f;
};

strid_t glk_stream_open_file(frefid_t fileref, glui32 fmode, glui32 rock)
{
    strid_t str;
    FILE *f;
    (void)rock;
    if (!fileref || !(f = fopen(fileref->name, fmode == filemode_Read ? "rb" : "wb")))
	return NULL;
    if (!(str = malloc(sizeof *str)))
    {
	fclose(f);
	return NULL;
    }
    str->f = f;
    return str;
}

void glk_put_buffer_stream(strid_t str, char *buf, glui32 len)
{
    if (str)
	fwrite(buf, 1, len, str->f);
}

glui32 glk_get_buffer_stream(strid_t str, char *buf, glui32 len)
{
    return str ? (glui32)fread(buf, 1, len, str->f) : 0;
}

void glk_stream_close(strid_t str, stream_result_t *result)
{
    if (result)
    {
	result->readcount = 0;
	result->writecount = 0;
    }
    if (str)
    {
	fclose(str->f);
	free(str);
    }
}

void glk_window_set_echo_stream(winid_t win, strid_t str)
{ (void)win; (void)str; }

/* --- entry point --------------------------------------------------------- */

/* Write every location's picture to `dir`, as described at the top. */
static int dump_pictures(const char *dir)
{
    static uchar scr[ZX_SCREEN_SIZE], out[ZX_SCREEN_SIZE];
    int loc, band, r, n = 0;
    char path[1024];
    FILE *f;

    unquill_load();
    for (loc = 0; loc < 256; loc++)
    {
	band = picture_render((uchar)loc, scr);
	if (!band)
	    continue;
	memset(out, 0, sizeof out);
	for (r = 0; r < band; r++)
	{
	    int off = (r & 0xC0) << 5 | (r & 7) << 8 | (r & 0x38) << 2;
	    memcpy(out + off, scr + off, ZX_SCREEN_COLS);
	}
	memcpy(out + ZX_BITMAP_SIZE, scr + ZX_BITMAP_SIZE,
	       (size_t)(band / 8 * ZX_SCREEN_COLS));
	snprintf(path, sizeof path, "%s/%03d.scr", dir, loc);
	f = fopen(path, "wb");
	if (!f || fwrite(out, 1, sizeof out, f) != sizeof out)
	{
	    perror(path);
	    return 1;
	}
	fclose(f);
	n++;
    }
    fprintf(stderr, "unquill_cli: %d pictures\n", n);
    return 0;
}

int main(int argc, char **argv)
{
    glkunix_startup_t data;
    data.argc = argc;
    data.argv = argv;
    if (!glkunix_startup_code(&data))
	return 1;
    if (getenv("UNQUILL_CLI_PICTURES"))
	return dump_pictures(getenv("UNQUILL_CLI_PICTURES"));
    /* The game's colours start off, as in the interpreter, and the colour
     * marks show only where a test asks for them (UNQUILL_CLI_COLOURS, or
     * #colours on). */
    if (getenv("UNQUILL_CLI_COLOURS") && *getenv("UNQUILL_CLI_COLOURS"))
	colour_mode = 1;
    glk_main();
    report_all_drawing();
    return 0;
}
