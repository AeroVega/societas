# Sprint 2 plan: a planet you can shape

This is the working plan for [02-planet-you-can-shape.md](02-planet-you-can-shape.md). It is updated as phases finish. The choices below are **Proposed**: follow them unless a concrete problem turns up, and log any deviation in the decision log of `docs/technical-design.md`.

## Shape of the build

What changes, by module:

```
sim/core/include/societas/
  sim/        Simulation: speeds 7 to 11 (geological), yearly-average climate mode,
              undo and redo stacks, preset base and tuning band, save version 2
  atmosphere/ stable step for long dt, retuned so the Earth-like start is in balance;
              history ring buffer of CO2 and mean temperature
  climate/    annual-mean step for dt >> 1 year
  planet/     presets.h: preset tables (data), tuning band, gravity relief limits
  terrain/    brushes clamp to the gravity limit; ocean level from a target ocean fraction
sim/bindings/ presets, undo and redo, history, limits and dev-mode ranges exposed
game/
  scenes/     title.tscn, new_game.tscn, pause menu, options
  scripts/    settings (user://settings.cfg), save slots (user://saves/), theme
  assets/shaders/globe.gdshader  True colour, smooth sampling, dev-mode raw cells
  assets/palette                 one palette shared by shader and legends
tools/        review-kit.ps1 (template and overlay renders for the author's review)
```

## Key technical choices

### Geological time

- **Speeds:** `kSpeeds` grows from 6 to 11 entries: 100 years, 1,000 years, 10,000 years, 100,000 years and 1 million years per second. The tick stays at a fixed 30 Hz with a fixed dt per speed, so replay stays exact. At 1 million years per second one tick is about 33,000 years.
- **Clock:**
  - `time_years_` is a double, which holds billions of years at sub-hour resolution, so the type does not change.
  - The orbit phase is computed with `fmod` of the year length so the sun position stays precise at large times. Check this with a test at 4 billion years.
- **Yearly-average climate mode.** When the tick dt is more than about one year, the climate stops stepping through seasons:
  - **Insolation:** the annual mean of daily-mean insolation for each cell, computed once per parameter change and cached. Use the existing daily-mean code, sampled at 24 points in the year.
  - **Temperature:** relaxes to equilibrium. Over 33,000 years the exponential relaxation is complete, so it uses the equilibrium solution directly.
  - **Moisture:** keeps its warm-started sweeps.
  - **Seasonal ice:** comes from a seasonal-amplitude estimate (latitude, tilt, eccentricity, continentality). Otherwise the ice margin would sit wrongly when seasons are averaged away.
  - **Cost:** one climate step per tick, the same as today. The cached annual insolation removes the per-tick orbit sampling.
  - **Switching:** moving between modes needs no transition. Dropping to a seasonal speed resumes from the annual-mean state, and the ocean layer catches up within a simulated year.
- **Atmosphere step:**
  - **The problem:** forward Euler with 33,000-year steps can overshoot. CO2 weathering depends on CO2 and on temperature, which depends on CO2.
  - **The fix:** solve each gas's step semi-implicitly. Treat weathering as a rate proportional to `sqrt(p)` at the current temperature, and integrate it exactly over dt for a fixed temperature. Cap the change per step to a fraction of p, so the lagged temperature feedback can't oscillate.
  - **Tests:** a fixed-point test (no change at equilibrium), and a test that the same total time at 1,000 years per second and at 1 million years per second ends close to the same state.
- **Carbonate-silicate balance:** today's constants put the Earth-like start out of balance.

  | Quantity | Value |
  | --- | --- |
  | Volcanic source | 0.04 bar per million years |
  | Weathering sink at 0.00034 bar and 13.8 °C | about 0.013 bar per million years |

  - **Retune:** lower the outgassing to Earth's real rate, scaled to this model, and set the weathering constant so that source equals sink at the default planet's start. Keep the weathering temperature dependence, since it is the thermostat.
  - **Response time:** the e-folding time of a CO2 perturbation should be a few hundred thousand years. That is seconds at 100,000 years per second, and under a second at 1 million years per second.
  - **The test:** the default planet holds its global mean temperature within ±1 °C for 10 million years.
- **Feedback lag:** the atmosphere reads the previous tick's annual-mean global temperature (3.7, "a feedback loop handled with a lag"). At 1 million years per second, each tick lags by 33,000 years, which is short against the e-folding time.
- **History:** a ring buffer of about 512 samples of (time, CO2, total pressure, mean temperature), sampled at an interval that depends on speed. It goes into the snapshot, and the HUD draws it as a small line chart.
- **Snowball and hothouse:** an orbit nudged to the cool edge may freeze over until CO2 builds up enough to thaw it. This is real behaviour and stays in. The presets must not depend on it: the habitability test runs from the start state.

