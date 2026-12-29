# Terrain performance after A world that reads

This sprint recovers rendering, chart-construction, tectonic-update and first-display speed after PR #133 (`3954ba09b07145bffca38a9efbc639f36daac014`, [A world that reads](a-world-that-reads.md)) without altering terrain visuals, geological generation, erosion detail, coastlines, water, saves, UI or simulation outcomes.

**Summary of results against post-PR-#133 `3954ba09`:**

- **Warm GPU rendering (2560 × 1440, RX 9070 XT):** High orbit improved from **5.50 → 4.24 ms** median (−23%), polar ice **7.48 → 4.91 ms** (−34%), mixed coast **6.78 → 5.97 ms** (−12%), High zoom round-trip **4.73 → 3.87 ms** (mean GPU **6.04 → 4.98 ms**), Medium orbit **5.53 → 4.26 ms**, Low orbit **3.50 → 2.89 ms**. Full-screen land close-up (**12.68 → 12.64 ms**) and near-ground (**14.77 → 14.77 ms**) remain GPU-bound by close relief shading.
- **CPU chart construction (bit-identical across all 5 saved worlds):** Single-threaded `DrawnLand::broad` time fell from baseline through Round 1 (**3,661 ms**) to Round 2 (**2,520 ms**, −31% over Round 1). On 4 cores (`A4` vs `B4`, cleanest pair), full 6-face `base1` chart rebuilds dropped **2,313 → 1,399 ms** (−40%); 4-core skipped formation dropped **19.26 → 14.73 s** (−23%, chart portion **6.54 → 3.79 s**).
- **First-display main-thread handover:** Preparing the static worn-land and paint-noise images on the chart worker cut main-thread first-upload submission from **102–193 ms** down to **14–23 ms** (on quiet tours `Bops` 22.8 ms, `Bedit` 20.7 ms; 0.97–3.10 ms headless).
- **Live tectonic plate movement (10 Myr run, `Aops` vs `Bops`):** Total step wall time fell **32.35 → 25.89 s** (−20%), sea-level-changed full chart rebuilds dropped **765.6 → 500.5 ms** median (max **1,231.0 → 915.8 ms**, −35%), sea-level-unchanged partial rebuilds dropped **98.8 → 66.4 ms** median (−33%), frames over 33 ms fell **8 → 1**, and longest region stream step fell **24.6 → 16.6 ms**.
- **Unresolved / unchanged:** Full-land close-up and near-ground GPU shading (~12.6 / 14.8 ms) and the roughly +225 MB VRAM cost introduced by PR #133's 6 × 1024² chart and sheets remain unchanged.

[Descent film](terrain-recovery/descent.mp4) · [High](terrain-recovery/terrain.jpg) · [Mixed coast](terrain-recovery/ocean.jpg) · [Medium and Low](terrain-recovery/presets.jpg) · [Edits and plates](terrain-recovery/edits.jpg) · [Measurements](terrain-recovery/measurements.json)

## Profiled bottlenecks

The reference is `3954ba09b07145bffca38a9efbc639f36daac014`, the merge of [A world that reads](a-world-that-reads.md). Earlier comparisons in #133 crossed different worlds; all measurements here use matched saves, camera paths, settings and hardware relative to `3954ba09`.

