/* klausend.c -- Klaustrophobia's epilogue, read from its ENDGAME.EXE.

   At the end of part 3 the game says to save once more as CLAUSE and quit;
   KLAUS.BAT then runs ENDGAME.EXE, a compiled QuickBASIC program that reads
   CLAUSE.$AV and shows a tour of the author's house, a screen per room with
   a running score, and the final score.  This shows the same, with the text
   taken from the ENDGAME.EXE in the game's folder.  Nothing of the text is
   kept here, only the order the program prints its strings in.

   The program is EXEPACKed.  Unpacked, its strings are QuickBASIC string
   constants: a descriptor (length, then the offset of the characters in
   DGROUP) right before the characters.  There are 91, in the order the
   program prints them.  The file is recognised by its size and an FNV-1a
   hash of its bytes, so only the release in klaus.zip is used; any other
   file, or none, shows nothing.

   What the program prints was checked against the real one in DOSBox-X:

     - The score starts at line 6 of the save (the score adjustment) plus 9
       and goes up at each room, to +110; so a game won with 1381 ends at
       1500 of 1500.
     - The "turns" is line 2 of the save, the .D$$ size in records: 4519
       for KLAUS3 whatever the real turn count is.
     - Each room has its own screen; "-- Hit <RETURN> to continue --" waits
       for a key, and then the room's second half follows on the same
       screen.  Heath Cliffs and the congratulations share one.  The music
       (PLAY "MB...") is left out.
     - The blank lines stand where the program LOCATEs the next line, and
       the text is in the fixed-width font to keep the program's lines.
     - The Testing Room's last lines are written with the top bit set on
       some letters, to look like missing ones.  The program shows them as
       code page 437 symbols; here they are spaces. */

#include <stdio.h>
#include <string.h>
#include "agility.h"
#include "filename.h"
#include "interp.h"
#include "klaus.h"

#define EXE_SIZE 57590L
#define EXE_HASH 0x5dd869a5UL
#define NSTRINGS 91
#define DGROUP 0xAB90L    /* Where DGROUP starts in the unpacked image */

/* Unpacks src[0..n) into the end of dst[0..dlen); 0 if it does not fit. */
static rbool exepack_runs(const uchar *src, long n, uchar *dst, long dlen)
{
  long i, j, len;
  uchar cmd;

  i = n;
  while (i > 0 && src[i - 1] == 0xFF) i--;
  j = dlen;
  do {
    if (i < 3) return 0;
    cmd = src[i - 1];
    len = src[i - 2] << 8 | src[i - 3];
    i -= 3;
    switch (cmd & 0xFE) {
    case 0xB0:   /* Fill with the byte before */
      if (i < 1 || j < len) return 0;
      memset(dst + j - len, src[i - 1], len);
      i--;
      break;
    case 0xB2:   /* Copy the bytes before */
      if (i < len || j < len) return 0;
      memmove(dst + j - len, src + i - len, len);
      i -= len;
      break;
    default:
      return 0;
    }
    j -= len;
  } while (!(cmd & 1));
  return 1;
}

/* Unpacks an EXEPACKed program's image (Microsoft's packer: a 16-byte
   header at the start of its code segment, the packed data before it, read
   backwards in runs that fill or copy).  rmalloc'd, NULL if the file is
   not such a program. */
static uchar *exepack_unpack(const uchar *d, long n, long *img_len)
{
  long hdr, cs, st, dlen;
  uchar *dst;

  if (n < 64 || d[0] != 'M' || d[1] != 'Z') return NULL;
  hdr = (d[8] | d[9] << 8) * 16L;
  cs = (d[22] | d[23] << 8) * 16L;
  st = hdr + cs;
  /* The header: IP, CS, mem_start, exepack_size, SP, SS, dest_len and
     "RB" (a later packer adds skip_len before the signature) */
  if (st + 18 > n || ((d[st + 14] != 'R' || d[st + 15] != 'B')
		      && (d[st + 16] != 'R' || d[st + 17] != 'B')))
    return NULL;
  dlen = (d[st + 12] | d[st + 13] << 8) * 16L;
  if (dlen < cs) return NULL;
  dst = rmalloc(dlen);
  memset(dst, 0, dlen);
  memcpy(dst, d + hdr, cs);
  /* The packed data is d[hdr .. st); the runs are read from its end */
  if (!exepack_runs(d + hdr, cs, dst, dlen)) {
    rfree(dst);
    return NULL;
  }
  *img_len = dlen;
  return dst;
}

