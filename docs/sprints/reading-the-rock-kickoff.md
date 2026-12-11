# Kickoff: Reading the Rock

## Vision

Geography drives everything, and the player's job is partly detective. Let a player learn to read the ground: a green stain on a cliff, a rust-red band, white crusts in a dry hollow, yellow near a vent, a dark seam in layered stone. A player who has watched a few worlds should be able to look at a mountain range and say "I think there is something to find in there," then watch a people find it, or not.

The mountain range that is a barrier early is meant to be a copper source later and a coal field after that (see the [README](../../README.md)). Today the simulation has salt (and a command that lays a salt hollow bare) but no geology of its own. This sprint adds a small, honest geology: deposits that follow the real terrain, signs that point to them, and a loop in which people find what the player may have guessed.

## When to start

Start after [A Richer Landscape](a-richer-landscape.md) has landed on `main`. Its rock and ground families and its "ground kind" field are the vocabulary of signs. It does not depend on the ruins or peoples sprints, but it should come after them in the order so the world is rich enough for the signs to be noticed.

## Start from the current game

Record the source commit, Windows build, seeds, saves and hardware. Read:

- `economy.h`: the goods (`kGrain`, `kLivestock`, `kFish`, `kSalt`, `kTimber`, `kFiber`, `kWild`), the off-season work for timber, fibre and salt, and where a people's needs come from.
- `culture.h` (practices; the `stone` adaptation) and `commands.h` (`RevealSalt`, the first player power that touches ground).
- The terrain, volcanic-province and climate fields (`terrain.h`, the volcanism stand-in in `atmosphere.h`), and the technical design's section on volcanic risk.
- The output of [A Richer Landscape](a-richer-landscape.md): its rock families, ground types and ground-kind field.
- [Reading the World](reading-the-world.md): the local instruments that improve with use. The player's learning should have a similar feel.
- `chronicles.h`, `history.h` and the record: how a discovery would be remembered.

**Begin with a design pass, with Connie.** Choose the smallest set of deposits the economy can actually use. Salt already exists. For each new one, name what a people does with it and which practice, trade or need consumes it; do not add a material that nothing uses. Propose the list and the signs for each before building.

## Build

- **A deterministic geology.** Derive deposits from the seed and real fields (rock kind from elevation, slope, volcanic influence, ancient seabeds and dry basins) so the same world always has the same ground. Document each deposit's rule.
- **A sign vocabulary.** Each deposit has visible signs in the landscape, built from the richer rock and ground. A sign means the same thing every time, so players can learn it.
- **Imperfect on purpose.** Signs are good evidence, not proof. Some signs mislead (a rusty stain with no ore under it), some deposits are hidden, and some places have a lot of rock and nothing worth finding. A player who looks harder gets better, as with the river gauge.
- **People find things.** Peoples discover a deposit through their own experience (travel, digging, trade, a rockfall or a river cutting a bank), at a rate their practices and contact allow. The player never marks, assigns or teaches. The discovery is remembered in the record and chronicle, and may change what a people can do and trade.
- **The player's hand stays physical.** The existing tools (rivers, terrain, weather) can expose or bury ground. If a power exposes a deposit, it does so through physical change and it can fail, as `RevealSalt` does today. Decide with Connie whether any other power should touch geology.
- **No cheat view.** Do not build a resource overlay that shows deposits. The only way to know is to read the land, or to watch a people find it. Decide whether an in-world record of "signs confirmed" is useful and, if so, make it a quiet reference and never a checklist, score or second currency.
- **Save.** A new state needs a save-version bump. Record that, and check any fixture that depends on the save version.

## Scope and boundaries

No ideology and no direct control of people. Keep the deposit set small and each deposit tied to real use. Geology must be deterministic and traceable to terrain; do not place deposits at random. Do not turn the world into a hunt for a checklist. Do not change the 1,500 km known-land reach. Keep High at or above 60 fps at the 1% low with the simulation running (see the [shared direction](README.md#shared-direction-for-future-sprints)).

## Prove it

- For a spread of seeds, a table of each deposit's actual locations against its signs: how often a sign has a deposit under it, and how often a deposit has no visible sign. These match the intended reliability.
- A scripted history in which a people finds a deposit, with the record and chronicle entry, the change in what the people can do, and the effect on trade.
- A labels-off playtest: after a short session of learning, can a new player predict which of two ranges a people will find ore in, better than chance? Record observations separately.
- A check that no overlay, tooltip or chronicle line gives away a deposit before the people find it.
- Native tests for determinism, discovery, save/reopen and a version bump; frame-time cost of the new signs.

## Handoff

Report the source commit, Windows build, seeds, saves and hardware; the deposits chosen and why; each rule and its signs; the reliability table; the discovery loop; what the player's tools can and cannot do to geology; the playtest; costs; and where faiths and Great People could later touch sacred or valued ground.