- **GPU:** On High settled views, the main viewport spent 12.33 ms on GPU close up against 0.61 ms of CPU render time. In a diagnostic copy, temporarily disabling the chart moved median GPU time from 5.21 to 2.47 ms in orbit, 7.24 to 4.76 ms regionally, 12.25 to 6.04 ms close up and 14.31 to 6.18 ms at ground level. A second diagnostic bypassed shape noise or joined paint noise in turn; shape noise in `terrain_relief()` dominated at close range.
- **CPU (chart construction):** Two Windows stack samples of the reference chart loop (5,147 and 6,885 samples across the six 1024² faces in 8 × 8 blocks, excluding image packing and upload) put 92% inclusive time in `DrawnLand::shores`, 35–38% in `GradientNoise::fbm`, 36–37% in `blend_cells` / cell lookup, and 29% in `HexGrid::cell_at`. After Round 1 (`3,660.7 ms` single-threaded on `base1`), a follow-up sampling profile showed remaining hot spots in `GradientNoise::fbm` (2- and 4-octave scalar loops), repeated `HexGrid::cell_at_unit` walks (`4.8%`), per-texel `std::tan` in `cube_face_dir` (`4.8%`), MinGW `thread_local` lookup overhead inside `known_cells()` / `stepped()`, and redundant `strayed()` / `shaped_at()` / `rise_m` work when building the chart.
- **First display:** On the initial reference tour (`A1`), creating the two `Texture2DArray`s took 4 ms of a 121 ms main-thread upload; preparing and binding `worn_land_image()` took 73 ms, with the remainder in `SimCore.paint_noise_slices()` and `ImageTexture3D` creation. Later chart updates already reuse arrays (`update_layer`), though any single dirty block still uploads its full 1024² layer.
- **Streaming and plate movement:** Settled High views had zero tile builds or queued tiles. The 12-second High zoom round trip built 101–102 tiles (peak queue 8, longest stream step 7.8 ms). During 10 Myr of active plate movement (`Aops`), the chart rebuilt 71 times (426 face layers uploaded): 23 sea-level changes forced full 6-face rebuilds (median 765.6 ms, max 1,231.0 ms) and 47 sea-level-unchanged updates rebuilt partial faces (median 98.8 ms).

## Changes and optimization rounds

Per [sprint limits](README.md), each optimization goal is bounded to three rounds across handoffs.

### Shaders (3/3 rounds — limit reached)

1. **Round 1 (discarded):** Evaluating height-only noise in two planes (`scalar1` / `scalarWarm`) produced 5.50 ms orbit and 12.69 ms close up warm — no measurable gain. Kept out of the branch.
2. **Round 2 (discarded):** Looking up noise gradients from an 80³ floating-point 3D LUT with analytic fallback (`lookupCold` / `lookupWarm`) regressed to 8.55 ms orbit and 19.55 ms close up while adding 7.8 MiB VRAM. Kept out of the branch.
3. **Round 3 (kept):**
   - [`globe_body.gdshaderinc`](../../game/assets/shaders/globe_body.gdshaderinc): Skip `evaluate_true_colour_surface`, `regional_colour` and `orbit_look` when `drawn == 1.0` (opaque chart land fully replaces the underlying ocean surface; fractional shore pixels keep both).
   - [`region_body.gdshaderinc`](../../game/assets/shaders/region_body.gdshaderinc) & [`terrain_relief.gdshaderinc`](../../game/assets/shaders/terrain_relief.gdshaderinc): Pass `tile_land` into `terrain_relief()`. For open sea beyond the shore fade and pixel footprint (`tile_land == 0.0 && g.g >= max(58.0, 0.5 * r.px_km) && g.r == 0.0 && dot(slope, slope) == 0.0`), return immediately while keeping full seabed detail. Guard mesa noise behind `if (inland > 0.0 && h > 70.0 && lean > 5.0 && lean < 32.0)`.

Full-land close-up pixels still execute the full relief function, so no further shader rounds were attempted.

### CPU chart construction and first-display handover (2/3 rounds — stopped after bit-exact ~40% win)

1. **Round 1 (kept):**
   - [`hex_grid.h`](../../sim/core/include/societas/grid/hex_grid.h) & [`hex_grid.cpp`](../../sim/core/src/grid/hex_grid.cpp): Added `HexGrid::cell_near()` greedy Delaunay walk starting from the preceding sample's cell (up to 3 steps; falls back to canonical `cell_at_unit()` on missing/distant hints or equal dot products). Verified against `cell_at()` across 36,000+ samples including edge/corner ties ([`hex_grid_test.cpp`](../../sim/tests/grid/hex_grid_test.cpp)).
   - [`region.cpp`](../../sim/core/src/sim/region.cpp): Skip unused dry-land derivative (`d_w`, `d_dry`, `d_height`, `slope`) accumulation in `DrawnLand::shores()` when building the chart (the shader derives slope from chart heights; ground, water and simulation queries keep full derivatives).
   - [`globe.gd`](../../game/scripts/globe.gd): Prepare `sim.worn_land_image()` and `SimCore.paint_noise_slices()` on the existing `_marks_task` chart worker beside the first `relief_chart()`, keeping only Godot texture creation and binding on the main thread. This moves CPU preparation off the main thread (and can slightly lengthen first worker completion).