/* The program's strings, in order: str[k] and its length len[k]. */
static int find_strings(const uchar *img, long n, const uchar **str,
			int *len)
{
  long i = 0xA000;
  int k = 0, l, ptr;

  while (i + 4 < n && k < NSTRINGS) {
    l = img[i] | img[i + 1] << 8;
    ptr = img[i + 2] | img[i + 3] << 8;
    if (ptr == i + 4 - DGROUP && l > 0 && l < 200 && i + 4 + l <= n) {
      str[k] = img + i + 4;
      len[k] = l;
      k++;
      i += 4 + l;
    } else
      i++;
  }
  return k;
}

/* Strings with a part of their own */
enum { STR_FILE=1, STR_TURNS=3, STR_SCORE=4, STR_HEAD=6, STR_WAIT=7 };

#define FIRST_ROOM_ADJ 9   /* Added to the score before the first room */
#define LAST_ROOM_ADJ 110  /* and after the last */

/* What the program does, in order */
typedef enum {
  E_TEXT,   /* Print string n */
  E_HEAD,   /* Clear the screen and print the header (STR_HEAD, PRINT USING)
	       with string n, a room's name, and the score plus score */
  E_WAIT,   /* Print STR_WAIT and wait for a key */
  E_BLANK,  /* Print n empty lines */
  E_TURNS,  /* Print STR_TURNS, PRINT USING */
  E_SCORE   /* Print STR_SCORE, PRINT USING */
} step_kind;

