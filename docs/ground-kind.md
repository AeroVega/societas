# The ground kind

The ground kind is one kind of ground per display cell, derived from slow, real fields of the snapshot. The terrain shader colours and textures the ground by it, and the scenery chooses rocks and ground cover by it. It is decoration only: the simulation never reads it, saves never hold it, and it has no gameplay meaning. It was added in [A Richer Landscape](sprints/a-richer-landscape.md) so that [Reading the Rock](sprints/reading-the-rock-kickoff.md) can later tie deposits to it.

Code: `game/scripts/ground_kind.gd` (`class_name GroundKind`). Shaders: `ground_weights` in `globe_common.gdshaderinc`, the `GroundMix` helpers in `planet_surface.gdshaderinc`.

## The kinds

The enum order is fixed: kinds may be appended, never reordered or renumbered.

| # | Kind | Where | What it looks like |
|---|------|-------|--------------------|
| 0 | `LOAM` | Everything not caught by another rule | Soil coloured by the climate: pale where dry, dark where wet, red-brown in the wet tropics, grey-brown in the cold, varying by region |
| 1 | `PEAT` | Wet, cool flats | Near-black soil, mossy grass |
| 2 | `SAND` | Dry flats; low shores that are neither cold, steep nor wet; the sea floor away from volcanic coasts | Pale sand with wind ripples across the wind |
| 3 | `SALT` | The driest, flattest, lowest, warm ground, inland pans and coastal sabkhas alike | White crust cracked into polygons about a kilometre across (stylised so the near views can read it); few plants |
| 4 | `SANDSTONE` | Steep or high rock where it is dry; dry slopes | Buff to red rock with strong strata bands |
| 5 | `LIMESTONE` | Steep rock (and steepish slopes) where it is warm and wet | Pale grey rock with strata bands |
| 6 | `GRANITE` | Other steep or high rock; bedrock under ice sheets; cold steep ground | Grey rock, faint banding |
| 7 | `BASALT` | Near a volcano or hotspot; volcanic coasts, their low hinterland and their sea floor | Near-black ground with ropy flows; black sand on the shore; few plants where it is dry |
| 8 | `MORAINE` | Cold or long-snowy ground that is not steep | Grey till strewn with stones, thin grass |
| 9 | `ALLUVIUM` | Flat ground on a big river's plain; wet low coasts and river mouths | Brown silt, darker where wet |
| 10 | `SHINGLE` | Steep or cold shores; steep sea floor | Grey pebbles |

## Inputs

All from the snapshot, read once per computation:

- Height above the sea (texture A's elevation minus `params.ocean_level_m`).
- Slope: the length of texture C's east and north slope (m per km, a cell's mean).
- Annual mean temperature (texture B, channel 3) and annual precipitation (texture C, channel 2). Not the season's values.
- Mean ice and snow cover (texture A, channel 3).
- Volcanic influence: distance to the volcanoes and hotspots of `SimCore.plate_info()` (1 at the site, 0.7 at 45 km, falling to 0 at 130 km). A world without plates has none. Texture E's ash is not used: it is airborne ash that comes and goes with eruptions, and the ground kind must not change with time.
- Volcanic reading: the sim's own volcanic value (`SimCore.ground_at`'s `volcanic`): 1 at an arc volcano, 0.75 at a rift and 0.6 at a hotspot volcano, falling to 0 at 150 km. The sim reads it on its plate grid, whose cells lie about 110 km apart, so a display cell gets the value of the plate cell around it. `ground_kind.gd` matches that from the volcano list, counting each distance 55 km shorter, rather than calling `ground_at` (about 40 µs a call) for every cell.
- Big-river influence: the cells a reach of `SimCore.get_rivers()` with an annual flow of 0.5 km³ or more runs through, and one plain's width either side (0.35 to 1, more for bigger rivers).

## Rules and thresholds

The rules run in this order for each cell; the first that matches decides. The constants are at the top of `ground_kind.gd`.

1. Under the sea: `SHINGLE` if the slope is at least 10 m/km; `BASALT` if the volcanic reading is at least 0.2 (black sand continues under the water); otherwise `SAND`.
2. Volcanic influence at least 0.62 (within about 45 km of a volcano or hotspot): `BASALT`.
3. Mean ice at least 0.6: `GRANITE` (bedrock under the sheet; the shader draws snow over it).
4. Big-river influence at least 0.35, slope under 8 m/km, mean ice under 0.45 and at least 30 m above the sea: `ALLUVIUM`.
5. Annual temperature under −1.5 °C or mean ice at least 0.45: `GRANITE` if the slope is at least 15 m/km, otherwise `MORAINE`.
6. Slope at least 10 m/km or height at least 2,600 m: `SANDSTONE` below 450 mm a year; `LIMESTONE` at 6 °C or warmer, 650 mm or wetter and below 2,600 m; otherwise `GRANITE`.
7. Under 120 m above the sea with a volcanic reading of at least 0.2: `BASALT` (a volcanic coast and its low hinterland, as on Iceland's and Hawaii's shores).
8. Under 180 mm a year, slope under 0.9 m/km, under 700 m and above 0 °C: `SALT`. This comes before the shore rule, so a coastal sabkha is salt too.
9. Under 60 m above the sea: `SHINGLE` if the slope is at least 4 m/km or the temperature under 4 °C; `ALLUVIUM` if a big river reaches it or 1,400 mm or wetter; otherwise `SAND`.
10. Under 300 mm a year: `SAND` if the slope is under 5 m/km; otherwise `SANDSTONE`.
11. 800 mm or wetter, under 10 °C and slope under 5 m/km: `PEAT`.
12. Slope at least 6 m/km, 6 °C or warmer and 650 mm or wetter: `LIMESTONE`.
13. Otherwise `LOAM`.

