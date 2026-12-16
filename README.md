# Voxel X 0.3.1

This game was called OstieCraft up to 0.2.

A block-building game by Ostie Works. It runs the same world code on Windows and on Nintendo DSi (it also boots on an original DS, with a shorter view).
Home screen: **Play** (New World, My Worlds, Import Save) and **Settings**.

## Run it
- **Windows:** put `Voxel-X.exe` in any folder and run it. Worlds are saved in a `saves` folder next to it.
  Keys: WASD move, mouse look, left click dig, right click place, 1-9/0/-/= or wheel pick block,
  Space jump, Shift sink, F fly (creative), E craft, Esc pause, F11 fullscreen.
- **DSi / DS:** copy `Voxel-X.nds` to the SD card and start it from a homebrew launcher
  (TWiLight Menu++, a flashcart menu...). Worlds live in `voxel-x/saves` on the card.
  D-pad move, A jump, B sink, R dig, L place, X/Y pick block, Start pause, Select fly (creative),
  stylus drag looks around, tap the hotbar to choose a block.

## World folders
Each world is a folder holding:
- `world.meta`: name, seed, mode, and which versions can read it;
- `level.oww`: the log of saves (player, inventory, and how much of each region file is saved);
- `r.<x>.<z>.orr`: one file per 32 x 32 columns of the world, holding its blocks by name.

`.tmp` and `.bak` files may appear for a moment while a world is tidied up on Save and Quit; the game
settles them the next time it opens the world. A power cut during a save keeps either the old save or the
new one, never a mix. Worlds from a newer version open read-only (or not at all, with a message saying a
newer version is needed). Worlds made by 0.1 and 0.2 (with a `save.oww` file) do not open in this build.

## Import Save
Pick a world folder (one containing `world.meta`, `level.oww` and `r.*.orr` files). Its world files are copied into My Worlds.
On the DS it browses the SD card; on Windows it browses drives, and you can also drag a folder onto the window.
This reads this game's own worlds only, not Minecraft worlds. A world made on one machine opens on the other.

## Build
- `make test` runs the ow-core, core and app tests (needs gcc).
- `make -C ow-core` builds and tests ow-core on its own.
- `make windows` needs `x86_64-w64-mingw32-gcc`.
- `make -f Makefile.ds BLOCKSDS=/path/to/blocksds` needs BlocksDS (see the Makefile header).
- Settings > Parity check prints two hashes: the terrain/physics check (`F6CF6C72`) and the new simulation check (`sim CBB33C77`). Both must be identical on every machine; if either differs, the machines no longer agree. (The `sim` value has been verified on PC only, not yet on DS.)
- Pause > Settings > "Record replay" writes `replay.orp` into the world folder (valid for replay only if started on a world with no earlier edits).

## ow-core
`ow-core/` holds the engine pieces that are not about blocks, shared with the other Ostie Works X games:
fixed-point math and the sine table, CRC-32, little-endian bytes, the memory arena, crash-safe record logs
and replay files. It has its own tests and builds without anything from Voxel-X. See `ow-core/README.md`.

See `docs/Voxel-X_Project_Guide.md` for the full status, plan and known problems.

## Not in 0.1
Chests, furnaces, health and fall damage, day and night, sound, item entities, mobs, flowing water.
View distance on DS is short (32 blocks on DSi, 16 on a DS).
