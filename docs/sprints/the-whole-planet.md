# The Whole Planet

The peoples are no longer held to 192 places or to 1,500 km from the homeland. Any land on the planet can be settled if a group can reach it and the land feeds them. Ice, open desert and bare rock feed no one, so they stay empty, and the simulation does no work there. A seafaring people with crowded ports now sends boatloads across open sea to land on another shore. Out of touch across the water, those colonies become peoples of their own under the existing rule (a century apart, with ways of their own). On seed 1, which never parted before, the first colony across the sea became a new people about a century after it landed.

## Environment

| Item | Value |
|---|---|
| Source commit | `main` at `f6c2796` (Add deterministic geology deposits and mineral trade, #55), with this sprint's changes uncommitted on top |
| Windows build | 10.0.26300 (Windows 11 Home) |
| Hardware | AMD Ryzen 7 7800X3D (16 threads; the worker pool uses 8), AMD Radeon RX 9070 XT |
| Seeds | world seed 1 (the default world) and seed 22, committed with the presets and watched with no player commands, at the top speed |
| Measurement | `build/sim_tests -tc="planetwide timeline (diagnostic)" --no-skip` with `SOCIETAS_SEED` and `SOCIETAS_YEARS`: each century's groups, peoples, voyages and known land, and the wall time per simulated year. Profiling timers were added for the measurements and removed before handoff |

## What changed

### No cap, no edge

- `people::kMaxGroups` (192) is gone. Splits, pioneers, hungry moves and band moves no longer check it, and loading bounds the groups by the planet's cell count instead.
- `past_known_edge` is gone. `best_land`, the pioneers, survival moves and raid relocations no longer stop at the known land's edge.
- What still limits expansion is what limited it inside the old bounds: the food the land gives each way of life, the travel cost of reaching it, the crowding that sends people away, and the peoples' cultures and stories (`story_pull`). Whether a people fills a continent is left to those mechanics.

### The known land follows the people

The known land was a disc round the homeland that grew with the farthest group, up to 1,500 km. It is now that disc plus a per-cell mark: when a group lives in a cell, the land within 150 km (`people::kKnownMarginKm`) becomes known (`know_land`). The disc still grows to 1,500 km (`people::kMaxKnownKm`), so the opening behaves as before and the hardship survey is unchanged. The player's tools (`out_of_reach`), the trouble targets, geology prospecting, river boats, salt reveal candidates and the ground's signs (`upheaval::kSightMarginKm`, 300 km) reach the marked land as well as the disc. The marks only grow, and are saved.

`near_known` answers "is known land within this distance" from a per-region count (the level-5 grid, about 220 km cells), so the ground's per-season check over every volcano and fault stays cheap.

### Voyages

`send_voyagers` runs at harvest after the pioneers. A port sends a fleet when all of these hold:

- its people sails out of sight of land (economy's seafaring, `People::sail_since`);
- it is a coastal village of at least 150 people that keeps its boats (timber and fiber met at 0.8 or better);
- it is crowded and has not just split;
- a seeded roll passes (35% a year).

The fleet searches the open sea (`SocietyWorld::sea_reach`) for shores on another landmass (`SocietyWorld::landmass`) with unclaimed land that can feed the voyagers. A people that has just started sailing dares 4 days (about 320 km at `voyages::kSailKmPerDay`, 80 km a day). After 1,200 years of seafaring it dares 40 days (about 3,200 km). The facts behind these numbers are in `sim/core/include/societas/sim/peoples.h`. 15% of the port's people go, at least 40. A port sends at most one fleet a generation (25 years), and at most two fleets sail in a year across the planet. The record tells the first landing of a people on each landmass ("Voyagers find new land at …", with a stop), and a later voyage when none was told in 50 years.

Nothing new decides the split. Across the sea, the land route between the colony and its homeland costs far more than the 10 days that keep groups one people. The colony is out of touch, and after a century with ways of its own it becomes a people of its own.

### Saves

Save version 29 adds an appendix section: the known-land marks (run-length coded), each group's next look for new land (three times), and each people's voyage count and last voyage. Version 28 saves load: the marks are derived from the disc and the groups' cells. The near-life fixture (`sim/tests/data/near_life_level4.societas`) was rewritten for the new version.

### Other changes

- `peoples::kMaxPeoples` rises from 12 to 48: with the whole planet open, more peoples can part.
- The far view's people colours were read from a texture 256 groups wide and 4 rows high, so past 1,024 groups they wrapped round to other groups' colours. The texture now grows with the groups (`society_view.gd`, `settlement_cluster.gdshader`).

## Compute: what grows and what was done about it

Lifting the cap lets a history grow from 192 groups to thousands. Without changes, seed 1 reached 1,460 groups by year 1000 at 183 ms of simulation per simulated year (one tick at the top speed, 30 years a second, asks for 33 ms). The costs, measured with temporary timers at about 900 groups on seed 22, were:

- the season's trade between villages (about half), mainly the supplier searches and each village's choice of route;
- the yearly union-find that decides which groups are one people;
- the crowded groups' search for free land every harvest, which mostly failed (16,115 split searches with 56 successes in a century);
- survival moves.

Techniques used, all standard in games:

| Technique | Where |
|---|---|
| Culling by the world itself | Land that feeds no one is never settled, so no group, trade or search runs there |
| Spatial indexing | Groups found by id with a binary search (ids stay sorted) instead of a scan; ports found by cell (`GroupsByCell`); trade links found by village pair from a sorted index; regions for "near the known land" |
| Memoization | Each cell's seasonal outlook is computed once per season for all bands weighing it |
| Failure backoff, staggered | A crowded group that finds no free land (near, by a route, or across the sea) looks again after a quarter of the time since it last sent people away, 5 to 40 years, plus a seeded part of a year so groups that fail together look again apart. Saved, so a loaded game continues exactly |
| Dirty checks | A route whose way is unchanged is not laid again; only the days along it are summed |
| Job-system parallelism | The trade's supplier searches, each village's route choice and the reading of the results, the routes' ways, and the peoples' union-find searches run on the worker pool. Each job writes only its own slot and results are applied in a fixed order, so a history is the same on any machine and thread count (checked: identical populations and group counts each century with and without the parallel searches) |
| Stamp arrays | Ring searches and the union-find reset only what they touched |

Optimisation rounds (the limit is three):

1. Binary search by id, stamp rings, one shared list of taken cells, the port index and the outlook memo. The history was bit-identical to the uncapped experiment, and the cost dropped only from 90.0 to 85.6 ms a simulated year at 914 groups.
2. Failure backoff (fixed 5 years), parallel supplier searches and route choices, the union-find reset, and skipping unchanged routes. Split searches fell about 5 times and pioneer searches 4 times. On seed 22: 103 ms at 1,056 groups (113 before the round), 158 ms at 1,460 (175), 207 ms at 1,844 (227).
3. The link index by village pair, parallel reading of search results, parallel union-find searches and route checks, and the growing backoff. Results are below.

Simulation cost per simulated year after round 3, from the `planetwide timeline` diagnostic (each is the mean over the century ending at the year given):

| Seed | Groups | ms a simulated year |
|---|---|---|
| capped (before the sprint) | 192 | 16 to 20 |
| 22 | 1,067 | 87 |
| 22 | 1,424 | 119 |
| 22 | 1,801 | 150 |
| 22 | 2,133 | 185 |
| 1 | 1,375 | 99 |
| 1 | 1,671 | 120 |
| 1 | 1,957 | 148 |
| 1 | 2,200 | 163 |
| 1 | 2,509 | 189 |
| 1 | 2,914 | 231 |

Seed 22 had 8 peoples by year 1000 and no voyages (see the last limit below). Seed 1 had 103 voyages by year 1500, the first in year 1149; the Vidada, the colony of the first, became a people of their own in year 1268, and seed 1 had 12 peoples by year 1500. The number of peoples a history reaches differs between runs of the rounds (17 on seed 22 after round 2, 8 after round 3; 6 and 12 on seed 1): the backoff changes when groups split and so the whole history, and the counts move both ways.

The simulation goal used its three rounds. The cost still grows with the groups; see the limits.

### The game on a crowded world

The game's view of the world was written for 192 groups. On a save of seed 1 at year 1301 (2,200 groups, 7 peoples, 14,238 trade routes, `build/planetwide_seed1_y1300.societas`), the Part 2 benchmark at 2560×1440 averaged 3.2 fps at 1 year a second over the homeland, with frames of up to a second. This was a second goal with its own limit of three rounds. Profiling located the costs on Godot's main thread:

- every frame the camera moved, the pointer's tip projected every point of every trade way to see what was under the pointer (100 ms);
- every two seconds while time ran, the trade view fetched all 14,000 routes, paired them, placed new ways on the ground and built the route lines (about 260 ms);
- every change of land use, the territory wash placed about 37,000 points on the ground and built its triangles in the script (about 170 ms);
- every frame, the boats, wagons and dots on the routes were worked out for every open way (49 ms);
- the harbours' layout scanned every village for each end of each sea route (650 ms, once a layout).

Almost all of the 2,200 villages lie inside the 1,500 km close-up patch, so culling to the patch would not have helped this save; the changes keep the same look and behaviour:

| Technique | Where |
|---|---|
| Work moved to C++ | The route pairing (`SimCore.get_trade_view`, replacing the script's `pairs_of`), the territory wash (`SimCore.territory_wash`), the per-way sphere tests (`spheres_in_view`, `spheres_near_ray`) and the pointer's pick along the ways (`first_polyline_near`, the same projection as `Camera3D.unproject_position`) |
| Caching | Each territory cell's placed points are kept while the land, the patch and the exaggeration hold; trade ways stay placed as before, now placed in one call for all new ways |
| Background thread | While time runs, the trade fetch, the placing of new ways and the route lines are made on a worker thread; the routes drawn stay until it is in. Stopped, it runs at once, as before. The snapshot is read atomically and the close-up patch's parameters behind a lock |
| Data parallelism | Placing points on the ground (`region_heights_m`, `region_surfaces_m`) splits over the worker pool |
| Conservative culling | A way whose bounding sphere is out of the frustum, or beyond the bands of what is still left to show (dots and boats have caps), is skipped whole; the pointer's pick only projects ways whose sphere comes within 7 pixels of its ray. Both bounds are exact: nothing that showed before is dropped |
| Lookup tables | The harbours' layout finds villages by id; the state no longer carries each land-use cell's corners (37,000 vectors a snapshot) |

Rounds, counted as the sprint rules count them (one change and one measurement each), on the 1 year a second homeland segment of that save:

| Round | Change | Average fps | 1% low fps |
|---|---|---|---|
| before | | 2.8 (3.2 in the full run) | 1.0 |
| 1 | C++ territory wash and route pairing, parallel placement | 5.0 | 1.7 |
| 2 | Trade fetch on a worker thread, harbour lookup, per-way culling | 5.4 | 3.3 |
| 3 | Dots and boats past their caps skip far ways | 5.2 | 3.2 |
| 4 | Pointer pick prefiltered by the ray (in the script) | 7.9 | 3.7 |
| 5 | Sphere tests in C++ | 9.0 | 4.0 |
| 6 | Pointer pick in C++ | 13.5 | 3.9 |

Rounds 4 to 6 went past the limit of three. The pointer's cost was found only after round 3, once the benchmark's main-thread timings were aligned with its measured frames (they had included the minute of settling before it), and the work continued past the limit instead of stopping to report. Connie decides whether to keep them; each is a separate, self-contained change.

The whole Part 2 benchmark on the same save, before the sprint's view changes and after round 6 (the same simulation code in both builds, 2560×1417 viewport, 15-second segments, a minute's settling, the High preset, `--profile`; `build/planetwide_bench.json` and `build/planetwide_bench_after.json`, not committed):

| Segment | Average fps | 1% low fps | Longest frame, ms |
|---|---|---|---|
| 1 season/s, homeland | 3.8 → 14.9 | 1.2 → 6.0 | 858 → 173 |
| 1 year/s, homeland | 3.2 → 13.5 | 0.9 → 5.0 | 1,084 → 200 |
| 3 years/s, homeland | 2.6 → 12.4 | 0.9 → 5.3 | 1,112 → 189 |
| 10 years/s, homeland | 2.1 → 9.9 | 0.7 → 2.2 | 1,492 → 464 |
| 30 years/s, homeland | 2.2 → 14.6 | 0.7 → 2.9 | 1,348 → 423 |
| 30 years/s, planet view | 86.9 → 143.5 | 4.5 → 11.0 | 238 → 103 |
| 1 year/s, rain armed | 2.9 → 10.6 | 0.8 → 2.4 | 1,194 → 426 |
| 1 year/s, river tool armed | 3.0 → 10.5 | 0.8 → 2.3 | 1,221 → 443 |
| 1 year/s, close-up | 1.5 → 10.5 | 0.6 → 4.3 | 1,679 → 231 |
| 1 year/s, regional | 1.5 → 8.5 | 0.7 → 1.8 | 1,547 → 543 |
| All segments | 10.8 → 24.9 | 0.71 → 3.3 | 1,679 → 543 |

The views of the land are three to seven times faster and the second-long stalls are gone, but on a world this crowded they are still far from smooth. What remains on the main thread at 1 year a second over the homeland, a frame or a snapshot:

- the boats, wagons and dots on the routes, 27 ms every frame (`trade_frame`): the ways within the wagons' band are still worked out in the script, route by route;
- the society view's sync, 21 ms a snapshot (55 ms at the regional zoom), and `get_state`, 19 ms (32 ms);
- the interface, 14 ms a snapshot;
- applying a trade fetch, 78 ms every two seconds (the river runs, landings and the line mesh);
- the places' layout, 300 to 400 ms when the regional zoom or a tool asks for a new one.

On worlds of the size the game had before (192 groups) none of these were material.

The benchmark now resets the main-thread timings when it starts measuring a segment (they had included the settling) and records the viewport's render time on the CPU (`render_cpu_ms`, about 1 ms here: the cost is in the scripts, not in drawing).

## Checks

- Native suite, `build/sim_tests.exe`: 379 test cases passed (2,845,789 assertions), 52 skipped (diagnostics). The checked build's subset: 173 passed.
- `tools/ci.ps1`: stages 1 and 2 passed. Stage 3 (headless Godot smoke and flow tests) failed on the first run: two capture scripts (`trade_shots.gd`, `visual_shots.gd`) declared the new pairs with an inferred type, a parse error. After typing them, `tools/smoke-test.ps1 -NoBuild` passed, and `go vet` and `go test` in `tools/launcher` passed. The native stages were not rerun, as no C++ changed after them.
- New tests in `sim/tests/sim/planetwide_test.cpp`: a crowded port of a seafaring people sends voyagers to an island (and not before it sails, nor again within a generation); settlement reaches past 1,500 km and the known land follows; the known land, the looks for new land and the voyages survive a save (260 groups).
- Tests changed with the rules they check: `society_loop_test.cpp` checks the known land (`knows_place`, `knows_cell`, `out_of_reach`) instead of the 1,500 km disc; `memory_test.cpp`'s flooded village stands at 1,510 km, where its hungry people could now leave, so the test makes the land beyond 1,500 km too cold to live on and keeps its old scenario; `start_test.cpp` checks that the first village's cell is known; the save-corruption offsets in `society_test.cpp` skip the new section; the legacy-load test in `simulation_test.cpp` strips it to load as version 28; `geology_test.cpp` accepts version 28 and later.
- Determinism: on seed 22 the populations and group counts of each century were identical with and without the parallel trade searches. The view's changes do not touch the simulation.
- Not checked: a side-by-side capture of the territory wash and the route lines before and after. The C++ wash follows the script it replaces line by line (the same placing, colours, stripes and border marks), and the flow test's route checks pass, but no image comparison was made.

## Known limits and next steps

- The close-up view still covers only the opening's land round the homeland (up to 1,500 km). Groups beyond it show on the globe and at the regional zoom from orbit; asking to see a trouble there turns the globe to it instead of opening the close-up. Letting the close-up patch follow the player is the roadmap's next step for this.
- The cost per simulated year still grows with the number of groups, faster than linearly in the trade. At about 2,000 groups the game cannot keep 30 simulated years a second; time runs slower at the top speed instead. Further work would be a distinct design change (trade solved per region, or on a slower cadence for distant villages), not more tuning.
- `get_state` builds a dictionary per group on Godot's main thread every snapshot (19 to 32 ms at 2,200 groups), and the society view, the interface and the traffic on the routes still cost tens of milliseconds a frame on such a world (see above). The view optimisation went three rounds past its limit; further work there needs Connie's decision.
- Seed 22's people sails from year 255 but has no other landmass within reach of its ports by year 1000: its nearest other continent is 24 days from its closest coast. Its new peoples part over land, as before.
