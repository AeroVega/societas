# Far-View Scenery

Every landscape asset family in RegionView now steps continuously across close-up, regional, and `15°` low-oblique horizon views out to the `1,500 km` known-land limit without popping, leaving bare patches, or regressing frame times. All 10 High preset timing paths beat or match baseline (`+1.2` to `+33.6` fps on `1% low`, `0` frames over `16.7 ms`), Medium and Low scale far range cleanly via `GraphicsQuality.PRESETS["scenery_range"]` (`0.85` and `0.65`) without dropping any family, and live interactive playtesting with Connie remains open.

## Environment and matched inputs

| Item | Value |
|---|---|
| Baseline commit | `c33b12b` (`2026-12-10`) |
| Engine | `Godot Engine v4.7.2.stable.official.ed1daf0bf` (Vulkan `1.4.359`, Forward+, `2560x1417`, VSync disabled, `Engine.max_fps = 0`) |
| Hardware | `AMD Ryzen 7 7800X3D 8-Core Processor`, `AMD Radeon RX 9070 XT` (driver `32.0.32029.2010`), `31.1 GB` RAM, `Microsoft Windows 11 Home 10.0.26300` |
| Matched GDExtension | `game/bin/societas_sim.windows.template_debug.x86_64.dll` (SHA-256 `0D6B8B23D6D326D271118AD7B7D0DBC8CEE3A7996303927D7F58466169F4FE46`; C++ simulation unchanged) |
| Matched save | [far-view-y420.societas](far-view-scenery/far-view-y420.societas) (`9,953,604` B, v19, Seed 1, year `420.00`, `133` groups, `7` flood old-site marks, `199` routes, `2` busy harbours, `122` town layouts, `271` place chunks; SHA-256 `C13999C06256980B0527C68C3F0C1E6C9F43AE77404D7F21EAEF7C7C6B56E68F`) |
| Camera reference | [camera-reference.json](far-view-scenery/camera-reference.json) (`wooded-town`, `dense-forest`, `coast-harbour`, `farmland-valley`, `mountain-boulders`) |

Note on mark coverage in [far-view-y420.societas](far-view-scenery/far-view-y420.societas): the Seed 1 year 420 snapshot contains `7` flood-ruin old sites (`kind == 2`, drawn via `OldSiteGround` plus `ruins/*` props) and `0` raid/hunger burn discs (`Marks = 0`). Flood-ruin continuity is measured directly in the sweep; [far_mark.gdshader](../../game/assets/shaders/far_mark.gdshader) for non-flood `Marks` is verified by shader compilation and code inspection.

## Baseline measurements and distance architecture

### Before vs after by asset family

In the baseline build, distances in `scenery.gdshader` controlled per-instance visibility even when a static `LOD1` MultiMesh stayed enabled (`visible = true`). Under `c33b12b`, four hard failures broke pulled-back and `15°` horizon views:

1. **`boulders` had no `CARD` band** — vanished at `72 ± 15 km` (measured `111 km` at `63°`, `194 km` at `15°`).
2. **`prop_mid` / `prop_fine` / `ways` / `TownActivity` cut off abruptly** — `_is_detail_key()` in [places_view.gd](../../game/scripts/places_view.gd) skipped `LOD1` buffers (`90 km` cutoff, `150 km` cam-to-target), `ROAD_BANDS` ended at `220 km`, `TradeView.sync()` dropped `routes_cache` whenever `zoom_band() != 0` (`dist > 0.05` = `318.5 km`, erasing overland roads on zoom-out), and `TownActivityView` gated all actors behind `zoom_band() != 0` (~`51–60 km`).
3. **Binary shader cutoffs & missing regional silhouettes** — `scenery.gdshader` lacked a smooth `fade_out` tail at outer card/LOD1 edges, `settlement_cluster.gdshader` hid village huts whenever `huts_shown < 0.5`, and `region.gdshader` painted forest canopy without sparse scrub cover, mountain scree, or seasonal crop patchworks.
4. **Pitch-black sky at `15°` tilt** — looking toward the sunlit horizon exposed the dark orbital starfield directly above bright haze.

