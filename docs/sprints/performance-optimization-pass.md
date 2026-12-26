# Performance Optimization Pass (Rounds 1–3 & Remaining Opportunities)

## Overview and Conditions

- **Branch & Base Commit:** `feature/upgrade-godot-4-8`, starting from `f66360b`.
- **Goal:** Achieve a 10× speedup across the game without severely compromising visual quality from the player's perspective or dropping features, under the three-round limit in [sprints/README.md](README.md#shared-direction-for-future-sprints).
- **Status:** **Round 3 landed in PR `#114` (`fcf70c1f`)**, completing the three-round cap across almost all six targets below (and removing the remaining `_war_badges + _drift + _deposit_badges + _pass_badges` per-hover allocation in `society_view.gd` on branch `t3/review-pr-open-items`). Small unlanded remainder:
  - `game/scripts/globe.gd`: `fresh_c` still bypasses `ad_interval` during Part 1 sculpting drags.
  - `sim/bindings/sim_core.cpp`: `get_smooth_tiles()` still slices 40 tiles.
  - Godot 4.8 experimental texture streaming remains disabled (`docs/graphics-pipeline.md`).
  - `#114` Round 3 Part 2 (`homeland` / `rain armed`) was captured under concurrent host load and has not yet been re-measured on a quiet host after `#116` added `Local\SocietasGpuLock`.
  *(Historical Round 1–2 measurements below were captured after Round 2 on `feature/upgrade-godot-4-8`.)*
- **Test Environment:** Windows, Ryzen 7 7800X3D, Radeon RX 9070 XT, Godot 4.8 Forward+/Vulkan, High quality preset, windowed at 2560×1417, VSync off, profiling enabled.
- **Artifacts Compared:** `build/opt_baseline_full.json`, `build/opt_r1_full.json`, and `build/opt_r2_full.json` (plus `build/opt_visual_before/world_close` vs `build/opt_visual_r2/world_close` and `build/planetwide_seed1_y1300.societas`).

## Measured Results and Shortfall vs 10× Target

### Overall Frame Metrics

| Metric | Baseline | Round 1 | Round 2 | R2 vs Base | 10× Target / Gap |
|---|---:|---:|---:|---:|---|
| Overall avg FPS | 191.0 | 223.7 | 300.8 | 1.57× | 1,910.3 fps (short by 1,609.5 fps) |
| Overall 1% low FPS | 5.5 | 13.9 | 45.2 | 8.28× | 54.6 fps (short by 9.4 fps) |
| Average frame time (ms) | 5.23 | 4.47 | 3.32 | 1.57× | — |
| Median p50 frame time (ms) | 2.34 | 2.18 | 1.89 | 1.24× | — |
| p99 frame time (ms) | 75.24 | 47.71 | 17.64 | 4.26× | — |
| Max frame spike (ms) | 4,991.8 | 513.6 | 53.1 | 94.05× | — |
| Frames over 16.7 ms | 1,791 / 60,910 | 3,483 / 71,984 | 1,173 / 96,854 | — | — |

### Godot Full Benchmark (23 Segments)

#### Part 1 (0 of 11 segments met 10×)

Part 1 already rendered at 310–411 FPS at baseline. Reaching 10× (`3,104–4,108 fps`, ~`0.24–0.32 ms/frame`) at 2560×1417 with 4× MSAA lies below the Vulkan render-pass floor without visual compromises.

