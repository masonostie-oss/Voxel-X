# Voxel X

**A block-building game that runs the same world on a Windows PC and a Nintendo DSi.**
Version 1.9.7 by [Ostie Works](https://www.youtube.com/@OstieWorks). It was called OstieCraft up to 0.2.

[![build](https://github.com/masonostie-oss/Voxel-X/actions/workflows/build.yml/badge.svg)](https://github.com/masonostie-oss/Voxel-X/actions/workflows/build.yml)
![version](https://img.shields.io/badge/version-1.9.7-green)
![license](https://img.shields.io/badge/license-MIT-blue)
![platforms](https://img.shields.io/badge/platforms-Windows%20%7C%20Nintendo%20DSi-lightgrey)

<p align="center">
  <img src="docs/img/title.png" width="32%" alt="Voxel X title screen">
  <img src="docs/img/gameplay.png" width="32%" alt="Playing in a grassland with the map in the corner, hearts and food, and the hotbar">
  <img src="docs/img/inventory.png" width="32%" alt="The inventory and recipe screen">
</p>
<p align="center"><sub>The Windows build running under Wine with software rendering (so the frame rate is not what a real PC gives). Every texture and sound is made in code.</sub></p>

<!-- PASTE-IN: a photo or short clip of it running on a real DSi, and your YouTube video link. -->

## What it is

A from-scratch take on Beta-era Minecraft, built in C so that one engine runs on a PC and on a DSi. A world saved on one opens on the other.
The DSi is the hardware limit on purpose: the aim is to match Beta's *mechanics* and let view distance be whatever the DSi can afford.

## At a glance

- **Survival:** tools that wear out, drops you pick up, a 36-slot inventory, crafting, furnaces, chests, health and hunger, day and night.
- **World:** Beta's 11 biomes, continents and rivers, caves, lakes, lava, springs, ores and dungeons, plus the Ashlands (called the Nether before 1.2).
- **Creatures:** animals, monsters, wolves, slimes, Ghosts and Revenant Raiders in the Ashlands, arrows and bows, boats and minecarts.
- **Spark dust** (redstone before 1.2): wire, torches, repeaters, pistons, doors, note blocks, jukeboxes, dispensers.
- **Fire, weather,** farming, beds, maps, achievements, sound and an original soundtrack.
- **Controllers and touch:** Xbox-style controller on PC, stylus and buttons on the DSi.
- **Safe saves:** a power cut during a save keeps either the old save or the new one, never a mix.
- **Replays:** the game is deterministic, so a recording of the inputs plays back exactly.

What changed in each version, and what is planned: [`CHANGELOG.md`](CHANGELOG.md). Fuller notes: [`docs/FEATURES.md`](docs/FEATURES.md).

## Status

Voxel X 1.9.7 is the latest version, after 1.0, the first release, 1.1 (fixes), 1.2 (our own names), 1.2.1, 1.2.2, 1.2.3 (Limited or Unlimited worlds), 1.2.4 (a quicker DSi), 1.2.5 (new item screens), 1.3 (new stones and ores), 1.3.1 (faster new land, walking legs), 1.3.2 (a sharper PC), 1.4 (building shapes), 1.4.1 (the gaps and extras), 1.5 (new woods), 1.5.1 (the wood picker), 1.6 (deep ground) and 1.6.5 (deep ground made as you come near): new worlds are tall, from -96 to 287, and now have 44 lands, each with its own ground, plants, trees, creatures and sound (1.7, every land), 1.7.7 tidies what 1.7 left out, and 1.8 (night life) brings animals that wait for you, crops that grow while you're away, campfires, quick sleep, the Vampire, World settings, graves and igloos. 1.8.1 and 1.8.5 fix and finish 1.8, and 1.9 (speed) makes the DSi about twice as quick on foot and lifts the limit on chests, furnaces, signs and paintings. 1.9.7 adds texture packs. It is Beta 1.7.3-style survival, on Windows and on the Nintendo DSi, with every Beta 1.7.3 block, item, creature and system in, and the extras listed in [`docs/FEATURES.md`](docs/FEATURES.md). The Windows build compiles with no warnings and `make test` passes; each version has been played on a real DSi and PC along the way.

Next are 1.9.8 (new tools, bars, land and art) and 1.9.9 (the tutorial), then 2.0; the road to 10.0 is in [`CHANGELOG.md`](CHANGELOG.md). What is still open is listed under "Not in yet" below and in the [project guide](docs/Voxel-X_Project_Guide.md).

## Documentation

| | |
|---|---|
| [`docs/Voxel-X_Project_Guide.md`](docs/Voxel-X_Project_Guide.md) | What exists, what is proven, what is unfinished, the plan |
| [`CHANGELOG.md`](CHANGELOG.md) | Every version so far, and the planned ones |
| [`docs/FEATURES.md`](docs/FEATURES.md) | Fuller notes for every version |
| [`docs/PROPOSED.md`](docs/PROPOSED.md) | Design changes: decided, still open, and parked |
| [`docs/Portable_Voxel_Engine_Blueprint_v2.md`](docs/Portable_Voxel_Engine_Blueprint_v2.md) | The original engine blueprint (history; the code and guide have moved on) |
| [`THIRD_PARTY.md`](THIRD_PARTY.md) | What the project uses from others |

## Run it
- **Windows:** put `Voxel-X.exe` in any folder and run it. Worlds are saved in a `saves` folder next to it.
  Keys: WASD move, mouse look, hold left click to dig, right click place or use, 1-9 or wheel pick a slot,
  Space jump, Shift sink, F fly (creative), E items and crafting, hold C to zoom, V to see yourself, Esc pause, F11 fullscreen.
  Your username is under the button at the bottom left of the title screen.
- **DSi:** copy `Voxel-X.nds` to the SD card and start it from a homebrew launcher
  (TWiLight Menu++, a flashcart menu...). Worlds live in `voxel-x/saves` on the card.
  D-pad move, A jump, B sink, hold R to dig, L place or use, X/Y pick a slot, Start pause, Select fly (creative),
  stylus drag looks around, tap the hotbar to choose a slot, the Items button opens your inventory,
  the Zoom button zooms in until you tap it again, your face beside it shows you from behind and from the front, and a tap on the map makes it bigger or hides it.

- **Texture packs** (Settings, Graphics): Voxel X, Classic and Retro are in the game. Your own go in `packs`, next to `saves`: a
  folder or a .zip each, or drop the .zip on the window. Starter pack makes one to draw over; Save for DSi makes the DSi's
  copy, which goes in `voxel-x/packs` on its SD card.

## World folders
Each world is a folder holding:
- `world.meta`: name, seed, mode, and which versions can read it;
- `level.oww`: the log of saves (player, inventory, health, time, chests and furnaces, and how much of each region file is saved);
- `r.<x>.<z>.orr`: one file per 32 x 32 columns of the world, holding its blocks by name.

`.tmp` and `.bak` files may appear for a moment while a world is tidied up on Save and Quit; the game
settles them the next time it opens the world. A power cut during a save keeps either the old save or the
new one, never a mix. Worlds from a newer version open read-only (or not at all, with a message saying a
newer version is needed). Worlds made by 0.1 and 0.2 (with a `save.oww` file) do not open in this build.
Worlds made by 0.3 open in 0.4 and are upgraded the first time they are opened; after that 0.3 says they need a newer version.
In the same way 0.4 worlds open in 0.4.1 (full food, nothing on the ground) and are then too new for 0.4,
0.4.1 worlds open in 0.5 (still with classic terrain) and are then too new for 0.4.1, 0.5 worlds open in 0.5.1 and are then too new for 0.5,
and 0.5.1 worlds open in 0.6 (no dungeons in their terrain) and are then too new for 0.5.1.
0.7 worlds open in 0.7.1 (nothing worn) and are then too new for 0.7.
The same holds from then on: a world opens in any later version, and once saved there the earlier version opens it read-only or asks for a newer one (a world opened in 1.2.2 opens read-only in 1.2, for example).

## Import Save
Pick a world folder (one containing `world.meta`, `level.oww` and `r.*.orr` files). Its world files are copied in with your worlds.
On the DSi it browses the SD card; on Windows it browses drives, and you can also drag a folder onto the window.
This reads this game's own worlds only, not Minecraft worlds. A world made on one machine opens on the other.

## Build
- `make test` runs the ow-core, core and app tests (needs gcc).
- `make -C ow-core` builds and tests ow-core on its own.
- `make windows` needs `x86_64-w64-mingw32-gcc`.
- `make -f Makefile.ds BLOCKSDS=/path/to/blocksds` needs BlocksDS (see the Makefile header).
- Settings > Parity check prints two hashes: the terrain/physics check (`9D79E90B`, new in 0.7.3 with Beta-style walking) and the new simulation check (`sim D4177FCF` in 1.8 and 1.9, `6B2F6940` in 1.7, `48F49275` in 1.6 and 1.6.5, `55FF4030` in 1.5 and 1.5.1, `4208B6E8` in 1.4.1, `06EEEA0A` in 1.4, `722D02C0` in 1.3 to 1.3.2, `85BD1238` from 1.1 to 1.2.5; it changes whenever blocks or the scripted run change). Both must be identical on every machine; if either differs, the machines no longer agree.
- Pause > Settings > "Record replay" writes `replay.orp` into the world folder (valid for replay only if started on a world with no earlier edits; it warns if the world has some).

## ow-core
`ow-core/` holds the engine pieces that are not about blocks, shared with the other Ostie Works X games:
fixed-point math and the sine table, CRC-32, little-endian bytes, the memory arena, crash-safe record logs
and replay files, plus the Windows and DS layers. It has its own tests and builds without anything from Voxel-X.
Its main copy lives in the Studio-X repo; this folder is a pinned copy (see `ow-core/PINNED`). Don't edit it here:
change it in Studio-X, then run `tools/sync-ow-core.sh /path/to/Studio-X` and `make test`. See `ow-core/README.md`.

See `docs/Voxel-X_Project_Guide.md` for the full status, plan and known problems.

## Not in yet
Villages and other structures (8.0 and later; see the change log). Torches never burn out, as in Beta.
View distance on the DSi is short: a round 24 blocks that fades into the sky (fixed since 1.9, so it can run smoothly). On the DSi, grass, flowers, cane and mushrooms thin out toward the edge of the view.

## Legal
Voxel X is an independent project. It is **not** affiliated with, endorsed by, or connected to Mojang Studios, Microsoft, or Nintendo. "Minecraft" is a trademark of Mojang Studios. This repository contains no Mojang code, textures, sounds or text, and no Nintendo code; the DSi build uses the open-source BlocksDS/libnds toolchain. Licensed under the [MIT License](LICENSE), copyright Ostie Works.
