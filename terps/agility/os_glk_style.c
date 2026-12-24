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
 * os_glk_style.c -- AGT colours and text attributes (agt_textcolor), packing them per
 * character, and choosing the Glk style for a set of them.
 */

#include "os_glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port color and text attribute handling                         */
/*---------------------------------------------------------------------*/


/*
 * Attributes as currently set by AGiliTy.  The default values set up here
 * correspond to AGT_NORMAL.  The color is AGT_NORMAL for the scheme's
 * normal text, which need not be white, and AGT_WHITE for white itself.
 */
static gagt_attrset_t gagt_current_attribute_set = { AGT_NORMAL, FALSE,
                                                     FALSE, FALSE };

/*
 * An extra flag to indicate if we have coerced fixed font override.  On
 * some occasions, we need to ensure that we get fixed font no matter what
 * the game says.
 */
static int gagt_coerced_fixed = FALSE;

/*
 * Bit masks for packing colors and attributes.  Normally, I don't like
 * bit-twiddling all that much, but for packing all of the above into a
 * single byte, that's what we need.  Stuff color into the low four bits,
 * convenient since color is from 0 to 9, then use three bits for the other
 * attributes.
 */
static const unsigned char GAGT_COLOR_MASK = 0x0f,
                           GAGT_BLINK_MASK = 1 << 4,
                           GAGT_FIXED_MASK = 1 << 5,
                           GAGT_EMPHASIS_MASK = 1 << 6;


/*
 * agt_textcolor()
 *
 * The AGiliTy porting guide defines the use of this function as:
 *
 *   Set text color to color #c, where the colors are as follows:
 *    0=Black, 1=Blue,    2=Green, 3=Cyan,
 *    4=Red,   5=Magenta, 6=Brown,
 *    7=Normal("White"-- which may actually be some other color)
 *       This should turn off blinking, bold, color, etc. and restore
 *       the text mode to its default appearance.
 *    8=Turn on blinking.
 *    9= *Just* White (not neccessarily "normal" and no need to turn off
 *        blinking)
 *   10=Turn on fixed pitch font.
 *   11=Turn off fixed pitch font
 *   Also used to set other text attributes:
 *     -1=emphasized text, used (e.g.) for room titles
 *     -2=end emphasized text
 *
 * Here we try to make sense of all this.  Given an argument, we'll try to
 * update our separated color and text attributes flags to reflect the
 * expected text rendering.
 */
void
agt_textcolor (int color)
{
  switch (color)
    {
    case AGT_BLACK:
    case AGT_BLUE:
    case AGT_GREEN:
    case AGT_CYAN:
    case AGT_RED:
    case AGT_MAGENTA:
    case AGT_BROWN:
    case AGT_WHITE:
      gagt_current_attribute_set.color = color;
      break;

    case AGT_NORMAL:
      gagt_current_attribute_set.color = AGT_NORMAL;
      gagt_current_attribute_set.blink = FALSE;
      gagt_current_attribute_set.fixed = FALSE;
      gagt_current_attribute_set.emphasis = FALSE;
      break;

    case AGT_BLINKING:
      gagt_current_attribute_set.blink = TRUE;
      break;

    case AGT_FIXED_FONT:
      gagt_current_attribute_set.fixed = TRUE;
      break;

    case AGT_VARIABLE_FONT:
      gagt_current_attribute_set.fixed = FALSE;
      break;

    case AGT_EMPHASIS:
      gagt_current_attribute_set.emphasis = TRUE;
      break;

    case AGT_DE_EMPHASIS:
      gagt_current_attribute_set.emphasis = FALSE;
      break;

    default:
      gagt_fatal ("GLK: Unknown color encountered");
    }

  gagt_debug ("agt_textcolor", "color=% d -> %d%s%s%s",
              color,
              gagt_current_attribute_set.color,
              gagt_current_attribute_set.blink ? " blink" : "",
              gagt_current_attribute_set.fixed ? " fixed" : "",
              gagt_current_attribute_set.emphasis ? " bold" : "");
}


/*
 * gagt_coerce_fixed_font()
 *
 * This coerces, or relaxes, a fixed font setting.  Used by box drawing, to
 * ensure that we get a temporary fixed font setting for known differenti-
 * ated parts of game output text.  Pass in TRUE to coerce fixed font, and
 * FALSE to relax it.
 */
