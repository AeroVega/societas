# Roadmap

The long-term path from an empty skeleton to a finished Societas, ordered by a loose sense of priority. There are no deadlines, and each milestone's scope will sharpen as the one before it lands. Completed milestones are removed from this file; what is already built is in the sprint reports, listed in [docs/README.md](docs/README.md). The current sprint status and handoff are in [docs/sprints/README.md](docs/sprints/README.md). Design reasoning lives in [docs/design-notes.md](docs/design-notes.md), and each sprint's prompt lives in [docs/sprints/](docs/sprints/).

## 1. First playable slice: a planet you can shape

The first proof that the core idea works, before life enters the picture. Sprints 1 and 2 built it, Connie played it on Dec 3, 2026, and sprint 3 answered that playtest: a planet that feels alive, the mini-map column, runaway Venus and Mars with a last safe point, a bigger hand, acts instead of the ocean slider, and the moon-forming impact ([report](docs/sprints/03-living-planet/REPORT.md)). Connie played the sprint 3 build on Dec 4, 2026: the planet still felt static, because a volcanic age showed nothing on the planet itself. Sprint 4 answered that playtest: eruptions, ash, haze, steam and comets on the planet itself, a sky that follows the air, clouds in the storm tracks, an ocean currents layer, toggles for the sun, the moon and the clouds, and Connie's brush mode ([PR #9](https://github.com/AeroVega/societas/pull/9)). What remains:

- Connie's playtest of the sprint 4 build, and review of its decisions and distortions: the illustrative pace for events, whether ash and haze should cool the climate, the columns' drawn height, steam's onset and the brush mapping (review list in the [Sprint 4 report](https://github.com/AeroVega/societas/pull/9)).
- The author's review of sprint 3's decisions and distortions: the illustrative day and year, the runaway thresholds and stages, the acts' sizes, the best-bay weight, and whether new planets should start with a moon (the review list in the [sprint 3 report](docs/sprints/03-living-planet/REPORT.md)).
- The author's review of the templates, the preset values and their difficulty labels, the logged distortions, True colour's tones, the habitability bar, and the climate tuning against play (the review list in the [sprint 2 report](docs/sprints/02-planet-you-can-shape/REPORT.md)). Now that planets can be lost, presets no longer have to be safe; sprint 3 left every preset combination starting calm.

## 2. Living planet: tectonics, biomes and the layered simulation

Climate, potential biomes, the atmosphere's carbonate-silicate thermostat and their data overlays are built (sprints 1 and 2). Still to come:

- Tectonics feeding the land, so the layers feed each other from the bottom (tectonics, land, winds and currents, climate, biomes), each ticking at its own pace.
- Moving continents over geological time, with powers that grow harder as time slows.
- A tectonics overlay beside the climate and biome overlays. The mini-map column (sprint 3) shows every climate layer at once; tectonics has none yet.
- Clouds, volcanic ash and haze that feed back on the climate: so far they are pictures of the air; Sprint 4 put clouds in the storm tracks, cold-sea decks and clear deserts.
- Continent-scale zoom with the globe flattening out for detail.
- Holding the performance budget (60 fps, a 30 Hz tick inside 33 ms, measured by the benchmark) as the simulation grows.

## 3. First life and the opening chapters

Societas has two parts. Part 1 is open-ended worldbuilding; Part 2, the main game, begins when the first tool-using intelligent species appears. Players may shape a world for an extended session (around one or two hours), start from a preset or seed to reach the game sooner, and choose when to commit. At commitment, the planet's defining large-scale conditions lock, including geography, orbit, spin, star, moon, total water and atmospheric composition. The live odds of first life and the moment it appears are built (sprint 2, [FIRST-LIFE.md](docs/sprints/02-planet-you-can-shape/FIRST-LIFE.md)). Still to come:

- Update the design notes to replace the earlier first-life lock point with the player's worldbuilding commitment; make the complete lock list explicit.
- A cinematic, causally connected eon movie: sweeping orbital views and close milestone shots show the planet transform over deep time, with pause, continue, skip and replay controls.
- A detailed, three-dimensional regional camera arrival at the first tool-using species. Let the player name it and explain how the planet's history shaped its starting circumstances.
- Tuning first-life odds from play, and deciding how early life leads to tool-using intelligence (open questions in [design notes](docs/design-notes.md)).
- The [Sprint 5 draft](docs/sprints/05-next-sprint-DRAFT.md) prototypes this transition and the first playable handoff; it is not the full evolution or civilization simulation.
- Multicellular life and evolution responding to climate stability.
- Later-era fast-forward to the next milestone or event (first cells, a mass extinction).
- Parked hook ideas, to revisit as the narrative and mechanics take shape: **planting the story** (early shaping seeds hot spots, plate boundaries, basins and ore that come due later) and **eon-scale crises** (a runaway ice age or greenhouse rescued by moving a continent or opening a volcano).
- Balance the acts and the runaways from play: how hard a planet must be pushed before it tips, and how a hard preset should feel.
- The moon's longer reach: its slow lengthening of the day, and a moonless tilt that wanders as chaotically as Mars's.
- Chapter select as drop-in points on the one continuous timeline.

## 4. Early intelligence

- A detailed, oblique 3D landscape view at the species' starting region, with readable relief, forests, wetlands, grasslands, deserts, beaches, ocean waves and early shelters.
- Explainable world-history and geography pressures that shape where the species appears and what advantages or hardships it inherits.
- A visible toolbelt of local interventions. The player may observe without acting or spend mana to influence weather and terrain; interventions change the world and indirectly shape society rather than directly placing or controlling actors.
- Mana costs for actions and rewards for meaningful societal history and change. Do not make one definition of social improvement the only way to earn mana.
- Regional powers such as rainstorms, severe winter storms that can encourage migration, volcanic activity, raising mountains, and lowering terrain to open passes or redirect rivers. Show likely cost, reach and duration before commitment.
- Regional simulation and readable feedback so players can understand how an intervention affected people and place.

## 5. Society and civilization

- A model of what a people is made of, and how a society changes over time.
- Geography shaping agriculture, resources, trade routes, culture and ideology, with no placed ideologies.
- The invisible god: the player's acts leave fingerprints on culture, so a flood can become a sacred myth, but nobody learns the god exists or worships it.
- Expand the mana-powered toolbelt with civilization-era powers that work through the physical world: revealing resources, opening floodplains and routes, disease and weather events.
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
- The eon movie is a flagship cinematic experience: hide data overlays during authored camera flights, use detailed close-ups and sweeping planet views, and preserve a history timeline the player can revisit. See the visual reference and scope in the [Sprint 5 draft](docs/sprints/05-next-sprint-DRAFT.md).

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
