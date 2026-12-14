# Rivers at True Scale

After [No Visible Hexes](no-visible-hexes.md) and [Fields That Fit the Land](fields-that-fit-the-land.md) shrank every asset to true size, rivers were still drawn at their old cartographic widths: 0.9 to 5 km across whatever their flow. Beside a village of 100 m a river was one to two kilometres wide, and every stream was a thick ribbon at region view. Connie reported "all rivers look huge". Godot 4.7.2 Forward+ on Vulkan, Radeon RX 9070 XT, Windows 11. No save-format or simulation change.

## What changed

- **Width follows flow.** `SocietyView.river_width_km(flow_km3)` is `0.024 * sqrt(flow)` km, the usual hydraulic-geometry shape (width about 4.6 times the square root of discharge in m3/s). The sim's river threshold of 1.5 km3 a year (about 50 m3/s) is 30 m across; seed 1's median reach (5 km3) is 55 m; its biggest (490 km3, about 15,000 m3/s) is about 530 m; seed 22's biggest (1,190 km3) about 830 m. Each reach changes width along its length to meet its neighbours, and a reach that ends at the sea flares to twice its width.
- **A cartographic minimum from far out.** `river_drawn_half` in `river_water.gdshaderinc` widens a river to a line of about 2 px (a stream) to 5 px (a great river) when its true width would be thinner, using the ground's half-pixel footprint. It adds the two in quadrature, so the line gives way to the true width smoothly as the camera descends. The line weighs more for a bigger river, so main rivers still read as bigger than tributaries.
- **Banks, foam and ripples at matching scale.** The stony bank band is 3 m plus 0.45 of the channel's half width (it was 0.2 km plus more). Streaks, bands and ripples run in metres along the channel (they were fractions of a 60 km reach) and fade out before they alias. The river now runs on into the shallows at a mouth instead of fading out 25 m above the sea.
- **Meanders at matching scale.** `RiverMask.meander` sets the belt width and bend length from the channel width (a stream wanders about 0.35 km each side with bends 18 km apart; a great river sweeps up to 6.5 km). The old four-interval sampler could not follow more than two bends; it now splits any interval whose chord strays by more than 8 m (or 0.12 of the half width), so streams curve smoothly. Seed 1 has 48,600 drawn segments, up from 24,000.
- **What depends on the width.** Bank stones and reeds crowd the water's edge of a stream and spread wider by a big river (`scenery_view.gd`). A harbour road bridges only the water's width, not the whole 0.6 km step (`places_view.gd`, `_river_span`), and walkers climb the bridge only near it (`town_activity_view.gd`). Village siting keeps 60 m from a bank instead of 180 m (`sim_places_view.cpp`). Ruin landings test 10 m of clearance instead of 1.2 km. River hover picking uses a few pixels of the camera's scale instead of a fixed 1.5 km. Boats, the river mask, the gauge and the trade routes read the same segments and needed no change.
- **Driver.** `playtest_shots.gd` gains `"at": "river:big|mid|small|mouth"` and a median frame time per shot.

## Captures

Seed 1 is `planetwide_seed1_y1300`, seed 22 is `peoples_apart_y600`. Same steps before and after (region 0.03, valley 0.006, close 0.002, fields 0.00024, street 0.00003). All the images are in this folder; the full sets are in `build/playtest/{before,after}_{s1,s22}`.

| View | Before | After |
| --- | --- | --- |
| Seed 1, region, at the largest settlement | ![](rivers-at-true-scale/before_s1_largest_region.jpg) | ![](rivers-at-true-scale/after_s1_largest_region.jpg) |
| Seed 1, close, at the largest settlement | ![](rivers-at-true-scale/before_s1_largest_close.jpg) | ![](rivers-at-true-scale/after_s1_largest_close.jpg) |
| Seed 1, fields, beside a 500 m river | ![](rivers-at-true-scale/before_s1_largest_fields.jpg) | ![](rivers-at-true-scale/after_s1_largest_fields.jpg) |
| Seed 1, region, big river | ![](rivers-at-true-scale/before_s1_big_region.jpg) | ![](rivers-at-true-scale/after_s1_big_region.jpg) |
| Seed 1, region, a 2 km3 stream | ![](rivers-at-true-scale/before_s1_small_region.jpg) | ![](rivers-at-true-scale/after_s1_small_region.jpg) |
| Seed 1, fields, a 2 km3 stream | ![](rivers-at-true-scale/before_s1_small_fields.jpg) | ![](rivers-at-true-scale/after_s1_small_fields.jpg) |
| Seed 1, continent | ![](rivers-at-true-scale/before_s1_continent.jpg) | ![](rivers-at-true-scale/after_s1_continent.jpg) |
| Seed 22, region, big river | ![](rivers-at-true-scale/before_s22_big_region.jpg) | ![](rivers-at-true-scale/after_s22_big_region.jpg) |
| Seed 22, close, big river | ![](rivers-at-true-scale/before_s22_big_close.jpg) | ![](rivers-at-true-scale/after_s22_big_close.jpg) |
| Seed 22, close, small river | ![](rivers-at-true-scale/before_s22_small_close.jpg) | ![](rivers-at-true-scale/after_s22_small_close.jpg) |
| Seed 22, fields, largest settlement | ![](rivers-at-true-scale/before_s22_largest_fields.jpg) | ![](rivers-at-true-scale/after_s22_largest_fields.jpg) |

## Checks

- Smoke and flow suite (`tools/smoke-test.ps1 -NoBuild`): pass, including two new flow checks (width follows flow; a stream's meanders stay in a narrow belt and bend by less than 14 degrees a segment). Native tests (`tools/build.ps1 -Tests`): 394 passed, 0 failed.
- Frame time, seed 1 at the largest settlement, median ms over 60 frames, run in the order after, before, before, after while other agents shared the GPU: region 6.6 / 7.3 / 7.2 / 4.9, valley 6.1 / 5.5 / 4.2 / 5.1, close 5.2 / 10.1 / 5.0 / 4.9, fields 6.7 / 7.7 / 4.8 / 4.7, street 8.9 / 6.5 / 4.6 / 4.8. The spread between repeats of the same build is larger than any difference between builds, so no cost is measurable. The earlier single before and after runs differed by up to 2x in both directions for the same reason and are not evidence.

## Known limits

- Bends are tens of kilometres apart, not the 10 to 15 channel widths a real river has; a stream is gentle and smooth rather than truly meandering. Matching real wavelengths would mean about 50 times more segments.
- Rivers are painted on the ground: there is no carved channel, and the water level does not follow the terrain. Bank, ripple and foam constants were tuned by eye on seeds 1 and 22.
- The widened bridge was not seen in a capture (no harbour road crosses a river in the sampled views); the code is covered only by the smoke run.
- Hover picking, ruin landings and bank scenery were adjusted for the new widths by reading the code, and checked only through the suites.