void
gagt_coerce_fixed_font (int coerce)
{
  gagt_coerced_fixed = coerce;
}


/*
 * gagt_pack_attributes()
 *
 * Pack a set of color and text rendering attributes into a single byte,
 * and return it.  This function is used so that a set of text attributes
 * can be encoded into a byte array that parallels the output strings that
 * we buffer from the interpreter.
 */
static unsigned char
gagt_pack_attributes (const gagt_attrset_t * attribute_set, int coerced)
{
  unsigned char packed;
  assert (attribute_set);

  /* Set the initial result to be color; these are the low bits. */
  assert ((attribute_set->color & ~GAGT_COLOR_MASK) == 0);
  packed = attribute_set->color;

  /*
   * Now OR in the text attributes settings, taking either the value for
   * fixed or the coerced fixed font.
   */
  packed |= attribute_set->blink ? GAGT_BLINK_MASK : 0;
  packed |= attribute_set->fixed || coerced ? GAGT_FIXED_MASK : 0;
  packed |= attribute_set->emphasis ? GAGT_EMPHASIS_MASK : 0;

  return packed;
}


/*
 * gagt_unpack_attributes()
 *
 * Unpack a set of packed current color and text rendering attributes from a
 * single byte, and return the result of unpacking.  This reconstitutes the
 * text attributes that were current at the time of packing.
 */
void
gagt_unpack_attributes (unsigned char packed, gagt_attrset_t * attribute_set)
{
  assert (attribute_set);

  attribute_set->color = packed & GAGT_COLOR_MASK;
  attribute_set->blink = (packed & GAGT_BLINK_MASK) != 0;
  attribute_set->fixed = (packed & GAGT_FIXED_MASK) != 0;
  attribute_set->emphasis = (packed & GAGT_EMPHASIS_MASK) != 0;
}


/*
 * gagt_pack_current_attributes()
 *
 * Pack the current color and text rendering attributes into a single byte,
 * and return it.
 */
unsigned char
gagt_pack_current_attributes (void)
{
  return gagt_pack_attributes (&gagt_current_attribute_set, gagt_coerced_fixed);
}


/*
 * gagt_init_user_styles()
 *
 * Attempt to set up two defined styles, User1 and User2, to represent
 * fixed font with AGT emphasis (rendered as Glk subheader), and fixed font
 * with AGT blink (rendered as Glk emphasis), respectively.
 *
 * The Glk stylehints here may not actually be honored by the Glk library.
 * We'll try to detect this later on.
 */
void
gagt_init_user_styles (void)
{
  /*
   * Set User1 to be fixed width, bold, and not italic.  Here we're sort of
   * assuming that the style starts life equal to Normal.
   */
  glk_stylehint_set (wintype_TextBuffer, style_User1,
                     stylehint_Proportional, 0);
  glk_stylehint_set (wintype_TextBuffer, style_User1, stylehint_Weight, 1);
  glk_stylehint_set (wintype_TextBuffer, style_User1, stylehint_Oblique, 0);

  /*
   * Set User2 to be fixed width, normal, and italic, with the same
   * assumptions.
   */
  glk_stylehint_set (wintype_TextBuffer, style_User2,
                     stylehint_Proportional, 0);
  glk_stylehint_set (wintype_TextBuffer, style_User2, stylehint_Weight, 0);
  glk_stylehint_set (wintype_TextBuffer, style_User2, stylehint_Oblique, 1);
}


/*
 * gagt_confirm_appearance()
 *
 * Attempt to find out if a Glk style's on screen appearance matches a given
 * expectation.  There's a chance (often 100% with current Xglk) that we
 * can't tell, in which case we'll play safe, and say that it doesn't (our
 * caller is hoping it does).
 *
 * That is, when we return FALSE, we mean either it's not as expected, or we
 * don't know.
 */
static int
gagt_confirm_appearance (glui32 style, glui32 stylehint, glui32 expected)
{
  glui32 result;

  if (glk_style_measure (gagt_main_window, style, stylehint, &result))
    {
      /*
       * Measurement succeeded, so return TRUE if the result matches the
       * caller's expectation.
       */
      if (result == expected)
        return TRUE;
    }

  /* No straight answer, or the style's stylehint failed to match. */
  return FALSE;
}


