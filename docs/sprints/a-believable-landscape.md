# A Believable Landscape

Part 2 now shows connected river water and low-key signs of trouble above the places experiencing it. The player can stay with a village as events unfold elsewhere. As the view pulls back, tree crowns simplify and the regional terrain carries the extent of the forest.

## Starting point

- Source commit `36423c161f8c47fc3e1a599d2e82046c90b0fbbd`, the Dec 8, 2026 `main`. The baseline used the Windows x86-64 debug GDExtension built from that commit.
- Godot 4.7.2 stable `ed1daf0bf` on Windows 11 Home build 26300. Ryzen 7 7800X3D, Radeon RX 9070 XT, driver 32.0.32029.2010, 32 GB RAM. Vulkan Forward+, High graphics preset, 2560 × 1417 rendered viewport.
- [Seed 1, 401 elapsed years](a-believable-landscape/landscape-y401.societas), generated in the baseline build with the default presets. SHA-256 `6f80833e6a51011a2c400c059abc9130362c931bd1229538d3bd65222554d295`. An older Knowledge Travels walkthrough save failed to load with “corrupt history of the eons,” so this sprint used a fresh save from the play scene. The save opened in both builds.

## Rivers

The regional terrain shader shades the union of the channels, so the water crosses a shared node without overlapping ribbon ends. It uses the segments in [RiverMask](../../game/scripts/river_mask.gd), the same geometry used for tree, village and landing clearance. As the channel meets the sea, its bank shading fades and the shore foam opens across its mouth. Flow, silt and white water still come from the season's reach data. Seasonal colour changes within a stable channel footprint keep the visible bank aligned with the placement mask. Dry channels retain clearance for when flow resumes.

[SocietyView](../../game/scripts/society_view.gd) still samples the existing skiff centre lines, including the original endpoint of navigable courses. Trade and navigation continue to use the simulation's travel modes and passages.

The left panel is the baseline and the right panel is the sprint build in each pair. The camera, save and zoom are matched, with names and route overlays hidden.

- [Tributary junction](a-believable-landscape/confluence.jpg)
- [River mouth](a-believable-landscape/mouth.jpg)
- [Tributary from a lower angle](a-believable-landscape/confluence-oblique.jpg)

## Town badges

Before this sprint, the default **On warnings and crises** bell could pause for either, and a stop at high speed brought the clock back to its default speed. **On crises** could slow for a warning and pause for a crisis. The HUD panned to the event when a tool was idle and drew a pin with a pulsing ring. The ordinary warning, hunger and upstream response rings were drawn even while the clock ran.

[SocietyView](../../game/scripts/society_view.gd) now projects a badge above each affected group's drawn location, including settlements moved onto a riverbank or uphill. The sun, waves, snowflake and people glyphs indicate drought, flooding, cold and crowding. Amber means a warning and red means hunger. Hover or activate the badge to read the named cause and food outlook. The badge is keyboard-focusable and exposes the same explanation as accessible text. The time-bar alert buttons can still take the player to a problem on request.

The core stops requesting automatic clock changes for food warnings, crises and raids. The HUD leaves the camera and selection alone when reporting those events. The `F` command can still stop on the next event when the player explicitly asks it to. The forecast thresholds, record and chronicle writers still use their existing rules.

The live check held the camera over the largest village at 30 years per second. A warning appeared elsewhere at 415 elapsed years and a hunger badge appeared at 417. The clock, speed, camera target, zoom and selection stayed as set. After deliberately moving to the affected town, the capture shows several badges at regional zoom while the clock runs at one year per second. [Town badges](a-believable-landscape/town-badges.jpg) ? [A badge's explanation](a-believable-landscape/town-badge-explanation.jpg)

## Forests and terrain

[SceneryView](../../game/scripts/scenery_view.gd) sends the same deterministic tree placements through the existing Blender LOD0, LOD1 and four- to eight-triangle crown meshes. Each tree switches at a stable distance within a band, so a stand changes gradually and individual trees stay in place. The regional terrain layers in woodland from the same biome densities. It clears fields and crowded land and gives way to rock and snow with elevation. Relief remains visible through the canopy.

- [Wooded town pullback](a-believable-landscape/town-pullback.mp4)
- [Dense forest pullback](a-believable-landscape/forest-pullback.mp4)

The clips play matched camera positions at four frames per second. The live timing pass moves along the same paths without screenshot readback.

## Checks

- The full native suite passed 299 cases during implementation. After removing the obsolete ring test and extending clock coverage, the final focused native tests passed 795 assertions. The final Godot smoke and play-flow tests passed. They cover badge placement, state, accessible text, simultaneous problems and easing, and river-mask clearance through a tributary. The live run checked normal play at 30 and 1 years per second. The native fixture checked warning and crisis clock requests at every speed and bell setting.
- The saved camera looks toward the largest village and the densest nearby sampled stand. For each 15-second pullback the camera moves from 0.004 to 0.10 planet radii with a 63° tilt. Both timing runs use one DLL and the same paused save. The [frame-time path](a-believable-landscape/frame-time-path.csv) groups samples by camera distance. The 1% low is the inverse of the mean frame time of the slowest 1%.

| Pullback | Average fps before | Average fps after | 1% low before | 1% low after | Slowest frame before | Slowest frame after |
|---|---:|---:|---:|---:|---:|---:|
| Wooded town | 186.7 | 183.8 | 147.8 | 157.7 | 7.8 ms | 7.4 ms |
| Dense forest | 182.9 | 182.1 | 101.6 | 157.4 | 35.4 ms | 7.9 ms |

The 2 fps 1% low bar passed on both paths. A concurrent renderer affected the baseline forest tail. An earlier isolated baseline registered 150.7 fps over the town and 137.5 over the forest, with slowest frames of 7.6 and 8.6 ms. Both still clear the bar against the final build. Earlier sprint code with a wider crown range dipped to 117.1 and 109.6 fps at the 1% low. The final build fades into terrain canopy sooner, reuses drawn ground heights for foliage, and reduces the per-frame upload budget. Average fps dropped 2.9 over the town and 0.8 over the forest in the final matched pair. These measurements cover the paused pullbacks on this save and hardware.

Run the paths again from the repo root with Godot on the path. Change the mode to `clip`, `stills` or `badges` for the corresponding captures.

```powershell
$evidence = "$PWD/docs/sprints/a-believable-landscape"
Godot_v4.7.2-stable_win64_console.exe --path game --windowed res://scenes/main.tscn -- `
  "--landscape-shots=$PWD/build/landscape-check" "--save=$evidence/landscape-y401.societas" `
  "--reference=$evidence/camera-reference.json" --landscape-mode=timing
```

## Seasonal fairs

The same visible channel can now lead the eye from a skiff to its landing without a seam interrupting the journey. A fair prototype could reuse that landing's route, real trips, transfer cargo and market props. The existing passage, trade and surplus rules still decide which traffic the player sees.
