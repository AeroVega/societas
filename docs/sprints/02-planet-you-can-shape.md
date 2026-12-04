# Sprint 2: a planet you can shape

You are building sprint 2 of **Societas**, a real-time god game on a planetary scale. This file is your brief, and it is self-contained: read it, then read the files listed under "Read first", and start. The project owner, Connie, has already settled every design question this sprint needs. Don't stop to ask. Make sound decisions, write them down, and keep going. This is a long autonomous run: work through it in phases, verify as you go, and leave the repository building, passing its tests and launching.

This sprint finishes as much of milestone 1 in [ROADMAP.md](../../ROADMAP.md) as it can. Sprint 1 built a planet you can sculpt and retune. Sprint 2 turns it into a game you can start: a title screen, a New game screen where presets choose the difficulty, geological time over which the atmosphere visibly responds, undo, and a gravity limit on mountains. Simulation work comes first. Art gets only the small changes that the decisions of Dec 3, 2026 make structural.

The working plan, with technical choices and phase status, is [02-planet-you-can-shape-plan.md](02-planet-you-can-shape-plan.md).

## The outcome

When the sprint is done, Connie can:

1. Launch the game and land on a **title screen** with New game, Load game, Options and Quit.
2. Choose **New game**, pick a start (seeded, a template or a blank slate) and one preset on each of six axes (size, day length, tilt, orbit, year length, oceans), each labelled by difficulty, or press Earth-like. Then press Create.
3. Watch the planet in **True colour**, a bare rock in browns, greys and beiges with no visible hexes. Switch to data overlays with the keys `1` to `6`.
4. Speed time up to **1 million years per second**. Nudge the orbit outward within the allowed band and watch the planet cool, ice spread, carbon dioxide build up and the climate recover over a few hundred thousand years. Or push it inward and watch the reverse.
5. Sculpt, **undo** and redo with Ctrl+Z and Ctrl+Y, and find that a brush can't raise a peak past the height the planet's gravity allows. The interface says why.
6. Save to a **named slot**, quit to the title, load it back, and find an autosave there too.
7. Toggle **developer mode** to see the raw hex cells, the engine's full parameter ranges and the debug readouts.

## Decisions this sprint builds on

All were made by Connie on Dec 3, 2026, and are recorded in [design-notes.md](../design-notes.md) ("Steering" and "Art direction decisions") and in the decision log of [technical-design.md](../technical-design.md).

- **Facts first, then distort.** The guiding principle for the science, from Mark Twain: "Get your facts first, and then you can distort them as much as you please." Model the real mechanism and know the real numbers first. Then bend them as far as play needs, and log every distortion with the real value and the reason. See "Science: facts first, then distort" in the design notes.
- **Presets on six separate axes:** size, day length, tilt, orbit, year length and oceans, with three or four presets each, labelled by difficulty. An Earth-like button resets them all. Tidally locked is the hardest day-length preset.
- **A small tuning band in play:** presets are chosen at New game. During play the player nudges each setting only within a tight band around the chosen preset.
- **Geological time speeds:** from 1,000 to 1 million years per second. The atmosphere then responds through its real mechanism, at rates that start from real values and may be shortened for play.
- **Gravity caps relief:** brushes can't raise terrain above a height set by surface gravity.
- **Undo:** terrain strokes and parameter changes, about 50 steps, Ctrl+Z and Ctrl+Y. The undo history isn't saved.
- **Options:** resolution, fullscreen, vsync, UI scale and autosave interval. Loading uses named save slots, not a file picker.
- **Climate tuning:** slightly exaggerated for readability rather than Earth-exact. Rain shadows and dry bands should be easy to see.
- **True colour is the default view.** Everything on screen comes from the simulation, green means life, and hexes are never visible outside developer mode.
- **UI:** a modern instrument panel, neither futuristic nor antique.

## Read first, in this order

1. `AGENTS.md`: the always-on working rules for this repository. Follow them.
2. [02-planet-you-can-shape-plan.md](02-planet-you-can-shape-plan.md): the working plan for this sprint. Its technical choices are **Proposed**: follow them unless you find a concrete problem, and log any deviation. Keep its phase table current.
3. `docs/technical-design.md`: the binding specification. Entries marked **Decided** are fixed. Entries marked **Proposed** are the working plan. The decision log at the end records everything decided while building.
4. `docs/design-notes.md`, especially "Steering: nudge toward a living planet" and "Art direction decisions".
5. `docs/sprints/01-vertical-slice/REPORT.md`: what sprint 1 built, how to run it, its measured costs and its known issues.
6. `docs/architecture.md`, `ROADMAP.md` (milestone 1 is your target) and `README.md`.

## Hard constraints

- **Branch and pull request:**
  - Work only on a branch, never on `main`. If you were started on `main`, create `t3/sprint-2-planet-you-can-shape` first.
  - Commit small and often with clear messages, and push at the end of each phase.
  - Don't rewrite history.
  - When the work is done, use the `full-stop` skill to take it to a pull request into `main` that is ready to merge: description written, checks passing, review feedback addressed. **Don't merge it.** Connie merges. Put the pull request link at the top of the report.
