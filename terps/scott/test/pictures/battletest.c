/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/* Battle harness: plays Seas of Blood's dice battles through the real
   interpreter (glk_main) and writes down everything the player would see.

   scenetest.c cannot do this: its build wins every battle at once (AUTOWIN),
   and its window layer keeps only the pixels of one graphics window. Here the
   interpreter is built without AUTOWIN, with -include battle_glk.h, and talks
   to the window layer below. That one lays the windows out as a Glk library
   does (a tree of pair windows: fixed and proportional splits, in character
   cells for the text windows and pixels for the graphics windows), keeps the
   characters of every text grid with its cursor, and the pixels of every
   graphics window. What is written to a window goes to a cheapglk memory
   stream, which is emptied into the grid at the cursor whenever the cursor
   moves, the window is cleared or closed, or the game waits for an event.

   The output, on stdout, is a transcript in which nothing that changes on
   the screen is left out:
     - the text of the main window, as it is printed, and "<clear Bottom>"
       where it is cleared;
     - "@ timer", "@ key Return", "@ line LOOK", "@ arrange 800x400": every
       event, as it is handed to the game;
     - after every event, what it changed: the window layout when that
       changed, every text grid row that changed ("  Top 1 |...|"), and the
       CRC of every graphics window whose pixels changed;
     - at "!screen" (or after every event, with -a), every window whole, the
       small graphics windows (the dice) as run-length coded pixel rows.
   test/pictures/Makefile compares it with a golden transcript.

     battletest [-a] <file.battle>

   The .battle script is the .scene format of scenetest.c, less the picture
   checks: one line of input per line (a command for line input, the first
   character for a key press, an empty line for Return), "#" comments, and:
     !game FILE        the game, next to the script
     !args -w ...      interpreter options (-w: no split screen)
     !tick N           hand the game N timer events before the next input
     !resize W H       make the screen W x H pixels and send an arrange event
     !screen           print every window whole
     !room N, !item I ROOM, !counter C V, !flag F
                       set the game state, as in scenetest.c

   The screen starts 640 x 400 pixels, the character cell 8 x 16 pixels. */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include "glk.h"
#include "glkstart.h"

#include "scott.h"
#include "scott_display.h"

extern void gli_initialize_misc(void);
extern int gli_determinism;
extern void glk_main(void);

/* ---- Script --------------------------------------------------------------- */

static char **script;
static int script_len, script_pos;
static const char *script_path;
static char script_dir[1024];
static int dump_every_event;

static void load_script(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) {
        perror(path);
        exit(2);
    }
    char line[1024];
    int cap = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (line[0] == '#')
            continue;
        if (script_len == cap)
            script = realloc(script, (cap = cap ? cap * 2 : 64) * sizeof *script);
        script[script_len++] = strdup(line);
    }
    fclose(f);

    const char *slash = strrchr(path, '/');
    size_t dirlen = slash ? (size_t)(slash - path + 1) : 0;
    if (dirlen >= sizeof script_dir)
        dirlen = sizeof script_dir - 1;
    memcpy(script_dir, path, dirlen);
    script_dir[dirlen] = 0;
}

static void script_error(const char *msg)
{
    fflush(stdout);
    fprintf(stderr, "%s:%d: %s\n", script_path, script_pos, msg);
    exit(1);
}

/* ---- Output --------------------------------------------------------------- */

static int at_line_start = 1;

static void put_utf8(glui32 c)
{
    if (c < 0x80) {
        putchar((int)c);
    } else if (c < 0x800) {
        putchar(0xc0 | (c >> 6));
        putchar(0x80 | (c & 0x3f));
    } else if (c < 0x10000) {
        putchar(0xe0 | (c >> 12));
        putchar(0x80 | ((c >> 6) & 0x3f));
        putchar(0x80 | (c & 0x3f));
    } else {
        putchar(0xf0 | (c >> 18));
        putchar(0x80 | ((c >> 12) & 0x3f));
        putchar(0x80 | ((c >> 6) & 0x3f));
        putchar(0x80 | (c & 0x3f));
    }
    at_line_start = (c == '\n');
}

/* Start a line of the harness's own, after whatever the game has printed. */
static void new_line(void)
{
    if (!at_line_start)
        put_utf8('\n');
}

/* ---- Windows -------------------------------------------------------------- */

