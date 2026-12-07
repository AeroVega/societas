# Roadmap

The long-term path from an empty skeleton to a finished Societas, ordered by a loose sense of priority. There are no deadlines, and each milestone's scope will sharpen as the one before it lands. Completed milestones are removed from this file; what is already built is in the sprint reports, listed in [docs/README.md](docs/README.md). Design reasoning lives in [docs/design-notes.md](docs/design-notes.md), and each sprint's prompt lives in [docs/sprints/](docs/sprints/).

## 1. First playable slice: a planet you can shape

The first proof that the core idea works, before life enters the picture. Sprints 1 and 2 built it, Connie played it on Dec 3, 2026, and sprint 3 answered that playtest: a planet that feels alive, the mini-map column, runaway Venus and Mars with a last safe point, a bigger hand, acts instead of the ocean slider, and the moon-forming impact ([report](docs/sprints/03-living-planet/REPORT.md)). Connie played the sprint 3 build on Dec 4, 2026: the planet still felt static, because a volcanic age showed nothing on the planet itself. Sprint 4 answered that playtest: eruptions, ash, haze, steam and comets on the planet itself, a sky that follows the air, clouds in the storm tracks, an ocean currents layer, toggles for the sun, the moon and the clouds, and Connie's brush mode ([report](docs/sprints/04-visible-planet/REPORT.md)). What remains:

- Connie's playtest of the sprint 4 build, and the review of its decisions and distortions: the illustrative pace for events, whether ash and haze should cool the climate, the columns' drawn height, steam's onset, the brush mapping (the review list in the [sprint 4 report](docs/sprints/04-visible-planet/REPORT.md)).
- The author's review of sprint 3's decisions and distortions: the illustrative day and year, the runaway thresholds and stages, the acts' sizes, the best-bay weight, and whether new planets should start with a moon (the review list in the [sprint 3 report](docs/sprints/03-living-planet/REPORT.md)).
- The author's review of the templates, the preset values and their difficulty labels, the logged distortions, True colour's tones, the habitability bar, and the climate tuning against play (the review list in the [sprint 2 report](docs/sprints/02-planet-you-can-shape/REPORT.md)). Now that planets can be lost, presets no longer have to be safe; sprint 3 left every preset combination starting calm.

## 2. Living planet: tectonics, biomes and the layered simulation

Climate, potential biomes, the atmosphere's carbonate-silicate thermostat and their data overlays are built (sprints 1 and 2). Still to come:

- Tectonics feeding the land, so the layers feed each other from the bottom (tectonics, land, winds and currents, climate, biomes), each ticking at its own pace.
- Moving continents over geological time, with powers that grow harder as time slows.
- A tectonics overlay beside the climate and biome overlays. The mini-map column (sprint 3) shows every climate layer at once; tectonics has none yet.
- Clouds, and volcanic ash and haze, that feed back on the climate: so far they are pictures of the air (sprint 4 placed the clouds where real clouds sit).
- Continent-scale zoom with the globe flattening out for detail.
- Holding the performance budget (60 fps, a 30 Hz tick inside 33 ms, measured by the benchmark) as the simulation grows.

## 3. First life and the opening chapters

The live odds of first life and the moment it appears are built (sprint 2, [FIRST-LIFE.md](docs/sprints/02-planet-you-can-shape/FIRST-LIFE.md)). Sprint 5 prototyped the two-part structure ([report](docs/sprints/05-worldbuilding-to-intelligent-life/REPORT.md)): the commit that locks the planet, the eon film from first life to the first tool users, and a first slice of Part 2. Still to come:

- Playtest the two-part split with players who haven't read the design notes: do they understand what locks, what the film shows, why the species appears where it does, and do they want to continue? And Connie's review of the sprint 5 decisions (the list in its report).
- Tuning the first-life odds from play, and deciding what first cells lead to (open questions in [design notes](docs/design-notes.md)).
- More milestones in the eon film once the simulation can show their causes: complex life, a mass extinction, an ice age. A climate that changes across the eons, not only the air.
- Multicellular life and evolution responding to climate stability.
- A hook, not a chore: the early eons must be engaging for a new player and skippable for a veteran.
- Parked hook ideas, to revisit as the narrative and mechanics take shape: **planting the story** (early shaping seeds hot spots, plate boundaries, basins and ore that come due later) and **eon-scale crises** (a runaway ice age or greenhouse rescued by moving a continent or opening a volcano).
- Balance the acts and the runaways from play: how hard a planet must be pushed before it tips, and how a hard preset should feel.
- The moon's longer reach: its slow lengthening of the day, and a moonless tilt that wanders as chaotically as Mars's.
- Chapter select as drop-in points on the one continuous timeline.

