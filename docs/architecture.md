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

## Directory map

```
societas/
  game/                 Godot project root (open game/project.godot)
    scenes/             .tscn scenes, one folder per feature as they grow
    scripts/            GDScript
    ui/                 menus, HUD, overlays, themes
    assets/
      art/ audio/ fonts/ shaders/
    bin/                built GDExtension DLLs (ignored by git)
  sim/
    core/
      include/societas/ public headers, one folder per module (tectonics/, climate/, ...)
      src/              implementation, mirrors include/
    bindings/           godot-cpp wrappers and extension registration
    tests/              native unit tests (doctest), mirror core/src
  extern/               third-party code (godot-cpp submodule, vendored doctest)
  docs/                 design notes, architecture, decisions
  tools/                helper scripts (build, packaging, release)
  build/                native test output (ignored by git)
```

## Conventions

- **One module per simulation layer.** Tectonics, climate, biomes, life and society each get their own folder under `sim/core/include/societas/` and `sim/core/src/`, so each can tick at its own pace.
- **Tests sit beside the behaviour they check.** A test for `sim/core/src/climate/wind.cpp` goes in `sim/tests/climate/wind_test.cpp`.
- **Assets are LFS-tracked** by extension (see `.gitattributes`). Run `git lfs install` once per clone.
- **Generated files stay out of git:** `.godot/`, `game/bin/`, `build/`, object and library files.

## Building and testing

- Extension: `scons` from the repo root writes `game/bin/societas_sim.<platform>.<target>.<arch>.dll`.
- Native tests: `scons tests`, then run `build/sim_tests`.
- Both need `git submodule update --init` first for godot-cpp.
