# Towns and Cities

Part of [the next level](the-next-level.md), Settlements track, assignment 5. Playtest finding 3: "Villages should grow into towns and cities that span many places under one name."

The brief this sprint started from is in the history of this file (`towns-and-cities-kickoff.md` at `23cc26b`). Source commit: `23cc26b` (main). Built on Windows with Godot 4.7.2. Not committed.

## The player experience

A village at a confluence becomes a town when it holds 5,000 people and is a market, a port, a chief's seat, a crossing or a shrine. With more people and roles it becomes a city and rarely a great city. It takes in neighbouring cells as quarters along its rivers, roads and coast, and keeps the name it had as a village. Most places never grow that far: the land runs out, a larger town stands too near, or trade passes them by. A town that loses its people for ten years, or its trade for longer, falls back. A city whose people cannot fill its quarters gives them up one a year, and each empty quarter becomes a ruin with its own history.

The player sees this in the record (a Settlement entry for each change of rank, each quarter left and each village taken in), in a notification for the first town and for each place's first rise to city or great city, in the place's tooltip (its name, its rank and its people, then "100,236 people · a market, a chief's seat and a crossing"), close up (rows of houses round the square, compact quarters on the cells it holds) and at regional zoom (a tint on every cell of the footprint). Anything the world named, the player can rename: `R` over a place, the land's region, a volcano or a broken fault, and **Rename** beside a Great Person in Acumen.

## Decision