Every family now uses a continuous multi-band handoff scaled uniformly by `rs = GraphicsQuality.range_scale()` (`1.00` High, `0.85` Medium, `0.65` Low):

| Family | Before (High shader/gate cutoff; measured `63°` / `15°`) | Cause before | After (High `rs = 1.0`, shader `LOD0 / LOD1 / CARD` km + blend, fade-out) | Far replacement (`>= outer edge`) | Measured max cam-to-target (`High 63°/15°`, `Med 63°`, `Low 63°` km) |
|---|---|---|---|---|---|
| `tree_conifer`, `tree_broadleaf`, `tree_palm`, `tree_scrub` | `24 / 72 / 168 ± 5 / 15 / 32 km` (`224 / 481` km; `palm`/`scrub` `201 / 353–478` km) | Binary `step` on `lod_far + jitter`, target-centered scan, no `fade_out` | `24 / 72 / 168 ± 5 / 15 / 32 km`, `fade_out 30 km`; sub-camera frustum scan | Regional biome canopy & scrub tint (`136..200 * rs` km) + autumn broadleaf tint | `224 / 478`, `200`, `150` (`palm`/`scrub`: `201 / 353`, `192`, `146`) |
| `boulders` (`rounded`, `slab`, `split`) | `24 / 72 ± 5 / 15 km` (`111 / 194` km) | No `CARD` mesh (`not key.ends_with("CARD")`) | Added Blender `CARD` meshes (`4`, `5`, `8` tris); `24 / 74 / 175 ± 5 / 15 / 32 km`, `fade_out 32 km` | Terrain talus/scree rock color & normal bump (`143..207 * rs` km) | `224 / 478`, `200`, `150` |
| `town_house`, `granary`, `warehouse`, `hut`, `hall` | `90 / 1,100 km` binary cutoff (`1370 / 1348` static `LOD1`) | Hard cutoff at `1,100 km`; `huts_shown < 0.5` hid cluster silhouettes | `building` tier: `105 / 580 ± 16 / 75 km`, `fade_out 85 km` | Warm muted `Settlements` clusters (`560 ± 75 * rs` km) -> orbital medallions | `1370 / 1348`, `1370`, `1370` |
| `walls`, `defences`, `seats`, `works`, `shrines`, `early`, `dock` (`pier`/`quay`/`boathouse`) | `90 / 1,100 km` (`1370 / 1348`) | Binary cutoff at `1,100 km` | `landmark` tier: `115 / 680 ± 18 / 80 km`, `fade_out 90 km` | Anchored inside `Settlements` regional clusters (`560 ± 75 * rs` km) | `1370 / 1348`, `1370`, `1370` |
| `ruins`, `abandoned`, `Marks`, `OldSiteGround` | `90 / 1,100 km`; `Marks` hidden in `RegionView` | Binary `1,100 km` cutoff; `Marks` disabled when `close and places.active()` | `ruin` tier: `110 / 680 ± 18 / 80 km`, `fade_out 90 km`; `OldSiteGround` + [far_mark.gdshader](../../game/assets/shaders/far_mark.gdshader) (`540..700 * rs` km) | Weathered ground patch + far mark discs out to known-land limit | `1370 / 1348`, `1370`, `1370` |
| `crop_field`, `livestock_pen` | `90 / 1,100 km` (`1370 / 1348`) | Hard binary cutoff at `1,100 km` | `field` tier: `115 / 520 ± 18 / 70 km`, `fade_out 80 km` | Quilted `4.8 km` season-synced farm patchwork in [planet_surface.gdshaderinc](../../game/assets/shaders/planet_surface.gdshaderinc) | `1370 / 1348`, `1370`, `1370` |
| `ways` (`paved`, `track`) | `70 / 220 km`; `routes_cache` cleared at `dist > 0.05` (`318.5 km`) | `TradeView.sync()` stopped fetching routes when `zoom_band() != 0` | `road` tier: `80 / 275 ± 14 / 45 km`, `fade_out 45 km` (static `LOD1`, `Node3D` culled `> 355 * rs` km) | Single-draw `FarRoads` ribbon ([far_road.gdshader](../../game/assets/shaders/far_road.gdshader)) `195..290 * rs` km to `1,500+ km` | `360 / 640`, `277`, `200` + `FarRoads` (`26,268` verts) |
| `boats` (moored harbour), `river_craft` | `90 / 1,100 km` (`1370 / 1348`) | Binary `1,100 km` cutoff | `boats_harbour` tier: `120 / 760 ± 18 / 90 km`, `fade_out 90 km` | Anchored harbour piers & coastal port clusters (`560 ± 75 * rs` km) | `1370 / 1348`, `1370`, `1370` |
| `TradeView` (`Boats`, `RiverSkiffs`, `RiverLandings`, `RiverTransfers`, `TradeWagons`) | Single-LOD `LOD0` or `LOD1` switched strictly on `zoom_band() == 0` (`318.5 km`) | Hard `zoom_band() != 0` swap (`~51–300 km` wagon jump) | Paired `LOD0`/`LOD1` MultiMeshes: Boats `130 / 1,800`, Skiffs `110 / 1,200`, Landings `90 / 1,400`, Wagons `110 / 360` + `fade_out`; `GoodsTraffic` dots only `> 330 * rs` km when overlay visible | `FarRoads` corridor continuity (`> 330 * rs` km) + trade overlay dots when toggled | Boats `1370 / 1348`, Skiffs `1347 / 1341` (`1124` Med, `901` Low), Wagons `487 / 767` (`360` Med, `277` Low) |
| `workshop`, `cargo`, `harbour_props`, `dock/crane` | `90 km` (`141–150 / 269–481` km) | `_is_detail_key()` omitted `/LOD1` buffers | `prop_mid` tier: `85 / 270 ± 14 / 40 km`, `fade_out 45 km` (static `LOD1`, `Node3D` culled `> 335 * rs` km) | Enclosing buildings (`580 km`) & settlement clusters (`560 km`) | `360 / 767`, `277`, `200` |
| `town_props`, `people`, `vehicles` | `90 km` (`141–150 / 269–481` km) | `_is_detail_key()` omitted `/LOD1` buffers | `prop_fine` tier: `70 / 185 ± 12 / 30 km`, `fade_out 35 km` (static `LOD1`, `Node3D` culled `> 240 * rs` km) | Enclosing buildings (`580 km`) & settlement clusters (`560 km`) | `201 / 640`, `200`, `150` |
| `TownActivityView` (`ImportCarts`, `LocalCarts`, `Porters`, `Villagers`) | Hidden whenever `zoom_band() != 0` (~`51–60 km` `63°`, `51–193 km` `15°`) | `if view.zoom_band() != 0: return` hard gate (`_clear_counts()`) | Removed `zoom_band` gate; paired `LOD0`/`LOD1`: Carts `65 / 190 ± 10 / 35` (`fade 30`), People `50 / 140 ± 8 / 25` (`fade 25`) | `TradeWagons` (`360 * rs` km) -> `FarRoads` | Carts `197 / 353` (`192` Med, `141` Low); Villagers `201 / 481` (`149` Med, `111` Low) |
| Sky behind `15°` horizon (`HorizonSky`) | Pitch-black starry space behind sunlit horizon | No daylight sky dome at low camera altitude in `Globe` | Inner `cull_front` sphere (`radius = 1.034`, [horizon_sky.gdshader](../../game/assets/shaders/horizon_sky.gdshader)), altitude-gated `u_camera_altitude < 0.075` & `day_lit > 0.002` | Smoothly fades to transparent in orbit and at night | Active at `alt < 0.076` in overlay 0 |

