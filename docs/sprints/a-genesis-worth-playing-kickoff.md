# Kickoff: A Genesis Worth Playing

Part of [the next level](the-next-level.md), Genesis track, assignment 13. Playtest finding 1.

## Vision

Part 1 should feel like holding a planet in your hands. The player draws a mountain range and watches the plates make it, floods a basin into an inland sea, runs a million years of rain over the land and sees valleys and deltas form, drifts a continent across the pole, sets an ice age going, and then, through the eons, still has chances to act: soften an ice age, cause or stop an extinction, decide which shores the first land life reaches. Everything the player does is real to the simulation and shapes how hard and how varied the people's world will be.

## When to start

Now. It touches Part 1 and the eons, which no other assignment changes. This is the largest assignment; split it into two sprints if the first slice shows it should be.

## Start from the current game

- `terrain/`: blank, seeded and template starts, the brushes (raise, lower, smooth, roughen, drag) and their relief limits.
- `tectonics/`: the plates as an editable map, the four edits (push, split, weld, plume), what plates derive, and the land's targets while Part 1's time runs. [Restless Ground](restless-ground.md).
- `fate.h`: the acts (icy comets, volcanic ages, the moon-forming impact), the runaways and their warnings.
- `hardships.h`, `start.h`: the survey and the start the player's edits move. [The World's Hardships](the-worlds-hardships.md), [Where the Story Begins](where-the-story-begins.md).
- `eon.h` and `eon_film.gd`: the eons from the commit to the tool users, as a film (`MilestoneKind`: first life, oxygen, life ashore, tool users). [The Hard World's Film](the-hard-worlds-film.md).
- `hud.gd` (Part 1's left panel and its five tabs), `commit_panel.gd`, `minimap_panel.gd`, `hardship_panel.gd`, `ripple.gd`.
- The design notes' "Shaping the young planet", "Acts instead of sliders", "Powers scale with the timescale", "Steering: nudge toward a living planet" and "Science: facts first, then distort".
- References: SimEarth (atmosphere, biomes and life the player steers), WorldBox (a palette of powers with immediate feedback), Universe Sandbox (physical acts with real consequences), World Machine and Gaea (erosion and stamps), Azgaar's Fantasy Map Generator (templates and regenerating part of a map). Study how they feel; do not copy their look or content.

## Build

Choose and build a coherent first slice from these, in this rough order:

- **Feature stamps.** Draw a mountain range, an island arc, a rift valley, an inland sea, a volcanic chain or a plateau. Each becomes the plate edit or act that would make it, so a stamp stays honest to the geology and the hardships respond.
- **Erosion over ages.** Run water and ice over the land while Part 1's time runs (or on demand), carving valleys, building deltas and plains, and wearing mountains, from the hydrology the game already has.
- **Drifting continents.** The roadmap's long-standing goal: plates that move while geological time runs, with the land following.
- **Climate acts.** Seed or melt ice caps, change the air's makeup by act (a volcanic age exists; add others), steer a warm current by shaping a strait.
- **An eon history the player can shape.** Turn the film into chapters with pauses where the player can still act at that era's scale: an ice age to soften, an extinction to cause or prevent, where life first comes ashore. [Living Resources](living-resources.md) decides where the wild ancestors of crops and herds live in one place, `living::place_ranges`, from the seed and climate; let these choices decide it instead (its report says how).
- **Compare worlds.** Keep two snapshots and compare their hardships side by side.
- **Feedback.** Every edit shows its effect on the hardships at once, as the ripple does today.

## Left to you

- Which slice to build first and how much; the order above is a suggestion.
- How stamps map to plate edits, and how much freedom a stamp has before it stops being honest.
- The erosion model and its cost; it must run on the worker pool and stay deterministic.
- Whether plate drift is real motion or an interpolation between edited states, and how saves and undo handle it.
- How an interactive eon chapter is presented without losing the film's sense of time.
- How Part 1's interface grows to hold the new tools without crowding: tool palettes, tabs, the hotbar from [Standard Controls](standard-controls.md).
- What the player can no longer change after each chapter, keeping the design notes' rule that powers shrink as time slows.

## Decisions for Connie

- Whether the player may act during the eons, or only before the commit. Assume chapters with limited acts, as above.

## Scope and boundaries

Part 1 and the eons. Keep the commit's lock list honest: anything that changes after the commit must be listed. Part 2 must not name the player's Part 1 edits. Keep the habitability floor and the hardship survey working.

## Prove it

- A capture of a planet shaped with the new tools from a blank slate, and the same world's hardships before and after.
- A stamped range compared with a plate-made one: the same kind of ground, volcanoes and hardships.
- Erosion and drift: before and after captures, timing, determinism and save tests.
- An eon chapter played with one act, and its effect on the start.
- A playtest with someone new: does Part 1 feel powerful, and do they understand what they changed?

## Handoff

The slice built, each tool and its rule, the costs, the interface changes, captures, the playtest, and what remains for a second genesis sprint.
