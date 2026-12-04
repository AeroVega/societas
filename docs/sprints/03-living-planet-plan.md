# Sprint 3 plan: a living planet

This is the working plan for sprint 3, taken from "Sprint 3 direction" in [design-notes.md](../design-notes.md) (Dec 3, 2026, after the sprint 2 playtest; moved on Dec 4, 2026, word for word, to [03-living-planet.md](03-living-planet.md)). The playtest found that the data was hard to see all at once, the planet felt static, and the player's influence felt small. The sprint's priority is the planet feeling alive. The scope note puts the living planet first, with the mini-map panel alongside. The author also asked for the menus, buttons, sliders and dropdowns to be animated.

The choices below are **Proposed**: follow them unless a concrete problem turns up, and log any deviation in the decision log of `docs/technical-design.md`.

## The outcome

When the sprint is done, Connie can:

1. See a **sun** beside the planet and the **day-night line** sweeping across the globe at every speed, including the geological ones.
2. See **clouds** drift along the real winds, so the trade winds and the storm tracks show; **ocean currents** shimmer along their real paths, with warm water poleward and cold water equatorward; **snow and sea ice** advance and retreat with the seasons.
3. Open a **column of mini maps** on the right: one flat map per layer, each shown or hidden by the player, the whole column hidden with one key. Clicking a map puts its layer on the globe, and hovering anywhere drops a matching marker on every map.
4. Use menus, buttons, sliders and dropdowns that **answer with motion**: a press, a hover, an opening panel or a moving slider each show what changed, and an Options switch reduces the motion.
5. Push a hard planet toward a **runaway**, a Venus (the oceans boil off) or a Mars (the planet freezes and its air thins), and see the **warning signs** build first. The game autosaves when the first sign appears, and **Revert to last safe point** goes back there.
6. Change the oceans through **acts, not a slider**: an icy comet adds water, a volcanic age outgasses carbon dioxide and water, and the sea level answers. Cold planets lock water in ice and a hot sky leaks it to space.
7. Use a **bigger hand**: brushes sized for geological time, and after each change a **ripple** that says what it caused (the odds of life, the temperature, the sea).
8. In the very early game, **design a moon** and watch the impact that would make it. The moon raises tides, which make tidal pools for first life, and steadies the tilt.

## Phases

Each phase ends with the native tests and the smoke test passing, a commit and a push. The scope note's order is followed: if time runs short, cut from the bottom.

| Phase | What | Status |
| --- | --- | --- |
| 1 | Living planet: sun, day-night sweep at every speed, clouds on the winds, ocean currents, watchable seasons | Done |
| 2 | Mini-map panel: one flat map per layer, show and hide, Tab hides all, click and hover | Done |
| 3 | Interface motion: menus, buttons, sliders, dropdowns; reduced-motion option | Done |
| 4 | Losing: runaway Venus and Mars, warning signs, autosave at the first sign, revert | Done |
| 5 | Acts instead of sliders: water inventory, comets, volcanic ages, water lost and locked | Done |
| 6 | A bigger hand: era-sized brushes, the drag brush, the ripple after each change, the best bay | Done |
| 7 | The moon-forming impact: design the moon, see the impact, tides and a steady tilt | Done |
| 8 | Docs, review and report | Done |

## Key technical choices

### Phase 1: a living planet

Everything on screen still comes from the simulation (art direction decisions). The core adds three display fields to the snapshot in a fourth half-float texture (D), all derived from state the climate already has, so saves don't change:

- **Cloud cover** (0 to 1) per cell, from the rain rate, rising or sinking air, and how close the air is to saturation. The cloud shell draws noise advected along the wind field, so the shapes drift with the trade winds and the westerlies.
- **Surface ocean current** (m/s, east and north) per sea cell: the wind's drift turned by the planet's spin (Ekman, to the right in the north), plus the boundary currents the climate already uses for heat, which run poleward where they carry warm water. Flow into a coast is removed. The view draws slow streaks along it and tints warm (poleward) and cold (equatorward) water.
- **Seasonal ice range**: half the difference between the year's most and least ice and snow cover, from the seasonal temperature swing the annual climate already estimates. In annual mode the view sweeps the cover between them over an illustrative year, so seasons show at geological speeds. In seasonal mode the range is zero and the real ice moves.

View-side, with no simulation logic:

- **The sun** is drawn as a bright disc with a glow, far out along the sun direction.
- **An illustrative day and year.** When the real day turns faster than the eye can follow, the view sweeps the day-night line at one turn per 20 seconds and the seasons at one year per 60 seconds, with the sun's declination following the illustrative year. The time bar says so. This is a logged distortion: the real day at 1 million years per second would be a blur.
- **Clouds** are a shell slightly above the surface, built from the smooth globe mesh, lit by the sun so their night side darkens. They show in True colour and fade in the data overlays.

Tests: currents on sea only, never into a coast, poleward where the climate's current is warm and equatorward where it is cold; none on a tidally locked planet. Cloud cover in 0 to 1, higher in the rainiest tenth of cells than in the driest. The ice range is zero in seasonal mode, positive somewhere at high latitudes in annual mode, and keeps the cover within 0 to 1.

### Phase 2: mini-map panel

- The core builds an **equirectangular lookup** once per grid: for each map pixel, the three cells of the smooth globe's triangle that contains it and their barycentric weights, packed in two float textures. A canvas shader reads the same data textures as the globe and colours each pixel with the shared `overlay_colour`, so the maps and the globe can never disagree.
- One map per overlay, in a column on the right. Each has a show/hide toggle in a small list at the column's head; **Tab** hides the whole column. Choices persist in the settings.
- **Click** a map to put that layer on the globe. **Hover** on the globe or on any map puts a marker at that place on every map, and on the globe while the pointer is over a map.
- The wind map draws drifting streaks along the wind, as the globe's clouds do.

### Phase 3: interface motion

Godot UI, not the web, so the motion is built with tweens in one place (`scripts/ui/motion.gd`), applied to every themed screen.

- **Motion thesis.** The interface is an instrument panel around a living planet. Motion says that a control has registered an input and shows where a panel came from; the planet carries the expression, the panel stays quiet.
- **Feedback** (100 to 150 ms): buttons ease their background and a short press dip; sliders ease the grabber toward the clicked value, and value labels count to the new number.
- **State** (150 to 250 ms): toggles and checkboxes cross-fade; overlay and mini-map selection slide a highlight.
- **Overlays** (200 to 300 ms in, faster out): the pause menu, panels, help, inspector and dropdown popups fade and slide a few pixels from their anchor.
- **Reduce motion** option: spatial movement off, fades shortened; feedback stays.

### Phase 4: losing

- Two tipping points beyond the thermostat, in the core:
  - **Runaway greenhouse (Venus):** above a threshold of absorbed sunlight and sea-surface temperature, water vapour feeds back faster than the planet can radiate. The oceans steam, then boil off, and the water leaks to space.
  - **Runaway glaciation and collapse (Mars):** when ice covers nearly all the ocean and the air cools past the point where carbon dioxide can stay up, the air freezes out and thins, and the thermostat can no longer pull back.
- A **danger level** per runaway in the snapshot (0 to 1) with named stages: calm, a first sign, a warning, an alarm, past the point of no return. The HUD shows a dial with a red zone. Each stage gets a flash; the alarm gets a banner.
- **Autosave at the first sign** to a dedicated "Last safe point" slot; **Revert to last safe point** in the pause menu and on the alarm banner. A planet past the point of no return ends the game with a screen that offers the revert.
- Presets no longer have to be safe. The habitability sweep keeps its gentle presets and now records which hard combinations drift into danger.

### Phase 5: acts instead of sliders

- A **water inventory** in the core (ocean depth, ice locked on land, water in the air and in the rock), with the ocean level solved from it, replacing the ocean-level slider in play (developer mode keeps it).
- **Acts:** an icy comet (water in, a crater, a short warm pulse), a volcanic age (carbon dioxide and water vapour for a stretch of time). Losses: ice caps lock water on cold planets, plate edges draw water into the rock slowly, and a hot sky leaks it to space (phase 4's runaway).

### Phase 6: a bigger hand

- **Brushes sized for the era:** at geological speeds the brush range grows to continent size and the strength to kilometres, and a "lift a range" stroke raises a long ridge.
- **The ripple:** after each change, a short readout of what moved (the odds of life, the mean temperature, the sea level, the cradle coast), with the cells that changed most flashed on the globe.

### Phase 7: the moon-forming impact

- A moon in the core: mass and distance, set by an impact in the barren-rock era only. The impact sets the spin and the tilt, replacing their sliders in play.
- **Design the moon** in a small panel (size and distance); the game works out the impactor (size, speed, angle) and plays the impact as an animation.
- **Effects:** tides scale with the moon's mass over distance cubed and widen the tidal pools that count toward cradle coasts; a large moon steadies the tilt.
