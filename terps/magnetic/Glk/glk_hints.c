/*
 * glk_hints.c -- the hint windows.
 *
 * Split out of glk.c; see glk_internal.h.
 */

#include "glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port hint functions                                            */
/*---------------------------------------------------------------------*/

/* Hint type definitions. */
enum {
  GMS_HINT_TYPE_FOLDER = 1,
  GMS_HINT_TYPE_TEXT = 2
};

/* Success and fail return codes from hint functions. */
static const type8 GMS_HINT_SUCCESS = 1,
                   GMS_HINT_ERROR = 0;

/* Default window sizes for non-windowing Glk libraries. */
static const glui32 GMS_HINT_DEFAULT_WIDTH = 72,
                    GMS_HINT_DEFAULT_HEIGHT = 25;

/*
 * Special hint nodes indicating the root hint node, and a value to signal
 * quit from hints subsystem.
 */
static const type16 GMS_HINT_ROOT_NODE = 0,
                    GMS_HINTS_DONE = USHRT_MAX;

/* Generic hint topic for the root hints node. */
static const char * const GMS_GENERIC_TOPIC = "Hints Menu";

/*
 * Note of the interpreter's hints array.  Note that keeping its address
 * like this assumes that it's either static or heap in the interpreter.
 */
static struct ms_hint *gms_hints = NULL;

/* Details of the current hint node on display from the hints array. */
static type16 gms_current_hint_node = 0;

/*
 * Array of cursors for each hint.  The cursor indicates the current hint
 * position in a folder, and the last hint shown in text hints.  Space
 * is allocated as needed for a given set of hints, and needs to be freed
 * on interpreter exit.
 */
static int *gms_hint_cursor = NULL;


/*
 * gms_get_hint_max_node()
 *
 * Return the maximum hint node referred to by the tree under the given node.
 * The result is the largest index found, or node, if greater.  Because the
 * interpreter doesn't supply it, we need to uncover it the hard way.  The
 * function is recursive, and since it is a tree search, assumes that hints
 * is a tree, not a graph.
 */
static type16
gms_get_hint_max_node (const struct ms_hint hints[], type16 node)
{
  const struct ms_hint *hint;
  int index;
  type16 max_node;
  assert (hints);

  hint = hints + node;
  max_node = node;

  switch (hint->nodetype)
    {
    case GMS_HINT_TYPE_TEXT:
      break;

    case GMS_HINT_TYPE_FOLDER:
      /*
       * Recursively find the maximum node reference for each link, and keep
       * the largest value found.
       */
      for (index = 0; index < hint->elcount; index++)
        {
          type16 link_max;

          link_max = gms_get_hint_max_node (hints, hint->links[index]);
          if (link_max > max_node)
            max_node = link_max;
        }
      break;

    default:
      gms_fatal ("GLK: Invalid hints node type encountered");
      glk_exit ();
    }

  /*
   * Return the largest node reference found, capped to avoid overlapping the
   * special end-hints value.
   */
  return max_node < GMS_HINTS_DONE ? max_node : GMS_HINTS_DONE - 1;
}


/*
 * gms_get_hint_content()
 *
 * Return the content string for a given hint number within a given node.
 * This counts over 'number' ASCII NULs in the node's content, returning
 * the address of the string located this way.
 */
static const char *
gms_get_hint_content (const struct ms_hint hints[], type16 node, int number)
{
  const struct ms_hint *hint;
  int offset, index;
  assert (hints);

  hint = hints + node;

  /* Run through content until 'number' strings found. */
  offset = 0;
  for (index = 0; index < number; index++)
    offset += strlen (hint->content + offset) + 1;

  /* Return the start of the number'th string encountered. */
  return hint->content + offset;
}


/*
 * gms_get_hint_topic()
 *
 * Return the topic string for a given hint node.  This is found by searching
 * the parent node for a link to the node handed in.  For the root node, the
 * string is defaulted, since the root node has no parent.
 */
