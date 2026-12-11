/* vi: set ts=2 shiftwidth=2 expandtab:
 *
 * Copyright (C) 2002-2006  Simon Baldwin, simon_baldwin@yahoo.com
 * Mac portions Copyright (C) 2002  Ben Hines
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of version 2 of the GNU General Public License
 * as published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301
 * USA
 */

/*
 * os_glk_buffer.c -- Output buffering: the current line (agt_puts) and the page buffer of
 * finished lines (agt_newline).
 */

#include "os_glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port output buffering functions                                */
/*---------------------------------------------------------------------*/

/*
 * Buffering game output happens at two levels.  The first level is a single
 * line buffer, used to catch text sent to us with agt_puts().  In parallel
 * with the text strings, we keep and buffer the game text attributes, as
 * handed to agt_textcolor(), that are in effect at the time the string is
 * handed to us, packed for brevity.
 *
 * As each line is completed, by a call to agt_newline(), this single line
 * buffer is transferred to a main text page buffer.  The main page buffer
 * has places in it where we can assign paragraph, font hints, and perhaps
 * other marker information to a line.  Initially unset, they're filled in
 * at the point where we need to display the buffer.
 */


/* Magic number used to ensure a pointer points to a page buffer line. */
static const unsigned int GAGT_LINE_MAGIC = 0x5bc14482;


/*
 * Definition of the actual page buffer.  This is a doubly-linked list of
 * lines, with a tail pointer to facilitate adding entries at the end.
 */
static gagt_lineref_t gagt_page_head = NULL,
                      gagt_page_tail = NULL;

/*
 * Definition of the current output line; this one is appended to on
 * agt_puts(), and transferred into the page buffer on agt_newline().
 */
gagt_string_t gagt_current_buffer = { NULL, NULL, 0, 0 };

typedef gagt_string_t *gagt_stringref_t;

/*
 * gagt_string_append()
 * gagt_string_transfer()
 * gagt_string_free()
 *
 * String append, move, and allocation free for string_t buffers.
 */
static void
gagt_string_append (gagt_stringref_t buffer, glui32 *string,
                    unsigned char packed_attributes)
{
  int length, elements;

  /*
   * Find the size we'll need from the line buffer to add this string,
   * and grow buffer if necessary.
   */
  length = gagt_strlen_uni (string);
  if (length == 0)
    return;
  for (elements = buffer->allocation;
       elements < buffer->length + length; )
    elements = elements == 0 ? 1 : elements << 1;

  if (elements > buffer->allocation)
    {
      buffer->data = gagt_realloc (buffer->data,
                                   elements * sizeof (*buffer->data));
      buffer->attributes = gagt_realloc (buffer->attributes,
                                         elements * sizeof (*buffer->attributes));

      buffer->allocation = elements;
    }

  /* Add string to the line buffer, and store packed text attributes. */
  memcpy (buffer->data + buffer->length, string, length * sizeof (glui32));
  memset (buffer->attributes + buffer->length, packed_attributes, length);

  buffer->length += length;
}

static void
gagt_string_transfer (gagt_stringref_t from, gagt_stringref_t to)
{
  *to = *from;
  from->data = NULL;
  from->attributes = NULL;
  from->allocation = from->length = 0;
}

static void
gagt_string_free (gagt_stringref_t buffer)
{
  free (buffer->data);
  free (buffer->attributes);
  buffer->data = NULL;
  buffer->attributes = NULL;
  buffer->allocation = buffer->length = 0;
}


/*
 * gagt_get_string_indent()
 * gagt_get_string_outdent()
 * gagt_get_string_real_length()
 * gagt_is_string_blank()
 * gagt_is_string_hyphenated()
 *
 * Metrics functions for string_t buffers.
 */
static int
gagt_get_string_indent (const gagt_stringref_t buffer)
{
  int indent, index;

  indent = 0;
  for (index = 0;
       index < buffer->length && gagt_uni_isspace (buffer->data[index]);
       index++)
    indent++;

  return indent;
}

static int
gagt_get_string_outdent (const gagt_stringref_t buffer)
{
  int outdent, index;

  outdent = 0;
  for (index = buffer->length - 1;
       index >= 0 && gagt_uni_isspace (buffer->data[index]); index--)
    outdent++;

  return outdent;
}


static int
gagt_get_string_real_length (const gagt_stringref_t buffer)
{
  int indent, outdent;

  indent = gagt_get_string_indent (buffer);
  outdent = gagt_get_string_outdent (buffer);

  return indent == buffer->length ? 0 : buffer->length - indent - outdent;
}

static int
gagt_is_string_blank (const gagt_stringref_t buffer)
{
  return gagt_get_string_indent (buffer) == buffer->length;
}

static int
gagt_is_string_hyphenated (const gagt_stringref_t buffer)
{
  int is_hyphenated;

  is_hyphenated = FALSE;

  if (!gagt_is_string_blank (buffer)
      && gagt_get_string_real_length (buffer) > 1)
    {
      int last;

      last = buffer->length - gagt_get_string_outdent (buffer) - 1;

      if (buffer->data[last] == '-')
        {
          if (gagt_uni_isalpha (buffer->data[last - 1]))
            is_hyphenated = TRUE;
        }
    }

  return is_hyphenated;
}


