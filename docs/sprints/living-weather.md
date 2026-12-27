# Living weather: climate, storms and clouds

**Date:** December 26, 2026. **Source:** `main` at `9f320cfb`. **Branch:** `t3/climate-weather-overhaul`. **Machine:** Radeon RX 9070 XT, Windows 11, High preset. **Save version:** 65 (64 still opens; anything older is refused with a clear message).

Before this sprint the clouds were a pattern spread by the climate, and rain near the ground was a mood of the view. Now each planet makes its own storms. A storm has a birth, a track, a strength at every hour and an end, and it is the same storm in the clouds from orbit, in the rain over a village and in what the people remember.

[Weather](../weather.md) says how it works and how to change it. This page reports what was built, measured and checked, and what is left.

## What was built

- **Storms from the climate.** The climate solver is unchanged. A new layer reads what it offers (warm water, moisture, winds near the ground and aloft, contrasts of temperature, the planet's spin) and works out tropical cyclones, fronts, thunderstorms, monsoon lows and dust storms. They follow from the planet, the seed and the season alone, so the camera, the speed of time, a pause or a save cannot change them.
- **One sky.** The clouds from orbit, the air close to the land, the rain, the wind, the sound and the simulation read the same storm. Its shape is one file that the shaders and the simulation both compile.
- **Weather that people live with.** A great storm takes roofs, crops, stores and sometimes lives, by the wind at that village, the shore or floodplain it stands on and what it has built. Rain that ends a dry run is a good year. A people struck often enough learns the season and the signs, tells its neighbours, builds heavier and on higher ground, and keeps the worst storm's name.
- **Climate and weather** (`T`). A layer to plan by: the storms in the sky now, and what is normal for winds, temperature, rain, sea warmth and storm seasons. It holds the climate before a change and shows the difference, on the map and in words.

## One storm, from the open sea to the Record

Kudau, on seed 7. Every picture is the running game, and every number is the simulation's.

![Kudau's life from orbit](living-weather/kudau-life.jpg)

| | |
|---|---|
| **1. It forms** | Year 26.472, over warm sea at 9° S, 111° W. Ragged clumps gather, then turn. |
| **2. It travels** | West, then south-west, for ten days, turning clockwise as storms south of the equator do. Winds reach 59 m/s. [kudau-track.mp4](living-weather/kudau-track.mp4) shows it from 4,000 km at a day a second. |
| **3. It comes ashore** | Its wall reaches the village of Grajes at year 26.493, with 46 m/s of wind and 35 mm of rain an hour. [kudau-descent.mp4](living-weather/kudau-descent.mp4) comes down from orbit through the cloud to the village in that gale. |
| **4. What it does** | Three villages struck. Grajes loses 13% of its standing crop. One person dies. Food for 30 people for a year is lost or spent on rebuilding. Run again without storms, the same world has 343 person-years of food in store some weeks later against 327, and 592 people five years later against 588. |
| **5. What is left** | The Record: "Kudau, the great storm that struck Grajes … It came up out of the sea from the north, in summer." By year 89 the people know the season of such storms; in year 181 a great storm finds them ready at Yosas Haven; in year 210 they build against storms and "have not forgotten Kudau". |

![Down from orbit to Grajes](living-weather/kudau-descent.jpg)

![Grajes in the gale and after it, and the entry in the Record](living-weather/kudau-ground.jpg)

## Unlike planets, unlike weather

The same seed three ways: an ordinary day of 24 hours, a day of 400 hours, and one face always to the star. The lower row is how likely cyclone gales are (left and middle) and days under thunderstorms (right).

![Three planets and their storms](living-weather/planets.jpg)

| Planet | Cyclones a year | Fronts at once | What is seen |
|---|---:|---:|---|
| Earth-like, seeds 1, 2, 3 and 22 | 63 to 76 | 13 to 15 | a storm season after each hemisphere's summer; none on the equator |
| Day of 8 hours | 98 | 25 | more of both |
| Day of 400 hours | 0 | 3 | too little spin for a cyclone to turn |
| One face to the star | 0 | 0 | thunderstorms under the star, none on the dark side |
| No tilt | 50 | 14 | storms in every season alike |
| Tilt of 75° | 25 | 12 | one short season, in the north |
| Cold | 0 | 5 | no sea warm enough |
| Dry | 0 | 6 | dust storms instead of rain |

These counts come from the simulation's own table (`storms: what planets make` in `storms_test.cpp`). The long day and the locked planet were also looked at from orbit. Normal play limits the length of the day to between 20.4 and 27.6 hours, so the most unlike planets need the developer switches.

## A change to the world changes its forecast

A range raised along the windward coast of seed 7's southern continent, with the climate before it held to compare. The layer says: "High ground near 10° S, 150° W now keeps rain from the land west of it: 830 mm less a year there." The seaward slope gains rain (blue) and the land behind loses it (orange).

![Rain before and after a mountain range, and the difference](living-weather/range-forecast.jpg)

The same layer shows the storms of the moment. The line is where Kudau has been. The cone is where a storm like it may go: it widens with time, and the storm is not told to stay inside it.

![Kudau in the Now view, five days apart](living-weather/now.jpg)

## Performance

Matched against `main` at `9f320cfb`: the same saves and machine, builds taken by turns, two runs each. Differences of a few percent between runs mean nothing.

**Drawing**, 2560 × 1417 in a window, High, seed 22 at year 400. Mean frame in milliseconds:

| | `main` | this branch |
|---|---:|---:|
| Homeland, a season a second | 2.26, 2.29 | 2.80, 2.61 |
| Homeland, 1 year a second | 2.28, 2.26 | 2.85, 2.77 |
| Homeland, 3 years a second | 2.37, 2.40 | 3.42, 3.60 |
| Homeland, 10 years a second | 2.71, 2.69 | 3.38, 3.36 |
| Homeland, 30 years a second | 2.75, 2.81 | 3.48, 3.59 |
| Planet view | 4.70, 4.67 | 6.23, 5.94 |
| Regional view | 3.10, 3.07 | 3.40, 3.40 |
| Close view | 2.67, 2.65 | 3.30, 3.57 |
| Choosing where to cast rain | 3.75, 3.64 | 3.98, 3.75 |
| River tool | 3.03, 3.07 | 3.77, 3.34 |
| Orbit to land | 7.72, 7.86 | 6.76, 6.89 |
| Flight across the planet | 3.41, 6.43 | 4.12, 5.24 |
| **Whole run, frames a second** | 330, 319 | 271, 270 |
| **Whole run, slowest 1%, frames a second** | 54, 49 | 50, 50 |
| **Frames over 16.7 ms** | 68, 76 | 72, 76 |

So the new sky costs up to 1.5 ms a frame, most from orbit, and gives about as many slow frames as before. The clouds and the air near the ground had their three rounds of optimisation each. A weaker card was not measured.

The Climate and weather layer aimed at 2 ms a frame and misses it: 2.3 ms at worst on most of its views and 3.4 ms on Now.

**Simulation speed** over the homeland, years a second:

| | `main` | this branch |
|---|---:|---:|
| Seed 22 from year 400 | 14.2, 12.3 and 14.0, 12.6 | 13.8, 12.5 and 13.9, 11.6 |
| Seed 1 from year 1300 | 5.01 to 5.18 | 4.85 |

That is level on the younger world and about 5% slower on the old one. Two earlier comparisons gave 3% and 4% slower.

## Checks

Run on the final code unless it says otherwise:

- **Native tests:** all 678 pass (169 s, against a usual 140 s).
- **Godot stages:** smoke, opening, audio and flow pass. Audio reports `SLOW`: 68 s against a usual 25 s. It took the same 68 s before this sprint began.
- **Local CI, checked build** (`tools/ci.ps1 -OnlyChecked`): passes, 292 tests.
- **Flashes**, seed 22 at year 400, four views at four speeds, with and without Reduce flashes: 32 of 32 pass. The worst is 1.0 flash a second, 2.5 with Reduce flashes on; the limit is 3. Lightning measures 2.5, and 2.0 with Reduce flashes. The two films at 60 frames a second measure 2.5 (track) and 3.0 (descent). These were run before the last two commits, which change words in the Record and no drawing.
- **The same storm by any road:** saved and loaded in the middle of Kudau, and reached by another route with another camera, it has the same wind, the same rain and the same entry in the Record. Tests cover one long jump against many short steps, and many threads asking at once.
- **GitHub's first run failed in the flow stage**, on seven checks of the Climate and weather layer. Its machine takes longer to work out a map than the two seconds the climate stands still while a planet is designed, so the layer never caught up. It now shows the picture of a moment ago and rests between workings out. The search turned up a second fault: the sea drifting by itself was taken for the player's change, and held a climate nobody had asked to hold. With maps slowed to 3.5 s the old code fails the same way and the new code passes.
- **Tests that were changed, not only added:** the flood story in `memory_test.cpp` runs with storms off, the Steered weather figures in `society_test.cpp` are pinned again because histories moved, and the saved world `near_life_level4.societas` is written again for the new version.

## What changes for players

- **Save version 65.** A world saved by `main` at version 64 opens. Older ones are refused with a message.
- **Histories differ from `main`'s**, because villages now lose and gain by the weather. With storms against without them, the same worlds at year 600 have 8% fewer people on seed 1, 1% fewer on seed 3, 3% fewer on seed 7 and 11% fewer on seed 22. Few of those are storm deaths: 3, 6, 37 and 30 in 600 years. The rest is food.
- **Rain is not counted twice.** Over 24 places in the storm corridors, the year's rain averages 0.978 of normal with storms and 0.980 without. Storms decide when the rain comes, not how much more there is.

## Known limits

**The picture**

- Fronts read as large cloud masses more often than as the comma shapes of a real one.
- From 250 to 500 km the clouds are soft, and their range of tones is narrow.
- Coming down through a storm, the cloud deck is soft and streaked, and it opens in a round window over the place you are going to, so that the place is never hidden.
- At fast speeds the sky is a slow sample of the storms, not every one of them. The sound follows the simulation.
- Trees, smoke, flags and birds do not follow the live wind. Buildings do not show storm damage: it is in the stores, the crops and the words.
- Rain at street level is faint.

**Flashes**

- The game's own three-second flight from orbit to the ground breaks the limit of three flashes a second: it measures 9.0 here and 8.5 on `main`. The movement does it, not the weather. With Reduce motion on, the game cuts straight to the place. The flight was left as it is, because the feel of it is the owner's to decide.
- The descent film takes 24 s for that reason, and measures exactly 3.0. A first version of 15 s measured 4.0 and was thrown away.

**The simulation**

- Regions far from view that are run as one sample the weather once for the region.
- Undo does not take back a cast of rain or clear sky, as before.
- `upheaval.cpp` adds its entry for a cold summer twice. It did so before this sprint and was left alone.
- There is no volumetric cloud renderer. [Weather](../weather.md) says where one would join.

### Not verified by eye

- **Long play by hand.** The game was driven by scripts, not played for hours.
- **Any preset but High, and any other graphics card.**
- **The sound of a storm in a room.** The approved rain sounds are unchanged and their checks pass, but nobody listened to a whole storm go by.

## Decisions left for the owner

- Are storms hard enough, or too hard, on a coast? Seed 22 loses the most people (11% by year 600).
- Is up to 1.5 ms a frame worth the sky from orbit?
- Should the quick flight from orbit to the ground slow down, to stay under the flash limit?

## Playtest guide

1. Start a new world and stay in orbit at **1 day/s**. Watch the warm seas after midsummer for a storm to gather, turn and run.
2. Press `T` and look at **Now**, then **Storm seasons**. Follow a storm's cone, and see where it really goes.
3. When one nears a coast, come down under it, slowly and then with a double click. Stay for the rain and the wind, then let it pass.
4. Open **Record** and find the storm. Let a few hundred years run, and look for the season being learned, the heavier houses, and the storm's name coming back.
5. In the layer, press **Hold this climate to compare**, raise a mountain range across a wet coast, and look at **Rain**.
6. Cast rain and clear sky over a village, and look at both from high above and from the ground.
7. Save in the middle of a storm and load it again. It should be the same storm in the same place.
