# Map symbols and the inked high views

Play-test report: from high above, every settlement was the same cream dot, so villages, towns and cities could not be told apart, and at true scale the 3D models are invisible from the continent and region views.

## What changed

**One symbol per rank** (`settlement_cluster.gdshader`, atlas `game/assets/art/map/settlement_symbols.png`, table in `game/scripts/map_symbols.gd`). A camera-facing billboard of constant screen size, standing on its place:

| Rank | Symbol | Height at 720p | Shows |
| --- | --- | --- | --- |
| Farmsteads | one house | 9 px | close in (to 0.04 radii) |
| Hamlet | two houses | 12 px | to 0.07 |
| Village | a cluster of four houses | 15 px | to 0.2 |
| Town | a walled square with four bastions, houses inside, a gate | 22 px | to 0.32 |
| City | a thick round wall with six towers and a keep | 31 px | from orbit |
| Great city | a double wall, eight towers, a crown | 42 px | from orbit |
| Herders' camp (and seasonal camp) | two tents | 15 px | to 0.14 |
| Band of foragers | a hearth flame | 12 px | to 0.07 |

Roofs, banners and the crown take the people's colour; the paper turns orange when the settlement is lean and red when it is hungry (pulsing). The symbol fades into the 3D models between 1 and 4.5 km (by rank). Ink, paper and a pale halo keep it readable on any ground.

**Names** (`settlement_labels.gd`): towns and larger show their names, villages only close in (below 0.012 radii). Placed by rank, each beside its own symbol, clear of other symbols, names and the interface's badges; fade in and out. Renaming changes the label with the group's name.

**Clicking**: the reach of a click grows with the symbol's size (`SocietyView._settlement_at`), so a city's mark is as easy to point at as a farm's dot.

**Land glyphs** (`map_glyphs.gd`, `map_glyph.gdshader`, atlas `land_glyphs.png`): conifer, broadleaf, palm, acacia, shrub, tufts, reeds, hills, peaks (snow-capped where it is cold), dunes and waves, on a fixed lattice over the planet that coarsens with the zoom, so density and size stay legible. Each glyph is chosen from the simulation: the cell's biome, the detailed height at the point, the 3D forests' own tree density (thinned where a people works the land), the climate (snow line) and rain (marshes). Points near rivers and settlement symbols are left empty. Glyphs fade out over the globe (beyond 0.3 radii) and into the terrain's own trees (below about 165 km, gone by 48 km).

`py -3.12 tools/map_atlas.py` redraws both atlases. The play-test driver gained `--labels` (names stay on with the panels hidden), `{"time": ...}` (median frame time) and `{"print": "groups"}` steps.

## Captures

Seed 1 (`planetwide_seed1_y1300`) before and after at 0.12: `map-symbols/seed1_before_continent.png`, `map-symbols/seed1_after_continent.png`. That save has no towns or cities (every settlement is level 2), so the rank ladder is shown on `peoples_apart_y1100` (a great city, 18 cities, 214 towns): `y1100_world.png`, `y1100_continent.png`, `y1100_region.png`, and `y600_region.png` (seed 22, year 600).

## Limits

- Frame times at the five views were within the machine's own run-to-run swing (4 to 12 ms medians, glyphs on or off); no glyph cost was measurable.
- Waves, dunes and hills are quiet on purpose; field hatching and ruin marks were not added (the terrain already draws fields, and ruins keep their broken rings).
- Glyphs are billboards, so on a steep tilt they stand upright rather than lying on the ground.
