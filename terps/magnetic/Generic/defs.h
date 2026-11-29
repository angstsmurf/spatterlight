/****************************************************************************\
*
* Magnetic - Magnetic Scrolls Interpreter.
*
* Written by Niclas Karlsson <nkarlsso@abo.fi>,
*            David Kinder <davidk@davidkinder.co.uk>,
*            Stefan Meier <Stefan.Meier@if-legends.org> and
*            Paul David Doherty <pdd@if-legends.org>
*
* Copyright (C) 1997-2023  Niclas Karlsson
*
*     This program is free software; you can redistribute it and/or modify
*     it under the terms of the GNU General Public License as published by
*     the Free Software Foundation; either version 2 of the License, or
*     (at your option) any later version.
*
*     This program is distributed in the hope that it will be useful,
*     but WITHOUT ANY WARRANTY; without even the implied warranty of
*     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*     GNU General Public License for more details.
*
*     You should have received a copy of the GNU General Public License
*     along with this program; if not, write to the Free Software
*     Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA 02111, USA.
*
\****************************************************************************/

#ifndef MAGNETIC_DEFS_H
#define MAGNETIC_DEFS_H

/*****************************************************************************\
* Type definitions for Magnetic 
*
* Note: When running into trouble please ensure that these types have the 
*       correct number of bits on your system !!!
\*****************************************************************************/

/*****************************************************************************\
* Use stdint.h type definitions with modern C compilers
\*****************************************************************************/

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L

#include <stdint.h>

typedef uint8_t type8;
typedef int8_t type8s;
typedef uint16_t type16;
typedef int16_t type16s;
typedef uint32_t type32;
typedef int32_t type32s;

/*****************************************************************************\
* Fall back to legacy integer types for pre-C99 compilers
\*****************************************************************************/

#else

typedef unsigned char  type8;
typedef signed   char  type8s;
typedef unsigned short type16;
typedef signed   short type16s;
typedef unsigned long  type32;
typedef signed   long  type32s;

#endif

/****************************************************************************\
* Compile time switches 
\****************************************************************************/

/* Switch:  SAVEMEM
   Purpose: Magnetic loads a complete graphics file into memory by default.
            Setting this switch you tell Magnetic to load images on request
            (saving memory, wasting load time)

#define SAVEMEM
*/

/* Switch:  NO_ANIMATION
   Purpose: By default Magnetic plays animated graphics.
            Setting this switch to ignore animations, Magnetic shows the
            static parts of the images anyway!

#define NO_ANIMATION
*/

/****************************************************************************\
* Abstract functions
*
* Note: These functions MUST be implemented by each port of Magnetic! 
\****************************************************************************/

/****************************************************************************\
* Function: ms_load_file
*
* Purpose: Load a save game file and restore game
*
* Parameters:   type8s* name            zero terminated string of filename
*                                       typed by player
*               type8*  ptr             pointer to data to save
*               type16 size             number of bytes to save
*
* Result: 0 is successful
*
* Note: You probably want to put in a file requester!
\****************************************************************************/

type8 ms_load_file(type8s * name, type8 * ptr, type16 size);

/****************************************************************************\
* Function: ms_save_file
*
* Purpose: Save the current game to file
*
* Parameters:   type8s* name            zero terminated string of filename
*                                       typed by player
*               type8*  ptr             pointer to data to save
*               type16  size            number of bytes to save
*
* Result: 0 is successful
*
* Note: You probably want to put in a file requester!
\****************************************************************************/

type8 ms_save_file(type8s * name, type8 * ptr, type16 size);

/****************************************************************************\
* Function: ms_statuschar
*
* Purpose: Output a single character to the status bar
*
* Parameters:   type8   c               character to be printed
*
* Note: All characters are printed as provided except for:
*       0x0A resets the x position to zero
*       0x09 moves the cursor to the right half of the bar, ie 'width-11'
\****************************************************************************/

