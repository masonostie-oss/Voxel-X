# Voxel-X: Project Guide

This game was called OstieCraft (engine name Voxel PCDS) up to 0.2. It was renamed Voxel-X for 0.3; on screen it is "Voxel X".

Started 2026-12-15 for Mason (Ostie Works), brought up to 2.0.1 on 2026-12-31. This is the hand-off document: what the project is, how it is built and tested, how the code works, and what is unfinished. How it got here is in [Project_History.md](Project_History.md), and what comes next is in the planned part of the [change log](../CHANGELOG.md).

- **Voxel X**: the game. A from-scratch Minecraft-style block game, repo `masonostie-oss/Voxel-X`.
- **Studio X**: the engine the game is made with, and the workshop around it (repo `masonostie-oss/Studio-X`). **ow-core** is the folder name of its core (fixed-point math, CRC, arena, crash-safe logs, replay files, Windows and DS layers). Its main copy is in the Studio-X repo; `ow-core/` here is a pinned copy.
- **Goal**: 1.0 = Java Minecraft **Beta 1.7.3** in features and behaviour on **Windows PC and Nintendo DSi**, one world file that opens on both. The **DSi is the hardware target; the original DS is not** (Mason, 2026-12-16). After 1.0, nine big releases, 2.0 to 10.0, each built through point versions (1.1 to 1.9, then 2.0), up to Minecraft Java 26.4 (see the plan doc).
- **Current version**: 2.0.1. The public releases are v1.0 (2026-12-24) and v2.0. Two-player co-op comes in 5.0.

> Honest summary: the engine core, both front ends, menus, saving, survival and every land work and are tested on a PC, and GitHub builds and tests every push. Mason has played each version on his DSi and PC along the way (he said so on 2026-12-23); the play tests are his. What was never measured is listed in section 7 under "Not measured on hardware".

---

## 1. What is in the repo

```
Voxel-X/
  README.md                  player-facing readme (controls, import, build)
  LICENSE, THIRD_PARTY.md    MIT; non-affiliation note (no Mojang code/assets used)
  Makefile                   make test | make windows
  Makefile.ds                DSi build (needs BlocksDS)
  .github/workflows/build.yml  tests, Windows and DSi builds, and the heavy scenes, on every push
  core/                      the game engine: pure C99, integer-only, no OS or GPU headers
  ow-core/                   pinned copy of the shared engine pieces (main copy in Studio-X)
  app/                       menus, HUD, game loop, bitmap font (shared by both platforms); pano.c is the place behind the menus
  plat/win/main.c            Windows front end (Win32 + OpenGL 1.1, no SDL)
  plat/ds/                   DSi front end (libnds) + icon
  tests/                     test_core.c, test_app.c, test_pack.c (texture packs)
  tools/                     gen_tables.py, gen_icon.py, sync-ow-core.sh
  docs/                      this guide, Project_History.md, FEATURES.md (notes for each version), PROPOSED.md, the original engine blueprint
```

`main` is always green: it builds with no warnings and every test passes. Work happens on a branch and is merged when Mason says so.