- **Architecture:**
  - `sim/core` is pure C++17 with no Godot includes.
  - `sim/bindings` is thin: it converts types and forwards calls.
  - Per-cell data lives in flat arrays indexed by dense cell id.
  - Godot reads immutable snapshots and sends commands.
  - No simulation logic in GDScript. See sections 2 to 4 of the technical design.
- **Determinism:** the same seed and the same recorded commands give identical state. Only the simulation's own seeded randomness is allowed, never global randomness.
- **Build and run** (PowerShell, from the repository root):
  - `tools/build.ps1 -Tests` builds the extension and runs the native tests.
  - `tools/smoke-test.ps1` runs the headless Godot check.
  - `tools/run-demo.ps1` builds if needed and opens the game.
  - `tools/benchmark.ps1` runs the frame-rate benchmark.
  - `tools/screenshots.ps1` regenerates the screenshots.
  - `tools/common.ps1` finds Godot and SCons. Never hard-code the Godot path, and never write into the Godot install folder.
- **Platform:** Windows, MinGW-w64 g++, SCons through Python. Don't install system software. Python packages through pip are fine for tool scripts.
- **Never lose the user's work:** don't delete files you didn't create, and don't run destructive git commands.
- **Dependencies and assets:** prefer no new dependencies. Binary assets go through Git LFS. Prefer generating things in code over adding binary files.

- **The 60 fps floor holds at every time speed,** including 1 million years per second. A 30 Hz sim tick stays inside its 33 ms budget on the reference machine.
- **Old saves keep loading.** A version 1 save from sprint 1 loads into the new format, or is refused with a clear message. It never crashes and never loads silently wrong.
- **Every preset combination is a living planet.** No combination of presets on the six axes may start a planet without liquid water. A tidally locked planet counts if its twilight band holds liquid water. A test enforces this, not a hand check. When a combination fails, bend the science per the guiding principle, or change the preset. Never weaken the test.
- **Art stays cheap.** Only these art tasks are in scope:
  - True colour as the renamed and adjusted Terrain view
  - smooth sampling across cells
  - the developer-mode toggle
  - one shared palette
  - title and New game screens in a plain instrument-panel style

  Clouds, painterly texture and flatten-on-zoom are out of scope.

## Working method

- **Phases:** work through the phases below in order. Finish and verify each one before starting the next. Each phase ends with tests passing, the build green, a commit, a push and an updated phase table in the plan.
- **Tests:** write them with the code, not after. For each change, state the observable behaviour and the regression risk, and test both.
- **Decision log:** whenever you decide something the documents leave open, or deviate from a Proposed entry, add a dated line to the decision log in `docs/technical-design.md` with the reason. Update the relevant section too.
- **If stuck:** after a few honest attempts, record the problem in the report, put in the simplest workable stand-in, and move on. A thin working feature beats a stuck perfect one.
- **Measure, don't guess:** report performance as numbers, with the machine they came from. Don't claim a result you didn't run.
- **Skills:** use the planning, verification, debugging and review skills available to you. Finish with an adversarial review of your own diff and fix what it finds.
- **Questions for Connie:** anything that truly needs Connie goes in the report's review list. Pick a reasonable default and continue.

## Phases

Each phase ends with tests passing, the build green, a commit and a push.

### Phase 1: Geological time

Riskiest first, because the presets and the atmosphere depend on it.

- **Speeds:** 100, 1,000, 10,000, 100,000 and 1 million years per second, after the existing six.
- **Clock readout:** at geological speeds the clock reads in thousands or millions of years, and the season readout gives way to "annual mean".
- **Climate:** a yearly-average mode for steps much longer than a year. The view and the atmosphere see the climate of a whole year, not one season.
- **Atmosphere:**
  - The update must stay stable on steps of 33,000 years.
  - The default Earth-like planet must be **in carbonate-silicate balance at its start**. Today it isn't: at 0.04% CO2 and 13.8 °C, volcanic CO2 outgassing (0.04 bar per million years) is about three times the weathering sink. At geological speeds the default planet would warm within seconds.
  - Retune so that the Earth-like start is the equilibrium, and a nudge away from it relaxes back over a few hundred thousand years.
- **Readout:** a small history graph of CO2 and global mean temperature over the last stretch of simulated time, so the response is visible as a curve as well as on the globe.
- **Tests:**
  - The default planet holds steady over 10 million years.
  - Moving the orbit outward within the band first cools the planet, then raises CO2, then warms it back.
  - Moving it inward does the reverse.
  - No speed produces NaN or negative pressures.
  - A 1 million year per second tick fits the budget.

### Phase 2: Presets and the tuning band

