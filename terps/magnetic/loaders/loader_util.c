/*
 * loader_util.c -- the loaders' toolbox: growable buffers, reading
 * files and listing folders, unpacking, the story file's header, and
 * finding and changing patterns in a game's code.
 */

#include <ctype.h>
#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "loader_internal.h"
#include "amiga_disk.h"
#include "st_disk.h"
#include "mac_disk.h"

/* Growable byte buffer */

void ldr_buf_reserve(struct ldr_buf *b, type32 n)
{
	type8 *q;
	type32 cap;

	if (b->failed || b->len + n <= b->cap)
		return;
	cap = b->cap ? b->cap : 4096;
	while (cap < b->len + n)
		cap *= 2;
	if (!(q = realloc(b->p, cap)))
	{
		b->failed = 1;
		return;
	}
	b->p = q;
	b->cap = cap;
}

void ldr_buf_add(struct ldr_buf *b, const void *data, type32 n)
{
	ldr_buf_reserve(b, n);
	if (b->failed)
		return;
	memcpy(b->p + b->len, data, n);
	b->len += n;
}

void ldr_buf_add_zeros(struct ldr_buf *b, type32 n)
{
	ldr_buf_reserve(b, n);
	if (b->failed)
		return;
	memset(b->p + b->len, 0, n);
	b->len += n;
}

void ldr_buf_add_le16(struct ldr_buf *b, type32 v)
{
	type8 x[2];

	x[0] = (type8)v;
	x[1] = (type8)(v >> 8);
	ldr_buf_add(b, x, 2);
}

void ldr_buf_add_be16(struct ldr_buf *b, type32 v)
{
	type8 x[2];

	x[0] = (type8)(v >> 8);
	x[1] = (type8)v;
	ldr_buf_add(b, x, 2);
}

void ldr_buf_add_be32(struct ldr_buf *b, type32 v)
{
	type8 x[4];

	put_be32(x, v);
	ldr_buf_add(b, x, 4);
}

void ldr_buf_free(struct ldr_buf *b)
{
	free(b->p);
	memset(b, 0, sizeof(*b));
}

int ldr_append_file(struct ldr_buf *b, const char *path)
{
	FILE *f = fopen(path, "rb");
	type8 chunk[65536];
	size_t n;

	if (!f)
		return 0;
	while ((n = fread(chunk, 1, sizeof(chunk), f)) > 0)
		ldr_buf_add(b, chunk, (type32)n);
	fclose(f);
	return !b->failed;
}

/* Disk images */

void ldr_disk_unpack_msa(struct ldr_buf *image)
{
	size_t length;
	type8 *sectors = st_disk_unpack_msa(image->p, image->len, &length);

	if (sectors)
	{
		ldr_buf_free(image);
		ldr_buf_add(image, sectors, length);
		free(sectors);
	}
}

int ldr_disk_valid(int machine, const struct ldr_buf *image)
{
	if (machine == MAC)
		return mac_disk_valid(image->p, image->len);
	if (machine == ATARI_ST)
		return st_disk_valid(image->p, image->len);
	return amiga_disk_valid(image->p, image->len);
}

type8 *ldr_disk_read(int machine, const struct ldr_buf *image, const char *name,
	type32 *length)
{
	if (machine == MAC)
		return mac_disk_read(image->p, image->len, name, length);
	if (machine == ATARI_ST)
		return st_disk_read(image->p, image->len, name, length);
	return amiga_disk_read(image->p, image->len, name, length);
}

int ldr_disk_list(int machine, const struct ldr_buf *image, const char *path,
	ldr_disk_visitor visit, void *context)
{
	if (machine == MAC)
		return 0;
	if (machine == ATARI_ST)
		return st_disk_list(image->p, image->len, path, visit, context);
	return amiga_disk_list(image->p, image->len, path, visit, context);
}

void ldr_set_game(struct ms_loaded_game *game, struct ldr_buf *mag, struct ldr_buf *gfx,
	int have_gfx, const char *title, const char *ifid)
{
	game->mag = mag->p;
	game->mag_size = mag->len;
	if (have_gfx)
	{
		game->gfx = gfx->p;
		game->gfx_size = gfx->len;
	}
	else if (gfx)
		ldr_buf_free(gfx);
	game->title = title;
	game->ifid = ifid;
}

