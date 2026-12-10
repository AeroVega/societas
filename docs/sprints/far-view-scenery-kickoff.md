# Kickoff: Far-View Scenery

## Vision

Pull the camera back, or look toward the horizon, and the things that dot the landscape vanish too soon. The land goes bare while the world is still full of forests, farms, villages, boulders and roads. A player who looks far should see a populated land, not a bare mesh with a few nearby props.

[A Believable Landscape](a-believable-landscape.md) fixed the trees. They step down through LOD0, LOD1 and low-poly crowns, then give way to forest painted into the regional terrain. This sprint extends the same idea to every other asset that dots the land, and to the long, low view toward the horizon that a tilted camera produces. The test is simple: from any camera height and tilt the player sees roughly the same land at a different level of simplification, never an empty one.

This sprint comes first in the order because the next sprints add detail and variety to the landscape. That new detail should be built on the far-view system, not retrofitted to it.

## When to start

Start from the then-current `main`. No other kickoff must land first. [A Richer Landscape](a-richer-landscape-kickoff.md) follows and builds on what this sprint decides about distance, so coordinate any shared change to `scenery_view.gd` or `scenery.gdshader` with it.

## Start from the current game

Record the source commit, Windows build, seeds, saves and hardware. Read:

- [A Believable Landscape](a-believable-landscape.md), especially "Forests and terrain" and its frame-time path, which is the baseline for the timing bar.
- `scenery_view.gd`: the 20 km tiles, `TREE_BANDS`, `BAND_BLEND`, `TILE_REACH`, `MAX_TILES` and the per-frame upload budget. Boulders use only LOD0 and LOD1 today; trees alone have the crown band.
- `scenery.gdshader`, `scenery_assets.gd` and `scenery_palette.gd`.
- `places_view.gd` and `society_view.gd`: how villages, fields, harbours, roads, walls and ruins are drawn at each zoom, and what replaces them when far away (`settlement_cluster.gdshader`).
- `region_view.gd` and `region.gdshader`: the regional terrain that has to carry whatever the models stop drawing.
- `camera_rig.gd`: the camera's height, tilt and reach, including how low and how far it can look toward the horizon.
- `graphics_quality.gd` and the [graphics pipeline](../graphics-pipeline.md): the three presets and what the High benchmark covers.

**Begin by measuring, not assuming.** Before changing anything, build a table of every asset family (each tree family, boulders, houses and town models, fields, roads and ways, walls, ruins, boats, carts, people, props) with the camera distance and tilt at which it disappears, and the cause in the code: a band constant, tile reach, the tile cap, a per-instance visibility range, a shader fade, the known-land limit or something else. Report which families vanish first. The table sets the sprint's scope; fix the worst gaps before the minor ones.

## Build

- **A distance budget for every family.** Give each family a far representation and a distance at which it hands over to it, so nothing simply ends. Likely forms are terrain-painted masses (as forest already is), clustered silhouettes, impostors or cards, and thinning that keeps a stable per-item selection. Use the cheapest form that still reads. A far village is a smudge of roofs and fields, not a missing place.
- **The horizon.** At a low camera and a long look the far land must not go bare or flat. Check the oblique view, which stresses different distances than the top-down pullback. Distant relief, forest and settlement patterns should all be visible against the sky.
- **No popping.** Hand-overs use stable distances with staggered blends, as the trees do. A pullback and a slow pan across a village edge must not show items blinking in or out.
- **Truthful far views.** Far representations follow the same state as the near ones. Fields cleared by the core stay cleared. Forest is where the biome puts it. Towns and ruins mark real places. Never draw settlement or movement that the simulation does not have (see the design pillar in the [sprint README](README.md#shared-direction-for-future-sprints)).
- **Presets.** Use the one table in `graphics_quality.gd`. Low and Medium may reduce the far range; they must not drop a family entirely.
- **Memory and upload budget.** Keep the tile cap and per-frame upload budget in mind. A longer reach must not grow tiles without bound.

## Scope and boundaries

Do not change the simulation, the save format or gameplay. Scenery stays decoration, not state. Do not add new asset art beyond the far-view forms this sprint needs; richer models and new landforms belong to [A Richer Landscape](a-richer-landscape-kickoff.md). Keep the 1,500 km known-land reach as an opening limit (see the [roadmap](../../ROADMAP.md#3-deepen-societies)): this sprint is about showing the known land far away, not showing land the player has not reached. Keep the 2 fps 1% low non-regression bar unless Connie explicitly changes it.

## Prove it

- The measurement table, before and after, with each family's vanishing distance at the same tilt.
- The same slow pullback as [A Believable Landscape](a-believable-landscape.md) from a wooded town, a dense forest, a coast with a harbour, a farmland valley and a mountain boulder field, and a long low horizon pan in each, with labels and overlays off. Name any pop you see.
- A frame-time path along each, matched DLL and save, High preset, compared with that sprint's baseline; then Low and Medium at least once to confirm that no family vanishes.
- Native and Godot smoke checks, and save/reopen at far zoom.
- A short playtest with someone new: pull back and look at the horizon, then say whether the world looks empty anywhere it shouldn't.

## Handoff

Report the source commit, Windows build, seeds, saves and hardware; the measurement table and the causes found; what each family now does at each distance; the clips and frame-time paths; checks and costs; and what remains too costly to draw far away.
