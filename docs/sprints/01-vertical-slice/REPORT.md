# Sprint 1 report: the vertical slice

Pull request: https://github.com/AeroVega/societas/pull/1

## Summary

The slice works end to end. `tools/run-demo.ps1` builds the extension if needed and opens a Godot window with an Earth-sized hex-sphere planet: 655,362 cells at level 8, driven by the C++ simulation on its own thread. You can spin and zoom it, and change the habitable zone, the orbit within it, eccentricity, tilt, day length, tidal locking, ocean level and radius. You can raise, lower and smooth terrain with km-sized brushes and switch between six overlays: terrain, temperature, rainfall, biomes, winds and ice. Click a cell to see why it has its temperature and rainfall. Time runs at six speeds from 1 hour to 10 years per second, with pause.

At 2560 × 1440 fullscreen on the reference machine it averages about 600 fps, with 1% lows of 130 to 160 fps. No frame in the benchmark went over 16.7 ms.

The roughest parts:
- **Default atmosphere (fixed after review):** the first build started hot, at a 27 °C global mean, from the proposed 3% CO2. After playtesting, Connie set the CO2 share to Earth-like, and the default planet now averages 13.8 °C.
- **Hand-tuned climate:** it is tuned against a handful of checks, not against play.
- **Unverified by a person:** all mouse interaction was verified only through scripted runs, not by a person at the keyboard.
- **Rendering not reviewed:** the rendering approach and the noise generator are my choices and still need your review.

## How to launch

```powershell
tools/run-demo.ps1          # build if needed, then open the demo
tools/smoke-test.ps1        # headless extension check (exit code 0 on pass)
tools/build.ps1 -Tests      # build and run the native tests
tools/benchmark.ps1         # frame-rate benchmark, fullscreen 2560 x 1440, JSON report in build/
tools/screenshots.ps1       # regenerate the screenshots in this folder
```

Godot is found in one place, `tools/common.ps1`. It checks the `GODOT` environment variable first, then `C:\Program Files (x86)\Godot\`, then `Godot_v*_console.exe` on the PATH. The same file finds SCons: `scons` on the PATH, else `py -3.12 -m SCons`. In my shell `scons` was not on the PATH, but the Python 3.12 install had it.

## Controls

| Input | Action |
| --- | --- |
| Left-drag | Spin the globe, or sculpt when a brush is on |
| Right-drag | Spin the globe |
| Mouse wheel | Zoom, with limits and smoothing |
| Click | Inspect a cell: values and the explain breakdown |
| 1 to 6 | Terrain, temperature, rainfall, biomes, winds, ice |
| Space | Pause or resume |
| + / − (or . / ,) | Faster or slower time |
| R / L / M | Raise, lower or smooth brush (press again to turn off) |
| [ / ] | Smaller or larger brush |
| Esc | Brush off, close the inspector |
| N | Day-night shading on or off |
| F5 / F9 | Save or load (`user://planet.societas`) |
| H or F1 | Help overlay |

The left panel has the same controls as sliders, plus the start mode (seeded, the three templates, blank slate), the seed, readings, brush size and strength, and save and load. The habitable-zone strip shows the zone as a green band, the orbit's average distance as a tick, and its nearest and farthest points as dots that turn red outside the zone.

## Screenshots

All are in this folder; `tools/screenshots.ps1` regenerates them. They were captured at 2560 × 1417, because the Windows work area trimmed the maximized window.

| File | Shows |
| --- | --- |
| `default_1_terrain.png` to `default_6_ice_cover.png` | Default planet (seed 1) in each overlay |
| `day_night_terminator.png` | The terminator at 1 hour per second |
| `inspector_rain_explained.png` | Inspector on a dry continental cell: temperature and rain contributions |
| `high_tilt_70_temperature.png` | 70° tilt near the northern summer solstice: hot north, frozen south |
| `tidally_locked_temperature.png`, `tidally_locked_winds.png` | Permanent day side and night side; winds converging on the substellar point |
| `sculpted_range_terrain.png`, `..._rain_shadow.png`, `..._biomes.png` | A continent raised on a water world, with a ridge on its west coast: wet windward slope, dry interior behind it |
| `help_overlay.png` | Controls |

