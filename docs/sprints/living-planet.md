# Building a living planet

**Date:** December 23, 2026. **Source:** `main` at `31376cb` (PR #92). **Branch:** `t3/reimagine-living-planet`. **Tested commit:** @COMMIT@. **Machine:** Radeon RX 9070 XT, Windows 11, High preset. **Save version:** 53.

Worldbuilding before the age of life used to be four brushes, six plate tools, three events and two buttons for the air. The land could not hold anything smaller than a 28 km cell, a strait changed nothing about the sea, and a comet left a dent. This sprint replaced that with a toolbox of 37 tools on nine pages, ground that can be shaped down to a few kilometres and drawn the same at every zoom, a sea that follows its coasts, and impacts and volcanoes that leave lasting country. All of it is still free, with no Mana or Acumen.

![The toolbox's pages](living-planet/toolbox.jpg)

## Try it

Run `tools/run-demo.ps1` from this branch, choose **New game**, then **Earth-like**.

1. **Shape some land (5 minutes).** Press `Ctrl+2` for Land. Hold `1` Raise over the sea near a coast and drag; hold still to keep building. Draw a crest with Ridge (`7`). Scroll down to the new land and draw a Valley (`6`) through it from high to low. Go down again until the view is tens of kilometres wide, set Raise small with `Shift`-scroll, and add a hill. Undo names what it will take back.
2. **Move the water.** On Water (`Ctrl+3`), draw a River from a mountain to the coast and sink a Basin inland. Wait for "Rivers and lakes are catching up" to clear. Put the tool down with `Esc` and click the land: the way its water goes is lit on the globe.
3. **Cut a continent.** Show **Currents** from Climate, find a narrow neck of land and cut it with Strait. Water passes at once. Close it with a Land bridge. Let a few years run and look at **Rain** and **Warmth** again.
4. **Throw something.** On Events (`Ctrl+7`), try Meteorite, Grazing stone, Dinosaur killer and Basin maker. Press and drag to aim. Then **Make a moon** and watch. Every one of them can be undone, even after thousands of years.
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

Untouched coasts seen at close range look as they did (the lower pair of the second picture); see the limits below.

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
| The survey after an edit, safe points and the alarm | Unchanged. |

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

**Ground at every scale** (`fine_relief.h`, `landforms.h`). An edit is one function of position. The cells take its mean, so climate and drainage see it, and what a cell cannot hold is kept on a 2.4 km lattice where the ground was shaped. The mesh, picking, sampling and the places of the age of life read both together, so nothing depends on the zoom it was made at and no hexagon shows. Weather wears the small shapes down over about a hundred million years.

**Rivers and lakes before life** (`planet_water.h`). The drainage of the age of life now also runs in Part 1, on a thread of its own, so an edit never waits for it. The toolbox says while it is behind. Digging moves no water; the separate water control does.

**A sea that follows its coasts** (`climate/ocean.h`). Currents used to be painted by latitude and distance from a coast. They now come from a steady wind-driven flow solved over the actual sea, in which each landmass is one body. Gyres, strong western currents, currents round an open pole and flow through straits all come out of that. Currents carry heat, and water rising off a coast chills it. Winds bend round high ground and with the continents' seasons.

This is an approximation. The sea is one layer deep: no eddies, tides, salt, deep overturning, or push of the sea back on the wind. The winds are bands shaped by the land, not a simulated atmosphere.

**Three kinds of climate control, kept apart.** Air and water are physical and planet-wide. The ground's colour is physical and local, and lasts. Warmer, Cooler, Wetter and Drier are temporary influences with a fade you set, listed on the page until they end.

**Impacts.** One family from a 0.8 km body to a 250 km one. Size, speed, angle, material and gravity set the crater, its rim, floor, central peak or rings, its stretch at a grazing angle, the ejecta, the dust and the heat. No two craters have the same outline. Before you click, the pointer says what the body will do.

**Volcanoes.** The plates' own arcs, rifts and hotspots build mountains as time runs, and go quiet when the plate carries them off their source. Fresh lava is dark and turns to rich soil. A volcanic age cools the planet with ash, then warms it with carbon dioxide.

**Riches** are stored as the same edits the sandbox's resource tools make, so they reach the age of life by the path that already existed.

## Worlds checked

![Dry, water-covered, tilted, fast and locked worlds](living-planet/worlds.jpg)

| World | Mean temperature | Sea level against Earth's | What its flow does |
|---|---|---|---|
| Earth-like | 15.5 °C | 0 m | Gyres in each basin, warm on the western side |
| Dry (45% sea) | 14.2 °C | −3,509 m | Separate seas with small gyres; 1,358 lakes |
| Water world (90% sea) | 17.2 °C | +1,043 m | Currents run nearly round the planet |
| 12-hour day | 14.8 °C | | More, narrower wind belts |
| One face to the sun | 17.9 °C | | Wind from the night side to the day side; no currents modelled |
| Large and steeply tilted (seed 7) | 18.9 °C | | Broad gyres, little ice |

Native tests check the direction and strength of gyres in both hemispheres, a strait opened and closed, a mountain range turning the wind, a slow rotation weakening the western currents, and that no water crosses a coast.

## The five demonstrations

| | Result |
|---|---|
| **A continent** | Sea floor raised to 3,034 m; valley floor cut to 2,000 m; hill at 2,504 m. Undo 2,066 m, redo 2,503.9 m, and 2,503.9 m again after saving and loading. |
| **River, basin and strait** | The strait's bed went from 121 m to −863 m and currents pass through it. Rain there rose from 1,420 mm to about 2,000 to 2,265 mm a year. A land bridge stopped the flow again. |
| **Impacts** | Three craters of different size and shape stand after 3,000 years. The basin maker dug to −2,846 m and its sea is still there after 200,000 years. A single great strike took the mean from 15.5 °C to 10.6 °C, 13.5 °C after 10 years and 15.0 °C after 35. |
| **The moon** | A 24-second sequence from approach to a gathered moon. It leaves a sea basin; undo brings the whole world back. |
| **Volcano, plume and volcanic age** | The volcano grew from the sea to 4,581 m in 2.4 million years and then went quiet (4,562 m at 14.5 million). An island rose over the plume. A volcanic age took the mean from 15.5 °C to between 25.6 and 27.1 °C in 300,000 years and the sea up about 45 m. |
| **Riches** | Soil and guano placed at 36°S 41°E, and a crater beside them, were there when the first people arrived. |

## Saves

Version 53 adds the fine ground, volcanoes, craters, riches, influences, ground colour, history and the sea's solution. Older saves load. A planet from an older save keeps its old currents and its volcanoes as points, because new rules would change its climate; the Climate page offers the new ones, and undo returns the old planet exactly. A version 52 worldbuilding save and an older age-of-life save were loaded and run to check this.

## Checks

@CHECKS@

## Performance

@PERF@

## Limits

- **Untouched coasts at close range still run in straight lines from cell to cell**, in both parts. Shores you shape have an outline of their own. Curving the rest means changing the height function that places towns in the age of life, so I left it for a decision.
- **From orbit, the edge of sea ice still follows the coarse climate cells** in its large shape, though its fine edge is broken up. Small lakes and salt pans can show the outline of the cells they fill.
- **Worlds with one face to the sun have no ocean currents.** The layer shows none.
- **After several great strikes at once** the planet is a hothouse for some 20,000 years, because the carbon dioxide outlasts the dust. After a single one it can stay 1 to 2 °C cooler for thousands of years.
- **The hardship note after an edit** ("No measurable hardship shift") appears often and says little. It is older than this sprint.
- **A pan's pale ground can cover part of a crater's rim.** The shape is right; the colour is not.
- **Close parallel streams** can show beside an ice sheet.
- The World page says "No one is left" in the first moments of the age of life, before the first season. This is also older.
- Not checked: other graphics cards, the Low and Medium presets, screen readers, and play by anyone who had not read the brief. Whether it is fun for hours is for you to say.

The film between the two parts plays as before; its redesign is the next sprint.
