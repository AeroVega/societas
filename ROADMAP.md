# Roadmap

The long-term path from an empty skeleton to a finished Societas, ordered by a loose sense of priority. There are no deadlines, and each milestone's scope will sharpen as the one before it lands. Completed milestones are removed from this file; what is already built is in the sprint reports, listed in [docs/README.md](docs/README.md). Design reasoning lives in [docs/design-notes.md](docs/design-notes.md), and each sprint's prompt lives in [docs/sprints/](docs/sprints/).

## 1. First playable slice: a planet you can shape

The first proof that the core idea works, before life enters the picture. Sprints 1 and 2 built it, and Connie played it on Dec 3, 2026. That playtest set the direction for sprint 3: the planet should feel alive, and the player's hand should feel bigger.

**In progress in sprint 3** ([prompt](docs/sprints/03-the-planet-comes-alive.md); the living planet comes first, with the mini-map panel alongside):

- A planet that feels alive: a visible sun and a moving day-night line, clouds on the real winds, ocean currents, and seasons you can watch.
- The mini-map panel: a column of flat maps, one per layer, each shown or hidden, with one hotkey to hide the panel.
- Losing by runaway: a Venus or a Mars past a point of no return, with warning signs first, an automatic save at the first warning, and a revert to the last safe point.
- A bigger hand: tools sized for the era, planet-scale acts, showing the ripple of each change, and local cradles that count.
- Acts instead of sliders: water arrives by comets and volcanoes and leaves by ice caps, the rock at plate edges, or escape to space.
- The moon-forming impact: the player designs the moon, and the game works out and plays the impact.

Still open from sprint 2:

- The author's review of the templates, the preset values and their difficulty labels, the logged distortions, True colour's tones, the habitability bar, and the climate tuning against play (the review list in the [sprint 2 report](docs/sprints/02-planet-you-can-shape/REPORT.md)). The playtest already answered part of it: once hard planets can be lost (sprint 3), presets no longer have to be safe.

## 2. Living planet: tectonics, biomes and the layered simulation

Climate, potential biomes, the atmosphere's carbonate-silicate thermostat and their data overlays are built (sprints 1 and 2). Still to come:

- Tectonics feeding the land, so the layers feed each other from the bottom (tectonics, land, winds and currents, climate, biomes), each ticking at its own pace.
- Moving continents over geological time, with powers that grow harder as time slows.
- A tectonics overlay beside the climate and biome overlays.
- Continent-scale zoom with the globe flattening out for detail.
- Holding the performance budget (60 fps, a 30 Hz tick inside 33 ms, measured by the benchmark) as the simulation grows.

## 3. First life and the opening chapters

The live odds of first life and the moment it appears are built (sprint 2, [FIRST-LIFE.md](docs/sprints/02-planet-you-can-shape/FIRST-LIFE.md)). Still to come:

- Tuning the first-life odds from play, and deciding what first cells lead to (open questions in [design notes](docs/design-notes.md)).
- Planetary settings that lock in when first life appears, ending the early eon's design phase (which ones is an open question).
- Multicellular life and evolution responding to climate stability.
- Fast-forward to the next milestone or event (first cells, a mass extinction).
- A hook, not a chore: the early eons must be engaging for a new player and skippable for a veteran.
- Parked hook ideas, to revisit as the narrative and mechanics take shape: **planting the story** (early shaping seeds hot spots, plate boundaries, basins and ore that come due later) and **eon-scale crises** (a runaway ice age or greenhouse rescued by moving a continent or opening a volcano).
- Chapter select as drop-in points on the one continuous timeline.

## 4. Early intelligence

- Climate stability pressures that decide whether a thinking species emerges.
- Regional powers: a river's course, a single volcano, regional climate.
- Region-scale zoom and the regional climate tools that go with it.
- Subtle early warning signs and the first readable clues of trouble.

## 5. Society and civilization

- A model of what a people is made of, and how a society changes over time.
- Geography shaping agriculture, resources, trade routes, culture and ideology, with no placed ideologies.
- The invisible god: the player's acts leave fingerprints on culture, so a flood can become a sacred myth, but nobody learns the god exists or worships it.
- Civilization-era powers that all work through the physical world: revealing resources, opening floodplains and routes, disease, and climate events.
- City-scale zoom.
- Societies that keep advancing toward their own version of modernity.

## 6. Detective play: chronicles, crises and mastery

- Living chronicles: people's voices, read region by region, hinting at the next nudge, including misleading ones.
- Crises that reward early attention, such as a volcano that grew from an early decision.
- Warning signs that start subtle and become easier to read as tools improve.
- Detectors that automate what the player has mastered by hand, such as an earthquake detector.

## 7. Scoring, rewards and consequences

- The shared scoreboard: population, prosperity of the poorest, and happiness, live from the barren rock. Before a society exists, the same three dials read for the era (how much of the planet can support life, how livable the harshest regions are, climate stability), each with a line saying what it measures right now.
- Rare, earned rewards that bend the geography pillar, such as dropping a genius into a society.
- Consequences that come due for neglected or mistaken geography.
- Balancing rewards and consequences across a full playthrough.

## 8. Presentation and feel

- The stylized, painterly world (about 80%) with data-forward overlays (about 20%).
- Camera and controls in the RTS tradition, with hotkeys and mouse.
- Audio and music across the chapters.
- Parked: a decision on whether a block-by-block zoom level is worth its cost, or whether the chronicles already cover it.
- HDR and 10-bit colour output on displays that support them, if the engine allows it.
- Accessibility and options.

## 9. Ending and endgame

- A modern society that becomes multiplanetary, triggering the credits.
- Sandbox mode after the credits.

## 10. Release and distribution

- Windows packaging as a single executable with the simulation library beside it.
- Releases and in-game update checks through GitHub Releases.
- Playtesting with players other than the author, and a balance pass from what it shows.
- Parked: code signing, if a wider audience makes the SmartScreen warning a problem. Connie accepts the warning for now.

## Beyond 1.0

- **Solar-system expansion (parked until the base game is built):** other planets and moons that shape how easily a society advances, extending the geography god's influence past the cradle.
- More than one dominant species on a planet, if the design question resolves that way.

## Ongoing practices

- Every new power or feature is tested against the geography pillar: it must change the world, never place the actors.
- Facts first, then distort: every system starts from the real science, and each deliberate departure from it is logged with the real value and the reason.
- The simulation core stays independent of Godot and covered by native tests.
- Backwards compatibility is not a priority while the game iterates: breaking changes to saves, settings and interfaces are fine, and old versions don't need to keep working.
- Open design questions are tracked in the design notes and resolved as the milestones that need them approach.