## 4. Early intelligence

Sprint 5 built a first slice (the species, its homeland, paid rain, the first harvest), sprint 6 the first society loop ([report](docs/sprints/06-first-society-loop/REPORT.md)): a people of groups that forage, farm, grow, crowd, go hungry and move; rivers; weather that varies; problems warned of before they land; rain and clear skies with previews; event-aware time; a record of cause and consequence; mana from history; the people's scoreboard. Sprint 7 ([report](docs/sprints/07-peoples-apart/REPORT.md)) split the species into peoples set apart by geography, with ways of life from their land, contact (trade in food and salt, raids), the first chronicles, moving a river and the first myths. Still to come:

- Playtest the loop with players who haven't read the design notes, and Connie's review of the sprint 6 decisions (the list in its report): is it a game, a waiting room, or a stream of interruptions?
- The middle stretch: once the first villages are settled, the people grow for centuries without trouble before their land fills. Frontier troubles, or faster filling, might give that stretch its own decisions.
- Terrain that reads better close up: sprint 10 added relief shading, contour lines, cover patterns, fields and herds ([report](docs/sprints/10-a-bigger-hand/REPORT.md)); rivers are still drawn over the land rather than carved into it, and nobody has yet said whether the land reads.
- The local toolbelt (sprint 10: the land brush and salt laid bare): playtest whether players use a pass or raised ground and read what people made of it. On the default world nothing within the brush's reach blocks a crossing; a world with a narrow range between peoples would test the pass. Keep continent-scale shaping in Part 1. Regional climate and a single volcano remain future ideas.
- Playtest the peoples (sprint 7) with players who haven't read the design notes: do they read why peoples differ, predict a raid, answer it through geography, and want to see what comes next? And Connie's review of the sprint 7 decisions (the list in its report).
- Climate stability pressures that decide whether and where a thinking species emerges, beyond sprint 5's rule.
- Rethink trouble targets (owner, Dec 7): the minimum is built (one target ring at a time); the rule that draws a target back into the known land is not final, and the alternatives wait for the owner (see the Sprint 12 report).

## 5. Society and civilization

