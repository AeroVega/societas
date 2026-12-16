# A Ledger for a Growing World

Part of [the next level](the-next-level.md), Information track, assignment 8. Playtest finding 5: once the society covers a continent, the player can't tell where most people live, who is hungry, who trades and who fights.

The brief this sprint started from is in the history of this file (`a-ledger-for-a-growing-world-kickoff.md` at `8f2267c`). Source commit: `8f2267c` (main), branch `t3/ledger-growing-world`. Built Dec 15, 2026 on Windows (MinGW), Godot 4.7.2, Ryzen 7 7800X3D and Radeon RX 9070 XT. Saves: `planetwide_seed1_y1300.societas` (seed 1, year 1301, 2,200 places, 7 peoples, 7.5 million people) and `planetwide_seed1_y800.societas` (seed 1, year 801, one people, 777,000 people), both written on Dec 12 by the whole-planet work, before save version 32. Not committed.

## The player experience

The map stays the centre. Three reading tools are added in Part 2:

- **Society views.** A bar above the continent map holds nine views of the society: population, peoples, settlements, trade, food, capabilities, beliefs, speech and conflict (`Alt+1` to `Alt+9`, or the View menu). The same button or key puts a view away. The planet's own layers (true colour, temperature, rainfall and the rest) sit under **Planet** on the same bar. Each view has a legend in the corner the planet's layers use.
- **The ledger.** `F8` or `K` (or **Ledger** on the bar) opens a full-screen book with five tabs: Peoples, Settlements, Trade, Knowledge and Timeline. Every table sorts by any column (click its heading, again to reverse) and filters by name. A line above each table answers that tab's question: the largest and the hungriest place, the busiest route, and the people that most recently took up a capability. Clicking a row closes the book and flies the camera to the place. On the Knowledge tab, a row also puts that capability's spread on the Knowledge layer.
- **The outliner.** A star on a ledger row, or on a people's pinned card, follows that place or people. The followed ones stand in a short list at the top right: each shows its population, its growth over ten years, and trouble (warned, in crisis, at war, raided lately). A click flies there, and × stops following. Up to 24 can be followed, and the list is saved with the game. It hides while the record, the chronicles, the ledger or a reading is open.

## The views

Each view is drawn on the globe and on the close-up region tiles from one picture (2048 × 1024, four bytes a pixel) that a worker builds from the snapshot. It is drawn in place of the land's colour, under the relief shading, like the planet's data layers. A place's value reaches over its people's land, for up to four cells and further for a town (two rings), a city (three) or a great city (four). The nearest place wins, with the largest first. Land a people uses but no place reaches is grey.

| View | What it shows | Legend |
| --- | --- | --- |
| Population | people per km², log scale from 1 to 50,000, brighter on a place's own cells | a ramp in people per km²; grey: land used with no one on it |
| Peoples | each people's land in its colour, darker at its edge, striped where two peoples share it | a swatch per people |
| Settlements | rank (farmsteads, hamlet, village, town, city, great city), strongest on the place and fading over its reach | a swatch per rank |
| Trade | goods a year along the open routes (log scale to 2,000), coloured by the kind most carried: food, salt, metals and ores, timber and fibre, guano; bluer by sea | swatches and a ramp |
| Food | months of food ahead (none to 24), hatched red where a place is hungry now | a ramp; hatched: hungry |
| Capabilities | how many of the 14 capabilities a place uses (square-root scale, so 1 to 4 read apart) | a ramp; the Knowledge layer shows where one spread |
| Beliefs | each people's strongest belief, stronger colour the more firmly held | a swatch per belief; grey: none held firmly |
| Speech | one colour per speech family (peoples apart under 800 years still understand each other), in the colour of its oldest people, dark lines where families meet | a note |
| Conflict | land fought over in a war, raids fading over 60 years, and where raiders threaten along a contact's path | three swatches |

At regional zoom the picture's pixels (about 20 km) showed as squares, against the No Visible Hexes rule. The sharp lookup now wanders by up to two pixels along smooth noise, so edges between kinds follow wavy lines. Ramps are read from the linear sample and stay smooth.