static const char *
gms_get_hint_topic (const struct ms_hint hints[], type16 node)
{
  assert (hints);

  if (node == GMS_HINT_ROOT_NODE)
    {
      /* If the node is the root node, return a generic string. */
      return GMS_GENERIC_TOPIC;
    }
  else
    {
      type16 parent;
      int index;
      const char *topic;

      /*
       * Search the parent for a link to node, and use that as the hint topic;
       * NULL if none found.
       */
      parent = hints[node].parent;

      topic = NULL;
      for (index = 0; index < hints[parent].elcount; index++)
        {
          if (hints[parent].links[index] == node)
            {
              topic = gms_get_hint_content (hints, parent, index);
              break;
            }
        }

      return topic ? topic : GMS_GENERIC_TOPIC;
    }
}


/*
 * gms_hint_open()
 *
 * If not already open, open the hints windows.  Returns TRUE if the windows
 * opened, or were already open.
 *
 * The function creates two hints windows -- a text grid on top, for menus,
 * and a text buffer below for hints.
 */
static int
gms_hint_open (void)
{
  if (!gms_window.hint_menu)
    {
      assert (!gms_window.hint_text);

      /*
       * Open the hint menu window.  The initial size is two lines, but we'll
       * change this later to suit the hint.
       */
      gms_window.hint_menu = glk_window_open (gms_window.main,
                                              winmethod_Above | winmethod_Fixed,
                                              2, wintype_TextGrid, 0);
      if (!gms_window.hint_menu)
        return FALSE;

      /*
       * Now open the hints text window.  This is set to be 100% of the size
       * of the main window, so should cover what remains of it completely.
       */
      gms_window.hint_text = glk_window_open (gms_window.main,
                                              winmethod_Above
                                                | winmethod_Proportional,
                                              100, wintype_TextBuffer, 0);
      if (!gms_window.hint_text)
        {
          glk_window_close (gms_window.hint_menu, NULL);
          gms_window.hint_menu = NULL;
          return FALSE;
        }
    }

  return TRUE;
}


/*
 * gms_hint_close()
 *
 * If open, close the hints windows.
 */
static void
gms_hint_close (void)
{
  if (gms_window.hint_menu)
    {
      assert (gms_window.hint_text);

      glk_window_close (gms_window.hint_menu, NULL);
      gms_window.hint_menu = NULL;
      glk_window_close (gms_window.hint_text, NULL);
      gms_window.hint_text = NULL;
    }
}


/*
 * gms_hint_windows_available()
 *
 * Return TRUE if hints windows are available.  If they're not, the hints
 * system will need to use alternative output methods.
 */
static int
gms_hint_windows_available (void)
{
  return (gms_window.hint_menu && gms_window.hint_text);
}


/*
 * gms_hint_menu_print()
 * gms_hint_menu_header()
 * gms_hint_menu_justify()
 * gms_hint_text_print()
 * gms_hint_menutext_done()
 * gms_hint_menutext_start()
 *
 * Output functions for writing hints.  These functions will write to hints
 * windows where available, and to the main window where not.  When writing
 * to hints windows, they also take care not to line wrap in the menu window.
 * Limited formatting is available.
 */
static void
gms_hint_menu_print (int line, int column, const char *string,
                     glui32 width, glui32 height)
{
  assert (string);

  /* Ignore the call if the text position is outside the window. */
  if (!(line > height || column > width))
    {
      if (gms_hint_windows_available ())
        {
          int posn, index;

          glk_window_move_cursor (gms_window.hint_menu, column, line);
          glk_set_window (gms_window.hint_menu);

          /* Write until the end of the string, or the end of the window. */
          for (posn = column, index = 0;
               posn < width && index < strlen (string); posn++, index++)
            {
              glk_put_char (string[index]);
            }

          glk_set_window (gms_window.main);
        }
      else
        {
          static int current_line = 0;    /* Retained line number */
          static int current_column = 0;  /* Retained col number */

          int index;

          /*
           * Check the line number against the last one output.  If it is less,
           * assume the start of a new block.  In this case, perform a hokey
           * type of screen clear.
           */
          if (line < current_line)
            {
              for (index = 0; index < height; index++)
                gms_normal_char ('\n');

              current_line = 0;
              current_column = 0;
            }

          /* Print blank lines until the target line is reached. */
          for (; current_line < line; current_line++)
            {
              gms_normal_char ('\n');
              current_column = 0;
            }

          /* Now print spaces until the target column is reached. */
          for (; current_column < column; current_column++)
            gms_normal_char (' ');

          /*
           * Write characters until the end of the string, or the end of the
           * (self-imposed not-really-there) window.
           */
          for (index = 0;
               current_column < width && index < strlen (string);
               current_column++, index++)
            {
              gms_normal_char (string[index]);
            }
        }
    }
}