- How a society changes over time beyond food and numbers: culture, ideology, technology (sprint 6 proposes only what the first loop needs).
- Geography shaping agriculture, resources, trade routes, culture and ideology, with no placed ideologies (sprint 7: ways of life, salt and food trade, raids).
- Sprint 9 put peoples' lands, routes' traffic, a legible split and a live war on the map ([plan](docs/sprints/09-peoples-in-motion-plan.md)). Next: playtest it with players who haven't read the design notes (who lives where, why one people became two, when a war began), review its thresholds (a century apart and 50 years of a different practice; war's stake, pressure and end), and decide whether a war should reroute other peoples' trade around it.
- Deepen the economy beyond sprint 11's six goods, routes and known-port seafaring: prices or currency, the rest of the biome mapping (fruit, stone, clay, hides), timber's differences between forests, whether the player gets any lever on trade, and only then ocean exploration and discovery.
- The invisible god: the player's acts leave fingerprints on culture beyond sprint 7's one rule (stories that change where a people settles), but nobody learns the god exists or worships it.
- Civilization-era powers that all work through the physical world: revealing resources, opening floodplains and routes, disease, and climate events.
- City-scale zoom.
- Part 2 beyond one homeland disc, when play needs it: a close-up patch that follows the camera instead of one anchored on the homeland, discovered and inhabited land instead of the known-km disc, no fixed cap of 192 villages and 12 peoples, land use in separate channels so a district can show mixed production and settlement types, and a state boundary split into versioned parts fetched when they change (the [Dec 6 review](docs/reviews/2026-12-06-adversarial-review-4fe25b4.md)'s A1, A2 and A4).
- Societies that keep advancing toward their own version of modernity.

## 6. A world with memory: history that changes the planet

The Dec 5 game-direction review establishes world memory and emergent storytelling as the defining long-term experience. This is a cross-cutting direction, not a sprint-sized feature. It should guide the society, civilization, art and presentation work that follows Sprint Six.

- Consequences should accumulate into visible historical change: settlement relocation, adapted architecture, altered land use, abandoned places, ruins and reclaimed landscapes.
- Historical traces must arise from simulation events and accumulated conditions, not random decorative placement. The player should be able to trace a visible difference to a cause.
- Civilizations may rise, divide, migrate, merge, decline or disappear. Their disappearance is not automatically failure; their influence and traces may persist.
- Build biome-specific asset families with environmental, age, historical and cultural variants. Prefer reusable meshes, materials, seeded placement and overlays over unique high-cost assets for every combination.
- Make the world legible at multiple zoom levels while holding the established frame-time budget.
- Park the full Observer, Strategist and Historical presentation lenses until the map-first Part 2 experience is proven. When revisited, keep them over the same simulation and reconcile them with the cinematic-mode idea and living chronicles.
- Expand world memory beyond Sprint 8's flood, relocated villages and old site: player-caused floods, repeated events, stories that fade or change, newcomers learning from the past, and traces of drought, raids and moved rivers.

## 7. Detective play: chronicles, crises and mastery

- Living chronicles beyond sprint 7's first version: voices for later eras (traders, scholars), reading region by region as a skill that grows, and whether a wrong voice should ever be explained before its trouble ends.
- Crises that reward early attention beyond the weather (sprint 6 built them for droughts, floods, cold years and crowding), such as a volcano that grew from an early decision.
- Warning signs that become easier to read as tools improve.
- Detectors that automate what the player has mastered by hand, such as an earthquake detector.

## 8. Scoring, rewards and consequences

- The living-world scoreboard: population, prosperity of the poorest, and happiness. Keep it focused on present conditions and revisit the pre-society meanings after the two-part structure is tested.
- Parked design direction from Dec 5: a separate world-legacy measure to reward deep, diverse, consequential history across playstyles, not simply the survival or expansion of one civilization. When revisited, prototype longevity, diversity, complexity, transformation, adaptation and visible legacy; do not reward raw counts or collapse for its own sake.
- The full reward economy: mana from more of history, and what it buys.
- Rare, earned rewards that bend the geography pillar, such as dropping a genius into a society.
- Consequences that come due for neglected or mistaken geography.
- Balancing rewards and consequences across a full playthrough.

## 9. Presentation and feel

- The stylized, painterly world with data overlays on demand. Keep planetary mini-maps in Part 1; in Part 2, show societies and their activity on the map, with details available when requested.
- Give the world a dedicated graphics pass once the society and trade views have enough activity to support. Sprint 12 added the Low, Medium and High presets and the frame budget; Sprint 13 is the visual overhaul. Add rich scenery without new mechanics. Anything that looks like a gameplay signal must reflect actual simulation state.
- Camera and controls in the RTS tradition, with hotkeys and mouse.
- Slow Part 2 speeds keep the world moving, so the player can explore without pausing it (owner, Dec 7). Built: their units are the planet's own day by default and the "Count Earth years" Options row switches them. Ongoing direction: anything new the view animates must keep moving at the slow speeds; at a second and a minute a second the sun and the land are near-still, and whether to fake motion there is open.
- Audio and music across the chapters.
- Parked: a decision on whether a block-by-block zoom level is worth its cost, or whether the chronicles already cover it.
- HDR and 10-bit colour output on displays that support them, if the engine allows it.
- Accessibility and a full settings page. Options has two rows so far, Graphics (Low, Medium, High) and "Count Earth years" (which also sets the slow speeds' units), both kept (owner, Dec 7).
- Parked: a **cinematic mode** (Connie, Dec 4, 2026): "one where the game shows none of the data visualization, and cranks up the graphics quality for the player to watch and enjoy as the timeline goes by."

## 10. Sandbox aspirations and endgame

- No mandatory win condition or single prescribed ending. The game should support player-defined aspirations and open-ended play.
- Multiplanetary development is one optional major aspiration, alongside goals such as multiple inhabited continents, peaceful or competitive coexistence among civilizations, independent development, or guiding a society toward technological milestones.
- A common world-legacy measure should reward deep and diverse history regardless of which aspiration the player pursues.

## 11. Release and distribution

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