void ldr_set_error(char *err, size_t err_size, const char *fmt, ...)
{
	va_list ap;

	if (!err || !err_size)
		return;
	va_start(ap, fmt);
	vsnprintf(err, err_size, fmt, ap);
	va_end(ap);
}

int ldr_report_identity(char *ifid, size_t ifid_size, char *game_path,
	size_t game_path_size, const char **title, const char *game_ifid,
	const char *game_title, const char *path)
{
	snprintf(ifid, ifid_size, "%s", game_ifid);
	if (path)
		snprintf(game_path, game_path_size, "%s", path);
	if (title)
		*title = game_title;
	return strlen(game_ifid) < ifid_size &&
		strlen(path ? path : game_path) < game_path_size;
}

const char *ldr_base_name(const char *path)
{
	const char *s = strrchr(path, '/');

	return s ? s + 1 : path;
}

char *ldr_folder_of(const char *path, int *is_dir)
{
	struct stat st;
	const char *base = ldr_base_name(path);
	char *dir;

	if (stat(path, &st) != 0)
		return 0;
	if ((*is_dir = S_ISDIR(st.st_mode)))
		return strdup(path);
	if (base == path)
		return strdup(".");
	if (base == path + 1)
		return strdup("/");
	if ((dir = malloc((size_t)(base - path))))
	{
		memcpy(dir, path, (size_t)(base - path - 1));
		dir[base - path - 1] = 0;
	}
	return dir;
}

/* Disk images in a folder */

int ldr_has_extension(const char *path, const char *ext)
{
	size_t n = strlen(path), e = strlen(ext), i;

	if (n <= e + 1 || path[n - e - 1] != '.')
		return 0;
	for (i = 0; i < e; i++)
		if (tolower((unsigned char)path[n - e + i]) != ext[i])
			return 0;
	return 1;
}

char *ldr_join_path(const char *dir, const char *name)
{
	size_t len = strlen(dir) + strlen(name) + 2;
	char *path = malloc(len);

	if (path)
		snprintf(path, len, "%s/%s", dir, name);
	return path;
}

char *ldr_find_file(const char *dir,
	int (*match)(const char *name, const void *context), const void *context)
{
	DIR *d;
	struct dirent *e;
	char *path = 0;

	if (!(d = opendir(dir)))
		return 0;
	while ((e = readdir(d)))
		if (match(e->d_name, context))
		{
			path = ldr_join_path(dir, e->d_name);
			break;
		}
	closedir(d);
	return path;
}

static int compare_names(const void *a, const void *b)
{
	return strcasecmp(*(char *const *)a, *(char *const *)b);
}

size_t ldr_list_files(const char *dir, const char *ext, char ***list)
{
	DIR *d = opendir(dir);
	struct dirent *e;
	size_t count = 0, cap = 0;

	*list = 0;
	if (!d)
		return 0;
	while ((e = readdir(d)))
	{
		char *path;

		if (!ldr_has_extension(e->d_name, ext))
			continue;
		if (count == cap)
		{
			char **grown = realloc(*list, (cap = cap ? 2 * cap : 16) * sizeof(char *));

			if (!grown)
				break;
			*list = grown;
		}
		if (!(path = ldr_join_path(dir, e->d_name)))
			break;
		(*list)[count++] = path;
	}
	closedir(d);
	if (count)
		qsort(*list, count, sizeof(char *), compare_names);
	return count;
}

void ldr_free_list(char **list, size_t count)
{
	size_t i;

	for (i = 0; i < count; i++)
		free(list[i]);
	free(list);
}

/* How well another file's name fits as a further disk of name: 2 for a
   name that differs in one character (PAWN0.D64, PAWN1.D64), else 1. */
static int ldr_name_fit(const char *name, const char *other)
{
	size_t i, n = strlen(name), differ = 0;

	if (strlen(other) != n)
		return 1;
	for (i = 0; i < n; i++)
		differ += tolower((unsigned char)name[i]) != tolower((unsigned char)other[i]);
	return differ == 1 ? 2 : 1;
}

