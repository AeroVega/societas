# The look of the land

The owner supplied five pictures in [`target/`](target) as the direction for the game's look. `before/` holds the same views before the work and `after/` holds them now, with eight more. `biomes/` has one picture for each land biome and `lakes/` has eight of lakes. The cameras are the same in `target/`, `before/` and `after/`, and so are the buildings. The land differs in two ways, both only in how it is drawn: high ground rises into peaks, and lakes have shores ([below](#lakes)). The one addition to the placements is the woods along the rivers.

`tools/beauty-shots.ps1` retakes the five from [`views.json`](views.json). Add `-Views docs/sprints/showcase/more-views.json` for peaks, storm, night, rainforest, coast, aurora and fireflies, `biome-views.json` or `lake-views.json` for those two sets, `-Graphics 0` for Low, `-Legacy` for the old look, and `-Timing` to run one window at a time.

## What changed

- **It is the default.** `--legacy-surface` starts the game with the old ground, plants and sky. Nothing is written to a save, and `tools/world-surface.ps1 -Mode Contract` checks that the world is the same either way.
- **Air** (`air_view.gd`, `air.gdshader`): one pass over the opaque picture draws the sky, clouds as volumes, their shadows, haze, mist, rain, lightning, blown sand, dust walls, stars and aurora. The weather is ornament: it follows the climate and a paid rain, and nothing reads it back.
- **Ground** (`land_paint.gdshaderinc`): grass, soil, bedded rock, grey summits with snow, sand, dried mud and distant woods, on every preset.
- **Plants** (`foliage.py`, `foliage.gdshader`): leaf cards in place of solid crowns. They fill the old models' bounding boxes, so placements do not move.
- **Buildings** (`roof_cover()` and `wall_cover()` in `scenery.gdshader`): clay tiles, shingles, layered thatch, limewash over rubble footings, mud walls in dry country, stone-faced terraces. They are worked out from each face, so no model or texture changed. A people's own colours, ruins, fire and snow still show.
- **Riverside woods** (`GALLERY_*` in `scenery_view.gd`): groves with bushes under them within 90 m of the water. Fields do not clear the first 60 m. They stand in the fine tiles only, so to about 3 km from the camera; past that the ground paints them.
- **High country** (`landscape()` in `region.cpp`): land above about 2,250 m rises into ridges and peaks. It does not touch the simulation's heights.
- **Low sun** (`main.gd`): a hut in the evening throws a shadow several times its own length, attached at its foot. High's shadow map is 8192 pixels wide.
- **Fields** (`farmland.gdshaderinc`): irrigation channels hold water, with damp banks and the sky in them.
- **River valleys**: the water is a duller slate blue, with silt and gravel at its edges. Steep dry rock shows red and ochre beds. Low and Medium draw the same dark, sky-lit water without its ripples.
- **Rain** (`air.gdshader`): shafts under the cloud base and rain falling close to the camera, both leaning with one wind. Far land and far cloud go into the same grey. Leaves and walls lose their fill light under a storm, and it stays light enough to play in.
- **From 300 to 3,000 km up** (`main.gd`): the ground there was overexposed, in the old look too. It now takes the orbit view's light.
- **Orbit** (`orbit_look()`, `clouds.gdshader`, `atmosphere.gdshader`): navy sea, bright shelves, relief, clouds with shaded sides, a thin rim of air.
- **Life** (`sky_life.gd`): birds by day, fireflies over warm wet ground after dark.

## Every biome

The target pictures show river valley, desert and mountain. The other biomes got the same treatment, each looked at in its own view ([`biome-views.json`](biome-views.json)): blue wind-packed snow and glassy ice on the ice sheet, russet turf with old snow lying in it on tundra, dark conifer stands in the boreal belt, gravel, scrub and patches of snow in the cold desert, dunes that wander and die out in the hot ones, gold grass and lone crowns on savanna, and closed canopy with mist in it over rainforest.

## Lakes

A town stood in lake water because the water was drawn at each hollow's highest possible level, over homes on dry cells. Lakes now have one level each, a shoreline of their own and ground shaped to it, and everything placed on the land reads the same shore. [Lakes and Inland Seas](../lakes-and-inland-seas.md#lakes-on-the-drawn-land-december-22-2026) has the design. No simulation result changed.

## Frame times

High, 1920 x 1080, RX 9070 XT, one window at a time, game paused:

| View | Before | After |
| --- | --- | --- |
| Orbit | 3.3 ms (306 fps) | 3.9 ms (254 fps) |
| Mountain river town | 258 ms (4 fps) | 18.2 ms (55 fps) |
| Town close-up | 117 ms (9 fps) | 15.5 ms (65 fps) |
| River valley | 29.9 ms (33 fps) | 14.7 ms (68 fps) |
| Desert settlement | 25.3 ms (39 fps) | 16.9 ms (59 fps) |

The storm takes 14.7 ms and the night town 16.9 ms. The 14 biomes take 9.7 to 18.8 ms, slowest in the seasonal forest (53 fps), and the eight lake views 9.6 to 16.7 ms. Each is one run.

"Before" is the opt-in `--world-surface` view that these pictures came from. Most of the gain is from ending each level of detail where its detail stops showing. Before, full tree models were drawn to 144 km.

## Traps

- A Godot material that sets `ALPHA_ANTIALIASING_EDGE` is drawn with the transparent things, after the air. Trees drawn that way ignore haze and storms.
- The region and scenery shaders are at the 32-varying limit.
- `dFdx`/`dFdy` inside a branch that a neighbouring pixel may skip is undefined. It drew black dashes along far ridges. Take the derivative first, then choose.
- Screen effects need radii that follow the camera's distance. Ambient shade once had a floor of 22 km, which gave speckled walls and roof-coloured ground beside a house.
- Too small a shadow normal bias rings flat ground seen from a kilometre or more; too large a one loses a hut's shadow close to. It follows `rig.dist` in `main.gd`.

## Known limits

- The desert's ground lacks the target's gravel.
- From the target's camera only the lowest strip of the dust wall is in the picture.
- A lake's drawn level is a fit to its shores, not a water balance, so it does not rise or fall with the climate. Where shore and bed disagree by more than the fit can settle, the shore is a steep bank.
- Some tundra rivers begin at full width.
- From middle heights, patches of small dark specks show on the ground and on lakes.
- In the farthest views the edge between the detailed ground and the globe can be made out.
