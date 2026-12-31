/* 1.6.1: packed sections and the pool of pages they are kept in. A section with one kind of block holds no array,
 * up to 16 kinds hold 4 bits a block, up to 256 kinds 8 bits, and more the ids themselves; light is one value or a
 * page. What a section reads back is exactly what was put in, so the game plays the same as with plain arrays.
 * SPDX-License-Identifier: MIT */
#include "core.h"
#include <string.h>

#define HALF (SEC_PAGE / 2)
enum { PG_FREE, PG_WHOLE, PG_SPLIT };
#define PG_A 4                                     /* in a split page's state: the first half used */
#define PG_B 8                                     /* the second */

/* ---- the pool ---- */

size_t sec_pool_size(int pages) { return (size_t)pages * SEC_PAGE + (size_t)pages; }

void sec_pool_init(SecPool *p, void *mem, int pages)
{
    p->mem = (uint8_t *)mem;
    p->state = p->mem + (size_t)pages * SEC_PAGE;
    p->n = pages;
    p->used = p->cursor = p->low = 0;
    p->nfree = pages;
    memset(p->state, PG_FREE, (size_t)pages);
}

/* the cursor goes round, so a page freed behind it waits its turn and the search seldom walks far */
static void *page_take(World *w)
{
    SecPool *p = &w->pool;
    int i, k;
    for (k = 0; k < p->n; k++) {
        i = p->cursor + k;
        if (i >= p->n) i -= p->n;
        if (p->state[i] == PG_FREE) {
            p->state[i] = PG_WHOLE;
            p->cursor = i + 1 < p->n ? i + 1 : 0;
            p->used += 2;
            p->nfree--;
            return p->mem + (size_t)i * SEC_PAGE;
        }
    }
    p->low++;
    return NULL;
}

/* a half page: the other half of a split page if one is free, else a page split in two */
static void *half_take(World *w)
{
    SecPool *p = &w->pool;
    int i, k;
    uint8_t *pg;
    for (k = 0; k < p->n; k++) {
        i = p->cursor + k;
        if (i >= p->n) i -= p->n;
        if ((p->state[i] & 3) != PG_SPLIT || (p->state[i] & (PG_A | PG_B)) == (PG_A | PG_B)) continue;
        p->used++;
        if (!(p->state[i] & PG_A)) { p->state[i] |= PG_A; return p->mem + (size_t)i * SEC_PAGE; }
        p->state[i] |= PG_B;
        return p->mem + (size_t)i * SEC_PAGE + HALF;
    }
    pg = (uint8_t *)page_take(w);
    if (!pg) return NULL;
    i = (int)((pg - p->mem) / SEC_PAGE);
    p->state[i] = PG_SPLIT | PG_A;
    p->used--;                                      /* page_take counted two halves */
    return pg;
}

static void give_back(World *w, void *at)
{
    SecPool *p = &w->pool;
    size_t off;
    int i;
    if (!at) return;
    off = (size_t)((uint8_t *)at - p->mem);
    i = (int)(off / SEC_PAGE);
    if (p->state[i] == PG_WHOLE) { p->state[i] = PG_FREE; p->used -= 2; p->nfree++; return; }
    p->state[i] &= (uint8_t)~(off % SEC_PAGE ? PG_B : PG_A);
    p->used--;
    if (!(p->state[i] & (PG_A | PG_B))) { p->state[i] = PG_FREE; p->nfree++; }
}

int sec_pool_used(const World *w) { return w->pool.used; }   /* in half pages */

/* ---- blocks ---- */

static void blocks_free(World *w, Section *s)
{
    if (s->bpb == 4) give_back(w, s->bits);
    else if (s->bpb == 8) { give_back(w, s->bits); give_back(w, s->pal); }
    else if (s->bpb == 16) { give_back(w, s->wide[0]); give_back(w, s->wide[1]); }
    s->bits = NULL; s->pal = NULL; s->wide[0] = s->wide[1] = NULL;
    s->bpb = 0; s->pal_n = 1; s->one = B_AIR; s->pal16[0] = B_AIR;
}

