# Sprint 9 plan: peoples in motion

The brief is [09-peoples-in-motion.md](09-peoples-in-motion.md); the handoff is [09-peoples-in-motion/REPORT.md](09-peoples-in-motion/REPORT.md). Branch `t3/sprint-9-peoples-in-motion`, from `main` at `7cbf6e0`.

## Baseline

- Commit `7cbf6e0` (Sprint 8 merged, then the roadmap update).
- Scenario for captures and the late-game benchmark: `build/world_remembers_y620.societas`, the Sprint 8 walkthrough at year 621 (default world, seed 1; 1.1 million people in 192 places, five peoples, three old village sites), written by `build/sim_tests -tc="the world remembers: write the late save*" --no-skip`. Opened paused.
- Views: regional (close-up camera at 0.12 globe radii over the homeland, tilt 55°), close up (0.035, tilt 52°), the planet view, and Part 1 on the default new planet. Window 2560 × 1417 (the captures) and 2560 × 1440 fullscreen (the benchmark).
- Persistent text on the Part 2 screen at baseline: a 350 px left drawer that scrolls (title and subtitle, a sentence of who and when, three dials each with an explanatory sentence, a 150-word legend, a paragraph on what sets peoples apart, five peoples at four lines each, a list of relations between peoples, stories, what to watch, mana with a paragraph, a tool paragraph, time and attention, "Why here" with a paragraph each, a closing paragraph); the 8-map mini-map column on the right; the overlay bar with a caption; event banners that stop time with a paragraph and a voice; narrating flashes ("Clouds gather…"); voice cards on the land.
- Part 1 at baseline: a left drawer that scrolls (life, fate, orbit, planet, water, acts, moon, readings, chart, sculpt with a paragraph of mouse help), the mini-map column, and the overlay bar with a caption.
- Map signals at baseline: settlement discs (colour by food), a halo per settlement in its people's colour, names, routes (pale dashed met, amber trade with four dots that move whatever the traffic, red raid), burned and abandoned discs, warning and hunger rings, old village sites.
- Conflict at baseline: raids only (Sprint 7): a raid warning after two hungry seasons beside full stores on an open route, a raid a season later; raids came in runs between the same two peoples. No war.

## Phases

| Phase | Outcome a player can see | Checks |
| --- | --- | --- |
| 1. Part 2's own interface | Part 2 opens on the land with no drawer: a strip of peoples (swatch, way-of-life icon, name, numbers), alert counts, the time bar, a tool dock and a few icon buttons. Hover explains; click pins a short card. Time stops for an event by gliding to it and marking the place, not with a banner. The mini-map column and the overlay bar stay in Part 1 only; Part 1's drawer becomes sections that fit without scrolling. | Before-and-after captures at the same state; flow test (entry into Part 2 and loading a Part 2 save give the same layout; Part 1 keeps its tools); inventory of what was removed or moved |
| 2. Borders and activity | Outlines of the land each people uses at regional zoom, mixed where two peoples share it, nothing on empty land; dots on trade routes from the route's real traffic, none when it closes, a detour only when the route changed; a still cue for route state when paused or with reduced motion. | Native test for the land-use field and route volume; captures: settled, mixed and unclaimed land; a busy and a quiet route |
| 3. A split you can understand | A people splits after sustained loss of meaningful contact and a diverged local practice, not distance alone. A long connected river corridor stays one people; a short mountain crossing that loses contact develops a different habit, then splits; a brief interruption doesn't split. | Three deterministic native cases; save and load with any new state; the reason readable on the map and confirmed in the chronicle |
| 4. One war worth watching | War as a continuing relationship, recognised at onset with one short notice, then shown by the map (participants, a contested place, trade drying up or detouring, resuming at peace). Comes from simulated conditions; the player can only change the physical world. Raids that don't become war stay raids. | Native cases: war onset and end; a comparison where raids stay raids; an alternative outcome under a different world state; integrated seeded run |

Then: Windows build from a clean checkout, native tests, smoke test, benchmark (regional and close up, fast time, 2560 × 1440, against the baseline), captures in motion, the report.

## Records

Each phase ends with a commit and a short entry below.

### Phase 1

Baseline benchmark (`main` at `7cbf6e0`, a scratch worktree with the same DLL, two runs each, 1% lows in fps): the standard Part 2 world (806,000 people in 192 places) 65.5/64.2 at a season a second, 54.5–57.0 at 30 years a second close up, 56.7–59.2 in the planet view at 30 years a second, 55.3–60.5 with a tool armed; ticks 15 to 21 ms. The late save (year 621): 63.2–69.6 close up, 61.7–66.1 in the planet view. Files: `09-peoples-in-motion/benchmark_base_*.json`.

What changed, removed or moved (captures `09-peoples-in-motion/p1_before_*.png` and `p1_after_*.png`, same save, camera and 2560 × 1417 window):