#define CELL_W 8
#define CELL_H 16
#define MAX_COLS 160
#define MAX_ROWS 64
#define STREAM_CHARS 65536
#define DEFAULT_BACKGROUND 0xffffff
/* What glk_style_measure reports as the text background: not the default
   background of a graphics window, so that a window that should have been
   given it and cleared does not look right by accident. */
#define TEXT_BACKGROUND 0x202020
/* The graphics windows printed pixel by pixel at !screen: the dice. */
#define MAX_PRINTED_WIDTH 200

typedef struct bwin {
    glui32 type, rock;
    struct bwin *parent;
    /* A pair window: child1 is the window that was split, child2 the one
       that was opened; key gives the size of the split. */
    struct bwin *child1, *child2, *key;
    glui32 method, size;
    int x, y, w, h;

    /* Text windows: everything written goes to the memory stream str,
       until flush() moves it into the grid (or the transcript). */
    strid_t str;
    glui32 *strbuf;
    glui32 grid[MAX_ROWS][MAX_COLS];
    int cols, rows, curx, cury;

    /* Graphics windows. */
    uint32_t *canvas;
    int cw, ch;
    glui32 background;

    int char_request, line_request;
    glui32 *linebuf, linemax;

    /* What was last printed of the window, to print only what changed. */
    char *shown[MAX_ROWS];
    uLong shown_crc;
    int shown_valid;
} bwin;

#define MAX_WINDOWS 64
static bwin *windows[MAX_WINDOWS]; /* the leaves, in the order they were opened */
static bwin *root;
static int screen_w = 640, screen_h = 400;
static char shown_layout[4096];
static glui32 timer_ms;

static int is_text(const bwin *win)
{
    return win->type == wintype_TextGrid || win->type == wintype_TextBuffer;
}

static void flush(bwin *win);

static void grid_clear(bwin *win)
{
    for (int y = 0; y < MAX_ROWS; y++)
        for (int x = 0; x < MAX_COLS; x++)
            win->grid[y][x] = ' ';
    win->curx = win->cury = 0;
}

static void canvas_fill(bwin *win, glui32 colour)
{
    for (int i = 0; i < win->cw * win->ch; i++)
        win->canvas[i] = colour;
}

/* A window has been given a new size. A text grid keeps the characters that
   still fit, a graphics window the pixels; the rest is blank. */
static void resized(bwin *win)
{
    if (win->type == wintype_TextGrid || win->type == wintype_TextBuffer) {
        int cols = win->w / CELL_W, rows = win->h / CELL_H;
        if (cols > MAX_COLS)
            cols = MAX_COLS;
        if (rows > MAX_ROWS)
            rows = MAX_ROWS;
        for (int y = 0; y < MAX_ROWS; y++)
            for (int x = 0; x < MAX_COLS; x++)
                if (x >= cols || y >= rows)
                    win->grid[y][x] = ' ';
        win->cols = cols;
        win->rows = rows;
    } else if (win->type == wintype_Graphics && (win->cw != win->w || win->ch != win->h)) {
        uint32_t *canvas = malloc(sizeof *canvas * (win->w * win->h + 1));
        for (int y = 0; y < win->h; y++)
            for (int x = 0; x < win->w; x++)
                canvas[y * win->w + x] = (x < win->cw && y < win->ch)
                    ? win->canvas[y * win->cw + x] : win->background;
        free(win->canvas);
        win->canvas = canvas;
        win->cw = win->w;
        win->ch = win->h;
    }
}

/* The Glk layout: a pair window gives the window it was opened as (child2)
   the part of its box on the side of the split, as large as the key window
   asks (in its own units: cells of text, pixels of graphics) or the
   percentage of a proportional split; the rest goes to child1. */