**Decided:** a view replaces the land's colour rather than washing over it. A wash over the painted biomes made the ramps unreadable on green and desert land. The planet's layers already replace it, so both groups behave alike. The views refuse to open before the age of life and are put away when another planet loads.

## The ledger's tabs

| Tab | Rows | Columns |
| --- | --- | --- |
| Peoples | every people | population, growth (10 years), places (cities, towns, villages, camps), way of life, rule, strongest belief, peoples in contact (trade · raid · war), share hungry, capabilities used, newest capability and year, largest place |
| Settlements | every place (2,200 on the planetwide save) | people, rank, population, growth, months of food ahead, hunger, trouble, capabilities in use, goods a year along its routes |
| Trade | the 300 busiest place pairs | from, to, carried a year, the good most carried, all goods, days, by land or sea, routes |
| Knowledge | the 14 capabilities | first place (year and people), places ever, places using it now, peoples, latest place, latest people |
| Timeline | the record, newest first | year, kind, title, what happened |

The table draws only its visible rows, so 2,200 places cost the same to draw as 20. It sorts natively: numbers as `(key, row)` pairs, text as `"key\u0001row"` strings. When the window is narrower than the columns ask, all of them shrink together and their text ends in an ellipsis, so none falls off the edge.

**Left out:** charts. `society_trend.gd` already draws the population and food curves. A trend per row would need history the core doesn't keep, and growth over ten years covers the question "which cities are growing".

## The data path and its costs

Everything comes from compact data built in the core (`sim/ledger.h`) on a worker thread. Nothing is built as a per-group dictionary.

- `SimCore.society_map(view, w, h)` returns the picture's bytes. `ledger::cells` computes four bytes a cell for one view from the held snapshot; `ledger::map` lays them out through a lookup from each pixel to its cell, cached per grid and shared with the Knowledge layer. `main.gd` asks for it on a `WorkerThreadPool` task once a year of the society's time (and when the view changes), never more often than every 400 ms. The main thread only uploads the finished image into an existing `ImageTexture`.
- `SimCore.ledger_book()` returns a dictionary of packed column arrays (peoples, places, routes, knowledge) with names and directions. It is built on a worker once a season at most, and only while the ledger is open or the outliner has rows.
- `get_state` gains one small array, `society.follows` (kind and id pairs). Nothing else in the frame state changed.

**Measured** on the planetwide save, Part 2 benchmark segment "1 year/s, homeland" (30 s, `tools/benchmark.ps1 -Windowed -Profile -Part2Save … -Only "1 year/s, homeland" -SegmentSeconds 30`), 2560 × 1417. Base is `8f2267c` built in a scratch worktree with its own DLL, and runs alternated base and new. Milliseconds per call on the main thread (average / max):

| | base (2 runs) | new, True colour (3 runs) | new, Population view + 5 followed (2 runs) | new, Trade view + 5 followed |
| --- | --- | --- | --- | --- |
| `get_state` per snapshot | 0.53–0.54 / 2 | 0.51–0.54 / 2 | 0.52–0.53 / 2 | 0.51 / 1 |
| `textures` per snapshot | 2.89–2.95 | 2.83–2.95 | 2.83–2.91 | 2.83 |
| `society_view` sync per snapshot | 18.3–19.4 | 17.9–22.4 | 18.4–18.8 | 18.4 |
| society picture upload (21 in 30 s) | — | — | 1.00–1.02 / 2 | 1.02 / 2 |
| ledger refill: outliner and book (about 50 in 30 s) | — | — | 1.23–1.27 / 2 | 1.29 / 2 |
| per-frame work (all of it) | 0.15 | 0.15–0.16 | 0.39–0.40 / 4 | 0.40 / 4 |
| *off the main thread:* picture build | — | — | 19.8–19.9 (first build 280–290) | 28.4 (first 287) |
| *off the main thread:* ledger rows | — | — | 7.3–7.5 / 10 | 7.5 / 10 |
| average fps | 11.3, 12.4 | 11.6, 12.7, 12.4 | 13.4, 12.2 | 13.4 |