On the reference save (`docs/sprints/far-view-scenery/far-view-y420.societas`, 655,362 cells, 195,488 on land) the land splits into 53,499 loam, 35,937 sand, 32,613 granite, 24,388 sandstone, 17,798 moraine, 11,289 salt, 7,392 limestone, 5,079 peat, 5,058 alluvium, 1,926 basalt and 509 shingle.

## Determinism and when it changes

The kinds and the wetness depend only on the snapshot's fields, its volcanoes (`SimCore.plate_info`), its grid and `SimCore.map_samples`, so the same save gives the same bytes after every reload (the flow test loads a save twice and compares `cells()` and `wetness()`). They are recomputed only when this key changes: the planet serial, the grid generation, the cell count, the land serial (reshaped land), the number of river moves, the tectonic serial (edited plates), the sea level and the seed. They do not follow the seasons or the slow drift of the annual climate, so the same place always looks the same during a session. A save made later in a session can carry a slightly different annual climate, so a kind near a threshold can differ between a long session and a reload of a later save; the rules use broad thresholds to keep that rare.

## API

- `GroundKind.request(sim, state)` and `GroundKind.poll()`: compute the kinds and the wetness on a worker thread when the key changed (about 0.7 s on 655,362 cells). `request` reads the snapshot on the main thread (about 50 ms on the reference save, including the first read of a grid's triangles; SimCore's getters are not thread-safe) and returns false when it could not start yet, so the caller asks again; `poll()` installs the result on the main thread and returns true when new kinds went in. `RegionView` uses these in Part 2.
- `GroundKind.cells()` (a `PackedByteArray`, one byte a display cell; pass it into worker jobs rather than calling the statics from a thread), `GroundKind.serial` (bumped on every install), `GroundKind.NAMES`, `GroundKind.forget()` (a new planet or the view closing: waits for a computation still running and drops it, clears the cells and the texture, and the next request computes afresh). After a load, `RegionView` does not offer the old planet's snapshot, which main still holds until the new one arrives.
- `GroundKind.wetness()`: a `PackedByteArray`, one byte a display cell, computed in the same worker pass and installed with the kinds (so it changes only with their key and `serial`, and `forget()` clears it). On land it is the cell's annual precipitation ranked among the land cells of its own biome on this planet: 0 the driest of that biome, 255 the wettest, so a dry patch of temperate forest and a wet one differ, not only desert and rainforest. The rank is then averaged half and half with the cell's land neighbours (the grid's triangles, from `SimCore.get_smooth_mesh_arrays`, read once per grid), so it varies over tens of km without steps. The sea is 128, a value no land cell takes (a land rank that rounds to 128 is stored as 129). Inputs: texture C's annual precipitation and texture B's biome id; the histogram's bins are 10 mm wide. About 400 ms on the worker on 655,362 cells. Empty when `cells()` is.
- `GroundKind.texture()`: an RGBA8 texture laid out like the snapshot's data textures (cell `c` at `(c % 2048, c / 2048)`): R the kind, G the biome id, B volcanic influence, A big-river influence. `RegionView` binds it as `data_ground` with `ground_on = 1` on the globe's and the region patch's materials.

In the shaders, the region patch blends its three cells' kinds per vertex into one-hot weights (`v_ground0` to `v_ground2`; the unused fourth slot of `v_ground2` carries the volcanic influence), so each fragment has a smooth mix; `ground_sharpen` then nudges each weight by its own noise and renormalises, so kinds meet along ragged lines instead of soft hexagons. The globe draws the kinds too, so the ground varies out to the horizon: it is seen from far off and its mesh is dense, so its vertices work out only the bare ground's colour and rock share (`ground_far`, one `vec4` varying, passed through `ground_mix_far`) and it skips the fine patterns. The patch draws its full kinds out to its edge with no fade, and the globe's far form takes over beyond it. On Low the globe stays plain (`RegionView` sets `ground_on` to 0 there), as does the patch (`region_plain`). With `ground_on = 0` all weights are zero and the ground keeps its earlier colours.

On the Low graphics preset the patch draws no kinds either. `RegionView` gives its material `region_plain.gdshader`, which defines `PLAIN_GROUND` before including the same body (`region_body.gdshaderinc`) as `region.gdshader`. That build leaves out the kinds, the new grass, snow and river detail, and the river banks, so they cost nothing there; the ground looks as it did before the kinds. `RegionView` swaps the shader on the same material when the preset changes (`Game.settings_changed`), so every bound uniform, `data_ground` and `ground_on` included, carries over.

## For Reading the Rock

The kinds are the vocabulary of signs; deposits can be tied to them without changing them:

- Salt: `SALT` cells are the dry basins where `RevealSalt` makes sense.
- Copper and other ores: steep `GRANITE` near plate boundaries, or `BASALT` and its volcanic influence (texture B channel) for sulphur and vent yellows.
- Coal: `PEAT` and `ALLUVIUM` lowlands in wet climates, and `SANDSTONE` strata ("a dark seam in layered stone": `strata_bands` already draws the bands a seam can sit in).
- Clay and good soils: `ALLUVIUM`.
- Flint, lime and building stone: `LIMESTONE`.

A deposit should stay a separate, simulated field in the core; the ground kind only suggests where the signs are drawn. If a deposit needs a kind that does not exist, append it to the enum and document it here.