static void layout(bwin *win, int x, int y, int w, int h)
{
    win->x = x;
    win->y = y;
    win->w = w;
    win->h = h;
    if (win->type != wintype_Pair) {
        resized(win);
        return;
    }
    glui32 dir = win->method & winmethod_DirMask;
    int vertical = (dir == winmethod_Left || dir == winmethod_Right);
    int backward = (dir == winmethod_Left || dir == winmethod_Above);
    int diff = vertical ? w : h;
    int split = 0;
    if ((win->method & winmethod_DivisionMask) == winmethod_Proportional) {
        split = diff * (int)win->size / 100;
    } else if (win->key) {
        if (win->key->type == wintype_Graphics)
            split = (int)win->size;
        else if (is_text(win->key))
            split = (int)win->size * (vertical ? CELL_W : CELL_H);
    }
    if (split > diff)
        split = diff;
    if (split < 0)
        split = 0;
    int first = backward ? split : diff - split;
    bwin *one = backward ? win->child2 : win->child1;
    bwin *two = backward ? win->child1 : win->child2;
    if (vertical) {
        layout(one, x, y, first, h);
        layout(two, x + first, y, w - first, h);
    } else {
        layout(one, x, y, w, first);
        layout(two, x, y + first, w, h - first);
    }
}

static void flush_all(void)
{
    for (int i = 0; i < MAX_WINDOWS; i++)
        if (windows[i])
            flush(windows[i]);
}

static void relayout(void)
{
    flush_all();
    if (root)
        layout(root, 0, 0, screen_w, screen_h);
}

winid_t bglk_window_open(winid_t split, glui32 method, glui32 size, glui32 wintype, glui32 rock)
{
    bwin *old = (bwin *)split;
    if (!old && root)
        return NULL;
    int slot = 0;
    while (slot < MAX_WINDOWS && windows[slot])
        slot++;
    if (slot == MAX_WINDOWS) {
        fprintf(stderr, "battletest: too many windows\n");
        exit(2);
    }
    bwin *win = calloc(1, sizeof *win);
    win->type = wintype;
    win->rock = rock;
    win->background = DEFAULT_BACKGROUND;
    if (is_text(win)) {
        win->strbuf = malloc(sizeof(glui32) * STREAM_CHARS);
        win->str = glk_stream_open_memory_uni(win->strbuf, STREAM_CHARS, filemode_Write, 0);
        grid_clear(win);
    } else if (wintype == wintype_Graphics) {
        win->canvas = malloc(sizeof *win->canvas);
    }
    windows[slot] = win;

    if (!old) {
        root = win;
    } else {
        bwin *pair = calloc(1, sizeof *pair);
        pair->type = wintype_Pair;
        pair->method = method;
        pair->size = size;
        pair->key = win;
        pair->child1 = old;
        pair->child2 = win;
        pair->parent = old->parent;
        if (!old->parent)
            root = pair;
        else if (old->parent->child1 == old)
            old->parent->child1 = pair;
        else
            old->parent->child2 = pair;
        old->parent = win->parent = pair;
    }
    relayout();
    return (winid_t)win;
}

static void forget_key(bwin *pair, bwin *win)
{
    for (; pair; pair = pair->parent)
        if (pair->key == win)
            pair->key = NULL;
}

void bglk_window_close(winid_t w, stream_result_t *result)
{
    bwin *win = (bwin *)w;
    if (result)
        result->readcount = result->writecount = 0;
    if (!win)
        return;
    flush(win);
    bwin *pair = win->parent;
    if (!pair) {
        root = NULL;
    } else {
        bwin *sibling = pair->child1 == win ? pair->child2 : pair->child1;
        sibling->parent = pair->parent;
        if (!pair->parent)
            root = sibling;
        else if (pair->parent->child1 == pair)
            pair->parent->child1 = sibling;
        else
            pair->parent->child2 = sibling;
        forget_key(pair->parent, win);
        free(pair);
    }
    for (int i = 0; i < MAX_WINDOWS; i++)
        if (windows[i] == win)
            windows[i] = NULL;
    if (win->str)
        glk_stream_close(win->str, NULL);
    free(win->strbuf);
    free(win->canvas);
    for (int y = 0; y < MAX_ROWS; y++)
        free(win->shown[y]);
    free(win);
    relayout();
}

winid_t bglk_window_iterate(winid_t w, glui32 *rock)
{
    int i = 0;
    if (w)
        for (i = 1; i <= MAX_WINDOWS; i++)
            if (windows[i - 1] == (bwin *)w)
                break;
    for (; i < MAX_WINDOWS; i++)
        if (windows[i]) {
            if (rock)
                *rock = windows[i]->rock;
            return (winid_t)windows[i];
        }
    return NULL;
}

