# Technology web Phase 8: industry and networks

Branch `industrial-networks-phase-8`, started from main at bc457310 (PR #159); the six-seed baseline below is
that commit. Phases 1 to 7 are merged.

**In short:** the rules for workshops, water forges, blast furnaces, engines, railways and steamers are built
and pass their scenarios. In generated worlds only cloth workshops and, rarely, ironworking appear by year
1800. No engine, line or fleet appeared without the player's hand. Judge this phase with that in mind.

## Scope

Eight practices, knowledge separate from use as before. No unlock, no research points, no flat bonus.

| Practice | Needs | What it does |
| --- | --- | --- |
| Specialised workshops | Iron work or weaving, a way of counting value; 1,000 people with hands to spare | Turns iron and fuel, or fibre and wool, into **wares** that are traded |
| Water-driven forges | A water mill, iron work | A stream does the work and iron takes less fuel |
| Blast furnaces | Furnaces, iron work | More ware from each load of iron, for more fuel |
| Machine tools | Workshops, iron, a wheel to drive them | More from each hand where power turns the work |
| Standard parts | Machine tools, common weights | More from each hand, and engines are cheaper to mend |
| Steam engines | Machine tools, fuel, water, iron | Power where no stream or wind can; drains deep mines. Stops without fuel |
| Railways | Engines and roads | A line on a busy route: less lost on the way, more carried |
| Steamships | Engines and open-sea craft | A port's fleet carries more, loses less and ignores storm years |

The rules are in [`industry.h`](../../sim/core/include/societas/sim/industry.h) and `industry.cpp`. Save
version is 71; saves from version 64 load. Version 70 was this branch before the closeout and was never
released; it loads, and its fleets count as supplied until the next yearly reckoning.

- **Conservation.** A season's work takes its iron, fuel and fibre from the village's stock before the ware
  exists. Rooms, engines, lines and ships cost timber and iron to build and to mend. Unmended, they fall down,
  stop or are given up.
- **Wares** are a new good. A village that has seen them wants them and saves a tenth of its farm work with
  them. A village that never meets them loses nothing.
- **Built is not running.** What is built, how sound it is and whether it serves are kept apart (see
  [Built, sound, running](#built-sound-running)).
- **Nothing to work means nothing happens.** A village that knows the craft and lacks the material keeps the
  knowledge; in time the craft lapses, and the Record says why.

## Built, sound, running

| | Built and its condition | Serves only when | Capacity |
| --- | --- | --- | --- |
| Engines | Engine size; condition rises and falls with mending | This season's mending was paid and there is fuel; output follows the fuel burned | Engine size times condition |
| Railways | A line; condition as mended | This year's mending and a full year's fuel were paid | 600 units a season a line; the rest goes by road |
| Steamships | A fleet; hull condition as mended | This year's mending and a full year's fuel were paid, and the hull is at least half sound | 800 units a season a port; the rest goes under sail |

The closeout review of December 30 found and fixed these:

- A fleet's sea benefits (less lost, no ordinary storm closures) followed hull condition alone, so an unfuelled
  fleet went on serving. Sea links, capacity, the map's steamers and the Details text now follow the year's
  supply, saved per village.
- A new line or fleet served its first year without fuel.
- Engines went on running after their mending failed.
- Half a year's fuel counted as a full year of service, and a fleet fed half was recorded as burning all of it.
  A part ration now runs nothing and stays in store.
- A line too broken to run still burned fuel.

Mending materials handed over when the rest of the mending could not be paid are still used up.

## What had to change underneath

Three older rules stopped any metal chain from existing. On the Phase 7 baseline, copper, bronze and iron were
in use in **no village** on any of the six seeds through year 1800.

1. A village dug only after every other craft had taken its hands. A worked bed now comes first.
2. Beds were sized for a hamlet. Deep beds now hold 40 times as much, and bog iron 10 times.
3. An unmet want travelled back to a producer only for salt, timber, fibre and wool. Iron and copper are now
   asked of the nearest diggers by villages that work them or have works waiting.

## As seen

| What | Where |
| --- | --- |
| Workshop, idle or smoking; water forge; blast furnace, cold or lit; engine house, its flywheel and chimney | At the town |
| Station and a short run of track | At a town on a line |
| Lines across the land, darker when running; trains and steamers | Region zoom. Trains and ships move only while time runs |
| **Details** tab, *Workshops and works* | What is made, from what, by what power, what it lacks, and its history |

Models are built in Blender by [`manufacture.py`](../../game/assets/art/src/manufacture.py). Wagons are no
longer drawn on a route that a running line carries.

## Acceptance scenarios

`sim/tests/sim/industry_test.cpp` covers these on a made-up continent:

- With iron a town sets up workshops; with the same knowledge and no iron it does not.
- Nothing is made from nothing: ten loads of iron give exactly their worth of ware.
- A dry town with fibre makes cloth, a path that needs no ore.
- Water drives forges by a stream; engines do it where there is none, for more fuel, and do nothing without it.
- Cut off from iron its workshops stand, and work again when it returns.
- Unmended rooms fall down and the village remembers them.
- A town that takes none of it up is no worse off.
- A line is laid on a busy road, costs iron and timber, stops without fuel and is given up.
- A port builds steamers and lays them up without iron and timber.
- An unfed fleet keeps its hull and stops serving at the next reckoning, serves again once mended and fuelled,
  takes exactly its ration, and keeps that state through saving.
- A line waits for fuel, burns none of a part ration, and carries nothing while idle.
- Unmended engines stand and burn nothing.
- Works and lines are saved as they stand.

## The camera and history

**The game's history does not depend on where the camera is.** `moving the camera never changes history`
(`runner_test.cpp`) runs one world for 400 years (120 villages) three ways: headless, and through `SimRunner`
with two different camera paths that move the watched cell, the weather and land tool previews and the
"looking at" place. All three end with byte-identical saves.

- Regional aggregation, the coarse treatment of places far from a view, can only be switched on by
  `Simulation::set_diagnostic_aggregate_view`. Nothing in `SimRunner`, the bindings or the game calls it
  (main has kept societies independent of the camera since PR #126). The full-against-aggregate differences
  that tests measure are differences from a diagnostic, not something a player can cause.
- One place where looking matters is intended and older than this phase: a "watch" challenge the player has
  accepted pays only if they are looking within 150 km when the event happens. The game sends the point in view
  only while such a challenge runs.

## Measured

Six fixed seeds to year 1800, no player, against main at bc457310.

| Seed | People, millions (before, after) | Villages with a workshop (all cloth) | Villages using copper / iron, after | Workshops at work / short of material |
| --- | --- | --- | --- | --- |
| 7 | 34.6, 35.3 | 1,865 | 2 / 0 | 1,506 / 268 |
| 9 | 23.0, 22.5 | 1,103 | 0 / 1 | 976 / 102 |
| 22 | 30.8, 29.0 | 1,951 | 0 / 0 | 1,696 / 235 |
| 1 | 31.0, 30.7 | 2,344 | 0 / 1 | 1,782 / 492 |
| 3 | 58.0, 55.9 | 2,725 | 7 / 6 | 1,790 / 788 |
| 13 | 40.7, 37.6 | 1,738 | 29 / 0 | 1,474 / 198 |

- **People:** 3% fewer in total at year 1800, from 2% more (seed 7) to 8% fewer (seed 13). The causes were not
  separated.
- **Metals:** the baseline used none. The change is small but real.
- **Other practices** moved both ways; the largest fall was roads on seed 22, from 3,365 villages to 1,925.
- **Engines, lines, fleets:** none on any seed.

**The natural history of one world** (seed 7, followed from year 1800 to 2700 with an earlier build of this
branch, before the metal trade change): workshops grew from 1,973 to 4,122, all cloth, and wares made each
year doubled. Water, wind and hand shops all held. No iron industry, engine, line or fleet appeared.

**A granted iron chain.** `industry_history_test.cpp` (skipped diagnostic) takes a grown world, gives a mine
village and its neighbour the crafts, renews them every five years, then removes every iron bed in reach. Iron
was dug, lines were laid and later lost for want of upkeep, ironware was made, and after the beds gave out the
works stood with "nothing to work reaches them". The chain stayed thin: the villages in that district were
small, one mine was asked by hundreds, and each got a trickle. This is the weakest evidence in the report.

**Speed, saves and memory.** The six runs to year 1800 took from 2% to 27% more or less than the baseline:
496 s against 536 s (seed 7), 279 and 290 (9), 388 and 444 (22), 612 and 483 (1), 653 and 636 (3), 572 and 784
(13). Both sets shared the machine with other work and the histories differ, so no speed claim follows. Saves
at year 1800 are 61 to 147 MB; a village adds about 80 bytes plus its history, under 1% of that. Peak memory
was not measured.

**The closeout changed no figure above.** Its rules are reached only by engines, lines and fleets, and none
appeared in these runs; the runs were not repeated.

**Off-screen.** See [the camera and history](#the-camera-and-history).

## Checks

On Windows, December 30, 2026, after the closeout changes. The bounds-checked, Godot and export checks ran
just before that rebase, which brought in only the Tachi research station.

- Full native suite: 779 tests pass after rebasing onto main at 817b53c4, in 192 s (usually up to 140 s). Bounds-checked suite: 312 pass, in 77 s
  (usually up to 55 s). The machine was running other work.
- Godot brush, smoke, opening, audio and flow stages pass. Smoke and flow were run again after the last script
  and binding changes. Opening (55 s), audio (83 s) and flow (261 s) are over their usual times, as the Phase 7
  report found on unchanged main.
- Repository hygiene with document links (`tools/ci.ps1`) and the technology web check pass.
- The exported Windows build builds, and loads the working and idle showcase saves. Its stills of the town,
  station and lines were checked; the Details panel was captured from the project build.
- The version 70 showcase from before the closeout loads in the new build.
- A version 69 save from main loads and passes the 21 tests that use it (run before the closeout; the older
  loading paths did not change).
- Older tests changed: `technology_web_test.cpp` lists the eight new ids; the Silk Road test now removes the
  other rare beds, since worked beds are now dug; a goods-source check exempts wares; the flow test counts 21
  goods; the near-life fixture was rewritten for save version 70.

The playtest also found two picture-and-text faults, now fixed: a town whose works stood idle drew one workshop
where it had built up to four, and the Details panel listed coal as an input "of their own" in villages that had
never had any.

## Limits

- **Coal is out of reach.** No village on any seed has coal within reach (the nearest is 580 to 1,040 km), so
  engines burn timber.
- **Steam, rail and steamers do not arise unaided** by year 1800, or by year 2700 on seed 7.
- **Metal is rare in use.** At year 1800, 0 to 6 villages per world work iron and 0 to 29 copper. No
  workshop in the six worlds works iron.
- Cloth workshops spread widely. In the year read, 10% to 29% of them were short of material.
- The station's track is a short stub past the platform. It does not join the line drawn across the land, which
  runs from village centre to village centre.
- Trains and ships are illustrations of service, not of cargo: they cross a running way whether or not loads
  went that way, and their number does not follow the freight. Carried loads are in **Details**, for lines only.
- A steamer is drawn on a supplied crossing even while a storm or the boats' upkeep closes it.
- The engine house's flywheel does not turn; only its smoke shows that it runs.
- Trains and ships are small and to scale, and hold still while time is stopped.
- Crowding, water and sickness follow Phase 7. Works add smoke to foul water and nothing else.
- Refusal and transmission are recorded by the web's general rules; there are no industry-specific accounts of
  them.
- No person has play-tested it.

## Playtest

In `societas-playtest-saves\phase-8\`:

1. `phase8-showcase.societas`: **a set-up, not a history.** The biggest river town of seed 7 and its
   neighbours were given every craft and kept stocked. Visit Hastath: its workshops, forge, furnace, engine
   house and station, then pull out to see the lines. Run time to watch trains. Hastath's streams do most of
   its work, so its engines barely run; Swojand's run more.
   `phase8-showcase-idle.societas` is the same place with nothing left in store to mend or burn: the buildings
   stand, no smoke rises, and the lines from Hastath are drawn pale with no trains. It is made by emptying the
   stores by hand and reckoning once, so its history does not tell of it.
2. `phase8-seed7-year1800.societas`: a natural world. Find a town whose **Details** shows cloth workshops, and
   one whose workshops stand idle, and judge whether the reason is clear.
3. The stills beside the saves show what to expect; those ending `-idle` are from the second save.
4. Judge whether industry should arise unaided much sooner, and whether wares are worth a place in the trade
   views.

## Phase 9 handoff

- Electricity needs engines that actually appear. First make metals common enough to be used: more villages at
  beds, bigger trickles of ore, or settlement that grows where ore is.
- Put coal within reach of some worlds.
- Join station track to the drawn line.
- The web holds up to 255 entries; 51 are used.
