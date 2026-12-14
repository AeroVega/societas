# Fields That Fit the Land

Built after [No Visible Hexes](no-visible-hexes.md) on the same Windows checkout, starting at `a4ee44e`. Godot 4.7.2 Forward+ on Vulkan, Radeon RX 9070 XT, Windows 11. The two changes share the same site, terrain and path data. No new save state or simulation rules.

Connie's screenshot and brief identified two competing patterns, crops under houses and fields filling the middle of cities. The result uses one painted surface at every zoom where parcels resolve. Smaller places can have fields close to the yards. Larger settlements have a break in cultivation beyond their outer quarters. Open the [reference and game pairs](fields-that-fit-the-land/references.md) for a visual review. Connie has not reviewed the results yet.

## Start here

| Along the river at Tilika | In the streets of Balish |
| --- | --- |
| ![Wet fields and banks](fields-that-fit-the-land/365_fields.png) | ![Houses and outlying quarters](fields-that-fit-the-land/48_street.png) |

## How it works

- **Where to plant.** Both region materials read the same layout from `SimCore::sync_farm_layout`. Each triangle carries the three candidate districts from the terrain mesh. The shader looks up each candidate directly. It checks texture G for actual fields or grazing and stops inside the distance to the nearest neighbouring district's bisector. Land cover, slope, distance to the site and irregular margins break up the patch. Underlying activity controls density. Painted area is an illustration of intensity, not an acreage measurement. At orbital distance individual parcels disappear.
- **Room for people.** The centre stays clear for at least 70 m in a village, 310 m in a town, 430 m in a city and 550 m in a great city. These are visual allowances for streets, squares and adjoining quarters. The placement worker's collision boxes extend the exclusions around outlying structures. The same data drives worn yards and footpaths. Water, bank and ice masks protect the river and snowy ground.
- **Direction.** A strip runs away from the nearest riverbank within 4 km. Elsewhere it runs across the first open land route through the district, with a seeded fallback. Bands meander and divide at staggered headlands. The people's style changes proportions. Actual local practice controls channels and longer ploughed strips. Above the core's 600 m terrace threshold, sloping sites follow surface height, with darker risers. Sharp gradients can still pinch the strips.
- **What grows.** Cereal, tuber, orchard and wet-rice appearances reflect climate, water and slope. Pasture reads the separate stocking signal. Fallow shifts each year in a four-year visual rotation. These looks do not assert a simulated crop species, rotation, yield or ownership of individual fields. Texture G modulates the crop and flooding. Hedges, fences, irrigation, furrows, crowns, cut straw and stooks resolve as their projected size grows. The Blender crop meshes are retained as source assets and no longer loaded. Herd pens, people, implements, stores and historical ruins remain three-dimensional. No new Blender models were needed.

## Matched captures

The first six places use seed 1 at year 1300. The next two use seed 22 at year 600. Balish uses seed 22 at year 1100. The regional view holds the original geographic point. The close view tracks the settlement after resiting. The two tighter views were beyond the old camera's range. The first sprint's original baseline images are shared here.

| District and setting | Regional | Close | Fields | Street |
| --- | --- | --- | --- | --- |
| Kikadi, savanna delta (249) | [Before](no-visible-hexes/before_249_region.png) / [View](fields-that-fit-the-land/249_region.png) | [Before](no-visible-hexes/before_249_close.png) / [View](fields-that-fit-the-land/249_close.png) | [View](fields-that-fit-the-land/249_fields.png) | [View](fields-that-fit-the-land/249_street.png) |
| Padai, high grassland, strip tradition (1166) | [Before](no-visible-hexes/before_1166_region.png) / [View](fields-that-fit-the-land/1166_region.png) | [Before](no-visible-hexes/before_1166_close.png) / [View](fields-that-fit-the-land/1166_close.png) | [View](fields-that-fit-the-land/1166_fields.png) | [View](fields-that-fit-the-land/1166_street.png) |
| Tilika, tropical rainforest (365) | [Before](fields-that-fit-the-land/before_365_region.png) / [View](fields-that-fit-the-land/365_region.png) | [Before](fields-that-fit-the-land/before_365_close.png) / [View](fields-that-fit-the-land/365_close.png) | [View](fields-that-fit-the-land/365_fields.png) | [View](fields-that-fit-the-land/365_street.png) |
| Keipai, dry shrubland (1350) | [Before](fields-that-fit-the-land/before_1350_region.png) / [View](fields-that-fit-the-land/1350_region.png) | [Before](fields-that-fit-the-land/before_1350_close.png) / [View](fields-that-fit-the-land/1350_close.png) | [View](fields-that-fit-the-land/1350_fields.png) | [View](fields-that-fit-the-land/1350_street.png) |
| Kiteiti, upland grassland (512) | [Before](fields-that-fit-the-land/before_512_region.png) / [View](fields-that-fit-the-land/512_region.png) | [Before](fields-that-fit-the-land/before_512_close.png) / [View](fields-that-fit-the-land/512_close.png) | [View](fields-that-fit-the-land/512_fields.png) | [View](fields-that-fit-the-land/512_street.png) |
| Kitivein, dry savanna (22) | [Before](no-visible-hexes/before_22_region.png) / [View](fields-that-fit-the-land/22_region.png) | [Before](no-visible-hexes/before_22_close.png) / [View](fields-that-fit-the-land/22_close.png) | [View](fields-that-fit-the-land/22_fields.png) | [View](fields-that-fit-the-land/22_street.png) |
| Hididish, temperate rainforest, canal tradition (1) | [Before](fields-that-fit-the-land/before_1_region.png) / [View](fields-that-fit-the-land/1_region.png) | [Before](fields-that-fit-the-land/before_1_close.png) / [View](fields-that-fit-the-land/1_close.png) | [View](fields-that-fit-the-land/1_fields.png) | [View](fields-that-fit-the-land/1_street.png) |
| Dididi, tropical seasonal forest, town (29) | [View](fields-that-fit-the-land/29_region.png) | [View](fields-that-fit-the-land/29_close.png) | [View](fields-that-fit-the-land/29_fields.png) | [View](fields-that-fit-the-land/29_street.png) |
| Balish, great city (48) | [View](fields-that-fit-the-land/48_region.png) | [View](fields-that-fit-the-land/48_close.png) | [View](fields-that-fit-the-land/48_fields.png) | [View](fields-that-fit-the-land/48_street.png) |

