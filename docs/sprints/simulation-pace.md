# Simulation Pace

## The problem

Part 2's time bar said "30 years/s" while a large world advanced about 3 years each second. The view did not slow down much; the simulation did. This report measures where the time goes, makes the time bar tell the truth, removes some of the cost without changing any history, and sets out the structural choices that larger gains need.

Source: `main` at `ffc1a3c`, branch `t3/improve-large-scale-simulation-speed`. Machine: the reference Windows PC (Ryzen 7 7800X3D, RX 9070 XT). Saves: seed 1 written by `planetwide timeline (diagnostic)` at years 1100 and 1500 (scratch files, not committed).

## How time runs

`SimRunner` ticks 30 times a second. At 30 years/s each tick advances one simulated year: four seasons of `step_season`. If a tick takes longer than 33 ms, the loop does not catch up, so the clock simply falls behind the chosen speed. Every second tick also publishes a snapshot on the same thread.

## Measurements

Cost of a simulated year on seed 1 at 30 years/s, native, base build (`planetwide timeline (diagnostic)`):

| Year | Villages | People | ms per year | Most years/s possible |
|---:|---:|---:|---:|---:|
| 500 | 60 | 88,000 | 5.9 | 30 (capped) |
| 700 | 279 | 350,000 | 23 | 30 (capped) |
| 800 | 622 | 750,000 | 50 | 20 |
| 1000 | 1,405 | 2.8 M | 116 | 8.6 |
| 1200 | 1,962 | 6.3 M | 170 | 5.9 |
| 1400 | 2,412 | 9.8 M | 220 | 4.5 |

The cost grows in proportion to the number of villages, at about 90 µs per village per simulated year (about 25 µs per village per season). Nothing measured grows faster than linearly. The 33 ms budget for 30 years/s therefore holds only up to about 300 to 350 villages, which seed 1 passes near year 700.

At year 1500 (3,000 villages), through the runner, a tick took 315 ms and the snapshot published after it 23 ms. In the game (`--pace-check=20`, windowed, close view), the world ran at 3.0 to 3.3 years/s. Drawing is not what limits years a second: the snapshot is about 7% of the sim thread's time and the view runs on the main thread. Simplifying visuals would not make time run meaningfully faster.

### Where the year goes (year 1500, 3,000 villages)

Inclusive shares of the sim thread's time from the stack-sampling profiler (below):

| Part | Share | Notes |
|---|---:|---|
| `seasonal_contact` | 33% | almost all of it `seasonal_trade`: suppliers, routes and deliveries every season |
| `yearly_trade` | 11% | `build_links` (a multi-source land and sea search over the known land) and `build_bridges` |
| The group loop (food, crafts, births and deaths) | 9% | `econ_crafts` → `prospect` → `season_weather` |
| `yearly_peoples` | 6% | |
| `challenges::Board::refresh` | 5% | |
| `survival_moves` | 5% | |
| `land_use`, `yearly_settlements`, `yearly_living`, `seasonal_ground`, pioneers, voyagers, voices, problems, outlooks | 2–4% each | |
| Heap allocation and thread waits (system DLLs) | about 22% (self) | spread across the above |

No single system dominates. Halving any one of them saves at most about a sixth of the year.

## What changed

- **The time bar shows the pace that time really keeps.** `SimRunner` measures the clock's advance over each second of running time (`Snapshot::achieved_years_per_second`, `achieved_years_per_second` in the game state). When it falls below 80% of a speed of a year a second or more, the time bar shows the real pace in amber, for example "3.1 years/s", with the chosen speed in its tooltip. It returns to the speed's name above 90%. The measure resets on pause, speed change, load and new planet, so it always describes the current setting.
- **Trade costs less, with the same history.** In `seasonal_trade`, routes and paths are moved instead of copied, their buffers are sized once, and each village's search for food from its trading partners runs on the worker threads; every village writes only its own options. `land_way` stops its search once the destination's days are final instead of searching 80 days in every direction. Seed 1's save at year 1100 is byte-identical to the base build's.
- **Tools for the next round.** `--pace-check=<seconds> --save=<path>` (`game/scripts/pace_check.gd`) prints the chosen speed, the achieved pace and the time bar once a second in the running game. The native diagnostic `where a saved world's years go` (`sim/tests/sim/save_cost_test.cpp`) times a tick and its snapshot and samples the sim's call stacks; `tools/profile-samples.py` names the samples.

### Results

| Measure | Base | After |
|---|---:|---:|
| ms per simulated year, seed 1 at year 1000 (1,405 villages, native) | 115 | 105 |
| ms per simulated year from the year-1500 save (3,000 villages, native) | 308 to 318 | 281 to 286 |
| `seasonal_trade` per year at year 1500 | 103 ms | 82 ms |
| Pace in the game at 30 years/s, year-1500 save | not measured on base | 3.0 to 3.3 years/s |
| Time bar at that pace | "30 years/s" | "3.1 years/s", in amber |

