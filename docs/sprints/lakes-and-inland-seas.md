# Lakes and Inland Seas

Status: implemented (branch `t3/brainstorm-lakes-inland-seas`, base `eb68e51`).

## Goal

Turn lakes from isolated drainage cell flags into connected water bodies and endorheic inland seas that:

1. **Look good on the globe and up close** (Priority 1): flat water surfaces clipped against the interpolated terrain heightfield, organic shorelines, natural islands, zoom-out culling for small lakes, size-scaled waves, fresh vs. salty/alkali tints, salt-crust rings, and seasonal ice.
2. **Play a real role in settlements, trade, and harbors** (Priority 2): shoreline fishing/water/salt, boat-building & full harbors on large bodies regardless of salinity, cross-lake sailing links, river-to-lake-to-river bridging, and natural portages between lakes, rivers, and oceans.
3. **Follow climate-normal equilibrium inside `Drainage`** (Priority 3): each closed depression finds its equilibrium surface level from climate normals (`inflow == net evaporation`), stays steady while normals hold, and moves its shoreline whenever climate changes.

## Classification

- **Size + salinity** classifies the water body:
  - Small + fresh → `Lake`
  - Small + salty → `SaltLake`
  - Large + fresh → `GreatLake`
  - Large + salty → `InlandSea`
  - Dry / too shallow (`max_depth < kLakeDepthM`) → `SaltPan`
- **Size only** governs **waves and full harbors** (`area_km2 >= kLargeLakeKm2`).

## Architecture

### 1. Hydrology (`sim/core/include/societas/hydrology/drainage.h`, `sim/core/src/hydrology/drainage.cpp`)

- Add `WaterBodyKind` and `WaterBody` to `Drainage`, plus per-cell `lake_id` (`-1` when not submerged) and `lake_surface_m` (water surface elevation for submerged cells, and carried onto adjacent dry bank cells `elev >= surface_m` for clean flat-plane shoreline clipping).
- Keep priority-flood for pit-filling, spill rims, and flow order.
- Identify connected depressions (cells where `filled_m - elev > 0`, grouped via union-find across neighbors in the same depression).
- For each depression, binary-search equilibrium water level `L` in `[floor_m, rim_m]`:
  - `inflow_from_land` = cumulative runoff entering the depression from outside its submerged footprint.
  - `net_evap(L)` = sum of `(pet - rain) * area` over submerged cells (`elev < L`).
  - If `inflow_from_land >= net_evap(rim_m)` → open (exorheic) lake at `L = rim_m`; excess water spills out the rim cell.
  - Otherwise → closed (endorheic) basin stabilizing at `L < rim_m`; zero outflow leaves the rim. Cells between `L` and `rim_m` remain dry land or `SaltPan`; higher terrain inside the basin naturally remains islands.
- Salinity derives from whether the basin is closed and its evaporative concentration (`closed ? clamp(net_evap / max(inflow, 1e-6), 0.25, 1.0) : 0.0`, with `salty` threshold at `>= 0.5`).
- `d.large_lake(c)` and `d.salt_lake(c)` expose clean helpers used by society, trade, and rendering (one source of truth).
- `Drainage::fingerprint()` mixes `lake_id` and `water_bodies` metadata so caches refresh when climate shifts move a lake level.

### 2. Trade Bridging, Ports, and Settlements (`society.cpp`, `economy.cpp`)

- **Salinity & salt sources:** `SocietyWorld::land` uses `drainage_.salt_lake(c)` (falling back to dry-rain check only when lake bodies are absent) instead of hardcoding `rain_mm < 500.0`.
- **Full harbors & sailing unlock:** Settlements on the shore of a large lake or inland sea (`d.large_lake(neighbor)`) count as ports for `boat_years` and open-water sailing unlock, regardless of salinity.
- **Cross-lake sailing links & portages:**
  - `SocietyWorld::trade_step` treats `d.large_lake(c)` as navigable water (`economy::kSailDays`) when `sail` is true, instead of returning `infinity`.
  - `append_surface_links` treats `wet = elevation <= sea || d.large_lake(c)` so ports on opposite shores of a Great Lake or Inland Sea get direct `TravelMode::Sea` links with real `port_a`/`port_b` transfers, and land bridges naturally become portages between lakes, rivers, and oceans.
- **River-to-lake-to-river bridging:**
  - `append_river_links` steps between any adjacent cells belonging to the same lake (`d.lake_id[cell] >= 0 && d.lake_id[cell] == d.lake_id[to]`), not just the single `d.receiver` tree edge, so river routes enter at any inlet, cross the lake directly, and exit at the outlet or reach any lakeside village.
- **Save compatibility:** `TravelMode` stays `{Land, River, Sea}`, so existing save files remain fully compatible without a schema bump.

### 3. Globe & Region Rendering (`sim_core.cpp`, `globe.gd`, shaders)

