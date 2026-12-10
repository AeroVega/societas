# Kickoff: A Richer Landscape

## Vision

A player can only learn to read the land if the land has something to read. Today the scenery is thin: the plant table in `scenery_view.gd` covers a dozen biomes with a few tree families each, and boulders come in three shapes (`rounded`, `slab`, `split`). Two stretches of the same biome look alike, and one biome's ground reads much like another's.

Make the land much more detailed and varied, so the player has many more things to look at and each region looks like itself. A basalt coast, a salt hollow, a limestone gorge, a sandstone mesa, a granite upland and a glacial moraine should look different from one another without a label. This is also the groundwork for [Reading the Rock](reading-the-rock-kickoff.md), which will teach the player to smell resources in what they see. This sprint builds the vocabulary of ground and rock; it does not yet give any of it meaning in the simulation.

## When to start

Start after [Far-View Scenery](far-view-scenery-kickoff.md) has landed on `main`, so that new detail is built on its far-view system. If that sprint is still open, coordinate any shared change to `scenery_view.gd`, `scenery.gdshader` or the terrain shaders before building on them.

## Start from the current game

Record the source commit, Windows build, seeds, saves and hardware. Read:

- `scenery_view.gd` (the `PLANTS` and `ROCKS` tables, tile sampling, the clearing rules), `scenery_assets.gd`, `scenery_palette.gd` and `scenery.gdshader`.
- `region_view.gd`, `region.gdshader` and `planet_surface.gdshaderinc`: how the regional terrain blends sand, strata, alpine rock, snow and vegetation, and what drives each.
- The [graphics pipeline](../graphics-pipeline.md) and the asset workflow it describes. Models are built in Blender (`game/assets/art/<family>/<name>.blend`, exported as `.glb`); `game/assets/inspiration` holds the reference sheets, including natural stones, desert arches, palms, snow and diverse trees.
- The terrain and climate fields the land is drawn from: elevation, slope, moisture, temperature and the volcanic provinces (`terrain.h`, `climate.h`, the biome rule). Variety should come from these real fields.
- [Far-View Scenery](far-view-scenery-kickoff.md): the distance system each new asset must fit.

**Begin with a survey.** Build a gallery of the existing land by biome and by landform at a close, a middle and a far camera, with labels off. List where the land is monotonous: which biomes look alike, which ground has no texture variety, where rock is missing. Use it to choose what to add. Show Connie the gallery before starting new art.

## Build

- **More kinds of rock and landform.** Add families that suit the world's own geology: outcrops, strata and bands on slopes and cliffs, scree and talus, tors, arches, mesas and buttes, basalt columns and cones where volcanism is high, dunes, salt crusts, moraine, gravel bars and sea stacks. Choose forms the terrain can plausibly produce and the player can tell apart.
- **Ground that changes.** Give the terrain shader more ground types and transitions: soil colour that varies by region and wetness, rock faces that show strata by elevation and slope, crusts, silt, volcanic ash, snowmelt streaks. The same place must always look the same.
- **Understory and ground cover.** Add the small things between the trees: grass tufts, reeds, heather, cacti, moss and lichen, flowering patches, fallen trunks, driftwood and shells on shores. Draw them with the existing MultiMesh approach and at the distances the far-view system allows.
- **Variety inside a biome.** The same biome should not repeat one pattern. Use deterministic variation from the real fields: dry and lush, young and old stands, burned and recovering, windward and lee sides.
- **A driving "ground kind".** Derive rock and ground variety from a deterministic field built from existing state (slope, elevation, volcanic influence, moisture, distance to coast and river). Keep it as a named, documented field so that [Reading the Rock](reading-the-rock-kickoff.md) can later tie some of it to deposits. Do not give it gameplay meaning now.
- **Budget.** Every new family needs LODs and a far form, uses the shared MultiMesh draws, and keeps within the upload and tile budgets.

## Scope and boundaries

Scenery stays decoration, not state: nothing here is a resource or something the simulation tracks. Do not add resources, ore, deposits or gameplay hints; that is [Reading the Rock](reading-the-rock-kickoff.md). Do not change the simulation or the save format. Variety must follow the real fields; do not scatter random props to look busy (see "A world with memory" in the [design notes](../design-notes.md)). Do not invent biomes or change the biome rule. Keep the 2 fps 1% low bar unless Connie explicitly changes it. Follow the project's art workflow: source `.blend` files kept beside exports.

## Prove it

- Before and after galleries of the same camera positions in at least eight contrasting places (a volcanic coast, an arid basin, a boreal forest, a river delta, a mountain range, a salt flat, a tropical coast, a polar margin), with labels off.
- A recognition check with someone who has not seen the game: shown ten unlabeled stills, can they say which are the same region and which differ, and describe how?
- Determinism: the same seed and save draw the same ground on reload and after a rescan.
- Budget: the cost of the new families at close, middle and far range, with the matched frame-time path from [Far-View Scenery](far-view-scenery-kickoff.md); the 2 fps 1% low bar on High, and a check on Low and Medium.
- Check that new far forms hold at the horizon and during a pullback with no pop.

## Handoff

Report the source commit, Windows build, seeds, saves and hardware; the survey and what it found; the families and ground types added, with the field that drives each; the galleries and recognition check; costs; and the "ground kind" field's name, inputs and where [Reading the Rock](reading-the-rock-kickoff.md) can build on it.
