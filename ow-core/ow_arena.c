/* SPDX-License-Identifier: MIT */
#include "ow_arena.h"

void ow_arena_init(OwArena *a, void *mem, size_t size)
{
    a->base = a->p = (uint8_t *)mem;
    a->end = a->base + size;
}

void *ow_arena_take(OwArena *a, size_t size, size_t align)
{
    size_t pad = align ? (align - ((uintptr_t)a->p % align)) % align : 0;
    uint8_t *r;
    if (pad > (size_t)(a->end - a->p) || size > (size_t)(a->end - a->p) - pad) return NULL;
    r = a->p + pad;
    a->p = r + size;
    return r;
}

size_t ow_arena_used(const OwArena *a) { return (size_t)(a->p - a->base); }
