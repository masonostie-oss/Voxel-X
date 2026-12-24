> **History (noted 2026-12-24):** this is the Dec 14 blueprint the project started from. The code, [the project guide](Voxel-X_Project_Guide.md) and [the change log](../CHANGELOG.md) have moved on (for example, worlds are 128 tall in columns, not cubic chunks); read this for where the design came from, not for how it works now.

# Ostie Works — Portable Java-Style Voxel Engine Blueprint

**Date:** Dec 14, 2026 (rev 2)
**Author:** Mason Ostrander
**Status:** Parked (Architecture & Spec)
**Target:** One C99 codebase, Java-*feeling* mechanics, bit-exact simulation across Ostie targets, and native `.oww` saves shared between PC and Nintendo DSi.

> "Bit-exact" means PC and DSi agree with **each other**. It does not mean matching Minecraft Java, which uses floating-point physics.

---

## 1. Vision & Charter Alignment

A **Bedrock-portable, Java-feeling** voxel engine where the same codebase, the same 20 TPS rules, and the same save folder run on a 32 GB PC and a 16 MB DSi with no conversion.

- **Local-first and offline:** no accounts, Marketplace, or required servers. Worlds are plain folders you own.
- **Deterministic parity:** integer and fixed-point math only in the simulation, following the PopPol Lab 2 approach.
- **OW-HAL native:** display scaling (`CANONICAL_2_1` / `FLUID_FILL`), input (`OWL_EVT_*`), and pause/checkpoint saving follow Ostie Works platform rules.
- **DSi-first, PC-scaled:** every feature passes the DSi budget gate before merging.

### v1.0 scope

- **In:** M0–M3 (render, worldgen, dig/place, light, saves, core survival).
- **Out until later:** redstone, pistons, fluids, mobs, Nether, multiplayer, extra ports.

---

## 2. Architecture: "Java Brain, Bedrock Body"

1. **`core/`** (pure C99, no OS or GPU headers): tick loop, section streaming, worldgen, lighting, meshing, save encoding.
2. **`gfx/`** (swappable renderer): consumes 8-byte `Vertex8` data from `core/mesh.c`.
3. **`hal/`** (platform and OW-HAL): display info, input events, file I/O, timing.

```text
voxel-engine/
├── core/
│   ├── types.h            # fx32, Vertex8, Section, profiles, size asserts
│   ├── sim.c / .h         # 20 TPS tick, AABB physics, crafting
│   ├── world.c / .h       # section pool, streaming, block entities
│   ├── gen.c / .h         # versioned, order-independent worldgen
│   ├── light.c / .h       # BFS sky/block light
│   ├── mesh.c / .h        # face culling, then greedy merge
│   ├── rng.c / .h         # the only PRNG the sim may use
│   └── save.c / .h        # .oww regions, journal, RLE/LZ4
├── gfx/
│   ├── gfx.h              # upload_section(), draw_frame()
│   ├── gfx_gl.c           # PC first; GLES targets later
│   └── gfx_ds.c           # BlocksDS 3D display lists
├── hal/
│   ├── hal.h
│   ├── hal_sdl3.c         # Windows / Linux reference build
│   └── hal_dsi.c          # input, SD card, dual-screen HUD
├── assets/                # original textures and sounds only
├── tests/
│   ├── test_gen.c         # section hashes, varied load order
│   ├── test_replay.c      # recorded inputs -> world hash
│   └── test_powercut.c    # truncates writes, then recovers
└── CMakeLists.txt / Makefile.dsi
```

---

## 3. Determinism Contract

These rules apply to everything in `core/`.

1. **No floats.** 20.12 fixed point; multiply and divide through `int64_t` helpers with one defined rounding rule.
2. **No implementation-defined behavior.** Use `int8_t` / `uint8_t`, never bare `char` (signedness differs between ARM and x86). No signed overflow. No right shifts of negative values outside a tested helper.
3. **Serialize field by field, little-endian.** Never write or hash raw structs (padding). This also matters for PS3, which is big-endian.
4. **Fixed iteration order.** Sort by section coordinate and entity ID, never by pool slot or pointer.
5. **Same simulation volume everywhere.** Simulate **5×5×5 sections** around the player on every platform. Keep **7×7×7** loaded so light entering the simulated volume is correct. PC may *render* farther, but does not *tick* farther.
6. **Ticks wait for data.** A tick runs only when its whole volume is loaded. A slow device runs slower; it never simulates something different.
7. **Same limits everywhere.** 64 entity slots on PC too, with defined behavior when full.
8. **Versioned generator.** Each world records `gen_version`. Old versions stay in the code, or old worlds are refused. Otherwise untouched terrain changes under your builds.
9. **Order-independent worldgen.** Trees and caves that cross section edges come out the same whichever section generates first.

Rendering, interpolation, and audio sit outside this contract and may differ.

---

## 4. Reference Projects & License Hygiene