2. **Round 2 (kept):**
   - [`noise.h`](../../sim/core/include/societas/util/noise.h) & [`noise.cpp`](../../sim/core/src/util/noise.cpp): Added pre-masked `perm15_` table and an SSE2 2-octave evaluator (`at2_sse()`, `#if defined(__SSE2__)`, scalar fallback otherwise) inside `GradientNoise::fbm()`, preserving exact IEEE-754 float64 accumulation order.
   - [`hex_grid.h`](../../sim/core/include/societas/grid/hex_grid.h), [`coast.h`](../../sim/core/include/societas/sim/coast.h) & [`coast.cpp`](../../sim/core/src/sim/coast.cpp): Added inline `cell_near_unit()`, threaded the previous cell hint into both `blend_cells()` and `shore_cells()`, and skipped unused `length()` when `need_off == false`.
   - [`region.h`](../../sim/core/include/societas/sim/region.h) & [`region.cpp`](../../sim/core/src/sim/region.cpp): Added `DrawnLand::BroadCursor` resolved once per worker thread via `broad_cursor()` (eliminating 6.3M MinGW `thread_local` calls per chart); skipped chart-unused `rise_m`, `lake_share` and `fill_m` in `shores()`; skipped `strayed()` / `shaped_at()` in `broad()` when `!fine_`. Kept `normalize(dir)` in `broad()` because skipping the second normalization shifted `CellBlend::weights` by 1 ULP and flipped `dry_share < 1.0` on 1,512 inland texels.
   - [`sim_shaping.cpp`](../../sim/bindings/sim_shaping.cpp): Precomputed the 1,024-entry `tan_uv` table once per `relief_chart()` call (eliminating 12.6M `std::tan` calls per full chart), passed per-worker `BroadCursor`, and replaced `std::lround` with `+ 0.5` truncation for non-negative `[0, 255]` water channels.

Single-threaded `DrawnLand::broad` time on `base1` dropped from **3,660.7 ms** (Round 1) to **2,519.6 ms** (Round 2, −31.2%); `HexGrid::cell_at_unit` fell from 4.8% to 0.1% and `cube_face_dir` / `std::tan` from 4.8% to 0.0%. Every chart SHA-256 across all five saved worlds (`base1`, `B_sculpt`, `E_water`, `C_plates`, `playtest`) matches `3954ba09` bit-for-bit.

## Warm rendering

Milliseconds per frame, p50 / p95 / p99 (lower order statistic), all recorded frames, 2560 × 1440, RX 9070 XT, vsync disabled. Full columns (counts, means, maxima, CPU/GPU means, VRAM, queues, tile builds, >33 ms frames, pipeline changes, region stream time) are in [measurements.json](terrain-recovery/measurements.json). CPU render time and GPU time overlap and do not sum to frame time.

### Forward pair (`Awide` vs `Bwide`)

