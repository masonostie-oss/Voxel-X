/* ow-core arena: hands out pieces of one block of memory, never frees them one by one.
 * A game asks the platform for one block at start, so running out shows up once, at start.
 * SPDX-License-Identifier: MIT */
#ifndef OW_ARENA_H
#define OW_ARENA_H
#include <stddef.h>
#include <stdint.h>

typedef struct { uint8_t *base, *p, *end; } OwArena;
void   ow_arena_init(OwArena *a, void *mem, size_t size);
void  *ow_arena_take(OwArena *a, size_t size, size_t align);   /* NULL when it does not fit */
size_t ow_arena_used(const OwArena *a);
#endif