static const struct {
  uchar kind;   /* step_kind */
  uchar n, score;
} order[] = {
  {E_HEAD, 8, 0}, {E_TEXT, 9, 0}, {E_BLANK, 1, 0}, {E_TEXT, 10, 0},
  {E_TEXT, 11, 0}, {E_TEXT, 12, 0}, {E_TEXT, 13, 0}, {E_BLANK, 1, 0},
  {E_TEXT, 14, 0}, {E_TEXT, 15, 0}, {E_BLANK, 12, 0}, {E_WAIT, 0, 0},
  {E_HEAD, 16, 10}, {E_BLANK, 1, 0}, {E_TEXT, 17, 0}, {E_TEXT, 18, 0},
  {E_TEXT, 19, 0}, {E_BLANK, 1, 0}, {E_TEXT, 20, 0}, {E_BLANK, 1, 0},
  {E_WAIT, 0, 0}, {E_TEXT, 21, 0}, {E_TEXT, 22, 0}, {E_TEXT, 23, 0},
  {E_TEXT, 24, 0}, {E_TEXT, 25, 0}, {E_TEXT, 26, 0}, {E_TEXT, 27, 0},
  {E_TEXT, 28, 0}, {E_TEXT, 29, 0}, {E_BLANK, 1, 0}, {E_TEXT, 30, 0},
  {E_BLANK, 1, 0}, {E_WAIT, 0, 0},
  {E_HEAD, 31, 20}, {E_BLANK, 1, 0}, {E_TEXT, 32, 0}, {E_TEXT, 33, 0},
  {E_TEXT, 34, 0}, {E_BLANK, 1, 0}, {E_TEXT, 35, 0}, {E_BLANK, 1, 0},
  {E_WAIT, 0, 0}, {E_TEXT, 36, 0}, {E_TEXT, 37, 0}, {E_TEXT, 38, 0},
  {E_TEXT, 39, 0}, {E_TEXT, 40, 0}, {E_TEXT, 41, 0}, {E_BLANK, 6, 0},
  {E_WAIT, 0, 0},
  {E_HEAD, 42, 30}, {E_BLANK, 1, 0}, {E_TEXT, 43, 0}, {E_TEXT, 44, 0},
  {E_BLANK, 1, 0}, {E_TEXT, 45, 0}, {E_BLANK, 1, 0}, {E_WAIT, 0, 0},
  {E_TEXT, 46, 0}, {E_TEXT, 47, 0}, {E_BLANK, 1, 0}, {E_TEXT, 48, 0},
  {E_BLANK, 9, 0}, {E_WAIT, 0, 0},
  {E_HEAD, 49, 50}, {E_BLANK, 1, 0}, {E_TEXT, 50, 0}, {E_TEXT, 51, 0},
  {E_BLANK, 1, 0}, {E_TEXT, 52, 0}, {E_BLANK, 1, 0}, {E_WAIT, 0, 0},
  {E_TEXT, 53, 0}, {E_TEXT, 54, 0}, {E_BLANK, 11, 0}, {E_WAIT, 0, 0},
  {E_HEAD, 55, 70}, {E_BLANK, 1, 0}, {E_TEXT, 56, 0}, {E_TEXT, 57, 0},
  {E_TEXT, 58, 0}, {E_BLANK, 1, 0}, {E_TEXT, 59, 0}, {E_BLANK, 1, 0},
  {E_WAIT, 0, 0}, {E_TEXT, 60, 0}, {E_TEXT, 61, 0}, {E_TEXT, 62, 0},
  {E_TEXT, 63, 0}, {E_BLANK, 1, 0}, {E_TEXT, 64, 0}, {E_TEXT, 65, 0},
  {E_BLANK, 1, 0}, {E_TEXT, 66, 0}, {E_BLANK, 3, 0}, {E_WAIT, 0, 0},
  {E_HEAD, 67, 90}, {E_TEXT, 68, 0}, {E_TEXT, 69, 0}, {E_TEXT, 70, 0},
  {E_TEXT, 71, 0}, {E_BLANK, 1, 0}, {E_TEXT, 72, 0}, {E_BLANK, 1, 0},
  {E_WAIT, 0, 0}, {E_TEXT, 73, 0}, {E_TEXT, 74, 0}, {E_BLANK, 1, 0},
  {E_TEXT, 75, 0}, {E_TEXT, 76, 0}, {E_TEXT, 77, 0}, {E_TEXT, 78, 0},
  {E_TEXT, 79, 0}, {E_TEXT, 80, 0}, {E_TEXT, 81, 0}, {E_BLANK, 1, 0},
  {E_TEXT, 82, 0}, {E_WAIT, 0, 0},
  {E_HEAD, 83, 110}, {E_BLANK, 1, 0}, {E_TEXT, 84, 0}, {E_TEXT, 85, 0},
  {E_TEXT, 86, 0}, {E_TEXT, 87, 0}, {E_TEXT, 88, 0}, {E_TEXT, 89, 0},
  {E_BLANK, 1, 0}, {E_WAIT, 0, 0}, {E_TEXT, 2, 0}, {E_BLANK, 1, 0},
  {E_TURNS, 0, 0}, {E_BLANK, 1, 0}, {E_SCORE, 0, 0}, {E_TEXT, 5, 0}
};
#define NSTEPS (int)(sizeof order / sizeof order[0])

/* QuickBASIC's PRINT USING for one numeric field of n '#'s: right-aligned,
   with a '%' in front if the number does not fit.  Writes no further than
   limit, the end of the buffer, and returns the end of what it wrote. */
static char *using_num(char *o, char *limit, long v, int n)
{
  char buf[32];
  int l = snprintf(buf, sizeof buf, "%ld", v);
  if (l > n && o < limit - 1) *o++ = '%';
  l = snprintf(o, limit - o, "%*s", n, buf);
  return (l < limit - o) ? o + l : limit - 1;
}

