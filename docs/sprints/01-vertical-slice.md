# Sprint 1: the vertical slice

You are building the first end-to-end vertical slice of **Societas**, a real-time god game on a planetary scale. The project owner (Connie) is asleep and will review your work in the morning, so you cannot ask questions. Make sound decisions, write them down, and keep going. This is a long autonomous run: plan it, work through it in phases, verify as you go, and leave the repository in a state that builds, passes its tests and launches.

## The outcome

When Connie wakes up, one command launches a Godot window showing a **hex-sphere Earth-sized planet** they can spin and zoom. A real C++ simulation drives it. They can drag sliders for the star, orbit, rotation and ocean level, raise mountains and carve ocean basins with a brush, switch between data overlays, and watch temperature, seasons, rainfall and biomes respond. Time runs in real time with pause and speed controls. It holds 60 fps at 2560 × 1440.

"Vertical" means the whole stack, thin but real: grid, orbit, atmosphere, terrain, climate, bindings, rendering, UI, tests, a benchmark. Do not polish one layer to perfection while another does not exist. Reach a working thin version of every layer first, then deepen.

## Read first, in this order

1. `AGENTS.md`: always-on working rules for this repository. Follow them.
2. `docs/technical-design.md`: the binding specification. Entries marked **Decided** are fixed: follow them exactly. Entries marked **Proposed** are the working plan: follow them unless you find a concrete problem, and if you deviate, say why in the decision log (below). Entries marked **Open** need your decision if milestone 1 needs them.
3. `docs/design-notes.md`: the game vision. Every power the player has works through the physical world. The player shapes the stage, never the actors.
4. `docs/architecture.md`, `ROADMAP.md` (milestone 1 is your target), `README.md`.

## Hard constraints

- **Branch and pull request:** work only on the branch you were started on. Never commit or push directly to `main`. Commit small and often with clear messages, and push your branch to `origin` at the end of each phase so work is not lost. Do not rewrite history. When the work is done, use the **`full-stop` skill** to take it all the way to a pull request into `main` that is ready to merge: description written, checks passing, review feedback addressed. **Do not merge it.** Connie merges. Put the PR link at the top of the report.
- **Architecture:** `sim/core` is pure C++17 with no Godot includes. `sim/bindings` is thin: convert types and forward. Per-cell data is flat arrays indexed by dense cell id. Godot reads immutable snapshots and sends commands. No simulation logic in GDScript. See sections 2 to 4 of the technical design.
- **Determinism:** the same seed and the same recorded commands give identical state. Seeded randomness only, never global.
- **Build and test commands that already work** (run from the repo root, PowerShell):
  - `scons platform=windows use_mingw=yes` builds the extension into `game/bin/`.
  - `scons tests platform=windows use_mingw=yes` then `build/sim_tests` runs the native tests.
- **Godot 4.7.2:** find it through the `GODOT` environment variable if set (it should point at the console build, which is best for headless and scripted runs). Otherwise use `C:\Program Files (x86)\Godot\Godot_v4.7.2-stable_win64_console.exe` (the windowed build, `Godot_v4.7.2-stable_win64.exe`, is in the same folder), and as a last resort search for `Godot_v*_console.exe` on the PATH. That folder is under Program Files, so treat it as read-only: never write project files or caches there. Put this lookup in one script under `tools/` that every other script uses, and never hard-code the path in source. If you cannot launch Godot, still build and test the simulation, and say clearly in your report which Godot-side parts are unverified.
- **Platform:** Windows, MinGW-w64 UCRT64 g++, SCons through Python. Do not install system software. Python packages through pip are fine if you need them for a tool script.
- **Never lose the user's work:** do not delete files you did not create, and do not run destructive git commands.
- **Dependencies:** prefer none. Vendor single headers under `extern/` with a note, as doctest is.
- **Assets** (PNG, audio, models) go through Git LFS by extension. Prefer generating things in code over adding binary assets.

## Working method

- Plan before you build. Write a short plan to `docs/sprints/01-vertical-slice-plan.md`, then keep it current as phases finish. Use any planning, verification, review and subagent skills available to you.
- Work in the phases below, in order. **Finish and verify each phase before starting the next.** Each phase ends with: tests passing, build green, a commit, a push.
- Write tests with the code, not after. For each module state the observable behavior and the regression risk, and test them.
- **Decision log:** whenever you decide something the documents leave open, or deviate from a Proposed entry, add a dated line to a "Decision log" section at the end of `docs/technical-design.md` with the reason. Update the relevant section too.
- **If stuck:** after a few honest attempts on a problem, record it in the report, put in the simplest workable stand-in, and move on. A thin working layer beats a stuck perfect one.
- **Measure, do not guess:** report performance as numbers with the machine they came from. Do not claim a result you did not run.
- Finish with an independent review pass (an adversarial review of your own diff) and fix what it finds.

