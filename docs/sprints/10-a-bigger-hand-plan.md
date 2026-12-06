# Sprint 10 plan: a bigger hand

The brief is [10-a-bigger-hand.md](10-a-bigger-hand.md); the handoff is [10-a-bigger-hand/REPORT.md](10-a-bigger-hand/REPORT.md). Branch `t3/ingest-kickoff-prompt`, from `main` at `2e9e59b`.

## Baseline

- **Commit `2e9e59b`** ("Upgrade planetary graphics…", PR #21), on top of Sprint 9's merge (`9d5ad9d`, PR #20). The brief says Sprint 9's PR is open; in the checked-out tree it is merged, and a graphics upgrade (triplanar terrain, cartographic overlays, the lighting stack, texture H) came after it. Sprint 9's report describes the view before that upgrade.
- **Build**: the extension and the native tests build from a clean worktree (godot-cpp copied from the main checkout).
- **Native tests at baseline**: 220 cases, 218 pass; the two tick-budget tests fail (Part 1 36.9 ms, Part 2 37.9 ms against 33), as Sprint 9 recorded on its own build and `main`.
- **Scenario**: the default world (seed 1), watched from the start of Part 2 and saved paused at year 510 by Sprint 9's generator (`-tc="peoples in motion: write*"`): 192 villages (151 farming and 36 herding villages of the first people, 5 herding camps of the Dadeim), two peoples, one contact. The new build writes the same history (the Dadeim part at year 119.8; wars at 379, 453 and 519), so the baseline's save (version 10) and the new one (version 11) show the same state.
- **Views**: the homeland regional (0.12 globe radii, tilt 55°) and close up (0.035, tilt 52°); the high country 220 to 300 km north-west; the Dadeim's dry plain; window 2560 × 1417. Driver: `game/scripts/land_shots.gd`.
- **What the land looked like** (`10-a-bigger-hand/before_*.png`): a board of hex lines over everything; fields as large pale blobs; 3,000 m high country read as flat; no rivers drawn close up (the ribbons were lit, had no normals, and read black once drawn); hardly any slope shading, because the view lit the land only by the planet's sun and the save sits near local noon.
- **The terrain and its uses at the map's real scale** (`sim/tests/sim/land_scale_test.cpp`, diagnostics): districts are 28 km across. By year 300, 24 of the 31 villages stand on flood ground. The high country to the north-west is a broad plateau (1,400 to 3,700 m) that routes go around; there are only three one-district ridges between low ground in the known land, and their detours are 2 to 3 days. Across seeds 1 to 6, low districts 70 to 110 km apart are never more than 1.9 times a straight walk apart. A notch at full depth (500 m) saves at most about 2 days on a route. No closed dry hollow lies in the known land; 24 lie 830 to 1,080 km west and north-west (85 to 135 mm of rain).

## Phases

| Phase | Outcome a player can see | Checks |
| --- | --- | --- |
| 1. Baseline | Recorded above | Build, native tests, saves, captures, scale diagnostics |
| 2. A readable land | Relief, high and low ground, land cover, fields and herds read without labels at regional and close-up zoom | Before and after captures, same save, camera and window; each part off and on |
| 3. The land brush | Raise or cut one district and its ring; preview, cost, bounds; the result in the terrain; what people make of it told and traced | Native tests (cost, subdivision, refusals, bounds, derived state, save, replay, a pass that opens contact, water turned); flow test; captures |
| 4. Salt laid bare | Refused where the planet holds none (free); laid bare in a dry closed hollow; a mark and its reason; use told and traced | Native tests (eligibility, refusals, use, no use, save, the tools not bypassing each other); flow test; captures |
| 5. Play, measure, report | | Windows build, native suite, smoke and flow tests, benchmark against the baseline, captures, report |

## Records

### Phase 2: a readable land

All presentation (`planet_surface.gdshaderinc`, `region.gdshader`, `globe.gdshader`); nothing drawn that the simulation doesn't hold.

- **Relief shading**: a hillshade from a light fixed to the screen's upper left, 35° above the horizon, applied to the land's colour (0.5 to 1.5 times), at regional and close-up zoom; the sun still lights the planet. The shape it shades is the terrain mesh (the cells' heights at 12 times close up, plus Sprint 5's seeded detail), so a shade is a real slope.
- **Contour lines** from the cells' own heights (not the seeded detail): every 250 m close up, every 500 m farther out, a darker line every 1,000 m; they fade where they would crowd. A cut or a raise bends them.
- **Hex lines**: faint (opacity 0.16 to 0.05), and the per-district edge inside a people's tint is gone; they come back (0.22) while a tool that works on districts is armed.
- **Cover**: forest as crowns about 0.7 km across close up and a darker mottled stand farther out; grassland smoother and paler; bushes dotted on dry land; wind ripples in the desert. Each by the climate's rain and warmth and only where life's cover is.
- **Fields**: parcels about 2.2 by 1.3 km (varying), laid a different way on each stretch of land, in blocks, with hedges and furrows; how many follows the share of its district a farming village works, so fields thin out away from the village. Crop tone follows the season's crop; flooded fields go grey-blue. Farther out, a patchwork tone.
- **Herds**: where a herding camp is, clusters of dark specks on paler, grazed ground, as many patches as the camp's stocking (texture G now carries herding: green below 0.75 is a farming village's share; from 0.76 up, a herding camp's stocking). No species, no head count.
- **Rivers** drawn unshaded in their own blue.
- **Clouds** thinner close up (0.3 to 0.15 of their opacity outside a paid rain).
- **Omitted on purpose**: individual trees or animals as models (the patterns read at the zooms used; models would cost draw calls and imply individuals); species of herd animal (the simulation knows only that people herd); seasonal fallow rotation (the simulation keeps a district's farmed share, not which fields).

### Phase 3: the land brush

`sim/land_tools.h`. One tool, raise or lower (X), 25, 50, 100 or 200 m at the centre ([ and ]).

- **Footprint**: the district under the pointer at the full step, its six neighbours at half, never past the centre's new height (a cut doesn't dig the plain at a ridge's foot; a mound doesn't wall its own top). About 80 km across, 5,400 km², at level 8. The first version lowered the ring regardless; a native test showed that made a notch's walls rougher and the crossing slower.
- **Cost**: the area of each district times its change, summed, at 40,000 km²·m a mana: a 100 m stroke on flat land about 7.8 mana, a 200 m stroke 9 to 16. Linear in the change, so the same change in smaller strokes costs the same (tested to 1e-9), and raising then cutting back costs twice.
- **Local bounds, whatever the mana**: no district more than 500 m above or below its Part 1 height; land never cut into the sea (5 m above it at least) and the sea floor never touched; only in the land the people know; at most 80 districts changed in all (about 62,000 km²; a district put back to its old height frees its place). An unaffordable, refused or cancelled stroke changes nothing (tested by comparing the saved society byte for byte).
- **What follows**: the land's height (saved), the district's normal warmth (6.5 °C a km), then the society's world rebuilt: drainage, lakes, rivers' courses, the yields, travel costs. The climate's own terrain picture follows as after a load. The normals' rain doesn't change (no orographic rule exists to change it).
- **Preview**: the districts outlined (the centre brighter), before and after at the centre, the crossing's days before and after (from the travel rule itself, on the changed heights), "a river runs here: its water will find the lowest way again" where one does, the cost, the districts used of 80. Nothing about what people will do.
- **What comes of it, told and traced back** (the record's `cause_record`): a route between peoples that runs through the changed ground and didn't before ("A way through the cut" or "…over the raised ground"); a village founded on it; trouble where the stroke turned a river's water away or toward a village (the stroke keeps the districts whose river flow changed by a quarter or more). Hover on changed ground: how much, since when, the crossing, and either what used it or "No route or new village has used it yet (checked every year)".
- **Save version 11** (the strokes, and the salt below); the near-life fixture rewritten.

### Phase 4: salt laid bare

- **Eligibility, from Part 1's land and climate**: a land district, not a lake, not already a salt source, at least 1 m below its rim (the drainage's filled surface: a closed hollow), with under 500 mm of rain a year (the rule that already makes a dry lake salt) and less rain than the air could take back. Refused, free, with the reason, anywhere else: the sea, a coast or salt lake (already salt), a fresh lake, open ground that drains away, a wet hollow, or ground the player reshaped (or beside it).
- **Cost**: 15 mana, only when it is laid bare. Every other tool costs mana; a flat price is the easiest to understand, and a refusal costs nothing.
- **Effect**: the district is a salt source like a salt lake's shore (`LandYield::salt`): villages on or beside it have salt (stores keep longer; it can count as a practice that parts a drifting cluster; trade can carry it). Nothing gives it to anyone. Its first use is told and traced back.
- **On the map**: a white crystal mark; hover: when, the hollow's depth, the rain and evaporation, and whether a village uses it or "No village beside it uses it yet (checked every year)".

### Phase 5

See the report.
