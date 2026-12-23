# Voxel X 0.9.6

This game was called OstieCraft up to 0.2.

A block-building game by Ostie Works. It runs the same world code on Windows and on Nintendo DSi. The DSi is the target; an original DS may not have enough memory.
Home screen: **Play** (New World, My Worlds, Import Save), **Settings** and **Check replay**.

## Run it
- **Windows:** put `Voxel-X.exe` in any folder and run it. Worlds are saved in a `saves` folder next to it.
  Keys: WASD move, mouse look, hold left click to dig, right click place or use, 1-9 or wheel pick a slot,
  Space jump, Shift sink, F fly (creative), E items and crafting, hold C to zoom, Esc pause, F11 fullscreen.
- **DSi:** copy `Voxel-X.nds` to the SD card and start it from a homebrew launcher
  (TWiLight Menu++, a flashcart menu...). Worlds live in `voxel-x/saves` on the card.
  D-pad move, A jump, B sink, hold R to dig, L place or use, X/Y pick a slot, Start pause, Select fly (creative),
  stylus drag looks around, tap the hotbar to choose a slot, the Items button opens your inventory,
  the Zoom button zooms in until you tap it again, and a tap on the map makes it bigger or hides it.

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

## More of Beta's world (0.5.1)
- **New blocks in new worlds:** birch trees in forests, spruce trees in snowy land and mountains, sugar cane beside water,
  pumpkins, brown and red mushrooms in caves, clay under shallow water, lapis ore (below y 32, stone pickaxe or better),
  redstone ore (below y 16, iron pickaxe or better), and a thin layer of snow on snowy ground. Birch and spruce logs make planks.
  Sugar cane needs water next to the block it stands on; mushrooms need a solid block under them.
- **Water and lava run toward the nearest drop** within 4 blocks instead of spreading evenly.
- Worlds made by 0.5 keep their 0.5 terrain; the new blocks appear in worlds made with 0.5.1 (Terrain: Biomes).
- Recording a replay on a world that already has edits now warns that it may not replay.
- The FPS line shows lost lighting updates and lost quads when the DSi runs out of room for them.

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

## Redstone and the Nether (0.7)
- **Torches** light the dark. **Redstone torches**, **wire** (from redstone ore), **levers**, **buttons**, **pressure plates**,
  **repeaters** (use one to set its delay) and **pistons** and **sticky pistons** work much as in Beta: wire loses power along
  its length, a redstone torch goes out when its block is powered, pistons push up to 12 blocks, and powered doors open.
- **The Nether:** build an obsidian frame 4 wide and 5 tall, light it with **flint and steel**, and stand in it for 4 seconds.
  One block there is eight back home. Netherrack caves, a lava sea, soul sand, gravel and glowstone, with **ghasts** that
  shoot fireballs and **zombie pigmen** that leave you alone until you hit one.
- The recipe list now shows every recipe, and long recipes take two lines.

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

## Small fixes (0.7.2)
- Torches on a wall lean out from it instead of showing as a plain cross.
- Redstone wire joins up with the wire and redstone parts beside it: a line runs straight, a corner turns.
- Hit a ghast's fireball to send it back the way you look; it hits hard and bursts where it lands.
- Water poured in the Nether dries up at once (the bucket comes back empty), and ice broken there leaves no water.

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

## Speed and settings (0.7.4)
- Walking away from ground you changed no longer pauses the game to save. The changes wait in memory and go to disk with the next save (every minute, when you pause, or when you leave).
- New ground loads faster: building the terrain takes about half the time it did, and lighting and drawing a new chunk less too. The world itself is unchanged.
- With "FPS and frame time" on, the corner shows frames per second, the average frame time in milliseconds, and the slowest frame of the last second (a hitch shows there even when the average looks fine).
- A fuller Settings screen, in pages. Both builds: look speed, invert Y, view distance, brightness (moody, normal, bright), show hand, FPS and frame time. PC also: field of view (50 to 110), full screen (F11 still works) and vsync. The DSi keeps a 70 field of view, since a wider view has more to draw.

## A visual pass (0.9.6)

