# Sprint 2 report: a planet you can shape

Pull request: https://github.com/AeroVega/societas/pull/2

## Summary

The game now starts like a game. It opens on a title screen; New game picks a start and one preset on each of six axes, each labelled by difficulty; and the planet runs from 1 hour to 1 million years per second. At geological speeds the climate shows whole years, and the carbonate-silicate thermostat answers an orbit nudge over a few hundred thousand years: the planet cools at once, carbon dioxide builds up, and it warms part of the way back. Brushes stop at gravity's limit and say so, Ctrl+Z and Ctrl+Y undo and redo whole drags and settings, saves go to named slots with an autosave, and the default view is True colour, with no visible hexes. Developer mode (F3) brings back the raw cells, the engine's full ranges and the debug readouts.

Every one of the 3,072 preset combinations is a living planet, by test. At 2560 × 1440 every benchmark segment, up to 1 million years per second and sculpting with undo, holds 60 fps at the 1% low (116 to 134 fps).

The roughest parts:
- **Nobody has played it.** Every step of the outcome below was checked by script, test or screenshot; none by a person at the keyboard.
- **Four distortions and two moved presets** came out of the habitability test (listed below) and need your review. Cool moved twice; the second move came with the climate fix below.

Update, Dec 4, 2026: Connie played the build for about an hour on Dec 3. The feedback became the [sprint 3 direction](../03-the-planet-comes-alive.md).

## After review: the annual climate on tilted planets

The first version of this report listed the annual climate running 2 to 4 °C warm on strongly tilted planets, so switching speeds showed a jump. It is fixed. A diagnostic test (`sim/tests/climate/annual_bias_test.cpp`) compares the two climate modes band by band on one planet. It found that the first comparison was itself unsettled: a new planet's ocean takes years to settle, longer than the spin-up ran. Settled, the gap was 1.3 °C on the default planet and 2.5 °C at 60° of tilt. Five causes, each fixed and measured (the decision log has the detail):

1. The seasonal mode's step understated the heat flowing into or out of a surface far from its equilibrium, so polar seas in a dark winter ran 2.7 °C cold. This was a seasonal-mode error, not an annual one.
2. The annual mode's radiation for a swinging temperature left out that a warm season is also a humid one.
3. Snow that lingers into spring keeps land cold while the sun climbs. Land that can see snow now runs a quick model year of the seasonal equations.
4. That model year also sees the sea's seasons, which come nearly three months after the sun's, and the global mean's.
5. The annual mode's rain belts stood still. At 60° of tilt the seasonal rain belt reaches 24°, so the subtropics got a third of their rain and too little snow.

A new planet's spin-up now starts from the annual mode's settled state. Results with the seasons settled (level 5):

| Planet | Annual mode | Seasons | Gap before |
| --- | --- | --- | --- |
| Default | 14.60 °C | 14.63 °C | +1.3 °C |
| 60° of tilt | 17.20 °C | 16.95 °C | +2.5 °C |

Tests now pin both: within 0.4 °C on the default planet and 0.6 °C at 60° of tilt. The cost at level 8: a 1 million year per second tick goes from 14.3 to 18.9 ms and a seasonal one from 12.7 to 13.7 ms, both well inside the 33 ms budget. A sculpting tick, already tight, now runs past it, so simulated time slows a little more while you sculpt; the frame rate is unaffected (a rerun of the benchmark, with the first-life follow-up on top, holds 112 to 133 fps at the 1% low in every segment).

Two knock-on changes:
- **The thermostat recalibrated:** the weathering reference follows the default planet's settled annual mean, 15.45 °C (was 15.7). Over 10 million years its CO2 goes from 335.1 to 337.0 µbar; the e-folding time is 240,000 years.
- **Cool moved again, from 4% to 2% less sunlight (a/D 1.01).** With the warm bias gone, four of the 3,072 combinations started below 0 °C, all with Steep tilt, Cool and Very long year. Of the moves measured, this was the only single one that cleared them; the test did not change. All 3,072 combinations pass, with mean temperatures of 8.9 to 24.3 °C after 5 million years.

## How to launch

