/* vi: set ts=8:
 *
 * Copyright (C) 2026  Petter Sjölund
 *
 * Written from a reading of the ADRIFT 5 Runner source as released in
 * FrankenDrift, to reproduce its behaviour; no code from it is used.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
 *
 * ADRIFT 5 support for Scarier -- Blorb / IFF container reader.
 * See a5blorb.h.  Modelled on Bocfel's iff.cpp/blorb.cpp.
 */

#include <stdlib.h>
#include <string.h>

#include <unordered_map>
#include <vector>

#include "a5blorb.h"

/* Read a big-endian 32-bit word. */
static uint32_t
a5_be32 (const uint8_t *p)
{
  return ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16)
       | ((uint32_t) p[2] << 8) | (uint32_t) p[3];
}

/* TRUE if the buffer opens as a Blorb: FORM ... IFRS. */
static int
a5_is_blorb (const uint8_t *buf, uint32_t length)
{
  return buf != nullptr && length >= 12
         && a5_be32 (buf) == a5_fourcc ('F', 'O', 'R', 'M')
         && a5_be32 (buf + 8) == a5_fourcc ('I', 'F', 'R', 'S');
}

/* Walk the top-level chunks of a Blorb and hand each to accept(type, body,
   size), stopping at the first it returns non-zero for.  The one place that
   steps from chunk to chunk.  Returns what accept returned, or zero when no
   chunk was accepted. */
template <typename Accept>
static int
a5_each_chunk (const uint8_t *buf, uint32_t length, Accept accept)
{
  uint32_t pos = 12;

  while (pos + 8 <= length)
    {
      uint32_t ctype = a5_be32 (buf + pos);
      uint32_t csize = a5_be32 (buf + pos + 4);
      uint32_t body = pos + 8;

      /* A chunk that claims more than the file holds is garbled, and ends
         the walk. */
      if (csize > length - body)
        break;

      if (accept (ctype, body, csize))
        return 1;

      /* Chunks are padded to an even length.  Guard the advance against a
         csize that would overflow uint32 and wrap pos backwards (which would
         re-scan the same bytes forever). */
      pos = body + csize + (csize & 1);
      if (pos < body)
        break;
    }

  return 0;
}

/*
 * Locate a resource by usage FourCC and number.  On success returns nonzero
 * and fills *out with the chunk type and a pointer/size for its body.  The
 * pointer aliases into buf, so it stays valid as long as buf does.
 */
static int
a5blorb_find (const uint8_t *buf, uint32_t length,
              uint32_t usage, uint32_t number, a5_blorb_chunk_t *out)
{
  uint32_t ridx_off, ridx_size, nresources, entry, index_;

  if (!a5_is_blorb (buf, length))
    return 0;

  /* Walk the top-level chunks looking for the resource index, RIdx. */
  ridx_off = 0;
  ridx_size = 0;
  a5_each_chunk (buf, length,
                 [&] (uint32_t ctype, uint32_t body, uint32_t csize)
                 {
                   if (ctype != a5_fourcc ('R', 'I', 'd', 'x'))
                     return 0;
                   ridx_off = body;
                   ridx_size = csize;
                   return 1;
                 });

  if (ridx_off == 0 || ridx_size < 4 || ridx_off + 4 > length)
    return 0;

  /* RIdx body: count, then count * (usage, number, start) 12-byte entries. */
  nresources = a5_be32 (buf + ridx_off);
  entry = ridx_off + 4;
  for (index_ = 0; index_ < nresources; index_++, entry += 12)
    {
      uint32_t res_usage, res_number, start, ctype, csize;

      if (entry + 12 > length)
        break;

      res_usage = a5_be32 (buf + entry);
      res_number = a5_be32 (buf + entry + 4);
      start = a5_be32 (buf + entry + 8);

      if (res_usage != usage || res_number != number)
        continue;

      /* start is an untrusted 32-bit offset; test with subtraction so the
         bounds check cannot be bypassed by unsigned overflow of start + 8.
         (length >= 12 is guaranteed above, so length - 8 does not wrap.) */
      if (start > length - 8)
        return 0;

      ctype = a5_be32 (buf + start);
      csize = a5_be32 (buf + start + 4);

      /* Defensive clamp against a truncated/garbled file.  start + 8 <= length
         holds here, so length - (start + 8) does not wrap. */
      if (csize > length - (start + 8))
        csize = length - (start + 8);

      out->type = ctype;
      out->data = buf + start + 8;
      out->size = csize;
      return 1;
    }

  return 0;
}

