# Kickoff: A Believable Landscape

## Vision

Make the world more believable and give the player more room to decide where to look. Rivers read as one body of water. Trouble is signalled by quiet town badges instead of rings, and never takes the camera or the clock from the player. Forests and terrain stay readable farther out. The proposals and their checks are in [a visual pass and seasonal river fairs](visual-pass-and-river-fairs.md); this kickoff turns its first three into one sprint. The seasonal river fair is an idea to explore, not part of this sprint.

## Start from the current game

Start from the then-current `main`; record the source commit, Windows build, seeds and saves. Read `society_view.gd` (rivers, rings, settlements), `river_mask.gd`, `trade_view.gd` (routes by travel mode and landings), `scenery_view.gd` and `scenery_assets.gd` (trees and boulders, close up), `region_view.gd`, `graphics_quality.gd`, the warning flow in `part2_hud.gd` and `main.gd` (what a warning or crisis currently pauses, slows or moves), and the [graphics pipeline](../graphics-pipeline.md) and [graphics believability report](reports/graphics-believability.md). Do not duplicate their placement, scale and CI work.

## Build

1. **Continuous rivers.** Make banks and water meet naturally where a tributary joins the main river, and blend each river mouth into the coast. The water texture stays. The water, banks and boat route must agree on where the river is; navigation and trade behaviour stay unchanged.
2. **Quiet town badges.** Remove the trouble rings entirely. Show a small icon above each affected town that suggests the kind of trouble, with the explanation on hover or click. A warning or crisis never pauses or slows time, moves the camera or selects the town. Before changing anything, record what the current flow pauses or moves. Keep the forecast, its cause and the chronicle entries unchanged. The badge does not depend on the game being paused, is readable at the regional zoom, and has a keyboard and text alternative.
3. **Terrain and foliage that stay readable.** Keep the shape of the land and the coverage of forests clear farther into the regional view with cheaper distant foliage and smooth transitions. A forest should still look like a forest, rather than keeping every nearby tree at full detail. Avoid canopy that thins or pops at the switch to distant foliage.

## Scope and boundaries

No river fair, no new trade or navigation rules, no new trouble logic, and no change to forecasts or the record. Scenery adds life and gameplay signals tell the truth (see the design notes' art direction): a badge must reflect real state, and distant foliage is scenery. Keep the frame-time budget; the 2 fps 1% low non-regression bar holds.

## Prove it

- **Rivers:** two close-up before-and-after pairs, one real tributary junction and one river mouth, with the same save, camera and zoom, labels and route overlays off. Look for capped strips, bank breaks and a hard coast edge. Add a second angle or a short clip following a skiff through the join if a seam could hide in stills.
- **Badges:** watch one town while a warning and then a crisis happen elsewhere; time and camera stay as the player left them; looking at the affected town shows its badge. Test with several troubles at once, and with the game running at each speed.
- **Foliage:** record the same slow pullback from a wooded town and from dense forest to the regional view before and after, at the usual preset, with frame times along the path. Watch for popping.
- Tests where the logic is testable (badge placement and state, mask agreement), a labels-off review, and a matched performance run.

## Handoff

Report the source commit, Windows build, seeds, saves and hardware; the three changes and where each lives; the before/after captures and the frame-time path; what the warning flow used to pause or move; inherited stutter separately from new cost; and which parts of the fair idea the new rivers and landings make easier.
