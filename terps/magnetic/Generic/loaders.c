/*
 * loaders.c -- the entry points of loaders.h, and what the loaders share.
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

static const struct ms_loader *const loaders[] = {
	&ms_loader_mw,
	&ms_loader_mw_amiga,
	&ms_loader_amiga,
	&ms_loader_msdos,
	&ms_loader_c64, &ms_loader_cpc, &ms_loader_atari8, &ms_loader_apple2, &ms_loader_archimedes,
};
#define LOADER_COUNT (sizeof(loaders) / sizeof(loaders[0]))

int ms_original_name_matches(const char *path)
{
	size_t i;

	for (i = 0; i < LOADER_COUNT; i++)
		if (loaders[i]->name_matches(path))
			return 1;
	return 0;
}

int ms_load_original(const char *path, struct ms_loaded_game *game,
	char *err, size_t err_size)
{
	size_t i;

	for (i = 0; i < LOADER_COUNT; i++)
	{
		int result;

		memset(game, 0, sizeof(*game));
		if ((result = loaders[i]->load(path, game, err, err_size)) >= 0)
			return result;
	}
	ldr_set_error(err, err_size, "No Magnetic Scrolls game found at %s", path);
	return 0;
}

int ms_identify_original(const char *path, char *ifid, size_t ifid_size,
	char *game_path, size_t game_path_size, const char **title)
{
	size_t i;

	for (i = 0; i < LOADER_COUNT; i++)
	{
		int result = loaders[i]->identify(path, ifid, ifid_size, game_path,
			game_path_size, title);

		if (result >= 0)
			return result;
	}
	return 0;
}

void ms_free_loaded_game(struct ms_loaded_game *game)
{
	free(game->mag);
	free(game->gfx);
	free(game->hnt);
	free(game->snd);
	free(game->hot);
	free(game->map);
	free(game->title_rgb);
	free(game->music_disk);
	memset(game, 0, sizeof(*game));
}

/* Map */

const type8 *ms_map_table(const type8 *map, type32 map_size, const char *name,
	type32 *length)
{
	type32 pos = 0;

	while (map && map_size - pos >= 12)
	{
		type32 len = (type32)map[pos + 8] << 24 | (type32)map[pos + 9] << 16 |
			(type32)map[pos + 10] << 8 | map[pos + 11];

		if (len > map_size - pos - 12)
			break;
		if (!strncmp((const char *)map + pos, name, 8))
		{
			*length = len;
			return map + pos + 12;
		}
		pos += 12 + len;
	}
	*length = 0;
	return 0;
}

/* Hotspots */

static type32 hot_le16(const type8 *p)
{
	return p[0] | (type32)p[1] << 8;
}

int ms_hotspot_at(const type8 *hot, type32 hot_size, const char *picture,
	int x, int y, char *name, size_t name_size)
{
	type32 pos = 0, len = 0, p;
	const type8 *t = 0;
	long best = -1;

	while (hot && hot_size - pos >= 12)
	{
		len = (type32)hot[pos + 8] << 24 | (type32)hot[pos + 9] << 16 |
			(type32)hot[pos + 10] << 8 | hot[pos + 11];
		if (len > hot_size - pos - 12)
			return 0;
		if (!strncmp((const char *)hot + pos, picture, 8))
		{
			t = hot + pos + 12;
			break;
		}
		pos += 12 + len;
	}
	if (!t || !name_size)
		return 0;

	for (p = 0; len - p >= 2; )
	{
		type32 nlen = hot_le16(t + p), priority, count, i;
		const type8 *nm = t + p + 2;

		if (!nlen || nlen > len - p - 2 || len - p - 2 - nlen < 6)
			break;
		p += 2 + nlen;
		priority = hot_le16(t + p);
		count = hot_le16(t + p + 4);
		p += 6;
		if (count > (len - p) / 8)
			break;
		for (i = 0; i < count; i++, p += 8)
		{
			int x1 = (short)hot_le16(t + p), y1 = (short)hot_le16(t + p + 2);
			int x2 = (short)hot_le16(t + p + 4), y2 = (short)hot_le16(t + p + 6);

			if (x >= x1 && x < x2 && y >= y1 && y < y2 && (long)priority > best)
			{
				size_t n = nlen < name_size - 1 ? nlen : name_size - 1;

				memcpy(name, nm, n);
				name[n] = 0;
				best = (long)priority;
			}
		}
	}
	return best >= 0;
}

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
	else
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

