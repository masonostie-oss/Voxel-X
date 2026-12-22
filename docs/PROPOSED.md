# Proposed updates

Design changes we are considering for Voxel X after the Beta 1.7.3 target. **Nothing here is built yet.**
Each item says what the game does today, what is proposed, and what is still open.
When something is decided it moves to "Decided" and into the roadmap in the project guide.

Status words: **Proposed** (direction agreed, details open), **Open** (a question to settle), **Parked** (not adopted).

## Decided

Nothing yet. This page starts as the first draft of the list.

## Proposed

| # | System | Today (0.9.5) | Proposed direction | Still open |
|---|---|---|---|---|
| P1 | **Spawn point** | A bed sets where you return after dying; if it is gone or walled in you go to world spawn | A campfire (or a new dedicated block) sets spawn, so beds no longer reset it | Campfire or new block; does rain put out an ordinary campfire; does a Soul Campfire cover the Nether |
| P2 | **Beds and night risk** | A bed skips the night when no monsters are near. Beds explode in the Nether | Beds are craftable and placeable anywhere. Sleeping outside a closed room rolls for a mob ambush whose first hit does half a heart | What counts as a closed room; are creepers excluded from the roll; do beds still explode in the Nether and End |
| P3 | **Overnight fast-forward** | Sleeping jumps the clock to morning | Time runs forward through the night instead of being cut, so a safe bedroom pays off in overnight smelting | Full tick speed or timers only for furnaces, crops and ageing |
| P4 | **Phantoms** | None | Not an Overworld insomnia punishment. They live in the End, neutral, in groups of about three, and swoop only if attacked | Spawn rate in the outer End; do Phantom Membranes keep their role |
| P5 | **Hunger and sprinting** | Hunger bar, health regrows while it is nearly full, sprinting spends food through `tired` | Keep the loop. Add a short (about 1 second) sprint-recovery icon beside the cooldown, and about half a shank per full sprint burst | Show saturation (for example a gold outline); slower regen tuning; does sprint-jumping cost extra |
| P6 | **Animal tiers** | Pigs, cows, sheep and chickens spawn on grass in daylight and wander. Wolves can be tamed | Three tiers: Wild, Captured (including fenced pens) and Tamed, so roaming herds keep coming back instead of stalling at world-gen and spawn-chunk caps | Pen size cap (about 256 to 400 blocks); player-placed fences only or natural pits too; grace period when a fence is broken |

## Edge cases to settle first

These come from reading the proposals against each other. Suggested answers are marked *(suggest)* and are not decisions.

1. **Half-heart ambush at half a heart.** A capped hit can still kill a player who goes to sleep on half a heart, which is worst in Hardcore. *(suggest)* the wake-up hit can never be lethal, and creepers are left out of the roll.
2. **Beds in the Nether and End.** The proposal moves spawn onto campfires, but does not say whether bed explosions stay. *(suggest)* keep them as a hazard for anyone who tries, since they no longer matter for spawn.
3. **Respawn Anchor versus Soul Campfire.** Decide whether the Soul Campfire replaces the Respawn Anchor or both exist.
4. **A campfire that goes out.** Rain or a misclick must not silently clear your spawn mid-expedition. *(suggest)* spawn stays set while the block exists; only breaking it clears it, and an unlit one still works.
5. **Fast-forward cost.** *(suggest)* run furnaces, crops and block ageing by elapsed time, not by ticking every loaded chunk at high speed, so redstone clocks, mob farms and AI do not spike or become exploits.
6. **Sprint recovery feel.** Does running dry lock you to walking speed for the second? Does the half shank drain gradually across the burst, so short hops are not taxed?
7. **Multiplayer sleep.** Sleeping together speeds time up in proportion. A player who is ambushed wakes alone, or halts the skip.

## Engine notes (for when we build these)

- Everything stays in the integer `core/`. Any gameplay change here moves the pinned `sim digest` and save contents, so each one lands with a new digest and a save-version note, in its own commit.
- P1 and P2 touch `home_sleep`, `bed_x/bed_y/bed_z` in `Sim`, and the death-respawn code in `core/sim*.c`. A new spawn block needs a new block name in the 16-bit block-state table.
- P3 needs a split between "world time" and "tick work". Furnace, crop and ageing logic should take an elapsed-ticks argument.
- P4 and P6 need new mob kinds or mob flags (`MF_*`) and a pen-detection pass; pens should be found by flood-fill with a hard size cap, run rarely, never every tick (the DSi budget).
- P5 is mostly HUD plus a small change to `tired` accounting. It should be the cheapest of the six.
- Suggested build order: P5, P1, P2, P3, P6, P4.

## Parked

Not adopted, and not on the list unless asked for: Elytra and fireworks, villager trading halls, enchanting and anvil "Too Expensive" caps, inventory slot expansion, minecart cost and speed, escalating siege and weather threats on bases.