```powershell
tools/run-demo.ps1          # build if needed, then open the game (title screen)
tools/smoke-test.ps1        # headless extension check, then a scripted walk through the play scene
tools/build.ps1 -Tests      # build and run the native tests
tools/benchmark.ps1         # frame-rate benchmark, fullscreen 2560 x 1440, JSON report in build/
tools/review-kit.ps1        # renders the templates and default seed in every view into this folder
tools/screenshots.ps1       # the sprint 1 screenshot set
```

The full habitability sweep (all 3,072 combinations, about 175 s on 14 threads) is a named test case:

```powershell
build/sim_tests -tc="every preset combination*all*" --no-skip
```

## Controls

| Input | Action |
| --- | --- |
| Left-drag | Spin the globe, or sculpt when a brush is on (one drag is one undo step) |
| Right-drag | Spin the globe |
| Mouse wheel | Zoom |
| Click | Inspect a cell: values, the explain breakdown, and the gravity limit when it applies |
| 1 to 6 | True colour, temperature, rainfall, biomes, winds, ice |
| Space | Pause or resume |
| + / − (or . / ,) | Faster or slower, from 1 hour to 1 million years per second |
| R / L / M | Raise, lower or smooth brush |
| [ / ] | Smaller or larger brush |
| Ctrl+Z / Ctrl+Y (or Ctrl+Shift+Z) | Undo or redo |
| Esc | Brush off and inspector closed first; then the pause menu |
| F5 / F9 | Quicksave or quickload ("Quicksave" slot) |
| F3 | Developer mode |
| N | Day-night shading |
| H or F1 | Help |

## The outcome, step by step

| Step | What happens | Checked by |
| --- | --- | --- |
| 1. Title screen | New game, Load game, Options, Quit | Screenshot (`screen_title.png`) |
| 2. New game | Start, seed, six axes with difficulty labels, Earth-like, a difficulty summary, Create | Screenshot (`screen_new_game.png`); the preset table, summary and creation by native and smoke tests |
| 3. True colour, overlays 1 to 6 | Bare rock, snow, ice and sea; no hexes; overlays switch | Screenshots and the review kit (48 renders); "no green" by the smoke test |
| 4. Geological time | 1 million years per second; nudge the orbit; cooling, ice, CO2 build-up, recovery | Native tests (`geological_test.cpp`); screenshot `screen_geological_time.png` (600,000 years after a nudge to 1.02); the flow test runs it in the play scene |
| 5. Undo and the gravity limit | Ctrl+Z / Ctrl+Y; brushes stop at 9 km on Earth; the ring turns amber and the inspector says why | Native tests (`undo_test.cpp`); the smoke and flow tests through the bindings. The amber ring and the message were not seen by a person or screenshot |
| 6. Named slots, quit, load, autosave | Save to a slot, quit to title, load it, find the autosave | The flow test (save, list, load, a version 1 save, two autosaves); screenshot of the save menu. Quit to title and load from the title screen were not driven by script |
| 7. Developer mode | Raw cells, full ranges, debug readouts | Screenshot (`screen_developer_mode.png`); the core's band lift by native and smoke tests |

![Geological time: 600,000 years after an outward nudge, CO2 has doubled and the planet is warming back](screen_geological_time.png)

![New game](screen_new_game.png)

The review kit, with your checklist, is in [REVIEW.md](REVIEW.md).

## What was built, by phase

1. **Geological time.** Five speeds up to 1 million years per second (about 33,000 years a tick). When a tick spans half a year or more the climate runs in an annual mode: annual-mean sunlight (cached per orbit), annual winds, surfaces at their annual equilibrium, and ice and snow from the annual mean plus an estimate of the seasonal swing, weighted by sunlight. A Newton step on the global mean and a per-cell ice-albedo solve make a nudge settle in 2 or 3 ticks, so 1,000 and 1 million years per second end in the same place. The atmosphere balances at the Earth-like start and steps stably over 33,000 years. The core keeps a 512-sample history of CO2 and mean temperature, drawn as a chart in the HUD. Saves moved to version 2; a version 1 file written by the sprint 1 code loads in the tests.
2. **Presets and the tuning band.** Six axes of presets as data in the core, the ocean level solved from the terrain for the oceans preset's share of sea, and a band the core enforces in play (developer mode lifts it). The habitability test creates every combination and checks it as created, after 5 million years at geological speed, and after a year back at seasonal speed.
3. **Undo and gravity.** Undo, redo and stroke grouping are commands in the core, so replay reproduces them exactly. Relief is capped at 9 km up and 11 km down on Earth, scaled by the inverse of gravity, for brushes and for created terrain.
4. **Title flow, saves and options.** Title, New game, the pause menu, named slots whose headers list without loading planets, saves written on the sim thread (temporary file, then rename), an autosave that keeps the previous one, and options in `user://settings.cfg`. One code-built instrument-panel theme serves every screen.
5. **True colour and developer mode.** The player's globe is a mesh of cell centers joined by one triangle per cell corner, and each pixel is coloured from the cells' interpolated values: coastlines are smooth contours, and no hexes show. Developer mode swaps in the sprint 1 hex-fan mesh. One palette feeds the shaders and the legends.
6. **Review kit, readability, benchmark, docs and review.** Below.

