# The World at True Scale: Play-Test Fixes

After [No Visible Hexes](no-visible-hexes.md) and [Fields That Fit the Land](fields-that-fit-the-land.md) brought every asset to true size (an asset metre is 0.001 km on a unit-sphere planet), a play-test found eight problems. Five branches fixed them in parallel. This page lists where each fix is recorded, and gives the details of the fixes that have no report of their own. Godot 4.7.2 Forward+ on Vulkan, Radeon RX 9070 XT, Windows 11, 1280×720.

| Reported | Fix | Report |
|---|---|---|
| The camera shakes while zooming in at the closest views | A double-precision camera target and a floating world origin | Below |
| The camera and the 3D shake while moving at the closest views | The same | Below |
| All rivers look huge | Rivers drawn at their real width, with a 2–5 px cartographic line from far out | [Rivers at True Scale](rivers-at-true-scale.md) |
| Land trade ignores large rivers | Fords, ferries, rafts and yearly bridge building; crossings cost days | [River Crossings](river-crossings.md) |
| Villages, towns and cities look alike from high above | Inked rank symbols, names, and hand-drawn glyphs for the high land | [Map symbols](map-symbols.md) |
| Land beyond the old 1,500 km patch stays the simplified globe | Terrain, rivers and natural scenery stream over all land; unknown land carries a sepia uncharted wash | [The Whole World Up Close](the-whole-world-up-close.md) (revised) |
| 3D natural assets are rare | A fine scenery layer: 0.6 km tiles on a 24 m grid within about 3.2 km of a low camera | Below |
| Some assets end up below the ground | Roads cut where their quarter points leave the drawn ground; the play-test audit step | Below |

## A steady camera close to the ground

**Cause.** The planet is a unit sphere, so a float32 position near its surface moves in steps of about 6e-8, roughly 0.4 m on Earth. The closest camera stands 115 m from its target (`CameraRig.MIN_DIST`). Every pan, zoom and surface sample snapped to that 0.4 m lattice, and the whole world jittered with the camera.

**Fix.**
- `CameraRig` holds its target as doubles (`PackedFloat64Array`) and rotates and interpolates it in doubles.
- Every view stands under `main.world_root`, which sits at minus the render origin. Below `ORIGIN_DIST` the origin follows the camera and rebases every 3 km (`REBASE`). The global shader uniform `u_world_origin` lets shaders that work in planet space add the origin back.
- The pivot and clearance heights ease toward new surface samples (`SETTLE_RATE`), so a refined tile or an easing relief does not jolt the view.
- Code asks the rig, not the `Camera3D`, for planet-space positions: `eye()`, `screen_point()`, `behind()`, `frustum()`, `view_transform()` and `ray_origin()`. Stage 1 of `tools/ci.ps1` fails if a script outside `camera_rig.gd` reads the camera's drawn-space position, frustum or projection.
- The rig always sends the relief's exaggeration when it reaches either end of its range. Before, a flight could stop at 12.002 and villages were placed for that relief instead of the close-up land's 12. The flow test's "flying back down places them on the close-up land" check was flaky for that reason.

**Measured.** The driver projects a fixed ground point each frame. The figure is the RMS of the second difference of its screen position, in pixels, at a 30 fps cap. The baseline worktree was at `8245ebe` (the driver alone); seed 1, year 1300.

| Motion | Before | After |
|---|---:|---:|
| Pan over a street (30 m) | 22.75 | 0.42 |
| Pan over a hill | 21.17 | 0.59 |
| Zoom to the floor | 1.00 | 0.001 |
| Zoom toward a screen point | 3.38 | 0.34 |
| Zoom over a hill | 2.52 | 0.17 |
| Pan over fields | 0.25 | 0.11 |

On the combined branch: pan over a street 0.56 px, pan over unknown land 0.53 px, zoom toward a point 0.48 px.

## Denser natural scenery

At true scale the regional scenery's 0.6–1 km spacing left a tree every few hundred metres. A fine layer now fills tiles of 0.6 km on a 24 m grid around a low camera (`scenery_view.gd`). Its trees grow in over their true range (`true_range`, `grow` in `scenery.gdshader`). Fine trees and cover stay out of painted farm fields: the scenery shader repeats the farmland shader's suitability and edge test for the instance's own district (`in_painted_field`).

Measured cost of the fine layer: about +7 ms in forest views and about +3.5 ms in field views, after 2 of the 3 allowed optimisation rounds. Median frame times on the combined branch, seed 1, year 1300: orbit 3.9 ms, continent 5.3, region 4.7, close 4.0, fields 3.8, street 4.1. Over unknown land: region 3.0, close 3.9, fields 4.5.

## Grounded assets

`places_view._follow_ground` cuts a road piece wherever its quarter points leave the drawn ground, so long pieces no longer sink into rises. The play-test driver's `audit` step lists scenery and places whose bases are buried in or float over the drawn ground.

## The play-test driver

`game/scripts/playtest_shots.gd` captures framed shots and measures steadiness and frame time on a paused save, in a 1280×720 window:

`godot --path game -- --playtest=<dir> --save=<absolute save path> [--steps=<json>] [--hud | --labels]`

The step kinds and `at` targets are listed at the top of the script. The default tour runs from orbit to a street and ends with a pan and a zoom.

## Known limits

- Unknown land: the river count on seed 1 rises from 1,803 to 49,658, and the first load spends about 2.3 s building their courses (load 3.5 → 5.2 s). The uncharted wash also tints unknown sea beige.
- Fine scenery ends at about 3.2 km. Mid-range cards read as confetti, and trees pop in at the fine layer's edge.
- Map symbols can stack in the wrong order, and glyphs stand upright when the camera is steeply tilted.
- Crossings: wagons roll over the water at a crossing, rafts have no model, and bridges cluster.
- River bends are spaced too far apart.
