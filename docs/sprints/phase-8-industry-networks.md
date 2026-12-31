# Technology web Phase 8: industry and networks

Branch `industrial-networks-phase-8`, from main at bc457310 (PR #159). Phases 1 to 7 are merged.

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
version is 70; saves from version 64 load.

- **Conservation.** A season's work takes its iron, fuel and fibre from the village's stock before the ware
  exists. Rooms, engines, lines and ships cost timber and iron to build and to mend. Unmended, they fall down,
  stop or are given up.
- **Wares** are a new good. A village that has seen them wants them and saves a tenth of its farm work with
  them. A village that never meets them loses nothing.
- **Nothing to work means nothing happens.** A village that knows the craft and lacks the material keeps the
  knowledge; in time the craft lapses, and the Record says why.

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
- Works and lines are saved as they stand.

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

**Off-screen.** Industry runs on full regions, which is what play uses. The coarse aggregate path, used only by
tests and probes, approximates a merged village's inputs. The Phase 7 watched and unwatched differences remain.

## Checks

On Windows, December 30, 2026.

- Full native suite (770 tests) and the bounds-checked suite (312) pass. They ran in 182 s and 84 s against
  usual times of 140 s and 55 s, with other builds and runs on the machine.
- Godot smoke, brush, opening, audio and flow stages pass. Audio (83 s), flow (286 s) and opening (57 s) are
  over their usual times, as the Phase 7 report found on unchanged main.
- Repository hygiene (`tools/ci.ps1`), the technology web check and document links pass.
- The exported Windows build loads the showcase save and draws the same views.
- A version 69 save from main loads and passes the 21 tests that use it.
- Older tests changed: `technology_web_test.cpp` lists the eight new ids; the Silk Road test now removes the
  other rare beds, since worked beds are now dug; a goods-source check exempts wares; the flow test counts 21
  goods; the near-life fixture was rewritten for save version 70.

## Limits

- **Coal is out of reach.** No village on any seed has coal within reach (the nearest is 580 to 1,040 km), so
  engines burn timber.
- **Steam, rail and steamers do not arise unaided** by year 1800, or by year 2700 on seed 7.
- **Metal is rare in use.** At year 1800, 0 to 6 villages per world work iron and 0 to 29 copper. No
  workshop in the six worlds works iron.
- Cloth workshops spread widely. In the year read, 10% to 29% of them were short of material.
- The station's track is a short stub; it does not join the line drawn across the land.
- Trains and ships are small and to scale, and do not show while time is stopped.
- Crowding, water and sickness follow Phase 7. Works add smoke to foul water and nothing else.
- Refusal and transmission are recorded by the web's general rules; there are no industry-specific accounts of
  them.
- No person has play-tested it.

## Playtest

In `societas-playtest-saves\phase-8\`:

1. `phase8-showcase.societas`: **a set-up, not a history.** The biggest river town of seed 7 and its
   neighbours were given every craft and kept stocked for 40 years. Visit Hastath: its workshops, forge,
   furnace, engine house and station, then pull out to see the lines. Run time to watch trains.
2. `phase8-seed7-year1800.societas`: a natural world. Find a town whose **Details** shows cloth workshops, and
   one whose workshops stand idle, and judge whether the reason is clear.
3. `page-works.png` and the other stills beside the saves show what to expect.
4. Judge whether industry should arise unaided much sooner, and whether wares are worth a place in the trade
   views.

## Phase 9 handoff

- Electricity needs engines that actually appear. First make metals common enough to be used: more villages at
  beds, bigger trickles of ore, or settlement that grows where ore is.
- Put coal within reach of some worlds.
- Join station track to the drawn line.
- The web holds up to 255 entries; 51 are used.
