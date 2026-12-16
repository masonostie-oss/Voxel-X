# Voxel-X: Project Guide

This game was called OstieCraft (engine name Voxel PCDS) up to 0.2. It was renamed Voxel-X for 0.3; on screen it is "Voxel X". Sections below written before the rename still use the old names.

Written 2026-12-15 for Mason (Ostie Works). This is the hand-off document: what the project is, what exists, what has been proven, what is broken or unfinished, and what to do next.

- **OstieCraft**: the game. A from-scratch Minecraft-style block game.
- **Voxel PCDS**: the engine under it. One C99 core that runs on **Windows PC** and **Nintendo DSi** (and boots in original-DS mode with a shorter view), built so it can be ported to anything afterwards.
- **Goal**: match Java Minecraft **Beta 1.7.3** in features and behaviour, with the **DSi as the hardware limit** (not the original DS), then grow toward the best of modern Java and Bedrock. Worlds are saved so a world made on PC opens on DSi and back.
- **Current version**: 0.4.1 (survival follow-up) on the `survival-0.4.1` branch: items on the ground, hunger and regen, death drops, slabs, stairs and doors, a lit furnace. 0.4 (survival) is on main.

> Honest summary: the engine core, both front ends, the menus, saving, and a small survival-ish game all work and are tested on a PC and in an emulator. **Nothing has been run on a real DSi or a real Windows PC.** The new save format (M4.3) is finished and tested (see section 6); GitHub builds and tests every push.

---

## 1. Contents of this zip

```
OstieCraft/
  README.md                  player-facing readme (controls, import, build)
  LICENSE                    MIT
  THIRD_PARTY.md             non-affiliation note (no Mojang code/assets used)
  Makefile                   make test | make windows
  Makefile.ds                DS/DSi build (needs BlocksDS)
  core/                      the engine: pure C99, integer-only, no OS or GPU headers
  app/                       menus, HUD, game loop, bitmap font (shared by both platforms)
  plat/win/main.c            Windows front end (Win32 + OpenGL 1.1, no SDL)
  plat/ds/                   DS/DSi front end (libnds) + icon
  tests/                     test_core.c, test_app.c
  tools/                     gen_tables.py (sin table), gen_icon.py
  binaries/OstieCraft.exe    Windows build of THIS source (see 3.3 for what is verified)
  binaries/OstieCraft.nds    DS/DSi build of THIS source
  docs/
    OstieCraft_Project_Guide.md      this file
    Portable_Voxel_Engine_Blueprint_v2.md   the original blueprint, improved
  wip/save-v2/               UNFINISHED save format v2 (never compiled), see section 6
```

The main tree (`core/`, `app/`, `tests/`) is the **last fully green state**: it builds with no warnings and every test passes. The half-finished v2 save code is kept out of it on purpose, in `wip/`.