## Tests

- **Native (doctest):** 103 test cases and 356,732 assertions, all passing. Five diagnostics are skipped by default: the sprint 1 climate calibration report, the level-9 timings, the thermostat calibration report, the full habitability sweep and a filtered sweep for tuning. New this sprint:
  - geological time: the speeds and the annual mode, the seasonal-mean ramp against brute force, the orbit phase at 4 billion years, the balance at the start, stability and monotone approach on 33,000-year steps at temperatures from −80 to 200 °C, NaN inputs, the default planet over 10 million years (CO2 335.1 to 334.8 µbar, temperature within 0.7 °C), the outward and inward nudges (outward: 15.3 °C, down to 10.2 °C within a tick, CO2 353 to 630 µbar, back up to 11.4 °C after 2 million years), the 230,000-year e-folding time, no NaN or negative pressure at any speed or on the engine's harshest orbits, 1,000 against 1 million years per second (10.91 against 10.90 °C and 659.7 against 658.6 µbar after a million years), the annual mode against a year of seasons, the history buffer
  - presets: the tables, the summary, the ocean share on three seeds and the blank slate, the band in every field, developer mode on and off, replay and saves with presets, 274 combinations in the default run
  - undo and gravity: the limits by size, brushes at the limit, a super-Earth template, one drag per step, parameter steps, 50 steps, undo leaving time and atmosphere alone, replay with undo and redo
  - saves: a sprint 1 version 1 file loads, continues and re-saves, damaged copies are refused, the header reads from a 2 KB prefix, saves are written on the sim thread, a slot is overwritten four times, the autosave rotates four times, a save just before stopping lands
  - the smooth mesh's topology and winding, texture C
  - readability targets (below)
- **Godot smoke test** (`tools/smoke-test.ps1`, headless Godot 4.7.2): passes. Besides sprint 1's checks it covers the speeds, the annual flag, the history, the preset table and summary, a dry steep-tilted planet held in its band, developer mode, undo of a drag, the gravity flag, texture C, the smooth mesh and the absence of green in True colour.
- **Flow test** (second stage of the smoke test, headless, through `main.tscn`): passes. Geological time and a nudge, undo of a drag, a save to a named slot, the slot list (name, age, presets), loading it back, listing and loading a version 1 save, two autosaves with the previous one kept, and the settings file. It uses `user://test_saves/` and its own settings file, never the player's.
- **Clean checkout:** a fresh `git clone --recurse-submodules` of the branch at `7d20782` (the last code change), with `git lfs pull`, built with `scons` and `scons tests` from nothing, then passed all 103 native test cases, the smoke test and the flow test.
- **Full habitability sweep:** all 3,072 combinations pass all three checks; mean temperatures 4.8 to 24.3 °C after 5 million years; at least 60% of the relevant ocean liquid (the whole ocean, or the twilight band on a locked planet).

## Benchmark

Run with `tools/benchmark.ps1` on 2026-12-03:
- **Machine:** AMD Ryzen 7 7800X3D (16 threads), AMD Radeon RX 9070 XT (Vulkan 1.4.359, Forward+), Godot 4.7.2.
- **Display:** 2560 × 1440 fullscreen, vsync off, 4× MSAA.
- **Run:** each segment is 15 s on the default planet (Earth-like presets, seed 1, level 8). The camera turns every 10 s while bobbing in latitude and zoom, and the overlay changes every 2.5 s. The sculpting segments make half-second drags of 20 strokes a second; the second undoes every other drag.
- **Report:** [`benchmark.json`](benchmark.json).