/* Writing MaPi pictures. The pixels, each XORed with the one above, are
   a stream of symbols: 0-15 sets the colour and draws a pixel, 16 + n
   draws n more pixels in that colour. They are coded with a tree: node
   numbers below 0x80 are branches (on 1 and on 0), others are leaves. */

#define RUN_MIN 2
#define RUN_MAX 0x6F
#define SYMBOLS 0x80

struct bit_writer
{
	struct ldr_buf *out;
	type8 byte, bits;
};

static void put_bit(struct bit_writer *w, int bit)
{
	w->byte = (type8)((w->byte << 1) | (bit != 0));
	if (++w->bits == 8)
	{
		ldr_buf_add(w->out, &w->byte, 1);
		w->byte = w->bits = 0;
	}
}

struct code_tree
{
	type32 weight[2 * SYMBOLS];
	type16 parent[2 * SYMBOLS]; /* leaves 0..SYMBOLS-1, then branches */
	type8 side[2 * SYMBOLS];    /* 1 if reached on a 1 bit */
	type8 table[2 * SYMBOLS];
	type32 branches;
};

/* Builds a Huffman tree from the symbol counts in weight[0..SYMBOLS-1]. */
static void build_tree(struct code_tree *t)
{
	type8 live[2 * SYMBOLS];
	type32 i, used = 0;

	memset(live, 0, sizeof(live));
	for (i = 0; i < SYMBOLS; i++)
		used += live[i] = t->weight[i] != 0;
	/* The tree needs two leaves at least. */
	for (i = 0; used < 2 && i < SYMBOLS; i++)
		if (!live[i])
			live[i] = 1, used++;

	t->branches = 0;
	while (used > 1)
	{
		type32 pick[2] = {0, 0}, branch = SYMBOLS + t->branches, j;

		for (j = 0; j < 2; j++)
		{
			int found = 0;

			for (i = 0; i < branch; i++)
				if (live[i] && (!found || t->weight[i] < t->weight[pick[j]]))
					pick[j] = i, found = 1;
			live[pick[j]] = 0;
			t->parent[pick[j]] = (type16)branch;
			t->side[pick[j]] = (type8)(j == 0);
			t->table[2 * t->branches + j] = (type8)
				(pick[j] < SYMBOLS ? 0x80 | pick[j] : pick[j] - SYMBOLS);
		}
		t->weight[branch] = t->weight[pick[0]] + t->weight[pick[1]];
		live[branch] = 1;
		t->branches++;
		used--;
	}
}

static void put_symbol(struct bit_writer *w, const struct code_tree *t, type32 sym)
{
	type8 bits[SYMBOLS];
	type32 n = 0, node = sym, root = SYMBOLS + t->branches - 1;

	while (node != root)
	{
		bits[n++] = t->side[node];
		node = t->parent[node];
	}
	while (n)
		put_bit(w, bits[--n]);
}

/* Calls emit for every symbol of the picture. */
static void each_symbol(const struct ldr_picture *pic,
	void (*emit)(void *ctx, type32 sym), void *ctx)
{
	type32 total = pic->width * pic->height, i = 0;

	while (i < total)
	{
		type32 run = 0, j;
		type8 colour = 0;

		for (j = i; j < total; j++, run++)
		{
			type8 c = pic->pixels[j] ^ (j >= pic->width ? pic->pixels[j - pic->width] : 0);

			if (run && c != colour)
				break;
			colour = c;
		}
		emit(ctx, colour);
		i += run--;
		while (run)
		{
			type32 n = run > RUN_MAX ? RUN_MAX : run;

			/* A run too short for a symbol of its own draws the colour again. */
			if (n < RUN_MIN)
				emit(ctx, colour);
			else
				emit(ctx, 0x10 + n);
			run -= n;
		}
	}
}

static void count_symbol(void *ctx, type32 sym)
{
	((struct code_tree *)ctx)->weight[sym]++;
}

struct emit_ctx
{
	struct bit_writer w;
	const struct code_tree *tree;
};

static void write_symbol(void *ctx, type32 sym)
{
	struct emit_ctx *e = ctx;

	put_symbol(&e->w, e->tree, sym);
}

/* Appends a picture as a MaPi record: left edge at 2, right edge at 4,
   height at 6, the palette at 0x1C, the number of the tree's root at 0x3C,
   the tree at 0x42, then the bit stream. */
