# Capabilities You Can See

Part of [the next level](the-next-level.md), Settlements track, assignment 7. Playtest finding 13: "A society's technology is not visible."

The brief this sprint started from is in the history of this file (`capabilities-you-can-see-kickoff.md` at `76b493c`). Source commit: `76b493c` (main), branch `t3/capabilities-visibility-kickoff`. Built Dec 15, 2026 on Windows (MinGW), Godot 4.7.2, Ryzen 7 7800X3D and Radeon RX 9070 XT. Not committed.

## The player experience

A people now knows more than five things, and the player can see what it knows:

- **Close up:** a potter's kiln, a loom under a lean-to, a smithy or an iron bloomery at the edge of a village. A people that dresses stone builds its houses in stone with tiled roofs.
- **On the routes:** carts only where both ends use the wheel, and pack trains (travois) everywhere else.
- **On the land:** paved roads where roads were built along busy ways, and terraced fields only where a village took terracing up.
- **From orbit at night:** points of light, more and whiter where a place is large and has kilns, smiths, masons and roads.

A new map layer, **Knowledge** (`Shift+0`), shows where one capability spread and when. Land is coloured from deep blue (the first places) to gold (the latest), with a line at each front and the first village lighter. The legend picks which capability to show, says who had it first, where and in what year, and how many villages use it now. When a people works out something new on its own, the record says so (as before for the five practices), and an elder's voice now says it too.

## The capabilities

Fourteen capabilities share the rules the five practices had (`sim/culture.h`). A village works one out from a need the simulation measures, hears of it along open links, takes it up where it fits the land and its gate allows, and drops it when the fit goes. Migrants carry habits (the crafts) at 0.7 of their use. Works (canals, palisades, roads, masonry, terraces) stay behind.

| Capability | Worked out from | Fits where | Rests on | What it changes |
| --- | --- | --- | --- | --- |
| Pottery and kilns | spoiled grain and wild food | settled villages, more by water | fuel (timber or coal) | grain and wild food spoil a fifth less |
| Weaving (the loom) | fibre wanted and not met, cold | fibre land, herders, the cold | — | fibre need a quarter lower |
| Copper working | copper to hand | a steady copper supply (dug or traded) | pottery | timber made 10% faster; 5% more farm labour |
| Bronze | copper and a second ore to hand | copper with lead or sulfur, steadily | copper working | 5% more farm labour; muster 15% stronger |
| Iron working | iron to hand | a steady iron supply, and coal or forest with timber met | pottery; digging (stone, canals, the plough or masonry) | timber 10% faster; fields 20% larger in forest; muster 15% stronger |
| The wheel and carts | goods sent out | open, level farming or herding land | draught animals (oxen, or the plough) | the land part of a link's loss a third lower where both ends use it |
| Roads | busy overland links of the same people | farming villages on busy links | the wheel; coordination | travel on road cells 40% cheaper; roads saved and drawn |
| Masonry | size, and timber short | big farming villages, more where timber is short | coordination | timber need a quarter lower; walls keep 15% more against raids |
| Terraces | crowding and hunger on high ground | farming on land above 600 m or steeper than 8 m/km | — | upland fields 30% larger |

"A steady supply" (metalworking): fit starts at 15% of a village's want of the metal (`kMetalFrom`) and is full at 50% (`kMetalFull`). The first version took any trace of ore, and by year 750 on seed 22 nearly every village worked bronze and iron (442 of 538 villages used copper by year 500). With the threshold, 60 did.

No era gates any of them. Iron does not need bronze, and terraces and masonry need nothing earlier. On seed 22 bronze first came at year 328 and iron at year 392, but at year 1500 bronze is in 29 villages and iron in 260, because tin-like ores are rare. Sailing out of sight of land and bridges keep their own rules (sprints 11 and River Crossings) and join the knowledge layer.

**Considered and dropped.** Writing and records, mills, aqueducts and harbour works: nothing in the economy or the land yet gives them a use the simulation could consume, and the brief says to drop those. Smoke over kilns and forges: the fires glow at night (below), but no smoke column is drawn; the eruption plume shader works in globe radii, and a small smoke needs its own effect. Boats that change shape: the boats keep the sprint 11 hulls.

## Signals

