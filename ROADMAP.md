# Roadmap

The long-term path from an empty skeleton to a finished Societas, ordered by a loose sense of priority. There are no deadlines, and each milestone's scope will sharpen as the one before it lands. Completed milestones are removed from this file. Design reasoning lives in [docs/design-notes.md](docs/design-notes.md).

## 1. First playable slice: a planet you can shape

The first proof that the core idea works, before life enters the picture. Sprint 2 built the rest of it; what remains is review and play.

- The author's review of the first templates, the preset values and their difficulty labels, the logged distortions, True colour's tones, and the climate tuning against play (see the review list in the [sprint 2 report](docs/sprints/02-planet-you-can-shape/REPORT.md)).
- A playtest of the whole flow by the author: title screen, New game, geological time, sculpting with undo, saves and options.

## 2. Living planet: tectonics, biomes and the layered simulation

- Layers that feed each other (tectonics, land, winds and currents, climate, biomes), each ticking at its own pace.
- Moving continents over geological time, with powers that grow harder as time slows.
- Biomes derived from climate.
- Atlas-style data overlays for climate, tectonics and biomes. The mini-map column (sprint 3) shows every climate layer at once; tectonics has none yet.
- Clouds that feed back on the climate: so far they are a picture of where the air is wet and rising.
- Continent-scale zoom with the globe flattening out for detail.
- Performance budget for a planet-scale simulation, with measurements to hold it to.

## 3. First life and the opening chapters

- Tuning the first-life odds from play, and deciding what first cells lead to (open questions in [design notes](docs/design-notes.md)).
- Multicellular life and evolution responding to climate stability.
- Fast-forward to the next milestone or event (first cells, a mass extinction).
- A hook, not a chore: the early eons must be engaging for a new player and skippable for a veteran.
- Balance the acts and the runaways from play: how hard a planet must be pushed before it tips, and how a hard preset should feel.
- The moon's longer reach: its slow lengthening of the day, and a moonless tilt that wanders as chaotically as Mars's.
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
- Facts first, then distort: every system starts from the real science, and each deliberate departure from it is logged with the real value and the reason.
- The simulation core stays independent of Godot and covered by native tests.
- Open design questions are tracked in the design notes and resolved as the milestones that need them approach.
