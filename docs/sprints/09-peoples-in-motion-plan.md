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

(pending)

### Phase 4

(pending)