static void
gms_hint_menu_header (int line, const char *string,
                      glui32 width, glui32 height)
{
  int posn, length;
  assert (string);

  /* Output the text in the approximate line center. */
  length = strlen (string);
  posn = length < width ? (width - length) / 2 : 0;
  gms_hint_menu_print (line, posn, string, width, height);
}

static void
gms_hint_menu_justify (int line,
                       const char *left_string, const char *right_string,
                       glui32 width, glui32 height)
{
  int posn, length;
  assert (left_string && right_string);

  /* Write left text normally to window left. */
  gms_hint_menu_print (line, 0, left_string, width, height);

  /* Output the right text flush with the right of the window. */
  length = strlen (right_string);
  posn = length < width ? width - length : 0;
  gms_hint_menu_print (line, posn, right_string, width, height);
}

static void
gms_hint_text_print (const char *string)
{
  assert (string);

  if (gms_hint_windows_available ())
    {
      glk_set_window (gms_window.hint_text);
      glk_put_string ((char *) string);
      glk_set_window (gms_window.main);
    }
  else
    gms_normal_string (string);
}

static void
gms_hint_menutext_start (void)
{
  /*
   * Twiddle for non-windowing libraries; 'clear' the main window by writing
   * a null string at line 1, then a null string at line 0.  This works
   * because we know the current output line in gms_hint_menu_print() is zero,
   * since we set it that way with gms_hint_menutext_done(), or if this is
   * the first call, then that's its initial value.
   */
  if (!gms_hint_windows_available ())
    {
      gms_hint_menu_print (1, 0, "",
                           GMS_HINT_DEFAULT_WIDTH, GMS_HINT_DEFAULT_HEIGHT);
      gms_hint_menu_print (0, 0, "",
                           GMS_HINT_DEFAULT_WIDTH, GMS_HINT_DEFAULT_HEIGHT);
    }
}

static void
gms_hint_menutext_done (void)
{
  /*
   * Twiddle for non-windowing libraries; 'clear' the main window by writing
   * an empty string to line zero.  For windowing Glk libraries, this function
   * does nothing.
   */
  if (!gms_hint_windows_available ())
    {
      gms_hint_menu_print (0, 0, "",
                           GMS_HINT_DEFAULT_WIDTH, GMS_HINT_DEFAULT_HEIGHT);
    }
}


/*
 * gms_hint_menutext_char_event()
 *
 * Request and return a character event from the hints windows.  In practice,
 * this means either of the hints windows if available, or the main window
 * if not.
 */
static void
gms_hint_menutext_char_event (event_t * event)
{
  assert (event);

  if (gms_hint_windows_available ())
    {
      glk_request_char_event (gms_window.hint_menu);
      glk_request_char_event (gms_window.hint_text);

      gms_event_wait (evtype_CharInput, event);
      assert (event->win == gms_window.hint_menu
              || event->win == gms_window.hint_text);

      glk_cancel_char_event (gms_window.hint_menu);
      glk_cancel_char_event (gms_window.hint_text);
    }
  else
    {
      glk_request_char_event (gms_window.main);
      gms_event_wait (evtype_CharInput, event);
    }
}


/*
 * gms_hint_arrange_windows()
 *
 * Arrange the hints windows so that the hint menu window has the requested
 * number of lines.  Returns the actual hint menu window width and height,
 * or defaults if no hints windows are available.
 */
