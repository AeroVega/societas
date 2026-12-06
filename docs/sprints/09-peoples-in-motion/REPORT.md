# Sprint 9 report: peoples in motion

Pull request: [#20](https://github.com/AeroVega/societas/pull/20)

The brief is [09-peoples-in-motion.md](../09-peoples-in-motion.md); the plan, with a record of each phase, is [09-peoples-in-motion-plan.md](../09-peoples-in-motion-plan.md). Every rule and number below is also in the decision log of [technical-design.md](../../technical-design.md). The pull request was ready for review when this report was written; it is now merged into `main` (`9d5ad9d`).

Branch `t3/sprint-9-peoples-in-motion`, from `main` at `7cbf6e0`. Commits: `c24a92b` (phase 1), `0053b1f` (phase 2), `b429f80` (phases 3 and 4), then verification, performance and this report.

## Summary

Part 2 now reads from the land, not from a panel.

1. **Its own interface.** No side panel, no mini-map column and no layer bar in Part 2. On screen: a chip per people, alert counts, the time bar, the tools, a few icon buttons. The pointer on anything on the land says what it is; a click pins one people's card. When time stops for something, the view glides to it and a pin marks it, with no banner. Part 1 keeps its mini-maps and layer bar; its panel became five icon tabs that fit without scrolling.
2. **Borders and activity.** The land each people uses is tinted its colour and outlined; land two peoples share is striped in both; land nobody works is left alone. Dots move along trade routes from giver to taker, as many as the route's real traffic, none when nothing moves.
3. **A split you can understand.** Distance alone no longer parts a people. A cluster out of touch for a century becomes a people of its own only if it also lives differently and has for 50 years. The record tells of the drift 25 years in, and a mark on the map shows it before the split.
4. **One war worth watching.** A war is a struggle over land both peoples work, begun by a year of pressure on one side. One short notice announces it; then the map shows it: the shared land ringed in red, a war mark, trade stopped, villages leaving the front. It ends when one side leaves the shared land, when the side that started it is at ease again, or by exhaustion.

The roughest parts:

- **Nobody has played it.** See "Playtest record".
- **The default world parts only once** (the dry plain's herders, as the Dadeim, at year 120), where Sprint 7's distance rule parted four or five peoples. Its wars recur over the same dry plain every 60 to 110 years.
- **Part 2 still misses 60 fps at the 1% low at the fastest speeds close up**, as it did before this sprint, and the native tick-budget tests miss today on both this build and `main`. See "Performance".

## Phase 1: Part 2's own interface

Before and after, the same save (the Sprint 8 walkthrough at year 621), camera and 2560 × 1417 window:

![Before: Part 2, regional](p1_before_regional.png)

![After: Part 2, regional](p1_after_regional.png)

Part 1, before and after (the default new planet):

![Before: Part 1](p1_before_part1.png)

![After: Part 1](p1_after_part1.png)

On demand: a people's card pinned (top left) and what the pointer says over a village:

![On demand](p1_after_on_demand.png)

Time stopped for hunger: the view goes there, a pin and a breathing ring mark it, the time bar shows why. A tool armed: what it would do, village by village.

![Time stopped](p1_after_stopped.png)

![A tool armed](p1_after_tool.png)

What was removed from the screen or moved behind a hover or click is listed item by item in the plan's Phase 1 record. In short: every explanatory paragraph (the dials' sentences, the 150-word legend, the tool paragraph, "Why here", the mana paragraph), the scrolling drawer, the event banners, the narrating flashes, the voice cards (now speech marks; the words on hover), the mini-map column and the layer bar. Alerts stay discoverable: counts under the time bar (warnings, hunger, raid threats, war), each a button to the next place, marks on the peoples' chips, rings and pins on the land. The only notices left: a war's beginning, and warnings where the player decides something that can't be undone (moving a river says "Permanent"; an armed act says "can't be undone"; the runaway alarm keeps its way back). Hover is the quick explanation; a click (or Esc to close) keeps a card open; the help (H) lists the keys. Colour is never alone: each people's swatch carries its way of life as an icon and its name, alerts carry icons and counts, shared land is striped rather than blended.

## Phase 2: borders and activity

The walkthrough's late save, regional view, interface hidden: the people's land (yellow), the Dadeim's (cyan), shared land striped, the Vidada and Kaikidaish at the edges; the cloudy grey land beyond the outline is nobody's.

![Borders](p2_borders_regional_land.png)

A busy and a quiet route at the same moment (paused): the people and the Vidada (546 person-years of food carried last year and salt: six dots, a broad route) and the people and the Kaikidaish (salt only: one dot, a thin route).

![A busy route](p2_route_busy.png)

![A quiet route](p2_route_quiet.png)

The busy route moving (frames 0.7 s apart): `p2_route_busy_moving_1.png` to `_3.png`.

The land use is derived from where villages are, every season; it is not a claim. Traffic is the food a route carried in its last full year (saved per contact); salt counts as a trickle. Routes are drawn along the path the yearly route search found, so a detour shows only when that path changes. No dot is a person or a load. Details in the plan's Phase 2 record.

## Phase 3: a split you can understand

The rule: one people while any chain of short routes joins its villages, however long the chain; a cluster out of touch for a century becomes a people only if its main way of life, its salt, or a remembered habit (building above a flood line) has differed from its people's for 50 years. Back in touch, the counts start over.

The three cases, checked natively (`sim/tests/sim/motion_test.cpp`):

| Case | Result |
| --- | --- |
| A 1,300 km river corridor of 13 villages, each within a short way of the next | One people for 300 years; nobody ever out of touch |
| A mountain crossing 660 km from the homeland, dry grass beyond (they herd there, farm at home) | Out of touch at once; "Drifting apart" told at year 25; a people of its own (named for the mountains and the herding) by year 140; the same after save and load mid-drift; the parting traces back to the drift |
| The same crossing, living the same way on both sides | One people for 200 years: out of touch alone doesn't part them |
| Out of touch for 30 years, then the way reopens | One people; the counts start over |

On the default world, watching from the start of Part 2: the herders on the dry plain drift from year 20, the record tells it at 44.8, and they part as the Dadeim at 119.8.

Year 101, the drifting village marked (its mark: the parting sign beside the herding sign), and what the pointer on it says:

![Drifting](p3_split_1_drifting.png)

![Drifting, why](p3_split_2_drifting_why.png)

Year 121, a people of their own, and the record traced back:

![A people of their own](p3_split_3_a_people_of_their_own.png)

![The record](p3_split_4_the_record.png)

The record's words (from the capture run): "Drifting apart: the dry plain 400 km north-east of the homeland … They live as herders, while the people live as farmers." Then "A people of their own: the Dadeim … Distance set them apart: they live too far, about 14 days' travel, from where the people began to meet them often. Apart, their ways drifted: they live as herders, while the people live as farmers."

## Phase 4: one war worth watching

The rule: land both peoples work (two districts or more, feeding 3,000 people) and one side pressed near it for a year (food for under seven months, hunger, or crowding). While it lasts: no trade, raids give way to it, each season both fronts lose people and stores; the balance of strength adds up season after season and every whole edge sends the weaker side's weakest village on the shared land away. It ends when one side no longer works the shared land, when the side that went to war is at ease for two years, or after twelve years. Then 60 years without war between them and 20 without trade.

Checked natively: neighbours who share two districts, one side hungry a year, go to war (not before the fourth season), trade stops, both lose people, it ends and traces back to its beginning, and no new war comes for a generation (the same after save and load); Sprint 7's raid (crowded raiders beside full stores 330 km away) stays a raid; the same neighbours fed after two hungry seasons stay at peace.

On the default world (watching): wars between the people and the Dadeim over the dry plain at years 379 (2 years), 453 (3), 519 (8), 601 and 710, each ending when the people are at ease again. The walkthrough opens at year 510 (`tools/peoples-in-motion.ps1 -War`), before the eight-year war.

Before (year 511), the onset (year 519: the notice, the red ring, war marks on both chips and in the alerts), and the shared land:

![Before](p4_war_1_before.png)

![The onset](p4_war_2_onset.png)

![The shared land](p4_war_3_the_shared_land.png)

Four years in, and what the pointer on the war's mark says (since year 519; 53 districts that feed 116,278; evenly matched; the dead on each side; villages left):

![Four years in](p4_war_5_years_in_why.png)

Peace (year 527: the ring gone, a pin, the route red for a generation), and a generation later (year 560: the route amber again):

![Peace](p4_war_6_peace.png)

![A generation later](p4_war_7_a_generation_later.png)

In motion, frames a second apart at a season a second: `p4_war_motion_1.png` to `_4.png`.

The record's words (the capture run): "War: the people and the Dadeim. The people and the Dadeim both work the land around the dry plain 370 km north-east of the homeland, 53 districts that feed 116,300 people. Now they fight for it. | The people are pressed there: at the lake shore 300 km north-east of the homeland they are going hungry." Then "Peace: … After 8 years of war, the people are at ease again: the hunger that drove them to it has passed. 2,640 people of the people and 2,610 people of the Dadeim died in it."

The player's hand: only the land and the weather. Rain on the pressed side before a year of pressure takes away the reason (the third native case); a fed side fights harder (strength counts food); a moved river changes what the shared land feeds. No orders, no picking a winner.

Sprint 8's trace still works in the game: the old village site's clue in the inspector and "Trace it in the record" (`p4_sprint8_old_site.png`, `p4_sprint8_traced_back.png`).

## How it was checked

| What | How | Result |
| --- | --- | --- |
| Native tests | `build/sim_tests`, run alone on the final build | 220 cases (26 diagnostics skipped): 218 pass; the two tick-budget tests fail (Part 1 36.4 ms, Part 2 38.1 ms against 33), as they do on `main` today: see "Performance" |
| Sprint 9's cases | 11 new native tests in `sim/tests/sim/motion_test.cpp` (land use, mixed land, traffic, the three split cases and the interruption, war onset and end, raids that stay raids, peace when fed) and Sprint 7's mountain test updated | All pass |
| Play-scene flow test | `tools/smoke-test.ps1` | Passes, with new checks: Part 1 shows its panel, maps and layers; the panel has no scroll and its tallest section is 615 px; Part 2 has no side panel, maps or layer bar; loading a Part 2 save gives the same layout; a stop shows a pin and the time bar's icon; a chip per people; a click pins a card; the tool preview shows |
| Captures | `tools/peoples-in-motion.ps1 -Shots` (`game/scripts/motion_shots.gd`): interface, borders, Sprint 8's trace, the split, the war | I looked at each and fixed what they showed (below) |
| Frame rate | `tools/benchmark.ps1 -Part2Only` (this build twice, `main` three times) and `-Part2Save` on the late save (twice) | See "Performance" |
| Native timing tests | Both builds alternately, three times each | See "Performance" |
| A person at the keyboard | Not done | No one has played this build |

Fixed after looking at the captures: chips and corner buttons that vanished on bright land (solid backgrounds); a tooltip and a card stretched tall by labels that wrapped before they had a width, and by freed children still counted (removed first); dots too large close up; outlines too heavy close up; a war's beginning swallowed by a hunger stop in the same season (a war's beginning is now always told); the war's pin sitting under the war's mark; the war's red ring too faint at the low point of its breathing; the inspector covering the top-right buttons in Part 2.

