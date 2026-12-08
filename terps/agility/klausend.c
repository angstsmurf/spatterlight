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
#include "interp.h"

#define EXE_SIZE 57590L
#define EXE_HASH 0x5dd869a5UL
#define NSTRINGS 91
#define DGROUP 0xAB90L    /* Where DGROUP starts in the unpacked image */

/* Unpacks an EXEPACKed program's image (Microsoft's packer: a 16-byte
   header at the start of its code segment, the packed data before it, read
   backwards in runs that fill or copy).  rmalloc'd, NULL if the file is
   not such a program. */
static uchar *exepack_unpack(const uchar *d, long n, long *img_len)
{
  long hdr, cs, st, i, j, dlen, len;
  uchar *dst, cmd;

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
  i = cs;
  while (i > 0 && d[hdr + i - 1] == 0xFF) i--;
  j = dlen;
  for (;;) {
    if (i < 3) goto bad;
    cmd = d[hdr + i - 1];
    len = d[hdr + i - 2] << 8 | d[hdr + i - 3];
    i -= 3;
    if ((cmd & 0xFE) == 0xB0) {
      if (i < 1 || j < len) goto bad;
      memset(dst + j - len, d[hdr + i - 1], len);
      i--;
      j -= len;
    } else if ((cmd & 0xFE) == 0xB2) {
      if (i < len || j < len) goto bad;
      memmove(dst + j - len, d + hdr + i - len, len);
      i -= len;
      j -= len;
    } else goto bad;
    if (cmd & 1) break;
  }
  *img_len = dlen;
  return dst;
 bad:
  rfree(dst);
  return NULL;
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

/* The order the program prints in.  E_TEXT k prints string k; E_HEAD k s
   clears the screen and prints the header (string 6, PRINT USING) with
   room name k and the score base+s; E_WAIT prints string 7 and waits for
   a key; E_BLANK n prints n empty lines; E_TURNS and E_SCORE are the last
   two lines (strings 3 and 4, PRINT USING). */
enum { E_END, E_TEXT, E_HEAD, E_WAIT, E_BLANK, E_TURNS, E_SCORE };
#define T(k) E_TEXT, k
#define H(k, s) E_HEAD, k, s
#define W E_WAIT
#define B(n) E_BLANK, n

static const uchar order[] = {
  H(8, 0), T(9), B(1), T(10), T(11), T(12), T(13), B(1), T(14), T(15),
  B(12), W,
  H(16, 10), B(1), T(17), T(18), T(19), B(1), T(20), B(1), W,
  T(21), T(22), T(23), T(24), T(25), T(26), T(27), T(28), T(29), B(1),
  T(30), B(1), W,
  H(31, 20), B(1), T(32), T(33), T(34), B(1), T(35), B(1), W,
  T(36), T(37), T(38), T(39), T(40), T(41), B(6), W,
  H(42, 30), B(1), T(43), T(44), B(1), T(45), B(1), W,
  T(46), T(47), B(1), T(48), B(9), W,
  H(49, 50), B(1), T(50), T(51), B(1), T(52), B(1), W,
  T(53), T(54), B(11), W,
  H(55, 70), B(1), T(56), T(57), T(58), B(1), T(59), B(1), W,
  T(60), T(61), T(62), T(63), B(1), T(64), T(65), B(1), T(66), B(3), W,
  H(67, 90), T(68), T(69), T(70), T(71), B(1), T(72), B(1), W,
  T(73), T(74), B(1), T(75), T(76), T(77), T(78), T(79), T(80), T(81),
  B(1), T(82), W,
  H(83, 110), B(1), T(84), T(85), T(86), T(87), T(88), T(89), B(1), W,
  T(2), B(1), E_TURNS, B(1), E_SCORE, T(5),
  E_END
};

/* QuickBASIC's PRINT USING for one numeric field of n '#'s: right-aligned,
   with a '%' in front if the number does not fit. */
static char *using_num(char *o, long v, int n)
{
  char buf[32];
  int l = snprintf(buf, sizeof buf, "%ld", v);
  if (l > n) *o++ = '%';
  return o + sprintf(o, "%*s", n, buf);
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
      o = using_num(o, *num++, w);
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

void klaus_endgame(const char *folder, long turns, long base)
{
  char path[1024], line[200];
  const uchar *str[NSTRINGS];
  int len[NSTRINGS];
  uchar *exe, *img;
  long n, img_len, num[2];
  unsigned long hash;
  const uchar *p;
  FILE *f;
  long i;

  snprintf(path, sizeof path, "%sENDGAME.EXE", folder);
  f = fopen(path, "rb");
  if (f == NULL) {
    snprintf(path, sizeof path, "%sendgame.exe", folder);
    f = fopen(path, "rb");
  }
  if (f == NULL) return;
  fseek(f, 0, SEEK_END);
  n = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (n != EXE_SIZE) {
    fclose(f);
    return;
  }
  exe = rmalloc(n);
  if (fread(exe, 1, n, f) != (size_t)n) {
    fclose(f);
    rfree(exe);
    return;
  }
  fclose(f);
  hash = 0x811C9DC5UL;
  for (i = 0; i < n; i++)
    hash = ((hash ^ exe[i]) * 0x01000193UL) & 0xFFFFFFFFUL;
  img = (hash == EXE_HASH) ? exepack_unpack(exe, n, &img_len) : NULL;
  rfree(exe);
  if (img == NULL) return;
  if (find_strings(img, img_len, str, len) != NSTRINGS
      || len[1] != 10 || memcmp(str[1], "CLAUSE.$AV", 10) != 0) {
    rfree(img);
    return;
  }

  /* A screen of its own, laid out by line, so in the fixed-width font */
  agt_textcolor(10);  /* fixed-width font (os_glk.c AGT_FIXED_FONT) */
  base += 9;
  for (p = order; *p != E_END; ) {
    switch (*p++) {
    case E_TEXT:
      put_line((const char*)str[*p], len[*p]);
      p++;
      break;
    case E_HEAD:
      agt_clrscr();
      num[0] = base + p[1];
      num[1] = turns;
      print_using(line, sizeof line, str[6], len[6], str[p[0]], len[p[0]],
		  num);
      put_line(line, strlen(line));
      p += 2;
      break;
    case E_WAIT:
      put_line((const char*)str[7], len[7]);
      agt_waitkey();
      break;
    case E_BLANK:
      for (i = 0; i < *p; i++) writeln("");
      p++;
      break;
    case E_TURNS:
    case E_SCORE:
      num[0] = (p[-1] == E_TURNS) ? turns : base + 110;
      print_using(line, sizeof line, str[p[-1] == E_TURNS ? 3 : 4],
		  len[p[-1] == E_TURNS ? 3 : 4], NULL, 0, num);
      put_line(line, strlen(line));
      break;
    }
  }
  agt_textcolor(11);  /* back to the variable one */
  rfree(img);
}
