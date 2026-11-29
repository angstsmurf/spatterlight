// vim: set ft=cpp:

#ifndef ZTERP_SCREEN_H
#define ZTERP_SCREEN_H

#include <array>
#include <bitset>
#include <chrono>
#include <string>
#include <utility>

#ifdef ZTERP_GLK
extern "C" {
#include <glk.h>
}
#endif

#include "iff.h"
#include "io.h"
#include "stack.h"
#include "types.h"
#include "util.h"

// Represents a Z-machine color.
//
// If mode is ANSI, value is a color in the range [1, 12], representing
// the colors as described in §8.3.1.
//
// If mode is True, value is a 15-bit color as described in §8.3.7 and
// §15.
struct Color {
    enum class Mode { ANSI, True } mode;
    uint16_t value;

    Color() : mode(Mode::ANSI), value(1) {
    }

    Color(Mode mode_, uint16_t value_) : mode(mode_), value(value_) {
    }

    uint16_t as_zcolor() const {
        // For now, true color returns default.
        if (mode == Mode::True) {
            return 1;
        }

        return value;
    }
};

void init_screen(bool first_run);

bool create_mainwin();
void create_v6_graphicswin();
void create_arc_graphicswin();
bool have_arc_graphicswin();
void create_statuswin();
bool have_statuswin();
void create_upperwin();
bool have_upperwin();
std::pair<unsigned int, unsigned int> get_screen_size();
void close_upper_window();

uint32_t screen_convert_color(uint16_t color);

// Text styles.
using Style = std::bitset<4>;

enum StyleBit {
    STYLE_REVERSE = 0,
    STYLE_BOLD    = 1,
    STYLE_ITALIC  = 2,
    STYLE_FIXED   = 3,
};

zprintflike(1, 2)
void show_message(const char *fmt, ...);
void screen_print(const std::string &s);
void screen_putc(uint32_t c);
zprintflike(1, 2)
void screen_printf(const char *fmt, ...);
void screen_puts(const std::string &s);
void screen_message_prompt(const std::string &message);
void screen_flush();
void screen_wait_for_enter();

#ifdef ZTERP_GLK

void screen_clean_up_glk_streams();
void screen_recover_glk_windows();
void screen_recover_glk_streams();

#ifdef GLK_MODULE_GARGLKTEXT
void update_color(int which, unsigned long color);
#endif

#ifdef ZTERP_GLK_BLORB
void screen_load_scale_info();
#endif

#endif

// Output streams.
enum : int {
    OSTREAM_SCREEN     = 1,
    OSTREAM_TRANSCRIPT = 2,
    OSTREAM_MEMORY     = 3,
    OSTREAM_RECORD     = 4,
};

// Input streams.
enum : int {
    ISTREAM_KEYBOARD = 0,
    ISTREAM_FILE     = 1,
};

void screen_set_header_bit(bool set);

bool output_stream(int16_t number, uint16_t table);
bool input_stream(int which);

int print_handler(uint32_t addr, void (*outc)(uint8_t));
void put_char(uint8_t c);

std::string screen_format_time(long hours, long minutes);
void screen_read_scrn(IO &io, uint32_t size);
IFF::TypeID screen_write_scrn(IO &io);
void screen_read_bfhs(IO &io, SaveType savetype);
IFF::TypeID screen_write_bfhs(IO &io);
void screen_read_bfts(IO &io, uint32_t size);
IFF::TypeID screen_write_bfts(IO &io);
void screen_save_persistent_transcript();
void screen_show_persistent_transcript();

bool screen_toggle_force_fixed();

void screen_on_restore();

void zoutput_stream();
void zinput_stream();
void zprint();
void znew_line();
void zprint_ret();
void zerase_window();
void zwindow_size();
void zmove_window();
void zerase_line();
void zset_cursor();
void zget_cursor();
void zset_colour();
void zset_true_colour();
void zset_text_style();
void zset_font();
void zprint_table();
void zprint_char();
void zprint_num();
void zprint_addr();
void zprint_paddr();
void zsplit_window();
void zset_window();
void zread_char();
void zshow_status();
void zread();
void zprint_unicode();
void zcheck_unicode();
void zdraw_picture();
void zpicture_data();
void zget_wind_prop();
void zprint_form();
void zmake_menu();
void zbuffer_screen();

// The geometry V6 games have given their windows with @split_window,
// @window_size and @move_window, in units (which are characters, as
// the font size is reported as 1×1). Apart from the upper window, the
// windows aren’t generally placed accordingly, but @get_wind_prop
// reports these values, because games calculate the positions and
// sizes of their windows from those of other windows.
struct V6Geometry {
    uint16_t y = 1, x = 1, height = 0, width = 0;
    bool sized = false, moved = false;
    // A window placed later lies on top of one placed earlier.
    unsigned long stamp = 0;
};

extern std::array<V6Geometry, 8> v6_geometry;
extern unsigned long v6_geometry_stamp;

#ifdef SPATTERLIGHT

// Window attributes.
enum : uint16_t {
    WINATTR_WRAPPING_BIT =      (1 << 0),
    WINATTR_SCROLLING_BIT =     (1 << 1),
    WINATTR_TRANSCRIPTING_BIT = (1 << 2),
    WINATTR_BUFFERING_BIT =     (1 << 3)
};

void zwindow_style();

extern winid_t current_graphics_buf_win;
extern winid_t graphics_bg_glk;
extern winid_t graphics_fg_glk;
extern winid_t journey_window;

struct Window {
    Style style;
    Color fg_color = Color(), bg_color = Color();
    enum class Font { Query, Normal, Picture, Character, Fixed } font = Font::Normal;

    winid_t id = nullptr;
    long x = 0, y = 0; // These hold Glk 0-based values, not Z-machine 1-based
    bool has_echo = false;

    uint16_t y_size;
    uint16_t x_size;
    uint16_t y_origin = 1;
    uint16_t x_origin = 1;
    uint16_t index;
    uint16_t last_click_x;
    uint16_t last_click_y;
    std::chrono::steady_clock::time_point last_click_time;
    uint16_t attribute;
};

extern std::array<Window, 8> windows;
extern Window *mainwin, *curwin, *upperwin;
extern uint16_t upper_window_height;
extern bool pending_flowbreak;

extern glui32 current_picture;
extern glui32 user_selected_foreground;
extern glui32 user_selected_background;
extern bool user_colours_follow_theme;
extern bool graphics_type_changed;
extern bool graphics_setting_changed;

uint8_t internal_read_char(void);
void v6_restore_hacks(void);
void set_cursor(uint16_t y, uint16_t x);
void set_current_style();
void update_user_defined_colours(void);
void flush_image_buffer(void);

void v6_sync_upperwin_size(glui32 width, glui32 height);
void v6_get_and_sync_upperwin_size(void);

void update_v6_colours(void);
void window_change(void);
void set_current_window(Window *window);
void transcribe(uint32_t c);
int count_characters_in_zstring(uint16_t str);
int count_characters_in_object(uint16_t obj);
void update_monochrome_colours(void);

#endif

void zjourney_dial();
void zshogun_menu();

void zarc_image();

#endif