![Rain shadow](sculpted_range_rain_shadow.png)

## Tests

- **Native (doctest):** 65 test cases and 342,681 assertions, all passing. Two diagnostics are skipped by default: the climate calibration report and the level-9 timings. The tests cover:
  - grid invariants: counts, 12 pentagons, symmetry, area sum, Euler characteristic, `cell_at` against brute force, determinism, level links
  - the planet, zone, year-length, eccentricity, pressure and gravity tables
  - Kepler, declination, solar day and tidal locking
  - terrain: determinism, similarity across levels, brush volume independent of resolution, templates
  - replay of recorded commands, and save/load round trip and corruption
  - climate behaviour: equator warmer than the poles, no seasons at zero tilt, strong seasons at high tilt, seasons from eccentricity, ice-albedo feedback, rain shadow, tidally locked day side, wind bands from day length, wet and dry bands, currents
  - `explain` sums, determinism, the default planet's liquid water
  - the runner thread, snapshots, half floats and mesh winding
- **Godot smoke test** (`tools/smoke-test.ps1`, headless Godot 4.7.2): passes. It loads the extension, creates seeded and template planets, runs ticks, and checks textures and mesh arrays, the north pole's frame, the `explain` sum, save and load, and partial parameter updates.

## Benchmark

Run with `tools/benchmark.ps1` on 2026-12-03:
- **Machine:** AMD Ryzen 7 7800X3D (16 threads), AMD Radeon RX 9070 XT (Vulkan 1.4.359, Forward+), Godot 4.7.2.
- **Display:** 2560 × 1440 fullscreen, vsync off, 4× MSAA.
- **Run:** each segment is 15 s on the default planet. The camera makes a full turn every 10 s while bobbing in latitude and zoom, and the overlay changes every 2.5 s.
- **Report:** `benchmark.json`.

| Segment | Avg fps | 1% low fps | Worst frame | Sim tick | Climate | Terrain refresh | Snapshot build |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 day/s | 609 | 160 | 9.1 ms | 12.7 ms | 12.7 ms | 0 | 10.6 ms |
| 1 month/s | 611 | 156 | 9.8 ms | 12.1 ms | 12.1 ms | 0 | 10.5 ms |
| 1 year/s | 611 | 160 | 9.9 ms | 12.1 ms | 12.1 ms | 0 | 10.5 ms |
| 10 years/s | 610 | 156 | 7.6 ms | 12.5 ms | 12.5 ms | 0 | 10.5 ms |
| 1 month/s, sculpting 20 strokes/s | 512 | 131 | 13.1 ms | 27.8 ms | 12.0 ms | 15.8 ms | 10.4 ms |
| Overall | 591 | 144 | 13.1 ms | | | | |

The 60 fps floor holds with a wide margin, and no frame exceeded 16.7 ms. The sim thread has a 33 ms budget per tick at 30 Hz and publishes every second tick. Under heavy sculpting it needs about 28 ms per tick plus 10 ms per snapshot, so simulated time then runs a little slower than wall time. The frame rate is unaffected.

**Level 9** was measured with the native probe (`-tc="level 9 timings" --no-skip`): a 57 ms tick, a 121 ms snapshot and 14 s to create a planet. It is not affordable as built; see the decision log in `docs/technical-design.md`.

Other measured costs, from the native tests on the same machine:

| Operation | Time |
| --- | --- |
| Level-8 grid build | ~0.26 s |
| `cell_at` lookup | ~0.4 µs |
| Planet creation with 4 years of climate spin-up | ~3.5 s, on the sim thread; the window stays responsive and shows "Building the planet" |
| 3,000 km smooth stroke | 39 ms |

## Decisions, deviations and assumptions

Every one is dated in the decision log at the end of `docs/technical-design.md`. The main ones:

1. **Grid:** sine-weighted icosahedral subdivision with Voronoi cells and poles on pentagons. The largest cell is 1.24 times the smallest.
2. **Orbit stored as `a / D`:** moving the zone keeps the sunlight and changes the year.
3. **Orbit geometry:** perihelion is the northern winter solstice and time 0. The day-length slider sets the sidereal period, capped at 2 years in the UI.
4. **Atmosphere:** sources and sinks run on geological rates, so nothing changes visibly at slice speeds. A radius change re-forms the planet, and its starting atmosphere follows the new radius.
5. **Seeded generation:** noise-based (domain-warped gradient noise), with the land threshold from a fixed reference sample, giving about 30% land at every level.
6. **Templates:** 16-bit PNGs decoded by the vendored `stb_image`. Three drafts generated by `tools/make_templates.py` (numpy): supercontinent, archipelago, twin continents. **Please review them.**
7. **Climate on a coarse grid:** level 6 for an Earth-sized planet, downscaled to level 8 with the fine elevation. This is the main architectural deviation from "one grid": the technical design allows per-layer levels, and I used that.
8. **Climate rules:** two-surface energy balance and Budyko-style heat transport, with the other rules as logged.
9. **Saves:** full state plus the command log, not seed plus edits alone. Loading never needs a template.
10. **Ticks:** a fixed 30 Hz tick with a fixed dt per speed, so replay is exact.
11. **Rendering:** hex-fan mesh and data textures.
12. **Default atmosphere, after review:** the proposed 3% CO2 start passed the liquid-water test but averaged 26 to 28 °C. Connie decided the CO2 share stays Earth-like, so the start is now 0.04% CO2: a 13.8 °C global mean, about 27 °C at the equator, −19 °C at the poles, ice caps poleward of about 65°, and 86% of the ocean liquid.

## Known issues and rough edges

- **Climate tuning is thin:** it is tuned against an Earth-reference atmosphere (13 °C mean, 25 °C equator, −19 °C poles) and the behavioural tests. Hot water worlds rain heavily at the equator (about 6,700 mm/yr). Biomes are *potential* biomes, since there is no life.
- **Terminator fades out at speed:** above roughly one rotation per real second (1 week per second and faster on a 24 h day) the day-night shading fades to even lighting rather than strobing. Tidally locked planets always show it.
- **Brushes:** picking intersects the unit sphere, so on tall exaggerated mountains seen at grazing angles the brush lands slightly off.
- **Lost or reset commands:** commands sent before the first planet exists are dropped, and a new planet resets speed and pause to the defaults.
- **Radius changes:** a radius change that crosses a level boundary rebuilds the grid and spins the climate up again. That takes a few seconds on the sim thread, and rebuilding the globe mesh hitches the main thread; the hitch was not measured.
- **Not built:**
  - title screen (stretch)
  - flatten-on-zoom
  - undo
  - a demo fly-through mode
- **Build type:** the extension builds as `template_debug` at `-O2` (godot-cpp's default). A release build has not been tried.
- **Colour palettes are duplicated:** they live in both `globe.gdshader` and `hud.gd` (the legends). Keep them in step.

## Unverified

- **Human interaction:** Connie playtested the standalone build (`tools/export-playtest.ps1`): it loads, and the camera and brush strength are acceptable for now. The rest of the interaction (sliders, shortcuts, the cursor ring) has had only that first look.
- **Template-to-file flow:** the `.import` files set the `keep` importer, so the PNGs ship as raw bytes in the playtest `.pck`. Starting a template planet from the standalone build was not checked by script.

## Recommended next steps

1. Steer toward habitable planets: replace the free orbit and planet sliders with tighter limits and preset sizes, spins and orbits that set the difficulty (Connie's direction after the playtest; see the steering section in `docs/design-notes.md`).
2. Review the three templates.
3. A title screen with New game and Load game, and a load file picker.
4. Faster terrain refresh while sculpting: incremental maritime and current updates around the edit.
5. Parallelize the climate step if level 9 or faster ticks are wanted.
6. Start milestone 2 layering: tectonics feeding the terrain, and biomes feeding later life.
