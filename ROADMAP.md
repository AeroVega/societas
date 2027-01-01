# Roadmap

Long-term direction, ordered loosely by priority. There are no deadlines or implementation plans here; active forward-looking notes and shared sprint direction are in [docs/sprints/README.md](docs/sprints/README.md). Product direction lives in [design notes](docs/design-notes.md); current technical behavior is in code, with a short map in [technical design](docs/technical-design.md).

## 1. Answer the December 13 playtest

Remaining work from the [playtest review](docs/reviews/playtest-2026-12-13.md):

- **News and history.** Trends over time beside the ledger's tables, and the Historian as an in-world voice.
- **Reasons to act.** A calm or stormy sailing season, a land bridge or ford, a harbour silted or deepened, a fertile flood, disease that arises on its own from causes other than herds, and costs that depend on a people's beliefs (Miracles with memory); deeper challenge variety and instruments that sharpen the player's sight.
- **A genesis worth playing.** Complex life and mass extinctions as chapters of the age of life, once the simulation can show their causes.
- **More capabilities to see.** Tally sticks, knotted cords, scribes and schools (the rules exist; nothing draws them), aqueducts and harbour works; drains, wells and sickness in the streets; mill wheels and sails that turn or stand still; smoke over kilns and forges; boats that change shape with what a people knows.

## 2. Give players a reason to return

- Test whether players come back to a place they helped and can explain who paid for the change. Use the [creative review](docs/creative-direction.md) to guide playtests.
- Let players make lasting commitments to particular places and peoples. Let priorities conflict, and make the cost to other communities visible before and after an intervention.
- Carry relationships across generations through familiar voices, migration, remembered places and visible changes to the land. Let players discover that someone they helped has built a life elsewhere.

### Prove the opening