- `get_state` is unchanged at about 0.5 ms. It was 19 to 32 ms in [the whole-planet report](the-whole-planet.md); later work on `main` already moved the per-group dictionaries out of the frame state (`get_groups`). This sprint leaves it as it is.
- With a view and the outliner on, the main thread pays about 1 ms when a new picture arrives (once a year at 1 year a second) and 1.3 ms when the ledger's rows arrive (once a season). Both stay well under the 2 ms slices the sprint 13 note asks for.
- The first picture build is slower (about 285 ms on a worker), because it builds the shared pixel-to-cell lookup.
- The frame rate is dominated by inherited costs: `trade_apply` (42–74 ms when traffic changes), the `society_view` sync (18 ms a snapshot) and a 6.8 to 7.2 s frame in every run, base included. The new tools don't move the average; the differences between runs are noise.

## The task test

**Not run with a new person.** No tester was available to this sprint, so the timed test the brief asks for is still to do. The protocol, for Connie or the next playtest:

1. Load `planetwide_seed1_y1300.societas`, paused. Hand over the game with the help (`F1`) and no other briefing.
2. Ask, one at a time: the largest city (or place); the hungriest place; the busiest trade route; the people that most recently took up a capability. Time each answer and note whether it is right.
3. Do it once on `main` (`8f2267c`) and once on this build, with different testers or a week apart.

**What the tools change, by inspection:**

- On `main`, only the last question has an answer in the interface: the record (`F2`) lists "The Daipadai raise palisades" among its newest entries. The others need hovering over places one by one: 2,200 of them on this save, and the hungriest is not marked unless it has a warning.
- With the ledger, every answer is one key and at most one click: `K`, then Settlements (largest: Kikadi, 10,521 people; hungriest: Paita, 2 months of food ahead), Trade (busiest: Kitein to Peidaish, 10,491 goods a year), Knowledge (most recently: the Daipadai took up palisades, year 1300). A row click shows each one on the map.

The ledger reads the same snapshot the map draws. The flow test checks that it lists every place, and `ledger_test.cpp` checks that the rows add up; the four answers above were not checked against a second source.

## Captures

In [a-ledger-for-a-growing-world/](a-ledger-for-a-growing-world/). Seed 1 at year 1301 and year 801, at globe (`dist` 1.2) and regional (`dist` 0.05, tilt 30) zoom, over the largest place, at 1280 × 720 with the interface:

- `y1301_v0_globe.png` to `y1301_v8_globe.png` and `y1301_v0_region.png` to `y1301_v8_region.png`: the nine views (0 population … 8 conflict).
- `y801_v0_globe.png` to `y801_v8_region.png`: the same on the early save.
- `y1301_ledger_peoples.png`, `_places.png`, `_trade.png`, `_knowledge.png`, `_timeline.png`, `y801_ledger_peoples.png`, `y801_ledger_places.png`: the tabs.
- `y1301_outliner.png`: two peoples and three places followed.

What they show and what to watch:

- On the planetwide save one people holds almost all the land, so the Peoples and Speech views are mostly one colour. The six small peoples sit around Dadeim in the west.
- No town or city exists at year 1301 on seed 1, so Settlements shows villages, hamlets and farmsteads. The native test checks the view's bytes for towns and cities; their colours were not seen in a capture.
- The Conflict view is mostly empty: no war is under way at year 1301, and the main people has three raiding contacts. The early save, with one people, has no conflict at all.
- These saves predate the first-use log (version 32), so the Knowledge tab's First and Latest place columns are empty. Places ever falls back to the places using it now.
- Growth reads "—" after a load: the yearly samples (`Society::past`) are not saved, and growth appears once two years have passed.

## Checks