/*
 * gagt_is_style_fixed()
 * gagt_is_style_bold()
 * gagt_is_style_oblique()
 *
 * Convenience functions for gagt_select_style().  A return of TRUE indicates
 * that the style has this attribute; FALSE indicates either that it hasn't,
 * or that it's not determinable.
 */
static int
gagt_is_style_fixed (glui32 style)
{
  return gagt_confirm_appearance (style, stylehint_Proportional, 0);
}

static int
gagt_is_style_bold (glui32 style)
{
  return gagt_confirm_appearance (style, stylehint_Weight, 1);
}

static int
gagt_is_style_oblique (glui32 style)
{
  return gagt_confirm_appearance (style, stylehint_Oblique, 1);
}


/*
 * gagt_fixed_width_style()
 *
 * Choose a fixed width style for emphasized or blinking text.  user is the
 * User1 or User2 style we set up for it, has_look checks it for the bold or
 * oblique look that style should have, and standard is the plain Glk style
 * for the attribute (Subheader or Emphasized).
 *
 * Glk Preformatted is boring, flat, and lifeless.  It often offers no fine
 * grained control over emphasis, and so on.  So here we try to find some-
 * thing better.  However, not all Glk libraries implement stylehints, so we
 * need to try to be careful to ensure that we get a fixed width font, no
 * matter what else we may miss out on.
 *
 * To start off, we'll see if the user style really is fixed width and has
 * its look.  If it is, we'll use it.
 *
 * If it isn't, we'll check the standard style.  Our Glk library probably
 * isn't implementing stylehints, but if that style is fixed width, it may
 * provide a better look than Preformatted -- certainly it's worth a go.
 *
 * If the standard style isn't fixed width, we'll take another look at the
 * user style.  It could be that the check for its look wasn't definitive,
 * but it nevertheless has it.  So check for fixed width -- if set, it's
 * probably good enough to use this font, certainly no worse than
 * Preformatted.
 *
 * If neither is guaranteed fixed width, we're cornered into Preformatted.
 */
static glui32
gagt_fixed_width_style (glui32 user, int (*has_look) (glui32), glui32 standard)
{
  if (gagt_is_style_fixed (user) && has_look (user))
    return user;
  else if (gagt_is_style_fixed (standard))
    return standard;
  else if (gagt_is_style_fixed (user))
    return user;
  else
    return style_Preformatted;
}


/*
 * gagt_select_style()
 *
 * Given a set of AGT text attributes, this function returns a Glk style that
 * is suitable (or more accurately, the best we can come up with) for render-
 * ing this set of attributes.
 *
 * Colours have no part in it: they are named apart from the style, by
 * gagt_colour_text() below, and only in colour mode.
 */
glui32
gagt_select_style (gagt_attrset_t * attribute_set)
{
  glui32 style;
  assert (attribute_set);

  /*
   * Glk styles are mutually exclusive, so here we'll work here by making a
   * precedence selection: AGT emphasis take precedence over AGT blinking,
   * which itself takes precedence over normal text.  Fortunately, few, if
   * any, AGT games set both emphasis and blinking (not likely to be a
   * pleasant combination).
   *
   * We'll try to map AGT emphasis to Glk Subheader, AGT blink to Glk
   * Emphasized, and normal text to Glk Normal, with modifications to this
   * for fixed width requests.
   *
   * First, then, see if emphasized text is requested in the attributes.
   */
  if (attribute_set->emphasis)
    {
      /*
       * Consider whether something requested a fixed width font or
       * disallowed a proportional one, and if so try to find something
       * better than Preformatted.
       */
      if (attribute_set->fixed)
        style = gagt_fixed_width_style (style_User1, gagt_is_style_bold,
                                        style_Subheader);
      else
        /* This is the easy case, use Subheader. */
        style = style_Subheader;
    }
  else if (attribute_set->blink)
    {
      /*
       * Again, consider whether something requested a fixed width
       * font or disallowed a proportional one.
       */
      if (attribute_set->fixed)
        /*
         * As above, try to find something better than Preformatted, here
         * with User2 (fixed width oblique) and Emphasized.
         */
        style = gagt_fixed_width_style (style_User2, gagt_is_style_oblique,
                                        style_Emphasized);
      else
        /* This is the easy case, use Emphasized. */
        style = style_Emphasized;
    }
  else
    {
      /*
       * There's no emphasis or blinking in the attributes.  In this case,
       * use Preformatted for fixed width, and Normal for text that can be
       * rendered proportionally.
       */
      if (attribute_set->fixed)
        style = style_Preformatted;
      else
        style = style_Normal;
    }

  return style;
}


