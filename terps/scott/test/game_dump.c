/*
 *	  This program is free software; you can redistribute it and/or
 *	  modify it under the terms of the GNU General Public License
 *	  as published by the Free Software Foundation; either version
 *	  2 of the License, or (at your option) any later version.
 */

/* Dump a loaded game as text that can be read to work out a walkthrough:
   the header, the rooms with their exits, the items with their starting
   places, the words, the messages and every action, decoded.

   TI-99/4A games are dumped as their bytecode: the implicit actions, then
   for each verb its chain of blocks (noun, then the code). Conditions, the
   commands and the messages are named; a TRY opens a fallback that is taken
   when a later condition fails, and the label of that fallback is printed
   where the code arrives at it. The other releases are dumped as their action
   lines.

     usage: scott_game_dump <game-file>

   with the answer to a compilation's menu, if any, on stdin. Own glk_main,
   like cond_audit.c. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "glk.h"
#include "glkstart.h"

#include "detect_game.h"
#include "ti99_4a_loader.h"
#include "scott.h"
#include "scott_display.h"
#include "scott_database.h"
#include "scott_actions.h"
#include "scott_defines.h"
#include "scott_opcodes.h"

static const char *const cond_names[] = {
    "PARAMETER", "CARRIED", "IN_ROOM", "PRESENT", "AT_LOC", "NOT_IN_ROOM",
    "NOT_CARRIED", "NOT_AT_LOC", "FLAG_SET", "FLAG_CLEAR", "CARRYING_ANY",
    "CARRYING_NONE", "NOT_PRESENT", "IN_PLAY", "NOT_IN_PLAY", "COUNTER_LE",
    "COUNTER_GT", "NOT_MOVED", "MOVED", "COUNTER_EQ"
};

static const int ti99_conditions[] = {
    COND_CARRIED, COND_IN_ROOM, COND_PRESENT, COND_NOT_IN_ROOM,
    COND_NOT_CARRIED, COND_NOT_PRESENT, COND_IN_PLAY, COND_NOT_IN_PLAY,
    COND_AT_LOC, COND_NOT_AT_LOC, COND_FLAG_SET, COND_FLAG_CLEAR,
    COND_CARRYING_ANY, COND_CARRYING_NONE, COND_COUNTER_LE, COND_COUNTER_GT,
    COND_COUNTER_EQ, COND_NOT_MOVED, COND_MOVED
};

typedef enum { A_NONE, A_ITEM, A_ROOM, A_FLAG, A_NUM } Arg;

static Arg CondArg(int cond)
{
    switch (cond) {
    case COND_CARRIED: case COND_IN_ROOM: case COND_PRESENT:
    case COND_NOT_IN_ROOM: case COND_NOT_CARRIED: case COND_NOT_PRESENT:
    case COND_IN_PLAY: case COND_NOT_IN_PLAY: case COND_NOT_MOVED:
    case COND_MOVED:
        return A_ITEM;
    case COND_AT_LOC: case COND_NOT_AT_LOC:
        return A_ROOM;
    case COND_FLAG_SET: case COND_FLAG_CLEAR:
        return A_FLAG;
    case COND_COUNTER_LE: case COND_COUNTER_GT: case COND_COUNTER_EQ:
        return A_NUM;
    default:
        return A_NONE;
    }
}

static const char *ItemName(int i)
{
    if (i < 0 || i > GameHeader.NumItems || Items[i].Text == NULL)
        return "?";
    return Items[i].Text;
}

static const char *RoomName(int r)
{
    if (r < 0 || r > GameHeader.NumRooms || Rooms[r].Text == NULL)
        return "?";
    return Rooms[r].Text;
}

static void PrintArg(Arg kind, int v)
{
    switch (kind) {
    case A_ITEM:
        printf("i%d:%s", v, ItemName(v));
        break;
    case A_ROOM:
        printf("r%d:%s", v, v == 255 ? "CARRIED" : RoomName(v));
        break;
    case A_FLAG:
        printf("flag%d", v);
        break;
    default:
        printf("%d", v);
    }
}

static void PrintCond(int cond, int param)
{
    printf("%s(", cond_names[cond]);
    if (CondArg(cond) != A_NONE)
        PrintArg(CondArg(cond), param);
    printf(")");
}

static void DumpSay(int n)
{
    if (n >= 0 && n <= GameHeader.NumMessages && Messages[n] != NULL)
        printf("SAY[%d] \"%s\"", n, Messages[n]);
    else
        printf("SAY[%d] ?", n);
}

/* MARK: TI-99/4A */

