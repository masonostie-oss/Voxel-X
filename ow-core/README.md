# ow-core 0.1.0

The shared engine core of the Ostie Works X line (Voxel-X first, then Unit-X and Civil-Cities-X).
Pure C99, integer only, no OS or GPU headers beyond `stdio.h`, so every machine computes the same numbers.

| File | What it holds |
| --- | --- |
| `ow_fx.h`, `ow_fx.c`, `ow_sintab.h` | `fx32` 20.12 fixed point, `floor_shift`, `fx_mul`, `fx_div`, `fx_sin`, `fx_cos` (65,536 angle steps, table of 1,024) |
| `ow_bytes.h` | little-endian 16, 32 and 64-bit read and write |
| `ow_crc.h`, `ow_crc.c` | CRC-32 (IEEE) |
| `ow_arena.h`, `ow_arena.c` | an arena that hands out pieces of one block of memory |
| `ow_log.h`, `ow_log.c` | record logs: checked records for crash-safe saves, `ow_put` with a power-cut test hook, flush and sync |
| `ow_replay.h`, `ow_replay.c` | replay files: a game's header, fixed-size input frames in chunks, a checked trailer |
| `ow.h` | includes all of the above |

`make` here builds `build/libow.a` and runs `tests/test_ow.c`, which needs nothing from any game.

Rules: no floating point (`make float-guard`), and never change the bytes a function writes or the number
it returns, because saves, replays and check numbers in the games depend on them. A change that must alter
them gets a new function or a new file version instead.

Not here yet: the Windows and DSi platform layers (input, clock, files, drawing) still live in each game's
`plat/` folder, and Voxel-X's region-and-commit save scheme stays in its `core/save.c`, built on `ow_log`.
Both move once a second game needs them.

## Where it lives
For now the source of truth is this folder in Voxel-X. Once ow-core moves to the Studio-X repo, Voxel-X
keeps a pinned copy here, refreshed with `tools/sync-ow-core.sh /path/to/Studio-X`.