winid_t FindGlkWindowWithRock(glui32 rock)
{
    for (int i = 0; i < MAX_WINDOWS; i++)
        if (windows[i] && windows[i]->rock == rock)
            return (winid_t)windows[i];
    return NULL;
}

static const char *name_of(const bwin *win);

void bglk_window_clear(winid_t w)
{
    bwin *win = (bwin *)w;
    if (!win)
        return;
    flush(win);
    if (win->type == wintype_TextGrid) {
        grid_clear(win);
    } else if (win->type == wintype_TextBuffer) {
        new_line();
        printf("<clear %s>\n", name_of(win));
        at_line_start = 1;
    } else if (win->type == wintype_Graphics) {
        canvas_fill(win, win->background);
    }
}

void bglk_window_get_size(winid_t w, glui32 *width, glui32 *height)
{
    bwin *win = (bwin *)w;
    int gw = 0, gh = 0;
    if (win && is_text(win)) {
        gw = win->cols;
        gh = win->rows;
    } else if (win && win->type == wintype_Graphics) {
        gw = win->w;
        gh = win->h;
    }
    if (width)
        *width = gw;
    if (height)
        *height = gh;
}

winid_t bglk_window_get_parent(winid_t w)
{
    return w ? (winid_t)((bwin *)w)->parent : NULL;
}

void bglk_window_set_arrangement(winid_t w, glui32 method, glui32 size, winid_t key)
{
    bwin *pair = (bwin *)w;
    if (!pair || pair->type != wintype_Pair)
        return;
    pair->method = method;
    pair->size = size;
    if (key)
        pair->key = (bwin *)key;
    relayout();
}

strid_t bglk_window_get_stream(winid_t w)
{
    return w ? ((bwin *)w)->str : NULL;
}

void bglk_window_set_echo_stream(winid_t w, strid_t str)
{
    (void)w;
    (void)str;
}

void bglk_set_window(winid_t w)
{
    glk_stream_set_current(w ? ((bwin *)w)->str : NULL);
}

void bglk_window_move_cursor(winid_t w, glui32 x, glui32 y)
{
    bwin *win = (bwin *)w;
    if (!win || win->type != wintype_TextGrid)
        return;
    flush(win);
    win->curx = (int)x;
    win->cury = (int)y;
}

void bglk_window_set_background_color(winid_t w, glui32 colour)
{
    if (w)
        ((bwin *)w)->background = colour & 0xffffff;
}

void bglk_window_fill_rect(winid_t w, glui32 colour, glsi32 left, glsi32 top, glui32 width, glui32 height)
{
    bwin *win = (bwin *)w;
    if (!win || win->type != wintype_Graphics)
        return;
    for (glsi32 y = top; y < top + (glsi32)height; y++)
        for (glsi32 x = left; x < left + (glsi32)width; x++)
            if (x >= 0 && x < win->cw && y >= 0 && y < win->ch)
                win->canvas[y * win->cw + x] = colour & 0xffffff;
}

glui32 bglk_style_measure(winid_t w, glui32 style, glui32 hint, glui32 *result)
{
    (void)w;
    (void)style;
    if (hint == stylehint_BackColor && result) {
        *result = TEXT_BACKGROUND;
        return 1;
    }
    return 0;
}

glui32 bglk_gestalt_ext(glui32 sel, glui32 val, glui32 *arr, glui32 arrlen)
{
    switch (sel) {
    case gestalt_Graphics:
    case gestalt_DrawImage:
    case gestalt_GraphicsCharInput:
    case gestalt_Timer:
        return 1;
    }
    return glk_gestalt_ext(sel, val, arr, arrlen);
}

glui32 bglk_gestalt(glui32 sel, glui32 val)
{
    return bglk_gestalt_ext(sel, val, NULL, 0);
}

/* Move what has been written to a text window out of its memory stream:
   into the grid at the cursor, as a Glk text grid places it (wrapping at
   the right edge, dropping what falls below the last row), or, for the
   text buffer, into the transcript. */
static void flush(bwin *win)
{
    if (!win->str)
        return;
    glui32 n = glk_stream_get_position(win->str);
    if (n > STREAM_CHARS)
        n = STREAM_CHARS;
    for (glui32 i = 0; i < n; i++) {
        glui32 c = win->strbuf[i];
        if (win->type == wintype_TextBuffer) {
            put_utf8(c);
            continue;
        }
        if (c == '\n') {
            win->curx = 0;
            win->cury++;
            continue;
        }
        if (win->cols <= 0)
            continue;
        while (win->curx >= win->cols) {
            win->curx -= win->cols;
            win->cury++;
        }
        if (win->cury >= win->rows)
            continue;
        win->grid[win->cury][win->curx++] = c;
    }
    glk_stream_set_position(win->str, 0, seekmode_Start);
}

