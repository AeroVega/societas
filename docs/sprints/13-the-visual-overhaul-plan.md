# Sprint 13 plan: the visual overhaul

Brief: [13-the-visual-overhaul.md](13-the-visual-overhaul.md). Report: [13-the-visual-overhaul/REPORT.md](13-the-visual-overhaul/REPORT.md).

Graphics only. No new mechanics, simulated entities or player controls. Every model that looks like game information is drawn from state the snapshot already carries; everything else is scenery that claims nothing.

## Baseline

- Branch `t3/sprint-13-visual-overhaul` from `main` at `1c252fd` (Sprint 12's merge, PR #26).
- Gate 1: `git log main` shows Sprint 12's merge commit. Passed.
- Gate 2: Sprint 12's report records the four owner decisions of Dec 7 as built ("Dec 7 follow-up: the four decisions built"). The README row still said "PR open, not merged"; it was stale, since the merge is on `main`. Passed; this sprint's first commit corrects the row.
- Native suite on the baseline: 271 passed, 0 failed, 38 skipped.
- Frame times: `tools/benchmark.ps1` on the baseline, alternating with this branch on the same day (the report has the numbers). Part 2 runs from the regenerated walkthrough saves: year 510 of `tools/peoples-in-motion.ps1` (the dense scene) and year 418 of `tools/the-trade-overhaul.ps1` (the open crossing). The benchmark gains two Part 2 segments at the zooms this sprint changes, close-up and regional; the baseline runs them with the same `benchmark.gd`.

## Blender

- Checked once at the start: the owner's MCP add-on answered on `localhost:9876` (`get_objects_summary`) with Blender 5.3. Its glTF export failed through the add-on (`'Context' object has no attribute 'active_object'`), so the assets are built by the same Blender in the background from a script: `blender --background --factory-startup --python game/assets/art/src/build.py -- all`.
- The generator, `game/assets/art/src/societas_art.py`, models every variant with bmesh, writes the `.blend` beside its `.glb` in `game/assets/art/<folder>/`, and prints each LOD's triangle count. Rebuilding is one command, so a look can be changed in the source and regenerated rather than hand-edited.
- Fallback, had Blender been missing: the same meshes generated in GDScript at load. It was not needed.

## How the assets are drawn

- One mesh per variant and LOD. Vertex colours carry a palette slot (16 slots: bark, leaf, stone, timber, thatch, crop, cloth and so on), a baked shade and a sway weight, not a colour.
- The colour comes from a 16 × 16 palette (`game/scripts/scenery_palette.gd`): one column per slot, one row per biome, named as `classify_biome` names them (Ocean, Sea ice, Ice sheet, Tundra, Boreal forest, Cold desert, Temperate desert, Grassland, Temperate forest, Temperate rainforest, Hot desert, Shrubland, Savanna, Seasonal forest, Tropical rainforest). A hut in the Hot desert has pale daub and sun-bleached thatch; the same hut in the Boreal forest has dark timber. No biome needs its own mesh.
- One shader for all of them (`game/assets/shaders/scenery.gdshader`) reads the same live data as the land (`globe_common.gdshaderinc`): fields cleared of trees where the core has fields or many people, crops by the society's season and harvest, the season's snow. It also reads each village's food outlook from a small texture indexed by the group's id, so a lean or hungry year changes the roofs without laying the village out again.
- Instancing: one `MultiMesh` per variant and LOD, shadows off (the baked shade carries the form). Trees and boulders stream in 20 km tiles, one tile sampled a frame and placed on worker threads, in three bands (LOD0 to 24 km, LOD1 to 110 km, cards to 320 km, one tree in three at the card band). The places are grouped in chunks (a village, the old sites, the harbours, about 40 km of road). Every chunk is in the LOD1 buffers and the chunks near the camera are also in the LOD0 buffers; the shader shows each instance at one LOD by its own distance, so moving the camera changes only the small near buffers.
- No frame takes long. Layout runs as jobs of about 1 ms a frame, and changed buffers upload within 1.5 ms a frame. On the test machine a 15 ms burst every quarter second, with nothing new drawn, slowed every frame by a third (the GPU lowers its clock while it waits); see the report.

## Assets

The kickoff's floor is 12 families with 3 variants each. This sprint makes 16 families, 48 variants, 108 meshes. Caps are the kickoff's; the measured counts are in the report.

| Family | Variants | Biomes it appears in | LOD0 cap | Lower cap | LODs |
|---|---|---|---|---|---|
| Conifer (`tree_conifer`) | young, mature, old | Tundra, Boreal forest, Temperate forest, Temperate rainforest | 3,000 | 800, then a card | LOD0, LOD1, CARD |
| Broadleaf (`tree_broadleaf`) | young, mature, old | Boreal forest, Grassland, Temperate forest, Temperate rainforest, Savanna, Seasonal forest, Tropical rainforest | 3,000 | 800, then a card | LOD0, LOD1, CARD |
| Palm (`tree_palm`) | young, mature, old | Hot desert (oases), Savanna, Seasonal forest, Tropical rainforest | 3,000 | 800, then a card | LOD0, LOD1, CARD |
| Scrub (`tree_scrub`) | young, mature, old | Tundra, Cold desert, Temperate desert, Grassland, Hot desert, Shrubland, Savanna | 3,000 | 800, then a card | LOD0, LOD1, CARD |
| Crop field (`crop_field`) | ripe, harvested, fallow | every farming village's biome | 400 | 100 | LOD0, LOD1 |
| Livestock pen (`livestock_pen`) | settled, worn, abandoned | herding villages, larger farming villages | 800 | 200 | LOD0, LOD1 |
| Hut (`hut`) | settled, worn, abandoned | every inhabited biome | 4,000 | 1,000 | LOD0, LOD1 |
| Hall (`hall`) | settled, worn, abandoned | villages and towns | 4,000 | 1,000 | LOD0, LOD1 |
| Granary (`granary`) | settled, worn, abandoned | farming villages | 4,000 | 1,000 | LOD0, LOD1 |
| Port warehouse (`warehouse`) | settled, worn, abandoned | harbours | 4,000 | 1,000 | LOD0, LOD1 |
| Boats (`boats`) | rowing, sailing, moored | the sea; any coast | 5,000 | 1,500 | LOD0, LOD1 |
| Harbour props (`harbour_props`) | rope coil, basket, dock post | harbours; baskets in villages | 800 | 200 | LOD0, LOD1 |
| Ways (`ways`) | track, paved, bridge | land routes, any land biome | 400 | 100 | LOD0, LOD1 |
| Walls (`walls`) | field wall, terrace step, gate wall | farming villages; terraces above 900 m | 400 | 100 | LOD0, LOD1 |
| Boulders (`boulders`) | rounded, slab, split | every land biome; more on steep and high ground and in the deserts | 800 | 200 | LOD0, LOD1 |
| Ruins (`ruins`) | collapsed wall, overgrown foundation, fallen hearth | old village sites (Sprint 8) | 4,000 | 1,000 | LOD0, LOD1 |

The crop field is held to the wall and road cap because it is ground cover; the pen to the prop cap. The ruins count as buildings.

## Signals and scenery

A signal is drawn from state the snapshot carries and must stay true. Scenery dresses a place and claims nothing. The two differ in at least one of shape, motion and placement, so the picture does not need a tooltip to correct it.

| Signal (game state) | Scenery counterpart | Shape | Motion | Placement | Must not imply |
|---|---|---|---|---|---|
| Trade boats on an open sea route (Sprint 11's boats: route open, traffic) | Moored boats at a busy harbour's jetty; boats drawn up on the shore at an idle one | Sailing hull, sail set, a pale wake behind it, drawn long (7 km close up); moored boats are smaller, sails furled; drawn-up boats are tilted on the sand | Trade boats travel the route; moored boats rock in place and never travel; drawn-up boats are still | On the route's sea leg only while the route is open | A moored or beached boat is not trade; a closed route has no moving boat |
| A harbour where a sea route makes landfall, busy while the route is open | Its jetty posts, rope coils, baskets | Jetty, boats alongside, goods on the quay, a warehouse at a village of some size | Moored boats rock only at a busy harbour | At the last dry point of the route's way before the water | An idle harbour (route closed by storms) has no rocking boats, no goods on the quay and no lights of its own; it does not suggest trade is about to resume |
| A village's level (farmsteads, hamlet, village, town) | Baskets by the doors | 1, 3, 6 or 10 huts; a hall from village up; granaries where they farm, pens where they herd | None | In a ring facing the centre | The number of huts is the level, not a count of people |
| Habitation | Field walls and the gate wall | Lit doorways at night | Lights only, no smoke | Only on inhabited buildings | An abandoned or burned building is never lit |
| Food outlook: lean year ahead, hunger; stores nearly gone | none | Amber roofs (lean); red roofs (hungry); huts, granaries and pens worn where the stores are nearly gone | Hungry roofs breathe slowly; nothing else moves | The village's own roofs and buildings | Not a fire or a disaster: no smoke, no flame shapes |
| Fields under crop, the society's season, the harvest's strength | Fallow strips (a hashed share rests each year) | Rows standing, stubble and stooks after the harvest, furrows fallow | None (crops do not sway) | Around farming villages only | A fallow strip is not a failed harvest; a poor harvest shows as thin, brown rows across the village's fields |
| Open land route: a road, paved where it carries much | none (no decorative footpaths) | Track, or paved stones where a route over it carries 300 a year; a way shared by several routes is laid once | None; the route's coloured line and moving dots stay the trade's own mark | Along the open route's own way | A road does not appear for a closed route, and is never drawn between places that do not trade |
| Old village sites (Sprint 8) | Moss on what faces the sky | Roofless walls, foundations, a fallen hearth, grey and grown over | None | On Sprint 8's bare ring | Not selectable or clickable (the site's own click stays on the bare ground); not a live village |
| Villages left or burned in a raid (Sprint 7 marks) | none | Roofless huts, granary and pen; charred where burned | None; they sink into the ground as the mark fades over forty years | At the mark | Not ongoing danger: no flame, no smoke, no glow |
| Land cleared by people (the core's fields and crowding) | Forest, scrub, boulders | Trees by biome and age | Leaves and loose ends sway slightly; all motion follows the planet's clock, so it stops when time stops | Wherever the biome grows trees, thinned on steep ground, none above the treeline | Trees never mark a resource, and their density is not a game number |

## Phases

1. **Art direction and baseline.** Gates, baseline checks and frame times; the cue table above; matched captures of the baseline (`scripts/visual_shots.gd`, run on the baseline build too).
2. **Landscape.** Trees and boulders by biome, slope and height across the region view, thinned to cards with distance; one palette per biome.
3. **Places.** Villages built from the level, way of life and food outlook; harbours at sea landfalls, busy or idle; roads on open land routes; ruins on old sites; raided villages left roofless. The trade boats get the sailing hull and a wake. The old hut cluster stays for the planet view and as the fallback when the places are off.
4. **Verify.** Matched before-and-after stills and fixed-step clips (busy and closed crossing, living and abandoned place) in `docs/sprints/13-the-visual-overhaul/captures/`; benchmarks alternating with the baseline; the native suite, the smoke test and the flow test; the save and reopen, trade and history walkthrough checks.

## Risks

- Instance counts in a dense forest close up. Mitigation: three bands, a 1-in-3 thinning at the card band, LOD1 from 24 km, culling by the camera's view; measured by the new close-up and regional segments.
- Sampling the ground for a tile calls the core on the main thread. Mitigation: one tile a frame, placement on workers.
- Main-thread layout as the society changes every year. Mitigation: a slot per village, road network, harbours and old sites, laid out again only when what it depends on changes, in budgeted jobs; the food outlook in the shader.
- A signal turning into decoration, or the reverse. Mitigation: the table above, and the before-and-after pairs compare the cases it names.

## Status

See the report.
