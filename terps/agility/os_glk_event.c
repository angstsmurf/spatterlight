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
 * os_glk_event.c -- The one place that waits for Glk events, and hands those
 * nobody waited for to the parts of the port they concern.
 */

#include "os_glk_internal.h"


/*
 * We have some clever atexit() finalizer handling for exit() calls that
 * come from the core interpreter.  However, an exit() call could also come
 * from Glk; Xkill for example.  To tell the difference, we'll have the
 * event wait function set a flag to indicate when glk_select() is active.
 */
static int gagt_in_glk_select = FALSE;

/*
 * gagt_event_wait()
 *
 * Process Glk events until one of either expected type arrives, and return
 * it; evtype_None as the second type waits for just the first.  Meanwhile
 * the status line (or title) and the startup picture are redrawn when the
 * windows change, and the music hears when a song has ended.
 */
void
gagt_event_wait (glui32 wait_type_1, glui32 wait_type_2, event_t *event)
{
  assert (event);

  do
    {
      gagt_in_glk_select = TRUE;
      glk_select (event);
      gagt_in_glk_select = FALSE;

      switch (event->type)
        {
        case evtype_Arrange:
        case evtype_Redraw:
          gagt_status_redraw ();
          gagt_pictures_redraw ();
          break;

        case evtype_SoundNotify:
          gagt_music_notify (event);
          break;
        }
    }
  while (!(event->type == wait_type_1 || event->type == wait_type_2));
}


/*
 * gagt_event_in_glk_select()
 *
 * Return TRUE if we're currently awaiting an event in glk_select().  Used
 * by the finalizer to distinguish interpreter and glk exit() calls.
 */
int
gagt_event_in_glk_select (void)
{
  return gagt_in_glk_select;
}