| Camera | Reference (`Awide`) | Candidate (`Bwide`) | Mean GPU (ms) |
|---|---:|---:|---:|
| High orbit | 5.50 / 6.00 / 6.43 | 4.24 / 4.60 / 4.87 | 5.27 → 4.02 |
| High polar | 7.48 / 7.92 / 8.21 | 4.91 / 5.31 / 5.52 | 7.24 → 4.70 |
| High mixed coast | 6.78 / 7.27 / 7.62 | 5.97 / 6.47 / 6.72 | 6.53 → 5.76 |
| High regional land | 7.55 / 8.13 / 8.61 | 7.60 / 8.20 / 8.48 | 7.31 → 7.31 |
| High close | 12.68 / 13.55 / 13.77 | 12.64 / 13.43 / 13.62 | 12.33 → 12.31 |
| High ground | 14.77 / 15.82 / 16.24 | 14.77 / 15.90 / 17.11 | 14.39 → 14.44 |
| High round trip | 4.73 / 14.39 / 22.06 | 3.87 / 13.69 / 20.37 | 6.04 → 4.98 |
| Medium orbit | 5.53 / 5.84 / 6.10 | 4.26 / 4.76 / 5.20 | 5.30 → 4.07 |
| Medium close | 12.62 / 13.40 / 13.80 | 12.58 / 13.56 / 14.74 | 12.24 → 12.24 |
| Medium round trip | 4.74 / 14.17 / 20.77 | 3.93 / 13.45 / 18.91 | 6.03 → 4.94 |
| Low orbit | 3.50 / 3.94 / 4.19 | 2.89 / 3.50 / 3.97 | 3.09 → 2.48 |
| Low close | 4.95 / 5.82 / 6.32 | 4.97 / 6.01 / 7.09 | 4.71 → 4.72 |
| Low round trip | 3.25 / 8.06 / 12.97 | 2.70 / 8.22 / 12.08 | 3.49 → 2.95 |

### Reverse-order confirmation (`Bhigh`/`Ahigh` and `Blower`/`Alower`)

| Camera | Reference (`Ahigh`/`Alower`) | Candidate (`Bhigh`/`Blower`) | Mean GPU (ms) |
|---|---:|---:|---:|
| High orbit | 5.50 / 6.10 / 6.48 | 4.25 / 5.24 / 6.20 | 5.27 → 4.09 |
| High polar | 7.49 / 8.06 / 8.45 | 4.87 / 4.99 / 5.10 | 7.25 → 4.68 |
| High mixed coast | 6.81 / 7.41 / 7.67 | 5.95 / 6.42 / 6.65 | 6.54 → 5.72 |
| High close | 12.69 / 13.58 / 14.05 | 12.66 / 13.57 / 13.90 | 12.36 → 12.28 |
| High ground | 14.88 / 15.77 / 16.11 | 14.68 / 15.38 / 15.70 | 14.40 → 14.30 |
| High round trip | 4.79 / 14.28 / 22.39 | 3.85 / 13.56 / 19.60 | 6.06 → 4.95 |
| Medium orbit | 5.46 / 5.61 / 5.66 | 4.32 / 4.83 / 5.09 | 5.18 → 3.99 |
| Medium round trip | 4.74 / 13.64 / 19.55 | 3.85 / 13.59 / 17.39 | 6.03 → 4.94 |
| Low orbit | 3.38 / 3.48 / 3.56 | 2.89 / 3.45 / 3.89 | 3.10 → 2.46 |
| Low round trip | 3.05 / 6.48 / 12.26 | 2.71 / 7.86 / 11.58 | 3.38 → 3.00 |

In `Bwide`, Medium descent recorded two frames over 33 ms (max 39.15 ms) with an empty tile queue and zero draw-pipeline delta. In the reverse run (`Blower`), that hitch did not repeat (max 21.16 ms across 2,225 frames and 107 tile builds, 0 frames over 33 ms). The earlier `Bwide` 39.15 ms sample remains in `measurements.json`.

High, Medium and Low peak reported video memory was unchanged at **980, 919 and 665 MiB** in `Awide`/`Bwide` (and 897–900 / 649–652 MiB in `Alower`/`Blower`). The roughly +225 MB VRAM increase reported in #133 remains outstanding.

### Populated Part 2 close-up benchmark (same candidate DLL)

Running `tools/benchmark.ps1` on the same populated Part 2 save (`seed1_y550.societas`, 12 s segment, 2560 × 1440 High, both copies sharing the same simulation DLL to isolate rendering/script changes):

