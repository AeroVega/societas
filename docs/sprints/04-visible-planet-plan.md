# Sprint 4 plan: a planet you can see working

This is the working plan for sprint 4, from the brief in [04-visible-planet.md](04-visible-planet.md) (Connie's sprint 3 playtest, Dec 4, 2026). The playtest found that a volcanic age left no evidence on the planet itself: no smoke, no ash, no change of light. The sprint makes what the simulation does visible on the globe, then lands Connie's small notes and the brush mode.

The choices below are **Proposed**. Follow them unless a concrete problem turns up, and log any deviation in the decision log of `docs/technical-design.md`.

## The outcome

When the sprint is done, Connie can:

1. Start one volcanic age on a default planet with every overlay and the mini-map column hidden, and see without reading a dial that something is happening (plumes rising and glowing lava), where (the province, and the ash drifting downwind on the real winds), and that the whole planet's air has changed (a hazier, dimmer sky; a paler, redder sun on the surface). Two ages look worse than one.
2. Strike the planet with an icy comet and see it come in as a streak, flash on impact, throw up a cloud of dust and steam that drifts on the winds, and leave its crater.
3. Watch steam rise from the seas as they warm, in proportion to the simulation's sea temperature.
4. See the sky and the light follow the air: hazier and redder as the air thickens, dimmer under ash, whiter when the planet freezes.
5. Open an **Ocean currents** layer and mini map (key 8): warm and cold water, and which way it flows.
6. Hide the sun, the moon and the clouds, each on its own.
7. See clouds where real clouds sit: the equator's rain belt, the storm tracks of the middle latitudes, low decks over cold seas, and clear skies over subtropical deserts.
8. Sculpt with Connie's brush mode: Sculpt, Smooth, Roughen and Drag brushes; left raises, right lowers; scroll zooms, Shift-scroll sizes the brush, Ctrl-scroll sets its strength; middle-drag moves the camera.

## Phases

Each phase ends with the native tests and the smoke test passing, a commit and a push. Riskiest first: the events and the sky are the sprint, and they carry the performance risk.

| Phase | What | Status |
| --- | --- | --- |
| 0 | Baseline build, tests and "before" captures of the sprint's test (one volcanic age, nothing but the planet on screen) | Planned |
| 1 | The simulation of what shows: volcanic ages with places, ash and haze carried on the winds, steam from sea temperature, comet strikes, the sky's optics, the illustrative pace, save version 5 | Planned |
| 2 | Events you can see: plumes, lava glow, ash veils, haze, steam, the comet's streak and strike | Planned |
| 3 | A sky that sets the mood: the rim, the light on the surface and the sun's look follow the air | Planned |
| 4 | Clouds beyond the equator: storm tracks, low decks over cold seas, clear deserts | Planned |
| 5 | Connie's small notes: the Ocean currents layer and mini map, toggles for the sun, the moon and the clouds | Planned |
| 6 | Connie's brush mode | Planned |
| 7 | Frame rate with a volcanic age running, an independent visual review of the captures, and fixes | Planned |
| 8 | Docs, adversarial review of the diff, report, pull request | Planned |

## Key technical choices

### Facts first

- **Flood-basalt volcanism** (large igneous provinces such as the Deccan and Siberian Traps) erupts in pulses of years to centuries, separated by quiet spells, over about a million years. Each pulse releases sulfur dioxide: Laki (Iceland, 1783) released about 122 Mt in eight months and hung a "dry fog" over the Northern Hemisphere for months (Thordarson and Self 2003). A decade-long Deccan-scale pulse could cool the planet by about 4.5 K, recovering within 50 years of its end (Schmidt et al. 2016).
- **Sulfate haze** in the stratosphere spreads around its latitude band within weeks and decays with an e-folding time of about a year (Pinatubo: global optical depth 0.1 to 0.15 for two years). It cools by about 20 to 25 W/m² per unit of optical depth, whitens the sky and reddens the low sun.
- **Ash** falls out within hours to days. A few percent of the mass travels beyond 600 to 700 km, and the distal cloud is carried over thousands of kilometres by the wind (Eyjafjallajökull 2010).
- **Carbon dioxide** from the same eruptions stays for hundreds of thousands of years, so over a volcanic age it, not the haze, sets the climate.
- **Clouds:** about 67% of Earth is cloudy (72% of the ocean, 55% of the land; MODIS). The cloudiest places are the equatorial rain belt, the mid-latitude storm tracks (the Southern Ocean most of all) and the low stratocumulus decks over cold eastern seas, which grow by about 6% per kelvin of lower-tropospheric stability (Klein and Hartmann 1993). The subtropical deserts are among the clearest.

### Phase 1: the simulation of what shows

- **Volcanic ages with places.** `FateState` keeps a list of ages (where, when it began, years left), replacing the single `volcanic_years_left`. Ages that overlap add up truly: each running age outgasses 15 times Earth's volcanism for its own 3 million years. (Sprint 3's single counter stretched overlapping ages: four at once ran 60, 45, 30 and 15 times for 3 million years each. The peak, which decides a runaway, is unchanged; the tail is shorter. Checked against the sprint 3 fate tests.)
- **Comet strikes** keep where and when they struck (the last few).
- **Ash and haze** (`atmosphere/aerosol.h`): per coarse climate cell, an optical depth of ash and of sulfate haze.
  - Ash comes from each erupting province and each fresh strike, carried downwind on the climate's winds with an e-folding distance of about 1,000 km, solved toward steady state with warm-started upwind sweeps (like the moisture), and relaxing with ash's real lifetime of days when a tick is shorter than that.
  - Haze fills the source's latitude band (and leaks across the equator), thickest downwind of the vent, relaxing with a one-year lifetime when ticks are short.
  - They are pictures of the air, like the clouds: derived from the saved state each tick and not saved themselves (a loaded planet regrows its plumes within a second). They don't change the climate: averaged over the thousands of years a geological tick covers, a pulsing province's haze cools by under a watt per square metre, small beside its carbon dioxide. That is in the review list.
