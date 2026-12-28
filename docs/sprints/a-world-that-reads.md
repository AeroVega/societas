# A world that reads

December 27, 2026 · Draft for Connie · Windows on Laconia · main `4999bd70` (#127)

The island chain and a deep straight trough are in the edited ground. A second, horizontal line across the ocean came from the lighting-independent tint of currents. The two need different fixes. This branch changes presentation only. It keeps the simulated elevation, currents, weather, crops and activity, the camera, cloud quality levels and the save format.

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

## Connie’s playtest

1. Compare the ridge and trough with the fresh sea. Follow the shelf to the lake and mountains. Look for angular patches, glare and sudden changes during zoom.
2. Toggle clouds from orbit to the horizon. Pause at an impact for ten seconds. Turn N off in worldbuilding, enter Chronicles and toggle N again.
3. Visit Ollauto and Druexesh. Look along the horizon, switch population on and off, then run at a week per second. Can you follow the people and paths against ripe fields? Use F11 for clipping, flashes or a veil that stays.

Owner judgement pending.
