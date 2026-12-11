// v6_windows.hpp
//
// Glk window primitives for V6 games: pixel placement and swapping the Glk
// window behind a Z-machine window.

#ifndef v6_windows_hpp
#define v6_windows_hpp

#include <cstdint>

#include "screen.h"

// Move the Glk window to the Z-machine window's origin and size, clamped to
// the screen.
void v6_sizewin(Window *win);
void v6_define_window(Window *win, uint16_t x, uint16_t y, uint16_t width, uint16_t height);

// The pixels a text grid needs to hold this many cells across or down,
// margins included. The app's cells are seldom whole pixels, and its grid
// holds only the cells that fit whole, so a size worked out as cells * cell
// width and then truncated to an int comes up a cell short.
int v6_grid_width(int cells);
int v6_grid_height(int cells);

// The cells across that fit whole in a grid this many pixels wide.
int v6_grid_columns(int pixels);
int v6_grid_rows(int pixels);

// Set the Glk window's background colour and clear it to that colour.
void v6_clear_window_to(winid_t win, glui32 color);

void v6_delete_win(Window *win);
void v6_delete_glk_win(winid_t win);

// Make win's Glk window one of the given type. A window of another type is
// deleted and a new one made and sized; one of this type is kept as it is.
// Returns true if a new window was made.
bool v6_remap_win_to_type(Window *win, int type);
void v6_remap_win_to_grid(Window *win);

// Set the interpreter number from the user's setting, in V6 games keeping to
// the machines that have graphics.
void v6_apply_interpreter_number(void);

#endif /* v6_windows_hpp */
