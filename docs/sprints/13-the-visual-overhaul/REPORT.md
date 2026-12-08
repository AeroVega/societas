# Sprint 13 report: the visual overhaul

The brief is [13-the-visual-overhaul.md](../13-the-visual-overhaul.md); the plan is [13-the-visual-overhaul-plan.md](../13-the-visual-overhaul-plan.md). This sprint changes only what is drawn. The simulation, its state, its rules and the controls are unchanged; every model that looks like game information is drawn from state the snapshot already carries.

- **Baseline:** `1c252fd` (Sprint 12 merged as PR #26).
- **Final:** the PR's head (the report's own commit sits on top of the last code commit).
- **Nobody has played it.** Everything below comes from captures, benchmarks and tests run by the agent.

## What changed for a player

Close up and at the regional zoom (the planet view is unchanged):

- **The land has a cover of its own.** Conifers, broadleaves, palms and scrub grow by biome, thinner on steep ground and none above the treeline (2,300 to 3,300 m), with boulders on high and steep ground and in the deserts. One mesh serves every biome: the colours come from a palette row per biome, so a broadleaf in the Savanna is dry and pale and one in the Temperate rainforest dark and wet. Trees step down to a lower-detail model and then to a card with distance, and stop at 320 km. Land the core has under fields or crowded with people is cleared of trees. Leaves sway with the planet's clock and stop when time stops.
- **Villages are built from what the core says about them.** Farmsteads have one hut, a hamlet three, a village six and a hall, a town ten, all facing the centre. Granaries stand where they farm, pens where they herd, fields around farming villages (a share resting fallow, terraces above 900 m), baskets by the doors, a gate wall at a village and up. The roofs turn amber when the year ahead looks thin and red, breathing slowly, when people are hungry; the huts, granaries and pens look worn when the stores are nearly gone. Doorways are lit at night only where people live.
- **Fields follow the society's season:** short green shoots, then tall ripe rows, then stubble and stooks in the lean season; thin where the harvest is poor.
- **Harbours stand where the sea routes make landfall.** While the crossing is open, boats are moored at the jetty and rock on the water, goods stand on the quay and a warehouse stands at a village of some size. When the storms close it, the boats are drawn up on the sand and still, the quay is bare and the warehouse dark.
- **The trade boats are sailing hulls with a pale wake,** drawn larger than the harbours' boats; they still travel only open sea routes.
- **Open land routes are laid as roads:** a track, or paved stones where a route over it carries 300 or more a year; a way shared by several routes is laid once.
- **Old village sites (Sprint 8) are ruins** in a ring on their bare ground: roofless walls, overgrown foundations and a fallen hearth. **Villages left or burned in a raid** stand roofless, grey or charred, and sink and grow over as their mark fades over forty years.
- The old hut cluster still draws the villages from the planet view; close up, the new models replace it.

## Baseline checks (before any change)

| Check | Result |
| --- | --- |
| Gate 1: `git log main` shows Sprint 12's merge | Passed (`1c252fd`, PR #26) |
| Gate 2: Sprint 12's report records the four owner decisions of Dec 7 as built | Passed ("Dec 7 follow-up: the four decisions built"); the README row still read "PR open, not merged", which was stale, and this sprint's first commit corrects it |
| Build (`scons`) | Succeeded; the baseline's DLL was copied into a scratch worktree at `1c252fd` for the before captures and benchmarks |
| Native suite (`build/sim_tests.exe`) | 271 passed, 0 failed, 38 skipped |
| Blender | The owner's MCP add-on answered on `localhost:9876` (`get_objects_summary`, Blender 5.3); its glTF export failed through the add-on, so the same Blender builds the assets in the background from a script (see "Assets") |

## Phase status