static void
gms_hint_arrange_windows (int requested_lines, glui32 * width, glui32 * height)
{
  if (gms_hint_windows_available ())
    {
      winid_t parent;

      /* Resize the hint menu window to fit the current hint. */
      parent = glk_window_get_parent (gms_window.hint_menu);
      glk_window_set_arrangement (parent,
                                  winmethod_Above | winmethod_Fixed,
                                  requested_lines, NULL);

      /* Measure, and return the size of the hint menu window. */
      glk_window_get_size (gms_window.hint_menu, width, height);

      /* Clear both the hint menu and the hint text window. */
      glk_window_clear (gms_window.hint_menu);
      glk_window_clear (gms_window.hint_text);
    }
  else
    {
      /*
       * No hints windows, so default width and height.  The hints output
       * functions will cope with this.
       */
      if (width)
        *width = GMS_HINT_DEFAULT_WIDTH;
      if (height)
        *height = GMS_HINT_DEFAULT_HEIGHT;
    }
}


/*
 * gms_hint_display_folder()
 *
 * Update the hints windows for the given folder hint node.
 */
static void
gms_hint_display_folder (const struct ms_hint hints[],
                         const int cursor[], type16 node)
{
  glui32 width, height;
  int line, index;
  assert (hints && cursor);

  /*
   * Arrange windows to suit the hint folder.  For a folder menu window we
   * use one line for each element, three for the controls, and two spacers,
   * making a total of five additional lines.  Width and height receive the
   * actual menu window dimensions.
   */
  gms_hint_arrange_windows (hints[node].elcount + 5, &width, &height);

  /* Paint in the menu header. */
  line = 0;
  gms_hint_menu_header (line++,
                        gms_get_hint_topic (hints, node),
                        width, height);
  gms_hint_menu_justify (line++,
                         " N = next subject  ", "  P = previous ",
                         width, height);
  gms_hint_menu_justify (line++,
                         " RETURN = read subject  ",
                         node == GMS_HINT_ROOT_NODE
                           ? "  Q = resume game " : "  Q = previous menu ",
                         width, height);

  /*
   * Output a blank line, then the menu for the node's folder hint.  The folder
   * text for the selected hint is preceded by a '>' pointer.
   */
  line++;
  for (index = 0; index < hints[node].elcount; index++)
    {
      gms_hint_menu_print (line, 3,
                           index == cursor[node] ? ">" : " ",
                           width, height);
      gms_hint_menu_print (line++, 5,
                           gms_get_hint_content (hints, node, index),
                           width, height);
    }

  /*
   * Terminate with a blank line; using a single space here improves cursor
   * positioning for optimized output libraries (for example, without it,
   * curses output will leave the cursor at the end of the previous line).
   */
  gms_hint_menu_print (line, 0, " ", width, height);
}


/*
 * gms_hint_display_text()
 *
 * Update the hints windows for the given text hint node.
 */
static void
gms_hint_display_text (const struct ms_hint hints[],
                       const int cursor[], type16 node)
{
  glui32 width, height;
  int line, index;
  assert (hints && cursor);

  /*
   * Arrange windows to suit the hint text.  For a hint menu, we use a simple
   * two-line set of controls; everything else is in the hints text window.
   * Width and height receive the actual menu window dimensions.
   */
  gms_hint_arrange_windows (2, &width, &height);

  /* Paint in a short menu header. */
  line = 0;
  gms_hint_menu_header (line++,
                        gms_get_hint_topic (hints, node),
                        width, height);
  gms_hint_menu_justify (line++,
                         " RETURN = read hint  ", "  Q = previous menu ",
                         width, height);

  /*
   * Output hints to the hints text window.  Hints not yet exposed are
   * indicated by the cursor for the hint, and are displayed as a dash.
   */
  gms_hint_text_print ("\n");
  for (index = 0; index < hints[node].elcount; index++)
    {
      char buffer[16];

      snprintf (buffer, sizeof(buffer), "%3d.  ", index + 1);
      gms_hint_text_print (buffer);

      gms_hint_text_print (index < cursor[node]
                           ? gms_get_hint_content (hints, node, index) : "-");
      gms_hint_text_print ("\n");
    }
}


/*
 * gms_hint_display()
 *
 * Display the given hint using the appropriate display function.
 */
