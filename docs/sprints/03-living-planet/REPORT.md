# Sprint 3 report: a living planet

Pull request: https://github.com/AeroVega/societas/pull/5

The brief is "Sprint 3 direction" in [design-notes.md](../../design-notes.md), from Connie's playtest of sprint 2 (moved on Dec 4, 2026, word for word, to [03-living-planet.md](../03-living-planet.md)). The working plan and phase table are in [03-living-planet-plan.md](../03-living-planet-plan.md). Every decision below is also in the decision log of [technical-design.md](../../technical-design.md).

## Summary

The playtest found three things: the data was hard to see all at once, the planet felt static, and the player's influence felt small. This sprint addresses all six items of the direction, plus the animated interface Connie asked for:

1. **A living planet.** A sun hangs beside the globe and the day-night line sweeps across it at every speed. When the real day turns too fast to follow, the view slows it to one turn every 20 seconds and runs an illustrative 60-second year, and the time bar says so. Clouds drift along the real winds, ocean currents shimmer along their real paths (warm water poleward, cold water equatorward), sunlight glints off open water, and snow and sea ice advance and retreat with the seasons even at a million years per second.
2. **Mini maps.** A column of flat maps on the right shows every layer at once: True colour, temperature, rainfall, biomes, winds, ice and cradles. The chips at the top show or hide each map, and Tab hides the whole column. Clicking a map puts its layer on the globe. Hovering a map or the globe drops a marker at that place on every map, and on the globe while you hover a map.
3. **Losing.** There are two runaways the thermostat cannot pull back from: a runaway greenhouse (Venus) and a runaway freeze (Mars). Two dials and a line of text show the warning signs as they build. The first sign saves a **Last safe point**, and so does any setting change or act made while the planet is calm, since a big change can tip it within a tick. The alarm pauses the game and offers to revert to it, as does the menu.
4. **A bigger hand.** At geological speeds brushes reach continent size and move three times the rock. A new **Drag** brush (D) moves whole continents. After each change a **ripple** line says what it caused, and land whose rain shifted glows. One perfect warm bay now counts toward first life.
5. **Acts, not sliders.** In play the sea level moves only through the planet's water budget, not a slider. An **icy comet** (C) brings water, a **volcanic age** (V) brings carbon dioxide and water vapour for 3 million years, a hot sky leaks water to space, and ice sheets lock it up.
6. **The moon-forming impact.** Before first life, design a moon (size and distance). The game works out the impactor (mass, speed, angle) and plays the strike (O, then a click). The impact sets the spin and tilt, the moon raises tides that feed tidal pools, and it holds the tilt steady. Without a moon, the tilt slowly wanders.

**Interface motion.** Buttons, chips and checkboxes ease between states and dip while pressed. Sliders brighten while hovered and glide when the simulation moves them. Dropdown lists drop and fade in. Panels settle in and leave quickly. A **Reduce motion** option keeps the colour feedback and drops all movement.

The roughest parts:
- **Nobody has played it.** Every behaviour below was checked by native test, the scripted flow test, screenshots or frame captures, and none by a person at the keyboard.
- **The balance numbers are first guesses** grounded in the real mechanisms. Examples: how many volcanic ages tip a planet, how far out the orbit must go before it freezes for good, how much a comet brings. Each is a logged distortion with the real value beside it, and the review list below gathers them.
- **Sculpting ticks run over their budget**, 39 ms against 33. Simulated time slows a little while you sculpt; the frame rate is unaffected. See Performance.

## Screenshots

The planet at geological speed: the day-night line, the warm dusk band, clouds on the winds, current streaks, and the mini-map column.

![A living planet](living_planet.png)

Four volcanic ages at once: steaming seas, a pale sky, the greenhouse dial in its red zone, and the alarm offering the revert.

![Alarm: runaway greenhouse](alarm_runaway_greenhouse.png)

The ripple after two volcanic ages: the odds of life, the temperature, the cradle coast and the sea level, with the land that got wetter glowing teal.

![The ripple](ripple.png)

A moon 1.6 times the Moon's mass at 45 planet radii: the debris ring three seconds after the strike, and the moon in orbit.