| Phase | Status | What was done, or why not |
| --- | --- | --- |
| **1. Art direction and baseline** | Done | Gates, baseline checks and frame times; the cue table in the plan ("Signals and scenery"); a capture driver (`game/scripts/visual_shots.gd`) that the baseline build runs too, so every before and after pair has the same save, camera, viewport and settings. |
| **2. Landscape** | Done close up and regionally; not at distance | Trees and boulders by biome, slope and height in 20 km tiles placed on worker threads; one palette row per biome. Not done: the brief's "at distance, make mountains, forests and coasts distinct". The planet view is unchanged (see "Known limits"). |
| **3. Places** | Done | Villages by level, way of life, food outlook and stores; fields by the society's season; harbours busy or idle at the sea landfalls; roads on open land routes; ruins on old sites; raided villages roofless; the trade boats' sailing hull and wake. |
| **4. Verify** | Done | Matched stills and four fixed-step clips (busy and closed crossing, living village and old site) before and after; benchmarks alternating with the baseline, twice; the native suite, the smoke test, and the save and reopen, trade and history checks (see "Checks run on the final code"). |

## Assets

Sixteen families, 48 variants, 108 meshes (the floor was 12 families of 3). **Source and licence: every asset was made in Blender 5.3 this sprint by the project's own generator, `game/assets/art/src/societas_art.py`, and is under the project's MIT licence. No third-party models, textures or palettes are used.**

- Each family is one `.blend` beside its `.glb` export in `game/assets/art/<folder>/`, with one mesh per variant and LOD. Rebuilding every family is one command: `blender --background --factory-startup --python game/assets/art/src/build.py -- all` (or name families after `--`). `preview.py` renders a contact sheet of built families.
- The meshes carry palette slots in their vertex colours, not colours. The colour comes from `game/scripts/scenery_palette.gd`, a 16 × 16 palette with one row per biome named as `classify_biome` names them, so no family needs a mesh per biome.
- Godot imports the `.glb` files with its own LOD generation off (the models have their own), and with the Blender importer off (`project.godot`), since the `.blend` files are sources, not game assets.

