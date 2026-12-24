/* UnQuill: the conditions and actions of a Quill database.
 *
 * What each condition and action is, and how many operands it takes, in one
 * place: the interpreter (condact.c), the dump (dump.c), the loaders' checks
 * of a database (load.c, cpcfind.c) and the fixes (gamefixes.c) all read
 * them from here. Header only, with no globals, so that cpcfind.c can use
 * it in Babel's build, which has no unquill.h. */

#ifndef UNQUILL_CONDACT_H
#define UNQUILL_CONDACT_H

/* The conditions, numbered alike in every database. EQ, GT and LT take a
 * flag and a value; the rest one operand. */
enum cond {
    COND_AT, COND_NOTAT, COND_ATGT, COND_ATLT, COND_PRESENT, COND_ABSENT,
    COND_WORN, COND_NOTWORN, COND_CARRIED, COND_NOTCARR, COND_CHANCE,
    COND_ZERO, COND_NOTZERO, COND_EQ, COND_GT, COND_LT,
    COND_COUNT
};

/* How many operands condition code takes, or -1 if it is no condition. */
static inline int cond_operands(int code)
{
    if (code < 0 || code >= COND_COUNT)
	return -1;
    return code >= COND_EQ ? 2 : 1;
}

/* The actions, numbered as in later Spectrum and CPC games. Early Spectrum
 * games and C64 games number them differently: act_opcode() (condact.c)
 * translates. */
enum act {
    ACT_INVEN, ACT_DESC, ACT_QUIT, ACT_END, ACT_DONE, ACT_OK, ACT_ANYKEY,
    ACT_SAVE, ACT_LOAD, ACT_TURNS, ACT_SCORE, ACT_CLS, ACT_DROPALL,
    ACT_AUTOG, ACT_AUTOD, ACT_AUTOW, ACT_AUTOR, ACT_PAUSE, ACT_PAPER,
    ACT_INK, ACT_BORDER, ACT_GOTO, ACT_MESSAGE, ACT_REMOVE, ACT_GET,
    ACT_DROP, ACT_WEAR, ACT_DESTROY, ACT_CREATE, ACT_SWAP, ACT_PLACE,
    ACT_SET, ACT_CLEAR, ACT_PLUS, ACT_MINUS, ACT_LET, ACT_BEEP,
    ACT_COUNT
};

/* C64 games have no AUTOG..AUTOR, and number the rest as the later games
 * do with those four left out: PAUSE is 13. The C64 number of an action
 * that is not an AUTOx. */
#define ACT_C64(act) ((act) < ACT_AUTOG ? (act) : (act) - 4)

/* How many operands action act (as numbered above) takes, or -1 if it is
 * no action: those before PAUSE none, SWAP, PLACE, PLUS, MINUS, LET and
 * BEEP two, the rest one. INK takes two (the pen and the colour) when
 * ink_pairs: on the CPC, unless the runner's INK sets one pen
 * (runner.cpc.ink_pen). */
static inline int act_operands_of(int act, int ink_pairs)
{
    if (act < 0 || act >= ACT_COUNT)
	return -1;
    if (act < ACT_PAUSE)
	return 0;
    switch (act)
    {
    case ACT_SWAP: case ACT_PLACE: case ACT_PLUS: case ACT_MINUS:
    case ACT_LET: case ACT_BEEP:
	return 2;
    case ACT_INK:
	return ink_pairs ? 2 : 1;
    default:
	return 1;
    }
}

#endif