This is a 7 to 10% gain. It does not meet the goal of 30 years/s for large worlds, and identical-history changes of this kind cannot: the cost is spread over about twenty systems.

## Verification

- Seed 1 from the commit to year 1100 (`planetwide timeline (diagnostic)`, `SOCIETAS_SAVE_AT=1100`): the save is byte-identical between the base and new builds, checked before and after removing the temporary phase timers.
- The in-game pace check above, on the new build with the year-1500 save. Godot did not exit after the run printed its results; it hung at shutdown and was stopped. Earlier project notes record shutdown crashes after tool runs, and this run did not test whether the hang predates this change.
- Native suite and smoke/flow test: see the handoff for this branch.

## The paths chosen

Reaching 30 years/s at 3,000 villages needs about a tenfold cut. On December 19 the owner chose all three structural paths, in this order:

1. **Per-village work on the worker threads, with the same history.** Make `SocietyWorld`'s lazy caches safe to read from many threads, then run the per-village passes side by side and apply their effects in village order.
2. **The trade network once a year instead of every season** (the largest system). Routes and suppliers would be chosen at the harvest, and each season would carry goods along them with that season's stores and weather. This changes outcomes, so scripted seed-1 tests that pin exact results need new expected values.
3. **Distant or settled regions simulated as aggregates (level of detail).** Villages in a stable region far from the player's attention would be stepped as one population with one economy and expanded back into villages when something happens there or the player looks. This is the only path whose cost stops growing with the number of villages. It changes history and how much detail exists away from the player.

## Path 1: per-village work on the worker threads

### What changed

- **Thread-safe world caches.** A new `CellOnce<T>` (`sim/core/include/societas/util/cell_once.h`) holds a value per cell that any thread may fill the first time it is read. Land yields, weather points, travel days and river-crossing days use it. Weather years live in a locked map with a lock-free path for the current year, trimmed between seasons. Event flows are behind a reader-writer lock. `rings()` keeps its visit stamps per thread. Landmasses are worked out when the world is built.
- **Searches on any thread.** `SocietyWorld::ThreadSearch` gives a thread its own search scratch space while it lives, so `search()`, `trade_search()`, `path_back()` and the results read back work side by side.
- **Passes split into a parallel read and an ordered apply.**
  - `survival_moves`: each band's search, the season's outlook at every cell a band could camp on, and each band's view of each camp. Which cells are free and a host's aid are still weighed in turn.
  - `send_pioneers`: each candidate village's search. The choice and founding stay in order.
  - `yearly_settlements`: each growing place's candidate fields. Claims stay in order.
  - The season's group loop: each group's weather and the rock beside each group (`prospect`).
  - `seasonal_trade`: whether each delivery's route already runs the way asked, and the four "who makes this good" searches.
- **Cheaper lookups.** `Society::group(id)` guesses the index by interpolation before a binary search. `near_known` rules out most regions with a dot product and keeps the exact distance test at the edge.

### Results

| Measure | Round 1 | Path 1 |
|---|---:|---:|
| ms per simulated year from the year-1500 save (3,000 villages, native, profiler running, 3 interleaved runs on a quiet machine) | 286 to 303 | 243 to 248 |
| A tick and its snapshot, same runs | 317 to 331 ms | 272 to 283 ms |
| Pace in the game at 30 years/s, year-1500 save (`--pace-check=20`) | 3.0 to 3.3 years/s | 3.4 years/s (69 years in 20.1 s, 3,272 villages at the end) |
| Seed 1's save at year 1100 | byte-identical to the base build's | byte-identical to the base build's |

Path 1 takes about 16% off the year. With round 1, a year at 3,000 villages costs about a fifth less than on `main`, with exactly the same history. Earlier runs during the day, under heavy background load on the reference PC, put both builds 20 to 30% slower and the gap anywhere from 5 to 15%. The interleaved runs on a quiet machine above are the fair comparison.

The gain is smaller than path 1's estimate. After these changes, no serial part dominates the year at 3,000 villages. `seasonal_trade` is about 30% of it, but its remaining serial work is spread over route bookkeeping, hash maps and freeing each season's containers. The rest is about twenty passes of 2 to 7% each. Heap allocation and thread waits are about a fifth of the sim thread's own time.

## Path 2: tried, measured and reverted

Line-level sampling of `seasonal_trade` at year 1500 splits its time like this:

| Stage | Share of `seasonal_trade` |
|---|---:|
| Choosing suppliers and routes (searches, options, partners, choices) | 32% |
| Carrying goods (asks, deliveries, route records) | 23% |
| Freeing the season's containers, and the storm attribution | 16% |
| "Who makes this good" searches | 8% |
| The network for the season, and setup | 13% |
| Closing routes and buying habits | 6% |

Only the first stage can move to once a year, because goods still travel every season. That is about 10% of the year, not the quarter the first estimate assumed. Two versions were built and measured:

- **Choosing all suppliers at the harvest** saved about 6% of the year. It broke designed play, not just pinned numbers. The Flame puzzle's scores and its handoff timing (who is fed, how many share the fire, whether the reward is earned) changed. So did the steered-weather scenario where rain at Lilada spares the river at Paidavai. Unit tests that expect a new supplier within the season failed as well.
- **Choosing food every season and other goods at the harvest** saved about 4% of the year. It still changed the Flame handoff puzzle's outcome.

Both were reverted. A gain of 4 to 6% does not justify changing a designed challenge, and re-pinning the Flame puzzle's expected values would hide a change in how it plays. Path 2 is set aside unless the owner wants the trade rhythm changed for its own sake.

## Path 3: far regions as aggregates

### The design (owner's answers, December 19)

1. **When a region aggregates:** when it is far from the camera.
2. **What an aggregate keeps:** population, stores, practices, peoples and contacts, and trade with neighbouring regions.
3. **What happens there:** records and challenges continue; voices do not. The camera must be near a region to use a tool there.
4. **How it expands back:** when the player looks there or an event lands there, its villages are simulated in full again, where they were.

### What changed