int ldr_read_file(const char *path, long min, long max, struct ldr_buf *b)
{
	FILE *f;
	long size;

	memset(b, 0, sizeof(*b));
	if (!(f = fopen(path, "rb")))
		return 0;
	fseek(f, 0, SEEK_END);
	size = ftell(f);
	fclose(f);
	if (size < min || size > max || !ldr_append_file(b, path) ||
		b->len < (type32)min || b->len > (type32)max)
	{
		ldr_buf_free(b);
		return 0;
	}
	return 1;
}

int ldr_find_disks(const char *path, const struct ldr_disk_search *search, void *ctx)
{
	char *dir, **list = 0, *taken = 0;
	size_t count = 0, i;
	int is_dir, fit, e;

	if (!(dir = ldr_folder_of(path, &is_dir)))
		return 0;
	/* One list, of each extension in turn. */
	for (e = 0; search->extensions[e]; e++)
	{
		char **more = 0, **grown;
		size_t n = ldr_list_files(dir, search->extensions[e], &more);

		if (!n)
			continue;
		if (!(grown = realloc(list, (count + n) * sizeof(*list))))
		{
			ldr_free_list(more, n);
			continue;
		}
		list = grown;
		memcpy(list + count, more, n * sizeof(*list));
		count += n;
		free(more);
	}
	free(dir);

	if (is_dir)
	{
		for (i = 0; i < count && !taken; i++)
			if (search->first(ctx, list[i], 0))
				taken = list[i];
	}
	else if (search->first(ctx, path, 1))
		taken = (char *)path;

	for (fit = 2; fit >= 1 && taken; fit--)
		for (i = 0; i < count && search->more(ctx); i++)
		{
			const char *name = ldr_base_name(taken), *other = ldr_base_name(list[i]);

			if (strcmp(name, other) && ldr_name_fit(name, other) == fit)
				search->other(ctx, list[i]);
		}
	ldr_free_list(list, count);
	return taken != 0;
}

const char *ldr_first_name(const char *a, const char *b)
{
	if (!a || !b)
		return a ? a : b;
	return strcasecmp(ldr_base_name(b), ldr_base_name(a)) < 0 ? b : a;
}

/* Huffman trees */

int ldr_tree_symbol(struct ldr_bit_reader *r, const struct ldr_tree *t)
{
	type32 node = 0;

	for (;;)
	{
		int bit = ldr_next_bit(r), leaf;
		type32 at;
		type8 entry;

		if (bit < 0)
		{
			if (!(t->flags & LDR_TREE_PAD_ONES))
				return -1;
			bit = 1;
		}
		if ((at = 2 * node + (bit == 0)) >= t->size)
			return -1;
		entry = t->nodes[at];
		leaf = (entry & 0x80) != 0;
		if (t->flags & LDR_TREE_BRANCH_HIGH)
			leaf = !leaf;
		if (leaf)
			return entry & 0x7F;
		node = entry & 0x7F;
	}
}

int ldr_tree_triple(struct ldr_bit_reader *r, const struct ldr_tree *t, type8 mask, type8 out[3])
{
	int sym[4], j;

	for (j = 0; j < 4; j++)
		if ((sym[j] = ldr_tree_symbol(r, t)) < 0)
			return 0;
	for (j = 0; j < 3; j++)
		out[j] = (type8)((sym[j] & mask) | ((sym[3] << (2 * j + 2)) & 0xC0));
	return 1;
}

/* Zero runs */

void ldr_zero_runs_add(struct ldr_zero_runs *z, struct ldr_buf *out, type8 byte)
{
	if (z->after_zero)
	{
		ldr_buf_add_zeros(out, byte);
		z->after_zero = 0;
	}
	else if (byte)
		ldr_buf_add(out, &byte, 1);
	else
		z->after_zero = 1;
}

/* Packed game files */