/* Write a big-endian 32-bit word. */
static void
a5_put_be32 (uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t) (v >> 24);
  p[1] = (uint8_t) (v >> 16);
  p[2] = (uint8_t) (v >> 8);
  p[3] = (uint8_t) v;
}

/* The whole file in one buffer: what a5blorb_read_slim falls back to. */
static uint8_t *
a5_read_whole (a5_read_at_fn read_at, void *ctx, uint32_t length,
               uint32_t *out_len)
{
  uint8_t *buf = (uint8_t *) malloc (length);

  if (buf == nullptr || !read_at (ctx, 0, buf, length))
    {
      free (buf);
      return nullptr;
    }
  *out_len = length;
  return buf;
}

uint8_t *
a5blorb_read_slim (a5_read_at_fn read_at, void *ctx, uint32_t length,
                   uint32_t *out_len)
{
  struct chunk_t
  {
    uint32_t type, pos, size;   /* pos is the chunk header's offset */
  };
  std::vector<chunk_t> chunks;
  std::unordered_map<uint32_t, size_t> chunk_at;   /* pos -> chunks[] */
  uint8_t head[12];
  uint32_t pos;
  size_t ridx = (size_t) -1;

  if (length == 0)
    return nullptr;
  if (length < 12 || !read_at (ctx, 0, head, 12) || !a5_is_blorb (head, 12))
    return a5_read_whole (read_at, ctx, length, out_len);

  /* Walk the top-level chunks the way a5_each_chunk does, but stop short of
     anything a5_each_chunk would stop at too: such a file is read whole. */
  pos = 12;
  while (pos + 8 <= length)
    {
      uint8_t header[8];
      uint32_t csize, body, next;

      if (!read_at (ctx, pos, header, 8))
        return nullptr;
      csize = a5_be32 (header + 4);
      body = pos + 8;
      if (csize > length - body)
        return a5_read_whole (read_at, ctx, length, out_len);
      if (a5_be32 (header) == a5_fourcc ('R', 'I', 'd', 'x')
          && ridx == (size_t) -1)
        ridx = chunks.size ();
      chunk_at[pos] = chunks.size ();
      chunks.push_back ({ a5_be32 (header), pos, csize });
      next = body + csize + (csize & 1);
      if (next < body)
        return a5_read_whole (read_at, ctx, length, out_len);
      pos = next;
    }
  if (pos < length || ridx == (size_t) -1)
    return a5_read_whole (read_at, ctx, length, out_len);

  /* The resource index, every entry of which has to name a chunk the walk
     found. */
  const chunk_t &index_chunk = chunks[ridx];
  if (index_chunk.size < 4)
    return a5_read_whole (read_at, ctx, length, out_len);
  std::vector<uint8_t> index (index_chunk.size);
  if (!read_at (ctx, index_chunk.pos + 8, index.data (), index_chunk.size))
    return nullptr;
  const uint32_t nresources = a5_be32 (index.data ());
  if (nresources > (index_chunk.size - 4) / 12)
    return a5_read_whole (read_at, ctx, length, out_len);

  /* Drop a chunk only when every entry naming it is a picture or a sound. */
  std::vector<int> media (chunks.size (), 0);   /* 1 media, 2 kept */
  for (uint32_t i = 0; i < nresources; i++)
    {
      const uint8_t *entry = index.data () + 4 + 12 * i;
      const uint32_t usage = a5_be32 (entry);
      const auto found = chunk_at.find (a5_be32 (entry + 8));

      if (found == chunk_at.end ())
        return a5_read_whole (read_at, ctx, length, out_len);
      if (usage == A5_USAGE_PICT || usage == A5_USAGE_SND)
        {
          if (media[found->second] == 0)
            media[found->second] = 1;
        }
      else
        media[found->second] = 2;
    }
  media[ridx] = 2;

  uint32_t kept_entries = 0, dropped = 0;
  for (uint32_t i = 0; i < nresources; i++)
    if (media[chunk_at[a5_be32 (index.data () + 4 + 12 * i + 8)]] != 1)
      kept_entries++;
  for (int m : media)
    dropped += m == 1;
  if (dropped == 0)
    return a5_read_whole (read_at, ctx, length, out_len);

  /* Lay the kept chunks out in their old order.  Only the index changes
     size, and it can only shrink, so the total stays within uint32. */
  std::vector<uint32_t> new_pos (chunks.size (), 0);
  uint32_t total = 12;
  for (size_t c = 0; c < chunks.size (); c++)
    {
      if (media[c] == 1)
        continue;
      const uint32_t size = c == ridx ? 4 + 12 * kept_entries : chunks[c].size;
      new_pos[c] = total;
      total += 8 + size + (size & 1);
    }

  uint8_t *out = (uint8_t *) calloc (total, 1);
  if (out == nullptr)
    return nullptr;
  memcpy (out, head, 12);
  a5_put_be32 (out + 4, total - 8);
  for (size_t c = 0; c < chunks.size (); c++)
    {
      if (media[c] == 1)
        continue;
      uint8_t *const at = out + new_pos[c];
      a5_put_be32 (at, chunks[c].type);
      if (c != ridx)
        {
          a5_put_be32 (at + 4, chunks[c].size);
          if (!read_at (ctx, chunks[c].pos + 8, at + 8, chunks[c].size))
            {
              free (out);
              return nullptr;
            }
          continue;
        }
      a5_put_be32 (at + 4, 4 + 12 * kept_entries);
      a5_put_be32 (at + 8, kept_entries);
      uint8_t *entry_out = at + 12;
      for (uint32_t i = 0; i < nresources; i++)
        {
          const uint8_t *entry = index.data () + 4 + 12 * i;
          const size_t target = chunk_at[a5_be32 (entry + 8)];

          if (media[target] == 1)
            continue;
          memcpy (entry_out, entry, 8);
          a5_put_be32 (entry_out + 8, new_pos[target]);
          entry_out += 12;
        }
    }

  *out_len = total;
  return out;
}

