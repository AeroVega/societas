# Sprint 5: From worldbuilding to intelligent life

You are building sprint 5 of **Societas**, a real-time god game about shaping a planet and guiding the societies that emerge on it. Read the files under **Read first**, then carry this work through implementation, verification and a report. Make reasonable implementation decisions and record them; do not stop for routine clarification.

**Branch:** `t3/sprint-5-worldbuilding-to-intelligent-life`. **Plan:** `docs/sprints/05-worldbuilding-to-intelligent-life-plan.md`. **Report:** `docs/sprints/05-worldbuilding-to-intelligent-life/REPORT.md`.

## Read first

- [Game direction review](../reviews/game-direction-review-2026-12-04.md)
- [Design notes](../design-notes.md)
- [Roadmap](../../ROADMAP.md)
- [Sprint 4 brief](04-visible-planet.md)
- Relevant simulation, rendering, save and UI code

## Hard constraints

- Part 1 is worldbuilding; Part 2 begins with the first tool-using intelligent species.
- The player influences the physical world; they do not directly place or command actors.
- Planet-scale settings lock at the player's Part 1 commit.
- Distinguish simulation behavior from authored presentation; log deliberate scientific simplifications.
- Keep the simulation core independent of Godot and add native tests for simulation behavior.
- Do not build full evolution, civilization or the complete mana economy in this sprint.

## Working method

- Inspect existing architecture and sprint conventions before changing behavior.
- Create and maintain the plan and report named above; keep the report current.
- Prefer a complete narrow vertical slice. If detailed regional rendering cannot be completed broadly, demonstrate it in the starting region and document limitations.
- Run relevant checks and launch the game for a manual walkthrough. Report actual checks and player testing accurately.
- Record decisions for milestone selection, mana reward, precipitation cost/radius/duration and procedural generation.

## Definition of done

- The player commits a world after seeing the complete lock list; locked settings cannot be edited afterward.
- A causal eon movie has camera movement and pause, continue, skip and replay controls.
- The player names the species, sees its starting region from an oblique 3D camera, and learns how the world shaped its circumstances.
- The player can watch without acting or spend mana on localized precipitation with a visible temporary effect that can support a harvest.
- One clear societal-history event awards mana with an understandable explanation.
- Close-up terrain is limited to discovered areas and deterministic across revisits.
- Checks, manual walkthrough, limitations and decisions appear in the sprint report.

