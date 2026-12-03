# Roadmap

The long-term path from an empty skeleton to a finished Societas, ordered by a loose sense of priority. There are no deadlines, and each milestone's scope will sharpen as the one before it lands. Completed milestones are removed from this file. Design reasoning lives in [docs/design-notes.md](docs/design-notes.md).

## 1. First playable slice: a planet you can shape

The first proof that the core idea works, before life enters the picture.

- A 3D globe you can spin and zoom, with pause and variable time speed.
- Sandbox controls for the habitable-zone position (Mercury-equivalent to Saturn-equivalent, which sets year length), orbital distance within the zone, axial tilt, day length (6 hours to tidally locked), orbital eccentricity, oceans and planet size (Mars-sized to 2.5x Earth), with Earth-sized the tuned size.
- An atmosphere of carbon dioxide, oxygen and nitrogen, derived from planet size and sun distance, with geology and life joining it in later milestones. Methane may be added later.
- Seasons, and a permanent day side and night side on tidally locked planets.
- Direct terrain editing: raise mountains and carve ocean basins with brushes.
- Three ways to start a planet: from a seed, from a hand-authored template, or from a blank slate.
- A stable 60 fps minimum on the author's hardware while the simulation runs.
- A rules-based climate model (elevation, latitude and poles, albedo, wind and ocean currents) whose zones visibly respond as you change the planet.
- Rain shadows, wet and dry latitude bands, and warm and cold coastal currents that players can discover and explain.
- A title screen with New game, Load game and Options, and save and load of a planet.

## 2. Living planet: tectonics, biomes and the layered simulation

- Layers that feed each other (tectonics, land, winds and currents, climate, biomes), each ticking at its own pace.
- Moving continents over geological time, with powers that grow harder as time slows.
- Biomes derived from climate.
- Atlas-style data overlays for climate, tectonics and biomes.
- Continent-scale zoom with the globe flattening out for detail.
- Performance budget for a planet-scale simulation, with measurements to hold it to.

## 3. First life and the opening chapters

- Odds of life forming, shown live as the player tunes the planet.
- Multicellular life and evolution responding to climate stability.
- Fast-forward to the next milestone or event (first cells, a mass extinction).
- A hook, not a chore: the early eons must be engaging for a new player and skippable for a veteran.
- Chapter select as drop-in points on the one continuous timeline.

## 4. Early intelligence

- Climate stability pressures that decide whether a thinking species emerges.
- Regional powers: a river's course, a single volcano, regional climate.
- Region-scale zoom and the regional climate tools that go with it.
- Subtle early warning signs and the first readable clues of trouble.

## 5. Society and civilization

- A model of what a people is made of, and how a society changes over time.
- Geography shaping agriculture, resources, trade routes, culture and ideology, with no placed ideologies.
- Civilization-era powers that all work through the physical world: revealing resources, opening floodplains and routes, disease, and climate events.
- City-scale zoom.
- Societies that keep advancing toward their own version of modernity.

## 6. Detective play: chronicles, crises and mastery

- Living chronicles: people's voices, read region by region, hinting at the next nudge, including misleading ones.
- Crises that reward early attention, such as a volcano that grew from an early decision.
- Warning signs that start subtle and become easier to read as tools improve.
- Detectors that automate what the player has mastered by hand, such as an earthquake detector.

## 7. Scoring, rewards and consequences

- The shared scoreboard: population, prosperity of the poorest, and happiness, including how they apply before a society exists.
- Rare, earned rewards that bend the geography pillar, such as dropping a genius into a society.
- Consequences that come due for neglected or mistaken geography.
- Balancing rewards and consequences across a full playthrough.

## 8. Presentation and feel

- The stylized, painterly world (about 80%) with data-forward overlays (about 20%).
- Camera and controls in the RTS tradition, with hotkeys and mouse.
- Audio and music across the chapters.
- A decision on whether a block-by-block zoom level is worth its cost, or whether the chronicles already cover it.
- HDR and 10-bit colour output on displays that support them, if the engine allows it.
- Accessibility and options.

## 9. Ending and endgame

- A modern society that becomes multiplanetary, triggering the credits.
- Sandbox mode after the credits.

## 10. Release and distribution

- Windows packaging as a single executable with the simulation library beside it.
- Releases and in-game update checks through GitHub Releases.
- Playtesting with players other than the author, and a balance pass from what it shows.
- Code signing, if a wider audience makes the SmartScreen warning a problem.

## Beyond 1.0

- **Solar-system expansion:** other planets and moons that shape how easily a society advances, extending the geography god's influence past the cradle.
- More than one dominant species on a planet, if the design question resolves that way.

## Ongoing practices

- Every new power or feature is tested against the geography pillar: it must change the world, never place the actors.
- The simulation core stays independent of Godot and covered by native tests.
- Open design questions are tracked in the design notes and resolved as the milestones that need them approach.
