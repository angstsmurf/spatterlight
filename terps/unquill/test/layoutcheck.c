/* layoutcheck.c: the row classifier (layout.c) run on screens captured
 * from the games, without the games.
 *
 * Reads screens as screen.c's layout_log() writes them (UNQUILL_LAYOUTLOG),
 * each after a "# name" line, and prints each one's rows as the screen
 * shows them, each with the kind of span screen_span() gives it: "prose"
 * for the rows that run on as text, then "blank", "box", "picture",
 * "dropcap" or "plain", a span's later rows marked "+". Every picture is
 * taken to be drawn, as it is in Spatterlight.
 *
 *     layoutcheck < layout/screens.txt > layout/spans.txt
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#include <stdlib.h>
#include <string.h>

#include "unquill.h"
#include "glyphs.h"
#include "layout.h"
#include "screen.h"
#include "settings.h"

/* What layout.c uses of the rest of UnQuill, as the screen being read
 * gives it. */
char arch;
Capture cap;
static uchar screen_plain, screen_paper;
static int screen_voiceover;
static glui32 screen_uni[256];

uchar plain_attr(void) { return screen_plain; }
uchar c64_paper(void) { return screen_paper; }
int voiceover(void) { return screen_voiceover; }
glui32 glyph_uni(uchar ch) { return screen_uni[ch]; }

void sb_putc(strbuf *sb, char c)
{
    if (sb->len + 1 >= sb->cap)
    {
	size_t ncap = sb->cap ? sb->cap * 2 : 256;
	char *nb = realloc(sb->buf, ncap);

	if (!nb)
	{
	    fputs("layoutcheck: out of memory\n", stderr);
	    exit(2);
	}
	sb->buf = nb;
	sb->cap = ncap;
    }
    sb->buf[sb->len++] = c;
}

static void put_utf8(unsigned long u)
{
    if (u < 0x80)
	putchar((int)u);
    else if (u < 0x800)
    {
	putchar((int)(0xC0 | u >> 6));
	putchar((int)(0x80 | (u & 0x3F)));
    }
    else
    {
	putchar((int)(0xE0 | u >> 12));
	putchar((int)(0x80 | (u >> 6 & 0x3F)));
	putchar((int)(0x80 | (u & 0x3F)));
    }
}

/* A row between bars, its trailing spaces too (those it kept are
 * coloured): a character as itself (a byte from 0x80 as Latin-1, a control
 * character as "?"), a graphic as glyph_uni() gives it, or "#". */
static void print_row(const char *label, const screen_row *row)
{
    int i;

    printf("%-8s|", label);
    for (i = 0; i < row->n; i++)
    {
	unsigned c = row->cells[i];

	if (c >= 256)
	    put_utf8(screen_uni[c - 256] ? screen_uni[c - 256] : '#');
	else if (c < 0x20 || c == 0x7F)
	    putchar('?');
	else
	    put_utf8(c);
    }
    puts("|");
}

static void check_screen(const char *name)
{
    static const char *const archs[] = { "spectrum", "cpc", "c64" };
    screen_row *rows = NULL;
    int nrows = screen_layout(cap.raw.buf, cap.raw.len, NULL, screen_plain,
			      &rows);
    struct screen_plan plan;
    struct rows_span span;
    int r;

    screen_plan(rows, nrows, screen_plain, cap.glyphs, &plan);
    printf("== %s: %s%s%s%s\n", name, archs[(int)arch],
	   cap.glyphs ? ", graphics" : "", plan.page ? ", page" : "",
	   screen_voiceover ? ", voiceover" : "");
    for (r = 0; r < plan.head; r++)
	print_row("prose", &rows[r]);
    for (r = plan.head; r < plan.prose; r = span.to)
    {
	screen_span(rows, nrows, screen_plain, plan.page, plan.prose, r, 0,
		    &span);
	print_row(rows_kind_name(span.kind), &rows[r]);
	while (++r < span.to && r < nrows)
	    print_row(span.kind == ROWS_PROSE ? "prose" : "+", &rows[r]);
	if ((span.kind == ROWS_BOX || span.kind == ROWS_MARGIN
	     || span.kind == ROWS_PICTURE || span.kind == ROWS_FRAME)
	    && plan.prose < span.to)
	    plan.prose = span.to;
    }
    for (r = plan.prose; r < nrows; r++)
	print_row("prose", &rows[r]);
    free(rows);
}

static int hex(int c)
{
    return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10;
}

int main(void)
{
    static char line[1 << 16];
    char name[256] = "?";
    int a, plain, glyphs, paper, vo, n = 0;

    while (fgets(line, sizeof line, stdin))
    {
	char *p = line;

	line[strcspn(line, "\n")] = 0;
	if (line[0] == '#')
	{
	    snprintf(name, sizeof name, "%s", line + 2);
	    n = 0;
	}
	else if (sscanf(line, "screen %d %x %d %x %d", &a, &plain, &glyphs,
			&paper, &vo) == 5)
	{
	    arch = (char)a;
	    screen_plain = (uchar)plain;
	    cap.glyphs = glyphs;
	    screen_paper = (uchar)paper;
	    screen_voiceover = vo;
	    memset(screen_uni, 0, sizeof screen_uni);
	}
	else if (!strncmp(line, "uni", 3))
	{
	    unsigned ch;
	    unsigned long u;
	    int used;

	    for (p += 3; sscanf(p, " %x=%lx%n", &ch, &u, &used) == 2; p += used)
		if (ch < 256)
		    screen_uni[ch] = (glui32)u;
	}
	else if (!strncmp(line, "raw ", 4))
	{
	    cap.raw.len = 0;
	    for (p += 4; p[0] && p[1]; p += 2)
		sb_putc(&cap.raw, (char)(hex(p[0]) << 4 | hex(p[1])));
	    if (n++)
	    {
		char numbered[300];

		snprintf(numbered, sizeof numbered, "%s %d", name, n);
		check_screen(numbered);
	    }
	    else
		check_screen(name);
	}
    }
    return 0;
}