- **Preset tables in the core,** as data:
  - **Size, day length and tilt:** three or four presets each.
  - **Orbit:** distance within the zone and eccentricity, three or four presets.
  - **Oceans:** dry, Earth-like and water world, set as a target ocean fraction. The ocean level is solved from the terrain, so any seed or template gets the intended share of sea.
  - **Year length:** the habitable-zone position, three or four presets. Moving the zone changes the year and keeps the sunlight.
  - **Tidally locked** is the hardest day-length preset.
- **Tuning band:** in play, each setting can move only within a band around its preset. The core enforces the band, so the interface can't bypass it. Developer mode opens the engine's full ranges.
- **The habitability test:** every combination of presets is created on a small grid, spun up and run at geological speed. It must end with liquid water over most of the ocean and a mean temperature inside a habitable band. If a combination fails, the preset is changed, not the test.

### Phase 3: Undo and the gravity limit

- **Undo:**
  - Undo and redo are commands in the core.
  - One drag of the brush, from mouse-down to mouse-up, is one undo step. Each step stores only the cells it changed.
  - A parameter change stores the previous parameters.
  - Up to 50 steps.
  - Replaying a command log that contains undo and redo reproduces the state exactly.
  - Undo restores the terrain and settings, not the climate history in between.
- **Gravity limit:**
  - The maximum height scales inversely with surface gravity: about 9 km above the datum on Earth.
  - The maximum depth scales the same way: about 11 km below it.
  - Brushes clamp to these limits, and so do seeded and template terrain at creation.
  - The cursor ring and the inspector say when the limit is reached.

### Phase 4: Title screen, New game, saves and options

- **Title screen:** New game, Load game, Options and Quit.
- **New game screen:** start mode, seed, the six preset axes, an Earth-like button, a difficulty summary, and Create.
- **Pause menu on Esc,** with Save, Load, Options and Quit to title. Esc first closes the brush and the inspector, as it does now.
- **Named save slots** in `user://saves/`. Each slot lists its name, date, simulated time and planet summary. An autosave slot is rotated at the chosen interval.
- **Save format version 2:** presets, tuning band and the new clock. It loads version 1 saves.
- **Options:** resolution, fullscreen, vsync, UI scale and autosave interval, saved in `user://settings.cfg`.
- **Style:** plain instrument-panel styling, one theme resource for every screen.

### Phase 5: True colour and developer mode

- **True colour:**
  - Rename the Terrain view to True colour and make it the default.
  - Keep it to rock, wetness, snow, ice and sea, with no greens.
  - Shade it by surface state from the simulation, not by the potential-biome table.
- **Smooth sampling:** blend each pixel's colour across the three cells that meet at each corner, so coastlines and colour edges are soft and no hex shape shows. The data overlays use the same smoothing.
- **Developer mode** (a key and an Options toggle), which brings back:
  - the crisp per-cell rendering
  - the engine-range sliders
  - the sim timing readouts
  - the grid-level readout
- **One palette:** move the overlay colours to one source that both the shader and the legends read. This ends the duplication noted in the sprint 1 report.

### Phase 6: Review kit, tuning, benchmark and report

- **Template review kit:** a script that renders each template and the default seed in True colour and every overlay, next to the checklist in the plan. Output goes in `docs/sprints/02-planet-you-can-shape/`. Connie reviews; the sprint does not wait for it.
- **Readability tuning:** pin targets as tests:
  - the contrast between windward and lee rainfall behind a ridge
  - the latitude of the subtropical dry bands
  - the coastal temperature difference from currents

  Tune the climate toward slightly stronger, easier-to-read effects within those targets.
- **Benchmark:** add segments at 1,000 and 1 million years per second, and a segment of undo during sculpting. Report the numbers.
- **Docs:** update `README.md`, `docs/architecture.md`, `docs/technical-design.md` and `ROADMAP.md`. Remove from the roadmap what this sprint completed.
- **Review:** adversarial review of the full diff. Fix real findings.
- **Report:** `docs/sprints/02-planet-you-can-shape/REPORT.md`, written in the same honest style as sprint 1's.

## Priority if time runs short

Cut from the bottom.

1. **Must have:**
   - geological speeds with a stable, balanced atmosphere
   - presets with the tuning band and the habitability test
   - undo
   - the gravity limit
   - the title screen with New game and Load game
   - saves with version 1 loading
   - tests, the benchmark and the report
2. **Should have:**
   - Options
   - autosave
   - True colour with smooth sampling
   - developer mode
   - the CO2 and temperature history graph
   - the review kit
3. **Stretch:**
   - readability tuning beyond the pinned tests
   - the shared palette
   - slot thumbnails
   - a habitability readout on the New game screen that previews the chosen presets

## Definition of done

- `scons`, `scons tests` and the smoke test pass from a clean checkout.
- The outcome above can be walked through by hand, and the report says which steps were checked by a person and which only by script.
- The benchmark holds 60 fps at the 1% low at 2560 × 1440 at every speed, or the report says by how much it misses and why.
- Every author decision above is honoured. Every new technical decision is in the decision log.
- A pull request into `main` is ready to merge and is not merged.
