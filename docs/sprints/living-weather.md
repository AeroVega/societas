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

![Grajes in the gale and after it, and the entry in the Record](living-weather/kudau-ground.jpg)

## Unlike planets, unlike weather

The same seed three ways: an ordinary day of 24 hours, a day of 400 hours, and one face always to the star. The lower row is how likely cyclone gales are (left and middle) and days under thunderstorms (right).

![Three planets and their storms](living-weather/planets.jpg)

| Planet | Cyclones a year | Fronts at once | What is seen |
|---|---:|---:|---|
| Earth-like, seeds 1, 2, 3 and 22 | 63 to 76 | 13 to 15 | a storm season after each hemisphere's summer; none on the equator |
| Day of 8 hours | 98 | 25 | smaller, more numerous systems |
| Day of 400 hours | 0 | 3 | too little spin for a cyclone to turn |
| One face to the star | 0 | 0 | thunderstorms under the star, none on the dark side |
| No tilt | 50 | 14 | storms in every season alike |
| Tilt of 75° | 25 | 12 | one short season, in the north |
| Cold | 0 | 5 | no sea warm enough |
| Dry | 0 | 6 | dust storms instead of rain |

## A change to the world changes its forecast

A range raised along the windward coast of seed 7's southern continent, with the climate before it held to compare. The layer says: "High ground near 10° S, 150° W now keeps rain from the land west of it: 830 mm less a year there." The seaward slope gains rain (blue) and the land behind loses it (orange).

![Rain before and after a mountain range, and the difference](living-weather/range-forecast.jpg)
