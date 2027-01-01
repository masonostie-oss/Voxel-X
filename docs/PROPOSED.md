# Proposed updates

Design changes for Voxel X after the Beta 1.7.3 target. **P1, P2, P3 and P5 are built** (P5 in 1.1, the rest in 1.8). P4 waits for 3.5, on the way to 4.0, and P6 for 9.0. Co-op sleep is in the rules since 2.0.1 and is used once somebody can join, in 4.1, on the way to 5.0.
Each item says what was agreed, where it stands, and what is still open. What is planned for every version is in the change log.

Status words: **Proposed** (direction agreed, details open), **Open** (a question to settle), **Parked** (not adopted).

## Decided

Mason settled these on Dec 24, 2026. P5 was built in 1.1 and P1, P2 and P3 in 1.8.

- **P1 Campfire spawn.** Using a campfire shows "Spawn point set!". The spawn is each player's own, so many people can use the same campfire. Beds still set spawn too (this replaces the first idea, where beds stopped doing so). Campfires stay lit in rain; only water flowing over one puts it out. Ordinary fire keeps behaving as it does now.
- **P2 Beds and the ambush.** The first right-click on a bed says "Spawn point set!" if it wasn't already, and if the bed is outside at night it also warns of the risk of an enemy encounter. Right-clicking again tries to sleep, with a 1 in 10 chance of an attack; the first hit that gets you out of bed does only half a heart. Sleeping needs shelter and some light; creatures being nearby outside does not stop it.
- **P3 Nights.** Nights keep their normal length. Sleeping takes about 5 seconds in bed, then it is morning. Furnaces, crops and ageing catch up by the time that passed.
- **Co-op sleep.** The 5 seconds start once every player is in bed (in the rules since 2.0.1).
- **P5 Sprint and hunger (1.1).** No new meter: sprinting costs a little more food, 8 tiredness a tick (it was 7; walking is 2), about one point of food every 6 seconds of sprinting. The number is `SPRINT_TIRED` in `core/core.h`.

Settled since, on Dec 25: the newest bed or campfire you used wins; a campfire put out by water keeps your spawn until the block is broken; the wake-up hit can never kill.

## Where each proposal stands

| # | System | Before | Status | Still open |
|---|---|---|---|---|
| P1 | **Spawn point** | A bed sets where you return after dying | **Built in 1.8**: campfires and beds both set spawn, and the newest one used wins | None |
| P2 | **Beds and night risk** | A bed skips the night when no monsters are near | **Built in 1.8**: shelter and some light to sleep; outside at night, a 1 in 10 Vampire ambush, whose first hit can't kill | None (beds in the other realms: edge case 2) |
| P3 | **Nights** | Sleeping jumps the clock to morning | **Built in 1.8**: normal-length nights, about 5 seconds of sleep, furnaces and crops catch up | None |
| P4 | **End flyers** (Minecraft's Phantom) | None | **Decided direction**, 3.5, for 4.0: Drift Shades live in the Outer Realm (our name for the End), neutral, in groups of about three, and swoop only if attacked | Spawn rate; whether their membranes keep a use |
| P5 | **Hunger and sprinting** | Sprinting costs 8 tiredness a tick (1.1) | **Built in 1.1** | A recovery icon, if wanted |
| P6 | **Animal tiers** | Animals spawn on grass and wander; wolves can be tamed | **Planned**, 9.0: wild, penned and tamed | Pen size cap (about 256 to 400 blocks); natural pits or fences only; a grace period when a fence breaks |

## Edge cases

Settled since this list was written: 1 is built in 1.8 as suggested, and 3 is decided (Dec 30: no respawn anchor, campfires set your spawn in every realm).

1. **The wake-up hit.** It can never be the one that kills you. Built in 1.8.
2. **Beds in the Ashlands and End.** Decided December 30: they don't explode anywhere; they set your spawn and let you sleep in every realm. Built in 1.9.8.
3. **A soul campfire versus Minecraft's respawn anchor.** Decided December 30: no respawn anchor; campfires set your spawn in every realm.
4. **A campfire that goes out.** Decided: only flowing water puts it out; rain never does. Your spawn stays until the block is broken. Built in 1.8.
5. **Catching up overnight.** Built in 1.8: furnaces, crops and ageing catch up by the time that passed; redstone and creatures are not sped up.
6. **Sprint feel.** Settled for now in 1.1 by a slightly higher cost, with no lockout.
7. **Co-op sleep.** Decided: the night skips once every player is in bed. In the rules since 2.0.1.

## Engine notes (P4 and P6 are still to build; the rest is a record)

- Everything stays in the integer `core/`. Any gameplay change here moves the pinned `sim digest` and save contents, so each one lands with a new digest and a save-version note, in its own commit.
- P1 and P2 touch `home_sleep`, `bed_x/bed_y/bed_z` in `Sim`, and the death-respawn code in `core/sim*.c`. A new spawn block needs a new block name in the 16-bit block-state table.
- P3 needs a split between "world time" and "tick work". Furnace, crop and ageing logic should take an elapsed-ticks argument.
- P4 and P6 need new mob kinds or mob flags (`MF_*`) and a pen-detection pass; pens should be found by flood-fill with a hard size cap, run rarely, never every tick (the DSi budget).
- P5 is mostly HUD plus a small change to `tired` accounting. It should be the cheapest of the six.
- Build order: P5 (1.1, built), P1, P2 and P3 (1.8, built), P4 (3.5, for 4.0), P6 (9.0).

## Parked

Mason's Dec 24 "fix, don't copy" list put the anvil rules back on the plan (a flat repair cost with no cap, and anvils that never break, in 6.0). In 4.0 the Glider does the job of elytra. Fireworks are out: the Wind Sprite's gust gives the Glider its boost (Dec 30).

Not adopted, and not on the list unless asked for: villager trading halls, inventory slot expansion, minecart cost and speed, escalating siege and weather threats on bases.
