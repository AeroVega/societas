# Lakes and Inland Seas

Status: implemented as an additive layer over the existing lakes (branch `t3/brainstorm-lakes-inland-seas`).
The equilibrium lake levels first planned here are deferred (see [Why equilibrium levels wait](#why-equilibrium-levels-wait)).

## Goal

Turn lakes from isolated drainage cell flags into connected water bodies that:

1. **Look good on the globe and up close** (priority 1): flat water surfaces clipped against the terrain, organic shorelines, natural islands, zoom-out culling for small lakes, size-scaled waves, fresh and salty tints, salt-crust rings, dry salt pans and seasonal ice.
2. **Play a real role in settlements, trade and harbors** (priority 2): boat-building and full harbors on large lakes whatever their salt, sailing across them, and river routes that cross a lake between its inlets, its outlet and its shore villages.
3. **Follow the climate's equilibrium** (priority 3): deferred. Closed basins would settle below their rim and swallow their rivers, and shores would move with the climate.

## Classification

`Drainage::water_bodies` joins touching lake cells (`Drainage::lake`) into bodies.

- **Size and salt** set the kind:
  - Small and fresh: `Lake`
  - Small and salty: `SaltLake`
  - Large and fresh: `GreatLake`
  - Large and salty: `InlandSea`
- **Size alone** governs waves and full harbors (`area_km2 >= drainage::kLargeLakeKm2`, 25,000 km2).
- **Salt** follows the rule the shores already use: a lake in country drier than `drainage::kSaltLakeRainMm` (500 mm) is salt, so a lake looks salty where its shore gives salt.
- **Salt pans** are the dry hollows that hold salt by `holds_salt` (the rule the land tools and the hardship survey use for buried salt). They are drawn as alkali flats and give no salt until the player reveals it.

## Architecture

### 1. Hydrology (`drainage.h`, `drainage.cpp`)

- The lake mask, the fills and the flows are unchanged: a hollow filled at least `kLakeDepthM` deep holds a lake where water reaches it, and the lake loses what the air takes beyond its rain. Every other system reads these, so they stay the one source of truth.
- After the flows, touching lake cells are joined (union-find, rooted at the smallest cell for a stable order). Each `WaterBody` records its cells, area, surface (the hollow's spill level, the highest fill among its cells), floor, volume, depths, inflow, evaporation, outlet and outflow. A body is `closed` when the air takes all that flows in.
- `lake_id` maps each cell to its body. `large_lake(c)` and `salt_lake(c)` answer for a cell.
- `Drainage::fingerprint()` mixes `lake_id` and each body's kind, surface and salinity, so the lake texture refreshes when the lakes change.

### 2. Trade, ports and settlements (`society.cpp`, `economy.cpp`)

- `LandYield::large_lake_shore` marks a shore on a large lake or inland sea. Such a shore counts as a port for boat-building, so a people on a great lake can learn to sail.
- `SocietyWorld::trade_step` treats a large lake as open water (`economy::kSailDays`) for a people who sails, and as impassable for one who does not.
- `append_surface_links` and the sea-route port cells treat large lakes as open water, so ports on opposite shores get direct `TravelMode::Sea` links.
- `append_river_links` steps between neighbouring cells of the same lake, and between a lake and a lakeside village, so river routes cross a lake from any inlet to its outlet or to any village on its shore.
- `TravelMode` stays `{Land, River, Sea}`, so saves need no new version.

### 3. Globe and region rendering (`sim_runner.cpp`, `sim_core.cpp`, `globe.gd`, shaders)

- `data_lake` (`RGBAH`, keyed and synced like `data_known`):
  - `r`: the water surface (m), also carried onto dry bank and island cells next to a lake (`elev >= surface_m`) so the flat sheet clips cleanly against rising ground.
  - `g`: salinity (0 fresh, 0.5 to 1 salty).
  - `b`: `log10(area_km2)` of the body (or of the connected salt pan), for wave strength and the far fade.
  - `a`: presence (1 standing water, 0.25 salt pan, 0 bank).
- `globe_body.gdshaderinc` lifts lake vertices to the surface. `region_body.gdshaderinc` reads the three district cells' lake texels in `fragment()` (no new varyings) and keeps the raw `v_elev` for depth.
- In the close-up region the lake is drawn after the ground layers (slopes, fields, tracks, surface detail) and `regional_colour`, matching the globe's order, so none of them shows through standing water; the haze and aerial perspective still apply on top.
- Beer-Lambert depth tint, fresh blue-green or mineral turquoise, a salt-crust ring above salty shores, alkali salt pans, size-scaled waves and foam, seasonal ice, and a far fade for small lakes.
- River ribbons skip the interior edges of a lake.

## Why equilibrium levels wait

The first version of this sprint replaced the lake rule with equilibrium levels. Each depression found the level at which inflow equals evaporation, and closed basins held their water below the rim with no outflow. It worked as hydrology, but it changed the world, not only its lakes:

- The hardship survey reads the drainage's fresh water and salt (`hardships.cpp`) to judge how hard a world is, and that judgement sets how long the eons run before the first tool users (`plan_eons`).
- On seed 1 the new lakes and salt moved the arrival by about 2 million years. A different commit moment settles a different climate, so rain, rivers and harvests changed across the planet.
- The scripted seed-1 openings in `society_test.cpp` then failed: the Flame's goal of 90 fed became out of reach at any handoff timing (72 to 79), the shared fire's first gift went from the homeland outward instead of home, and steered weather fell on other villages.

The additive version keeps the lake mask, fills, flows and salt rule exactly as they were. Seed 1 commits at the same moment with the same state hash as before the sprint, and the scripted openings are unchanged. Equilibrium levels remain on the [roadmap](../../ROADMAP.md): they need the openings re-authored with them.

## Lakes on the drawn land (December 22, 2026)

The owner saw a scrubland town standing in lake water. No village in either review save (`libam`, `planetwide_seed1_y1300`) stood on a lake cell: the simulation was right and the picture wrong. The water was drawn at each hollow's spill level, its highest possible one. Of the dry shore cells, 32% in one save and 25% in the other lay below that level, among them the homes of 14 and 74 villages, and the shader painted them as water. The shorelines also followed the cells' edges, and the water was paint on sloping ground.

`sim/lake_water.h` now stands between the drainage and the view. It reads the drainage and changes nothing in it, so the arrival, the openings and old saves are untouched.

- **One level per lake that its shores can hold** (`drawn_lake_level`): the level that leaves the least dry ground under water and the least lake bed above it, never above the spill level.
- **A shoreline** half way between a wet cell and a dry one, bent into bays, headlands, spits and islands by the terrain's own noise. A wet cell is wet at its middle and a dry one dry.
- **Ground shaped to it** (`lake_ground`, in `build_terrain_tile`): a shelf and a bed under the water, a low shore flat beside it, and the land's own relief 11 km back. The water's surface is flat.
- **One answer to "is this dry?"** The height that placement reads is below the sea's level inside a lake, as it is in the sea. Village sites, houses, trees, fields' furniture and boats all follow from it with no rules of their own. A lake village may take a site by the water, and boats float at their lake's level.
- **Its look** (`lake_paint.gdshaderinc`): water by depth, climate and salt, the sky in it, wind lanes, surf on wide lakes, reeds, shingle, salt strandlines, and ice. Salt pans are white on the floor of a hollow and break into patches above it.

## Verification

- `drainage_test.cpp`: the new case checks that every body's cells are lake cells with its id, that every lake cell is in a body, that kinds follow size and salt, that `closed` matches zero outflow, that a wet basin holds one open, fresh great lake with a dry island standing above it, and that a dry basin's lakes are salty.
- `river_trade_test.cpp`: a great lake's shore is a lake shore and a large-lake shore, gives no salt, blocks a people who cannot sail and opens to one who can.
- `society_test.cpp`: all 23 cases pass unchanged; seed 1 commits at 4,435,354,588 years with `main`'s state hash.
- `lake_water_test.cpp`: a lake whose shore cells lie below its spill level leaves them dry, every wet cell is wet and every dry neighbour dry at its middle, the water is flat, the ground is under it on one side of the waterline and above it on the other, neighbouring tiles agree, and tiles out of a lake's reach are unchanged.
- Godot smoke and flow tests pass. They run headless, so they do not compile or show the lake shaders.

## Known limits and remaining work

- Equilibrium lake levels (see above).
- On a level-6 grid a single cell is about 12,000 km2, so any two-cell lake counts as large there; the game's finer grids draw the line closer to real great lakes.
- The drawn level is a fit to the cells, not a water balance: a lake does not rise or fall with the climate.
- Where a lake's cells and its dry shores disagree by more than the fit can settle (3% of shore cells by over 50 to 140 m), the shore is a steep bank.
- `--legacy-surface` builds its ground without rivers cut into it, but with the same lakes.
- Part 1's planet preview builds no lake texture.
- Named lakes in the chronicle are a natural follow-up.