int ldr_unpack(const type8 *in, type32 in_len, struct ldr_buf *out)
{
	struct ldr_bit_reader r;
	struct ldr_tree tree;
	type32 count, i;

	if (in_len >= 2 && ldr_starts_with_lea(in))
	{
		ldr_buf_add(out, in, in_len);
		return !out->failed;
	}
	if (in_len < 3 || in_len < in[0] + 3u)
		return 0;
	/* The last bits may lie past the end of the file. */
	tree.nodes = in + 1;
	tree.size = in[0];
	tree.flags = LDR_TREE_PAD_ONES;
	count = be16(in + 1 + tree.size);
	ldr_bits_at(&r, in + 3 + tree.size, in + in_len);
	for (i = 0; i < count; i++)
	{
		type8 three[3];

		if (!ldr_tree_triple(&r, &tree, 0x3F, three))
			return 0;
		ldr_buf_add(out, three, 3);
	}
	return !out->failed;
}

/* The story file */

void ldr_split_strings(type32 string1_size, type32 string2_size, type32 *string1,
	type32 *string2)
{
	*string1 = string1_size < 0x10000 ? string1_size : 0x10000;
	*string2 = string2_size + (string1_size - *string1);
}

static int hex_digit(char c)
{
	return c <= '9' ? c - '0' : c - 'a' + 10;
}

type32 ldr_find_pattern(const type8 *code, type32 len, const char *pattern)
{
	type32 n = (type32)strlen(pattern) / 2, i, j, found = 0;

	for (i = 1; i + n <= len; i++)
	{
		for (j = 0; j < n; j++)
			if (pattern[2 * j] != '?' &&
				code[i + j] != hex_digit(pattern[2 * j]) * 16 + hex_digit(pattern[2 * j + 1]))
				break;
		if (j < n)
			continue;
		if (found)
			return 0;
		found = i;
	}
	return found;
}

int ldr_mag_code_starts_ok(const struct ldr_buf *mag)
{
	return mag->len >= MS_MAG_HEADER_SIZE + 2 &&
		ldr_starts_with_lea(mag->p + MS_MAG_HEADER_SIZE);
}

/* If pattern (which may be 0) is found once, turns the two bytes at
   offset at from it into a NOP: how the loaders take out the copy
   protection. */
static void ldr_nop_pattern(type8 *code, type32 len, const char *pattern, type32 at)
{
	type32 found;

	if (pattern && (found = ldr_find_pattern(code, len, pattern)))
	{
		code[found + at] = 0x4E; /* NOP */
		code[found + at + 1] = 0x71;
	}
}

void ldr_finish_mag(struct ldr_buf *mag, struct ms_mag_header *h, const char *undo_pc,
	const char *protection, type32 protection_at)
{
	type8 *code = mag->p + MS_MAG_HEADER_SIZE;
	type32 found;

	if (undo_pc && (found = ldr_find_pattern(code, h->code, undo_pc)))
		h->undo_pc = found + MS_MAG_HEADER_SIZE;
	ms_put_mag_header(mag->p, h);
	ldr_nop_pattern(code, h->code, protection, protection_at);
}

int ldr_apply_patch(type8 *p, type32 len, const struct ldr_patch *patch)
{
	if (!patch->count || patch->at + patch->count > len ||
		(!patch->unchecked && memcmp(p + patch->at, patch->old, patch->count)))
		return 0;
	memcpy(p + patch->at, patch->new, patch->count);
	return 1;
}

void ldr_error_damaged(char *err, size_t err_size, const struct ldr_buf *mag,
	const char *title)
{
	ldr_set_error(err, err_size, mag->failed ? "Out of memory" :
		"The disk image of %s is damaged", title);
}

void ldr_error_other_disk(char *err, size_t err_size, const char *title)
{
	ldr_set_error(err, err_size, "Can't find the other disk of %s. Both disk images "
		"must be in the same folder", title);
}

void ldr_descramble(const type8 *in, type8 *out, type32 size, type32 number)
{
	type32 pivot = number % 8, i;

	for (i = 0; i < size; i++)
		out[i] = in[size - 1 - i];
	for (i = 0; i < pivot; i++)
		out[i] ^= out[pivot];
	for (i = pivot + 1; i < size; i++)
		out[i] ^= out[i - (1 + pivot)];
}