Triangles counted from the exported `.glb` files, LOD0 / LOD1 (/ the far trees' card), against the kickoff's caps:

| Family | Variants: measured triangles | Caps (LOD0 / lower) |
| --- | --- | --- |
| `tree_conifer` | young 194 / 56 / 4, mature 440 / 78 / 4, old 394 / 78 / 4 | 3,000 / 800 |
| `tree_broadleaf` | young 104 / 32 / 8, mature 488 / 88 / 8, old 576 / 116 / 8 | 3,000 / 800 |
| `tree_palm` | young 48 / 16 / 8, mature 188 / 36 / 8, old 208 / 42 / 8 | 3,000 / 800 |
| `tree_scrub` | young 240 / 40 / 8, mature 416 / 76 / 8, old 148 / 56 / 8 | 3,000 / 800 |
| `crop_field` | ripe 66 / 34, harvested 214 / 66, fallow 234 / 18 | 400 / 100 |
| `livestock_pen` | settled 422 / 182, worn 288 / 102, abandoned 198 / 18 | 800 / 200 |
| `hut` | settled 76 / 16, worn 118 / 46, abandoned 144 / 44 | 4,000 / 1,000 |
| `hall` | settled 280 / 64, worn 308 / 92, abandoned 372 / 44 | 4,000 / 1,000 |
| `granary` | settled 356 / 134, worn 358 / 134, abandoned 336 / 142 | 4,000 / 1,000 |
| `warehouse` | settled 106 / 26, worn 112 / 32, abandoned 54 / 54 | 4,000 / 1,000 |
| `boats` | rowing 208 / 60, sailing 272 / 100, moored 248 / 96 | 5,000 / 1,500 |
| `harbour_props` | rope coil 692 / 104, basket 156 / 44, dock post 126 / 22 | 800 / 200 |
| `ways` | track 68 / 2, paved 106 / 26, bridge 128 / 64 | 400 / 100 |
| `walls` | field wall 80 / 18, terrace step 120 / 12, gate wall 140 / 18 | 400 / 100 |
| `boulders` | rounded 80 / 20, slab 160 / 40, split 180 / 40 | 800 / 200 |
| `ruins` | collapsed wall 236 / 36, overgrown foundation 190 / 50, fallen hearth 232 / 36 | 4,000 / 1,000 |

Every mesh is under its cap, most by far: at these zooms a hut is a few pixels to a few dozen across, and the scenes draw tens of thousands of instances, so the models spend their triangles on silhouette (roof pitch, eaves, a sail's belly, a trunk's lean) and leave the rest to the palette and the baked shade. The bridge is built but not placed (see "Known limits").

## Signals and scenery

The cue table is in the plan ("Signals and scenery"); the owner reviews it after the sprint. How each pair was checked:

| Signal and its counterpart | Checked by |
| --- | --- |
| Trade boats against moored and beached boats | The `crossing-close`, `crossing-regional`, `harbour-close` and `harbour-mid` stills of `trade-y418-open` against `trade-y420-storms`; clips `motion-busy` and `motion-closed`. With the crossing closed no boat travels, and the beached boats don't move. |
| Busy harbour against idle harbour | `harbour-close` and `harbour-mid`, `trade-y418-open` against `trade-y420-storms`: jetty and boats on the water, goods and a lit warehouse, against boats drawn up on the sand, a bare quay and a dark warehouse. |
| A village's level, habitation and food outlook | `village-close`, `village-low` and `home-close` of `trade-y418-open`, and the three `peoples-y510` views. |
| Roads only on open land routes | `home-close` and `home-regional` of `trade-y418-open`: roads lie along the routes' lines. |
| Old village sites against living villages | The `remembers-y620` `oldsite-*` views against `movedvillage-close`; clips `motion-living` and `motion-abandoned`. The ruins don't move and aren't lit; the living village's doorways are. |

No cue had to be given up. Two changed while building: the hungry village's huts were first to be worn while it was hungry, and are now worn where the stores are nearly gone (hunger itself shows on the roofs, which can change every year without laying the village out again); and a road shared by several routes is laid once rather than once per route.

## Performance

**Hardware and settings:** AMD Ryzen 7 7800X3D (16 threads), AMD Radeon RX 9070 XT (Vulkan 1.4.359), Godot 4.7.2, Forward+, graphics preset High, 2560 × 1440 fullscreen, vsync off; 15 s segments.

**Method:** `tools/benchmark.ps1`, the baseline (a scratch worktree at `1c252fd`) and the final build (`b7c9c02`, the last code commit) alternating, twice (rounds r8 and r9), with nothing else running. This sprint changes no C++, and both builds load the same simulation DLL (the same file, checked by its MD5): a DLL rebuilt by `tools/ci.ps1` in this worktree came out at nearly twice the size and ran Part 2's tick about 0.2 ms slower, which alone took 4 fps off one segment's 1% low, so a comparison across different DLL builds measures the build rather than the sprint. Both builds run the same `benchmark.gd`: this sprint's, which adds two Part 2 segments at the zooms it changes (close-up and regional, a slow turn around the homeland at one zoom), the GPU's measured time, the median frame and an `--only=<text>` filter for single segments. Part 2 runs from the walkthrough saves: year 418 of `tools/the-trade-overhaul.ps1` and year 510 of `tools/peoples-in-motion.ps1`, the dense scene. The JSON reports are in [bench/](bench/) (`base_*`, `new_*`); rounds r6 and r7 there are the same comparison on the code before `b7c9c02`. Each cell gives both runs.

**The full benchmark (Part 1, then Part 2 on the planet Part 1 grew)**

| Segment | Baseline avg (fps) | New avg | Baseline 1% low | New 1% low | Change in 1% low | Tick ms, base / new |
| --- | --- | --- | --- | --- | --- | --- |
| 1 day/s | 381.5 / 381.3 | 382.1 / 381.1 | 146.4 / 144.5 | 144.2 / 144.5 | -1.0 | 17.4 / 17.2 |
| 1 month/s | 404.0 / 403.9 | 402.7 / 403.7 | 156.4 / 152.8 | 149.2 / 156.7 | -1.6 | 18.5 / 18.3 |
| 1 year/s | 403.3 / 403.3 | 403.7 / 402.6 | 153.9 / 152.9 | 152.4 / 153.6 | -0.5 | 19.0 / 18.9 |
| 10 years/s | 405.5 / 405.2 | 405.4 / 404.1 | 161.3 / 160.4 | 157.1 / 157.4 | -3.6 | 21.2 / 21.0 |
| 1,000 years/s | 405.0 / 405.1 | 405.4 / 404.9 | 168.3 / 166.5 | 166.1 / 167.6 | -0.6 | 21.4 / 21.3 |
| 1 million years/s | 402.9 / 403.4 | 403.3 / 403.3 | 154.2 / 152.1 | 153.8 / 154.9 | +1.2 | 26.4 / 26.4 |
| 1 month/s, sculpting | 383.6 / 383.9 | 382.0 / 381.8 | 120.9 / 120.2 | 118.2 / 118.0 | -2.5 | 39.3 / 39.1 |
| 1 month/s, sculpting with undo | 383.8 / 382.9 | 381.4 / 381.9 | 120.7 / 119.7 | 116.4 / 118.9 | -2.6 | 39.3 / 39.4 |
| 100,000 years/s, a volcanic age | 405.2 / 404.9 | 403.6 / 404.8 | 167.0 / 164.0 | 157.2 / 167.1 | -3.3 | 22.2 / 22.2 |
| 1 million years/s, volcanic ages | 399.6 / 399.9 | 399.1 / 399.3 | 142.3 / 143.7 | 143.9 / 144.3 | +1.1 | 30.0 / 29.7 |
| 1 month/s, comets | 397.3 / 398.3 | 396.8 / 397.3 | 145.8 / 149.5 | 143.3 / 146.9 | -2.6 | 22.5 / 22.3 |
| Part 2, 1 season/s, homeland | 157.1 / 156.9 | 150.0 / 151.7 | 78.6 / 76.4 | 73.1 / 76.2 | -2.9 | 0.1 / 0.1 |
| Part 2, 1 year/s, homeland | 153.4 / 154.1 | 148.0 / 147.9 | 74.8 / 77.1 | 73.9 / 71.6 | -3.2 | 0.4 / 0.4 |
| Part 2, 3 years/s, homeland | 150.6 / 146.5 | 135.3 / 139.7 | 65.0 / 59.4 | 55.2 / 60.6 | -4.4 | 0.8 / 0.8 |
| Part 2, 10 years/s, homeland | 151.7 / 151.8 | 145.4 / 145.3 | 74.2 / 73.5 | 71.5 / 69.9 | -3.2 | 2.7 / 2.8 |
| Part 2, 30 years/s, homeland | 162.6 / 163.3 | 156.4 / 156.7 | 96.7 / 98.6 | 89.3 / 87.7 | -9.2 | 7.0 / 7.1 |
| Part 2, 30 years/s, planet view | 186.7 / 186.8 | 185.7 / 187.0 | 64.5 / 65.0 | 64.4 / 65.0 | -0.1 | 7.0 / 7.1 |
| Part 2, 1 year/s, rain armed | 148.3 / 148.7 | 143.0 / 142.6 | 65.4 / 67.3 | 62.5 / 60.8 | -4.7 | 0.5 / 0.4 |
| Part 2, 1 year/s, river tool armed | 149.7 / 150.6 | 145.0 / 146.1 | 67.8 / 68.1 | 68.4 / 71.0 | +1.8 | 0.5 / 0.5 |
| Part 2, 1 year/s, close-up | 176.6 / 177.0 | 156.6 / 158.0 | 81.7 / 83.4 | 72.8 / 75.1 | -8.5 | 0.5 / 0.4 |
| Part 2, 1 year/s, regional | 146.5 / 146.3 | 143.6 / 144.1 | 75.5 / 77.1 | 76.4 / 76.9 | +0.4 | 0.5 / 0.4 |

**Part 2 from year 418 of the trade walkthrough (the open crossing)**

| Segment | Baseline avg (fps) | New avg | Baseline 1% low | New 1% low | Change in 1% low | Tick ms, base / new |
| --- | --- | --- | --- | --- | --- | --- |
| Part 2, 1 season/s, homeland | 153.2 / 153.4 | 147.9 / 147.9 | 43.2 / 46.0 | 46.1 / 42.3 | -0.4 | 0.1 / 0.2 |
| Part 2, 1 year/s, homeland | 134.3 / 136.9 | 125.9 / 128.3 | 24.5 / 23.7 | 24.3 / 22.6 | -0.6 | 0.5 / 0.5 |
| Part 2, 3 years/s, homeland | 99.8 / 105.3 | 97.9 / 97.2 | 11.9 / 12.3 | 11.4 / 11.3 | -0.7 | 1.6 / 1.3 |
| Part 2, 10 years/s, homeland | 117.6 / 118.6 | 112.5 / 112.5 | 16.9 / 17.2 | 16.8 / 16.5 | -0.4 | 3.5 / 3.5 |
| Part 2, 30 years/s, homeland | 135.1 / 138.5 | 134.0 / 131.9 | 18.0 / 19.0 | 19.2 / 18.0 | +0.1 | 9.5 / 9.5 |
| Part 2, 30 years/s, planet view | 176.0 / 178.0 | 176.9 / 176.8 | 37.3 / 37.6 | 37.0 / 38.3 | +0.2 | 10.1 / 10.1 |
| Part 2, 1 year/s, rain armed | 128.5 / 129.9 | 124.8 / 121.1 | 44.0 / 45.0 | 41.7 / 40.8 | -3.3 | 0.6 / 0.7 |
| Part 2, 1 year/s, river tool armed | 134.3 / 138.4 | 124.6 / 132.0 | 38.1 / 49.7 | 33.6 / 49.5 | -2.3 | 0.7 / 0.7 |
| Part 2, 1 year/s, close-up | 103.5 / 101.3 | 98.6 / 94.1 | 15.5 / 15.8 | 16.2 / 15.5 | +0.2 | 0.6 / 0.6 |
| Part 2, 1 year/s, regional | 135.5 / 135.3 | 132.3 / 132.3 | 50.7 / 50.4 | 49.6 / 49.8 | -0.9 | 0.5 / 0.5 |

**Part 2 from year 510 of the peoples-in-motion walkthrough (the dense scene)**

| Segment | Baseline avg (fps) | New avg | Baseline 1% low | New 1% low | Change in 1% low | Tick ms, base / new |
| --- | --- | --- | --- | --- | --- | --- |
| Part 2, 1 season/s, homeland | 150.5 / 150.5 | 143.5 / 144.5 | 55.5 / 56.0 | 53.7 / 53.5 | -2.1 | 0.3 / 0.3 |
| Part 2, 1 year/s, homeland | 145.1 / 145.0 | 137.5 / 139.3 | 48.7 / 50.0 | 48.4 / 48.1 | -1.1 | 0.6 / 0.7 |
| Part 2, 3 years/s, homeland | 112.4 / 113.1 | 106.3 / 106.2 | 16.6 / 17.5 | 16.0 / 16.2 | -0.9 | 1.6 / 1.6 |
| Part 2, 10 years/s, homeland | 119.5 / 118.9 | 113.6 / 113.1 | 17.4 / 17.8 | 16.7 / 16.6 | -0.9 | 3.6 / 3.6 |
| Part 2, 30 years/s, homeland | 139.9 / 136.8 | 133.7 / 132.4 | 19.6 / 19.1 | 18.6 / 19.0 | -0.5 | 9.8 / 9.8 |
| Part 2, 30 years/s, planet view | 179.6 / 179.2 | 179.6 / 179.5 | 40.3 / 41.6 | 41.5 / 41.1 | +0.4 | 10.1 / 10.1 |
| Part 2, 1 year/s, rain armed | 116.2 / 118.1 | 112.8 / 117.1 | 20.2 / 20.4 | 17.9 / 19.2 | -1.8 | 0.6 / 0.6 |
| Part 2, 1 year/s, river tool armed | 108.7 / 110.1 | 110.8 / 110.7 | 17.4 / 16.6 | 18.5 / 17.1 | +0.8 | 0.7 / 0.6 |
| Part 2, 1 year/s, close-up | 163.9 / 161.5 | 132.4 / 134.3 | 51.8 / 51.9 | 44.8 / 46.9 | -6.0 | 0.7 / 0.6 |
| Part 2, 1 year/s, regional | 135.5 / 135.4 | 132.7 / 133.4 | 49.9 / 49.9 | 48.9 / 49.8 | -0.5 | 0.7 / 0.6 |

**Reading the numbers.**

- **Part 1 is unchanged** within the runs' own spread: the new models draw only in the region view. The 10 years a second and volcanic age segments (−3.6, −3.3) each come from one run of four (157.1 and 157.2 against 160 to 167); the simulation's tick is the same.
- **The bar is not met close up and in the default world's homeland.** Beyond 2 fps lower at the 1% low, in the mean of the two runs: on the default world the close-up (−8.5), the homeland at 30 years a second (−9.2), 3 years a second (−4.4), a year a second (−3.2), 10 years a second (−3.2), a season a second (−2.9) and the rain tool armed (−4.7); on the open crossing the rain and river tools armed (−3.3, −2.3; the baseline's two river runs differ by 11.6); in the dense scene the close-up (−6.0) and a season a second (−2.1). The other segments, among them every regional and planet view, are within 2 fps.
- **The cost is the GPU drawing the new models.** Close up, with each layer switched off in turn (single runs of the close-up segment): the GPU's time per frame is 5.47 ms with both layers in the dense scene, 5.12 without the places, 5.04 without the trees and 4.79 without either, against the baseline's 4.85 to 4.93; on the default world 5.29, 5.17, 5.01 and 4.87. So the trees cost about 0.3 to 0.4 ms a frame and the places 0.1 to 0.35 ms. The main thread's share was brought under the budget (below); the median frame and the GPU's time move together. At 80 fps a millisecond is about 7 fps, so a 2 fps bar there allows about 0.3 ms for everything this sprint draws. Whether the forests and villages are worth their 0.4 to 0.7 ms, or should be thinned (fewer far trees, a shorter tree range), is an owner decision (below).
- **Average frame rates are lower wherever the new layers draw:** by 2 to 11 fps in the homeland, tool and regional segments (0.1 to 0.6 ms a frame) and by 6 to 30 fps close up (0.6 to 1.4 ms).
- **Simulation tick time is unchanged** (the last column): this sprint changes no simulation.