void ms_statuschar(type8 c);

/****************************************************************************\
* Function: ms_putchar
*
* Purpose: Output a single character to the game/text windows
*
* Parameters:   type8   c               character to be printed
*
* Note: It is highly recommended to buffer the output, see also ms_flush()
\****************************************************************************/

void ms_putchar(type8 c);

/****************************************************************************\
* Function: ms_flush
*
* Purpose: Flush the output buffer (if applicable)
*
* Note: see also ms_putchar
\****************************************************************************/

void ms_flush(void);

/****************************************************************************\
* Function: ms_getchar
*
* Purpose: Read user input, buffered
*
* Parameters:   type8   trans           if not 0, translate any #undo
*                                       input to a return code of 0
*
* Return: One character
*
* Note: The first time it is called a string should be read and then given
*       back one byte at a time (ie. one for each call) until a '\n' is
*       reached (which will be the last byte sent back before it all restarts)
*       Returning a zero means 'undo' and the rest of the line must then be
*       ignored.
*       Returning 1 means that the opcode should return immediately. This is
*       needed to prevent possible corruption of the game's memory in
*       interpreters which allow a new game to be loaded without restarting.
\****************************************************************************/

type8 ms_getchar(type8 trans);

/****************************************************************************\
* Function: ms_showpic
*
* Purpose: Displays or hides a picture
*
* Parameter:    type32  c       number of image to be displayed
*               type8   mode    mode == 0 means gfx off,
*                               mode == 1 gfx on thumbnails,
*                               mode == 2 gfx on normal.
*
* Note: For retrieving the raw data of a picture call ms_extract (see below)
\****************************************************************************/

void ms_showpic(type32 c, type8 mode);

/****************************************************************************\
* Function: ms_fatal
*
* Purpose: Handle fatal interpreter error
*
* Parameter:    type8s* txt     message
\****************************************************************************/

void ms_fatal(type8s * txt);

/****************************************************************************\
* Magnetic core functions
*
* Note: These functions SHOULD be used somewhere in your port! 
\****************************************************************************/

/****************************************************************************\
* Function: ms_extract
*
* Purpose: Extract a picture and return a pointer to a raw bitmap
*
* Parameters:   type32  c               number of the picture
*               type16* w               width of picture
*               type16* h               height pf picture
*               type16* pal             array for the palette (16 colours)
*               type8*  is_anim         1 if animated picture, otherwise 0
*                                       OR null (!)
*
* Return: Pointer to bitmap data if successful, otherwise null (also if gfx
*         are disabled!)
*
* Note: All pictures have 16 colours and the palette entries use 3-bit RGB
*       encoded as 00000RRR0GGG0BBB, that is, bits 0-2 give the blue
*       component, bits 4-6 the green and bits 8-10 the red. The bitmap is
*       one byte per pixel, with each byte giving the pixel's index into the
*       palette. The data is given starting from the upper left corner. The
*       image buffer is reused when the next picture is requested, so take
*       care! More information on animated pictures are below!
\****************************************************************************/

type8 *ms_extract(type32 c, type16 * w, type16 * h, type16 * pal, type8 * is_anim);

/****************************************************************************\
* Function: ms_line_palettes
*
* Purpose: Gives the palettes of the lines of the picture ms_extract gave
*          last, for one that has a palette of its own on every line, as
*          the title of Jinxter for the Atari ST does. The pixels of a line
*          are then indexes into its palette, not into the one ms_extract
*          filled in.
*
* Return value: 16 colours for each line of the bitmap, from the top, as
*               ms_extract's palette; or 0 if the picture has one palette.
*               Good until the next call to ms_extract.
\****************************************************************************/

const type16 *ms_line_palettes(void);

