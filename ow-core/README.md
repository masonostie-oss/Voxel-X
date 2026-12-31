# ow-core 0.2.0

The shared engine core of the Ostie Works X line, used by Voxel-X and Unit-X, and next by Civil-Cities-X.
Pure C99, integer only, no OS or GPU headers beyond `stdio.h`, so every machine computes the same numbers.

| File | What it holds |
| --- | --- |
| `ow_fx.h`, `ow_fx.c`, `ow_sintab.h` | `fx32` 20.12 fixed point, `floor_shift`, `fx_mul`, `fx_div`, `fx_sin`, `fx_cos` (65,536 angle steps, table of 1,024) |
| `ow_bytes.h` | little-endian 16, 32 and 64-bit read and write |
| `ow_crc.h`, `ow_crc.c` | CRC-32 (IEEE) |
| `ow_arena.h`, `ow_arena.c` | an arena that hands out pieces of one block of memory |
| `ow_log.h`, `ow_log.c` | record logs: checked records for crash-safe saves, `ow_put` with a power-cut test hook, flush and sync |
| `ow_replay.h`, `ow_replay.c` | replay files: a game's header, fixed-size input frames in chunks, a checked trailer |
| `ow_frame.h` | the frame clock: whole milliseconds for each frame that add up to the real time, and the hold on the frame rate |
| `ow.h` | includes all of the above except `ow_frame.h` |
| `plat/ow_win.h`, `plat/ow_win.c` | Windows layer: one Win32 window with an OpenGL 1.1 context, key and mouse state, mouse-look, F11 full screen, dropped files, frame timing |
| `plat/ow_nds.h`, `plat/ow_nds.c` | DS / DSi layer (BlocksDS): start-up, vblank clock, SD card folder, error screen, lid |

`make` here builds `build/libow.a` and runs `tests/test_ow.c`, which needs nothing from any game.

Rules: no floating point (`make float-guard`), and never change the bytes a function writes or the number
it returns, because saves, replays and check numbers in the games depend on them. A change that must alter
them gets a new function or a new file version instead.

The `plat/` layers are not part of `libow.a` or the host tests, because they need Windows or the DS:
each game compiles `plat/ow_win.c` into its Windows build and `plat/ow_nds.c` into its DS build
(include them as `"plat/ow_win.h"` and `"plat/ow_nds.h"` with `-Iow-core`). They hold only what every game
needs; drawing and key mapping stay in each game. Voxel-X's region-and-commit save scheme stays in its
`core/save.c`, built on `ow_log`, until a second game needs it.

## Where it lives
The source of truth is this folder in the Studio-X repo (moved here from Voxel-X on Dec 16, 2026, unchanged).
Each game keeps a pinned copy in its own `ow-core/` folder, refreshed with that game's
`tools/sync-ow-core.sh /path/to/Studio-X`, and then runs its own `make test` to prove its check numbers did
not move. Change ow-core here, never in a game's copy. The shared rules every game follows are in
`docs/shared-rules.md`.