- Playtest the handoff from worldbuilding through the age of life to the first tool users with people who have not read the design notes.
- Make clear what the player is shaping, what becomes fixed at the commit, why life and the first tool users appear where they do, and what the player can do next.
- Tune the pace and presentation of the age of life from play: whether players take up the tools at a chapter, whether they can say what their change did, and whether it stays engaging the second time and easy to pass for returning players.
- Playtest the start picker and the hard age: whether players understand what a hard start asks of the people and what it pays, whether they can say why their world is hard once the people are named, and whether an easy start is always the best play. See the [design notes](docs/design-notes.md#owner-decisions-dec-7-2026).
- Playtest Part 2's band opening: whether players can read why a band moves, caches food, makes camp and finally settles, and whether the first village arrives at a satisfying pace.

## 3. Extend planetary history

- Let continents drift continuously as geological time runs. Preserve narrow straits, island chains and mountain passes through repeated motion. This is part of a fuller genesis (section 1).
- Link clouds and volcanic aerosols back to climate when their modeled effects are clear and testable.
- Let lakes find their own level from the climate: closed basins that settle below their rim, rivers that end in inland seas, and shores that move as the climate changes. The drainage feeds the hardship survey that times the species' arrival, so this reshapes every world's opening and needs its scripted opening scenarios re-authored with it.
- Develop multicellular life and evolution that respond to changing conditions. Keep scientific facts and deliberate simplifications clear.
- Let the player see what a change to the planet will do before making it, beyond water: rain and rain shadow after raising a range, coasts after the sea moves, soil and living cover after a river is turned.

## 4. Deepen societies

- Let sustained help change where people settle and how many the land can support. Make the consequences of withdrawing that help visible in migration, local memory and the fortunes of neighbors. See [When the rain stops](docs/sprints/when-the-rain-stops.md).

- Extend the land, river and sea network from district scale toward real crossings: fords, bridges, seasonal lake levels, ice and tidal bars, and roads the people build.
- Grow the first model of practices, belief, speech and rule into technology, language families and larger polities from experience, geography and contact, without a fixed technology tree. Societies should be able to diverge, borrow, adapt and disappear without following one fixed path. The [technology web](docs/technology-web.md) sets out how, phase by phase.
- Model how canals, terraces and fallow rotations change the land and its yields over generations.
- Judge every Chronicles intervention against the world without it, as weather already is: a second world run off the tick, as the Flame's futures are, whose answer comes back as a command. Make a busy world's 30-year jump faster than its current 4 to 9 seconds.
- Develop capabilities along multiple viable paths shaped by geography and contact. Use ages to describe what players see, never as a mandatory sequence or a global unlock.
- Extend the economy and conflict systems when they create meaningful choices about geography and history.

## 5. Make history visible

- Let consequences accumulate in settlement patterns, architecture, land use, ruins and reclaimed places.
- Tie visible changes to simulation events and accumulated conditions so players can trace what happened and why.
- Preserve influence after a people or civilization moves, changes or disappears. Extend memory to repeated floods, droughts, conflict, migration and adaptation.
- Use reusable, biome-aware art and keep scenery distinct from gameplay signals.

- Explore read-only playback for a place the player selects in Part 2. Start with one change the saved evidence can show, with optional recurring voices for context. See [engagement ideas](docs/sprints/engagement-and-retention-ideas.md#explore-local-history-playback).

## 6. Reward attention and understanding

- Extend the chronicles and warning systems into later eras and new kinds of crisis.
- Make it easier to investigate regions, understand causes and notice trouble before it becomes urgent. Existing warnings should become clearer as the player investigates.
- Revisit how the game chooses and presents trouble locations based on play, starting with quiet town badges instead of rings.
- Explore further local instruments that improve with use, beyond the first river gauge.

## 7. Support open-ended play

- Add a photography and cinematic mode with a free camera, hidden gameplay UI and a frozen world. Allow stills to trade frame rate for more cloud samples, higher resolution, finer lighting and softer shadows beyond High. Pausing the simulation frees CPU time. The GPU still has to draw each frame.
- Let players choose their own aspirations without requiring one winner or a single technological endpoint. Keep aspirations player-led. The age of life and the naming of the first people explain how worldbuilding shaped the starting conditions. Part 2 inherits those conditions without calling back to the player's Part 1 edits.
- Develop rewards and consequences that make interventions matter across long periods, while preserving the rule that the player changes physical conditions rather than placing or commanding people.

## 8. Complete the presentation and product

- Keep the world readable at planetary, regional and close-up scales, with major crossings that read as more important than ordinary ones, and preserve the frame-time budget as activity grows (investigate close-range per-village main-thread costs and follow up on [Performance Optimization Pass](docs/sprints/performance-optimization-pass.md)). Give the forest between about 10 and 20 km from the camera some height: there it is still flat paint.
- Keep the fast speeds true as worlds fill. Land beyond what the screen shows now lives as aggregates, but on a 3,000-village world seen over its homeland the game still runs at only 4.3 to 5.6 years/s (3.4 before): a village in full costs about 80 µs a year, the land within about 1,150 km of the view stays in full, and an aggregated village still passes through the challenges, problems, peoples and trade bookkeeping ([Simulation Pace](docs/sprints/simulation-pace.md#path-3-far-regions-as-aggregates)).
- Make slow-time viewing and animation work together; new motion must reflect real state and remain legible at the speeds players use.
- Add audio, music, accessibility work and a fuller settings experience. Revisit cinematic presentation and finer zoom levels as the core map experience matures.
- Continue playtesting with people beyond the author and use their observations to guide pacing and balance.
- Improve release distribution as the audience grows; consider code signing when its value outweighs its cost.

## Ongoing practices

- Keep geography decisive for both kinds of power. Make the value of a Great Person depend on where they grow up, whom they reach and what the land can support.
- Start from the real science and record deliberate simplifications with their reasons.
- Keep the simulation core independent of Godot and covered by native tests.
- Choose the best design for the evolving game; do not add compatibility work for old builds unless a current need calls for it.
- Keep open design questions in the design notes and resolve them as the related work approaches.

## Ongoing: measure the game away from the desk

Run reproducible experiments, benchmarks and balancing studies on spare hardware and bring back comparable evidence, never automatic changes to the game. The first loop is described in the [research station](docs/research-station.md).
