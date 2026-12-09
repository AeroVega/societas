# The World's Hardships

Part 1 now shows Ease, Steadiness and Time to first tool users. Open Hardships and select a card to put the same survey on the globe and turn to its named cause. Dark warm land has more hardship and cooler land has less. After an edit, a warm glow marks increasing hardship and a teal glow marks easing hardship. The ordinary globe marks the strongest local shift. The survey can show the full change across the land. The dials keep the previous positions as open markers, and the ripple names the moving scores in points.

The [technical decision log](../technical-design.md#the-worlds-hardships) records the nine formulas, weights, thresholds, Earth reference and time cap. Part 2's land yields, band food and needs, drainage, and travel costs supply the measurements. The maps are a regional survey. Part 2's finer grid still determines individual villages and routes. Salt access uses real sources and dry hollows. Volcanic risk uses the locations of known lava provinces, including after the eruptions fade.

The opening no longer shows the first-life odds, cradle layer, prebiotic progress, or a pause when life begins. First-life chemistry and its location remain part of the native eon history and existing saves. The commit uses the hardship-based time curve and retains the existing sequence, places and causes of the film. Earth-like and hard preset ticks are references on the new scales. The preset menu's six axes and broad difficulty categories still set the opening's configuration.

## Source and test worlds

- Source `36423c161f8c47fc3e1a599d2e82046c90b0fbbd` on `main`.
- Windows 11 build 26300. Godot 4.7.2 stable `ed1daf0bf` with Vulkan Forward+, Radeon RX 9070 XT, Ryzen 7 7800X3D and 32 GB of RAM. The extension and native tests use SCons and MinGW.
- Calibration, visual captures and shaping benchmark start from seed 1 with the default Earth-like presets unless specified. The benchmark uses the native display resolution, levels 8 and 6 for the display grid and climate. It starts from a new world.
- The game flow saves a paused edited world as `hardships` in `user://test_saves/`, loads it, compares Time, then clears test slots. The native round-trip checks every survey cell as well as the persisted eon milestone. No new checked-in save is required.

## Preset readings

These are seed-1 surveys immediately after world generation. The stacked hard reference combines tidal lock, 60° tilt, eccentric orbit, a very long year and 90% ocean. The individual comparisons change one axis at a time and use every option on all six axes.

| World or axis | Ease | Steadiness | Difficulty | Time (bn Earth years) |
| --- | ---: | ---: | ---: | ---: |
| Earth-like | 73.5% | 71.7% | 27.4% | 4.436 |
| Small | 72.3% | 72.4% | 27.7% | 4.438 |
| Large | 73.8% | 70.0% | 28.2% | 4.442 |
| Super-Earth | 73.6% | 68.1% | 29.4% | 4.450 |
| Short day | 73.4% | 71.6% | 27.5% | 4.437 |
| Long day | 72.7% | 72.1% | 27.6% | 4.438 |
| Tidally locked | 69.6% | 51.1% | 41.7% | 4.550 |
| Upright | 72.7% | 82.1% | 23.5% | 4.414 |
| Steep tilt | 76.0% | 56.1% | 36.6% | 4.504 |
| Extreme tilt | 75.2% | 48.7% | 42.2% | 4.554 |
| Warm orbit | 74.6% | 63.0% | 32.2% | 4.470 |
| Cool orbit | 72.7% | 73.4% | 27.0% | 4.434 |
| Eccentric orbit | 73.4% | 63.7% | 32.2% | 4.469 |
| Short year | 73.5% | 71.5% | 27.5% | 4.437 |
| Long year | 73.5% | 70.2% | 28.2% | 4.442 |
| Very long year | 73.5% | 68.8% | 29.0% | 4.447 |
| Dry oceans preset | 49.7% | 72.2% | 42.1% | 4.553 |
| Water world | 57.9% | 63.5% | 39.5% | 4.529 |
| Small and dry | 48.8% | 73.3% | 42.5% | 4.558 |
| Stacked hard | 63.2% | 35.7% | 54.1% | 4.686 |

Upright is steadier on this seed, and cooling the year's sunlight slightly eases the worse heat. Extreme tilt and tidal lock chiefly cost Steadiness. The dry preset leaves more exposed relief and harder crossings. The water world takes away fertile land and good homes even where salt remains accessible. The small dry world has the lowest Ease in these comparisons. The stacked hard reference has the lowest Steadiness. The menu categories cover the choice being made, while the dials show what the resulting geography actually does.

Run `build/sim_tests.exe '-tc=hardship preset calibration report' --no-skip` to reproduce the individual scores.

## Verification

- Native comparisons cover all nine scores, including a cut strait, a raised upland and an inland sea. A regional comparison distinguishes inland, coast and open ocean. The combiner test checks the cubic weights, monotonicity, the quadratic midpoint and the time cap.
- The scripted game flow checks the nine cards and globe textures, applies a volcanic age, checks risk and its ghost, and reopens the edited world with identical Time. It also verifies the film and the return to the saved world.
- Captured all nine maps with the HUD off and on, then made three separate edits from the same paused seed-1 save. Cutting the strait at 26.5°N, 167.9°E reduced the stage's flood, drought, salt and isolation scores by about 0.1–0.2 points each. Raising land at 41.0°N, 126.2°W increased isolation by 0.9 points and poor soil by 0.3. Cutting an inland sea there instead reduced salt scarcity by 1.1 points. The before and after views show the water opening, the raised ground, and the new salt-rich shoreline. The captures are in the local `build/` folder as `hardships-map-*.png` and `hardships-{strait,range,inland-sea}-*.png`. A blind reading by someone unfamiliar with the design is pending.

### Shaping performance

The matched runs used `tools/benchmark.ps1 -NoBuild -Only sculpting` on the reference hardware, fullscreen at 2560×1440, High graphics, Vulkan Forward+ and VSync disabled. Both ran the same two 15-second segments and made 26 drags per segment, with 13 undos in the second segment. The benchmark now skips preparing Part 2 when its filter selects only Part 1.

| Scenario | Baseline average fps | Branch average fps | Baseline 1% low | Branch 1% low | Change in 1% low |
| --- | ---: | ---: | ---: | ---: | ---: |
| Sculpting | 367.6 | 362.4 | 114.1 | 118.5 | +4.4 fps |
| Sculpting with undo | 391.7 | 385.9 | 124.0 | 126.8 | +2.8 fps |
| Combined | 379.6 | 374.1 | 118.3 | 122.4 | +4.1 fps |

The quiet pair met the 2 fps 1% low bar in both segments. Earlier runs overlapped other Godot activity, with the unchanged baseline's combined 1% low moving between 62.0 and 114.6 fps. Those runs also led to splitting the edit effect into a local flash on the ordinary globe and a full change texture only when a hardship map is active. This benchmark covers ordinary shaping with the survey dials visible.

## Follow-up seams

Where the Story Begins can call `HardshipSurvey::area` or `SimCore.hardship_area(direction)` for the chosen point. The final food and water floor needs the full-resolution opening band's food and travel distances. Use the survey to explain why a start is hard, then keep the floor at the resolution where the people play.

The Hard World's Film can use `HardshipSurvey::stage` and its cause directions to decide which geography to show. The film's total simulated years already follow the capped curve. Its authored duration and beat direction need their own pass. An independent fault or metal reading needs a physical layer for those quantities.
