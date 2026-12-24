/*
 * emu_stream.c -- the streams a game is read from: files or blocks of memory.
 *
 * See emu.c for the authors and the licence:
 * Copyright (C) 1997-2023  Niclas Karlsson
 *
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 *
 *     This program is distributed in the hope that it will be useful,
 *     but WITHOUT ANY WARRANTY; without even the implied warranty of
 *     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *     GNU General Public License for more details.
 *
 *     You should have received a copy of the GNU General Public License
 *     along with this program; if not, write to the Free Software
 *     Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA 02111, USA.
 */

#include "emu_internal.h"

type8 stream_is_open(const struct ms_stream *s)
{
	return (type8)(s->fp != 0 || s->mem != 0);
}

type8 stream_open_file(struct ms_stream *s, const char *name)
{
	memset(s, 0, sizeof(*s));
	if (name)
		s->fp = fopen((const char *)name, "rb");
	return stream_is_open(s);
}

/* Wrap a memory block. With copy set, the stream keeps its own copy, so the
   caller's buffer need not outlive the call. */
type8 stream_open_mem(struct ms_stream *s, const type8 *data, type32 size, type8 copy)
{
	memset(s, 0, sizeof(*s));
	if (!data || !size)
		return 0;
	if (copy)
	{
		if (!(s->mem = malloc(size)))
			return 0;
		memcpy(s->mem, data, size);
		s->owned = 1;
	}
	else
		s->mem = (type8 *)data;
	s->size = size;
	return 1;
}

void stream_close(struct ms_stream *s)
{
	if (s->fp)
		fclose(s->fp);
	if (s->mem && s->owned)
		free(s->mem);
	memset(s, 0, sizeof(*s));
}

/* Returns the number of bytes read, like fread(buf, 1, n, fp). */
type32 stream_read(struct ms_stream *s, void *buf, type32 n)
{
	if (s->fp)
		return (type32)fread(buf, 1, n, s->fp);
	if (!s->mem || s->pos >= s->size)
		return 0;
	if (n > s->size - s->pos)
		n = s->size - s->pos;
	memcpy(buf, s->mem + s->pos, n);
	s->pos += n;
	return n;
}

/* Returns 0 on success, like fseek(fp, offset, SEEK_SET). */
int stream_seek(struct ms_stream *s, type32 offset)
{
	if (s->fp)
		return fseek(s->fp, offset, SEEK_SET);
	if (!s->mem || offset > s->size)
		return -1;
	s->pos = offset;
	return 0;
}