/*---------------------------------------------------------------------*/
/*  Glk port game colours                                              */
/*---------------------------------------------------------------------*/

/*
 * The game's own colours, as the DOS runners showed them (the Master's
 * Edition manual, "Setting screen colors", and RUN.EXE 1.35 in DOSBox):
 * normal text is cyan, the player's input yellow ("highlighted"), both on
 * black, and the status line red on light grey.  A title file whose first
 * line is "COLORS normal highlight background reverse-text reverse-back"
 * names its own; COLORS MONO is white on black with a black on white
 * status line, and COLORS DEFAULT the usual scheme.  The backgrounds can
 * only be one of the first eight colours.
 *
 * In the text, the ALT 0 to 6 codes (agt_textcolor 0 to 6) pick one of
 * the first colours, and 9 white; emphasis (room names, bold) brightens
 * them, and turns normal text into the highlight colour, as AGiliTy's own
 * DOS port did.  Blinking is left to the Glk style.
 *
 * Off, as it starts, the windows are the theme's; "glk colours on" turns
 * the mode on.
 */
int gagt_colours_enabled = FALSE;

static const struct {
  const char *name;
  glui32 rgb;
} GAGT_PC_COLOURS[GAGT_PC_COLOUR_COUNT] = {
  {"BLACK", 0x000000}, {"BLUE", 0x0000AA}, {"GREEN", 0x00AA00},
  {"CYAN", 0x00AAAA}, {"RED", 0xAA0000}, {"MAGENTA", 0xAA00AA},
  {"BROWN", 0xAA5500}, {"LIGHTGRAY", 0xAAAAAA}, {"DARKGRAY", 0x555555},
  {"LIGHTBLUE", 0x5555FF}, {"LIGHTGREEN", 0x55FF55},
  {"LIGHTCYAN", 0x55FFFF}, {"LIGHTRED", 0xFF5555},
  {"LIGHTMAGENTA", 0xFF55FF}, {"YELLOW", 0xFFFF55}, {"WHITE", 0xFFFFFF}
};

#define GAGT_SCHEME_DEFAULT { GAGT_PC_CYAN, GAGT_PC_YELLOW, GAGT_PC_BLACK, \
                              GAGT_PC_RED, GAGT_PC_LIGHTGRAY }
static const int GAGT_SCHEME_MONO[GAGT_SCHEME_PARTS] = {
  GAGT_PC_LIGHTGRAY, GAGT_PC_WHITE, GAGT_PC_BLACK,
  GAGT_PC_BLACK, GAGT_PC_LIGHTGRAY
};

/* The game's scheme.  The windows are cleared to it before the title file
 * is read, so it starts as the default. */
static int gagt_scheme[GAGT_SCHEME_PARTS] = GAGT_SCHEME_DEFAULT;

/*
 * gagt_pc_colour_named()
 *
 * The PC colour a word of a COLORS line names, length characters long, or
 * -1.
 */
static int
gagt_pc_colour_named (const char *word, int length)
{
  int i;

  for (i = 0; i < GAGT_PC_COLOUR_COUNT; i++)
    if ((int) strlen (GAGT_PC_COLOURS[i].name) == length
        && strncasecmp (word, GAGT_PC_COLOURS[i].name, length) == 0)
      return i;
  return -1;
}

/*
 * gagt_scheme_parse()
 *
 * Read the title file's COLORS line, which may be NULL, into scheme[], a
 * PC colour for each part.  Like the runners, stop at the first word that
 * isn't a colour, leaving the rest of scheme[] alone.  Returns TRUE, with
 * scheme[] untouched, if the line asks for MONO.
 */