| Run | Frames | p50 / p95 / p99 / max (ms) | Mean GPU (ms) | VRAM (MB) | Peak static (MB) | Years/s |
|---|---:|---:|---:|---:|---:|---:|
| `live-control` (ref scripts/shaders) | 672 | 15.24 / 26.13 / 33.44 / 38.12 | 14.61 | 982.4 | 1,843.7 | 1.061 |
| `live-candidate` (candidate scripts/shaders) | 684 | 14.95 / 26.14 / 32.16 / 40.51 | 14.35 | 978.2 | 1,844.4 | 1.069 |

Close up on populated land with villages, fields and scenery, GPU time stayed within ~0.26 ms as expected since the shader early-outs target open sea and orbital land-over-ocean overlap.

## Edits and tectonic plate movement

Matched `ops.json` runs (`Aops` vs Round 2 `Bops`) plus reverse-order edit-only repeats (`Bedit` vs `Aedit`) on `base1.societas`, 2560 × 1440 High:

| Metric | Reference (`Aops` / `Aedit`) | Candidate (`Bops` / `Bedit`) |
|---|---:|---:|
| First main-thread upload (ms) | 145.5 / 102.3 | 22.8 / 20.7 |
| Land stroke step (ms) | 72 / 65 | 57 / 61 |
| Land stroke chart median / max (ms) | 4.87 / 6.03 (`Aedit` 4.83 / 5.58) | 4.09 / 4.27 (`Bedit` 4.44 / 4.90) |
| Water edit chart median / max (ms) | 18.22 / 29.16 (`Aedit` 20.62 / 26.43) | 17.78 / 25.00 (`Bedit` 18.45 / 26.81) |
| Undo chart median / max (ms) | 5.75 / 7.02 (`Aedit` 6.33 / 6.60) | 2.46 / 2.69 (`Bedit` 2.97 / 6.23) |
| 10 Myr plates wall time (ms) | 32,345 | 25,894 (−20%) |
| 10 Myr plates frame p50 / p95 / p99 / max (ms) | 8.43 / 18.09 / 26.61 / 40.96 | 7.93 / 19.41 / 25.00 / 35.69 |
| 10 Myr plates frames > 33 ms | 8 | 1 |
| 10 Myr plates `stream_longest_ms` / total (ms) | 24.6 / 3,248 | 16.6 / 2,484 |
| 10 Myr plates chart — sea level changed (n, p50 / max ms) | 23, **765.6 / 1,231.0** | 26, **500.5 / 915.8** (−35% p50) |
| 10 Myr plates chart — sea level unchanged (n, p50 / max ms) | 47, **98.8 / 533.4** | 37, **66.4 / 406.6** (−33% p50) |

An earlier Round 1 `Bops` trace had recorded a 165 ms land-stroke step with an extra face rebuild under background load; in Round 2 `Bops` (57 ms) and reverse-order `Bedit` (61 ms) vs `Aedit` (65 ms), the stroke latency was consistently lower than reference.

## Four-processor CPU chart, skipped formation and simulation replay

Pinned to four logical processors (`ProcessorAffinity = 0xF`, headless) running `chart_sync.gd` (all 5 saves + SHA-256 verification), `skip.gd` (skipped formation film on seed 11 `SMALL`, matching `opening_test.gd`), and `tools/scorecard.py native` (15-year simulation replay on `seed1_y550.societas`).

Concurrent CPU tests from another worktree (`sim_tests`) ran intermittently during `B4` (native replay / `playtest`), `B5`, `A5`, and `A6`/`B6`. All six runs are preserved below and in `measurements.json`.

