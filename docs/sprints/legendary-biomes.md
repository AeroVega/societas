# Legendary biomes: the first two

**Date:** December 28, 2026. **Source:** `main` at `3954ba09` (after #133). **Branch:** `tachi/legendary-biomes-ecology`. **Machine:** Ryzen 7 7800X3D, Radeon RX 9070 XT, Windows 11, 1920 × 1080. **Brief:** the owner's plan in draft PR #135, which is not changed.

A habitable planet now has two or three places unlike anywhere else on it, and two or three kinds of giant. Nothing tells the player. This branch designs all nine biomes and builds two that contrast as strongly as possible: a forest and a desert of salt, one that takes centuries to grow and one that changes every season. **It stops here for Connie to judge before the other seven are made.**

## Playtest checklist

Read this part first. The rest gives things away.

1. Start new worlds with seeds **22**, **14**, **16** and **24**, Earth-like, and go through to the first people. Worlds saved before this version load without biomes.
2. Before you look for anything, fly round each planet as you usually would. *Did anything make you want to go closer?*
3. Let time run to about year 600 on 22 and 14, and year 1,000 on 16 and 24. Read the Record as usual. Close scenery is drawn only in country some people know, so before they get there a place can only be seen from high up.
4. When something does catch your eye, go down to the ground slowly, stop at several heights, and then walk out over its edge.
5. Look at the animals there and just outside. The wheel goes on past the lowest height to narrow the view.
6. Watch a full year at a slow speed in the drier of the two places.
7. Come back 200 years later. Seed 22 and seed 14 go different ways.
8. In Sandbox, change the rain or water over one of them and give it a century.

**Worth judging:**

- Is each place beautiful, and does it feel natural, at every height?
- Is ordinary country still most of what you see, and still good to look at beside it?
- Did you find one by yourself, too soon, too late, or not at all?
- Do the animals look as though they belong only there? Are the small ones too small to notice?
- Do the entries in the Record give too much away?
- Should people destroy a forest as quickly as they do on seed 22?
- Do two or three kinds of giant on every world still surprise you?
- Which of the seven designs would you build next, and which would you change?

---

> **From here on this page gives the secret away.**

## What is built

![From orbit into the Glasswood of seed 14](../legendary-biomes/glasswood-descent.jpg)

![Seed 24's Mirror Basin, flooded and dry](../legendary-biomes/mirror-basin-descent.jpg)

![Their own animals: paneback, needleback, slantcat, mirrorstilt, saltplough, panrunner](../legendary-biomes/endemic-animals.jpg)

| | Edge and neighbours |
| --- | --- |
| ![Glass trees among rainforest where people clear fields](../legendary-biomes/glasswood-village.jpg) | ![Ordinary forest 60 km outside, with the glass on the hills behind](../legendary-biomes/glasswood-beside.jpg) |
| ![Where the brine meets the dunes](../legendary-biomes/mirror-basin-shore.jpg) | Pictures are from saves of histories nobody played. Only the sun and the season's water were held for them. |

- **All nine** have a design, rules for their country, and a place in the draw. See the [catalogue](../legendary-biomes.md#the-nine).
- **Glasswood** and **Mirror Basin** have ground, plants or salt forms, three species each, words, and uses.
- **Heartwood** of the glass trees is a new traded good. It is cut only by peoples who chose to, keeps stores a little longer, and wears the forest down.
- **Salt** from a Mirror Basin is richer, but only in the dry season. Nobody may settle on its bed.
- **Beasts** now have two or three kinds on every habitable planet, by a separate draw.
- **Saves** are version 67. Version 66 is left for the technology web's phase 5, which is being written at the same time.

Two faults in the base game were fixed because they showed next to the new ground: mineral stains burned white with dots when seen from about 900 km, and large salt pans were drawn hilly from above.

## What the numbers say

### Emergence, on the planets a new game makes

| | 25 Earth-like (seeds 1–25) | 25 with one to three presets changed (seeds 101–125) |
| --- | --- | --- |
| Regions, drawing from all nine | 2 on 18, 3 on 7 | 2 on 10, 3 on 15 |
| The same, over 300 rolls of the dice in each set | 148 twos, 152 threes, never fewer | 149 twos, 151 threes, never fewer |
| Regions with today's two kinds only | 2 on 24, 1 on seed 9 | 2 on 24, 1 on seed 117 |
| Small, relict regions needed | 0 | 0 |
| Share of the land they cover (median, most) | 0.12%, 0.31% | 0.14%, 0.57% |
| Nearest to the first people, nine kinds (median) | 1,853 km | 1,759 km |
| Nearest, today's two kinds (median) | 2,296 km | 2,822 km |
| Kinds of beast alive | 2 on 15, 3 on 10 | 2 on 9, 3 on 16 |
| Nearest beast (median) | 5,671 km | 4,319 km |

- Seeds 9 and 117 have no ash country that suits a Glasswood. They get one region now and will get two or three when more kinds are built. Nothing was forced there.
- **The nine are not equally common.** With all of them built, Singing Hollows would be on 29 of these 50 planets and Glasswood on 2. Kinds with many homes win more often. `KindRules::weight` evens this out, and should be set when more kinds exist.
- Working out where all nine could live takes 20 to 61 ms, once, when a planet is finished.

### Impossible and edited worlds

- A mild, flat, green land without volcano, desert, closed lake or ice gets no region at all.
- A planet on which nothing lived ashore can only get the three that are salt or bare rock.
- Beasts keep their old limits: a kind that would shrink below 55% in strong gravity has none.
- A region follows changes to rain, water and land. Clearing it to the last cell ends it for good, and saves remember.

### Seven histories nobody played

A thousand years each, with today's two kinds. "Named" is the 50-year step by which a people first had a word for the place.

| Seed | Nearest | Named by | What became of it by year 1,000 |
| --- | --- | --- | --- |
| 14 | Glasswood, 762 km | 500 | Cut and cleared to 42% by year 800. Then they agreed to take no more, and 86% stands again |
| 22 | Glasswood, 1,154 km | 550 | Worked and traded from the start. 95% stood in year 800, 11% in year 1,000 |
| 16 | Mirror Basin, 1,111 km | 700 | Salt cut in the dry months, by villages on the shore |
| 2 | Mirror Basin, 1,359 km | 750 | They go round it |
| 21 | Mirror Basin, 929 km | 800 | They go round it |
| 24 | Mirror Basin, 746 km | 950 | Salt has just begun to be cut |
| 12 | Glasswood, 2,100 km | not yet | Nobody has seen it |

Every kind of beast alive at the start was still alive at the end. Under the first version of the draw, which looked for a home within 6,000 km, only two of six histories met a biome at all, one of them around year 1,550.

### Cost

GPU milliseconds a frame on High, with the biome and with ordinary land drawn in its place:

| View | Glasswood | Ordinary land there | Mirror Basin | Ordinary land there |
| --- | --- | --- | --- | --- |
| 900 km | 6.31 | 6.22 | 6.06 | 5.95 |
| 60 km | 8.27 | 7.84 | 10.53 | 10.05 |
| 5 km / inside the wood | 9.51 | 11.77 | 8.90 | 8.22 |
| On the ground | 7.80 | 10.30 | 6.28 | 6.05 |

Low takes 2.5 to 4.8 ms and Medium 6 to 10.5 ms, and both look right. The largest added cost is 0.7 ms. The Glasswood is cheaper than the forest it replaces because it is more open. No optimisation round was needed.

## Checks

Another session used the same machine throughout, so several stages are marked slow. That is not evidence either way about their speed.

- **Native tests:** all 701 pass, the timed ones among them (307 s). Two earlier full runs passed with one timing check inconclusive.
- **Checked native tests**, as CI builds them: all 296 pass.
- **Godot:** smoke and opening pass. **Flow passed in two of its last three finished runs.** The other failed one check: no village was drawn within 30 seconds of loading a save (`close up, places, scenery and terrain draw about anchors near the floating origin`), while six simulations of another session were running. The cause is not proven. See the pull request for the runs after it.
- **Hygiene check and launcher tests** pass.
- No shader errors in any capture.
- **Flash check** (WCAG 2.3.1, speeds from a day to 30 years a second): close to the ground both biomes pass at every speed. From 300 km **both views can fail, because of the weather and not the biomes**: a band of storm cloud appears, crosses or vanishes within a few frames. With the biome hidden the same views failed in 1 of 3 runs (seed 22) and 3 of 6 (seed 24); with it shown, in 2 of 4 and 4 of 9. This is in the base game, was not looked for before at these places, and needs its own fix. The flood itself cannot change by more than a tenth in a second.
- The existing flow check "an ordinary world has none" was about beasts. It now checks for two or three kinds, none of them at the first people's home.

## Known limits

- **Today's draw has only two kinds in it,** so most planets have both. The surprise of *which* will come only with more kinds.
- **A place nobody has reached is a painted view.** Trees, animals and shaped ground load only in known country, as everywhere in the game. This is why one region is drawn within reach.
- **Small animals are hard to see.** A needleback is half a metre long. The narrowed view shows it.
- **Which stance a people takes** is their hierarchy and luck. It does not yet follow their beliefs, and no war starts over a biome as such.
- **There is no sound of their own yet.** Glass that rings and a silent pan would add much.
- **Moving a region** happens cell by cell at its edge. A biome does not cross a gap or found a second region.
- One capture run hung on quitting and had to be closed. Not explained ([working notes](../working-notes.md)).

## Hand-off to other branches

- **Technology web, phase 5.** This branch does not touch `technology.toml` or its tools. The interfaces to build on are listed under [For other systems](../legendary-biomes.md#for-other-systems). Expect small conflicts in `simulation.h` (the version comment and number), `society.cpp` (`save_appendix`: 66 is written before 67) and `economy.h` (the list of goods: `kGlasswood` is 19).
- **Terrain performance.** One line in `terrain_relief.gdshaderinc` draws salt pans level, one in `region_body.gdshaderinc` calls `paint_wonder` and one fades mineral stains. `carved.cpp` is unchanged.
- **Interface.** No screens were changed.

## Work it again

```powershell
build/sim_tests.exe "-tc=wonders:*"                            # rules
$env:WONDERS_FROM=1; $env:WONDERS_COUNT=5; $env:WONDERS_LEVEL=-1
build/sim_tests.exe "-tc=wonders: survey*" --no-skip           # emergence on real planets
$env:WONDERS_SEED=22; $env:WONDERS_YEARS=1000; $env:WONDERS_OUT="build/w22.societas"
build/sim_tests.exe "-tc=wonders: a history left*" --no-skip   # a history, saved when a people first names one
```

A view for `tools/settlement-shots.ps1` can say `"wonder": "glasswood"`, with `held`, `nth`, `beside` (km outside), `village`, `flood` and `plain` (the same ground without it).