/* ---- What the screen shows -------------------------------------------------- */

static const char *name_of(const bwin *win)
{
    static char name[8][64];
    static int which;
    char *s = name[which++ & 7];
    if ((winid_t)win == Bottom)
        return "Bottom";
    if ((winid_t)win == Top)
        return "Top";
    if ((winid_t)win == Graphics)
        return "Graphics";
    /* The windows the interpreter keeps to itself (the battle's) are named by
       where they are: that only changes when the layout does. */
    snprintf(s, 64, "%s@%d,%d", win->type == wintype_Graphics ? "graphics" : "grid", win->x, win->y);
    return s;
}

/* The windows in the order they are on the screen. */
static int screen_order(const void *a, const void *b)
{
    const bwin *p = *(const bwin *const *)a, *q = *(const bwin *const *)b;
    if (p->y != q->y)
        return p->y - q->y;
    return p->x - q->x;
}

static int sorted_windows(bwin **out)
{
    int n = 0;
    for (int i = 0; i < MAX_WINDOWS; i++)
        if (windows[i])
            out[n++] = windows[i];
    qsort(out, n, sizeof *out, screen_order);
    return n;
}

static char *row_text(const bwin *win, int y)
{
    static char buf[MAX_COLS * 4 + 8];
    char *p = buf;
    int end = win->cols;
    while (end > 0 && win->grid[y][end - 1] == ' ')
        end--;
    for (int x = 0; x < end; x++) {
        glui32 c = win->grid[y][x];
        if (c < 0x80) {
            *p++ = (char)c;
        } else if (c < 0x800) {
            *p++ = (char)(0xc0 | (c >> 6));
            *p++ = (char)(0x80 | (c & 0x3f));
        } else {
            *p++ = (char)(0xe0 | ((c >> 12) & 0x0f));
            *p++ = (char)(0x80 | ((c >> 6) & 0x3f));
            *p++ = (char)(0x80 | (c & 0x3f));
        }
    }
    *p = 0;
    return buf;
}

static uLong canvas_crc(const bwin *win)
{
    uLong crc = crc32(0, NULL, 0);
    uint8_t size[4] = { win->cw >> 8, win->cw, win->ch >> 8, win->ch };
    crc = crc32(crc, size, 4);
    for (int i = 0; i < win->cw * win->ch; i++) {
        uint8_t rgb[3] = { win->canvas[i] >> 16, win->canvas[i] >> 8, win->canvas[i] };
        crc = crc32(crc, rgb, 3);
    }
    return crc;
}

static void describe_layout(char *out, size_t size)
{
    bwin *list[MAX_WINDOWS];
    int n = sorted_windows(list);
    size_t len = 0;
    out[0] = 0;
    for (int i = 0; i < n && len < size; i++) {
        const bwin *win = list[i];
        if (win->type == wintype_Graphics)
            len += snprintf(out + len, size - len, "%s%s graphics %dx%d at %d,%d", i ? " | " : "",
                name_of(win), win->w, win->h, win->x, win->y);
        else
            len += snprintf(out + len, size - len, "%s%s %s %dx%d at %d,%d", i ? " | " : "",
                name_of(win), win->type == wintype_TextGrid ? "grid" : "buffer",
                win->cols, win->rows, win->x, win->y);
    }
}

/* A graphics window as rows of runs: "a12b8a12" is 12 pixels of colour a,
   8 of b and 12 of a again; "x5" after a row repeats it five times. */
