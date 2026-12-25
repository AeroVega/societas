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

## In the game

All of these come from the running game at year 600, on seeds 22 and 1, High preset. The camera's lens is narrowed in most of them, as the wheel does past the lowest height.

![28 of the species where they live](living-ecology/catalogue.jpg)

| Film | What it shows |
|---|---|
| [coming-down.mp4](living-ecology/coming-down.mp4) | from 3 km up down to a herd of lyrehorns on open savanna. The herd fades in and stays the same herd all the way: no picture differs from the last by more than 2% over its neighbours |
| [oxen.mp4](living-ecology/oxen.mp4) | great oxen walking |
| [snow-deer.mp4](living-ecology/snow-deer.mp4) | snow deer feeding on frozen ground, the unlike landscape |
| [tuskbearers.mp4](living-ecology/tuskbearers.mp4) | a family of tuskbearers on the move, seed 1 |
| [geese.mp4](living-ecology/geese.mp4) | marsh geese flying up a river |
| [arcbacks.mp4](living-ecology/arcbacks.mp4) | arcbacks breaking the surface at sea |
| [kept-colts.mp4](living-ecology/kept-colts.mp4) | domestic steppe runners in a hedged field in a town |

![Animals people keep](living-ecology/kept.jpg)

![The animals of the world, and the page of one](living-ecology/pages.jpg)

The page on the right was taken before a last mend: two villages of one people that tamed the same animal on their own each began a line of the same name. The second now joins the first.

## Performance

Matched against `main` at `6fe3d610`: the same saves, the same machine, builds taken by turns. Other work was running on the machine throughout, so differences of a few percent between runs mean nothing. Seed 22 is the crowded world and seed 1 the thin one, both at year 600.

**Simulation speed, the cost of this sprint.** Each figure is the middle of six runs of 60 years from the same `main` save, or of two runs from a new world to year 400.

| | `main`, years/s | this branch, years/s | change |
|---|---:|---:|---:|
| Seed 22, years 600 to 660 | 11.9 | 10.5 | -12% |
| Seed 1, years 600 to 660 | 26.5 | 23.4 | -12% (with 325 places against 283) |
| Seed 22, new world to year 400 | 123 | 102 | -17% |
| Seed 1, new world to year 400 | 162 | 120 | -26% |

Timers inside the code put the animals at about 2 ms a year while the world is young and about 4 ms on a mature one, nearly all of it the yearly count over the planet's districts. That is the whole difference on a young world. On a mature one it is about a third of it on seed 22 and most of it on seed 1; the rest is not explained, and may come from the different histories. Earlier unpaired timings had this branch ahead of `main`. They were taken at different times on a busy machine and are withdrawn. One change to the count was tried in the last round (passing over kinds that are not there). It gave identical results and no measurable gain, and was taken out again.

**Loading** a `main` save takes 1.3 to 1.5 s in the core against 1.0 to 1.1 s, because the animals are worked out for it once.

**Flying from high over a town down to the ground and away** (`-Stage flight`, 1920x1080, High, two runs each, milliseconds):

| | median | 95% | 99% | GPU median |
|---|---:|---:|---:|---:|
| Seed 22 `main`, first pass | 7.6, 6.7 | 29.1, 26.0 | 54.3, 43.1 | 6.7, 6.0 |
| Seed 22 this branch, first pass | 7.3, 7.5 | 31.6, 27.7 | 54.1, 49.9 | 6.6, 6.6 |
| Seed 22 `main`, second pass | 7.7, 5.8 | 24.1, 22.0 | 46.5, 38.7 | 6.8, 5.2 |
| Seed 22 this branch, second pass | 7.2, 8.4 | 25.0, 26.1 | 48.3, 51.3 | 6.6, 7.6 |
| Seed 1 `main`, first pass | 6.5, 8.3 | 11.0, 14.0 | 23.4, 29.8 | 5.6, 6.8 |
| Seed 1 this branch, first pass | 7.1, 9.3 | 12.0, 17.4 | 25.3, 34.8 | 6.2, 8.4 |
| Seed 1 `main`, second pass | 6.7, 7.4 | 10.9, 11.1 | 22.3, 25.2 | 5.8, 6.6 |
| Seed 1 this branch, second pass | 6.9, 8.3 | 10.8, 12.1 | 23.1, 29.5 | 6.1, 7.0 |

The two runs of one build differ by as much as the builds do. This branch is slower in more pairs than it is faster, so a small cost, up to about half a millisecond a frame, cannot be ruled out.

**What the animals themselves cost**, shown and hidden by turns in one run, median and 99% in milliseconds: a herd of lyrehorns 5.96 and 6.18 against 5.94 and 6.11; great oxen 5.73 and 6.03 against 5.75 and 5.93; kept steppe runners in a town 21.43 and 21.84 against 21.45 and 22.02. That is under 0.05 ms at the median.

**Memory**, the most in use during those flights: 4.8 to 5.9 GB on this branch, 4.8 to 5.4 GB on `main`. The runs of one build differ by up to 1 GB.

## Checks

Run on this branch after it took in PR #117:

- **Native tests:** all 622 pass on the final code, the 17 wildlife tests among them (189 s on a busy machine, against a usual 140 s). An earlier full run gave 614 of 615: the Steered weather expectation in `society_test.cpp` failed in a test program older than its fix.
- **Godot stages:** smoke and flow pass on the final code. Opening passed on the commit before it, which passed all of CI. Before that, flow failed several times: the site check compared places against rivers that had since moved (the check now takes both afresh), Back was pressed too few times, and "Go and see them" sometimes landed where a species lives but no herd stood. The last was a fault in the game, now mended, and mended again when filming showed it could still land over frozen water: 20 of 20 species in known land have a herd at the landing point.
- **Tests that were changed, not only added:** the Steered weather figures, the Flame puzzle's winning seasons and the flood window in `memory_test.cpp`, all because histories moved; and the saved world `near_life_level4.societas`, written again for version 61.
- **What the wildlife tests cover:** where species live on unlike worlds, a planet with no people over long spans, seasonal migration, hunters and prey, drought and a warmer or colder planet, dying out and coming back, hunting, taming over generations, kinds that never take to it, names passed between peoples, the spread of bred lines, saves, and one long jump against many short steps.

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
- The smallest birds are true to size, so a flying flock of seed wheelers is a scatter of specks even with the lens narrowed. Geese, waders and cliffwings read well.
- A narrow lens on dense forest shows treetops: wood harts, wild mast hogs, leafhangers, scrub fowl and brown delvers are there but mostly hidden.
- "Go and see them" goes only to land people know.
- Introducing animals to a new land works in the simulation and is tested, but no power of the player's does it yet.

### Not verified by eye

- **Species not seen clearly in the running game:** wood hart, wild mast hog, leafhanger, dappled stalker, brown delver, scrub fowl, sunbasker and silver runner. Only the measured heights of their poses were checked, by script, for sinking and floating.
- **A hunt.** Hunters stalk and chase in the code. No chase came up in the ten minutes of theirs waited for when filming.
- **Migration as it happens.** It is tested in the numbers and was not filmed.
- **Long play by hand.** The game was driven by scripts, not played for hours. Only the High preset on one graphics card was looked at.
- The great oxen were missing from one early picture. The capture tool had taken it before their model was read from disk; it now waits, and they are there in every picture since.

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
