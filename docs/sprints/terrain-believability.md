# Land, towns and roads that fit together

January 1, 2027. Base: `main` at `acaa28f2` (PR 172). Connie saw villages on impossible cliffs, roads straight over mountains, rivers running uphill, docks under rock walls, and towns on slopes so steep that most houses were missing. This sprint reproduces each of these on saved Level 8 worlds, finds the causes, and fixes them at the source.

## The cause

**The land was drawn 12 times too tall.** Close up, every height was multiplied by 12, while houses, streets, boats, trees and rivers were drawn at their own size. A real slope of 3%, gentle enough for a cart, became a climb of 36%. Most of what looked impossible was ordinary ground, stretched.

Connie decided it: **the land close up is now drawn true to scale, 1 to 1.**

Three more faults stood behind it, and are faults at any scale:

| Fault | Where | Kind |
|---|---|---|
| The ground under a river was carved by a rule that did not ask the river. Lake shores lifted channels up to 14 km away, and a bed could not lie more than 40 m above or below the smooth land. So the water, which is painted on the ground, climbed hills | `region.cpp`, `lake_water.cpp` | Drawing. The simulation's own rivers run downhill |
| Roads knew water but not height | `road_line.cpp` | Placement |
| Harbours looked for a shore only within 3 km, took the least bad cliff if there was no beach, and were left out without a word when the shore was uneven | `places_view.gd` | Placement |

The simulation's histories were never wrong here, and are not changed.

### How land becomes a picture

1. The planet's cells, about 28 km across, hold height, climate, rivers as flows from cell to cell, and the people. The simulation reads only these.
2. `DrawnLand` (`sim/region.h`) adds coasts, lakes, relief and river channels between the cells. It is the one source for the height of any point.
3. Terrain tiles sample it for the mesh. Sites (`settlement_sites.cpp`), town plans (`place_plans.cpp`), roads (`sim_trade.cpp`, `road_line.cpp`), harbours (`shore_site.cpp`) and river beds (`river_beds.cpp`) ask it too. None of their answers is saved or read by the simulation.
4. Godot stands the models on the mesh.

Before, steps 3 and 4 used the land at different scales with their own limits. Now `sim/buildable.h` holds the limits and the one number for scale, and every rule reads them. A test fails if the picture and the rules disagree about the scale.

## What changed