int
gagt_scheme_parse (const char *colors, int scheme[GAGT_SCHEME_PARTS])
{
  const char *word = colors;
  int part;

  for (part = -1; word && part < GAGT_SCHEME_PARTS; part++)
    {
      int length, colour;

      while (*word == ' ' || *word == '\t')
        word++;
      for (length = 0; word[length] && word[length] != ' '
           && word[length] != '\t' && word[length] != '\r'; length++)
        ;
      if (length == 0)
        break;
      if (part >= 0)          /* The first word is COLORS itself. */
        {
          if (part == 0 && length == 4 && strncasecmp (word, "MONO", 4) == 0)
            return TRUE;
          colour = gagt_pc_colour_named (word, length);
          if (colour < 0)     /* DEFAULT, or a misspelling */
            break;
          if (part == GAGT_SCHEME_BACK || part == GAGT_SCHEME_STATUS_BG)
            colour &= ~GAGT_PC_BRIGHT;
          scheme[part] = colour;
        }
      word += length;
    }
  return FALSE;
}

/*
 * agt_screen_colors()
 *
 * Take the scheme from the title file's COLORS line, or the default if
 * there is none.
 */
void
agt_screen_colors (const char *colors)
{
  static const int default_scheme[GAGT_SCHEME_PARTS] = GAGT_SCHEME_DEFAULT;

  memcpy (gagt_scheme, default_scheme, sizeof gagt_scheme);
  if (gagt_scheme_parse (colors, gagt_scheme))
    memcpy (gagt_scheme, GAGT_SCHEME_MONO, sizeof gagt_scheme);

  gagt_debug ("agt_screen_colors", "colors=%s -> %d %d %d %d %d",
              colors ? colors : "(none)", gagt_scheme[0], gagt_scheme[1],
              gagt_scheme[2], gagt_scheme[3], gagt_scheme[4]);
}

#ifdef GARGLK

#ifndef zcolor_Default          /* CheapGlk's glk.h, for the tests */
# define zcolor_Default ((glui32) 0xffffffff)
#endif

/* The colours last named on a stream, so that naming them again sends
 * nothing. */
static strid_t gagt_named_stream = NULL;
static glui32 gagt_named_fg, gagt_named_bg;

/*
 * gagt_colour_name()
 * gagt_colour_name_pc()
 *
 * Name fg on bg for the current stream's text, unless they are named, as
 * RGB or zcolor_Default, or as PC colours.  Every colour the port sets goes
 * through here, so that what was last named is known.
 */
static void
gagt_colour_name (glui32 fg, glui32 bg)
{
  strid_t stream = glk_stream_get_current ();

  if (!stream || (stream == gagt_named_stream
                  && fg == gagt_named_fg && bg == gagt_named_bg))
    return;
  garglk_set_zcolors (fg, bg);
  gagt_named_stream = stream;
  gagt_named_fg = fg;
  gagt_named_bg = bg;
}

static void
gagt_colour_name_pc (int fg, int bg)
{
  gagt_colour_name (GAGT_PC_COLOURS[fg].rgb, GAGT_PC_COLOURS[bg].rgb);
}

/*
 * gagt_colour_text()
 *
 * In colour mode, set the colours of a character with the given packed
 * attributes, for the text that follows.
 */
void
gagt_colour_text (unsigned char packed)
{
  gagt_attrset_t attributes;
  int colour;

  if (!gagt_colours_enabled)
    return;
  gagt_unpack_attributes (packed, &attributes);
  if (attributes.color == AGT_NORMAL)
    colour = gagt_scheme[attributes.emphasis ? GAGT_SCHEME_HIGHLIGHT
                                             : GAGT_SCHEME_NORMAL];
  else
    {
      colour = attributes.color == AGT_WHITE ? GAGT_PC_LIGHTGRAY
                                             : attributes.color;
      if (attributes.emphasis)
        colour ^= GAGT_PC_BRIGHT;
    }
  gagt_colour_name_pc (colour, gagt_scheme[GAGT_SCHEME_BACK]);
}

/*
 * gagt_colour_plain()
 * gagt_colour_input()
 * gagt_colour_status()
 *
 * In colour mode, set the colours for the text that follows: normal text,
 * the player's input, or the status line.
 */
void
gagt_colour_plain (void)
{
  if (gagt_colours_enabled)
    gagt_colour_name_pc (gagt_scheme[GAGT_SCHEME_NORMAL],
                         gagt_scheme[GAGT_SCHEME_BACK]);
}