The plan and end goal live in the Claude Doc **"Voxel-X plan and end goal"** (https://claude.ai/artifact/2YpKERez6eYsZLk8nuMUvK).

---

## 2. Status at a glance

- **On main:** 2.0.1, with every version from 0.3 to 2.0 in it. Each was tested before it was merged. The last three pieces of 2.0 (the finished island, the small fixes and the looks) were tested on a PC and in stand-ins, and went in before Mason had played them on a DSi.
- **Next:** the plan after 2.0 is in the change log.
- **On hardware:** Mason plays each version on a real DSi and PC. His 2.0, at 24 blocks with Frame pace on Free (Dec 31, 2026): walking 41 frames a second, running 54, flying 26 and 27, flying over hills 31, no waiting for land. Far pictures on Calm came out the same. Walking 39 and running 53 are the floor: a version below them gets fixed before it goes on main. 2.0.1 has no numbers from him yet.

What each version brought: the [change log](../CHANGELOG.md). One line for each so far: [Project_History.md](Project_History.md), section 2.

---

## 3. How to build, run and test

### 3.1 Tests (any Linux/macOS box with gcc)
```
make test
```
Builds and runs the ow-core tests, `test_core`, `test_app` (app in PC layout and in DS two-screen layout) and `test_pack`. The lines to look for:
```
power cuts: 541 kept the old state, 1 the new
sim digest: 691A7E23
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

---

## 4. Architecture (what the code is)

**Fixed-point everywhere.** All simulation uses 20.12 fixed point (`fx32`). There is no floating point in `core/`. Terrain, physics, light and the sim step produce identical results on PC and DSi.

**Shared code, thin platforms.** `core/` (engine) and `app/` (UI/game loop, draws into RGB555 canvases) are identical on both targets. `plat/win` and `plat/ds` only provide input, a clock, file locations and the 3D draw call.

**World layout.**
- Sections are 16x16x16 blocks. A column is 25 sections in worlds made since 1.9.8 (height -96 to 303), with the sea at 75. The code still knows the older heights and sea level (63) for the older terrains.
- A section's blocks are kept packed: one value, 4 bits, 8 bits or 16 bits a block (`core/section.c`, 1.6.1).
- Whole columns are loaded around the player in a square window; the column slots are a ring buffer (toroidal), so moving does not shuffle memory.
- All world memory is one block sized by `world_mem_size(radius, chunks)`, allocated once. No allocation during play.
- Terrain generation is *order-independent* (`GEN_VERSION` 12 since 1.9.8; each world keeps the version it was made with): the same seed gives the same blocks whatever order columns load. It is "Beta-like" (own integer noise), **not** identical to real Beta 1.7.3 seeds, by decision.

**Meshing.** Greedy meshing into 8-byte quads `{x,y,z,w,h,face,tex,light}` kept in a pool of fixed-size chunks. Light is flood-filled (sky + block light, BFS) and updated incrementally on edits.

**Blocks (M4.1).** Block ids are `bid_t` = 16 bits. `BLOCKS[]` is a registry with display name, modern-style id name (`"oak_log"`, `"grass_block"`), properties (`axis=x`), per-face textures, solid/opaque/emission, and the dropped block. Ids below `B_COUNT` are the default state of each block and never change. Variant states (such as `oak_log[axis=x]`) are appended at startup. `state_name()` and `state_from_name()` convert between ids and stable names, which is what the new save format uses instead of raw ids.

**Simulation step (M4.2).** `core/sim.c`. One tick = 50 ms (20 per second). `sim_step(world, sim, &SimIn)` is the **only** code that changes game state. `SimIn` is 16 bytes in a replay: move axes, jump/sneak, buttons held, buttons pressed since last tick, hotbar slot, craft request, yaw, pitch. Because everything a tick needs is in `SimIn`:
- a recording of the `SimIn` stream plus the start state reproduces a game exactly, on any platform and any view radius (tested at radius 1, 2 and 4);
- if the terrain around the player is not loaded yet, the tick does nothing and reports a stall, so streaming speed can never change the outcome.
`core/replay.c` writes and reads `.orp` replay files (start state, 64-tick blocks, trailer with tick count, final digest and CRC). A cut-off recording still replays up to its last full block.

**Rendering.**
- Windows: OpenGL 1.1 fixed pipeline from the quad pool.
- DS: the hardware holds 6,144 vertices a frame, about 1,536 squares (its 2,048 polygon count does not bind first), one 16x16 texture per tex id, so greedy-merged quads rely on whole-texture repeat. View distance and mob count are limited by this, not by RAM.

**Saving.** A world is a folder. The design is save format v2, in use since 0.3; its full plan is in [Project_History.md](Project_History.md), section 6.
- **`world.meta`** says the name, seed, mode, height, terrain version, and which versions can read it (`DATA_VERSION`, now 24). Worlds from before 1.9.8 (`DATA_OLDEST` 24) are listed as from an older version and never changed. A world from a newer version opens read-only, or not at all.
- **Region files** `r.<x>.<z>.orr`, one for each 32 x 32 columns, are logs that only grow. Blocks are stored by name, never by number, so a longer block list never breaks a world.
- **`level.oww`** is the one log of saves. Each save lists how much of every region file counts, plus the player, the creatures and the rest. A power cut leaves the whole old save or the whole new one.
- **Tidying up** happens at Save and Quit, through `.tmp` and `.bak` files.
- **settings.txt and stats.txt** are written beside the old file and swapped in when whole (1.9.8).
- Records a version doesn't know are kept as they are. Limits: 4 region indexes in memory, so a view of at most 32 columns; 1,024 unknown records a region.

**Determinism checks.**
- `core_check()`: 600 scripted ticks with digging/building, hashed. PC gives **9D79E90B** (0.7.3: Beta-style walking changed it; it was F6CF6C72 from M4.1 through 0.7.2, matched by the DS emulator). The new value has not been reported from a DSi.
- `sim_selftest()`: 800 scripted ticks through `sim_step`. PC gives **691A7E23** at every view radius (1.9.8; the number changes whenever the scripted run or the block list changes). Mason reported the 0.3 parity check passing on his hardware.
- Settings > Parity check (from the title screen) shows both.

---

## 5. The numbers of the rules

A number a player would feel (a speed, a cost, a time, damage, how many) goes in `core/numbers.h`: a line in `GAME_NUMBERS`
with its name, value, lowest, highest, unit, group and what it is, or a row in `MOB_NUMBERS` for a creature. Blocks go in
`BLOCKS` (blocks.c), items and recipes in `PLAIN` and `RECIPES` (items.c). In the game each is a constant, so it takes no
room and no time. Studio-X compiles its own copy with `NUMBERS_LIVE`, where they are variables, and shows them by
themselves; `make test` checks that both ways compile and that every value is inside its range. Names never change once
they are out, since saved lists of changes go by them. A creature with more than 20 health needs `MOB_HEALTH_TOP` in mob.c
raised too, or the build stops: a save drops creatures above it as damaged.

How much of something a machine takes on (creatures at once, how far you see, particles) goes in `core/limits.h` instead,
with a number for each machine. See [what is in 2.0.1](FEATURES.md).

## 6. The DSi's work a frame

**On every push**, the GitHub job "heavy scenes" plays Studio X's seven heavy scenes on its stand-in DSi, turn about with the
version on `main` (on `main` itself, the version before the push). It is red when a scene passes a DSi limit, drops shapes, stops
or crashes, and names the limit and the scene; a yellow note means close to a limit, or clearly more than before. The table is on
the run's page. These are counts, not a real DSi's speed: the speed test on the DSi still decides. The scenes use the land of
terrain 6 so that every version plays on the same ground, so they don't show what heavier new land costs. If a change here needs
one in Studio-X, give both branches the same name, and merge Studio-X first.

**By hand**, for a finer count of the game's own work:

Each version records it the same way, so a version that makes it worse shows: build Studio-X's test with the version
(`make -C studio test LIBS="vx=voxel_x:/path/to/Voxel-X"`, 32-bit gcc), run its stress test under callgrind
(`valgrind --tool=callgrind --aspace-minaddr=0x1000000 studio/build/test_studio studio/build/host - 1.2.4`), and add up
the instructions of the functions Voxel X defines, over the run's 3,793 frames. The count is the same on every run.
1.2.3: 2,739 thousand a frame. 1.2.4: 1,984 thousand. 1.2.5 with the number list: 1,952 thousand. 1.3: 1,969 thousand (+0.9%: terrain 7's stones and ores in new land). 1.3.1: 1,958 thousand. Measure on a host folder that holds only the one version: with two, callgrind stops ("BB Retranslation Mismatch").

---

## 7. Known problems and things that need fixing

### Open
1. **DSi power button / lid close** may lose up to 60 s of edits (autosave interval). Unverified; needs real hardware.
2. **Click latency** up to 50 ms (see the history, 5.3). If it feels bad on hardware, the sim could be ticked from the input path.
3. **Replay limits**: a recording only verifies if started on a world with no earlier edits (it replays from the seed). Since 0.5.1 the in-game toggle warns ("Recording: edited world, may not replay").
4. `core_check()` and `sim_selftest()` are two separate checks; the old one still has its own copy of the movement script rather than going through `sim_step`. Harmless.
5. **Original DS**: not a target (Mason, 2026-12-16). DSi memory peaks at about 10 MB of 16 MB in Studio-X's stress test (1.2.3); an original DS (4 MB) may refuse to start a world, and that is accepted.
6. **DSi polygons** (solved in 0.7.6): the real limit is vertex memory, 6,144 vertices or about 1,536 squares a frame (the 2,048 polygon count is not the one that binds). The view is drawn round, 24 blocks since 1.9, with fog at its edge, and only on-screen squares are sent. The busiest spot measured went from about 2,830 squares to about 1,400, and 150 are kept back for creatures, items and the hand.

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

## 8. Decisions on record

| Decision | Choice |
|---|---|
| Names | Game: Voxel X (repo Voxel-X), was OstieCraft up to 0.2. Shared engine: Studio X, whose core is the folder ow-core (Mason, 2026-12-31). |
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

## 9. Honest limits to keep in mind

- The DSi's limit of about 1,536 squares a frame (6,144 vertices) caps view distance and how many mobs can be seen. **Mechanics parity with Beta is realistic; draw-distance and visual parity are not.**
- "Best of modern Java and Bedrock" is a long road; each step is gated by tests so the project does not rot.
- The code is developed and tested in a sandbox, and Mason plays each version on a real DSi and PC. Performance numbers measured only in the sandbox are **estimates**; the speed test in Settings gives the real ones.
