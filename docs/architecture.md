# Architecture and repository layout

For the technical decisions behind it (planet grid, simulation model, threading), see [technical-design.md](technical-design.md).

Societas is a Godot game (`game/`) driven by a C++ planetary simulation (`sim/`). The simulation runs independently and Godot draws what it produces. See [design-notes.md](design-notes.md) for the design behind this.

## Layers

| Layer | Path | Rule |
| --- | --- | --- |
| Sim core | `sim/core/` | Pure C++17. Never includes Godot headers. All simulation logic lives here. |
| Bindings | `sim/bindings/` | Thin GDExtension wrappers that convert types and forward calls to the core. No simulation logic. |
| Game | `game/` | Godot project: scenes, scripts, UI, assets. Draws sim output and sends player actions to the sim. |

The core/bindings split keeps the simulation testable without launching Godot and keeps it replaceable if the engine layer changes.

## Simulation modules

| Module | Path | What it holds |
| --- | --- | --- |
| Grid | `sim/core/*/grid/` | `HexGrid` (icosahedral hex-sphere, levels 0 to 9, neighbors, corners, `cell_at`) and `GridMapping` (parent, children and interpolation between levels). |
| Planet | `sim/core/*/planet/` | `PlanetParams` with the decided bounds; gravity, mass and escape velocity; zone and year rules. |
| Orbit | `sim/core/*/orbit/` | Kepler orbit, sun direction in the planet's frame, daily-mean and instantaneous sunlight. |
| Atmosphere | `sim/core/*/atmosphere/` | Gas table (data), partial pressures, sources and sinks, greenhouse forcing. |
| Terrain | `sim/core/*/terrain/` | Blank, seeded and template starts; PNG heightmap decoding; brushes. |
| Climate | `sim/core/*/climate/` | Rules-based climate on a coarse grid, downscaling, biomes, `explain`. |
| Sim | `sim/core/*/sim/` | `Simulation` (state, commands, clock, saves), `SimRunner` (sim thread, snapshots), `GlobeMesh`. |

Data flow: the Godot side sends commands (`SimCore.set_params`, `brush`, `set_speed`, ...) that `SimRunner` queues and applies at the next 30 Hz tick; after ticks it publishes an immutable `Snapshot` (display-grid fields and two half-float textures), which `main.gd` uploads to the globe shader. The globe mesh is built once per grid from `build_globe_mesh`.

## Directory map

```
societas/
  game/                 Godot project root (open game/project.godot)
    scenes/             .tscn scenes, one folder per feature as they grow
    scripts/            GDScript: main (wiring and input), globe (view), camera_rig,
                        ui/ (HUD), automation, benchmark and screenshot runs
    tests/              headless smoke test of the extension
    ui/                 menus, HUD, overlays, themes
    assets/
      art/ audio/ fonts/ shaders/ templates/ (16-bit PNG heightmaps, LFS)
    bin/                built GDExtension DLLs (ignored by git)
  sim/
    core/
      include/societas/ public headers, one folder per module (tectonics/, climate/, ...)
      src/              implementation, mirrors include/
    bindings/           godot-cpp wrappers and extension registration
    tests/              native unit tests (doctest), mirror core/src
  extern/               third-party code (godot-cpp submodule, vendored doctest and stb_image)
  docs/                 design notes, architecture, decisions
  tools/                common.ps1 (Godot and SCons lookup), build, run-demo, smoke-test,
                        benchmark, screenshots, make_templates.py
  build/                native test output (ignored by git)
```

## Conventions

- **One module per simulation layer.** Tectonics, climate, biomes, life and society each get their own folder under `sim/core/include/societas/` and `sim/core/src/`, so each can tick at its own pace.
- **Tests sit beside the behaviour they check.** A test for `sim/core/src/climate/wind.cpp` goes in `sim/tests/climate/wind_test.cpp`.
- **Assets are LFS-tracked** by extension (see `.gitattributes`). Run `git lfs install` once per clone.
- **Generated files stay out of git:** `.godot/`, `game/bin/`, `build/`, object and library files.

## Building and testing

- Extension: `scons platform=windows use_mingw=yes` from the repo root writes `game/bin/societas_sim.<platform>.<target>.<arch>.dll` (or `tools/build.ps1`).
- Native tests: `scons tests platform=windows use_mingw=yes`, then run `build/sim_tests` from the repo root (some tests read the templates), or `tools/build.ps1 -Tests`.
- Godot smoke test: `tools/smoke-test.ps1` (headless).
- Frame-rate benchmark: `tools/benchmark.ps1`; screenshots: `tools/screenshots.ps1`.
- All need `git submodule update --init` first for godot-cpp, and `git lfs pull` for the templates.
- The core builds without exceptions (godot-cpp's flags): invariants use `SOCIETAS_CHECK`, recoverable errors are return values.