| Capability | Where it shows | How |
| --- | --- | --- |
| Pottery | close up | a kiln yard (`workshop/kiln`): a clay dome with a glowing stoke-hole, pots drying, firewood |
| Weaving | close up | a warp-weighted loom under a lean-to (`workshop/loom`), a dyed hank drying |
| Copper working, bronze | close up | a smithy (`workshop/smithy`): an open shed over a glowing hearth, bellows, an anvil stone |
| Iron working | close up | a bloomery (`workshop/bloomery`): two clay shaft furnaces with glowing tap-holes, charcoal and slag |
| The wheel | regional | wagons on a land route only where both ends use the wheel; pack trains elsewhere |
| Roads | regional and close up | a route's land edge is paved where both its cells are road cells (it was paved by traffic) |
| Masonry | close up | the village builds in stone (`short_of_timber`), and a people's look turns to stone walls where 30% of its people use masonry |
| Pottery with masonry | close up | tiled (terracotta) roofs where 30% of a people use both and rain reaches 350 mm |
| Terraces | close up and ruins | the field shader terraces a slope only where the village uses terraces; a ruin keeps terrace banks only if its village had them |
| All | from orbit at night | the lights of texture H's G channel, from population and pottery, masonry, metalworking, roads and the wheel |

Each craft yard takes the style of the people it was learned from, as the first five practices' works do. Its fire is the built material's char slot, which glows at night where people live.

**The lights.** A village's lights are its density (as before, log of population) times `min(1, 0.3 + 0.2·pottery + 0.15·masonry + 0.15·metal + 0.1·roads + 0.1·wheel)`, written at its cell and at 0.85 over a town's footprint. A band's fire stays dark from orbit; a city with kilns, smiths, masons and roads is fully lit. The globe and the region tiles draw them with one function (`night_lights` in `globe_common.gdshaderinc`): points of light, more of them the brighter the place, over a faint glow, whiter in bright cities. Before this sprint the region tiles, which draw all known land in Part 2, drew no lights at all, so no lights showed on known land from orbit.

## The knowledge view

`sim/knowledge.h` gives, for any of the fourteen capabilities, sailing and bridges:

