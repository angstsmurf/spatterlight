/*  language.h -- the language of the runtime a game was made for       */
/* What the interpreter takes from the runtime rather than the game: the
   built-in verbs, the grammar words, the direction names and the text the
   runtime prints itself.  language.c has the English runtimes', dutch.c
   those of the Dutch-translated AGT 1.x.  read_da1() finds out which it is
   and calls set_language().                                             */
/* A difference in what the runtime does, not in its words, is a test of
   dutch_agt where it matters.                                           */

#ifndef LANGUAGE_H
#define LANGUAGE_H

/* Text the runtimes print themselves, outside the standard messages */
typedef enum {
  RS_AS_YOU_WISH, RS_DO_YOU_MEAN, RS_COMMA_OR, RS_OR, RS_THE,
  RS_YES_OR_NO,
  RS_END_ASK,     /* NULL in English, where the question is put together
		     from the choices available (agil.c, ask_after_end) */
  RS_COUNT
} runtime_str_id;

typedef struct {
  /* Vocabulary; each list is in the same order in every language */
  const char *verbdef;              /* The verbs, in verb_id order */
  int num_extra_verbs;              /* Verbs after the dummy verbs */
  const char *const *extra_verb;
  const char *const *old_verb_str;  /* Non-canonical forms, NULL at the end */
  const char *const *voc;           /* The words of wtype (interp.h) */
  const char *const *directions;    /* NUM_DIRS of them, for LISTEXIT */
  const char *const *strs;          /* By runtime_str_id */
  char yes_key, quit_key;           /* Besides y and Q, lower case */
  rbool abbreviations;     /* The port's one-letter commands make sense */
  /* The rest is NULL where the English way will do */
  const char *(*sysmsg)(int msgid); /* NULL if it has no such message */
  void (*print_score)(long score, long turns);
  void (*fix_command)(char *s);     /* Puts a command in a form the parser
				       knows, in place */
} runtime_lang;

extern const runtime_lang english_lang;
extern const runtime_lang *lang;  /* The current game's; never NULL */

void set_language(rbool dutch);   /* Sets lang and dutch_agt */
const char *runtime_str(runtime_str_id id);

#endif
