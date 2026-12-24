/*
 * loader_mw.h -- what the two loaders of the Magnetic Windows games share:
 * the resource sets, the table of games, and mw_build_all(), which turns a
 * set into the emulator's files. loader_mw.c loads the MS-DOS releases and
 * loader_mw_native.c those for the Amiga and the ST.
 */

#ifndef MAGNETIC_LOADER_MW_H
#define MAGNETIC_LOADER_MW_H

#include "loader_internal.h"

/* loader_mw_rset.c */
struct rsc_entry
{
	char name[7];
	type32 offset, length;
	type16 type;
};

struct rset
{
	type8 *data;
	type32 size;
	struct rsc_entry *entries;
	type32 count;
};

void mw_rset_free(struct rset *r);
int mw_rset_parse(struct ldr_buf *b, struct rset *r);
const struct rsc_entry *mw_rset_find(const struct rset *r, const char *name, type16 type);

/* The MS-DOS releases' files. The first splits a file name of the form
   [prefix]NUMBER[.RSC] into the prefix (upper case, at most one letter)
   and the number word's index. The second finds the file in dir that is
   number in the set named by prefix, ignoring case; it returns a malloc'ed
   path or 0. The third joins the files of a set and reads its directory. */
int mw_parse_set_name(const char *base, char *prefix, int *number);
char *mw_find_member(const char *dir, const char *prefix, int number);
int mw_rset_load(const char *dir, const char *prefix, struct rset *r,
	char *err, size_t err_size);

/* loader_mw.c */
struct mw_game
{
	const char *title, *ifid;
	const char *code, *text, *index, *dict;
	type32 code_size, text_size, index_size, dict_size;
	type32 string_split, undo_size, undo_pc;
	type32 protection; /* offset in code of the password check, or 0 */
};

/* Wonderland, Corruption, The Guild of Thieves and Fish!, from XtractMW */
enum { MW_WONDERLAND, MW_CORRUPTION, MW_GUILD, MW_FISH, MW_GAMES };
extern const struct mw_game mw_games[MW_GAMES];

/* loader_mw_media.c */
void mw_build_all(const struct rset *r, const struct rset *shell,
	struct ms_loaded_game *game);

#endif
