# Building a living planet

**Date:** December 23, 2026. **Source:** `main` at `41021c4` (PR #93). **Branch:** `t3/reimagine-living-planet`. **Tested commit:** `2cdfa83` (what follows it is documents and pictures only). **Machine:** Radeon RX 9070 XT, Windows 11, High preset. **Save version:** 53.

Worldbuilding before the age of life used to be four brushes, six plate tools, three events and two buttons for the air. The land could not hold anything smaller than a 28 km cell, a strait changed nothing about the sea, and a comet left a dent. This sprint replaced that with a toolbox of 37 tools on nine pages, ground that can be shaped down to a few kilometres and drawn the same at every zoom, a sea that follows its coasts, and impacts and volcanoes that leave lasting country. All of it is still free, with no Mana or Acumen.

![The toolbox's pages](living-planet/toolbox.jpg)

## Try it

Run `tools/run-demo.ps1` from this branch, choose **New game**, then **Earth-like**.

1. **Shape some land (5 minutes).** Press `Ctrl+2` for Land. Hold `1` Raise over the sea near a coast and drag; hold still to keep building. Draw a crest with Ridge (`7`). Scroll down to the new land and draw a Valley (`6`) through it from high to low. Go down again until the view is tens of kilometres wide, set Raise small with `Shift`-scroll, and add a hill. Undo names what it will take back.
2. **Move the water.** On Water (`Ctrl+3`), draw a River from a mountain to the coast and sink a Basin inland. Wait for "Rivers and lakes are catching up" to clear. Put the tool down with `Esc` and click the land: the way its water goes is lit on the globe.
3. **Cut a continent.** Show **Currents** from Climate, find a narrow neck of land and cut it with Strait. Water passes at once. Close it with a Land bridge. Let a few years run and look at **Rain** and **Warmth** again.
4. **Throw something.** On Events (`Ctrl+7`), try Meteorite, Grazing stone, Dinosaur killer and Basin maker. Press and drag to aim. Then **Make a moon** and watch. Every one of them can be undone, even after thousands of years; the last eight great acts are kept.
5. **Leave it alone for a while.** Raise a Volcano at sea, start a Plume beside it, then run geological time (`=` goes faster).
6. **Hand it on.** Place a deposit, some rich soil and a wild kind near where the people may begin, then **Begin the age of life**. Look for what you placed when you arrive.

What I would most like you to judge: whether the brush feels good under the hand, whether the previews say enough before you click, whether great impacts are too gentle or too harsh, and whether nine pages is the right number.

**Repeatable worlds.** Everything below is seed 1 with Earth-like presets unless it says otherwise. The five scripts in [`living-planet/tours/`](living-planet/tours/) rebuild each demonstration in the game:

```
Godot --path game -- --tour=<absolute path to a tour> --out=<absolute folder for pictures and saves>
```

`1-continent` also writes `continent.societas`, which the game can load. Tours save apart from your own saves.

## Films

| Film | What it shows |
|---|---|
| [continent.mp4](living-planet/continent.mp4) | Land raised from orbit, a valley carved, a hill added at close range, undone and redone. |
| [water.mp4](living-planet/water.mp4) | A river drawn and a basin sunk, then a strait cut and closed with the currents showing. |
| [impacts.mp4](living-planet/impacts.mp4) | An iron, a grazing stone and a great strike, then a basin maker seen from orbit. |
| [moon.mp4](living-planet/moon.mp4) | The making of a moon. |
| [volcano.mp4](living-planet/volcano.mp4) | A volcano and a mantle plume over 14 million years. |

The films play faster or slower than the game did, so do not judge smoothness by them.

![Landforms made with the tools](living-planet/landforms.jpg)

## Before and after

`main` is on the left and this branch on the right, with the same seed, season and camera.

![Currents and winds](living-planet/currents.jpg)
![From orbit and over a region](living-planet/orbit.jpg)
![The interface](living-planet/ui.jpg)

The coasts in the lower pair of the second picture were not touched by a tool. Their shape from low orbit is smoother because Part 1 now draws close-up terrain over the whole planet, the open sea included.

## Tool inventory

**Kept**

| Before | Now |
|---|---|
| Planet and orbit sliders, presets, templates, hard starts | Planet page. The two tabs became one; ranges and defaults are unchanged. |
| Sculpt, Smooth, Roughen | Land. They now reach from 16 km to 8,000 km across, with a chosen edge, and work in metres. |
| Drag | **Move**, on Land. |
| Erode land, Drift plates | **Erode all land** (Land), **Drift the plates** (Geology). |
| Push, Split, Weld, Plume, Draw a range, Open a rift | Geology. Draw a range is now **Raise a range**. |
| Volcanic age, the moon-forming impact | Geology and Events. Both can now be undone. |
| Hardship surveys | **What will be hard**. |
| The survey after an edit, the alarm | Unchanged. |
| The last safe point | Now saved by the simulation at the moment the first warning sign shows. Before, at a million years a second, it could be saved too late to help. Reverting stops time at once. |

**Consolidated**

- **Icy comet** is the Comet preset of **Impact**: a body of ice with the size, speed and angle you choose. It still brings water.
- **Weather rock** and **Release gas** are the two directions of the **Carbon dioxide** slider. Unlike them, it can be undone.
- The **Hardships**, **Orbit**, **Planet**, **Land** and **Events** tabs became the nine pages.

**New**

- Land: Flatten, Valley, Ridge, Plateau, Weather (a region).
- Water: River, Basin, Strait, Land bridge, Delta, and a control for how much water the planet has.
- Climate: Warmer, Cooler, Wetter, Drier, Lift, Paler, Darker, Natural, and Nitrogen.
- Geology: Volcano, as a shield, cone, caldera or lava field.
- Riches: Ore and stone, Salt, Soil, Wild kinds, Clear.
- Events: Impact, with size, speed, angle, heading and three materials.
- **What this world remembers**: the planet's history, with a way back to each place.
- A click on land with no tool in hand shows where its water goes.

**Retired**

- The arrows and specks of the wind and current layers, replaced by moving lines traced through the simulated flow.
- Nothing else was removed. The core still accepts the old brush commands, so recorded scripts replay.

## What changed in the simulation

**Ground at every scale** (`fine_relief.h`, `landforms.h`). An edit is one function of position. The cells take its mean, so climate and drainage see it, and what a cell cannot hold is kept on a 2.4 km lattice where the ground was shaped. The mesh, picking, sampling and the places of the age of life read both together, so nothing depends on the zoom it was made at and no hexagon shows close up. Weather wears the small shapes down over about a hundred million years.

**Joined to the new rivers and coasts of PR #93.** That change made one height function, `DrawnLand`, the source of every river bed, lake shore, delta and cliff. Shaped ground now goes into the same function instead of a second one beside it, so a valley you carve gets the new river beds, a delta you build gets the new shore, and towns read the same ground. Its curved coasts also cured the straight shorelines this sprint had listed as a limit. Seen from middle heights those coasts came out in stairs; they no longer do.

**Rivers and lakes before life** (`planet_water.h`). The drainage of the age of life now also runs in Part 1, on a thread of its own, so an edit never waits for it. The toolbox says while it is behind. Digging moves no water; the separate water control does.

**A sea that follows its coasts** (`climate/ocean.h`). Currents used to be painted by latitude and distance from a coast. They now come from a steady wind-driven flow solved over the actual sea, in which each landmass is one body. Gyres, strong western currents, currents round an open pole and flow through straits all come out of that. Currents carry heat, and water rising off a coast chills it. Winds bend round high ground and with the continents' seasons.

This is an approximation. The sea is one layer deep: no eddies, tides, salt, deep overturning, or push of the sea back on the wind. The winds are bands shaped by the land, not a simulated atmosphere.

**Three kinds of climate control, kept apart.** Air and water are physical and planet-wide. The ground's colour is physical and local, and lasts. Warmer, Cooler, Wetter and Drier are temporary influences with a fade you set, listed on the page until they end.

**Impacts.** One family from a 0.8 km body to a 250 km one. Size, speed, angle, material and gravity set the crater, its rim, floor, central peak or rings, its stretch at a grazing angle, the ejecta, the dust and the heat. No two craters have the same outline. Before you click, the pointer says what the body will do.

**Volcanoes.** The plates' own arcs, rifts and hotspots build mountains as time runs, and go quiet when the plate carries them off their source. Past 1,000 years a tick they grow in as few as three stages, and at most one of them is laid each tick. Fresh lava is dark and turns to rich soil. A volcanic age cools the planet with ash, then warms it with carbon dioxide.

**Riches** are stored as the same edits the sandbox's resource tools make, so they reach the age of life by the path that already existed.

## Worlds checked

![Dry, water-covered, tilted, fast and locked worlds](living-planet/worlds.jpg)

| World | Mean temperature | Sea level against Earth's | What its flow does |
|---|---|---|---|
| Earth-like | 15.5 °C | 0 m | Gyres in each basin, warm on the western side |
| Dry (45% sea) | 14.2 °C | −3,529 m | Separate seas with small gyres; 1,359 lakes |
| Water world (90% sea) | 17.2 °C | +1,043 m | Currents run nearly round the planet |
| 12-hour day | 14.7 °C | | More, narrower wind belts |
| One face to the sun | 17.9 °C | | Wind from the night side to the day side; no currents modelled |
| Large and steeply tilted (seed 7) | 18.8 °C | | Broad gyres, little ice |

Native tests check the direction and strength of gyres in both hemispheres, a strait opened and closed, a mountain range turning the wind, a slow rotation weakening the western currents, and that no water crosses a coast.

## The five demonstrations

| | Result |
|---|---|
| **A continent** | Sea floor raised to 3,340 m; valley floor cut to 2,306 m; hill at 2,807.9 m. Undo gave 2,372.7 m, redo 2,807.9 m, and it was 2,807.9 m again after saving and loading. Heights differ a little between runs, because a held brush builds for as long as it is held. |
| **River, basin and strait** | The strait's bed went from 121 m to −861 m and currents pass through it. Rain there rose from 1,466 mm to 2,084 mm a year after four years. A land bridge stopped the flow again. |
| **Impacts** | Three craters of different size and shape stand after 3,000 years. The basin maker dug to −2,849 m and its sea is still there after 200,000 years. A single great strike took the mean from 15.5 °C to 10.6 °C, 13.5 °C after 10 years and 15.0 °C after 35 (measured before PR #93 was merged). |
| **The moon** | A 24-second sequence from approach to a gathered moon. It leaves a sea basin; undo brings the whole world back. |
| **Volcano, plume and volcanic age** | The volcano grew from the sea to 4,582 m in 2.4 million years and then went quiet (4,563 m at 14.4 million). An island rose over the plume. A volcanic age took the mean from 15.5 °C to 25.6 °C in 300,000 years and raised the sea by 48 m. |
| **Riches** | Soil and guano placed at 36°S 41°E, and a crater beside them, were there when the first people arrived. |

## Saves

Version 53 adds the fine ground, volcanoes, craters, riches, influences, ground colour, history and the sea's solution. Older saves load. A planet from an older save keeps its old currents and its volcanoes as points, because new rules would change its climate; the Climate page offers the new ones, and undo returns the old planet exactly. A version 52 worldbuilding save and an older age-of-life save were loaded and run on the tested commit.

## Checks

All on the tested commit unless a line says otherwise.

| Check | Result |
|---|---|
| Native suite, 539 cases, in 16 parts with 8 at once | All pass but three timing checks (`performance_test.cpp:186` and `:223`, `runner_test.cpp:421`), which measured a busy machine. Both files pass when run alone. |
| `tools/smoke-test.ps1`, with the scripted walkthrough of the game | Pass |
| The five demonstration scripts | All finish, no script errors |
| Two older saves | Load and run, no script errors |
| Documentation links | Resolve |

Failures found on the way, all fixed:

- **"Revert goes back to the first sign, paused" failed** in the walkthrough and in the smoke test. I first took it for a race in the test. It was the game: at a million years a second the interface saved the safe point too late, and the pause after a load came many ticks late. The simulation now saves it, and the pause is queued with the load. The walkthrough then passed four times out of four.
- **A black crack and a false patch of dark crag on small islands seen from middle heights.** My own change to coasts on wide tiles caused it, and I found it in a comparison picture while writing this report. The suite did not catch it; a check on the painted heights now does.
- A hard colour line across the open sea, a blocky delta shore and a saw-toothed crater shore, from joining this branch to PR #93.

## Performance

Three alternating rounds of `main` (`41021c4`) and this branch at 2560×1440, 8 seconds a segment. Two rounds ran just before the last rendering fix and one on the tested commit; the ranges cover all three. **Worldbuilding costs more than it did.**

| Segment | Average fps, `main` | now | 1% low, `main` | now | Simulation tick, `main` | now |
|---|---|---|---|---|---|---|
| 1 month/s | 420–542 | 405–448 | 41–72 | 49–55 | 7–8 ms | 13–14 ms |
| Sculpting | 314–397 | 277–357 | 39–50 | 31–45 | 13–14 ms | 28–34 ms |
| Sculpting with undo | 322–349 | 247–286 | 33–48 | 27–36 | 13–15 ms | 30–42 ms |
| Comets | 336–476 | 259–304 | 33–67 | 32–36 | 10–12 ms | 17–20 ms |
| 1 million years/s | 492–516 | 249–306 | 63–67 | 27–36 | 11 ms | 32–37 ms |
| 1 million years/s, volcanic ages | 414–466 | 242–290 | 51–65 | 21–31 | 14–24 ms | 79–86 ms |

- Graphics time went from 1.2–2.0 ms to 1.5–2.6 ms a frame.
- A tick has 33 ms before time runs slower than asked. Sculpting while undoing can pass that. **In a volcanic age at a million years a second, time runs at roughly 40% of the speed shown** (33 ms allowed, about 82 taken); the frame rate holds because the simulation has its own thread.
- The extra time goes to rivers, small ground, currents and volcanoes that did not exist before. Measured alone, a wide smoothing stroke takes 22.5 ms, a tick at a million years a second 25.1 ms on average and 98 ms at worst, and a survey of the planet's rivers 65 ms on its own thread.
- The age of life ran at a similar speed in one round each (planet view 201 and 209 fps, close-up 78 and 69, regional 77 and 69). The two worlds differ, so this shows only that nothing large was lost.
- One of the three optimisation rounds was used: ground kinds, the relief chart and the marks moved to worker threads. I stopped there. A second round came afterwards, when CI ran past its time limit: the plates' mountains are now laid less often at high speeds. Natively, a tick at a million years a second then took 34.9 ms against 32.7 ms on `main`. The frame rates above were measured before it and have not been repeated, volcanic ages included.
- The first switch to a map layer stalls for about 0.3 s, as it does on `main`.

## Limits

- **From orbit, coastlines still follow the coarse cells in their large shape**, and from middle heights a coast you did not shape is simplified into short straight pieces. Close up both are curved.
- **From orbit, the edge of sea ice still follows the coarse climate cells** in its large shape, though its fine edge is broken up. Small lakes and salt pans can show the outline of the cells they fill.
- **Rivers seen from far away can zigzag** between cells. They run smoothly close up.
- **Temporary climate influences end when the age of life begins.** Ground colour and riches stay.
- **Worlds with one face to the sun have no ocean currents.** The layer shows none.
- **After several great strikes at once** the planet is a hothouse for some 20,000 years, because the carbon dioxide outlasts the dust. After a single one it can stay 1 to 2 °C cooler for thousands of years.
- **The hardship note after an edit** ("No measurable hardship shift") appears often and says little. It is older than this sprint.
- **A pan's pale ground can cover part of a crater's rim.** The shape is right; the colour is not.
- **Close parallel streams** can show beside an ice sheet.
- The World page says "No one is left" in the first moments of the age of life, before the first season. This is also older.
- Not checked: other graphics cards, the Low and Medium presets, screen readers, and play by anyone who had not read the brief. Whether it is fun for hours is for you to say.

The film between the two parts plays as before; its redesign is the next sprint.