- the places that had it, as (cell, year, people): the society's first-use log, the bridges, and each sailing people's villages;
- the year it reached each cell, with each place's year reaching three cells round it and the earliest kept;
- an equirectangular picture of that (the hardship maps' frame), with the year in 16 bits.

`SimCore.knowledge_map(k, w, h)` and `SimCore.knowledge_info()` serve the view. `main.gd` fetches the picture only while the layer shows and only when the number of places changes or the choice does. The layer itself is overlay 9 in `globe_common.gdshaderinc`: a line wherever a neighbouring texel falls in a later span of years, with a round number of years between lines (10 to 1,000) chosen for five to ten fronts.

The first-use log (`Society::first_uses`, saved) records each village's first use of each capability with its year, up to 400,000 entries. A save from before version 32 has no log, so its villages' first uses are logged in the year it was loaded.

## First of its kind

`tell_practice` already wrote the record entry and the interrupt when a people worked out a practice. For the nine new capabilities it also adds an elder's voice (the Trade topic) with a line of its own ("Copper: its edge bites the wood."), which the record entry's "what next" repeats.

## Great People

The calling table in `acumen.cpp` still names the first four practices and the drying racks. This sprint leaves the hook [Challenges and Callings](challenges-and-callings-kickoff.md) needs:

- `GroupCulture::teach(p, people)` teaches capability p and everything it rests on (bronze brings copper working and pottery). `acumen.cpp` now teaches through it, and nothing changes for the first five, which rest on nothing.
- `culture::teachable(p)` lists what a calling may teach.
- The design notes' [Capabilities](../design-notes.md#capabilities) describe how a calling is meant to use them.

## Two peoples on seed 22 at year 1500

From the native diagnostic `capabilities timeline (diagnostic)` (`--no-skip`; `SOCIETAS_SEED`, `SOCIETAS_YEARS`, `SOCIETAS_SAVE`, `SOCIETAS_SAVE_AT`), hands-off from the commit. At year 1500 there are 4,358 villages and 9 peoples, 8,390 road cells and 169 bridges.

The order the world first had each: pottery (year 7), palisades (199), sailing out of sight of land (255), the loom (263), copper working (283), roads (285), canals (306), granaries (324), terraces (326), bronze (328), the wheel (343), the plough (344), iron working (392), masonry (426), bridges (463), drying racks (697).

| | The player's people | The Didilam |
| --- | --- | --- |
| Villages, people | 3,473 villages, 19.1 million | 7 villages, 24,103 |
| Land | 580 m up, 1,919 mm rain, 21.6 °C | 1,592 m up, 6,143 mm rain, 15.3 °C |
| Pottery | 85%, since year 7 | 100%, since 900 |
| Roads | 85%, since 285 | 42%, since 988 |
| Masonry | 77%, since 426 | 100%, since 954 |
| Canals | 57%, since 371 | 100%, since 906 |
| Terraces | 24%, since 326 | 100%, since 724 |
| The wheel | 32%, since 350 | none |
| Copper, iron | 9%, 6% | none, 14% |
| Sailing | since 255 | no |

The player's people are a lowland people of roads and carts who sail. The Didilam are a highland people whose villages terrace and build entirely in stone, with no wheel; their first terraces date from year 724. Both thrive. The Bibi (830 villages) lean on palisades (81%) and the wheel (50%).

Close up the two look different: round huts with terracotta roofs and craft yards round the hall for the player's people, pale dressed-stone gabled houses with tiled roofs for the Didilam.

![The player's people close up, year 1500](capabilities-you-can-see/seed22_people_close.png)
![The player's people's craft yards: a smithy shed, a loom with dyed cloth and a kiln by the hall](capabilities-you-can-see/seed22_people_yards.png)
![The Didilam close up: stone and tile](capabilities-you-can-see/seed22_didilam_close.png)

At regional zoom the difference is mostly the land and the density of roads, not the capabilities: the materials, roofs and yards resolve only close up.

![The player's people at regional zoom](capabilities-you-can-see/seed22_people_regional.png)
![The Didilam at regional zoom](capabilities-you-can-see/seed22_didilam_regional.png)

## The knowledge view and the lights

Copper on seed 1 at year 1300, terraces and iron on seed 22 at year 1500:

![Copper's spread on seed 1](capabilities-you-can-see/seed1_knowledge_copper.png)
![Terraces' spread on seed 22](capabilities-you-can-see/seed22_knowledge_terraces.png)
![Iron's spread on seed 22](capabilities-you-can-see/seed22_knowledge_iron.png)

City lights on a planetwide save (seed 1 at year 1300, written fresh with this sprint's rules, because the earlier planetwide save predates version 32 and its villages have no capability history; 1,977 villages in the largest people):

![Seed 1 at year 1300 from orbit at night](capabilities-you-can-see/seed1_y1300_lights_orbit.png)
![The same at continental zoom](capabilities-you-can-see/seed1_y1300_lights_continent.png)
![The player's people's town at night, seed 22](capabilities-you-can-see/seed22_people_night.png)

The people's territory tint stays on at night under the lights, as before this sprint.

## Saves

Version 32. The body keeps the five original practices in its old format. An appendix section (`save_capabilities`) holds:

- the later capabilities' use, hearing, need, source and known and stone bits for each village and people;
- the roads;
- the first-use log.

Each part is checked on load. Saves 20 to 31 still load, with none of the new capabilities; the legacy test loads one as version 31. Trade links' cart share is not saved; it is recomputed each season.

**A bug found on the way:** `Mark::load` refused a ruin of level 4 or 5. Since Towns and Cities, a ruined city keeps its level, so any save in which a city had fallen was refused as a "corrupt history of the eons". The seed-22 year-1500 save was the first to hit it. It is fixed, with a test.

## Costs

**The frame rate is lower, and the signals I measured do not explain most of the drop. The extra time is on the main thread, not the GPU. It is reported here, as the sprint rules require, for the owner to decide.**

`tools/benchmark.ps1 -NoBuild -Part2Only` at 2560 × 1440 (Ryzen 7 7800X3D, RX 9070 XT). Base (`76b493c`) and this branch were run alternately, twice each. The worlds differ because the rules differ: this branch's world grows faster (855 against 617 villages at the first segment). Average fps:

| Segment | Base | This branch |
| --- | --- | --- |
| Overall | 24.8, 24.9 | 22.8, 22.3 |
| 1 season/s, homeland | 49.1, 49.4 | 39.5, 38.3 |
| 1 year/s, homeland | 44.8, 44.8 | 37.9, 38.1 |
| 30 years/s, homeland | 37.3, 37.1 | 28.1, 29.5 |
| 1 year/s, close-up | 23.0, 24.1 | 15.6, 15.7 |
| 1 year/s, regional | 20.4, 21.5 | 16.6, 16.9 |
| Planetwide flight | 7.1, 6.4 | 8.6, 8.6 |

The other segments were within noise or faster. At close-up both worlds have about 2,000 villages. GPU time is the same (12.9 against 12.1 to 13.9 ms), but the main thread's process time rose from 129–134 to 177–178 ms (the benchmark's `process_ms`). The sim tick at 1 season/s went from 1.45 to 2.4–3.0 ms.

**What the new signals cost, measured on the same build and the same world:**

- **Craft yards** (the kiln, smithy, bloomery and loom models), on against off, alternated twice (12 segments each): −1% to −4% fps, within run-to-run noise. Close-up: 16.4/15.8 on, 16.3/16.4 off.
- **Pack trains** (`-Profile -Only close-up`), on against off, twice each: `trade_frame` 1.01/1.22 against 0.90/0.92 ms a frame, so about 0.1–0.3 ms; fps 47.9/49.2 against 49.4/49.3.
- **Night lights and the knowledge layer:** the lights add one noise lookup per pixel at night. The knowledge map is built only while its layer is shown, keyed on the places count. The capture runs' median frame times at close range were 5–9 ms.

**Main-thread profile.** Profiling the close-up segment alone (`-Profile -Only close-up`) runs on an early world: 779 villages on base, 884 here. There the fps gap is small, 49.9 against 47.1. The main thread's extra time is in:

- `trade_frame`: 0.69 → 1.25 ms a frame;
- `society_view`: 6.9 → 8.7 ms a snapshot;
- the sim's snapshot build: 15.1 → 16.7 ms.

Everything else was equal or lower. The late-world gap in the full run (23.5 → 15.7 fps at close-up) is much larger than these explain, and I did not find its source within the round limit.

**Sim tick.** The seed-22 towns timeline, hands-off, in ms of wall time per 100 years:

| Year | Base villages | Base ms | This branch villages | This branch ms |
| --- | --- | --- | --- | --- |
| 500 | 389 | 3,008 | 538 | 4,151 |
| 700 | 973 | 8,373 | 1,222 | 12,324 |
| 900 | 1,682 | 15,570 | 1,893 | 19,805 |

At year 900 this branch has 7.56 million people against 5.75 million: pottery cuts spoilage, so there is more food. Per village the cost is about 10.5 against 9.3 ms per 100 years. Timed from the seed-22 year-800 save, a year costs 180 ms. Of that, culture is 4.0 ms (the capabilities themselves) and seasonal trade is 72.8 ms.

**The three rounds:**

1. **Roads and carts.** The hypothesis was that cheaper travel makes more and longer links, and so more trade search. Setting the road and cart effects to nothing moved seasonal trade only from 72.8 to 69.9 ms a year, so the hypothesis was rejected.
2. **Craft yards.** Within noise (above).
3. **Pack trains.** About 0.1–0.3 ms a frame (above).

No code was changed to buy speed, and nothing was cut.

### The performance hit, in short

| Measure | Base | This branch | Change |
| --- | --- | --- | --- |
| Overall average fps (Part 2) | 24.8 | 22.5 | −9% |
| Close-up fps | 23.5 | 15.7 | −33% |
| Regional fps | 21.0 | 16.8 | −20% |
| 1 season/s, homeland fps | 49.3 | 38.9 | −21% |
| Main thread at close-up (`process_ms`) | 129–134 | 177–178 | +35% |
| GPU at close-up (`gpu_ms`) | 12.8 | 12.1–13.9 | none |
| Sim tick at 1 season/s | 1.45 ms | 2.4–3.0 ms | about ×2 |
| Sim, ms per 100 years at year 900 | 15,570 | 19,805 | +27% (+13% per village) |

Each figure is the mean of two alternating runs. The planetwide flight and the 3 and 10 years/s segments were faster on this branch.

### Ruled out

| Suspect | How it was tested | Result |
| --- | --- | --- |
| The GPU (new models, night lights, knowledge layer in the shader) | `gpu_ms` in the full benchmark | Unchanged at close-up and regional |
| Craft yard models | On against off on one build and world, alternated twice | Within noise (−1% to −4%) |
| Pack trains | On against off, `-Profile -Only close-up`, twice each | 0.1–0.3 ms a frame: real but small |
| Roads and carts making trade search costlier | `kRoadTravel = 1.0`, `kCartLand = 0` from the year-800 save | Seasonal trade 72.8 → 69.9 ms a year: not the cause |
| The capabilities' own yearly step | Phase timers from the year-800 save | `yearly_culture` costs 4.0 of 180 ms a year |
| The knowledge layer's map | `main.gd` `_sync_knowledge` runs only while overlay 9 is shown | Never runs in the benchmark |

### Remaining theories, most likely first

1. **A larger world.** Pottery cuts spoilage, so there is more food, more people and more villages early on (855 against 617 at the first segment; 7.56 against 5.75 million people at year 900). More routes and larger villages raise `trade_frame`, `society_view` and the snapshot build, which all scale with villages and routes. The full benchmark's late segments run on worlds aged differently by the earlier segments (the tick rate follows fps), so the comparison is not like for like. This probably explains the early segments, but not the whole close-up gap, where both worlds have about 2,000 villages.
2. **The far road mesh rebuilding more often.** `prepare_trade_view` in `sim_trade.cpp` now hashes each land step's paved bit into `roads_key`, from `Society::roads`. Roads grow most years, so the key may change every year: at 1 year/s, a rebuild of `places_view.gd`'s `_far_roads` every second. Base paved by traffic, which could also change, so this is unproven. To test it, count `roads_key` changes, or time `places_work` and `places_layout` over a full close-up segment.
3. **More per village on the main thread.** Each village's look now carries the later practices (`people_look.gd` `practice_from`, look[16..]). `places_view.gd` `_culture` makes up to four more styled items and checks masonry per village, and `practice_style` is called for each. Each is cheap, but the cost grows with villages times rebuilds. The craft-yard A/B covered the models but not the look decoding or `practice_style` calls on the other paths.
4. **Waiting on the sim.** The sim tick doubled at 1 season/s. If any main-thread step waits on the sim (snapshot hand-off, `get_state`, trade view preparation), a slower tick shows up as `process_ms`. The per-village trade cost (+13% at equal village counts) is not from roads or carts; the likeliest source is larger populations moving more goods over more links.

### How to pick this up

- **Compare on one world.** Saves from 20 to 31 load on this branch, with none of the new capabilities. Write a version 31 save at a late year on `main` (the native test "the world remembers: write the late save", or `towns timeline*` with `SOCIETAS_SAVE_AT`). Then run `tools/benchmark.ps1 -NoBuild -Part2Save <abs path> -Profile` on both builds, alternating. That removes the divergence behind theory 1. Version 32 saves do not load on `main`.
- **Profile the late world.** `-Only close-up` starts early. To profile the late close-up world, run the full Part 2 with `-Profile`; each segment's `main_thread` block is in the JSON.
- **Time the sim.** `capabilities_test.cpp` "years from a save, timed (diagnostic)" (`SOCIETAS_LOAD=<save> SOCIETAS_YEARS=20 ./build/sim_tests.exe -tc="years from a save*" --no-skip`) times a save's years. The phase timers used here were added by hand in `society.cpp` and `economy.cpp` and removed before the commit.
- **Stay in the rules.** `docs/sprints/README.md` allows at most three rounds per goal and no feature or quality cuts. This sprint has used its three. A new round needs the owner's decision.

## Checks

- **Native suite** (`build/sim_tests.exe`, run alone): 409 of 409 test cases pass, 57 skipped (diagnostics). Two failures were found and fixed along the way:
  - The first full run failed "Shared fire" (`society_test.cpp`): a homeland that wanted only 0.02 got a first gift of 0.018, below the test's check of 2. The size check now applies to the total after 11 seasons, and the first gift only has to arrive.
  - A later run failed "the chronicles speak of real troubles": four new voices in one season, against a cap of three. The first-of-its-kind voice had bypassed `chronicles::kPerSeason`. It now takes one of the season's places, and the copper test checks it.
- **New tests** in `capabilities_test.cpp`:
  - each capability's prerequisites, effects and fit;
  - terraces;
  - roads and road travel, and their saving;
  - the first-use log;
  - the knowledge view;
  - the lesson's prerequisites;
  - the first-of-its-kind voice and the season cap.

  `ruins_test.cpp` covers a ruined city's level.
- **Smoke test** (`tools/smoke-test.ps1`): the first run failed twice:
  - `set_trade_pack_meshes` was called before the sim existed;
  - the Knowledge layer had no tooltip.

  After both fixes the run passed (exit 0). It passed again after the final changes (exit 0, 513 checks).
- **Captures** with `playtest_shots.gd` on the seed-22 year-1500 save and the seed-1 year-1300 save, above.
- **Benchmarks and profiles**, above. Each was run alternately with its comparison, at least twice.

## Changed files

- Core: `culture.h`/`.cpp` (the capabilities, roads, the first-use log, the lesson), `knowledge.h`/`.cpp` (new), `society.h`/`.cpp` (roads, first uses, road travel, the save section, height and slope), `economy.h`/`.cpp` (carts on links, spoilage, timber and fibre need), `look.h`/`.cpp` (stone and tile), `ruins.cpp`, `settlements.cpp` and `ruins.h` (terraces follow the capability), `peoples.cpp` (the ruin level), `acumen.cpp` (teaching through `teach`), `chronicles.cpp` (the first-of-its-kind voice counts against the season cap), `sim_runner.cpp` (night lights), `simulation.h`/`.cpp` (version 32).
- Bindings: `sim_core.cpp`/`.h` (the look's later practices, the knowledge view, pack meshes), `sim_trade.cpp`, `sim_internal.h` (carts and packs, paved roads), `sim_places_view.cpp` (terraces).
- Game: `places_view.gd` (craft yards, masonry), `people_look.gd` (tile roofs, later practices' styles), `trade_view.gd` (pack trains), `globe.gd`, `main.gd`, `controls.gd`, `ui/hud.gd` (the knowledge layer and its legend), `globe_common.gdshaderinc`, `globe_body.gdshaderinc`, `region_body.gdshaderinc` (the layer and the lights), `playtest_shots.gd` (`layer`, `night`, `models` steps and `people:<id>`).
- Art: `societas_art.py` (`kiln`, `forge`, `warp_loom`), rebuilt `workshop.blend`/`.glb` (four new models, 98 to 270 triangles each).
- Tests: `capabilities_test.cpp` (new), `society_test.cpp`, `simulation_test.cpp`, `ruins_test.cpp`.
- Docs: this report, design notes, architecture, roadmap.

## Left for later

Each item says where to start.

**Performance.** See [Costs](#costs): the measured hit, what is ruled out, the remaining theories and how to test them. Any new optimisation round needs the owner's decision first; this sprint used its three.

**Behaviour to tune**

- **Roads come early** on both seeds: year 21 on seed 1, 285 on seed 22. The wheel is often known long before it is used, and roads need only knowing it. If roads should wait for carts in use, change `culture::requires_known` (`culture.h`) or require use in the roads fit in `culture.cpp`. Check the first-in-world order with `capabilities timeline (diagnostic)`.
- **Weaving reaches every village by year 1500** on both seeds. Its fit in `culture.cpp` (`case kWeaving`) starts at 0.3 and adds `economy::fiber_index`, so it is high wherever fibre grows. If the loom should mark some peoples and not others, lower that floor.
- **Regional zoom barely tells peoples apart.** Materials, roofs and craft yards resolve only close up. At regional zoom you see land and road density. A regional signal, such as a tint for stone towns or the roads drawn by who built them, would serve the kickoff's regional capture better.
- **The planetwide save predates version 32.** The city-light captures use a fresh seed-1 year-1300 save. Older planetwide saves load with no capability history, so they show no lights from capabilities until villages take them up.

**Not built**

- **Smoke over kilns and forges.** The fires glow at night, but no smoke column is drawn. The eruption plume shader works in globe radii, so smoke at village scale needs its own small effect, probably in `places_view.gd` next to the craft yards.
- **Boats that change with knowledge.** Sailing changes where boats go, not how they look; they keep the sprint 11 hulls (`trade_view.gd` `_boats`, `vehicles/` art). A hull per tradition would follow the pack-train pattern: `set_trade_pack_meshes` and the `pack` choice in `step_trade_traffic`.
- **The remaining capabilities** from "Considered and dropped": writing and records, mills, aqueducts and harbour works. Each needs something in the economy or the land that it changes before it is worth adding (the brief's rule). The roadmap's "More capabilities to see" carries them.
- **A Great People calling per capability.** The calling table in `acumen.cpp` still names only the first five practices. The hook is ready: `GroupCulture::teach(p, people)` brings a capability with what it rests on, and `culture::teachable(p)` lists what may be taught. The work belongs to [Challenges and Callings](challenges-and-callings-kickoff.md).
- **The knowledge view's two extra layers** (sailing and bridges) have no village count in the legend, because "using now" covers only the fourteen capabilities (`hud.gd` `_knowledge_legend`).