int
a5blorb_find_exec (const uint8_t *buf, uint32_t length, a5_blorb_chunk_t *out)
{
  return a5blorb_find (buf, length, A5_USAGE_EXEC, 0, out);
}

int
a5blorb_find_metadata (const uint8_t *buf, uint32_t length, a5_blorb_chunk_t *out)
{
  if (!a5_is_blorb (buf, length))
    return 0;

  return a5_each_chunk (buf, length,
                        [&] (uint32_t ctype, uint32_t body, uint32_t csize)
                        {
                          if (ctype != a5_fourcc ('I', 'F', 'm', 'd'))
                            return 0;
                          out->type = ctype;
                          out->data = buf + body;
                          out->size = csize;
                          return 1;
                        });
}

int
a5blorb_find_layout (const uint8_t *buf, uint32_t length, a5_blorb_chunk_t *out)
{
  if (!a5_is_blorb (buf, length))
    return 0;

  /* The Generator writes the layout through a data chunk, which is 'TEXT'
     unless something set it to 'BINA' (Blorb.vb, DataChunk.ID); either way
     the payload names its own type in its first four bytes. */
  return a5_each_chunk (buf, length,
                        [&] (uint32_t ctype, uint32_t body, uint32_t csize)
                        {
                          if ((ctype != a5_fourcc ('T', 'E', 'X', 'T')
                               && ctype != a5_fourcc ('B', 'I', 'N', 'A'))
                              || csize <= 4
                              || a5_be32 (buf + body)
                                 != a5_fourcc ('R', 'L', 'A', 'Y'))
                            return 0;
                          out->type = ctype;
                          out->data = buf + body + 4;
                          out->size = csize - 4;
                          return 1;
                        });
}

/* ------------------------------------------------ Runner layout (RLAY) XML */

/*
 * The layout is .NET SOAP, not the XmlTextWriter output a5xml.cpp reads: it
 * carries attributes, namespace prefixes and href back-references, none of
 * which that parser handles.  Only two facts are wanted from it, so scan for
 * them textually rather than build a second DOM.
 */

/* strstr over a buffer that need not be NUL-terminated. */
static const char *
a5_scan (const char *hay, size_t n, const char *needle)
{
  size_t nl = strlen (needle);
  size_t i;

  if (nl == 0 || n < nl)
    return nullptr;
  for (i = 0; i + nl <= n; i++)
    {
      if (hay[i] == needle[0] && memcmp (hay + i, needle, nl) == 0)
        return hay + i;
    }
  return nullptr;
}

