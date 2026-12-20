# Libam river valley

**Try F8, then F6.** The town sits above the bend, with crops on the broad bench. Follow the earth road upstream to F9, where the bridge approaches run square to the channel. F5 shows how the houses meet the ground. F7 takes you back above the ridges.

[Compare the four views with a slider](river-valley/comparison.html) or open the original 1280 × 720 PNGs.

| Camera | A · Live | B · Valley |
| --- | --- | --- |
| F7 · Region | [A](river-valley/a_region.png) | [B](river-valley/b_region.png) |
| F8 · Approach | [A](river-valley/a_approach.png) | [B](river-valley/b_approach.png) |
| F9 · Crossing | [A](river-valley/a_crossing.png) | [B](river-valley/b_crossing.png) |
| F5 · Town | [A](river-valley/a_town.png) | [B](river-valley/b_town.png) |

## Play on Windows

This worktree is prepared. From the repository root, run the first command. On a clean checkout with the usual build tools and godot-cpp submodule, use the second instead.

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\river-valley.ps1
powershell -ExecutionPolicy Bypass -File .\tools\river-valley.ps1 -Prepare
```

The game opens paused in A. Allow time to load the save and prepare the mesh. Use the normal wheel to descend, left drag to pan, right drag to orbit or tilt. F6 switches A/B. Give scenery and buildings time to repopulate after each switch. F10 hides the caption. Esc exits. Time and gameplay shortcuts are held during inspection. Start the game normally to play without the experiment.

Append `-Mode Stills` or `-Mode Flight` to reproduce the comparisons in `build/valley-Stills` or the timings, probes and wheel frames in `build/valley-Flight`. Run separately with the game closed. Flight uses the actual rig and injected game input. The stills check exact transform, floating origin, field of view, sun, tick and pause state. Both use the regular High terrain, camera and directional lighting with the normal close sun held fixed, route symbols and HUD hidden. A uses the live mesh, shader, placement and crossing paths.

Source was `main` at `eb68e51195bd80049974199b3bcb12ac9ada40ef`. Built the Windows x86-64 template_debug GDExtension with SCons and MinGW. The checked-in [year 1100 save](peoples-you-can-tell-apart/peoples_apart_y1100.societas) had no bridge. [The fixture script](../../game/tests/valley_save.gd) ran 60 ticks offline at the fastest speed and froze year 1160 in `build/libam.societas`. The file used here had SHA-256 `70085A6A09A7E8670CB452C128009D86EEA997AEB81577F19E52918ED32FFDD1`. Keep the generated file for exact replays. The run used one DLL and one load for each A/B pair. The tool uses separate settings and save paths, with autosave stopped.

## Where the relief went

[The regional height function](../../sim/core/src/sim/region.cpp) already blends seeded fractal and ridged detail. The largest wavelength is 45 km, the smallest rolling octave about 1.4 km. The ridged share starts at zero until the three surrounding cell heights differ by 300 m. Even the finest ordinary High tile has 40 intervals across roughly 150 km here. A roughly 103 m river is far smaller than one interval. The river shader paints water over those triangles. Increasing amplitude alone would also tilt the water and lots. The original crossing stretches one arch between mask edges. Radial plots and plinths compensate for the slope after choosing the layout.

## What B changes

- [One terrain tile](../../sim/bindings/valley.cpp) keeps its live anchor and edge stitching. Interior triangles subdivide down to about 2 m near the crossing. The tile keeps 75,761 vertices through the tested zoom. Relief blends out from 5.6 to 9.6 km. The existing seeded noise gives the sides spurs, folds and weathering. The saved river mask and sampled course constrain the floor. The rendered width at the bridge is 102.7 m in both views, distinct from the simulation's 148.4 m width estimate.
- [The local shader](../../game/assets/shaders/region_body.gdshaderinc) exposes earth on the cut, breaks up the wet margin inside the mask, fades crops on steep ground and paints the approach. Soft contact shading follows the held sun under the bridge and retained homes. The stock arch becomes five bays with piers. Lihish stays at group 6's established site, about 2.2 km from crossing cell 86213. The graded lot and street-facing plots change its depiction only.
- [The two opt-in bindings](../../sim/bindings/sim_core.h) prepare and select the mesh. The regular grid sampler cannot describe the refined triangles, so placement, camera height and the ground audit query their planes. The rig casts against those same triangles in metres to find the near bank. This is a local exception for a single frozen place. There is no new world generator, river simulation, saved data, route or settlement command.

## Playtest and cost

Godot 4.8 stable, Vulkan Forward+, Radeon RX 9070 XT, High, 1280 × 720 windowed, uncapped, VSync off. The [flight](../../game/tests/valley_flight.gd) ran A first and B second. Each pass traced 180 poses in and 180 out, from about 10.4 km to the normal minimum of 115 m from the target and back. The same tile remained present at all 360 matched poses. These are elapsed frame intervals including view workers, submission and rendering, with no readbacks or file writes during the timed path. The simulation stayed paused. This cannot measure simulation pace, GPU time alone or cold streaming.

| Final flight | Median | p95 | p99 | Worst | Over 33.33 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| [A · Live](river-valley/a_frames.csv) | 7.57 ms | 42.47 | 48.09 | 53.39 | 40 / 360 |
| [B · Valley](river-valley/b_frames.csv) | 10.43 ms | 45.93 | 49.64 | 53.13 | 60 / 360 |

Both hitch. B adds about 2.9 ms at the median and 20 more slow frames, with 27 on descent and 33 on return. Scenery was pending on 30 of A's slow frames and 33 of B's. Neither pass sampled terrain jobs in flight. That overlap cannot identify the cause of every stall. F6 to the second process frame took 93–181 ms, excluding the rest of the visible scenery refill. Mesh preparation through bridge construction took 2.19 s once, before the picker and timed passes. The experiment still clears and rebuilds place and scenery batches on each toggle.

- The bank profile at offsets −74, −66, −50, 0, 50, 66 and 74 m was 7.00, 6.18, 0, 0, 0, 6.22 and 7.00 displayed metres relative to the water. I saw the deck meet the road, no obvious river spilling over the bank and no open crack in the sampled fade edge. The water is shaded on the lowered surface. The blue lines in cultivated plots are the existing field treatment. The road and shoals are visual, with no new pathfinding or flow physics.
- All 324 B ground picks hit. Worst reprojection errors were 2.52 px at the bridge, 3.30 on a bank, 0.51 at the 9.6 km edge and 0.29 on a ridge. Picking returns the ground beneath a deck or roof. This tests ground targeting, not object selection. Four F6 events swapped meshes at fixed poses and returned to the original tick. Four wheel steps in and back out at the bridge passed, with at least 1.55 m clearance in 136 bottom-edge samples.
- The existing 150 m town audit found 28 of 977 A instance entries over 0.5 m buried, zero of 954 in B, and none over 0.5 m floating in either. These counts include scenery and multiple model detail levels. The audit excludes the custom bridge. B retained 15 home plots versus 18 in A after clearance. The simulated population and site are unchanged.
- The headless smoke test passed. A 50-frame normal startup exited cleanly with a warning that Mailbox VSync fell back to Enabled. The flight explicitly disabled VSync. I inspected game captures and scripted flights, not an uninterrupted human play session. Asset bands and scenery can still pop in. The probe covers one edge, one season and one graphics preset. Zooming out beyond this L6 tile's lifetime can drop the whole refinement. Free camera positions over raised slopes can become occluded when switching from A. Use the matched presets for comparisons.

### Iteration record

An early shelf made a cliff upstream. Blending back to the course and retaining small dry shoals helped. Earlier captures also exposed overly dark hill facets and a mismatched low crossing tilt. A duplicate local name stopped one capture. I corrected it, then verified in the running game because isolated script checking could not resolve the Game autoload.

The first flight used a steeper opening view. A/B median was 7.38/9.89 ms, p95 40.15/43.87, with 38/56 slow frames. F6 took 320–382 ms. I narrowed the swap to one terrain material and stopped rebuilding society data, adjusted the infill from 14 retained homes to 15 and added contact shading. The lower flight measured 7.27/11.13 ms median, 40.97/47.71 p95, 41/66 slow frames. The wheel frames exposed a sky gap where opposite banks cancelled in the camera's slope estimate. The one-sided rise check fixed the gap but an immediate pivot refresh moved one of four F6 comparisons (7.33/10.68 ms median, 43.59/45.51 p95, 43/62 slow frames). Deferring that refresh until movement produced the final run above. The measurements vary and the changes overlapped. Only the final pair represents the handed-back code.

## Recommendation

Keep testing in this engine. The clearest gain is how the crossing, road, fields and lots share a cross-section. The existing lighting, floating origin, noise, tile stitching and stock assets were enough. Before another valley, isolate a shared local surface for rendering, ray hits, clearance and placement, with a way to invalidate only affected batches. Today the regular height grid, triangle picker, scenery rebuilds and field mask each need special handling. The three lost plots and higher frame cost are reasons to test that boundary next. This one resident tile cannot establish the cost of a world full of such valleys.