/* PRINT USING with fmt (string fields \..\, numeric fields ##..) and the
   values in order; the string field takes s, the numeric fields num[]. */
static void print_using(char *out, size_t cap, const uchar *fmt, int flen,
			const uchar *s, int slen, const long *num)
{
  char *o = out, *end = out + cap - 40;
  int i = 0, w, k;

  while (i < flen && o < end) {
    if (fmt[i] == '\\') {
      for (w = 1; i + w < flen && fmt[i + w] != '\\'; w++);
      w++;  /* Both backslashes count */
      for (k = 0; k < w && o < end; k++)
	*o++ = (k < slen) ? s[k] : ' ';
      i += w;
    } else if (fmt[i] == '#') {
      for (w = 0; i + w < flen && fmt[i + w] == '#'; w++);
      o = using_num(o, out + cap, *num++, w);
      i += w;
    } else
      *o++ = fmt[i++];
  }
  *o = 0;
}

/* Prints a line as the program does, without spaces at the end, with
   characters above 127 as spaces. */
static void put_line(const char *s, int n)
{
  char buf[200];
  int i;

  if (n > (int)sizeof buf - 1) n = sizeof buf - 1;
  for (i = 0; i < n; i++)
    buf[i] = ((uchar)s[i] >= 0x80) ? ' ' : s[i];
  while (i > 0 && buf[i - 1] == ' ') i--;
  buf[i] = 0;
  writeln(buf);
}

void klaus_endgame(long dsize, long adj)
{
  char line[200];
  const uchar *str[NSTRINGS];
  int len[NSTRINGS];
  uchar *exe, *img;
  long n, img_len, num[2];
  int i, j, k;

  exe = (uchar*)game_folder_read(hold_fc, "ENDGAME.EXE", &n);
  if (exe == NULL) return;
  if (n != EXE_SIZE) {
    rfree(exe);
    return;
  }
  img = (fnv1a(exe, n) == EXE_HASH) ? exepack_unpack(exe, n, &img_len) : NULL;
  rfree(exe);
  if (img == NULL) return;
  if (find_strings(img, img_len, str, len) != NSTRINGS
      || len[STR_FILE] != 10 || memcmp(str[STR_FILE], "CLAUSE.$AV", 10) != 0) {
    rfree(img);
    return;
  }

  /* A screen of its own, laid out by line, so in the fixed-width font */
  agt_textcolor(AGT_FIXED_FONT);
  adj += FIRST_ROOM_ADJ;
  for (i = 0; i < NSTEPS; i++) {
    k = order[i].n;
    switch ((step_kind)order[i].kind) {
    case E_TEXT:
      put_line((const char*)str[k], len[k]);
      break;
    case E_HEAD:
      agt_clrscr();
      num[0] = adj + order[i].score;
      num[1] = dsize;
      print_using(line, sizeof line, str[STR_HEAD], len[STR_HEAD],
		  str[k], len[k], num);
      put_line(line, strlen(line));
      break;
    case E_WAIT:
      put_line((const char*)str[STR_WAIT], len[STR_WAIT]);
      agt_waitkey();
      break;
    case E_BLANK:
      for (j = 0; j < k; j++) writeln("");
      break;
    case E_TURNS:
      num[0] = dsize;   /* What the program calls the turns */
      print_using(line, sizeof line, str[STR_TURNS], len[STR_TURNS],
		  NULL, 0, num);
      put_line(line, strlen(line));
      break;
    case E_SCORE:
      num[0] = adj + LAST_ROOM_ADJ;
      print_using(line, sizeof line, str[STR_SCORE], len[STR_SCORE],
		  NULL, 0, num);
      put_line(line, strlen(line));
      break;
    }
  }
  agt_textcolor(AGT_VARIABLE_FONT);
  rfree(img);
}
