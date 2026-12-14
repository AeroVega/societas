# One Continuous Zoom

Part of [the next level](the-next-level.md), View track, assignment 2. Playtest finding 7.

Source commit: `3685882` (main). Built and measured on Windows 11 with Godot 4.7.2 (Vulkan, Forward+), a Ryzen 7 7800X3D and a Radeon RX 9070 XT.

## The player experience

The player scrolls from the whole planet down to a village's rooftops in one motion and back out again. There is no mode to switch and no cut: the wheel moves one camera, and the view tilts from straight down toward the horizon as the ground comes up. `G` and the view button still exist, but they fly the camera (out to the planet when low over the land, down to the land otherwise) instead of switching cameras. Anything that "goes to" a place (a badge, a ledger row, the continent map, the history) flies there.

One scroll from orbit to the village of Kikadi and back: [scroll.mp4](one-continuous-zoom/scroll.mp4) (15 seconds), and at a third of the speed, [slow.mp4](one-continuous-zoom/slow.mp4). Frames from the way in:

| ![](one-continuous-zoom/scroll_0000.png) | ![](one-continuous-zoom/scroll_0076.png) |
| --- | --- |
| ![](one-continuous-zoom/scroll_0152.png) | ![](one-continuous-zoom/scroll_0228.png) |

## What changed

`camera_rig.gd` is now the only camera. `region_view.gd` lost its camera, its input, `enter`, `leave`, the glide and its `active` flag; it keeps the patch of detailed terrain and decides, from the camera's distance, whether the close detail is on. Every `region_view.active` check in the game, the tools and the tests now reads `region_view.close` or the camera's distance. The scripted views (the film, the benchmark, every shot script) call `main.come_down(true)` and `main.rig.frame(...)` instead of entering the close-up and setting its camera.

### The camera

The camera looks at a point on the ground (`target`, a unit vector) from a distance (`dist`, in globe radii above that point), with a `heading` (0 puts north up the screen). Everything else follows the distance:

| Distance (globe radii) | Tilt | Field of view | Relief exaggeration | What it looks like |
| --- | --- | --- | --- | --- |
| 5.0 (`MAX_DIST`) to 0.6 | 90° (straight down) | 40° | 30 | The planet, centred |
| 0.42 | 87° | 40° | 30 | A continent |
| 0.3 | 81° | 40° | 20 | |
| 0.2 | 70° | 40° | 12 | The homeland's patch fills the view |
| 0.16 (`CLOSE_IN`) | 63° | 40° | 12 | Close detail turns on over the patch |
| 0.1 | 48° | 40° | 12 | |
| 0.075 (`LAND_DIST`) | 40° | 40° | 12 | Where `G`, `Home` and the film's last flight land |
| 0.05 (`GLOBE_MIN_DIST`) | 31° | 41° | 12 | The nearest over the globe's own detail |
| 0.02 | 20° | 43° | 12 | A village |
| 0.0028 (`MIN_DIST`) to 0.006 | 18° | 46° | 12 | Rooftops, walking height |

- **Tilt** is `auto_tilt(dist)`: a smoothstep on the log of the distance between `TILT_LOW_DIST` (0.004) and `TILT_FLAT_DIST` (0.6), raised to the power 2.5 so the camera stays nearly straight down until the land fills the view, then leans toward the horizon over the last two decades of distance.
- **The player's tilt.** Right- or middle-drag up and down (and `Ctrl`+arrows) add a bias to the distance's tilt, between 10° and 90°. The bias counts fully below 0.3 and fades out by 0.6, so from orbit the planet always sits in the middle and the planet never tips. Turning (right- or middle-drag sideways, `Q` and `E`) works at every distance.
- **Field of view** widens from 40° to 46° between 0.1 and 0.004, as an eye on a hill sees more around it. The near plane is 5% of the distance (between 0.00008 and 0.01).
- **Speed.** One wheel notch multiplies the distance by 0.86 (`ZOOM_STEP`); the camera follows at a rate of 10 per second in log space. From the planet at 2.2 to rooftops takes about 39 notches, from `MAX_DIST` about 50. A drag moves the ground by 0.0022 radians per pixel per globe radius of distance (capped at 0.0063 from far out), with a glide after.
- **Toward the pointer.** Zooming in moves the target toward the point under the pointer in step with the distance, so that point stays under the pointer. Zooming out moves away from it, less and less from 0.4 up, so a zoom out ends with the planet centred.
- **No walk mode.** At 0.0028 the camera is at roughly the height of a hill above the rooftops, the close-up's old minimum. The terrain clearance below 0.03 keeps it above the ground it looks across. A separate walk mode was not needed to see a village.

