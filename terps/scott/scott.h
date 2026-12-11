/*
 *	SCOTT FREE
 *
 *	A free Scott Adams style adventure interpreter
 *
 *	Copyright:
 *	    This software is placed under the GNU license.
 *
 *	Statement (from the original ScottFree, and about that program only):
 *	    Everything in this program has been deduced or obtained solely
 *	from published material. No game interpreter code has been
 *	disassembled, only published BASIC sources (PC-SIG, and Byte Dec
 *	1980) have been used.
 *
 *	Later additions, such as the ROM-exact picture renderers, follow
 *	disassemblies of the original interpreters.
 */

/*
 *	Controlling block
 */

#ifndef scott_h
#define scott_h

#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>

#include "glk.h"

#include "debugprint.h"
#include "memory_allocation.h"
#include "byteorder.h"
#include "common_utils.h"
#include "scott_defines.h"
#include "scott_sysmess.h"

/* clang-format off */

#define LIGHT_SOURCE 9         /* Always 9 how odd */
#define CARRIED      255       /* Carried */
#define DESTROYED    0         /* Destroyed */
#define DARKBIT      15
#define LIGHTOUTBIT  16        /* Light gone out */

/* clang-format on */

/* Number of exit directions per room (N/S/E/W/U/D) */
#define NUM_EXITS 6

/* Number of counter/room-flag save slots */
#define NUM_COUNTERS 16

/* Room image sentinel: no image assigned */
#define NO_IMAGE 255

/* Mask to extract the image index from a room/item image byte */
#define IMAGE_INDEX_MASK 127

/* Brian Howarth vector graphics format identifier */
#define HOWARTH_FORMAT 99

/* Action table encoding: vocab = verb * VOCAB_MULTIPLIER + noun,
   condition = param * CONDITION_MULTIPLIER + condition_code */
#define VOCAB_MULTIPLIER 150
#define CONDITION_MULTIPLIER 20
#define NUM_CONDITIONS 5
#define NUM_OPCODES 4

/* Display/buffer sizes */
#define DISPLAY_BUFFER_SIZE 2048
#define ROOM_DESC_BUFFER_SIZE 1000

typedef struct {
    short Unknown;
    short NumItems;
    short NumActions;
    short NumWords; /* Smaller of verb/noun is padded to same size */
    short NumRooms;
    short MaxCarry;
    short PlayerRoom;
    short Treasures;
    short WordLength;
    short LightTime;
    short NumMessages;
    short TreasureRoom;
} Header;

typedef struct {
    unsigned short Vocab;
    unsigned short Condition[NUM_CONDITIONS];
    unsigned short Opcode[2];
} Action;

typedef struct {
    char *Text;
    uint8_t Exits[NUM_EXITS];
    uint8_t Image;
} Room;

typedef struct {
    char *Text;
    /* PORTABILITY WARNING: THESE TWO MUST BE 8 BIT VALUES. */
    uint8_t Location;
    uint8_t InitialLoc;
    const char *AutoGet;
    uint8_t Flag;
    uint8_t Image;
} Item;

/* clang-format off */

#define YOUARE                 0x1     /* You are not I am */
#define SCOTTLIGHT             0x2     /* Authentic Scott Adams light messages */
#define DEBUGGING              0x4     /* Info from database load */
#define TRS80_STYLE            0x8     /* Display in style used on TRS-80 */
#define PREHISTORIC_LAMP      0x10     /* Destroy the lamp (very old databases) */
#define SPECTRUM_STYLE        0x20     /* Display in style used on ZX Spectrum */
#define TI994A_STYLE          0x40     /* Display in style used on TI-99/4A */
#define NO_DELAYS             0x80     /* Skip all pauses */
#define FORCE_PALETTE_ZX     0x100     /* Force ZX Spectrum image palette */
#define FORCE_PALETTE_C64    0x200     /* Force CBM 64 image palette */
#define FORCE_INVENTORY      0x400     /* Inventory in upper window always on */
#define FORCE_INVENTORY_OFF  0x800     /* Inventory in upper window always off */
#define PC_STYLE            0x1000     /* Display in style used on IBM PC (MS-DOS) */
#define FLICKER_ON          0x2000     /* Flicker room description like some original games */

/* clang-format on */

#define MAX_GAMEFILE_SIZE 250000

/* Anything used by the other source files goes here */

/* Everything that changes as the game is played, apart from the item
   locations. A saved game or undo state is this plus the item locations
   (SavedState in restore_state.h). GameHeader keeps the start room and
   light time the database gives. */
typedef struct {
    int counters[NUM_COUNTERS];
    int room_saved[NUM_COUNTERS];
    uint64_t bit_flags; /* Might be >32 flags - I haven't seen >32 yet */
    int player_room;
    int current_counter;
    int saved_room;
    int light_time; /* Turns of light left, or -1 */
    int auto_inventory; /* Show the inventory with the room description */
} GameState;

extern GameState LiveState;

#define Counters (LiveState.counters)
#define RoomSaved (LiveState.room_saved)
#define BitFlags (LiveState.bit_flags)
#define MyLoc (LiveState.player_room)
#define CurrentCounter (LiveState.current_counter)
#define SavedRoom (LiveState.saved_room)
#define AutoInventory (LiveState.auto_inventory)

#define CurrentGame (Game->gameID)

void Output(const char *a);
void Display(winid_t w, const char *fmt, ...)
#ifdef __GNUC__
    __attribute__((__format__(__printf__, 2, 3)))
#endif
    ;
void vDisplay(winid_t w, const char *fmt, va_list ap)
#ifdef __GNUC__
    __attribute__((__format__(__printf__, 2, 0)))
#endif
    ;
void PutUnicodeString(strid_t stream, const char *string);
void Updates(event_t ev);
void UpdateSettings(void);

extern GameInfo *Game;
/* The game database; scott_database.c */
extern Header GameHeader;
extern Room *Rooms;
extern Item *Items;
extern Action *Actions;
extern const char **Verbs, **Nouns, **Messages;
/* The active system messages, indexed by SysMessageType */
extern const char *sys[];
/* The platform the game was written for */
extern MachineType CurrentSys;

extern int LightRefill;
extern int StopTime;
/* StopTime value that keeps the implicit actions from running on the next
   turn (e.g. after SCORE or INVENTORY). */
#define SKIP_IMPLICIT_TURNS 2

extern int AnimationFlag;
extern int gli_slowdraw;

extern int Options;
/* The load trace of the -d option (DEBUGGING): what the database loaders
   read, on stderr. */
#define LoadTrace(...)                    \
    do {                                  \
        if (Options & DEBUGGING)          \
            fprintf(stderr, __VA_ARGS__); \
    } while (0)
struct Command;
extern struct Command *CurrentCommand;
extern strid_t Transcript;
extern int JustStarted;
extern int should_restart;

GLK_ATTRIBUTE_NORETURN void CleanupAndExit(void);

/* The pieces of the main program (scott_main.c) that live in scott.c */
extern int forced_style; /* Display style number of the -t option, or -1 */
void SelectSystemMessages(void);
void SetUpGame(void);
void PlayTurn(void);

/* Is the item carried or in the current room? */
static inline int IsPresent(int item)
{
    return Items[item].Location == CARRIED || Items[item].Location == MyLoc;
}

#endif /* scott_h */
