# Societas: game direction review

**Reviewed:** December 4, 2026  
**Lens:** player engagement over long sessions, and signs of a simulation project that has not yet settled its game loop.

## My honest read

Societas has a strong premise and unusually careful simulation groundwork. It currently reads as a technically ambitious planetary sandbox that is searching for its game, rather than as the early chapters of a proven many-hour game. That is a stage-of-development judgment, not a judgment about your ability. The repository shows good systems discipline, but most of the promised sources of long-term engagement are still ideas on the roadmap.

The key question is not whether the planet can keep simulating. It is whether the player keeps getting a new, legible reason to care, decide, and act. The current slice proves that the world can respond. It does not yet prove that watching and shaping it stays interesting after the first few discoveries.

I reviewed the design and roadmap, the relevant simulation and UI code, tests, sprint reports, and existing screenshots. I did not run the current build or conduct a fresh play session, so comments about feel are source-based unless they refer to the playtests already recorded in the repository.

## What already feels strong

- **The premise has a real point of view.** “Shape the stage, never the actors” gives the game a useful identity and can generate a distinctive kind of indirect agency. Geography changing meaning across eras is a particularly good organizing idea. See [design notes](../design-notes.md).
- **The simulation is built to be understood.** The climate model exposes causes, the first-life panel names contributing factors, and deliberate scientific distortions are documented. That gives you a foundation for players to learn the world rather than treat it as a black box. See [technical design](../technical-design.md) and [first-life design](../sprints/02-planet-you-can-shape/FIRST-LIFE.md).
- **You have responded to actual playtest feedback.** The sprint history records that the planet felt static and the player’s influence felt small, then shows follow-up work on motion, stronger tools, acts, and event visuals. That is a healthy design loop, even though the playtest pool is currently just you. See the [sprint 3 report](../sprints/03-living-planet/REPORT.md) and [roadmap](../../ROADMAP.md).
- **The game can skip its first long wait.** The “run to first life” control and geological speeds are the right kind of convenience for a timescale this large. Fast-forward should remain a first-class part of the game.

These are meaningful strengths. They are not yet evidence that the experience sustains many hours.

## The main risks I see

### 1. The current loop ends at its first milestone

Today’s player loop is mostly: adjust planet parameters or terrain, inspect climate and first-life indicators, then run time forward. First life is a single deterministic milestone; once it appears, the life system stops progressing. The roadmap still lists life spreading, extinction, multicellular evolution, intelligence, society, chronicles, and civilization as future work. See [`life.h`](../../sim/core/include/societas/sim/life.h), [`simulation.cpp`](../../sim/core/src/sim/simulation.cpp), and the [roadmap](../../ROADMAP.md).

That makes the current slice useful as a foundation, but it cannot yet answer the retention question. A player can reach the current destination and reasonably ask, “What am I doing now?” That is not a failure for a pre-alpha; it is the central design risk to resolve before adding lots of simulation breadth.

**Player-facing test:** after a player reaches first life, can they name the next goal, the next decision, and what could go wrong if they ignore it? If not, more realism or more overlays will not fix the gap.

### 2. The opening could become a solved optimization puzzle

The first-life system is clear: five factors contribute to a deterministic pace, the HUD reports the weakest factor and a hint, and the player can jump directly to the milestone. This is excellent for communicating cause and effect. It also risks turning repeat runs into “follow the hint, maximize the bar, fast-forward.” The design notes already recognize that sculpting is a weak lever on Earth-like planets; the follow-up adds local cradle quality, but the basic objective remains raising one progress rate. See [first-life design](../sprints/02-planet-you-can-shape/FIRST-LIFE.md) and [`life.cpp`](../../sim/core/src/sim/life.cpp).

Determinism is a defensible choice, especially for readability, but it reduces surprise and replay variation. The player needs meaningful tradeoffs or different viable strategies to compensate: for example, choices that make one route to life faster while leaving a different later risk or opportunity. Otherwise, the right answer may become obvious and repeatable early.

I would watch for whether players experiment because they are curious, or only because a hint tells them which number is lowest. A “weakest factor” pointer is useful onboarding; it should not be the whole game-master loop.

### 3. Time speed can remove waiting, but it cannot create engagement

Your instinct to use speed controls to pass quiet stretches is sound. The risk is treating acceleration as the answer to every slow part. If most of a chapter is spent at top speed until a single threshold is reached, the player is skipping the chapter rather than playing it. The existing first-life fast-forward is a good convenience, but the repo does not yet show a broader event-aware system that pauses on important developments or offers interesting optional stops.

For the long game, decide what the player should be doing at each pace. Fast time should let players choose how much they attend; it should not be necessary because nothing meaningful can happen between milestones. Crises, discoveries, and visible consequences can provide those reasons, provided they create decisions instead of just notifications.

