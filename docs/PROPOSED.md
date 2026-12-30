# Proposed updates

Design changes we are considering for Voxel X after the Beta 1.7.3 target. **Nothing here is built yet**, apart from the 1.1 sprint cost.
Each item says what the game does today, what is proposed, and what is still open.
When something is decided it moves to "Decided" and into the roadmap in the project guide.

Status words: **Proposed** (direction agreed, details open), **Open** (a question to settle), **Parked** (not adopted).

## Decided

Mason settled these on Dec 24, 2026. They are planned, not built: the plan has P1, P2 and P3 in 1.8, P5 in 1.1, P4 in 4.0 and P6 in 9.0.

- **P1 Campfire spawn.** Using a campfire shows "Spawn point set!". The spawn is each player's own, so many people can use the same campfire. Beds still set spawn too (this replaces the first idea, where beds stopped doing so). Campfires stay lit in rain; only water flowing over one puts it out. Ordinary fire keeps behaving as it does now.
- **P2 Beds and the ambush.** The first right-click on a bed says "Spawn point set!" if it wasn't already, and if the bed is outside at night it also warns of the risk of an enemy encounter. Right-clicking again tries to sleep, with a 1 in 10 chance of an attack; the first hit that gets you out of bed does only half a heart. Sleeping needs shelter and some light; creatures being nearby outside does not stop it.
- **P3 Nights.** Nights keep their normal length. Sleeping takes about 5 seconds in bed, then it is morning. Furnaces, crops and ageing catch up by the time that passed.
- **Co-op sleep.** The 5 seconds start once every player is in bed.
- **P5 Sprint and hunger (1.1).** No new meter: sprinting costs a little more food, 8 tiredness a tick (it was 7; walking is 2), about one point of food every 6 seconds of sprinting. The number is `SPRINT_TIRED` in `core/core.h`.

Still open: whether the newest spawn point used wins; whether a campfire put out by water keeps your spawn until the block is broken; whether the wake-up hit can ever kill (suggested: never).

## Where each proposal stands

| # | System | Today (1.1) | Status | Still open |
|---|---|---|---|---|
| P1 | **Spawn point** | A bed sets where you return after dying | **Decided** (above), planned for 1.8: campfires and beds both set spawn | Whether the newest spawn used wins; whether a campfire put out by water keeps your spawn until it is broken |
| P2 | **Beds and night risk** | A bed skips the night when no monsters are near | **Decided** (above), 1.8: shelter and some light to sleep; outside at night, a 1 in 10 Vampire ambush | Whether the wake-up hit can ever kill (suggested: never); bed explosions in the Ashlands and End |
| P3 | **Nights** | Sleeping jumps the clock to morning | **Decided** (above), 1.8: normal-length nights, about 5 seconds of sleep, furnaces and crops catch up | None |
| P4 | **End flyers** (Minecraft's Phantom) | None | **Decided direction**, 4.0: they live in the End, neutral, in groups of about three, swoop only if attacked | Their name (the plan doc says End Shade, since Phantom is Minecraft's name); spawn rate; whether their membranes keep a use |
| P5 | **Hunger and sprinting** | Sprinting costs 8 tiredness a tick (1.1) | **Built in 1.1** | A recovery icon, if wanted |
| P6 | **Animal tiers** | Animals spawn on grass and wander; wolves can be tamed | **Planned**, 9.0: wild, penned and tamed | Pen size cap (about 256 to 400 blocks); natural pits or fences only; a grace period when a fence breaks |

## Edge cases

1. **The wake-up hit.** *(suggested)* it can never be the one that kills you. Open.
2. **Beds in the Ashlands and End.** Decided December 30: they don't explode anywhere; they set your spawn and let you sleep in every realm. Built in 1.9.8.
3. **A soul campfire versus Minecraft's respawn anchor.** Open, for 4.0.
4. **A campfire that goes out.** Decided: only flowing water puts it out; rain never does. Open: whether your spawn stays until the block is broken.
5. **Catching up overnight.** Decided: furnaces, crops and ageing catch up by the time that passed; redstone and creatures are not sped up.
6. **Sprint feel.** Settled for now in 1.1 by a slightly higher cost, with no lockout.
7. **Co-op sleep.** Decided: the night skips once every player is in bed.

## Engine notes (for when we build these)

- Everything stays in the integer `core/`. Any gameplay change here moves the pinned `sim digest` and save contents, so each one lands with a new digest and a save-version note, in its own commit.
- P1 and P2 touch `home_sleep`, `bed_x/bed_y/bed_z` in `Sim`, and the death-respawn code in `core/sim*.c`. A new spawn block needs a new block name in the 16-bit block-state table.
- P3 needs a split between "world time" and "tick work". Furnace, crop and ageing logic should take an elapsed-ticks argument.
- P4 and P6 need new mob kinds or mob flags (`MF_*`) and a pen-detection pass; pens should be found by flood-fill with a hard size cap, run rarely, never every tick (the DSi budget).
- P5 is mostly HUD plus a small change to `tired` accounting. It should be the cheapest of the six.
- Build order in the plan: P5 (1.1, built), P1, P2 and P3 (1.8), P4 (4.0), P6 (9.0).

## Parked

Mason's Dec 24 "fix, don't copy" list put the anvil rules back on the plan (a flat repair cost with no cap, and anvils that never break, in 6.0), and elytra and fireworks are part of 4.0 for parity.

Not adopted, and not on the list unless asked for: villager trading halls, inventory slot expansion, minecart cost and speed, escalating siege and weather threats on bases.