- **Sky:** a sun that rises in the east and a moon opposite it, stars at night, a warm band low in the sky at sunrise and sunset, and clouds drifting east. Rain greys the sky and hides the sun, moon and stars. None of it shows in the Nether or underground. The PC has a full colour dome and a Clouds setting (Off, Flat or 3D, in the World tab); the DSi draws the horizon colour, the sunrise band, a few flat clouds and 24 stars.
- **Biome colours:** grass, tall grass, ferns and oak leaves take their biome's colour, blended across borders. Classic worlds and the Nether use one colour. Birch and spruce leaves keep their own.
- **Digging cracks:** 10 crack stages grow on the block you dig. The DSi also keeps its digging bar.
- **Particles:** bits in the block's colours when you dig and break, smoke from torches, fire, furnaces, spawners, lit TNT, fireballs and explosions, splashes, lava sparks, portal and redstone specks. The PC has a Particles setting (All, Fewer or Off, in the World tab); the DSi shows up to 36.
- **Creature shadows:** a soft round shadow under creatures and dropped items, fainter the higher they are. The DSi draws the 6 nearest.
- **Textures and icons:** every block texture and item icon is redrawn in code, all original: ores, stone, cobble, sand, gravel, water, lava, metal and gem blocks, wool, wood, doors (the oak door wore the sponge texture before), bed, cake and the rest. Tools have five clear shapes, and coal and charcoal now look different.
- **DSi fixes from the BlocksDS 2.0.2 audit:** the game's clock no longer wraps after about 20 hours of play, texture, screen and sound setup are checked instead of failing silently, a bad texture number is caught, the DSi build file shows the real version, and GitHub builds use a fixed BlocksDS release.
- Nothing here changes the world, saves or replays.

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
- **Achievements:** Beta's 16, from Taking Inventory to On A Rail, each after the one before it. Pause > Achievements shows them; a toast shows each new one. They aren't earned in creative.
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

## Import Save
Pick a world folder (one containing `world.meta`, `level.oww` and `r.*.orr` files). Its world files are copied into My Worlds.
On the DSi it browses the SD card; on Windows it browses drives, and you can also drag a folder onto the window.
This reads this game's own worlds only, not Minecraft worlds. A world made on one machine opens on the other.

## Build
- `make test` runs the ow-core, core and app tests (needs gcc).
- `make -C ow-core` builds and tests ow-core on its own.
- `make windows` needs `x86_64-w64-mingw32-gcc`.
- `make -f Makefile.ds BLOCKSDS=/path/to/blocksds` needs BlocksDS (see the Makefile header).
- Settings > Parity check prints two hashes: the terrain/physics check (`9D79E90B`, new in 0.7.3 with Beta-style walking) and the new simulation check (`sim BC917A5F`, new in 0.7.3 and changed in 0.8 when blocks were added). Both must be identical on every machine; if either differs, the machines no longer agree. (The `sim` value has been verified on PC only, not yet on DSi.)
- Pause > Settings > "Record replay" writes `replay.orp` into the world folder (valid for replay only if started on a world with no earlier edits; it warns if the world has some).

## ow-core
`ow-core/` holds the engine pieces that are not about blocks, shared with the other Ostie Works X games:
fixed-point math and the sine table, CRC-32, little-endian bytes, the memory arena, crash-safe record logs
and replay files, plus the Windows and DS layers. It has its own tests and builds without anything from Voxel-X.
Its main copy lives in the Studio-X repo; this folder is a pinned copy (see `ow-core/PINNED`). Don't edit it here:
change it in Studio-X, then run `tools/sync-ow-core.sh /path/to/Studio-X` and `make test`. See `ow-core/README.md`.

See `docs/Voxel-X_Project_Guide.md` for the full status, plan and known problems.

## Not in yet
Villages and other structures (after 1.0). Torches never burn out, as in Beta.
At most 1,024 chests, furnaces and signs per world (0.8.3; it was 64).
View distance on the DSi is short: a round 32 blocks that fades into the sky (Settings > Video > View can set 24, which draws about half as much; it applies when a world is opened). On the DSi, grass, flowers, cane and mushrooms are only drawn within about 20 blocks.