Connie (Dec 13): the largest footprint may be 37 cells (three rings of neighbours, about 170 km across), with a barrier that makes each further cell harder to take, so that not every settlement becomes a 37-cell metropolis. The kickoff had assumed 19. The barrier is described under [Growth](#growth).

## The model and why

**A settlement is a group that grows past one cell.** `Group` gained a `name`, a `rank`, its `roles` and an `extent` (the cells beyond its own that it holds), with the bookkeeping for when its rank changed and when it last gave up a cell. The rules are in [settlements.h](../../sim/core/include/societas/sim/settlements.h) and [settlements.cpp](../../sim/core/src/sim/settlements.cpp), run once a year at the harvest after the land's yearly step.

The kickoff offered a separate `Settlement` that owns groups. Growing the group was chosen because:

- the food, trade, culture, war and record rules already work on groups, and none had to learn a second kind of place;
- a city is one trade node, one polity member and one voice, as a real city's market is one place to its neighbours;
- fewer, larger places are cheaper than many villages (see [Costs](#costs));
- the save change is small (a few fields a group).

The footprint's cells count as the group's land (`culture_land`), so a town that spreads farms more; they count as claimed (`group_cells`) so no other group settles on them, and as the people's own land in `land_use` (with their neighbours as its reach).

## Ranks and their thresholds

| Rank | People (the whole district) | Roles | Farthest ring it may hold | Source |
| --- | --- | --- | --- | --- |
| Town | 5,000 | 1 | 1 (7 cells) | Bairoch, *Cities and Economic Development* (1988): 5,000 as the urban threshold |
| City | 20,000 | 2 | 2 (19 cells) | de Vries, *European Urbanization 1500–1800* (1984); Chandler, *Four Thousand Years of Urban Growth* (1987): cities of 10,000 to 40,000 |
| Great city | 100,000 | 3 | 3 (37 cells) | Modelski, *World Cities: −3000 to 2000* (2003): 100,000 for the great cities of the medieval world |

**Bend:** a group is a district about 28 km across with its farmers counted, so these are the district's people, not the walled town's. Below a town the old visual score still separates camp, hamlet and village, now capped at village: age and trade alone no longer make a town.

A rank rises at once and falls only after the place has been short (people below three quarters of the threshold, or too few roles) for ten years on end (`kRankMemoryYears`): one bad harvest or a quiet year at market takes nothing away.

**Roles**, decided each year:

- **Market:** goods in and out averaging 3,000 a year over about fifteen years (`trade_avg`, `kMarketYears`) to become one; to stay one, 2,000 in the last year or on that average. An absolute amount: a market is a place where goods change hands, whatever its size. The average is there because trade here follows need: food goes from plenty to hunger, so a market's year can be quiet for a decade while its region is well fed (see [Rank churn](#rank-churn)).
- **Port:** a sea link, kept while the place is on the coast and its people sail.
- **Seat:** the chief's seat of its people.
- **Crossing:** where two rivers meet, or on a great river (50 km³ a year or more, too wide to wade) where three or more land links meet.
- **Shrine:** within 40 km of a story its people tell that blesses the place.

## Growth

Once a year a crowded town (crowding at the splitting threshold) may take one neighbouring cell from the edge of its footprint. It needs all of these:

- **People for one more cell.** n cells ask 2,000 × n^1.5 people: settled area grows as people to the power 2/3 (Ortman, Cabaniss, Sturm and Bettencourt, "The Pre-History of Urban Scaling", *PLoS ONE* 2014). Two cells ask 5,700 people, seven 37,000, nineteen 166,000 and thirty-seven 450,000.
- **A rank that reaches that ring.** A town holds only its first ring, a city its second and a great city its third.
- **No larger town within 36 km × √n** of its core, for the n cells it would hold: 51 km for two cells, 95 km for seven, 157 km for nineteen and 219 km for thirty-seven. Christaller's central places (1933) stand about √3 farther apart at each higher order (21, 36, 62, 108 and 187 km).
- **Not soon after giving a cell up:** 25 years (`kRegrowYears`).

The cell it takes scores by its farm yield, times 1.5 on a river, 1.3 on the coast and 1.3 on a road, times its compactness (neighbours already held) and a preference for the inner ring, with a seeded jitter. A village of the same people on that cell, smaller than the town, settled and not on the move, becomes a quarter: its people and goods join the town, its Great People move with them, and the record says the town took it in. A village of another people is never taken in, and its cell is never taken.

Together these make each cell harder to take than the last, which is the barrier Connie asked for: on seed 22 at year 1500, 201 of 512 ranked places still hold one cell and the widest holds 16 of its 37.

## Decline

A place whose people fall below 0.8 × 2,000 × n^1.5 for its n cells, or whose outermost ring is beyond what its rank may hold, gives up one cell a year: the outermost first, the last taken first among equals. Each cell given up leaves a ruin under the [Ruins That Remain](ruins-that-remain.md) rules (`RuinCause::Decline`, kept at town level, "Quarter left as the town shrank") and a record entry, "A quarter of X stands empty". A place emptied by war or hunger ends as before. A group that relocates in a famine gives up its footprint and its rank, leaving no quarter ruins.

## Names

A place is named when it is founded (`place_name`: the people's speech, seeded by the world, the people and the group), or at its first harvest for a group from an older save. The name never changes with rank or footprint. A village taken in loses its name to the larger town that takes it in (a smaller town never takes in a larger village).

### Renaming what the world named

The player can rename everything the world names, not only places (Connie, Dec 13). `R` (the `rename` action in [controls.gd](../../game/scripts/controls.gd), rebindable) renames what the pointer is on, in this order:

| Pointer on | Renames | The tooltip shows |
| --- | --- | --- |
| A settlement | the place (`NameKind::Place`) | "{rename}: rename" after its sentence |
| A volcano, or a fault that has broken | that feature (`Volcano`, `Fault`) | its name and "{rename}: rename" |
| Any other land | the region it lies in (`Region`): every place named "of" that region follows | |

A Great Person has a **Rename** button in the Acumen panel (`Person`), and a people is renamed on its card as before. The dialog is the one that names peoples and the species (`name_dialog.gd`, `open_rename`); the cancel key closes it.

One command does all five: `CommandType::Rename`, with the kind in `act` and the id in `speed_index`, and `SimCore.rename(kind, id, where, name)` in the bindings (`region_at(direction)` says which region a point is in). Names the player gave to regions, volcanoes, faults and Great People are kept in the society's `NameBook` ([peoples.h](../../sim/core/include/societas/sim/peoples.h)) and saved in the towns section; `region_name` and `feature_name` read it first. A rename is a Named record entry ("You call Taivai Hollowmere."). What was written before keeps the old name, as a chronicle would; tooltips and everything written afterwards use the new one.

Not renamable: a fault that has not yet broken (the player has not seen it), the transient speakers of the chronicles' voices, and a people's own words for its practices (words, not names).

## What changed in food, trade and culture

- **Food.** A town's footprint is its land: it farms every cell it holds, so a crowded town that grows feeds more people instead of sending them away. A share that moves for hunger is now capped at what its new land feeds (a capped move no longer empties a city onto one cell).
- **Trade.** Unchanged in its rules. A city is one trade node, and its links and goods decide its market and port roles. Rank replaces the old score where trade read "town" (a town may stay dense on food brought in; a town's founders settle along its river).
- **Culture.** Unchanged. The chief's seat and the people's blessed stories give the seat and shrine roles.

## Saves

`Simulation::kSaveVersion` is 30. A new appendix section (`Society::save_towns`, `load_towns`) holds each group's name, rank, best rank, roles, the year its rank changed, the year it last gave up a cell, when a fall in rank began, its trade over the years, whether the player renamed it, and its footprint; then the `NameBook` (the names the player gave to regions, volcanoes, faults and Great People). A save from version 29 loads: its places are named after loading and ranked at their first harvest, without announcing every town in the world at once, and each place's last year of trade stands for its average. The corruption tests and the version fixture were updated for the new section.

## Prove it

### Long runs to year 1500

`sim_tests.exe -tc="towns timeline*" --no-skip` with `SOCIETAS_SEED`, `SOCIETAS_MAP` and `SOCIETAS_SAVE_AT` ([settlements_test.cpp](../../sim/tests/sim/settlements_test.cpp)); maps drawn with `py -3.12 tools/towns-map.py <csv> <png>`.

| Seed 1 | People | Groups (cells) | Towns | Cities | Great cities | In towns and cities | Widest |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 700 | 0.44 M | 304 (320) | 11 | 2 | 0 | 42% | 11 |
| 1100 | 4.7 M | 1,534 (1,690) | 87 | 9 | 0 | 33% | 11 |
| 1300 | 8.3 M | 1,971 (2,292) | 188 | 19 | 0 | 40% | 11 |
| 1500 | 10.3 M | 2,650 (3,076) | 241 | 24 | 0 | 42% | 12 |

| Seed 22 | People | Groups (cells) | Towns | Cities | Great cities | In towns and cities | Widest |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 700 | 2.1 M | 1,081 (1,158) | 31 | 6 | 0 | 35% | 12 |
| 1100 | 9.5 M | 2,491 (2,917) | 214 | 18 | 1 | 48% | 14 |
| 1300 | 13.9 M | 3,086 (3,771) | 332 | 27 | 1 | 52% | 15 |
| 1500 | 20.1 M | 3,678 (4,707) | 468 | 43 | 1 | 54% | 16 |

**Where they stand, against the farmland near people** (share of each on a river, on the coast, where rivers meet, on a great river of 50 km³ or more), year 1500:

| Seed 1 | River | Coast | Confluence | Great river |
| --- | --- | --- | --- | --- |
| Farmland near people (7,873 cells) | 25% | 8% | 3% | 1% |
| Villages (1,838) | 42% | 9% | 4% | 3% |
| Towns (241) | 35% | 25% | 11% | 5% |
| Cities (24) | 38% | 75% | 29% | 0% |

| Seed 22 | River | Coast | Confluence | Great river |
| --- | --- | --- | --- | --- |
| Farmland near people (11,432 cells) | 45% | 4% | 7% | 4% |
| Villages (2,447) | 62% | 5% | 9% | 5% |
| Towns (468) | 70% | 11% | 23% | 19% |
| Cities (43) | 91% | 23% | 53% | 33% |
| Great city (1) | yes | yes | no | yes |

Cities stand on rivers, coasts and confluences several times more often than the land round them: on seed 1, 75% of cities are on the coast against 8% of farmland and 29% at a confluence against 3%; on seed 22, 53% at a confluence against 7% and 33% on a great river against 4%. The roles of the towns at 1500: seed 1 market 208, port 78, seat 3, crossing 38; seed 22 market 336, port 66, seat 4, crossing 193. No shrine arose on either seed.

Footprints at 1500 (cells: places of town rank or above): seed 1 `1:118 2:53 3:29 4:11 5:16 6:24 7:9 8:2 9:1 12:2`; seed 22 `1:201 2:113 3:35 4:36 5:43 6:31 7:29 8:5 9:3 10:5 11:2 12:3 13:1 14:3 15:1 16:1`.

The largest on seed 22 is Hadabi, a city of 136,011 people on 16 cells at a confluence (a market and a crossing, not a seat, so not a great city); the one great city is Balish, 112,404 people on 14 cells on a 192 km³ river at the coast (a market, a port, a seat and a crossing), a great city since 725. Seed 1 has no great city at 1500: its largest are Veikim (93,332 people on 12 cells, [below](#one-place-as-a-village-a-town-and-a-city)) and Paideish (90,160, a seat, a city since 978).

![Seed 1 at year 1500](towns-and-cities/map_seed1_y1500.png)
![Seed 22 at year 1500](towns-and-cities/map_seed22_y1500.png)

### Rank churn

The first version made a market of any year with 3,000 goods and unmade it after a year under 2,000. Towns then fell and rose on their trade: 142 falls from town on seed 1 over 1,500 years, 134 of them a lost market, and 28 of the 65 returns came within ten years of the fall. Trade here follows need (food goes from plenty to hunger), so a market's year can be quiet for a decade while its region is well fed. Route links did not tell towns from villages (both a median of 6 at seed 1's year 1500); goods traded did (towns 4,502 a year at the median, villages of 4,000 people or more 407). So the market stayed a test of trade, and gained a memory of it: `Group::trade_avg`, the goods of the last fifteen years or so (each year moves it a fifteenth of the way to that year's trade).

| | Falls from town | Places that fell | Fell twice or more | Back within 10 years | Median years down | Cities fell to town |
| --- | --- | --- | --- | --- | --- | --- |
| **Seed 1**, one year's trade | 142 | 86 | 21 | 28 of 65 | 12 | 24 |
| Kept on the average | 110 | 67 | 22 | 25 of 57 | 15 | 12 |
| Made and kept on the average | 30 | 29 | 1 | 1 of 7 | 47 | 6 |
| **Seed 22**, one year's trade | 340 | 142 | 68 | 66 of 226 | 22 | 55 |
| Kept on the average | 286 | 153 | 63 | 43 of 159 | 26 | 33 |
| Made and kept on the average | 117 | 74 | 24 | 8 of 66 | 40 | 5 |

Keeping the market on the average alone (made in one busy year of 3,000, kept while the year or the average held 2,000) left the quick returns: a place that had just lost its market had an average a little under 2,000, and one busy year made it a market and a town again. Making it on the average as well (3,000 on the average, kept at 2,000) ends that: a town falls when its trade has gone for good, and comes back only when trade has come back for years. It costs some towns: at 1500, 241 towns and 24 cities on seed 1 against 267 and 28 (and no great city against one), 468 and 43 on seed 22 against 495 and 60. The other falls are for want of people (6 and 26).

### A city that shrinks, and its ruin

On seed 1, Kaiveiveish became a city in 633 and fell to a town in 984, and in each of the six years after gave up a quarter beyond its first ring (984 to 989). Seed 1 kept 38 quarter ruins at 1500 and seed 22 23 (more were left and have since worn away or been settled again). The youngest decline ruin of the seed 1 save at 1300 (a quarter of Liti, left in 1288 in the year Liti ceased to be a town) and its tip:

![A quarter left as the town shrank](towns-and-cities/decline_ruin.png)
![Its tip](towns-and-cities/decline_ruin_tip.png)

### One place as a village, a town and a city

Veikim, at a confluence on seed 1, by `--towns-shots=<dir> --save=<save> --group=1095` ([towns_shots.gd](../../game/scripts/towns_shots.gd)) on the run's own saves: a village of 3,038 at 1200; a town of 6,687 with one quarter at 1240 (the 1240 save was written by a second run, which matched the first at year 1200 to the person); a city of 36,993 on 6 cells at 1300; a city of 93,332 on 12 cells at 1500, the largest place on seed 1 (a market and a crossing, short of the three roles a great city asks).

| Village, 1200 | Town, 1240 |
| --- | --- |
| ![](towns-and-cities/veikim_1200_village.png) | ![](towns-and-cities/veikim_1240_town.png) |
| **City, 1300** | **City, 1500** |
| ![](towns-and-cities/veikim_1300_city.png) | ![](towns-and-cities/veikim_1500_city.png) |

At regional zoom every cell a place holds is tinted, so a city's extent shows among its villages ([1300](towns-and-cities/veikim_1300_regional.png), [1500](towns-and-cities/veikim_1500_regional.png)).

The look: a town's homes stand in rows along short lanes round its square (Town 24 homes, City 46, Great city 76), and each cell of its footprint has a compact quarter with a well and a lantern (a market in every third quarter of a city), up to 14 quarters and 200 homes. They use the people's own house kit and variants ([places_view.gd](../../game/scripts/places_view.gd)). A first version laid the rows only for legacy groups, so no real town got them; and the clearance test rejected most row houses, because the world-space box of a turned house on a sphere is far wider than the house. Row houses now claim the middle half of their box (`ROW_CLAIM`), still yielding to everything else.

### Costs

**On the planetwide save** (seed 1 at year 1301, 2,200 groups, 7.5 million people, version 29, loaded by both builds; `sim_tests.exe -tc="cost of a saved world*" --no-skip`, [save_cost_test.cpp](../../sim/tests/sim/save_cost_test.cpp)), runs alternated on a quiet machine:

| | Snapshot median (20 snapshots) | Simulated years a second, next 100 years |
| --- | --- | --- |
| Before (`23cc26b`) | 11.9 ms, 8.8 ms | 4.40, 4.48 |
| After | 12.1 ms, 9.6 ms | 4.71, 4.65 |

The snapshot cost is within run-to-run noise and the simulation is about 5% faster: the next century ends with 2,236 larger groups instead of 2,509.

**Over a whole history** the larger worlds cost more: seed 22 took 51.7 s for its last century against 35.0 s before, with 20.1 million people instead of 14.7 million. The towns step itself is not the cost: timed on the first version's seed 22 save at 1500 (3,827 groups, before the market's average) it took 7.5 ms a simulated year of 506 ms (1.5%). Whole runs to 1500: seed 1 11.7 simulated years a second, seed 22 5.2. On that save a snapshot takes 28 ms (median).

## Checks

- Native suite: 390 passed, 0 failed, 54 skipped (diagnostics), on the final build. New tests in [settlements_test.cpp](../../sim/tests/sim/settlements_test.cpp): growth (a crowded seat town takes one cell a year and farms it; a town keeps to its first ring; each cell asks more people; a town too small for the next cell waits), taking in a village of its own people and never one of another, central reach, decline one cell a year with its ruin and record, ranks and roles with the ten-year memory, a market made and kept on its trade over the years (and an older game's markets kept on its last year), names through every change, save and load of towns with a footprint cell out of range refused, and a game's towns through `Simulation` save and load with every kind of rename (place, region, volcano, fault, Great Person) surviving it, and bad rename commands refused.
- Changed tests: the settlement-level test in `trade_test.cpp` now expects a full, old market to score a village (a town is a rank), where it expected a town; the old "long settled and trading is more built up" comparison is now an equality at village. `trade_scale_test.cpp`, `society_loop_test.cpp`, `made_up_land.h` and the save-corruption tests in `society_test.cpp` and `simulation_test.cpp` follow the new levels and section.
- Smoke and flow tests (`tools/smoke-test.ps1 -NoBuild`): passed on the final build. The flow test renames a people, a place and a region, opens the rename dialog and closes it with the cancel action. A first run failed the repository's rule that no game script checks a key code (the dialog closed on `KEY_ESCAPE`); it now uses the `cancel` action.
- The Ruins That Remain view check (`tools/ruins-that-remain.ps1 -NoBuild -Stages check`): passed, 0 problems at the save and 200 years later. It ran before the last sim change, which only seeds the market average in a game loaded from version 29; its saves are written fresh at version 30, so that change does not reach it. The long runs and captures are the same build's. See [Ruin check fixed](#ruin-check-fixed).

## Known limits

- **Some towns still fall on their trade** (24 of 30 falls on seed 1, 91 of 117 on seed 22) and a few come back, but now decades apart (see [Rank churn](#rank-churn)). They are record entries, not notifications.
- **No shrine** arose in either run, and **seats are rare** (3 and 5 towns): ranks above town rest on market, port and crossing.
- **Great cities are rare**: one on seed 22, none on seed 1 at 1500. Footprints stop well short of 37 cells (widest 12 and 16); the land, the people's spread and the rule of central reach set the limit before the rank does.
- **Villages are rarely taken in** (2 on each seed in the record at 1500): the cells a town grows into are seldom held by a smaller village of its own people.
- **Quarters take the core's biome and look**; a city emptied by war marks only its core as a ruin.
- **Larger worlds run slower.** The new histories hold more people (seed 22 at 1300: 13.9 million against 10.8 million, 3,086 groups against 3,109, 15 peoples against 11), and a century there costs 40.6 s against 27.5 s, about 50% more per group. The towns step is 1.5% of a year; what else grows with these worlds was not found. The planetwide save, the same world for both builds, runs 5% faster.

## Ruin check fixed

`tools/ruins-that-remain.ps1 -NoBuild -Stages check` failed on `main` before this sprint: after 200 years the view laid out no ruin slots (base `23cc26b`: 384 marks, 0 laid out, 768 problems). The view was not at fault. A war or an eruption that stops time calls `show_problem`, which takes the camera to the place; when the place lies outside the close-up, the game goes to the orbit view, and the places view clears itself while the close-up is inactive. The check then counted the empty view. The check driver ([ruin_shots.gd](../../game/scripts/ruin_shots.gd), `_check`) now goes back into the close-up and to the camera where it began before the second count, as a player would. It then waits for the whole layout (a snapshot waiting in `_due` or `_layout_due`, a batch on the worker, jobs left) before counting: the old wait ended as soon as no jobs were queued, which is also the moment before a new layout starts, and a first fix that only came back to the close-up counted the slots of the last layout (13 problems: marks of 1299 and 1300 not laid out, slots of marks resettled since 1222). It allows 600 s of wall time to advance the two centuries (it was 240 s, which this sprint's larger worlds did not always reach). The game itself was right: entering the close-up calls `SocietyView.replace`, which lays the places out again even while paused.

With the fixed driver and the market's average, the scripted seed 22 saves written again:

| | Marks | Drawn | Ruin slots | Sites | Problems |
| --- | --- | --- | --- | --- | --- |
| At the save (year 1100) | 384 | 384 | 384 | 349 | 0 |
| 200 years later (year 1301) | 384 | 384 | 384 | 325 | 0 |

## Frame cost of the denser towns

`tools/benchmark.ps1 -NoBuild -Part2Save <seed 1 y1500> -Only "close-up"` (measured on the first version's save, before the market's average) (2560 x 1440, High, Ryzen 7 7800X3D and Radeon RX 9070 XT), with the town rows and quarters, and with them switched off in `places_view.gd`:

| | Average | 1% low |
| --- | --- | --- |
| With (three runs) | 102.0, 95.8, 103.2 fps | 33.9, 34.8, 34.3 fps |
| Without (two runs) | 105.3, 105.9 fps | 36.9, 35.7 fps |

About 4% of the average and 2 fps of the 1% low. The 1% low near 35 fps is this late world's in either case.

## What the next sprints should know

- **City art.** `_core_rows` and `_quarters` in [places_view.gd](../../game/scripts/places_view.gd) are the places to replace with streets, walls and civic buildings. Each quarter is its own chunk (it culls and takes its level of detail on its own). The group's `footprint` (unit directions of its cells), `roles`, `name` and `level` (5 for a great city, 4 a city, 3 a town) reach GDScript in the group dictionary. The regional tint is `get_built_up()` in the bindings and the `BuiltUp` layer in [society_view.gd](../../game/scripts/society_view.gd). The Blender MCP is available for new assets; this sprint used the existing house kit.
- **Fields That Fit the Land.** A town's land is all of its footprint; fields belong on the cells it holds, round the quarters.
- **A Ledger for a Growing World.** A settlement is a group with `rank >= 3`; `Simulation::settlement_footprints()` and the group dictionary give the rest. The ledger is the natural home for a place card with a rename button (`SimCore.rename` with kind 0); today a place is renamed with the rename key over it.
- **Living Resources** changes the food the footprint's cells give; the ranks read population, so they follow.