| Segment | Base FPS | R1 FPS | R2 FPS | R2 Speedup | 10× Target (Shortfall) | 1% Low (Base → R2) | R2 GPU (ms) | R2 Draw Calls |
|---|---:|---:|---:|---:|---|---:|---:|---:|
| `1 day/s` | 384.9 | 434.9 | 510.8 | 1.33× | 3,849.0 (−3,338.2) | 127.5 → 161.4 | 1.52 | 260 |
| `1 month/s` | 408.2 | 449.6 | 524.2 | 1.28× | 4,082.2 (−3,557.9) | 142.3 → 168.0 | 1.48 | 258 |
| `1 year/s` | 408.4 | 447.2 | 523.0 | 1.28× | 4,083.8 (−3,560.8) | 146.3 → 164.3 | 1.48 | 258 |
| `10 years/s` | 407.3 | 447.1 | 514.7 | 1.26× | 4,073.0 (−3,558.3) | 146.4 → 155.6 | 1.49 | 258 |
| `1,000 years/s` | 410.8 | 450.0 | 511.9 | 1.25× | 4,108.1 (−3,596.2) | 153.6 → 166.9 | 1.50 | 259 |
| `1 million years/s` | 407.8 | 437.9 | 505.1 | 1.24× | 4,078.0 (−3,572.9) | 142.6 → 146.5 | 1.51 | 258 |
| `1 month/s, sculpting` | 310.4 | 330.3 | 327.3 | 1.05× | 3,103.6 (−2,776.3) | 65.7 → 69.8 | 2.26 | 263 |
| `1 month/s, sculpting with undo` | 316.5 | 311.5 | 336.0 | 1.06× | 3,164.9 (−2,828.9) | 76.4 → 74.2 | 2.23 | 264 |
| `100,000 years/s, a volcanic age` | 388.6 | 432.8 | 510.8 | 1.31× | 3,885.9 (−3,375.2) | 141.7 → 172.3 | 1.53 | 261 |
| `1 million years/s, volcanic ages` | 378.7 | 415.3 | 478.9 | 1.26× | 3,786.7 (−3,307.8) | 106.6 → 119.7 | 1.58 | 271 |
| `1 month/s, comets` | 373.4 | 417.6 | 491.8 | 1.32× | 3,734.2 (−3,242.4) | 105.0 → 126.5 | 1.56 | 270 |

#### Part 2 (4 of 12 segments met ≥10×; 8 fell short)

| Segment | Base FPS | R1 FPS | R2 FPS | R2 Speedup | 10× Target (Status) | 1% Low (Base → R2) | R2 GPU (ms) | R2 Draw Calls |
|---|---:|---:|---:|---:|---|---:|---:|---:|
| `Part 2, 1 season/s, homeland` | 20.0 | 43.2 | 168.6 | 8.45× | 199.7 (−31.0) | 8.3 → 51.0 | 4.98 | 886 |
| `Part 2, 1 year/s, homeland` | 17.0 | 39.5 | 160.4 | 9.43× | 170.1 (−9.7) | 5.3 → 40.5 | 5.02 | 925 |
| `Part 2, 3 years/s, homeland` | 12.5 | 24.8 | 82.5 | 6.60× | 125.0 (−42.4) | 4.6 → 26.1 | 8.98 | 979 |
| `Part 2, 10 years/s, homeland` | 10.4 | 25.7 | 80.3 | 7.74× | 103.7 (−23.4) | 3.1 → 30.1 | 8.72 | 923 |
| `Part 2, 30 years/s, homeland` | 15.1 | 38.8 | 81.8 | 5.43× | 150.7 (−68.9) | 2.3 → 27.5 | 8.62 | 998 |
| `Part 2, 30 years/s, planet view` | 19.3 | 134.3 | 148.1 | 7.69× | 192.7 (−44.6) | 0.2 → 42.2 | 4.72 | 575 |
| `Part 2, 1 year/s, rain armed` | 16.8 | 39.9 | 125.2 | 7.47× | 167.5 (−42.3) | 0.4 → 37.4 | 6.43 | 1,085 |
| `Part 2, 1 year/s, river tool armed` | 21.5 | 38.5 | 146.7 | 6.82× | 215.2 (−68.5) | 3.5 → 42.8 | 5.47 | 971 |
| `Part 2, 1 year/s, close-up` | 11.1 | 42.5 | 139.4 | **12.50×** | 111.5 (**Met**) | 2.9 → 39.5 | 5.87 | 941 |
| `Part 2, 1 year/s, regional` | 4.5 | 22.0 | 161.9 | **36.35×** | 44.5 (**Met**) | 1.9 → 45.4 | 4.95 | 958 |
| `Part 2, 1 year/s, zoom from orbit to the land and back` | 1.9 | 53.5 | 204.9 | **106.89×** | 19.2 (**Met**) | 0.2 → 44.6 | 3.92 | 749 |
| `Part 2, 1 year/s, planetwide flight` | 7.1 | 65.1 | 183.9 | **25.87×** | 71.1 (**Met**) | 0.2 → 44.9 | 4.38 | 899 |