static void print_pixels(const bwin *win)
{
    uint32_t colours[26];
    int ncolours = 0;
    char *prev = NULL;
    int repeat = 0;
    size_t cap = (size_t)win->cw * 12 + 16;
    char *line = malloc(cap);
    for (int y = 0; y <= win->ch; y++) {
        line[0] = 0;
        if (y < win->ch) {
            size_t len = 0;
            for (int x = 0; x < win->cw;) {
                uint32_t c = win->canvas[y * win->cw + x];
                int run = 1;
                while (x + run < win->cw && win->canvas[y * win->cw + x + run] == c)
                    run++;
                int k = 0;
                while (k < ncolours && colours[k] != c)
                    k++;
                if (k == ncolours && ncolours < 26)
                    colours[ncolours++] = c;
                len += snprintf(line + len, cap - len, "%c%d", k < 26 ? 'a' + k : '?', run);
                x += run;
            }
        }
        if (prev && y < win->ch && strcmp(prev, line) == 0) {
            repeat++;
            continue;
        }
        if (prev) {
            if (repeat > 1)
                printf("    %s x%d\n", prev, repeat);
            else
                printf("    %s\n", prev);
            free(prev);
        }
        prev = strdup(line);
        repeat = 1;
    }
    free(prev);
    free(line);
    printf("    colours:");
    for (int k = 0; k < ncolours; k++)
        printf(" %c=#%06x", 'a' + k, colours[k]);
    printf("\n");
}

/* Print what has changed on the screen since the last time, or (whole) all
   of it. Either way, remember it as shown. */
static void show_screen(int whole)
{
    flush_all();
    char layout_now[sizeof shown_layout];
    describe_layout(layout_now, sizeof layout_now);
    if (whole || strcmp(layout_now, shown_layout) != 0) {
        new_line();
        printf("  layout: %s\n", layout_now);
        strcpy(shown_layout, layout_now);
    }
    bwin *list[MAX_WINDOWS];
    int n = sorted_windows(list);
    for (int i = 0; i < n; i++) {
        bwin *win = list[i];
        if (win->type == wintype_TextGrid) {
            for (int y = 0; y < win->rows; y++) {
                const char *text = row_text(win, y);
                const char *before = win->shown[y] ? win->shown[y] : "";
                if (!whole && strcmp(text, before) == 0)
                    continue;
                new_line();
                printf("  %s %d |%s|\n", name_of(win), y, text);
                free(win->shown[y]);
                win->shown[y] = strdup(text);
            }
            for (int y = win->rows; y < MAX_ROWS; y++) {
                free(win->shown[y]);
                win->shown[y] = NULL;
            }
        } else if (win->type == wintype_Graphics) {
            uLong crc = canvas_crc(win);
            if (!whole && win->shown_valid && crc == win->shown_crc)
                continue;
            new_line();
            printf("  %s %08lx\n", name_of(win), crc);
            if (whole && win->cw <= MAX_PRINTED_WIDTH)
                print_pixels(win);
            win->shown_crc = crc;
            win->shown_valid = 1;
        }
    }
}

/* ---- Events --------------------------------------------------------------- */

static long ticks_owed;
static long ticks_given;

void bglk_request_char_event(winid_t w)
{
    if (w)
        ((bwin *)w)->char_request = 1;
}

void bglk_request_char_event_uni(winid_t w)
{
    bglk_request_char_event(w);
}

void bglk_cancel_char_event(winid_t w)
{
    if (w)
        ((bwin *)w)->char_request = 0;
}

void bglk_request_line_event_uni(winid_t w, glui32 *buf, glui32 maxlen, glui32 initlen)
{
    (void)initlen;
    bwin *win = (bwin *)w;
    if (!win)
        return;
    win->line_request = 1;
    win->linebuf = buf;
    win->linemax = maxlen;
}

void bglk_request_timer_events(glui32 millisecs)
{
    timer_ms = millisecs;
}

static bwin *requesting_window(void)
{
    for (int i = 0; i < MAX_WINDOWS; i++)
        if (windows[i] && (windows[i]->line_request || windows[i]->char_request))
            return windows[i];
    return NULL;
}

static void finish(const char *why)
{
    show_screen(0);
    new_line();
    printf("@ %s\n", why);
    fflush(stdout);
    exit(0);
}

void battle_exit(void)
{
    finish("exit");
}

