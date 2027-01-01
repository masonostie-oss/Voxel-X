# Voxel X

**A block-building game that runs the same world on a Windows PC and a Nintendo DSi.**
Version 2.0.1 by [Ostie Works](https://www.youtube.com/@OstieWorks). Made with [Studio X](https://github.com/masonostie-oss/Studio-X). It was called OstieCraft up to 0.2.

[![build](https://github.com/masonostie-oss/Voxel-X/actions/workflows/build.yml/badge.svg)](https://github.com/masonostie-oss/Voxel-X/actions/workflows/build.yml)
![version](https://img.shields.io/badge/version-2.0.1-green)
![license](https://img.shields.io/badge/license-MIT-blue)
![platforms](https://img.shields.io/badge/platforms-Windows%20%7C%20Nintendo%20DSi-lightgrey)

<p align="center">
  <img src="docs/img/title.png" width="49%" alt="The title screen over a river valley at sunrise">
  <img src="docs/img/gameplay.png" width="49%" alt="Playing in a meadow under snowy mountains, with a ruined tower, sheep and cows, a tungsten sword in hand, the map, bars for health and food, and the hotbar">
  <img src="docs/img/mountains.png" width="32%" alt="A snowy mountain range behind a slope of spruce trees">
  <img src="docs/img/dungeon.png" width="32%" alt="A mossy stone dungeon with a flooded floor, a chest and a Zombie">
  <img src="docs/img/inventory.png" width="32%" alt="The bag, with tungsten armor worn and quick recipes below">
  <img src="docs/img/animals.png" width="32%" alt="A cow, a sheep, a pig, a chicken and a wolf in tall grass">
  <img src="docs/img/monsters.png" width="32%" alt="A Skeleton, a Zombie and a Vampire at dusk">
  <img src="docs/img/ashlands.png" width="32%" alt="A hooded Ghost over a lake of lava in the Ashlands">
  <img src="docs/img/chests.png" width="32%" alt="A chest, a large chest and a furnace in the grass">
  <img src="docs/img/lands.png" width="66%" alt="Twelve of the lands: meadow, jungle, savanna, desert, badlands, swamp, dark forest, autumn forest, ice spikes, highland crags, snowy taiga and a mushroom island">
</p>
<p align="center"><sub>The Windows version of 2.0.</sub></p>

<p align="center">
  <img src="docs/img/dsi-gameplay.png" width="24%" alt="The DSi version: the same meadow on the top screen, the map, buttons and hotbar on the touch screen">
  <img src="docs/img/dsi-dungeon.png" width="24%" alt="The DSi version in the same flooded dungeon">
  <img src="docs/img/dsi-ash.png" width="24%" alt="The DSi version in the Ashlands">
  <img src="docs/img/dsi-inventory.png" width="24%" alt="The DSi version's bag on the top screen and its recipes on the touch screen">
</p>
<p align="center"><sub>The Nintendo DSi version of 2.0, both screens, in the same worlds.<br>These pictures are drawn on a PC: the first set by the Windows version's own drawing code, the second by a stand-in DSi in <a href="https://github.com/masonostie-oss/Studio-X">Studio X</a>. Every texture and sound is made in code.</sub></p>

<!-- PASTE-IN: a photo or short clip of it running on a real DSi, and your YouTube video link. -->

## What it is

A from-scratch take on Beta-era Minecraft, built in C so that one engine runs on a PC and on a DSi. A world saved on one opens on the other.
The DSi is the hardware limit on purpose: the aim is to match Beta's *mechanics* and let view distance be whatever the DSi can afford.

## At a glance

- **Survival:** tools and armor in five materials (wood, copper, iron, tungsten, diamond), drops you pick up, a 36-slot inventory, crafting, furnaces, chests, smooth bars of 100 for health, food, armor and air, day and night.
- **World:** 18 big lands with smaller ones inside them, mountain ranges, frozen seas, rivers, caves, ores, six kinds of dungeon and small places to find, from y -96 to 303, plus the Ashlands (called the Nether before 1.2).
- **Creatures:** animals, monsters, wolves, slimes, Ghosts and Revenant Raiders in the Ashlands, arrows and bows, boats and minecarts.
- **Spark dust** (redstone before 1.2): wire, torches, repeaters, pistons, doors, note blocks, jukeboxes, dispensers.
- **Fire, weather,** farming, beds, maps, achievements, sound and an original soundtrack.
- **Controllers and touch:** Xbox-style controller on PC, stylus and buttons on the DSi.
- **Safe saves:** a power cut during a save keeps either the old save or the new one, never a mix.
- **Replays:** the game is deterministic, so a recording of the inputs plays back exactly.

What changed in each version, and what is planned: [`CHANGELOG.md`](CHANGELOG.md). Fuller notes: [`docs/FEATURES.md`](docs/FEATURES.md).

## Status

Voxel X 2.0.1 is the latest version. Every Beta 1.7.3 block, item, creature and system is in, and much that Beta never had.
The big steps since 1.0:

- **1.2 to 1.5:** our own names, a sharper PC, new item screens, new stones, ores, woods and building shapes.
- **1.6 and 1.7:** tall worlds with deep ground, and many more lands, each with its own plants, creatures and sound.
- **1.8, night life:** campfires, quick sleep, the Vampire, graves, World settings, and crops that grow while you're away.
- **1.9, speed:** about twice as quick on foot on the DSi. 1.9.7 adds texture packs.
- **1.9.8, the rebuild:** new tools, armor, bars, land, places and art, painted creatures, and water, doors and chests that move.
- **1.9.9, the tutorial:** hints in Settings, and a small island that teaches the basics.
- **2.0:** tools that face the right way in your hand, new chests, a death screen, and a "What's new" page on the title screen. 2.0.1 plays the same and makes room for what comes next.

The Windows build compiles with no warnings and `make test` passes; the versions up to 1.9.8 have been played on a real DSi and PC along the way.

Next are a bigger living world on the PC (2.0.2) and Copper Wire (2.1); the road to 10.0 is in [`CHANGELOG.md`](CHANGELOG.md). What is still open is listed under "Not in yet" below and in the [project guide](docs/Voxel-X_Project_Guide.md).

## Documentation

| | |
|---|---|
| [`docs/Voxel-X_Project_Guide.md`](docs/Voxel-X_Project_Guide.md) | What exists, how it is built and tested, how the code works, what is unfinished |
| [`docs/Project_History.md`](docs/Project_History.md) | How it was built, version by version, as written at the time |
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
new one, never a mix.

**Which worlds open:**
- **Made in 1.9.8 or later:** they open in that version and every later one.
- **Made before 1.9.8:** they don't open in 1.9.8 or later, because too many of the rules changed. They stay in your list, marked as from an
  older version, and nothing in them is changed. They still open in the version you last played them in. The same goes for replays.
- **From a newer version than yours:** they open read-only, or not at all, with a message saying a newer version is needed.

## Import Save
Pick a world folder (one containing `world.meta`, `level.oww` and `r.*.orr` files). Its world files are copied in with your worlds.
On the DSi it browses the SD card; on Windows it browses drives, and you can also drag a folder onto the window.
This reads this game's own worlds only, not Minecraft worlds. A world made on one machine opens on the other.

## Build
- `make test` runs the ow-core, core and app tests (needs gcc).
- `make -C ow-core` builds and tests ow-core on its own.
- `make windows` needs `x86_64-w64-mingw32-gcc`.
- `make -f Makefile.ds BLOCKSDS=/path/to/blocksds` needs BlocksDS (see the Makefile header).
- Settings > Parity check prints two hashes: the terrain/physics check (`9D79E90B`, new in 0.7.3 with Beta-style walking) and the new simulation check (`sim 691A7E23` since 1.9.8, `D4177FCF` in 1.8 to 1.9.7, `6B2F6940` in 1.7, `48F49275` in 1.6 and 1.6.5, `55FF4030` in 1.5 and 1.5.1, `4208B6E8` in 1.4.1, `06EEEA0A` in 1.4, `722D02C0` in 1.3 to 1.3.2, `85BD1238` from 1.1 to 1.2.5; it changes whenever blocks or the scripted run change). Both must be identical on every machine; if either differs, the machines no longer agree.
- Pause > Settings > "Record replay" writes `replay.orp` into the world folder (valid for replay only if started on a world with no earlier edits; it warns if the world has some).

- Every push to GitHub runs the tests and both builds, and plays the heavy scenes on Studio X's stand-in DSi. To do that here: `studio/tools/heavy.sh voxel_x /path/to/Voxel-X origin/main` in a copy of Studio-X.

## The engine: Studio X
Voxel X is made with Studio X, the Ostie Works engine and the workshop around it.
`ow-core/` holds the engine's core, the pieces that are not about blocks, shared with the other Ostie Works X games:
fixed-point math and the sine table, CRC-32, little-endian bytes, the memory arena, crash-safe record logs
and replay files, plus the Windows and DS layers. It has its own tests and builds without anything from Voxel-X.
Its main copy lives in the Studio-X repo; this folder is a pinned copy (see `ow-core/PINNED`). Don't edit it here:
change it in Studio-X, then run `tools/sync-ow-core.sh /path/to/Studio-X` and `make test`. See `ow-core/README.md`.

See `docs/Voxel-X_Project_Guide.md` for the full status and known problems.

## Not in yet
Villages and other structures (8.0 and later; see the change log). Torches never burn out, as in Beta.
View distance on the DSi is short: a round 24 blocks that fades into the sky (fixed since 1.9, so it can run smoothly). On the DSi, grass, flowers, cane and mushrooms thin out toward the edge of the view.

## Legal
Voxel X is an independent project. It is **not** affiliated with, endorsed by, or connected to Mojang Studios, Microsoft, or Nintendo. "Minecraft" is a trademark of Mojang Studios. This repository contains no Mojang code, textures, sounds or text, and no Nintendo code; the DSi build uses the open-source BlocksDS/libnds toolchain. Licensed under the [MIT License](LICENSE), copyright Ostie Works.
