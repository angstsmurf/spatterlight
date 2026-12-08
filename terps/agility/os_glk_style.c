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
 * AGT color and character attribute definitions.  This is the range of
 * values passed in to agt_textcolor().
 */
enum {
  AGT_BLACK = 0,
  AGT_BLUE = 1,
  AGT_GREEN = 2,
  AGT_CYAN = 3,
  AGT_RED = 4,
  AGT_MAGENTA = 5,
  AGT_BROWN = 6,
  AGT_NORMAL = 7,
  AGT_BLINKING = 8,
  AGT_WHITE = 9,
  AGT_FIXED_FONT = 10,
  AGT_VARIABLE_FONT = 11,
  AGT_EMPHASIS = -1,
  AGT_DE_EMPHASIS = -2
};


/*
 * Attributes as currently set by AGiliTy.  The default values set up here
 * correspond to AGT_NORMAL.
 */
static gagt_attrset_t gagt_current_attribute_set = { AGT_WHITE, FALSE,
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

/* Forward declaration of message function. */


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
      gagt_current_attribute_set.color = AGT_WHITE;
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
      gagt_exit ();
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
 * For now, we ignore color totally, and just concentrate on the other attr-
 * ibutes.  This is because few, if any, games use color (no Photopia here),
 * few Glk libraries, at least on Linux, allow fine grained control over text
 * color, and even if you can get it, the scarcity of user-defined styles in
 * Glk makes it too painful to contemplate.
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