| Segment | Avg fps | 1% low fps | Worst frame | Sim tick | Snapshot build |
| --- | --- | --- | --- | --- | --- |
| 1 day/s | 577 | 124 | 18.0 ms | 13.6 ms | 14.7 ms |
| 1 month/s | 605 | 134 | 8.2 ms | 12.8 ms | 14.0 ms |
| 1 year/s | 605 | 134 | 8.6 ms | 13.0 ms | 14.0 ms |
| 10 years/s | 606 | 133 | 11.0 ms | 13.5 ms | 14.1 ms |
| 1,000 years/s | 605 | 131 | 11.5 ms | 15.9 ms | 14.4 ms |
| 1 million years/s | 605 | 131 | 11.2 ms | 15.5 ms | 14.2 ms |
| 1 month/s, sculpting | 574 | 116 | 11.4 ms | 31.1 ms | 14.0 ms |
| 1 month/s, sculpting with undo | 578 | 116 | 11.4 ms | 32.2 ms | 14.1 ms |
| Overall | 594 | 124 | 18.0 ms | | |

The 60 fps floor holds at the 1% low in every segment. One frame of 66,575 went over 16.7 ms (18.0 ms, in the first segment); sprint 1's run had none. I did not find its cause; it was not repeated in any later segment.

On the 33 ms sim budget: a tick at 1 million years per second takes about 14 to 16 ms, and the snapshot (every second tick) 13 to 15 ms, so a geological tick costs about 22 ms with its share of the snapshot. The snapshot grew from 10.5 ms in sprint 1 because of the third data texture. Sculpting is tight: a tick with a terrain refresh takes 31 to 32 ms plus the snapshot, so while sculpting, simulated time runs a little slower than wall time, as in sprint 1. The frame rate is unaffected.

Other measured costs (reference machine, native tests): an annual tick at level 8 takes 14.3 ms on average (worst 15.1 ms); 274 combinations of the habitability sweep take 9 s and all 3,072 take 105 s on 14 threads; the review kit renders in about 3 minutes.

## Readability

The author asked for a climate slightly exaggerated for readability. Three targets are now tests with bounds both ways:

| Target | Bounds | Measured |
| --- | --- | --- |
| Windward against lee rain behind a 4 km ridge | 3 to 12 times | 5.6 times |
| Driest 5-degree band on a water world without tilt | centred 17.5° to 32.5°, at most a quarter of the equator's rain | 32.5°, 7% |
| Subtropical sea off an east coast against a west coast | 3 to 7 °C warmer | 4.4 °C (was 2.9 °C) |

Only the currents moved: their flux rose from 22 to 34 W/m². Real subtropical coasts differ by about 6 to 7 °C, so the model is still on the mild side of the facts.

## Decisions, deviations and distortions

Every one is dated in the decision log at the end of [`docs/technical-design.md`](../../technical-design.md). The main ones:

1. **The thermostat, facts first.** The volcanic source stays at 0.04 bar per million years, which turns out to be Earth's real rate (about 0.26 Gt of CO2 a year). Weathering is calibrated to balance it at the default planet's start: 0.04% CO2 and its annual mean of 15.45 °C (15.7 °C before the follow-up above). An ocean buffer of 12 (only 7 to 10% of added CO2 stays airborne once the ocean and its carbonate have taken their share) gives an e-folding time of 240,000 years (230,000 to 247,000 across the tuning runs) against about 240,000 in Earth-system models. No distortion was needed.
2. **The default planet's mean is about 15.4 °C, not 13.8.** Sprint 1's 13.8 °C was the global mean at time 0, northern winter. The annual mean was always higher.
3. **A 70 m ocean mixed layer, up from 40 m** (Earth's averages 50 to 70 m; energy-balance models use about 70 m). The 40 m layer let a 60°-tilt, 4-year-year planet freeze in the seasonal mode while the annual mode kept it at 16 °C.
4. **Presets moved by the habitability test:** Cool from a/D 1.10 (17% less sunlight) to 1.02 (4% less), and Very long year from the zone at 2.5 AU (a 4-year year) to 2.0 AU (2.8 years). Each change alone left frozen combinations; together they passed. After the annual-climate fix, Cool moved again to a/D 1.01 (2% less sunlight).
5. **Distortion: tidally locked heat transport.** Heat transport on a locked planet is now 5.5 times Earth's (sprint 1 had 2.2). Real locked ocean planets owe their open water past the terminator to ocean currents, which this model does not run on locked planets; the stronger transport stands in for them. At 3.5 times, 40 to 50% of the twilight band's ocean stayed liquid; at 5.0 every combination passed by a margin of 0.8%; 5.5 leaves room. Tidal locking itself, around a Sun-like star, is the distortion the design notes already accept.
6. **The tuning band includes the zone distance (±5%)**, which the plan did not list. It changes only the year's length.
7. **Smooth sampling blends values, not colours.** Blending the three cells' finished colours, as planned, left a triangle sawtooth on every coast. Each pixel is now coloured from the interpolated values, so the coast is the smooth sea-level contour.
8. **The theme is built in code** (`scripts/ui/ui_theme.gd`) rather than a `.tres` resource, so it reads and diffs as code. There is still one theme for every screen.
9. **The history lives in `sim/history.h`**, not under `atmosphere/`, because it records the climate too.
10. **Saves are written on the sim thread** and atomically. Sprint 1's `user://planet.societas` is no longer read; copy it into `user://saves/` to load it.
11. **Templates get the oceans preset's share of sea.** As the brief asks, the ocean level is solved for 45, 70 or 90% on every start. The archipelago template, drawn with more sea, therefore has more land under the Earth-like preset than in sprint 1.

## Review list for Connie

These need your eyes; nothing here blocks the merge.

1. **The preset table** (values and difficulty labels), including the two the test moved: Cool (a/D 1.01, 2% less sunlight) and Very long year (2.8 years). Should Cool be colder, at the cost of moving another preset?
2. **The distortions:** the tidally locked heat transport (5.5 times Earth's), and the 50% twilight criterion behind it.
3. **The templates and the default seed** in [REVIEW.md](REVIEW.md), against your checklist: do rain shadows read, are the deserts in believable bands, are coasts milder than interiors, does anything look wrong without an explanation?
4. **True colour's tones:** the rock runs from pale beige to dark basalt, and the sea is a fairly deep blue. Your Kenai reference has a paler sea.
5. **The habitability bar:** more than half of the ocean liquid year-round, and a mean between 0 and 30 °C. The coldest combination ends at 8.9 °C.

## Known issues and rough edges

- **The annual mode's subtropics are still drier than the seasons' on strongly tilted planets,** by about a third at 60° of tilt: it averages the winds over the year, not the rain. Snowy land there runs about 0.9 °C warm. The global gap is 0.25 °C.
- **Ice-albedo hysteresis:** nudging the orbit out and back can leave more ice and more CO2 than before. Real climates do this too; it is left in.
- **A heavy sculpting tick is near the budget** (31 to 32 ms of 33 ms, plus the snapshot every second tick), so simulated time slows a little while sculpting.
- **One 18 ms frame** in the benchmark's first segment, cause not found.
- **Not seen by a person:** the amber cursor ring at the gravity limit and its message, and the Quit to title, then Load, path from the title screen.
- **The standalone export** (`tools/export-playtest.ps1`) was rebuilt and opens the title screen and the play scene (checked by screenshot from `Societas.console.exe`). Starting a template planet from it was not checked. A release build was not tried.
- **The review kit's images are a snapshot in northern winter of year 2.** Rainfall and temperature in them are current values, not annual means.

## Recommended next steps

1. Play it: the title flow, a hard combination of presets, geological time with a nudge, sculpting at the gravity limit with undo, saving and loading.
2. Review the presets, the distortions and the templates (above).
3. If the playtest shows it, average the annual mode's rain over the seasons rather than its winds, which would close the last of the gap in the subtropics of tilted planets.
4. Speed up the terrain refresh while sculpting (incremental updates around the edit), which would also give the sculpting tick room.
5. Start milestone 2: tectonics feeding the terrain, and biomes feeding later life.
