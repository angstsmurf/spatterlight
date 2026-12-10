/*  dutch.h -- support for the Dutch-translated AGT 1.x runtime        */
/* The game "Querido" ships with its own RUN.EXE, in which the built-in
   verbs, the grammar words and the standard messages are all Dutch, and
   which has seven extra verbs after the dummy verbs.  Its data files
   are recognised by the seven extra synonym lines in the .DA1 file.
   The words and most of the messages below come from that RUN.EXE.    */

#ifndef DUTCH_H
#define DUTCH_H

#define DUTCH_EXTRA_VERBS 7

/* Vocabulary: dutch_verbdef has the verbs of verbdef[] (gamedata.c) and
   dutch_voc the words of ext_voc[] (agil.c), in the same order */
extern const char dutch_verbdef[];
extern const char *const dutch_extra_verb[DUTCH_EXTRA_VERBS];
extern const char *const dutch_old_verb_str[];  /* NULL-terminated */
extern const char *const dutch_voc[];
extern const char *const dutch_directions[NUM_DIRS];

const char *dutch_sysmsg(int msgid);  /* NULL if the runtime has none */
void dutch_print_score(long score, long turns);
void dutch_split_verbs(char *s);  /* LEG X NEER -> LEG NEER X, ... */

/* Text the runtimes print themselves (runtime_str) */
typedef enum {
  RS_AS_YOU_WISH, RS_DO_YOU_MEAN, RS_COMMA_OR, RS_OR, RS_THE,
  RS_YES_OR_NO, RS_END_ASK,
  RS_COUNT
} runtime_str_id;

const char *runtime_str(runtime_str_id id);

#endif