Sprint 5 centers on the world commit, cinematic eon movie, named species arrival and one mana-funded localized precipitation action. See [the game-direction review](../reviews/game-direction-review-2026-12-04.md). Sprint 4 is complete and merged in [PR #9](https://github.com/AeroVega/societas/pull/9); its hands-on playtest is useful carry-forward feedback, but does not block this sprint.

## Why this sprint

The current roadmap treats billions of years of life and evolution as chapters the player manages. Connie's proposed structure changes the role of those eras: the player spends Part 1 creating a world, then commits to it and fast-forwards through the intervening time. Part 2 begins when a species capable of using tools emerges from that world's climate and geography.

This is a stronger answer to the review's pacing concern than asking players to manage every evolutionary stage. It gives worldbuilding a clear purpose—set the challenge and plant the conditions that shape a later society—then creates a clear start to the main game. The transition is not a quick skip: it is a guided film through the planet's history. The player watches their lifeless world transform milestone by milestone, with the camera touring the important changes, until the first tool-using species appears.

Sprint 5 should prototype this handoff, not build the full civilization simulation. It should show enough of the first intelligent species' starting situation to make the player curious about Part 2 and give them one understandable next question.

## Proposed two-part structure

### Part 1: Worldbuilding

- The player chooses a planet and shapes its large-scale geography, orbit, spin, star and moon.
- Players who want to reach the main game sooner can choose a preset or seed.
- This is the creative part of the game. The player can spend an extended session—potentially an hour or two—exploring how the planet responds and deciding what kind of world to make.
- The world sets the difficulty and establishes physical conditions that can seed later stories: suitable habitats, barriers, climate pressures and regional advantages or hazards.
- When the player is ready, they review what will be locked and choose **Begin the age of life** (working label).

### Transition: The eon movie

- Confirm and lock the planet-defining conditions when the player commits to end Part 1, before the eon movie begins. This complete category includes continent-scale shape, orbit, spin, star, moon, total water and atmospheric composition; show the full lock list before commitment.
- Play the intervening billions of years as a paced, camera-guided film. The player watches the planet transform from lifeless rock into the living game map; they do not need to manage every biological era.
- Take the camera on a guided tour of a small, feasible set of consequential locations and changes. Include a planet-scale milestone such as oxygenation, a close local milestone such as aquatic life moving onto land, and the emergence of tool users where supported. Choose milestones that tell a causal story; distinguish authored presentation from simulated outcomes.
- Show the world the player made changing over time. The continents and planet-scale settings remain locked; the visible transformation comes from the planet's evolving climate, atmosphere, life and other milestone effects supported by the simulation.
- Pair each major milestone with a concise age, location and explanation of what changed and why. Keep a persistent timeline/history so the player can revisit the planet's story after the film.
- End by bringing the camera to the first tool-using intelligent species and its starting region. The player should recognize how the world they built helped shape where the species appeared and what it inherits.
- Let the player pause, continue, skip the remainder, or replay the tour. Do not make replaying the history require rebuilding the planet.
- Use the cinematic reference asset [eon-movie-cinematic-reference.jpg](eon-movie-cinematic-reference.jpg) for atmospheric orbital vistas and camera movement. At species arrival, move to an oblique three-dimensional landscape view rather than looking straight down.

### Part 2: The main game begins

- Show where the first species arose, the conditions that supported it, and the geographic advantages or pressures it inherits.
- Make the consequences of Part 1 visible: the player should recognize at least one choice they made and how it shapes the species' starting position.
- Present one clear opportunity or problem that points toward the first playable society-era decision. This sprint needs a small playable handoff, not a full economy, culture or civilization model.
- Planet-scale settings stay locked. The player may watch without acting or use mana-funded local weather interventions; the society responds indirectly rather than receiving direct player orders. Terrain interventions belong to the later toolbelt, not this sprint.
- Let the player name the new species and explain how the world shaped its starting circumstances.
- Render close-up landscape detail only in regions the species has discovered. Use deterministic procedural generation so revisited terrain remains consistent, without rendering the whole planet at high detail at once. Prototype this in the species' starting region rather than attempting planet-wide close-up assets.

## Proposed Sprint 5 scope

### 1. A deliberate world-commit action

- Add a clear action that starts the transition from worldbuilding to Part 2.
- Before the action, summarize the choices that will lock and a few physical conditions that will shape the later story.
- After confirmation, prevent changes to the locked planet-scale settings. Do not let a UI control appear editable when the simulation ignores it.
- Preserve a recoverable save immediately before the commitment so the player can return to their designed world and start the transition again while this flow is being tested.

### 2. Seed the later story from the world

- Derive a small set of story-relevant conditions from systems the game already has. Examples include climate stability, suitable habitat regions, and geographic barriers.
- Store and surface these conditions as the planet's starting pressures or advantages. Do not add direct placement of a species, society or ideology.
- Keep the seed list small and explainable. Each seed shown at the transition must have a physical cause in the built world.
- Avoid implementing a resource economy or tectonics just to populate the seed list. If the current simulation cannot support a proposed seed, leave it for a later milestone.

### 3. Build a guided film of the intervening eras

- Implement a sequence with a beginning, a small set of major milestones and a clear ending at the first tool-using species. The camera should guide the player's attention around the planet as it changes.
- Keep the underlying progression seeded and explainable. The film's camera path, timing and presentation may be authored, but its visible world changes and milestone locations must come from the committed world and simulation state.
- Give each milestone a readable age, place and cause. Let the player pause to inspect it, continue, skip ahead or replay the sequence.
- Do not require the player to manage life from its origin through every evolutionary stage. Use the history to make the skipped management legible and to teach the world the player is about to enter.
- Use a seeded, explainable rule for when and where the first tool-using species emerges. Record any deliberate compression or distortion in the decision log.

### 4. Demonstrate one mana-funded local intervention

- Keep watching a valid way to play; the society should remain interesting when the player does nothing.
- Implement one cursor tool: localized precipitation, paid for with mana.
- Show a dry region receiving enough rain to support a temporary bountiful harvest. Preview target, cost, duration and expected effect before commitment.
- Award mana once for one clear, meaningful instance of societal history or change (for example, the society's first harvest). Explain why mana was awarded. Do not build or balance the full reward economy in this sprint.
- Keep the action indirect: change local weather and let the society respond; do not directly order or place actors.
- If population or social metrics appear, introduce them only when intelligent beings exist. Do not label planetary habitability or climate stability as population, prosperity or happiness.

### 5. Test the two-part promise with players

- Walk through worldbuilding, the commit action, the time jump and the first intelligent-life handoff by hand.
- Ask a few people who have not read the design notes to try it if they are available. Observe whether they understand what they are building, what will lock, what they notice during the film, why the species appears where it does, and what they want to do next.
- Ask them to describe the planet's history after the tour, name one choice they made that shaped it, and say whether they want to continue into Part 2.
- If no independent players are available, say so. Automated tests can establish that the transition works; they cannot establish that the split is engaging.
- Include a concise playtest record in the report, separating observed player behavior from the developer's interpretation.

## Out of scope

- Detailed simulation or player management of every era between the worldbuilding phase and intelligent life.
- Full multicellular evolution, multiple competing species, mutation trees or a biosphere food web.
- A complete civilization model, including agriculture, trade, politics, culture, ideology, chronicles, technology and the multiplanetary endgame.
- Tectonics and moving continents after the world is committed. The large-scale shape is locked at the Part 1/Part 2 boundary; revisit tectonics only if it can coexist with that promise.
- A full scoring and reward system. If social metrics appear at the Part 2 start, use them for people and label planetary conditions by what they measure.
- Filling every gap in the Sprint 2 and Sprint 3 review lists. Carry unrelated balance decisions forward; settle only those that affect the transition.

## Implementation decisions to record

The owner has confirmed the two-part structure; extended worldbuilding with presets or seeds for a faster start; locking planet-defining conditions at commit; a cinematic eon movie; naming the species and explaining its inherited circumstances; optional observation and mana-funded local influence; and a Sprint 5 prototype centered on localized precipitation. Choose and record a feasible milestone set, one mana reward trigger, and precipitation cost, radius and duration. Tune for an understandable prototype, not long-term balance. Do not expand into the full toolbelt, reward economy or civilization simulation.

The old Sprint 5 candidates for a pre-society scorecard, tectonics and clouds feeding back on climate are not part of this prototype. Move them back to the roadmap or revisit them after the two-part structure is tested.

## Carry-forward work

The following remain open unless Connie has answered them after playing Sprint 4:

- Sprint 4's review items: event pacing, whether ash and haze affect climate, column height, steam onset and brush mapping (see [PR #9](https://github.com/AeroVega/societas/pull/9)).
- Sprint 3's review items: illustrative day and year, runaway thresholds and stages, act sizes, best-bay weight, and whether new planets start with a moon.
- Sprint 2's review items: presets and difficulty, distortions, templates, True colour, habitability and climate tuning.

Do not block this prototype on unrelated balance decisions. Record unanswered items in the sprint report and keep the roadmap and design notes aligned with any choices made.