/****************************************************************************\
* Magnetic animated pictures support
*
* Note: Some of the pictures for Wonderland and the Collection Volume 1 games
* are animations. To detect these, pass a pointer to a type8 as the is_anim
* argument to ms_extract().
*
* There are two types of animated images, however almost all images are type1.
* A type1 image consists of four main elements:
* 1) A static picture which is loaded straight at the beginning 
* 2) A set of frames with a mask. These frames are just "small pictures", which
*    are coded like the normal static pictures. The image mask determines
*    how the frame is removed after it has been displayed. A mask is exactly
*    1/8 the size of the image and holds 1 bit per pixel, saying "remove pixel"
*    or leave pixel set when frame gets removed. It might be a good idea to check
*    your system documentation for masking operations as your system might be
*    able to use this mask data directly.
* 3) Positioning tables. These hold animation sequences consisting of commands
*    like "Draw frame 12 at (123,456)"
* 4) A playback script, which determines how to use the positioning tables.
*    These scripts are handled inside Magnetic, so no need to worry about.
*    However, details can be found in the ms_animate() function.
*
* A type2 image is like a type1 image, but it does not have a static
* picture, nor does it have frame masking. It just consists of frames.
*
* How to support animations?
* After getting is_anim == 1 you should call ms_animate() immediately, and at
* regular intervals until ms_animate() returns 0. An appropriate interval
* between calls is about 100 milliseconds.
* Each call to ms_animate() will fill in the arguments with the address
* and size of an array of ms_position structures (see below), each of
* which holds an an animation frame number and x and y co-ordinates. To
* display the animation, decode all the animation frames (discussed below)
* from a single call to ms_animate() and display each one over the main picture.
* If your port does not support animations, define NO_ANIMATION.
\****************************************************************************/

struct ms_position
{
  type16s x, y;
  type16s number;
};

/****************************************************************************\
* Function: ms_animate
*
* Purpose: Generate the next frame of an animation
*
* Parameters:   ms_position**   positions  array of ms_position structs
*               type16*         count      size of array
*
* Return: 1 if animation continues, 0 if animation is finfished
*
* Note: The positions array holds size ms_positions structures. BEFORE calling
*       ms_animate again, retrieve the frames for all the ms_positions
*       structures with ms_get_anim_frame and display each one on the static
*       main picture.  
\****************************************************************************/

type8 ms_animate(struct ms_position ** positions, type16 * count);

/****************************************************************************\
* Function: ms_get_anim_frame
*
* Purpose: Extracts the bitmap data of a single animation frame
*
* Parameters:   type16s   number        number of frame (see ms_position struct)
*               type16*   width         width of frame
*               type16*   height        height of frame
*               type8**   mask          pointer to masking data, might be NULL
*
* Return: 1 if animation continues, 0 if animation is finfished
*
* Note: The format of the frame is identical to the main pictures' returned by
*       ms_extract. The mask has one-bit-per-pixel, determing how to handle the
*       removal of the frame.
\****************************************************************************/

type8 * ms_get_anim_frame(type16s number, type16 * width, type16 * height, type8 ** mask);

/****************************************************************************\
* Function: ms_anim_is_repeating
*
* Purpose: Detects whether an animation is repeating
*
* Return: True if repeating
\****************************************************************************/

type8 ms_anim_is_repeating(void);

/****************************************************************************\
* Magnetic Windows hint support
* 
* The windowed Magnetic Scolls games included online hints. To add support 
* for the hints to your magnetic port, you should implement the ms_showhints
* function. It retrieves a pointer to an array of ms_hint structs
* The root element is always hints[0]. The elcount determines the number
* of items in this topic. You probably want to display those in some kind
* of list interface. The content pointer points to the actual description of
* the items, separated by '\0' terminators. The nodetype is 1 if the items are
* "folders" and 2 if the items are hints. Hints should be displayed one after
* another. For "folder" items, the links array holds the index of the hint in
* the array which is to be displayed on selection. One hint block has exactly
* one type. The parent element determines the "back" target.
\****************************************************************************/
#define MAX_HITEMS 25

