# No Visible Hexes

Built from `a4ee44e` on Windows 11, Godot 4.7.2 Forward+ / Vulkan, Radeon RX 9070 XT. The simulation, grid, yields and save format are unchanged. This report records the first pass, before [Fields That Fit the Land](fields-that-fit-the-land.md).

## Review

Start with the [unlabelled views](no-visible-hexes/review.md). Ask someone unfamiliar with Societas what they think the map is built on. No independent human review has been recorded.

Seed 1, year 1300, 2,200 groups. The regional camera stays over the same geographic point. The close camera follows the village, so moving the site also changes the framing. The last column uses the new camera range.

| Place | Regional | Close | Street |
| --- | --- | --- | --- |
| Kikadi, crowded homeland and sea lanes | [Before](no-visible-hexes/before_249_region.png) / [After](no-visible-hexes/after_249_region.png) | [Before](no-visible-hexes/before_249_close.png) / [After](no-visible-hexes/after_249_close.png) | [After](no-visible-hexes/after_249_street.png) |
| Padai, shared highlands | [Before](no-visible-hexes/before_1166_region.png) / [After](no-visible-hexes/after_1166_region.png) | [Before](no-visible-hexes/before_1166_close.png) / [After](no-visible-hexes/after_1166_close.png) | [After](no-visible-hexes/after_1166_street.png) |
| Kitivein, coastal plain | [Before](no-visible-hexes/before_22_region.png) / [After](no-visible-hexes/after_22_region.png) | [Before](no-visible-hexes/before_22_close.png) / [After](no-visible-hexes/after_22_close.png) | [After](no-visible-hexes/after_22_street.png) |

## What moves and what stays put

- The view samples 18 positions on a seeded spiral in the home district. It favours dry, level land near a bank or low coast. Flood memory moves the search uphill. The underlying relief and river courses are independent of streaming. Roads, settlement markers, badges and models use the same cached site. A fallback keeps the historical bearing when the search and bank probes fail, bringing the origin back into the home district if necessary.
- Model metres convert at 0.001 km. Existing plans retain their proportions, human and animal models compensate for their authored enlargement, and quarters grow in adjoining streets along the bearings of the town's expansion. The camera reaches about 115 m from its target on Earth. Close picking refines the ray against the drawn ground. Relief keeps its artistic exaggeration. Roads and bridges span their endpoints, and map symbols and ribbons keep cartographic widths.
- Shared roads use the same sampled path for drawing, picking and wagons. Junctions favour gentler grades. Routes bend toward passes on land and channels at sea. Open-water corners have continuous tangents. River traffic still uses the drawn meanders. The sampling is a visual approximation within simulation routes. At forks the straightest pair of roads shares a tangent. Side roads can still meet at a visible angle. The coast itself now bounds the wash where a district meets the sea.
- Territory colours and shared-land weights interpolate across shared corners. The outline follows nearby river channels or rises in the terrain, then relaxes and rounds the chain. At street height both layers fade. Land tools use rounded loops. Raw cells and their highlight remain in developer mode.
- Double-click a settlement to fly to it. Click one or its land to see the people, a river to open its gauge, a ruin for its history, or a route to hold its details. Empty land dismisses the reading. The planet editor keeps its climate inspector.

## Evidence and limits

The capture driver uses `--land-review=<absolute directory> --save=<absolute path> --group=249,1166,22 --timing`. Seed 1 uses `planetwide_seed1_y1300.societas` (SHA-256 prefix `202b4112`). The window restored its saved dimensions of approximately 2560 by 1417. Captures are saved at 1280 by 720. Vsync off, paused, 30 warmup frames and 120 timed frames per view.

| View | Before median ms | First curved paths ms | Revised median / p95 / max ms |
| --- | ---: | ---: | ---: |
| Kikadi regional | 7.57 | 8.15 | 7.52 / 8.03 / 19.12 |
| Kikadi close | 5.42 | 6.69 | 6.03 / 6.11 / 13.75 |
| Padai regional | 7.47 | 7.98 | 7.42 / 7.52 / 7.59 |
| Padai close | 5.46 | 6.73 | 6.17 / 6.23 / 6.28 |
| Kitivein regional | 8.61 | 8.99 | 8.36 / 8.75 / 19.61 |
| Kitivein close | 5.79 | 6.43 | 5.84 / 5.93 / 14.29 |

These are whole frames including the new wash and borders. The revised pass draws shared land routes once to prevent overpainting. The camera warmup was bounded differently after the baseline. Single runs cannot isolate border cost or measure live simulation hitches. Final contour, tree shadow, quay, fork and coastal boundary refinements followed these captures. The [field report](fields-that-fit-the-land.md) covers the combined build, including the late-world site guard, ground tracks and the corrected coastal outline.

A capture started between script and DLL edits hit a missing binding. That run was discarded and the reference baseline was recorded with matching source and binary. A script type inference error was corrected. The first street camera went black with a Godot frustum error. Keeping the near plane above the engine tolerance restored the street view. The Windows extension build and Godot smoke and flow suites passed, including repeated-site and metre conversion checks. Coast geometry, very sparse scenery at metre scale, and precision of small props against steep ground remain worth inspecting.