typedef struct {
    int code;
    const char *name;
    Arg a, b;
} Op;

static const Op ti99_ops[] = {
    { TI99OP_CLEAR_SCREEN, "CLS", A_NONE, A_NONE },
    { TI99OP_DRAW, "DRAW", A_NONE, A_NONE },
    { TI99OP_AUTO_INV_ON, "AUTO_INV_ON", A_NONE, A_NONE },
    { TI99OP_AUTO_INV_OFF, "AUTO_INV_OFF", A_NONE, A_NONE },
    { TI99OP_SUCCESS_OFF, "SUCCESS_OFF", A_NONE, A_NONE },
    { TI99OP_SUCCESS_ON, "SUCCESS_ON", A_NONE, A_NONE },
    { TI99OP_GET_ITEM, "GET", A_ITEM, A_NONE },
    { TI99OP_DROP_ITEM, "DROP", A_ITEM, A_NONE },
    { TI99OP_GOTO_ROOM, "GOTO", A_ROOM, A_NONE },
    { TI99OP_DESTROY_ITEM, "DESTROY", A_ITEM, A_NONE },
    { TI99OP_SET_DARK, "SET_DARK", A_NONE, A_NONE },
    { TI99OP_SET_LIGHT, "SET_LIGHT", A_NONE, A_NONE },
    { TI99OP_SET_FLAG, "SET_FLAG", A_FLAG, A_NONE },
    { TI99OP_CLEAR_FLAG, "CLEAR_FLAG", A_FLAG, A_NONE },
    { TI99OP_SET_FLAG_0, "SET_FLAG0", A_NONE, A_NONE },
    { TI99OP_CLEAR_FLAG_0, "CLEAR_FLAG0", A_NONE, A_NONE },
    { TI99OP_DIE, "DIE", A_NONE, A_NONE },
    { TI99OP_MOVE_ITEM, "PUT", A_ROOM, A_ITEM },
    { TI99OP_GAME_OVER, "GAME_OVER", A_NONE, A_NONE },
    { TI99OP_PRINT_SCORE, "SCORE", A_NONE, A_NONE },
    { TI99OP_LIST_INVENTORY, "INVENTORY", A_NONE, A_NONE },
    { TI99OP_REFILL_LIGHT, "REFILL_LIGHT", A_NONE, A_NONE },
    { TI99OP_SAVE, "SAVE", A_NONE, A_NONE },
    { TI99OP_SWAP_ITEMS, "SWAP_ITEMS", A_ITEM, A_ITEM },
    { TI99OP_FORCE_CARRY, "FORCE_CARRY", A_ITEM, A_NONE },
    { TI99OP_MOVE_TO_LOC_OF, "MOVE_TO_LOC_OF", A_ITEM, A_ITEM },
    { TI99OP_CLEAR, "CLEAR", A_NONE, A_NONE },
    { TI99OP_LOOK, "LOOK", A_NONE, A_NONE },
    { TI99OP_LOOK_2, "LOOK2", A_NONE, A_NONE },
    { TI99OP_INC_COUNTER, "INC_COUNTER", A_NONE, A_NONE },
    { TI99OP_DEC_COUNTER, "DEC_COUNTER", A_NONE, A_NONE },
    { TI99OP_PRINT_COUNTER, "PRINT_COUNTER", A_NONE, A_NONE },
    { TI99OP_SET_COUNTER, "SET_COUNTER", A_NUM, A_NONE },
    { TI99OP_ADD_COUNTER, "ADD_COUNTER", A_NUM, A_NONE },
    { TI99OP_SUB_COUNTER, "SUB_COUNTER", A_NUM, A_NONE },
    { TI99OP_GOTO_STORED, "GOTO_STORED", A_NONE, A_NONE },
    { TI99OP_SWAP_ROOM, "SWAP_ROOM", A_NUM, A_NONE },
    { TI99OP_SWAP_COUNTER, "SWAP_COUNTER", A_NUM, A_NONE },
    { TI99OP_PRINT_NOUN, "PRINT_NOUN", A_NONE, A_NONE },
    { TI99OP_PRINTLN_NOUN, "PRINTLN_NOUN", A_NONE, A_NONE },
    { TI99OP_NEWLINE, "NEWLINE", A_NONE, A_NONE },
    { TI99OP_DELAY, "DELAY", A_NONE, A_NONE },
};

