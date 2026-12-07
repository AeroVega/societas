# Sprint 11 report: the trade overhaul

Pull request: see the branch `t3/sprint-11-trade-overhaul` (the PR link is in the sprint status page once filed).

The brief is [11-the-trade-overhaul.md](../11-the-trade-overhaul.md); the plan, with the baseline and each phase's record, is [11-the-trade-overhaul-plan.md](../11-the-trade-overhaul-plan.md). Every rule and number below is also in the decision log of [technical-design.md](../../technical-design.md).

**Baseline commit `4fe25b4`** (the kickoff's docs commit on top of Sprint 10's merge `d9f5621`; no code differs). It built cleanly from a fresh worktree, and 231 native tests passed (32 diagnostics skipped), including both tick-budget tests. **Final commit**: the head of the pull request.

## Summary

1. **Villages have economies of their own.** Six goods (grain, livestock, fish, salt, timber, fiber) are made, used, kept, spoiled and carried, village by village, with a ledger that closes for every good. Food goods are the parts of the food store the hunger rules already used.
2. **Trade changes what a village does.** A village whose land makes a good well can put up to half its hands to it while others take it and its food comes, and grow beyond what its land feeds: prosperous while the trade holds, hungry when it stops.
3. **Routes emerge, strengthen, weaken and reroute** along a network worked out from the land once a year. Transport costs differ by good and by land, river and sea, and they prevent exchanges that would otherwise happen.
4. **Seafaring comes from the means.** A people with timber and fiber at a coast it fishes learns, after 20 years, to sail out of sight of land; then boats join known settlements across water. Storms, war and boats that can't be kept close a crossing.
5. **The test in the brief holds**: opening one sea route changes what two villages make and depend on (made-up land, native test), and on the default world a crossing south-west of the homeland opens, carries about 2,000 timber a year, closes in a storm spell and reroutes overland when a new village gives a river way.
6. **All eight playtest items were done**, each in its own commit (see "The playtest's items").

The roughest parts:

- **Nobody has played it.** Everything here was checked by native tests, the scripted flow test, diagnostics and captures.
- **Frame rate**: after a regression found by the benchmark and fixed, Part 2 runs at about the baseline's average (126 against 128 fps) but **10 fps lower at the 1% low** (42 against 52). See "Performance".
- **The economy changed the default world's history.** Sprint 8's scripted flood and Sprint 7's chronicles needed their tests adjusted (and one rule made to match its stated intent); see "Tests changed".
- **The default world's sea crossing is short-lived**: eight years (years 254 to 262) before a new village gives a cheaper river way and the trade reroutes.

## The economy

### Goods, by the land

The brief's biome mapping, as comparative advantages rather than bans (it was checked against `climate.h`: fifteen biomes; "seasonal forest" is `kBiomeSeasonalForest`):