/* the section's blocks written again with room for kinds, b being what it holds (each cell's id) */
static int blocks_store(World *w, Section *s, const bid_t *b, int kinds, const uint16_t *list)
{
    int i;
    if (kinds <= 1) { s->bpb = 0; s->one = b[0]; s->pal_n = 1; s->pal16[0] = b[0]; return 1; }
    if (kinds <= 16) {
        uint8_t *bits = (uint8_t *)half_take(w);
        if (!bits) return 0;
        memcpy(s->pal16, list, (size_t)kinds * sizeof(uint16_t));
        for (i = 0; i < SEC_CELLS; i += 2) {
            int a, c;
            for (a = 0; s->pal16[a] != b[i]; a++) ;
            for (c = 0; s->pal16[c] != b[i + 1]; c++) ;
            bits[i >> 1] = (uint8_t)(a | c << 4);
        }
        s->bits = bits; s->bpb = 4; s->pal_n = (uint16_t)kinds;
        return 1;
    }
    if (kinds <= 256) {
        uint8_t *bits = (uint8_t *)page_take(w);
        uint16_t *pal = bits ? (uint16_t *)half_take(w) : NULL;
        static uint8_t at[STATE_MAX];               /* where each id is in the list, while it is written */
        if (!pal) { give_back(w, bits); return 0; }
        memcpy(pal, list, (size_t)kinds * sizeof(uint16_t));
        for (i = 0; i < kinds; i++) at[list[i]] = (uint8_t)i;
        for (i = 0; i < SEC_CELLS; i++) bits[i] = at[b[i]];
        s->bits = bits; s->pal = pal; s->bpb = 8; s->pal_n = (uint16_t)kinds;
        return 1;
    }
    s->wide[0] = (uint16_t *)page_take(w);
    s->wide[1] = s->wide[0] ? (uint16_t *)page_take(w) : NULL;
    if (!s->wide[1]) { give_back(w, s->wide[0]); s->wide[0] = NULL; return 0; }
    memcpy(s->wide[0], b, SEC_PAGE);
    memcpy(s->wide[1], b + 2048, SEC_PAGE);
    s->bpb = 16; s->pal_n = (uint16_t)(kinds > 65535 ? 65535 : kinds);
    return 1;
}

/* the kinds in b, in the order they first turn up, up to most (then most + 1 is returned) */
static int kinds_of(const bid_t *b, uint16_t *list, int most)
{
    static uint8_t seen[STATE_MAX];
    int n = 0, i;
    for (i = 0; i < SEC_CELLS; i++) {
        bid_t id = b[i];
        if (seen[id]) continue;
        if (n == most) { n++; break; }
        seen[id] = 1;
        list[n++] = id;
    }
    for (i = 0; i < n && i < most; i++) seen[list[i]] = 0;
    return n;
}

/* 1.9: every cell of a section's array the one block, a word (two cells) a store: the DSi's slow writes to memory made
 * the cell-by-cell loop the dearest part of a new column's light */
static void cells_fill(bid_t out[SEC_CELLS], bid_t id)
{
    uint32_t *o = (uint32_t *)(void *)out, v = (uint32_t)id | (uint32_t)id << 16;
    int k;
    for (k = 0; k < SEC_CELLS / 2; k += 8) { o[k] = v; o[k + 1] = v; o[k + 2] = v; o[k + 3] = v; o[k + 4] = v; o[k + 5] = v; o[k + 6] = v; o[k + 7] = v; }
}

void sec_unpack(const Section *s, bid_t out[SEC_CELLS])
{
    int i;
    switch (s->bpb) {
    case 0: cells_fill(out, s->one); break;
    case 4: {                                       /* 1.9: two cells a store, from a table of every byte's pair */
        static uint32_t pair[256];
        uint32_t *o = (uint32_t *)(void *)out;
        for (i = 0; i < 256; i++) pair[i] = (uint32_t)s->pal16[i & 15] | (uint32_t)s->pal16[i >> 4] << 16;
        for (i = 0; i < SEC_CELLS / 2; i += 4) {
            o[i] = pair[s->bits[i]]; o[i + 1] = pair[s->bits[i + 1]]; o[i + 2] = pair[s->bits[i + 2]]; o[i + 3] = pair[s->bits[i + 3]];
        }
        break;
    }
    case 8: {                                       /* 1.9: two cells a store */
        uint32_t *o = (uint32_t *)(void *)out;
        const uint16_t *pal = s->pal;
        for (i = 0; i < SEC_CELLS / 2; i += 2) {
            o[i] = (uint32_t)pal[s->bits[2 * i]] | (uint32_t)pal[s->bits[2 * i + 1]] << 16;
            o[i + 1] = (uint32_t)pal[s->bits[2 * i + 2]] | (uint32_t)pal[s->bits[2 * i + 3]] << 16;
        }
        break;
    }
    default:
        memcpy(out, s->wide[0], SEC_PAGE);
        memcpy(out + 2048, s->wide[1], SEC_PAGE);
    }
}

/* if the pool can't hold the packed form, the section is left as air. The pool is sized so that this can't happen
 * (see world_mem_size); World.pool.low counts it if it ever does */
