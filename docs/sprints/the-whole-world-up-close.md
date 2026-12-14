# The Whole World Up Close

Part of [the next level](the-next-level.md), View track, assignment 3. Playtest finding 2.

Source commit: `569ce26` (PR #62, [One Continuous Zoom](one-continuous-zoom.md)). Built and measured on Windows 11 with Godot 4.7.2 (Vulkan, Forward+), an AMD Ryzen 7 7800X3D and an AMD Radeon RX 9070 XT.

**Design decision (Connie):** *"Whether the camera may show unknown land in detail?"* — **No, detail follows the people.** Close terrain tiles, rivers, scenery, places, routes, voices, badges, and land tools appear strictly on known land; unknown land stays at the globe's detail under the haze (`GLOBE_MIN_DIST = 0.05`), preserving exploration alongside the people.

**Revised (play-test, December 2026): the player may explore the whole planet up close.** Connie reported that land beyond the original 1,500 km radius "is still not rendering properly beyond the simplified view as seen from space". Terrain tiles, rivers and natural scenery now stream over all land (and three rings of sea round it) whether or not any people know it, and the camera may come down anywhere (`CameraRig.min_dist_at` is `MIN_DIST`). Knowledge still decides what *stands on* the land: places, routes, voices, badges, land tools and the weather stay on known land (`RegionView.close`, `detail_at`), and unknown land is *uncharted*: washed to parchment under a light haze whose strength fades across the known frontier (`region_haze`), lifting as peoples come to know the land. The sections below describe the first version; where they say "known" for terrain, read "land", and see "Whole planet, known or not" at the end.
## Captures

Close-up views on `build/planetwide_seed1_y1300.societas` (`SHA-256 202B41128D204702F335BA2DB51C6E6624B279C3637A94DF8917B0F852035610`, year 1300–1301, 2,200 groups, 7 peoples) recorded by `game/scripts/world_close_shots.gd`:

| ![](the-whole-world-up-close/cont1.png) | ![](the-whole-world-up-close/cont2.png) |
| --- | --- |
| Homeland (`the river valley of the homeland`, pop. 8,544) | Colony across the sea (`the river valley of Teikin`, 3,482 km / 31.3° away) |
| ![](the-whole-world-up-close/cont3.png) | ![](the-whole-world-up-close/unknown_land.png) |
| Third coastal region (`the river valley of Titi`, 3,313 km / 29.8° away) fading into unknown land | Unknown land (`162 m` elevation, 151.9° from known land): globe mesh under haze, 0 active tiles |
| ![](the-whole-world-up-close/flight_mid.png) | ![](the-whole-world-up-close/flight_land.png) |
| Flight arc between homeland and colony across the night terminator | Landing over `Teikin` after the flight (28 tiles settled) |

## What changed

### Cube-sphere quadtree terrain (`sim/core`, `region_view.gd`)

The single homeland patch (`SimCore.get_region_mesh` centered on `species.direction`, capped at 1,500 km) is replaced by deterministic cube-sphere quadtree tiles across all six cube faces (`0..5`: `+X, -X, +Y, -Y, +Z, -Z` in core frame), streamed around the camera on worker threads (`WorkerThreadPool`):

- **Levels and coordinates:** `kTileMinLevel = 3` (`8×8` tiles/face) through `kTileMaxLevel = 6` (`64×64` tiles/face) using equiangular cube-sphere mapping (`cube_face_dir`, `dir_to_cube_face`, `tile_uv_bounds`, `tile_neighbor` across all 24 cube edges in `sim/core/src/sim/region.cpp`).
- **Known-land gating (`build_known_mask`, `build_known_tile_grid`):** Marks every known cell across all continents (`Society::known` plus `known_km` around `species.origin`) and runs a 4-ring inward BFS (`kKnownFadeRings = 4`) uploaded as `data_known` (`R8`). `KnownTileGrid` classifies L6 slots (`0` unknown, `1` boundary, `2` interior) with conservative hex-radius padding (`4.0 * sqrt(4 * pi / n)`, clamped `[0.016, 0.06]` UV) and mips up to L3. Unknown tiles (`0`) are never selected or built.
- **Crack-free stitching & selection (`select_terrain_tiles`, `build_tile_indices`):** Culls by horizon + camera frustum, splits nodes by distance (`d_near < split_factor * span_rad`), enforces 2:1 neighbor balance across edges and cube boundaries, and binds index buffers for all 16 neighbor-stitch masks (`bit 0=-u, 1=+u, 2=-v, 3=+v`). Borders match across tiles via 1-ring halo normal evaluation in `build_terrain_tile()`.
- **Budgets & quality presets (`game/scripts/graphics_quality.gd`):**

| Preset | `tile_side` | `tile_cache` | `tile_split` |
| --- | --- | --- | --- |
| Low | 33 | 128 | 1.60 |
| Medium | 41 | 192 | 1.75 |
| High | 49 | 256 | 1.85 |

- **Worker streaming & fallback (`game/scripts/region_view.gd`):** Up to `MAX_IN_FLIGHT = 4` concurrent `WorkerThreadPool` builds (`MAX_INSTALLS_PER_FRAME = 2`), LRU eviction keeping coarse ancestors longer (`(6 - lvl) * 600` score bonus), atomic parent fallback when refining inward, and cached-descendant retention (`_collect_cached_descendants`) when zooming back out so tiles never pop into holes.

### Shaders & seamless edges (`game/assets/shaders/`, `globe.gd`)

- `SimCore::commit_terrain_tiles()` updates `ActiveTerrainTiles` (`slot_l6` + exact triangle lookup `sample_terrain_tile_m`), recomputes stitch masks over the actually resident set, bumps `terrain_revision`, and fills the `384×64` `R8` `tile_cover` mask (`160` boundary, `255` interior, `0` uncovered).
- `globe.gd` (`_apply_region_tiles`) hides globe smooth tiles completely inside covered regions and switches boundary globe tiles to `_smooth_material`, where `in_region_cut` (`globe_common.gdshaderinc`) discards strictly under resident known tiles using `tile_covered_inset`. `region_haze` renders multi-continent known-land haze and edge contours from `data_known`.
- `region_body.gdshaderinc` aliases `v_known` onto `v_biome4.w` (preserving the 32-varying limit), biases uncovered outer skirts (`2e-6`), discards fragments below `v_known < 0.02`, computes distortion-free local km and tangent axes per tile face (`cube_local_km`), and smoothly fades close ground detail, rivers, working fields, forests, herds, boulders, and aerial perspective across `known_detail = smoothstep(0.05, 0.72, v_known)` so tiles meet the globe with no visible rectangular seam.

### View & UI layers (`sim/bindings`, `game/scripts/`)

- **Planetwide known society view:** `build_society_view()` (`sim/core/src/sim/society.cpp`) now includes all known cells across every continent (`SocietyView::known_count`), so settlements everywhere receive Texture G/H and rivers.
- **Global 3D rivers (`sim/bindings/sim_trade.cpp`, `river_mask.gd`, `society_view.gd`):** `RiverMaskMirror` now indexes 3D unit-sphere river segments globally in a `24 km` spatial hash (`rebuild_global`, `*_dir`), exposed via `SimCore.river_clearance`, `river_nearest`, `river_banks`, and `river_covers_footprint`. `society_view.gd` builds local-frame 3D river courses planetwide (`sync_river_mask_global`) and maintains a moving 2,200 km GPU `RiverMask` window centered on the camera for shader sampling (`_update_river_window`).
- **On-tile placement & re-seating:** `SimCore::place_on_land_snap()` queries resident `ActiveTerrainTiles` and falls back to `globe_height_m()` outside active L6 coverage. `SceneryView` samples 512×512 cube-sphere sub-tiles under active L6 terrain tiles (per-sample `knows_place` check, 3D river clearance). `PlacesView` queries `sim.river_covers_footprint` for harbours, roads, bridges, and fortifications, and re-seats chunks incrementally via `_upgraded_l6_set` when L6 tiles stream in. `TradeView`, `TownActivityView`, `sync_settlements_full`, and `build_territory_meshes` key revisions on `active_tiles_->revision`.
- **Go anywhere:** `CameraRig.surface_at`, `CameraRig.min_dist_at`, `main.come_down`, `main.show_problem`, `main._focus_at`, `ContinentMap`, `Acumen`, `FlamePanel`, and `SpareBowl` read `detail_at`, `knows_place`, and `nearest_known_place` instead of a homeland circle.

## What still references the homeland

- `EonFilm` (`game/scripts/eon_film.gd`) still opens Part 2 by flying down to `region_view.center` (the species' origin), and `RegionView.center` / `radius_km` remain as legacy anchor fields for the film and initial framing.

## Frame time and memory

Measured on `build/planetwide_seed1_y1300.societas` (`.\tools\benchmark.ps1 -NoBuild -Windowed -Profile -Part2Save build\planetwide_seed1_y1300.societas`, High preset, `2560×1417` windowed, vsync off), compared against [One Continuous Zoom](one-continuous-zoom.md) baseline on the same save and hardware:

| Segment | PR #62 baseline | This branch (avg / fps) | p50 | p99 | Max frame | Memory (static / peak) |
| --- | --- | --- | --- | --- | --- | --- |
| Part 2, 1 season/s, homeland | — | 12.39 ms (80.7 fps) | 11.32 ms | 25.42 ms | 173.0 ms | 733.7 / 820.8 MB |
| Part 2, 1 year/s, homeland | — | 13.27 ms (75.3 fps) | 12.08 ms | 28.44 ms | 184.3 ms | 854.7 / 1,070.3 MB |
| Part 2, 30 years/s, planet view | 5.63 ms (178 fps), p99 14.7 ms | 5.93 ms (168.5 fps) | 5.52 ms | 23.59 ms | 77.3 ms | 1,592.3 / 1,600.8 MB |
| Part 2, 1 year/s, close-up | 11.23 ms (89 fps), p99 24.4 ms | 14.76 ms (67.7 fps) | 12.90 ms | 36.72 ms | 214.0 ms | 446.3 / 1,608.6 MB |
| Part 2, 1 year/s, regional | — | 14.03 ms (71.3 fps) | 12.34 ms | 36.53 ms | 201.7 ms | 508.1 / 1,608.6 MB |
| Part 2, 1 year/s, zoom orbit↔land | 8.71 ms (115 fps), p99 20.5 ms | 10.51 ms (95.2 fps) | 8.37 ms | 33.37 ms | 219.0 ms | 377.0 / 1,608.6 MB |
| Part 2, 1 year/s, planetwide flight | — | **6.80 ms (147.1 fps)** | **5.28 ms** | **27.31 ms** | **200.7 ms** | **473.9 / 1,608.6 MB** |

- **Tile streaming cost and hitches:** During the 3-stop `planetwide flight` segment across 2,058 frames (`5.31 ms` GPU avg), per-frame scripting including `RegionView` quadtree selection and worker installation averaged `0.074 ms` (`2.79 ms` max), with zero tile-load stalls. The `200.7–219.0 ms` max-frame hitches in `close-up`, `zoom`, and landing on `planetwide flight` come from the inherited close-switch `society_view` rebuild (`society_view max 177–182 ms` in profiler output), matching PR #62's 204–253 ms close-switch hitch.
- **Close-up delta (+3.53 ms vs PR #62):** PR #62 rendered one static decimated homeland patch with mesh LODs; live cube-sphere streaming renders full `L=3..6` quadtree tiles across all known land plus `known_detail` border blending and runs after earlier live simulation ticks grow population from `7.5M` at segment 1 to `11.0M` by segment 12.

## Verification

- **Native C++ tests (`.\tools\build.ps1 -Tests`):** **394 / 394 test cases** passed (`2,992,552` assertions, `0 failed`, `54 skipped`), including 5 new suites in `sim/tests/sim/region_test.cpp` covering cube-sphere `tile_neighbor`, all 16 stitched index masks, 3-continent tile determinism and reload parity, zero unknown-land detail / `select_terrain_tiles` unknown exclusion / `build_society_view` colony inclusion, and 512-padded GPU mask equivalence.
- **Godot smoke & flow suite (`.\tools\smoke-test.ps1 -NoBuild`):** Passed cleanly on Vulkan Forward+ (`exit 0`, zero `SCRIPT ERROR:` / `Parse Error:`), verifying all 89 scripts/scenes and `game/tests/flow_test.gd` quadtree tile + unknown-land assertions.
- **Proof captures (`--world-close-shots=build\world_close_shots` on `build\planetwide_seed1_y1300.societas` at `1280×720`):**
  - Note: in this seed at year 1300, settled groups span `31.3°` across seas (`3,482 km` max pair, `>2×` the old `1,500 km` patch cap) rather than opposite hemispheres `>45°` apart.
  - All 3 regions settled cleanly with non-empty streamed terrain and scenery (`451,388` verts / `188` tiles at homeland, `67,228` verts / `28` tiles at `Teikin`, `112,847` verts / `47` tiles at `Titi`).
  - Save & reload round-trip (`reload_test.societas`): exact identical vertex counts and active tile key lists, mean absolute RGB diff `0.000 / 255` (`0.0`, `0.0000014`, `0.0000004`).
  - Unknown land (`cell 338284`, `162 m`, `151.9°` from known land): `detail_at == 0.0`, `tile_known_state == 0`, `close == false`, `active_tiles == 0`, `scenery_visible == false`.
  - Flight (`cont1` -> `cont2`, `31.3°`, 5 s flight + settle): `12` stills saved, clean zoom-out/zoom-in with zero tile holes or cube seams.

## Handoff

- Core cube-sphere quadtree & known mask: `sim/core/include/societas/sim/region.h`, `sim/core/src/sim/region.cpp`, `sim/core/src/sim/sim_runner.cpp`, `sim/core/src/sim/society.cpp`.
- Bindings & global 3D river spatial hash: `sim/bindings/sim_core.cpp`, `sim/bindings/sim_trade.cpp`, `sim/bindings/sim_places_view.cpp`.
- Tile streaming, presets & globe cut: `game/scripts/region_view.gd`, `game/scripts/globe.gd`, `game/scripts/graphics_quality.gd`, `game/assets/shaders/globe_common.gdshaderinc`, `game/assets/shaders/region_body.gdshaderinc`.
- View & UI migration: `camera_rig.gd`, `main.gd`, `river_mask.gd`, `society_view.gd`, `scenery_view.gd`, `places_view.gd`, `town_activity_view.gd`, `trade_view.gd`, `ui/acumen.gd`, `ui/continent_map.gd`, `ui/flame_panel.gd`, `ui/spare_bowl.gd`.
- Proof capture tool & benchmark: `game/scripts/world_close_shots.gd` (`--world-close-shots`), `game/scripts/benchmark.gd` (`"planetwide flight"`).

## Whole planet, known or not

- **Coverage is separate from knowledge.** `build_terrain_mask` (`sim/core/src/sim/region.cpp`) marks every land cell and `kTerrainMarginRings` (3) rings of sea; `Snapshot::terrain_tiles` / `terrain_mask` hold it for the planet (built once per grid generation) and drive `select_terrain_tiles`, `build_terrain_tile` and `SimCore.tile_terrain_state` (was `tile_known_state`). Tile heights no longer depend on what is known, so tiles are never rebuilt when the known land grows. The known mask (`texture_known`, `data_known`) is unchanged and drives `detail_at`, `knows_place`, the places layers and the wash.
- **Rivers.** `build_society_view` keeps every river of the planet at a normal flow (`SocietyView::natural`) and appends those outside the known cells to `rivers`, so unknown land has rivers (`populated = false`, `ratio = 1`).
- **View gates.** `RegionView.low` (camera low over any land) gates natural close layers: scenery (`scenery_view.gd`, no longer skipped on unknown cells) and the river window (`society_view.gd`). `RegionView.close` (low over known land) still gates everything the people made. The terrain shader (`region_body.gdshaderinc`) shows rivers, ground detail, boulders and forests everywhere, and fields only where the society texture has them; it no longer discards unknown fragments or lifts them off the globe.
- **Uncharted wash.** `region_haze` (`globe_common.gdshaderinc`) replaces the cold grey haze with a sepia wash that tracks `v_known` and `region_dim` (nearness), so it is absent from orbit and strongest low over land far from any people.

- **Cost (seed 1, year 1300, play-test driver, 1280x720, other processes running so medians are noisy):** rivers rise from 1,803 to 49,658 (seed 22: 4,734 to 42,679), load 3.5 s to 5.2 s, and the first sync after a load builds every course on the main thread (a 2.3 s frame in `world_close_shots`' reload flight). Frame medians over unknown land (3 to 6 ms) match known land (3 to 5 ms); streamed tiles near the ground rise from 16 to 190 before to 72 to 190 after, since coverage no longer stops at the frontier. Sorting rivers by cell keeps their geometry key stable while the known land grows.