/*
 * Inner text of the element starting at `el` (which points at its '<'), as a
 * pointer/length pair into the buffer.  Returns 0 for an empty or self-closing
 * element.
 */
static int
a5_elem_text (const char *el, const char *end,
              const char **text, size_t *text_len)
{
  const char *gt, *lt;

  gt = a5_scan (el, (size_t) (end - el), ">");
  if (gt == nullptr || gt == el || gt[-1] == '/')
    return 0;
  lt = a5_scan (gt + 1, (size_t) (end - gt - 1), "<");
  if (lt == nullptr)
    return 0;
  *text = gt + 1;
  *text_len = (size_t) (lt - gt - 1);
  return 1;
}

/*
 * The caption of the pane whose element body is [span, span_end), resolved
 * through the SOAP id/href indirection when the string is shared.  Returns 0
 * when the pane has no caption.
 */
static int
a5_pane_caption (const char *span, const char *span_end,
                 const char *doc, const char *doc_end,
                 const char **text, size_t *text_len)
{
  const char *el, *gt, *href, *quote, *target;
  char idref[80];
  size_t reflen;

  el = a5_scan (span, (size_t) (span_end - span), "<Text");
  if (el == nullptr || span_end - el < 6
      || (el[5] != ' ' && el[5] != '>' && el[5] != '/'))
    return 0;

  gt = a5_scan (el, (size_t) (span_end - el), ">");
  if (gt == nullptr)
    return 0;

  /* <Text href="#ref-24"/> -- the caption lives in the element with that id.
     */
  href = a5_scan (el, (size_t) (gt - el), "href=\"#");
  if (href == nullptr)
    return a5_elem_text (el, span_end, text, text_len);

  href += strlen ("href=\"#");
  quote = a5_scan (href, (size_t) (gt - href), "\"");
  if (quote == nullptr)
    return 0;
  reflen = (size_t) (quote - href);
  if (reflen == 0 || reflen + strlen ("id=\"\"") >= sizeof idref)
    return 0;
  memcpy (idref, "id=\"", 4);
  memcpy (idref + 4, href, reflen);
  idref[4 + reflen] = '"';
  idref[5 + reflen] = '\0';

  target = a5_scan (doc, (size_t) (doc_end - doc), idref);
  if (target == nullptr)
    return 0;
  /* Back up to the '<' that opens the element carrying the id. */
  while (target > doc && *target != '<')
    target--;
  if (*target != '<')
    return 0;
  return a5_elem_text (target, doc_end, text, text_len);
}

int
a5blorb_layout_pane_open (const uint8_t *xml, uint32_t length,
                          const char *pane)
{
  static const char PANE_TAG[] = "DockableControlPane";
  const char *doc = (const char *) xml;
  const char *doc_end = doc + length;
  const char *at;
  size_t pane_len;

  if (xml == nullptr || length == 0 || pane == nullptr)
    return -1;
  pane_len = strlen (pane);

  at = doc;
  for (;;)
    {
      const char *span, *span_end, *caption;
      size_t caption_len;
      const char *lt;

      at = a5_scan (at, (size_t) (doc_end - at), PANE_TAG);
      if (at == nullptr)
        return -1;
      span = at;
      at += sizeof PANE_TAG - 1;

      /* Skip the matching close tag: the name is preceded by "</", possibly
         through a namespace prefix ("</a1:DockableControlPane>"). */
      for (lt = span; lt > doc && *lt != '<'; lt--)
        ;
      if (*lt == '<' && lt[1] == '/')
        continue;

      /* Panes do not nest, so the element body runs to the next mention of the
         tag -- its own close tag, or the next pane if the file is truncated.
         */
      span_end = a5_scan (at, (size_t) (doc_end - at), PANE_TAG);
      if (span_end == nullptr)
        span_end = doc_end;

      if (!a5_pane_caption (span, span_end, doc, doc_end,
                            &caption, &caption_len))
        continue;
      if (caption_len != pane_len || memcmp (caption, pane, pane_len) != 0)
        continue;

      /* Infragistics writes <Closed> only for a closed pane, but do not rely
         on the omission alone. */
      if (a5_scan (span, (size_t) (span_end - span), "<Closed>true<") != nullptr)
        return 0;
      return 1;
    }
}
