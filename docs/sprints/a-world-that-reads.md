# A world that reads

December 27, 2026 · Draft for Connie · Windows on Laconia · main `4999bd70` (#127)

The island chain and a deep straight trough are in the edited ground. A second, horizontal line across the ocean came from the lighting-independent tint of currents. The two need different fixes. This branch changes presentation only; [the land drawn anew](#the-land-drawn-anew-december-28) came later and is the larger part. It keeps the simulated elevation, currents, weather, crops and activity, the camera, cloud quality levels and the save format.

## What the player sees

Open each pair at the same size. The pictures are full-frame JPEGs from the game. Measurements use the original PNGs.

| View | Main | Branch |
| --- | --- | --- |
| Fresh seed 1, orbit | [Control](world-read/before-freshorbit.jpg) | [Control](world-read/after-freshorbit.jpg) |
| Edited, orbit | [Glare](world-read/before-editedorbit.jpg) | [Glare](world-read/after-editedorbit.jpg) |
| Fresh, regional | [Open sea](world-read/before-freshline.jpg) | [Open sea](world-read/after-freshline.jpg) |
| Edited, regional | [Ridge and shelf](world-read/before-line.jpg) | [Ridge and shelf](world-read/after-line.jpg) |
| Fresh, close | [Ripples](world-read/before-freshshore.jpg) | [Ripples](world-read/after-freshshore.jpg) |
| Edited, close | [Equator](world-read/before-shore.jpg) | [Equator](world-read/after-shore.jpg) |
| Fresh, second shore | [Bay](world-read/before-freshshelf.jpg) | [Bay](world-read/after-freshshelf.jpg) |
| Edited, second shore | [Lake and sea](world-read/before-editedshelf.jpg) | [Lake and sea](world-read/after-editedshelf.jpg) |
| Fresh, oblique | [Low coast](world-read/before-freshpeak.jpg) | [Low coast](world-read/after-freshpeak.jpg) |
| Edited, oblique | [Headwaters](world-read/before-editedpeak.jpg) | [Headwaters](world-read/after-editedpeak.jpg) |
| Edited, lake | [Regional](world-read/before-lake.jpg) · [Closer](world-read/before-edge.jpg) | [Regional](world-read/after-lake.jpg) · [Closer](world-read/after-edge.jpg) |

**Thin land and diagonal streak (10–11, 14–16, 19, 21, 29) — reproduced, open.** At the equator, the edited sea level is 61.77 m. At 13.53° W the ground probe reads 132.1 m, with -490.7 m and -2454.0 m on either side at 13.81° and 13.25° W. The fresh ground there is -4256.4 m under a sea level of 39.65 m. The island is real in this save. So is the unusually deep strip east of it. The following are nearest cell heights relative to each sea, read from the renderer’s half-float elevation texture and rounded to metres.

| Longitude west | Fresh | Earlier safe point | Before life |
| --- | ---: | ---: | ---: |
| 13.81° | -4304 | -493 | -493 |
| 13.53° | -4296 | +122 | +122 |
| 13.25° | -4280 | -2824 | -2824 |
| 11° | -4120 | -5822 | -5822 |
| 10° | -4232 | -4618 | -4618 |

The two edited saves have two and three scars respectively. These samples already match before the last strike. They do not establish what formed the ridge. The early-land task should compare cells 612695, 612552, 612408 and 611066 before and after each plate, shaping and impact operation. The original order of edits is unavailable.

**Angular water — partly fixed.** Wide terrain tiles adjust heights next to the shore so the land mask crosses at the right place (`sim/core/src/sim/region.cpp`, terrain tile halo). The regional shader also used those heights for optical depth. It now blends to the existing cell bathymetry over 120–700 km of view distance for the distant sea, leaving the local surf bed, geometry and land mask intact. The blocky bright fringe recedes. Angular coastline silhouettes, some triangular shallows and cell-shaped lakes remain. No regular hexagonal grid was isolated separately. Compare the waterline and tile level at 8° N, 14° W before changing shore sampling.

**Equatorial seam — fixed in these views.** Moving the sun did not move the line. The sign of northward flow flipped abruptly at zero latitude. The shared current tint now passes through neutral within one degree on either side. In the 2560 × 1417 close view, the largest adjacent-row change in mean channel value across x 1900–2389, y 685–734 fell from 4.09 to 0.15 on a 0–255 scale.

**Mountains, headwaters and lakes (22, 48) — open.** Narrow streams descend the edited plateau’s almost vertical faces. The lake keeps its islands and the fork to the north meets the water in both views. The upper banks and isolated ponds still look angular. Trace the headwater ribbons against the channel bed and inspect the lake mask during descent through 700–260 km. Stills do not settle continuity in motion.

## Light and weather

**Highlights and exposure (1, 17, 23, 53) — improved locally.** The surface shader compresses strong specular light before bloom. In the upper-left 600 × 400 patch of the edited regional view, pixels with all channels at least 250 fell from 17.85% to zero. The sky, sun intensity and scene exposure stay unchanged. Snow and pale uplands can still be bright.

**Cloud switch — fixed in close air.** The globe respected the switch while the close sky used only the developer layer switch. Both switches now suppress close clouds, cloud shadows and reflected clouds. The rain area stays available. Compare [orbit before](world-read/before-cloud.jpg) and [after](world-read/after-cloud.jpg), the [old low sky](world-read/before-horizon.jpg), [off](world-read/horizon.jpg) and [on](world-read/cloudy.jpg). Also check [Low](world-read/preset0.jpg), [Medium](world-read/preset1.jpg) and [High](world-read/preset2.jpg) at 0.30 radii. No change to ray steps or storm generation.

**Impact (28) — identified a transient plume, persistent veil unconfirmed.** Clouds off, paused, [after load](world-read/impact.jpg) and [11 seconds later](world-read/late.jpg). The grey column at the left limb disappeared. EventView holds strike columns for five seconds and thins them over five more from first sight, including after a load. The edited save has a dust forcing of -65 W/m². Neither edited snapshot had nonzero ash, haze or steam bytes in texture E. That does not rule out earlier effects. Active vents have separate columns. Capture an F11 bundle during persistent obscuration and compare strike age, active vents and E before changing event lifetimes.

**Chronicles (18, 63) — fixed on confirmation.** N off before the Age of Life left both the HUD flag and rendered day/night value off after choosing Chronicles. The naming dialog now restores shading once when confirming Chronicles. Sandbox, ordinary loads, replay and later toggles retain their behavior. This is a view flag, not a save migration. Compare [before](world-read/before-arrival.jpg), [arrival](world-read/arrival.jpg) and [N again](world-read/flat.jpg). The lighting handoff changes only the confirmation in `name_dialog.gd` and its branch check in `flow_test.gd`.

## Inhabited land

**Fields and hierarchy (46–47, 64) — palette changed, layout open.** Druexesh at [4 km before](world-read/before-fields.jpg) and [after](world-read/after-fields.jpg), [650 m before](world-read/before-homes.jpg) and [after](world-read/after-homes.jpg), and [without shading](world-read/village-flat.jpg). Ripe common grain varies between muted ochre and straw by the existing plot key, averaging at distance. Gardens, paths and shadows remain. Long repeating strips are still visible. No placement, jobs, traffic or population rules changed. Check the relative prominence of trees, people and paths with the settlement team.

**Map flash and dark horizon (41, 49–50, 54) — fixed in the sampled transitions.** At Druexesh, 650 m, tilt 13°, pause after running at one hour/s and open Population. Main drew black ground for 11 of 12 captured frames before the worker supplied the map. The sky stayed black. The terrain now shows neutral ground until the uploaded texture matches the selected layer. The existing low sky dome stays visible with even lighting on maps. This change is isolated in `globe.gd` and the common shader. It does not touch map generation, controls or legends.

| Layer | Main | Branch |
| --- | --- | --- |
| Population | [First](world-read/mapA-population-0000.jpg) · [Twelfth](world-read/mapA-population-0011.jpg) | [First](world-read/mapB-population-0000.jpg) · [Twelfth](world-read/mapB-population-0011.jpg) |
| Food immediately followed by Trade | [Trade](world-read/mapA-trade-0013.jpg) | [Trade](world-read/mapB-trade-0013.jpg) |
| Wind | [Wind](world-read/mapA-wind-0004.jpg) | [Wind](world-read/mapB-wind-0004.jpg) |

The first 12-frame Population capture took 4.7 s on this branch, compared with 0.6 s on main. A repeat with the same shaders warm took 0.7 s. Both branch runs showed a grey first frame and the correct layer by frame 12. An earlier run before the map fix also took 5.3 s. This is consistent with a first-use stall, not a diagnosis. Profile pipeline compilation on a cold start. The bright wedge at the right of Trade occurs on both builds. Inspect the map texture and tile boundary there before adjusting its colours.

**Other close flashes and clipping — open.** Before the map fix, the close flash check at Druexesh, 650 m, tilt 28°, Reduce flashes off, measured 0.5 and 0 general flashes, zero red, at one hour/s and one week/s respectively (161 and 141 frames over three seconds each, 54 and 47 fps). Both samples passed the tool. They do not cover every sun angle, speed or layer. At Ollauto, load the first-tool-users copy, frame group 0 directly at 0.55 km, tilt 12°, heading 0, then repeat via 3 km at 32°. The [direct view](world-read/clipping.jpg) exposed missing ground and the sky below it. The two routes framed different terrain. Sprint 3 should compare pivot clearance, tile coverage and the horizon dome during that flight. No navigation change here.

**Layer handoff.** Check population, food, settlements and trade at village and regional ranges for zero versus unknown, local values and legend stability. Check wind and rain arrows at the same poses during a weather change. Panel controls, map legends, Visit and the history report stay with their respective work.

## Reproduction and verification

Windows Godot 4.8 stable, Vulkan Forward+, Radeon RX 9070 XT, same cached Windows debug extension (SHA-256 prefix `c65b3ac65104`). The isolated baseline used copies of the game assets and imports with source files from main. No F11 pose or original executable was identified. The player settings copy was High, 2560 × 1440 fullscreen, vsync off, clouds off. Game-entry tours used tool settings, paused, hidden UI, moon hidden, High unless noted. Actual comparison PNGs are 2560 × 1417. The original saves and settings stayed in place. Local copies only, SHA-256 prefixes:

- Earth-like seeded 1, defaults, saved once and reloaded (`9c5419bfb15b`). Edited seed 1 at 110,116,667 years, `last_safe_point` (`e305aa3a7eb7`), `before_the_age_of_life` (`d257067e4f0b`), `the_first_tool_users` (`594b54c5e219`, Ollauto and Thothotur).
- Separate inhabited control `the_varathi` (`f19c51201ec8`), seed 566522, era 117.89355. The old year-417 file is v54, below the v64 minimum. Discarded that attempted comparison.

For `--tour`, load the copy, pause, set `quiet` true and `charted` false, frame each view, set sun 32°, settle and wait 0.5 seconds. Latitude, longitude, range in radii and tilt are [0, 0, 2.6, 90], [0, -13.53, 0.19, 90], [0, -13.53, 0.022, 65], [8, -14, 0.08, 90], [-3, -21, 0.09, 38], [-8.167, -38.5, 0.12, 60] and [-8.167, -38.5, 0.035, 40]. Druexesh uses 18.761713° N, 54.184976° E, near sun 35° up, heading 0, tilts 42°, 28° and 13°. Include graphics when switching clouds in a tour.

For F7, paste one of these reconstructed views on the corresponding copy. The last line is the flash check's starting view. The sun resumes its own course as time runs.

```text
societas-view v1 seed=1 age=110116667 lat=0 lon=-13.53 km=1210.49 heading=0 tilt=90 map=0 sun=-45.53,16.6992
societas-view v1 seed=1 age=110116667 lat=0 lon=-13.53 km=140.162 heading=0 tilt=65 map=0 sun=-45.53,16.6992
societas-view v1 seed=566522 era=117.89355 lat=18.76171306 lon=54.18497567 km=0.65 heading=0 tilt=28 map=0 sun=60,10 clock=30
```

Flow passed in 208 s and again in 219 s after the map change, including the Chronicles reset, N toggle and checks for pending and uploaded map data. Script check passed (162 scripts). Flow logged shutdown leaks (RIDs, 55–56 objects and one resource). The save survey and both tours through naming warned about 21 leaked objects. A settlement survey wrote its sites and exit timing but hung on shutdown. I stopped that survey process and used its coordinates only. The first comparison wrapper did not retain a readable exit code. Its timings are excluded. The repeat retained the process handle. Initial tours were refresh-limited, so performance uses a separate uncapped pair.

### Focused performance

Same DLL, copies, views, High, 1920 × 1080 requested in game, vsync disabled, paused, GPU lock, 30 warmup frames and three seconds per view. Both processes exited 0. Median GPU milliseconds include the separate weather viewport when active.

| View | Main | Branch | Frames main / branch |
| --- | ---: | ---: | ---: |
| Edited ridge, clouds off | 2.271 | 2.369 | 1160 / 1091 |
| Edited globe, clouds on | 1.918 | 1.905 | 1376 / 1304 |
| Druexesh, 4 km | 6.262 | 6.268 | 458 / 450 |
| Druexesh, 650 m | 14.138 | 14.305 | 203 / 201 |

Boot / planet ready / exit stages in ms were 5201 / 2662 / 24074 on main and 5754 / 3018 / 25063 here. Elapsed times were 31.94 and 33.84 s. The largest median increase was 0.17 ms. One pair on a shared machine cannot establish a small regression, speedup or live smoothness. This check preceded the separate map transition fix. The paused 24-frame cloud sample showed no motion. The running village sample changed light on resuming the world clock. Readback and JPEG capture rates are not gameplay rates.

## Terrain realism council (December 28, earlier)

Connie could not tell the earlier before and after terrain pictures apart, so this pass looked at terrain on a fixed suite of edited worlds. Three reviewers saw only screenshots, under shuffled names, with no earlier scores or claims. 9/10 meant no major distracting implausibility anywhere in the set.

| Delegate (medium reasoning) | Round 1 | Round 2 |
| --- | --- | --- |
| Claude Haiku 5.5 | 5/10 | 5/10 |
| GPT-6 Luna | 5.5/10 | 5/10 |
| Gemini Helium | 4/10 | 5/10 |

The target was not reached. The third round was not run: what is left needs a decision on scope, and scoring the same pictures again would show nothing new. A one-point move between two single reviews is within their noise, so these scores do not show that the set got better.

**Fixed: sea ice with teeth along the cells.** The close-up shader blended each sea pixel's ice from all three surrounding cells. Land snow spilled onto the water, and its edge followed the cell lattice. The sea's ice now comes from the sea cells alone, with the same broken edge as the globe (`region_body.gdshaderinc`). The hexagonal zigzag in the southern crater and the scalloped strait banks are gone, and the stepped cut in the sculpted world has an irregular shore. [Before (left) and after](world-read/terrain-sea-ice.jpg). Reviewers still called the cut's new shore sawtooth: it is now ragged at mesh scale.

**Open: narrow water saws at a distance.** The sculpted 14 km valley is a smooth channel up close and a row of teeth at 0.18 planet radii ([at 0.18, 0.09, 0.045 and 0.02 radii](world-read/terrain-channel-zoom.jpg)). The terrain is sampled once a vertex, and at that distance the channel is about as wide as the vertex spacing. The same may explain some angular lake and coast edges; that was not tested. Fixing it means finer tiles (frame and build time) or a shoreline drawn for each pixel from its own field (terrain mesh and shader work).

**Other findings, unchanged.**

- Contour lines and polygonal pack ice are deliberate painting. Reviewers read both as artifacts.
- The grey columns seen from orbit are strike or vent plumes.
- Flat pale patches appear to be frozen lakes. Not verified one by one.
- The near-vertical coast with parallel rivers in the playtest save is in the elevation: samples across the thin ridge read -2454, +132 and -491 m. It is not a shader artifact.
- Straight channels and thin ridges in the edited worlds follow the strokes that made them.

An earlier attempt smoothed the shaped ground in `DrawnLand`. It barely changed the pictures, because the zigzag was the sea ice, and was reverted.

### Suite

Saves are copies or new worlds in the untracked `build/terrain/`. High, 1600 × 900, clouds and moon off, paused, uncharted, sun 40° up. Views are latitude, longitude, range in radii, tilt. Edits are tour steps; brush sizes are radius or width in km and height in metres.

| World | Edits | Views |
| --- | --- | --- |
| A, seed 1, unedited | none | [25,0,2.6,90], [25,5,.18,60], [25,5,.008,40], [35,-15,.18,60], [35,-15,.008,40], [0,-60,.18,90] |
| B, sculpt | raise (-5,-110)→(0,-100)→(5,-92) r500 m1500; lower (46,-131)→(42,-122)→(40,-112) r250 m500; valley (28,5)→(34,0)→(40,-8)→(42,-16) 14 km 700 m | [15,-60,2.6,90], [0,-100,.3,60], [0,-100,.008,40], [34,0,.18,60], [43,-122,.18,60] |
| C, plates | plate 4 (40,-5)→(10,10) rate 50; plate 0 (20,30)→(25,5); run 20 My (overshoot varies; keep the save) | [25,10,2.6,90], [25,3,.18,60], [25,3,.008,40], [22,18,.18,60] |
| D, impacts | kind 0 at (50,-110) 12 km, 20 km/s, 60°; at (-60,-110) 75 km, 22 km/s, 55° | [0,-110,2.6,90], [50,-110,.12,60], [50,-110,.012,40], [-60,-110,.25,60] |
| E, water | basin (55,-115) r160 900; river (55,-100)→(50,-112)→(46,-124)→(40,-136) 8/250; delta (39.5,-136) r80 25; strait (68,-90)→(52,-95)→(36,-98) 45/400; bridge (28,-12)→(22,-30)→(10,-42) 45/220 | [40,-80,2.6,90], [52,-114,.14,60], [55,-115,.012,40], [42,-130,.1,60], [52,-95,.2,60], [20,-28,.25,60] |
| H, held out, seed 7 | plateau (60,-155) r400 2500; ridge (70,-140)→(62,-125)→(52,-118) 30/1800; basin (68,-165) r200 900; kind 1 at (55,-150) 3 km, 20, 45; river (60,-155)→(56,-140)→(50,-128) 8/250 | [60,-140,2.6,90], [60,-155,.18,60], [60,-150,.008,40], [62,-126,.18,60] |
| P, copy of `before_the_age_of_life` | none | [0,0,2.6,90], [0,-13.53,.19,65], [0,-13.53,.012,40], [-3,-21,.05,40], [-8.167,-38.5,.08,60] |

The held-out world was not used to find or tune the fix. It was in the reviewed set in both rounds.

### Checks

- Script check, smoke, opening and flow passed. Flow took 212 s against a usual 180 s.
- Audio passed in 68 s against a usual 25 s, the same on this branch with and without the fix.
- GPU time at three regional views (D south, E strait, A mountains), two alternating runs each: medians 4.6–5.1 ms both with and without the fix.
- First-use map stall, export and motion during zoom were not measured with the fix. No simulation code or save format changed.

**Playtest.** Lower a valley below sea level in a cold place, or load a world with sea ice. Zoom from 0.3 radii to the ground and watch the ice edge and the water's banks. Decide whether toothed narrow water at a distance is worth finer terrain or a per-pixel shoreline, and whether contour lines and pack-ice polygons should stay.

## The land drawn anew (December 28)

*The first ten rounds. [Five more](#new-land-and-five-more-rounds-december-28-later) followed, with new land.*

Connie asked for a council score of 9 from all three reviewers in at most ten rounds, and opened the way the land is made to change. All ten rounds were used. **The target was not reached: the last scores are 6.5, 6 and 6.5, up from 5.5, 5 and 6.5 in the first round of this council.**

| Delegate | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Claude Haiku 5.5 (high) | 5.5 | 6 | 6.5 | 6 | 6 | 5.5 | 6 | 6 | 6.5 | 6.5 |
| Gemini Helium (medium) | 5 | 5.5 | 6 | 6 | 6.5 | 6.5 | 6.5 | 6.5 | 7 | 6 |
| GPT-6 Luna (high) | 6.5 | 6.5 | 6.5 | 6.5 | 6.5 | 6.5 | 6.5 | 6.5 | 6.5 | 6.5 |

Each reviewer saw only 40 screenshots of the fixed suite, under shuffled names, with worlds picked for their faults. Helium went from 7 to 6 on nearly the same pictures, so a step of a point is noise. Luna scored beauty alone at 7.5 in round 10. Two views of open sea were left out of the suite early on, and six views of a green, living world (L) came in. This set is therefore not the earlier council's, and its scores are not comparable with the 5/10 above.

[Before (left) and after, the same places](world-read/terrain-redesign.jpg).

### What changed

- **Shape.** Land above about 130 km is no longer drawn from the 28 km cells with noise on top. Each pixel takes the broad ground from a chart of the whole planet (`SimCore::relief_chart`) and lays over it country worn by simulated rain and rivers (`tools/worn_land.cpp`). The sheet is laid 640, 61 and, near by, 23 km wide, so valleys join larger valleys at every scale. The streamed ground is carved by the same rule (`sim/core/src/sim/carved.cpp`). Calm country and wild country take turns.
- **Coasts and lakes** go on down to the pixel. Narrow water no longer saws at a distance, which was the open question of the last council. Lakes stand in their land and not on pedestals.
- **Strokes** keep their form, and lose their straight edges: land raised from the sea has beaches and coves, straits bend.
- **Paint.** Rock provinces, washes and silt on the plains, dunes, woods in the damp folds, floodplains along rivers, snow that lies on slopes and slides from walls, drifts, leads and floes in the sea ice, banks and channels on the sea floor. Contour lines and ice in polygons all over are gone.
- **Only the drawing changes.** Simulated heights, history and saves are as they were. No save version was raised.

### What it costs

Radeon RX 9070 XT, 2560 × 1440, High, eight seconds a view, two runs of each build by turns. Median GPU-bound frame times in milliseconds:

| View | Before | After |
| --- | ---: | ---: |
| Close-up (about 115 km) | 6.9, 7.0 | 13.9, 12.8 |
| Planet from orbit | 3.2, 3.2 | 5.9, 5.9 |
| Regional | 6.2, 6.2 | 8.5 (one run) |

That is about 125 to 70 frames a second close up. A weaker card pays more, and Low now draws the same shapes as High: its look was checked, its speed was not. At street level the cost was not visible beyond the noise. The chart and sheets take about 225 MB more video memory. Moving four slow noises of the shape into a second chart would save about 1.4 ms more close up. That was measured, not built.

### Still open

- Straight player edits in the saved playtest world: a rectangular slot, an island in a straight line, a spit. The heights are stored so, and the drawing cannot hide it all.
- Flat green lowlands and mottled plains are dull. Mountain ranges look too much alike.
- Polar caps are bare from orbit, and their edge still follows the climate's cells.
- Some lakes look cut out, and rivers are thin lines at regional height.
- The grey column seen from orbit and the orange glow are game effects. Reviewers keep reading both as faults.

The scores stood still from round 5 on while the pictures went on changing. More paint is unlikely to bring 9. What is left is in the world itself: rivers with real width and valleys in the elevation, a climate that varies within its cells, and mountain belts of different build.

### Checks

- All 685 native tests passed, in 171 s against a usual 140 s. Smoke, opening, audio and flow passed, and so did the hygiene check.
- The opening test takes 49 s with this change and 41 s without. Flow took 249 s alone, against 212 s before main's new journey checks were merged in; how much of that is this change was not separated.
- After round 10 three things changed: cheaper noise for tints, no white line round frozen seas, and an unused lookup in the ground's height removed. All 40 pictures were taken again. In the worst of them 1.4% of the pixels moved by more than 16 of 255.
- Low was looked at in six views. Medium was not.
- Not measured: how long the planet's chart takes to redraw while plates move, and motion while zooming.
- The first run after a shader change has stalls of up to a second in flight. They were gone in the second run. One cold benchmark run stood still and was ended after eight minutes; seven later runs did not (see the working notes).

## New land and five more rounds (December 28, later)

Connie accepted the frame cost, allowed the simulated world to change, and asked for five more council rounds toward 9. All five were used. **9 was not reached: the last scores are 6, 6 and 7.** The best round was 12, with 6.5, 7 and 7.

| Delegate | 11 | 12 | 13 | 14 | 15 |
| --- | --- | --- | --- | --- | --- |
| Claude Haiku 5.5 (high) | 6 | 6.5 | 6 | 6 | 6 |
| Gemini Helium (medium) | 6.5 | 7 | 6.5 | 6 | 6 |
| GPT-6 Luna (high) | 7 | 7 | 6.5 | 6.5 | 7 |

In round 15 Luna gave beauty alone 7.5. The suite has 41 views. Its worlds were made again with the new generator and moved to places like the old ones, so these scores are not strictly comparable with rounds 1 to 10. The playtest world was kept as it was.

[Six views after round 15](world-read/terrain-round-15.jpg).

### What changed

- **New worlds have new land.** `TerrainGenerator` now moves plates about before it raises the ground: old worn belts, young high ones, rifts, shelves and island arcs. **A seed gives a different planet than before.** Saves store their heights, so a saved world keeps its land.
- **The tools.** Drawn rivers, valleys, ridges and bridges sway about the line and vary in width. Raised and sunk areas have a broken outline. Crater rims are uneven, and a river's bed always falls.
- **The drawing.** Rare tablelands. Sea ice that comes apart into floes. A smooth white pack from orbit instead of a mottled one. Snow that ends along the relief. Deeper ground colours and stronger folds in the low views, which used to wash out. Salt pans with sharp shores. No sheen of silver on lakes from high up.

### What the new land does to a history

- The home of seed 1, the default planet, was dry and hard, and is now wet and mild. At the game's own resolution its people were in 24 places by year 150 and 97 by year 300. Now they are in 3 and 25. Seed 3, in 43 by year 300, is the nearest of the three seeds tried to what the default planet used to be.
- Over 16 seeds at a coarser resolution nothing moved as a whole: 9 had at most ten places after 300 years before, 10 have now.
- One rain at home used to be enough to earn the river gauge on 5 of 9 seeds. Now it is on 1 of 9. Not explained.
- The Flame's puzzle (pass it on too early or too late and the family misses its goal) needs a hungry home. Those are rare on either land: 2 of 20 seeds before, and about a dozen of 204 now.

### Still open

- Reviewers still name thin rivers of even width, lakes that look cut out, straight edits in the old playtest world, plain polar caps, and valley patterns that repeat in the low views.
- Scores have moved by no more than about a point since round 5, up and down. I would not expect more rounds of the same kind to reach 9.

### Cost and checks

Median GPU-bound frame times in milliseconds, same card and settings as above. The worlds differ now, so before and after do not show the same land.

| View | Before this branch | After round 10 | After round 15 |
| --- | ---: | ---: | ---: |
| Close-up | 6.9 | 13.4 | 14.7 |
| Planet from orbit | 3.2 | 5.9 | 6.7 |
| Regional | 6.2 | 8.5 | 9.0 |

- All 690 native tests pass, in 173 s against a usual 140 s. About 20 of them named a village, a season or a count on the old land and were pinned to new seeds. Some claims changed as well. A group may live beyond 1,500 km from home as long as its people know the land there. An island raised to 400 m need only stand 100 m clear of the sea. Two storms cost the same to within half a percent. The Third Path's bad weather is now a storm over the family's own village. In the shared fire's history the first gift now comes home instead of going out. The river test follows the swaying bed, not the line drawn.
- Smoke, opening, audio and flow pass. Audio took 68 s against a usual 25 s, twice. Main takes as long: 68 to 71 s on the CI machine. Flow took 229 s against 180 s.
- Flow found a real fault: a flight in the Age of Life passed 13 m over a summit. Smoothing took the top off lone sharp peaks. Such flights are now lifted (48 m there). The least heights of the other flights did not change.
- Low was looked at in six views. The old playtest save loads and keeps its land. Medium was not looked at, and no weaker card was measured.

## Connie’s playtest

For the new land: start a new world on the default seed and on seed 3, and judge the continents and whether the home is a place worth playing. Then fly from orbit to the ground over mountains, a coast and the ice, and watch the hand-over between 340 and 130 km. Raise land from the sea, cut a strait and dig a basin, and judge whether the brushes feel right. Then judge the frame rate close up.

1. Compare the ridge and trough with the fresh sea. Follow the shelf to the lake and mountains. Look for angular patches, glare and sudden changes during zoom.
2. Toggle clouds from orbit to the horizon. Pause at an impact for ten seconds. Turn N off in worldbuilding, enter Chronicles and toggle N again.
3. Visit Ollauto and Druexesh. Look along the horizon, switch population on and off, then run at a week per second. Can you follow the people and paths against ripe fields? Use F11 for clipping, flashes or a veil that stays.

Owner judgement pending.
- CI found one more: making a planet had become much slower, about 20 s on its machine against 6 to 10 s on main, and the formation film gave up on it. The film's limit of 60 seconds ran with the game's speed, which the test sets to five; it now goes by the real clock. The noise functions and the drawn land's cell lookups are faster, with results the same byte for byte. On four processors a skipped film takes 10 s, 12 s before this and 6 s on main. Most of what is left is the chart of the whole planet (`SimCore::relief_chart`).

Connie accepted the changed default planet and the slowdown on December 28. Another agent is to win the speed back.
