# Voxel-X: Project Guide

This game was called OstieCraft (engine name Voxel PCDS) up to 0.2. It was renamed Voxel-X for 0.3; on screen it is "Voxel X". The history sections (5, 6) keep the old names where they describe that time.

Started 2026-12-15 for Mason (Ostie Works), status brought up to 1.9.7 on 2026-12-31. This is the hand-off document: what the project is, what exists, what has been proven and what is unfinished. Sections 1 to 3 and 7 are kept current, and section 4 marks its older parts. Sections 5, 6, 8, 9 and 12 are the record of how it got here, kept as they were written. What comes next is in [`CHANGELOG.md`](../CHANGELOG.md).

- **Voxel X**: the game. A from-scratch Minecraft-style block game, repo `masonostie-oss/Voxel-X`.
- **ow-core**: the shared Ostie Works engine pieces (fixed-point math, CRC, arena, crash-safe logs, replay files, Windows and DS layers). Its main copy is in the Studio-X repo; `ow-core/` here is a pinned copy.
- **Goal**: 1.0 = Java Minecraft **Beta 1.7.3** in features and behaviour on **Windows PC and Nintendo DSi**, one world file that opens on both. The **DSi is the hardware target; the original DS is not** (Mason, 2026-12-16). After 1.0, nine big releases, 2.0 to 10.0, each built through point versions (1.1 to 1.9, then 2.0), up to Minecraft Java 26.4 (see the plan doc).
- **Current version**: 1.9.7 (texture packs) is on main (merged 2026-12-30). The last public release is v1.0 (2026-12-24); the next one is 2.0. Two-player co-op comes in 5.0.

> Honest summary: the engine core, both front ends, menus, saving, survival and all 44 lands work and are tested on a PC, and GitHub builds and tests every push. Mason has played each version on his DSi and PC along the way (he said so on 2026-12-23); the play tests are his. What was never measured is listed in section 7 under "Not measured on hardware".

---

## 1. What is in the repo

```
Voxel-X/
  README.md                  player-facing readme (controls, import, build)
  LICENSE, THIRD_PARTY.md    MIT; non-affiliation note (no Mojang code/assets used)
  Makefile                   make test | make windows
  Makefile.ds                DSi build (needs BlocksDS)
  .github/workflows/build.yml  tests, Windows and DSi builds on every push
  core/                      the game engine: pure C99, integer-only, no OS or GPU headers
  ow-core/                   pinned copy of the shared engine pieces (main copy in Studio-X)
  app/                       menus, HUD, game loop, bitmap font (shared by both platforms); pano.c is the place behind the menus
  plat/win/main.c            Windows front end (Win32 + OpenGL 1.1, no SDL)
  plat/ds/                   DSi front end (libnds) + icon
  tests/                     test_core.c, test_app.c
  tools/                     gen_tables.py, gen_icon.py, sync-ow-core.sh
  docs/                      this guide, FEATURES.md (notes for each version), PROPOSED.md, the original engine blueprint
```

`main` is always green: it builds with no warnings and every test passes. Work happens on a branch and is merged when Mason says so.