## A year at Kikadi

The simulation ran at a quarter year per second from year 1300.0 to 1301.017. The shots use the real growing seasons 5200 through 5204. The wet plots fill, green, ripen and show cut straw. At the next planting a different set lies fallow. The settlement's clearance also grows as the simulation advances.

| Planting | Growing | Ripening | Cut | Next planting |
| --- | --- | --- | --- | --- |
| ![Planting](fields-that-fit-the-land/249_season_0.png) | ![Growth](fields-that-fit-the-land/249_season_1.png) | ![Ripening](fields-that-fit-the-land/249_season_2.png) | ![Stubble](fields-that-fit-the-land/249_season_3.png) | ![New planting](fields-that-fit-the-land/249_season_4.png) |

### The same year at the original zoom

Both runs loaded the same save and followed Kikadi from season 5200 through 5204, pausing at each quarter. The camera targets the settlement in each build at 0.003 planet radii, with a heading of 0.35 radians and tilt of 58 degrees. The change of site brings both banks into view. The quarter samples differ by up to 0.017 years. Both runs ended at year 1301.017.

Three waits in the baseline and two in the combined run reached the 750-frame limit. All ten images show terrain and the river. The paired views show the changes in cultivation, but individual streamed objects may still be arriving.

| Season | Original | Combined |
| --- | --- | --- |
| Planting | ![Planting before](fields-that-fit-the-land/249_before_season_0.png) | ![Planting after](fields-that-fit-the-land/249_after_season_0.png) |
| Growing | ![Growing before](fields-that-fit-the-land/249_before_season_1.png) | ![Growing after](fields-that-fit-the-land/249_after_season_1.png) |
| Ripening | ![Ripening before](fields-that-fit-the-land/249_before_season_2.png) | ![Ripening after](fields-that-fit-the-land/249_after_season_2.png) |
| Cut | ![Cut before](fields-that-fit-the-land/249_before_season_3.png) | ![Cut after](fields-that-fit-the-land/249_after_season_3.png) |
| Next planting | ![Next planting before](fields-that-fit-the-land/249_before_season_4.png) | ![Next planting after](fields-that-fit-the-land/249_after_season_4.png) |

## Measurements

Both builds used the same saves and the same machine. The native view bindings changed, so the binaries differ. The game restored a roughly 2560 by 1417 window. The driver saved 1280 by 720 PNGs. Each paused sample drops 30 frames, then measures 120 with vsync off. The warmup before sampling changed from a time limit to a bounded wait for the streamed view. All columns are milliseconds for whole frames. The middle column records the first field pass before refining the banks, junctions and rotation.