/* One block's code, from its first code byte to the SUCCESS that ends it. A
   try block's fallback code is part of the same line, and the line ends at
   the first SUCCESS that is outside every try block. */
static void DumpTI99Line(const uint8_t *start, const uint8_t *end)
{
    const uint8_t *ip = start;
    int fallbacks[32], nf = 0;

    while (ip < end) {
        int off = (int)(ip - start);
        for (int i = 0; i < nf; i++) {
            if (fallbacks[i] == off)
                printf("      @%d: -- fallback of a TRY --\n", off);
        }
        int op = *ip++;
        printf("      %3d: ", off);
        if (op >= TI99CND_CARRIED && op <= TI99CND_MOVED) {
            int cond = ti99_conditions[op - TI99CND_CARRIED];
            int p = 0;
            if (cond != COND_CARRYING_ANY && cond != COND_CARRYING_NONE)
                p = *ip++;
            printf("if ");
            PrintCond(cond, p);
            printf("\n");
        } else if (op == TI99OP_TRY) {
            int t = (int)(ip - start) + *ip;
            ip++;
            if (nf < 32)
                fallbacks[nf++] = t;
            printf("TRY (fallback @%d)\n", t);
        } else if (op == TI99OP_SUCCESS) {
            printf("SUCCESS\n");
            /* A SUCCESS inside a try block's span still ends the line, but
               the code after it is the fallback. Stop only when no fallback
               lies ahead. */
            int ahead = 0;
            for (int i = 0; i < nf; i++)
                if (fallbacks[i] >= (int)(ip - start))
                    ahead = 1;
            if (!ahead)
                return;
        } else if (op <= 182) {
            printf("");
            DumpSay(op);
            printf("\n");
        } else {
            const Op *found = NULL;
            for (size_t i = 0; i < sizeof ti99_ops / sizeof ti99_ops[0]; i++)
                if (ti99_ops[i].code == op)
                    found = &ti99_ops[i];
            if (!found) {
                printf("UNKNOWN %d\n", op);
                continue;
            }
            printf("%s", found->name);
            if (found->a != A_NONE) {
                printf(" ");
                PrintArg(found->a, *ip++);
            }
            if (found->b != A_NONE) {
                printf(", ");
                PrintArg(found->b, *ip++);
            }
            printf("\n");
        }
    }
    printf("      (runs off the end)\n");
}

static void DumpTI99(void)
{
    if (ti99_implicit_actions != NULL) {
        printf("\n== IMPLICIT ACTIONS (run every turn)\n");
        const uint8_t *end = ti99_implicit_actions + ti99_implicit_extent;
        const uint8_t *block = ti99_implicit_actions;
        while (block + 1 < end) {
            printf("  [%d%% chance]%s\n", block[0],
                   block[0] == 0 ? "   <-- the cartridge skips this block" : "");
            DumpTI99Line(block + 2, end);
            if (block[1] == 0)
                break;
            block += 1 + block[1];
        }
    }

    if (ti99_explicit_actions == NULL || VerbActionOffsets == NULL)
        return;

    int num_verbs = GameHeader.NumWords;
    while (num_verbs > 0 && Verbs[num_verbs] != NULL && strcmp(Verbs[num_verbs], ".") == 0)
        num_verbs--;

    printf("\n== VERB ACTIONS (blocks are tried in order; the first to finish wins)\n");
    const uint8_t *end = ti99_explicit_actions + ti99_explicit_extent;
    for (int verb = 0; verb <= num_verbs; verb++) {
        const uint8_t *block = VerbActionOffsets[verb];
        if (block == NULL)
            continue;
        printf("\nVERB %d %s\n", verb, Verbs[verb] ? Verbs[verb] : "?");
        while (block + 1 < end) {
            int noun = block[0];
            printf("  noun %d (%s):\n", noun,
                noun == 0 ? "ANY" : (Nouns[noun] ? Nouns[noun] : "?"));
            DumpTI99Line(block + 2, end);
            if (block[1] == 0)
                break;
            block += 1 + block[1];
        }
    }
}

/* MARK: The other releases */