void ldr_add_mapi_picture(struct ldr_buf *out, const struct ldr_picture *pic)
{
	struct code_tree *tree = calloc(1, sizeof(*tree));
	struct emit_ctx e;
	type32 i;

	if (!tree)
	{
		out->failed = 1;
		return;
	}
	each_symbol(pic, count_symbol, tree);
	build_tree(tree);

	ldr_buf_add_be16(out, 0);
	ldr_buf_add_be16(out, 0);
	ldr_buf_add_be16(out, pic->width);
	ldr_buf_add_be16(out, pic->height);
	ldr_buf_add_zeros(out, 0x1C - 8);
	for (i = 0; i < 16; i++)
		ldr_buf_add_be16(out, pic->palette[i]);
	ldr_buf_add_be16(out, tree->branches - 1);
	ldr_buf_add_zeros(out, 0x42 - 0x3E);
	ldr_buf_add(out, tree->table, 2 * tree->branches);

	e.w.out = out;
	e.w.byte = e.w.bits = 0;
	e.tree = tree;
	each_symbol(pic, write_symbol, &e);
	while (e.w.bits)
		put_bit(&e.w, 0);
	/* The emulator looks one byte ahead. */
	ldr_buf_add_zeros(out, 1);
	free(tree);
}

void ldr_add_mapi_blank(struct ldr_buf *out)
{
	struct ldr_picture pic;
	type8 pixel = 1;

	memset(&pic, 0, sizeof(pic));
	pic.width = pic.height = 1;
	pic.pixels = &pixel;
	ldr_add_mapi_picture(out, &pic);
}

void ldr_add_mapi_line_palettes(struct ldr_buf *out, const type8 *palettes,
	type32 height)
{
	ldr_buf_add(out, palettes, 32 * height);
	ldr_buf_add(out, "LPal", 4);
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
		size_t n = strlen(dir) + strlen(e->d_name) + 2;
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
		if (!(path = malloc(n)))
			break;
		snprintf(path, n, "%s/%s", dir, e->d_name);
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

int ldr_name_fit(const char *name, const char *other)
{
	size_t i, n = strlen(name), differ = 0;

	if (strlen(other) != n)
		return 1;
	for (i = 0; i < n; i++)
		differ += tolower((unsigned char)name[i]) != tolower((unsigned char)other[i]);
	return differ == 1 ? 2 : 1;
}

/* Packed game files */

int ldr_unpack(const type8 *in, type32 in_len, struct ldr_buf *out)
{
	struct ldr_bit_reader r;
	const type8 *table = in + 1;
	type32 table_size, count, i, j;

	if (in_len >= 2 && in[0] == 0x49 && in[1] == 0xFA)
	{
		ldr_buf_add(out, in, in_len);
		return !out->failed;
	}
	if (in_len < 3 || in_len < (table_size = in[0]) + 3)
		return 0;
	count = be16(in + 1 + table_size);
	r.p = in + 3 + table_size;
	r.end = in + in_len;
	r.mask = 0;
	r.byte = 0;
	for (i = 0; i < count; i++)
	{
		type8 sym[4];

		for (j = 0; j < 4; j++)
		{
			type32 node = 0;

			while (node < 0x80)
			{
				int bit = ldr_next_bit(&r);

				/* The last bits may lie past the end of the file. */
				node = 2 * node + (bit == 0);
				if (node >= table_size)
					return 0;
				node = table[node];
			}
			sym[j] = (type8)(node & 0x3F);
		}
		for (j = 0; j < 3; j++)
			sym[j] |= (type8)((sym[3] << (2 * j + 2)) & 0xC0);
		ldr_buf_add(out, sym, 3);
	}
	return !out->failed;
}

/* The story file */

void ldr_put_mag_header(type8 *p, const struct ldr_mag_header *h)
{
	memset(p, 0, 42);
	put_be32(p + 0, 0x4D615363); /* MaSc */
	put_be32(p + 4, h->total);
	put_be32(p + 8, 42);
	p[13] = h->version;
	put_be32(p + 14, h->code);
	put_be32(p + 18, h->string1);
	put_be32(p + 22, h->string2);
	put_be32(p + 26, h->dict);
	put_be32(p + 30, h->decode);
	put_be32(p + 34, h->undo_size);
	put_be32(p + 38, h->undo_pc);
}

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

void ldr_nop_pattern(type8 *code, type32 len, const char *pattern, type32 at)
{
	type32 found;

	if (pattern && (found = ldr_find_pattern(code, len, pattern)))
	{
		code[found + at] = 0x4E; /* NOP */
		code[found + at + 1] = 0x71;
	}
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
