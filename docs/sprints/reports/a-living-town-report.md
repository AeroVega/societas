# A Living Town

Built a multi-LOD low-poly settlement and harbour asset kit and drove ports, town yards, workshops, and close-up traffic strictly from live simulation state so coastal trade, storm closures, local drawdowns, and recoveries read directly on the land without labels.

**Headline result**: All 7 Part 2 benchmark segments clear the 2 fps 1%-low non-regression bar against `origin/main` (`e64566e`), raising matched overall throughput from `112.9 fps` avg / `15.7 fps` 1% low to `122.1 fps` avg / `18.0 fps` 1% low on `AMD Ryzen 7 7800X3D` + `AMD Radeon RX 9070 XT` (`2560x1417`, Vulkan Forward+ High).

---

## Asset Kit

Seven new Blender 5.3.0 asset families (`31` variants, `LOD0` + `LOD1`) were authored in `game/assets/art/src/societas_art.py`, exported deterministically via `game/assets/art/src/build.py` and `game/assets/art/src/preview.py`, and registered in [`game/scripts/scenery_assets.gd`](../../../game/scripts/scenery_assets.gd).

| Family | Paths (`.blend` / `.glb`) | Variants (`LOD0 / LOD1` triangles) |
| --- | --- | --- |
| Harbour dock | `game/assets/art/harbour/dock.{blend,glb}` | `pier` `496/108`, `crane` `134/82`, `boathouse` `108/96`, `quay` `130/34` |
| Cargo stacks | `game/assets/art/props/cargo.{blend,glb}` | `salt_import` `420/188`, `fiber_import` `156/84`, `timber_import` `132/84`, `grain_local` `226/146`, `timber_local` `480/96`, `fish_local` `140/108`, `empty_skids` `92/68` |
| Workshops | `game/assets/art/buildings/workshop.{blend,glb}` | `timber` `158/126`, `fiber` `104/100`, `salt` `106/106`, `market` `174/114` |
| Town housing | `game/assets/art/buildings/town_house.{blend,glb}` | `timber` `184/64`, `cottage` `76/52`, `storehouse` `196/40` |
| Vehicles | `game/assets/art/vehicles/vehicles.{blend,glb}` | `handcart` `104/80`, `cart_import` `128/92`, `cart_local` `148/124`, `wagon` `200/136` |
| People | `game/assets/art/people/people.{blend,glb}` | `porter_import` `84/84`, `porter_local` `80/80`, `worker` `84/84`, `villager` `72/72` |
| Town props | `game/assets/art/props/town_props.{blend,glb}` | `well` `116/84`, `lantern` `72/60`, `drying_net` `124/64`, `boardwalk` `130/34`, `fence` `72/48` |

---

## Visual Truth Chain

1. **Simulation telemetry & port ownership**:
   - Added `TownFlow` to `GroupEconomy` (`sim/core/include/societas/sim/economy.h`, `sim/core/src/sim/economy.cpp`, `sim/core/src/sim/society.cpp`, `sim/core/src/sim/society_internal.h`) tracking per-season imported stocks, storm closures (`sea_closed_by_storm`), blocked goods (`storm_blocked_goods`), reserve drawdowns (`storm_draw_goods`, `reserve_draw`), and local labour shifts (`local_work_shift`, `local_shift_goods`).
   - Added `resolve_port_group()` and `route_port_cells()` so coastal landing cells belong to the coastal port town rather than inferring port identity from route endpoints.
   - Bumped `kSaveVersion` to `14` (`sim/core/include/societas/sim/simulation.h`) and exposed `SimCore::get_town_activity()` plus route `from_port`, `to_port`, `sent`, `carried_bits`, and `town_activity_key` in `sim/bindings/sim_core.h` / `sim/bindings/sim_core.cpp`.

