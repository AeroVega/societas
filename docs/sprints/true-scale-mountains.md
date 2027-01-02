# Mountains at their true height, and rivers that run down

January 1, 2027. Follows [Land, towns and roads that fit together](terrain-believability.md) (PR 178), which drew the land close up at its true height and found two things missing: the mountains were too gentle, and some 830 river courses on three worlds still climbed. Connie asked for both, with the 1 to 1 scale kept as a hard rule.

**The scale is untouched.** `RegionView.EXAGGERATION` and `buildable::kCloseRelief` are still 1. What changed is the shape of high ground and the way its rivers are laid and painted.

## Mountains

At true scale the land above 3,000 m had a typical slope of 2%. The simulation's cells are 28 km across, so they hold the height of a range but not its ridges. `DrawnLand` now adds those.

| What | How |
|---|---|
| **Where** | From 700 m above the sea, in full from 2,700 m, and more where neighbouring cells differ in height, which is where the land was pushed up. None below 700 m, within 2 km of the sea or beside a lake |
| **Ridges and valleys** | The eroded surface the game already ships (`worn_land.bin`), laid at the size of real ranges: massifs several hundred metres to over a kilometre high, spurs on their sides, crags on the steep parts of those |
| **Valley floors** | Filled level at the country's own height, narrow lower down and broad from about 3,000 m, where ice would have been. The rivers, lakes and towns are there, so they stay where they were |
| **Rock** | Granite and basalt stand up to 15% higher and break sharper, limestone is softer: the same rock provinces the land is already coloured by |
| **Paint** | Bare rock, scree and snow follow the real steepness. Snow lies in the gullies and slides off the faces. Detail finer than the mesh is lit, not only coloured |
| **Snow line** | Close up, snow used to cover anything that stood a few hundred metres above its surroundings, even in warm country, a rule made for land 12 times too tall. From further off the same ground was bare. Both now ask how cold it is at that height |

Light, haze and sky were looked at and left alone. With real slopes the sun already models the ridges, and distant ranges already fade into the air.

| Typical slope over 200 m (steepest twentieth) | Seed 7 | Seed 3 | Seed 9 |
|---|---|---|---|
| Lowland, 0 to 500 m | 0.1% (0.8%) | 0.1% (0.8%) | 0.1% (0.8%) |
| 500 to 1,500 m | 0.4% (3%) | 0.5% (3%) | 0.5% (3%) |
| 1,500 to 3,000 m | 3.2% (20%) | 3.3% (21%) | 3.0% (16%) |
| Above 3,000 m, before | 2.0% (7%) | 1.6% (9%) | 1.5% (7%) |
| Above 3,000 m, now | 7.0% (53%) | 7.8% (52%) | 6.2% (42%) |

The middle figure counts valley floors and high plains as well, so it stays modest; the steep sides of the mountains stand at about 20 to 50%.

[Alpine range on seed 7, close](true-scale-mountains/alps7-near.jpg) and [from further off](true-scale-mountains/alps7-far.jpg) · [Seed 3, close](true-scale-mountains/alps3-near.jpg) and [from further off](true-scale-mountains/alps3-far.jpg) · [Seed 9, close](true-scale-mountains/alps9-near.jpg) and [from further off](true-scale-mountains/alps9-far.jpg) · [Villages](true-scale-mountains/villages.jpg) · [Ports](true-scale-mountains/ports.jpg) · [Ordinary lowland](true-scale-mountains/lowland.jpg)

## Rivers

| Courses that climb more than 3 m as drawn | Before PR 178 | PR 178 | Now |
|---|---|---|---|
| Seed 7 (36,744 courses) | 3,189 | 217 | **7**, worst 41 m |
| Seed 3 (41,739) | 4,186 | 303 | **5**, worst 27 m |
| Seed 9 (39,690) | 3,879 | 308 | **7**, worst 47 m |

PR 178's report blamed rivers drawn through water that was not theirs. That was the smaller part. **Most of the climbs were waterfalls.** The land's rule that a channel's floor follows its river was switched off for 3 km each side of a waterfall, and the ground there rose back over the bed. It now holds everywhere, less the drop of the fall.

The rest:

- A course goes round a lake or bay that is not its own, if there is dry ground within about 12 km.
- Where there is no way round, it enters and leaves the lake at the lake's level.
- A waterfall is never higher than the river has to fall. One that would be under 6 m is not drawn.
- The point where rivers meet in a district is never in standing water.
- A lake that lies lower than the next one downstream sends no river uphill to it; its water is taken to go underground, as others already were.

**The 19 that are left are not fixed.** Seven cross a sea inlet with no dry way round. In the other twelve, mostly, two rivers run side by side closer than the width of their beds, and one takes the other's floor for a few hundred metres. Mending them means moving one river for another, which is a change to how whole river systems are laid out.

## The same surveys

Level 8, the same three saves as PR 178, harbours visited in the running game.