The plan and end goal live in the Claude Doc **"Voxel-X plan and end goal"** (https://claude.ai/artifact/2YpKERez6eYsZLk8nuMUvK).

---

## 2. Status at a glance

| Version | What | State |
|---|---|---|
| 0.3 | CI, save format v2 (no section cap, blocks by name), rename to Voxel X | On main; Mason reported it working on hardware |
| 0.3.1 | ow-core extracted (later: shared PC/DSi layers, main copy in Studio-X) | On main |
| 0.4 | Survival: inventory, tools, recipes, health, day/night, chest, furnace | On main |
| 0.4.1 | Ground items, hunger, death drops, slabs, stairs, doors, lit furnace | On main |
| 0.5 | World: biomes, caves, ores, flowing water and lava, falling sand, plants, buckets | On main |
| 0.5.1 | Finish 0.3 to 0.5: missing Beta blocks, flow toward drops, replay warning, lost counters, docs | On main |
| 0.6 | Creatures, combat, bow, dungeons (terrain version 4) | On main |
| 0.6.1 | Finish 0.6: path finding, squid, wolves, slimes, shears, eggs, milk, saddles, death message, moving sand | On main |
| 0.7 to 0.7.2 | Redstone, the Nether, Beta gaps (saplings, armor, ore blocks), small fixes | On main |
| 0.7.3 | Polish pass: recipe book, 3D icons, wood sets, Beta movement, hand, chunk stall, sponge, cobweb, bee sized spiders | On main |
| 0.7.4 | Speed and settings: no save pause when ground leaves the view, faster loading, frame time, fuller settings | On main |
| 0.7.5 | Built-in mod picks: cave culling, nearby edits first, zoom, minimap, coordinates, wear readout, Check replay, settings fixes | On main |
| 0.7.6 | New screens: Bedrock-style inventory, DSi top screen map and player, settings in tabs, PC HUD; DSi round view with fog fits the hardware | On main |
| 0.8 | Home and farming: farming, bone meal, cake, golden apple, dyes and coloured wool and sheep, beds, ladders, fences, trapdoors, paintings, bookshelves, signs, fishing, compass, clock, map | On main |
| 0.8.1 | Fixes: shape-drawn cubes lit (spruce planks no longer black), columns load a section at a time, lighter map updates, 0.8 leftovers (bone meal on grass, sheep colours and regrowth, trampling creatures, cocoa beans), 7 bug fixes | On main |
| 0.8.2 | Second bug hunt (torches on fences, paintings over grass and in water, sugar cane pops off, one door per explosion, brown mushroom light, aiming at edges, items lost on save past 64 kinds, furnace output swap and more) and a speed pass (walking frames about half the cost on the host) | On main |
| 0.8.3 | Finish 0.3 to 0.8.2: DSi sign text in the world and fishing line, Beta explored maps, up to 1,024 chests, furnaces and signs, open items sorted (section 8, 0.8.3), held armor and bows no longer wear or hit hard, spawners stop by a torch, bed respawn beside the bed, grass spread, snow and ice melt by torches | On main |
| 0.9 | World picker, PC key rebinding, cookies, ferns, big oaks, fire, TNT, weather and lightning, boats, minecarts and rails, jukebox, note block, dispenser, chain armor | On main |
| 0.9.1 | Sound effects and an original soundtrack, all made in code; Master/Music/Effects volume; 5 bug fixes; DSi speed pass (terrain 2.6x and frustum test 2.7x cheaper) | On main |
| 0.9.2 | Controller (XInput, loaded at run time), menu focus for controller, arrow keys and DSi d-pad, Gamepad settings and rumble, touch drags and swipes, bigger tap areas, Alt and middle mouse bindable, key-clash fix | On main |
| 0.9.3 | Everything left before 1.0: Beta parity check (locked chest, suffocation, sword speed, shears on plants, torch burnout, 16 achievements), fire put out by liquids and rain beside it, TNT hop and blast push, storm spawning, vehicles' own slots, 5 older bugs | On main |
| 0.9.4 | DSi speed pass (new-column light in steps, cheaper loading, meshing, blasts and busy ticks), floating snow fixed, sprinting, auto-jump, toggle sneak, view bobbing, pick block, Beta sneaking, DSi toast wrap | On main |
| 0.9.5 | Terrain 6 for new worlds (continents, rivers, mountains with cliffs, Beta's 11 biomes, worm caves, lakes, springs, ore veins, dungeons by caves, Nether fire and mushrooms), map while loading | On main |
| 0.9.6 | Visual pass: sky (sun, moon, stars, clouds, sunset), digging cracks, particles, redrawn textures and icons, biome colours for grass and leaves, creature shadows | On main |
| 0.9.7 | The 8 Beta 1.7.3 gaps, each past Beta: difficulty per world, smooth lighting, double chests with Sort, statistics and records, about 25 original paintings in many sizes, 16-way signs with colour and glow, armour and creature damage, mushrooms that spread and grow huge | On main |
| 1.0 | The first release: version 1.0, the docs, and Windows and DSi downloads on GitHub. No new features over 0.9.7 | On main, release v1.0 |
| 1.1 | Fixes: portals remember their partner, getting off a vehicle with no room, safe wolf catch-up, stews and saddles stack to 16, Sort for your own pockets, toggle sprint, sprint food cost | On main |
| 1.2 | Our own names on screen (the Ashlands, Ashstone, Lanternstone, Wailing sand, Spark dust, discs Dusk and Lantern; saved names unchanged), portal ratio per world (4:1 new, 8:1 older), 64 portal pairs, a players list. The tall engine moved to 1.2.1 to 1.2.3. Wall torches show one stick | On main |
| 1.2, second part | New menus: create, pick, rename and delete worlds; a profile with a username; terrain names Default and Beta; a turning place behind the PC menus and a drifting still on the DSi | On main |
| 1.2.1 | Columns point at their sections (World.slots), ready for a DSi window; a save that can't take a new region says "world size limit" and warns 32 regions before | On main |
| 1.2.2 | Heights of block entities, block updates, torch burnouts and lightning are 16-bit in memory, packed state and saves (DATA_VERSION 19, REPLAY_VERSION 19) | On main |
| 1.2.3 | Limited (3,000 x 3,000) or Unlimited worlds and the world's edge (Ashlands at the portal ratio); no fixed limit on a save's regions; sections -4 to 19 in columns and saves; the section window (all 8 played sections for now); four big tables to malloc (DATA_VERSION 20, replays unchanged at 19) | On main |
| 1.2.4 | DSi speed pass: Auto view (24 to 32 blocks), on-screen test from tables, faces sorted into passes once and skipped by direction, quicker HUD letters, replay and save-reader buffers from malloc; DSi work a frame -28% in the stress test, program 2,376 of 3,584 KB | On main |
| 1.2.5 | New item screens: Create or Craft and Bag tabs, one order list for every item (`ITEM_ROWS`), recipes that fill the screen, Ready and Quick make, the same look for chests and furnaces; PC width used | On main |
| 1.3 | New stones and ores: 16-colour DSi textures (200 to 74 KB, the same picture), 27 blocks and 8 items (granite, diorite, andesite, tuff, calcite, the shale family, copper, emerald and nitre ores, raw metals and their blocks, amethyst, tinted glass, the spyglass), terrain 7, a mesh key that holds any texture, the menus' pictures from malloc | On main |
| 1.3.1 | Faster new land (16% for terrain 7, 8% for older), walking legs, 512 textures (QUAD_TEX), 19 old cubes drawn as plain cubes | On main |
| 1.3.2 | PC: sharp 3D block icons at the screen's size, even menu pixels, a Graphics tab (presets, smooth far textures); clearer stone, dirt, sand, clay, wool, farmland, obsidian, Ashstone | On main |
| 1.4 | Building shapes: 98 blocks (20 stairs, 21 slabs, 15 walls, stone bricks, sandstones, red sand and sandstone, terracotta in 16 colours, podzol, coarse and rooted dirt, dirt path, stripped logs, iron bars, birch and spruce fences, 3 fence gates), upside-down stairs, axe strips and shovel makes paths; plain items from 512; DSi paintings before creatures | On main |
| 1.4.1 | Gaps and extras: smooth stone from a furnace, gates on power, cracked shale, amethyst buds, glass panes, stairs that turn corners (worked out from neighbours, not stored), the tuff set, the stonecutter (recipes with table 2); recipes past 255 craftable (SimIn.craft 16 bits); STATE_MAX 2048 | On main (72a64aa) |
| 1.5 | New woods: one wood table for six woods, bark, trapdoors and signs for all, terrain 8 trees (giant jungle, acacia, dark oak), vines, lily pads, cocoa, boats and chest boats, whole trees fall, pen guard, monster models, dungeon chest saplings, DSi trunk trim; REPLAY_VERSION 21 | On main (91802ac) |
| 1.5.1 | What 1.5 left out: the wood picker in Craft, a knock per wood; swamp vines moved to 1.6 | On main (3dbdce1) |
| 1.6 | Deep ground: packed sections (1.6.1), tall new worlds -96 to 287 (1.6.2), terrain 9 with level plains, peaks to 240, shale and its ores, an ore table by depth, great caverns that never leak, fossils, big geodes and swamp vines (1.6.3), worn-out tools kept and repaired at the table, cave sounds, clouds at 192, the menu scene on new land (1.6.4); REPLAY_VERSION 22 | On main (8608767) |
| 1.6.5 | What 1.6 left out: deep land made as you come near (a quarter less loading on new land, the same game either way), items and monsters kept in deep caves, monsters in caves under 2, the worn tool in the hand, fog in deep caves on PC; REPLAY_VERSION 23 | On main (ddcf7d8) |
| 1.7 | Every land: terrain 10 with 44 lands (1.7.1, 1.7.2), their ground, spires, badlands gold and packed ice (1.7.3), 11 flowers, 6 two-block plants, spring plants, sweet berries and bamboo (1.7.4), giant spruces, fallen trees, ice spikes and boulders (1.7.5), powder snow, the Mossback Stag, wolf coats, swamp slimes, striped spiders, animals by land and the sound of each land (1.7.6); every land's DSi view fits; REPLAY_VERSION 24 | On main (ddcf7d8) |
| 1.7.7 | What 1.7 left out: a bamboo stem drawn as one face a side, the Create map's colours for the new lands, the DSi check on all 44 lands | On main |
| 1.8 | Night life: animals that wait far away and herds (1.8.1), time that catches up, campfires, beds and a 5-second sleep (1.8.2), the Vampire, desert and snow monsters, closed rooms, World settings (1.8.3), graves, the compass, bats, the Frost Construct, igloos in terrain 11 (1.8.4) | On main |
| 1.8.1 (fix) | Leaf litter and wildflowers no longer make their block look see-through | On main |
| 1.8.5 | What 1.8 left out: the Vampire's glowing eyes, a bed in igloos | On main |
| 1.9 | Speed: ready-made draw lists on the DSi, new land made in small steps, a spread-out autosave, one DSi profile at 24 blocks, Frame pace, Far pictures, Most frames and Small plants settings, no limit on chests and the rest, the speed test in Settings; DATA_VERSION 22. On a DSi at 24 blocks: walking 41 frames a second, running 50, flying 33 to 36 | On main (1d7dcda) |
| 1.9.7 | Texture packs: the Voxel X, Classic and Retro looks, your own packs from a folder or a .zip, a starter pack, Save for DSi | On main (ff7a3a4) |
| Real DSi / Windows runs | Mason plays each version on his DSi and PC | Ongoing |

---

## 3. How to build, run and test

### 3.1 Tests (any Linux/macOS box with gcc)
```
make test
```
Builds and runs the ow-core tests, `test_core` and `test_app` (app in PC layout and in DS two-screen layout). The lines to look for:
```
power cuts: 382 kept the old state, 1 the new
sim digest: D4177FCF
gen 2 hash: FECF138B  (...)
gen 3: birch 116, spruce 516, cane 252, clay 2100, pumpkin 21, lapis 2776, redstone 3709, mushrooms 1075
DSi view, busiest spot: biomes 1320 (0.5 terrain 1320), classic 771; at 24 blocks view, biomes 647
creatures 0.6: 513 dungeon rooms in 64x64 columns, night 0 animals 9 monsters, pig gave 0 porkchop
self-check hash: 9D79E90B
all core tests passed
ALL APP TESTS PASSED (pc)
ALL APP TESTS PASSED (ds layout)
```
CI fails if the self-check or sim digest changes. The gen 2 hash must never change (old worlds must keep their terrain). It also runs a *float guard*: the build fails if the words `float` or `double` appear anywhere in `core/` or `ow-core/`. The simulation must be integer-only so PC and DSi agree bit for bit.

### 3.2 Windows exe
```
make windows          # needs x86_64-w64-mingw32-gcc; output build/Voxel-X.exe
```

### 3.3 DS/DSi rom
```
make -f Makefile.ds BLOCKSDS=/path/to/blocksds
```
Since 0.3, GitHub builds the DSi ROM on every push with the official BlocksDS image (`skylyrac/blocksds`, pinned to `slim-v2.0.2` since 0.9.6 so a new BlocksDS release can't break the build without notice) and keeps the `.nds` as a build artifact. The old 0.2 ROM that used to sit in `binaries/` (removed 2026-12-22, still in git history) was built with a self-assembled toolchain; don't use it.

### 3.4 Running
Controls are in `README.md`. Short version: PC is WASD + mouse; DS is D-pad, A jump, B sink, R dig, L place, stylus drag to look, tap the hotbar to pick blocks. DSi: copy the `.nds` to the SD card and launch it with TWiLight Menu++ or a flashcart menu. Worlds live in `voxel-x/saves` on the card, or in a `saves` folder next to the exe on PC.

### 3.5 What was verified (history, 0.2 era)
- Host tests (above): passed on the 0.2 source.
- Windows exe: compiles cleanly. **Not re-run under Wine** since the M4 changes. The 0.1 exe was run under Wine earlier (screens, mouse look, number keys, digging).
- DS rom: compiles cleanly. **Not re-run in the emulator** since M4.1/M4.2. The 0.2 rom was run in DeSmuME (DS mode only; it cannot emulate the DSi 16 MB mode).

---

## 4. Architecture (what the code is)

**Fixed-point everywhere.** All simulation uses 20.12 fixed point (`fx32`). There is no floating point in `core/`. Terrain, physics, light and the sim step produce identical results on PC and DSi.

**Shared code, thin platforms.** `core/` (engine) and `app/` (UI/game loop, draws into RGB555 canvases) are identical on both targets. `plat/win` and `plat/ds` only provide input, a clock, file locations and the 3D draw call.

**World layout.**
- Sections are 16x16x16 blocks. A column is 24 sections in worlds made since 1.6 (height -96 to 287) and 8 in older ones (0 to 127). Sea level is 63.
- A section's blocks are kept packed: one value, 4 bits, 8 bits or 16 bits a block (`core/section.c`, 1.6.1).
- Whole columns are loaded around the player in a square window; the column slots are a ring buffer (toroidal), so moving does not shuffle memory.
- All world memory is one block sized by `world_mem_size(radius, chunks)`, allocated once. No allocation during play.
- Terrain generation is *order-independent* (`GEN_VERSION` 11 since 1.8.4; each world keeps the version it was made with): the same seed gives the same blocks whatever order columns load. It is "Beta-like" (own integer noise), **not** identical to real Beta 1.7.3 seeds, by decision.

**Meshing.** Greedy meshing into 8-byte quads `{x,y,z,w,h,face,tex,light}` kept in a pool of fixed-size chunks. Light is flood-filled (sky + block light, BFS) and updated incrementally on edits.

**Blocks (M4.1).** Block ids are `bid_t` = 16 bits. `BLOCKS[]` is a registry with display name, modern-style id name (`"oak_log"`, `"grass_block"`), properties (`axis=x`), per-face textures, solid/opaque/emission, and the dropped block. Ids below `B_COUNT` are the default state of each block and never change. Variant states (such as `oak_log[axis=x]`) are appended at startup. `state_name()` and `state_from_name()` convert between ids and stable names, which is what the new save format uses instead of raw ids.

**Simulation step (M4.2).** `core/sim.c`. One tick = 50 ms (20 per second). `sim_step(world, sim, &SimIn)` is the **only** code that changes game state. `SimIn` is 16 bytes in a replay: move axes, jump/sneak, buttons held, buttons pressed since last tick, hotbar slot, craft request, yaw, pitch. Because everything a tick needs is in `SimIn`:
- a recording of the `SimIn` stream plus the start state reproduces a game exactly, on any platform and any view radius (tested at radius 1, 2 and 4);
- if the terrain around the player is not loaded yet, the tick does nothing and reports a stall, so streaming speed can never change the outcome.
`core/replay.c` writes and reads `.orp` replay files (start state, 64-tick blocks, trailer with tick count, final digest and CRC). A cut-off recording still replays up to its last full block.

**Rendering.**
- Windows: OpenGL 1.1 fixed pipeline from the quad pool.
- DS: the hardware holds 6,144 vertices a frame, about 1,536 squares (its 2,048 polygon count does not bind first), one 16x16 texture per tex id, so greedy-merged quads rely on whole-texture repeat. View distance and mob count are limited by this, not by RAM.

**Saving (v1, history; section 6 has v2, which ships since 0.3).** `world.meta` (48 bytes, "OVW1") plus one append-only `save.oww` log of CRC-protected records (SECTION, PLAYER, COMMIT, RLE one byte per cell). Everything after the last COMMIT is ignored, so a power cut loses at most the checkpoint being written. Compaction goes through `save.tmp`/`save.bak`. Newer-build worlds open read-only; damaged sections are reported (toast) instead of silently regenerated.

**Determinism checks.**
- `core_check()`: 600 scripted ticks with digging/building, hashed. PC gives **9D79E90B** (0.7.3: Beta-style walking changed it; it was F6CF6C72 from M4.1 through 0.7.2, matched by the DS emulator). The new value is not yet checked on DSi.
- `sim_selftest()`: 800 scripted ticks through `sim_step`. PC gives **D4177FCF** at every view radius (1.8 and 1.9; the number changes whenever the scripted run or the block list changes). Mason reported the 0.3 parity check passing on his hardware.
- Settings > Parity check (from the title screen) shows both.

---

## 5. What has been done

| Step | What | Result |
|---|---|---|
| Blueprint | Reviewed and rewrote the original plan | `docs/Portable_Voxel_Engine_Blueprint_v2.md` |
| Build plan | Full milestone plan with gates | Claude Doc "Voxel engine build plan" |
| 0.1 | Engine, Windows + DS front ends, home screen, saving, Import Save | `.nds` + `.exe` delivered |
| 0.2 | Rename (OstieCraft / Voxel PCDS), code audit, fixes, roadmap | delivered |
| M4.1 | 16-bit block states, name registry, `oak_log` axis variants, tests | done; parity hash unchanged |
| M4.2 | `sim_step`, `SimIn`, recorder/replayer, replay tests, in-game "Record replay" toggle, craft via the sim | done on PC |

### 5.1 The 0.2 audit (results)
Tools: gcc strict warnings, `-fanalyzer`, clang-tidy (bugprone, analyzer), manual review of save/world/light/mesh/gen/player. No analyzer warnings beyond style. Real defects found and **fixed**: silent regeneration of unreadable or newer sections; stale log tail after a failed write; hard-coded DS summary/MAX_VIS sizes. Found and **not fixed**: see section 7.

### 5.2 Measured results (0.2, before the 16-bit block change)
- Power-cut test: 355 cut points inside one checkpoint, **355 kept the old state, 1 gave the new one, 0 mixed**. Compaction cut at many points too: always recovers.
- DS emulator: title/menus work; a new world loads in about 750 frames; a PC-made world imported from the virtual SD; edits on DS saved and read back correctly by PC code. About 30 fps in open terrain, 20-30 fps elsewhere.
- Host memory stress at DS/DSi sizes: lost quads 0, lost light 0 (radius 2: 2,275 KB; radius 3: 4,533 KB of world memory). **These numbers are now out of date**: 16-bit blocks add 4 KB per section (section 7).

### 5.3 Behaviour changes from M4.2 you will notice
- A click now acts on the next 50 ms tick (up to 50 ms later) instead of instantly. Presses are latched so a quick click is never lost.
- Look direction is still applied every frame for smoothness; the tick receives the current yaw/pitch.
- The crafting screen runs a "paused" sim tick, so crafting is also recorded in replays.

---

## 6. Done: M4.3, save format v2

Finished Dec 16, 2026 and merged to main as part of 0.3. `core/save.c` and `core/core.h` hold it, the tests in 6.4 are in `tests/test_core.c`, and two draft bugs were fixed: inventory items are stored under their full state name, and a region file shorter than its committed length gets its true length committed before new records go in. The text below is the plan as it was written.

### 6.1 Why
v1 has a hard cap of 4,096 saved sections (a long game hits it, and the error message "SAVE FAILED - check card/disk" is misleading). It also stores raw block ids, so any change to the block list breaks old worlds. You asked for a format that can hold the **full modern block set from the start** so versions convert cleanly. Old 0.1/0.2 worlds may be broken by this; that was approved.

### 6.2 Design (as written in `wip/save-v2/save.c.wip`, removed 2026-12-22 and still in git history at commit 9b9578e)
- **`world.meta` v2** (64 bytes, "OVW2"): format number, oldest reader that can open it, generator version, game data version, seed, mode, name, min height, height, CRC. If the world needs a newer reader than this build, it refuses to open and says so. If it is only newer in format/data, it opens **read-only**.
- **Sections store block names**, not ids. Each section has a palette such as `["air","stone","oak_log[axis=x]"]` and runs of palette indexes. Unknown names (from a newer build) mark the section "newer" instead of corrupting it.
- **Region files** `r.<x>.<z>.orr`, one per 32x32 columns, each an append-only log. Only up to 4 region indexes are in memory (a direct table per region, so section lookup is O(1) and there is **no section cap**).
- **One global commit log** `level.oww`. Each COMMIT lists the committed length of *every* region file plus the player and inventory (inventory stored by block name). A checkpoint appends to the region files, syncs them, then appends one COMMIT. Region files are read only up to the length the last valid COMMIT names, so a power cut leaves either the whole old checkpoint or the whole new one **across all files**.
- **Unknown record types are preserved**: records of kinds 16..254 (future entities, block data, or anything from a newer build) are indexed and copied untouched by compaction. `save_put_extra`/`save_get_extra` give a way to write and read them.
- **Compaction**: regions rewrite through `.tmp`/`.bak` renames; the level log is rewritten to just its newest commit. Crash-safe by ordering (analysed in the code comments). Meant to be called when no further checkpoint follows in the session (at "Save and Quit").
- Damaged region: if a record is cut short, sections in that region that are missing report as **damaged** (toast) rather than silently regenerating.

### 6.3 State of the code
*(The draft as it was before 0.3. It is finished, compiled and tested since.)*
- `wip/save-v2/save.c.wip` is the complete new `core/save.c` (about 810 lines). `wip/save-v2/core.h.wip` is the matching `core/core.h` (identical to the green one plus the v2 declarations for `Save`, `Region`, etc.).
- **It has never been compiled or run.** Expect typos and logic bugs. Treat it as a careful draft.
- The `Save` struct grows to roughly 350 KB (4 cached regions at about 84 KB each, plus the level table). Fine on PC and DSi; tight on original-DS mode.

### 6.4 Exactly what remains for M4.3
*(All done in 0.3.)*
1. Copy the two `.wip` files over `core/save.c` and `core/core.h`; compile with `-Wall -Wextra -Wconversion`; fix.
2. **Rewrite `test_save` in `tests/test_core.c`.** The current test pokes at v1 internals (`s.e[]`, `s.n`, `s.end`, `save.oww` byte offsets). New tests needed:
   - round trip incl. player/inventory; variant states survive (`oak_log[axis=x]`);
   - **power cut at every offset** across multiple region files + the level log (use the global `save_fail_after` counter; the old/new-only result must still hold, now with a window that crosses a region boundary so two region files are written);
   - compaction cut at many points (region and level);
   - damaged bytes, damaged palette name, newer-name section (-> `SAVE_NEWER`), truncated region;
   - **extras preserved**: `save_put_extra` then checkpoint, compact, reopen, `save_get_extra` returns the same bytes;
   - newer-format/newer-data `world.meta` opens read-only and never writes; `min_reader` too high refuses with `too_new`;
   - more than 4,096 sections saved and reloaded (the old cap).
3. `app/app.c`:
   - `import_world` must copy every file for which `save_is_world_file(name)` is true (read the source folder with `opendir`), not a fixed list of four names, and clean up on failure;
   - on `save_open` failure show "needs a newer version" when `A.save.too_new`;
   - `A.readonly = A.save.readonly` at game start;
   - keep the 60 s autosave; make the "SAVE FAILED" toast say what actually failed.
4. `tests/test_app.c`: the import step uses the old file names.
5. README: new world folder layout and "Import Save" description (a world folder now contains `world.meta`, `level.oww` and `r.*.orr`).

### 6.5 Known limits of the v2 design (accepted for now)
- Opening a region scans its whole file once (a short hitch when crossing into a new region on a slow SD card). Fix later by writing an index record at compaction.
- Up to 4 regions cached, so the loaded view must stay within 32 columns (view radius up to 15). The current maximum is 11.
- At most 1,024 "unknown" records per region (the limit of 1,024 regions went away in 1.2.3). Hitting it makes the world read-only for the session rather than risk data loss.
- Section lookup opens the region file each time (same as v1). A cached file handle would speed up world load on the DSi.

---

### The numbers of the rules (after 1.2.5)
A number a player would feel (a speed, a cost, a time, damage, how many) goes in `core/numbers.h`: a line in `GAME_NUMBERS`
with its name, value, lowest, highest, unit, group and what it is, or a row in `MOB_NUMBERS` for a creature. Blocks go in
`BLOCKS` (blocks.c), items and recipes in `PLAIN` and `RECIPES` (items.c). In the game each is a constant, so it takes no
room and no time. Studio-X compiles its own copy with `NUMBERS_LIVE`, where they are variables, and shows them by
themselves; `make test` checks that both ways compile and that every value is inside its range. Names never change once
they are out, since saved lists of changes go by them. A creature with more than 20 health needs `MOB_HEALTH_TOP` in mob.c
raised too, or the build stops: a save drops creatures above it as damaged.

### The DSi's work a frame (from 1.2.4)
Each version records it the same way, so a version that makes it worse shows: build Studio-X's test with the version
(`make -C studio test LIBS="vx=voxel_x:/path/to/Voxel-X"`, 32-bit gcc), run its stress test under callgrind
(`valgrind --tool=callgrind --aspace-minaddr=0x1000000 studio/build/test_studio studio/build/host - 1.2.4`), and add up
the instructions of the functions Voxel X defines, over the run's 3,793 frames. The count is the same on every run.
1.2.3: 2,739 thousand a frame. 1.2.4: 1,984 thousand. 1.2.5 with the number list: 1,952 thousand. 1.3: 1,969 thousand (+0.9%: terrain 7's stones and ores in new land). 1.3.1: 1,958 thousand. Measure on a host folder that holds only the one version: with two, callgrind stops ("BB Retranslation Mismatch").

## 7. Known problems and things that need fixing

### Open
1. **DSi power button / lid close** may lose up to 60 s of edits (autosave interval). Unverified; needs real hardware.
2. **Click latency** up to 50 ms (see 5.3). If it feels bad on hardware, the sim could be ticked from the input path.
3. **Replay limits**: a recording only verifies if started on a world with no earlier edits (it replays from the seed). Since 0.5.1 the in-game toggle warns ("Recording: edited world, may not replay").
4. `core_check()` and `sim_selftest()` are two separate checks; the old one still has its own copy of the movement script rather than going through `sim_step`. Harmless.
5. **Original DS**: not a target (Mason, 2026-12-16). DSi memory peaks at about 10 MB of 16 MB in Studio-X's stress test (1.2.3); an original DS (4 MB) may refuse to start a world, and that is accepted.
6. **DSi polygons** (solved in 0.7.6): the real limit is vertex memory, 6,144 vertices or about 1,536 squares a frame (the 2,048 polygon count is not the one that binds). The view is now drawn round, 32 blocks on Far and 24 on Near, with fog at its edge, and only on-screen squares are sent. The busiest spot measured went from about 2,830 squares to about 1,400, and 150 are kept back for creatures, items and the hand.

7. **Far edge**: the column-slot test loads columns about 2^27 out, where a few block and light sums overflow a 32-bit int (UBSan reports it). Since 1.2.3 every world has an edge 250,000 blocks out at most, so no one can get near it.

### Fixed since this list was first written
- The 4,096-section save cap (save v2, 0.3); the 16-bit block memory re-measure (0.3: about 7 MB on DSi); `build/` in git.
- Light queue and quad pool overflows are now shown: the FPS line reads "lost: N light, N quads" when either is above zero (0.5.1).

### Not measured on hardware
Mason plays every version on a DSi and a PC. These specific checks were never measured or reported:
- Real SD-card power-cut durability, and the DSi power button or lid closing mid-save.
- Both check numbers (Settings > Parity check) taken on a DSi since 0.3.
- Column load times on a DSi. (Frame times are measured now: Settings > Speed test, since 1.9.)
- A 10-minute replay run (gate G5). Since 0.7.5 it can be checked on the machine itself: record in a fresh world, then Title > Check replay.

---

## 8. Roadmap and build history

> This section is the record of each version as it was built, kept for history. What comes next is in [`CHANGELOG.md`](../CHANGELOG.md) (Planned), the Voxel X plan doc and the Voxel X game design document.

Gates are checks that must pass before moving on. Details of earlier gates (G0..G5) are in the Claude Doc.

### M4 Foundation (current)
- M4.1 block states **done**
- M4.2 sim step + replay **done**
- M4.3 save format v2 (section 6)
- M4.4 scale and release checks:
  - 100,000-section host test (power cuts across regions, plus memory use);
  - write down the DSi memory budget with the 16-bit blocks and the v2 `Save`;
  - rebuild Windows and DS; DS emulator run (title, new world, import, edit, save, parity check showing **both** hashes); Wine run;
  - **Gate G6**: all of the above plus tests green.
  - Then update the plan doc and ship 0.3.
  - Done 2026-12-16: 125,000 sections saved and read back, power cuts safe; DSi memory about 7 MB of 16 MB (an original DS may now refuse to start a world); hardware run reported working, Parity check taken as passed.

### M5 Survival core (chosen first slice)
Items and inventory UI with proper stacks (replaces the current block-count inventory, and the save will store items by name), tools and breaking speed, drops, a bigger recipe set, health and damage, day/night cycle, state blocks placed with orientation (logs, stairs, slabs, doors), chest and furnace. **Gate G7.**

0.4 status (written 2026-12-16, branch `survival-0.4`):
- Done: 36-slot inventory with stacks and tool wear, 9-slot hotbar; items stored by name; 16 plain items (sticks, coal, charcoal, iron ingot, apple, 12 tools); digging time by hardness, tool and tier; drops; 20 recipes (5 by hand, 15 at a crafting table); health (20 half hearts), fall damage, drowning, apples heal, no natural regen, death sends you to spawn with your items; 20-minute day with the sky light dimmed at night on PC and DSi; logs placed by face, furnace and chest facing the player; chests (27 slots) and furnaces (smelting, fuel) kept in the simulation for the whole world, so results never depend on view distance.
- Save format 3 (`DATA_VERSION` 2): a new commit record holds health, air, time, spawn, the random state and every chest and furnace, items by name. 0.3 commits are still read (block counts become stacks). A 0.3 world is upgraded when 0.4 opens it, and 0.3.1 then refuses it as too new.
- Replay version 2: 16-byte frames and the whole start state, so replays cover survival. Check numbers: self-check `F6CF6C72` (unchanged), sim `68D7ED94` (new, scripted run is now 1200 ticks).
- Test (gate G7): unit tests, the 1200-tick scripted replay and the app test (creative item picker, survival dig) pass; the 20-minute play test is Mason's to do by hand, or skipped.
- Moved to 0.4.1: stairs, slabs and doors (need non-cube meshing), item entities (drops go straight to the inventory, or are lost if it is full), a lit look for a burning furnace. At most 64 chests and furnaces per world (raised to 1,024 in 0.8.3).

0.4.1 status (written 2026-12-16, branch `survival-0.4.1`):
- Done: up to 64 items on the ground (broken blocks, thrown stacks, craft overflow, chest and furnace contents, death), picked up by walking over them, saved with the world, gone after 5 minutes; they only fall and get picked up in the 3 x 3 columns around the player, so runs do not depend on view distance. Hunger: 20 food points, used by walking, jumping, digging and healing; health regenerates at 18 or more, starving stops at half a heart; apples fill 4. Respawn gives full health and food.
- Shaped blocks: oak and cobblestone slabs (bottom, top, two make a full block), stairs (4 facings), oak door (two halves, open and closed, 4 facings). Meshing emits their boxes as quarter-block quads; collision, the step-up of half a block and the target ray follow the boxes. Lit furnace states glow (light 13).
- Data version 3 (new blocks); the save commit gains a trailing hunger and ground-items section, read only when present, so 0.4 worlds open and are upgraded. Replay version 3. Check numbers: self-check `F6CF6C72` (unchanged), sim `28D56535` (new).
- Test: unit tests for pickup, hunger and regen, saved ground items, the shapes (meshing, walking onto a slab, slab-on-slab, door use and break); the scripted replay and app tests pass. The play test is Mason's to do, or skipped.

### M6 World
Biomes, caves, more ores, trees and plants, water/lava flow, structures. New generator versions must be *added*, never edited (`GEN_VERSION` plus keeping every old generator selectable).

0.5 status (written 2026-12-16, branch `world-0.5`):
- Done: generator version 2 (`GEN_VERSION` 2), added beside version 1, which is unchanged and still selectable (Terrain: Classic on the New World screen; old worlds keep version 1). Six biomes (plains, forest, desert, snowy, mountains, ocean) from temperature and moisture noise plus a mountain boost; cheese caves and worm tunnels, lava in caves at y 10 and below; gravel; coal, iron, gold and diamond ore by depth; tall grass, dandelions, roses, cactus, dead bushes; ice on snowy seas.
- Block updates: a queue in the simulation (up to 512 entries, 64 handled a tick), saved with the world and in replays, only worked in the 3 x 3 columns around the player so runs never depend on view distance. Water (spreads 7, every 5 ticks) and lava (spreads 3, every 30 ticks) with 8 levels and a falling state; water makes a new spring between two; lava and water make obsidian or cobblestone. Sand and gravel drop straight to the ground. Plants pop off without ground and are washed away by liquids.
- Buckets (empty, water, lava), gold and diamond tools, sandstone, ice, snow, obsidian; lava burns and slows, cactus hurts.
- Data version 4 (new blocks, water and lava levels); the save commit gains a trailing block-update section, read only when present. Replay version 4 (the generator version is in the header). Check numbers: self-check `F6CF6C72` (unchanged), sim `CEB8C2A5` (new).
- DSi drawing: plants are only drawn in sections within 20 blocks. Measured with the DS's own culling at DSi view (radius 3), the busiest biome spot sends about 2,630 polygons, about the same as classic terrain's busiest spot (about 2,670); the plan's 1,700 is met at the 16-block view (about 1,140). Mason chose an in-game setting: Settings > View on the DSi switches between 32 blocks (default) and 16, kept in settings.txt and used when a world is opened.
- Moved to 0.6: simple structures (dungeons). Sand falls instantly rather than as a moving block.
- Test: unit tests for version 2 (repeatable, differs from version 1, every biome, the new ores and plants), water spreading and draining, lava meeting water, falling sand and gravel, plants losing ground, buckets in survival, the update queue in replays, and the DSi polygon count; the scripted replay and app tests pass. The play test is Mason's to do, or skipped.

0.5.1 status (written 2026-12-16, branch `finish-0.5.1`), finishing 0.3 to 0.5 before 0.6:
- Generator version 3 (`GEN_VERSION` 3), added beside 1 and 2 (version 2's output is unchanged, hash `FECF138B`): birch trees in forests, spruce in snowy land and mountains, sugar cane by water, pumpkin patches, brown and red mushrooms on cave floors, clay under shallow water, lapis ore below y 32 and redstone ore below y 16, thin snow on snowy ground. Birch and spruce logs make planks and burn. New worlds get version 3; 0.5 worlds keep version 2.
- Water and lava run toward the nearest drop within 4 blocks, as in Beta; with no drop in reach they spread every way as before.
- Recording a replay on a world that already has edits shows a warning. The FPS line shows lost lighting updates and lost quads when there are any.
- Data version 5, replay version 5 (block ids moved). Check numbers: self-check `F6CF6C72` (unchanged), gen 2 `FECF138B` (unchanged), sim `E703ED75` (new, because the scripted run's log states have new ids).
- DSi drawing: the busiest spot stays at about 2,630 polygons (snowy land 2,195 with the thin snow merged), under classic terrain's 2,670.
- Dropped: a low-memory fallback for the original DS (not a target).
- Test: unit tests for version 3's counts, the DSi polygon count, water running toward an edge, sugar cane needing water, and spruce planks; the scripted replay and app tests pass.

0.6 status (written 2026-12-16, branch `mobs-0.6`):
- Creatures in `core/mob.c`: pig, cow, sheep, chicken, zombie, skeleton, creeper, spider, each a box that moves with the player's own collision code. At most 24 creatures and 16 arrows. Only those in the 3 x 3 columns around the player move, so runs still never depend on view distance (a tick now works in the columns around where the player stood when it began, which fixed a case where moving into a new column mid-tick read a column that a small view had not loaded).
- Spawning every second: animals on grass in daylight (up to 8), monsters on a floor in the dark with no light of 8 or more nearby (up to 8), 10 to 24 blocks away. Hostiles despawn past 48 blocks, animals past 96.
- Behaviour: wandering, avoiding drops, jumping one block, swimming; monsters chase within 16 blocks (never in creative); zombies and spiders bite, skeletons shoot when they can see you, creepers explode after 1.5 seconds (radius about 3, chests spill, obsidian and bedrock hold); spiders climb walls and stay calm in daylight unless hit (0.7.3: calm at all times until hit, and bee sized); zombies and skeletons burn in sunlight; lava hurts creatures.
- Combat: a click hits the creature in reach (3.5 blocks, a block in the way stops it). Swords 3 + tier, other tools 2 (and wear 2), hand 1; half a second of immunity after a hit; knockback. Bow: needs an arrow in survival, wears, shoots every 0.75 s; player arrows do 6, skeleton arrows 3.
- Items: porkchop and cooked porkchop (food), leather, feather, string, bone, gunpowder, flint (1 in 10 from gravel), bow, arrows (4 from flint, stick, feather), wool (4 string, or from sheep), mossy cobblestone, spawner.
- Dungeons: generator version 4 (`GEN_VERSION` 4) = version 3 plus a room in about one column in eight, 10 or more blocks under the surface between y 12 and 41: mossy floor, cobble walls (only where there was ground, so caves cut in), a spawner of zombie (half), skeleton or spider, 1 or 2 chests. Chest loot is rolled from the seed the first time the chest is opened or broken (8 rolls: iron, gunpowder, string, bone, apple, bucket, coal, arrows, gold, rarely a diamond). Spawners make up to 2 creatures every 10 to 40 seconds while the player is within 16 blocks, up to 6 near it. Versions 1 to 3 are unchanged (gen 2 `FECF138B`, gen 3 counts the same).
- Saving: creatures, arrows and the bow and spawner timers go at the end of the save commit (read only when present, so 0.5.1 worlds open with none) and in replays. Data version 6, replay version 6. Check numbers: self-check `F6CF6C72` (unchanged), sim `D6C3168A` (new).
- Drawing: creatures are a few coloured boxes (red when hit, white flashes on a creeper about to blow, orange when burning), arrows thin sticks. On the DSi they are untextured, only within 20 blocks, 24 polygons each at most, inside the frame's polygon budget (the busiest spot's 2,627 plus all 24 creatures and 16 arrows stays under the 3,600 sent).
- Not done in 0.6 (most of it done in 0.6.1 below): sheep shearing with shears and dyed wool, saddles, milk, eggs, creeper charge, spider jockeys, creatures following you through doors, a death message. Mob AI was straight-line chasing.
- Test: dungeon count and spawner placement, no dungeons in older terrain, monsters at night, creatures through the replay byte form and a repeated run, a sword killing a pig, creatures and arrows through a save; the scripted replay and app tests pass. Not play-tested: how the creatures look and feel on PC and DSi, creeper blasts, skeleton aim.

0.6.1 status (written 2026-12-16, branch `finish-0.6.1`):
- Path finding (`path_step` in `core/mob.c`): a breadth-first search over 21 x 21 columns round the creature, a step up of 1, down of up to 3, through open doors (aiming at the open side of the doorway), never into lava or cactus. Chasing creatures look again on reaching each block or every 2 seconds (staggered), only when on the ground or swimming. Spiders, slimes and squid go straight. Same order everywhere, so runs repeat.
- New creatures: squid (water, up to 4, dry out on land, ink sacs), wolves (1 in 5 animal spawns in forest and snowy biomes on terrain version 2 and up; a pack within 16 turns angry when one is hit; a bone tames 1 in 3; tame ones sit, follow, teleport past 12 blocks, attack what you hit, never despawn), slimes (below y 40 in one 16 x 16 column in ten, any light, sizes 1, 2 and 4, big ones split into 2 to 4, size 1 only pushes and drops slimeballs), spider jockeys (1 spider in 100).
- Use button on creatures: shears on a sheep (1 to 3 wool, wears the shears), a bucket on a cow (milk bucket), a saddle on a pig, then ride it (sneak to get off; the pig walks on its own as in Beta). Hitting a sheep no longer sheds wool. Chickens lay an egg every 5 to 10 minutes; thrown eggs hatch a chick 1 time in 8. Saddles are in dungeon loot.
- New items: shears (2 iron), egg, milk bucket, saddle, slimeball, ink sac. Shears cut leaves and wool fast; leaves cut with shears drop as leaves.
- Death message from what last hurt you (our own wording). Falling sand and gravel are moving blocks (up to 16 at a time near the player; more fall at once as before).
- Saving: creature extras (size, saddle, collar, rider, target, way point, egg timer), riding, last hurt and falling blocks go at the end of the save commit, read only when present, so 0.6 worlds open. Data version 7, replay version 7. Check numbers: self-check `F6CF6C72` and gen 2 `FECF138B` unchanged, sim `CA6AB27D` (new).
- Drawing: big slimes scale up, saddles and collars are extra boxes, falling blocks are full textured cubes, eggs small white boxes.
- Not done: creeper charge (needs lightning, 0.9), cake for the milk (farming), dyed wool (dyes).
- Test: a zombie gets round a wall and through an open door, shears, milking, saddle and riding (and packing while riding), taming, an egg thrown, squid drying out, a big slime splitting, new creatures and falling gravel through a save and the replay byte form, a fall death message. Not play-tested on PC or DSi.

### M7 Mobs
Done as 0.6 and 0.6.1 above.

### M8 Redstone and the Nether (0.7)
Built on branch `nether-redstone-0.7`.
- Redstone parts: torch (light 14, not a power source) and redstone torch, redstone wire (dust from redstone ore, 4 to 5 per ore), lever, stone button, stone and wooden pressure plates, repeater (delay 1 to 4, use it to change), piston and sticky piston. Recipes as in Beta, with up to 4 inputs a recipe now.
- Power: wire carries 15 from a source and loses 1 a block; a whole wire run is worked out at once (up to 256 wires). Levers, buttons and plates power the block they sit on strongly; a lit redstone torch goes out when its block is powered (an inverter). Repeaters wait 2 ticks per delay step and send out full power. Buttons and plates spring back after a second. Wooden plates also feel items and creatures; stone plates feel the player and creatures.
- Pistons push up to 12 blocks, drop what is at the end of the line as an item, and push the player and creatures. Sticky pistons pull back plain cubes. Breaking a piston head breaks its piston.
- Doors open while powered and shut when the power goes (a powered door keeps its state in the save as `powered=true`).
- Every change runs through the block update queue in `core/sim.c`, so circuits are part of the deterministic run. Code in `core/redstone.c`.
- Nether portal: a 4 x 5 obsidian frame (corners not needed) lit with flint and steel (1 iron ingot + 1 flint). Stand in it for 4 seconds (at once in creative). One block in the Nether is 8 in the overworld. On arrival the game uses a portal within 12 blocks or builds one with a small obsidian floor. Breaking the frame puts the portal out. Code in `core/portal.c`.
- The Nether lives in the same world file, far out at x = 393216 (blocks with x from 262144 up are Nether). Netherrack caves between a bedrock floor and roof, a lava sea up to y 31, soul sand around y 28 to 36, gravel around y 60 to 66, glowstone hanging from the roof. It is made the same way in every terrain version; the overworld's numbers are unchanged.
- (1.9.8: these two are the Ghost and the Revenant Raider now; see FEATURES.md.) Nether creatures: ghasts (fly, keep their distance, shoot fireballs that blow up a little) and zombie pigmen (leave you alone until you hit one, then every pigman within 16 blocks comes for you). Neither takes lava damage. Ghasts drop gunpowder, pigmen cooked porkchop.
- Screens: recipe buttons too long for one line now take two; the recipe list holds every recipe (it had room for 32, there are 53). Recipes that make one item no longer show a stray "1" before the name (a 0.4 mistake). Toasts for lighting a portal and going through. The Nether has a dark red haze and a floor of dim light instead of the sky.
- Saving: time in a portal goes at the end of the save commit, read only when present. Data version 8, replay version 8. Block names can now be up to 64 characters (powered doors needed it). Check numbers: self-check `F6CF6C72` and gen 2 `FECF138B` unchanged, sim `926747CF` (new).
- Not done: fire (flint and steel only lights portals). Wall torches, joined wire, hitting fireballs back and water drying in the Nether came in 0.7.2. Torches never burn out in Beta, so they don't here.
- Test: a lever lights a 14-wire line (15 down to 2), a torch inverter, a repeater on 4 (about 8 ticks), a sticky piston pushing and pulling, a pressure plate pressed and let go, a lever opening and shutting a door, lighting a portal, travel there and back (80 ticks each way, the far portal found or built), the Nether's floor, roof and lava, pigmen or ghasts appearing, a Nether run repeating from its packed state, time in a portal through a save. Not play-tested on PC or DSi.

### Gaps from 0.3 to 0.7 (0.7.1)
Built on branch `fill-gaps-0.7.1`.
- Saplings (oak, birch, spruce) drop from leaves broken without shears (1 in 20) and from withering leaves; oak leaves also drop an apple 1 in 12. Random ticks (3 cells per 16-high section of the 3 x 3 loaded columns each tick, picked by a hash of the tick, not the run's random numbers) grow a sapling in light 9 or more: first `stage=1`, then a tree of the same shape the terrain makes, if there is room. Grass under it turns to dirt.
- Leaf decay: a leaf block updates 10 ticks after a neighbour changes and goes if no log of any kind is within 4 leaf steps (a search in a 9 x 9 x 9 box). Placed leaves are `persistent=true` and never wither.
- Iron door: needs a pickaxe, opens only with power (redstone treats it like a wooden door), not by hand. Stone and sandstone slabs (top and bottom); a slab placed on the same slab makes smooth stone or sandstone. Smooth stone drops two stone slabs.
- New items: paper, sugar, bowl, mushroom stew (6 food, leaves its bowl), clay ball (smelts to brick), brick, lapis, snowball (thrown like an egg; it only pushes creatures). Clay drops 4 clay balls, snow blocks and thin snow drop snowballs (needs a shovel), lapis ore drops 4 to 8 lapis. The brick block recipe (number 19) now takes 4 bricks.
- Jack o'lantern (pumpkin + torch, light 15, faces you). Iron, gold, diamond and lapis blocks, 9 to 1 and back.
- Armor: 4 pieces each of leather, chain (creative only), iron, gold and diamond; points 3/8/6/3 for a full set of 20, less as a piece wears. Damage from creatures, arrows, explosions and cactus is cut by points x 4% (remainders carried, so it is exact over many hits); each piece wears by a quarter of the damage (at least 1). Wear as in Beta (leather helmet 33 to diamond chestplate 384). Armor slots are 40 to 43; only the right piece fits each. Armor spills on death like the inventory.
- Screens: armor row on the HUD (air moves down a row), armor slots and "Armor N/20" on the items screen, creative grid in pages of 54.
- Saving: armor and its damage remainder go at the end of the save commit, read only when present, so 0.7 worlds open. Data version 9, replay version 9. Check numbers: self-check `F6CF6C72` and gen 2 `FECF138B` and the gen 3 counts unchanged, sim `AE408C9D` (new, the packed state and digest now hold armor).
- Not done: chain armor recipe (needs fire, 0.9), armor drawn on the player (there is no player model), snow golems, a sapling's bonemeal (dyes, 0.8).
- Test: an oak grows from a sapling, its leaves wither when the trunk is cut, placed leaves stay, a lever opens and shuts an iron door, a full iron set cuts a zombie hit by 80% and wears, falls go through, boots break when worn out, only the right piece goes in each slot, armor through a save and the packed state, stew leaves its bowl, slabs, the new recipes and a thrown snowball. Not play-tested on PC or DSi.

### Small fixes after 0.7.1 (0.7.2)
Built on branch `fixes-0.7.2`, from the sweep of 0.7.1 and earlier.
- Wall torches (plain and redstone, lit and unlit) are drawn as two planes: one along the wall, one across it with the stick leaning out (shapes `SHAPE_TORCH_S/N/E/W`, textures `T_*_LEAN` and `T_*_LEAN_R`). They are aimed at by a small box by the wall.
- Redstone wire picks one of 16 textures per power state when meshed, by the sides it joins: wire beside it or a step up or down, or a redstone torch, lever, button, plate or repeater. One side or two facing sides make a straight line; none makes a cross. Drawing only: the sim and its check number are unchanged.
- A click on a ghast's fireball within reach (before any creature) sends it back along the look direction at its own speed as `ARROW_FIREBALL_BACK`: it no longer hurts the player, does 20 damage to a creature it hits and bursts there or where it lands.
- Water from a bucket in the Nether is not placed; the bucket comes back empty. Ice broken in the Nether leaves air.
- Check numbers: self-check `F6CF6C72`, gen 2 `FECF138B`, gen 3 counts and sim `AE408C9D` all unchanged. Data and replay versions unchanged.
- Test: torch states and textures, wire in a line, at a corner and alone, a punched fireball turning and killing a ghast, water in the Nether (shown to fail without the fix). Not play-tested on PC or DSi.

### Polish pass (0.7.3)
Built on branch `polish-0.7.3`, from Mason's play notes.
- Recipe book crafting screen (`recipe_book` in app.c): five tabs by `rb_group`, a 9x3 grid of outputs, ingredients with have/need counts, Make 1, Make all (up to 64 while it fits), Other way, and a Can make filter.
- 3D block icons: `build_block_icon` ray-casts each block's shape from the corner and shades top, left and right faces. Liquids and the repeater stay flat; doors show both halves.
- Birch and spruce planks, slabs, stairs, doors, buttons and pressure plates (block ids appended). Tools, sticks and tables take any planks.
- Cactus may not touch a solid block at its sides and grows to three tall; sugar cane grows. Ice keeps 0.98 of the speed per tick.
- Beta walking: speed is pushed in each tick and friction taken after the move (ground 0.546, ice 0.892, air 0.91); a jump goes about 1.25 blocks up and keeps its speed. This changed the self-check to `9D79E90B`.
- First-person hand with the held item.
- Chunk loading: `Platform.usec` lets the app spend a time budget per frame on loading columns and meshing sections (DSi 6 ms, PC 8 ms). On PC, display lists are rebuilt nearest first within a budget, a dusk or dawn light change no longer rebuilds every list in one frame, and quads are sorted by texture once per list. `Column.serial` tells a reused slot from the column that was there before.
- Sponge and cobweb (ids appended): a cobweb scales movement by 1/4 across and 1/20 up and down and zeroes speed, as Beta does, resets the fall height, drops string and is cut 15x faster by a sword or shears. A sponge does nothing, as in Beta. Creative list only.
- Spiders (Mason's change from Beta): box 0.7 wide and 0.5 tall, model halved; they target the player only once hit (like pigmen), day or night, and may spawn in tight spots. No more spider jockeys; a skeleton riding a spider in an older world gets off.
- Check numbers: self-check `9D79E90B`, sim `96BA817F` (block list and spiders); gen 2 `FECF138B` and gen 3 counts unchanged. Data and replay versions unchanged.
- Tests: cactus, ice, jump, wood sets, cobweb walking and falls, a calm spider that bites once hit, and the recipe book making planks on PC and DS layouts. Not play-tested on PC or DSi.
- Left for a 0.7.4 performance pass: saving an evicted column without a stall, faster column generation on DSi, and an on-screen frame-time readout (done in 0.7.4).

### Speed and settings (0.7.4)
Built on branch `speed-0.7.4`.
- Save stash (`save_stash_column` in save.c): a column with unsaved edits that leaves the view is packed into memory (up to 512 sections and 192 KB, covering at most 2 regions) instead of running a full save. `save_load_section` reads the stash first; the next checkpoint writes the stash records ahead of the loaded columns, so newer edits win, then empties it. When the stash and the loaded edits together would need more regions than one checkpoint can hold (`REGION_CACHE` 4), the stash is written in a checkpoint of its own first. The world's `checkpoint` callback now receives the column. The 60 second autosave is still a full save.
- Terrain (gen.c): heights, biomes and the tree list are worked out once per column (`col_info`), not once per section; sections above the highest ground plus 3 skip the cell loop; lattice noise is blended across x once per x,z column (`lat_col`, same sums in the same order); the ore draw is shared by each pair of rows. About 2.2x faster on PC, same output.
- Light: neighbours in the same column skip the column lookup. Mesh: the 3x3 columns around a section are looked up once, block flags are read once per cell, and a section sealed by whole opaque blocks skips the face search.
- PC measurement: a column went from about 1.6 ms (load, light, mesh) to about 1.0 ms. The DSi was measured at about 40 ms per column before; expect roughly half that for the terrain part, not yet measured on hardware.
- Frame time: the FPS line adds the average frame time and the worst frame of the last count.
- Settings: one list (`SETTING_ON` in app.c) with a bit per build. PC: look speed, invert, view, field of view, brightness, hand, FPS and frame time, full screen, vsync. DSi: look speed, invert, view, brightness, hand, FPS and frame time. Pages when more than five. New Scene fields `fov`, `bright`, `show_hand`; new Platform hooks for full screen and vsync. Brightness is a light curve per setting on both builds.
- Check numbers unchanged: self-check `9D79E90B`, sim `96BA817F`, gen 2 `FECF138B`, gen 3 counts. Data and replay versions unchanged.
- Tests: a walk across 80 columns that stashes edits, falls back to a full save past two regions, and finds every edit again in memory and after reopening. The app test pages through the new settings screen. Not play-tested on PC or DSi.

### Built-in mod picks (0.7.5)
Built on branch `speed-extras-0.7.5`. Mason picked items 1 to 4, 13 and 20 to 22 from the mod list in the plan doc, plus a Check replay button and a check of every setting.
- Cave culling (mesh.c, world.c): when a section is meshed, `section_connect` floods its open cells and records, per face, which faces it reaches (`SecSlot.conn`). Sections with under 256 solid cells count as fully open. Each frame `world_cull` walks out from the eye's own open region (`section_reach`), never turning back the way it came, and stamps `seen`; renderers skip sections without the stamp (`WORLD_SEEN`) and creatures, arrows and drops in unseen sections (`world_point_seen`). If the walk can't run, everything counts as seen. Render only: no check number changes. Measured in test_core: 6 caves 126,091 -> 60,444 faces; 6 surface spots on the DSi view 14,645 -> 13,802, busiest 2,748 -> 2,721, so the DSi 32-block view at the surface still needs something else to get under 2,048.
- Nearby edits first: `world_mesh_near` remeshes dirty sections in the 3x3 columns around the player before streaming. Item 4 (time-budgeted loading) was already in since 0.7.3.
- Zoom: `K_ZOOM` (PC C held, a quarter of the field of view, at least 10), DSi Zoom button (20 degrees; gather and the projection switch tan constants). Turning is a quarter as fast while zoomed.
- Minimap (app.c): per column, the top block's colour (the average of its top texture) and height, kept for a 9 x 9 ring of columns and redone when the column's serial or section revs change, a few columns a frame. Shaded by the height to the north. Setting `map=` 0 small, 1 large, 2 off; on the DSi a tap on the map steps through them. The DSi lower screen redraws when you move a block, turn an eighth, or a column changes.
- Readouts: coordinates and facing (both builds), uses left on the held tool, armor points and per-piece wear bars.
- Check replay: `replay_begin/step/end` (replay.c) run the same check as `replay_run` a few ticks a frame. Title > Check replay lists worlds with `replay.orp`.
- Settings check: every setting was traced to where it takes effect on both builds. Fixed: settings were saved only on Back (now on every change), and the PC gave no notice that a view change waits for the next world load. The app test now changes every setting, checks settings.txt after each, checks the scene uses them, and runs the parity check.
- Check numbers unchanged: self-check `9D79E90B`, sim `96BA817F`, gen 2 `FECF138B`, gen 3 counts. Data and replay versions unchanged.
- Tests: culling counts and a sealed room (1 of 392 sections seen) in test_core; settings, zoom, map tap and a recorded replay that Check replay reports as matching, in both app layouts. Not play-tested on PC or DSi.

### Fixes and smoother loading (0.8.1)
Merged to main 2026-12-17. Built on branch `fixes-0.8.1` from Mason's play notes ("spruce planks… looking through the world", "stepping over chunks is still tanking fps") plus a bug hunt.
- Whole cubes drawn as shapes (SHAPE_BLOCK: birch and spruce planks, iron/gold/diamond/lapis blocks, jack o'lantern, double slab, pistons) took the light of their own cell, which is 0 inside an opaque block, so they drew black. Each face now takes the light of the cell it faces (`shaped_pass` in core/mesh.c).
- Streaming: `world_stream_part()` loads a column in parts (start, one section, then light), the app's time budget runs parts. Host timing on a walk at radius 3: worst frame 491 -> 275 microseconds; on the DSi a column took longer than a frame. Results identical to `world_stream()` (tested). A part-loaded column that leaves the view is dropped.
- Map: rebuilds a column only when its blocks change (`Column.edits`), not on every remesh, and reads sections directly.
- 0.8 leftovers: bone meal on grass (128 walks), Beta sheep colours, wool regrowth on grass, creatures trample farmland, cocoa beans (item, brown dye, dungeon chest loot added after the old loot so other loot is unchanged).
- Bugs fixed: redstone wire breakable; torches/levers replace tall grass or snow; doors drop when unsupported; water stopped by ladders, signs, sugar cane; saved wheat item no longer read back as the crop; unstackable items picked up one per slot; 64-bit distances for despawn and screen closing (overflow after the Nether).
- Data version 12, replay version 12 (cocoa beans). Check numbers unchanged: self-check `9D79E90B`, sim `BC917A5F`, gen 2 `FECF138B`, gen 3 counts.
- Beta differences found and left as they are for now: slabs craft 6 (Beta 3), signs craft 3 and ladders 2, bookshelves drop 3 books (Beta none), beds and paintings take white wool only, cake bite 3 food, obsidian hardness 25, ladders burn. (Brown mushroom light and torches on fences were fixed in 0.8.2.)
- Tests: test_fixes081, test_left081, test_bugs081. Not play-tested on PC or DSi.

### Bug hunt (0.8.2)
Built on branch `fixes-0.8.2` (joined from `082-bugs`), from Mason's ask for "more bugs and code optimizations".
- Torches and redstone torches stand on fence posts and drop when the fence goes.
- Aiming at tall grass or a snow layer puts a painting or trapdoor in its place, against the wall ahead.
- Flowing water and lava no longer wash paintings away.
- Sugar cane pops off as soon as its water or the block under it goes (a block update, not a random tick).
- An explosion gives at most one door per door, and a bed always gives one bed even when only its head half is caught.
- Brown mushrooms give light 1, as in Beta. Self-check unchanged.
- Aiming: the ray could cross two cell walls in one step, so blocks went on diagonally and torches, wire and levers failed at edges and corners. It now walks every crossed cell in order.
- Saves: the item name table held 64 names, so a 65th kind of item (inventory, chests, drops) was lost on reload. Now 512. Saves from 0.8.1 still load; a save with more than 64 kinds won't open in a 0.8.1 build.
- Furnace: moving the output onto a different stack no longer swaps that stack into the output slot.
- Shears break placed leaves and dyed wool at shear speed.
- An unopened dungeon chest blown up while every entity slot is in use spills its loot instead of losing it.
- Creative pick refuses a piston head.
- Left as design calls or small Beta differences: doors, cake and beds go on any solid block (Beta: full cube); flowers and saplings can't go on farmland; buckets stack to 16 (Beta 1); diamond ore can't be smelted; pressure plates can't go on fences; tame wolves can't be fed; no double chests; mobs don't wear tools down; whether broken ice leaves water; plus the 0.8.1 list (slab, sign and ladder yields, bookshelf books, white-wool beds and paintings, cake bites, obsidian hardness, ladders burn).
- Tests: test_bugs082 (each check fails without its fix). ASan and UBSan builds of the core and app tests show no errors. Not play-tested on PC or DSi.

### Speed pass (0.8.2)
Built on branch `082-speed`, joined into `fixes-0.8.2`. Aimed at the DSi's frame drops when walking into new ground; the PC runs the same core code. Every change gives the same results: same meshes (every quad, in order), light, cave culling and map pixels.
- Minimap (app.c `draw_map`): drawn a row at a time, each column looked up once per run of up to 16 spots instead of twice per pixel (each lookup did four divisions, which the DSi does in software), pixels written straight in, and only the frame filled, not the area under the map. Host: 3.22 million instructions per redraw of the small DSi map down to 0.63 million. While walking the lower screen redraws every few frames, so this was the largest single cost in a walking frame.
- Column lookups (world.c): the slot is found by a subtraction from a multiple of the view width kept beside the centre (`wrap_x`, `wrap_z`), not by two `%`. Every block read goes through this (creatures, light, meshing, culling), about 2,000 lookups a sim tick and several thousand a frame while loading. On x86 it makes no difference you can see; on the DSi each `%` was a call into a software divide.
- Block tables (blocks.c, built at the end of `registry_init`): `BLOCK_FL` (air, opaque, shape, snow layer, wire, whole cube, leaves), `LIGHT_COST`, and `state_base` answers (it used to search up to a hundred blocks for a block in a non-default state, which creatures ask for every cell they look at when finding their way).
- Meshing (mesh.c): rows of bits mark cells that may show a face and neighbours that hide one, so the face search skips empty slices and looks only at cells that can have a face; the merge visits only set entries; shell rows above and below are copied, not looked up cell by cell; the shaped pass and cave-culling graph read the tables. Host: 85 to 52 microseconds a section on average, worst 1 in 100 138 to 103.
- Light (light.c): costs from the table, the sky/block channel as a shift instead of a branch, the flood remembers the column it is in, border seeding walks by index and skips cells with light 1 or less (nothing could cross), empty sections skip the lamp scan. Host, the light part of loading a column: 150 to 92 microseconds on average, worst 1 in 100 220 to 150.
- Cave culling (mesh.c `column_reach`): the eye's open region is remembered while the column's load and edits are unchanged, so the flood over up to 4,096 cells runs only when the eye leaves the region or a block changes. Host, standing: 340,000 to 87,000 instructions a frame for `world_cull`.
- DSi draw (plat/ds/main.c, not built here): `gather` uses the frame's frustum instead of working out sines and cosines again for every section. Same sections pass.
- Whole app frame, DSi layout, walking at 4 blocks a second over new ground with a clock 25 times slower than the host's (the DSi's budget): average 303 to 153 microseconds, middle 245 to 85, worst 1 in 10 581 to 380, worst 1 in 100 675 to 438. Instructions for 600 walking frames: 2.88 to 1.20 billion. Standing and turning: 190 to 83 microseconds a frame. Not measured on a DSi; the divide savings come on top of these.
- Memory added: about 7.7 KB of static tables and buffers (block tables 2 KB, mesh bit rows 5.1 KB, culling memo 0.5 KB), 8 bytes in World, 64 bytes more stack in mesh_section.
- Looked at and left: terrain generation (about 40 microseconds a section on the host, already split into parts and worked over in 0.7.4; the cave lattices are exact integer blends that cannot be reordered), the sim with 24 creatures (13 microseconds a tick on the host, mostly path finding and block reads, which the two changes above help), splitting a column's light over frames (the column would show half-lit for a frame and creatures could spawn by that light), drawing the DSi buttons only when the lower screen changes.
- Check numbers unchanged: self-check `9D79E90B`, sim `BC917A5F`, gen 2 `FECF138B`, gen 3 counts. Data and replay versions unchanged.
- Tests: test_speed082 compares meshes and light (lean and full, terrain 1 and 4, after 400 mixed edits) and the cave walk from 15 heights against 0.8.1's numbers (`7FCBCB10` for meshes and light, `6740A5BF` for the cave walk). With the bug hunt's brown mushroom light the joined build gives `96E08983`; with that light set back to 0 the faster code still gives `7FCBCB10`, checks the tables against the block list and column lookups far from the start. Not play-tested on PC or DSi.

### New menus and the username (1.2, second part)
Built on branch `world-screens` (merged to main 2026-12-24) from Mason's asks of the same day. Nothing in core/ changed, so the parity numbers stay as they are.
- **Code:** app/app.c (new screens, username, the PC scene's loading `pano_*`), app/pano.c and app/pano.h (the place, seed 1565, and the way the DSi's picture moves), tools/title_pic.c (draws the DSi's picture on a PC into plat/ds/title_pic.h), plat/win/main.c (`draw_veil`), plat/ds/main.c (`still_setup`, `still_show`).
- **PC:** after the menus are up the place loads in up to 6 ms a frame into the world memory a game would use, and is let go before a world opens. The scene is an ordinary one with no creatures, no hand and a dark veil.
- **DSi:** tools/title_pic.c casts a ray per pixel through the same place (256 x 384, 256 colours) and writes plat/ds/title_pic.h, which is part of the DSi program (about 97 KB). `make title-pic` makes it again; `make test` fails with that advice when the terrain, light, sky or textures change what it should show. It is copied to video memory once, before anything else loads. It lies on layer 3 of each engine: 64 KB in VRAM bank E for the top screen and the last 32 KB of bank C for the bottom one; the hardware does the zoom and drift. The top canvas moved to 0x06020000 to make room.
- **DSi, menus in a world:** the last 3D picture stays on the top screen (`Scene.hold`), since nothing new is sent.
- **settings.txt:** `username=` (only once set) and `movingmenu=`.
- **Username:** goes into `player_list[0]` when a world opens; never set, the world keeps the name it had.
- **Terrain names** (`terrain_list` in app/app.c): Default = GEN_VERSION, Beta = 1, Classic = 6, which shows by itself now that GEN_VERSION is 7 (1.3).
- **Quad textures:** done in 1.3.1: 512 textures, the ninth bit in the top bit of `Quad.h` (read with `QUAD_TEX` and `QUAD_H`, set with `quad_tex_set` after h). Past 512, give the DSi texture pages.
- **Old whole cubes drawn as shapes:** done in 1.3.1 (19 blocks are SHAPE_CUBE now; pistons stay SHAPE_BLOCK).
- **Checks:** `test_menus12` in tests/test_app.c on both layouts; worlds made by 1.0 and by 1.1 opened before and after with the same blocks, player and items. Up to 1.2.3 the DSi cast the rays itself, 5 ms a frame, and kept the picture in `title.pic`. On Studio-X's stand-in DSi that took 981 title frames (16 seconds; a real DSi is likely slower) and began again whenever a world was opened or the game closed first, so Mason never saw it on their DSi (2026-12-24).

### The last Beta gaps (0.9.7)

Built on branch `gaps-0.9.7` from Mason's "plan out 0.9.7 properly and better than 1.7.3 beta" and his pick "Only the 8 gaps", in three parts side by side on 3cd976e.
- **Code:** core/rules.c (difficulty, creature falls and drowning, mushrooms), core/paint.c (26 paintings, sizes, art), app/looks.c (painting and turned-sign drawing helpers), core/stats.c (statistics beside the Sim, never in its digest; `stats.txt` per world and in the data folder), large chests in core/sim.c, smooth lighting in core/mesh.c (`World.smooth`, `quad_smooth`).
- **New:** blocks brown cap, red cap, mushroom stem (drawn as shapes, so their textures sit past 64); 12 turned-sign states and 64 painting-cell states; `OP_DIFFICULTY`, `OP_SORT`, `OP_MATCH`; settings `S_SMOOTH` (PC, World tab). DATA_VERSION 16, REPLAY_VERSION 16.
- **Checks:** sim digest 85BD1238 (the three new blocks moved the state ids; the rules change nothing in that run), self-check 9D79E90B, texture checksum 22E1A94E with 208 textures. All terrain lines unchanged.
- **Costs:** smooth lighting on PC +61% quads (about 634 KB more mesh). DSi: flat, since smooth light needs about 1,500 near quads against the 1,350 the ground gets. Paintings: 16.5 KB DSi VRAM. A huge mushroom grown with bone meal is one hitch of about 58 ms on the DSi (relighting 49 blocks).
- **Choices made here:** Easy halves monster hits (+1), Hard x1.5; Peaceful keeps food full; slimes and ghast fireballs scale with difficulty, dispenser arrows don't; Move matching takes from the hotbar too; a large chest still draws as two chest blocks; standing signs turn 16 ways, wall signs 4; using a sign with anything but dye or glowstone opens it to write again.
- **Mushrooms and the light:** Beta pops a mushroom off in light of 13 or more. Terrain 6 sets some mushrooms under trees where the sky light is still 13 or more, so here a mushroom pops off only under open sky or by a lamp; a tree's shade keeps it. The terrain itself is unchanged. In a sample of 6 areas per terrain this leaves 0 of 642 terrain 6 mushrooms and 3 to 4 of about 1,050 in terrains 3 to 5 popping off (was 238 and 17).
- **For Mason:** paintings pick among the largest that fit (Beta may pick among all that fit).

### The visual pass (0.9.6)

- **Code:** core/tex.c (all 204 textures and 114 icons, redrawn; `tex_tinted` names the 4 pale textures that take a biome colour), core/tint.c (a 17 x 17 grass and leaf colour table per column, made when the column loads, not saved), app/fx.c (particles, the 10 crack stages and shadows; it only reads the Sim and has its own random numbers), and the sky in app/app.c (`sky_look`, the dome, sun, moon, stars and clouds, with its own hash).
- **Drawing:** the PC tints when it builds its display lists; the DSi tints per quad through a 32 x 32 multiply table. core/mesh.c is unchanged.
- **DSi limits:** things (creatures, drops, cracks, shadows, particles, the hand) stay inside the 150-quad reserve, with 6 always kept for the hand. The sky draws last, from what is left, at most 48 quads. DSi polygon IDs: cracks 8, shadows 9, particles 10 and 11, sky 20 to 24. Extra VRAM: about 6.5 KB.
- **Settings (PC only, World tab, since Video is full):** Particles (All, Fewer, Off) and Clouds (Off, Flat, 3D).
- **Checks:** `test_tex096` pins the texture and icon checksum (11E70927); `test_fx096` and `test_sky096` check caps, costs and that the Sim is untouched. Sim digest, self-check and every terrain line are unchanged.
- **BlocksDS 2.0.2 audit fixes:** the DSi's millisecond clock no longer wraps after about 20 hours and uses the real 59.8261 Hz; texture, screen and sound setup are checked (a clear message for textures and screens, the game goes on silently without a sound channel); `ow_nds_storage` rejects an empty buffer; the error screen stops sound and its timers first; a bad texture number can't read past the texture table; Makefile.ds takes its banner version from app.c, depends on every header, passes PICOSPEC to the link and has `clean`; CI pins BlocksDS and fails if no ARM7 program is found.
- **Not done here:** the grass side's fringe is a fixed green (Beta tints an overlay); particles are plain coloured squares, not texture pieces; no rain splashes or footstep bits; no moon phases.

### Terrain 6 and the loading map (0.9.5)
Built on branch `terrain-0.9.5` from Mason's "Merge and start 0.9.5" (the terrain overhaul for new worlds only; the preview map left out at his word) and his ask for a setting "to see the world load in map square while it generates", in three parts side by side on one base commit that set out the interface (core/gen6.h).
- GEN_VERSION is 6: new worlds use terrain 6 (core/gen6.c for land, climate, biomes, surface, plants and trees; core/gen6_under.c for caves, lakes, springs, ore veins, dungeons and the Nether's fire and mushrooms). Terrain 1 to 5 and their check numbers are unchanged; New World's classic choice still makes terrain 1. Once 0.9.5 ships, terrain 6's output must not change (a change means a terrain 7).
- Land: fixed-point gradient noise on a grid every 4 blocks with a light domain warp; continentalness, erosion and ridged peaks; a coarse 3D noise (4 x 8 x 4) above sea level + 2 in hills and mountains for cliffs and small overhangs; rivers where a river noise crosses zero, carved to sea level - 1. Heights from about 30 (deep sea) to 122.
- Biomes: Beta's 11 by temperature and rainfall plus ocean, beach and river, with jittered borders; new helpers gen_biome_at, biome_snowy, biome_dry and biome_wolves so weather, snow and wolves work for every terrain version.
- Under: worm caves from about 1 chunk in 6 (rooms, branches, lava at y 10 and below, never beside sea or river water or under sand), blob lakes (water on the surface, frozen in cold biomes; rare sealed lava lakes), ore veins at Beta's counts and heights, springs set in rock with one open side, dungeons under y 56 only where a cave opens into them, Nether fire and mushrooms for terrain 6 only. g6_open answers whether caves or lakes remove a ground block, so nothing is placed over a hole.
- Springs flow: a random tick on a liquid source with air beside or below it, in a terrain 6 world, schedules its update (core/sim.c), so a spring starts flowing within a minute or so of being near. Terrain 5 worlds and the self-test are untouched.
- Map while loading (app/app.c): Settings > Map tab, saved as `loadmap=`, on by default, PC and DSi. One cell per column, a dark checker until a column loads, a white dot on the spawn column, Nether columns red; the % and bar sit under the square. On the DSi the square skips the background under it, so a loading frame is about 3.8 ms cheaper (7.9 ms against 11.8 ms).
- DSi cost (ARM9 instruction counts under qemu, 2 cycles an instruction): a section of new ground about 2.2 ms for the land plus about 2.7 ms for caves, ores and springs (terrain 5: about 5.4 to 9 ms with its caves); a column's once-only work about 2.8 ms (4.1 ms when columns are far apart). The first column after a jump (spawn, a portal) costs 10 to 20 ms once, building the caves and lakes within reach.
- Fixed at the join: snow no longer lands on a frozen lake's ice.
- Differences from Beta 1.7.3: rivers are level water at sea level - 1 that mostly reach the sea (a few loop into ring lakes) and don't run downhill; biome borders are speckled at a 2-block scale; bedrock is flat at y 0; caves reach about 4 chunks (Beta searches 8); ore veins are lines of points rather than blobs; lakes about 1 in 23 chunks; dungeons need 3 to 24 open wall cells; no ravines (Beta 1.7.3 has none).
- Tests: test_terrain095, test_under095 (test_core.c), test_load095 (test_app.c). Checks unchanged: sim digest 8C161A52, self-check 9D79E90B; terrain 6 lines pinned in CI.

### DSi speed pass, floating snow and quality of life (0.9.4)
Built on branch `dsi-0.9.4` from Mason's ask for "a dsi speed pass, optimizing and getting everything right for it", plus his later notes ("Sprinting, auto jump as a toggle, other small fixes like that", "snow floats on no blocks everywhere"), in three parts side by side.
- Light and loading (core/light.c, core/world.c, core/gen.c, stream_and_mesh): a new column's light is a job run in steps (light_begin / light_step, work units of about 1 us of DSi time); the column stays unloaded until the last step, so it is never drawn or simulated with half-done light, and the finished light is cell for cell the old one-go light (68.8 million cells compared, 0 differ). spread() rewritten (about 2x). world_stream_units gives a deterministic budget; the DSi loads 5000 units a frame. Sections carry a may-hold-a-lamp bit. Generation cheaper with the same output (Nether pinned).
- Meshing, ticks and screens (core/mesh.c, core/sim.c, core/world.c, app): still liquid skips the face search, the shaped pass visits only shaped cells, cave culling works on bit rows, world_get remembers the last column, blasts gather their block entities once, mix32 hashes words, relights skipped where nothing can change. Meshes, cave links, blasts and busy ticks hash the same as before (verified on 0.9.3 and again on top of the snow fix). Toasts wider than the DSi screen wrap; the app counts any text drawn past a screen's edge and the tests require 0.
- DSi estimates (qemu instruction counts, 2 cycles each at 133 MHz), before and after: column light 12-15 ms in one frame to about 6.4 ms over 3 frames (Nether up to 49 ms to about 15 ms over 5 frames); worst loading frame now under 7 ms; section meshing 10.5 to 9.1 ms average, 21.3 to 12.8 ms worst; one TNT 80.9 to 35.4 ms, a 27-TNT chain's worst tick 134.5 to 64.8 ms; busy tick 4.4 to 3.0 ms; music mixing 4.6% to 3.5% of the ARM9. Busiest view still 1,480 of 1,536 quads. Memory about 8 to 8.5 of 16 MB.
- Floating snow: caves cut up to the surface on dry land and thin snow was then placed on top regardless (about 1 snow cell in 13 hung over air). Fixed for gens 3 to 5 with one rule, sim_snow_holds (solid full blocks and leaves, as Beta), used by generation (cave_cut re-runs the cave test for the cell below), snowfall, block updates and a random-tick check that clears old floating snow in saved worlds. Only snow cells changed (hash of gens 1-5 with snow as air unchanged); terrain hashes re-pinned with notes. Snow that breaks drops nothing, as Beta.
- Quality of life: sprinting (SIM_SPRINT, 1.3x, stops when sneaking, flying, riding, swimming, at food 6 or less or against a wall; 7 tiredness a tick), auto-jump (SIM_AUTOJUMP, a 1-block rise only), toggle sneak, view bobbing, pick block, PC sprint FOV kick, PC Keys tab (settings tabs now 20 px apart). Beta sneaking was missing: 0.3 speed and no walking off edges.
- Not measured on hardware: real DSi frame times. Floating tall grass and flowers over cave openings remain (same cause; left for the terrain overhaul). The 64-bit divide in fx_div and meshing (about 9 ms a section) are the biggest DSi costs left.
- Tests: test_light094, test_dsi094, test_qol094 (test_core.c), test_dsi094_app, test_qol094_app (test_app.c). Sim digest 8C161A52 and self-check 9D79E90B unchanged; no data or replay version change.

### Finishing everything before 1.0 (0.9.3)
Built on branch `finish-0.9.3` (merged to main 2026-12-17) from Mason's ask to "review every little left over and complete .1-.9's missing features, blocks and bugs", in three parts side by side (a Beta 1.7.3 parity check, the known leftovers, a bug hunt through 0.3 to 0.8).
- Parity check: every block's hardness, tool tier, light and drops, every item, recipe, smelting entry, stack size and durability, and the creatures' health and drops were checked against Beta 1.7.3. Added: the locked chest (B_LOCKED_CHEST, the only new id; light 15, vanishes on its first random tick), player suffocation (HURT_SUFFOCATE 12, "You suffocated in a wall"), swords dig 1.5x, shears keep tall grass, ferns and dead bushes, a powered repeater gives light 9, note blocks and jukeboxes burn, redstone torch burnout (the 8th turn-off in 100 ticks; core/redstone.c), every plain item in the creative list, and Beta's 16 achievements (core/achieve.c; kept in settings.txt as `achievements=`, a toast, Pause > Achievements; not in creative).
- Leftovers: liquids flow into fire and put it out (liquid_open only; open_cell is unchanged), a bucket poured over fire, rain checks a fire's 4 sides, primed TNT's hop (Beta's near-north quirk kept) with drag and block collision, blasts push creatures, vehicles, falling blocks and lit TNT, a daytime thunderstorm counts as darkness 10 for monster spawning, lava lights beds and dead bushes, saplings within 2 blocks (big oaks 5) of the loaded 3 x 3 edge wait, leaves near the edge no longer decay, getting off under a low roof finds a clear cell (ride_unstick), "Minecart with Chest", and MOB_MAX 32 split into 24 creatures and 8 vehicles.
- Bug hunt: a portal frame built over a chest, furnace, dispenser or jukebox spills it (sim_drop_ent); a new chest takes over any leftover entry empty; dispensed arrows keep their mark through packing; armor reduces dispenser arrows; returning from far out in the Nether is clamped into the overworld. Address and undefined-behaviour sanitizer runs found nothing else.
- Formats: DATA_VERSION 15, REPLAY_VERSION 15 (the packed Sim grew by falls' sideways speed, torch burnout and 8 more creature slots). Worlds saved by 0.9.3 open read-only in 0.9.1; older replays don't play. Sim digest 8C161A52 (was 955D3B09): the new block id moved the non-default state ids by one; old terrain is the same block for block (terrain hashes re-pinned after checking the id shift). Self-check 9D79E90B, gen 2 FECF138B and the gen 3 and gen 5 lines are unchanged.
- Checked: every "Not done", "Left for later" and "Missing" line from 0.3 to 0.9.1 is now done, except the deliberate ones (chain armor until chains, armor drawn on the player, snow golems, villages and structures after 1.0, file-format docs).
- Left, needing a terrain 6: Beta's 11 biomes (6 here), water and lava lakes, cave springs, Nether fire, mushrooms and lava springs, the dungeon count. Also left: a statistics screen, carved pumpkin faces and facing, creatures suffocating.
- Possible Beta design calls for Mason (unchanged): armor doesn't reduce fire, lightning, fall, lava or drowning damage; creatures take no fall damage and don't drown; mushrooms don't spread; cactus doesn't destroy items; blast damage is distance x 3; food stacks to 64 with 1.8-style hunger; leaves and water dim light by 2 (Beta 1 and 3); wooden slabs burn; mob caps are lower for the DSi.
- Tests: test_parity093, test_left093, test_bugs093 (test_core.c).
### Controller and touch (0.9.2)
Built on branch `controls-0.9.2` (merged to main 2026-12-17) from Mason's ask to "do the controller and touch things as 0.9.2".
- Controller: XInput loaded at run time (xinput1_4, then 1_3, then 9_1_0), so the exe imports nothing new and starts without one. First connected pad, empty slots polled once a second (hot-plug), ignored while the window is in the background. It becomes the same K_ bits as keys, so SimIn and replays are unchanged, and it never sets Input.key, so it can't be stored as a binding. Right stick: about 21% dead zone and a curve between straight and squared, 130 to 400 degrees a second. Rumble on hurt and blasts within 16 blocks.
- Menus: one focus model (nearest target in the pressed direction, wrapping) shared by the controller, PC arrow keys and the DSi d-pad, with held-direction repeat; every inventory, crafting, chest, dispenser and furnace slot takes focus (yellow ring). New PC-only Gamepad tab: `pad_look`, `pad_invert`, `rumble` in settings.txt, plus the button layout.
- Touch: slot-to-slot drags (by Move mode), swipes for the recipe grid, lists and settings tabs, 5 px tap slop, the X close button 19 x 16, slider - and + 16 px wide, DSi drag-to-look from y 28. PC touchscreens arrive as clicks; hover only moves focus.
- Keys: load_settings keeps unclashed bindings when two clash; Alt and F10 arrive as normal keys (Alt+F4 still closes, Alt no longer opens the window menu); the middle mouse button is bindable. This changes ow-core/plat/ow_win.c in the pinned copy; it needs carrying to the Studio-X main copy.
- Not measured: controller hot-plug.
- Tests: test_controls092 (test_app.c). Checks unchanged: sim digest 955D3B09, self-check 9D79E90B.

### Sound, music, bugs and speed (0.9.1)
Built on branch `sound-0.9.1` (merged to main 2026-12-17) from Mason's ask for "the sound track for everything as a 0.9.1 as well as another little pass for bugs" and how performance looks, in four parts side by side after one commit set out the audio interface (app/audio.h).
- All sound and music is original and made in code: nothing is sampled, and nothing copies Minecraft's sounds or its soundtrack. The discs are our own pieces that keep Beta's item names ("Disc 13", "Disc cat").
- Sound effects (app/sound.c, core/sfx.c): 72 effects synthesized at start-up (464 KB) for steps and digging by material, placing and breaking, hurt, every creature, explosions and fuses, fire, lava, water, rain, thunder, doors, chests, buttons, levers, plates, pistons, bows, eating, pick-ups, tools breaking, portals, minecarts, boats, dispensers, note blocks (instrument by the block below, as in Beta) and jukeboxes. 16 voices, volume by distance. The Sim keeps a list of the tick's sound events that is never saved, packed or hashed, so the sim digest is unchanged.
- Music (app/song.c): 12 songs composed in code on a 6-voice integer synth: Title, Day 1-4, Night 1-2, Nether 1-2, Creative 1, Disc 13, Disc cat, 2 to 3 minutes each, varied a little by seed. Songs come with quiet gaps of 2 to 5 minutes, as in Beta; a playing disc holds them. `make sounds` writes every song to build/sounds/ as WAV.
- Settings > Audio (PC and DSi): Master, Music and Effects volume (100/70/100), in settings.txt as `master=`, `music=`, `effects=`.
- Output: Windows through winmm waveOut (22050 Hz, about 140 ms of buffers, no thread); DSi through one looping libnds sound channel at 16384 Hz, refilled after each VBlank and timed by ARM9 timers 2 and 3. The CI's ARM7 (arm7_minimal) serves libnds sound.
- Bug fixes: dying while riding put you back in the vehicle; dispenser arrows, snowballs and eggs never hit the player and counted as the player's shots (angering wolves and pigmen, breaking boats in creative); a fire lit while the update list was full burned forever; TNT showed grey and note blocks and jukeboxes as stone on maps; "Riding" showed when getting off. New hurt kind HURT_ARROW (11).
- Speed (DSi; the host barely changes because x86 divides in hardware): terrain no longer divides per block (about 2.6x cheaper), frustum test 2.7x cheaper, meshing about 17% and lighting about 20% cheaper, ticks 10-15%. On the DSi, a frame that spent its time loading meshes nothing, and the next frame meshes first. New block flag BFL_EMIT.
- Where performance stands (DSi numbers from ARM9 instruction counts under qemu, at 2 cycles an instruction): a section of new ground about 6 ms, lighting a new column about 18 ms (the biggest cost left), meshing a section about 10 ms (22 ms worst), game tick about 2 ms calm and 4 ms busy, a TNT blast tick about 76 ms (one dropped frame), music about 4% of the ARM9. Busiest gen-5 view 1,480 of 1,536 quads; memory about 7 of 16 MB. PC: section 40-47 us, mesh about 57 us, tick 8-17 us.
- Left for later: water and lava don't wash fire away yet, rain only puts out fire under open sky, primed TNT doesn't hop or get pushed (all three done in 0.9.3), splitting a column's lighting across frames (0.9.4). Nothing of 0.9.1 has been heard on a DSi or in melonDS yet.
- Tests: test_sound091, test_song091 (test_app.c), test_bugs091, test_speed091 (test_core.c). Checks unchanged: sim digest 955D3B09, self-check 9D79E90B.

### Fire, TNT, weather, boats, minecarts and more (0.9)
Built on branch `world-0.9` from Mason's "Start 0.9" and merged to main 2026-12-17, in six parts side by side after one commit set aside every new id (STATE_MAX went from 512 to 1024).
- World picker (Play, Rename, Info, Delete) on PC and DSi; PC key rebinding in Settings > Controls (settings.txt `key_<action>=`).
- Terrain 5 (GEN_VERSION 5): ferns in the snowy biome, big oaks (1 oak in 10, also from saplings). Terrains 1 to 4 are unchanged. Cookie recipe.
- Fire (core/fire.c): Beta's spread and burn tables, ages 0-15, burns forever on netherrack, lava ignites, burning player and creatures, flint and steel on any face, fire in an obsidian frame lights the portal. Rain puts out fire and burning. TNT (primed TNT rides the falling-block slots, FALL_MAX 32). Nether beds explode (power 5).
- Weather (core/weather.c): rain and thunder spells from a hash of seed and time (not the Sim's rng), snow builds up in snowy land and freezes still water, lightning (fire, 5 damage, charged creepers, pigs to pigmen), darker sky, sleep in thunderstorms.
- Rails and vehicles (core/ride.c): rails with Beta's joining logic, slopes and curves, powered and detector rails; boats, minecarts, storage and powered carts (MOB_BOAT, MOB_MINECART; a storage cart's slots are an ENT_CART record).
- Music (core/music.c): note blocks (ENT_NOTE), jukeboxes and discs (ENT_JUKEBOX), dispensers (ENT_DISPENSER, 9 slots). Floating notes as in Beta; sound came in 0.9.1.
- DATA_VERSION 14, REPLAY_VERSION 14. Sim digest 955D3B09 (the new blocks moved variant state ids, as in 0.8); self-check 9D79E90B and the gen 2 and gen 3 numbers are unchanged. New: `gen 5: ferns 784, dead bushes 27, tall grass 1941, big oaks 6, small oaks 78, oak logs 392`.
- Chain armor stays uncraftable in survival (Beta's recipe uses fire). Mason, 2026-12-17: it becomes craftable from chains when chains are added after 1.0.
- For Mason: a punched boat drops the boat item (Beta drops planks and sticks only on a crash; since 1.9.8 a boat never breaks in a crash); rain spells last 0.5 to 1 day as in Beta's code.

### Explored maps and more block entities (0.8.3)
Built on branch `083-map`: two leftovers.
- Held map (core/map.c, app.c): Beta's explored map. A crafted map is blank (`Slot.used` 0). The first tick it is held in the overworld, `sim_step` gives it the next number (`Sim.map_next`, used = number + 1, so the first is map_0); a map stacks to 1, and moves, drops and chests keep the number. The first time its picture is wanted it gets its area: 128 x 128 blocks, one block a pixel, on Beta's grid of 128 (corners at -64, 64, 192 ...) around the holder. While held, each tick looks at a sixteenth of its pixel columns (all of them in 16 ticks, under a second) within 64 blocks, on loaded ground only, and stores Beta's map colour and shade (14 colours x 4 shades, one byte a pixel, 0 = not seen; lit from the north, water lighter when shallow; glass, torches and the like show what is under them). Walking away keeps what it saw. The sheet is 128 x 128 in the middle of the PC screen and on the DSi lower screen, with its number in the corner and the player as a dot with a red line the way they face (a white dot on the edge when off the map). The Nether shows the bottom-screen map as before and a blank map stays blank there. The Settings > Map minimap is unchanged.
- Map files: `map_N.dat` in the world folder (16,404 bytes: header with the area, 16,384 pixels, CRC), written after each successful save (through `map_N.tmp`; a reader takes the .tmp when the .dat is damaged), never in a read-only world. When a world opens, the map count moves past any map file already on disk, so a save cut short never hands a number out twice. Only 4 maps are kept in memory (about 66 KB); the least recently used is written and dropped.
- Block entities: `ENT_MAX` 64 -> 1024. A new one still takes the first free entry, so every existing run keeps its digest. The commit record limit went from 42,000 to 240,000 bytes (1,024 full chests are about 215 KB).
- Saves: data version 13. The commit gains `u16 map_next` after the bed; worlds from 0.8.2 open with it 0 and their maps become blank maps that start fresh where first held. A 0.8.3 world opens read-only in 0.8.2 (and a 0.8.2 build could not read a commit with more than 64 block entities or over 42,000 bytes). Replay version 13: the packed start state holds 1,024 block entities and the map count, so a replay file is now about 192 KB bigger; older replays don't play.
- DSi memory: a Sim is now about 190 KB (was 21 KB). The build keeps six (the game, the save's copy, the save reader's, Check replay's, `replay_run`'s and the scripted check's, which was 22 KB on the stack and is now static; the checkpoint's extra copy was removed), plus the replay header (187 KB), the bigger record buffer (+194 KB) and the map store (65 KB): about 1.45 MB more than 0.8.2, so roughly 8.5 MB of the DSi's 16 MB. Not measured on hardware.
- Check numbers unchanged: self-check `9D79E90B`, sim `BC917A5F`, gen 2 `FECF138B`, gen 3 counts.
- Tests: test_map083 (numbers, area and grid, colours, fill radius, walking away, files and .tmp fallback, the cache, `map_N` numbers skipped on disk, the map count in the save, a 101st chest placed, 1,024 full chests saved and read back, the 1,025th refused); the held map in both app layouts and its file after Save and Quit. Not play-tested on PC or DSi; plat/ds and plat/win were not changed and were not built here.

### Audit (0.8.3)
Built on branch `083-audit`, from Mason's ask to finish everything from 0.3 to 0.8.2 "and anything not yet looked over" before 0.9. Built alongside, by others: DSi sign text in the world, the DSi fishing line, the explored held map, and more than 64 chests, furnaces and signs.
- Looked over by reading the code and with small probes: the Nether and portals, pistons, repeaters, buttons, plates, levers and iron doors, spawning rules and caps, slimes, ghasts, wolves, Make all with a full inventory, armor and tool wear, hunger, fall damage in water, on ladders and in cobweb, day and night and sleeping, leaf decay, saplings, what saves keep, both settings layouts. ASan and UBSan builds of the core and app tests: no errors in play code (one test far past reach, section 7).
- Fixed: digging with armor, a bow, a hoe, a rod or flint and steel in hand wore it (only picks, axes, shovels, swords and shears wear by digging now). Hitting with armor, a hoe, a rod or flint and steel hit for 2 like a tool and wore it (now a bare-hand 1, no wear). A bow that wore out vanished without the "tool broke" message. Spawners kept making monsters with torches round them (now the same darkness rule as other monsters: no light of 8 or more within 3 blocks). After dying, the player came back on top of the bed and was stuck under a roof two blocks up; now they step off beside it, as in Beta, and a bed that is gone or walled in sends them to the world spawn with "Your home bed was missing or blocked".
- Added Beta behaviour that was missing: grass spreads to dirt with light over it (light 9 or more on the grass, 4 or more on the dirt, within 1 across and 3 down to 1 up) and dies to dirt under a block that shuts the light out (1 turn in 4); thin snow melts with a torch's light over 11, ice turns to water over 8 (to nothing in the Nether). These use the random turns saplings use.
- Check numbers unchanged: self-check `9D79E90B`, sim `BC917A5F`, gen 2 `FECF138B`, gen 3 counts. These fixes leave the data and replay versions alone (the explored-map part raises both to 13, so replays from before 0.8.3 don't play); a 0.8.2 recording that dug with armor in hand, died with a bed, or had grass by bare dirt may no longer match when checked.
- Tests: test_audit083 (each check fails without its fix). Not play-tested on PC or DSi.

**Open after the 0.8.3 look-over** (nothing below is a bug that was left):
- Planned for 0.9 or later: fire (flint and steel lights only portals), TNT (gunpowder has no use yet), weather and lightning (charged creepers, pigs to pigmen), boats, minecarts and rails (powered, detector), jukebox and discs, note block, dispenser, chain armor, sound and music, a bed that blows up in the Nether (needs fire), structures and villages (after 1.0). Not in the game or the 0.9 plan and worth adding with 0.9's items: the cookie (a new item changes the replay header, so it waits for 0.9's batch), fern and dead bush kinds of tall grass, big oak trees.
- Beta design calls for Mason: slabs craft 6 (Beta 3), signs 3 and ladders 2 (Beta gives fewer); bookshelves drop 3 books (Beta none); beds and paintings white wool only; cake bites 3; obsidian hardness 25; ladders burn; doors, cake and beds on any solid block; no flowers or saplings on farmland; buckets stack 16 (Beta 1); diamond ore can't be smelted; no pressure plates on fences; tame wolves can't be fed; no double chests; mobs don't wear tools down; whether broken ice leaves water. Found in 0.8.3: armor in Beta also cuts fall, lava and drowning damage (here only creatures, arrows, blasts and cactus); zombie hits 3 (Beta 5), skeleton arrows 3 (Beta about 4), sword and tool damage differ from Beta's; zombie pigmen drop 0-1 meat (Beta 0-2); signs on posts face 4 ways (Beta 16); paintings are 1 x 1 only (Beta has many sizes); the Lamp block is not in Beta; redstone ore smelts (not in Beta); Make all with a full pack drops the rest at your feet; pistons push cobweb and pumpkins and can't move doors or beds (Beta breaks them); a furnace stops burning fuel when nothing is left to smelt (Beta burns it out); mushrooms don't spread and don't pop off in bright light; creatures take no fall damage and don't drown; redstone ore doesn't glow when touched; cactus doesn't destroy items.
- Measurements still open (Mason plays each version on hardware): both check numbers on the DSi; DSi frame rate and column load time; power button and lid close; SD power cuts; the 10-minute replay (Title > Check replay); the DSi display-list idea.
- Not features, still to do: a world picker with delete, rename and world info; key rebinding on PC; file format notes for outside tools (section 9).

### Home and farming (0.8)
Built on branch `home-farming-0.8` (the paused work-in-progress rebased onto 0.7.6, then three parts built side by side and joined).
- Data version 11, replay version 11. Block and item ids only appended; recipes appended after the 97 older ones.
- Farming (core/sim.c): hoes till grass or dirt; seeds 1 in 8 from tall grass; wheat ages 0-7, one stage per random turn with light 9+ (1 in 2 wet, 1 in 4 dry); farmland wets from water within 4, dries, goes back to dirt; trampling 1 in 4 on a landing of half a block or more. Crops get their own random turns from an integer hash of the tick (the older picker repeats cells), still repeatable. Bone meal ripens wheat and grows saplings. Crafting now gives back an input's leftover item (the cake's buckets).
- Food: bread 5, cake 6 bites of 3, golden apple fills food and health. Dyes by Beta's mixes, `dye_color()`, dye + wool, dyed sheep (Mob.extra bits 4..7).
- Home (core/home.c): bed pairs, sleeping at night with no monster within 8, bed respawn (sim pack and the save commit record each gain 13 bytes, read only if present); ladders (climb 0.2 a tick, slide cap 0.15, no fall damage); fences 1.5 tall with rails; trapdoors by hand and power; paintings chosen by position; bookshelf gives 3 books.
- Signs (block entity kind 3, letters three to a slot, sharing the 64 entity slots, 1,024 from 0.8.3), typed through OP_TEXT so replays record them; PC draws sign text within 16 blocks, the DSi only in the editor (0.8.3: the DSi also writes on the nearest 4 signs within 10 blocks, up to 96 letters a frame). Fishing with a bobber (bite after 100-600 ticks, 20-40 tick dip). Compass and clock dials beside the hotbar; a held map shows the large live map (0.8.3: Beta's explored map instead, see below).
- DSi: textures and icons now take about 150 KB, so bank D is mapped as a second texture bank.
- Check numbers unchanged: self-check `9D79E90B`, sim `BC917A5F` (changed from `96BA817F` when the 0.8 blocks were added, because non-default state ids moved; saves store names, so worlds are unaffected), gen 2 `FECF138B`, gen 3 counts.
- Left for later: sign text in the DSi world, the fishing line on the DSi (both done in 0.8.3). (Bone meal on grass, natural sheep colours, wool regrowth, creatures trampling farmland and cocoa beans came in 0.8.1, below.)
- 0.8.1, the rest of farming: bone meal on grass makes Beta's 128 short random walks from the block over it and grows tall grass, or 1 time in 10 a flower (dandelion 2 to 1 over rose), on grass with room; the walk's seed is one of the run's random numbers. Sheep that spawn get Beta's colours (black, gray, light gray 5 in 100 each, brown 3, pink 1 in 500 of the rest) from a hash of the tick and place, not the run's random numbers. A shorn sheep standing on grass eats it to dirt and grows its wool back, 1 tick in 1000 (a hash of the tick and the creature). Creatures trample farmland by the player's rule: they keep no fall height, so a landing counts when the creature was falling faster than three ticks into a fall from rest (a drop of about 0.46 blocks or more), then 1 time in 4. Cocoa beans (item `cocoa_beans`, appended) are the brown dye: brown wool (recipe appended at the end) and brown sheep; dungeon chests get a second pass of 8 rolls at Beta's 1 in 11 that puts one bean only into slots left empty, so what older chests held is unchanged. No new saved data; check numbers unchanged (self-check `9D79E90B`, sim `BC917A5F`). A replay from before 0.8.1 does not play (its item count differs), as with every item added. Tests: test_left081.
- Tests: test_farm08, test_home08, test_signs08 in test_core; bed toasts, sign editor (keys and taps), held map and compass dial in test_app. Not play-tested on PC or DSi.

### New screens and a lighter DSi view (0.7.6)
Built on branch `screens-0.7.6`. Mason's answers: no classic layout setting; the DSi top screen shows the map and the player while the inventory is open; drop the 32-block view only if nothing else fits (it wasn't needed).
- Inventory (app.c `inv_screen`): tabs Build, Equip, Items, Nature; a 5 x 3 grid with pages; a details pane with Craft (tap one, hold 30 frames for all) and Other way; PC search with typed focus. Inventory, armor column, player picture (`draw_player`), Move, Throw and the Can make filter below. Chest Take all / Put all; furnace bars. (Replaced by the new item screens: `ITEM_ROWS`, `item_grid`, `craft_panel`, `bag_slot`.)
- DSi top screen during the inventory: 120 x 120 map, the player at 4x, health, food, armor, position and facing.
- Settings: tabs Video, Controls, Map, World; switches, sliders that stop at their ends, segmented buttons. Record replay only from pause, the parity check only from the title. Zoom stays a key or button.
- PC HUD: hearts above the hotbar's left end, food at the right, armor and air above.
- DSi drawing (plat/ds/main.c, core/mesh.c): `DS_REACH` 32 on Far, 24 on Near; sections past reach+14 skipped, squares past reach-14 tested with `quad_within` (nearest point of the square). Hardware fog from 0.75 x reach to reach, colour matched to the sky, table worked out from the projection's depth curve. Each square is also tested against the screen (`quad_in_view`), which cut squares sent at the busiest spot from about 3,150 to about 1,400. `MAX_SUBMIT` 1,500 with 150 kept back for creatures, drops, water and the hand. Greedy merging and a nearest-first budget were already in.
- Measured (16 yaws at 12 spots): busiest kept 2,832 -> about 1,400 on Far, 667 on Near; classic terrain 771.
- Check numbers unchanged: self-check `9D79E90B`, sim `96BA817F`, gen 2 `FECF138B`, gen 3 counts. Data and replay versions unchanged.
- Not measured yet: the DSi frame rate.
- Next speed idea, not built: keep each section's squares as a ready display list on the DSi so the CPU sends one block per section, which needs a hardware test to measure.

### M9 Weather, sound, extras
### M10 Modern target
Taller worlds, modern blocks and mechanics. The v2 format already stores names and a height, so a converter should rarely be needed.

---

## 9. Needs fleshing out (feature gap vs Beta 1.7.3)

> History: this was the gap at 0.9.4. Everything here was closed by 1.0.

The Beta 1.7.3 list below is from memory and **must be checked against a reference at each milestone**.

**Exists in 0.7.1:** biomes, caves, ores (coal, iron, gold, diamond, lapis, redstone), oak, birch and spruce trees, plants, sugar cane, pumpkins, mushrooms, clay, thin snow, ice; pigs, cows, sheep, chickens, squid, wolves (taming), zombies, skeletons, creepers, spiders (bee sized and calm until hit since 0.7.3), slimes, path finding, shears, eggs, milk, saddles and riding, fighting, bow and arrows, dungeons with spawners and loot; flowing water and lava (toward drops), falling sand and gravel, buckets; 36-slot inventory, tools by tier with wear and mining speed, drops, crafting table recipes, furnace and smelting, chests; health, fall damage, drowning, lava and cactus damage, hunger and regen; day/night; slabs, stairs, doors; items on the ground; torches, redstone wiring, levers, buttons, plates, repeaters, pistons; portals and the Nether, ghasts and zombie pigmen; saplings and tree growth, leaf decay, iron door, stone and sandstone slabs, jack o'lanterns, ore blocks, paper, sugar, mushroom stew, bricks from clay, snowballs, armor; creative mode; autosave; New World / My Worlds / Import Save / Settings.

**Also in 0.7.3:** birch and spruce wood sets, sponge, cobweb. The full Beta 1.7.3 block and item checklist is in the plan doc.

**Missing (planned for 1.0):** nothing beyond the 0.9.3 and 0.9.4 work (fire, TNT, minecarts, boats and weather came in 0.9; sound and music in 0.9.1; controller and touch in 0.9.2). Multiplayer is not in scope.

**Also needs work (not features):**
- Sound and music: all art and audio must be **original** (no Mojang assets; `THIRD_PARTY.md` carries a non-affiliation note). Textures are currently procedural.
- A world-picker screen with delete/rename/world info (done in 0.9).
- Settings: view distance on PC is adjustable; on DSi it is 32 or 24 blocks. Key rebinding on PC came in 0.9.
- Documentation of the file formats for outside tools.

---

## 10. Decisions on record

| Decision | Choice |
|---|---|
| Names | Game: Voxel X (repo Voxel-X), was OstieCraft up to 0.2. Shared engine: ow-core. |
| Target | 1.0 = Beta 1.7.3 features and behaviour on PC and DSi; DSi only, not the original DS |
| New terrain | Added as a new generator version; old versions stay unchanged and selectable |
| DSi view | 24 blocks, drawn round with fog, the same on every DSi (1.9; it was a setting of 32 or 24 from 0.7.6) |
| Settings | One shared list: the PC gets the full set, the DSi a trimmed set, later ports a sensible subset (Mason, 0.7.4) |
| Work flow | Each version on a branch, merged when Mason says; long play tests are his to do or skip |
| Seed/terrain | "Beta-like, not identical": own integer generator; seeds do not match real Beta |
| Save format | Plan for the full modern block set from the start (names + properties); add a converter only if a future version needs one; breaking old 0.1/0.2 worlds is OK |
| First slice | Survival core |
| Long term | Port to other systems after PC and DSi; update toward modern Minecraft |
| Legal | No Mojang code or assets. Mechanics are re-implemented. Non-affiliation note included. |

---

## 11. Honest limits to keep in mind

- The DSi's limit of about 1,536 squares a frame (6,144 vertices) caps view distance and how many mobs can be seen. **Mechanics parity with Beta is realistic; draw-distance and visual parity are not.**
- "Best of modern Java and Bedrock" is a long road; each step is gated by tests so the project does not rot.
- The code is developed and tested in a sandbox, and Mason plays each version on a real DSi and PC. Performance numbers measured only in the sandbox are **estimates**; the speed test in Settings gives the real ones.

---

## 12. Suggested order for the next session

> History: this was the order after 0.9.1. What comes next is in [`CHANGELOG.md`](../CHANGELOG.md) (Planned).

1. 0.9.1 is on main (merged 2026-12-17). Mason's road to 1.0: 0.9.2 controller and touch polish, 0.9.3 every leftover from 0.1 to 0.9 (missing features, blocks, bugs), 0.9.4 a DSi speed pass, then a whole-project review that decides between a 0.9.5 and the 1.0 release. The Beta design calls in the 0.8.3 and 0.9 sections are his to decide. Listen with `make sounds`, and check 0.9 and 0.9.1 in melonDS or on a DSi.
2. Then sweep 0.3 to 0.9.1 for anything open, and ask Mason before 1.0.
3. When Mason has time: run the CI-built `.nds` on the DSi and check **both** parity hashes (`9D79E90B` and `sim 955D3B09`), and try a circuit, the Nether, a sapling and armor on both machines.