/*
 * gagt_output_delete()
 *
 * Delete all buffered page and line text.  Free all malloc'ed buffer memory,
 * and return the buffer variables to their initial values.
 */
void
gagt_output_delete (void)
{
  gagt_lineref_t line, next_line;

  for (line = gagt_page_head; line; line = next_line)
    {
      assert (line->magic == GAGT_LINE_MAGIC);
      next_line = line->next;

      gagt_string_free (&line->buffer);

      memset (line, 0, sizeof (*line));
      free (line);
    }

  gagt_page_head = gagt_page_tail = NULL;

  gagt_string_free (&gagt_current_buffer);
}


/*
 * agt_puts()
 *
 * Buffer the string passed in into our current single line buffer.  The
 * function converts from IBM code page 437 to Unicode before buffering.
 */
void
agt_puts (const char *cp_string)
{
  assert (cp_string);

  if (!BATCH_MODE)
    {
      glui32 *uni_string;
      unsigned char packed;
      int length;

      /* Update the apparent (virtual) window x position. */
      length = strlen (cp_string);
      curr_x += length;

      /*
       * Convert the buffer from IBM cp 437 to Unicode, and add string and
       * packed text attributes to the current line buffer.
       */
      uni_string = gagt_malloc ((length + 1) * sizeof (glui32));
      gagt_cp_to_uni ((const unsigned char *)cp_string, uni_string);
      packed = gagt_pack_current_attributes ();
      gagt_string_append (&gagt_current_buffer, uni_string, packed);

      /* Add the string to any script file. */
      if (script_on) {
        unsigned char *script_string = gagt_malloc (length + 1);
        gagt_cp_to_iso ((const unsigned char *)cp_string, script_string);
        textputs (scriptfile, (const char *)script_string);
        free (script_string);
      }

      free (uni_string);
      gagt_debug ("agt_puts", "string='%s'", cp_string);
    }
}


/*
 * agt_newline()
 *
 * Accept a newline to the main window.  Our job here is to append the
 * current line buffer to the page buffer, and clear the line buffer to
 * begin accepting new text.
 */
void
agt_newline (void)
{
  if (!BATCH_MODE)
    {
      gagt_lineref_t line;
      int list_mark;

      /* Update the apparent (virtual) window x position. */
      curr_x = 0;

      /* Create a new line entry for the page buffer. */
      line = gagt_malloc (sizeof (*line));
      line->magic = GAGT_LINE_MAGIC;

      /* Move the line from the line buffer into the page buffer. */
      gagt_string_transfer (&gagt_current_buffer, &line->buffer);

      /* Fill in the line buffer metrics. */
      line->indent = gagt_get_string_indent (&line->buffer);
      line->outdent = gagt_get_string_outdent (&line->buffer);
      line->real_length = gagt_get_string_real_length (&line->buffer);
      line->is_blank = gagt_is_string_blank (&line->buffer);
      line->is_hyphenated = gagt_is_string_hyphenated (&line->buffer);
      line->keeps_hyphen = FALSE;

      /* The interpreter flags the lines of its object lists. */
      list_mark = take_list_line ();
      line->is_list_item = (list_mark == LIST_ENTRY_START);
      line->in_list = (list_mark != 0);

      /* For now, default the remaining page buffer fields for the line. */
      line->paragraph = NULL;
      line->font_hint = HINT_NONE;

      /* Add to the list, creating a new list if necessary. */
      line->next = NULL;
      line->prior = gagt_page_tail;
      if (gagt_page_head)
        gagt_page_tail->next = line;
      else
        gagt_page_head = line;
      gagt_page_tail = line;

      /* Add a newline to any script file. */
      if (script_on)
        textputs (scriptfile, "\n");

      gagt_debug ("agt_newline", "");
    }
}


/*
 * gagt_get_first_page_line()
 * gagt_get_next_page_line()
 * gagt_get_prior_page_line()
 *
 * Iterator functions for the page buffer.  These functions return the first
 * line from the page buffer, the next line, or the previous line, given a
 * line, respectively.  They return NULL if no lines, or no more lines, are
 * available.
 */
gagt_lineref_t
gagt_get_first_page_line (void)
{
  gagt_lineref_t line;

  line = gagt_page_head;
  assert (!line || line->magic == GAGT_LINE_MAGIC);
  return line;
}

gagt_lineref_t
gagt_get_next_page_line (const gagt_lineref_t line)
{
  gagt_lineref_t next_line;
  assert (line && line->magic == GAGT_LINE_MAGIC);

  next_line = line->next;
  assert (!next_line || next_line->magic == GAGT_LINE_MAGIC);
  return next_line;
}

gagt_lineref_t
gagt_get_prior_page_line (const gagt_lineref_t line)
{
  gagt_lineref_t prior_line;
  assert (line && line->magic == GAGT_LINE_MAGIC);

  prior_line = line->prior;
  assert (!prior_line || prior_line->magic == GAGT_LINE_MAGIC);
  return prior_line;
}