| Run | Load condition | `base1` full chart (3 runs, ms) | Other 4 worlds (`B_sculpt` / `E_water` / `C_plates` / `playtest`, ms) | Skipped formation (s) | Skip chart (ms) | Skip upload (ms) | 15-yr replay (ms/yr) |
|---|---|---:|---:|---:|---:|---:|---:|
| `A4` (ref) | Mostly quiet | 2,436 / 2,284 / 2,313 | 2,945 / 3,141 / 3,108 / 3,649 | 19.26 | 6,536 | 366.60 | 42.05 |
| `B4` (cand) | Quiet → busy late | 1,407 / 1,383 / 1,399 | 2,109 / 2,316 / 2,645 / 3,705* | 14.73 | 3,791 | 0.97 | 190.31* |
| `B5` (cand) | Busy | 1,489 / 2,180 / 2,294 | — | 18.93 | 6,651 | 1.44 | 51.76 |
| `A5` (ref) | Heavy load | 2,416 / 2,349 / 4,150 | — | 64.81† | 19,627 | 1,437.58 | 93.95 |
| `A6` (ref) | Busy | 9,730 / 8,154 / 5,464 | 3,913 / 4,964 / 6,425 / 7,883 | 33.16 | 10,505 | 472.72 | 66.84 |
| `B6` (cand) | Moderate → quiet | 2,237 / 2,169 / 2,379 | 3,376 / 3,461 / 3,092 / 4,592 | 14.91 | 3,131 | 3.10 | 34.56 |

\* External `sim_tests` started during the end of `B4` (`playtest` and native replay).  
† `A5` hit the 60-second formation film timeout (`held = false`, `timeout = true`) under heavy external CPU contention; preserved as observed.

- **Exactness:** Every run (`A4`–`B6`) produced identical chart SHA-256 hashes on all five worlds (`base1`, `B_sculpt`, `E_water`, `C_plates`, `playtest`), identical first-save SHA-256 on skipped formation (`72c4e0cc...`), and identical 15-year simulation output SHA-256 (`2421f468...`) and state hash (`5017634335485427893`).
- On the cleanest comparison (`A4` vs `B4`), 4-core full chart rebuilds on `base1` dropped **39.5%** (median 2,313 → 1,399 ms) and skipped formation fell from **19.26 s to 14.73 s** (with `B6` reproducing **14.91 s** and 3,131 ms skip chart). Pre-chart planet generation (~9.9–11.7 s on 4 cores) is now the majority of skipped-formation wall time.

## Visual verification

- **Stills ([High](terrain-recovery/terrain.jpg), [Mixed coast](terrain-recovery/ocean.jpg), [Medium and Low](terrain-recovery/presets.jpg)):** Across the 14 matched terrain still pairs (2560 × 1438 PNGs), the largest mean absolute channel difference before assembling the sheets was **0.0161** on a 0–255 scale. Ridges, slopes, coastlines, snowlines and sea ice are unchanged.
- **Edits and plates ([Edits and plates](terrain-recovery/edits.jpg)):** Live 10 Myr plate runs stop on slightly different simulation ticks depending on throughput, so the plate visual check loads a shared frozen post-plate save (`C_plates`). On the initial `Bfixed` run, `platesFixed` showed a transient **mean = 10.69** colour mismatch because `Bfixed` finished loading `base1` and `C_plates` faster than `RegionView`'s 4-second `_ground_asked_ms` throttle — `RegionView.forget()` clears `_ground_bound` (`ground_on = 0`) on reload without resetting `_ground_asked_ms`, so `Bfixed` shot before `GroundKind` rebound (documented in [working-notes.md](../working-notes.md)). In the settled repeat (`Afixed2` vs `Bfixed2`), all four pairs matched pixel-for-pixel: `land` **0.0023**, `water` **0.0002**, `undo` **0.0001**, `platesFixed` **0.0000** (max diff 1/255).
- **Descent continuity ([Descent film](terrain-recovery/descent.mp4)):** 300 matched camera poses from orbit to near-ground played side by side at 15 fps (reference left, candidate right; both windows produced 2560 × 1417 frames). At one-eighth resolution, the largest mean luminance difference between paired frames was **0.0093 / 255**, and the largest adjacent brightness step was **2.78 at frame 77** in both builds.

## First visits and cold benchmark stall

The cold reference benchmark (`cold` in `measurements.json`) completed the fresh-world High close-up segment in 33.1 s benchmark wall time (~44 s including launch: 7.23 s boot, 3.69 s to planet ready, 445 frames, p50 / p95 / p99 = 14.76 / 24.47 / 31.99 ms, 21 leaked objects on exit). The multi-minute stall noted in #133 did not reproduce. One plausible mechanism in `benchmark.gd` is waiting for a Time Jump transition to begin and finish if a fast jump completes before the start poll observes it, without a trace here to confirm it.