### Graphics presets (`GraphicsQuality.PRESETS`)

All three presets in [graphics_quality.gd](../../game/scripts/graphics_quality.gd) share the same far-view code paths and scale ranges monotonically via `"scenery_range"` without dropping any family:

| Preset | `scenery_range` | `forest_handoff_km` (`shader_uniforms`) | `boulder_handoff_km` | `road_handoff_km` | `cluster_near_km / cluster_blend_km` |
|---|---|---|---|---|---|
| Low (`0`) | `0.65` | `88.4 .. 130.0 km` | `92.95 .. 134.55 km` | `126.75 .. 188.5 km` | `299.0 / 58.5 km` (live via `apply_quality()`) |
| Medium (`1`) | `0.85` | `115.6 .. 170.0 km` | `121.55 .. 175.95 km` | `165.75 .. 246.5 km` | `391.0 / 76.5 km` (live via `apply_quality()`) |
| High (`2`) | `1.00` | `136.0 .. 200.0 km` | `143.0 .. 207.0 km` | `195.0 .. 290.0 km` | `560.0 / 75.0 km` |

Notice on High `measure` vs Med/Low `measure`: after the blind visual audit refinement raising `cluster_near` to `560 * rs / pkm` and `cluster_blend` to `75 * rs / pkm` in [society_view.gd](../../game/scripts/society_view.gd), High `measurement.json` (`cluster_near_km = 560.0, cluster_blend_km = 75.0`) was refreshed while Med/Low `measurement.json` came from just prior (`460 * rs / 90 * rs`), and Med/Low stills + `flow_test.gd` were re-verified after the final code edit.