- Native suite, `build/sim_tests.exe` run alone on the final build: 414 test cases passed, 0 failed, 57 skipped (3,003,504 assertions), the timing tests included. New in `sim/tests/sim/ledger_test.cpp`: each view marks its people's land, places and reach; trade and conflict follow routes, raids and wars; each pixel takes its cell's bytes; the rows add up and growth compares with past years; following has no doubles, keeps a cap, and survives saving and loading. The legacy-save test now also strips the follows section.
- `kSaveVersion` is 33 (the followed places and peoples). Versions 20 to 32 still load, with an empty list. `sim/tests/data/near_life_level4.societas` was rewritten with `-tc="write the near-life fixture" --no-skip`. While fixing line endings, one rewrite of it was damaged by a shell loop; it was written again the same way, and the near-life checks pass.
- Doc links: `tools/check-doc-links.ps1` passes (61 Markdown files).
- `tools/smoke-test.ps1` (flow test): all new checks pass. The ledger key opens the book with every place listed, `Esc` closes it, a followed place reaches the snapshot and the outliner and leaves both when unfollowed, `Alt+1` shows the Population view with its picture built off the main thread, and the same key puts it away. Two checks fail, on this build and on `main` (`8f2267c`, run the same day): "the world before the commit loads back" and "no act, brush, tool, stroke or held button carries over to the loaded world". They are inherited and were not investigated here.
- Key conflicts: the flow test's check that neither layout binds a key twice passes with `F8`/`K` and `Alt+1..9`.
- GDScript: every changed script parses (`--check-only`; only the known `Game` autoload messages).
- Captures: no script errors in the final runs. Two errors in an earlier run, from switching ledger tabs (the new columns were sorted against the old tab's rows), were fixed.

## For News That Scales

- **Who the player follows:** `Society::follows` (`sim/ledger.h`: `ledger::follows(s, kind, id)`, kind 0 a people, 1 a place), saved since version 33 and changed only by `Command::follow` (logged and replayed like any command). Use it in the core to make a followed place's or people's events always report. The frame state carries the list as `society.follows`.
- **The world's state in rows:** `ledger::book(s, species, levels, now_years)` gives each place's population, growth, food, hunger and trouble, and each people's hungry share and contacts. It suits summaries ("40 villages short of food") and the threshold's measure of the world's size. It runs in about 7.5 ms on the planetwide save, so call it once a season or less.
- **Growth:** `ledger::group_growth` and `ledger::people_growth` over `Society::past` (10 years, derived, not saved).
- **Where to show it:** the outliner (`outliner.gd`) is the natural place for a followed place's news badge; it already shows trouble.
- **Not built:** the Historian (below), Omens, and regional signs.

## Decisions on the open questions

- **The Historian** is not the ledger's voice. The ledger reports what the simulation knows, exactly. An unreliable scholar belongs with the news and the chronicles, where a voice is expected; News That Scales can take it up.
- **The lenses** (Observer, Strategist, Historical) stay parked. The views and the ledger are tools any lens could use, not modes. See the [design notes](../design-notes.md).
- **Charts:** none were added (see the ledger's tabs above).

## Known limits

- Growth is blank for up to ten years after a load (samples not saved), and only the busiest 300 place pairs are listed under Trade.
- The views draw from a 2048 × 1024 picture: about 20 km a pixel at the equator, finer toward the poles. A single village's own cells read only at regional zoom.
- A view's picture lags by up to a year of game time (at least 400 ms), and the ledger by up to a season.
- The task test with a new person, the inherited flow-test failures and the inherited frame-time stalls on the planetwide save remain open.

## Files

- Core: `sim/core/include/societas/sim/ledger.h`, `sim/core/src/sim/ledger.cpp` (new); `society.h/.cpp` (follows and past years, save section), `simulation.h/.cpp` and `commands.h` (version 33, `Command::follow`), `knowledge.cpp` (shares the pixel lookup).
- Bindings: `SimCore.society_map`, `ledger_book`, `follow`, `ledger_rules` and the frame state's `society.follows`.
- Game: `ui/society_legend.gd`, `ui/ledger_table.gd`, `ui/ledger_panel.gd`, `ui/outliner.gd` (new); `globe.gd` (overlays 10 to 18), `palette.gd` (people colours moved here, the views' ramps and kinds), `globe_common.gdshaderinc` (`society_colour`), `main.gd` (workers, follows, keys), `part2_hud.gd` (the view bar, the Planet group, the follow star), `controls.gd`, `icons.gd`.
- Tools: `benchmark.gd`/`benchmark.ps1` (`-SocietyView`, `-FollowTop`, and the profile's `society_upload`, `ledger_apply` and worker times), `playtest_shots.gd` (`ledger`, `ledger_shot`, `follow` steps), `flow_test.gd`.
