/*
 * loader_mw_rset.c -- the resource sets of the Magnetic Windows games.
 *
 * The files of a set, joined in order, form one address space. Its first
 * four bytes hold the offset of the directory: a count, then one 18-byte
 * entry per resource:
 *
 *   +0  u16  unknown
 *   +2  u32  offset
 *   +6  u32  length
 *   +10 6    name, NUL padded
 *   +16 u16  type: 4 = data, 6 = picture, 7 = picture decoding tree
 *
 * All numbers are little-endian. The MS-DOS releases name the files after
 * numbers (see loader_mw.c), and finding those is done here too; the Amiga
 * and Atari ST ones are found by loader_mw_native.c.
 */

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "loader_mw.h"

static const char *const number_names[] = {
	"ONE", "TWO", "THREE", "FOUR", "FIVE", "SIX", "SEVEN", "EIGHT", "NINE"
};

void mw_rset_free(struct rset *r)
{
	free(r->data);
	free(r->entries);
	memset(r, 0, sizeof(*r));
}

/* Splits a file name of the form [prefix]NUMBER[.RSC] into the prefix
   (upper case, at most one letter) and the number word's index. */
int mw_parse_set_name(const char *base, char *prefix, int *number)
{
	char up[32];
	size_t len = strlen(base), i;

	if (len >= sizeof(up))
		return 0;
	for (i = 0; i <= len; i++)
		up[i] = (char)toupper((unsigned char)base[i]);
	if (len > 4 && !strcmp(up + len - 4, ".RSC"))
		up[len -= 4] = 0;
	for (i = 0; i < LDR_COUNT(number_names); i++)
	{
		size_t n = strlen(number_names[i]);

		if (len >= n && len <= n + 1 && !strcmp(up + len - n, number_names[i]))
		{
			if (len > n && !isalpha((unsigned char)up[0]))
				return 0;
			memcpy(prefix, up, len - n);
			prefix[len - n] = 0;
			*number = (int)i;
			return 1;
		}
	}
	return 0;
}

/* Finds the file in dir that is number in the set named by prefix,
   ignoring case. Returns a malloc'ed path or 0. */
struct member_wanted
{
	const char *prefix;
	int number;
};

static int is_member_wanted(const char *name, const void *context)
{
	const struct member_wanted *w = context;
	char p[8];
	int n;

	return mw_parse_set_name(name, p, &n) && n == w->number && !strcmp(p, w->prefix);
}

char *mw_find_member(const char *dir, const char *prefix, int number)
{
	struct member_wanted w;

	w.prefix = prefix;
	w.number = number;
	return ldr_find_file(dir, is_member_wanted, &w);
}

/* Joins the files of a set and reads its directory. */
int mw_rset_load(const char *dir, const char *prefix, struct rset *r,
	char *err, size_t err_size)
{
	struct ldr_buf b = LDR_BUF_INIT;
	int number, found = 0;

	memset(r, 0, sizeof(*r));
	for (number = 0; number < (int)LDR_COUNT(number_names); number++)
	{
		char *path = mw_find_member(dir, prefix, number);

		if (!path)
		{
			if (found)
				break;
			continue;
		}
		if (!ldr_append_file(&b, path))
		{
			ldr_set_error(err, err_size, "Can't read %s", path);
			free(path);
			ldr_buf_free(&b);
			return 0;
		}
		free(path);
		found++;
	}
	if (b.len < 6)
	{
		ldr_set_error(err, err_size, "No resource files %sONE, %sTWO.RSC ... found",
			prefix, prefix);
		ldr_buf_free(&b);
		return 0;
	}

	if (!mw_rset_parse(&b, r))
	{
		ldr_set_error(err, err_size, "Bad resource directory (are all the %s*.RSC files present?)",
			prefix);
		return 0;
	}
	return 1;
}

/* Makes a set of the joined files in b, which it takes over. */
int mw_rset_parse(struct ldr_buf *b, struct rset *r)
{
	type32 i, dir_offset;

	memset(r, 0, sizeof(*r));
	if (b->failed || b->len < 6 || (dir_offset = le32(b->p)) > b->len - 2 ||
		(b->len - dir_offset - 2) / 18 < le16(b->p + dir_offset))
	{
		ldr_buf_free(b);
		return 0;
	}
	r->data = b->p;
	r->size = b->len;
	r->count = le16(b->p + dir_offset);
	if (!(r->entries = calloc(r->count ? r->count : 1, sizeof(struct rsc_entry))))
	{
		mw_rset_free(r);
		return 0;
	}
	for (i = 0; i < r->count; i++)
	{
		const type8 *e = r->data + dir_offset + 2 + 18 * i;
		struct rsc_entry *en = &r->entries[i];

		en->offset = le32(e + 2);
		en->length = le32(e + 6);
		memcpy(en->name, e + 10, 6);
		en->name[6] = 0;
		en->type = (type16)le16(e + 16);
		if (en->offset > r->size || en->length > r->size - en->offset)
			en->length = 0, en->type = 0; /* outside the files: ignore */
	}
	return 1;
}

const struct rsc_entry *mw_rset_find(const struct rset *r, const char *name, type16 type)
{
	type32 i;

	for (i = 0; i < r->count; i++)
		if (r->entries[i].type == type && !strcmp(r->entries[i].name, name))
			return &r->entries[i];
	return 0;
}