### Going to a place: a flight

`fly_to(direction, distance)` replaces the glide. The distance follows a quadratic curve in log space that rises to a peak high enough to see both ends (1.6 × the arc, at least the higher of the two ends) and comes down again; the target slerps across with a double smoothstep so the ground moves most while the camera is high. The time grows with the climb: 0.8 s plus 0.35 s per doubling from the lower end to the peak, between 0.6 s and 3 s. From the land to the land (a badge on the known land, a river reach in the history), the peak stays below `CLOSE_IN`, so the close detail stays on all the way. With reduced motion the flight is a cut. `frame(at, d, heading, tilt)` is the instant form the scripts use.

Going to the village from the far side of the planet: [goto.mp4](one-continuous-zoom/goto.mp4).

### One ground

The globe draws the planet at every distance. In the age of life the homeland's detailed patch (`SimCore.get_region_mesh`, unchanged) is drawn at every distance too, with the globe cut away beneath it, so there is never a moment when one ground replaces the other. Three things make the ground one surface:

- **The exaggeration follows the distance, and both grounds share it.** The globe's relief exaggeration was 30 from orbit and the close-up's 12. `exaggeration_at(dist)` now runs from 30 above 0.42 down to 12 below 0.2, and the patch's vertex shader (`region_body.gdshaderinc`) draws its heights at the same shared `exaggeration` uniform, so the patch and the globe around it always stand at the same relief: there is no step at the patch's edge at any distance.
- **What stands on the land is placed once per settled zoom.** Villages, routes and the land's markings stand on the drawn surface, so they would rebuild with every change in exaggeration. `RegionView.placed_exaggeration` holds the exaggeration they were placed for: the patch's when the close detail turns on, and the drawn one when a zoom settles (the distance within 1% of where it is going) between 0.2 and 0.42. `society_view._exaggeration()` reads it.
- **The haze, the light and the clouds follow the distance.** `RegionView.nearness(dist)` runs from 0 at 0.5 to 1 at `CLOSE_IN`. The haze over the unknown land beyond the patch (`globe_common.gdshaderinc`, `region_haze`, now scaled by `region_dim`) comes in with it, the ring that marks the patch's edge from orbit goes out with it, the clouds thin (before the age of life too), and the sun moves from the real one to the land's late-morning light (`main.land_sun`, blended in `_update_sun`).

### Detail by distance

`RegionView.close` is the one switch left, and the distance throws it: on when the camera is below `CLOSE_IN` (0.16) with its target over the patch, off above `CLOSE_OUT` (0.2) or past 1.35 × the patch's radius. The hysteresis keeps it from flickering on a zoom that rests near the line. Every layer that drew only in the close-up now reads `close`, and the layers that already faded with distance read the camera's distance:

| Layer | Reads |
| --- | --- |
| `society_view.gd` (places, routes, borders, the land's markings) | `close` for which placement (the patch's or the globe's), `placed_exaggeration`, `rig.dist` and `rig.target` for its zoom bands; the routes and borders fade in over 0.6 × to 1 × `CLOSE_IN` as close turns on (`_fade_close_lines`) |
| `trade_view.gd` | `set_fade` from `society_view`; the shader's `fade` uniform |
| `places_view.gd`, `town_activity_view.gd` | `close`, `rig.target`, `rig.camera` |
| `scenery_view.gd` | `close`, `rig.camera`; its own distance fades ([Far-View Scenery](far-view-scenery.md)) unchanged |
| `ui/flame_map.gd`, `ui/wind_path.gd` | `close`, `rig.camera` |
| `soundscape.gd` | `close`, `rig.dist`, `rig.target` |
| `event_view.gd` | `rig.camera` |
| The globe and its shaders | `exaggeration_at(dist)`, `region_dim`, `region_ring`, the cloud nearness |

### Where the patch ends

Over the patch the camera may come down to `MIN_DIST`; elsewhere it stops at `GLOBE_MIN_DIST` (0.05, about 320 km on an Earth-sized planet), the globe's own detail. `min_dist_at(dir)` blends the two in log space across the patch's edge (`detail_at`: full detail inside 0.95 × the patch's radius, none past 1.3 ×). A zoom elsewhere simply stops; panning off the patch low down lifts the camera smoothly as it crosses the edge, and the haze over the unknown land is already there, so the patch's detail gives way to the globe's without a step.

Sliding off the patch low over the land: [edge.mp4](one-continuous-zoom/edge.mp4). The camera starts at 0.03, rises to 0.05 as the detail runs out, and the haze over the unknown land is already in place.

### Both parts

The same camera, curve and controls serve Part 1. Before the age of life there is no patch, so the camera stops at `GLOBE_MIN_DIST` over the globe's own detail, tilted to about 31°, which is close enough to read the terrain before committing. The brushes and acts aim with `rig.pick`, as before.

| ![](one-continuous-zoom/part1_0.png) | ![](one-continuous-zoom/part1_2.png) | ![](one-continuous-zoom/part1_4.png) |
| --- | --- | --- |
| 2.2: tilt 90°, exaggeration 30 | 0.25: tilt 76°, exaggeration 14 | 0.05: tilt 31°, exaggeration 12 |

## What still depends on the homeland

The patch is built around `RegionView.center`, which `build()` sets from the species' direction. The rest reads `center`, `angle()` and `detail_at()`, not the homeland, so a patch that moves with the camera (The Whole World Up Close) needs `build()` to take its centre from elsewhere and the layers to accept more than one patch:

- `RegionView.build` sets `center` from `state.species.direction` and sizes the patch from the known land.
- `detail_at`, `close`, `min_dist_at` and `surface_at` read the one patch.
- `society_view._known` takes the known land around the species' direction.
- `main.come_down` lands on the patch's centre unless the camera already looks at the patch.

## Frame time

`tools/benchmark.ps1 -NoBuild -Windowed -Profile -Part2Save <save> -Only <segment>`, one segment a run, alternating today's game (a worktree at `3685882`) and this branch with the same SimCore DLL, two rounds each; the figures are the means of the two. The saves are the planetwide save at year 1301 (`build/planetwide_seed1_y1300.societas`, SHA-256 `202b4112…5610`) and, as the reference save, the two-peoples save at year 600 from [Peoples You Can Tell Apart](peoples-you-can-tell-apart.md) (save version 30, SHA-256 `06873619…5a5c`). "Planet view" is `G` from the land (the old orbit camera at 1.7 from the centre; now the flight out to 0.75); "close-up" is the close-up segment's views over the homeland; "zoom" is the new segment, which runs the camera's distance from 2.0 to 0.006 and back on a cosine in log distance, through both views and the switch between them.

| Save | View | Today | This branch, first | This branch, final |
| --- | --- | --- | --- | --- |
| Planetwide y1301 | Planet view | 4.93 ms (203 fps), p99 13.6 ms | 6.52 ms (153 fps), p99 16.7 ms | **5.63 ms (178 fps)**, p99 14.7 ms |
| Planetwide y1301 | Close-up | 11.24 ms (89 fps), p99 23.8 ms | 11.22 ms (89 fps), p99 25.0 ms | **11.23 ms (89 fps)**, p99 24.4 ms |
| Planetwide y1301 | Zoom, orbit to rooftops and back | (no such view) | 9.35 ms (107 fps), p99 20.2 ms | **8.71 ms (115 fps)**, p99 20.5 ms, 1% low 24 fps |
| Reference y600 | Planet view | 5.02 ms (199 fps), p99 14.6 ms | 6.64 ms (151 fps), p99 18.4 ms | **5.69 ms (176 fps)**, p99 16.1 ms |
| Reference y600 | Close-up | 7.13 ms (141 fps), p99 16.8 ms | 6.22 ms (161 fps), p99 14.3 ms | **6.23 ms (161 fps)**, p99 14.6 ms |
| Reference y600 | Zoom, orbit to rooftops and back | (no such view) | 7.42 ms (135 fps), p99 15.6 ms | **6.91 ms (145 fps)**, p99 14.7 ms, 1% low 31 fps |

- **The close-up costs what it did.** On the reference save it measured faster; today's two rounds there disagreed (6.77 and 7.50 ms), and the camera's framing differs a little (field of view, near plane), so the gain is not claimed as a result of this work.
- **The planet view got dearer, and two rounds of optimisation won back most of it.** The first build drew the homeland's patch from orbit at full detail (it used to be hidden there): about 235 more draw calls and 375,000 more triangles, most of them smaller than a pixel, for 1.4 ms more GPU time. Round 1: the patch's tiles leave the shadow passes above `NEAR_TOP` (0.5), where the relief's shadows on it are under a pixel (6.5 to 6.2 ms). Round 2: each tile carries coarser grids (every 2nd, 4th and 8th vertex) as mesh LODs, so Godot draws the patch from far away with fewer, larger triangles (6.2 to 5.6 ms). The LOD error was chosen by comparing captures at 2.2, 0.8, 0.4 and 0.2: at the chosen setting 0.3% of pixels change, slightly, at 2.2 and 0.8, and nothing changes from 0.4 down; a setting three times coarser (another 0.1 ms) visibly moved a lake's shore and hid small markers at 0.8, so it was not used. **The planet view remains 0.6–0.7 ms (13%) slower than today's**: the patch's own shading from orbit. The third round was not spent; the remaining options (hiding the patch from far away, a simpler shader for it there) bring back the pop at the patch's edge this sprint removed, and are the owner's call.
- **Hitches at the close switch.** `zoom_shots.gd --stage=timing` (real time, vsync on, so most frames read 16.7 ms) shows one long frame where the close detail turns on (204 ms on the planetwide save, 253 ms on the reference save, at 0.157) and one where it turns off (147 and 49 ms, at 0.204). Everywhere else in the scroll the longest frame was 18 ms. The work is `society_view.replace()` and `apply_quality()`, the same calls the close-up's `enter` and `leave` made; it used to fall on the press of `G` and now falls mid-scroll. See known seams.
- The captures were recorded before the two optimisation rounds; at those settings the patch is unchanged from 0.4 down, and differs in 0.3% of pixels above.

## Captures

All on the planetwide save at year 1301 (`build/planetwide_seed1_y1300.societas`, SHA-256 `202b4112…5610`), on the village of Kikadi (group 249, level 2, 10,521 people), recorded at 2560 × 1440 and saved at 1280 wide by `zoom_shots.gd`, which sends real wheel events at the village's place on screen and steps the camera one frame at a time.

- [scroll.mp4](one-continuous-zoom/scroll.mp4): six notches a second, in and out, 458 frames at 30 fps.
- [slow.mp4](one-continuous-zoom/slow.mp4): two notches a second, 1,238 frames at 30 fps.
- [goto.mp4](one-continuous-zoom/goto.mp4): a ledger-style "go to" (`show_problem`) from the far side of the planet; 140 frames.
- [edge.mp4](one-continuous-zoom/edge.mp4): panning for 10 seconds from 0.75 to 1.45 of the patch's reach, on the bearing with the most land beyond it (293°), starting at 0.03; 339 frames.

To record them: `godot --path game --resolution 2560x1440 -- --zoom-shots=<dir> --save=<save> --stage=scroll` (or `slow`, `goto`, `edge`, `timing`, `part1`), then `blender --background --factory-startup --python tools/encode_clip.py -- <dir>/scroll <out.mp4> 30 LOW`. `encode_clip.py` gained an optional quality argument: these clips run to 18 MB each at its default.

## Checks

- `tools/smoke-test.ps1 -NoBuild` (the smoke test, then `game/tests/flow_test.gd`): both PASS with the final code, no warnings. The flow test's camera checks were rewritten for the one camera: `G` flies out and back and places the villages for the globe while paused, middle-drag turns the camera rather than the land, the compass follows the heading, the pivot sits on the drawn ground, and the checks that used the close-up wait for the flight to land.
- `tools/check-doc-links.ps1`: ok.
- The capture tools that used the close-up (`land_shots`, `memory_shots`, `motion_shots`, `peoples_shots`, `start_shots`, `part2_shots`, `society_shots`, `landscape_shots`, `town_shots`, `towns_shots`, `ruin_shots`, `tests/far_view_capture.gd`, `tests/landscape_capture.gd`) were ported to `main.come_down(true)` and `main.rig.frame(...)`. Only `zoom_shots.gd` and the benchmark were run end to end in this sprint; the others were not run.
- The SimCore DLL was rebuilt in this worktree with `tools/build.ps1` (no C++ changes); today's worktree used the same DLL.

## Known seams

- **The close detail is still a switch.** The villages, scenery and traffic of the close-up come on at `CLOSE_IN` and go at `CLOSE_OUT` in one frame, as before (the routes and borders now fade). At 0.16 the patch fills the view and the buildings are a few pixels across, so in the captures the change reads as detail sharpening, not a pop, but it is a threshold, not a blend.
- **The close switch hitches.** Turning the close detail on rebuilds what stands on the land at once: one frame of 200–250 ms on these saves, and 50–150 ms turning it off. Spreading that build over frames (or building the close placement ahead, while the camera is between 0.2 and 0.16) is the fix; it was not attempted here.
- **The placement lags the exaggeration between 0.2 and 0.42.** While a zoom moves through that band, what stands on the land keeps the height it was placed at until the zoom settles. Markings can sit a little above or below the drawn ground for that moment.
- **The globe's coastline is hex-stepped beyond the patch.** That is the globe's own detail, and it is what [The Whole World Up Close](the-whole-world-up-close-kickoff.md) replaces.
- **The land's light follows the target.** The late-morning sun is computed for the point looked at; a long pan low over the land turns the light with it.
- **Picking aims at the unit sphere.** The wheel and clicks find the place under the pointer on the sphere, not on the raised ground; low over hills the point zoomed toward can be a little off the pointer.

## Not done

- **A new player zooms to a named village without help.** This needs a person; it was not run.

## Handoff

- Camera: `game/scripts/camera_rig.gd` (the curve, flights, `min_dist_at`, `surface_at`, `pick`).
- The patch and the close switch: `game/scripts/region_view.gd` (`close`, `detail_at`, `nearness`, `placed_exaggeration`, `_sync_view`).
- Flights from the game: `main.gd` (`toggle_region_view`, `come_down`, `look_at_place`, `frame_weather`, `frame_family`, `PLANET_DIST`, `LAND_DIST`).
- Captures and timing: `game/scripts/zoom_shots.gd`; the benchmark's new segment "Part 2, 1 year/s, zoom from orbit to the land and back".