## Phases

### Phase 1: Foundation and the grid

- Remove the `greeting` placeholder when real modules replace it, keeping tests green.
- **Grid module** (`sim/core`, section 2): icosahedral hex-sphere at levels 6 to 8 (frequency *n*, `10n²+2` cells, 12 pentagons), built on the unit sphere. Provide cell count, center vectors, latitude and longitude, per-cell area and neighbor lists (5 or 6), neighbor distances and directions, parent-child links between levels, and a fast `cell_at(direction)` lookup for picking.
- Tests: exactly 12 pentagons, correct cell count per level, neighbor symmetry, no duplicate neighbors, areas sum to the sphere's area within tolerance, `cell_at` returns the nearest center, and the build is deterministic. Measure build time at level 8.

### Phase 2: Planet, orbit and atmosphere

- **Planet parameters** (sections 2.5, 3.6, 3.8): radius (clamped to 3,389.5 km to 15,927.5 km), derived gravity, mass and escape velocity from the fixed density, habitable-zone distance *D* (0.387 to 9.537 AU, default 1), orbital semi-major axis (clamped to the zone by sunlight limits 1.107 and 0.356), eccentricity 0 to 1/3, axial tilt 0° to 180°, day length from 6 hours to tidally locked, ocean level. Defaults: Earth-sized, *D* = 1, *a* = 1, *e* = 0, tilt 23.4°, 24-hour day.
- **Orbit and rotation code**: year length by Kepler's third law with one solar mass, position along an eccentric orbit by solving Kepler's equation, solar declination and hour angle for every cell and moment, daily and seasonal insolation, orbit-averaged sunlight `1/(a²√(1−e²))`. Tidally locked is a 1:1 lock.
- **Atmosphere layer** (section 3.7): partial pressure in bar for nitrogen, carbon dioxide and oxygen. The starting total follows planet radius linearly from 0.6 to 1.6 bar, with 97% nitrogen and 3% carbon dioxide and no oxygen. The gas list is data. Greenhouse strength is computed from the state and handed to the climate layer.
- Tests: pin the numbers in the technical design (the year-length table, 6% eccentricity flux gain at *e* = 1/3, the zone limits, the pressure curve at both ends and at Earth's radius, the gravity table).

### Phase 3: Terrain

- Elevation field per cell, ocean level as a separate parameter.
- **Three starting modes** (section 2.6): blank slate (uniform), seeded generation (a continuous function of position on the sphere, so the same seed looks recognizably similar at every level; choose the algorithm and log it, noise-based is fine), and template loading from a resolution-independent heightmap. Write one template-generation script in `tools/` and generate **three** archetype templates with it (for example a supercontinent with a dry interior, an archipelago world, two continents across a wide ocean), committed as small heightmaps. They must look plausible. Each has a one-line description of the lesson it teaches.
- **Brush commands** (section 3.5): raise, lower and smooth, with a radius in kilometres, applied through a command queue and recorded for replay.
- **Save and load**: serialize seed, parameters, edits and clock into a versioned format. Round-trip test.
- Tests: determinism (same seed, same field), seed-similarity across levels, brush radius in km is resolution-independent within tolerance, replay of recorded commands reproduces state, save and load round-trip.

### Phase 4: The climate layer

A rules-based, explainable climate (section 3.1, 3.4, design notes "Simulation model"). Not real fluid dynamics. Build it so each derived value comes from named contributions. Suggested rules, tune them with the tests below:

- **Temperature** from insolation (latitude, tilt, season, eccentricity, day length), albedo (ocean, land, ice and snow feedback), greenhouse from the atmosphere layer, elevation lapse rate, and a heat capacity difference between ocean and land that gives seasonal lag and milder coasts. Lateral heat exchange between neighbor cells.
- **Winds** from rotation rate: circulation bands whose number and width depend on day length, and a day-to-night flow on a tidally locked planet.
- **Moisture and precipitation**: evaporation from warm ocean, transport by prevailing wind, uplift over terrain (rain on the windward side, rain shadow behind), and wet and dry latitude bands.
- **Ocean currents** (simple): gyres that carry warm water poleward on western boundaries and cold water equatorward on eastern ones, shifting coastal temperature.
- **Biomes** classified from temperature and precipitation (a Whittaker-style table is fine).
- **Time:** each layer has its own update interval from one shared clock in simulated years. Run the simulation on its own thread and publish immutable snapshots.
- **Explain query:** for any cell, return the named contributions to its temperature and rainfall.
- Tests: warmer equator than poles at tilt 0, no seasons at tilt 0 and *e* = 0, strong seasons at high tilt, seasons from eccentricity alone, polar ice raises albedo, rain shadow behind a ridge, a tidally locked planet is warmer on the day side, determinism, and the contributions in `explain` sum to the reported value. Verify that the **default planet ends up with liquid water over most of its surface**, adjusting the atmosphere ratio within reason if not and logging the change.

### Phase 5: Bindings and the Godot globe

- Thin GDExtension API exposing: create planet from a start mode, set parameters, queue brush commands, step and set time speed, get the latest snapshot as packed arrays, `cell_at`, `explain`, save and load.
- **Rendering** (section 5): decide and log the approach after a quick prototype. Recommended starting point: a mesh of hex-cell fans on the unit sphere with a per-vertex cell id that indexes a data texture updated from snapshots, vertices displaced by exaggerated elevation, and sea level shown. Switching overlays must not rebuild geometry. Add a day-night terminator and an atmosphere rim if time allows.
- **Camera**: mouse spin, scroll zoom, smooth inertia, and zoom limits.
- **Overlays**: terrain, temperature, rainfall, biomes, winds, ice cover. Switch by hotkey and by UI.
- Smoke test: a headless Godot run that loads the extension, creates a planet and exits with a pass or fail code.

### Phase 6: The interactive demo

- **UI** (Godot): a control panel with sliders for habitable-zone distance, orbital distance within the zone (showing the zone band and marking where the orbit's extremes leave it), eccentricity, axial tilt, day length, ocean level, and planet radius. Include a readout of year length, gravity and pressure. Show a seed field and a start-mode selector (seed, the three templates, blank slate), plus save and load.
- **Time controls**: pause and several speeds, with a clock readout (year, season, day), and an animated sun direction that visibly drives the day-night terminator.
- **Brushes**: click and drag on the globe to raise, lower or smooth, with a brush size in kilometres and a cursor ring. The overlays update as you sculpt.
- **Inspector**: click a cell to see its elevation, temperature, rainfall, biome, and the explain breakdown.
- Parameter changes must not freeze the window. Heavy recomputation happens on the sim thread, and the view shows the newest snapshot.
- Keyboard shortcuts for the common actions, shown in a help overlay.

### Phase 7: Performance, review and the morning report

- **Benchmark** (`tools/`): a repeatable scripted run that flies the camera around the globe at several time speeds on the default planet and reports average and 1%-low frame rates and per-layer sim tick times. Run it at 2560 × 1440. Report the numbers. If the 60 fps floor is missed, profile and fix, and if it still misses, report exactly where.
- Record measured per-layer tick times and whether level 9 looks affordable, in the decision log.
- Run an adversarial review of the full diff. Fix real findings.
- **One-command launch:** `tools/run-demo.ps1` builds if needed and opens the demo.
- **Screenshots:** capture a set (default planet, each overlay, a high-tilt planet, a tidally locked planet, a sculpted mountain range with its rain shadow) with a script, saved under `docs/sprints/01-vertical-slice/` (PNG, LFS-tracked).
- Update `README.md` (how to run the demo), `docs/architecture.md` and `docs/technical-design.md` to match what exists. Update `ROADMAP.md` per `AGENTS.md`: remove what milestone 1 actually completed, and leave the rest.
- **Write `docs/sprints/01-vertical-slice/REPORT.md`:** what works, how to launch it, controls, screenshots, test results, benchmark numbers with hardware, every deviation and assumption, known issues, anything unverified, and the recommended next steps. Be honest about what is rough.

## Priority if time runs short

Phases 1 to 3 and 5 to 6 with a simpler climate beat a perfect climate with no demo. Cut in this order, last first:

1. Must have: grid, orbit, atmosphere, terrain with seeded and blank starts, a temperature and rainfall climate, globe rendering with overlays, sliders, time controls, brushes, tests, benchmark, report.
2. Should have: ice and snow feedback, orographic rain shadows, winds from rotation rate, biomes, the explain query, templates, save and load.
3. Stretch: ocean currents, wind visualization, atmosphere rim, day-night terminator polish, a title screen, a demo fly-through mode.

## Definition of done

- `scons`, `scons tests` and the smoke test pass from a clean checkout of your branch.
- The demo launches with one command and runs at or above 60 fps (1% lows) at 2560 × 1440 on the author's hardware, or the report says by how much it misses and why.
- Every Decided entry in `docs/technical-design.md` is honored, and every deviation from a Proposed entry is in the decision log.
- The report exists and is honest.
- Everything is committed and pushed on your branch, and `main` is untouched.
- A pull request into `main` exists, is ready to merge, and is **not merged**.