### Presets and the tuning band

The table below is a first proposal. Connie reviews it, and the habitability test may move the values. The struck-through values are ones the test moved (see the decision log).

| Axis | Presets (difficulty) |
| --- | --- |
| Size | Small, 0.8 × Earth (moderate) · Earth (gentle) · Large, 1.3 × Earth (moderate) · Super-Earth, 1.6 × Earth (hard) |
| Day length | Short, 12 h (moderate) · Earth, 24 h (gentle) · Long, 3 days (moderate) · Tidally locked (hard) |
| Tilt | Upright, 5° (moderate) · Earth, 23.4° (gentle) · Steep, 40° (moderate) · Extreme, 60° (hard) |
| Orbit | Earth, *a/D* 1.00, *e* 0.017 (gentle) · Warm, *a/D* 0.97 (moderate) · Cool, *a/D* ~~1.10~~ ~~1.02~~ 1.01 (moderate) · Eccentric, *a/D* 1.00, *e* 0.15 (hard) |
| Year length | Short, zone *D* 0.6 AU, about 170 days (moderate) · Earth, *D* 1.0 AU, 1 year (gentle) · Long, *D* 1.5 AU, about 1.8 years (moderate) · Very long, *D* ~~2.5 AU, about 4 years~~ 2.0 AU, about 2.8 years (hard) |
| Oceans | Dry, 45% ocean (moderate) · Earth, 70% (gentle) · Water world, 90% (moderate) |

- **Preset tables are data** in `planet/presets.h`, so tuning values never touch logic.
- **Difficulty summary:** the New game screen shows the count of non-gentle choices and the harshest one, for example "Moderate: 2 harder choices". Start simple.
- **Tuning band:** in play, each setting moves within a band around its preset.

  | Setting | Band |
  | --- | --- |
  | Tilt | ±3° |
  | Day length | ±15% |
  | *a/D* | ±0.02 |
  | *e* | ±0.02 |
  | Ocean level | ±150 m |
  | Radius | fixed (it re-forms the planet) |

  The band is stored in the save. `SetParams` clamps to it in the core.
- **Developer mode** sends a flag that lifts the band to the engine ranges. That command is recorded like any other, so replay stays exact.
- **Ocean fraction:** the ocean level is the elevation percentile matching the target ocean share, computed over the cell areas once at creation. After that it is an ordinary ocean-level value inside its band.
- **Year length:**
  - Each year-length preset moves the zone position *D*. The orbit preset's *a/D* applies on top, so the year is `(D × a/D)^1.5` years, and the sunlight is unchanged.
  - Longer years mean longer, harsher seasons, which is where the difficulty comes from.
- **Tidally locked:**
  - Real tidal locking inside a Sun-like star's habitable zone is unlikely. Locking happens mostly around dim red dwarfs.
  - The game offers it anyway as the hardest day-length preset. That is a distortion made on purpose, so log it.
  - A locked planet's year still follows the year-length preset, so its "day" equals that year.
  - If its twilight band can't hold liquid water in the model, bend the climate: stronger day-to-night heat transport, for instance. Log the real value and the bent one.
- **The habitability test** builds every combination (4 × 4 × 4 × 4 × 4 × 3 = 3,072) at grid level 5 with climate level 4. Each one is spun up, then run 5 million years at geological speed.
  - **Pass condition:** most of the ocean is liquid and the global mean temperature is between 0 and 30 °C. For tidally locked planets, the twilight band must hold liquid water instead.
  - **When a combination fails:** bend the science or change the preset. Never weaken the test.
  - **Cost:** at level 5 a step should take under a millisecond, but 3,072 spin-ups may still take minutes. Measure it.
  - **If it is too slow:** keep a fast subset in the default test run (all corner combinations plus the Earth-like axis sweeps), and run the full sweep in a diagnostic test case that is skipped by default.

### Undo and the gravity limit

- **New commands:** `BeginStroke`, `EndStroke`, `Undo` and `Redo`. Brush commands between begin and end form one group.
- **Undo entries:**
  - A brush group stores a sparse list of (cell, old elevation) for the cells it touched.
  - A parameter change stores the previous parameters and mask.
  - Two ring stacks of 50 entries each. A new action clears redo.