struct ms_hint
{
  type16  elcount;
  type16  nodetype;
  type8 * content;
  type16  links[MAX_HITEMS];
  type16  parent;
};

/****************************************************************************\
* Function: ms_showhints
* Purpose: Show the player a hint
*
* Parameters:   ms_hint* hints          pointer to array of ms_hint structs
*
* Return: 0 on error, 1 on success
\****************************************************************************/

type8 ms_showhints(struct ms_hint * hints);

/****************************************************************************\
* Magnetic Windows sound support
* 
* Wonderland contains music scores that are played when entering specific
* locations in the game. The music data are actually MIDI events and can be
* played through normal MIDI devices. The original game plays the MIDI score
* until the end, even if the location is changed while playing. The playback
* tempo is not included with the MIDI data. The ms_sndextract function
* returns a recommended tempo, however depending on the MIDI implementation
* and operating system, you might need to adapt it.
\****************************************************************************/

/****************************************************************************\
* Function: ms_playmusic
*
* Purpose: Plays (or stops playing) a MIDI music score.
*
* Parameter:    type8 * midi_data       the MIDI data to play
*               type32  length          the length of the MIDI data
*               type16  tempo           the suggested tempo for playing
*
* Note: If midi_data is NULL, all that should happen is that any currently
* playing music is stopped.
* Note: The data returned contain a complete MIDI file header, so if pure
*       memory processing is not applicable you can write the data to a
*       temporary file and use external players or libraries.
\****************************************************************************/

void ms_playmusic(type8 * midi_data, type32 length, type16 tempo);

/****************************************************************************\
* The Magnetic Windows games (Wonderland and the Collection) drove a
* front end with separate windows for a compass, a map and the objects
* carried and in the room. The game tells the front end what it needs to
* know to draw them; the functions below pass that on to the port.
\****************************************************************************/

/****************************************************************************\
* Function: ms_exits
*
* Purpose: Reports the exits of the room the player is in. Called when the
*          player enters a room and when the exits of the room change.
*
* Parameter:    type8 * exits           count pairs of bytes: a direction
*                                       (MS_DIR_*) and the number of the
*                                       room it leads to. One more byte follows
*                                       the pairs: not 0 if the room has
*                                       a picture
*               type8   count           the number of pairs
*               type8   room            the number of the room
\****************************************************************************/

#define MS_DIR_N   0
#define MS_DIR_NE  1
#define MS_DIR_E   2
#define MS_DIR_SE  3
#define MS_DIR_S   4
#define MS_DIR_SW  5
#define MS_DIR_W   6
#define MS_DIR_NW  7
#define MS_DIR_UP  8
#define MS_DIR_DOWN 9
#define MS_DIR_IN  10
#define MS_DIR_OUT 11
#define MS_DIR_COUNT 12

void ms_exits(const type8 * exits, type8 count, type8 room);

/****************************************************************************\
* Function: ms_openwindow
*
* Purpose: The player asked for one of the Magnetic Windows windows.
*
* Parameter:    type8   window          MS_WINDOW_*
*
* Return value: 0 if the port has no such window; the emulator then prints
*               a message saying so
\****************************************************************************/

#define MS_WINDOW_INVENTORY 0
#define MS_WINDOW_ROOM      1
#define MS_WINDOW_MAP       2
#define MS_WINDOW_COMPASS   3

type8 ms_openwindow(type8 window);

/****************************************************************************\
* Function: ms_picture_standard_width
*
* Purpose: Gives the width to scale the pictures of a Magnetic Windows game
*          for. They come in many sizes, and a port can show them all at
*          the scale at which a picture of this width fits, but for the few
*          wider ones. It is the width of Wonderland's first picture, and
*          of the widest picture in the other games.
*
* Return value: the width in pixels, or 0 for a game with numbered pictures
\****************************************************************************/

type16 ms_picture_standard_width(void);