| Was on screen | Now |
| --- | --- |
| Part 2's scrolling left drawer: title, subtitle, a who-and-when sentence | Gone; the year and season stay in the time bar |
| Three dials, each with an explanatory sentence | Per people, on its card (two thin meters; the sentence on hover) |
| The 150-word legend and the "what sets peoples apart" paragraph | Gone from the screen: the pointer on a village, route, mark or ring says what it is; Help (H) lists it |
| Five peoples at four lines each, "smaller peoples" line | A chip per people (swatch with their way of life drawn in it, name, number, marks for hunger, raiders, war); click pins one card |
| "Between peoples" list | On the card, one row per neighbour (icon for met, trade, raids, war; days apart; goods on hover); on the land by route colour |
| Stories they tell | On the card, by title; what each changed on hover |
| What to watch (problems with cause, people at risk, advice) | Alert counts under the time bar (warnings, hunger, raid threats, war), each a button that turns the view to the next; the ring on the land says the rest on hover |
| Mana with a paragraph | A mana badge (top right); what earns it on hover; glows when mana comes |
| Tool paragraph and long previews | A tool dock (icon, name, cost); armed, a preview of up to four villages with before → after; "Permanent" on moving a river |
| Time and attention controls, history/chronicles/replay buttons, "Why here", closing paragraph | Skip (F) and when-to-stop (bell) in the time bar; record, chronicles and the view in the top-right; replay and "Why here" stay in the record and the naming dialog |
| Event banners that stop time (title, paragraph, voice, three buttons) | The view glides to the place; a pin (icon and a word or two) marks it, a ring breathes there, hovering says what happened, clicking opens the record; the time bar shows why time stopped |
| Voice cards on the land | A speech mark in the people's colour; the words on hover; all in the chronicles (L) |
| Narrating flashes ("Clouds gather…", "The river breaks…", "A volcanic age begins…") | Removed: the land shows them. Short confirmations for saves, safe points and refusals remain |
| The mini-map column in Part 2 | Part 1 only; Tab does nothing in Part 2 |
| The layer bar and its caption in Part 2 | Hidden; number keys still switch layers, and a badge (bottom left) names a non-default layer with its legend and a way back |
| Part 1's scrolling drawer | Fixed on top: "Begin the age of life", life's progress, the two fate dials (a warning line only when there is one); below, five icon tabs (first life, orbit, planet, sculpt, acts and moon), one shown at a time; mouse help, notes and captions moved into tooltips. Tallest section 615 px |
| Part 1's layer bar captions | Into the buttons' tooltips; legends kept as gradients and swatches |
| The first-life banner | The view turns to the place (as before), the globe marks it, the time bar shows why time stopped |
| The fate alarm | Kept (it offers the way back from a runaway): title, one line, two buttons |

