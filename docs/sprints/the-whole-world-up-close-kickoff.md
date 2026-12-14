# Kickoff: The Whole World Up Close

Part of [the next level](the-next-level.md), View track, assignment 3. Playtest finding 2.

## Vision

Wherever the people go, the player can follow them down to the ground: a colony across the sea, a herding camp on the far steppe, a new people's first town. The world close up is as detailed on the far side of the planet as round the homeland, and it is the same every time the player returns.

## When to start

After [One Continuous Zoom](one-continuous-zoom.md) has landed.

## Start from the current game

- `camera_rig.gd`, the one camera ([One Continuous Zoom](one-continuous-zoom.md)): `min_dist_at` lets it down to walking height only where `RegionView.detail_at` finds the patch, and `RegionView.close` (the camera low over the patch) turns the layers' close detail on. Both read the one patch; with tiles everywhere they read the tiles. The report lists what else still assumes the homeland.
- `region_view.gd`: one patch centred on the homeland, its radius growing to at most 1,500 km (`sp["region_km"]`), built on a worker thread by `SimCore.get_region_mesh(center, radius_km, across, EXAGGERATION)`.
- `sim/core/src/sim/region.cpp` and `region.h`: the seeded close-up terrain, which depends only on the place.
- `set_region_patch` and the code that stands places, scenery and traffic on the mesh as drawn (`region_heights_m`, `region_surfaces_m`).
- The known land: `knows_cell`, `knows_place`, `near_known` and `know_land` in the people code, and the [whole-planet report](the-whole-planet.md) (the opening's disc plus 150 km round every lived-in place).
- `scenery_view.gd`, `places_view.gd`, `trade_view.gd`, `town_activity_view.gd` and `river_mask.gd`, which assume one patch.
- [Planetwide performance](planetwide-performance.md): what already costs too much at 2,200 groups.

## Build

- **Terrain that streams.** Replace the single patch with tiles built round wherever the camera is looking, at levels of detail by distance, on worker threads, cached and released as the camera moves. The terrain stays deterministic: the same place gives the same ground on every visit and after a reload.
- **Everything else follows.** Scenery, places, rivers, routes and traffic appear on any tile with known land, not only near the homeland. The things that stand on the ground keep standing on the tile as drawn.
- **Known and unknown.** Close detail, places and information appear only on known land. Unknown land stays at the globe's detail under the haze, so exploring alongside the people still means something.
- **Go anywhere.** A badge, a voice, a ledger row or a click on the globe can take the camera to any known place, at full detail.
- **Remove the homeland assumption** from the code that still has one (trouble targets that turn the globe instead of opening the close-up, for example).

## Left to you

- The tiling scheme on the sphere (a quadtree on a cube-sphere, clipmaps, or something else) and how tiles meet without cracks.
- How much detail and how many tiles fit the budget, and how the graphics presets (`graphics_quality.gd`) scale them.
- What happens at the edge of the known land: a hard edge, a soft fade, or detail that thins out.
- How to keep the per-frame cost flat as the number of visible places grows: culling, batching, impostors for distant villages.
- Whether the old patch code can be reused as the tile builder.

## Decisions for Connie

- Whether the camera may show unknown land in detail. Assume not: detail follows the people.

## Scope and boundaries

The terrain and the layers that stand on it. Do not change what the simulation does or where people go. Keep the existing look at the homeland; the goal is the same world everywhere, not a new look.

## Prove it

- Captures of close-up views on at least three continents of the seed 1 save at year 1301, including a colony across the sea, and the same views after a reload.
- A capture flying from the homeland to a distant colony and down.
- Frame time and memory while flying across the planet, compared with today's homeland view, on the reference hardware; report hitches when tiles load.
- Native tests that the terrain for a place is deterministic, and tests that nothing is drawn on unknown land.

## Handoff

The tiling scheme, its budgets and presets, what changed in each view layer, frame time and memory results, captures, and what is still drawn only near the homeland, if anything.