- Add `data_lake` (`RGBAH`, keyed zero-alloc sync matching `data_g`/`data_h`/`data_known`):
  - `r`: `surface_m` (water surface elevation, propagated to dry rim/island neighbor cells where `elev >= surface_m` so the flat water sheet cleanly clips against slopes).
  - `g`: `salinity` (`0.0` fresh to `1.0` hypersaline/salt pan).
  - `b`: `log10(max(1.0, area_km2))` (drives wave strength and zoom-out LOD culling).
  - `a`: `presence` (`1.0` standing water, `0.25` dry salt pan, `0.0` dry land).
- **Flat water surface & islands:**
  - `globe_body.gdshaderinc` and `region_body.gdshaderinc` lift submerged lake vertices to `max(elev, lake_surface_m)` while preserving raw `v_elev` for exact fragment depth `water_level - v_elev`.
  - `region_body.gdshaderinc` reads `v_districts` directly in `fragment()` (zero new varyings, preserving the existing varying budget!).
- **Zoom-out culling:** Fade out small lakes smoothly at high `u_camera_altitude` using `area_km2` so far orbital views remain clean without noisy speckles; large lakes and inland seas stay crisp from orbit.
- **Visual cues:** Beer-Lambert depth shading, fresh blue-green vs. salty turquoise-mineral tint, pale salt-crust ring just above salty shorelines, alkali tint for dry salt pans, size-scaled waves and shore foam, and seasonal ice cover.
- **River interior cleanup:** Skip drawing meandering river lines across interior lake-to-lake cells in `society.cpp` / `society_view.gd` where a water sheet covers them (keeping inlet and outlet reaches intact).

## Verification Results

### Builds
- `scons extension` (`game/bin/societas_sim.windows.template_debug.x86_64.dll`): **succeeded** (exit 0).
- `scons tests` (`build/sim_tests.exe`): **succeeded** (exit 0).

### Native C++ unit tests (`build/sim_tests.exe`)
- `drainage_test.cpp`: **7/7 passed** (209,161 assertions), including the new connected `WaterBody` classification, endorheic equilibrium below rim, climate-shift level/area change, hyper-arid `SaltPan`, and island preservation tests.
- `river_trade_test.cpp`, `trade_test.cpp`, `crossings_test.cpp`, `save_test.cpp`: **passed** (33/33 cases, 4,103 assertions on initial run; `river_trade_test.cpp` later gained the new `large_lake_shore` / sailing-access test and passed in the combined run).
- `land_tools_test.cpp`, `hardships_test.cpp`, `settlements_test.cpp`, `start_test.cpp`: **passed** in the combined run after preserving buried dry-hollow `reveal_salt` behavior (dry `salt_pan` cells render as alkali flats without auto-granting `y.salt` before the player uses `reveal_salt`).
- `society_test.cpp` (combined run total: **99/103 cases passed, 266,791/266,805 assertions**): **4 Seed 1 pinned-outcome failures** remain (not weakened or altered):
  1. `Steered weather: rain at Lilada can spare the river at Paidavai` (`impact(7)` = `0.079545` instead of `-30` / `0.0`).
  2. `Flame: a third path can beat both forecasts but leave a shore empty` (`trial.score()` `4` vs `6`, `acumen` `0` vs `1`, `rain.flame.trial.score()` `5` vs `8`, `new_camp()` `true` vs `false`).
  3. `Flame: the timing of the handoff changes the next generation` (`fire.fed` `75/79/76` vs `84/90/88`, `s.mana` `62.9501` vs `74.9501`).
  4. `Shared fire: a new village returns food to the homeland over a real route` (`m.from` `0` vs `!= 0`, `m.to` `3` vs `0`, missing `"empty bowl"` voice).
  - Earlier check confirmed shallow `< kLakeDepthM` flats were **not** the cause; Seed 1's 200-year deterministic trajectory shifted because basin equilibrium hydrology, freshwater-vs-salt lake sources, and lake-shore trade links changed the underlying world rules.

### Godot smoke, flow, and Vulkan shader checks
- `tools/smoke-test.ps1 -NoBuild` (Godot 4.8.stable): **`smoke_test.gd` PASS** and **`flow_test.gd` PASS** (zero script or parse errors).
- Vulkan 1.4.367 Forward+ visual captures (`AMD Radeon RX 9070 XT`):
  - Part 1 default globe (`--shot`): rendered cleanly with zero shader or script errors.
  - Part 2 `peoples_apart_y1100.societas` (`--load ... --shot`, including after deepening lake/salt-lake palette and softening salt-crust rim & Fresnel): rendered cleanly with zero shader or script errors.
  - Note: `docs/sprints/a-believable-landscape/landscape-y401.societas` was rejected as save version 14 (current build loads versions 20–49), so `peoples_apart_y1100.societas` was used instead.

## Known Limits & Remaining Work
- The 4 Seed 1 deterministic `society_test.cpp` tests need review/recalibration once the maintainer confirms the intended world-level impact of the new basin hydrology and freshwater-vs-salt lake rules.
- `data_lake` currently builds from `world.drainage()` in Part 2 (`sim.locked()`); Part 1 planetary preview does not yet build a separate drainage lake mask.
- Close-up lake island and portage visual polish captures (with a custom close-up camera positioned directly over a confirmed `WaterBody` shoreline) and named-lake chronicle entries are natural follow-ups.
