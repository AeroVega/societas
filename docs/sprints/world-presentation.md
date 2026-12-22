# World presentation

Draft [#80](https://github.com/AeroVega/societas/pull/80) started at main `eb68e51195bd80049974199b3bcb12ac9ada40ef`. The replacement became the default in December 2026 ([the look of the land](showcase/README.md)); `--legacy-surface` starts the old renderer. Nothing is written into a save to select it.

[Libam flight](world-presentation/libam/flight.mp4) · [Kilapash flight](world-presentation/kilapash/flight.mp4) · [Frame measurements](world-presentation/timings/summary.csv) · [Raw runs](world-presentation/timings/frames.zip)

## Follow the river

From a Windows checkout with Git LFS, Godot 4.8, MinGW, SCons and the [usual development setup](../development-guide.md), run these commands at the root. Close each game before starting the next.

```powershell
git lfs pull
.\tools\world-surface.ps1 -Prepare -Case Libam
.\tools\world-surface.ps1 -Case Libam -Legacy
.\tools\world-surface.ps1 -Case Kilapash
.\tools\world-surface.ps1 -Case Vataivei
.\tools\world-surface.ps1 -Mode Explore
```

- The named cases start paused, 7.2 km from the valley. They use the tool save directory. Explore opens the normal game with your own settings and saves. Use `-Legacy` for the comparison. To use another Part 2 save with the replay, supply `-Save <path> -Crossing <cell number>`.
- With the default bindings, press F10 to hide the interface. Page Down pulls back to the planet, Page Up descends about the centre, and the wheel zooms toward the pointer. Left-drag to pan and right-drag to turn or tilt. Track the shadowed fork on the outside of the bend at Libam. Find the rust-coloured roofs on the low fields, then follow the pale track to the bridge. At Kilapash look back across the river from the landing. Zoom out again. Restore the interface with F10 and cycle maps with V.
- For a repeatable review, add `-Mode Stills`, `-Mode Overlays`, `-Mode Clip` or `-Mode Timing` to either renderer. Files go under `build/surface/<cell>-<old|new>-<mode>`. Clip writes PNGs. With FFmpeg on PATH, encode from that directory with `ffmpeg -framerate 24 -i %04d.png -pix_fmt yuv420p -c:v libx264 -preset fast -crf 18 -movflags +faststart flight.mp4`. Run `-Mode Contract` for both saves and `-Mode Pace -Case Kilapash` for the separate running-clock test.

**Watch at 0, 5, 10, 16.25, 18.75, 22.5, 24.6 and 36.25 seconds.** Each film is a single 871-frame pass from orbit through the regional and valley views to town, along the approach, around the crossing, down to the bank and back to orbit. The same rig interpolates log range, direction, bearing and tilt. The settlement comes from the nearest existing site to the crossing span. The game has no case names or coordinates in its terrain rules. The route leg has no labels or route overlay. Boat motion uses the wall clock. The films show transitions at 24 samples/s with capture overhead, so judge live hitches from the uncaptured runs below.

## Matched views

Both views use the same save, paused year, target directions, ranges, bearings, requested tilts, sun and High preset. Heights follow each surface. Camera clearance can change the actual pose. The pose files record the resulting transforms and published ticks. A live runner warms up before capture. Its tick at the same paused year can differ across launches. Each replay asserts the published tick stays fixed during its trip.


### Libam

Year 1160, group 6, bridge in cell 86213. The centre of the 102.7 m span is 2.206 km from the site. Follow the pale approach as the camera turns to look across the piers. Both replays held tick 1206. Clearance raised the existing view’s tilt at town and ground by 1.19° and 1.10° respectively.

[Old poses](world-presentation/libam/old-poses.csv) · [New poses](world-presentation/libam/new-poses.csv) · [Temperature](world-presentation/libam/temperature.png) · [Knowledge](world-presentation/libam/knowledge.png) · [Population](world-presentation/libam/population.png)

| Scale | Existing | Replacement |
|---|---|---|
| Globe | ![Libam old globe](world-presentation/libam/old-globe.png) | ![Libam new globe](world-presentation/libam/new-globe.png) |
| Region | ![Libam old region](world-presentation/libam/old-region.png) | ![Libam new region](world-presentation/libam/new-region.png) |
| Valley | ![Libam old valley](world-presentation/libam/old-valley.png) | ![Libam new valley](world-presentation/libam/new-valley.png) |
| Approach | ![Libam old approach](world-presentation/libam/old-approach.png) | ![Libam new approach](world-presentation/libam/new-approach.png) |
| Town | ![Libam old town](world-presentation/libam/old-town.png) | ![Libam new town](world-presentation/libam/new-town.png) |
| Lane | ![Libam old lane](world-presentation/libam/old-lane.png) | ![Libam new lane](world-presentation/libam/new-lane.png) |
| Ground | ![Libam old ground](world-presentation/libam/old-ground.png) | ![Libam new ground](world-presentation/libam/new-ground.png) |
| Bank | ![Libam old bank](world-presentation/libam/old-bank.png) | ![Libam new bank](world-presentation/libam/new-bank.png) |

### Kilapash

Year 1300, seed 1, group 1568, ferry in cell 70505. The 80.4 m channel is only 224 m from the site. The valley opens onto much flatter cultivated ground. This ordinary save has 2,200 groups and 768 crossings. The existing run held tick 1352 and the replacement held 1345. The targets, headings, ranges, tilt, field of view and sunlight matched.

[Old poses](world-presentation/kilapash/old-poses.csv) · [New poses](world-presentation/kilapash/new-poses.csv) · [Temperature](world-presentation/kilapash/temperature.png) · [Knowledge](world-presentation/kilapash/knowledge.png) · [Population](world-presentation/kilapash/population.png)

| Scale | Existing | Replacement |
|---|---|---|
| Globe | ![Kilapash old globe](world-presentation/kilapash/old-globe.png) | ![Kilapash new globe](world-presentation/kilapash/new-globe.png) |
| Region | ![Kilapash old region](world-presentation/kilapash/old-region.png) | ![Kilapash new region](world-presentation/kilapash/new-region.png) |
| Valley | ![Kilapash old valley](world-presentation/kilapash/old-valley.png) | ![Kilapash new valley](world-presentation/kilapash/new-valley.png) |
| Approach | ![Kilapash old approach](world-presentation/kilapash/old-approach.png) | ![Kilapash new approach](world-presentation/kilapash/new-approach.png) |
| Town | ![Kilapash old town](world-presentation/kilapash/old-town.png) | ![Kilapash new town](world-presentation/kilapash/new-town.png) |
| Lane | ![Kilapash old lane](world-presentation/kilapash/old-lane.png) | ![Kilapash new lane](world-presentation/kilapash/new-lane.png) |
| Ground | ![Kilapash old ground](world-presentation/kilapash/old-ground.png) | ![Kilapash new ground](world-presentation/kilapash/new-ground.png) |
| Bank | ![Kilapash old bank](world-presentation/kilapash/old-bank.png) | ![Kilapash new bank](world-presentation/kilapash/new-bank.png) |

## How the view works

[PR 79](https://github.com/AeroVega/societas/pull/79) compared one already resident patch. In its 360-frame passes 40 and 60 intervals exceeded 33.33 ms, and three of 18 Libam plots disappeared. I kept its paired camera, placement audit and separate timing approach. Here the camera starts above the planet and every close tile has to arrive. The old and new views share this branch's binary and queue fix.

- **Landform.** The original terrain already supplied seeded six-octave fractal noise and five ridged octaves. The new sampler blends them according to the surrounding cells' relief. Broad flats get less broken rock. It reads channel distance, width and grade from the actual meander segments, eases height between shared endpoints, forms a low apron, then blends cut side valleys and spurs back into the wider surface by 5.9 km. Neither camera position nor tile level enters the height function. The existing 30× to 12× display range is unchanged. Reported bank heights are in the displayed world.
- **One published surface.** The existing globe covers distant and missing land. The cube-sphere selector still chooses levels 3–6. A sparse continuation through level 16 refines near the target, down to about 3.8 m spacing at the equator on High near a face centre. A parent waits for all four children and for compatible neighbours. The draw list, stitch masks, floating anchors, vertex heights and lookup table are published together. Local placement samples the projected triangle including its float32 rounding. Close picks test the first actual triangle along the ray. The camera checks under the eye and samples the ground around the pivot.
- **Water and land use.** One drainage network supplies the distant atlas and the local water material. The atlas widens large courses for legibility, so its stroke is not a width measurement. Water lies on the graded mesh. Fields bend with contour and fade on steep or wet banks. The original settlement site finder, flood state, crop choice, season, history and trade graph still decide what belongs there. Ground revisions refresh layouts, road ribbons and scenery. Bridge spans meet the dry lips, piers sample the bed, ford stones follow the section and a ferry follows the water. A worn approach connects a nearby existing village to the nearest modelled crossing when a dry route fits. It confers no trade connection.
- **Art references.** Overlap, shadow and broken shoulders come from [Schulenburg's Waimea lookout](https://commons.wikimedia.org/wiki/File:Waimea_Canyon,_Kaua%CA%BBi.jpg) and the supplied valley photographs. [Landsat](https://science.nasa.gov/earth/earth-observatory/waimea-canyon-kauai-4067/), [Blue Marble](https://science.nasa.gov/resource/the-blue-marble/) and the [Douro terraces](https://commons.wikimedia.org/wiki/File:Terraced_vineyards_along_the_Douro_river.jpg) informed drainage, large forms and cultivated slopes respectively. No photographs were imported.

## Reproduction and checks

Windows, Godot 4.8 stable, MinGW/SCons debug template, Vulkan Forward+, AMD Radeon RX 9070 XT, High, 1280 × 720 windowed, vsync off. The bundled LFS fixtures are untouched copies.

| Fixture | SHA-256 |
|---|---|
| [Libam](world-presentation/libam.societas) | `70085A6A09A7E8670CB452C128009D86EEA997AEB81577F19E52918ED32FFDD1` |
| [Planetwide seed 1](world-presentation/planetwide_seed1_y1300.societas) | `202B41128D204702F335BA2DB51C6E6624B279C3637A94DF8917B0F852035610` |

- Four targeted native cases passed with 106,520 assertions. They cover deep cube edges and corners on all faces, stitched indices, parent samples and repeat visits. The headless contract also withholds one child with descendants already available and checks the parent, adjacent levels and ascent.
- The contract ran two independent simulations per file with identical view, attention, rain command, speed and four ticks. Rain cost 17.9 and 35.6 mana respectively. The resulting save bytes matched exactly within each pair (14,591,658 and 25,648,282 bytes) and reloaded. This checks fixed inputs. A live camera's horizon can affect the simulation's attention radius.
- `tools/smoke-test.ps1 -NoBuild` passed. The headless gameplay flow also passed with `--world-surface --flow --settle=10`, including load, camera, tool, mana, overlay and save checks. The rendered checks select Temperature, Knowledge and Population, then restore True colour. Kilapash is almost uniformly grey on Knowledge. I verified the layer change and capture, not every cell’s value.

The local test commands after the build and import were

```powershell
. .\tools\common.ps1
Invoke-SCons -Arguments @("tests")
& .\build\sim_tests.exe '-tc=*channel relief*,*cube-sphere*,*terrain tile*,*stitched*,*terrain height*,*tile selection*'
.\tools\smoke-test.ps1 -NoBuild
& (Get-GodotPath) --headless --path game -- --world-surface --flow --settle=10
.\tools\world-surface.ps1 -Mode Contract
```

### What landed on the mesh

| Check at rest | Libam | Kilapash |
|---|---:|---:|
| Homes, existing → replacement | 18 → 18 | 14 → 14 |
| Objects audited within 150 m | 977 → 933 | 160 → 168 |
| Buried more than 0.5 m | 28 → 10 | 10 → 0 |
| Floating more than 0.5 m | 0 → 0 | 1 → 0 |
| Bank rise 32 m beyond each wet edge, existing | +0.73 / −1.03 m | −0.32 / +0.32 m |
| Bank rise 32 m beyond each wet edge, replacement | +5.11 / +5.35 m | +4.43 / +4.43 m |
| Replacement yard above nearest centreline | 7.41 m | 6.23 m |
| Replacement shared edge samples (mixed level) | 21,100 (5,158) | 25,477 (5,497) |
| Replacement maximum reprojection error | 3.11 px | 5.74 px |
| Replacement minimum near plane clearance at bank | 19.36 m | 19.74 m |
| Closest sampled clearance in film | 8.68 m, frame 539 | 9.52 m, frame 389 |

Both sites remained at the same direction from orbit to town, about 160 m from the course. Both have `above_flood = false`. They sit on the low apron. Displayed height alone cannot establish inundation. Neither capture exercised an active flood. The bank section measures the mesh relative to the centreline and the town audit measures asset bases. The audit rounds its printed search radius to one decimal km. No object was more than 2 m down. Eight row quarters and two ochre pits still penetrate at Libam by up to 0.58 and 0.78 m. Different counts reflect layout and visibility changes. The check does not establish contact for every vertex of every asset.

Both replacement bank grids returned 81/81 direct triangle hits and 81/81 camera picks. The public direction rounds to float32 before projection. The worst same-face discrepancy across coincident edge samples was 4.2 mm at both stops, with level 16 present. The films sample nine positions along the bottom of the near plane when the range is below 0.001 planet radii. No sampled frame clipped. These are sampled bounds, with no guarantee between samples or at untested joins.

[Libam before](world-presentation/libam/old-audit.txt) · [Libam after](world-presentation/libam/new-audit.txt) · [Kilapash before](world-presentation/kilapash/old-audit.txt) · [Kilapash after](world-presentation/kilapash/new-audit.txt)

## Cost in motion

**A cached second trip still stutters.** On Kilapash the replacement built no terrain tiles on the second trip and still spent 88 of 871 intervals above 33.33 ms. The largest pauses cluster at frame 72 as the regional view activates. Vataivei is an additional busy-world test at a different crossing in the 2,200-group save. All three new first trips had more intervals over 33.33 ms than the corresponding existing view.

| Place, view, trip | Down p95 ms | Full p50 ms | Full p95 ms | Worst ms | >33.33 / >50 ms | Builds / installs | Peak tiles |
|---|---:|---:|---:|---:|---:|---:|---:|
| Kilapash old 1 | 23.35 | 5.17 | 36.68 | 488.61 | 46 / 13 | 293 / 289 | 156 |
| Kilapash old 2 | 18.92 | 5.12 | 32.48 | 383.73 | 41 / 8 | 1291 / 1293 | 142 |
| Kilapash new 1 | 40.04 | 10.12 | 50.39 | 578.56 | 95 / 44 | 692 / 692 | 431 |
| Kilapash new 2 | 44.17 | 9.77 | 48.6 | 414.22 | 88 / 38 | 0 / 0 | 431 |
| Libam old 1 | 13.77 | 6.69 | 17.3 | 335.33 | 11 / 2 | 243 / 242 | 131 |
| Libam old 2 | 28.49 | 6.76 | 31.29 | 234.44 | 30 / 5 | 0 / 1 | 133 |
| Libam new 1 | 25.95 | 9.53 | 26.11 | 375.67 | 15 / 2 | 731 / 731 | 357 |
| Libam new 2 | 29.23 | 9.63 | 29.61 | 263.36 | 25 / 2 | 0 / 0 | 357 |
| Vataivei old 1 | 15.21 | 6.56 | 16.81 | 745.56 | 32 / 7 | 256 / 252 | 131 |
| Vataivei old 2 | 37.27 | 7.61 | 42.49 | 431.38 | 60 / 17 | 1273 / 1273 | 151 |
| Vataivei new 1 | 31.83 | 11.2 | 34.28 | 572.25 | 45 / 9 | 712 / 712 | 428 |
| Vataivei new 2 | 41.26 | 11.17 | 44.16 | 422.63 | 80 / 22 | 0 / 0 | 428 |

- One engine process per place and view, paused, no capture. The two trips run back to back. First means the first descent from the loaded world after 35 orbital frames and priming the site and course caches. OS and shader caches were not cleared. The repeat retains whatever the streamer kept. Down covers frames 0–590. Full covers 0–870 including the return to orbit. Frame numbers and laps in the raw files start at zero. Each row uses nearest-rank percentiles and differences of cumulative work counters. Builds count tile jobs. Installs can include work queued on the previous trip.
- Intervals use wall time between engine frames including the rig, scene work, streaming and any wait for the GPU. There is no GPU-only attribution. One pair per case cannot establish small improvements. Replaying 871 poses at different live frame rates also gives workers different amounts of time to catch up.
- [Summary](world-presentation/timings/summary.csv) includes p99, peak vertices, pending scenery, peak frame index and wall seconds. [Raw CSV archive](world-presentation/timings/frames.zip) includes all 13 paired-lap runs. Initial Libam had a 1,324 ms outlier after shader changes. Its old view started 3,095 builds, installed 1,565 and drew at most 18 tiles on trip one. Jobs for tiles awaiting installation could be scheduled again. That pass is unsuitable as a baseline.
- The review runs use the queue correction in both views and local terrain signatures for layout refresh. The final change defers projecting invisible boat and highlight paths while the globe changes relief. The table pairs **review old** with **deferred new**. Only the opt-in path changed between them. This reduced the new Libam first-trip count over 50 ms from 30 to 2, but the worst single interval increased from 288 to 376 ms. The old view also did substantial repeat work at both busy sites. I did not isolate the cause of that churn. The remaining costs are open under the sprint's bounded optimisation policy.
- The [Libam](world-presentation/libam/flight.txt) and [Kilapash](world-presentation/kilapash/flight.txt) capture logs and the two films are from the review stage before that last deferral. Matched stills and the final timing rows include it. The clips use fixed steps and can hide late tile arrivals.

### Running simulation

At the busy save's home, with 30 years/s selected, the [existing run](world-presentation/timings/pace-old.txt) advanced 41 years in about six seconds (6.89 years/s), and the [replacement run](world-presentation/timings/pace-new.txt) advanced 41 (6.79 years/s). Both ended with 2,275 villages. Both missed the requested speed. The first instantaneous sample was unavailable. Published reach ended at 243 and 237 km respectively. These short live runs include the camera's attention feedback and do not establish a simulation regression or equivalence. The separate fixed-input contract above is the outcome check.

## Migration and switch criteria

| Area | In the draft | Before retiring the comparison |
|---|---|---|
| Globe, region, local land | Same scene, camera, light, world textures and ocean. New basin atlas and relief treatment. Sparse children continue the regional mesh. The old globe remains the distant shell and covers missing tiles. | Check fast sideways travel, cube corners, coast and polar transitions at every preset. Bound the time spent waiting on parents. Reduce visible changes as levels arrive. |
| Camera and tools | Actual published triangles for close land hits, placement and clearance. The old tangent and sphere paths remain for misses, open water, distant picks and explicit radii. | Exercise horizon picks and edits while tiles change. Recheck brush position near overlapping banks and quantify the remaining pixel error. |
| Water, roads, fields and settlements | Shared local surface, original river course and original site survey. The coarse site survey stays pinned so more detail cannot relocate a settlement. The short approach is presentation only. | Inspect joins where the nearest reach changes, river engineering, floods, coastal harbours, steep plots and winter. Verify a flood-prone village in a running flood. Correct the remaining sunk bases. |
| Scenery and traffic | Existing models, revisions for ground changes and local crossing geometry. Long-distance boats and highlights still use cached course projections. Scenery can catch up after the ground. | Refresh remaining course followers against visible water, check moving craft and bound late upgrades. |
| UI, maps, early planet and film | Retained UI, overlays, command contracts, early globe and existing cinematic and debug views. The scripted acceptance flight uses the interactive camera. | Cover the other maps, creation, cinematic and world changes. Test supported renderers and lower-end hardware by hand. |

**Leave the switch off by default.** I can follow the river and find both crossings, especially in the oblique valley view. The regional haze and coarse basin ink still hide some turns. Long stretches read as straight and some fields as repeating bands. A composition pass should preserve the shadows on the shoulders and break up those broad field edges. Slow frames and visible arrivals remain the largest obstacles to a continuous live descent. After the checks above and an agreed performance decision, make the new path the only default, remove the flag, the old local sampler and styling branches, and keep the replay, audit and frozen comparison evidence.

## Failed and limited runs

- The initial fixture survey stalled on unsupported data. I stopped that survey and added a load check. The loader rejects versions 14 and 19. Only the two supported saves above count here.
- An early native build hit a name conflict with Godot's Key enum. A stale extension also rejected the changed arguments. Renaming the type, rebuilding and reimporting resolved them. The first contract printed success alongside a script dependency error. Loading the script after initialization gave a clean run.
- An early stills run reached its frame cap. An unsettled town sample showed 77 high objects. The recorded stills wait for streaming and check settlement of the terrain. They do not rule out visible popping during motion. The first relief pass lost three Libam homes. Grading the apron recovered them without moving the site.
- The first Population image was almost black before the worker finished. The replay now waits for the requested layer with a timeout. Both overlay-only reruns passed. The six new map images above are from those reruns. The first Kilapash film stopped during capture. Its replacement starts again at frame zero. Both complete films were decoded and checked at 871 frames each.
- Local native tests were targeted. No full local platform matrix, extended running-world comparison, human wayfinding study or exhaustive survey of biomes, river moves and flood behaviour was run.
