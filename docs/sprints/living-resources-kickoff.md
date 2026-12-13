# Kickoff: Living Resources

Part of [the next level](the-next-level.md), Agency track, assignment 11. Playtest findings 4 and 13.

## Vision

*Guns, Germs, and Steel* turns on which wild plants and animals a land happened to have, and how easily they could spread along a continent. In Societas, the wild ancestors of crops and of animals that can be herded live in particular places, decided by the planet's history. Peoples who have them can farm and herd sooner; peoples who lack them must wait for them to arrive along routes and across latitudes, or live another way. The player, a god of the physical world, can let a wild grass seed across a strait or a herd wander over a land bridge, and watch history change.

## When to start

After [Powers That Grow](powers-that-grow-kickoff.md) has landed. This is the largest design addition in the plan; confirm the direction with Connie before building.

## Start from the current game

- `people.h`: food from the land (`kForageDensity`, `kFieldDensity`, `kFloodplainDensity`, `kGrainNeedMm`), `Way` (foraging, farming, herding), when a group first sows (`first_crop`).
- `economy.h`: the goods, including `kGrain`, `kLivestock` and `kWild`.
- `peoples.cpp`: ways of life from the land (river farmers, rain-fed farmers, herders, fishers, hunters).
- `culture.h`: practices spread by need and contact.
- `eon.h`: the eons' milestones (`MilestoneKind`: first life, oxygen, life ashore, tool users) and life's spread, where the species and its inheritance are decided.
- The biomes and climate in `climate/`.
- Jared Diamond's argument and its critics; record the facts and every bend, as the design notes require.

## Build

- **Wild ancestors on the map.** A small set of domesticable plants and animals, each with a climate range and a native area decided deterministically at the commit from the planet's biomes and history. Some lands get many, some few.
- **Domestication from what is there.** Farming and herding begin where the ancestors live and the people's needs push them, and the kind of crop or herd sets yields and the field look.
- **Spread along routes and latitudes.** Crops and herds travel with migrants and along trade routes, more easily along the same climate (east–west on Earth) than across it.
- **A power to let them spread.** Using [Powers That Grow](powers-that-grow-kickoff.md)'s rules, the player can let a wild plant or herd cross a barrier into new land, at a mana cost, physically (seed on the wind or a current, a herd over a land bridge or ice), with a preview and a record.
- **Visible.** Which crops and herds a people has shows in its fields and pastures (coordinate with [Fields That Fit the Land](fields-that-fit-the-land-kickoff.md)) and in a map view.
- **Saves**: a version bump.

## Left to you

- The species set: how many, which roles (cereal, tuber, rice-like, fibre, draught animal, milk and wool), and how alien they may look on a strange planet (see `otherworld.gd`).
- How native areas are decided: from biomes alone, or from the eons, which would let [A Genesis Worth Playing](a-genesis-worth-playing-kickoff.md) let the player shape them.
- How much the ancestors change the food model, and how to keep existing worlds playable.
- How the spread power is priced and limited so it stays a rare, meaningful choice.
- Whether disease should later ride along with herds, as in the book.

## Decisions for Connie

- Whether this mechanic belongs in the game at all, and whether the player may spread species. Assume yes for both, built so it can be reshaped.

## Scope and boundaries

Wild ancestors, domestication, spread and the one power. No direct teaching of farming; people adopt what they can use. Keep it deterministic and explainable.

## Prove it

- Two worlds, one rich and one poor in ancestors, run to year 1500: when farming and herding began and how far they spread. A third run where the player spreads one crop across a barrier, and what changed.
- A map view of where each species lives and is farmed.
- Native tests for native areas, domestication, spread, the power and save.
- Simulated years per second on the planetwide save.

## Handoff

The species set and its facts, how native areas and spread work, the power, the changes to food and ways of life, the runs, costs, and what the genesis and fields sprints should build on.
