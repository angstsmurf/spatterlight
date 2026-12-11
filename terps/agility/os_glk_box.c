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
 * os_glk_box.c -- Box drawing (agt_makebox, agt_qnewline and
 * agt_endbox).
 */

#include "os_glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port box drawing functions                                     */
/*---------------------------------------------------------------------*/

/* Saved details of any current box dimensions and flags. */
static unsigned long gagt_box_flags = 0;
static int gagt_box_busy = FALSE,
           gagt_box_width = 0,
           gagt_box_height = 0,
           gagt_box_startx = 0;


/*
 * gagt_box_rule()
 * gagt_box_position()
 *
 * Draw a line at the top or bottom of a box, and position the cursor
 * with a box indent.
 */
static void
gagt_box_rule (int width)
{
  char *ruler;

  /* Write a +--...--+ ruler to delimit a box. */
  ruler = gagt_malloc (width + 2 + 1);
  memset (ruler + 1, '-', width);
  ruler[0] = ruler[width + 1] = '+';
  ruler[width + 2] = '\0';
  agt_puts (ruler);
  free (ruler);
}

static void
gagt_box_position (int indent)
{
  char *spaces;

  /* Write a newline before the indent. */
  agt_newline ();

  /* Write the indent to the start of box text. */
  spaces = gagt_malloc (indent + 1);
  memset (spaces, ' ', indent);
  spaces[indent] = '\0';
  agt_puts (spaces);
  free (spaces);
}


/*
 * agt_makebox()
 * agt_qnewline()
 * agt_endbox()
 *
 * Start a box of given width, height, and with given flags.  Write a new
 * line in the box.  And end the box.
 */
void
agt_makebox (int width, int height, unsigned long flags)
{
  assert (!gagt_box_busy);

  gagt_box_busy = TRUE;
  gagt_box_flags = flags;
  gagt_box_width = width;
  gagt_box_height = height;

  /* If no centering requested, set the indent to zero. */
  if (gagt_box_flags & TB_NOCENT)
    gagt_box_startx = 0;
  else
    {
      int centering_width;

      /*
       * Calculate the indent for centering, adding 4 characters for borders.
       * Here, since screen_width is artificial, we'll center off status_width
       * if it is less than screen width, otherwise we'll center by using
       * screen_width.  The reason for shrinking to screen_width is that if
       * we don't, we could drive curr_x to beyond screen_width with our box
       * indentations, and that confuses AGiliTy.
       */
      if (status_width < screen_width)
        centering_width = status_width;
      else
        centering_width = screen_width;
      if (gagt_box_flags & TB_BORDER)
        gagt_box_startx = (centering_width - gagt_box_width - 4) / 2;
      else
        gagt_box_startx = (centering_width - gagt_box_width) / 2;

      /* If the box turns out wider than the window, abandon centering. */
      if (gagt_box_startx < 0)
        gagt_box_startx = 0;
    }

  /*
   * When in a box, we'll coerce fixed width font by setting it in the AGT
   * font attributes.  This ensures that the box displays as accurately as
   * we're able to achieve.
   */
  gagt_coerce_fixed_font (TRUE);

  /* Position the cursor for the box, and if bordered, write the rule. */
  gagt_box_position (gagt_box_startx);
  if (gagt_box_flags & TB_BORDER)
    {
      gagt_box_rule (gagt_box_width + 2);
      gagt_box_position (gagt_box_startx);
      agt_puts ("| ");
    }

  gagt_debug ("agt_makebox", "width=%d, height=%d, flags=0x%lx",
              width, height, flags);
}

void
agt_qnewline (void)
{
  assert (gagt_box_busy);

  /* Write box characters for the current and next line. */
  if (gagt_box_flags & TB_BORDER)
    {
      agt_puts (" |");
      gagt_box_position (gagt_box_startx);
      agt_puts ("| ");
    }
  else
    gagt_box_position (gagt_box_startx);

  gagt_debug ("agt_qnewline", "");
}

void
agt_endbox (void)
{
  assert (gagt_box_busy);

  /* Finish off the current box. */
  if (gagt_box_flags & TB_BORDER)
    {
      agt_puts (" |");
      gagt_box_position (gagt_box_startx);
      gagt_box_rule (gagt_box_width + 2);
    }
  agt_newline ();

  /* An extra newline here improves the appearance. */
  agt_newline ();

  /* Back to allowing proportional font output again. */
  gagt_coerce_fixed_font (FALSE);

  /* A title in a box may be filled in in the status grid. */
  if (gagt_box_flags & TB_TTL)
    gagt_title_box_closed ();

  gagt_box_busy = FALSE;
  gagt_box_flags = gagt_box_width = gagt_box_startx = 0;

  gagt_debug ("agt_endbox", "");
}
