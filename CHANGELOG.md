# Voxel X change log

Every version so far, newest first, then what is planned. Planned versions are a plan, not a promise: what goes in them and their order can change, and they have no dates. The full plan lives in the Voxel X plan doc; the reasons behind it are in the Voxel X game design document. Fuller notes for each finished version are in [`docs/FEATURES.md`](docs/FEATURES.md).

## Done

### 2.0.1, room to grow (2026-12-31)
The game plays, looks and sounds as 2.0 does, and worlds from 2.0 open and carry on. What changed is underneath, so that the next versions can build on it.
- **Limits for each machine:** how many creatures, drops and arrows there can be, how far you see and how much is drawn now stand in one short list, with a column for the DSi, one for the PC and one for machines in between. Every number is what it was in 2.0. The PC's start to grow in 2.0.2, and the DSi keeps its own.
- **Room for two players:** everything about you (health, hunger, things, armor, bed, where you are) is one record now, and a world can hold two of them. Creatures go for the nearest player, and the night passes once everyone is in bed. Nobody can join yet: that is 5.0.
- **A fix:** a signal flare still burning when you saved came back as an arrow and fell. It stays a flare.
- **The DSi** uses about 7 KB less memory.

### 2.0, Tall Lands (2026-12-31)
The first full release since 1.0, with everything from 1.1 to 1.9.9 below in it: the new land, tools and armor, bars of 100, texture packs, a faster DSi and a tutorial. New since 1.9.9:

**What's new**
- **A "What's new" page** on the title screen, at the bottom right: eight short pages on what came since 1.0. On the DSi each page's picture fills the top screen.
- On the PC, the version now stands under the game's name, as on the DSi.

**What you hold**
- **Tools and weapons face the right way:** a pickaxe's point, a shovel's and a sword's tip and a saw's teeth lead, and your hand closes on the handle, in your own view and on you seen from outside, on both machines.
- **The bow** stands up with its wood ahead and its string toward you, at rest and drawn. The fishing line leaves from the rod's tip.
- **Everything has its own shape:** torches, flowers, ladders, levers, doors and signs look like themselves in your hand and on the ground, not like small blocks, and food, buckets and maps are whole in view.

**Chests**
- **A little smaller than a block,** with thin edges, iron corners and a latch that stands out, in all three looks. You see what is behind one, light goes round it, and you can walk up to its side and stand on its lid.
- **A large chest is one long chest,** with one latch and one lid.

**Small fixes**
- **A death screen:** what got you, where your things are ("Your things are safe in a grave, at 220, 99, 8, 20 blocks east of your bed"), and Respawn or Save and Quit. The place you fell stays in view behind it, and the buttons wait a moment, so a press meant for the fight doesn't choose for you.
- **Resume is at the top** of the pause menu.
- **Every grave shows on the map,** the newest brightest, not the newest alone.
- **The compass in the Molten Realm** points to the portal you came through. Before, it was the nearest one you knew.
- **What a food fills:** hold it and the hunger bar shows it in a paler colour, with the number beside it. The number is beside foods in Create and the Bag too.
- **Spiders** nobody has hit keep out of your way. One with nowhere left to go hisses first and then nips once, for 5 of 100, never your last. Step away and it goes on its way.
- **Cocoa** comes off with a pop.
- **Flying is a tenth slower,** 9 blocks a second, so the land ahead has more time to be ready.
- **Land comes a little sooner on the DSi:** solid rock closed in by more rock is passed over at once.
- **A world short of memory stays shut.** If there's no room to read your things back, the game says so and changes nothing. Before, the world could open as if it were new and be saved that way.
- **PC:** fireflies over the grass on dry nights, more of them in swamps and by firefly bushes, and leaves falling from oak, birch, acacia and dark oak in the colour of their land. Particles set to Fewer shows a third of them, and Off none.
- **PC:** with the window behind another the game draws 15 frames a second, and 5 when it's minimised, so it leaves the computer alone. Worlds still load at full speed.

### 1.9.9, the tutorial (2026-12-31)
- **A Tutorial tab, last in Settings:** ten topics of short pages with the buttons you use right now, whether keys, a controller or the DSi's.
- **Create tutorial map:** makes a small island with the Ostie Works building on it, as often as you like, each a world of its own in your list. From inside a world it asks once and saves that one first.
- **The island:** a wood, a cliff with ores and a cave, a meadow and a field, a shed with a wall missing, an old cellar, a cart down to the dock and a boat. Signs say what to do at each place.
- **Nights are calm there:** one zombie comes out of the old cellar and no other monsters. Achievements and all-world statistics don't count on the island.
- **Easy to find your way:** signs stand where you're already looking, a line of color in the floor leads to each wing, and lamps in the water lead the boat round.
- **A sign by the front door teaches zoom.** Things far off are worth a look.
- **Signs far off on the DSi** can be read while you zoom in: their writing shows from 24 blocks then, not 10.
- **Signs that change:** do what a sign says and it tells you where to go next. Stuck at one place for two minutes, it takes turns with a second hint.
- **Things to do,** in the pause menu where other worlds have Achievements: eleven things with a tick for each one done, in any order you like. Pick one and a soft light stands where it is, with a yellow cross on the map.
- **The big doors** in the hall open when all eleven are done. What's behind them is for you to see.
- **Six secrets,** and no sign counts them.
- What you've done is saved with that world, so you can stop halfway. On the island nothing wakes you when you sleep outside.

### 1.9.8, the rebuild (2026-12-30)
New tools, armor, ores, land, creatures and places, and a second look at everything you see, hold and hit.
- **Worlds from before 1.9.8 don't open in it.** They stay in the list, marked as from an older version, and nothing in them is changed. Replays from earlier versions don't play in 1.9.8.

**Tools, armor and clothes**
- **Five materials:** wood, copper, iron, tungsten and diamond, for tools and armor alike. Stone and gold tools are gone. Wood mines stone, coal and copper; copper mines iron, lapis, amethyst and shale; iron mines gold, emerald, ruby and tungsten; tungsten mines diamond and obsidian. Diamond digs fastest, and tungsten lasts longest.
- **Swords** hit for 20, 25, 30, 35 and 40 of 100.
- **The saw** takes the axe's place: it brings down a whole wild tree, or one log while you sneak, and strips bark.
- **The shovel** does the hoe's work: a click tills, and loosens rough dirt first. Sneak and click for a path. It puts out campfires too. Hoes are gone.
- **Shears** cut ripe wheat and cocoa and leave them planted again.
- **Armor** guards 20 of 100 for each step: a full set of wood 20, copper 40, iron 60, tungsten 80 and diamond 100. Copper turns green as it wears. Chain and gold armor are gone.
- **Clothes:** the leather hat, coat, pants and boots guard against the cold and powder snow, not against hits, and never wear out.
- **The gold crown** guards as little as a wooden helmet. From 4.0, the raiders of the Molten Realm leave you be while you wear it.
- **Signal flares** (a nitre, a coal or charcoal and a stick make 2): one goes up, hangs and burns red for half a minute, and the map shows it. TNT and gunpowder are gone.
- Small copper veins near the surface of new land get you started.