## Performance

`tools/benchmark.ps1` at 2560 × 1440, fullscreen, vsync off, on the reference machine (Ryzen 7 7800X3D, Radeon RX 9070 XT). The JSON files are beside this report (`benchmark_*.json`; `benchmark_base_*` are `main` at `7cbf6e0`, run from a scratch worktree with the same DLL build process).

**The standard Part 2 world** (`-Part2Only`: the default world committed at once and run until peoples have parted). This build twice, `main` three times (two at the start of the sprint, one between this build's two runs). 1% lows in fps:

| Segment | `main` | This build |
| --- | --- | --- |
| a season a second, homeland | 65.5, 64.2, 67.6 | 68.7, 49.0 |
| a year a second, homeland | 67.7, 61.5, 61.1 | 66.7, 69.4 |
| 3 years a second, homeland | 62.0, 62.3, 58.8 | 65.7, 68.7 |
| 10 years a second, homeland | 59.1, 55.9, 57.1 | 64.4, 66.7 |
| 30 years a second, homeland | 57.0, 54.5, 51.5 | 63.6, 65.8 |
| 30 years a second, planet view | 59.2, 56.7, 54.8 | 65.4, 67.6 |
| a year a second, rain armed | 58.9, 60.5, 57.8 | 64.7, 58.4 |
| a year a second, river tool armed | 55.3, 60.2, 56.5 | 61.5, 65.2 |

Averages 173 to 211 fps for this build, 164 to 194 for `main`; the simulation's tick 15.5 to 21.6 ms (`main`: 15.0 to 21.5).

- **The two worlds differ**: the new rules change the history, so this build's benchmark world has 1.07 million people in 192 places at its first segment, `main`'s 0.88 million (both 192 places). Read the comparison as "no regression", not as a clean measurement of a gain.
- **The fast segments improved** (30 years a second close up: 63.6 and 65.8 against 51.5 to 57.0). The likely reason is Part 2's panel: Sprint 7 measured its rebuilds at 10 to 12 ms, and it is gone. Not profiled.
- **Two readings below 60**: the first segment of one run (49.0; the first segment after a fresh start has read low before, as shaders compile) and rain armed in the same run (58.4, against 64.7 in the other run).
- **Part 2 at 30 years a second close up now meets 60 fps at the 1% low in both runs** on this world; it missed in every `main` run.

**The late game** (`-Part2Save build/world_remembers_y620.societas`: the Sprint 8 walkthrough at year 621, regenerated under this sprint's rules: 1.1 million people in 192 places, two peoples at war). This build, twice: 1% lows 56.6 and 65.9 (a season a second), 65.9 and 66.3 (a year), 66.0 and 65.1 (3 years), 56.5 and 60.7 (10 years), 61.3 and 61.3 (30 years), 65.2 and 63.9 (planet view), 64.8 and 65.7 (rain armed), 66.7 and 67.7 (river tool armed). It is a different world from the one `main` was measured on (`main` can't load save version 10), so there is no before-and-after here. **10 years a second close up misses 60 in one of two runs (56.5).**

**The native tick-budget tests miss today on both builds.** Run alternately, three times each: Part 2 at 30 years a second with 481,000 people in 145 places, `main` ticks 20.4 to 20.7 ms and this build 20.9 to 21.9 ms (0.2 to 1.5 ms more: the land use worked out each season and the war checks); the snapshot with the view and a preview reads 31 to 36 ms on both, varying more between runs than between builds. Tick plus half a snapshot: about 37 ms on both, against 33. Sprint 8 measured 31.6 ms on the same test; Part 1's test (no society code) also misses today on both builds (33.3 ms on this build). The machine is slower today than when Sprint 8 measured; this build adds up to 1.5 ms of tick on top.

## Adversarial review of the diff

I reviewed the diff myself, reading for state kept across saves, references across removals, determinism, misleading visuals and per-frame cost.

| Finding | Fix | Checked by |
| --- | --- | --- |
| **Villages emptied by war lingered.** The first version moved a besieged village's people into another village and left an empty group behind, which the front then "lost" again every season (30 to 48 villages "left" in one war). | Emptied villages are removed at the season's end, after every pointer into the groups is done with; everything that holds a group id already tolerates a missing one (checked: problems, myths, river traces, contacts' markets). The land use is worked out again when any is removed. | The war diagnostic's counts; the native war test |
| **Every war stalled.** Villages with no free land never left, so wars always ran twelve years and restarted 40 years later. | The front moves by accumulated advantage; a village with no free land goes to its own people's nearest village. | The default-world diagnostic (war lengths 2 to 8 years) |
| **A war's cause could be false.** The record named the worst-fed village ("11 months of food") when the side was pressed by another village's hunger or crowding. | The cause names the village that is actually pressed, and how. | The capture run's record |
| **A war could start unannounced.** The "not twice in a few years" rule dropped a war's stop after a hunger stop in the same season. | Exempt; and the interface announces a new war from the state, whatever the attention setting. | The capture run (the notice at year 519) |
| **The land use cost time in every snapshot.** | Worked out once a season by the society (the wars need it then), not saved, and in a loaded game once for its first snapshot; flat sorted arrays instead of nested maps. | The tick-budget test (see "Performance") |
| **The war's front was found by scanning every group against every shared cell.** | A sorted set of the shared land and its neighbours, searched once per group. | Reading the code |

Determinism: nothing random is added; ties keep the lower people id; the land use is derived from saved state and worked out the same way after a load (a native test saves and loads mid-drift and mid-war and continues byte for byte). Saves: version 10, every new field range-checked on load; the near-life fixture rewritten. The view reads snapshots only.

What the map might overstate, and how it is guarded: the tint is land a people's villages work, not a border; a dot is traffic, not a person; a detour is only ever the route the simulation took; the red ring is the shared land as the core defines it, recomputed each season.

## Playtest record

- **A person at the keyboard: none.** The play scene was driven by scripts: the headless flow test and the capture runs. Nobody unfamiliar with the design played it, so the brief's questions ("Who lives where? Why did they split? How did you know a war had started, and what made you want to keep watching?") have no answers yet.
- **What I saw in the captures (observation):** regional view, the outline makes who lives where readable without a panel; shared land reads as striped; the busy and quiet routes differ in breadth and dot count, though both routes are short on this world (the peoples are neighbours) and the dots crowd. The drift mark sits alone on empty dry plain before the split. The war's ring and mark are clear at onset; at regional zoom the red ring sits beside the peoples' outlines, which makes three lines at the war's edge.
- **My interpretation, not observation:** the split now reads in the record better than on the map: the map shows a lone village with a mark, then a new colour; the reason (herding apart) is one hover away. A player who never hovers sees the colour change, not the why.

## Decisions for your review

Each is in the decision log with its reasoning.

1. **Part 2's interface** (the full list is in the plan's Phase 1 record). Is the chip strip, the pinned card and hover enough, or is something now too hard to find?
2. **What counts as a people's land**: its villages' districts and half of each neighbouring one (a ring farther for herders). Herders' land therefore spreads over farmers' (the Dadeim's whole range on the dry plain is shared with the people).
3. **Traffic**: last year's food plus salt as a trickle. On a well-fed world most routes carry salt only (one dot).
4. **When a people parts**: a century apart and 50 years of a different way of life, salt or flood habit. The default world now parts once. Should stories or crops count as practices?
5. **War**: its stake (two districts feeding 3,000), a year of pressure, the front's movement, the end at ease after two years, 60 years of peace. On the default world wars recur over the same dry plain.
6. **Save version 10.**

Carried forward from Sprint 8 and earlier: the lists in the [Sprint 8 report](../08-world-remembers/REPORT.md) are unchanged, except Sprint 7's decision 11 (what makes a people; replaced, item 4) and decision 15 (trade and raids: war now takes over where land is shared).

## Known issues and limits

- **No one has played it.**
- **Few peoples on the default world** (two), so the strip, routes and wars there are about one pair.
- **Wars between the same two peoples recur** every 60 to 110 years over the same land while it stays shared.
- **A war doesn't reroute other peoples' trade** (no third people's route passes the dry plain on the default world; the route search doesn't avoid war zones yet).
- **Hex edges show** in the outlines (cell to cell), unsmoothed.
- **Voices** are speech marks; their words need a hover. The chronicles (L) keep them all.
- **The level-7 world in a determinism test no longer parts within 600 years**; that test no longer requires a split.
- **Saves from Sprint 8 and earlier don't load** (version 10).

## For Connie to try

1. From PowerShell at the repository root: `tools/peoples-in-motion.ps1`. It builds, writes the walkthrough's saves (the default world, seed 1, watching from the start of Part 2) and opens year 100, paused. (A tool run: its saves and settings are kept apart from yours.)
2. Without opening anything, say who lives where. Rest the pointer on the mark over the village alone on the dry plain to the north-east. Let time run (3 years a second): around year 120 it becomes a people of its own. Then open the record (the book, top right, or Y).
3. Close it and run `tools/peoples-in-motion.ps1 -NoBuild -War`: year 510, paused. Let time run at a year a second. Around year 519 a war begins: watch the notice, the red ring and the marks. Rest the pointer on the war's mark now and then. It ends around year 527.
4. Try changing it: from the year-510 save, rain (R) on the hungry villages by the lake shore north-east of the homeland before year 518, and see whether the war comes.
5. Part 1: start a new planet and look at the left panel's five tabs; the mini-maps and layer bar are still there.
6. The brief's questions, for you or a player given only steps 1 and 3: Who lives where? Why did they split? How did you know a war had started, and what made you want to keep watching?
