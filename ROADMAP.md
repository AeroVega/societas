# Roadmap

Long-term direction, ordered loosely by priority. There are no deadlines or implementation plans here; those belong in focused kickoff documents, and the current ones are listed in [docs/sprints/README.md](docs/sprints/README.md#kickoffs). The current design and binding technical decisions live in [design notes](docs/design-notes.md) and [technical design](docs/technical-design.md). Recent sprint reports and the shared direction for future sprints are in [docs/sprints/README.md](docs/sprints/README.md).

## 1. Prove the opening

- Playtest the handoff from worldbuilding through the eon film and first tool users with people who have not read the design notes.
- Make clear what the player is shaping, what becomes fixed at the commit, why life and the first tool users appear where they do, and what the player can do next.
- Tune the pace and presentation of first life and the eon film from play. Keep the early history engaging for new players and easy to skip for returning players.
- Rebuild Part 1 around how hard life will be for the society that will arise: remove the first-life odds and cradle views, measure the world's hardships and the time to the first tool users, replace the Part 1 scoreboard dials, and let the eon film tell an Earth-like story for a kind world and dwell on the hard features of a hard one. Let the player choose the first peoples' starting place anywhere on land, so the early game follows from that choice; harder starts pay out more mana and other rewards, and every start must meet a baseline of food and water. See the [design notes](docs/design-notes.md#owner-decisions-dec-7-2026).
- Playtest Part 2's band opening: whether players can read why a band moves, caches food, makes camp and finally settles, and whether the first village arrives at a satisfying pace.

## 2. Extend planetary history

- Add tectonics and moving continents so geology, land, climate and life affect one another over deep time.
- Link clouds and volcanic aerosols back to climate when their modeled effects are clear and testable.
- Give the eon film more milestones when the simulation can show their causes, including complex life, climate shifts and mass extinctions.
- Develop multicellular life and evolution that respond to changing conditions. Keep scientific facts and deliberate simplifications clear.
- Explore chapter selection and planet-scale crises as ways to revisit or intervene in the long timeline.

## 3. Deepen societies

- Extend the land, river and sea network from district scale toward real crossings: fords, bridges, seasonal lake levels, ice and tidal bars, and roads the people build.
- Grow the first model of practices, belief, speech and rule into technology, language families and larger polities from experience, geography and contact, without a fixed technology tree. Societies should be able to diverge, borrow, adapt and disappear without following one fixed path.
- Explore seasonal river fairs: a yearly market at a landing where river and road traffic meet, made only of the trade, boats and carts the simulation already has.
- Let practices change the land itself (canals redrawing fields, terraces, fallow rotations) and give peoples visual identities readable at the regional zoom.
- Keep the 1,500 km known-land reach as an opening limit. Later, let knowledge and travel expand and make the entire globe explorable at close range. Offer slow observation and fast-forward under player control.
- Develop capabilities along multiple viable paths shaped by geography and contact. Use ages to describe what players see, never as a mandatory sequence or a global unlock.
- Extend the economy and conflict systems when they create meaningful choices about geography and history.
- Grow the world beyond the current homeland view as play requires: discoverable regions, city-scale detail, and room for more peoples and settlements.

## 4. Make history visible

- Let consequences accumulate in settlement patterns, architecture, land use, ruins and reclaimed places.
- Tie visible changes to simulation events and accumulated conditions so players can trace what happened and why.
- Preserve influence after a people or civilization moves, changes or disappears. Extend memory to repeated floods, droughts, conflict, migration and adaptation.
- Use reusable, biome-aware art and keep scenery distinct from gameplay signals.

- Explore read-only playback for a place the player selects in Part 2. Start with one change the saved evidence can show, with optional recurring voices for context. See [engagement ideas](docs/sprints/engagement-and-retention-ideas.md#explore-local-history-playback).

## 5. Reward attention and understanding

- Extend the chronicles and warning systems into later eras and new kinds of crisis.
- Make it easier to investigate regions, understand causes and notice trouble before it becomes urgent.
- Revisit how the game chooses and presents trouble locations based on play, starting with quiet town badges instead of rings.
- Explore local instruments that improve with use, starting with a river gauge. See [Reading the World](docs/sprints/reading-the-world-kickoff.md).
- Keep the current scoreboard focused on living conditions. Explore a separate world-legacy measure for the depth and variety of history across different playstyles.

## 6. Support open-ended play

- Let players choose their own aspirations without requiring one winner or a single technological endpoint. Keep aspirations player-led. The eon film explains how worldbuilding shaped the starting conditions. Part 2 inherits those conditions without calling back to the player's Part 1 edits.
- Develop rewards and consequences that make interventions matter across long periods, while preserving the rule that the player changes physical conditions rather than placing or commanding people.
- Consider multiplanetary development and multiple dominant species as optional directions after the base world supports long-running histories.

## 7. Complete the presentation and product

- Keep the world readable at planetary, regional and close-up scales, and preserve the frame-time budget as activity grows. Rivers should read as one body of water across tributary joins and the coast, and forests and terrain should stay readable farther into the regional view.
- Make slow-time viewing and animation work together; new motion must reflect real state and remain legible at the speeds players use.
- Add audio, music, accessibility work and a fuller settings experience. Revisit cinematic presentation and finer zoom levels as the core map experience matures.
- Continue playtesting with people beyond the author and use their observations to guide pacing and balance.
- Improve release distribution as the audience grows; consider code signing when its value outweighs its cost.

## Ongoing practices

- Test each new feature against the geography pillar: change the world, never place the actors.
- Start from the real science and record deliberate simplifications with their reasons.
- Keep the simulation core independent of Godot and covered by native tests.
- Choose the best design for the evolving game; do not add compatibility work for old builds unless a current need calls for it.
- Keep open design questions in the design notes and resolve them as the related work approaches.