**Bars, beds and the night**
- **Everything counts to 100.** Health, food, armor and air are smooth bars with a mark at every ten and a small picture each, in place of rows of hearts. On the PC a hit leaves a pale trail that shrinks away. The armor bar takes the colour of what you wear, piece by piece.
- **Finer hits:** a zombie or skeleton has 100 health and hits for 15, a Vampire hits for 20. A fall hurts 5 for each block past 3, half blocks counted. Full armor still takes four fifths off a hit.
- **Healing** comes a point at a time, as fast in all as before.
- **Beds work in every realm.** They set your spawn and let you sleep in the Molten Realm too; they no longer blow up.
- **The night races past:** when you sleep, your eyes close and you watch the moon, the stars and the clouds rush over the land for about 5 seconds until the sun comes up. Woken early, you wake at the hour the night had reached.
- **The realms have names** on the screen: the Surface Realm and the Molten Realm (the Ashlands are its land). The Outer Realm comes in 4.0.
- **Fixed:** an Elder Vampire no longer vanishes when the world is saved. A compass on the surface no longer points at a bed in the Molten Realm.

**New land,** for new worlds
- **Taller worlds:** from y -96 to 303, with the sea at 75, deeper oceans and clouds at 225. Peaks stop under 240, so there's always sky to build in.
- **More hills and valleys:** about 30% of the land is level, down from 56%. Plains stay the flattest.
- **Mountain ranges** with foothills, valleys and passes, where mountains stood alone before. There's more high land, and less than half as much of it is too steep to walk up.
- **No more sudden peaks out at sea.** Far islands stay within 20 blocks of the sea, low and round, and in cold seas they're bare rock and snow.
- **Frozen seas** have cracks of open water, snow fields, low ridges where two sheets met, and icebergs. Near warmer water the ice breaks up into floes. In a test over 20 worlds the longest straight stretch of bare ice was 117 blocks.
- **Coasts** have bays, points, small islands and sea cliffs, and rivers run in wider valleys.
- **Sea arches:** where a cliff drops into the sea, now and then (about one in 460 chunks) a rib of its rock reaches out to a pillar standing in the water. You can walk over it or take a boat under.
- **Slopes show what they're made of:** stone where it's steep, gravel and coarse dirt where it's less so, and clay or sandstone cliffs in hot dry lands. Badlands and deserts carry on up the mountains.
- **Uneven slopes:** gentle hills and river banks no longer rise in long even stairs.
- **18 big lands** on land, each within 3,000 blocks of the start in 20 test worlds: Plains, Meadow, Shrubland, Forest, Dark Forest, Seasonal Forest (with autumn leaves), Jungle, Savanna, Desert, Badlands, Swamp, Taiga, Snowy Taiga and Tundra, Glacier and Ice Spikes, Highland Crags, Mountain Peaks, coasts and Mushroom Islands. The lands from 1.7 grow on as patches inside them. Oceans come in 3.0 and cave lands in 10.0.
- **Swamps are wet:** about a quarter of a swamp is shallow pools with lily pads and reeds, and low ground between them.
- **Thinner forests:** about a fifth fewer trees where they were thickest. The Dark Forest is still the thickest. Green forest is the common one, and gold autumn woods are a find.
- **New ores:** Ruby, deep down and glowing dimly in the dark, and Tungsten, in the deep shale. Both need an iron pickaxe, and raw tungsten smelts into ingots. Tungsten makes tools and armor; Ruby has no use until 6.0.
- **New ore depths:** every ore is now most common at one depth and rarer away from it. Copper starts just under the grass, iron is at sea depth and in high peaks, and emeralds are only under Mountain Peaks.
- **Beta and Classic lands are off the Create screen** for now. They come back after 2.0.
- Two old faults fixed: a cave could be missing a few blocks under a gravel vein, and plants could grow differently when a run was played back.
- New worlds start on fairly level ground, and the Create screen's map shows ice and snow on the sea.
- Making new land takes no longer than before, in old worlds too.

**Small places and dungeons**
- **Small places to find,** about one in every 80 chunks: log cabins, lookouts, stone towers, wells, broken bridges and beached rowboats. Each is built from the wood and stone of its own land: birch and andesite in the birch woods, acacia and granite on the savanna, snow-covered spruce in the taiga.
- **Some lands have their own:** flat-roofed sandstone houses with a ladder to the roof in the desert and the badlands, huts on stilts in swamps and jungles, and a house under a giant mushroom cap on the mushroom islands.
- **No two alike:** each is weathered, worn or falling down. Towers have lost a side, roofs have holes, snow drifts against the walls. A third of the wells are dry, with a ladder to the bottom and something left there.
- **Quiet things** with nothing to take, about one in 115 chunks: rings of standing stones, old fireplaces, broken carts by a drop, cairns on high ground and fallen logs with mushrooms.
- **Six kinds of dungeon** instead of one: the plain room, a flooded one with a chest under water, one where the roof has come down on a chest, a library, a cell with a hidden room behind its back wall, and two rooms joined by a stair. Near the surface they're cobble (or their dry or wet land's stone), below 0 they're shale.
- **More than one way through a dungeon:** a torch by the cage still stops it, and now there's water, rubble, shelves, bars or a stair to use too. The flooded one has only zombies, so nothing shoots while you swim.
- **Chests go by where they are:** food, copper and clothes in cabins, flares, bows and spyglasses up high, fishing rods in boats, gold nuggets in wells. Dungeon chests get better the deeper they are, up to tungsten, rubies, diamonds and now and then a gold crown, and the one that's harder to reach is a step better. Tools and armor in them are used, and can be repaired.
- **Igloos** come twice as often in open snow, and half of them are worn or snowed in.
- These come only in land that hasn't been made yet. Making land takes the DSi no more work than before (counted, not yet timed on a DSi).

**Creatures**
- **Painted creatures:** every animal and monster has a picture of its own painted on, eyes, spots, noses and all, in place of small plain boxes. They keep their blocky shapes, and need fewer faces on the DSi.
- **Ghosts** take the Ghast's place in the Ashlands. A Ghost is about your size, 1 x 2 blocks, and floats just over the ground. It wails for a second while a blue soul flame grows in its hands, then lets it go, slowly. The flame takes 20 of your 100 health, sets nothing alight and breaks no blocks.
  - Ways to beat one: hit the flame to send it back, hit the Ghost while it wails and no flame comes, shoot it, walk up with a sword, or step behind a wall.
  - It drops ectoplasm (new), which will brew a healing potion in 6.0.
- **Revenant Raiders** take the Zombie Pigman's place: dead soldiers in half helms, with a cleaver. They leave you alone until you hit one, then those within 12 blocks join in (it was 16).
  - A Raider lifts its arm for half a second before each blow. Step back and it misses, and for a second and a half every hit on it counts twice. Its blow costs 20 of your 100 health.
  - Out of its sight for 15 seconds, it forgets you.
  - They drop spoiled meat and gold nuggets in place of cooked porkchops.
- **Both have their own painted looks and sounds.**
- **Lightning only burns a pig now.** It no longer turns into a monster.
- **The last of the Creeper is gone:** its shape, its sound and its numbers.
- **The 16 achievements have names of our own,** from Pockets Full to Flying Bacon. What you do for each is the same, and the ones you've earned stay earned.

**Things that move**
- **Water, lava, fire and portals move:** a lake sways gently where it lies, waterfalls run, lava folds slowly, flames grow and sink, and a portal winds. Each step is made by the game from the block's own picture.
- **Doors, trapdoors and gates swing** in a fifth of a second. You can walk through at once. One turned back halfway swings back from where it is.
- **A chest's lid opens** before its screen does and comes down after, both halves of a large chest together. With a solid block on top it opens as before.
- **The bow** has its string: slack after a shot, then drawn back in three steps as the next arrow gets ready.
- **Your hand and the camera,** only with View bobbing on (Settings, Video): what you hold dips when you change it, food goes up to your mouth with crumbs, and landing dips the view a little, more from higher.
- **Creatures move:** heads turn to look at you, animals now and then and monsters all the time they're after you. Monsters' arms hang by their sides until they come for you, go up when they're about to hit and come down with the blow. Tails sway, a tamed wolf's wags, ears flick, and a falling hen flaps.
- **Fixed:** half the ways a door could stand had its handle at the hinge.

