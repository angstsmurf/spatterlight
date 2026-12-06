/* display.h: what the display files share. screen.c captures and lays out
 * a description, output.c prints characters into it, font.c reads the game's
 * character set, and glyphs.c draws graphics characters as pictures.
 *
 * Part of UnQuill: see unquill.h for the copyright and licence. */

#ifndef UNQUILL_DISPLAY_H
#define UNQUILL_DISPLAY_H

/* --- screen.c: the description being captured --------------------------- */

/* A string that grows as it is added to. */
typedef struct
{
    char  *buf;
    size_t len, cap;
} strbuf;

void sb_putc(strbuf *sb, char c);

/* A description being captured, or a message laid out as one. */
typedef struct
{
    int    on;		/* output goes here, not to the window */
    strbuf text;	/* it, as running text */
    strbuf raw;		/* it as the characters reached opch32() and opgfx(),
			 * before its spaces and line feeds were folded */
    int    glyphs;	/* it has graphics characters */
    uchar  attr;	/* the colours PRINT is using */
} Capture;

extern Capture cap;

/* A graphics character is kept in cap.text and cap.raw as CAP_GLYPH and its code: The
 * Boggit's opening screen, its location 0, has them. */
#define CAP_GLYPH '\x01'

/* A colour code (INK, PAPER, BRIGHT, INVERSE) in the description is kept in
 * cap.raw as CAP_ATTR and the attribute it leaves PRINT using: ink in bits
 * 0-2, paper 3-5, bright 6 and inverse 7, as the Spectrum's attribute byte
 * but with inverse where flash goes. Flash and over are ignored. Sub Sunk
 * draws each location's picture with coloured spaces and graphics this way. */
#define CAP_ATTR '\x02'

/* On the C64, an attribute is the ink, 0-15, in bits 0-3, and reverse in
 * bit 7; the paper is the screen's (c64_paper). The C64's print routine
 * keeps reverse in $C7 and the ink in $0286. */
uchar c64_paper(void);
void set_attr(uchar a);		/* PRINT goes on in colours `a` */
uchar plain_attr(void);		/* the colours of text with no codes */
void screen_flush(void);	/* a CPC screen waiting for its inks */
void out_char(uchar c);		/* a byte of the game's text, to Glk */
void out_string(const char *s);

/* On the CPC, an attribute is the pen, 0-3, in bits 0-2 and the paper's pen
 * in bits 3-5, as the firmware's TXT SET PEN and TXT SET PAPER leave them:
 * its TXT INVERSE swaps the two, there and then. What a pen shows is its
 * ink, one of the 27 colours (cpc_inks), which INK changes. */
extern uchar cpc_inks[4];
void cpc_inks_reset(void);	/* the inks the runner starts with */
void cpc_set_ink(uchar pen, uchar colour);

/* The screen's columns: 32 on the Spectrum, 40 on the C64 and the CPC. */
#define SCREEN_COLS_MAX 40
#define SCREEN_COLS (arch == ARCH_SPECTRUM ? 32 : 40)

typedef struct
{
    unsigned short cells[SCREEN_COLS_MAX];	/* < 256 a character, else 256 + a graphic */
    uchar attrs[SCREEN_COLS_MAX];		/* each cell's attribute, as cap.attr */
    int n;				/* its length, trailing spaces dropped */
    int fed;				/* whether a line feed ended it */
} screen_row;

/* Whether VoiceOver is running (settings.c). */
int voiceover(void);

/* --- layout.c: a screen's rows, and what each is -------------------------- */

/* Lay raw (as cap.raw holds it) out as the screen's rows, into *rowsp (to
 * be freed); returns how many. */
int screen_layout(const char *raw, size_t len, uchar plain,
		  screen_row **rowsp);

/* A cell's colours as shown, inverse or reverse swapping them: the
 * machine's colour numbers (the Spectrum's 0 to 7, the CPC's pens, the
 * C64's 0 to 15), and the Spectrum's brightness. */
