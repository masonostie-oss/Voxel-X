# What is in each version

The full feature notes for every Voxel X version, newest version first.
The short overview and how to run the game are in the [README](../README.md); known problems are in the [project guide](Voxel-X_Project_Guide.md), and the plan is in the [change log](../CHANGELOG.md).

## Voxel X 2.0.1, room to grow
- **Nothing a player sees changes.** REPLAY_VERSION stays 32 and DATA_VERSION 24; the sim digest and the self-check are 2.0's. 401 replays recorded by 2.0's own core and about 750 games of random play came out the same in both, down to the saved bytes.
- **Limits** (core/limits.h, on Studio X's ow-core/ow_limits.h): a row has a name, the DSi's number, one for machines in between, the PC's, and whether it changes how a run comes out (`OW_RULES`) or only what is shown (`OW_DRAW`). Rules read `LIM(s, name)`, arrays are sized by `OW_MOST(name)`. In the DSi build every limit is a plain constant. `Sim.machine` says which list a game goes by, and a replay keeps it (two spare bits of its header): a DSi won't play back a run made by other rules.
- **Before 2.0.2 makes a rule differ:** saves and replay headers are sized by `OW_MOST`. They have to go by the smallest list that can hold the world, or a DSi can't open a PC's world.
- **A player** is a `Person` (core/core.h): `Sim.who[PEOPLE_MAX]`, `Sim.people` of them. Rules that act on somebody take `Person *me`; the app and both platforms read theirs with `YOU_IN(s)`. `sim_join` adds one, and `sim_step` takes an input for each. Creatures look for the nearest (`sim_near`), land lives round each, and `sleep_tick` waits for everyone. Saves, statistics and achievements are the first player's only until 4.1.
- **A flare** in the air is saved as one (`arrow_unpack`).
- **Cost on the DSi:** the program and its fixed memory are 7 KB smaller, because it no longer keeps room for the PC's 400 particles. The rules do 0.6% more work, counted on a PC, standing, walking, running at night and flying.
- **Checks:** `test_limits201`, `test_two201` and `test_flare201` in test_core; `test_limits` in ow-core's own tests.

## Voxel X 2.0, what's new
- **The page** (`ST_NEWS`, app/news_page.h, part of app.c): `NEWS` has a picture, a title and four lines of up to 38 letters for each page, with the button words of app/hints_page.h. It never tells what the tutorial island keeps for you to find. Nothing is saved, and it doesn't come up by itself.
- **Checks:** `test_news20` in test_app: each page's picture is an item, all of it fits both screens, it goes round, and Back leads to the title.

## Voxel X 2.0, looks
- **Held things** (app/held.c): `HOLDS` has a row for each kind (pick, shovel, saw, sword, bow, rod, shears, upright, thing, block): the grip on its picture, its turn, and its place in your view and on your arm. `held_shape(item, place)` gives the faces for your view, your body, the ground and a drawn bow, kept until the item changes; both platforms only draw them. The PC makes pictures solid. `body_rod_tip` is where the fishing line starts. A tool's picture has its handle at the lower left and its working side at the lower right, a bow its wood there: test_app checks it in every look.
- **Chests** (`SHAPE_CHEST`, core/mesh.c): 14 sixteenths each way, not opaque. `chest_box` is the one box for bumping, standing, aiming, outline and cracks, and reaches the cell's edge toward the other half (`chest_pair`). Mesh quads with a chest's picture and `QUAD_FINE` go through `chest_corners`, not `quad_corners`; the upper bits of `face` say which half and part. A chest's picture shows dots 1 to 14 (sides 2 down), and dots 5 to 11 must be plain: they run on where two halves meet. The latch is five faces on the PC, one on the DSi. REPLAY_VERSION 32.

## Voxel X 2.0, small fixes
- **REPLAY_VERSION 31** (spiders move differently). DATA_VERSION stays 24: nothing new is saved. The numbers `SPIDER_NIP` 5, `PL_FLY` 1843 (was 2048) and `PL_FLY_UP` 1290 (was 1434) are in core/numbers.h.
- **Death screen** (`ST_DEAD`, `dead_begin`, `dead_screen` in app/app.c): the Sim still puts the player home at once, with full health; the app holds the ticks and shows the place they fell. A world saved on it opens at home. The PC's eye sinks to the ground there while the picture darkens; the DSi's top screen holds its last picture and home's land loads meanwhile. Buttons wait `DEAD_WAIT` 700 ms.
- **Graves** (`graves_known`, core/grave.c): the newest, then those in `Sim.ent`, then those waiting in `World.park`, in the realm the player is in. The map shows up to 32.
- **Compass** (`sim_compass`): in the Molten Realm, the link whose near end is `port_from`; both were saved already.
- **Food preview** (`food_gain`, `food_tag`, `app_uses_line`): none in creative or with Hunger off.
- **Spiders** (`spider_shies`, core/mob.c): `spider_way` looks five ways for open ground or a wall it can climb. Cornered for `SPIDER_HISS` 20 ticks it nips, and is calm until you have been 4 blocks away for 30 seconds.
- **Fireflies and leaves** (app/fx.c, `FXK_FIREFLY`, `FXK_LEAF`): never on the DSi, at most 32 (64 in a swamp or by a firefly bush) and 36. They draw on fx.c's own random numbers, so the game runs the same without them.
- **Background** (`Input.away`, `frame_least`; plat/win/main.c): a frame of 66 or 200 ms, waited out in sleeps of 33 so the sound stays fed and coming back ends it at once.
- **Faces** (`all_cubes`, core/mesh.c): a section whose list of kinds, and its six neighbours', holds only whole opaque cubes is never copied out. In the DSi estimate (8 worlds, 24 blocks, Free) walking went from 33.8 to 34.0 frames a second and running from 38.0 to 38.8; a flight over new land waited 5 ticks for it instead of 15, and one over hills 8 instead of 28, most of that from the slower flight.
- **Opening with no memory** (`parse_commit`, `save_open`): the draw lists are given back and it tries once more; then the world isn't opened (`save_nomem`). Seen only in an emulator with far less memory than a DSi.
- **Checks:** `test_small20` in test_core and `test_small20_app` in test_app; `test_tree_to_diamond20` plays a new terrain 12 world from bare hands to a diamond pickaxe by the game's own rules (digging, picking up, crafting at the table, smelting); only the walking between is skipped.

## Voxel X 1.9.9, the tutorial

- **The island is a seed:** `ISLAND_SEED` (core/core.h) on the newest terrain. `gen_island` is asked wherever land, biome, tint, dungeons or loot come from the seed, so saves, copies and replays need nothing new. The seed's low byte is the island's number: a later island with new wings gets a seed of its own and old maps keep theirs.
- **Its blocks:** tools/island/island.py lays it out, tools/island/words.py has every sign and page with their limits checked, and tools/island/pack.py turns both into core/island_data.h (21 KB: 49 columns packed one by one, blocks by name) and app/hints_data.h. core/island.c unpacks one column at a time into 12 KB, taken the first time such a map is open. The DSi program is 36 KB bigger.
- **What a new map starts with** (`sim_island_start`): you in the hall in the early morning, 25 signs, 9 chests, 3 furnaces, 7 animals, two carts and a boat.
- **Signs** keep a number, not words (`sign_number`, marked in burn_max); `sign_words` lets app/hints_page.h fill in the buttons in use as the sign is drawn.
- **Rules there:** `Sim.limited` is `EDGE_KIND_ISLAND` (the edge 72 from block 8), no natural animals, monsters or bats, one zombie at a time from the cage, no achievements, nothing in the all-world statistics.
- **Checks:** test_core `test_island199` (blocks, signs, chests, loading order, the cart ride, a night, the edge, saving, and the DSi's busiest view: 1,177 of 1,386 faces from 536 places, and a walk over the pond's stones and up the trail), test_app `test_island199_app` (the tab, two maps, the signs' buttons).
- **The stops** (`sim_island_tick`, core/island.c, last in each Sim tick there): 11 tests on what the game already counts, and 6 secrets. They're kept in one `ENT_CART` record off the map (x -1, a number no cart gets), so saves, copies and replays carry them with no new format: burn has a bit for each stop, the doors and the ring; burn_max the secrets; the slots' counts how long you've been stuck where. `isle_says` turns a sign's first number into the one it shows now. The big doors open by a Spark torch set under each one, the ring's tinted glass turns to lamps one at a time, both only while you're near enough to see it.
- **The list** (`isle_list`, app/hints_page.h) takes `ST_ACH` there. The light is `fx_beam`: 4 see-through faces, never drawn over 22 blocks off, for the DSi's corners. `isle_leave` answers the button by your name.
- **Checks of the stops:** `test_isle_stops199`: each stop first in a new map, ticking no other; all of them backwards; the second hint; the doors, the button, the secrets and the ring; packed for a replay. In test_app: the list, the light, the button, and the map opened again.

## Voxel X 1.9.8, the rebuild: numbers for the whole
- **DATA_VERSION 24, DATA_OLDEST 24, REPLAY_VERSION 30.** Sim digest 691A7E23, TNT and busy tick F024DA1B, painted creatures 9103C3A3, Classic C3B4DEA4, picture names 956BD046.
- **DSi:** the program is 3,273 KB of 3,584. Picture memory has about 110 KB free of 256 in each of the three looks.
- **Packs:** the 25 names that went with the old tools, armor and gunpowder are in `gone_name` (app/pack_file.c). They're passed over in a pack, never used again for something else.

## Voxel X 1.9.8, the last pieces
- **Creatures in packs** (app/pack_skin.c): 45 painted skins by name in a pack's `creatures/` folder (`creatures/cow`, `zombie_desert`, `wolf_sitting_black`, `player`, `armor_iron`), 64 x 32, or 2 or 4 times that on the PC. `pack_coat` gives a skin in the look worn; one the pack doesn't have is the game's own. "Make a pack to start from" writes them all. A pack saved for the DSi carries the ones it changes after its scene (`VXP2`; one that changes none is still `VXP1`, and an older game passes over a `VXP2`). Retro and Classic keep the game's skins.
- **Sea arches** (`PK_ARCH`, `arch`, `arch_cell` in core/place.c): where a cliff 6 or more over the sea drops into it, a rib of the cliff's own rock runs out to a pillar on the sea's floor. `ARCH_TRIES` 512 of 1,024 such places; about one chunk in 460. It only fills air and water, and a boat passes under. Making land takes as long as before.
- **Files that a power cut can't take:** `text_begin`, `text_done` and `text_open` (core/save.c) keep settings.txt and stats.txt. The new file is written beside the old one as `.tmp`, flushed to the card, and then takes its place; its last line is `end=1`. The reader takes the file, unless only the `.tmp` is whole. `world.tmp` is read when world.meta is damaged too, not only when it's gone, and an imported world gets its world.meta last, so a copy cut short isn't listed. Region files, level.oww and maps had their own checksums and spares already. A replay or a speed test being written when the power goes is lost, and nothing else.
- **Furnaces that came with the land:** using a furnace (or a chest) with no block entity gives it an empty one, and `SIM_EV_FULL` if all are taken. Before, `Sim.open` was set with nothing behind it: the items screen shut itself, the game saw `open` and opened it again, at every other frame. The items screen also sends `OP_CLOSE` now when what it shows is gone.
- **Boats** (`boat_tick`): a bump of 0.15 a tick or more only plays a step on wood; before it broke the boat into 3 planks and 2 sticks. `ride_broken` is the only way one breaks.
- **Menus:** every screen looked at on the DSi and at 1440 and 1200 lines on the PC. The PC's World settings rows are 18 apart, so Weather is no longer under Back; even buttons on the title and pause screens; a pause starts on Resume (`set_state`); statistics clear of their buttons; in creative, messages and uses stay off the hotbar; the DSi says "Uses: 120/250".
- **Checks:** test_coats (test_pack), the arches in test_places198, `test_cut198` in test_core and test_app: a second process saves and is stopped at every byte of the file; `test_found198` (a cabin's furnace) and the furnaces in test_app's item screens.

## Voxel X 1.9.8, the art

- **Gear and ores:** core/gear_art.h holds a 16 x 16 drawing of letters for each tool shape, armor piece and ore, and each material's colours; `gear_draw` puts them together. A worn-out tool's stub is cut from its own picture. Retro has its own (app/tex_retro.c); Classic's new things are drawn in its old style (app/tex_classic_new.c), and its old pictures stay as they were.
- **Weak old blocks:** core/block_art.h, and `split_at` in core/tex.c for cracked bricks.
- **Swings:** app/swing.c has the places the hand passes for each kind of tool, in step with the Sim's knocks. `sim_can_mine` tells the clink (`SND_DIG_WRONG`) from a knock.
- **You:** core/body_art.h is your skin and one picture for all armor, whose colours have marks that only some sets show (grain, stitches, a gem, seams). `skin_you` leaves out what armor hides: 35 faces bare, 59 in full armor, one more for a tool in the hand. app/body.c holds your pose and the camera, which steps out up to 4 blocks and stops where a box of 0.4 blocks no longer fits. You always aim from your own eyes.
- **Grass on steps:** one check in core/mesh.c (`World.grass_steps`). On terrain 12 it makes 0.09% more faces (68 in 74,197, six places, as the DSi builds them).
- **Checks:** test_core (`test_you198`, `test_grass198`), test_app (`view_198`) and test_pack (`test_pairs`: no two solid blocks of the main look closer than 0.9 steps of 31, and at most 79 pairs closer than 2).

![Animals with their painted skins](img/animals.png)

![A Skeleton, a Zombie and a Vampire at dusk](img/monsters.png)

## Voxel X 1.9.8, things that move
- **Moving pictures** (app/move.c `FLOWS`, `flow_from`): a step is the still picture with its texels in other places, so any picture moves at any size and its palette stays. Still water sways in place, 32 steps of 180 ms, and still lava 32 of 240; they never slide. Running ones (`level` 1 to 8) wear pictures of their own, `T_WATER_FLOW` and `T_LAVA_FLOW`, made from the still ones unless a pack has `water_flow` or `lava_flow`: 16 steps of 110 ms and 16 of 330. Fire 8 of 90, portal 16 of 130. DSi (plat/ds/move_ds.h): steps made at the start, 25 KB; one is copied over the texture (128 bytes, fire and portals 512) in lines 192 to 208 of the blank, else next frame. PC (plat/win/move_gl.h): uploaded with its smaller copies. The 8 x 8 far pictures (Calm) stay still.
- **Movers:** `move_sounds` starts one from `SND_DOOR` and `SND_CHEST`; `World.out` keeps the block out of the mesh (`take_out`), `move_quads` draws the new state's boxes turned back about the corner it shares with the old one, and `mesh_put_back` adds its faces at the end without making the mesh again. A door still costs the one mesh its change always did; a chest opening costs one more. The Sim never waits; the chest's screen does, 400 ms at most.
- **Hand** (`hand_tick`, `hand_frame`, `hand_scene`; `Scene.hand`, `Scene.pull`): the arrow still leaves at the press, so the string is drawn during `bow_wait` and let down 1.5 s after.
- **Doors:** `door_mirrored`, `QUAD_MIRROR`: the picture turned round where the handle was at the hinge.
- **DSi cost** (instructions counted on a PC running ARM code, times 2.5 cycles; not timed on a DSi): nothing moving, under 0.02 ms a frame; a door 0.2 ms, a chest 0.25, a gate shutting 0.5; faces 12, 19, 36.
- **Creatures**: app/pose.c works out a `MobPose` for each one within 20 blocks, a tick for what it's about, a frame for how far it has got; core/skin.c `JOINTS` says which parts turn and about which point. The DSi lets its 3D hardware turn them (a matrix a joint), the PC turns the corners (`skin_turned`). Arms rise while a hit is 8 ticks away or less and within 3 blocks. On the DSi tails, ears and wings move within 9 blocks. Two hidden sides of the Frost Construct's snowballs and the hen's wings are painted now.
- **Painted creatures are sent faster on the DSi** (plat/ds/skin_ds.h, `skin_ready`): each face's corners are worked out once, 22 KB, and a step only shifts a leg's. Instructions counted for 12 animals in view: 158 thousand a frame before, 70 thousand after, and 10 thousand for all the movement (the plain boxes took 50 thousand). At 2.5 cycles each that is about 1.5 ms of a 33 ms frame, not timed on a DSi. The DSi program is 2,917 KB of 3,584.
- **Checks:** test_creatures198 (noses point at your eyes from either side, arms, limits, the Sim untouched); test_moving198: every facing starts and ends where the mesh has it, put back equals made afresh, the same run with and without drawing gives the same digest.

## Voxel X 1.9.8, small places and dungeons
- **core/place.c** holds all of it, for terrain 12 only. `gen_place` answers what stands in a column (a `Place`, at most one, whole inside its own column, so a section asks no neighbours); most columns say no after one hash. Answers are kept for 16 columns.
- **How often:** `PLACE_TRIES`, `WILD_TRIES` and `WATER_TRIES` in core/numbers.h, of 1,024. Uneven, wet or cave-cut ground turns a try away. Out of 96,800 columns: something to find in 1 of 79, something quiet in 1 of 115, igloos in 1 of 547, dungeons in 1 of 118.
- **Drawings** are letters, a string a row (`CABIN`, `TOWER` and so on, with `Plan` for the size and how uneven the ground may be). `look_of` gives a land its wood, stone, worn stone, dressed stone, slab, wall and stairs. `cell` turns a letter into a block, with `age` (1 to 3) for holes, moss, cobwebs and drifts, and fills in under floors and posts. `place_put` runs last in `gen_section_step`.
- **Trees:** `find_trees` leaves out trunks standing in a place or an igloo (`gen_place_clears`); the neighbouring columns agree, since the place never depends on trees.
- **No doors, beds, gates, trapdoors or campfires** in a place: `home_room_owned` skips its long walk only while none is loaded.
- **Dungeons:** `dun_build12` (gen6_under.c) picks kind, turn and depth, then keeps off lakes, great caverns and geodes and wants 3 to 28 open wall cells in the first room. `dungeon_lay` sets the cage and chests, `dungeon12_put` the blocks. `Dungeon` has `style`, `turn`, `b` (its corners) and `loot`.
- **Chests:** `gen_loot_at` says which `LOOT_` kind the land put there, `place_loot` fills it: first one of the kind's own four things, then 3 to 5 more by weight. Dungeon tiers change at y 10 and -30; the second chest is one tier up. Terrains 4 to 11 keep `dungeon_loot`.
- **Igloos:** `Igloo.state` 0, 1 worn, 2 snowed in; terrain 12 tries 1 column in 12.
- **Cost, counted on a PC with DSi-sized caches:** 70 columns in a row take 288.2M instructions (288.5M before) and 0.47M missed instruction reads (0.45M). By a place the DSi draws up to 95 faces more, 1,009 of 1,386 at most; inside a dungeon 338 at most. **Checks:** test_places198.

![A flooded dungeon](img/dungeon.png)

![A hut on stilts](img/hut.png)

## Voxel X 1.9.8, tools, armor and ores
- **Items** (core/items.c): `TIER_WOOD` to `TIER_DIAMOND`; each material's pickaxe, `*_SAW`, shovel and sword in that order (`tools` rows), speeds 2, 4, 6, 7, 9 and uses 59, 160, 250, 2000, 1561. Armor ids run leather, wood, copper, iron, tungsten, diamond, four pieces each, then `I_GOLD_CROWN`; `ItemInfo.speed` of armor is its material, and `sim_armor_piece` gives a fifth of `ARMOR_NUMBERS` for each step. Leather has no uses, so it never wears.
- **Mining order:** `BLOCKS[].tier` in core/blocks.c. Every shale block and ore needs copper or better.
- **Shovel, shears, saw** (sim.c `farm_use`, `do_place`, `fell_ok`). `ACH_HOE` comes from tilling, `ACH_BETTER_PICK` from a copper pickaxe.
- **Flare** (mob.c `flare_fire`, `flare_tick`): an `Arrow` with `ARROW_FLARE`; `pad` 1 once it hangs; `FLARE_TICKS` 700; gone past 160 blocks from the player. `map_cross` shows it.
- **Copper's green:** `copper_stage` (0 to 3), `armor_rgb`, `item_armor_icon`; slots, the bar and the player's figure use them.
- **TNT** has no item, recipe or drop any more. Its block and blast code stay for what bursts in the Molten Realm and for the tests.
- 1,559 block kinds used. **Checks:** test_gear198.

![Tungsten armor](img/armor.png)

![Every tool and armor recipe](img/tools.png)

## Voxel X 1.9.8, bars, beds and the night
- **Scale:** `HEALTH_MAX` and `FOOD_MAX` 100 (were 20): every hit, health, food and armor number is five times what it was, in core/numbers.h. Healing gives a point every `HEAL_EVERY` 16 ticks for `HEAL_TIRED` 60; starving takes `STARVE_HURT` 5 every `STARVE_EVERY` 80. `rules_fall` works in fixed point. `armor_cut` works in 125ths (100 points = 80 %).
- **Bars** (app.c `bar_draw`, `bars_step`, `draw_status`): 80 pixels for 100 points, a mark every 8, a 7 x 7 picture (`BAR_ICON`). The PC's glide in about an eighth of a second and keep `A.bar_trail`; the DSi's go in steps of two pixels (`DS_BAR`), so its top screen redraws only when they show a change. `sim_armor_piece` gives each piece's share of the armor bar.
- **Sleep** (sim.c `sleep_tick`, `sim_sleep_end`, `Sim.sleep_from`): each of the 100 ticks moves the time an even share of what is left, so it lands on morning (or 600 ticks before with an ambush). Crops catch up once, at the end or on waking. `sleep_scene` (app.c) shuts the eyes with `Scene.veil`, then takes the view from over the highest loaded land, looking east; in the Molten Realm the eyes stay shut. The DSi's veil is its main screen's brightness.
- **Realms:** `realm_of`, `realm_name` (portal.c).
- `save_open` refuses an older world (`Save.too_old`) without touching its files. The sleep record is `SL` with `sleep_from` after the slots. **Checks:** test_bars198, test_bars198_app.

## Voxel X 1.9.8, terrain 12
- `core/gen12.c`, called from `core/gen6.c` where `G12` (`g6_gen >= 12`); `GEN_VERSION` 12. Slow noises come from nodes 16 blocks apart (64 kept), quick ones through a memo of the last cell (`PM`). Everything stays a function of the seed and the spot, in the same steps as before.
- `g12_grid`: ranges (a belt with foothills, cut by passes), gullies, coasts, sea cliffs, islands at `>> 6`, the river valley's width. `g12_land` picks the land, `g12_col` the column's rock (`ROCK_*`) and cold, `g12_surface` the ground by slope in 32nds: stone past about 2 up in 1, loose ground from about 1.
- `g12_ice`: 0 open water, 1 bare ice, 2 ice under thin snow, 3 a ridge, 4 and up an iceberg (that less 3 high, half as deep again below). `g6_sea_ice` answers it for any spot without loading land. `gen_top` gives the top with the ice, for maps; `gen_surface` still gives the sea floor, so nobody starts on an iceberg.
- **Height and sea by terrain:** `HEIGHT_OF(gen)` (400 from 12: -96 to 303, 25 sections), `Y0_OF`, `SEA_OF(gen)` (75 from 12, 63 before). `SEA_LEVEL` is the older terrains' sea. World.meta keeps the height, and the terrain gives the sea.
- **Relief:** `flat` (from the rain, where the climate puts grassland) keeps Plains level; elsewhere hills are larger, and `N_VALE` lays valleys and uplands 18 blocks apart with level floors and tops. 9 x 9 plots level within 1 block: 30% of all land, 48% of Plains.
- `start_x` starts terrain 12 worlds on fairly level land no more than 37 over the sea.
- **Lands** (`g12_land`, `g12_fit`): 18 on land, with the 1.7 lands as patches; `land_home(b)` gives the big land a patch belongs to and `land_name(b)` its name. New ids `LAND_GREEN_TAIGA`, `LAND_GIANT_TAIGA`, `LAND_SEASONAL`, `LAND_GLACIER`. Trees `TS_TALL_SPRUCE` and `TS_TALL_PINE` are the giants with full tops, terrain 12 only. `M_ROUGH` and `S_ROUGH` step slopes and river banks unevenly without adding lone bumps (about 0.5 in 1,000 columns).
- **Green and gold woods:** the seasonal forest climate grows Forest, and `LAND_SEASONAL` only where `var2` is under `SEASON_GOLD`: 14% of land against 3%. Meadows have the Plains' share of tall grass (300 per mille, was 420), about 2 frames a second more there in the DSi model.
- **Swamp pools** in `g12_col` (`M_POOL`, `S_POOL`): down to 2 under the sea where the climate is a swamp's and the ground is under 6 over it; the pool stays Swamp, not Ocean or Beach. 27% of swamp is water.
- **Ores** (`ORES12` in core/gen6_under.c): depths with a true peak. `B_RUBY_ORE` (`emit` 3; `GLOW_LV` in core/mesh.c draws it at level 6, not full light), `B_TUNGSTEN_ORE`, `I_RUBY`, `I_RAW_TUNGSTEN`, `I_TUNGSTEN_INGOT`. Checked by `test_ores198`.
- **Create screen:** `OLD_LANDS` 0 in app/app.c hides Beta and Classic; 1 brings them back.
- **Fixed for every terrain:** `open_mask` could reuse the cave mask a vein still held (`open_last`), about 1 section in 144,000; `section_grows` read palette entries past `pal_n`.
- All terrains: a column works out only the heights that can hold land or air, and whole stone runs are filled at once. The land is the same.
- **Checks** (`test_terrain12`, and 12 in `test_lands_dsi17` and the floating land check): every land within 5,000 blocks, islands low, sudden rises, runs of bare ice, steepness, level Plains, maps against made land, sections in any order, squid and boats in narrow cracks, faces on ice and mountainsides.

![A mountain range](img/mountains.png)

## Voxel X 1.9.8, room for more kinds
- **`STATE_MAX` 4096** (was 2048; 1,557 used). About 64 bytes a state on the DSi, used or not: 40 in `BLOCKS`, the rest in 19 small tables. No file holds a state's number, so raising it again is that one line. A state's number is 16 bits everywhere (sections, meshes, saves' palettes).
- **Names:** the 128 KB table of written-out names is gone. `state_name` puts a name together when asked; `state_from_name` and `state_with` look in `name_head`/`name_next` (10 KB, filled at the end of `registry_init`) instead of comparing against every state.
- **`I_STICK` 1024** (was 512; 383 blocks used). Replays hold raw item numbers and check `I_END`, so older ones are refused.
- **Statistics:** `STAT_SLOT`/`STAT_ITEM` leave out the gap between blocks and items; stats.txt says `mined.stone=5`. Lines with a number (before 1.9.8) are still read as blocks. Before this, blocks from 256 and plain items from 512 weren't counted.
- **A commit's item names:** `NAMES_MAX` 1024 (was 512, and there are 522 kinds of item); a compile check keeps it above the number of items.
- **DSi:** program 2,871 KB, was 2,859. In the review's DSi model (24 blocks, Free) walk, run and flight keep their frame rates within 1 to 2%, which is how much runs differ.
- **Pictures: 1,024** (`TEX_MAX`, was 512; `T_COUNT` 390). The 10th bit is `Quad.w`'s top one, as the 9th is `h`'s: read a quad's width with `QUAD_W`, and call `quad_tex_set` once `w` and `h` are in place. The mesh key's parts have names now (`KEY_ON`, `KEY_SNOW`, `KEY_LIGHT`). 72 bytes of program, no memory; about 0.1 ms a frame of drawing in the DSi model. The plan needs an estimated 1,100 to 1,200 by 10.0, or about 1,000 if dyed blocks are tinted from one picture. Quads are never saved, so an 11th bit (the top of `x`, `y` or `z`) can come any time.
- **The DSi's picture memory** (256 KB; counted on a PC with packs-1.9.7's shared palettes, new pictures stood in for by recoloured ones): today's 390 and the items take 91 KB, 800 would take 178, 1,024 with 300 items 225, before 32 for the small far ones and about 45 for letters, paintings and skins. So it's enough to about 800. Past that, round pictures of more than 16 colours (63 today) to 16 as they load: 1,024 then take 167 KB and 656 palettes, which banks F and G hold together. Loading only the pictures near you isn't needed.
- **Checks:** test_room198. With `I_STICK` put back to 512 the digests were 1.9's own. A trial with all 4,096 states filled in gives the same land, meshes, light and digests.
- Never store a block or item number in a file.

## Voxel X 1.9.8, creatures and names of our own
- **Ghost** (`MOB_GHAST` in the code, saved by number; `ghost_haunts` in core/mob.c): `Mob.timer` counts the wail down (`GHOST_WAIL` 20 ticks), then an `ARROW_FIREBALL` leaves at `FLAME_SPEED` if it can still see you. `mob_damage` clears the wail. `FLAME_HURT` 20 on touch, `flame_out` in place of a blast. It stops at `GHOST_NEAR` 6 blocks and hovers up to a block over your feet, inside a sword's reach once you walk up. A flame sent back does 100.
- **Revenant Raider** (`MOB_PIGMAN`; `raider_fights`, `raider_minds`): `Mob.fuse` counts `RAIDER_SWING` 10 ticks with the arm up, then hits if you're near, or sets `RAIDER_MISS + RAIDER_DAZED` (30 ticks, damage times 2). `Mob.timer` is how long it stays angry (`RAIDER_FORGET` 300), set again twice a second while it sees you. `RAIDER_CALL` 12.
- **Looks** (core/skin_art.h `GHOST_`, `RAIDER_`): parts marked `ON_CALM`, `ON_ROUSED`, `ON_ACT` change its pose. Ghost 34 faces (40 wailing), Raider 40 (the painted ones before: 21 and 37). The two pictures take the same space as those they replace.
- **Sounds:** `SND_FIREBALL` arg 0 let go, 1 the wail, 2 going out. The Ghost, Raider and their hurts are made afresh in app/sound.c.
- **Items:** `I_ECTOPLASM`, at the end of the list.
- **Checks:** test_own198.

![A Ghost in the Ashlands](img/ashlands.png)

## Voxel X 1.9.7, texture packs
- **One place for pictures** (app/pack.h, app/pack.c): `pack_tex`, `pack_icon`, `pack_stub`, `pack_pixels` (16 x 16 RGB555) and, on the PC, `pack_full` (its own size, RGBA). Everything drawn asks these, not `tex_generate` or `item_icon`; `pack_rev()` goes up with each change and the menus' pictures (`pictures_load`), the bits' colours (fx.c) and the PC's textures (`pictures_setup`) load again. core/ never sees a pack; test_pack runs the simulation check with every look.
- **Names are for good:** `pic_name` gives each picture its file name (`blocks/stone`, `items/iron_pickaxe`, `sky/sun`), 542 now, by the names on the screen. Test_pack pins their checksum for 1.9.7's; a new block or item needs a line in `TEX_FILE` or `ITEM_FILE`, and the test says which is missing. 50 pictures (`pic_from`: beds from each side, wall torches, turned repeaters, joined Spark wire) are made from another unless the pack has them.
- **Classic** (app/tex_classic.c) is core/tex.c as it was at 1.9, with its checksum pinned: never edit it. A picture added after 1.9 comes from the main set.
- **Retro** (app/tex_retro.c): 8 rows of 8 letters a picture, 36 colours (`RETRO_RGB`), at most 8 a picture; the test finds missing pictures, holes, and blocks that look alike from far off.
- **Reading packs** (app/pack_file.c, not on the DSi): our own inflate, PNG (every kind, interlaced too) and .zip reader. Limits: 2,000 files, 64 MB, 1 MB a picture, 128 across, square; no name may lead out of the pack. Every checksum is checked; 1,000 damaged files are tried in test_pack. Solid pictures stay solid (`look_pixels`, `pack_full`). `pack_peek` opens only the few pictures a list shows.
- **The page** (app/pack_page.h, part of app.c): `ST_PACKS`, one pack looked into a frame, `pack_wear` puts one on or leaves the old. settings.txt has `pack=classic`, `retro` or `file:<name>`; none for the usual look. Left out of the plan: a pack's own title.png (the menus' scene is drawn from the pack, so none is needed).
- **For the DSi** (app/pack_vxp.c): `packs/<name>.vxp`, 181 KB: every picture in 16 colours, at most 384 shared palettes, found by a hash of its name, then the menus' scene (app/still_pic.c, which tools/title_pic.c uses too), all under one CRC-32. Read 256 bytes at a time: one long read came back wrong from an emulated card.
- **On the DSi** (plat/ds/main.c): `pictures_setup` fills all of texture memory, after `app_init` and again when `pack_rev()` has moved (`glResetTextures` first, so it never breaks up). `pal_join` (app/pack.c) shares palettes, since bank F holds 512: 184 for the main set, 20 for Retro, 384 at most for a saved pack; a picture over 16 colours stays 16-bit. test_pack counts palettes and bytes for every look (91 KB at most of what banks A and D hold). `still_look` puts up the menus' scene: a saved pack's own, for Retro plat/ds/files/retro.vxs, else title_pic.h (`make title-pic` makes both). retro.vxs is not in the program but a file inside the .nds, which `still_retro` opens by the name the launcher gives (`argv[0]`) when Retro is picked, 0.14 s in the emulator; with no name, no file or a damaged one the usual scene stays and Retro works as ever. Behind a menu in a world, `app_scene` has the picture drawn once more. Program: 3,065 of 3,584 KB, 105 more than 1.9 (Classic 55, Retro 32). The draw lists are dropped before new pictures or a saved pack are loaded, and made again after. Checked with every picture in bank D too. No cost while playing: the same number of textures, fewer palettes.

## Voxel X 1.9, speed
- **DATA_VERSION 22, REPLAY_VERSION 26.** The land of every terrain comes out as before, and the self-check and sim digest didn't move.
- **Draw lists** (plat/ds/main.c `dl_build`, `dl_draw`): each section's lit faces are kept as packed hardware commands, one list for each picture and face direction, and sent in one go. A section is drawn from lists only if all of its lists fit the frame's budget; otherwise face by face. Pictures are bound between lists, so the lists hold none. `make -f Makefile.ds NO_LISTS=1` builds without them.
- **Loops in fast memory** (`VX_HOT`): face corners, the view tests, sorting and drawing faces, and the light's spreading run from the DSi's ITCM as ARM code, 14 KB of 32. Whole-block faces find their corners by a table (`quad_corners`), and a section wholly inside the view skips the test for each face.
- **New land a step at a time** (`gen_section_step`): the column's plan, the land, ores and caves, carving and the rest, spread over frames, with the same blocks as in one go. `ds_load` (app/app.c) loads a part at a time by the DSi's own clock, and `app_idle` uses the wait for the screen too. Flying fast, the window of land sits a column ahead.
- **Sections of one kind** (`sec_one`): open sky and deep stone are kept as that one kind with no array, and a new column's light leaves out its deep stone (`lj_vpage`). `solid_through` passes over sections inside solid rock when faces are made.
- **Cave culling keeps its answer** (`World.cull_keep`, `world_topo`) until the eye's section, a column or a section's openings change.
- **Autosave** waits for a second of standing still, 3 minutes at most, and writes the world, its maps and the statistics in frames of their own. Pause, leaving and closing the lid still save all at once.
- **Short of memory** (`save_low_memory`): the DSi gives back its draw lists and tries the save once more. If that fails it says so and keeps you in the world.
- **Any number of chests, furnaces, signs and paintings:** past 192 blocks from the player one waits in the world's own list, saved with the commit, and comes back within 176. A furnace that comes back gets each tick it was away. The 1,024 in the Sim (`ENT_MAX`) are the near ones.
- **Small plants** (`plant_keep`) thin out from where the fog starts to the edge, picked by where each stands.
- **Picture memory:** bank D sits at texture slot 3, where libnds expects it; at slot 1 every picture placed there drew as nothing. `make test`'s slot-guard looks for it.
- **The speed test** (Settings, Speed test; `bench_land_route`) plays a world of its own by the game's ticks: walk, run, fly over new land and back, then over hills it finds. Results, with the time held for land, go to speedtest.txt.
- **On Mason's DSi** at 24 blocks, 1.8's way against 1.9's in the same test: walking 20 to 41 frames a second, running 26 to 50, flying 25 to 33 or 36.
- **Checks:** test_steps19, test_corners19, test_ents19, test_speedtest19. tools/convtrial opened and saved worlds from 1.0 to 1.8, block for block the same.

## Voxel X 1.8, night life
- **1.8.5 sweep:** `MobBox.pad` 3 = a detail that glows (`BG` in core/mob.c), drawn at full light on both screens and, on the DSi, past the 8-block detail range; the Vampire's eyes use it. `igloo_carve` puts a bed (foot x+1, head x+2, facing east) in every igloo; test_night184 checks it.
- **1.8.1 waiting creatures** (`Park` in `World`, core/mob.c): an animal, a tame or saddled one, a boat or a cart past `PARK_GO` (96) is packed (`mob_pack`, `mobx_pack`, burning, breath, fall, time left: `PARK_BYTES` 65) and kept world-wide; `park_tick` brings back up to 4 a pass within `PARK_BACK` (80), nearest first. Kept in the commit's tail (`park_write`, `park_read`), not per column in the region files as planned: simpler, and written with the rest of the commit at once. `herds_tick`: a new column with `gen_hash(...) % 8 == 0` gets 2 to 4 from the hash alone (no `sim_rand`), on grass, podzol or coarse dirt (mycelium for the Stag), 24 or more off and not within 60 degrees ahead. Animal refill: by day, behind the player, 24 or more off, under 4 within 48. The 1.5 pen guard is gone.
- **1.8.2 catch-up** (sim.c `catch_up_area`): a column with growing things that leaves the 3 x 3 keeps the world time it left (`Park.away`); coming back, each plant gets `t * rate * 46 / 409600` turns (rate 3 for random ticks, 1 for wheat), at most 64 and 100 days, played at noon. A field left a day: 203 stages against 186 watched (the plan's 5% is 10% here). Sleep catches up the 3 x 3 and furnaces (`sim_catch_up_sleep`). `B_CAMPFIRE`, `B_CAMPFIRE_OUT` (`SHAPE_SLAB_LOW`, light 15 and 0); flowing water beside douses it. home.c: `room_fill` floods up to 4,096 cells (doors, trapdoors and gates are walls; open sky only through up to 2 walled 1 x 1 chimneys); `home_sleep` sets the spawn first and sleeps second (`SLEEP_TICKS` 100); `sleep_tick` jumps to sunrise; the ambush (1 in 10 outside, `rules_sleep_ambush`) puts a Vampire beside you with `soft_hit` 200 (1 damage, can't kill).
- **1.8.3 monsters** (`MOB_VAMPIRE`, numbers.h row; `MK_PLAIN`, `MK_DESERT`, `MK_SNOW`, `MK_ELDER` in extra bits 4 and 5): a Creeper is freed at once; spawn turns one into a Vampire (a zombie on Easy before day 2); a Vampire won't step into block light 8 or more and is silent; `dark_spot` wants block light 0; `home_room_owned` (a door, trapdoor, gate, bed or campfire touched by the flood) stops spawns in the room. Effects `fx_hunger`, `fx_slow` (`player_slowed`, speed x 3/5), `fx_noheal`; arrows carry their kind in `pad` (`ARROW_KIND_DESERT`, `ARROW_KIND_SNOW`). `I_FANG`, `I_GOLD_NUGGET` (9 to an ingot and back), `I_SPOILED_MEAT`. Hard: a zombie breaks a wooden door in 120 ticks (`RULE_GRIEF`). World settings `Sim.rules[RULE_N]` (`RULE_START` as before), changed through `OP_RULE`; `ST_RULES` screen from the Create screen's top and the pause menu (it has the difficulty too).
- **1.8.4** core/grave.c: `grave_make` on death (unless `RULE_KEEP`): `grave_spot` searches ring by ring out to 32, 8 up or down, for air over a solid dry cube, else `stood_x/y/z` (last safe ground, `grave_stood` each tick); two records at the cell, `ENT_GRAVE` (pockets 0 to 26) and `ENT_GRAVE2` (27 to 35 and the 4 worn), `B_GRAVE` hard 255. `grave_use` puts each piece back in its own slot when free (`SAY_GRAVE_BACK`, `SAY_GRAVE_FULL`). `Sim.has_grave`, `grave_x/y/z` (map cross, death message). `sim_compass`: bed or campfire, else spawn; in the Ashlands the nearest known portal end (`port_link`), else it spins. `MOB_BAT` (`bats_try` at 12000 to 14400 ticks of the day, a cave cell with sky light 1 to 11, 2 or 3, at most 6; gone in daylight). `MOB_FROST` (`mob_frost_build` from a placed pumpkin or jack o'lantern on two `B_SNOW`; `frost_fight` throws `ARROW_SNOWBALL` with pad `ARROW_FROST` at the nearest monster in sight within 10; `frost_after` lays `B_SNOW_LAYER`, melts in desert, savanna, badlands and the Ashlands). Spawning: no monster or bat within 60 degrees of the view (`in_view`), and none under the open sky nearer than 24. Terrain 11 (`GEN_VERSION` 11): `gen_igloo` (1 column in 24, snowy land with few trees, level to 1 block), `igloo_carve`, cellar 9 down, `gen_igloo_chest` (dungeon loot on first open through `loot_chest`).
- **REPLAY_VERSION 25, DATA_VERSION 21.** Commit tail: `PK` park, then `SL` with a length byte (sleep, campfire, ambush, soft hit, effects, rules, the grave, where you stood, and each kept creature's slot in `mob[]`, so new ones take the same free slots after a load and the run goes on as it would have). **DSi Graphics page:** Particles (its few, or off) and Clouds (flat, or off) are settings on the DSi too, on a Graphics tab of their own; the PC's Graphics tab is as before. **Checks** (test_herds181, test_catchup182, test_rest182, test_night183, test_night184): 4 herds and 9 animals in 640 blocks, the same twice; a watched and an away field within 10%; campfire spawn kept when doused; 46 of 400 nights ambushed; a night's monsters with no Creeper and none with monsters off; a Vampire never in a torch's light; rooms with walls only, a door, open; desert hunger, slowed to 0.6, spoiled meat 19 of 60; World settings in play, saved; graves by lava, in the sky, in a water pocket, unbreakable, back to their slots, full pockets, saved, none with Keep; the compass; bats at dusk; the Frost Construct; a night turning round with nothing appearing in view or nearer than 24 in the open; igloos with and without a cellar, none in terrain 10, other columns cell for cell as terrain 10; the game going on from a save every half minute just as it would have without one (test_goon184). Terrains 1 to 9 and the Ashlands: the same by name.

## Voxel X 1.7, every land
- **1.7.1 and 1.7.2 terrain 10** (`G10`, core/land.c): one table of lands (`LANDS`: name, colours, trees, plants, animals) with 30 new `LAND_*` ids after `BIOME_ALL`, picked by `land10()` from temperature, moisture, height and erosion, with `land_fit()` keeping hot land off snow; mushroom islands far out at sea. Every change is gated so terrains 1 to 9 give the same blocks by name.
- **1.7.3 ground:** `B_MYCELIUM` (drops dirt, a shovel makes a path) and `B_PACKED_ICE` (slippery, never melts, 9 ice at a table). `surface()` gives each land its top; `band()` a 64-layer clay table per seed with a slight tilt; `spire()` (salt `S_SPIRE`) up to 30 over eroded badlands; gold veins 32 to 80 in badlands (`g9_ground`, `GKEY` 2).
- **1.7.4 plants:** 11 flowers (`PLANT`), 6 two-block plants (`half=lower/upper`, `tall_upper`, `IS_TALL_PLANT`): one item places both halves, either half breaks both. Leaf litter and wildflowers (`SHAPE_FLAT`, `amount` 1 to 4), bush, firefly bush (light 2), cactus flower, dry grass, sweet berry bush (ages 0 to 3, `berry_state`, slows and scratches you, `HURT_BUSH`) and `I_SWEET_BERRIES`, bamboo (`bamboo_grow`, 10 to 14 tall). `flower10`, `tall10` and `spring10` on their own hashes. The new small plants are near-only on the DSi (`IS_NEAR_PLANT_TEX`).
- **1.7.5 trees** (tree.c): `TS_GIANT_SPRUCE`, `TS_GIANT_PINE`, `TS_FALLEN_*` (only on level ground), `TS_ICE_SPIKE`, `TS_BOULDER`; `find_trees` draws them on a second hash. Four spruce saplings in a square grow a giant (`grow_tree15`).
- **1.7.6 snow, creatures, sound:** `B_POWDER_SNOW` (`powder_floor` for leather boots, `Sim.frost`, `FROST_FULL` 140, `HURT_FREEZE`, `I_POWDER_SNOW_BUCKET`, `draw_frost`). `MOB_STAG` (18 boxes, shorn with `MF_SHEARED`, regrows by grazing, `I_VENISON`, `I_COOKED_VENISON`), `WOLF_COAT` in extra bits 4 to 6, `MX_STRIPED` for jungle spiders, swamp slimes at night, `land_animal()` per land, no monsters on mycelium. Sound: `FX_AMB_WIND` to `FX_AMB_CAVE`, six loops of 8 KB or less made at start-up; `surroundings_frame` reads the lands at the player and 12 blocks round every 10 frames, `sound_surroundings` keeps the two loudest, `A.vol_amb` (saved as `surroundings`, 80 at first).
- **1.7.7:** `shaped_pass` draws a run of bamboo in one section with the same light as one fine face a side (`cell_light`, `run`); `quad_corners` starts a fine side face taller than a block whole textures up so its rows never go below 0. `biome_col` (the Create map) has a colour for each new land. test_lands_dsi17 stands on the water in oceans and rivers too (44 of 44 lands, at most 1,170 faces; the bamboo jungle 819) and checks a 12-tall stem draws 4 faces.
- **REPLAY_VERSION 24.** **Checks** (test_lands172, test_ground173, test_plants174, test_trees175, test_snow176, test_lands_dsi17, the sound test): every land within 6,000 blocks in at least 9 of 10 seeds, 0 hot spots beside snow; each land's top as planned (mycelium 101 of 101 dry columns, badlands 160 of 160 with 3 or more clay colours); 26 of 26 new plants grow in terrain 10 and none in 8 or 9; 611 giant trunk cells, 130 fallen log cells, ice spikes to 27, 128 boulder cells, none in terrain 9; 14 s in powder snow gives frost 160 and a hurt; the DSi's busiest Near view in 41 lands 1,267 faces of 1,386 (bamboo jungle, after its bamboo was thinned from 2,020). Terrains 1 to 9 the same block for block by name. Sim digest 6B2F6940; textures 385, icons 137.

## Voxel X 1.6, deep ground
- **1.6.1 packed sections** (core/section.c): a section's blocks as one value, 4 bits and a palette of 16 (2 KB), 8 bits and a palette (4 KB) or 16 bits (8 KB), from one pool of 4 KB pages split in halves (`SecPool`); light as one value or a 4 KB page. `sec_get`/`sec_set`, `sec_pack`/`sec_unpack`, `sec_light_*`. The mesher and the lighter unpack into scratch rows. Every terrain hash and the sim digest stayed the same. The DSi's 49 columns take 1,024 KB on average, 1,372 at most (4,704 before).
- **1.6.2 tall worlds:** `World.y0`, `y1` (`W_Y0`, `W_Y1`, `W_TALL`), `world_set_height`; new worlds on terrain 9 or later (`GEN_TALL`) are made -96 to 287 (world.meta `min_y` -96, `height` 384), every other world 0 to 127. `NO_Y` (-32768) is "none" where 0 or -1 was. Light: 32-bit queue ring with a rescan when full, `top[][]` in 16 bits. The pool takes `SEC_POOL_PAGES(cols)`; a column waits while it is short. 1.2.3 to 1.5.1 open a tall world read-only.
- **1.6.3 terrain 9** (`G9`, gen6.c and gen6_under.c, every change gated so terrains 1 to 8 give the same blocks by name): flat plains (`grid_calc`: erosion stretched, hills an octave broader, levelled past 9,000), peaks to 240 with the 3D lattice to 256 (`Y3_N9`), bedrock ragged at -96 to -92. `g9_ground`: one ore table (`ORES9`: lowest, best, highest, tries, size; heights the sum of two halves), stone to shale (`B_DEEPSLATE`) below 0 and mixed to 8, fossils. Worm caves -88 to 230, lava at -80 and below. Great caverns (`Cavern`, one draw per 128 x 128 area, 4 in 10, 9 rooms, floors at -60 or higher, pillars on a grid of 8, one water line; `cavern_wet_near` keeps worm caves 2 blocks off its water). Geodes (`geodes9`), dungeons -76 to 43 with no spider rooms, lakes and geodes kept off caverns, vines on swamp oaks. 9 shale ores and the bone block (B_COUNT 351); shale hardness 22. The DSi leaves out unlit faces past 12 blocks (`sort_quads`). The light job's column index was unsigned below 0 (`LJ_L`), fixed. Spawn moves off a tree's top.
- **1.6.5:** deep land on demand: `world_set_eye`; a new section of a tall world's overworld (`W_DEEP`) more than a section under `DEEP_LOW(eye)` (`DEEP_NEAR` 56 under the eye) loads as plain stone in the dark (`Column.deep`) and is made by the streaming (`deep_next`: first what a tick needs in the 3 x 3, then new columns, then the rest a section ahead), its column lit again adding to what is there (`light_begin` without `LIGHT_FRESH`); a change in it makes it first. The tick works from `Sim.area_y0` (32 under the player in such a world) up, and `sim_ready` waits for the 3 x 3's deep ground from `DEEP_LOW` up (`world_deep_ready`), so a run never depends on what waits. About a quarter less loading work walking over new land. Drops and creatures are lost under the world's floor, not under -16; monsters spawn down to 6 over it. The PC's fog closes in deep caves; the hand holds a worn tool's stub. REPLAY_VERSION 23.
- **1.6.4:** `SLOT_WORN`, `sim_held_tool`: a tool at `used >= uses` stays (wear stops there) and digs, hits and harvests as a hand; bows, rods, shears, flint and steel and hoes do nothing; worn armour gives no points. `item_stub_icon`. Repairs: `repair_info` (cost and material), a craft of `RECIPE_N + slot + 1` at a table (`do_repair`), shares rounded up. Cave sounds (`cave_sounds` in app.c, FX_DRIP, FX_DEEP), clouds at 192 in tall worlds (`CLOUD_Y_OF`), `PANO_GEN` 9 and a new title picture.
- **REPLAY_VERSION 22.** **Checks** (test_packed161, test_tall162, test_terrain163, test_tools164): Plains plots close to level 137 of 194 (terrain 8: 78 of 207), highest ground 213 in the sample, diamonds 422 at -72 against 441 at 8, 87 great caverns in 200 seeds with no water beside air under their lines, no floating land over 8 blocks in 8 mountain spots, the DSi's busiest view in 10 caverns 373 faces of 1,386, homes at 0, -1 and -90, a tall world saved and loaded 100 times unchanged, stubs and every repair. Sim digest 48F49275 and terrain pins moved with the state ids (same by name).

## Voxel X 1.5.1, what 1.5 left out
- **Wood picker** (app.c): `V.wood`, set from the held item when the screen opens; `cells_of` puts the six logs first in Craft's Build group and leaves out other woods' parts and boats; `wood_pick_cell` marks them in `item_grid`.
- **Knock per wood:** `sim_sound_block` puts a non-oak wood in the sound arg's high bits (oak stays MAT_WOOD); `play_of` scales the pitch by `WOODS[w].pitch` / 128; `mat_colour` masks the bits off.
- Sim digest unchanged (sounds aren't hashed). Test: the wood picker in test_app; the Build rows count is 23.

## Voxel X 1.5, new woods
- **One wood table** (`WOODS[]` in blocks.c, `Wood` in core.h): six woods, each with its 17 parts (`WP_*`) and 11 textures. `WOOD_PART`, `WOOD_OF` and `WOOD_BLOCK` replace the old per-wood checks; `IS_LOG`, `IS_PLANKS`, `IS_FENCE` and the rest go through the table. Recipes come from `WOOD_SET`, `BARK_SET` and `CUT_SET`; burn values from a loop.
- **67 blocks** after B_TUFF_BRICK_WALL (B_COUNT 341): the three new woods' 15 parts each in WP order, the oak button, birch and spruce trapdoors and signs, 12 bark blocks, vines, lily pads and cocoa. 42 textures (T_COUNT 329). 11 items: five boats and six chest boats. New parts copy their model part's states (`wood_copy_states`), and `woods_init` runs from `registry_init`.
- **Trees** (tree.c, new): `tree_shape` for small and giant jungle, acacia, small and big dark oak, through a put callback, so world generation and sapling growth share one shape. **GEN_VERSION 8:** gen6.c's tree search adds the new trees for gen 8 only (`g6_gen`); gens 1 to 7 and the Ashlands were checked block for block by name after every step.
- **Sapling growth** (`grow_tree15`): a 2x2 square of one sapling grows a giant tree, checked for room first; with no room the saplings stay.
- **Whole trees** (`fell_plan`, `fell_tree` in sim.c): a search up from the stump through logs and leaves, at most 256 blocks and 6 out, that needs five or more natural leaves and stops at any placed log. Logs you place have `placed=true` states. Breaking takes a quarter more per log, up to 120 ticks.
- **Vines:** one side a cell (they share the ladder's shapes); only the bottom end grows, to 12; `stop=true` once sheared. **Cocoa:** 12 states (facing and age). **Lily pads:** placed by the liquid ray; `body_through_lily` lets boats pass.
- **Boats:** the record's wood in `extra` (bit 3 for a chest), models per wood; `HOLDS_CHEST`.
- **Pen guard:** `MS_PENNED` (bit 0x80 of Mob.size, slimes left out) marks an animal with walls round it (`pen_check` every 100 ticks); the 96-block clear-out skips them. The plan had a mob flag, but bit 16 is taken (MF_WALK).
- **Monsters:** new models with faces and arms (zombie 9 boxes, skeleton 12 with a bow, creeper 6, spider 5, Pigman 11).
- **Dungeon chests:** a fourth pass that fills only empty slots, so everything they held before stays put.
- **DSi:** the lean mesh drops log faces against leaves.
- **REPLAY_VERSION 21.** **Checks:** sim digest 55FF4030; texture checksum E669636C kept (1.3's 124E8C2A, 1.4's B7552A22); terrain hashes, the 0.8.2 and 0.9.4 mesh checks and the blast check re-pinned after checking every old terrain by name. Test: test_woods15.

## Voxel X 1.4.1, the gaps and extras
- **17 blocks** after B_SHALE_TILE_WALL (B_COUNT 274): cracked shale bricks and tiles, three amethyst buds (light 1, 2, 4), the glass pane (SHAPE_BARS with T_GLASS), the stonecutter, the tuff set, and two stairs, two slabs and two walls as a second range of IS_STAIRS, IS_SLAB and IS_WALL. 11 textures (T_COUNT 287).
- **Corner stairs:** `stairs_boxes` works out a stairs' boxes from the four beside it (Minecraft's rule: stairs behind the high side turned across make an outer corner, in front of the low side an inner one), used by the mesh, collision (`box_hits`) and aiming (`in_shape` through `aim_st`). Nothing is stored, so stairs already in a world turn too.
- **Gates** have `powered=true` states (16 each); redstone.c opens or shuts them when power changes, and the hand keeps the mark, as with doors.
- **Stonecutter:** OPEN_STONECUTTER, and recipes with `table` 2 made only there (`at_station`, `rb_here`); its screen is the crafting screen. 100 stonecutter recipes.
- **Recipes past 255:** SimIn.craft is 16 bits (its high byte goes in a replay frame's spare last byte, so 1.4 replays read the same) and the item screen's best-recipe table is 16 bits. In 1.4 the last 22 recipes could not be made.
- **STATE_MAX** 2048 (1.4.1 uses 1,021 states).
- **Checks:** self-check 9D79E90B; sim digest 4208B6E8 (state ids moved); texture checksums E669636C, 124E8C2A and 1.4's own B7552A22; terrain hashes re-pinned after checking gens 1 to 7 block for block by name. Test: test_fixes141.

## Voxel X 1.4, building shapes
- **98 blocks** (B_STONE_BRICKS to B_SHALE_TILE_WALL, B_COUNT 159 to 257): 42 whole blocks, then the 20 stairs, 21 slabs and 15 walls, each run together so `IS_STAIRS`, `IS_SLAB` and `IS_WALL` go by range. Stairs, slabs and walls copy their stone's faces and hardness. 41 textures (T_COUNT 276).
- **Plain items start at 512** (`I_STICK`, was 256) so blocks fit past 256. Saves keep items by name, so worlds are unaffected; the packed Sim holds raw ids, so REPLAY_VERSION is 20 and the replay header keeps the low byte of B_COUNT.
- **States** (`shapes14_states`, after every older state): stairs facings and `half=top` for all 24 stairs (SHAPE_STAIRS_*_TOP), slab tops, stripped logs' axes, gates' `facing` and `open` (open ones not solid). 964 states of STATE_MAX 1024.
- **Shapes:** SHAPE_WALL (a post; the mesh adds an arm 3/4 high toward each join), SHAPE_BARS (crossed planes alone, a half plane toward each join), SHAPE_GATE_X/Z (a frame of four boxes in the mesh, one box to aim at) and four open gate shapes. `shape_joins` says what joins: fences fences, walls and bars each other, fences and walls a gate in line, all of them whole solid blocks. Walls and shut gates collide 1.5 tall like fences; bars as a whole cell.
- **Slabs** double through one table (`slab_double`) instead of a chain of cases.
- **Tools:** `farm_use` strips logs with an axe (keeping the axis), makes a path with a shovel on grass, dirt, podzol, coarse or rooted dirt with air above, and loosens coarse and rooted dirt with a hoe. A path under a solid block turns to dirt as farmland does.
- **Recipes:** 277 in all. Stairs 6 to 4, slabs 3 to 6, walls 6 to 6; stone bricks, cut sandstones 4 to 4; chiseled from two slabs; dyed terracotta 8 and a dye to 8; coarse dirt; iron bars 6 ingots to 16; fences 4 planks and 2 sticks to 3; gates 2 planks and 4 sticks; stripped logs to planks. Furnace: clay block to terracotta, red sand to glass, stone bricks to cracked, sandstones to smooth.
- **DSi:** big paintings and turned signs' boards are drawn before drops and creatures, so creatures can't use up the quads held back for them.
- **Fix:** the locked chest's turned states copied 6 bytes of their faces (three faces once textures grew to 16 bits in 1.3.1).
- **Checks:** self-check 9D79E90B; sim digest 06EEEA0A (was 722D02C0: items from 512 and the new state ids); texture checksums E669636C, 124E8C2A and 1.4's own 0800EBEA (stone and dirt redrawn, the ores on stone with them); terrain hashes 4, 3, 5 and the Nether's re-pinned after checking gens 1 to 7 block for block by name against 1.3.2. Test: test_shapes14. The DSi program is 2,205 KB of 3,584 (was 2,189).

## Voxel X 1.3.2, a sharper PC
- Sharp icons: with `app_sharp_icons(1)` (the PC), `item_icon_at` lists each 3D block icon (`app_icons`) with the 16 x 16 of canvas under it, and draws nothing. plat/win draws them in OpenGL at the window's size from `app_icon_geom` (the boxes build_block_icon traces, or a door's halves, or a sign), then draws back on top every canvas pixel in their squares that changed after them (counts, wear bars, tooltips). Levers, plants, liquids and items stay pictures.
- Even pixels: the canvas is win_h / 192 window pixels to each of its own, centred (`ui_k`, `ui_x0`, `ui_y0`); its width is win_w / ui_k (256 to 512).
- Textures: stone (ores are drawn on it), dirt, sand, clay, wool, farmland, obsidian and Ashstone redrawn in core/tex.c; the checksum pins are 88625BCF and 1047D2C1, and the DSi's menu picture was made again.
- Graphics tab (PC only): CAT_GRAPHICS, with View, Particles, Clouds and Smooth lighting moved there on the PC (`setting_cat`), the preset row on top (PRESET: Low 4/fewer/flat/off/off, Medium 6/all/3D/on/on, High 10/all/3D/on/on) and S_MIPMAPS, Smooth far textures (`mipmaps=` in settings.txt, `Scene.mipmaps`). Solid textures carry four smaller copies (8, 4, 2, 1); on, they draw GL_NEAREST_MIPMAP_LINEAR. With eight tabs, tabs are 18 apart.

## Voxel X 1.3.1, faster new land and walking legs
- New land: nitre asks each 4 x 4 x 4 cube's chance once and skips the 19 in 20 that miss; an ore vein that can't reach a section (worked out from its own direction and length) is skipped before its steps; the mesher's check for deep solid rock reads one table (BFL_CUBE). Terrains 1 to 7 give exactly the same blocks (checked by name against 1.3). Work making new land on the PC side: about 16% less for terrain 7 and 8% less for terrain 6.
- Legs: `mob_model` now adds a walk to `mob_model_still`. Legs step up to 2 sixteenths forward and back, about a stride a block, lifted a sixteenth as they swing; two-legged creatures' one leg box is always drawn as two. It reads only where the creature is and how fast it moves.
- Textures: `BlockInfo.tex` is 16-bit and a quad keeps a texture's ninth bit in the top bit of its height (`QUAD_TEX`, `quad_tex_set`): 512 textures, meshes unchanged.
- 19 older whole cubes are SHAPE_CUBE instead of SHAPE_BLOCK, so their faces merge.
- DSi work a frame in the stress test: 1,958 thousand (1.3: 1,969 thousand). Program 2,187 KB.

## Voxel X 1.3, new stones and ores

- **16-colour DSi textures:** `tex_upload` (plat/ds/main.c) sends a texture with 16 colours or fewer (colour 0 see-through where it has holes) as GL_RGB16, 4 bits a texel with its own palette in VRAM bank F; one with more stays 16-bit. Texture memory 200 KB to 74 KB, palettes 10 KB; Studio-X's shots of the 3D view are the same pixel for pixel.
- **Blocks** (ids appended): granite, polished granite, diorite, polished diorite, andesite, polished andesite, tuff, calcite; shale (saved as deepslate; Minecraft's word stays only in the saved name), cobbled, polished, bricks, tiles, chiseled; copper ore, emerald ore, nitre vein (our own); coal block, raw iron, raw gold and raw copper blocks, copper block, emerald block; amethyst block, budding amethyst, amethyst cluster (a cross that glows 5 and sits on a solid block), tinted glass (see-through, `LIGHT_COST` 15).
- **Items:** raw iron, raw gold, raw copper, copper ingot, emerald, nitre, amethyst shard, spyglass.
- **Drops and the furnace:** iron and gold ore give raw metal (they gave the ore block); copper ore 2 to `COPPER_DROP_MOST` (3), nitre 1 to `NITRE_DROP_MOST` (3), a cluster 4 shards with a pickaxe, else 2; budding amethyst gives nothing. Raw metal, the new ores and cobbled shale smelt; a coal block burns 16,000 ticks.
- **Recipes:** four of a stone make four polished; shale: cobbled to polished to bricks to tiles, polished to chiseled; the metal and gem blocks both ways; amethyst block from 4 shards; tinted glass from 4 shards and a glass (2); spyglass from 2 copper ingots and a shard; **gunpowder from 2 nitre and a charcoal (2), by hand**.
- **Budding amethyst** grows a cluster on the air above it on a random turn, 1 in `AMETHYST_GROW` (4): about 5 minutes.
- **The spyglass:** hold use (right click, LT, the DSi's L) with it in your hand: a 10-degree view (the Zoom button gives 20 on the DSi and a quarter of the view on the PC), with the slower turning of Zoom.
- **Terrain 7** (`GEN_VERSION` 7, `g7_extras` in core/gen6_under.c, after terrain 6's section and before dungeons): veins of 33 of granite, diorite and andesite (10 a chunk each, y under 80), tuff (4, under 20), copper (10 of 10, under 96), emerald (3 of 2, under 32, only in columns whose ground reaches 88); nitre on stone touching a cave's air, in patches, under y 64; a geode in about one chunk in 24 (y 8 to 39, wholly in its chunk): hollow 3 blocks out, amethyst to 4 (an eighth budding, a cluster on each budding floor block), calcite to 5. It replaces stone only (a geode, any solid rock), so terrain 6's caves, water, ores, springs and dungeons stay. The menu scene stays terrain 6 (`PANO_GEN`), so its picture is the same.
- **The mesh key** is 32 bits (texture 8, light 8, thin snow, present): whole cubes may use any of 256 textures and merge as stone does (tested: a world's stone swapped for granite gives the same quads). Meshes of old blocks are byte for byte the same.
- **The menus' pictures** (textures, icons and block icons, about 270 KB) come from one calloc at start instead of the DSi program.
- **Checks:** self-check 9D79E90B; sim digest 722D02C0 (was 85BD1238: the new blocks moved non-default state ids, which alone gives it); the old textures and icons keep checksum 98134CE9, the new ones have their own (1C50D924); terrains 1 to 6 and the Ashlands are the same as in 1.2.5 compared by block name, so their id hashes were re-pinned. Studio-X's stress test: the same vertices and polygons in every scene; the DSi's work a frame 1,969 thousand instructions against 1,952 thousand on main before 1.3 (+0.9%, terrain 7's new stones and ores as new land loads); textures 80 KB; DSi program 2,174 KB of 3,584 (GitHub's build).

## Voxel X 1.2.5, new item screens

The inventory, creative and crafting screens, drawn new in the look of the 1.2 menus. Nothing in the worlds, the recipes or the saves changed.

- **One order for everything:** the list `ITEM_ROWS` in app/app.c puts every item in a group (Build, Home, Color, Nature, Spark, Tools, Food, Items) and a row, a row to a material or a family. Creative, crafting and search all use it. A new item goes into that list; a test fails if one is left out.
- **Two tabs:** Create in creative, Craft in survival, and Bag. Your own items open on the tab you left; a crafting table always opens on Craft.
- **Craft:** Ready (what you can make now, in an order that holds still while you make things) and seven groups, up to 72 things on a screen, scrolling by wheel, swipe or d-pad when there are more. The panel shows what the thing under the pointer needs and how many you have, Make 1, Make all with the number, and Other way (Swap on the DSi) for things with more than one recipe. Click a thing whose needs already show to make one, Shift+click to make all; on the DSi that is a second tap. Recipes that need a table show by hand too, and say so. Click a part to see its own recipe.
- **Bag:** slots of 22 pixels on a wide PC screen and 24 on the DSi (they were 18), armor, Move (All, Half, One), Sort, Throw, and Quick make: a row of what you can make now.
- **Chests, dispensers and furnaces** do what they did, in the new look, with your bag under them. Put same is the old Move matching.
- **The DSi's top screen** keeps the map and the player, and shows your bag under them while the lower screen shows recipes.
- **PC:** the screens use the width of a wide window (they were always 256 wide). Search is in Create and Craft.
- Shoulder buttons (the DSi's X and Y) go through the groups, and turn a large chest's page. The "Crafted" message is gone, since the counts beside the recipe change as you make things.
- Buttons and levers have their own small pictures.

## Voxel X 1.2.4, a DSi speed pass

- **Auto view (DSi):** the View setting is 24, 32 or Auto (saved as dsview=0; older builds read it as 32). Auto loads Far's columns and draws out to `ViewAuto.reach`, 24 to 32 blocks: two frames in a row longer than 34 ms take it 2 blocks in, 90 frames without one take it 1 block out (core/mesh.c, view_auto_step, tested). The renderer sets its fog for each reach. Drawing only.
- **On-screen test from tables:** a quad's depth, side and up are linear, so they are its section corner's (QuadBase, once a section) plus a table entry per axis (QuadView, 3 x 3 x 131, once a frame), with two multiplies per quad instead of eight. Within an eighth of a block of the edge, quad_in_view decides, so the answers never differ (test: 200,000 random quads and views).
- **Faces sorted once:** the DSi renderer walks each visible section's quads once, sorting them into the lit, dark and water passes (it walked them once for each pass), in the order the passes drew them before, so a frame over the budget keeps the same faces. Each section records where each face direction's quads begin (SecSlot.face_at); a direction whose every quad points away from the eye is skipped without reading it (the +y set, which also holds thin snow tops, only when the eye is below the section). The per-section mesh summaries went.
- **HUD text:** a letter at size 1 is written straight into the canvas instead of a fill() for each pixel.
- **Program size:** the replay header, Check replay's and replay_run's state and the save reader's Sim come from malloc when used: the DSi program is 2,376 KB of 3,584 (GitHub's DSi build prints it), from 2,861 in 1.2.3, with the built-in menu scene (about 97 KB) counted.
- **The DSi's work a frame**, measured from now on for each version: the game's own instructions in Studio-X's stress test under callgrind (see the project guide), 1,984 thousand a frame, from 2,739 thousand in 1.2.3 (-28%); the same vertices and polygons in every scene. Studio-X's own clock shows the game's code 7 to 19% quicker.
- **The PC speed mods' ideas**, from their public descriptions: Sodium's cave culling, section frustum culling and compact quads were in (0.7.5, 0.7.6); its sorting of faces by direction, and skipping those that face away, is new here. Entity Culling's skipping of creatures and items behind walls was in (0.7.5). ImmediatelyFast's quicker HUD drawing: the HUD redrew only on change already; its letters are quicker now. Starlight's light that is spread over frames and skips changes that light nothing: in (0.9.4). Lithium's lighter creature and block updates: the game's rules take under 1% of the DSi's work in the stress test, so nothing to gain yet. FerriteCore's leaner memory: memory peaks at 9.6 MB of 16 in the stress test, so nothing needed now; the DSi section window for tall worlds (1.9) is the big one. C2ME's chunk building on several cores: the DSi has one; new land already loads a little each frame (0.8.1).

## Voxel X 1.2.3, Limited or Unlimited worlds

- **World size:** the create world screen has a sixth row, World: Unlimited or Limited. A Limited world is 3,000 by 3,000 blocks around 0, 0. It's saved in world.meta (byte 48), so the world's own screen shows it; a Limited world's screen has an Unlimited button, which asks first. On the DSi the six rows are 21 tall at 23, the same as the PC's; the PC's line under the rows ("The land around your start") went to make room.
- **The edge:** the player, and what they ride, is held inside 1,500 blocks of 0 on x and z in a Limited world, 250,000 in an Unlimited one (short of x 262,144, where the Ashlands begin). The first tick at the edge shows "The edge of this Limited world" or "The edge of the world". In the Ashlands the edge is that divided by the portal ratio, around its middle, so portals land inside it both ways: 375 blocks in a new Limited world, 62,500 or 31,250 in an Unlimited one. Worlds from before 1.2.3 are Unlimited. Limited rides in the top bit of the packed portal ratio and is hashed only when set, so the check numbers are unchanged and replays from 1.2.2 still play.
- **Regions:** a save's list of regions, the commit that names them, the record buffer and the regions' section tables come from malloc and grow, so a save no longer stops at 1,024 regions. Only running out of memory stops a save ("SAVE FAILED: world size limit"); the early warning went. Tests save and reopen a world naming 25,001 regions, a 300 KB commit.
- **Tall storage:** a column holds 24 section pointers, y -64 to 319 (1.6: -96 to 287), filled for the 128 blocks played. A save indexes the sections its world.meta height says (0 to 127 for every world until 2.0, up to -64 to 319) and keeps a section's y as a signed byte. Tests save and read back sections at y -64 and 304 in a 384-tall world.
- **The section window:** each column takes its sections from the world's slots for the window's sections (World.win_lo, win_n). In 1.2.3 that's all 8 played, on the DSi and the PC, so the menu scene and the game have everything they had; the window follows the player only once worlds are taller than it.
- **Program size:** the regions' tables, the record buffer, the compaction table and the list of regions moved out of the program: the DSi program is 2,861 KB of the 3,584 KB it may take (GitHub's DSi build now prints it), from 3,443 KB in 1.2.2, so 723 KB are left instead of 141. The memory used while playing is about the same.
- DATA_VERSION 20: once 1.2.3 opens a world, 1.2.2 opens it read-only, since 1.2.2 would stop reading a list of more than 1,024 regions. Worlds from 1.0 to 1.2.2 read the same in 1.2.3.

## Voxel X 1.2.2, room for taller worlds

- The heights of chests, signs and other block entities, block updates, torch burnouts and lightning are kept and saved 16-bit, with room below 0 and above 255, for the 384-tall worlds of 1.2.3.
- Nothing changes in play; the check numbers are the same. Worlds from 1.0 to 1.2 open unchanged. Once 1.2.2 has opened a world, 1.2 opens it read-only. Replays from 1.2 don't play.

## Voxel X 1.2.1, the engine's first step

- Each column points at its sections instead of holding them, so the DSi can later keep only the sections near the player.
- A save that can't take any more land says "SAVE FAILED: world size limit" instead of blaming the card, and the game warns "World near its size limit" 32 regions before.

## Voxel X 1.2, second part: new menus and your profile

New screens around the game, drawn in one look on both machines. Nothing in the worlds, their rules or their saves changed.

- **Your worlds:** Play opens the list straight away, the world played last on top, with its mode and when it was last played. Create and Import are above it. The "..." button opens one world: its facts, Play, Rename and Delete.
- **Create a world:** one screen with Name, Mode, Difficulty, Terrain and Seed, and a map of the land around the start that redraws when the seed or terrain changes (on the DSi it is on the top screen). On the PC you type the name and seed right there; on the DSi a tap opens the touch keyboard, or a number pad for the seed.
- **Terrain names:** Default is always the newest terrain, so it changes with updates. Beta is the first terrain (version 1), called Classic before. Today's terrain (version 6), called Biomes before, comes back as Classic once a newer one exists. Only the names changed: a world keeps the terrain it was made with.
- **Profile:** the button with your face, bottom left on the title screen, sets a username of up to 15 letters. It is kept in `settings.txt` (`username=`) and goes into the players list of every world you open. Never set, new worlds say "Player" and old ones keep the name they had.
- **Behind the menus, Windows:** the same place as on the DSi, a river under a snowy mountain at sunset, drawn live by the game with the view turning once around every two minutes. It loads a bit each frame after the menus are up, and its memory goes back before a world opens.
- **Behind the menus, DSi:** a still picture of that place across both screens, which slowly zooms and drifts, coming round every 80 seconds. The picture is part of the game, so it is there from the first moment. (Up to 1.2.3 the DSi drew it itself, which took a while on the title screen and started over if a world was opened first, so it often never showed.)
- **Settings, World, Moving menu background:** off holds the scene still (`movingmenu=`).
- The pause menu, settings, inventory and statistics opened in a world keep that world behind them, darkened.

## Voxel X 1.2, our own names

The second point version on the way to 2.0. The names on screen are now Voxel X's own; the names saved in world files stay the same, so every world opens as before.

- The Nether is now the Ashlands, Netherrack is Ashstone, Glowstone is Lanternstone (and Lanternstone dust), Soul sand is Wailing sand.
- Redstone is Spark dust, with Spark ore, the Spark torch and Spark wire.
- The two music discs are Dusk and Lantern; their songs were always our own.
- New worlds travel 4:1 to the Ashlands (10 blocks there are 40 outside). Worlds made before 1.2 keep 8:1. The ratio is saved with each world.
- Up to 64 portal pairs are kept with the world (was 16).
- Each world keeps a players list, with the one player in it: groundwork for two-player co-op in 5.0.
- Torches and spark torches on walls show one stick leaning out. Before, the plane along the wall showed an upright stick and the plane across it a leaning one, so from an angle there were two.
- Worlds from 1.0 and 1.1 open unchanged and keep 8:1. Once 1.2 has opened a world, 1.1 and 1.0 open it read-only. Replays from 1.1 don't play in 1.2.

## Voxel X 1.1, fixes

The first point version on the way to 2.0 (see the plan for the road to 10.0).

- Portals remember their partner: a trip back through a portal comes out at the one you came from, so a second portal is never built for the same trip. Up to 16 pairs are kept with the world.
- Getting off a boat, minecart or pig: on top of it if there is room, else into the nearest open cell beside it (one with ground first, never lava). With no room anywhere you stay on, instead of ending up inside a block.
- A tame wolf left behind catches up only onto safe ground near you: solid ground, room for it, and no fire, lava, water or cactus. With none, it walks.
- Mushroom stew and saddles stack to 16. Eating a stew from a stack puts its bowl in your pockets (or at your feet when they are full).
- A Sort button in your own inventory sorts and merges the three main rows; the hotbar and armor stay as they are. The armor value moved under the player picture to make room.
- Toggle sprint (Settings, Controls): the Sprint key, or SELECT with up on the DSi, turns sprinting on and off.
- Sprinting costs a little more food: 8 tiredness a tick (was 7), about a point of food every 6 seconds.
- Worlds from 1.0 open unchanged. A world saved by 1.1 opens read-only in 1.0. Replays from 1.0 don't play in 1.1.

## Voxel X 1.0, the first release
- Beta 1.7.3-style survival on Windows and the Nintendo DSi, with one world format that opens on both.
- Everything from 0.3 to 0.9.7 below. No new features over 0.9.7: 1.0 is the version number, the docs and the first downloads.
- Next: 2.0 through 10.0, built through point versions, with two-player co-op in 5.0 (see [`CHANGELOG.md`](../CHANGELOG.md)).

## The last Beta gaps, past Beta (0.9.7)
- **Difficulty:** Peaceful, Easy, Normal and Hard for each world, picked on the New World screen and changeable any time from the pause menu. Peaceful has no monsters, heals you slowly and keeps you fed. Easy softens monster hits and starving stops at 5 hearts; Hard hits harder and starving can kill. Normal plays as before. Old worlds open on Normal.
- **Smooth lighting (PC):** light blends across each block's corners with soft shadows in inside corners. On by default, in Settings > World. The DSi stays flat-lit: smooth light would need about twice the quads it can draw.
- **Large chests:** two chests side by side join into one 54-slot chest; a third can't join. The chest screen shows the two halves in turn, with Sort and Move matching buttons beside Take all and Put all.
- **Statistics:** a Statistics screen in the pause menu, for this world or all worlds: time, distances, jumps, blocks mined, items made, used and broken, damage, deaths, creatures and fish. A Records page keeps your deepest dig, longest life, nights survived and most blocks mined in a day.
- **Paintings:** 26 original pictures from 1 x 1 up to 4 x 4. Placing one picks among the largest that fit; sneak and use to step to the next one that fits.
- **Signs:** standing signs face 16 ways. A dye colours the writing, glowstone dust makes it glow, and using a sign lets you write on it again.
- **Damage:** armour also cuts fall, fire, lava, drowning, suffocation and lightning damage. Creatures take fall damage (not chickens or slimes) and drown, except squid and ghasts.
- **Mushrooms:** they spread slowly in dim light and pop off under open sky or by a lamp (a tree's shade keeps them), and bone meal grows a huge brown or red mushroom.
- Worlds from earlier versions open and keep their land. Replays from earlier versions don't play in 0.9.7.

## A visual pass (0.9.6)

- **Sky:** a sun that rises in the east and a moon opposite it, stars at night, a warm band low in the sky at sunrise and sunset, and clouds drifting east. Rain greys the sky and hides the sun, moon and stars. None of it shows in the Nether or underground. The PC has a full colour dome and a Clouds setting (Off, Flat or 3D, in the World tab); the DSi draws the horizon colour, the sunrise band, a few flat clouds and 24 stars.
- **Biome colours:** grass, tall grass, ferns and oak leaves take their biome's colour, blended across borders. Classic worlds and the Nether use one colour. Birch and spruce leaves keep their own.
- **Digging cracks:** 10 crack stages grow on the block you dig. The DSi also keeps its digging bar.
- **Particles:** bits in the block's colours when you dig and break, smoke from torches, fire, furnaces, spawners, lit TNT, fireballs and explosions, splashes, lava sparks, portal and redstone specks. The PC has a Particles setting (All, Fewer or Off, in the World tab); the DSi shows up to 36.
- **Creature shadows:** a soft round shadow under creatures and dropped items, fainter the higher they are. The DSi draws the 6 nearest.
- **Textures and icons:** every block texture and item icon is redrawn in code, all original: ores, stone, cobble, sand, gravel, water, lava, metal and gem blocks, wool, wood, doors (the oak door wore the sponge texture before), bed, cake and the rest. Tools have five clear shapes, and coal and charcoal now look different.
- **DSi fixes from the BlocksDS 2.0.2 audit:** the game's clock no longer wraps after about 20 hours of play, texture, screen and sound setup are checked instead of failing silently, a bad texture number is caught, the DSi build file shows the real version, and GitHub builds use a fixed BlocksDS release.
- Nothing here changes the world, saves or replays.

## Better-looking animals (0.9.6)
- **Animals have faces and shapes now.** Pigs have a snout with nostrils, eyes, ears and a tail; cows have white patches, a muzzle, horns, an udder and a tail;
  sheep have eyes, ears, a woolly head and a tail (dyed sheep dye all of their wool); chickens have wings, tail feathers, a comb, a wattle and eyes;
  wolves have ears, a nose, eyes, a darker back and a pale tail tip, with a wider collar when tame; squid have eyes and four tentacles.
  Every animal's legs are four separate legs now.
- **On the DSi** the small extras (eyes, ears, spots) are drawn only within 8 blocks and while the frame has polygons to spare; the bodies and legs are always drawn.
- `make modelsheet` draws every creature model on one picture (`build/models.ppm`) so changes to them can be looked at without starting the game.
  The save format, the simulation digest and the self-check hash are unchanged.

## New terrain and a loading map (0.9.5)
- **New worlds get terrain 6:** continents and oceans, coasts and beaches, flat plains and rugged hills, mountain peaks up to about y 122 with cliffs and small overhangs, and rivers that run to the sea. Worlds made before 0.9.5 keep their own terrain, so nothing in them changes.
- **Beta's 11 biomes:** rainforest, swamp, seasonal forest, forest, savanna, shrubland, taiga, desert, plains, ice desert and tundra, picked by temperature and rainfall, with uneven borders. Each has its own ground, trees and plants: cactus and dead bushes in deserts, spruce and ferns in taiga, snow and frozen water in the cold ones.
- **Under the ground:** long winding caves with rooms and branches (lava at the bottom), water lakes on the surface and rare lava lakes deep down, springs of water and lava in cave walls that start to flow once you are near, ore veins at Beta's amounts, dungeons where caves meet them, and fire and mushrooms in the Nether.
- **Nothing floats:** plants, cactus, snow and trees only stand on real ground, caves never break into the sea or rivers, and cactus never grows against another block.
- **Map while loading** (Settings > Map, on by default, PC and DSi): the loading screen shows the world filling in as a top-down map square around where you start, with the progress bar under it. On the DSi it also makes the loading screen a little cheaper to draw.

## Smoother DSi, sprinting and no floating snow (0.9.4)
- **Smoother on the DSi:** new ground lights up a little at a time instead of in one long frame (the worst loading frame drops from about 15 ms, or 49 ms in the Nether, to under 7 ms), meshing and new ground cost less, TNT blasts cost about half (one TNT: 81 ms to 35 ms), and the busy tick is about a third cheaper. The picture and the game play exactly as before; a column now shows a few frames later as it arrives.
- **Floating snow is gone:** snow no longer hangs over cave openings in new ground, it only lands on blocks that hold it (leaves too, as in Beta), and snow left over nothing in saved worlds clears itself as you play. Snow that breaks drops nothing, as in Beta.
- **Sprinting:** double-tap forward, or hold Sprint (Ctrl on PC, left stick click on a controller, SELECT + Up or Up twice on the DSi). It's 1.3x walking, stops when you sneak, hit a wall or get hungry (3 shanks or less), and uses more food.
- **Settings:** Auto-jump (Controls; on by default on the DSi, off on PC), Toggle sneak (Controls), View bobbing (Video), and a Keys tab on PC for the bindings, with Sprint added.
- **Pick block:** middle mouse (controller: d-pad down) picks the block you aim at: in creative it puts it in your hotbar, in survival it selects it if it's already there.
- **Sneaking as in Beta:** slower, and you can't walk off an edge while sneaking. On a controller, zoom moved to right stick click.
- **DSi screens:** two long messages that ran off the screen now wrap onto two lines.

## Finishing everything before 1.0 (0.9.3)
- **Beta's last pieces:** the locked chest (it glows and vanishes, as Beta's April joke did), suffocation when your head is inside a solid block, a sword digs anything a bit faster, shears keep tall grass, ferns and dead bushes, a powered repeater glows, and a redstone torch flipped 8 times quickly burns out for a while.
- **Achievements:** 16, as in Beta (1.9.8: under our own names), each after the one before it. Pause > Achievements shows them; a toast shows each new one. They aren't earned in creative.
- **Fire and TNT:** water and lava put fire out (so does pouring a bucket on it), rain puts out a fire when it falls beside it, lit TNT gives a little hop, and blasts throw creatures, carts, boats, sand and other lit TNT away.
- **Storms:** monsters can come out in a daytime thunderstorm, as in Beta.
- **Small fixes:** getting off a pig, boat or cart under a low roof no longer puts you inside a block; trees near the edge of the loaded ground wait to grow; boats and carts no longer take the creatures' places (8 vehicles of their own); the storage cart's screen is called "Minecart with Chest".
- **Bug fixes:** a portal built over a chest on the far side spills it instead of losing it; a new chest always starts empty; armor guards against dispenser arrows; going back from far out in the Nether lands you in the overworld.
- The creative list now has every plain item.
- Worlds saved by 0.9.3 open read-only in 0.9.1. Replays from before 0.9.3 don't play.

## Controller and touch (0.9.2)
- **Controller (PC):** an Xbox-style controller works as soon as it is plugged in. Left stick moves, right stick looks, right trigger digs and attacks, left trigger places and uses, bumpers change the hotbar slot, A jumps, B sneaks, X throws the held stack, Y opens your items, Start pauses, View flies in creative, clicking the left stick zooms. In menus the stick or d-pad moves a yellow highlight between buttons and slots, A picks and B goes back. Keyboard and mouse still work alongside it.
- **Settings > Gamepad (PC):** stick look speed, invert stick Y, and vibration (a short shake when hurt or near a blast).
- **Touch:** drag a stack from slot to slot in the inventory, chests, dispensers and furnaces ("half" mode splits it), swipe the recipe grid to change page, swipe lists and settings to scroll, bigger tap areas for the close button and the setting sliders, and a tap that slips a little past a slot's edge still counts. On the DSi the d-pad moves the menu highlight too.
- **Keys (PC):** Alt and the middle mouse button can be bound, Alt no longer freezes the game, and one doubled key in settings.txt no longer resets all the others.

## Sound and music (0.9.1)
- **Sound:** steps and digging that sound like what you walk on and dig, every creature, explosions, fire, water, rain and thunder, doors, chests, redstone parts, bows, minecarts, boats, note blocks (the block below picks the instrument) and jukeboxes. Sounds fade with distance.
- **Music:** an original soundtrack made in code, with a title theme and songs for day, night, the Nether and creative, plus the two discs. Songs come now and then with quiet gaps between them. To hear every song without playing, run `make sounds` (WAV files in build/sounds/).
- **Settings > Audio:** Master, Music and Effects volume.
- **Fixes:** dying while riding no longer puts you back in the boat or cart; dispenser arrows hit you and don't anger wolves; stray fires go out; TNT, note blocks and jukeboxes have their map colours; "Riding" only shows when you get on.
- **Speed (DSi):** new ground, the view test, meshing and lighting all cost less.
- Chain armor will be craftable from chains when chains are added after 1.0.

## Fire, TNT, weather, boats and minecarts (0.9)
- **Worlds:** My Worlds has a "..." button on each world for Play, Rename, Info and Delete (with a confirm). New worlds use terrain 5: ferns in snowy land, and about 1 oak in 10 grows big with branches (saplings too). Older worlds keep their terrain.
- **Keys (PC):** Settings > Controls lets you rebind each action; Reset keys puts them back. The DSi's buttons stay fixed.
- **Fire:** flint and steel lights any face, fire spreads over wood, wool and leaves and burns them away, netherrack burns forever, lava sets things alight, and creatures and you catch fire. Rain puts it out.
- **TNT:** 5 gunpowder and 4 sand. Light it with flint and steel, fire, redstone or another blast; it goes off 4 seconds later. A bed used in the Nether blows up.
- **Weather:** rain, snow in snowy land (it piles up and freezes still water), and thunderstorms with lightning that starts fires, charges creepers (bigger blasts) and turns pigs into zombie pigmen. You can sleep through a thunderstorm.
- **Boats, minecarts and rails:** boats on water; plain, storage and powered minecarts; rails with slopes and curves, powered rails and detector rails.
- **Music blocks:** note blocks (tune and play them, floating notes show the pitch), jukeboxes with the 13 and cat discs (from creepers shot by skeletons, and dungeon chests), and dispensers that fire arrows, snowballs and eggs or drop items. There is no sound yet, so a toast shows what would play.
- **Cookies:** 2 wheat and cocoa beans make 8.
- Chain armor's recipe uses fire, as in Beta, so it still can't be made in survival (until chains arrive after 1.0).
- Worlds saved by 0.9 open read-only in 0.8.3. Replays from before 0.9 don't play.

## Maps and more chests (0.8.3)
- **Maps work as in Beta.** A crafted map is blank until you first hold it; then it draws the 128 x 128 blocks around where you are (on Beta's grid), filling in as you walk within about 64 blocks of the ground it shows, and it keeps what it has seen when you leave. Each map is its own (Map 0, Map 1 ...), shows you as a dot with a line the way you face, and is saved with the world. Maps from 0.8.2 worlds start again as blank maps.
- **Up to 1,024 chests, furnaces and signs per world** (was 64).
- **On the DSi** you can now read signs in the world (the nearest few), and the fishing line shows.
- Worlds saved by 0.8.3 open read-only in older versions. Replays recorded before 0.8.3 don't play.

## Looking everything over (0.8.3)
- Grass spreads onto dirt that gets light and turns back to dirt under a block, as in Beta. A torch melts thin snow, and ice near one turns to water.
- After dying you wake beside your bed instead of on top of it, so a low roof can no longer trap you; a bed that is gone or walled in sends you back to the world's spawn.
- Holding armor, a bow, a hoe, a fishing rod or flint and steel no longer wears it when you dig, and hitting with one is a bare-hand hit. A bow that breaks says so.
- A torch beside a monster spawner stops it, as in Beta.

## More fixes and a speed pass (0.8.2)
- Torches go on fences. Paintings and trapdoors can be placed when aiming at tall grass or snow, and water no longer washes paintings away. Sugar cane breaks off as soon as its water goes.
- Placing at the edge or corner of a block now goes where you aim. An explosion no longer gives two doors. Brown mushrooms glow faintly, as in Beta.
- Worlds with more than 64 kinds of item no longer lose items when saved. The furnace output slot no longer swaps with the stack you hold. Shears are quick on leaves and dyed wool.
- Faster walking into new ground: the map, meshing, light and cave checks were sped up, about half the work per frame, with the same picture.

## Fixes and smoother loading (0.8.1)
- Spruce and birch planks and the ore blocks no longer draw black (they looked like holes in the world).
- New ground loads a little at a time, so walking into a new chunk no longer drops the frame rate on the DSi. The map redraws less often.
- Bone meal on grass grows tall grass and flowers. Sheep come in Beta's natural colours and grow their wool back by eating grass. Creatures can trample farmland. Cocoa beans (brown dye) turn up in dungeon chests.
- Bug fixes: redstone wire can be broken; torches and levers go in place of tall grass or snow; doors break when the block under them goes; ladders, signs and sugar cane hold water back; saved wheat stays wheat; signs and other unstackable items no longer pick up as one stack; far creatures despawn after a Nether trip.

## Home and farming (0.8)
- **Farming:** a hoe turns grass or dirt into farmland, which stays wet with water within 4 blocks. Tall grass sometimes drops seeds; planted on farmland they grow into wheat in daylight, faster on wet ground. Grown wheat gives wheat and seeds; 3 wheat make bread. Landing on farmland from a jump can trample it.
- **Bone meal** (from bones) ripens wheat at once or grows a sapling into a tree.
- **Cake** (milk, sugar, an egg and wheat; the buckets come back): place it and take up to 6 bites. **Golden apple** (8 gold blocks around an apple) fills food and health.
- **Dyes** from roses, dandelions, cactus (smelted), ink sacs, lapis and bone meal, mixed as in Beta. A dye colours wool in the crafting grid, or a sheep, whose wool then comes off in that colour. Brown waits for cocoa beans.
- **Beds** (3 wool, 3 planks): sleep at night with no monsters near to skip to morning; the bed becomes where you come back after dying: you wake beside it, and if it is gone or walled in you are back at the world's spawn.
- **Ladders** to climb, **fences** too tall to jump, **trapdoors** that open by hand or by redstone, **paintings** (four original pictures), **bookshelves** and **books**.
- **Signs:** placed on the ground or on a wall, then written on (4 lines of 15 letters). The PC types with the keyboard; the DSi has a touch keyboard. The writing shows on signs on PC; the DSi shows it only while editing.
- **Fishing:** cast with a rod, wait for the bobber to dip, then reel in a fish. Raw fish cooks in a furnace.
- **Compass, clock and map:** held, the compass points to the world spawn, the clock shows the time of day, and the map shows the map of the area around you (0.8.3: Beta's explored map, see above).

## New screens and a lighter DSi view (0.7.6)
- **Inventory and crafting** are one screen, in the style of current Bedrock: tabs for Build, Equip, Items and Nature, a grid of what you can make, and a details pane with **Craft** (tap makes one, hold makes as many as you can) and *Other way* for recipes with more than one. On PC a Search box finds a recipe by name. Your inventory, armor and a picture of your player sit below. Chests have *Take all* and *Put all*; furnaces show bars for fuel and progress.
- **The DSi's top screen** shows the map, your player, health, food, armor, where you are and which way you face while the inventory is open.
- **Settings** are sorted into tabs: Video, Controls, Map and World, with switches, sliders that stop at their ends, and Record replay from the pause menu. The PC has the full set (view 4 to 10, field of view, brightness, hand, frame time, full screen, vsync); the DSi has view, brightness, hand and frame time.
- **PC HUD**: hearts above the left end of the hotbar, food at the right, armor and air above them, as in Minecraft.
- **DSi view**: the ground is drawn round, not square, and fades into the sky with the hardware fog. Far (32 blocks) and Near (24) both now fit what the DSi can hold (about 1,536 squares a frame): the busiest spot tested went from about 2,830 to about 1,400. The DSi also only sends squares that are on screen, and keeps 150 back for creatures, items and the hand.

## Map, zoom and replays (0.7.5)
- **Minimap**, on by default. On the DSi it fills the lower screen's left side, north up, a pixel a block, with what you hold, uses left on a tool, armor points and how worn each piece is beside it. A tap on the map makes it large (two pixels a block over the whole screen), another tap hides it and brings back the old control hints. On PC it sits at the top right. Settings > Map picks small, large or off on both. There is no map in the Nether.
- **Coordinates and facing** are always shown: x and z, then height and N/S/E/W, at the top of the DSi's lower screen; above the map on PC. North is -z, as in Minecraft.
- **Zoom**: hold C on PC (a quarter of your field of view), or the DSi's Zoom button (20 degrees, tap again to stop). Looking around is slower while zoomed.
- **Check replay** on the home screen lists worlds that have a recorded `replay.orp`, plays the chosen one again tick by tick, and says whether it ends exactly as it did when recorded: *matches*, *does NOT match*, *cut off* (no ending was saved) or *can't play* (made by another version). To record one: in a world, Pause > Settings > Record replay, play, then Save and Quit.
- **Hidden ground is skipped**: the game works out which chunks you could see through open space and does not draw the rest, or creatures and items behind solid ground. In caves that is about half as much to draw; out in the open it saves little (about 1 percent where the DSi has the most to draw).
- **Settings** are now kept the moment you change them, not only when you press Back, and the PC says when a new view distance waits for the next time you open a world, as the DSi did.

## Speed and settings (0.7.4)
- Walking away from ground you changed no longer pauses the game to save. The changes wait in memory and go to disk with the next save (every minute, when you pause, or when you leave).
- New ground loads faster: building the terrain takes about half the time it did, and lighting and drawing a new chunk less too. The world itself is unchanged.
- With "FPS and frame time" on, the corner shows frames per second, the average frame time in milliseconds, and the slowest frame of the last second (a hitch shows there even when the average looks fine).
- A fuller Settings screen, in pages. Both builds: look speed, invert Y, view distance, brightness (moody, normal, bright), show hand, FPS and frame time. PC also: field of view (50 to 110), full screen (F11 still works) and vsync. The DSi keeps a 70 field of view, since a wider view has more to draw.

## Polish pass (0.7.3)
- Crafting is a recipe book: tabs (All, Build, Tools, Redstone, Other), one tile per thing you can make (green when you have what it needs), the ingredients with how many you have, and Make 1 or Make all. "Other way" switches between recipes for the same thing; "Can make" hides what you can't make yet.
- Blocks in the inventory and hotbar are drawn as small 3D shapes (stairs, slabs and plates keep their shape; doors show both halves).
- Birch and spruce logs make their own planks, and those make birch and spruce slabs, stairs, doors, buttons and pressure plates. Tools, sticks and tables take any planks.
- Cactus can't be placed beside a block and grows up to three tall; sugar cane grows too. Ice is slippery.
- Walking, jumping and falling work as in Beta: speed builds up and dies away, a jump keeps its speed in the air and goes about 1.25 blocks up.
- You can see your hand, holding the block or tool you picked, and it swings when you dig or place.
- Chunk loading no longer stalls: loading and meshing new ground is spread over frames by time, and on PC the nearest parts are rebuilt first.
- Sponge and cobweb, from Beta's block list. A cobweb slows anything that walks into it to a crawl, breaks a fall and gives string; a sword or shears cut it quickly. A sponge is a plain block, as in Beta. Both are in the creative list only.
- Spiders are about the size of a bee (Mason's change from Beta) and stay calm until you hit them, day or night. Spider jockeys are gone, since a skeleton can't ride one.

## Small fixes (0.7.2)
- Torches on a wall lean out from it instead of showing as a plain cross.
- Redstone wire joins up with the wire and redstone parts beside it: a line runs straight, a corner turns.
- Hit a ghast's fireball to send it back the way you look; it hits hard and bursts where it lands.
- Water poured in the Nether dries up at once (the bucket comes back empty), and ice broken there leaves no water.

## Filling the gaps (0.7.1)
- **Saplings:** leaves now and then drop a sapling (oak leaves also an apple). Plant one on grass or dirt in good light and it
  grows into a tree of its kind. **Leaves wither** a little while after the last log near them is gone; leaves you place stay.
- **Iron door:** opens only with redstone (lever, button, plate), not by hand. **Stone and sandstone slabs**; two stone slabs
  on top of each other make smooth stone, which breaks back into two slabs.
- **Uses for old blocks:** sugar cane makes paper and sugar, a pumpkin and a torch make a **jack o'lantern** (light 15),
  mushrooms and a bowl make **mushroom stew** (6 food, the bowl comes back), clay drops clay balls that fire into bricks
  (4 bricks make a brick block), lapis ore drops 4 to 8 lapis, snow drops snowballs you can throw.
- **Ore blocks:** iron, gold, diamond and lapis blocks from 9 of each, and back again.
- **Armor:** leather, iron, gold and diamond helmets, chestplates, leggings and boots (chain mail in creative). Put them in the
  4 armor slots on the items screen. Armor takes off part of the damage from creatures, arrows, explosions and cactus
  (a full diamond or iron set up to 80%) and wears out; falls, lava, fire and drowning go straight through. The hearts row
  shows an armor row above it when you wear any.
- The creative item grid now has pages (there are more items than fit one screen).

## Redstone and the Nether (0.7)
- **Torches** light the dark. **Redstone torches**, **wire** (from redstone ore), **levers**, **buttons**, **pressure plates**,
  **repeaters** (use one to set its delay) and **pistons** and **sticky pistons** work much as in Beta: wire loses power along
  its length, a redstone torch goes out when its block is powered, pistons push up to 12 blocks, and powered doors open.
- **The Nether:** build an obsidian frame 4 wide and 5 tall, light it with **flint and steel**, and stand in it for 4 seconds.
  One block there is eight back home. Netherrack caves, a lava sea, soul sand, gravel and glowstone, with **ghasts** that
  shoot fireballs and **zombie pigmen** that leave you alone until you hit one.
- The recipe list now shows every recipe, and long recipes take two lines.

## Finishing 0.6 (0.6.1)
- **Finding a way:** creatures that chase you now walk round walls, climb single steps, drop down short ledges and come
  through open doors, instead of walking straight at you. Spiders, slimes and squid still go straight.
- **Squid** swim in water and drop ink sacs. **Wolves** live in forests and snowy places: hit one and its pack turns on you;
  feed one a bone (about one in three) to tame it. A tame wolf wears a collar, follows you, fights what you hit, and sits or stands when you use it.
- **Slimes** live deep underground (below y 40) in about one place in ten, in any light. Big ones split into smaller ones;
  the smallest only push and drop slimeballs.
- **Shears** (2 iron ingots) shear sheep for 1 to 3 wool and cut leaves and wool quickly; leaves cut with shears drop as leaves.
- **Eggs:** chickens lay eggs; throw one with the use button and now and then a chick hatches. **Milk:** use a bucket on a cow
  (milk has no use until cake comes with farming). **Saddles** come from dungeon chests: put one on a pig, use the pig to ride it, sneak to get off.
- **Spider jockeys:** about one spider in a hundred came with a skeleton on its back (taken out in 0.7.3, when spiders became bee sized).
- **Death message:** the screen says what got you ("A Zombie got you", "You fell too far" and so on).
- **Falling sand and gravel** now fall as a moving block you can see, and land where they stop.

## Creatures and dungeons (0.6)
- **Animals:** pigs, cows, sheep and chickens appear on grass in daylight and wander. Pigs give porkchops (cook them in a furnace),
  cows leather, chickens feathers; since 0.6.1 sheep give wool only to shears.
- **Monsters** come out in the dark (at night, in caves, under roofs) away from light: zombies and spiders bite,
  skeletons shoot arrows, creepers hiss and explode, breaking blocks around them. Zombies and skeletons burn in sunlight.
  Spiders (0.7.3) are about the size of a bee and leave you be until you hit them. Monsters leave you alone in creative mode.
- **Fighting:** click a creature to hit it (left click on PC, R on the DSi). Swords hit hardest (wood 4 to diamond 7), other tools 2,
  a bare hand 1. Hit creatures flash red and are knocked back.
- **Bow and arrows:** a bow (3 sticks, 3 string) shoots with the use button (right click, L) and needs arrows
  (flint, stick and feather make 4). Arrows that miss can be picked up again. Gravel sometimes drops flint.
- New items: porkchop, cooked porkchop, leather, feather, string, bone, gunpowder, flint, bow, arrow; wool (4 string), mossy cobblestone.
- **Dungeons:** in worlds made with 0.6 (Terrain: Biomes), about one in eight places has a cobblestone room deep underground with a
  monster spawner (zombie, skeleton or spider) and one or two chests of loot. Worlds made before 0.6 keep their terrain and have none.
- Creatures only move in the 3 x 3 columns around you, like water; farther away they wait. They are saved with the world.
  At most 24 creatures and 16 arrows at a time; on the DSi only creatures within about 20 blocks are drawn.

## More of Beta's world (0.5.1)
- **New blocks in new worlds:** birch trees in forests, spruce trees in snowy land and mountains, sugar cane beside water,
  pumpkins, brown and red mushrooms in caves, clay under shallow water, lapis ore (below y 32, stone pickaxe or better),
  redstone ore (below y 16, iron pickaxe or better), and a thin layer of snow on snowy ground. Birch and spruce logs make planks.
  Sugar cane needs water next to the block it stands on; mushrooms need a solid block under them.
- **Water and lava run toward the nearest drop** within 4 blocks instead of spreading evenly.
- Worlds made by 0.5 keep their 0.5 terrain; the new blocks appear in worlds made with 0.5.1 (Terrain: Biomes).
- Recording a replay on a world that already has edits now warns that it may not replay.
- The FPS line shows lost lighting updates and lost quads when the DSi runs out of room for them.

## World (0.5)
- **New worlds have biomes:** plains, forest, desert, snowy land (ice on the water, snow on the ground), mountains and ocean,
  with caves, lava deep down, gravel, and gold and diamond ore (an iron pickaxe or better). Tall grass, flowers,
  cactus and dead bushes grow on top. The New World screen has a Terrain button: **Biomes**, or **Classic** for the 0.4 terrain.
  Old worlds keep the terrain they were made with.
- **Water and lava flow:** water spreads 7 blocks from a spring, lava 3 (slower), both fall down drops. Two water springs
  side by side fill the gap between them. Lava touching water turns to obsidian (a lava spring) or cobblestone.
  Lava burns (4 damage a second) and slows you; water washes away grass and flowers.
- **Sand and gravel fall** when there is nothing under them. Plants pop off when the block under them goes. Cactus hurts.
- **Buckets** (3 iron ingots): scoop up a water or lava spring, pour it out again. A lava bucket is a long-burning furnace fuel.
- **Gold and diamond tools**; sandstone (4 sand). Ice melts to water when broken.
- Water, lava, sand and plants only move in the 3 x 3 columns around you; farther away they wait until you come back.

## Survival (0.4, 0.4.1)
- **Digging** takes time; the right tool is faster (wood, stone, iron) and wears out. Stone and ores need a pickaxe to drop anything.
  Broken blocks drop as small items on the ground; walk over them to pick them up. Leaves sometimes drop an apple.
  Items on the ground are saved with the world and vanish after 5 minutes. Breaking a chest or furnace spills what was in it.
- **Inventory:** 36 slots, the bottom row is the hotbar. Tap a stack, then tap where it goes; the middle button
  switches between moving all, half or one. Throw tosses the stack you picked up a block ahead of you.
  Crafting with a full inventory drops the result at your feet.
- **Crafting:** planks, sticks, a crafting table and lamps by hand. Place the table and use it (L or right click)
  for tools, the furnace, the chest, bricks, slabs, stairs and doors.
- **Slabs, stairs and doors** (0.4.1): slabs go on the bottom or top half (aim at the top of a block, or the underside);
  a slab on a matching slab makes a full block. Stairs face the way you look. Doors are two blocks tall: use one to
  open or close it (sneak to place a block against it instead). You step up slabs and stairs without jumping.
- **Furnace:** put the item in the top slot and fuel (coal, charcoal or wood) below. It smelts cobblestone to stone,
  sand to glass, iron ore to ingots and logs to charcoal, and glows while it burns. **Chest:** 27 slots.
- **Health:** 10 hearts. Falls of more than 3 blocks hurt, and you drown after 15 seconds under water.
- **Hunger** (0.4.1): 10 food icons under the hearts. Walking, jumping and digging use it up; apples fill 2 icons.
  While it is nearly full your health comes back slowly; when it is empty you lose health, down to half a heart.
  If you die you go back to spawn with full health and food, and your items stay on the ground where you fell.
- **Day and night:** a day is 20 minutes; the sky light dims at night (no monsters yet).
- Creative mode keeps instant digging; the Items screen gives any block.