**How it looks**
- **Tools, armor and ores of their own:** all 20 tools, all six sets of armor and the crown, every ore, ruby, tungsten and the signal flare are drawn by hand now, in the main look, Retro and Classic. Copper armor is seen going green in three steps.
- **Weak old blocks drawn again:** furnace fronts, pistons, log ends, snow, cold campfires, dark wools, terracotta, and cracked and mossy bricks.
- **Each tool swings its own way:** the pickaxe chops down, the shovel scoops, the saw pulls across and the sword sweeps. A hit pushes your hand back a little, and a block your tool can't mine answers with a dull clink.
- **See yourself:** V on the PC (Settings, Keys, Camera) or a tap on your face on the DSi's lower screen puts the camera behind you, then before you, then back. You can play that way too. You walk, look about, swing, draw your bow and sit in carts, and every piece of armor shows, each set in its own way. The camera stops at walls. The figure in the item screens is the same you.
- **Grass carries on down a step:** the side of a grass block with grass one lower before it is green all over (Settings, World, Grass on steps).
- **Texture packs can paint the creatures too:** every animal and monster, you, and the armor on you, 45 pictures in a pack's creatures folder. "Make a pack to start from" writes them all, and a pack saved for the DSi takes them along.

**Known faults of block games**
Minecraft's change logs and best-known bugs, checked one by one against Voxel X. Most were already fine here; these were not:
- **Water breaks a fall** however fast you come down and however shallow it is. So does powder snow, and creatures are spared too.
- **A door, a tree or sand that lands on you** no longer holds you fast: you can walk out.
- **Coming back to life** where something was built over the world's spawn puts you on top of it, not inside.
- **Broken chests keep their things:** 128 stacks can lie on the ground, up from 64, and what you left far away waits for you and goes first if room runs out.
- **Buried items** come out at the side, not up through the roof.
- **A door never takes the place of** a slab, a torch or a sign it was aimed past.
- **Long journeys no longer stop things near you:** half-done water and lava left behind could fill the list of waiting updates, and then sand, water, doors and wires stood still.
- **Changing tools in the middle of a block** starts it over, at the new tool's speed.
- **A piston** never pushes you into a wall.
- **Sugar cane and cactus** deep down stop at three blocks as well.
- **A portal that opens on a grave** spills everything in it; armor and the last pockets used to be lost.
- **Chests are full the moment you arrive** through a portal or wake at a far bed; they could look empty for half a second.
- **A button** never springs back early, and **a boat** never goes into a wall.

**Room for more**
- **Twice the room:** the game can hold 4,096 kinds (a block counts once for each way it can stand), up from 2,048, and 1,024 blocks, up from 512. There is room for 1,024 block pictures too, up from 512. Colored wire and the later versions need both. On the DSi it costs 12 KB, because the game no longer keeps every name written out.
- **Worlds are saved by name, not number,** so more room never changes how a world opens, now or later.
- **Statistics count everything again:** since 1.4, plain items (tools, food and the rest) and the blocks that came after it went uncounted. Counts are kept by name from now on.
- **Fixed in the test builds:** together-1 to 4 and the first tutorial build stopped at the start once a block had been mined, because the statistics were read before the game had set up its blocks. The file was fine, and so were the worlds.
- **A power cut can't take your settings.** The achievements, your name, the volumes and the keys used to be wiped if the power went while they were being saved. Now the old file stays until the new one is whole on the card. Statistics are saved with the same care, a damaged world name file is read from its spare, and an imported world is only listed once all of it is there.
- **Furnaces you find work.** One in a cabin, or an igloo since 1.8.4, flickered open and shut when you used it. It opens and keeps what you put in, like one you placed.
- **Boats don't break when they run into things.** They stop with a soft knock and you stay in. Hit one to break it, and it drops the boat (and a chest boat its chest and what was in it).
- **Tidier menus:** on the PC the Weather row in World settings was half hidden under Back. Buttons on the title and pause screens are evenly spaced, a pause starts on Resume, and in creative, messages no longer run into the hotbar.
- **The PC game keeps real time.** Its clock dropped the leftover part of every frame's last millisecond, so days, creatures and crops ran at 96% speed on a 60 or 120 Hz screen and 86 to 95% on a 144 Hz one. Most frames at 144 now fits a 144 Hz screen too. The DSi never had this.
- **Packs from 1.9.7** still work. Pictures in them for things that are gone now, like the golden pickaxe, are passed over without a word.

### 1.9.7, texture packs (2026-12-30)
- **A Texture packs page** in Settings, Graphics, on the PC and the DSi: pick how the whole game looks. It changes at once, in a world too, and the land behind the menus changes with it. The game remembers your pick.
- **Three looks of its own:** Voxel X (the usual one), Classic (every picture as it was up to 1.9, kept for good) and Retro (8 x 8, drawn from scratch for every block and item in 36 colours, with a shape of its own for every ore).
- **Your own packs:** a folder or a .zip in `packs`, beside your worlds, or dropped on the window. Pictures can be 8, 16, 32, 64 or 128 dots across, each its own size, and a pack may hold just the few you changed: the rest stay the game's.
- **Starter pack** writes every picture of the look you have on into a new folder, with a note on how to draw over them. Reload shows what you've drawn.
- **Save for DSi** makes one small file of a pack for the DSi, with the menus' picture drawn in that look too. Copy it to `voxel-x/packs` on its SD card, and it's in the DSi's list. Changing looks takes the DSi a second or two.
- A pack that is damaged says which picture and why, and the pictures you had stay. If a pack has gone when the game starts, it says so and shows its usual look.
- Blocks you can't see through stay that way in every pack, so no pack helps you find ores. Packs change only what's drawn: worlds, saves and replays are the same with any of them.

### 1.9, speed (2026-12-30)
- **Smoother on the DSi.** On Mason's DSi at 24 blocks, walking went from 20 to 41 frames a second, running from 26 to 50 and flying from 25 to 33 or 36, against 1.8's way in the same speed test.
- **Ready-made draw lists** send each section's faces to the DSi's 3D hardware in one go. A section whose lists don't fit is drawn face by face as before.
- **Fewer freezes.** New land is made in small steps in the frame's spare time, the autosave spreads its writing over several frames and waits until you stand still, and the bottom screen redraws only its map when you move.
- **Flying keeps up with the land.** Open sky and deep stone cost almost nothing to make, the land loads a column further ahead while you fly fast, and the game waits far less for the land. Over steep hills it can still wait about 2 seconds in 20.
- **Small plants thin out in the fog** on the DSi rather than popping in at one distance.
- **One DSi profile.** The DSi keeps 24 blocks. Its Graphics page has Frame pace (Free or Steady), Far pictures (Sharp or Calm), clouds and particles. The PC gains Most frames (60, 120, 144 or Free) and Small plants (Far or Near).
- **No limit on chests, furnaces, signs and paintings:** the ones far away wait with the world.
- **A speed test in Settings** plays a set route by itself, walking, running, flying and flying over hills it finds, then writes its results to voxel-x/speedtest.txt, with the time the game waited for land.
- **Saving when memory is short:** the DSi gives back its draw lists and tries again, and if it still can't, it says so ("SAVE FAILED: out of memory, try again") and keeps you in the world.
- **Picture memory past the first 128 KB** now draws on the DSi; before, any picture placed there showed as nothing.
- The land of every terrain comes out exactly as before, and worlds from 1.8 open as they were.