/* 1.9: one kind of block all through (open sky, deep stone): kept as that one, with no array and nothing to read */
void sec_one(World *w, Section *s, bid_t id)
{
    blocks_free(w, s);
    s->one = id; s->pal16[0] = id;
    s->nonair = (uint16_t)(id != B_AIR ? SEC_CELLS : 0);
}

void sec_pack(World *w, Section *s, const bid_t b[SEC_CELLS])
{
    static uint16_t list[257];
    int kinds, n = 0, i;
    {                                               /* 1.9: half a new column's sections are one kind all through */
        const uint32_t *q = (const uint32_t *)(const void *)b;
        uint32_t v = q[0];
        if ((v >> 16) == (v & 0xFFFF)) {
            for (i = 1; i < SEC_CELLS / 2 && q[i] == v; i++) { }
            if (i == SEC_CELLS / 2) { sec_one(w, s, b[0]); return; }
        }
    }
    kinds = kinds_of(b, list, 256);
    blocks_free(w, s);
    if (!blocks_store(w, s, b, kinds, list)) { blocks_free(w, s); s->nonair = 0; return; }
    for (i = 0; i < SEC_CELLS; i += 4) n += (b[i] != B_AIR) + (b[i + 1] != B_AIR) + (b[i + 2] != B_AIR) + (b[i + 3] != B_AIR);
    s->nonair = (uint16_t)n;
}

int sec_set(World *w, Section *s, int i, bid_t id)
{
    bid_t was = sec_get(s, i);
    int k;
    if (was == id) return 0;
    switch (s->bpb) {
    case 4:
        for (k = 0; k < s->pal_n && s->pal16[k] != id; k++) ;
        if (k < 16) {
            if (k == s->pal_n) s->pal16[s->pal_n++] = id;
            s->bits[i >> 1] = (uint8_t)((i & 1) ? (s->bits[i >> 1] & 0x0F) | k << 4 : (s->bits[i >> 1] & 0xF0) | k);
            goto done;
        }
        break;
    case 8:
        for (k = 0; k < s->pal_n && s->pal[k] != id; k++) ;
        if (k < 256) {
            if (k == s->pal_n) s->pal[s->pal_n++] = id;
            s->bits[i] = (uint8_t)k;
            goto done;
        }
        break;
    case 16: s->wide[i >> 11][i & 2047] = id; goto done;
    default: break;
    }
    {                                               /* no room in the list: the section one size up */
        static bid_t b[SEC_CELLS];
        static uint16_t list[257];
        int kinds, nonair = s->nonair;
        sec_unpack(s, b);
        b[i] = id;
        kinds = kinds_of(b, list, 256);
        blocks_free(w, s);
        if (!blocks_store(w, s, b, kinds, list)) {  /* out of pages: kept as it was before the change */
            b[i] = was;
            kinds = kinds_of(b, list, 256);
            blocks_store(w, s, b, kinds, list);
            s->nonair = (uint16_t)nonair;
            return 0;
        }
        s->nonair = (uint16_t)nonair;
    }
done:
    s->nonair = (uint16_t)(s->nonair + (id != B_AIR) - (was != B_AIR));
    return 1;
}

/* ---- light ---- */

uint8_t *sec_light_mut(World *w, Section *s)
{
    if (!s->light) {
        s->light = (uint8_t *)page_take(w);
        if (!s->light) {                            /* out of pages: a page of the world's own, so light still works */
            static uint8_t spare[SEC_CELLS];
            memset(spare, s->light_one, SEC_CELLS);
            return spare;
        }
        memset(s->light, s->light_one, SEC_CELLS);
    }
    return s->light;
}

void sec_light_unpack(const Section *s, uint8_t out[SEC_CELLS])
{
    if (s->light) memcpy(out, s->light, SEC_CELLS); else memset(out, s->light_one, SEC_CELLS);
}

void sec_light_fill(World *w, Section *s, uint8_t v)
{
    give_back(w, s->light);
    s->light = NULL;
    s->light_one = v;
}

int sec_light_compact(World *w, Section *s)
{
    const uint32_t *l = (const uint32_t *)s->light;
    uint32_t v;
    int i;
    if (!l) return 1;
    v = l[0];
    if ((v & 0xFF) * 0x01010101u != v) return 0;
    for (i = 1; i < SEC_CELLS / 4; i++) if (l[i] != v) return 0;
    sec_light_fill(w, s, (uint8_t)v);
    return 1;
}

void sec_free(World *w, Section *s)
{
    if (s->bpb || s->bits) blocks_free(w, s);
    else { s->bpb = 0; s->one = B_AIR; s->pal_n = 1; s->pal16[0] = B_AIR; }
    sec_light_fill(w, s, 0);
    s->nonair = 0;
}
