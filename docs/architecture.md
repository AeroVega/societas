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
| Planet | `sim/core/*/planet/` | `PlanetParams` with the engine's bounds; gravity, mass, escape velocity and the relief limits; zone and year rules. `presets.h`: the preset tables (data), the difficulty summary and the tuning band. |
| Orbit | `sim/core/*/orbit/` | Kepler orbit, sun direction in the planet's frame, daily-mean and instantaneous sunlight. |
| Atmosphere | `sim/core/*/atmosphere/` | Gas table (data), partial pressures, the carbonate-silicate thermostat (semi-implicit step), greenhouse forcing. `aerosol.h`: ash and sulfate haze per coarse cell, carried on the climate's winds from erupting provinces and comet strikes (derived each tick, not saved). |
| Terrain | `sim/core/*/terrain/` | Blank, seeded and template starts; PNG heightmap decoding; brushes (raise, lower, smooth, roughen, drag) clamped to the relief limits; the ocean level for a share of sea. |
| Climate | `sim/core/*/climate/` | Rules-based climate on a coarse grid with a seasonal and an annual mode, downscaling, biomes, `explain`; the view's fields: cloud cover (rain belt, storm tracks, cold-sea decks, clear deserts), currents and their heat, steam, the seasonal ice range. `weather.h` (sprint 6): year-to-year weather around the normal climate, seeded anomaly fields for rain and warmth whose spread follows the local climate, and cold years. |
| Hydrology | `sim/core/*/hydrology/` | `drainage.h` (sprint 6): rivers and lakes from the climate's normals (priority flood, Budyko runoff, lakes that can end a river, floodplains), each cell's catchment, diversions that change a course, and extra runoff routed down the rivers. |
| Sim | `sim/core/*/sim/` | `Simulation` (state, commands, clock, undo and redo, saves), `History` (CO2 and temperature over time), `assess_habitability`, `life.h` (first life: the low coasts, the odds and their five factors, the prebiotic chemistry, where life starts), `fate.h` (the runaways and their warning stages, the water budget, the acts: comets, volcanic ages with their places, the moon-forming impact, and how long an event shows), `sky.h` (the sky's optics: air, vapour, ash, haze and ice as optical depths), `eon.h` (sprint 5: the era, the lock list, story seeds, and the eons' history from the commit to the first tool users: milestones, life's spread, the species and what it inherits), `people.h` (sprint 6: what a group is, what a cell of land feeds by gathering, rain-fed fields and floodplains, and a season's food under the weather; Before the First Village: each group's `Survival`, its home stage (band, camp, village, or `Legacy` for groups under the established rules), hearth, insulation, preservation, work invested, one cache and the last season's provisioning, stepped in `survival.cpp`), `society.h` (Part 2's state and loop: the people's seasons, growth, hunger, splitting and moving, problems and their warnings, the two weather tools and their previews, the record, mana from history, the scoreboard, attention, and the world the society lives on: normals, drainage, the land's yields), `peoples.h` (sprint 7: travel cost, the yearly route graph between groups, peoples apart and their names, ways of life, pioneers, contact, trade in food and salt, raids, marks on the land; sprint 9: the land each people uses and its outline, routes' traffic, a people parting after lost contact and a drifted practice, war over shared land), `economy.h` (sprint 11: the six goods, each village's stocks and ledgers, the trade links and routes; A Living Town: `TownFlow`, each village's season of goods made, used, arrived and sent by land, river and sea, drawn from reserves and shifted to local work, and which village owns a sea route's landing; Rivers That Matter: a `TravelMode` (land, river or sea) for each edge of a link's and a route's path, and river passage from the drainage), `culture.h` (knowledge travels: what each village does (granaries, canals, the plough, palisades, fish racks: in use, heard of, or worked out from need), what its people believes from what befell them, its speech and the words it borrowed, how it decides (bands, elders, a chief with a seat, tribute and stores given back), and what a war costs both sides; heard along open trade routes, adopted only where it fits the land and needs, carried by migrants as habits but not works), `chronicles.h` (sprint 7: the people's voices, chosen each season, and the wrong ones' truths), `river_tool.h` (sprint 7: planning and moving a river, and tracing later trouble to the move), `land_tools.h` (sprint 10: the land brush, raising or cutting one district and its ring within local bounds and charged by the ground moved, and salt laid bare in a dry closed hollow; their previews, and what comes of them traced back), `myths.h` (sprint 7: the stories acts become and where they draw or keep a people; sprint 8: a remembered flood moves the villages it reached above the flood line and leaves old village sites, marks that never fade), `region.h` (close-up terrain for the discovered region: seeded detail on the cells' surface), `SimRunner` (sim thread, snapshots built into recycled buffers, background saves), `GlobeMesh` (hex fans, the smooth cell-center mesh, and the mini maps' lookup from map pixels to its triangles). |

Data flow: the Godot side sends commands (`SimCore.set_params`, `brush`, `begin_stroke`, `undo`, `set_speed`, `set_developer_mode`, ...) that `SimRunner` queues and applies at the next 30 Hz tick; after ticks it publishes an immutable `Snapshot` (display-grid fields, four half-float textures and a fifth 8-bit one: the fourth holds cloud cover, ocean currents and the seasonal ice range, the fifth ash, haze, steam and the currents' heat; a sixth 8-bit one (sprint 5) life's arrival, its cover and paid rain's wet ground; a seventh 8-bit one in Part 2 (sprint 6, texture G) the last season's soil water, fields, crops and floods on the known land; plus the volcanic ages and comet strikes still showing, the sky reading, the society's state, the known land's rivers and a weather tool's preview when one is armed), which `main.gd` uploads to the globe shaders. The interface follows each snapshot a frame after its textures. The fifth texture goes up only when it changed. Saves are requests too: the sim thread writes them between ticks. The globe meshes are built once per grid from `build_smooth_globe_mesh` (the player's view) and `build_globe_mesh` (developer mode).

## Game structure

| Part | Path | What it does |
| --- | --- | --- |
| Scenes | `game/scenes/` | `title.tscn` (the main scene), `new_game.tscn`, `main.tscn` (play). |
| `Game` autoload | `game/scripts/game.gd` | Settings (`user://settings.cfg`), the shared theme, the save slots in `user://saves/`, and the start the title flow hands to the play scene. |
| Play scene | `game/scripts/main.gd`, `globe.gd`, `camera_rig.gd`, `event_view.gd`, `eon_film.gd`, `region_view.gd`, `society_view.gd` | Owns the `SimCore` handle, the globe view and the input (the brush mode, the view toggles, Part 2's weather tools and attention); autosave. `society_view.gd` (sprint 6) draws the people on the land: settlements, rivers close up, and rings where trouble is coming; sprint 7 adds each people's land and name, routes and their traffic, burned and abandoned places, voices laid out on the screen close up, and the river tool's preview; sprint 8 draws a village above the flood line on its higher side, and its old village site (footings, a path up to the village, a label close up); sprint 9 tints and outlines the land each people uses (striped where shared), moves traffic along routes by their real traffic, marks peoples drifting apart, rings a war's shared land, places pins where time stopped, and answers what the pointer is over; sprint 10 outlines reshaped ground and the land brush's and salt tool's previews, and marks salt laid bare. `places_view.gd` lays out each village close up from its state (houses, granaries, the town and harbour kit, the camp and band shelters, hearths and caches, and the works and halls of its culture); `trade_view.gd` draws routes by the travel mode of each edge (wagons on land, skiffs on rivers, sails at sea, landings where the mode changes); `town_activity_view.gd` moves porters, carts and villagers from `TownFlow`; `river_mask.gd` keeps placed things off the river ribbons `society_view.gd` draws; `scenery_assets.gd` registers the asset families. `region_view.gd` builds a grown homeland patch on a worker thread. `event_view.gd` draws the events: eruption columns, lava, a comet's streak and strike. `eon_film.gd` directs the film of the eons (camera, shown age, captions, timeline). `region_view.gd` is the homeland's close-up view: an oblique camera over the region patch, and rain falling under paid clouds. |
| Interface | `game/scripts/ui/` | HUD, history chart, the mini-map column (`minimap_panel.gd`), the fate dials, the ripple, pause menu, save and load panels, options, title and New game screens, `ui_theme.gd` (the one theme), `motion.gd` (`UiMotion`: every control's motion, added by the Game autoload). Sprint 5: `commit_panel.gd` (the lock list and story seeds), `part2_hud.gd` (sprint 9, replacing sprint 6's `part2_panel.gd`: Part 2's interface with no side panel: a chip per people and a pinned card, alert counts, mana, the tool dock and its preview, the layer badge, what the pointer is over, the war notice), `icons.gd` (sprint 9: the drawn icon set), `name_dialog.gd`, `history_panel.gd` (sprint 6: the record of crises and interventions, cause to consequence, with before and after; sprint 7: an entry links to the act it traces back to; sprint 8: "Traced back", the record opened at an old village site's chain), `chronicles_panel.gd` (sprint 7: the voices, by place). `title.gd` shows the build's commit (`SimCore.build_info()`, stamped by SConstruct). |
| Palette and shaders | `game/scripts/palette.gd`, `game/assets/shaders/` | One palette for shaders and legends; `globe.gdshader` (smooth), `globe_cells.gdshader` (raw cells), `clouds.gdshader` (the air shell: steam, clouds, ash, haze), `plume.gdshader` (eruption columns), `streak.gdshader` (a comet coming in), `atmosphere.gdshader` (the rim), `sun.gdshader`, `moon.gdshader`, `minimap.gdshader` (a flat map per layer), `region.gdshader` (the homeland's close-up patch), shared `globe_common.gdshaderinc` (data, overlay colours, the light through the air, lava) and `planet_surface.gdshaderinc` (the true-colour surface; sprint 10: relief shading, contour lines, cover patterns, fields and herds). `moon_view.gd` draws the moon and its impact. |
| Tool runs | `game/scripts/automation.gd`, `benchmark.gd`, `screenshot_set.gd`, `review_kit.gd`, `part2_shots.gd`, `society_shots.gd`, `peoples_shots.gd` (sprint 7), `memory_shots.gd` (sprint 8; `--open=<save>` hands a save to the player for its walkthrough), `motion_shots.gd` (sprint 9: the interface, borders, the old site's trace, a split, a war), `land_shots.gd` (sprint 10: the land, the readability layer's parts, the two land tools), `trade_shots.gd` (sprint 11), `visual_shots.gd` (sprint 13; `--stage=opening` for the band, camp and first village), `town_shots.gd` (A Living Town: harbours open, storm-closed and recovered), `culture_shots.gd` (Knowledge Travels: a chief's seat, palisades, canals, a people's card); `game/tests/` | Driven by command-line arguments; the title goes straight to the play scene when there are any. The benchmark runs Part 2's speeds too, and `--profile` reports the main thread's time by phase. |

## Directory map

```
societas/
  game/                 Godot project root (open game/project.godot)
    scenes/             .tscn scenes, one folder per feature as they grow
    scripts/            GDScript: game (autoload), main (play scene), globe (view), camera_rig,
                        palette, ui/ (HUD and menus), automation, benchmark, screenshot and review-kit runs
    tests/              headless smoke test of the extension, scripted play-scene walkthrough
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
  tools/                common.ps1 (Godot and SCons lookup), ci.ps1 (standardized CI suite), build, run-demo,
                        smoke-test, benchmark, screenshots, review-kit, export-playtest, world-remembers (sprint 8),
                        peoples-in-motion (sprint 9), a-bigger-hand (sprint 10), the-trade-overhaul (sprint 11), make_templates.py
  build/                native test output (ignored by git)
```

## Conventions

- **One module per simulation layer.** Tectonics, climate, biomes, life and society each get their own folder under `sim/core/include/societas/` and `sim/core/src/`, so each can tick at its own pace.
- **Tests sit beside the behaviour they check.** A test for `sim/core/src/climate/wind.cpp` goes in `sim/tests/climate/wind_test.cpp`.
- **Assets are LFS-tracked** by extension (see `.gitattributes`). Run `git lfs install` once per clone.
- **Generated files stay out of git:** `.godot/`, `game/bin/`, `build/`, object and library files.

## Building and testing

- Extension: `scons platform=windows use_mingw=yes` from the repo root writes `game/bin/societas_sim.<platform>.<target>.<arch>.dll` (or `tools/build.ps1`).
- Native tests: `scons tests platform=windows use_mingw=yes`, then run `build/sim_tests` from the repo root (some tests read the templates), or `tools/build.ps1 -Tests`. A failed `REQUIRE` stops the run (the core has no exceptions to unwind with). `scons tests_checked` builds `build/sim_tests_checked` with the standard library's bounds checks, for hunting a bad index. Diagnostics that print a society's timeline or a scripted half hour of play are skipped by default (`--no-skip`).
- Godot smoke test: `tools/smoke-test.ps1` (headless): the extension check, then `game/tests/flow_test.gd` through the play scene in its own save folder. Every run with command-line arguments (tests, screenshots, the benchmark) saves in `user://tool_saves/` and uses `user://tool_settings.cfg`, never the player's own.
- Standardized CI suite: `tools/ci.ps1` (also run on pull requests and pushes to `main` via `.github/workflows/ci.yml`) runs source/LFS/git-tracking hygiene checks, extension and test builds, native tests (`build/sim_tests` and the `sim_tests_checked` subset), `tools/smoke-test.ps1`, and Go launcher tests (`tools/launcher`).
- Frame-rate benchmark: `tools/benchmark.ps1`; screenshots: `tools/screenshots.ps1`; template review kit: `tools/review-kit.ps1`.
- The full habitability sweep (all 3,072 preset combinations, about 105 s): `build/sim_tests -tc="every preset combination*all*" --no-skip`.
- All need `git submodule update --init` first for godot-cpp, and `git lfs pull` for the templates.
- The core builds without exceptions (godot-cpp's flags): invariants use `SOCIETAS_CHECK`, recoverable errors are return values.
