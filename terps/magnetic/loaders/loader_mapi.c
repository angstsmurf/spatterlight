/*
 * loader_mapi.c -- writing MaPi picture files, the format the emulator
 * reads the pictures of the games before Magnetic Windows from.
 */

#include <stdlib.h>
#include <string.h>

#include "loader_internal.h"

void ldr_mapi_begin(struct ldr_buf *out)
{
	ldr_buf_add(out, "MaPi", 4);
	ldr_buf_add_zeros(out, 4 + 4 * (LDR_MAPI_SLOTS + 1));
}

void ldr_mapi_slot(struct ldr_buf *out, type32 slot)
{
	if (!out->failed)
		put_be32(out->p + 8 + 4 * slot, out->len);
}

int ldr_mapi_end(struct ldr_buf *out, type32 pictures)
{
	if (out->failed || !pictures)
		return 0;
	put_be32(out->p + 4, out->len);
	return 1;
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

static type32 channel_level(type32 c, type32 max)
{
	return (c * 7 + max / 2) / max;
}

type16 ldr_palette_entry(type32 red, type32 green, type32 blue, type32 max)
{
	return (type16)(channel_level(red, max) << 8 |
		channel_level(green, max) << 4 | channel_level(blue, max));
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

int ldr_build_mapi(struct ldr_buf *out, ldr_slot_decoder decode, void *context)
{
	type32 slot, pictures = 0;

	ldr_mapi_begin(out);
	for (slot = 0; slot < LDR_MAPI_SLOTS && !out->failed; slot++)
	{
		struct ldr_picture pic;

		ldr_mapi_slot(out, slot);
		if (decode(context, slot, &pic))
		{
			ldr_add_mapi_picture(out, &pic);
			free(pic.pixels);
			pictures++;
		}
		else
			ldr_add_mapi_blank(out);
	}
	return ldr_mapi_end(out, pictures);
}

void ldr_add_mapi_line_palettes(struct ldr_buf *out, const type8 *palettes,
	type32 height)
{
	ldr_buf_add(out, palettes, 32 * height);
	ldr_buf_add(out, "LPal", 4);
}