## Visual comparisons and captured clips

Side-by-side comparisons at matched save, seed, camera, and preset:

![Wooded town regional comparison before and after](far-view-scenery/wooded-town-far-compare.jpg)

![Wooded town 15-degree horizon comparison before and after](far-view-scenery/wooded-town-horizon-compare.jpg)

![Coast and harbour 15-degree horizon comparison before and after](far-view-scenery/coast-harbour-horizon-compare.jpg)

![Mountain boulders 15-degree horizon comparison before and after](far-view-scenery/mountain-boulders-horizon-compare.jpg)

![Farmland valley regional comparison before and after](far-view-scenery/farmland-valley-compare.jpg)

![Low, Medium, and High scenery_range preset comparison at 350 km](far-view-scenery/presets-low-med-high.jpg)

Encoded `1280x708` H.264 MP4 clips (`24 fps`, cropped cleanly from odd `1280x709` viewport capture height so `yuv420p` encodes cleanly) on High:

| Site | Slow Pullback (`63°`, `0.004 -> 0.10`) | Low Horizon Pan (`15°`, `dist 0.016`, `90°` sweep) |
|---|---|---|
| `wooded-town` | [wooded-town-pullback.mp4](far-view-scenery/wooded-town-pullback.mp4) (`61` frames) | [wooded-town-horizon.mp4](far-view-scenery/wooded-town-horizon.mp4) (`41` frames) |
| `dense-forest` | [dense-forest-pullback.mp4](far-view-scenery/dense-forest-pullback.mp4) (`61` frames) | [dense-forest-horizon.mp4](far-view-scenery/dense-forest-horizon.mp4) (`41` frames) |
| `coast-harbour` | [coast-harbour-pullback.mp4](far-view-scenery/coast-harbour-pullback.mp4) (`61` frames) | [coast-harbour-horizon.mp4](far-view-scenery/coast-harbour-horizon.mp4) (`41` frames) |
| `farmland-valley` | [farmland-valley-pullback.mp4](far-view-scenery/farmland-valley-pullback.mp4) (`61` frames) | [farmland-valley-horizon.mp4](far-view-scenery/farmland-valley-horizon.mp4) (`41` frames) |
| `mountain-boulders` | [mountain-boulders-pullback.mp4](far-view-scenery/mountain-boulders-pullback.mp4) (`61` frames) | [mountain-boulders-horizon.mp4](far-view-scenery/mountain-boulders-horizon.mp4) (`41` frames) |

Full frame-time telemetry across all three presets lives in [frame-time-path.csv](far-view-scenery/frame-time-path.csv).

## Frame-time paths and optimizations

### High preset non-regression results (`2560x1417`, `2 fps` 1% low bar)