| Project | License | Use it for | Rule |
| :--- | :--- | :--- | :--- |
| **ClassiCube** | BSD-3 | Multi-console platform/renderer abstraction; DS/DSi baseline | May borrow, with notices |
| **Craft** (fogleman) | MIT | Delta-only saving idea, simple chunk renderer | May borrow, with notices; skip SQLite |
| **TrueCraft** (archived) | MIT | Beta 1.7.3 behavior from a clean-room codebase | May borrow, with notices |
| **CavEX** | GPL-3.0 | How a console Beta 1.7.3 engine is structured | Study only; no code |
| **DScraft** (smealum) | Non-commercial | DS rendering ideas | **Study only; no code.** Incompatible with MIT |
| **BlocksDS** | Check per component | DSi SDK | Record its notices in `THIRD_PARTY.md` |

- **Assets and names:** no Mojang textures, sounds, or logos, no decompiled Java code, and no "Minecraft" in the product name.
- **Why not fork ClassiCube?** It targets Classic (no survival mode), and its DS port is early alpha. Run it on your DSi before M0 to get a real performance baseline.

---

## 5. Technical Risks & Resolutions

| Risk | Resolution |
| :--- | :--- |
| No FPU on DSi ARM9 | Fixed point throughout `core/` |
| **DS can only repeat a whole texture, not an atlas tile**, so merged quads would smear an atlas | **One 16×16 texture per block face type**, repeat enabled; `u,v` are in blocks; batch by `tex_id` |
| DS per-frame limit: **2,048 polygons and 6,144 vertices**, so only **1,536 separate quads** | Face and frustum culling; draw near to far; fog; lower draw distance when near the cap. Consider quad strips |
| Lighting/AO stops greedy merges | Merge only faces with matching texture, light, and AO. Ship face culling first |
| Greedy T-junctions can leave pixel gaps | Test on hardware at M1; limit merge size if visible |
| DS vertex format has a small range | Scale section-local coordinates with the model matrix |
| Heap fragmentation on 16 MB | Fixed pools in one static arena; no heap use in `core/` after boot |
| Power loss on FAT32 | Journal with commit records, copy-on-write regions (section 8) |
| Edited sections leaving the bubble | Journal them **on eviction**, not only on pause |

---

## 6. DSi Memory Budget (DSi mode, 16 MB)

| Main RAM | Size | Allocation |
| :--- | :--- | :--- |
| Section pool | 4.0 MB | **384 slots** × ~10 KB (343 loaded + 41 spare) |
| GX display lists | 2.0 MB | Cached lists, rebuilt when dirty |
| Code, static data, entities, UI, audio | 2.5 MB | 64 entity slots, block entity pool, ADPCM |
| Save and streaming buffers | 1.5 MB | Compression buffer, journal buffer and index |
| Column heightmaps and region index | 0.5 MB | Needed for correct skylight |
| Headroom | 5.5 MB | Runtime, FAT driver, growth; at least 2 MB stays free |
| **Total** | **16.0 MB** | |

| Separate memory | Size | Use |
| :--- | :--- | :--- |
| ITCM | 32 KB | `mesh_section()`, `light_bfs()`, quad submit, math |
| DTCM | 16 KB | Stack and small hot scratch data (measure before placing queues here) |
| VRAM | 656 KB total | Block textures, bottom-screen UI and font |

PC uses the same code with a larger pool for rendering distance. The simulated volume does not change.

---

## 7. Core Data Structures

```c
typedef int32_t fx32;               // 20.12: about +/-524,287 blocks, 1/4096 step
#define FX_SHIFT 12
#define FX_ONE   (1 << FX_SHIFT)

// 8 bytes, coordinates local to the section
typedef struct {
    uint8_t x, y, z;                // 0..16
    uint8_t u, v;                   // 0..16, in blocks (texture repeats)
    uint8_t light;                  // high: sky, low: block
    uint8_t face_ao;                // high: face 0..5, low: AO 0..3
    uint8_t tex_id;                 // which texture to bind
} Vertex8;

typedef struct {
    int16_t  sx, sy, sz;
    uint16_t nonair_count;          // 0 = skip meshing
    uint8_t  flags;                 // DIRTY_MESH | DIRTY_LIGHT | MODIFIED
    uint8_t  blocks[4096];          // block ID
    uint8_t  meta[2048];            // 4 bits per block: state
    uint8_t  light[4096];           // 4 bits sky + 4 bits block
} Section;                          // ~10 KB
```

- Block ID order in every array is fixed (`y*256 + z*16 + x`).
- **256 block IDs** for v1. IDs are permanent: never renumber or reuse one.
- **Block entities** (chests, furnaces) live in a separate fixed pool and are saved with their section.
- Light is derived data: recompute it on load instead of saving it.

---

## 8. The `.oww` Save Format