| Good | Where | What it does |
| --- | --- | --- |
| Grain | Fields and floodplain (sprint 6's yields) | Feeds people; stores well; heavy overland, cheap by boat |
| Livestock | Pasture (sprint 7's herding) | Feeds people; fails with the pasture in a drought; walks itself overland; ships badly |
| Fish | Coasts, rivers, lakes | Feeds people; doesn't fail with the rain; rots fast unless salted where caught |
| Salt | On or beside a coast, a dry salt lake, salt laid bare (sprint 10) | Slows spoilage of meat, fish and wild food (and halves grain's, as sprint 7 had it); travels far |
| Timber | Every vegetated land, most in forests (temperate rainforest best, then temperate, boreal, seasonal forest) | Granaries and houses: short of it a village stores less and grows more slowly; boats |
| Fiber | Everywhere a little, most in the tropics | Rope and sails: boats |

Fruit, stone, clay and hides stay out of trade for now, as the brief allowed. Salt follows the game's existing salt rule, not "hot desert".

### The ledger

Each village books, per good and per year, what it made, used, spoiled, received and sent, and what raids, war, floods and people leaving or arriving moved (`other`). A native test steps 48 seasons on made-up land and checks every village and good: stock now equals stock then plus what was booked, to 1e-9, and nothing but a flood is ever booked as `other` there. Writing that test found a sign error in how flood losses were booked.

### Work and specialization

People make timber, fiber and salt in the off-season (0.15 of a person's year), cheapest first, for their own needs, at no cost in food. A village whose land makes a good 1.25 times as well as most land may take hands from food work for it, rising 0.05 a year while others take at least a quarter of what it makes and it isn't hungry, falling when no one does or after a hungry season. Food that comes by trade counts as land when the village decides whether to grow. A want nobody can meet reaches the nearest village whose land makes the good well, as if it had been asked (without this, no village ever specialised: nobody asks a village that has nothing to spare yet).

### Routes

Once a year a search from every village (as Sprint 7's contact search, out to 16 days) links villages whose reaches meet. Each season each village takes each good it lacks from the cheapest supplier along the links that has it to spare, if at least 40% of what is sent would arrive, and keeps its supplier unless a new one loses at least 5 points less on the way. Losses differ by good and mode (grain 1/30 a day overland as before, 0.006 at sea; timber 0.08 overland, 0.01 on a river, 0.008 at sea; and so on). **Food goes as trade, not alms**: from a village it sends goods to, or, as Sprint 7 had it, from another people in a lean year. Without that rule, villages of one people carried each other through every local crisis and Sprint 8's deadly flood no longer killed anyone. Villages buy timber, fiber and salt only when their own hands fall short.

**Checked natively** (`sim/tests/sim/trade_test.cpp`, made-up land):

| Case | Result |
| --- | --- |
| The ledger, every village and good, 48 seasons | Closes to 1e-9 |
| A cool forest shore and a grassland shore, alone (15 years) | The forest shore meets all but 0.3% of its timber need, the grassland shore 67%; the grassland feeds more people (108,000 against 64,000); nobody specialises; no links, no routes |
| A grain village, a far forest village supplying it, then a nearer forest village with timber laid by | The route forms and carries; switches to the nearer supplier ("a nearer or surer supplier"); weakens when the need goes |
| Timber over 330 km of land vs 1,430 km | Carried over the short way; not over the long one, though the need and the supply are there (transport cost) |
| Across a gulf before boats | No link, no route, whatever each side has and lacks (no eligible route) |

## Seafaring

A people sails once one of its coastal villages of 150 or more has had 80% of its timber and fiber needs met for 20 years (a year without takes one off). Then its villages' reaches cross the sea at 0.35 days a sea cell (about 80 km a day). A sea link joins only villages of one people, or of peoples in contact and at peace: known settlements, no discovery, no exploration, no colonies. The contact search for who has met whom is unchanged. A crossing closes in a seeded storm year (6% a year, carrying on into the next at 50%), when the peoples are at war or have raided each other within 20 years, or when the sailing village can't keep its boats (under 50% of its timber and fiber needs met). Boats on the map stand for traffic, not crews.

**The brief's test, natively** (the gulf: a cool forest shore and a grassland shore with open water between, the rest of the land too cold to settle; one seeded run):

| | Before boats (year 15) | Sea route open (30 years after sailing) | Three storm years |
| --- | --- | --- | --- |
| Timber shore: hands on timber | 0 | 45% | 15% |
| Timber shore: timber made a head | 1.05 | 8.4 | |
| Timber shore: food made a head | 1.38 | 0.54 | 1.08 |
| Timber shore: food by sea | none | 27% of its people's need a year | none; its people fell from 65,600 to 56,500 |
| Grain shore: timber made a head | 0.67 | 0.28 | 0.69 |
| Grain shore: timber need met | 67% | 100% | 69% |

The timber shore learns to sail by itself at about year 20 ("The people sail out of sight of land"); the record tells of it turning to timber, the first cargo, and the storms. After the storms pass the boats come again. A coast with timber and fiber learns to sail; a dry coast doesn't (native test).

### On the default world (seed 1)

From the diagnostics in `sim/tests/sim/trade_scale_test.cpp`:

- **Trade runs overland between neighbouring villages** from the first ones: by year 250, 24 villages and 44 open routes; by year 500 (192 villages), about 150 salt routes (salt is only on coasts and salt lakes), about 105 each of timber and fiber, 30 of grain, 5 to 70 of livestock, 10 of fish. Food by trade is about 1 to 2% of all food.
- **The first people sail at year 232.** 25 villages have turned to their specialty (timber, salt or fiber) by year 500, 29 by year 700.
- **A crossing opens south-west of the homeland** at year 254: about 2,000 timber a year from the river valley of Taikaivi (130 km south-west of the homeland) to the river valley of Daiveikai, and grain and fish back. A forced storm spell (the walkthrough's year-258 save, three years) closes it at once; the record says "Storms close the sea to …" for both villages. **At year 262 a new village between them gives a river way and the trade reroutes overland**, so later sea routes are short-lived (another opens and closes at years 376 to 388).
- **Other peoples:** the Dadeim never sail in 700 years (their coast is dry: no timber or fiber to spare).

## The view

Before boats (year 220) and with the crossing open (year 258), regional, the same view:

![Before boats](trade_before_regional.png)

![The crossing open, regional](trade_open_regional.png)

- Routes as lines coloured by the good they carry most (grain gold, livestock brown, fish blue, salt pale grey, timber green, fiber lime), wider for more; sea legs pale blue; closed routes dashed for ten years. At regional zoom only routes carrying 10 or more a year.
- Boats on a sea crossing, as many as its traffic (up to six), crossing both ways at a steady pace whatever the speed; dots in each good's colour on land routes.
- The pointer on a route: what goes each way, how much a year and the share that arrives, the days by sea and overland, and why it closed. On a village: what it makes, what it gets and gives, the share of its food that comes by trade, and the share of its hands that work for trade.
- A boat badge on a people's chip once they sail.

![The pointer on the crossing](trade_open_route_tip.png)

![The pointer on the timber village](trade_open_village_tip.png)

![Two years into the storms](trade_storms_route_tip.png)

## The playtest's items

Worked in the brief's order except that items 2 and 4 (interface only) landed while the native suite ran on the first trade commit; each is its own commit.

| # | Item | Status | What was done |
| --- | --- | --- | --- |
| 1 | Floating villages and rivers | Done | Cause: the close-up mesh's vertices are 3 to 8 km apart, but villages, rivers and routes were placed on the full-detail height (detail down to 1.4 km, up to 1,200 m); rivers were lifted 120 m (1.4 km at 12× relief) to hide it. Now everything stands on the mesh as drawn (`region_surface_m`), rivers' edges too, lifted 20 m and drawn after the land tint. On a coarse patch the old height stood up to 300 m off the mesh; on the default world at year 500 villages stood up to 30 m off (0.4 km on screen) |
| 2 | Timeline bar width | Done | The date has a fixed width (ellipsis if longer); the stopped icon keeps its slot. The flow test checks the bar's width with a short and a long date |
| 3 | Salt eligibility hint | Done | With the salt tool armed, every district in the known land where the tool would lay bare salt is outlined in white, and the card says how many. The places come from Sprint 10's rule itself; a native test checks they are exactly the districts the rule accepts |
| 4 | Camera controls | Done | A left press a tool takes never turns the camera (it did, close up and on the globe). Right drag turns the close-up camera (around, and up or down), middle drag pans, the wheel zooms, arrow keys turn and tilt; left drag still turns it with no tool armed. The flow test's drag-with-a-tool check failed on the old input code |
| 5 | Time speeds | Done | 1 second, 1 minute, 1 hour, 1 day, 1 week a second, then a season, a year (default), 3, 10, 30 years a second. At a day a second or slower the clock gives the day and hour. Time below the clock's resolution (about 30 s, 4.5 billion years in) is carried tick to tick. Boats and traffic keep a steady pace on screen. All scripts and the benchmark now name speeds in years a second |
| 6 | Region names and a compass | Done | Places are "the coast of Kipaikei": regions are level-5 grid cells (about 220 km) named from the seed; the homeland's district keeps "of the homeland". Native test: the same names every time and after a save and reopen. A compass in the top-right corner turns with the view |
| 7 | Minimap at continent scale | Done | Part 2 has a map in the bottom-left corner, 3,000 km across around the view, recentring as it moves; a click moves the view. **Decision: land and peoples** (each people's land tinted, villages as dots, a ring where the view is), not land only: at this scale the peoples' lands are what a player looks for. Part 1 keeps its planet-wide maps |
| 8 | Settlement variety | Done | Each village's place is drawn as farmsteads, a hamlet, a village or a town, from its people and how fully they work their land, its trade, and how long it has been settled (and a flood remembered there). Herders and foragers keep camps. Default world, year 500: 79 farmsteads, 29 hamlets, 78 villages, 6 towns. Presentation only |

Item 1 and item 8, low over the coast east of the homeland, each build with its own year-510 save (the histories differ, and so does the light): before, every village is the same cluster; after, farmsteads, hamlets, villages and a town. At this angle the rivers' offset is small; the evidence for item 1 is the native measurement above and the flow and capture checks that rivers and routes lie on the drawn land.

![Before (baseline)](float_before_river_east.png)

![After](float_after_river_east.png)

![The salt hint](salt_hint_regional.png)

**Notifications** (raised in the playtest): not changed. At the slow speeds the existing three-year quiet rule spaces stops further apart in real time (a stop at most every three years of the people's time is days of play at a second a second), so the slow speeds already ease the attention load; whether some kinds of stop should go is left for a playtest at those speeds.

## The adversarial review

An adversarial review of `main` at `4fe25b4` came in during the sprint ([the review](../../reviews/2026-12-06-adversarial-review-4fe25b4.md); [what this PR did with it](review-response.md)). Much of what it found in Sprint 11's area the trade overhaul had already changed: the frozen clock, speed checks by index, floating villages and rivers, salt during war, the people-to-people trade model, the left-click camera and the jumping time bar. Fixed in this PR after it, each with a test or capture:

| Finding | Fix | Check |
| --- | --- | --- |
| F4: warring contacts could read as trading; herders crossed straits; an emptied village could still raid; one war-pressure counter for both sides | War is hostile in the yearly pass; herds walk over land only; the market skips empty villages; pressure per side | Native: strait, alternating pressure, never trading at war (the market change has no direct test) |
| F8, F9: a new planet or load reused the grid generation; reshaped ground left rivers and Texture G stale until a season passed; pooled buffers outlived a load | Process-wide grid and world generations in the view's and Texture H's keys; the view reset when the world is rebuilt; the pool cleared | Native: distinct generations; the view redrawn at once after a paused stroke |
| F11: a corrupt command-log count could allocate gigabytes and abort; empty arrays copied from nothing; signed keys could overflow | Counts checked against the bytes left; no copy of nothing; unsigned keys | Native: a 33-million-entry log refused |
| F6.5: the detail noise built per point | Built once per call; no octaves where the detail fades out | Native: identical heights; 2.2 to 1.6 ms per 400 points |
| F2: villages at the wrong exaggeration after a paused view toggle; a second paused stroke's rebuild dropped; the camera at the homeland's height | Placement redone on toggle, settle and patch swap; a pending rebuild; the pivot on the drawn ground | Flow test (the pending rebuild has no direct test) |
| F5: drags stuck after a release over a panel or a focus loss; tools, brushes and acts carried across loads | Releases caught in `_input` and on focus loss; one reset for a new planet or load; the film puts the tool down | Flow test |
| F12: shared land never striped; a contact's pulse always ran one way | A real diagonal coordinate; the pulse signed by the goods' way, none without traffic | Capture below; flow test for the pulse's encoding (the pulse's direction doesn't show in stills) |

![Shared land around the Dadeim, the year-510 save: before the fix (left, a flat wash) and after (right, striped)](review_shared_land_stripes.png)

The rest is the [Sprint 13 draft](../13-hardening.md), a hardening sprint, with the owner's answers to the review's design questions. The walkthrough's saves were rewritten (the contact layout changed within save version 12); the crossing still opens by year 258 and the storm spell still closes it.

## How it was checked

| What | How | Result |
| --- | --- | --- |
| Native tests | `build/sim_tests`, run alone on the final build | 247 cases, all pass (38 diagnostics skipped). The two tick-budget tests pass at the test's default budget (50 ms locally); at the strict 33 ms both builds miss in Part 2 (see "Performance") |
| Sprint 11's cases | `trade_test.cpp` (7), `speeds_test.cpp` (2), `region_test.cpp` (1), `land_tools_test.cpp` (1), `peoples_test.cpp` (1) | All pass |
| Default-world diagnostics | `trade_scale_test.cpp` (`--no-skip`): coasts and crossings, trade over 700 years, sea routes year by year, settlement levels; `region_test.cpp`: villages off the drawn ground | Recorded above and in the plan |
| Godot smoke and flow tests | `game/tests/smoke_test.gd`, then `--flow` (from Bash) | Both pass, with new checks for the time bar, camera, speeds, names, compass, map, salt hint, and trade on the pointer, and the review's view and input fixes. The resource-leak messages at exit are the same on the pre-review head (`98aa9c8`) |
| Captures | `game/scripts/trade_shots.gd` (`tools/the-trade-overhaul.ps1 -Shots`), stages before, open, storms, land, salt, float; the "before" of item 1 from a worktree at `4fe25b4` with its own build and save | Looked at each; fixed what they showed (below) |
| Frame rate | `tools/benchmark.ps1`'s run with `--part2-only --part2-save`, each build's own year-510 save, alternating twice | See "Performance" |
| A person at the keyboard | Not done | Nobody has played this build |

Fixed after looking at the captures: routes too wide and salt white (read as highlighted roads); sea legs dashed into gaps on short crossings; boats too small at regional zoom; trickles of 2 fish a year listed in the pointer; the network too busy at regional zoom; rivers dipping into slopes and under the land tint once placed on the mesh.

### Tests changed

- **Sprint 8, the deadly flood** (made-up land): unchanged once food stopped flowing as alms between villages of one people. The "mild flood" case starts with 0.7 of a year in store instead of 0.5 (it killed 23, not under 20, with the new spoilage and granaries).
- **Sprint 8, the default world's moved river**: another flood becomes a story first now, so the test looks for the story traced to the moved river (found at year 378, "This plain is the river's new course: it was moved here 27 years ago"); that story's hardest-hit village stands on a coast, not on flood ground, so by Sprint 8's rule nobody moves for it, and the test checks the villages that rose across all the flood stories. The window runs to year 480 (was 430) and 680 (was 620).
- **Sprint 7, salt by trade**: three years instead of one and a half (the coast now makes salt to spare once the inland people want it).
- **Sprint 2, the tuning band** (`presets_test.cpp`): checked that the grid generation is still 1; it now checks it is unchanged since the planet was made (generations are process-wide).
- **Sprint 7, chronicles**: the rule meant that "a wrong voice is never alone" but counted this season's candidates, which may not speak; it now counts true voices already spoken, more than the wrong ones. A changed history had broken the test's check of that intent.

## Performance

`tools/benchmark.ps1` settings at 2560 × 1440, fullscreen, vsync off, Part 2 only, each build's own year-510 save of the default world (192 villages, two peoples), alternating baseline and new, twice. JSON files beside this report (`final2_*`; `bench_*_p2_run1` are the first runs on the benchmark's own Part 2 world, which differs between the builds).

| | Baseline (`4fe25b4`) | New |
| --- | --- | --- |
| Average fps | 128.9, 127.6 | 125.5, 126.1 |
| 1% low | 52.5, 52.3 | 41.9, 42.4 |
| 99th-percentile frame | 17.5, 17.6 ms | 18.0, 18.1 ms |
| Longest frame | 36.0, 34.0 ms | 50.3, 47.6 ms |

- **A regression the benchmark found, and what fixed it**: the first new build ran at 75 to 81 fps (1% low 27). Converting about 500 routes with their cells and each village's goods into Godot dictionaries for every state update cost most of it (a run without them reached 128 fps); the continent map drew about 400 circles a frame. Routes and goods are now fetched on demand, the map's picture is drawn by the binding, and the trade layer rebuilds at most every two seconds while time runs.
- **What remains**: about 10 fps at the 1% low and longer worst frames, from the trade layer's periodic rebuild (a fetch and layout of the routes every two seconds while time runs) and the map's tint every three seconds. Not fixed in this sprint.
- **Simulation cost**: the economy adds about 2 ms a tick at 30 years a second (profiled: seasonal trade about 1.5 ms, the yearly network about 0.75 ms). The Part 2 budget test, alternating with the baseline binary three times (Dec 6, evening): tick 20.6, 20.8 and 20.6 ms on the baseline (481,000 people in 145 places at its test point), 23.1, 23.1 and 22.0 ms on the new build (246,000 in 154: the history differs); its snapshot with the view and a preview, a single noisy sample, 34.4, 32.3 and 24.6 ms against 37.8, 38.7 and 28.9 ms. An earlier pair of runs that day had the new snapshot faster (27.3 and 26.8 against 34.1 and 29.7 ms), so its share of the cost is not settled; the tick's is.
- **The 33 ms budget**: the test passes at its default budget, which `performance_test.cpp` sets to 50 ms locally (120 ms on CI) unless `SOCIETAS_STRICT_PERF=1`. An earlier version of this report said both builds pass "the 33 ms budget check"; that was the widened budget. Strict, alternating twice: in Part 2 (tick plus half the snapshot) the baseline measured 31.9 ms (pass) and 36.8 ms (miss), the new build 41.4 and 41.4 ms (miss); at a million years a second the baseline measured 35.0 and 36.7 ms (miss), the new build 32.1 (pass) and 37.5 ms (miss). The review's fixes don't change these: the pre-review head (`98aa9c8`) and the final build measured the same, alternating three times (tick 23.6, 22.9, 22.9 against 23.0, 23.4, 22.5 ms; snapshot 40.1, 38.1, 36.4 against 36.4, 37.7, 36.8 ms). The [Sprint 13 draft](../13-hardening.md) takes up the budget: the review estimates that Part 1's planetary loop, which the owner decided should stop at the commit, takes 15 to 20 ms of Part 2's tick.
- The benchmark's own Part 2 world isn't comparable between the builds: it runs the history until three peoples (the baseline's world had one people after 900 years; the new one three). That is why the saves were used.

## Known issues and limits

- **Nobody has played it.**
- **1% low 10 fps below the baseline** (see "Performance").
- **Specialists depend on their suppliers' surplus**: a grain shore that grows into its land has less to give, and the timber shore's craft share swings with it (0.15 to 0.45 in the scenario).
- **Region names repeat for villages in one region** ("the river valley of Taivim turns to timber" twice in one diagnostic run, for two villages); the pointer and the map tell them apart, the record doesn't.
- **Time at a second a second moves in about 30-second steps** (the clock's resolution four billion years in; nothing is lost).
- **Routes follow the cells**, so the network reads like a road net on hexes at regional zoom.
- **The default world's crossing lasts eight years** before a river way replaces it.
- **No player lever on trade**: the player changes the land and the weather; storms in the walkthrough's year-260 save are forced by the save generator.
- **Saves from Sprint 10 and earlier don't load** (version 12). Saves written by this PR before the review's fixes don't load either (the contact layout changed).
- **The strict 33 ms budget is missed in Part 2** by both the baseline and this build on this machine today (see "Performance").
- **`RegionView.pick()` still intersects a unit sphere** (the review's F2.5): on high ground a click lands off; Sprint 13.

## Owner decisions

1. Food as trade, not alms, inside a people (a village feeds another only if it already sends it goods); peoples still carry each other through lean years as Sprint 7 had it.
2. The six goods' consequences (timber for granaries, growth and boats; fiber for boats; salt for spoilage; fish and livestock by how they fail and travel).
3. Seafaring from timber and fiber at a fishing coast after 20 years, with no reason needed (no discovery).
4. The continent map shows peoples, not land only.
5. Settlement levels' thresholds (79 / 29 / 78 / 6 on the default world at year 500).
6. Whether the remaining 1% low cost is acceptable for now.
7. The adversarial review's design questions, answered on Dec 6 and recorded in the [Sprint 13 draft](../13-hardening.md): the planet stays as Part 1 left it; reshaping land changes rain; tools reach the known land, each by its own reach; planet years, with an Earth-years setting; food by real biomes.

## Playtest record

- **A person at the keyboard: none.** The play scene was driven by the headless flow test and the capture runs. The Sprint 10 playtest's items were answered by code and checked by those scripts, not by Connie.

## For Connie to try

1. From PowerShell at the repository root: `tools/the-trade-overhaul.ps1`. It builds, writes the walkthrough's saves and opens year 258, paused, close to the homeland.
2. Look at the map in the bottom-left corner and the compass top right, then point at the lines between villages: what do they carry, and how much arrives? Point at a village south-west of the homeland: what does it make, and how much of its food comes by trade?
3. Find the boats on the bay south-west of the homeland. Press the slower button a few times down to a second a second: does the land feel alive at that pace?
4. Close `tools/the-trade-overhaul.ps1 -Stage storms`: the sea is closed by storms. Point at the crossing; open the record (Y).
5. `tools/the-trade-overhaul.ps1 -Stage before`: before anyone sails. Run it at a year a second to year 232 and watch for "The people sail out of sight of land".
6. Press T (lay bare salt) far west of the homeland: are the white outlines where you would look for salt?
7. With a tool armed, click and drag: does the camera stay put? Right drag and the arrow keys turn it.