void battle_select(event_t *ev)
{
    memset(ev, 0, sizeof *ev);
    show_screen(dump_every_event);
    for (;;) {
        bwin *win = requesting_window();
        if (timer_ms && (ticks_owed > 0 || !win)) {
            if (ticks_owed > 0) {
                ticks_owed--;
            } else if (++ticks_given > 100000) {
                new_line();
                printf("@ the game keeps waiting for timer events\n");
                exit(1);
            }
            new_line();
            printf("@ timer\n");
            ev->type = evtype_Timer;
            return;
        }
        ticks_given = 0;
        if (ticks_owed > 0)
            script_error("!tick, but the game has asked for no timer events");
        if (script_pos >= script_len)
            finish("end of script");
        if (!win)
            script_error("the game waits for an event, but has asked for none");

        char *line = script[script_pos++];
        if (strncmp(line, "!tick", 5) == 0) {
            ticks_owed = atol(line + 5);
            if (ticks_owed <= 0)
                script_error("!tick needs a number of ticks");
        } else if (strncmp(line, "!screen", 7) == 0) {
            show_screen(1);
        } else if (strncmp(line, "!resize", 7) == 0) {
            if (sscanf(line + 7, "%d %d", &screen_w, &screen_h) != 2 || screen_w <= 0 || screen_h <= 0)
                script_error("!resize needs a width and a height");
            relayout();
            new_line();
            printf("@ arrange %dx%d\n", screen_w, screen_h);
            ev->type = evtype_Arrange;
            return;
        } else if (strncmp(line, "!room", 5) == 0) {
            MyLoc = atoi(line + 5);
        } else if (strncmp(line, "!counter", 8) == 0) {
            int counter, value;
            if (sscanf(line + 8, "%d %d", &counter, &value) != 2 || counter < 0 || counter >= 16)
                script_error("!counter needs a counter and a value");
            Counters[counter] = value;
        } else if (strncmp(line, "!flag", 5) == 0) {
            BitFlags |= 1L << atoi(line + 5);
        } else if (strncmp(line, "!item", 5) == 0) {
            int item, room;
            if (sscanf(line + 5, "%d %d", &item, &room) != 2 || item < 0 || item > GameHeader.NumItems)
                script_error("!item needs an item and a room");
            Items[item].Location = room;
        } else if (line[0] == '!') {
            script_error("unknown directive");
        } else if (win->line_request) {
            glui32 len = 0;
            while (line[len] && len < win->linemax) {
                win->linebuf[len] = (unsigned char)line[len];
                len++;
            }
            new_line();
            printf("@ line %s\n", line);
            win->line_request = 0;
            ev->type = evtype_LineInput;
            ev->win = (winid_t)win;
            ev->val1 = len;
            return;
        } else {
            win->char_request = 0;
            ev->type = evtype_CharInput;
            ev->win = (winid_t)win;
            ev->val1 = line[0] ? (unsigned char)line[0] : keycode_Return;
            new_line();
            if (line[0])
                printf("@ key '%c' in %s\n", line[0], name_of(win));
            else
                printf("@ key Return in %s\n", name_of(win));
            return;
        }
    }
}

/* ---- Main ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    int arg = 1;
    if (arg < argc && strcmp(argv[arg], "-a") == 0) {
        dump_every_event = 1;
        arg++;
    }
    if (arg != argc - 1) {
        fprintf(stderr, "usage: %s [-a] <file.battle>\n", argv[0]);
        return 2;
    }
    script_path = argv[arg];
    load_script(script_path);

    /* Directives that take effect before the game starts. */
    static char game_path[2048];
    char *game_argv[16] = { argv[0] };
    int game_argc = 1;
    int kept = 0;
    for (int i = 0; i < script_len; i++) {
        if (strncmp(script[i], "!game ", 6) == 0) {
            snprintf(game_path, sizeof game_path, "%s%s", script_dir, script[i] + 6);
        } else if (strncmp(script[i], "!args ", 6) == 0) {
            for (char *opt = strtok(script[i] + 6, " "); opt && game_argc < 14; opt = strtok(NULL, " "))
                game_argv[game_argc++] = opt;
        } else {
            script[kept++] = script[i];
        }
    }
    script_len = kept;
    if (!game_path[0]) {
        fprintf(stderr, "%s: no !game line\n", script_path);
        return 2;
    }
    game_argv[game_argc++] = game_path;
    game_argv[game_argc] = NULL;

    gli_initialize_misc();
    gli_determinism = 1;

    glkunix_startup_t startdata = { game_argc, game_argv };
    if (!glkunix_startup_code(&startdata))
        return 2;
    glk_main();
    finish("glk_main returned");
    return 0;
}