void
gagt_colour_input (void)
{
  if (gagt_colours_enabled)
    gagt_colour_name_pc (gagt_scheme[GAGT_SCHEME_HIGHLIGHT],
                         gagt_scheme[GAGT_SCHEME_BACK]);
}

void
gagt_colour_status (void)
{
  if (gagt_colours_enabled)
    gagt_colour_name_pc (gagt_scheme[GAGT_SCHEME_STATUS_FG],
                         gagt_scheme[GAGT_SCHEME_STATUS_BG]);
}

/*
 * gagt_colour_title_plain()
 * gagt_colour_title_shadow()
 * gagt_colour_title_box()
 *
 * Set the colours for a part of a title shown in the grid: its plain text,
 * its box's shadow, or the box, in the PC colours fg on bg.  The box has
 * its colours outside colour mode too, and the shadow its own on the
 * theme's background.  (On the runners' screen, it is black outside the
 * box.)
 */
void
gagt_colour_title_plain (void)
{
  if (gagt_colours_enabled)
    gagt_colour_plain ();
  else
    gagt_colour_name (zcolor_Default, zcolor_Default);
}

void
gagt_colour_title_shadow (void)
{
  if (gagt_colours_enabled)
    gagt_colour_name_pc (GAGT_PC_LIGHTGRAY, gagt_scheme[GAGT_SCHEME_BACK]);
  else
    gagt_colour_name (GAGT_PC_COLOURS[GAGT_PC_LIGHTGRAY].rgb, zcolor_Default);
}

void
gagt_colour_title_box (int fg, int bg)
{
  gagt_colour_name_pc (fg, bg);
}

/*
 * gagt_colour_clear()
 *
 * Clear a window: in colour mode, to the scheme's background (the status
 * line's if status), leaving its colours set for the text that follows.
 * Else to the theme.  Turning the mode off, the theme's
 * background has to be named for the clear, a window keeping the
 * background its last clear gave it: the colours go back to Default
 * first, so that the measure is the theme's, then that background for the
 * clear, then Default again.  The window is left the current one.
 */
static void
gagt_colour_clear_as (winid_t window, int on, int status)
{
  glui32 background;

  if (!window)
    return;
  glk_set_window (window);
  gagt_named_stream = NULL;     /* Name them whatever was named before. */
  if (on)
    {
      if (status)
        gagt_colour_status ();
      else
        gagt_colour_plain ();
      glk_window_clear (window);
    }
  else
    {
      gagt_colour_name (zcolor_Default, zcolor_Default);
      if (glk_style_measure (window, style_Normal, stylehint_BackColor,
                             &background))
        gagt_colour_name (zcolor_Default, background);
      glk_window_clear (window);
      gagt_colour_name (zcolor_Default, zcolor_Default);
    }
}

void
gagt_colour_clear (winid_t window, int status)
{
  if (gagt_colours_enabled)
    gagt_colour_clear_as (window, TRUE, status);
  else if (window)
    glk_window_clear (window);
}

/*
 * gagt_colours_set()
 *
 * Turn colour mode on or off, repainting both windows: the main window
 * is cleared, and the status line (or the title in it) drawn again.
 */
int
gagt_colours_set (int on)
{
  on = on != 0;
  if (on == gagt_colours_enabled)
    return TRUE;
  gagt_output_flush ();
  gagt_colours_enabled = on;
  gagt_colour_clear_as (gagt_status_window, on, !gagt_title_owns_grid ());
  gagt_colour_clear_as (gagt_main_window, on, FALSE);
  glk_set_window (gagt_main_window);
  if (gagt_status_window)
    gagt_status_redraw ();
  glk_set_window (gagt_main_window);
  gagt_colour_plain ();
  return TRUE;
}

#else /* no z-machine colours: the windows are the theme's */

void gagt_colour_text (unsigned char packed) { (void) packed; }
void gagt_colour_plain (void) {}
void gagt_colour_input (void) {}
void gagt_colour_status (void) {}
void gagt_colour_title_plain (void) {}
void gagt_colour_title_shadow (void) {}
void gagt_colour_title_box (int fg, int bg) { (void) fg; (void) bg; }

void
gagt_colour_clear (winid_t window, int status)
{
  (void) status;
  if (window)
    glk_window_clear (window);
}

int
gagt_colours_set (int on)
{
  gagt_colours_enabled = FALSE;
  return !on;
}

#endif