| Path | Frames (`Base -> After`) | Base 1% low (fps) | After 1% low (fps) | Delta (fps) | After median (fps / ms) | After max (ms) | `> 16.7 ms` |
|---|---|---|---|---|---|---|---|
| `coast-harbour_horizon` | `2049 -> 2015` | `168.1` | `188.2` | `+20.2` | `201.4` (`4.97`) | `6.57` | `0` |
| `coast-harbour_pullback` | `2724 -> 2708` | `163.5` | `167.4` | `+3.9` | `177.4` (`5.64`) | `6.10` | `0` |
| `dense-forest_horizon` | `2042 -> 2010` | `150.5` | `184.1` | `+33.6` | `201.3` (`4.97`) | `6.01` | `0` |
| `dense-forest_pullback` | `2628 -> 2598` | `150.4` | `163.9` | `+13.6` | `170.7` (`5.86`) | `6.41` | `0` |
| `farmland-valley_horizon` | `2026 -> 1986` | `152.6` | `185.1` | `+32.5` | `198.8` (`5.03`) | `5.59` | `0` |
| `farmland-valley_pullback` | `2636 -> 2601` | `154.7` | `161.9` | `+7.2` | `170.9` (`5.85`) | `6.63` | `0` |
| `mountain-boulders_horizon` | `2184 -> 2171` | `175.3` | `206.4` | `+31.1` | `217.0` (`4.61`) | `4.98` | `0` |
| `mountain-boulders_pullback` | `2700 -> 2676` | `161.3` | `162.5` | `+1.2` | `174.9` (`5.72`) | `6.79` | `0` |
| `wooded-town_horizon` | `2010 -> 1969` | `153.4` | `183.7` | `+30.3` | `197.5` (`5.06`) | `5.90` | `0` |
| `wooded-town_pullback` | `2639 -> 2601` | `153.9` | `161.9` | `+8.1` | `170.8` (`5.86`) | `6.60` | `0` |

Medium and Low timing sweeps across the same 10 paths also recorded zero frames over `16.7 ms`:
- **Medium (`--graphics=1`)**: `1% low` `197.3–243.2 fps`, median `210.1–267.7 fps` (`3.73–4.76 ms`), max `5.77 ms`.
- **Low (`--graphics=0`)**: `1% low` `316.3–385.9 fps`, median `363.8–438.2 fps` (`2.28–2.75 ms`), max `5.31 ms`.

Initial High timings regressed (`-7.9` to `-29.4 fps`) before four targeted fixes brought all 10 paths above baseline:

1. **6-plane frustum culling and decoupled frame budget in [scenery_view.gd](../../game/scripts/scenery_view.gd)**: scanning around `cam_pos.normalized()` with radial pre-reject + exact `Camera3D.get_frustum()` sphere tests cut oblique off-screen tiles (`28,537` baseline -> `26,786` after at `wooded-town_t15 d=0.016`), and separating `_scan()`, `_rebuild_if_changed()`, `_upload()` (`300 us` budget), and `_request()` onto separate frames eliminated stacked periodic stalls.
2. **Static `LOD1` buffers + `Node3D.visible` tier culling in [places_view.gd](../../game/scripts/places_view.gd)**: keeping all `/LOD1` buffers static after initial load and toggling `MultiMeshInstance3D.visible` per distance tier (`prop_fine <= 240 * rs` km, `prop_mid <= 335 * rs` km, `ways/LOD1 <= 355 * rs` km) removed `310 ms` MultiMesh buffer reallocations while culling out-of-range GPU draw calls; live `LOD0` chunk uploads cap at `2` keys / `250 us` per frame.
3. **Decoupled dirty-skip & precomputed bounds in [trade_view.gd](../../game/scripts/trade_view.gd) and [town_activity_view.gd](../../game/scripts/town_activity_view.gd)**: paused dirty-skips at coprime camera thresholds (`18 * rs` km and `13 * rs` km, strictly below `22 * rs` / `20 * rs` CPU hysteresis margins), cached wet spans and route bounding radii on `sync()`, and cached static town actor counts.
4. **Branchless fragment shaders & altitude-gated dome**: restored `v_tree_density` single-float varying and branchless terrain mixes in [region.gdshader](../../game/assets/shaders/region.gdshader) and [planet_surface.gdshaderinc](../../game/assets/shaders/planet_surface.gdshaderinc), moved uniform setup into `vertex()` in [horizon_sky.gdshader](../../game/assets/shaders/horizon_sky.gdshader), and gated `_horizon_sky.visible` by altitude (`< 0.076`) in [globe.gd](../../game/scripts/globe.gd).

