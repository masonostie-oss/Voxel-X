/* Voxel X conversion trials: writes what a world holds near the start as text (built against any version from 1.0 on):
 * every block from the world's bottom to 127 within 20 of the start by name, the chests and the rest, the creatures and
 * the spawn point. With "save": opens the world, saves it with this version (the conversion), and writes that */
#include "core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int cmp_line(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
int main(int argc, char **argv)
{
    static Save sv;
    static Sim s;
    static char *lines[ENT_MAX + 64 + 100000];
    World *w;
    int32_t x, y, z;
    int i, n = 0, k;
    char name[96], line[1200];
    FILE *o;
    if (argc < 3) return 2;
    if (!save_open(&sv, argv[1])) { fprintf(stderr, "dump: does not open\n"); return 1; }
    w = (World *)malloc(sizeof(World));
    world_init(w, malloc(world_mem_size(3, 4500)), 3, 4500);
    world_reset(w, sv.meta.seed, &sv);
    world_set_center(w, 0, 0);
    while (world_stream(w, 1)) { }
    s = sv.sim;
    if (argc > 3 && !strcmp(argv[3], "save") && !save_checkpoint(&sv, w, &s)) { fprintf(stderr, "dump: not saved\n"); return 1; }
    if (!(o = fopen(argv[2], "w"))) return 1;
    fprintf(o, "seed %llu gen %u creative %u spawn %d %d %d\n", (unsigned long long)sv.meta.seed, sv.meta.gen_version,
            sv.meta.creative, (int)s.spawn_x, (int)s.spawn_y, (int)s.spawn_z);
    for (z = -20; z <= 20; z++) for (x = -20; x <= 20; x++) {
        for (y = 0; y < 128; y++) {
            state_name(world_get(w, x, y, z), name, sizeof(name));
            fprintf(o, "%d %d %d %s\n", (int)x, (int)y, (int)z, name);
        }
    }
    for (i = 0; i < ENT_MAX; i++) if (s.ent[i].kind) {
        const BlockEnt *e = &s.ent[i];
        int p = snprintf(line, sizeof(line), "ent %d at %d %d %d burn %u cook %u", e->kind, (int)e->x, (int)e->y, (int)e->z, e->burn, e->cook);
        for (k = 0; k < CHEST_N; k++) if (e->s[k].count) {      /* items by name: their numbers moved in 1.4 */
            const ItemInfo *it = e->kind == ENT_SIGN ? NULL : item_info(e->s[k].item);
            if (it) p += snprintf(line + p, sizeof(line) - (size_t)p, " [%d %s x%u w%u]", k, it->name, e->s[k].count, e->s[k].used);
            else p += snprintf(line + p, sizeof(line) - (size_t)p, " [%d #%u x%u w%u]", k, e->s[k].item, e->s[k].count, e->s[k].used);
        }
        lines[n++] = strdup(line);
    }
#ifdef PARK_ENT_BYTES
    for (i = 0; i < (int)w->park.ent_n; i++) {          /* 1.9: far ones, in the world's own list */
        BlockEnt e;
        const uint8_t *r = w->park.ent + (size_t)i * PARK_ENT_BYTES;
        (void)e;
        snprintf(line, sizeof(line), "far ent %d at %d", r[9], (int)ow_r32(r));
        lines[n++] = strdup(line);
    }
#endif
    for (i = 0; i < MOB_MAX; i++) if (s.mob[i].health) {
        snprintf(line, sizeof(line), "mob %d at %d %d %d", s.mob[i].kind, (int)fx_floor(s.mob[i].b.x), (int)fx_floor(s.mob[i].b.y), (int)fx_floor(s.mob[i].b.z));
        lines[n++] = strdup(line);
    }
    qsort(lines, (size_t)n, sizeof(lines[0]), cmp_line);
    for (i = 0; i < n; i++) fprintf(o, "%s\n", lines[i]);
    fclose(o);
    return 0;
}
