/* SPDX-License-Identifier: GPL-3.0-only */

/* The iPod's playlists, read through the firmware's library model. library.c
 * is ARM (see the Makefile), so call only these functions from it. */

#ifndef PLAYLIST_SHORTCUTS_LIBRARY_H
#define PLAYLIST_SHORTCUTS_LIBRARY_H
#include <stdint.h>

#define NAME_BYTES 64

struct playlist {
    uint64_t id; /* iTunes persistent id, stable across syncs */
    char name[NAME_BYTES];
};

/* Fills `out` with up to `capacity` playlists, the library itself left out,
 * in the order the iPod keeps them. Returns how many. */
uint32_t library_read(struct playlist *out, uint32_t capacity);

/* The current name of playlist `id` into `name` (NAME_BYTES); 1 when found. */
int library_name(uint64_t id, char *name);

/* Opens playlist `id` as the stock song list, pushed above `controller`
 * (ctx->controller of a menu row) with `title`. 1 when pushed, 0 when the
 * playlist is gone or the screen could not be made. */
int library_open(uint64_t id, const char *title, void *controller);

#endif