First visits after shader edits were expensive: the initial reference preset tour (`A1`) already had High warmed and spent 30.02 s on its first Low preset switch; the first candidate tour (`Bcold`) spent 20.98 s booting, 16.26 s to planet ready, and 16.32 s / 10.80 s on its first Medium / Low switches. The original tour recorder awaited one extra process frame after `{"times": ""}`, charging those preset switches (30,102 ms on `A1`, 16,394 and 21,378 ms on `Bcold`) to the preceding flights. Adding `{"wait": 0.1}` before preset switches separated the switches cleanly (11–18 ms warm), while keeping the original `A1` and `Bcold` traces intact in `measurements.json`.

## Regression checks

- **Stage 1 hygiene & doc links (`tools/ci.ps1 -NoBuild -SkipNative -SkipGodot -SkipLauncher -SkipChecked`):** Passed (167 core files, 1,953 tracked paths, 153 scripts, 8 Git LFS files, 77 Markdown files).
- **Native test suite (`tools/native-tests.ps1`):** Passed (all **691** tests including the new `chart walks agree with cell_at across faces, corners and ties` test in `hex_grid_test.cpp`; 7 timed tests passed; 271 s under 43–62% concurrent machine CPU load).
- **Godot headless stages (`tools/smoke-test.ps1 -NoBuild`):** `import` (7–9 s), `script check` (5–6 s, 164 scripts), `smoke` (11 s), `opening` (55 s), `audio` (69 s), and `flow` (243 s) all passed after resolving two pre-existing `flow` issues observed during verification:
  - **Local `floating origin` failure (resolved):** On three initial local runs of `game/` (`309 s`, `329 s` via `smoke-test.ps1`, `345 s` direct), `flow_test` failed `close up, places, scenery and terrain draw about anchors near the floating origin (nothing drawn yet: { "places": 0, "scenery": 43|83 })` while `build/ref` (`3954ba09`), `build/control`, and `build/candidate` passed. Root cause: `flow_test.gd:_age_of_life()` runs a seed-1 planet unpaused across `create_timer(0.4)` before calling `start_suggestion()`; small wall-clock shifts select `cell = 15548` (exaggerated radius `1.00592`), where `sites[0]` is a `home = 2` seasonal camp (`Ollauto`) whose `_early()` shelters are all rejected by clearance (`chunk[0].items = []`), reproduced identically on unmodified `3954ba09` (`build/ref`) from the same saved world (`repro.societas`). Updated [`flow_test.gd`](../../game/tests/flow_test.gd) so the `# Over a village` check frames a settled village (`home >= PlacesView.Home.VILLAGE`, falling back to `village_sites.values()`).
  - **Initial CI failures on `76de482d` (resolved):** On the first PR #140 CI run, all 7 build/hygiene/native/checked-native checks passed, `Godot tests (smoke,opening,audio)` hit the known pre-existing Windows CI heap-corruption flake (`-1073740940`, [working-notes.md](../working-notes.md)) leaving a world for title in `opening_test.gd`, and `Godot tests (flow)` failed `_check_terrain_anchors` (`each tile is drawn at its anchor...`) while passing `floating origin`. Root cause: `SimCore::build_terrain_tile_arrays()` overwrote `tile_heights_cache_[key]` on the worker thread before `RegionView` finished draining `_refresh` and swapping `_refreshed` into `_cache`, allowing an intervening `commit_terrain_tiles()` to bind new tile heights against still-drawn old tile meshes; additionally, `flow_test.gd` called `_check_terrain_anchors` before waiting for Part 2 river carving and tile refresh to settle. Fixed [`sim_core.h`](../../sim/bindings/sim_core.h), [`sim_core.cpp`](../../sim/bindings/sim_core.cpp), [`world_surface.cpp`](../../sim/bindings/world_surface.cpp), and [`region_view.gd`](../../game/scripts/region_view.gd) to retain the displaced cache entry across refreshes and match `commit_terrain_tiles` by each drawn entry's `revision`, and awaited `terrain.is_settled() and main.society_view._river_build_task < 0` in [`flow_test.gd`](../../game/tests/flow_test.gd). Local `smoke,opening,flow` then passed in 5m16s (`flow` 243 s on the same 116-animal timeline).

