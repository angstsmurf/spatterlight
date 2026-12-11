/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/*
 *  scott_display.h
 *  Part of ScottFree, an interpreter for adventures in Scott Adams format
 *
 *  Declarations for room description display, image rendering,
 *  inventory listing, and related UI functions.
 */

#ifndef scott_display_h
#define scott_display_h

#include "glk.h"

void UpdateUSInventory(void);
void DrawRoomImage(void);
int ItIsDark(void);
void DrawBlack(void);
void OpenBottomWindow(void);
void OpenTopWindow(void);
void CloseTopWindow(void);
glui32 OptimalPictureSize(glui32 graphwidth, glui32 graphheight, glui32 *outwidth, glui32 *outheight);
void FitPictureToGraphicsWindow(glui32 *graphheight, glui32 *optimal_height);
int GraphicsEnabled(void);
void OpenGraphicsWindow(void);
void CloseGraphicsWindow(void);
void DrawImage(int image);
void DrawRoomItemImages(void);
void Look(void);
void ListInventory(int upper);
void LookWithPause(void);
void RequestRedraw(void);
void RequestImageRedraw(void);
void RequestTranscriptLook(void);
int ImageRedrawRequested(void);
int TranscriptLookRequested(void);
void ImageRedrawDone(void);
void LookAfterTurn(void);
void LookIntoTranscript(void);
void LookFromAction(void);
int InventoryShown(void);
void SetInventoryShown(void);
void BeginCloseup(void);
void EndCloseup(void);
void SetLastImage(int image);
void RedrawAfterArrange(void);

/* The windows, and the size of the top one in characters */
extern winid_t Bottom, Top, Graphics;
extern glui32 TopWidth, TopHeight;
extern int split_screen;

/* Size of the room pictures in pixels */
extern int ImageWidth;
extern int ImageHeight;

extern int lastwasnewline;

/* How the room description and the lists are laid out: the conventions of
   one original interpreter. SetUpGame picks one for the game, and the -t
   option can pick another. The numbers are those of -t. */
typedef enum {
    LAYOUT_SCOTTFREE, /* Plain ScottFree */
    LAYOUT_TRS80,
    LAYOUT_SPECTRUM,
    LAYOUT_TI994A,
    LAYOUT_PC, /* The MS-DOS releases, and the US releases with pictures */
    NUM_LAYOUTS
} LayoutStyleID;

typedef struct {
    /* The exits follow the items, and are only listed if there are any.
       Otherwise they come first, with "none" if there are none. */
    int exits_after_items;
    int blank_line_before_exits; /* When they follow the items */
    int newline_after_you_see; /* Each item list starts on a line of its own */
    int delimiter_after_item; /* The item delimiter follows every item,
                                 instead of going between them */
    int period_after_items; /* "." after the items of a room or the
                               inventory (unless the last one has one) */
    int period_without_items; /* ". " after a room without items */
    /* The line under the room description in the top window: 0 for none,
       '*' for a row of asterisks, '-' for <------> */
    int window_delimiter;
    int newline_opcode; /* The newline opcode prints one */
    int ok_before_move; /* A move says "OK" */
    glui32 status_width, status_height; /* The top window, in characters */
} LayoutStyle;

extern const LayoutStyle *Layout;
void SetLayoutStyle(LayoutStyleID id);

#endif /* scott_display_h */
