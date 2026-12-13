# Kickoff: One Continuous Zoom

Part of [the next level](the-next-level.md), View track, assignment 2. Playtest finding 7.

## Vision

The player scrolls from the whole planet down to a village's rooftops in one motion, and back out again, without a mode switch or a cut. As the camera nears the ground it tilts from looking straight down toward the horizon, the way Google Earth or a strategy game's strategic zoom does. The planet never stops being one place.

## When to start

After [Standard Controls](standard-controls-kickoff.md) has landed. The Whole World Up Close follows.

## Start from the current game

- `camera_rig.gd`: the globe camera (drag to spin, scroll to zoom).
- `region_view.gd`: the close-up camera (`MIN_DIST`, `MAX_DIST`, `MIN_TILT`, `MAX_TILT`, the 3.2-second glide `BLEND_S`), its patch of terrain built by `SimCore.get_region_mesh` and installed with `set_region_patch`.
- `main.gd`: `toggle_region_view` (the `G` key) and everything that asks whether the close-up is active.
- `globe.gd` and the globe shaders, which draw the planet from orbit; `region.gdshader`, which draws the patch; `globe_common.gdshaderinc` (`region_haze`), which dims the land beyond the patch.
- Everything that draws only close up or only from orbit: `society_view.gd`, `places_view.gd`, `scenery_view.gd`, `trade_view.gd`, `town_activity_view.gd`, and the labels in `part2_hud.gd`. [Far-View Scenery](far-view-scenery.md) records how scenery fades with distance.
- Part 1 brushes and acts, which aim at the globe.

## Build

- **One camera.** Replace the two cameras and the `G` switch with one camera whose distance runs continuously from orbit to walking height. Its tilt, field of view and near and far planes follow the distance. Scroll zooms toward the point under the pointer.
- **One ground.** At every distance the camera sees a single surface: the globe far out, the detailed patch close in, with a blend between them that shows no seam, pop or jump in height (the globe's relief exaggeration and the patch's differ today: 30 and 12).
- **Detail by distance.** Each layer (scenery, places, routes, traffic, labels, borders) decides what to show from the camera's distance, not from a mode flag. Remove the region-active branches.
- **Both parts.** The same camera serves Part 1 and Part 2. In Part 1 the player can zoom close to inspect terrain before committing.
- **Where the patch ends.** Until The Whole World Up Close lands, close detail still exists only on the homeland's patch. Zooming in elsewhere stops at the globe's own detail with no error, and the transition at the patch's edge must not be jarring.

## Left to you

- The camera curve: how tilt, speed and field of view change with distance, and whether the player can override tilt (the middle mouse button) at every distance or only close in.
- How the blend between the globe and the close terrain works (geomorphing, a shared height function, cross-fading) and how far each runs.
- How the horizon, sky and atmosphere look as the camera comes down through them.
- What replaces the glide when something asks the camera to "go to" a place (a badge, a ledger row): a flight, a quick cut, or a smooth zoom out and in.
- Whether the minimum distance needs a "walk" mode at all.

## Scope and boundaries

The camera and the transition. Streaming detail to the whole planet is the next sprint; do not build it here, but leave the code ready for it (the patch's centre should not be assumed to be the homeland). Keep every existing view working at the zoom where it worked before.

## Prove it

- A capture of one continuous scroll from orbit to a village and back, at normal and slow speed, with no cut.
- Frame time across the zoom on the reference save and the planetwide save at year 1301 (see [planetwide performance](planetwide-performance.md)), compared with today's globe and close-up views separately.
- The smoke test, the flow test and the tool runs that use the close-up (`visual_shots.gd`, `town_shots.gd`, `ruin_shots.gd` and others) updated and passing.
- A new player zooms to a named village without help.

## Handoff

The camera curve and its parameters, how the blend works, what each view layer now reads, what still depends on the homeland patch, frame-time results, captures, and known seams.