struct cell_look
{
    uchar ink, paper, bright;
};
struct cell_look cell_look(uchar attr);

int cell_coloured(uchar attr, uchar plain);	/* a paper of its own */
int row_coloured(const screen_row *row, uchar plain);	/* a picture */
int row_blank(const screen_row *row);		/* only spaces */
int row_has_coloured_graphic(const screen_row *row, uchar plain);
int row_prose(const screen_row *row, uchar plain);	/* running text */
int row_text_len(const screen_row *row);	/* without trailing spaces */
int row_picture_end(const screen_row *row, int n, uchar plain);
int cell_in_picture(const screen_row *row, int i, int last, uchar plain);
int row_hyphen(const screen_row *row, int n);	/* ends "word-" */
int abbreviation(const screen_row *row, int n);	/* ends "f.d." */
int row_word(const screen_row *row, int n, int from, int back, char *w);

/* A page coloured edge to edge; the column of a drop cap, or -1; whether
 * rows r, r + 1 hold one; a framed initial at row r, w by h. */
int rows_page(const screen_row *rows, int nrows, uchar plain);
int screen_dropcap(const screen_row *row, const screen_row *next);
int rows_dropcap(const screen_row *rows, int nrows, int r);
int screen_box(const screen_row *rows, int nrows, int r, int *w, int *h);

/* The first of the rows of text that end the screen, or nrows. */
int screen_prose_start(const screen_row *rows, int nrows, uchar plain);

/* Whether `text` rows, `set` of them set in, `chars` columns of text in
 * all, are laid out as a page. */
int rows_set_in(int text, int set, int chars);

/* Whether cap.raw is laid out with spaces as a screen of its own. */
int screen_laid_out(int loose);

/* How a screen's rows divide (screen_plan): rows [0, head) and [prose,
 * nrows) run on as text; those between are printed as spans of rows. */
struct screen_plan
{
    int head;			/* rows of text that start it, or 0 */
    int prose;			/* the first of those that end it */
    int page;			/* coloured edge to edge (rows_page) */
};

enum rows_kind { ROWS_BLANK, ROWS_BOX, ROWS_PICTURE, ROWS_DROPCAP, ROWS_PLAIN };

/* A span of rows [from, to) of one kind (screen_span). */
struct rows_span
{
    enum rows_kind kind;
    int from, to;
    int w, h;			/* a framed initial's columns and rows */
    int cap;			/* a drop cap's column, or -1 */
};

void screen_plan(const screen_row *rows, int nrows, uchar plain, int glyphs,
		 struct screen_plan *plan);
void screen_span(const screen_row *rows, int nrows, uchar plain, int page,
		 int r, unsigned skip, struct rows_span *span);
const char *rows_kind_name(enum rows_kind kind);

/* --- Characters ---------------------------------------------------------- */

/* An ASCII letter. */
static inline int is_letter(char ch)
{
    return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
}

/* A letter of a word: an ASCII one, or an accented one (0xC0 up). */
static inline int is_word_char(char ch)
{
    return is_letter(ch) || (unsigned char)ch >= 0xC0;
}

/* Whether ch ends a sentence. */
static inline int ends_sentence(int ch)
{
    return ch == '.' || ch == '!' || ch == '?';
}

/* The row-join rule: whether the next row's first word, `word` columns
 * wide, and a space would have fitted in the `spare` columns a row ends
 * with, one being left over. If so, the row ended where the game wanted a
 * line to; if not, the row only ran out, and the text runs on. The padding
 * tracker (output.c), screen_print_prose (screen.c) and c64_row_wrap
 * (text.c) each add their own cases to it. */
static inline int word_would_fit(int word, int spare)
{
    return word + 2 <= spare;
}

/* An ASCII letter in lower case; any other character as it is. */
static inline int ascii_lower(char ch)
{
    return (ch >= 'A' && ch <= 'Z') ? ch + 32 : ch;
}

/* --- output.c ------------------------------------------------------------ */

