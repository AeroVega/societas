# Living ecology: wildlife and domestication

**Date:** December 25, 2026. **Source:** `main` at `6fe3d610` (PR #117). **Branch:** `t3/living-wildlife-ecology`. **Machine:** Radeon RX 9070 XT, Windows 11, High preset. **Save version:** 61.

Before this sprint the planet's animals were three herd kinds that spread as numbers, a few birds over the houses, and herds baked into the villages' pens. Now 36 kinds of ordinary animals live on it as populations. They are there before people. They feed, breed, hunt, wander and die out whether or not anyone looks, and people hunt them, fear them, name them and, over generations, breed a few of them. Come down anywhere, and the animals that live there stand on the ground.

[Wildlife](../wildlife.md) says how it works and how to change it. This page reports what was built, checked and measured, and what is left.

## The species

All are invented. Each fills a place in nature that some animal of Earth fills, with its numbers. "Bred" means a people can, over generations, make a domestic line of it.

| Way of life | Species |
|---|---|
| Grazers and browsers | cragbuck (bred), great ox (bred), snow deer (bred, migrant), steppe runner (bred), lyrehorn (migrant), duneback (bred), crown browser, tuskbearer (tamed singly, never bred), wood hart, mast hog (bred), woolback |
| River and marsh | reed wallower, logjaw, bell frog, marsh goose (bred, migrant), stilt wader |
| Small mammals | long-eared leaper, whistler, leafhanger |
| Hunters | grey courser (bred: the dog's place), dappled stalker, brown delver, red slinker |
| Birds of land and shore | scrub fowl (bred), long strider, seed wheeler, bonecrest (scavenger), cliffwing |
| Cold blood on land | sunbasker, domeback |
| Fish and sea animals | silver runner (migrant), mud whisker, shoal silver, reef painter, arcback, tide scuttler |

Nine of them have a second, domestic model. That makes 45 models, all built by `game/assets/art/src/wildlife.py` in Blender, each with three levels of detail and its movement baked for idling, feeding, walking, running, resting, and where it applies flying, gliding or swimming.

No planet has them all. Each species arises in one place and spreads as far as it can walk, fly or swim, so lands a sea apart differ. The planet's own hard age, read from its age of life, loses some before people come.

## How it fits together

- **The numbers decide, the view shows them.** `sim/wildlife.*` keeps how many of each species live in each district of about 110 km, and steps them once a year. The view reads the published snapshot and cannot write to it.
- **Built on what was there.** The three herds of Living Resources became the wild ranges of cragbuck, great ox and snow deer. Their crops, wool, plough and sickness rules are unchanged.
- **Not everywhere alike.** By year 600 on seed 22, 153 of 613 places keep no domestic line, 225 keep one, and the 41 largest towns keep five.
- **People.** Game, fish, worn pasture and raided fields change what a district feeds, so a country rich in game holds a people that never farms. Peoples see, track and name animals in their own words, pass the words on by contact, fear, revere or keep some, and may breed a line over generations. The Chronicle tells the first of each.
- **Where the player finds it.** *What lives here* on a land page, *Animals they keep* on a place page, *Animals they know* on a people's page, *The animals* on the world's page. Each animal has a page of its own with "Go and see them", which flies to a herd. No labels were added to the land.
- **For other work.** `wildlife::services(state, group)` tells the technology web what a place's animals can do, and implies no technology. `wildlife::game_kg_km2` and `fish_kg_km2` tell the legendary beasts how much prey there is.

@@EVIDENCE@@

@@PERF@@

## Checks

@@CHECKS@@

## What changes for players

- **Old saves open.** A world from before save version 61 is given animals suited to it. Nothing claims they were seen before.
- **Histories differ from `main`'s**, because hunted and fished food now follows the animals that are there. At year 600 seed 1 has 185,000 people against 202,000 on `main`, and seed 22 has 1,099,000 against 911,000.
- **Pens are drawn empty.** The animals a place keeps graze beside it, and fowl and dogs stand among its houses. The herds that used to be part of the pens' models, the otherworldly ones included, are no longer drawn where animals are counted.

## Known limits

- Large animals are shown at 2.5 times their true density, so that a flight over good country meets some.
- Leafhangers walk on the ground. They have no place in the trees yet.
- Domestic sickness still covers the three old herds only.
- Animals are not shown in the age of life's chapters. That journey belongs to other work under way.
- In dense forest a large animal can pass through a trunk.
- The Flame puzzle on seed 1 is tighter: handing the torch on in season 34 still wins, but it is now the only one of 97 seasons tried that does. `main` has four.
@@UNSEEN@@

## Decisions left for the owner

- Are 2.5 times the true number of large animals enough, too many or too few when flying low?
- Seed 22 grows about a fifth more people by year 600, because it is rich in game. Is that welcome, or should farming give a little less to make up for it?
- Two generations at the least to a domestic line: does it read as slow enough?

## Playtest guide

1. Start a new world, or open an old one, and let a few years run.
2. Come down over open grass away from any village, then turn the wheel on past the lowest height: the lens narrows the view.
3. Open **The world**, then **The animals**. Choose one and press **Go and see them**.
4. Open a village that keeps animals and read **Animals they keep**. Go to them, and compare them with the wild ones.
5. Let several hundred years run. The Chronicle should tell of a first tame herd, a first bred line, and perhaps of a kind that is gone.
