# Conversion trials (1.9)

> **Record only.** Since 2026-12-30 old worlds aren't converted, so 2.0 has no conversion to practice for. The tools still work.

Practice for the 2.0 conversion: a small world made by each released version from 1.0 to 1.8, then opened and saved by this one.

- `maker.c` builds against any version from 1.0 on and makes a world as a player might leave it: a house with a door, a bed, chests with things in, a furnace, a sign, a painting, rails, Spark dust and a torch, a lamp, water, lava, a portal, three animals, and blocks and a chest at the very bottom.
- `dump.c` writes what a world holds within 20 blocks of the start as text: every block up to 127 by name, every chest slot and sign by item name (item numbers moved in 1.4), the creatures and the spawn point. With `save` it first saves the world with the version it was built against.
- `trial.sh <repo> <work dir>` makes a world with each version, dumps it with that version, saves it with this one, dumps it again, opens it once more, and compares the three.
- `cut.py <work dir>` cuts the power (kills the program) at 200 random moments while this version opens and saves the 1.0 world, and checks the world opens as it was each time.

1.9 (2026-12-26): all nine versions came out the same, and all 200 cuts opened as before.