### 4. The simulation has more feedback than drama so far

The globe, mini-maps, climate readouts, history, and explanatory text make a rich instrument panel. In the screenshots, the player has many values to inspect while the planet occupies the center. The sprint reports also say that earlier actions did not feel visible enough, and that a volcanic age changed data without leaving an obvious mark on the planet. The sprint 4 brief is a sensible response: ash, smoke, impact marks, steam, and changing sky.

Those visuals will help, but spectacle alone is not the missing loop. The player needs to see a chain: **I did this here → it changed this system → that affected these people or organisms → now I have a new problem or opportunity.** The future “living chronicles” could make this unusually powerful. Until that chain exists, a climate map can be informative without making the player care what happens next.

**Recommendation:** make each major intervention produce a compact, persistent “what changed and why” record, with a before/after view and a link to the next consequence. Keep the full data available for players who want it, but make the causal story readable without studying every overlay.

### 5. The biggest engagement promise is also the biggest scope risk

The long-term vision combines planetary simulation, biological evolution, intelligence, geography-driven economics, trade, ideology, human stories, disasters, rewards, automation, and a multiplanetary ending. Each part could support a game by itself. Building all of them as parallel simulation systems risks a world that is impressive but diffuse: many things change, while the player’s decisions do not have a strong shape.

The geography pillar can keep this coherent if one causal chain is made fun before the rest is layered on. For a first society chapter, I would prove a small loop such as **terrain and climate → food or resource access → migration/trade or conflict → an indirect geographic intervention → a visible change in people’s lives**. Then test whether players naturally want to keep watching and intervene again. Expand only after that loop produces stories players retell.

### 6. The scorecard risks losing trust if its words change meaning

The plan keeps “population,” “prosperity of the poorest,” and “happiness” on screen from the barren-rock era, then maps them to habitable area, harsh-region livability, and climate stability before people exist. The explanatory note is honest, but these are not the same things. A player may feel the score is pretending that an uninhabited planet has happiness or poverty, or may stop trusting the labels when their meaning shifts. See the [design notes](../design-notes.md) and [roadmap](../../ROADMAP.md).

I would keep the early planetary measures visibly named for what they measure, then introduce the social scoreboard when societies exist. If continuity matters, show the later metrics as successors to early conditions rather than calling them the same metrics. Trust in the game’s explanations will matter a lot when the simulation becomes more complex.

### 7. Retention is currently unvalidated outside the author

The roadmap explicitly parks playtesting with other players until later. The existing automated tests are valuable evidence that the simulation and UI flow work; they cannot tell you where a new player gets bored, confused, or stops caring. Since the goal is a many-hour game, player evidence is part of the design work, not just release polish.

You do not need a large test program yet. A few people with no background in the design notes can expose whether the opening communicates its goal, whether interventions feel consequential, whether they know when to speed up, and whether the first milestone makes them want to continue. Ask them to think aloud; record when they pause, accelerate, or say they do not know what to do. Their behavior will be more useful than asking whether they “liked it.”

## The clearest “inexperienced” signals—and their counterweights

What reads as inexperienced here is **not** the code quality or scientific effort. It is that the design has spent much more time defining how the world works than validating what the player repeatedly does with it. The roadmap is broad before the core long-session loop exists; the early chapter leans on a measurable target and skip button; and several retention systems are described as future concepts rather than tested interactions.

The counterweight is that the repository is already unusually explicit about open questions, distortions, and playtest feedback. You are not hiding the uncertainty. The danger is simply that a detailed design document can make a future game feel more proven than it is. Keep treating the concepts as hypotheses until players demonstrate that they generate curiosity, tension, attachment, and stories.

## What I would prioritize next

1. **Finish visual cause and effect for the existing slice.** Make acts and major climate changes visibly alter the world and explain their immediate consequence.
2. **Prototype one post-life loop vertically.** Pick one organism/ecology or early-society chain and make it produce a repeated player decision before broadening the model.
3. **Give time controls event-aware behavior.** Let players run quickly but pause or call attention to consequential changes, with adjustable tolerance for how much interruption they want.
4. **Test the opening with a handful of unfamiliar players.** Learn whether the opening is a fun puzzle, a waiting room, or a tutorial disguised as a simulation.
5. **Write a retention hypothesis per chapter.** For each chapter, state the recurring question, the player’s available interventions, what can go wrong, what new understanding they gain, and what makes them choose to continue.

If the next playtests show that people reach a first social crisis, predict what it will do, intervene through geography, and then want to see how the society responds, I would revise my current concern: the core has a strong long-session shape. Until then, I would treat that as the key experiment—not assume that the eventual volume of systems will produce it automatically.