```text
saves/my_world/
├── world.meta       # magic, format_version, gen_version, seed, rules, time, CRC32
├── player.dat       # position, health, 36 inventory + 4 armor slots, CRC32
├── r.0.0.oww        # one region: 8×8 section columns, indexed by (x, z, sy)
└── save.journal     # checkpoint log
```

**What gets stored**
- Only modified sections; the rest regenerate from seed and `gen_version`.
- For each: block IDs, metadata, block entities, saved entities. RLE first; add LZ4 only if measurements justify it.

**Journal**
- Each record: magic, type, checkpoint ID, coordinates, length, payload, CRC32.
- Records hold **full section images**, so replaying twice is harmless.
- A checkpoint ends with a **commit record**. Recovery applies only committed checkpoints and discards a torn tail. This keeps inventory and chests in step (no duplicated or lost items).
- Write on eviction of an edited section, on pause, on lid close, and on a 60 s timer. Reads check the journal before the region file.

**Merging into regions** (clean exit, or journal over 1 MB)
1. Write new section data into free sectors; never overwrite live data.
2. Flush, then update the alternate copy of the region index (generation number + CRC32).
3. Update `player.dat` and `world.meta` by writing a temporary file and swapping it in; recovery must handle a missing or partial swap.
4. Flush again, then truncate the journal.

---

## 9. Hardware Ladder

| Profile | Hardware | Scope |
| :--- | :--- | :--- |
| **v1 targets** | PC (Windows/Linux, OWL X), DSi | Full M0–M3 |
| **Later: mobile / retro HD** | Old 3DS XL, S1 Fascinate (GLES 2.0), iPhone 7, Switch 1 | Each needs its input/file layer; 3DS needs `gfx_3ds.c` |
| **Later: consoles** | PS3 Slim, PS4 | Own backends; PS3 also proves byte-order handling |
| **Later: O-series** | O-series chips | Possible O-GPU or Vulkan backend |
| **Stretch** | DS Lite | Only 4 MB: needs a smaller simulation volume, so its worlds would not be tick-exact with v1 |
| **Unconfirmed** | OQ 95 | Confirm RAM and 3D support before listing |
| **No 3D** | OQ 85, OQ 90, GBA | Skip |

Console and phone targets need hardware that can run your own code.

**DSi UX:** 3D on the top screen; hotbar, crafting, inventory, and touch look on the bottom. Single-screen devices overlay the hotbar. ARM7 handles audio.

**Frame targets:** simulation fixed at 20 TPS; rendering at least 30 FPS on DSi, with interpolation.

---

## 10. Roadmap & Gates

Each gate must pass on **both PC and real DSi hardware**. Emulators help, but do not count.

| Milestone | Build | Exit gate |
| :--- | :--- | :--- |
| **M0 Skeleton** | Camera, one hardcoded textured section, repeating textures | **G0:** boots on both; DSi draws 1,200 quads at 30+ FPS |
| **M1 World** | `gen.c`, `mesh.c`, streaming, determinism helpers | **G1:** section hashes match for 10 seeds, generated in different orders |
| **M2 Edit & Save** | Raycast, light, journal, regions | **G2:** 7×7×7 loaded, no post-boot allocation, 30+ FPS, 2 MB free |
| | | **G3:** dig on PC → play on DSi → reopen on PC, hashes match |
| | | **G4:** 1,000 simulated power cuts on PC and 10 real ones on DSi recover to a committed state |
| **M3 Survival** | Physics, inventory, crafting, furnaces, chests, day/night | **G5:** 12,000-tick recorded input replay matches; DSi average tick under 15 ms |
| **M4 Depth** | Water/lava, redstone, pistons, mobs, Nether | **G6:** replay tests extended to each new system |
| **M5 Ports** | 3DS, Switch, Fascinate, iPhone 7, PS3/PS4 | **G7:** each port passes G3 and G5 |

The 15 ms, 1,200-quad, and 30 FPS figures are **targets to measure**, not proven results.

### First session when unparked
1. Run ClassiCube on the DSi and note FPS and load times.
2. Write `types.h` with size asserts and the fixed-point helpers, with tests.
3. Draw one repeating-texture quad, then one section, on both platforms.

### Open decisions
- Engine name.
- v1 world height. Suggested: 0–127 (8 sections), with `sy` left signed for later.
- Whether 5×5×5 simulation is large enough to feel good. Settle this before worlds exist that depend on it.

---

## 11. Ready-to-Paste `Board.md` Entry

Add under **## Games**:

> - **Portable Java-style voxel engine (working title)** (Parked): single-codebase C99, local-first block game with Java-feeling fixed-point mechanics, 16×16×16 cubic sections, and a crash-safe `.oww` save shared by PC and DSi with no conversion. v1 = PC + DSi through core survival (M0–M3), gated on determinism, memory, round-trip, and power-cut tests. Later ports: 3DS XL, Switch 1, Fascinate, iPhone 7, PS3, PS4, O-series. Source: chat, Dec 14.