static void
gms_hint_display (const struct ms_hint hints[],
                  const int cursor[], type16 node)
{
  assert (hints && cursor);

  switch (hints[node].nodetype)
    {
    case GMS_HINT_TYPE_TEXT:
      gms_hint_display_text (hints, cursor, node);
      break;

    case GMS_HINT_TYPE_FOLDER:
      gms_hint_display_folder (hints, cursor, node);
      break;

    default:
      gms_fatal ("GLK: Invalid hints node type encountered");
      glk_exit ();
    }
}


/*
 * gms_hint_key_to_response()
 *
 * Convert a Glk keycode into a single response character: 'N' and 'P' for
 * the next and previous entry of a folder, '\n' to open an entry or show
 * the next line of a hint, 'Q' to go back.  Other keys are their upper case
 * character, or 0.  A text hint has no use for 'N' and 'P' and ignores them.
 */
static unsigned char
gms_hint_key_to_response (glui32 keycode)
{
  switch (keycode)
    {
    case keycode_Down:
      return 'N';
    case keycode_Up:
      return 'P';
    case keycode_Right:
    case keycode_Return:
      return '\n';
    case keycode_Left:
    case keycode_Escape:
      return 'Q';
    default:
      return keycode <= UCHAR_MAX ? glk_char_to_upper (keycode) : 0;
    }
}


/*
 * gms_hint_handle_folder()
 *
 * Handle a Glk keycode for the given folder hint.  Return the next node to
 * handle, or the special end-hints on Quit at the root node.
 */
static type16
gms_hint_handle_folder (const struct ms_hint hints[],
                        int cursor[], type16 node, glui32 keycode)
{
  unsigned char response;
  type16 next_node;
  assert (hints && cursor);

  response = gms_hint_key_to_response (keycode);

  /*
   * Now handle the response character.  We'll default the next node to be
   * this node, but a response case can change it.
   */
  next_node = node;
  switch (response)
    {
    case 'N':
      /* Advance the hint cursor, wrapping at the folder end. */
      if (cursor[node] < hints[node].elcount - 1)
        cursor[node]++;
      else
        cursor[node] = 0;
      break;

    case 'P':
      /* Regress the hint cursor, wrapping at the folder start. */
      if (cursor[node] > 0)
        cursor[node]--;
      else
        cursor[node] = hints[node].elcount - 1;
      break;

    case '\n':
      /* The next node is the hint node at the cursor position. */
      next_node = hints[node].links[cursor[node]];
      break;

    case 'Q':
      /* If root, we're done; if not, next node is node's parent. */
      next_node = node == GMS_HINT_ROOT_NODE
                  ? GMS_HINTS_DONE : hints[node].parent;
      break;

    default:
      break;
    }

  return next_node;
}


/*
 * gms_hint_handle_text()
 *
 * Handle a Glk keycode for the given text hint.  Return the next node to
 * handle.
 */
static type16
gms_hint_handle_text (const struct ms_hint hints[],
                      int cursor[], type16 node, glui32 keycode)
{
  unsigned char response;
  type16 next_node;
  assert (hints && cursor);

  response = gms_hint_key_to_response (keycode);

  /*
   * Now handle the response character.  We'll default the next node to be
   * this node, but a response case can change it.
   */
  next_node = node;
  switch (response)
    {
    case '\n':
      /* If not at end of the hint, advance the hint cursor. */
      if (cursor[node] < hints[node].elcount)
        cursor[node]++;
      break;

    case 'Q':
      /* Done with this hint node, so next node is its parent. */
      next_node = hints[node].parent;
      break;

    default:
      break;
    }

  return next_node;
}


/*
 * gms_hint_handle()
 *
 * Handle a Glk keycode for the given hint using the appropriate handler
 * function.  Return the next node to handle.
 */
static type16
gms_hint_handle (const struct ms_hint hints[],
                 int cursor[], type16 node, glui32 keycode)
{
  type16 next_node;
  assert (hints && cursor);

  switch (hints[node].nodetype)
    {
    case GMS_HINT_TYPE_TEXT:
      next_node = gms_hint_handle_text (hints, cursor, node, keycode);
      break;

    case GMS_HINT_TYPE_FOLDER:
      next_node = gms_hint_handle_folder (hints, cursor, node, keycode);
      break;

    default:
      gms_fatal ("GLK: Invalid hints node type encountered");
      glk_exit ();
    }

  return next_node;
}


