# Sprint 3: a living planet

This is the direction the sprint 3 run was started on. Connie set it on Dec 3, 2026, after playing the sprint 2 build, and it was first written at the end of [design-notes.md](../design-notes.md). On Dec 4 it moved here, word for word, so each sprint's prompt lives in its own file. The design decisions in it are also in the design notes, under "A planet that feels alive", "The data panel: mini maps", "Losing: runaway Venus and Mars", "Shaping the young planet" and "Timeline and chapters".

The run's working plan is [03-living-planet-plan.md](03-living-planet-plan.md) and its report is [03-living-planet/REPORT.md](03-living-planet/REPORT.md).

Connie played the sprint 2 build for about an hour. What came out of it: the data was hard to see all at once, the planet felt static (no visible wind, no sun, no movement), and the player's influence felt small. Priority for sprint 3: the planet feeling alive.

## 1. A living planet (top priority)

- A visible sun, with the day-night line sweeping across the globe.
- Clouds and weather drifting along the real wind patterns, so trade winds and storm tracks can be seen.
- Ocean currents as slow, shimmering flows, with warm and cold water showing in the colour.
- Seasons you can watch, with snow and ice advancing and retreating.

## 2. Mini-map panel

- A column of small flat maps on the right side of the screen, each a rectangular projection of the whole planet showing one layer (distortion at the poles is fine). The globe stays the central view.
- Every layer gets one: temperature, rainfall, wind, ice, biomes, first-life cradles and the rest.
- The player shows or hides each mini map, choosing between a screen crowded with data or a clean one to just watch. One hotkey hides the whole panel.
- Suggested: click a mini map to put that layer on the globe; hovering anywhere drops a matching marker on every map.

## 3. Losing: runaway Venus and Mars

- Hard planets can die without the player stepping in. A losing condition is motivation to pay attention.
- Losing is a runaway past a point of no return: a Venus (heat traps water vapour, the oceans boil off and leak to space) or a Mars (ice reflects sunlight, the planet freezes and its air thins).
- The current climate thermostat always pulls the planet back to safety, so real tipping points are needed beyond it.
- Warning signs build first, subtle at the start (steaming oceans, creeping ice, a dial edging to its red zone, then an alarm), so the player can act.
- Not hardcore: the player can load an earlier save. The game saves automatically when the first warning sign appears, so there is always a "revert to last safe point" and the player doesn't have to guess where things went wrong.
- Presets no longer have to be safe: hard presets may produce planets that need saving.

## 4. A bigger hand

In play, changes with the mouse and brushes "felt small. It really did feel small." All four of these:

- Tools sized for the era: at geological speed, drag whole continents, raise mountain ranges, open seas.
- Planet-scale acts, like a volcanic age that pumps out carbon dioxide or a comet that delivers water.
- Show the ripple: after each change, flash what it caused (a new rain shadow, a shifted current, the odds of life jumping).
- Local wins count: life needs only one good cradle, so one perfect warm bay matters as much as miles of average coast.

## 5. Acts instead of sliders

- The ocean-level slider is too direct. Water changes through events in the world, which makes terraforming fun and story building rather than knobs, sliders and menus.
- Adding water: icy comets; volcanoes outgassing water vapour over millions of years.
- Removing water: cooling the planet to lock water in ice caps, water drawn into the rock at plate edges, or a hot sky leaking it to space (the riskiest, and how Venus and Mars lost theirs).

## 6. The moon-forming impact

- In the very early game, the player can choose to cause a giant impact that makes a moon.
- The player designs the moon they want (its configuration), and the game works out the impact that would make it (body size, speed, angle), then plays it out as an animation so the player sees what must have happened.
- The impact also sets the planet's spin and tilt, so it can replace the orbit and spin sliders.
- A moon matters: big tides make tidal pools (a strong candidate for first-life cradles), it holds the tilt steady (without one the tilt and climate can swing wildly), and its pull slowly lengthens the day.

## The early game's shape

The early eon is a design phase: the player crafts the planet exactly as they want it. When first life appears, many of the planetary settings lock in as the game moves into the next chapter.

## Scope note

This is a lot for one sprint. The living planet comes first, with the mini-map panel alongside.