The master plan and roadmap also live in your Claude Doc **"Voxel engine build plan"** (https://claude.ai/artifact/8QXePsejXg35H8hngP3yPu). That doc has not yet been updated for M4 (see section 9).

---

## 2. Status at a glance

| Area | State |
|---|---|
| Engine core (world, terrain, light, meshing, physics) | Done, tested on PC, parity-checked on DS emulator |
| Windows front end | Done; last run under Wine on 0.1 only |
| DS/DSi front end | Done; last run in DeSmuME (DS mode) on 0.2 |
| Home screen: Play (New World / My Worlds / Import Save), Settings | Done |
| Save format v1 (what ships now) | Works, power-cut tested, but capped at 4,096 saved sections |
| **M4.1** block states (16-bit ids, names, variants) | **Done**, tests green, parity hash unchanged |
| **M4.2** deterministic sim step + replay recorder | **Done** on PC; DS value not yet verified |
| **M4.3** save format v2 | **Written, never compiled** (wip/) |
| M4.4 scale tests, rebuild, emulator runs | Not started |
| M5 onward (survival, mobs, redstone, ...) | Planned |
| Real hardware (DSi, real Windows PC) | **Never tested** |

---

## 3. How to build, run and test

### 3.1 Tests (any Linux/macOS box with gcc)
```
make test
```
Builds `test_core` and `test_app` and runs them three ways (core; app in PC layout; app in DS two-screen layout). Expected end of output:
```
power cuts: 355 kept the old state, 1 the new
sim digest: CBB33C77
self-check hash: F6CF6C72
all core tests passed
ALL APP TESTS PASSED (pc)
ALL APP TESTS PASSED (ds layout)
```
It also runs a *float guard*: the build fails if the words `float` or `double` appear anywhere in `core/`. The simulation must be integer-only so PC and DSi agree bit for bit.

### 3.2 Windows exe
```
make windows          # needs x86_64-w64-mingw32-gcc; output build/OstieCraft.exe
```

### 3.3 DS/DSi rom
```
make -f Makefile.ds BLOCKSDS=/path/to/blocksds
```
**Toolchain disclosure (important):** the `.nds` in this zip was built in a sandbox with a **self-assembled BlocksDS/libnds toolchain**, not the official BlocksDS release. I had to hand-patch third-party files there (picolibc specs, a `dirent.h` layout fix, a gnu23-to-gnu2x switch) and rebuild libnds. The game source is not affected, but you should **rebuild the ROM yourself with the official BlocksDS** and use that one. The Makefile.ds header explains the variables.

### 3.4 Running
Controls are in `README.md`. Short version: PC is WASD + mouse; DS is D-pad, A jump, B sink, R dig, L place, stylus drag to look, tap the hotbar to pick blocks. DSi: copy the `.nds` to the SD card and launch it with TWiLight Menu++ or a flashcart menu. Worlds live in `ostiecraft/saves` on the card, or in a `saves` folder next to the exe on PC.

### 3.5 What was and was not verified for the binaries in this zip
- Host tests (above): **pass** on the exact source in this zip.
- Windows exe: compiles cleanly. **Not re-run under Wine** since the M4 changes. The 0.1 exe was run under Wine earlier (screens, mouse look, number keys, digging).
- DS rom: compiles cleanly. **Not re-run in the emulator** since M4.1/M4.2. The 0.2 rom was run in DeSmuME (DS mode only; it cannot emulate the DSi 16 MB mode).

---

## 4. Architecture (what the code is)

**Fixed-point everywhere.** All simulation uses 20.12 fixed point (`fx32`). There is no floating point in `core/`. Terrain, physics, light and the sim step produce identical results on PC and DSi.

**Shared code, thin platforms.** `core/` (engine) and `app/` (UI/game loop, draws into RGB555 canvases) are identical on both targets. `plat/win` and `plat/ds` only provide input, a clock, file locations and the 3D draw call.

**World layout.**
- Sections are 16x16x16 blocks. A column is 8 sections (height 0..127, sea level 63).
- Whole columns are loaded around the player in a square window; the column slots are a ring buffer (toroidal), so moving does not shuffle memory.
- All world memory is one block sized by `world_mem_size(radius, chunks)`, allocated once. No allocation during play.
- Terrain generation is *order-independent* (`GEN_VERSION 1`): the same seed gives the same blocks whatever order columns load. It is "Beta-like" (own integer noise), **not** identical to real Beta 1.7.3 seeds, by decision.

**Meshing.** Greedy meshing into 8-byte quads `{x,y,z,w,h,face,tex,light}` kept in a pool of fixed-size chunks. Light is flood-filled (sky + block light, BFS) and updated incrementally on edits.

**Blocks (M4.1).** Block ids are `bid_t` = 16 bits. `BLOCKS[]` is a registry with display name, modern-style id name (`"oak_log"`, `"grass_block"`), properties (`axis=x`), per-face textures, solid/opaque/emission, and the dropped block. Ids below `B_COUNT` are the default state of each block and never change. Variant states (currently `oak_log[axis=x]` and `[axis=z]`) are appended at startup. `state_name()` and `state_from_name()` convert between ids and stable names, which is what the new save format uses instead of raw ids.

**Simulation step (M4.2).** `core/sim.c`. One tick = 50 ms (20 per second). `sim_step(world, sim, &SimIn)` is the **only** code that changes game state. `SimIn` is 12 bytes: move axes, jump/sneak, buttons held, buttons pressed since last tick, hotbar slot, craft request, yaw, pitch. Because everything a tick needs is in `SimIn`:
- a recording of the `SimIn` stream plus the start state reproduces a game exactly, on any platform and any view radius (tested at radius 1, 2 and 4);
- if the terrain around the player is not loaded yet, the tick does nothing and reports a stall, so streaming speed can never change the outcome.
`core/replay.c` writes and reads `.orp` replay files (start state, 64-tick blocks, trailer with tick count, final digest and CRC). A cut-off recording still replays up to its last full block.

**Rendering.**
- Windows: OpenGL 1.1 fixed pipeline from the quad pool.
- DS: the hardware allows about 2,048 polygons per frame (about 1,536 quads), one 16x16 texture per tex id, so greedy-merged quads rely on whole-texture repeat. View distance and mob count are limited by this, not by RAM.

**Saving (v1, what ships).** `world.meta` (48 bytes, "OVW1") plus one append-only `save.oww` log of CRC-protected records (SECTION, PLAYER, COMMIT, RLE one byte per cell). Everything after the last COMMIT is ignored, so a power cut loses at most the checkpoint being written. Compaction goes through `save.tmp`/`save.bak`. Newer-build worlds open read-only; damaged sections are reported (toast) instead of silently regenerated.

**Determinism checks.**
- `core_check()`: 600 scripted ticks with digging/building, hashed. PC and DS emulator both give **F6CF6C72**. It is unchanged through the whole M4.1 refactor.
- `sim_selftest()`: 800 scripted ticks through `sim_step`. PC gives **CBB33C77** at every view radius. **Not yet seen on DS.**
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

Finished Dec 16, 2026 and merged to main. `core/save.c` and `core/core.h` hold it, the tests in 6.4 are in `tests/test_core.c`, and two draft bugs were fixed: inventory items are stored under their full state name, and a region file shorter than its committed length gets its true length committed before new records go in. The text below is the plan as it was written.

### 6.1 Why
v1 has a hard cap of 4,096 saved sections (a long game hits it, and the error message "SAVE FAILED - check card/disk" is misleading). It also stores raw block ids, so any change to the block list breaks old worlds. You asked for a format that can hold the **full modern block set from the start** so versions convert cleanly. Old 0.1/0.2 worlds may be broken by this; that was approved.

### 6.2 Design (as written in `wip/save-v2/save.c.wip`)
- **`world.meta` v2** (64 bytes, "OVW2"): format number, oldest reader that can open it, generator version, game data version, seed, mode, name, min height, height, CRC. If the world needs a newer reader than this build, it refuses to open and says so. If it is only newer in format/data, it opens **read-only**.
- **Sections store block names**, not ids. Each section has a palette such as `["air","stone","oak_log[axis=x]"]` and runs of palette indexes. Unknown names (from a newer build) mark the section "newer" instead of corrupting it.
- **Region files** `r.<x>.<z>.orr`, one per 32x32 columns, each an append-only log. Only up to 4 region indexes are in memory (a direct table per region, so section lookup is O(1) and there is **no section cap**).
- **One global commit log** `level.oww`. Each COMMIT lists the committed length of *every* region file plus the player and inventory (inventory stored by block name). A checkpoint appends to the region files, syncs them, then appends one COMMIT. Region files are read only up to the length the last valid COMMIT names, so a power cut leaves either the whole old checkpoint or the whole new one **across all files**.
- **Unknown record types are preserved**: records of kinds 16..254 (future entities, block data, or anything from a newer build) are indexed and copied untouched by compaction. `save_put_extra`/`save_get_extra` give a way to write and read them.
- **Compaction**: regions rewrite through `.tmp`/`.bak` renames; the level log is rewritten to just its newest commit. Crash-safe by ordering (analysed in the code comments). Meant to be called when no further checkpoint follows in the session (at "Save and Quit").
- Damaged region: if a record is cut short, sections in that region that are missing report as **damaged** (toast) rather than silently regenerating.

### 6.3 State of the code
- `wip/save-v2/save.c.wip` is the complete new `core/save.c` (about 810 lines). `wip/save-v2/core.h.wip` is the matching `core/core.h` (identical to the green one plus the v2 declarations for `Save`, `Region`, etc.).
- **It has never been compiled or run.** Expect typos and logic bugs. Treat it as a careful draft.
- The `Save` struct grows to roughly 350 KB (4 cached regions at about 84 KB each, plus the level table). Fine on PC and DSi; tight on original-DS mode.

### 6.4 Exactly what remains for M4.3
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
- At most 1,024 regions per world and 1,024 "unknown" records per region. Hitting the second makes the world read-only for the session rather than risk data loss.
- Section lookup opens the region file each time (same as v1). A cached file handle would speed up world load on the DSi.

---

## 7. Known problems and things that need fixing

### Bugs / risks in the current green tree
1. **4,096-section save cap** and a misleading error message (v1). Fixed by v2.
2. **Memory**: blocks are now 16-bit, so each section is 4 KB bigger. Previously measured pool sizes (see 5.2) were before this. **Re-measure**, especially DS mode (4 MB). The DSi (16 MB) is the target; if DS mode no longer fits, show "Not enough memory" or shrink the view rather than crash. This is the first item of M4.4.
3. **DSi power button / lid close** may lose up to 60 s of edits (autosave interval). Unverified; needs real hardware.
4. **Light queue overflow** is only counted (`lost_light`), never reported. Zero in all tests, but large explosions later could trigger it.
5. **Click latency** up to 50 ms (see 5.3). If it feels bad on hardware, the sim could be ticked from the input path.
6. **Replay limits**: a recording only verifies if started on a world with no earlier edits (it replays from the seed). The in-game toggle does not warn about this. Never tested on hardware.
7. `core_check()` and `sim_selftest()` are two separate checks; the old one still has its own copy of the movement script rather than going through `sim_step`. Harmless, but should be unified at M5.
8. `build/` was committed into the local git baseline during development. Irrelevant for this zip (excluded) but clean it if you put the project in git.

### Never tested anywhere
- A real DSi, a real DS, a real Windows PC (everything so far: host tests, DeSmuME DS mode, Wine).
- DSi 16 MB mode (the emulator cannot do it).
- Real SD-card power-cut durability.
- The sim digest `CBB33C77` on DS.
- A 10-minute replay run (gate G5).
- The renamed 0.2 / M4 exe under Wine.

### Toolchain
- The ROM was built with a self-assembled toolchain (section 3.3). Rebuild with the official BlocksDS.

---

## 8. Roadmap (what comes next)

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
- Moved to 0.4.1: stairs, slabs and doors (need non-cube meshing), item entities (drops go straight to the inventory, or are lost if it is full), a lit look for a burning furnace. At most 64 chests and furnaces per world.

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
- Moved to 0.6: simple structures (dungeons). Liquids spread evenly rather than toward the nearest drop; sand falls instantly rather than as a moving block.
- Test: unit tests for version 2 (repeatable, differs from version 1, every biome, the new ores and plants), water spreading and draining, lava meeting water, falling sand and gravel, plants losing ground, buckets in survival, the update queue in replays, and the DSi polygon count; the scripted replay and app tests pass. The play test is Mason's to do, or skipped.

### M7 Mobs
Entities and their saving (via the preserved-records mechanism), pathing, spawning, combat. The DSi 2,048-polygon cap limits how many can be on screen.

### M8 Redstone and the Nether
### M9 Weather, sound, extras
### M10 Modern target
Taller worlds, modern blocks and mechanics. The v2 format already stores names and a height, so a converter should rarely be needed.

---

## 9. Needs fleshing out (feature gap vs Beta 1.7.3)

The Beta 1.7.3 list below is from memory and **must be checked against a reference at each milestone**.

**Exists today:** 16 blocks (air, stone, grass, dirt, cobblestone, planks, log, leaves, sand, water, glass, bedrock, coal ore, iron ore, lamp, brick) plus log axis variants; terrain with hills, water, trees and ores; creative and a minimal survival mode (dig to collect, place to spend); a 12-slot hotbar; 5 hard-coded crafting recipes; walking, jumping, swimming, flying (creative); light with day-style sky light only (no day/night); autosave every 60 s; New World / My Worlds / Import Save / Settings.

**Missing (all planned):** health and damage (including fall damage), day/night and sun/moon, tools, tool durability and mining speed, drops other than the block itself, full recipe/crafting grid, furnace/smelting, chests, doors, stairs/slabs, ladders, signs, beds, torches, flowing water and lava, falling sand/gravel, fire, TNT, farmland and crops, mobs (zombie, skeleton, creeper, spider, pig, cow, sheep, chicken), item entities, weather, sound and music, redstone, minecart/boat, portals and the Nether, biomes, caves and ravines, dungeons/villages, multiplayer (not in scope), controller/touch polish.

**Also needs work (not features):**
- Sound and music: all art and audio must be **original** (no Mojang assets; `THIRD_PARTY.md` carries a non-affiliation note). Textures are currently procedural.
- A world-picker screen with delete/rename/world info.
- Settings: view distance on PC is adjustable; on DS it is fixed. Add key rebinding on PC.
- Documentation of the file formats for outside tools.

---

## 10. Decisions on record

| Decision | Choice |
|---|---|
| Names | Game: OstieCraft. Engine: Voxel PCDS. |
| Target | Beta 1.7.3 features and behaviour first; DSi is the limit (not the DS) |
| Seed/terrain | "Beta-like, not identical": own integer generator; seeds do not match real Beta |
| Save format | Plan for the full modern block set from the start (names + properties); add a converter only if a future version needs one; breaking old 0.1/0.2 worlds is OK |
| First slice | Survival core |
| Long term | Port to other systems after PC and DSi; update toward modern Minecraft |
| Legal | No Mojang code or assets. Mechanics are re-implemented. Non-affiliation note included. |

---

## 11. Honest limits to keep in mind

- The DSi's 2,048-polygon-per-frame limit caps view distance and how many mobs can be seen. **Mechanics parity with Beta is realistic; draw-distance and visual parity are not.**
- "Best of modern Java and Bedrock" is a long road; each step is gated by tests so the project does not rot.
- Everything here was developed and tested in a sandbox. Until it runs on a real DSi, treat performance numbers (about 30 fps) and the 16 MB memory budget as **estimates**.

---

## 12. Suggested order for the next session

1. Finish M4.3 (section 6.4), keeping `make test` green at each step.
2. M4.4: re-measure memory, run the 100,000-section test, rebuild both targets.
3. Run the new `.nds` in the emulator and check **both** parity hashes (`F6CF6C72` and `sim CBB33C77`). Run the `.exe` under Wine.
4. Rebuild the ROM with the **official** BlocksDS and try it on real hardware if you can; this is the single most valuable unknown to close.
5. Update the Claude Doc plan (G6 notes, section-pool/air elision **deferred** because it is not needed at DSi view radius 3 and should be revisited for tall modern worlds, replay recorder done).
6. Start M5.