2. **Connected harbour & town layout (`game/scripts/places_view.gd`)**:
   - **Open sea harbour**: `dock/quay`, stepped `dock/pier`, `dock/boathouse`, warehouse, active `dock/crane`, moored hull(s), imported cargo crates/bales, and dock-to-town boardwalk (`ways/bridge` across water in `river_mask`).
   - **Storm-closed harbour**: crane cleared, offshore shipping gone, `cargo/empty_skids` on the quay, still hull drawn ashore, unlit worn warehouse.
   - **Town interior**: town square with well/market/boardwalk/lanterns, `town_house/storehouse`, a 6-slot stockpile yard populated from real `stock` / `imported_stock`, specialty `workshop/*` buildings, and `town_house/*` dwellings. Remaining inhabited towns still show local stalls, local stacks, and reserve drawdown even when sea routes close.
   - **Performance scoping**: `DETAIL_BANDS = [90.0, 90.0]` omits `LOD1` MultiMesh buffers and nodes for close-up detail families, and `_village_sig` / sea layout signatures exclude fine seasonal churn so 192 villages do not rebuild geometry every season.

3. **Close-up motion & ambient separation (`game/scripts/town_activity_view.gd`, `trade_view.gd`, `society_view.gd`)**:
   - `TownActivityView` (`CULL_KM = 65.0`, `MAX_ACTORS = 160`, `PER_TOWN_CAP = 24`) drives `_import_carts`, `_import_porters`, `_local_carts`, `_local_porters`, and `_villagers`. Import carts and import porters zero out immediately when storms close the port while local carts, workers, and villagers keep moving.
   - `TradeView` separates opposing sea lanes and swaps close-up overland route markers to `vehicles/wagon`.
   - Ambient motion in `game/assets/shaders/scenery.gdshader` (`LANTERN = 4096` glow, swaying drying nets, rocking open moored boats vs still beached boats) is kept separate from economic volume cues.
   - Close-up navigation polish in `game/scripts/region_view.gd`, `game/scripts/main.gd`, and `game/assets/shaders/cartographic_border.gdshader` lowers minimum zoom floor (`MIN_DIST = 0.0028`, `camera.near = 0.0002`) and fades cartographic borders cleanly at walking height.

---

## Verification & Visual Proof

### Automated Suites (`tools/ci.ps1` after final edits)

- **Repository hygiene**: `71` `sim/core` files verified free of Godot/bindings includes; `413` tracked paths free of generated build artifacts; `5` Git LFS fixtures materialized.
- **Native tests (`build/sim_tests.exe`)**: `272 passed | 0 failed | 38 skipped` (`836,214` assertions), including `TownFlow` unit coverage (`sim/tests/sim/trade_test.cpp`) and rebuilt v14 test saves (`sim/tests/data/near_life_level4.societas`, `sim/tests/sim/trade_scale_test.cpp`). C++ perf sanity: `Part 2 at 30 years/s: tick 4.01479 ms (worst 9.0302), snapshot 4.34019 ms`; `Part 2 at 1 year/s: tick 0.47465 ms (worst 2.43), snapshot 17.4679 ms`.
- **Bounds-checked C++ subset (`build/sim_tests_checked.exe`, `_GLIBCXX_ASSERTIONS`)**: `119 passed | 0 failed | 191 skipped` (`107,809` assertions).
- **Godot headless & rendered checks**: `smoke_test.gd` `PASS` (including `town asset kit loads all 7 families cleanly (7 checked)` and `SimCore.get_town_activity returns a Dictionary`) and `flow_test.gd` `PASS`.
- **Go launcher (`societas-launcher`)**: `TestFindGame` and `TestUnzip` `PASS`.

### Visual State Transitions, Parity, and Slow-Speed Motion (`game/scripts/town_shots.gd`)

Rebuilt Part 2 trade saves (`trade_y400_before_boats.societas`, `trade_y418_sea_open.societas`, `trade_y420_storms.societas`, `trade_y423_recovered.societas`) and captured matched labels-off stills + motion checks on frozen code:

- **Open sea trade (`trade_y418_sea_open.societas`, year `419`)**: `harbours={ 29: "busy", 131: "busy", 130: "busy" }` — moored boats, crane, import stacks, and dock-to-town import traffic active.
- **Storm closure (`trade_y420_storms.societas`, year `421`)**: `harbours={ 29: "idle", 131: "idle", 130: "idle" }` — zero offshore shipping, empty quay with beached boat, no import traffic, inhabited town continuing local work.
- **Save/reopen parity (`storms`, year `421`)**: `SAVE REOPEN PARITY: OK` (`before={ 29: "idle", 131: "idle", 130: "idle" } after={ 29: "idle", 131: "idle", 130: "idle" }`).
- **Slow-speed motion (`slow`, year `419`)**: `SLOW MOTION CHECK: ran_ok=true paused_ok=true d_trade=0.0146 d_town=0.0917`.
- **Viewer review package**: Rendered labels-off stills for open (`y419`), storm-closed (`y421`), storm-reopen (`y421`), and recovered (`y424`) beats plus a silent 12 s (`288` frames, `1280x708`, `24` fps H.264) `living_town_sequence.mp4` (`tools/encode_clip.py`). AI visual inspection verified the stills and frames; uncoached human viewer testing rests with the user on Windows.

---

## Matched Performance Benchmark

Measured uncontended with `tools/benchmark.ps1 -NoBuild -Windowed -Part2Only -Part2Save build\trade_y418_sea_open.societas -Only "1" -SegmentSeconds 10` (`AMD Ryzen 7 7800X3D`, `AMD Radeon RX 9070 XT`, `2560x1417`, Vulkan `1.4.359` Forward+ High, vsync disabled):

| Segment | Baseline avg / 1% low (`fps`) | After avg / 1% low (`fps`) | 1% low delta | `p50` (`ms`) | `gpu_ms` | Draw calls | Prims (`M`) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Part 2, 1 season/s, homeland | `129.2 / 29.5` | `147.8 / 40.8` | `+11.3` | `6.8 -> 6.3` | `6.32 -> 5.79` | `444 -> 404` | `9.36 -> 9.34` |
| Part 2, 1 year/s, homeland | `133.9 / 27.7` | `139.3 / 31.0` | `+3.2` | `6.4 -> 6.4` | `5.94 -> 5.83` | `443 -> 402` | `9.36 -> 9.35` |
| Part 2, 10 years/s, homeland | `99.0 / 9.0` | `107.1 / 10.7` | `+1.7` | `8.2 -> 7.3` | `7.29 -> 6.95` | `418 -> 369` | `9.52 -> 9.51` |
| Part 2, 1 year/s, rain armed | `119.6 / 40.7` | `130.6 / 41.8` | `+1.1` | `7.5 -> 6.9` | `6.68 -> 6.10` | `510 -> 456` | `9.56 -> 9.56` |
| Part 2, 1 year/s, river tool armed | `72.1 / 11.9` | `79.1 / 15.0` | `+3.1` | `10.9 -> 10.4` | `9.33 -> 8.94` | `520 -> 474` | `9.58 -> 9.57` |
| Part 2, 1 year/s, close-up | `104.7 / 17.4` | `117.4 / 22.1` | `+4.8` | `8.3 -> 7.3` | `7.35 -> 6.72` | `446 -> 414` | `9.90 -> 9.87` |
| Part 2, 1 year/s, regional | `131.8 / 44.7` | `133.4 / 46.7` | `+2.0` | `6.8 -> 6.8` | `6.24 -> 6.16` | `442 -> 395` | `9.59 -> 9.57` |
| **Overall** | **`112.9 / 15.7`** | **`122.1 / 18.0`** | **`+2.3`** | **`7.2 -> 6.8`** | — | — | — |

Notes:
- The `10 years/s, homeland` segment retains an inherited simulation group-expansion frame spike (`142 -> 192` groups, max frame `179.7 ms` vs `349.0 ms` on baseline).

---

## Known Limits & Remaining Work

- Human uncoached playback of the rendered stills and `living_town_sequence.mp4` on Windows still needs Connie's eyes before final PR merge approval.
- Multi-branch merge conflict reconciliation across the four concurrent sprint PRs is left to the downstream integration pass.

## After the merge

Merged into `main` first (Dec 8, 2026). Later merges changed three things this report describes:

- `TownFlow` also counts goods that arrived and left by river (`season_river_in`, `season_river_out`), from Rivers That Matter. Dock carts still follow only the harbour's sea counts.
- The hearth of Before the First Village has its own shader bit (16384), so it no longer shares `LANTERN` (4096).
- Since the world opens with bands, the default world's first harbour trades about year 550; the town-flow test runs until a harbour carries goods.