/*
 * ms_showhints()
 *
 * Start game hints.  These are modal, though there's no overriding Glk
 * reason why.  It's just that this matches the way they're implemented by
 * most Inform games.  This may not be the best way of doing help, but at
 * least it's likely to be familiar, and anything more ambitious may be
 * beyond the current Glk capabilities.
 *
 * This function uses CRCs to detect any change of hints data.  Normally,
 * we'd expect none, at least within a given game run, but we can probably
 * handle it okay if it happens.
 */
type8
ms_showhints (struct ms_hint * hints)
{
  static int is_initialized = FALSE;
  static glui32 current_crc = 0;

  type16 hint_count;
  glui32 crc;
  assert (hints);

  /*
   * Find the number of hints in the array.  To do this, we'll visit every
   * node in a tree search, starting at the root, to locate the maximum node
   * number found, then add one to that.  It's a pity that the interpreter
   * doesn't hand us this information directly.
   */
  hint_count = gms_get_hint_max_node (hints, GMS_HINT_ROOT_NODE) + 1;

  /*
   * Calculate a CRC for the hints array data.  If the CRC has changed, or
   * this is the first call, assign a new cursor array.
   */
  crc = gms_get_buffer_crc (hints, hint_count * sizeof (*hints));
  if (crc != current_crc || !is_initialized)
    {
      int bytes;

      /* Allocate new cursors, and set all to zero initial state. */
      free (gms_hint_cursor);
      bytes = hint_count * sizeof (*gms_hint_cursor);
      gms_hint_cursor = gms_malloc (bytes);
      memset (gms_hint_cursor, 0, bytes);

      /*
       * Retain the hints CRC, for later comparisons, and set is_initialized
       * flag.
       */
      current_crc = crc;
      is_initialized = TRUE;
    }

  /*
   * Save the hints array passed in.  This is done here since even if the data
   * remains the same (found by the CRC check above), the pointer to it might
   * have changed.
   */
  gms_hints = hints;

  /*
   * Try to create the hints windows.  If they can't be created, perhaps
   * because the Glk library doesn't support it, the output functions will
   * work around this.
   */
  gms_hint_open ();
  gms_hint_menutext_start ();

  /*
   * Begin hints display at the root node, and navigate until the user exits
   * hints.
   */
  gms_current_hint_node = GMS_HINT_ROOT_NODE;
  while (gms_current_hint_node != GMS_HINTS_DONE)
    {
      event_t event;

      assert (gms_current_hint_node < hint_count);
      gms_hint_display (gms_hints, gms_hint_cursor, gms_current_hint_node);

      /* Get and handle a character key event for hint navigation. */
      gms_hint_menutext_char_event (&event);
      assert (event.type == evtype_CharInput);
      gms_current_hint_node = gms_hint_handle (gms_hints,
                                               gms_hint_cursor,
                                               gms_current_hint_node,
                                               event.val1);
    }

  /* Done with hint windows. */
  gms_hint_menutext_done ();
  gms_hint_close ();

  return GMS_HINT_SUCCESS;
}


/*
 * gms_hint_redraw()
 *
 * Update the hints windows for the current hint.  This function should be
 * called from the event handler on resize events, to repaint the hints
 * display.  It does nothing if no hints windows have been opened, since
 * in this case, there's no resize action required -- either we're not in
 * the hints subsystem, or hints are being displayed in the main game
 * window, for whatever reason.
 */
void
gms_hint_redraw (void)
{
  if (gms_hint_windows_available ())
    {
      assert (gms_hints && gms_hint_cursor);
      gms_hint_display (gms_hints, gms_hint_cursor, gms_current_hint_node);
    }
}


/*
 * gms_hints_cleanup()
 *
 * Free memory resources allocated by hints functions.  Called on game
 * end.
 */
void
gms_hints_cleanup (void)
{
  free (gms_hint_cursor);
  gms_hint_cursor = NULL;

  gms_hints = NULL;
  gms_current_hint_node = 0;
}