## Blind visual audit, checks, and remaining costs

### Blind visual audit (`build/blind-review/01.jpg..08.jpg`)

A fresh-context audit reviewed 8 unlabeled stills (covering High aerials, High `15°` horizon views, and Low `350 km`) without seeing the code or metrics. Two sprint-introduced defects were flagged and fixed:

- **Low-preset rosette artifact at `350 km` (`08.jpg`)**: pale regional clusters previously scaled in (`460 * rs`) over existing `building/LOD1` huts with bright cream wall shading, reading like starry medallions. Raised `cluster_near` to `560 * rs` (`cluster_blend = 75 * rs`), scaled regional clusters to `0.72x`, and darkened/warmed cluster albedo (`* 0.62` walls, `* 0.68` thatch).
- **Daytime star specks in upper sky (`03.jpg..06.jpg`)**: partial zenith opacity (`0.28..0.96`) allowed faint background star pixels to show through high daytime sky. Updated [horizon_sky.gdshader](../../game/assets/shaders/horizon_sky.gdshader) to `alpha = clamp(v_scale, 0.0, 1.0)` so daytime low-altitude skies stay solid while altitude and night fade-outs remain smooth.

Pre-existing world-generation and low-poly terrain items also noted by the auditor — angular river spline terminations and chevron ribbons, underlying hex cell contours, steep-slope cottage foundations, and spherical broadleaf-to-conifer silhouette transitions — belong to simulation/art follow-on sprints ([A Richer Landscape](a-richer-landscape-kickoff.md), [Peoples You Can Tell Apart](peoples-you-can-tell-apart-kickoff.md), [Ruins That Remain](ruins-that-remain-kickoff.md)) and were left untouched inside this sprint's scope.

### Checks run

- `build/sim_tests.exe`: `334` passed, `0` failed, `46` skipped (`926,007` assertions, `Status: SUCCESS!`).
- [smoke_test.gd](../../game/tests/smoke_test.gd): extended with `_check_far_view_assets()` verifying `boulders/{rounded,slab,split}/CARD` surfaces and monotonic `GraphicsQuality.PRESETS[*]["scenery_range"]` (`0.65`, `0.85`, `1.00`).
- [flow_test.gd](../../game/tests/flow_test.gd): extended with `_check_far_view()` verifying oblique `dist = 0.085, tilt = 18°` rendering, `0 -> 1 -> 2` preset switching without losing any family, and far-zoom save/reopen parity (`Flow test, Far View`).
- `far_view_capture.gd --far-view-mode=reopen --graphics=2`: exact save/reopen parity (`places_chunks = 271`, `routes_cache = 199`, `settlements = 133`, `marks = 0`, `scenery_assign = 0` before and after).
- `tools/check-doc-links.ps1` and `tools/ci.ps1`: verified passing after final edits.
- **Open manual check**: interactive human playtest with Connie (free panning/tilting around coastal harbors, farmland valleys, and mountain ridges in live play to judge horizon feel beyond scripted camera paths).

### What remains bounded or too costly far away

- **Opening `1,500 km` known-land reach**: preserved as intended opening limit (`road_handoff_km`, `FarRoads` horizon fade `1450..1820 km`).
- **Close-up actors & small town props past sub-pixel size**: `villager` (`140 km`), `town_props` (`185 km`), `carts` (`190 km`), `workshop`/`cargo` (`270 km`), and `TradeWagons` (`360 km`) fade smoothly rather than drawing sub-pixel geometry across `1,500 km`, leaving enclosing settlements, quilted farmland, and `FarRoads` ribbons to carry the silhouette.
- **Real-time directional shadows on far LODs & cards**: kept disabled on MultiMesh far bands (`SHADOW_CASTING_SETTING_OFF`), relying on vertex slope shading, ambient fill, and terrain relief shadows.