- **Scale.** `RegionView.EXAGGERATION` and `buildable::kCloseRelief` are 1. From about 1,270 km up the land still swells to 30 times by 2,700 km, as the worldbuilder and the planet view need ([below](#for-connie-to-decide)).
- **Rivers.** Each river gets one bed from source to mouth that never rises (`river_beds.h`). The land's channel takes its floor from it. Lakes hold back only the rivers that feed them.
- **Places.** A town needs 12 ha and a hamlet 1 ha of dry ground within reach over streets that can be climbed (`buildable::footprint`). A town that finds none takes the best there is; nothing is left out of a town to hide a bad site.
- **Roads.** Where the straight way is steeper than 30%, a road looks up to 4 km to each side for a gap, a way round, or a long climb across the slope.
- **Harbours.** A harbour wants open water in front, dry ground behind, no wall at the water's edge and no river mouth. If there is none straight ahead, it follows the coast up to 15 km each way to the nearest. The rules suit a fishing beach as well as a port.
- **A survey** that measures all of this on any save, without a window in about half a minute: `tools/settlement-shots.ps1 -Stage ground`.

## Before and after

Same saves, places and cameras, on Laconia at Level 8. "Before" is the base commit at 12 times.

| | Seed 7, year 400 | Seed 3, year 400 | Seed 9, year 200 (ordinary lowland) |
|---|---|---|---|
| Places short of ground for their homes | 6 of 205 → **0** of 211 | 3 of 219 → **0** | 0 → 0 |
| Homes with no plot | 640 → **0** | 112 → **0** | 0 → 0 |
| Road steeper than 30% | 189 km → **under 1 km** | 274 km → **1 km** | 4 km → 0 |
| Road steeper than 50% | 54 km → **0** | 92 km → **0** | 0 → 0 |
| River courses that climb more than 3 m as drawn | 3,189 → **217** | 4,186 → **303** | 3,879 → **308** |
| The same, if the land before had been drawn to scale | 1,841 → 217 | 2,499 → 303 | 2,221 → 308 |
| Of the 14 largest harbours, under a cliff | 8 → **0** | not measured → 0 | no harbours |

The second row of rivers shows that scale alone would not have mended them. Roads before were measured on land without its river channels; now they are measured with them, which is stricter.

The worst town, group 12 on seed 7 (35.03° N, 34.67° E, 3,489 people), stood on a drawn slope of 63% and had room for 2 of its 331 homes. It has all of them.

Every harbour in both worlds had also lost its warehouse, boathouse and beached boats, unseen: they were placed 13 m behind the water and had to stand 1.5 m above it, which no ordinary beach allows. Now they stand as far up the beach as they need. One harbour below a bluff (group 4) still has no warehouse, and some beached boats find their spot taken.

[Towns](terrain-believability/towns.jpg) · [Harbours](terrain-believability/harbours.jpg) · [Harbours close to](terrain-believability/harbours-close.jpg) · [Rivers](terrain-believability/rivers.jpg) · [Roads and mountains](terrain-believability/roads.jpg) · [Ordinary places that already worked](terrain-believability/ordinary.jpg) · [Region and orbit](terrain-believability/region-and-orbit.jpg)

**Places have moved.** At 12 times, false cliffs pushed towns off the banks and beaches they would have chosen. On seed 7, 30 of 50 main places and most outlying ones now stand elsewhere in the same district, by up to 22 km; on seed 3 about half do; on seed 9 none. A save opened after this change shows its towns in their new places. Their people, trade and record are the same.

## Checks

- **Same history, wherever the camera is.** The three saves were run on 15 years by both builds, unobserved and from home, the far side and orbit (`tools/scorecard-observation.gd`). All eight results are the same bytes for each save. The save version stays 71.
- **Tests.** The whole native suite passes, with new cases for footprints, river beds, roads over ridges and harbour shores, gentle ground included. Smoke, opening and flow pass. Several stages ran over their usual time because other work was on the machine; the smoke test, run on both builds in turn, took 14 s before and 13 s after. The flow test took 295 s on both, against a usual 180 s, so its slowness is not from this change.
- **Speed**, seed 3 at 2560 × 1440, runs in the order before, after, after, before:

| | Before | After |
|---|---|---|
| All views, mean frame | 16.3 ms | 16.9 ms (+4%) |
| Homeland at a year a second | 14.9 ms | 15.4 ms |
| Region | 18.1 ms | 18.8 ms |
| Close-up | 18.4 ms | 20.5 ms (+11%) |
| Village streets | 31.4 ms | 27.6 ms (−12%) |
| Triangles, homeland | 1.27 million | 1.41 million |
| Peak memory / video memory | 2,258 / 1,131 MB | 2,230 / 1,083 MB |

The close view costs more because true land hides less: more fields, woods and houses are in sight. Runs of one build differ by up to 2 ms in a view, so the small differences are not certain. Choosing a harbour's shore takes under 1 ms. River and road building were not timed on their own.

## For Connie to decide

1. **Mountains are now too gentle.** At true scale you see the land as it is stored, and its mountains were only ever shaped to look right 12 times taller. Above 3,000 m the typical slope over 200 m is 2%; real high mountains are 30 to 50%. Lowlands and coasts look right; ranges seen from 4 to 40 km look like rolling plains. The answer is steeper local relief in mountains, not a taller picture, and it is the first follow-up below. Until then one number brings back some height: 3 or 4 keeps towns, roads and harbours sound (measured at 4: no place short of ground, no harbour under a cliff on seeds 7 and 3), and mountains read as mountains.
2. **From orbit the planet is still drawn 30 times too tall.** I left it because you asked to keep the worldbuilder as it is, and it is how you see what you shape. The land therefore rises as you pull back beyond 1,270 km.

## What remains, in order

**The first two are done:** see [Mountains at their true height](true-scale-mountains.md).

1. **True mountains.** Give high ground local relief of the real size: ridges and valleys with slopes of 20 to 60% above about 1,500 m, tied to rock, uplift and ice, and none of it in the lowlands. It belongs in `DrawnLand`'s relief, so the simulation's cells and histories stay as they are. The site, road and harbour rules here are the guard for it. Done when a range seen from 10 km reads as a range and the survey still passes.
2. **Rivers that cross someone else's water.** Most of the rivers that still climb are courses drawn straight through a lake or sea inlet that is not theirs, then up the far bank. The course itself has to go round, in `river_course.cpp`.
3. **Streets and roads that follow the ground.** Where three roads meet is still chosen without asking the land, and streets ignore gentle slopes.
4. **Orbit to region.** Shade the planet from true heights and lower the 30, if Connie wants it, with the worldbuilder's own view kept.
5. **Smaller things.** Rivers show ribs in some regional views; ruins and mills do not use the footprint rule yet; a harbour far from its town (up to about 15 km) has a long plain track.

## Reproduce

The cases are views in `tools/terrain-views.json`, each with its save, place or coordinates, height, tilt and heading. The saves are seed 7 and seed 3 at year 400 and seed 9 at year 200, Level 8. They are not in the repository (they are 11 to 13 MB); grow them with a new world of that seed in Chronicles.

```powershell
# the survey, with the 14 largest harbours visited
tools/settlement-shots.ps1 -Save <save> -Stage ground -Groups ports -Out build/ground
# the matched pictures
tools/settlement-shots.ps1 -Save <save> -Views tools/terrain-views.json -Out build/after
# the rules
build/sim_tests.exe -tc="Buildable*,River beds*,Road line*,Harbour shore*"
```