- **Undo is in the core,** not the view, so it is deterministic and covered by replay.
- **Saves:** the undo stacks are left out (author's decision). A loaded planet starts with empty stacks.
- **What undo restores:** it restores elevation and settings and marks the terrain dirty. Climate and atmosphere carry on from where they are.
- **Relief limits:** `max_height_m = 9,000 × (g_earth / g)` and `max_depth_m = 11,000 × (g_earth / g)`, derived in `planet/` next to gravity. With this model's gravity, a Mars-sized planet allows about 17 km and a super-Earth at 2.5 × Earth about 3.6 km. The existing ±12,000 m clamp is replaced.
- **Feedback:** brushes clamp per cell, and the stroke result carries a "limited" flag. The snapshot passes the flag on, so the cursor ring can change colour and the inspector can say "Limited by gravity: 9.0 km".

### Saves and the title flow

- **Save version 2** adds:
  - the preset choices
  - the band
  - the developer-mode flag
  - the history buffer
  - the yearly-average state
- **Version 1 saves** load with Earth-like presets and a band centred on their parameters.
- **Save slots** are files in `user://saves/<slot>.societas`. Metadata is read from the save header (name, real date, simulated time, preset summary), so listing slots doesn't load whole planets.
- **Autosave** writes to `autosave.societas` on the sim thread at the chosen interval of real minutes. It never writes during planet creation.
- **Scene flow:** `title.tscn`, then `new_game.tscn` or the load list, then the existing `main.tscn`. `main.tscn` takes its world configuration from an autoload instead of building the default planet itself.
- **Godot owns settings.** They are not simulation state and never enter the core.

### True colour and developer mode

- **Smooth sampling:** the mesh already carries up to three cell ids per corner vertex. Pass the three ids and barycentric weights as varyings, and blend the three cells' colours (or values, for continuous overlays) in the fragment shader. Categorical overlays such as biomes blend their colours, not their category numbers.
- **Developer mode** switches back to the flat varying.
- **The cost** is extra texture reads per fragment. Measure it in the benchmark. The margin is large: about 600 fps today.
- **True colour colours** come from surface state:
  - land: bare rock, from dark basalt to pale beige by elevation and wetness
  - snow and ice
  - sea: by depth and sea ice

  Green is reserved: a test in the shader's palette data checks that no True colour entry has a hue between 70° and 170° until a life field exists.

## Review list for Connie

These need the author's eyes. The sprint does not wait for them.

1. **The preset table:** values and difficulty labels.
2. **Every distortion logged under "facts first, then distort",** for example the tidally locked climate and any shortened atmosphere response time.
3. **The templates and the default seed** in the review kit, against this checklist:
   - Do rain shadows read clearly?
   - Are the deserts in believable bands?
   - Are the coasts milder than the interiors?
   - Does anything look wrong without an explanation?
4. **True colour's rock and sea tones.**

## Risks

- **The yearly-average climate is the biggest risk:**
  - The ice margin and the global mean may differ from the seasonal mode's annual average. Test that both modes agree within about 1 °C on the default planet.
  - Switching speeds must not visibly jump.
- **The atmosphere retune changes the starting climate.** The sprint 1 default-planet test (temperate mean, liquid ocean) must stay green.
- **The habitability sweep may show that some presets are uninhabitable,** most likely Tidally locked, Extreme tilt, Very long year and Super-Earth. If so, bend the science (and log it) or change the preset.
- **Esc conflicts:** Esc currently closes the brush and the inspector. The pause menu opens only when neither is open.
- **The main scene loses its own startup** and must take a configuration from the title flow. The benchmark, screenshot and smoke scripts start `main.tscn` directly, so they need a default configuration path.

## Phases

| Phase | Content | Status |
| --- | --- | --- |
| 1 | Geological time: speeds, yearly-average climate, stable and balanced atmosphere, history | done: balanced start (final build: CO2 335.1 to 334.8 µbar over 10 Myr), e-folding 230,000 years, 1 My/s tick about 14 ms |
| 2 | Presets, ocean fraction, tuning band, habitability test | done: all 3,072 combinations pass; Cool and Very long year moved, locked transport bent (decision log) |
| 3 | Undo and redo, gravity relief limits | done: stroke groups, 50 steps, replay-exact; relief clamps brushes and created terrain |
| 4 | Title, New game, pause menu, save slots, save version 2, options, autosave | done: scripted walkthrough passes (save, list, load, version 1 load, autosave rotation) |
| 5 | True colour, smooth sampling, developer mode, shared palette | done: cell-center triangle mesh with per-pixel colour from interpolated values; hex fans in developer mode |
| 6 | Review kit, readability tuning, benchmark, review, docs, report, pull request | done: see [the report](02-planet-you-can-shape/REPORT.md) |