- **The illustrative pace for events.** At 1 million years per second a volcanic age lasts 3 seconds. The ash and haze an age shows fade over at least 8 seconds of real time after it ends (and a comet's dust over at least 8 seconds after it strikes), and the time bar says that events are shown slowed. The carbon dioxide and the warming follow the real age. A logged distortion, like sprint 3's illustrative day.
- **Steam** per sea cell, from the sea surface temperature: evaporation grows about 7% per kelvin, and the view draws a mist where the sea is warmer than today's warmest seas (about 30 °C), thickening toward 50 °C.
- **The sky's optics** (`SkyReading`, derived): the air's column relative to Earth's (pressure over gravity), the water vapour column (Clausius-Clapeyron at constant relative humidity), the global mean ash and haze, and the share of the surface under ice and snow, folded into optical depths for red, green and blue light.
- **Snapshot:** a fifth texture (E: ash, haze, steam, the current's heat), the list of ages and strikes, and the sky reading. **Save version 5;** older saves are refused with a clear message (Connie's Dec 4 decision on backwards compatibility).
- **Tests:** ash follows the winds (more downwind than upwind) and fades once the age ends; overlapping ages give more haze than one; haze spreads around its band; steam rises with sea temperature and is zero on a temperate planet; the sky reading dims and reddens with haze and pressure; ages overlap truly; two ages recover and four still boil the oceans; the linger lasts its real seconds at every speed; saves round-trip the ages; old saves are refused.

### Phase 2: events you can see

- **Plumes:** a few columns per erupting province, drawn from the age list, rising and bending downwind with the local wind, grey-brown ash with lit tops.
- **Lava:** fissures glowing across the province while it erupts, brightest on the night side.
- **Ash veils and haze** on the cloud shell, from texture E, drifting with the same flow as the clouds. Haze also dims and colours the light (phase 3).
- **Steam:** low white wisps over warm seas, from texture E.
- **Comets:** clicking the globe launches a streak from space toward the point; the act reaches the simulation when the streak lands, so the flash, the crater and the dust cloud follow at once.

### Phase 3: a sky that sets the mood

- The rim's colour and strength, the sunlight's colour and strength on the surface (per pixel, through the local ash and haze, with the sun's slant path), and the sun disc follow the sky reading. The sun disc is tinted to match the light on the surface (a distortion: from space its own colour would not change).
- **White when the planet freezes:** a bright surface makes the sky brighter and whiter (light bounces between the ice and the air), so the rim whitens with the ice share.

### Phase 4: clouds beyond the equator

Cloud cover per coarse cell from: deep convection where rising air rains (the equatorial belt); baroclinic storms where the zonal-mean temperature falls steeply with latitude under the westerlies (the storm tracks); low decks over seas colder than their latitude's mean under sinking air (the eastern-boundary decks); and humidity, with sinking, dry air over land clearing the sky (the deserts). Tests pin the shape: mid-latitude cloud comparable to the equator's, subtropical deserts clearest, cold eastern seas cloudier than warm western seas at the same latitude. The shader adds swirls in the storm band. Clouds stay a picture (milestone 2 feeds them back).

### Phase 5: currents layer and toggles

- **Ocean currents (8):** sea coloured by the heat the current carries (the climate's own gyre heat, W/m²: warm red-orange, cold blue), streaks along the flow showing direction, land dimmed. A mini map with it.
- **Toggles:** Sun (Shift+S), Moon (Shift+M), Clouds (Shift+C), as buttons beside the overlay bar, saved in the settings. Hiding the clouds keeps ash, haze and steam, which are the events.

### Phase 6: brush mode

- **Brushes:** Sculpt (R; left raises, right lowers), Smooth (M; left smooths, right roughens), Roughen (T; left roughens, right smooths), Drag (D; left moves the land, right spins the globe). Raise and Lower merge into Sculpt, since both buttons now sculpt; `L` is freed.
- **Roughen** is a new core brush: it adds seeded fractal relief scaled to the brush, deterministic on position, clamped to gravity's limits.
- **Mouse:** scroll zooms; with a brush on, Shift-scroll sizes it and Ctrl-scroll sets its strength; middle-drag spins the globe always. Without a brush, left-drag and right-drag still spin the globe and a click inspects. `[`, `]` and the sliders stay.
- Help list, brush panel note and flow-test checks updated.

### Phase 7: frame rate and review

- Benchmark segments with a volcanic age running at 100,000 and 1 million years per second (the latter re-placing ages as they end), plus a comet.
- Captures before and during the test, frame sequences of an eruption and a strike at top speed, an independent visual review, fixes.

## Risks

- **Readability at top speed:** a 3-second age. Mitigation: the illustrative linger, and a check by eye from frame sequences.
- **Sim tick budget:** the ash solve runs every tick on the coarse grid (about 41,000 cells). Budget: under 2 ms.
- **Frame rate:** a fifth texture upload and the plume columns. Budget: the 1% low stays above 60 fps with a margin.
- **Balance:** true overlapping changes the tail of overlapping ages. The sprint 3 fate tests (two recover, four boil) must still pass.