- **Regions and the view.** `sim/aggregates.h` and `sim/aggregates.cpp` use the world's region grid (`SocietyWorld::regions()`, about 220 km cells). Four times a second, the game sends `SimCore::set_view` two things: the point the camera looks at (`rig.target`) and how far the screen reaches over the ground from it (`CameraRig.reach()`). The reach is the farthest corner or edge midpoint on the globe, or the horizon where the screen looks past it. `SimRunner` applies the view between ticks.
  - A region whose centre is within the reach plus 150 km, and never less than 400 km, is in full at once. The reach counts to 1,000 km at most (`kMaxReachKm`, the owner's cap of December 19), so zoomed far out the land beyond 1,150 km lives as aggregates, still drawn where it is.
  - One more than 200 km beyond that becomes an aggregate.
  - Between the two, a region stays as it was, so regions do not flicker at the edge.
  - Every region decides, with villages or not, and each season every village is marked `Group::merged` from its region.
- **What keeps a region in full.** A region stays in full for 20 years after an event lands in it. The events are records of upheaval, war, the player's interventions, moved rivers and reshaped ground; `Society::add` queues their places. A region also stays in full while it holds a Flame branch, a shared fire's home or a reserve charter's member, so designed challenges play out in full wherever they are.
- **An aggregate's season** (`aggregate_season` in `society.cpp`). Each village gathers, sows and harvests what its land gives in a normal season, with the same formulas as a village in full. It eats, its stores spoil, and it grows or loses people to hunger by the same rules. It has no weather, crafts, band moves or route searches. Its trade routes stay open as they were, but they are not aged, closed or searched again.
- **An aggregate's harvest** (`aggregate_harvest`). Within each region, food moves to close half of each village's gap to the region's stores per person. A region short of food draws on neighbouring regions with stores to spare, losing a quarter on the way. A region that loses 2% of its people to hunger in a year enters the record as "Famine in the lands around …", at most once a decade.
- **New villages.** Crowded villages split, pioneers go out, the hungry leave and ports send voyages, by the same rules as in full. A village that is hungry in an aggregate weighs where to go by a normal season. A village founded in an aggregate region starts as its parent lives: the same home, way of life, crop and herd. In a region in full it starts as a band, as every new group does.
- **Peoples and contacts.** Aggregated villages are joined to their own people within their region and its neighbours without a route search. Peoples there do not drift apart. Contacts already made stay.
- **What is skipped for aggregated villages.** Voices (every source, including calm-times and new-craft voices), the season's outlook, living resources' taming and spreading, and trade links. Problems are still worked out for every village, so the challenges keep counting aggregated places.
- **Tools.** `out_of_reach` refuses a tool on an aggregated region, including empty land far from the view: "Too far from the view: bring the camera nearer to use a tool here." Planet-wide tools are unaffected.
- **Not saved.** The aggregate state is rebuilt from the view; an aggregate's villages are saved as whole villages. A loaded game starts in full and aggregates again once the game sends its view.
- **With no view set** (native tests, scripted runs, `planetwide timeline`), nothing aggregates, and seed 1's year-1100 save stays byte-identical to the base build's.
- **One change that keeps the same history.** `describe` (the cause and advice of a problem) looked each member village up by scanning every village. It now uses `Society::group`.

### Results

**Correction.** The first version of this section reported 10.5 years/s in the game, against 3.4. That was measured with the save's own camera, which opens on the globe looking at 15° N, 0° E: more than 8,000 km from nearly every village, so nearly everything was aggregated. The `--home` runs below look at the homeland, where most of the villages are. They are the fair measure.

Native timings from the year-1500 save (2,882 villages), 20 years, `SOCIETAS_VIEW=home` and `SOCIETAS_REACH` in km (save_cost_test.cpp). Rows are from interleaved runs; numbers within a row are repeats.

| Build | No view | Close view (400 km in full) | Reach 1,000 km | Reach 2,000 km |
|---|---:|---:|---:|---:|
| Path 1 | 243 to 248 ms (earlier runs) | — | — | — |
| Path 3, first version (fixed 600/800 km; no founding) | 231 to 232 ms | 143 ms (1,629 of 2,890 aggregated) | — | — |
| Path 3, with founding and the reach | 231 ms (unchanged history) | 148 ms (2,164 of 3,014 aggregated) | 191 to 197 ms | 220 to 222 ms |

The game at 30 years/s (`--pace-check=15 --home --zoom=<globe radii>`), looking at the homeland. The middle column is the reach with no cap; with the 1,000 km cap, the farther views ran faster:

| Camera distance | Screen reach | Years a second, no cap | Years a second, 1,000 km cap |
|---|---:|---:|---:|
| 0.0005 (about 3 km) | 175 km | 5.7 | 5.6 |
| 0.004 (about 25 km) | 367 km | 5.4 | 5.3 |
| 0.02 (about 130 km) | 884 km | 4.4 | 4.5 |
| 0.1 | 921 km | 4.5 | 4.3 |
| 0.5 | 3,082 km | 4.0 | 4.9 |
| 2.2 (the globe) | 7,983 km | 3.8 | 5.0 |
| Path 1, any camera | — | 3.4 | 3.4 |

Below the cap, the two builds behave the same; their differences there (up to 0.2 years/s) are run-to-run noise.

- **Where the gain is.** Most of seed 1's villages are within about 1,000 km of the homeland. Looking at them puts them in full; without the cap the reach put them all in full from orbit. Aggregates speed up the parts of the world the player is not looking at; a world whose people are spread over continents gains more than this one.
- **The low camera sees far.** At 130 km, the tilt toward the horizon gives the screen a reach of about 900 km.
- **What a fully aggregated world still costs.** About 93 ms a year: the challenge board, problems, the yearly peoples pass and trade bookkeeping still go over every village. Founding adds to it through voyages' sea searches (about 4% of the year) and land use worked out again as villages are founded (about 5%).
- **Village growth.** With founding, aggregated regions grow in villages much as in full: 3,014 villages after 20 years with the view on the homeland, against 3,050 with every region in full and 2,890 before founding. In a full world most new villages come from the hungry leaving (212 in 20 years), then pioneers (60) and splits (40).

### Verification

- `sim/tests/sim/aggregates_test.cpp` (8 cases):
  - with no view, nothing aggregates;
  - a far region aggregates and a near one does not;
  - the far village stays in its cell and its population changes;
  - it speaks no voice;
  - moving the view brings it back in full at once, in place;
  - a tool is refused far from the view and allowed near it;
  - a myth record leaves a region aggregated, while an upheaval record wakes it for 20 years;
  - famine in an aggregate enters the record;
  - an aggregated village saves and loads as any other;
  - a crowded aggregated village founds a settled village near by;
  - zooming out past a region brings it in full, the reach counts no farther than 1,000 km, and zooming in lets a region aggregate again.
- Seed 1's year-1100 save with no view: byte-identical to the base build's.
- The native suite: 480 of 480 cases passed.
- `tools/smoke-test.ps1` with the flow test: passed.
- The in-game pace checks above. Godot exited cleanly each time.

### Known limits

- **History now depends on where the player looks.** Two players with the same seed see different histories away from their views. Replays and scripted tests that set no view are unaffected.
- **Close views over a crowded homeland gain least.** The 400 km floor and the screen's reach keep most of seed 1's villages in full, so the game runs at 4.3 to 5.6 years/s there.
- **Zoomed far out, villages on screen beyond 1,150 km are aggregates.** They are drawn where they are, but they speak no voices, and a tool can't be used on them until the camera comes nearer.
- **A village founded in an aggregate skips the band years.** It starts settled, as its parent lives.
- **Not every event wakes a region.** Raids, outbreaks and famine do not; upheaval, war and the player's own works do.
- **Trade routes into an aggregate are frozen**, not closed: they neither age nor reroute until the region is in full again.