/****************************************************************************\
* Function: ms_picture_name
*
* Purpose: Gives the name of a picture of a Magnetic Windows game.
*
* Parameter:    type32  c               the number passed to ms_showpic
*
* Return value: the name, or 0 for a game with numbered pictures
\****************************************************************************/

const char *ms_picture_name(type32 c);

/****************************************************************************\
* Function: ms_items
*
* Purpose: Lists the things the player carries or wears, or the things in
*          the room, for the item windows of a Magnetic Windows game. The
*          lists are the game's own: the interpreter asks the game for
*          them before each line it reads, as the original did when the
*          game said that a window was out of date. The game lists what is
*          worn with what is carried; they are told apart here, except
*          for the Amiga and Atari ST programs, where all are carried.
*
* Parameter:    type8   list            MS_ITEMS_*
*               type16  *items          receives the object numbers
*               type16  max             room in items
*
* Return value: the number of objects written, 0 if the game has no such
*               lists
\****************************************************************************/

#define MS_ITEMS_CARRIED 0
#define MS_ITEMS_WORN    1
#define MS_ITEMS_ROOM    2

type16 ms_items(type8 list, type16 * items, type16 max);

/****************************************************************************\
* Function: ms_item_name
*
* Purpose: Gives the name of an object. For one that ms_items lists it is
*          the name the game gave for its window, such as "grey dress";
*          for any other, such as a room, the noun the game's dictionary
*          has. A command can use either for the object.
*
* Parameter:    type16  item            object number
*               char    *name           receives the name
*               type16  size            room in name
*
* Return value: 1 if there is a name, otherwise 0
\****************************************************************************/

type8 ms_item_name(type16 item, char * name, type16 size);

/****************************************************************************\
* Function: ms_item_icon
*
* Purpose: Gives the name of the icon the game shows for an object that
*          ms_items lists, such as "ic168". The icon is a resource of that
*          name in the map buffer of the loaded game: u16 width, u16
*          height, u16 data length, all little-endian, then rows of bits,
*          the leftmost pixel in bit 0 of the first byte; a set bit is ink.
*
* Parameter:    type16  item            object number
*               char    *name           receives the name
*               type16  size            room in name
*
* Return value: 1 if the object has an icon, otherwise 0
\****************************************************************************/

type8 ms_item_icon(type16 item, char * name, type16 size);

/****************************************************************************\
* Function: ms_itemschanged
*
* Purpose: The game reports that the item list of a window has changed
*          (optional; ms_items has the new list by the time the next line
*          is read)
*
* Parameter:    type8   window          MS_WINDOW_INVENTORY or MS_WINDOW_ROOM
\****************************************************************************/

void ms_itemschanged(type8 window);

/****************************************************************************\
* Function: ms_room_visited
*
* Purpose: Tell whether the player has been in a room (Magnetic Windows
*          games), going by the game's own record, which saved games keep
*
* Parameter:    type16  room            Room number, as given to ms_exits
*
* Return value: 1 if the player has been there, otherwise 0
\****************************************************************************/

type8 ms_room_visited(type16 room);

/****************************************************************************\
* Function: ms_room_exits
*
* Purpose: Tell what the game has reported of a room's exits, for a map
*          (Magnetic Windows games). The game reports the exits of the
*          player's room, lit or not (see ms_exits), and of a room whose
*          exits change while the player stays: in Wonderland the field
*          gets its way west when the rabbit goes into its hole. The exits
*          to the sides add up over the visits; up and down are those of
*          the latest report. The reports are not in the game's memory or
*          in saved games: they start again on a restart or a restore, and
*          an undo takes them back to where they were.
*
* Parameter:    type16  room            Room number, as given to ms_exits
*
* Return value: bit MS_DIR_N to MS_DIR_DOWN for each exit reported,
*               MS_EXITS_KNOWN if there has been a report, and
*               MS_EXITS_PICTURE if the latest said the room has a picture;
*               0 if there has been none
\****************************************************************************/

