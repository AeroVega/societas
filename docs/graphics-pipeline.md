# Planetary Graphics & GPU Data Pipeline (Godot 4.7 Forward+)

This document summarizes the four-pass graphics upgrade implemented across the Godot 4.7 Forward+ renderer and C++ GDExtension (`SimCore`).

## Quality presets and the renderer (Sprint 12)

- **Vulkan through Forward+:** `project.godot` sets `rendering_device/driver` and `driver.windows` to `vulkan`, with no Direct3D 12 fallback. The benchmark reports the driver the game actually got.
- **Three presets** (`game/scripts/graphics_quality.gd`, the one table): Low, Medium and High, chosen in Options. High is the default and the look the passes below describe; the values in Pass 3 are High's. Low renders 3D at 75% and upscales with FSR, uses 2048-texel shadows with two splits, no MSAA, no ambient occlusion or indirect light; Medium uses 2048-texel shadows, 2× MSAA and ambient occlusion, without indirect light. `"scenery_range"` scales scenery, place, activity, trade, and cluster handoff distances (`0.65`, `0.85`, `1.0`) without dropping any family, and all three presets are benchmarked along the far-view paths.
- A new knob is one more entry in the table plus one line in `apply()`, or in the view that reads it.

## Sprint 14: believability

Scenery and places stand only on land as drawn, off the drawn rivers (`river_mask.gd`); models keep one size at every zoom (no camera-height scaling in `scenery.gdshader`); overlays rest quietly and the one under the pointer lights (`SocietyView.set_focus`). See [the sprint note](sprints/reports/graphics-believability.md).

## A Believable Landscape

The regional surface shades river water from the same reach segments that keep scenery clear. An indexed grid lets the shader sample neighbouring segments at a junction and fade the channel into coastal water. Seasonal flow still drives water colour and surface detail. The regional forest pattern uses the same biome density as the tree placements, and crowns change mesh at staggered distances. See the [sprint report](sprints/a-believable-landscape.md).

## Far-View Scenery

Every asset family extends cleanly to oblique horizon and pulled-back views without popping or regressing frame times (`scenery_range`: `0.65` Low, `0.85` Medium, `1.0` High). `boulders` gain low-poly `CARD` meshes handing into rocky talus/scree (`region.gdshader` / `planet_surface.gdshaderinc`); `PlacesView` pairs tiered `fade_out` `LOD1` MultiMeshes (kept static with `Node3D.visible` tier culling) with a single-draw `FarRoads` ribbon (`far_road.gdshader`) and season-synced `4.8 km` quilted fields; `TownActivityView` and `TradeView` shed the close-up `zoom_band` cliff via paired `LOD0`/`LOD1` MultiMeshes; `Settlements` and `Marks` blend cleanly at regional distance (`settlement_cluster.gdshader`, `far_mark.gdshader`); `SceneryView` uses 6-plane frustum culling and staggered per-frame uploads; and `Globe` renders an altitude-gated daylight `HorizonSky` dome (`horizon_sky.gdshader`). See the [sprint report](sprints/far-view-scenery.md).

## A Richer Landscape

The ground and its rocks and plants follow a decoration-only field, the [ground kind](ground-kind.md) (`ground_kind.gd`): eleven kinds per display cell (loam, peat, sand, salt, sandstone, limestone, granite, basalt, moraine, alluvium, shingle) from height, slope, annual temperature and rainfall, ice, volcanoes and big rivers, plus a per-cell wetness ranked within the cell's biome. It is computed on a worker thread and is the same after every reload.

