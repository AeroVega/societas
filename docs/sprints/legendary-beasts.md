# Legendary beasts and rare wildlife

> **This page gives the secret away.** To find one yourself first, read only the [playtest guide](#playtest-guide).

**Date:** December 25, 2026. **Source:** `main` at `a984026e`. **Branch:** `t3/legendary-wildlife-simulation`. **Machine:** Ryzen 7 7800X3D, Radeon RX 9070 XT, Windows 11, High preset, 1920 × 1080.

A planet can now, very rarely, have made a giant of its own. There are eight kinds, each with one kind of country, its own body and its own way of meeting people. They live, breed and die in the simulation whether or not anyone looks. The game never announces them. A player finds one by looking closely, or hears of one because a village did.

The [bestiary](../legendary-beasts.md) has each kind's picture, ecology and reasons for its size, and explains the rules.

## See them

| | |
| --- | --- |
| ![Furrowback](../legendary-beasts/furrowback.jpg) | ![Trenchweaver](../legendary-beasts/trenchweaver.jpg) |
| ![Floewinder](../legendary-beasts/floewinder.jpg) | ![Veilwing](../legendary-beasts/veilwing.jpg) |
| ![Mirewallow](../legendary-beasts/mirewallow.jpg) | ![Salt buckler](../legendary-beasts/salt_buckler.jpg) |
| ![Gloamstrider](../legendary-beasts/gloamstrider.jpg) | ![Skerryback](../legendary-beasts/skerryback.jpg) |

**From farther off,** where a player would first notice something:

| | |
| --- | --- |
| ![A furrow across the dunes](legendary-beasts/furrowback_far.jpg) | ![A line of old breathing holes in the sea ice](legendary-beasts/floewinder_far.jpg) |
| ![An island that is not one](legendary-beasts/skerryback_far.jpg) | ![Rock in a forest clearing](legendary-beasts/cave.jpg) |

**Clips,** without sound:

| Clip | What it shows |
| --- | --- |
| [All eight, moving](legendary-beasts/eight.mp4) | Six seconds of each, where it lives |
| [From orbit to a cave](legendary-beasts/orbit-to-cave.mp4) | Default seed 7 at year 1,200. The gloamstrider is this world's own: nobody placed it |
| [From orbit to the ice](legendary-beasts/orbit-to-ice.mp4) | Default seed 40 at year 1,200. The floewinder is this world's own, and nobody there knows of it |
| [From orbit to a cold coast](legendary-beasts/orbit-to-coast.mp4) | A skerryback set down by the developer tool |

They were recorded at a fixed frame rate. They show what is drawn, not how smoothly it runs.

## Rarity

Measured with the planets a new game really makes (the default climate and grid), not with small test worlds. For each planet the natural history was drawn 400 times over.

| | 128 Earth-like planets, 51,200 histories | 64 planets with one to three presets changed, 25,600 histories |
| --- | --- | --- |
| Any legend alive when the first people arrive | **8.4%** | 9.4% |
| Any that ever lived, including those gone before people | 43.6% | 45.9% |
| Lowest and highest chance for one planet | 1.3% to 15.0% | 0% to 26.8% |

| Kind | Planets with a large enough home | Alive when people arrive | Ever lived |
| --- | --- | --- | --- |
| Furrowback | 98% | 1.14% | 4.2% |
| Trenchweaver | 100% | 1.07% | 9.9% |
| Floewinder | 76% | 1.62% | 14.5% |
| Veilwing | 98% | 1.14% | 5.7% |
| Mirewallow | 84% | 1.06% | 5.4% |
| Salt buckler | 74% | 1.03% | 2.9% |
| Gloamstrider | 61% | 0.81% | 4.0% |
| Skerryback | 63% | 0.85% | 8.1% |

So a player starts about twelve worlds for each one that holds a legend, and that world hides it somewhere on a whole planet. Seeing all eight naturally would take about 250 worlds on average. Suitable country alone says almost nothing: averaged over the kinds, 82% of planets have a home, and almost 99% of those homes are empty.

**What the seeds themselves hold** (a spoiler, for testing): of default seeds 1 to 128, ten have a living kind: 7 and 32 gloamstrider, 30 and 58 salt buckler, 40, 84 and 126 floewinder, 83 veilwing, 98 mirewallow, 99 furrowback.

**The first calibration was wrong.** It used small test worlds with a coarse climate. On the game's own planets the furrowback then lived on 5.9% of worlds and the floewinder on 0.08%. The numbers above are after calibrating again on the real planets.

### Over long times

Four of those worlds were run to year 1,200 with nothing placed and nothing else changed:

| Seed | Kind | Animals at year 0 to 1,200 | Born, died | Nearest village | What people know |
| --- | --- | --- | --- | --- | --- |
| 7 | Gloamstrider | 17 left, 28 at most | 312, 315 | 28 km | Signs from 883, seen in 933, a story abroad in 936 |
| 30 | Salt buckler | 20 left, 25 at most | 228, 231 | 4,019 km | Nothing |
| 32 | Gloamstrider | 20 left, 27 at most | 289, 294 | 14,038 km | Nothing |
| 40 | Floewinder | 14 left, 15 at most | 134, 132 | 265 km | Nothing. An earlier lineage there ended before people |

Populations hold for centuries by themselves, and three of the four were never discovered.

## What an encounter does

**In the natural world of seed 7,** the Chronicle holds two entries and nothing else:

![The Chronicle's entries about the Esen](legendary-beasts/told.jpg)

> **933. Seen near Rahau's Ford: the Esen.** Two who went into a cave near Rahau's Ford after a lost goat say the wall ahead of their torch unfolded, leg after leg, quite white, and went up into the dark without once turning to the light. *There had been signs before: 1 that people remembered.*
>
> **936. A story from the people: the Esen.** Traders bring Soska a story of the Esen, the knocking in the hill. *In Soska they laugh at it, and tell it again.*

**A trenchweaver placed 431 km from the first people** (seed 3, a small world, so that contact happens) and left alone:

| Year | What happened |
| --- | --- |
| 0 to 950 | 17 to 27 animals live in the deep. No boats go there and nobody knows |
| 995 | Three odd finds in 19 years become a story in Latha: "arms in the deep water, flat as ribbons" |
| 997 | A crew out of Yizo's Ford sees them by moonlight |
| 1016 | Three people lost on the crossing. Boats keep away, and goods go round and take longer |
| 1048 | Two more lost. Seven in all, with one loss too soon after another to be recorded. "They cross the deep water by day and in company now, and burn no lamp at night." The detour shortens |
| 1050 | 65 sea districts cost more to cross. The rest of a planet with 942 settlements and 8.5 million people goes on as before |

A mirewallow 2,657 km from the same first people was first met in 1089, when a dugout turned over and one person was lost. A salt buckler 4,755 km away and a furrowback 13,169 km away were never met in 1,100 years.

**Belief and fact stay apart.** A people that has not met its animal for 120 years calls it "only a story", while it may still be there. An animal can end with nobody noticing. Bones of a kind that died out before people are explained by whoever finds them ("They take them for the ribs of a buried boat").

## Performance

| What | Result |
| --- | --- |
| A season of the simulation, 1,906 settlements | 52.4 ms without animals, 53.8 ms with 88 animals of all eight kinds (+2.6%) |
| The same, 102 settlements | 8.73 ms, 8.92 ms (+2.2%) |
| A world with no living legend and no bones | One test a season |
| A frame close to one, with and without it | No measurable difference on land. 0.1 to 0.2 ms more at sea. See below |

| Frame time near one (median, ms) | With | Without |
| --- | --- | --- |
| Furrowback | 4.18 | 4.17 |
| Trenchweaver | 1.94 | 1.83 |
| Floewinder | 2.04 | 1.83 |
| Veilwing | 12.37 | 12.39 |
| Mirewallow | 12.95 | 12.96 |
| Salt buckler | 3.77 | 3.76 |
| Gloamstrider | 4.33 | 4.35 |
| Skerryback | 2.01 | 1.80 |

Each frame result is the mean of two passes of 400 frames, taken in turn, with the frame limit off. The slowest one frame in a hundred stayed within 1.5 ms of the same view without the animal. Each season result is the best of three runs of ten years, taken in turn. A real world has one kind, not eight. Offscreen animals cost nothing to draw, because the view asks only about the place looked at.

## Checks

| Check | Result |
| --- | --- |
| Native tests | 602 of 602, in 175 s (usually up to 140 s) with other sessions using the machine |
| Bounds-checked native tests | 268 of 268. The legend tests now belong to this set (`tools/ci.ps1`) |
| Legend tests among them | 16: rarity over a batch of worlds, unsuitable worlds, worlds where life came late, extinction before people, staying in their country, decline with their ground, towns taking it, signs before sight, routes going round, blessing and stories abroad, saves going on exactly, damaged data, gravity and air |
| Script check, smoke, opening, flow | GODOT |
| Repository checks and links | CI |

**Failures on the way:** one flow run failed twice over. The new check itself read a field that does not exist (fixed), and "the paused survey Time is identical after reopening" failed once while four long simulations used the processor. It has passed in every run since.

## Limits

- **Nothing new arises in recorded time.** Evolution takes millions of years. A living population can move, shrink or end, but no kind appears after the first people do.
- **Older saves have none.** A world saved before this change keeps its past as it was. Start a new world.
- **The ages do not show them.** During the journey through the age of life, giants of that time are not drawn.
- **The smallest look small.** The camera stops about 115 m away, so a veilwing or a gloamstrider covers a few dozen pixels.
- **They hide when time runs fast.** Above one week a second they are not drawn, because a season would pass in moments. Pause or slow down to look.
- **Fishing.** A stranded giant feeds a village and fear sends boats round. Catches themselves do not change.
- **Save versions.** This branch writes version 59. Open PR #117 writes 58, which this branch refuses in words. Merge #117 first, then remove `kUnmergedSaveVersion`.

## Playtest guide

**To be surprised:** play as usual. Look at odd marks near villages that talk about something strange, and follow stories in the Chronicle to where they are told. The animal, if there is one, is out in its own country near there, not at the marker.

**To see each kind now:**

1. Start a new Earth-like world and go through to the first people. (Or load any save made with this build.)
2. Press F7 for developer mode and open **Legendary beasts** in the Playtest panel.
3. Pick a kind, press **Put a few near here**, then **Go to the next**. If the planet has no country for that kind, nothing is placed.
4. Zoom in all the way, at one week a second or paused. Wait a minute or two: some kinds dive, dig or sit still for a while.
5. Come back at night for the gloamstrider.

**Worth judging:**

- Is about one world in twelve rare enough? `arise_per_myr` in `kRules` sets it.
- Do the words in the Chronicle give too much away, or too little?
- Does time stopping for a first sighting feel right, or should it pass in silence?
- Is each kind recognisable before you are told what it is?