### Native C++ Benchmarks (0 of 7 met 10×)

Measured via `sim/tests/sim/performance_test.cpp` and `sim/tests/sim/save_cost_test.cpp` (`--no-skip` on `build/planetwide_seed1_y1300.societas`, 2,200 groups / ~7.5M people, 40 simulated years):

| Benchmark | Baseline | Round 1 | Round 2 | R2 Speedup |
|---|---:|---:|---:|---:|
| Planet `create` (level 8 / 6) | 3,334.43 ms | 1,870.95 ms | 1,891.49 ms | 1.76× |
| Speed `1 / 3 / 5` climate tick | 15.21 / 15.40 / 16.85 ms | 5.91 / 6.49 / 8.14 ms | 5.98 / 6.14 / 7.03 ms | 2.40×–2.54× |
| `downscale` (655K cells, 4 threads) | 11.73 ms | 11.49 ms | 11.32 ms | 1.04× |
| `1 My/s` tick / snapshot | 30.98 / 12.78 ms | 20.25 / 9.94 ms | 14.55 / 9.78 ms | 2.13× / 1.31× |
| Part 2 `30 yr/s` tick / snap (25 places) | 3.11 / 4.56 ms | 36.20 / 5.87 ms | 3.11 / 6.84 ms | 1.00× / 0.67× |
| Part 2 `1 yr/s` tick / snap | 0.50 / 11.87 ms | 1.68 / 9.06 ms | 0.47 / 9.14 ms | 1.06× / 1.30× |
| `save_cost_test` paused snap (median) | 9.75 ms | 5.81 ms | 4.44 ms | 2.20× |
| `save_cost_test` 40 sim years | 9.1 s (227 ms/yr) | 9.8 s | 7.9 s (198 ms/yr) | 1.15× |

## Changes Completed in Rounds 1 and 2

- **Simulation & Snapshot Caching** ([climate.cpp](../../sim/core/src/climate/climate.cpp), [sim_runner.cpp](../../sim/core/src/sim/sim_runner.cpp), [economy.cpp](../../sim/core/src/sim/economy.cpp), [society.cpp](../../sim/core/src/sim/society.cpp), [simulation.cpp](../../sim/core/src/sim/simulation.cpp), [half.h](../../sim/core/include/societas/util/half.h)): added `society_serial`, derived-data keys, texture keys, `history` / `ground_sights` / `sky` caches, and `texture_e_build_key` (keeping `texture_e_key == 0` when aerosols/steam are active as required by `sim/tests/sim/events_test.cpp:73`); parallelized and restructured climate stepping and downscaling (`CoarseFullCell` packing, lookup tables); accelerated trade pathfinding and river links with bounded Dijkstra search.
- **Native Bindings** ([sim_core.cpp](../../sim/bindings/sim_core.cpp), [sim_places_view.cpp](../../sim/bindings/sim_places_view.cpp), [sim_trade.cpp](../../sim/bindings/sim_trade.cpp)): moved hot GDScript view loops into C++ (`build_map_glyphs`, `get_label_candidates`, `sync_farm_layout`, `sync_land_sites`, `build_territory_meshes`, `build_trade_line_arrays`, `step_trade_traffic`, `step_town_activity`, `get_frame_state`, and batched MultiMesh uploads/diffs).
- **GDScript Views & Shaders** ([society_view.gd](../../game/scripts/society_view.gd), [trade_view.gd](../../game/scripts/trade_view.gd), [map_glyphs.gd](../../game/scripts/map_glyphs.gd), [settlement_labels.gd](../../game/scripts/settlement_labels.gd), [region_view.gd](../../game/scripts/region_view.gd), [globe.gd](../../game/scripts/globe.gd), [scenery_view.gd](../../game/scripts/scenery_view.gd), [main.gd](../../game/scripts/main.gd), [part2_hud.gd](../../game/scripts/ui/part2_hud.gd), [graphics_quality.gd](../../game/scripts/graphics_quality.gd), [clouds.gdshader](../../game/assets/shaders/clouds.gdshader), [farmland.gdshaderinc](../../game/assets/shaders/farmland.gdshaderinc), [planet_surface.gdshaderinc](../../game/assets/shaders/planet_surface.gdshaderinc), [river_water.gdshaderinc](../../game/assets/shaders/river_water.gdshaderinc), [scenery.gdshader](../../game/assets/shaders/scenery.gdshader)): removed worker-thread `ArrayMesh` creation in `trade_view.gd` and `map_glyphs.gd`, cached texture uploads and HUD queries, reduced region tile churn, and replaced expensive 3D value noise with 2D texture sampling in terrain/cloud/water shaders.
- **Intermediate Round 1 Regressions Fixed in Round 2:**
  1. `game/scripts/map_glyphs.gd`: `_task_meta.clear()` mutated the in-flight worker's dictionary, dropping map glyphs; fixed by assigning a fresh `{}` dictionary.
  2. `sim/core/src/sim/economy.cpp`: `append_river_links` regressed Part 2 `30 yr/s` simulation ticks from `3.11 ms` to `36.20 ms` in Round 1; restored to `3.11 ms` in Round 2 via lazy `days_cache_` and `kLinkReach`-bounded multi-source Dijkstra with a `cell` tie-breaker.