| Camera | Baseline median | Early fields median | Combined median | p95 | Max |
| --- | ---: | ---: | ---: | ---: | ---: |
| Kikadi region | 7.57 | 7.42 | 7.39 | 7.86 | 34.26 |
| Kikadi close | 5.42 | 5.99 | 6.01 | 6.29 | 31.23 |
| Padai region | 7.47 | 7.18 | 7.16 | 7.30 | 32.10 |
| Padai close | 5.46 | 6.21 | 6.23 | 6.29 | 27.38 |
| Tilika region | 8.14 | 7.97 | 8.13 | 8.22 | 8.30 |
| Tilika close | 5.82 | 7.46 | 7.48 | 7.56 | 7.67 |
| Keipai region | 8.61 | 8.02 | 8.01 | 8.14 | 8.63 |
| Keipai close | 5.69 | 6.18 | 6.21 | 6.28 | 6.33 |
| Kiteiti region | 8.24 | 7.77 | 7.73 | 8.28 | 30.88 |
| Kiteiti close | 5.69 | 6.25 | 6.27 | 6.61 | 28.82 |
| Kitivein region | 8.61 | 8.14 | 8.12 | 8.25 | 36.06 |
| Kitivein close | 5.79 | 5.77 | 5.76 | 5.84 | 31.47 |
| Hididish region | 6.21 | 6.30 | 6.31 | 6.49 | 21.11 |
| Hididish close | 4.39 | 6.26 | 6.27 | 6.39 | 20.17 |
| Dididi region | - | 5.93 | 5.93 | 6.04 | 6.46 |
| Dididi close | - | 5.54 | 5.55 | 5.64 | 5.88 |

The largest close increases were at Hididish (+1.88 ms) and Tilika (+1.66 ms). Regional medians changed by -0.60 to +0.10 ms. The short runs include isolated 20 to 36 ms frames. Earlier trials also had isolated peaks up to 42 ms. These captures do not isolate their cause or measure sustained live play. Twenty-one repeated calls with an unchanged snapshot gave median costs for sites and farm layout of 0.207 and 1.685 ms on seed 1, and 0.085 and 0.695 ms on the year 600 reference. A cold layout, upload and worker publication cost extra. These samples preceded the final site guard and ground-track correction. A focused check of the corrected tracks measured the following whole frames.

| Place | Regional median / p95 / max ms | Close median / p95 / max ms |
| --- | ---: | ---: |
| Tilika | 8.17 / 8.64 / 35.61 | 7.47 / 7.81 / 32.96 |
| Keipai | 7.99 / 8.18 / 35.51 | 6.18 / 6.25 / 6.31 |
| Kikadi | 7.43 / 7.53 / 34.44 | 6.01 / 6.13 / 30.01 |

## Checks and limits

The Windows extension build, Godot smoke and flow tests and documentation link check passed. The live capture driver also compared settlement sites, layout records and model bounds.

- The first capture after dropping the crop mesh path exposed a removed shader variable. Restoring the cell lookup fixed white assets. Dynamic vector indexing also produced compiler diagnostics, so the lookup uses explicit lanes.
- The first reload failed the field record comparison. The road axis depended on the streamed road mesh. Using route endpoints from the snapshot made the site and all 16 floats defining the district, site, heading, practices, road and people equal on reload. The [first frame](fields-that-fit-the-land/249_first.png) and [reload](fields-that-fit-the-land/249_reload.png) differ by 1.45 byte levels on average across the captured image. This compares layout and framing, without assuming pixel-identical water, shadows or streamed scenery.
- All 2,200 planetwide sites and 792 reference sites resolved to their own district. The additional year 1100 save exposed three failures out of 2,491. The flood fallback now pulls an out-of-district origin back toward home before testing the land. All 2,491 passed on the corrected build.
- The driver compared all eight bounding-box corners of residential, civic, warehouse, workshop, early shelter and dock models in farmed districts against the actual shader reservations. No misses in the six planetwide views, the two reference views or the great-city view. The Balish view alone checked 23,948 buildings in loaded chunks. Views overlap, and this is a geometric check of submitted buildings, not a count of visible roofs or proof about every save.
- Hiding individual layers isolated a bright V at Tilika to the track mesh. Changing the road colour alone left it white. The shader was converting the missing district code of -1 into 0 and sampling another district's snow. It now preserves the missing code. Near roads refit their heights to the current terrain, and a building clips only short approach sections. Small gaps remain possible on uneven ground and where roads yield to rivers or buildings.
- The player-facing review is open. Look for unusually regular spacing at regional zoom, field direction where two slopes meet, the density of vegetation on banks, and whether the yards look too wide in the great city.

## Reproduce

Run the Windows extension build and launch Godot with `--path game --windowed --resolution 1280x720 --disable-vsync -- --land-review=<absolute output directory> --save=<absolute save path> --group=<list> --timing`. For a separate year and reload check use `--group=249 --reload --seasons --sync-cost` on the planetwide save. Add `--season-close` to capture the year at the original zoom. The capture driver pauses the game and stops autosave. It reads the original bytes again for the reload.

| Save | SHA-256 prefix | Groups to capture |
| --- | --- | --- |
| `planetwide_seed1_y1300.societas` | `202b4112` | `1166,249,365,1350,512,22` |
| `peoples_apart_y600.societas` | `06873619` | `1,29` |
| `peoples_apart_y1100.societas` | `c0f05c58` | `largest` |
