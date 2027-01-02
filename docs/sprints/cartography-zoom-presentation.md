# Cartography, Map-Layer Presentation and Zoom

Branch `cartography-zoom-presentation` on `main` (`acaa28f2`, after PR #172). Introduces genuine 2D flat thematic cartography (Equal Earth projection), preserves 3D thematic globe exploration as an explicit choice, and enforces a clear, settable regional zoom limit on thematic layers so only True colour opens the full orbit-to-street zoom range.

No terrain generation, roads/settlements, societal simulation, time advancement, save format, or notification logic changed.

## Inventory and architecture

Before this slice, every thematic overlay (Peoples, Food, Trade, Population, Capabilities, Beliefs, Speech, Conflict, Temperature, Rainfall, Biomes, Winds, Ice cover, Ocean currents, Hardships, Plates, Knowledge) rendered exclusively on the 3D sphere via `globe.gdshader` and shared the exact same `CameraRig` zoom range as True colour — allowing players to zoom thematic maps straight into 3D ground tiles, buildings, and trees, while making planetary comparison across opposite hemispheres impossible in a single glance.

To introduce genuine flat cartography with **zero duplicated world state**:

1. **Single source of truth for map data ([flat_map.gd](../../game/scripts/flat_map.gd), [flat_map.gdshader](../../game/assets/shaders/flat_map.gdshader)):**
   - `FlatMapView` (`CanvasLayer`, `layer = -2`, behind `Labels` and `UI`) registers its `ShaderMaterial` with `Globe.add_surface_material()`. Every simulation data texture (`data_a`–`data_f`, `data_known`, `data_lake`, `relief_chart`, `relief_waters`, `society_map`, `society_map_soft`, `plate_map`, `knowledge_map`, `hardship_map`, `hardship_delta`, `forecast_map`), ramp, palette, and shader uniform stays in automatic lockstep with the 3D globe.
   - Reuses `globe_common.gdshaderinc` (`overlay_colour`, `region_haze`, `hardship_ripple`, `forecast_paint`) and `broad_ground` from `terrain_relief.gdshaderinc` for crisp dark-ink coastlines, inland basins, and gentle NW cartographic hillshading, converted from linear space to sRGB (`to_srgb`) so 2D flat maps match the 3D globe and UI legend swatches 1:1.
   - Builds its `1024×512` equirectangular cell-lookup pair lazily on Godot's `WorkerThreadPool` only when 2D map mode is entered (`RGBF` cell IDs 6.0 MB + `RGB8`-packed barycentric weights 1.5 MB = **7.5 MB total**, **0 MB** when staying in True colour or 3D globe).
   - Parallelized `build_map_lookup()` in [globe_mesh.cpp](../../sim/core/src/sim/globe_mesh.cpp) with `societas::parallel_for` and updated `SimCore::get_map_lookup()` in [sim_core.cpp](../../sim/bindings/sim_core.cpp) to read `current_snapshot()` so off-thread builds never race with simulation updates.
   - When 2D flat map is active, `main.gd` powers down the 3D planetary render path (`world_root`, stars, `sun_light`, atmosphere, land contact, SSAO, SSIL), eliminating redundant 3D GPU work.

2. **Unified projection & picking facade ([main.gd](../../game/scripts/main.gd), [society_view.gd](../../game/scripts/society_view.gd), [atlas_overlay.gd](../../game/scripts/ui/atlas_overlay.gd)):**
   - `main.pick()`, `main.is_point_behind()`, `main.point_on_screen()`, `main.view_target_dir()`, and `main.view_dist()` route transparently between `CameraRig` (3D) and `FlatMapView` (2D).
   - `SocietyView` skips per-frame 3D label/badge work in 2D mode while preserving exact 2D screen-space picking and tooltips for settlements, ruins, trade/contact routes, and volcanic/fault ground sights — prioritizing living settlements over adjacent abandoned ruins so understated footings never steal hover or clicks from a living place.
   - `AtlasOverlay` renders natively on the 2D flat map with seam-split solid recorded routes (`Contact::path`) and seam-split dashed endpoint arcs, full year scrubbing, and zero cross-map wrap streaks.

## Projection choice: Equal Earth

Implemented in [map_projection.gd](../../game/scripts/map_projection.gd) (GDScript) and [equal_earth.gdshaderinc](../../game/assets/shaders/equal_earth.gdshaderinc) (GLSL), matching Societas's sphere convention (`up = Vector3(cos(lat)*cos(lon), sin(lat), -cos(lat)*sin(lon))`):

- **Equal-area honesty**: Equal Earth (Šavrič et al., 2018) preserves true relative areas across all latitudes, so empire footprints, biome belts, and population density are never distorted like Mercator or Plate Carrée.
- **Finite polar lines**: `cos(θ) = 0.5` at `±90°`, avoiding polar point singularities while keeping high-latitude landmasses legible and framed cleanly inside the burnished-gold oval rim.
- **Screen fit**: Natural `~2.05:1` aspect ratio fills 16:9 widescreen displays cleanly alongside Societas's top bar and side panels.
- **Seamless dynamic antimeridian wrap**: Right-dragging east or west continuously shifts `center_lon` (`wrap_lon`), keeping the cut `180°` opposite the focal meridian. `MapProjection.split_polyline()` clips routes and Atlas arcs cleanly at the `±π` boundary so no polyline ever stretches horizontally across the map.
- **Exact 3D ↔ 2D scale correspondence**: Closed-form `dist_to_scale()` / `scale_to_dist()` maps `CameraRig` distance in planet radii to Equal Earth zoom scale so toggling between 2D Map and 3D Globe preserves both focal `(lat, lon)` and regional framing.

## Navigation and zoom contract

- **Thematic regional zoom floor ([camera_rig.gd](../../game/scripts/camera_rig.gd), [flat_map.gd](../../game/scripts/flat_map.gd), [game.gd](../../game/scripts/game.gd)):**
  - All thematic layers (`overlay != 0`) share a persisted, user-settable minimum camera distance `thematic_min_dist` (default `0.12` planet radii, `~765 km` on an Earth-sized planet; selectable in `Map layers` between `Close regional (~510 km)`, `Regional (~765 km)`, and `Broad regional (~1,200 km)`).
  - Attempting to zoom past the thematic floor in either 2D or 3D stops cleanly, pulses the cartographic footer's `Regional limit` indicator, and flashes a restrained hint (`Thematic maps stop at regional scale (~765 km) · Shift+1 returns to True colour for ground view`).
  - On the 3D thematic globe, tilt stays high-angle (`>= 72°`), telephoto `lens` narrowing is disabled, and close-up 3D buildings, town activity, and scenery (`scenery_view.gd`) stay hidden.
- **True colour exclusively unlocks full orbit-to-street exploration:**
  - Switching to `True colour` (`Shift+1`, `LayerPanel`, or clicking `Place` in the top bar / `Look closer` / `Closer to land` in a Place dossier) exits thematic mode cleanly and restores the full continuous zoom down to streets, fields, and valleys.
- **Smooth 2D ↔ 3D toggle (`C` or `2D Map | 3D Globe` in `LayerPanel`):**
  - Preserves focal `(lat, lon)`, geographic scale, active thematic layer, and open panels/selection.
  - Respects established navigation conventions: right-drag panning, scroll-wheel cursor-anchored zoom, keyboard pan/zoom, `Home` / `G` framing, explicit left-click selection/tool application, north-up compass in 2D, and hiding the redundant `ContinentMap` inset while the full 2D map is shown.

## Cartographic hierarchy and layer controls

- **Scale-appropriate vector overlay ([flat_map_overlay.gd](../../game/scripts/flat_map_overlay.gd)):**
  - Renders peoples' territory headers at planetary/continental scale, ranked living settlements filtered by zoom scale (cities/towns lead at planet scale; villages/hamlets enter regionally), strict collision-avoided labels, and seam-split trade/contact paths.
  - Keeps abandoned sites understated: hidden at planetary scale (`zoom_scale < 2.6`), drawn as compact weathered-stone broken-diamond marks regionally, elevating to antique gold only on focus, and stepping all map clutter back whenever Historical Atlas is open.
  - Bottom-center dark/gold cartographic bar displays a calibrated km scale bar (computed from local parallel scale at `view_y`), coordinates (focal center until cursor moves over the oval), and `Equal Earth · 2D Map` / `Regional limit` status, positioned cleanly clear of `News` on the left and drawers on the right.
- **Layer comparison & entry/exit ([layer_panel.gd](../../game/scripts/ui/shell/layer_panel.gd)):**
  - Adds a restrained dark/gold `2D Map | 3D Globe | True colour` mode bar directly in `LayerPanel` (visible in both compact legend mode and expanded layer drawer), quick `‹` / `›` thematic layer comparison arrows, `Map zoom limit` selector, and shortcut hints (`C` 2D/3D, `V` next layer, `Shift+1` true colour).

## Visual proof

Captured on Laconia (AMD Radeon RX 9070 XT, 1920×1080 High, `Local\SocietasGpuLock`) from a Level-8 Seed-7 Chronicles save (`655,362` cells, Year 118 of the Varathi, 28 settlements, focal settlement `Druexesh`, pop 438) via `--cartography-proof` ([cartography_proof.gd](../../game/scripts/playtest/cartography_proof.gd)).

### Matched planet views (True colour, 3D thematic, 2D flat Peoples & Temperature)

![Planet scale — True colour 3D](cartography-zoom-presentation/01-planet-true-color.jpg)
![Planet scale — 3D Thematic Globe (Peoples)](cartography-zoom-presentation/02-planet-3d-peoples.jpg)
![Planet scale — 2D Equal Earth Flat Map (Peoples)](cartography-zoom-presentation/03-planet-2d-peoples.jpg)
![Planet scale — 2D Equal Earth Flat Map (Temperature + Map layers drawer)](cartography-zoom-presentation/04-planet-2d-temperature.jpg)

### Matched regional views (`~765 km` limit) and live 2D picking

![Regional scale — True colour 3D](cartography-zoom-presentation/05-region-true-color.jpg)
![Regional scale — 3D Thematic Globe (Peoples, 3D props suppressed)](cartography-zoom-presentation/06-region-3d-peoples.jpg)
![Regional scale — 2D Equal Earth Flat Map (Peoples, live tooltip aligned on Druexesh, Regional limit active)](cartography-zoom-presentation/07-region-2d-peoples.jpg)

### Historical Atlas time scrub, antimeridian/pole continuity, and restored ground view

![Historical Atlas open and scrubbed to Year 53 over 2D Equal Earth map](cartography-zoom-presentation/08-region-2d-atlas-scrubbed.jpg)
![High-latitude seam and pole view centered at 68.0 N, 179.0 E across the antimeridian](cartography-zoom-presentation/09-seam-pole-2d.jpg)
![Close ground exploration restored in True colour over Druexesh](cartography-zoom-presentation/10-close-true-color.jpg)

## Level-8 simulation invariance

Verified on the 655,362-cell Level-8 save (`36,826,285` bytes), advancing 300 ticks synchronously (`117.8935` → `118.0820` era years) from identical reloaded bytes across three view modes while actively switching layers, panning the 2D map, and querying Historical Atlas in the 2D pass:

| View mode | Final era year | Save size (bytes) | Save SHA-256 |
| --- | ---: | ---: | --- |
| True colour close (`dist = 0.001`) | `118.0820` | `36,826,285` | `e86d5b25c027b55d72df1356758f8fcd26645dfd3cd7f59cddec20aab75d848d` |
| 3D Thematic Globe orbit (`dist = 2.2`, Peoples) | `118.0820` | `36,826,285` | `e86d5b25c027b55d72df1356758f8fcd26645dfd3cd7f59cddec20aab75d848d` |
| 2D Flat Map + layer switches + pan + Atlas queries (`dist = 0.14`) | `118.0820` | `36,826,285` | `e86d5b25c027b55d72df1356758f8fcd26645dfd3cd7f59cddec20aab75d848d` |

Result: **identical byte-for-byte** across all three runs. No map projection, overlay, or camera choice changes simulated history.

## Rendering cost and resource budget

Measured on Laconia (AMD Radeon RX 9070 XT, 1920×1080 High, vsync disabled, `Local\SocietasGpuLock`) using symmetric A/B/B/A order (90 frames × 2 passes per view, 20 warmup frames):

| View | Avg frame time | p50 | p95 | FPS | vs True colour 3D |
| --- | ---: | ---: | ---: | ---: | --- |
| Planet — True colour 3D | `5.24 ms` | `5.30 ms` | `5.58 ms` | `190.8` | baseline |
| Planet — 3D Thematic Globe (Peoples) | `4.22 ms` | `4.25 ms` | `4.38 ms` | `237.2` | `−19%` |
| **Planet — 2D Flat Map (Peoples)** | **`2.20 ms`** | **`2.16 ms`** | **`2.65 ms`** | **`453.9`** | **`−58%` (`−48%` vs 3D thematic)** |
| **Planet — 2D Flat Map (Temperature)** | **`2.27 ms`** | **`2.29 ms`** | **`2.81 ms`** | **`441.3`** | **`−57%`** |
| Region — True colour 3D (`dist = 0.12`) | `9.80 ms` | `9.79 ms` | `9.97 ms` | `102.1` | baseline |
| Region — 3D Thematic Globe (Peoples) | `4.99 ms` | `4.99 ms` | `5.08 ms` | `200.3` | `−49%` |
| **Region — 2D Flat Map (Peoples)** | **`4.11 ms`** | **`3.84 ms`** | **`5.24 ms`** | **`243.5`** | **`−58%` (`−18%` vs 3D thematic)** |
| **Region — 2D Flat Map + Atlas (`dist = 0.16`)** | **`4.97 ms`** | **`4.84 ms`** | **`6.03 ms`** | **`201.2`** | **`−49%`** |

- **Extra GPU texture footprint**: `0 MB` until 2D mode is entered; `7.5 MB` lazily allocated on first 2D entry (`1024×512` `RGBF` cell IDs + `RGB8` barycentric weights). Zero duplicate map, climate, relief, or society textures.
- **Lazy cold worker build (`1024×512` on 655,362-cell Level-8 world)**: `163–458 ms` off-thread on `WorkerThreadPool` (main thread remains responsive; subsequent toggles are instant `0 ms`).
- **3D GPU power-down**: Entering 2D flat mode disables `world_root`, stars, `sun_light`, atmosphere, land contact, SSAO, and SSIL, cutting planetary GPU cost by more than half.

## Ownership boundaries and interface notes

- **Owned**: projection math (`map_projection.gd`, `equal_earth.gdshaderinc`), 2D thematic renderer and scale-adaptive vector overlay (`flat_map.gd`, `flat_map.gdshader`, `flat_map_overlay.gd`), thematic zoom floor & 3D prop suppression (`camera_rig.gd`, `scenery_view.gd`), layer projection controls (`layer_panel.gd`), and `build_map_lookup` thread-safety/parallelism (`globe_mesh.cpp`, `sim_core.cpp`).
- **Shared shell interface**: `game_shell.gd` changes are narrowly scoped to `scale_now()`, `go_scale()` (`Place` explicitly returns to True colour; `Region` respects `thematic_min_dist`), `_sync_scale()`, `pose()`/`restore_pose()` (`projection` field), and `MapMarks._draw()` routing through `main.is_point_behind()` / `main.point_on_screen()`. Future views or tools that project world points should call those `main` helpers rather than querying `Camera3D` directly so they work automatically in both 2D and 3D modes.
- **Untouched**: terrain generation, roads/settlements, societal simulation rules, time advancement, save format, Chronicles event record, Historical Atlas data model, and notification logic.

## Verification

- **Targeted C++ map-lookup unit tests**: `tools/build.ps1 -Tests -TestArgs @('-tc=*map pixel*')` — passed (81,924/81,924 assertions).
- **Full native simulation suite**: `tools/native-tests.ps1` — passed (all 816 native tests; 333 s while another process was active on Laconia and worker count scaled down to 6).
- **Godot automated suites**: `tools/smoke-test.ps1 -NoBuild -Only smoke,opening,audio,flow` — passed (184 scripts compiled cleanly, `brush_test`, `smoke_test` including 5 Equal Earth projection/seam/pole/scale checks, `opening_test`, `audio_test`, and `flow_test` including all 25 end-to-end cartography, zoom limit, 2D↔3D toggle, picking, Atlas scrub, seam/pole, resize, `Place` restoration, and save/reopen checks in 9.9 s; `SLOW` notices on `script check`, `audio`, and `flow` reflected concurrent machine load on Laconia).
- **Windowed visual proof, invariance & benchmark**: `cartography_proof.gd` — passed (10 matched 1920×1080 views verified visually, zero `SHADER ERROR` / `SCRIPT ERROR`, exact Level-8 SHA-256 invariance across 300 ticks, symmetric A/B/B/A benchmark under `Local\SocietasGpuLock`).
- **CI hygiene & doc links**: `tools/ci.ps1 -NoBuild -SkipNative -SkipGodot -SkipLauncher -SkipChecked` and `tools/check-doc-links.ps1` — all 7 hygiene checks passed (184 core files, 207 TLS checks, 174 camera-space checks, 111 Markdown files).