## Remaining limitations

- **Close-up and near-ground GPU shading:** Full-screen land views on High remain ~12.6 ms close up and ~14.8 ms near ground (3/3 shader rounds reached). Further gains without reducing visual quality would require architectural changes such as pre-baking low-frequency shape noise into an additional chart (as noted in #133, estimated ~1.4 ms close up at additional VRAM/rebuild cost).
- **Video memory:** Peak reported VRAM is unchanged from PR #133 (+~225 MB over pre-#133 main). Reducing chart resolution or texture precision was rejected to preserve visual fidelity.
- **Pre-chart formation time:** On 4 cores, skipped formation is now ~14.7–14.9 s (down from ~19.3 s); ~10 s of that is pre-chart tectonic/planet generation (`TerrainGenerator`), outside chart sampling.
- **Tectonic sea-level full rebuilds:** Any sea-level change during plate movement still invalidates all 6 faces (now ~500 ms median instead of ~766 ms); partial-block GPU uploads would also require sub-rect texture updates instead of full-layer `update_layer`.
- **Single-GPU test hardware:** Measured on RX 9070 XT at 2560 × 1440; weaker GPUs were not measured.

## How to repeat

Windows 11 Home build 26300, Ryzen 7 7800X3D, Radeon RX 9070 XT driver 32.0.32031.5009, Vulkan Forward+, Godot 4.8 stable `6b1d9928d`, Windows x86-64 `template_debug`, MinGW. Windowed work used `Local\SocietasGpuLock`. Other worktrees built and ran CPU tests during parts of the session. Match input saves and run order before interpreting small changes; use [the scorecard](performance-scorecard.md) for longer repeated runs.

The [seed 1 fixture](terrain-recovery/base1.societas) is a default test planet from #133 paused at year `0.02222222`. Copy it into each output folder and run [panel](terrain-recovery/panel.json), [stills](terrain-recovery/stills.json), [operations](terrain-recovery/ops.json) or [descent](terrain-recovery/motion.json) through the planet tour:

```powershell
. ./tools/common.ps1
$kit = "$PWD/docs/sprints/terrain-recovery"
$out = "$PWD/build/recovery-panel"
New-Item -ItemType Directory -Force $out | Out-Null
Copy-Item "$kit/base1.societas" $out
Invoke-WithGpuLock -Label "terrain panel" -Body {
    & (Get-GodotPath) --path game --fullscreen --resolution 2560x1440 --disable-vsync -- "--tour=$kit/panel.json" "--out=$out"
}
```

Tours use the normal play scene with HUD hidden, clouds and moon off to isolate terrain, and sun 40° up. Stationary samples follow settling plus one extra second; round trips fly 6 s each way. Local measurement copies uncapped the engine and logged viewport size, step durations, chart calls and main-thread handover (CPU submission without a GPU fence). In `measurements.json`, `A` is reference (`3954ba09`) and `B` is candidate, with suffixes `2`/`1`/`0` for High/Medium/Low. For the descent film, replace fullscreen flags with `--windowed --resolution 1280x720 --fixed-fps 30`.

## Owner playtest

1. **Formation and zoom continuity:** Start a new world, skip the formation film, spin the globe and zoom straight down over a snowy coast, then reverse midway. Watch for flat patches, seams, lingering old chart faces or delayed input.
2. **Sculpting, water and reload:** Raise a narrow headland, cut a strait, undo the stroke, then save and reload. Check water fill, shoreline detail and responsiveness at both regional and close heights.
3. **Active plate movement:** Push two plates and pan continuously while geological time advances. Check camera responsiveness while charts rebuild and confirm the final edits catch up cleanly when paused.
4. **Graphics presets and sky:** Try High, Medium and Low with normal clouds and sky enabled. Compare first visit to a second zoom flight and note any long pauses.