Checks: the flow test passes with new checks (Part 1 shows its panel, maps and layers; the panel has no scroll and fits 720 px in every section; Part 2 has no side panel, maps or layer bar; loading a Part 2 save gives the same layout; a pin and the time bar's icon on a stop; a chip per people; a click pins a card; the tool preview shows). Native code unchanged.

### Phase 2

- **The land each people uses** (`land_use` in `sim/peoples.h`, computed into each Part 2 snapshot): a group's own district, plus the neighbouring districts its fields, pasture and gathering grounds reach (half each), plus a ring farther for herders. A people uses a cell from a reach of 0.5; two peoples that both do share it (mixed); sea and land nobody reaches are no one's. No new claim system: it is derived from where villages are, every snapshot.
- **Drawn** (`society_view.gd`): one people's land tinted its colour, shared land striped in both, no tint on empty land; each people's outline runs inside its edge in its colour over a dark line, so neighbouring peoples whose colours are alike still part. Halos only close up, where they tell one village from the next; regional and planet views use the tint.
- **Traffic** (`Contact::carried_last`, saved): the food a route carried in its last full year; salt counts as a steady trickle. Dots (1 to 8 a route, 96 in all) move from the side that gives to the side that takes, only while time runs, a little faster at faster speeds; none on a route that carries nothing; with reduced motion they stand evenly spaced. Close up and regional only. The route's breadth grows with its traffic, so a still frame reads too. No dot is a person or a load. Detours: a route follows the path the yearly route search found; nothing draws a path the simulation didn't use.
- **Save version 10.**
- Checks: three native tests (`sim/tests/sim/motion_test.cpp`: a people's land is its villages and the land they work, sea and far land no one's; land two peoples both work is mixed, far villages leave the land between unclaimed; a route's traffic is last year's food, busy in a lean year and gone once no one needs it, and survives save and load). Captures `p2_*.png` on the walkthrough's late save: 779 cells used, 70 of them shared; the people–Vidada route (546 person-years last year and salt, six dots, broad) beside the people–Kaikidaish route (salt only, one dot, thin) at the same moment, and the busy route moving.
- The shared test helpers moved to `sim/tests/sim/made_up_land.h`.

### Phase 3

- **The rule** (`yearly_peoples`, `sim/peoples.h`): groups stay one people while any chain of short routes (10 days a link) joins them, however long the chain; Sprint 7's second test (more than 20 days from the homeland) is gone, so distance alone no longer parts anyone. A cluster out of touch with its people's heart becomes a people of its own only when it also lives differently and has for 50 years (`kDivergeYears`), on top of Sprint 7's century apart. "Differently" reuses what the simulation already has: the cluster's main way of life, whether most of it has salt near at hand, and whether most of it builds above a flood line (Sprint 8). Back in touch, `apart_since` and `diverged_since` start over.
- **Told before it happens**: once a cluster has been apart and different for 25 years, the record says so ("Drifting apart: …": out of touch since when, what differs); the parting's entry gives both reasons and traces back to it. On the map, a mark over the drifting village shows the parting sign and the practice that differs; the pointer on it says since when.
- **Thresholds and why**: Sprint 7's century apart stays (dialects drift in centuries; customs in a few generations); 50 years of a different practice is two generations keeping it; 25 years before the record tells, so a passing drift isn't told.
- **New saved state**: `Group::diverged_since`, `divergence`, `drift_record` (save version 10, tested by save and load mid-drift).
- **Checks** (`motion_test.cpp`): a 1,300 km river corridor of 13 villages stays one people for 300 years; a 660 km mountain crossing whose far side herds on dry grass drifts (told at year 25) and parts (by year 140), named for the mountains and the herding, the same history after a save and load; the same crossing living the same way stays one people for 200 years; out of touch for 30 years, then the way reopens, and they stay one people. Sprint 7's mountain test now puts dry grass beyond its ridge.
- **On the default world** (seed 1, level 8, watching): the herders on the dry plain drift from year 20, the record tells it at 44.8, and they part as the Dadeim at 119.8. Sprint 7's rule parted four or five peoples there by distance; now one parts, for a reason the map and record show. On the coarser level-7 world used by a determinism test, nothing parts in 600 years; that test no longer requires a split.

### Phase 4

- **The rule** (`war_season`, `sim/peoples.h` `war::`): a war needs land both peoples work (the land use's shared districts, at least two, feeding 3,000 people or more) and one side pressed near it a whole year (food for under seven months, hunger, or crowding). While it lasts: no trade, raids give way to it, each season both fronts lose people (1.2% a season, more on the weaker side) and stores; the balance of strength on the shared land adds up season after season, and when one side's edge adds to a whole, the weaker side's weakest village there leaves (to free land away from the fighting, or to its own people's nearest village; empty villages are removed at the season's end). It ends when one side no longer works the shared land, when the side that went to war has been at ease two years, or after twelve years, worn out. No new war between them for 60 years; no trade for 20 after peace.
- **Not a pile of raids**: a raid's rule is unchanged and needs no shared land; war needs shared land and a year of pressure, and is declared at its onset. A war's beginning always stops time when attention allows (exempt from the "not twice in a few years" rule), and the interface announces it whatever the setting.
- **What the player sees**: a short notice ("War", both peoples' colours and names) that goes once time runs; the shared land ringed in red; a war mark at its middle; war marks on both peoples' chips and a war count in the alerts; the route between them red with no traffic; burned and abandoned villages at the front; the pointer on the mark: since when, what it is fought over and what it feeds (and at first), who is stronger on the shared land, the dead on each side, villages left. Peace: the ring goes, a pin marks it, the route stays red a generation, then trade may resume.
- **The player's hand**: only the land and the weather. Rain on the pressed side before a year of pressure takes away the reason (tested); a fed side fights harder (strength counts food).
- **Checks** (`motion_test.cpp`): neighbours who share two districts, one side hungry a year, go to war (not before the fourth season), trade stops, both lose people, it ends and traces back to its beginning, and no new war comes for a generation, the same after save and load; Sprint 7's raid (crowded raiders, full stores 330 km away) stays a raid; the same neighbours fed after two hungry seasons stay at peace.
- **On the default world** (watching): wars between the people and the Dadeim over the dry plain at years 379 (2 years), 453 (3), 519 (8), 601, 710; each ends when the people are at ease again. The walkthrough's save is year 510, before the eight-year war.
- **Tuning that got here**: a first version stalled every war to "worn out" (villages with nowhere free to go never left) and restarted it 40 years later; a second ended wars a season after the pressure eased (one-year wars). The diagnostic `wars on the default world (diagnostic)` prints each war season by season.

The integrated run: `tools/peoples-in-motion.ps1` writes both saves (paused) and opens one; `-Shots` captures the sprint's pictures (`p3_*.png`, `p4_*.png`).