- **Terrain**: `region.gdshader` is a thin wrapper around `region_body.gdshaderinc`; `planet_surface.gdshaderinc` colours and textures the ground by kind (soft grass patches and tufts, salt crust, sand ripples, strata, black volcanic shores, cool snow with ripples) and `river_water.gdshaderinc` adds turquoise water, bank foam and gravel banks. The globe draws the kinds too, one colour a vertex (`ground_far`), so the ground varies to the horizon; the patch draws them in full to its edge. Beyond the placed boulders, small lit stones (`far_stones`) stand on stony ground out to the horizon. Low's globe stays plain. On Low the region uses `region_plain.gdshader` (`PLAIN_GROUND`), which compiles the ground as it was before the kinds; `RegionView` swaps the shader on `Game.settings_changed`.
- **Scenery**: `SceneryView` places rocks (`boulders`, `outcrop`, `basalt`, `arid_rock`, `coast_rock`, `scree`, `bank_stones`) and ground cover (`grass`, `flowers`, `shrub`, `reeds`, `cactus`, `deadwood`) by kind, biome, slope, height, shore, river banks and wetness. Rocks have `LOD0`, `LOD1` and `CARD`; cover and bank stones have `LOD0` and `LOD1` (ending at 28 and 86 km on Medium and High, 26 and 70 km on Low, each times the preset's `scenery_range`) and hand over to the ground's own tuft shading. Trees and rocks at `LOD0`/`LOD1` cast the sun's shadows; cards and cover do not. Empty MultiMeshes are hidden (their custom AABB spans the planet, so culling never drops them). Tile scan, rebuild and upload are sliced across frames.
- **Light**: near the land the sun is warmer, the shadow fill cooler and the grade richer, easing back to the orbit look with altitude; the directional shadow uses four cascades (two on Low) whose splits follow the camera's distance as it comes down to the land, blending continuously with no change of mode, with a tight depth range over the land so tree-sized casters show.
- **Art**: the families are built by `game/assets/art/src/societas_art.py` (`build.py`, background Blender), with each `.blend` kept beside its `.glb`.

See the [sprint report](sprints/a-richer-landscape.md).

## A Wider World

More kinds of model, chosen where the game already places one, so the count of placed models does not change; only which model stands there.

- **Trees**: five species (`tree_birch`, `tree_willow`, `tree_cypress`, `tree_baobab`, `tree_kapok`; three ages, `LOD0`, `LOD1` and `CARD` each; `LOD0` 113 to 680 triangles against the broadleaf's 226 to 958, `LOD1` 46 to 130, cards of at most 16 faces) stand in for a share of the trees `scenery_view.gd` `PLANTS` already places (`SWAPS`): birch for some conifers and broadleaves in tundra, boreal forest, grassland and temperate forest; cypress for scrub in the dry lands and shrubland; baobab in savanna; kapok in seasonal and tropical forest; willow for a share (`WILLOW_SHARE`) of the broadleaves within `WILLOW_KM` of a river in grassland, temperate forest, shrubland and seasonal forest. A tree is placed and fitted (`SimCore.scenery_fit_tile`) as its own family, carrying its species in flag bits 20 to 22; `split_species` moves it to the species' mesh after the fit. Where trees stand and how many is therefore unchanged. The fit keeps the first of two overlapping models, in the order `fit_order` gives, and its `sort_custom` is not stable: with the species keys in the sort, the tree families came out in another order and conifers won overlaps broadleaves used to win, so most broadleaves in a view turned to conifers. The species keys stay out of the sort and follow it; the smoke test checks that they leave the order as it was. Clearance around villages and roads (`scenery_filter_clearances`) then uses the species' own bounds. Birch and willow turn in autumn like the broadleaf.
- **Craft tier**: `PlacesView.craft_tier(g)` reads a village's practices, its people's polity and its settlement level (all in its layout signature, so a change lays the village out again) as 0 (simple), 1 or 2 (skilled).
- **Homes**: `PlacesView.home_variant` swaps a home the village's size chose: pit houses (`hut/pit`) for simple villages in the cold, stilt huts (`hut/stilt`) by rivers and in rainforest, longhouses (`town_house/longhouse`) in simple and middling villages short of the largest towns, two-storey houses on dressed stone (`town_house/two_storey`) in skilled ones. Both new house types come in the four roof forms. Skilled farming villages keep their grain on staddle stones (`granary/staddle`).
- **Harbours**: `harbour_boat` and `harbour_cart` choose dugouts, reed boats (arid coasts) or outrigger canoes (tropical coasts) for simple ports, a cog leading a skilled port's boats, and a travois, sledge (cold) or ox cart for the quay's handcart. Harbours lay out again when trade or the land changes, not when a village's tier does, so a port can show its old craft for a while.
- Trade traffic (the sailing boats, wagons and river skiffs that `SimCore.step_trade_traffic` moves) still draws one model each.

## Built From the Land

Homes, granaries and ships drawn from building traditions across the world, chosen by what a village's land gives it, again only in place of a model the village already places. Each model's comment in `societas_art.py` names the traditions it draws on; none copies a single building. The people's colours still apply (daub takes their wall colour, thatch their roofing, paint their trim, cloth their accent).

- **Models** (`LOD0` 141 to 442 triangles, `LOD1` 27 to 214): huts `earth_dome` (coiled earth shell), `rondavel` (daub drum under a grass cone), `yurt` (felt over a lattice), `hide_tent` (hide cone over crossed poles), `beehive` (corbelled drystone); town houses `adobe` (terraced earth with vigas), `sahel` (earth with buttress pinnacles and toron), `windcatcher` (plastered brick with a wind tower and a dome), `plank` (cedar plank house with a painted front and a carved pole), `upswept` (timber frame on a stone plinth under swept eaves), `saddle` (house on posts under a saddle roof), `maloca` (great communal house of palm thatch), `fieldstone` (drystone walls, stone gables, grass roof); granaries `mud_hat` (clay bins under thatch hats) and `rice_barn` (raised store with rat guards); boats `dhow`, `junk` and `kayak`.
- **Choice**: `PlacesView.local_home` reads the village's biome, its people's wall material (`PeopleLook.wall_kind`, which the sim sets from the homeland's rain, warmth and stone), whether the village is short of timber (its `stone`) and its way of life. Herders on the steppe live in yurts, hunters and reindeer herders in the north and hunters on the plains in hide tents; dry lands and mudbrick peoples build earth domes, adobe, and (skilled) wind-tower or Sahel houses; stone where timber is short gives beehive huts and fieldstone houses; savanna and seasonal forest raise rondavels; the rainforest has malocas where craft is simple and saddle roofs as it grows; the temperate rainforest builds plank houses and skilled temperate and seasonal forest villages build under swept eaves. Each rule takes a share of the homes, so a village mixes its own kind with the local one. When no local rule applies, `home_variant` decides as before. `HOME_SCALE` sizes each model to about the ground of the home it replaces. `local_granary` gives rice barns in the wet tropics and clay bins in the dry lands and savanna; `harbour_boat` gives kayaks in the north, and a dhow (dry and savanna coasts) or junk (tropical forest coasts) in place of the cog.
- The people's wall material (its style key), the village's stone and its way of life are in its layout signature (`SimCore::places_diff`), so a change of any lays the village out again; the biome is not, so a biome that the climate shifts shows at the village's next layout. The smoke test walks every input and checks that each model the rules can return loads.

## Pass 1 — Procedural Triplanar Terrain & Bathymetric Water

- **`game/assets/shaders/planet_surface.gdshaderinc`**: Shared spatial surface module included by both `globe.gdshader` and `region.gdshader`.
  - **World-space triplanar mapping**: Samples seamless, mipmapped `FastNoiseLite` textures (`terrain_noise_tex` packing 5-octave FBM, 4-octave Ridged, and fine grain in RGB; `terrain_normal_tex` and `water_normal_tex` generated once at startup in `Globe._build_procedural_noise_textures()`). Scales blend smoothly across macro (`11×`), meso (`58×`), and close-up micro (`310×` / `440×`) detail driven by `u_camera_altitude`.
  - **Whiteout triplanar detail normals**: Perturbs macro slope normals along mountain ridges, cliffs, and river valleys with zero polar pinching or UV seams.
  - **Elevation, moisture, and slope blending**: Smoothly blends coastal sand & wet tidal flats, arid sedimentary strata, alpine cliff rock (driven by radial slope `1.0 - dot(macro_nw, up)`), slope-modulated snow accumulation, and vegetation (preserving Societas's rule that green appears only where life has arrived).
  - **Bathymetric ocean & coastline**: Beer-Lambert exponential depth absorption (turquoise coastal shelf → pelagic cerulean → deep navy abyss), dual-layer counter-drifting animated normal-mapped ripples scaled by `u_zoom_blend` and advected by local currents/wind, Schlick Fresnel atmospheric sky reflections, and organic breaking shoreline foam at regional/close-up zoom.
- **`game/assets/shaders/globe.gdshader`** & **`game/assets/shaders/region.gdshader`**: Shaded spatial shaders using a custom `light()` block (`apply_planet_directional_light`) with real `DirectionalLight3D` soft PCF shadow `ATTENUATION`, atmospheric Rayleigh sun transmission, and GGX specular water glint. Data overlays (`overlay != 0`) and even-lighting mode bypass PBR shadows cleanly via `EMISSION` so scientific overlays stay accurate and readable.

## Pass 2 — Zoom-Adaptive Civilization & Hex Overlays

Global shader uniforms declared in `game/project.godot` and updated every frame in `Main._sync_lighting_and_globals()` via `RenderingServer.global_shader_parameter_set`:
- `u_camera_altitude` (`float`): Camera altitude above the unit sphere (`0.004` close-up → `5.0` orbital).
- `u_zoom_blend` (`float`): Continuous `0.0` (regional/close-up) to `1.0` (planetary/orbital) blend factor.
- `u_planet_time` (`float`): View animation time (respects pause and reduced-motion settings).

Cartographic shaders & batching (`game/scripts/society_view.gd`):
- **`game/assets/shaders/cartographic_territory.gdshader`**: Border-weighted inner territory wash (richer near frontiers, airy over interiors so terrain stays readable) with anti-aliased world-space diagonal hatching on shared/contested land.
- **`game/assets/shaders/cartographic_border.gdshader`**: Soft glowing cartographic ink lines with dark contrast drop-halo and subtle HDR planetary bloom accents. Border edges are chained per people and softened with a single light Chaikin corner-rounding pass (`0.22 / 0.78`).
- **`game/assets/shaders/settlement_cluster.gdshader`**: Single batched `MultiMeshInstance3D` combining an organic low-poly miniature hamlet cluster (`UV.y <= 0.5`: 7 varied pitched-roof structures rooted into slopes, warm dusk/night hearth light) with a soft-edged orbital cartographic medallion (`UV.y > 0.5`) that cross-fade smoothly via `u_zoom_blend`.
- **`game/assets/shaders/trade_route.gdshader`**: Animated directional trade-flow pulses at planetary zoom narrowing into crisp cartographic dashed roads/trails hugging the terrain at regional zoom.
- **Anti-aliased hex contour lines**: Computed zero-draw-call in `region.gdshader` directly from `CUSTOM1.xyz` 3-cell barycentric weights (`hex_contour_mask`), hugging the exact 3D terrain normal at regional zoom.

## Pass 3 — Planetary Lighting & WorldEnvironment Stack

Configured in `game/scripts/main.gd` (`_setup_environment`, `_sync_lighting_and_globals`) and `game/project.godot`:

| Node / Property | Value | Purpose |
|---|---|---|
| `DirectionalLight3D` (`SunLight`) | `light_energy = 2.05`, `light_color = Color(1.0, 0.965, 0.91)` (sky-tinted) | Grazing solar relief & terminator gradient |
| `directional_shadow_mode` | `SHADOW_PARALLEL_4_SPLITS`, `blend_splits = true` | 4-split PSSM cascades across planetary & regional scales |
| `directional_shadow_max_distance` | `lerpf(0.35, 5.5, u_zoom_blend)` | Concentrates shadow texels on ridges in close-up |
| `project.godot` PCF shadows | `size = 4096`, `soft_shadow_filter_quality = 3` | Soft Medium PCF filtering |
| `Environment.tonemap_mode` | `TONE_MAPPER_ACES`, `exposure = 0.98`, `white = 6.0` | Filmic highlight roll-off without clipping snow/clouds |
| `Environment.glow_*` | `enabled = true`, `blend = SCREEN`, `hdr_threshold = 1.22`, `intensity = 0.34`, `strength = 0.68`, `bloom = 0.06` | Subtle HDR bloom on sun, atmospheric rim, lava, and borders |
| `Environment.ssao_*` | `enabled = true`, `radius = clamp(alt * 0.042, 0.0035, 0.055)`, `intensity = 1.35`, `power = 1.8`, `half_size = true` | Terrain valley & mountain crevice depth |
| `Environment.ssil_*` | `enabled = true`, `radius = clamp(alt * 0.095, 0.008, 0.12)`, `intensity = 0.42`, `half_size = true` | Subtle indirect terrain bounce light |
| `game/assets/shaders/atmosphere.gdshader` | Rayleigh Fresnel limb + sunset terminator scatter + Henyey-Greenstein Mie solar aureole | Horizon rim-light shell (`radius = 1.036`) |

## Pass 4 — Zero-Allocation C++ GDExtension Data Pipeline

Implemented in `sim/core/include/societas/sim/sim_runner.h`, `sim/core/src/sim/sim_runner.cpp`, `sim/bindings/sim_core.h`, and `sim/bindings/sim_core.cpp`:

1. **Snapshot Pool Reuse & Per-Hex Civilization Texture `H` (`RGBA8`, `2048 × H`)**:
   - `build_snapshot()` reuses pooled snapshot buffers (`texture_a`–`texture_h`) on the background simulation thread.
   - `texture_h` packs per-hex `culture_id` (`R`), `secondary_culture_id` (`G`), log-normalized `population_density` (`B`), and territory/border/contested/war flags (`A`), rebuilt only when its hash key changes.
2. **Zero-Allocation Persistent GPU Staging Channels (`SimCore::sync_gpu_textures`, `sync_gpu_texture_g`, `sync_gpu_texture_h`)**:
   - `SimCore` retains persistent `PackedByteArray` staging buffers and `Ref<Image>` wrappers (`gpu_a_`–`gpu_h_`) allocated once per grid resolution.
   - Steady-state ticks copy directly into `staging.ptrw()` (`std::memcpy`), update the persistent `Image` (`set_data`), and call `ImageTexture::update(image)` in place without allocating per-tick byte arrays, recreating GPU textures, or performing GPU readbacks.
3. **Zero-Allocation Bulk `MultiMesh` Buffer Sync (`SimCore::sync_settlement_multimesh`)**:
   - Writes all settlement 3×4 transforms (deterministically rotated per cell and aligned to the radial normal), status RGBA colours, and `INSTANCE_CUSTOM` metadata (`20 floats/instance`) into a persistent `PackedFloat32Array` and uploads in one `MultiMesh::set_buffer()` call.