extern int op_linefeed;		/* the line feeds opch32() last printed in a row */
void pad_reset(void);		/* forget the rows padded with spaces */

/* Where opch32() is on the row, and what it last printed, to be put back
 * after printing that is not the story's (a probe, the status bar). */
struct column
{
    char xpos;
    int space, linefeed, keep_space;
};
struct column op_column_save(void);
void op_column_restore(struct column c);

/* A line of the interpreter's own has ended the row, as a line feed would
 * have. */
void op_at_line_start(void);

/* Printing goes on from column `col` of a row, after nothing (the status
 * bar's text). */
void op_at_column(int col);

/* A text whose columns are counted from 0 starts here: if the row already
 * has text, its leading space is kept (oneitem). */
void op_text_from_column_0(void);

/* --- probe.c ------------------------------------------------------------- */

extern int probe_glyph_run;	/* probe(): two graphics characters in a row */
extern int probe_set_in;	/* probe(): the text is laid out as a page */

/* Run `print` on `n` printing nothing, to see what it would print. */
void probe(void (*print)(uchar), uchar n);

/* A character, or a graphics character, for opch32() or opgfx(): taken
 * and counted while probing (returns 1), else left to print (0). */
int probe_ch(char ch);
int probe_gfx(uchar ch);

/* Whether the last character probed was a graphics character, and that
 * put back, around spaces that end a row (op_pad_row). */
int probe_glyph_mark(void);
void probe_glyph_restore(int mark);

/* --- words.c ------------------------------------------------------------- */

void learn_words(void);		/* the game's words, after loading */
void learn_ch(char ch);		/* a character probed, while learning them */

/* What goes between the halves of a word broken with a hyphen at the
 * row's end: "", "-" or an em dash; compound: 1 a hyphen before the left
 * half, 2 one after the right. */
const char *hyphen_join(const char *left, int llen, const char *right,
			int rlen, int compound);

/* Whether the first part of a word broken at the row's end, left, is
 * listed as such, and if right is given, right the rest of it. */
int edge_word(const char *left, int llen, const char *right, int rlen);

/* Whether the word that ends a row, left, and the letters that start the
 * next, right, are one word: `before` is the character before left,
 * `next` the one after right. */
int edge_joins(const char *left, int llen, const char *right, int rlen,
	       char before, char next);

/* --- font.c: the game's character set ------------------------------------ */

#define ZXCHARS_ROM 0x3C00
extern ushort zx_chars;		/* CHARS, as the game has set it */
void font_set_chars(ushort chars);	/* back to a font it was in */

/* The symbols a font may make into graphics, and the graphics codes they
 * are printed as, from FONT_GLYPH on. */
#define FONT_GLYPH 165
#define FONT_SYMBOL_COUNT 18
extern const char font_symbols[FONT_SYMBOL_COUNT + 1];

void font_rows(uchar ch, uchar rows[8]);	/* a character's 8 rows */

/* --- glyphs.c ------------------------------------------------------------- */

/* The C64's graphics characters, screen codes 0x40 to 0x7F of its character
 * set, are printed as graphics codes C64_GLYPH + the screen code - 0x40. */
#define C64_GLYPH 128
glui32 glyph_uni(uchar ch);	/* a graphic's glyph as a Unicode character, or 0 */
char glyph_ascii(uchar ch);	/* a graphic as a character, where it can't be drawn */

void glyph_font_changed(void);	/* forget the pictures made from the font */
void glyphs_forget(void);	/* forget all the glyph pictures: a new game */

/* Draw `ncols` cells from column `col` of `nrows` rows as one picture of
 * their colours; 0 if it can't be drawn. */
int draw_colour_cells(const screen_row *rows, int nrows, int col,
		      int ncols, uchar plain, int solid);
/* The same, as a picture in the left margin, `nrows` lines tall. */
int draw_colour_margin(const screen_row *rows, int nrows, int col,
		       int ncols, uchar plain);

#endif