![The impact's debris ring](moon_impact.png)
![The moon](moon.png)

Interface motion, frame by frame (0 to 500 ms): the pause menu opening, and a dropdown list.

![Menu motion](motion_menu_open.png)
![Dropdown motion](motion_dropdown.png)

## How it was checked

| What | How | Result |
| --- | --- | --- |
| Native tests | `build/sim_tests` (130 cases, 12 skipped diagnostics) | All pass |
| Habitability sweep | all 3,072 preset combinations, 5 Myr each, with the new tilt wander and runaway rules | All pass. Mean temperatures 9.7 to 24.3 °C after 5 Myr, the least liquid share 0.72, the slowest odds of life 0.56 |
| Play-scene flow test | `tools/smoke-test.ps1`, which adds checks for the display texture, the slowed day, the mini maps (lookup, Tab, click, hide and show), the moon (designer, impact, once only), a comet raising the sea, four volcanic ages bringing the alarm, the pause, the safe point, and the revert | Passes |
| Visuals | screenshots at 2560 × 1440 after each phase (`--shot`, plus the new `--sun-side`, `--acts`, `--wait-stage` and `--moon` options) | Looked at; problems found were fixed, see below |
| Motion | frame captures at 0 to 500 ms with the engine clock slowed to 0.2 (`--motion=<dir>`, `scripts/motion_capture.gd`), normal and reduced, plus two rounds of an independent motion review | Reviewer: four fixes resolved, one finding withdrawn as a measurement error. A fifth problem the fixes introduced (the inspector jumping 263 px) was fixed and checked by a recapture, without a third review |
| Frame rate | `tools/benchmark.ps1` at 2560 × 1440 | Holds 60 fps at the 1% low at every speed, see below |

New native tests:
- **Display fields:** currents run only at sea, poleward where warm and equatorward where cold, never into a coast, and none on a locked planet. Cloud cover stays in 0 to 1 and follows the rain. The seasonal ice range is zero in the seasonal mode and real in the annual one.
- **The map lookup:** every pixel blends three cells around its own place on the globe.
- **The drag brush:** it moves a continent 1,600 km and the sea closes in behind it.
- **Fate:** the runaway rules, the order of the warning stages, a comet raising the sea, a volcanic age, saves, two volcanic ages recovering while four boil the oceans away, a small orbit push holding while a large one freezes the planet, the moon impact (once only, spin, tilt and tides), and the tilt wander with and without a moon.

Problems the screenshots and captures found and fixed:
- The terminator was invisible, because night shading was applied in linear light: 16% shows as 44% on screen.
- The clouds were all-or-nothing.
- The warm-current tint was too strong.
- The steam and alarm states didn't look hot.
- The ripple's glow flooded every ocean.
- The moon-forming impact's heat pulse sent the barren planet straight into the runaway greenhouse.
- The moon's orbit passed through the camera.
- Flash messages covered the overlay bar.
- Several motion problems: the map column jumped, the inspector jumped, dropdown text showed through, exits didn't respond for 70 ms, and the slider readout jumped ahead of its knob.

## Performance

Measured with `tools/benchmark.ps1` on an AMD Ryzen 7 7800X3D and an AMD Radeon RX 9070 XT at 2560 × 1440, fullscreen, vsync off. Each segment is 15 s on the default planet (seed 1, level 8) with the camera moving; sprint 2's numbers are in brackets.

| Segment | Average fps | 1% low fps | Worst frame | Sim tick |
| --- | --- | --- | --- | --- |
| 1 day/s | 457 | 93 | 15.1 ms | 16.5 ms |
| 1 month/s | 498 | 96 | 12.4 ms | 18.0 ms |
| 1 year/s | 497 | 93 | 15.7 ms | 20.1 ms |
| 10 years/s | 495 | 91 | 13.0 ms | 20.4 ms |
| 1,000 years/s | 494 | 91 | 12.6 ms | 20.4 ms |
| 1 million years/s | 500 (605) | 91 (131) | 12.4 ms | 25.1 ms (15.5) |
| 1 month/s, sculpting | 493 (574) | 87 (116) | 13.5 ms | 38.9 ms (31.1) |
| 1 month/s, sculpting with undo | 493 (578) | 86 (116) | 14.0 ms | 38.7 ms (32.2) |

- **Frame rate:** the 1% lows fell from 112–134 fps to 86–96. The new per-frame work is the cloud shell, the current streaks, the mini maps, the moon and a fourth data texture to upload. Every segment stays well above the 60 fps floor.
- **Sim ticks:** a geological tick plus its snapshot rose about 6 ms. The snapshot builds three more fields (cloud, currents, ice range), and each tick tracks the water and the warning stages. It stays inside the 33 ms budget.
- **Sculpting:** a sculpting tick with its terrain refresh already ran past the budget in sprint 2 and now takes 39 ms. Simulated time runs about 15% slower than wall time while you sculpt. Sprint 2 suggested the fix: incremental terrain refreshes around each edit.

## Decisions and distortions for your review

Each is in the decision log with the real value beside it.

1. **The illustrative day and year.** When the real day turns faster than 0.75 times a second, the day-night line turns once every 20 s, and the seasons follow a 60 s year when the climate is annual. The time bar says "day and seasons shown slowed". Is that the right pace?
2. **Night in True colour** is 3% of daylight in linear light, about a fifth on screen. It reads as dark; the data overlays keep 30%.
3. **Clouds are a picture of the climate, not part of it.** They come from rain, rising air and humidity, but don't yet change how much sunlight is absorbed.
4. **Current streaks are exaggerated about 20 times** in speed so they read as moving. Warm and cold water are tinted by whether the current runs poleward.
5. **The runaway greenhouse:**
   - The vapour forcing is 3 × exp((T − 34) / 4) W/m² above 26 °C.
   - It takes over near 37 °C, which is far easier to reach than Earth's real limit of about +30 K.
   - Two overlapping volcanic ages warn and recover, three recover, and four are fatal. **Is four the right threshold?**
6. **The runaway freeze:**
   - Carbon dioxide frosts out at a cold trap 110 K below the global mean. Real snowball polar nights are about 60 K below.
   - On the default planet, 6% less sunlight settles with ice creeping and holds, while 9% less freezes for good within a million years.
   - In play the orbit band is ±2%, so only developer mode or a cold preset combination gets near this.
7. **The stages:** first sign at 28 °C or 3 °C, warning at 32 or −6, alarm at 35 or −15, no return at 40 or −30. The alarm pauses the game.
8. **Weathering needs liquid water.** It fades when under 15% of the sea is open. This is real, and it is also the real way out of a snowball, which the frost cap blocks when the planet is cold enough.
9. **Presets weren't made harder.** The direction allows hard presets to produce planets that need saving. Every combination still starts calm, the warmest at 24.3 °C, and the sweep still enforces a living start. Making a hard preset drift toward danger is a balance question for you.
10. **Acts:**
    - A comet brings 25 m of global water. A real comet brings centimetres, so this stands for a swarm. It also leaves a 140 km crater.
    - A volcanic age runs 15 times Earth's volcanic carbon dioxide for 3 Myr and adds 5 m of water per Myr. Ages that overlap add up.
    - Acts are not undone, because they are events in the world.
11. **Ice sheets lock water.** Land with an annual mean below −10 °C holds 1.8 km of ice, so a full freeze lowers the sea about 1 km and a warming melts some ice and raises it.
12. **The best bay:**
    - The shores factor is now 1 − (1 − coast) × (1 − 0.3 × best²).
    - The Earth-like reference moved from 0.43 to 0.60, and water worlds gain most.
    - This answers the open "lever" question with your sprint 3 direction. The 0.3 weight is yours to tune.
13. **The moon:**
    - **The impact:** an Earth-like design gives Earth's 24 h day and 23.4° tilt.
    - **Size and distance:** a bigger or farther moon gives a longer day, and a harder, more glancing blow gives more tilt.
    - **Tides:** the shores factor grows by 20% per Moon's tide, up to two.
    - **Tilt:** without a moon, the tilt wanders up to ±8° over 4 and 10 Myr swings. Mars's tilt really wanders further and chaotically.
    - **No heat:** the impact brings no heat pulse.
    - **Not yet modelled:** the moon lengthening the day.
14. **Moonless by default.** New planets have no moon, so their tilt wanders. The moon is an act the player chooses. Should the gentle Earth-like path start with one instead?
15. **The ripple** reads the planet 1.6 s after your last edit. Land whose rain moved by more than a quarter glows teal or amber.

## Known issues and limits

- **The sculpting tick** is over its budget, as above.
- **The drag brush** samples the land it moves from its three nearest cells. Very slow, sub-cell drags move little, and repeated drags soften the coasts slightly. It reaches at most 2,500 km and strokes at most 10 times a second, because each stroke resamples every cell under it.
- **The moon** is drawn at a compressed distance (1.8 to 2.5 planet radii), so the camera can frame it. At the default zoom it can pass close in front of the globe.
- **The impact animation and the alarm** were checked in screenshots, not in motion captures. The motion review covered the menus, buttons, sliders, dropdowns, help and the map column. It did not cover press release, slider hover, checkboxes, the banner, sub-panel swaps or interruptions.
- **A lost planet keeps running.** A Venus keeps its last temperature without building the thick carbon dioxide atmosphere of the real one. The panel offers the revert, or keep watching.
- **Save version 4.** Versions 1 to 3 load with no fate or moon, and their tilt starts wandering from where they load.

## Fixed after reviewing the whole diff

- **Closing developer mode snapped the sea back** into the old ±150 m band around the preset's level, undoing what comets, volcanoes and ice had done. Reproduced by a test (331 m to 193 m), then fixed.
- **A big change could tip a calm planet to lost with no safe point.** A setting change or act on a calm planet now saves one first.
- **Revert could have loaded a different planet**, a safe point left on disk by a planet played before. Revert now only offers a safe point from the planet in play.
- **The safe point's 8 s wait carried over to a new planet**, which found this by test. It now resets.
- **A huge drag brush would leave the sim thread behind.** It is now capped, as above.
- **An older save's tilt jumped on load.** The wander now starts where the save loads.

## For Connie to try

1. On a new Earth-like planet at 1 million years per second, watch the day-night line, clouds, currents and seasons. Then press Tab, click a map, and hover.
2. Design a moon (O) and watch the impact. Note the new day and tilt.
3. Drag a continent (D) at geological speed and read the ripple.
4. Pile on volcanic ages (V) until the alarm. Revert, then try two.
5. Try Reduce motion in Options.
