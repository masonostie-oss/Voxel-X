/* Voxel X conversion trials: makes a small world as a player of this version would leave it (built against any version
 * from 1.0 on): a house with a door, a bed, chests with things in, a furnace, signs, a painting, rails, Spark dust,
 * a lamp and a torch, water, lava, a portal, animals and things buried at the very bottom. tools/convtrial/README */
#include "core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
static World *w;
static int put(int32_t x, int32_t y, int32_t z, const char *name)
{
    int id = state_from_name(name);
    if (id < 0) { fprintf(stderr, "maker: no block %s here\n", name); return 0; }
    return world_set(w, x, y, z, (bid_t)id);
}
static BlockEnt *ent(Sim *s, int kind, int32_t x, int32_t y, int32_t z)
{
    int i;
    for (i = 0; i < ENT_MAX && s->ent[i].kind; i++) { }
    if (i == ENT_MAX) return NULL;
    memset(&s->ent[i], 0, sizeof(s->ent[i]));
    s->ent[i].kind = (uint8_t)kind; s->ent[i].x = x; s->ent[i].y = (int16_t)y; s->ent[i].z = z;
    return &s->ent[i];
}
int main(int argc, char **argv)
{
    static Save sv;
    static Sim s;
    WorldMeta m;
    int32_t x, y, z, top = 0;
    BlockEnt *e;
    if (argc < 2) return 2;
    memset(&m, 0, sizeof(m));
    m.seed = argc > 2 ? strtoull(argv[2], NULL, 10) : 77;
    m.gen_version = GEN_VERSION; m.creative = 1;
    snprintf(m.name, sizeof(m.name), "Trial");
    mkdir(argv[1], 0777);
    if (!save_create(&sv, argv[1], &m)) { fprintf(stderr, "maker: no world\n"); return 1; }
    w = (World *)malloc(sizeof(World));
    world_init(w, malloc(world_mem_size(3, 4500)), 3, 4500);
    world_reset(w, m.seed, &sv);
    world_set_center(w, 0, 0);
    while (world_stream(w, 1)) { }
    for (y = 120; y > 1; y--) if (world_get(w, 8, y, 8) != B_AIR && world_get(w, 8, y, 8) != B_WATER) { top = y; break; }
    sim_init(&s, 1);
    y = top + 1;
    for (z = 2; z <= 14; z++) for (x = 2; x <= 14; x++) {        /* a flat floor and the air over it */
        int32_t k;
        put(x, top, z, "cobblestone");
        for (k = y; k < y + 8; k++) world_set(w, x, k, z, B_AIR);
    }
    for (z = 4; z <= 10; z++) for (x = 4; x <= 10; x++) {        /* the house */
        int wall = x == 4 || x == 10 || z == 4 || z == 10, k;
        put(x, y + 4, z, "oak_planks");
        if (wall) for (k = 0; k < 4; k++) put(x, y + k, z, k == 1 && (x == 7 || z == 7) && !(x == 7 && z == 10) ? "glass" : "oak_planks");
    }
    world_set(w, 7, y, 10, B_AIR); world_set(w, 7, y + 1, 10, B_AIR);
    put(7, y, 10, "oak_door[facing=south,half=lower,open=false]");
    put(7, y + 1, 10, "oak_door[facing=south,half=upper,open=false]");
    put(5, y, 5, "bed[facing=south,part=head]"); put(5, y, 6, "bed[facing=south,part=foot]");
    put(9, y, 5, "chest[facing=south]");
    if ((e = ent(&s, ENT_CHEST, 9, y, 5)) != NULL) {
        e->s[0].item = B_STONE; e->s[0].count = 64;
        e->s[3].item = I_COAL; e->s[3].count = 17;
        e->s[26].item = I_IRON_INGOT; e->s[26].count = 5;
    }
    put(9, y, 6, "furnace[facing=north]");
    if ((e = ent(&s, ENT_FURNACE, 9, y, 6)) != NULL) { e->s[FURN_IN].item = B_IRON_ORE; e->s[FURN_IN].count = 3; e->s[FURN_OUT].item = I_IRON_INGOT; e->s[FURN_OUT].count = 2; }
    put(6, y, 9, "sign[rotation=south]");
    if ((e = ent(&s, ENT_SIGN, 6, y, 9)) != NULL) {
        const char *t = "Ostie Works";
        int k;
        for (k = 0; t[k]; k++) {
            Slot *sl = &e->s[k / 3];
            if (k % 3 == 0) sl->count = (uint8_t)t[k];
            else if (k % 3 == 1) sl->used = (uint16_t)((sl->used & 0xFF00) | (uint8_t)t[k]);
            else sl->used = (uint16_t)((sl->used & 0x00FF) | ((uint8_t)t[k] << 8));
            sl->item = B_SIGN;
        }
    }
    if ((e = ent(&s, ENT_PAINTING, 5, y + 2, 10)) != NULL) e->burn = 3;   /* a painting's kind */
    put(8, y + 3, 7, "lamp");
    put(6, y + 1, 5, "torch[facing=up]");
    for (x = 2; x <= 14; x++) put(x, y, 13, "rail[shape=east_west]");
    for (x = 2; x <= 8; x++) put(x, y, 2, "redstone_wire[power=0]");
    put(9, y, 2, "redstone_torch[facing=up,lit=true]");
    put(13, y, 4, "water"); put(13, y, 7, "lava");
    for (z = -4; z <= -1; z++) { put(-3, y + 0, z, "obsidian"); put(-3, y + 4, z, "obsidian"); }   /* a portal, standing along z */
    for (x = 1; x <= 3; x++) { put(-3, y + x, -4, "obsidian"); put(-3, y + x, -1, "obsidian"); }
    for (x = 1; x <= 3; x++) for (z = -3; z <= -2; z++) put(-3, y + x, z, "nether_portal[axis=z]");
    for (x = 0; x < 6; x++) { put(x, 1, 0, "diamond_ore"); put(x, 2, 0, "gold_block"); put(x, 3, 1, "chest[facing=north]"); }
    if ((e = ent(&s, ENT_CHEST, 0, 3, 1)) != NULL) { e->s[0].item = I_APPLE; e->s[0].count = 3; }
    mob_add(&s, MOB_COW, 3, y, 12); mob_add(&s, MOB_SHEEP, 12, y, 3); mob_add(&s, MOB_PIG, 12, y, 12);
    s.pl.x = FXI(7) + 2048; s.pl.y = FXI(y); s.pl.z = FXI(7) + 2048;
    s.spawn_x = 5; s.spawn_y = y; s.spawn_z = 6;
    if (!save_checkpoint(&sv, w, &s)) { fprintf(stderr, "maker: not saved\n"); return 1; }
    printf("made at height %d\n", (int)y);
    return 0;
}