static void DumpStandard(void)
{
    printf("\n== ACTIONS\n");
    for (int ct = 0; ct <= GameHeader.NumActions; ct++) {
        const Action *a = &Actions[ct];
        int verb = a->Vocab / VOCAB_MULTIPLIER, noun = a->Vocab % VOCAB_MULTIPLIER;
        if (verb == 0)
            printf("%3d: [%d%% chance]", ct, noun);
        else
            printf("%3d: %s %s", ct, Verbs[verb] ? Verbs[verb] : "?",
                noun == 0 ? "*" : (Nouns[noun] ? Nouns[noun] : "?"));
        for (int cc = 0; cc < NUM_CONDITIONS; cc++) {
            int cv = a->Condition[cc] % CONDITION_MULTIPLIER;
            int dv = a->Condition[cc] / CONDITION_MULTIPLIER;
            if (cv == COND_PARAMETER)
                continue;
            printf(" if ");
            PrintCond(cv, dv);
        }
        printf("\n      then");
        int act[NUM_OPCODES] = { a->Opcode[0] / VOCAB_MULTIPLIER,
            a->Opcode[0] % VOCAB_MULTIPLIER, a->Opcode[1] / VOCAB_MULTIPLIER,
            a->Opcode[1] % VOCAB_MULTIPLIER };
        for (int i = 0; i < NUM_OPCODES; i++) {
            if (act[i] == 0)
                continue;
            printf(" ");
            if (act[i] <= LAST_DIRECT_MESSAGE)
                DumpSay(act[i]);
            else if (act[i] >= EXTENDED_MSG_BASE)
                DumpSay(act[i] - EXTENDED_MSG_OFFSET);
            else
                printf("OP%d", act[i]);
        }
        printf("\n      params:");
        for (int cc = 0; cc < NUM_CONDITIONS; cc++) {
            if (a->Condition[cc] % CONDITION_MULTIPLIER == COND_PARAMETER)
                printf(" %d", a->Condition[cc] / CONDITION_MULTIPLIER);
        }
        printf("\n");
    }
}

void glk_main(void)
{
    Bottom = glk_window_open(0, 0, 0, wintype_TextBuffer, GLK_BUFFER_ROCK);
    if (Bottom == NULL)
        return;
    glk_set_window(Bottom);

    if (game_file == NULL) {
        fprintf(stderr, "usage: scott_game_dump <game-file>\n");
        return;
    }

    extern const char *sysdict_i_am[];
    for (int i = 0; i < MAX_SYSMESS; i++)
        sys[i] = sysdict_i_am[i] ? sysdict_i_am[i] : "";

    GameIDType id = DetectGame(game_file);
    printf("\n== game_dump\n");
    if (id == UNKNOWN_GAME) {
        printf("unknown game\n");
        glk_exit();
    }

    printf("game %d \"%s\" sys %d\n", id, Game && Game->Title ? Game->Title : "", CurrentSys);
    printf("start room %d, max carry %d, light %d, treasures %d, treasure room %d, "
           "rooms %d, items %d, messages %d, words %d\n",
        GameHeader.PlayerRoom, GameHeader.MaxCarry, GameHeader.LightTime,
        GameHeader.Treasures, GameHeader.TreasureRoom, GameHeader.NumRooms,
        GameHeader.NumItems, GameHeader.NumMessages, GameHeader.NumWords);

    static const char *const dirs[] = { "N", "S", "E", "W", "U", "D" };
    printf("\n== ROOMS (exits)\n");
    for (int i = 0; i <= GameHeader.NumRooms; i++) {
        printf("r%d \"%s\":", i, RoomName(i));
        for (int d = 0; d < NUM_EXITS; d++)
            if (Rooms[i].Exits[d])
                printf(" %s->r%d", dirs[d], Rooms[i].Exits[d]);
        printf("\n");
    }

    printf("\n== ITEMS (start location; 255 = carried; 0 = nowhere; AutoGet word)\n");
    for (int i = 0; i <= GameHeader.NumItems; i++) {
        printf("i%d \"%s\" @%d%s%s%s\n", i, ItemName(i), Items[i].InitialLoc,
            Items[i].AutoGet ? " /" : "", Items[i].AutoGet ? Items[i].AutoGet : "",
            "");
    }

    printf("\n== VERBS\n");
    for (int i = 0; i <= GameHeader.NumWords; i++)
        printf("%d=%s ", i, Verbs[i] ? Verbs[i] : "?");
    printf("\n\n== NOUNS\n");
    for (int i = 0; i <= GameHeader.NumWords; i++)
        printf("%d=%s ", i, Nouns[i] ? Nouns[i] : "?");
    printf("\n");

    if (CurrentSys == SYS_TI994A)
        DumpTI99();
    else
        DumpStandard();

    printf("\n== MESSAGES\n");
    for (int i = 0; i <= GameHeader.NumMessages; i++)
        printf("%d: %s\n", i, Messages[i] ? Messages[i] : "?");
    glk_exit();
}