### 1.8.5, what 1.8 left out (2026-12-26)
- **The Vampire's eyes glow red in the dark,** as the plan had it, so you see one coming at night. On the DSi they show from farther off than other creatures' eyes.
- **Igloos have a bed,** beside the table and furnace, as planned. Igloos already made in your worlds stay as they are.
- Worlds from 1.8 open as they were.

### 1.8.1, a fix (2026-12-26)
- Leaf litter and wildflowers no longer make their block look see-through: the ground shows between their leaves again, on the DSi and the PC. It came in with them in 1.7.4.

### 1.8, night life (2026-12-26)
- **Animals wait for you:** animals, tamed ones, saddled ones, boats and carts more than about 96 blocks away are kept where you left them, saved with the world, and come back as you return, nearest first. They are never deleted. New land has its own herds of 2 to 4, in about one column in 8, and old land slowly fills again by day, out of sight and at least 24 blocks away, when fewer than 4 animals are near.
- **Time catches up:** crops, saplings, sugar cane, cactus, vines, berries, cocoa, bamboo and amethyst you left behind grow while you're away, up to 100 days, as they would have if you'd watched (a field left a day ends within a tenth of one watched). Furnaces finish while you sleep, chickens lay their eggs, and sheep and the Stag grow their wool and moss back.
- **Campfires:** 3 sticks, a coal or charcoal and 3 logs. Use one and it's your spawn point; many players can share one. Rain leaves it burning, running water puts it out, and a doused one keeps your spawn until it's broken. Flint and steel lights it again.
- **Beds and sleep:** the first use sets your spawn, the next one sleeps. Sleep takes about 5 seconds, then it's morning, with the land near you caught up. A closed room (walls, a roof, a door, trapdoor or gate, up to two one-block chimneys) with some light is safe. Out in the open, one night in ten a Vampire wakes you; its first hit costs half a heart and can't kill. The newest bed or campfire wins.
- **The Vampire** comes in the Creeper's place: silent, quicker than a zombie and slower than a sprint, burned by the sun, and held back by any light of 8 or more. It drops fangs and now and then a gold nugget, and on Hard 1 in 20 is an Elder with twice the health. On Easy none come before the third night. The crickets go quiet when one is near. Creepers in old worlds are gone.
- **Monster kinds:** desert zombies don't burn and leave you hungry; desert skeletons' arrows stop food healing you for a while; snow skeletons' arrows slow you. Zombies drop spoiled meat, which fills a little and one bite in three leaves you hungry; tame wolves eat it fine. On Hard, a zombie breaks a wooden door.
- **Where monsters come:** only in full darkness (any torch light keeps a spot safe), never out of thin air in a closed room with a door, bed or campfire (they can still walk in through an open door), never where you're looking, and in the open never nearer than 24 blocks.
- **World settings,** on the Create screen and in the pause menu (with the difficulty): monsters, keep things on death, the ambush in the open, zombies breaking doors, hunger, fire spreading and weather (the last two on PC only). Each starts as the game always was.
- **Graves:** when you die, everything you carried goes into a grave on the nearest safe ground within 32 blocks (where you last stood safely if there's none, as in lava or high in the air). It can't be broken, not even by a blast. Use it and everything comes back, each piece to the slot it came from. Your newest grave shows on the map, and the message when you die says where it is. With Keep things on, there's no grave.
- **The compass** points to your bed or campfire, or to where the world began if you have neither. In the Ashlands it points to the nearest portal you know.
- **Bats** come out of cave mouths at dusk and go back in by day.
- **The Frost Construct:** stack two snow blocks and put a pumpkin on top. It throws snowballs at the monsters it sees (they only push), leaves thin snow where it walks, and melts in hot land.
- **Igloos (terrain 11):** new worlds have igloos in open snowy land, with a torch, a table and a furnace inside. Half have a ladder under a trapdoor down to a stone brick cellar with a chest of loot and an empty cage.
- **A Graphics page on the DSi:** particles and clouds are settings there now too, and each can be turned off.
- **Saving keeps each creature in its place** in the game's list, so a world saved and opened again goes on exactly as it would have.
- Worlds from 1.7.7 open as they were and keep their land; igloos come only in new worlds. Once a world is played in 1.8, older versions open it read-only. Replays from 1.7.7 don't play in 1.8. The DSi program is 2,771 KB of 3,584.

### 1.7.7, what 1.7 left out (2026-12-26)
- **Bamboo draws lighter:** a bamboo stem is drawn as one tall face a side instead of one for every block, as the plan had it. The bamboo jungle's busiest DSi view went from 1,267 faces to 819.
- **The Create screen's map** shows each new land in its own colour: red badlands, purple-grey mushroom fields, white peaks, pale ice spikes, dark forests and the rest, instead of plain green.
- **The DSi check covers all 44 lands now,** oceans and rivers too, standing on the water. The busiest view of any land is 1,170 faces of 1,386, in the old spruce forest.
- The sound of the land plays in worlds of every kind, as in 1.7.
- Worlds from 1.7 open as they were, and their land is the same.

### 1.7, every land (2026-12-26)
- **New land (terrain 10):** new worlds have 44 lands, up from 12. New are meadows, sunflower plains, flower forests, birch and tall birch forests, dark forests, three kinds of jungle (with bamboo jungles), a savanna plateau and windswept savanna, three kinds of badlands, snowy taiga, old pine and old spruce forests, ice spikes, groves, snowy slopes, windswept hills, gravelly hills and windswept forests, jagged, frozen and stony peaks, snowy beaches, stony shores and mushroom fields. In a test, every land turned up within 6,000 blocks of the start in at least 9 seeds of 10, and no hot land lay beside snow.
- **Ground of their own:** striped clay in the badlands, with spires in the eroded badlands and gold veins higher than anywhere else; red sand; podzol and coarse dirt under old forests; mycelium on the mushroom fields; packed ice (9 ice make 1) on frozen peaks, as slippery as ice and never melting; gravel, stone and snow where they belong.
- **Plants:** 11 flowers, 6 two-block plants (sunflower, lilac, rose bush, peony, long grass and large fern), leaf litter and wildflowers that pile up to four, bushes, firefly bushes that glow, cactus flowers, dry grass, sweet berry bushes (pick them, eat them, plant them, and mind the thorns) and bamboo, which grows tall and makes sticks.
- **Trees:** giant spruces and pines on a 2x2 trunk (four spruce saplings in a square grow one), fallen logs with mushrooms or vines on them, ice spikes up to 30 tall, and mossy boulders.
- **Powder snow** on snowy slopes and in groves: you sink into it and grow cold, and the cold hurts in time. Leather boots let you walk on top of it, and leather of any kind keeps the cold off. A bucket scoops it up.
- **Creatures:** the **Mossback Stag**, a new animal of the mushroom fields with a mossy back you can shear for mushrooms, which grows back as it grazes. It gives venison. Wolves have five coats, slimes come out in swamps at night, the jungle has striped spiders, and each land has the animals that fit it. Mushroom fields have no monsters at all.
- **The sound of each land:** wind, birds by day, crickets by night, frogs by water, waves at the shore and cave air, made by our own code. Each land has its own mix, which fades as you walk from one land to the next; wind grows with height and rain hushes the creatures. A new slider in Audio, Surroundings, sets how loud they are.
- **DSi:** in a test standing in each land, the busiest view at 24 blocks drew 1,267 faces at most (in the bamboo jungle) of the 1,386 the DSi has room for.
- Worlds you already have keep their land; the new blocks, plants and creatures come only in new worlds, though the sound of the land plays in every world. Worlds from 1.6.5 open as they were. Replays from 1.6.5 don't play in 1.7. The DSi program is 2,663 KB of 3,584. On the Create screen's map, the new lands show in plain green for now.

### 1.6.5, what 1.6 left out (2026-12-26)
- **Deep land on demand:** in new worlds, the deep ground more than about 60 blocks under you is made only as you come near it. Walking or flying over new land takes about a quarter less loading work, on the DSi too. The land is the same either way, and so is every tick of the game: what happens around you never depends on whether the ground far below has been made yet.
- **Fixed in deep caves:** items dropped under y -16 no longer vanish, monsters no longer vanish under -16, and monsters now come in caves below y 2 too.
- **Worn-out tools in your hand:** the hand holds the stick with its nub, as the slot shows it.
- **Fog in deep caves (PC):** the deeper you go, the closer the dark haze comes, down to about 56 blocks at -64.
- Worlds from 1.6 open as they were. Replays from 1.6 don't play in 1.6.5, since what a tick reaches in a tall world changed. The DSi program is 2,626 KB of 3,584.

### 1.6, deep ground (2026-12-25)
- **Tall new worlds:** new worlds play from y -96 to 287, 384 blocks in all (96 below today's ground and 160 more above it). Worlds you already have keep their height, land and bedrock.
- **New land (terrain 9):** wide level plains you can build on (in a test, 70 of 100 Plains plots were close to level, up from 38), hills that rise and level off, and mountains up to 240, with snow on their high slopes.
- **Shale below:** from 0 down the ground is shale, mixing with stone for the first 8 blocks. It digs 1.5 times slower than stone, not twice as slow. Every ore has a shale version that gives the same and needs the same pickaxe.
- **Ores by depth:** coal highest, around 88 and up into mountains; copper around 40; iron around 0 and again high in peaks; gold around -28; lapis around -16; Spark around -60; diamonds around -72, 8 blocks above the lava, so the best place to mine is also a safe one; emeralds under high ground. Diamonds are as common at -72 as they were at 8.
- **Caves of every size:** many winding caves, down to -88, with lava only from -80 down. Now and then a great cavern: rooms with pillars and a lake, in about 4 areas of 10 (128 by 128 blocks each). They never join each other, and caves stop short of their water, so no water hangs in the air. The bottom 32 blocks stay plain.
- **Bigger geodes** (1 in 3 is two or three times as wide), **fossils** deep under deserts and swamps, and a new **bone block** (9 bone meal make 1, and back). **Swamp oaks** have vines.
- **Monster dungeons** in new land hold zombies or skeletons, since our spiders are harmless.
- **Worn-out tools stay:** a tool that wears out becomes a stick with a nub of its head, that digs and hits like a bare hand. Bows, shears, rods and flint and steel stay too, and do nothing until mended. Worn-out armour stays on but protects nothing.
- **Repair at the crafting table:** show the thing in Craft and press Repair. A pickaxe or axe costs 2 of what its head was made of, a sword, shovel or hoe 1, a bow or rod 1 string, shears or flint and steel 1 iron, and armour half of a new piece. Each one gives back its share, so you can mend part way.
- **Cave sounds:** drips where water lies near a cave's ceiling, and a low rumble near lava, made by our own code.
- **Clouds** float at 192 in tall worlds, so peaks don't always stick through them.
- **The menu's scene** moved to the new land: the same river, under a far higher mountain.
- **DSi:** unlit walls farther than 12 blocks are left out, as they'd be black anyway, so a great cavern draws fewer faces than a forest. New worlds no longer start you on a tree's top.
- **Under the hood:** sections store only what's in them (one kind of block takes no space, up to 16 kinds take 4 bits a block), so the DSi's loaded land takes about a quarter of the memory it did, and a tall world's 49 columns fit in under 3 MB.
- Worlds from 1.5.1 open as they were and keep their land. Once a world holds a new block, older versions open it read-only, and a tall world opens read-only in 1.5.1 and before. Replays from 1.5.1 don't play in 1.6. The DSi program is 2,614 KB of 3,584.

### 1.5.1, what 1.5 left out (2026-12-25)
- **Wood picker:** Craft's Build group starts with a row of the six logs. Pick one and the list shows that wood's planks, slabs, stairs, fences, doors and the rest, instead of all six at once. It starts on the wood you're holding.
- **Each wood knocks in its own voice:** steps, digging, breaking and placing on birch, spruce, jungle, acacia and dark oak each sound a little higher or lower than oak.
- Swamp vines wait for 1.6's new land, because adding them now would change worlds already made with 1.5's terrain.
- Worlds and replays from 1.5 work as before.

### 1.5, new woods (2026-12-25)
- **Three new woods:** jungle, acacia and dark oak, each with its log, stripped log, planks, leaves, sapling, slab, stairs, fence, gate, door, trapdoor, button, pressure plate and sign. Birch and spruce get their own trapdoors and signs too, and oak gets a wooden button.
- **Bark blocks:** four logs make four bark blocks with the log's side on every face, for all six woods. An axe strips them, as it strips logs.
- **New trees in new worlds (terrain 8):** jungle trees in the rainforest, with giant ones on a 2x2 trunk, vines down their sides and cocoa on some; flat-topped acacias in the savanna; and patches of dark oak in forests. Old worlds keep their land.
- **Fair saplings:** jungle saplings drop as often as any other. Four jungle or dark oak saplings in a square grow a giant tree, and one dark oak sapling grows a small one. Where there's no room, the sapling waits.
- **Whole trees fall:** cut the bottom log of a tree with an axe and the whole tree comes down, dropping its logs at the stump. It takes a little longer for a bigger tree and wears the axe once per log. Sneak to cut one log at a time. Logs you placed yourself never fall this way.
- **Vines** grow down from their bottom end, up to 12 long, and never spread sideways. Shears on the bottom end stop it, and only shears pick a vine up. You can climb them.
- **Lily pads** float on still water in swamps. You can stand on them, and boats glide through them.
- **Cocoa** grows on the side of jungle logs: put the beans there, and bone meal hurries them. A ripe pod gives three beans.
- **Boats of every wood,** and **chest boats:** a chest used on a boat in the water turns it into one, and sneaking while using it opens the chest. A boat that breaks drops its own wood.
- **Monsters look like themselves:** zombies, skeletons and Zombie Pigmen have faces and two arms, skeletons carry a bow, spiders have red eyes and creepers two small eyes.
- **Penned animals stay:** animals shut in a pen or a room are no longer cleared away when you go far off.
- **Doors and signs stack to 64.** Beds and cakes stay at one.
- **Dungeon chests** nobody has opened yet can hold the new saplings and lily pads, in their empty slots only, so old worlds can grow every wood.
- **DSi:** trunks hidden inside leaves are no longer drawn.
- Worlds from 1.4.1 open as they were. Once a world holds a new block, older versions open it read-only. Replays from 1.4.1 don't play in 1.5. The DSi program is 2,371 KB of 3,584.

### 1.4.1, the gaps and extras (2026-12-25)
- **Smooth stone in survival:** stone in a furnace makes smooth stone, and breaking it gives the block back (it gave two slabs). Three smooth stone make six smooth stone slabs.
- **Gates on Spark power:** a lever, button, plate or Spark torch beside a fence gate opens it, and it shuts when the power stops, as doors do.
- **Cracked shale bricks and tiles:** shale bricks or tiles in a furnace.
- **Amethyst buds:** budding amethyst grows a small, a medium and a large bud before the full cluster, each glowing a little more. A full cluster now takes about four times as long to grow.
- **Glass panes:** six glass make 16. They join each other, iron bars, walls, glass and solid blocks.
- **Stairs turn corners:** stairs beside each other bend into an inner or outer corner, as in later Minecraft, for walking and aiming as well as the look. Stairs already in your worlds turn their corners too, wherever two meet at a right angle; nothing is saved differently, and straight runs look as before.
- **The tuff set:** polished tuff, tuff bricks, chiseled tuff and chiseled tuff bricks, with stairs, slabs and walls of polished tuff and tuff bricks (moved up from 10.0).
- **Stonecutter:** an iron ingot and three stone make one (moved up from 8.0). Use it to cut one block of stone into one stairs, two slabs or one wall, or into the bricks, polished and chiseled stones made from it.
- **Fix:** recipes past the 255th could not be made, so the 16 terracotta colours, the gates, the newer fence recipe and planks from stripped logs did nothing in 1.4. They work now.
- The paintings fix from 1.4 is confirmed on a DSi.
- Worlds and replays from 1.4 work as before.

### 1.4, building shapes (2026-12-25)
- **Stairs, slabs and walls** for cobble, mossy cobble, stone, stone bricks, bricks, sandstone, red sandstone, granite, diorite and andesite (and their polished kinds), tuff and the shale family: 20 new stairs, 21 slabs and 15 walls. Six of a stone make four stairs, three make six slabs and six make six walls. Two slabs of a kind, one on the other, make the full block.
- **Upside-down stairs:** every stairs, old and new, hangs upside down when you place it against the upper half of a side or under a block, the way a slab goes on top.
- **Walls** join each other, iron bars, gates and solid blocks, and stand as tall as a fence. A torch can stand on one.
- **New stones:** stone bricks (four stone make four) with mossy, cracked (stone bricks in a furnace) and chiseled ones; smooth sandstone (sandstone in a furnace), cut and chiseled sandstone; red sand and red sandstone with its smooth, cut and chiseled kinds.
- **Terracotta:** a clay block in a furnace makes terracotta, and eight terracotta with a dye make eight of that colour, in all 16 colours.
- **Earth:** coarse dirt (two dirt and two gravel make four), podzol, rooted dirt and the dirt path.
- **Tools do more:** an axe strips the bark off a log, and stripped logs make planks as logs do. A shovel flattens grass or dirt into a path, which turns back to dirt under a block. A hoe loosens coarse and rooted dirt into dirt, and tills a path.
- **Fences and gates:** birch and spruce fences, and a fence gate in each wood that swings open away from you and shuts again. An open gate lets you through. Fences and walls join a gate in line with them. Four planks and two sticks also make three fences now, beside Beta's six sticks.
- **Iron bars:** six iron ingots make 16. They join each other, walls and solid blocks.
- In Create only for now: red sand (until 1.7's badlands), podzol and rooted dirt (until 1.7's biomes) and mossy stone bricks (nothing in the world holds them yet).
- **Fixes:** on the DSi, big paintings could vanish when a few creatures were near, because the creatures used up what was held back for them; paintings are now drawn first. A locked chest facing north, east or west showed its front on the wrong side. Stone and dirt are drawn finer, so a big wall of them doesn't show the pattern repeating. The old stone slab is now called Smooth stone slab and the fence Oak fence (their saved names are the same).
- Worlds from 1.3.2 open as they were and keep their land. Once a world holds one of the new blocks, older versions open it read-only. Replays from 1.3.2 don't play in 1.4, because item numbers moved to make room for the new blocks. The DSi program is 2,205 KB of 3,584.

### 1.3.2, a sharper PC (2026-12-24)
- **Sharp block icons on the PC:** the little 3D blocks in the toolbar, the bag, Create, Craft, chests and the one you carry are drawn at your screen's own size, so every texel shows with clean edges, at 1200 lines, 1440 or 4K. Same look as before, and the DSi keeps its own. Counts, wear bars and tooltips still sit on top.
- **Even menu pixels on the PC:** each menu pixel is a whole number of screen pixels (6 at 1200 lines, 7 at 1440, 11 at 4K), so letters and edges no longer come out uneven. A thin strip of the world shows above and below.
- **Clearer textures:** stone (and the ores in it), dirt, sand, clay, every wool colour, farmland, obsidian and Ashstone were redrawn so they're easier to tell apart and less fuzzy. The same textures on the DSi.
- **Graphics tab (PC):** Settings has a Graphics tab with Low, Medium and High at the top (Custom when you've changed one), the view, particles, clouds, smooth lighting and the new **Smooth far textures**, which stops far-off land shimmering. Medium is how the game starts.
- The DSi program is 2,189 KB of 3,584. Worlds and replays from 1.3.1 work as before.

### 1.3.1, faster new land and walking legs (2026-12-24)
- **Faster new land:** making new land takes about 16% less work in worlds made from 1.3 and about 8% less in older worlds, with exactly the same land. Nitre and ore veins skip the places they can't reach, and deep solid rock is checked faster before it's drawn. In Studio-X's stress test the DSi's work a frame is 1,958 thousand instructions, from 1,969 thousand in 1.3.
- **Walking legs:** pigs, cows, sheep, wolves, chickens and Creepers step their legs as they walk, lifting each foot a little, in diagonal pairs on four legs. Zombies, skeletons and Pigmen now have a left and a right leg that swing in turn. It's only how they're drawn: the game and replays don't change. Standing still they look as before.
- **Room for more textures:** a block face can now use any of 512 textures (1.3 had used 235 of 256), ready for 1.4's building shapes.
- **Fewer faces on the DSi:** birch and spruce planks, the iron, gold, diamond and lapis blocks, all the wool colours, TNT, the bookshelf, sponge, farmland, the note block, jukebox, dispenser, jack o'lantern, smooth stone and the big mushroom blocks are drawn as plain cubes, so their faces merge into big ones like stone's do. They look the same.
- The DSi program is 2,187 KB of 3,584. Worlds and replays from 1.3 work as before.

### 1.3, new stones and ores (2026-12-24)
- **Lighter textures on the DSi:** pictures with 16 colours or fewer go to the DSi as 16 colours, so its texture memory holds 74 KB instead of 200, with exactly the same picture. That leaves room for the blocks to come.
- **New stones:** granite, diorite and andesite (and polished ones), tuff, calcite, and shale with cobbled shale, polished shale, shale bricks, shale tiles and chiseled shale. Four of a stone make four polished; shale goes on to bricks and tiles.
- **New ores:** copper ore (2 or 3 raw copper), emerald ore, and nitre veins that crust cave walls. Iron and gold ore now give raw iron and raw gold, which smelt to ingots as the ore did.
- **Gunpowder from nitre:** two nitre and a charcoal make two gunpowder, by hand, so TNT no longer waits on dungeon chests.
- **New blocks of:** coal (burns as nine coal), raw iron, raw gold, raw copper, copper and emerald, each back to nine of its item.
- **Amethyst:** amethyst blocks from four shards, budding amethyst that grows a glowing cluster on top in a few minutes, tinted glass (see-through, but no light gets in) and the **spyglass**: hold use with it in your hand to see twice as far as the Zoom button shows.
- **Where to find them:** worlds made from 1.3 use terrain 7, the Default in the create world list: terrain 6's land with blobs of granite, diorite, andesite and deep tuff, copper veins, emeralds under high ground, nitre in caves and now and then a small amethyst geode in calcite. Terrain 6 now shows as Classic. Shale waits for 1.6's deeper ground; until then it is in Create only.
- **Fix:** the DSi's bottom screen showed "eft: 1561/1561" under a tool; it says "left: 1561/1561" again.
- Under the hood: whole cubes can use any texture and still merge into big faces, and the menus' pictures moved out of the DSi program into memory taken at start: the DSi program is 2,174 KB of 3,584, from 2,376. The DSi's work a frame in Studio-X's stress test is 0.9% more than before 1.3, from the new stones and ores in new land, with the same picture.
- Worlds from before open as they were and keep their land, unexplored parts included. Once a world holds one of the new blocks, older versions open it read-only ("Made by a newer version: NOT saving"); worlds made in 1.3 don't open in older versions. Replays from 1.2.5 don't play in 1.3.

### After 1.2.5: the numbers in one list (2026-12-24)
- Under the hood: walking speed, gravity, hunger, damage, what each creature is like and about 40 more numbers sat in ten files. They're now in one list, `core/numbers.h`, each with a name and a lowest and highest value, so Studio-X can show them and change them while you play. Blocks, items and recipes were one table each already and stay where they are.
- Nothing changes in play. Every number is what it was, and the game's compiled code is the same byte for byte, on the PC and the DSi.

### 1.2.5, new item screens (2026-12-24)
- The inventory, creative and crafting screens are new, on Windows and the DSi, in the look of the new menus. The old small grid with its pages is gone.
- **Create** (creative): every item in eight groups, a row to a material, so the same shape of thing stands in the same column. Each group fits on one screen; before, 15 of the 237 items showed at a time, in the order they were added.
- **Craft** (survival): recipes fill the screen in the same order. Ready lists everything you can make right now, and keeps its order while you make things. What a thing needs shows as you point at it; a click makes one (Shift+click makes all). On the DSi the first tap shows it and the second makes it.
- Things that need a crafting table show without one too, and say so. Click a missing part to see how to make it.
- **Bag:** your slots have their own tab, with bigger slots and a quick make row. On the DSi's top screen your bag shows under the map while you craft. Chests, dispensers and furnaces share the look.
- Buttons and levers look like themselves in the inventory; they were drawn as a whole block of their texture.
- Worlds and replays from before open as they were.

### 1.2.4, a DSi speed pass (2026-12-24)
- **Auto view on the DSi:** Settings > Video > View has 24, 32 and now Auto, which draws as far out as holds 30 frames a second, between 24 and 32 blocks. It pulls in quickly when frames run slow and reaches out again slowly, so it doesn't flicker. It changes only what's drawn, never the game or replays. Change it before you open a world.
- **Less work each frame:** the game's own work in Studio-X's stress test is about 28% less than in 1.2.3 (1,984 thousand instructions a frame, from 2,739 thousand), with exactly the same picture. The DSi checks which faces are on screen with tables instead of sums for each face, sorts each section's faces in one go instead of three, skips whole sets of faces that point away from you, and writes the HUD's letters straight onto the screen.
- **A smaller DSi program:** 2,376 of the 3,584 KB a program may take, from 2,861 in 1.2.3, even with the menu scene now built in. Replays' and the save reader's big buffers are taken from memory only when they're used.
- From now on each version records the DSi's work a frame in the same stress test, so a version that makes it worse shows.
- Nothing changes in play; the check numbers are the same, worlds and replays from 1.2.3 work as before.

### 1.2.3 fix: the DSi's menu background (2026-12-24)
- The scene behind the menus now shows on the DSi from the first moment. Before, the DSi drew it itself, a bit each frame, and started over whenever a world was opened or the game was closed before it was finished, so it often never showed.
- The picture is part of the game now (about 97 KB), and `title.pic` on the card is no longer used; the game removes it.

### 1.2.3, Limited or Unlimited worlds (2026-12-24)
- New worlds can be **Limited**, 3,000 by 3,000 blocks, or **Unlimited**, on a new World row of the create world screen. A Limited world's own screen says so, and offers to make it Unlimited (it asks first, and it can't be undone).
- Every world now has an edge: 1,500 blocks out each way in a Limited world, 250,000 in an Unlimited one, short of where the numbers stop working. You're held inside it, with a message the first time you reach it. The Ashlands get a matching edge at the world's portal ratio, so a portal always lands inside it on either side. Worlds from before are Unlimited.
- Saves no longer stop at 1,024 regions (about 16,000 by 16,000 blocks explored): the list of regions grows as you explore.
- Under the hood: worlds can be 384 tall (y -64 to 319 then; 1.6 made it -96 to 287) in memory and in saves; they still play 128 tall until 2.0. The section window is in place and holds the whole 128 blocks on the DSi and the PC, so nothing is dropped yet; it starts following you when worlds grow taller. Four big tables moved from the program to memory taken as the game runs, so the DSi program is about 580 KB smaller (2,861 KB of the 3,584 it may take).
- Worlds from 1.0 to 1.2.2 open unchanged; once 1.2.3 opens a world, 1.2.2 opens it read-only. Replays from 1.2.2 still play.

### 1.2.2, room for taller worlds (2026-12-24)
- Under the hood: the heights of chests, signs and other block entities, block updates, torch burnouts and lightning are saved with room for below 0 and above 255, ready for 384-tall worlds.
- Nothing changes in play. Worlds from 1.0 to 1.2 open unchanged; once 1.2.2 opens a world, 1.2 opens it read-only; 1.2 replays don't play.

### 1.2.1, the engine's first step (2026-12-24)
- Under the hood: each column points at its sections instead of holding them, ready for the DSi to keep only the sections near you.
- When a world's save can't take any more land, the game now says "SAVE FAILED: world size limit" (it blamed the card), and warns "World near its size limit" a little before.

### 1.2, second part: new menus and your profile (2026-12-24)
- New screens for creating, picking, renaming and deleting worlds, on Windows and the DSi. Create a world is one screen: name, mode, difficulty, terrain and seed, with a map of the land around your start.
- Worlds are listed newest first, with when each was last played.
- A profile button on the title screen sets your username, "Player" until you do. It goes with you into every world, old ones too.
- Behind the menus: a Voxel X place that slowly turns (Windows), or a still view of it that zooms and drifts (DSi). Settings, World, "Moving menu background" holds it still.
- A world's pause menu and settings show that world behind them.
- Terrain names for new worlds: Default is the newest and changes with updates, Beta is the first one (it was Classic). Today's terrain comes back as Classic when a newer one arrives.
- Worlds and settings from before open as they were.

### 1.2, our own names (2026-12-24)
- Our own names on screen: the Ashlands (was the Nether), Ashstone, Lanternstone, Wailing sand, and Spark dust with Spark ore, torch and wire.
- The two music discs are now Dusk and Lantern.
- New worlds travel 4:1 to the Ashlands; worlds made before 1.2 keep 8:1.
- Up to 64 portal pairs remembered (was 16).
- A players list in each world, with your player in it, ready for co-op later.
- A torch on a wall shows one leaning stick (it showed an upright one and a leaning one crossed); spark torches too.
- Worlds from 1.0 and 1.1 open unchanged; once 1.2 opens a world, 1.1 opens it read-only; 1.1 replays don't play.

### 1.1, fixes (2026-12-24)
- Portals remember their partner, so going back through comes out at the portal you came from and no second portal is built.
- Getting off a boat, minecart or pig: on top of it if there is room, else into an open spot beside it; boxed in, you stay on.
- A tame wolf that falls behind catches up only onto safe ground, never into fire, lava, water or cactus.
- Mushroom stew and saddles stack to 16. Eating a stew from a stack puts the bowl in your pockets.
- A Sort button for your own inventory (the three main rows).
- Toggle sprint in Settings, Controls. Sprinting costs a little more food.
- Worlds from 1.0 open unchanged; worlds saved in 1.1 open read-only in 1.0; 1.0 replays don't play.

### 1.0, the first release (2026-12-23, published 2026-12-24)
- Beta 1.7.3-style survival on Windows and the Nintendo DSi, one world file for both.
- Downloads for Windows and DSi on GitHub. No new features over 0.9.7.

### 0.9.7, the last Beta gaps (2026-12-23)
- Difficulty per world, smooth lighting (PC), large chests with Sort and Move matching, statistics and records.
- About 25 original paintings in many sizes, 16-way signs with coloured and glowing writing.
- Armour on every kind of hurt, creatures that fall and drown, mushrooms that spread and grow huge.

### 0.9.6, a visual pass (2026-12-23)
- Sky with sun, moon, stars, clouds and sunsets; digging cracks; particles; creature shadows.
- Redrawn textures and icons, biome colours for grass and leaves, animals with faces and shapes.

### 0.9.5, new terrain (2026-12-18)
- Terrain 6 for new worlds: continents, rivers, cliffs, Beta's 11 biomes, worm caves, lakes, springs.
- A map of the world filling in while it loads.

### 0.9.4, smoother DSi and sprinting (2026-12-17)
- A DSi speed pass, no more floating snow.
- Sprinting, auto-jump, toggle sneak, view bobbing, pick block.

### 0.9.3, finishing everything before 1.0 (2026-12-17)
- Beta parity check: locked chest, suffocation, sword speed, torch burnout, the 16 achievements.
- Liquids and rain put fire out, TNT hops and pushes, storms bring monsters, five older bugs fixed.

### 0.9.2, controller and touch (2026-12-17)
- Controller support with menu focus and rumble, touch drags and swipes, bigger tap areas.

### 0.9.1, sound and music (2026-12-17)
- Sound effects and an original soundtrack, all made in code, with volume settings.
- A DSi speed pass and five bug fixes.

### 0.9, fire, weather and vehicles (2026-12-17)
- World picker and PC key rebinding.
- Fire, TNT, rain, snow and lightning, boats, minecarts and rails, jukebox, note block, dispenser.

### 0.8.3, maps and more chests (2026-12-17)
- Explored maps, up to 1,024 chests, furnaces and signs, sign writing on the DSi, a look over everything before 0.9.

### 0.8.2, more fixes and a speed pass (2026-12-17)
- A second bug hunt, and walking frames about half the cost.

### 0.8.1, fixes and smoother loading (2026-12-17)
- Spruce planks no longer black, new ground loads a section at a time, 0.8 leftovers and seven bug fixes.

### 0.8, home and farming (2026-12-17)
- Farming, bone meal, cake, golden apple, dyes and coloured wool, beds, ladders, fences, trapdoors, paintings, bookshelves, signs, fishing, compass, clock and map.

### 0.7.6, new screens (2026-12-17)
- A new inventory screen, the DSi top screen showing the map and player, settings in tabs, a round DSi view with fog.

### 0.7.5, map, zoom and replays (2026-12-17)
- Minimap, coordinates, zoom, tool wear readout, Check replay, faster drawing in caves.

### 0.7.4, speed and settings (2026-12-17)
- Faster loading, no pause when edited ground leaves the view, frame time, fuller settings.

### 0.7.3, polish pass (2026-12-17)
- Recipe book, 3D icons, birch and spruce wood, Beta's walking and jumping, a hand, smoother loading, sponge and cobweb, bee-sized spiders that leave you be.

### 0.7.2, small fixes (2026-12-17)
- Wall torches, joined wire, fireballs you can hit back, water in the Nether.

### 0.7.1, filling the gaps (2026-12-17)
- Saplings, armour, ore blocks and the other gaps from 0.3 to 0.7.

### 0.7, redstone and the Nether (2026-12-17)
- Redstone, pistons, levers, buttons and pressure plates; the Nether and its portal.

### 0.6.1, finishing 0.6 (2026-12-16)
- Path finding, squid, wolves, slimes, shears, eggs, milk, saddles.

### 0.6, creatures and dungeons (2026-12-16)
- Animals and monsters, combat, the bow, dungeons.

### 0.5.1, more of Beta's world (2026-12-16)
- The missing Beta blocks, water and lava that run toward drops, a replay warning.

### 0.5, the world (2026-12-16)
- Biomes, caves, ores, flowing water and lava, falling sand, plants, buckets.

### 0.4.1 (2026-12-16)
- Items on the ground, hunger, death drops, slabs, stairs and doors.

### 0.4, survival (2026-12-16)
- Inventory, tools, recipes, health, day and night, chests and furnaces.

### 0.3 and 0.3.1, Voxel X (2026-12-16)
- Renamed from OstieCraft; a new save format with no size cap; GitHub builds and tests every change; the shared engine pieces moved out.

### 0.2, OstieCraft (2026-12-15)
- The first build: a block world that runs on Windows and the DSi.

## Planned

Everything below is planned and can change. The full list, with a tick for what's done, is the To add tab of the Voxel X plan doc.

Worlds made in 2.0 or later will open in every version after it. Worlds from before 1.9.8 aren't converted: they stay where they are, untouched, and the list of worlds says they come from an older version.

### The road to 5.0, in order
Voxel X goes from 2.0 to 5.0 in one line, and Studio X, the workshop it is made in, gets a turn after 3.0 and after 4.0.
- **2.0.2, a bigger living world:** on the PC, farms, herds and monsters stay alive 64 blocks or more around you, with room for about 100 creatures. The DSi plays as it does now.
- **2.1, Copper Wire:** it takes the place of Spark, on one line that reaches 32 blocks, with covers in 16 colours.
- **2.1.1, shared menus and sound:** looks and sounds the same, but runs on Studio X's shared parts.
- **2.1.2 to 2.1.4, the PC's drawing:** new drawing that looks the same at first, with sharp menus and today's drawing kept as Basic for old PCs; then sun shadows, warm light and water that moves, each with its own switch; then a view of up to 512 blocks.
- **3.0 Open Water,** through 2.2 to 2.9: small spirits, water inside blocks, swimming and crawling, six ocean lands in a new world that lasts through 5.0, sea animals, wrecks and monuments, the trident, the Rebreather, the Bag, the off-hand and the Slingshot, more advancements and accessibility options, and a speed pass.
- **4.0 Far Realms,** through 3.1 to 3.8: the Molten Realm's lands, raiders and fortresses, Ashflux, which fuses two materials into one tool, strongholds, the Outer Realm and its floating islands, the Graven, the Glider, and two bosses, the Astral Colossus (or the Bone Wyrm) and the Three-Faced Lich. Far land on the PC's horizon. A try at 32 blocks on the DSi.
- **5.0 Signal,** through 4.1 to 4.7: two-player co-op, first between two PCs and then with a DSi in a PC's world, the other machines, copper building blocks, the Carpenter Bench and more ways to play.

### After 5.0
- **6.0 Long Road:** experience, enchanting with four gems and no dice, fair anvils, brewing, beacons, mineshafts.
- **7.0 Steel and Shield:** the Mace, Shield and Kunai in five materials, trial chambers, armour trims, the Quiver.
- **8.0 Market Towns:** townsfolk with fair trades paid in gold, towns, raids, the Traveling Merchant.
- **9.0 Wild Kin:** wild, penned and tamed animals, horses, foxes, bees, digs, and 31 more land animals.
- **10.0 Below and Every Season:** the Hush and its deep layer, lush, sulfur and ice caves, the Crow Garden, cherry and poplar trees.
- **Later:** Classic, flat and other kinds of world, once the new land and its places are finished.