- **Verification Passed on Round 2 State:** SCons main + test builds (`0` warnings), `build\sim_tests.exe` (`446/446` tests, `3,096,246` assertions), `.\tools\smoke-test.ps1 -NoBuild` (`smoke_test.gd` + `flow_test.gd`), `--world-close-shots` (`WORLD_CLOSE PASS` visual parity vs `build/opt_visual_before/world_close`), the 23-segment Godot benchmark (`build/opt_r2_full.json`), and native perf + `save_cost_test` runs.

## Round 3 Targets (Landed in #114) and Small Remainder

Profiling of `build/opt_r2_full.json` and code inspection identified six concrete opportunities for Round 3, ordered by expected impact on the remaining 8 Part 2 segments and C++ benchmarks. Almost all landed in `#114` (`fcf70c1f`); each item notes its current status.

### 1. Decouple `passages` from `RiverCoursesCache` to Eliminate the Seasonal ~8.5 ms Main-Thread Stall and GPU Downclocking

**Status (post-#114):** Landed in `#114` (`sim_trade.cpp`, `trade_view.gd`).

- **Locations:** [sim_internal.h](../../sim/bindings/sim_internal.h#L292-L325) (`RiverCoursesCache`), [sim_trade.cpp](../../sim/bindings/sim_trade.cpp#L1246-L1289) (`SimCore::update_river_passages`, `SimCore::sync_river_passages_from_snapshot`), [trade_view.gd](../../game/scripts/trade_view.gd#L402) (`_check_river_passage`, checked before `if not close:` on line 426), [society_view.gd](../../game/scripts/society_view.gd#L567) (`river_passage_key`).
- **Evidence in `opt_r2_full.json`:** `society_view` main-thread callback cost scales directly with simulation speed even in planet view:
  - `1 season/s, homeland`: `avg = 0.84 ms` (`p50 = 5.45 ms`, `gpu = 4.98 ms`)
  - `1 year/s, homeland`: `avg = 2.83 ms` (`p50 = 5.50 ms`, `gpu = 5.02 ms`)
  - `3 years/s, homeland`: `avg = 8.08 ms`, `max = 29.7 ms` (`p50 = 9.91 ms`, `gpu = 8.98 ms`)
  - `10 years/s, homeland`: `avg = 9.63 ms`, `max = 21.0 ms` (`p50 = 9.82 ms`, `gpu = 8.72 ms`)
  - `30 years/s, homeland`: `avg = 9.43 ms`, `max = 20.2 ms` (`p50 = 9.72 ms`, `gpu = 8.62 ms`)
  - `30 years/s, planet view`: `avg = 8.59 ms`, `max = 21.3 ms` (`148.1 fps` vs `192.7` target)
- **Root Cause:** Whenever `river_passage_key` changes (every sim season: 4 Hz at `1 yr/s`, 12 Hz at `3 yr/s`, 15 Hz at `10/30 yr/s`), `TradeView._check_river_passage()` calls `sync_river_passages_from_snapshot()` → `update_river_passages()`, even in planet view (`_check_river_passage()` runs at line 402 before `if not close:` returns at line 426). `update_river_passages()` runs `std::make_shared<RiverCoursesCache>(*river_courses_)`, deep-copying and freeing ~7,700 `CourseEdge` structs (each owning a heap-allocated `std::vector<Vector3> points`) plus a 7,700-entry `std::unordered_map<EdgeKey, size_t>` (`by_endpoints`) on the main thread just to update ~7,700 `uint8_t` passage bytes. At 12–15 Hz, those 9–20 ms main-thread stalls allow the RX 9070 XT to drop boost clocks, nearly doubling `gpu_ms` (`5.0 → 8.98 ms`) across every frame in `3 / 10 / 30 yr/s`.
- **Fix:** Split `passage` bytes out of `RiverCoursesCache::edges` into a separate `std::shared_ptr<const std::vector<uint8_t>>` (~7.7 KB single contiguous copy, `< 0.02 ms`), leaving `edges` geometry and `by_endpoints` immutable and shared across updates. Also skip `_check_river_passage()` in `trade_view.gd` while `not close`, deferring via `_passage_key` until entering close view.
- **Expected Impact:** Directly targets `3 / 10 / 30 yr/s homeland` (`80–82 fps`) and `30 yr/s planet view` (`148 fps`), removing the periodic stall and GPU clock drop.

### 2. Remove Worker-Thread `ArrayMesh` Vulkan Stall and Invalidation Churn in `PlacesView`

**Status (post-#114):** Landed in `#114` (`places_view.gd`).

- **Locations:** [places_view.gd](../../game/scripts/places_view.gd#L767-L799) (`_work`), [places_view.gd](../../game/scripts/places_view.gd#L928-L943) (`_build_batch`), [places_view.gd](../../game/scripts/places_view.gd#L2624-L2649) (`_assign_bands`), [scenery_view.gd](../../game/scripts/scenery_view.gd#L402-L408).
- **Evidence in `opt_r2_full.json`:** `places_work` averages `0.90–1.20 ms` (`max 9.3 ms`) across 76–144 calls per segment, `places_upload` runs on 65–83% of all homeland frames (`1,530–1,542` / `2,245–2,361` frames at `1 season/s` and `1 yr/s`; `935–953` / `1,124–1,155` frames at `3–30 yr/s`), and `scenery_rebuild` runs on `1,666 / 1,951` frames in close-up.
- **Root Causes:**
  1. `places_view.gd:940-942` creates `ArrayMesh.new()` and calls `rmesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, road_arrays)` inside `_build_batch()` on `WorkerThreadPool`, locking Vulkan `RenderingServer` (same stall fixed in `trade_view.gd` and `map_glyphs.gd` in Round 2).
  2. `places_view.gd:783` unconditionally increments `clearance_serial += 1` on every `_work()` publish even when `_solid_dirty` was false, causing `scenery_view.gd:402-408` to invalidate all ~500 tiles (`_rb.clear()`, `_dirty = true`, `_fdirty = true`) and rerun `scenery_filter_clearances` on the main thread.
  3. `places_view.gd:793` calls `_assign_bands(true)` on every publish, which unconditionally sets `_initial_upload = true` (`UPLOAD_US_INIT = 1500 us`, `max_items = 999`) and enqueues all ~150+ MultiMesh keys into `_pending` even when a key's chunk list did not change.
- **Fix:** Pass raw `road_arrays` in `_published["roads_arrays"]` and construct `_far_roads` `ArrayMesh` on the main thread inside `_work()`; only bump `clearance_serial` when solids actually changed; only set `_initial_upload = true` when populating from an empty `_chunks`; compare chunk-ID signatures in `_assign_bands` before pushing keys onto `_pending`.

### 3. Throttle Per-Frame MultiMesh Animation Re-Uploads and Trim GDScript Frame Overhead

**Status (post-#114):** Landed in `#114` (`trade_view.gd`, `town_activity_view.gd`, `society_view.gd`, `globe.gd`, `scenery_view.gd`), plus the remaining `_war_badges + _drift + _deposit_badges + _pass_badges` per-hover allocation fixed in `society_view.gd` on branch `t3/review-pr-open-items`.

- **Locations & Measured Cost (`opt_r2_full.json`):**
  - [trade_view.gd](../../game/scripts/trade_view.gd#L538) (`_move` → `trade_frame = 0.46–0.95 ms/frame`, 11 MultiMeshes uploaded every frame at 125–169 FPS)
  - [town_activity_view.gd](../../game/scripts/town_activity_view.gd#L176) (`_update` → `town_activity = 0.26 ms/frame` in close-up, 10 MultiMeshes uploaded every frame)
  - [society_view.gd](../../game/scripts/society_view.gd#L1375) (`_sync_marks`), [society_view.gd](../../game/scripts/society_view.gd#L1764) (`_move_traffic`), [society_view.gd](../../game/scripts/society_view.gd#L2369) (`_place_labels`), contributing to `society_frame = 0.30–0.48 ms/frame`
  - [globe.gd](../../game/scripts/globe.gd#L988) (`set_marks`)
  - [scenery_view.gd](../../game/scripts/scenery_view.gd#L70-L73) (`RESCAN_S = 0.25`, `REBUILD_S = 0.23`)
- **Fix:**
  - When `drive < 0.0` (preserving deterministic fixed-step captures when `drive >= 0.0`), throttle `TradeView._move`, `TownActivityView._update`, and `SocietyView._move_traffic` GPU buffer updates to ~30 Hz (`33 ms`) while running unless serial/camera thresholds trigger an immediate flush.
  - Add a zero-allocation early return in `globe.gd:set_marks` when `marks.is_empty()` and nothing was previously sent; avoid per-frame temporary array concatenation (`_war_badges + _drift + _deposit_badges`) and redundant `get_combined_minimum_size()` writes in `_place_labels`.
  - Raise `scenery_view.gd` `RESCAN_S` / `REBUILD_S` modestly (e.g. `0.25 / 0.23 → 0.35 / 0.35 s`) to cut background tile rebuild frequency.

### 4. GPU Shadow Culling, Altitude-Gated Micro-Shadows and SSAO, and Part 1 Tile/Upload Tuning

**Status (post-#114):** Mostly landed in `#114` (`main.gd`, `globe.gd`, `places_view.gd`); remaining: `globe.gd` `fresh_c` bypass during Part 1 sculpting drags and `sim_core.cpp` 40-tile smooth slicing.

- **Locations:** [globe.gd](../../game/scripts/globe.gd#L331) (`land.cast_shadow = ON`), [globe.gd](../../game/scripts/globe.gd#L467-L468) (`ad_due`), [main.gd](../../game/scripts/main.gd#L1869-L1917) (`orbit_shadow_fade`, `want_ssao`), [places_view.gd](../../game/scripts/places_view.gd#L2768-L2771) (`LOD0` shadow casting), [sim_core.cpp](../../sim/bindings/sim_core.cpp#L4365-L4390) (`get_smooth_tiles` / `get_cloud_tiles`).
- **Evidence & Fixes:**
  - **Globe tile shadows:** All 40 globe tiles cast shadows without distance culling, even at orbit altitudes up to `0.65` or when `RegionView` already covers near terrain shadows. Distance-cull globe tile shadows, disable them when `altitude >= 0.42` or covered by `RegionView`, and tighten `orbit_shadow_fade` from `0.48..0.65` to `0.30..0.44` (where directional shadow relief is sub-pixel compared to hillshade).
  - **`LOD0` building/tree shadows at homeland altitude (`main.gd` / `places_view.gd`):** On `High`, `LOD0` buildings and trees cast shadows (`places_view.gd:2769-2771`) across homeland and regional views (`886–1,085` draw calls, `gpu = 4.95–6.43 ms`) even though building shadows are sub-pixel at homeland distances. Gating `LOD0` building/tree `cast_shadow` to close-up altitude (`altitude < 0.035`) drops dozens of shadow-pass draws in `homeland`, `rain armed`, and `river tool armed` while keeping full close-up shadows.
  - **High-altitude SSAO:** `main.gd:1915` keeps `ssao_enabled` up to `altitude < 0.16` (~1,000 km). Tightening `want_ssao` to `altitude < 0.055` keeps close-up and low-homeland AO while saving ~0.8–1.2 ms GPU at higher altitudes.
  - **Part 1 sculpting uploads & draw calls:** In `globe.gd:468`, `fresh_c` bypasses `ad_interval` during sculpting drags so `data_d` (clouds/currents/ice season, 5.2 MB) re-uploads at ~25 Hz (`textures avg = 3.07 ms`, `n = 352`). Throttling `data_d` to `200 ms` during drags (matching `data_b`, unless paused or viewing currents/ice) and merging Part 1 / orbit smooth tiles (`40` → `20`) and cloud tiles (`20` → `12`) when `not _region_cut` trims Part 1 draw calls (`258–271`) and texture overhead.

### 5. Hoist Per-Instance Texture Fetches Out of `scenery.gdshader` Fragment Stage

**Status (post-#114):** Landed in `#114` (`scenery.gdshader`).

- **Locations:** [scenery.gdshader](../../game/assets/shaders/scenery.gdshader#L43-L73) (`in_painted_field`), [scenery.gdshader](../../game/assets/shaders/scenery.gdshader#L218-L232) (`people_look` fetches), [scenery.gdshader](../../game/assets/shaders/scenery.gdshader#L317-L325) (`fetch_h`), [scenery.gdshader](../../game/assets/shaders/scenery.gdshader#L397-L413) (`season_ice`), [scenery_assets.gd](../../game/scripts/scenery_assets.gd).
- **Fixes:**
  - `cell` and `v_up` are per-instance constants: hoist `season_ice(fetch_a(cell).a, fetch_d(cell).a, v_up)` (line 398) and the `kind == 3` `fetch_h(cell).a` weathering mark lookup (line 318) from `fragment()` into `vertex()` as `varying flat` values, eliminating two to three 5.2 MB `texelFetch`es per fragment across every tree, building, rock, and ground-cover pixel.
  - In `vertex()` (lines 218–229), inspect `v_slot` before fetching `people_look` so each vertex reads only its matching row instead of all 4 rows (`v_wall`, `v_roof_c`, `v_trim`, `v_accent`), removing 3 texture reads per vertex and freeing 3 `vec3` varyings.
  - Replace the 4× 3D `value_noise` calls (32 hashes per vertex) in `in_painted_field` (lines 63–69) with 2D `terrain_noise_tex` sampling (binding `terrain_noise_tex` on the `kind == 0` plant material).

### 6. Native C++ Simulation, Snapshot, and Climate Speedups

**Status (post-#114):** Partially landed in `#114` (`climate.cpp` `steam_from_sea` guard + `thread_local CoarseFullCell`, `sim_runner.cpp` sparse `texture_g/h_cells`); late-game society step pace remains tracked in [simulation-pace.md](simulation-pace.md) and [ROADMAP.md](../../ROADMAP.md).

- **Paused / Small-World Snapshot Cost ([sim_runner.cpp](../../sim/core/src/sim/sim_runner.cpp#L42-L260)):** Profile what remains in `4.44 ms` paused snapshots on `planetwide_seed1_y1300.societas` (`save_cost_test`) and why small-world Part 2 `30 yr/s` snapshots rose from `4.56 ms` to `6.84 ms` (check per-snapshot vector copies in `build_snapshot` such as `plates`, `milestones`/`film`/`seeds`, `rivers`/`crossings` when `derived_key` invalidates, and climate summary scans).
- **Climate Downscale & Spin-Up ([climate.cpp](../../sim/core/src/climate/climate.cpp#L1515-L1640)):** `downscale` (655K cells, 4 threads) still takes `11.32 ms`: guard `steam_from_sea(t)` `std::exp` below its temperature threshold, reuse the `40,962`-element `CoarseFullCell` scratch buffer instead of heap-allocating every call, and evaluate float precision where safe; profile `spin_up` / `step_temperature` / `step_moisture` for deterministic speedups in `create` (`1,891 ms`) and `1 My/s` (`14.55 ms`).
- **Late-Game Society Step ([society.cpp](../../sim/core/src/sim/society.cpp#L3010-L3250), [economy.cpp](../../sim/core/src/sim/economy.cpp)):** Profile `198 ms/yr` (`7.9 s` / 40 yr) on `planetwide_seed1_y1300.societas` (`step_season` group loop, `best_land`, `send_pioneers`, `send_voyagers`, trade route evaluation) for deterministic algorithmic improvements.

## Constraints and Pitfalls When Resuming

- **Core Isolation:** Code under `sim/core` must never include `godot_cpp`, `sim_internal`, or `sim_core.h`.
- **Camera Access Rule:** `game/scripts/*.gd` outside `camera_rig.gd` must not access `.global_position`, `.get_frustum(`, `.unproject_position(`, `.is_position_behind(`, or `.get_camera_transform(` (`motion_capture.gd` has a pre-existing `InputEventMouse* ev.global_position`).
- **Snapshot & Threading Contracts:**
  - `sim/tests/sim/events_test.cpp:73` expects `snap->texture_e_key == 0` when aerosols or steam are active; keep `texture_e_build_key` separate for internal snapshot caching.
  - Do not replace `Snapshot::society` with a `shared_ptr` (breaks >30 tests relying on value isolation), do not parallelize `SocietyWorld::season_weather()` lazy caches directly, and never construct `ArrayMesh` on `WorkerThreadPool`.
- **Tooling Rules:** Pass absolute paths to `--world-close-shots` and `--save` when invoking Godot with `--path game`; run builds, tests, captures, and benchmarks strictly sequentially (`smoke-test.ps1` takes ~8–9 min because of `flow_test.gd`).

## Reproduction and Verification Commands

Run sequentially from the repository root in Windows PowerShell 5.1:

```powershell
# 1. Build GDExtension and native tests (with MinGW + SCons on PATH via tools/common.ps1)
. .\tools\common.ps1
Invoke-SCons
Invoke-SCons -Arguments @("tests")

# 2. Native unit suite + perf / save diagnostics
.\build\sim_tests.exe
.\build\sim_tests.exe -tc="layer timings*"
$env:SOCIETAS_LOAD = (Resolve-Path build\planetwide_seed1_y1300.societas).Path
$env:SOCIETAS_YEARS = "40"; $env:SOCIETAS_SNAPSHOTS = "20"
.\build\sim_tests.exe -tc="cost of a saved world*" --no-skip

# 3. Godot smoke + flow tests
.\tools\smoke-test.ps1 -NoBuild

# 4. Visual parity close-up captures (absolute paths required)
$godot = Get-GodotPath -Windowed
$shots = Join-Path (Get-RepoRoot) "build\opt_visual_r3\world_close"
$save  = Join-Path (Get-RepoRoot) "build\planetwide_seed1_y1300.societas"
& $godot --path game -- --world-close-shots=$shots --save=$save

# 5. Full 23-segment Godot benchmark
.\tools\benchmark.ps1 -Out build/opt_r3_full.json -NoBuild -Windowed -Profile
```