#define MS_EXITS_KNOWN   0x8000
#define MS_EXITS_PICTURE 0x4000

type16 ms_room_exits(type16 room);

/****************************************************************************\
* Function: ms_request
*
* Purpose: Give a Magnetic Windows game a request that is not a line of
*          text, as its windows do. The interface calls this while the game
*          waits in ms_getchar() and then returns '\n' from it; the request
*          takes the place of the line.
*
* Parameters:   type8   code            Kind of request, MS_REQUEST_*
*               type8*  data            Its data
*               type16  length          Length of the data, at most 16; the
*                                       last byte is replaced by a zero
*
* Return value: 1 if the request was taken, otherwise 0
\****************************************************************************/

/* Show the picture of a room of the map: the room number as a big-endian
   word and a third byte. */
#define MS_REQUEST_VIEW_GRAPHIC 0x27

type8 ms_request(type8 code, const type8 * data, type16 length);

/****************************************************************************\
* Function: ms_init
*
* Purpose: Loads the interpreter with a game
*
* Parameters:   type8s* name            filename of story file
*               type8s* gfxname         filename of graphics file (optional)
*               type8s* hntname         filename of hints file (optional)
*               type8s* sndname         filename of music file (optional)
*
* Return:       0 = failure
*               1 = success (without graphics or graphics failed)
*               2 = success (with graphics)
*
* Note: You must call this function before starting the ms_rungame loop
\****************************************************************************/

type8 ms_init(type8s * name, type8s * gfxname, type8s * hntname, type8s * sndname);

/****************************************************************************\
* Function: ms_init_mem
*
* Purpose: As ms_init, but the game is given as memory blocks in the .mag,
*          .gfx, .hnt and .snd formats, for example built by a loader for
*          original disk images. The emulator copies what it keeps, so the
*          caller may free the blocks afterwards. Any block except mag may
*          be 0. mag == 0 restarts the current game, like ms_init(0, ...).
*
* Return:       as ms_init
\****************************************************************************/

type8 ms_init_mem(const type8 * mag, type32 mag_size, const type8 * gfx, type32 gfx_size,
	const type8 * hnt, type32 hnt_size, const type8 * snd, type32 snd_size);

/****************************************************************************\
* Function: ms_rungame
*
* Purpose: Executes an interpreter instruction
*
* Return: True if successful
*
* Note: You must call this function in a loop like this:
*       while (running) {running=ms_rungame();}
\****************************************************************************/

type8 ms_rungame(void);

/****************************************************************************\
* Function: ms_freemen
*
* Purpose: Frees all allocated ressources
\****************************************************************************/

void ms_freemem(void);

/****************************************************************************\
* Function: ms_seed
*
* Purpose: Initializes the interpreter's random number generator with
*          the given seed
*
* Parameter:    type32  seed    seed
\****************************************************************************/

void ms_seed(type32 seed);

/****************************************************************************\
* Function: ms_is_running
*
* Purpose: Detects if game is running
*
* Return: True, if game is currently running
\****************************************************************************/

type8 ms_is_running(void);

/****************************************************************************\
* Function: ms_is_magwin
*
* Purpose: Detects Magnetic Windows games (Wonderland, Collection)
*
* Return: True, if Magnetic Windows game
\****************************************************************************/

type8 ms_is_magwin(void);

/****************************************************************************\
* Function: ms_stop
*
* Purpose: Stops further processing of opcodes
\****************************************************************************/

void ms_stop(void);

/****************************************************************************\
* Function: ms_status
*
* Purpose: Dumps interperetr state to stderr, ie. registers
\****************************************************************************/

void ms_status(void);

/****************************************************************************\
* Function: ms_count
*
* Purpose: Returns the number of executed intructions
*
* Return:  Instruction count
\****************************************************************************/

type32 ms_count(void);

#endif /* MAGNETIC_DEFS_H */