| | Seed 7, year 400 | Seed 3, year 400 | Seed 9, year 200 |
|---|---|---|---|
| Places short of ground for their homes | 0 of 211 | 0 of 219 | 0 of 29 |
| Homes with no plot | 0 of 13,834 | 0 of 11,151 | 0 of 2,170 |
| Harbours under a cliff, or with no shore | 0 of 21 | 0 of 26 | no harbours |
| Road steeper than 30%, PR 178 → now | 0.12 → **2.2 km** of 1,906 | 0.64 → **2.6 km** of 1,525 | 0 → 0 of 83 |
| Road steeper than 50%, PR 178 → now | 0.04 → **0.4 km** | 0.24 → **0.6 km** | 0 → 0 |

**Roads are slightly worse.** A few roads now cross real mountains, and 4.8 km of about 3,500 km are steeper than a road should be. Searching further to the side for a pass was tried and barely helped. The way across has to be chosen where the route between two places is laid out, not where the line is drawn.

## From orbit to the street

Matched views were taken at 1.2, 5, 12, 30, 80, 200 and 600 km, and the climb to orbit at 900, 1,300, 1,600, 2,100, 2,700 and 3,900 km, where the land swells to 30 times for the planet view.

- From 80 km up the picture is almost the same as before. The planet's own chart draws it, and does not hold these mountains, apart from the highest summits.
- There are no spikes, gaps or jumps while the land swells.
- The snow seam between 30 and 80 km is gone (see the table above).
- **What still changes:** between about 30 and 80 km the close paint gives way to the chart's. On cold, half-snowed country like seed 9's range, tundra seen close still turns to brown rock further off. It was so before.

## Checks

- **Same history.** The three saves ran on 15 years, unobserved and watched from home, the far side and orbit (`tools/scorecard-observation.gd`). All twelve saves are byte for byte those of the builds before PR 178 and after it. The save version stays 71.
- **Tests kept:** mountains (none in the lowlands, valley floors at the country's height, slopes in range), courses round water, rivers that wade through a lake, waterfalls no higher than the river stands, and a channel floor that never rises past a waterfall. The whole native suite passes, and so do smoke, opening and flow.
- **Slow stages.** Smoke (14 s), opening (67 s) and flow (352 s) passed but ran over their usual time. Other captures and tests were running beside them. PR 178 measured flow at 295 s on old and new builds alike.
- **Not checked:** the Low and Medium graphics presets, other than by compiling.
- **Seen, not caused here:** a pale ball hangs over a road on seed 3 (38.3° S, 36.8° W), on PR 178's build too.

## Speed

Seed 3 at 2560 × 1440, one after another in the order before, now, now, before. "Before" is PR 178.

| Mean frame, ms (graphics card, ms) | Before, 2 runs | Now, 2 runs |
|---|---|---|
| All views | 19.0, 18.3 | 19.0, 18.5 |
| Homeland at a year a second | 14.5, 14.6 (13.2, 13.3) | 15.1, 15.9 (13.9, 14.5) |
| Region | 20.3, 19.7 (15.4, 14.7) | 17.8, 21.0 (13.4, 15.9) |
| Close-up | 32.0, 26.6 (23.7, 20.3) | 25.3, 27.9 (19.2, 21.0) |
| Village streets | 34.9, 37.3 (26.5, 27.8) | 36.5, 35.3 (27.0, 26.1) |
| Peak memory, MB | 2,464, 2,485 | 2,488, 2,503 |
| Video memory, MB | 1,131, 1,133 | 1,136, 1,136 |

The homeland view costs about 0.8 ms more on the graphics card at speeds up to three years a second, in every run. Everywhere else two runs of one build differ more than the builds do. One new run had a long stall in the zoom from orbit (1% low of 1 frame a second, mean 35 ms); the other did not (10, against 6 and 8 before). One stall in two runs is not enough to say where it came from.

| Work on the processor | Before | Now |
|---|---|---|
| Height of 300,000 points in high mountains | 94 ms | 152 ms |
| The same over the whole planet | 85 ms | 91 ms |
| Laying all the rivers of a world | 1.5 s | 2.0 s |

Rivers are laid on a worker thread, so the extra half second delays them and does not hold up the picture. One round of optimisation brought that from 2.1 to 2.0 s.

## What remains

1. Roads that choose their pass, and junctions and streets that follow the ground.
2. Rivers that run side by side through one valley, and inlets with no way round.
3. The planet's chart and the close paint agreeing on tundra and bare ground between 30 and 80 km.

## Reproduce

```powershell
tools/settlement-shots.ps1 -Save <save> -Stage ground -Groups ports -Out build/ground   # the surveys
tools/settlement-shots.ps1 -Save <save> -Views tools/terrain-views.json -Only alps -Out build/alps   # the ranges
build/sim_tests.exe -tc="Mountains*,River beds*,A river's course*,The floor of a river*"
```
