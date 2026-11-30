/*
 * loader_mw.h -- what the two loaders of the Magnetic Windows games share:
 * the resource sets of loader_mw.c, which the Amiga and ST disks of
 * loader_mw_native.c hold as well, and mw_build_all(), which turns a set
 * into the emulator's files.
 */

#ifndef MAGNETIC_LOADER_MW_H
#define MAGNETIC_LOADER_MW_H

#include "loader_internal.h"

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

struct mw_game
{
	const char *title, *ifid;
	const char *code, *text, *index, *dict;
	type32 code_size, text_size, index_size, dict_size;
	type32 string_split, undo_size, undo_pc;
	type32 protection; /* offset in code of the password check, or 0 */
};

/* Wonderland, Corruption, The Guild of Thieves and Fish!, from XtractMW */
extern const struct mw_game mw_games[4];

void mw_build_all(const struct rset *r, const struct rset *shell,
	struct ms_loaded_game *game);

#endif