**Segments below 60 fps (1% low), and why.** Every Part 2 segment run from the two walkthrough saves is below 60 fps on both builds, from 11 fps (the open crossing at 3 years a second) to 56 fps (the dense scene at a season a second). Their worst frames are the snapshot's own: the era sync (up to 150 ms), the textures' upload (up to 72 ms) and the society view's sync (up to 45 ms), measured with `--profile`, all present on the baseline. These are findings for a later sprint: the snapshot at slow speeds, the trade layer's route fetch every two seconds and the continent map's tint every three seconds, as Sprint 12's report names them. On the default world one run of the homeland at 3 years a second is below 60 on each build (baseline 59.4, new 55.2); the new build's other run is 60.6.

**What the new views cost, and how it was brought down.** The first version of the places layer cost the close-up a third of its frame rate. Measured with the profiler and the median frame time (not only the GPU's time):

- **A burst of main-thread work slows every frame after it.** On this machine a 15 ms busy loop every quarter second, with the new layers off, took the close-up from 168 to 107 fps and the GPU's measured time from 4.7 to 7.3 ms: the GPU lowers its clock while it waits, and the frames after pay for it. So the views do their work in slices: the layout as jobs of about 1 ms a frame, buffer uploads within 1.5 ms a frame, the bands' rebuild on a frame of its own.
- **The frame a snapshot arrives on is already the slowest,** so both views skip their work on it, and the places check the snapshot a frame later and lay out the frame after that.
- **A village's food outlook changes almost every year.** It was part of the village's layout, so every village was laid out again each year; the shader now reads it from a small texture by the group's id.
- **The level of detail is chosen in the shader** by each instance's distance, so the camera moving changes only the small near buffers, not every buffer.
- **Roads were laid per route,** about 5,000 pieces with shared ways drawn many times; each way is now laid once, about 450 pieces.
- **The far trees' tiles are sampled on a coarser grid** (64 samples rather than 289), and the far trees are crowns of 4 to 8 faces.
- **Last (`b7c9c02`): no job overruns its frame.** The near buffers refill through the budgeted upload after a layout, the jobs start the frame after the layout, a harbours, marks or roads job starts only at the top of a frame, and a road bucket's pieces are joined once (reading a packed array out of a dictionary copied it for every edge). The large budget for a stopped view applies after a second stopped, since the core stops for a frame at some events. The places' longest frame of work on the open crossing went from 12 ms to under 6 ms.

Close up in the dense scene, single runs of that segment: 94 fps with the first version, 145 fps final, 167 fps with both new layers off (1% lows 24, 49 and 51).


## Captures

All under [captures/](captures/), taken by `game/scripts/visual_shots.gd` on the baseline build (`before_*`) and the final build (`after_*`) from the same saves, with the same camera, viewport (2560 × 1440 fullscreen, graphics preset High, scaled to 1,600 px wide for the stills and 1,280 px for the clips) and time paused for the stills. File names give the tag, the save and its year, the view, and the settings.

Each still has a `before_` and an `after_` file with the same name after the tag. The saves come from `tools/the-trade-overhaul.ps1` (`trade-y418-open`, `trade-y420-storms`), `tools/world-remembers.ps1` (`remembers-y620`) and `tools/peoples-in-motion.ps1` (`peoples-y510`).

| Save | Views | What to look for |
| --- | --- | --- |
| `trade-y418-open` (a sea route open) | `village-close`, `village-low`, `home-close`, `home-regional`, `forest-close`, `mountains-close`, `coast-close`, `harbour-close`, `harbour-mid`, `crossing-close`, `crossing-regional`, `distant` | Villages drawn as huts, halls, granaries, fields and pens where the baseline drew white spires; forests by biome along the rivers; boats on the open crossing and at the harbour; the distant view unchanged |
| `trade-y420-storms` (the crossing closed by storms) | `crossing-close`, `crossing-regional`, `harbour-close`, `harbour-mid` | The closed crossing with its route line and no boats on it; the harbour still standing |
| `remembers-y620` (a village moved away) | `oldsite-close`, `oldsite-low`, `oldsite-regional`, `movedvillage-close` | The old site as ruins (collapsed walls, an overgrown foundation, a fallen hearth) beside the moved village's new buildings |
| `peoples-y510` (several peoples) | `village-close`, `village-mid`, `home-regional` | A dense scene: many villages, their fields, the roads between them, and the forests |

The clips run 12 seconds at 24 fps, a fixed step per frame (`_12s-24fps-fixed-step`), rendered at 2560 × 1440 and encoded at 1280 × 720:

| Clip | What it shows |
| --- | --- |
| `*_trade-y418-open_motion-busy_*` | The open crossing close up: rowing and sailing boats travel the route, where the baseline drew small cones |
| `*_trade-y420-storms_motion-closed_*` | The same crossing closed: nothing travels; only the sea moves |
| `*_trade-y418-open_motion-living_*` | A living village, its fields and the forests around it as the years pass |
| `*_remembers-y620_motion-abandoned_*` | The abandoned site as the years pass: ruins where the village stood |

A paired view was checked by measuring the change between the first and last frames: the busy crossing's boats move along the route; on the closed crossing the change is the sea's glint only.

## Checks run on the final code

On the test machine, with nothing else running. `tools/ci.ps1` ran on `b2c4fa5`; the one later code commit, `b7c9c02`, changes only `places_view.gd`'s scheduling, and the Godot tests, captures and benchmarks were run again on it:

- **`tools/ci.ps1`, all four stages, passed** (on `b2c4fa5`).
  - Repository hygiene: no Godot headers in `sim/core`, no tracked build files, LFS files materialized.
  - Native suite: 271 test cases passed, 0 failed, 38 skipped (835,896 assertions), the same counts as the baseline; the checked-assertions subset 118 passed, 0 failed.
  - Headless Godot: the smoke test and the flow test passed, 221 checks, none failed. Among them, the ones the kickoff names:
    - **Save and reopen:** "saved to a named slot", "the slot loads back", "the world before the commit loads back".
    - **Trade:** "trade is drawn with the people", "and what each village makes, uses and trades, on demand", and the village pointer's trade line ("Makes timber, grain | Gets grain; gives timber | 15% of their food comes by trade").
    - **History:** "the history lists the eons and the society's years".
    - **Terrain:** "with close-up terrain over the known land", "the close-up terrain is the same on every visit", "the known land's rivers show close up", "the river tool finds land beside a river", and the sculpt and roughen brushes.
  - Go launcher tests passed.
  - On `b7c9c02`: the smoke test (45 checks) and the flow test (176 checks) passed again, none failed. The C++ is unchanged, so the native suite was not run again.
  - The flow test's exit prints Godot's RID leak errors (14 dummy textures, 15 shaped texts, 1 font). The baseline's flow test prints the same counts, so they aren't this sprint's.
- **The captures** were taken by loading each walkthrough save in the running game (above): trade routes, harbours and boats, the old sites from the history, and the terrain each draw from the loaded save.
- **The benchmark** as reported under "Performance".
- **Fields and walls on the sea.** The first `trade-y420-storms` harbour capture showed a coastal village's fields and walls standing on the water. Village and marker pieces are now dropped where the land under them is at or below sea level (`places_view.gd`, `_on_land`), and the recapture shows them gone. That fix is in rounds r8 and r9.
- **The last fix draws the same places.** After `b7c9c02` the `remembers-y620` and `trade-y420-storms` stills were taken again and compared with the committed ones: three match exactly, four differ in 24 to 64 of 1.44 million pixels, and `harbour-mid` differs in 2,284 pixels, all in one tile of far trees (the scenery view re-samples a coarse tile finely on its own schedule; its code didn't change). In these stills every village, field, harbour and ruin is the same.

## Known limits

- **The distant view is unchanged.** The brief's Phase 2 asks for mountains, forests and coasts that read as distinct from the planet view. Nothing in this sprint draws there: the trees and places stop at the regional zoom's range, and the planet's surface shader is Sprint 10's. The `distant` stills show it unchanged.
- **Trees can stand over the river ribbons** drawn by Sprint 10, which are the view's lines rather than the land's; the scenery samples the land, not the ribbons.
- **Roads cross rivers without bridges.** The bridge model is built, but placing it needs where the drawn rivers cross a route's way, which the view doesn't compute yet.
- **Seasons and the food outlook are drawn by the shader**, from the society's season and a per-village texture, rather than by laying the models out again; if a later sprint adds a state the shader can't read (a fire, a festival), it will need the layout.
- **The non-regression bar is not met close up or in the default world's homeland.** The new models cost the GPU 0.4 to 0.7 ms a frame close up, which at 80 fps is 6 to 9 fps at the 1% low (see "Performance"). The regional and planet views are within 2 fps everywhere, and so are the walkthrough saves' segments except the dense close-up (−6.0), the open crossing's armed tools (−3.3, −2.3) and the dense scene at a season a second (−2.1).
- **Frame pacing is sensitive to bursts.** A 15 ms burst of main-thread work every quarter second slowed every frame on the test machine by about a third, with nothing new drawn (see "Performance"). The new views keep most frames under about 2 ms of work; a layout frame takes 2.5 to 7 ms about every 1.5 s while time runs, and one harbours, marks or roads job up to 4 ms on the open crossing. The baseline's own bursts (the snapshot's era sync, the textures' upload) remain.
- **Only High was measured.** The graphics presets don't change the new models (shadows are off for them at every preset).

## Owner decisions

1. **The cue table** (plan, "Signals and scenery") is the agent's choice and is for the owner to accept or reject cue by cue.
2. **The art direction:** low-poly dioramas, drawn about 2.4 times the scenery's scale so a village reads among the trees at the regional zoom. Larger, smaller, or true to scale is the owner's call after a playtest.
3. **The frame-rate cost:** accept 0.4 to 0.7 ms of GPU time a frame close up for the forests and villages (the 2 fps bar is missed by up to 9 fps in the segments listed under "Performance"), or have them thinned: a shorter tree range than 320 km, fewer far trees per tile, or fewer field and wall pieces per village.
4. **The distant view:** whether a later sprint should make mountains, forests and coasts distinct from the planet view (not done here).

## Playtest

Not played. The owner's playtest is tracked as a follow-up in [the sprint README](../README.md).
