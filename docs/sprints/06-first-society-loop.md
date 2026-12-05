# Sprint 6: the first society loop

You are building sprint 6 of **Societas**, a real-time god game about shaping a planet and guiding, indirectly, the societies that emerge on it. This file is your brief, and it is self-contained: read it, then read the files under **Read first**, and start. Make sound decisions, write them down, and keep going; don't stop for routine clarification. This is a long autonomous run: work in phases, verify as you go, and leave the repository building, passing its tests and launching.

**Branch:** `t3/sprint-6-first-society-loop`. **Plan:** `docs/sprints/06-first-society-loop-plan.md`. **Report:** `docs/sprints/06-first-society-loop/REPORT.md`.

Sprint 5 is merged and built the handoff from worldbuilding to the main game: the world commit, the eon movie, the named species arriving in its starting region, one mana-funded precipitation tool and one mana reward ([brief](05-worldbuilding-to-intelligent-life.md) and [merged report](05-worldbuilding-to-intelligent-life/REPORT.md)). Sprint 6 turns that handoff into the first loop of Part 2 that repeats: the land feeds a people, the weather tests them, the player sees trouble coming and answers through the weather, and the people's lives show the difference.

**Sprint 5 is merged.** Read its report before planning; it is the source of truth for what actually shipped. Read the sprint 5 report before planning. Where the report differs from its brief (a different reward trigger, a narrower close-up region, a renamed action), the report wins: build on what exists, and log how you adapted.

## Read first, in this order

1. `AGENTS.md`: the always-on working rules for this repository. Follow them.
2. `docs/sprints/05-worldbuilding-to-intelligent-life/REPORT.md` and its plan: what sprint 5 built, its decisions and its known limits.
3. [The game-direction review](../reviews/game-direction-review-2026-12-04.md), especially risks 1, 3, 4 and 6 and "What I would prioritize next". This sprint is its second recommendation: one post-life loop, built vertically.
4. `docs/technical-design.md`: the binding specification and the decision log.
5. `docs/design-notes.md`, especially "Core pillar: everything happens through geography", "Powers scale with the timescale", "Platform and core loop", "Scoring, rewards and consequences" and "Science: facts first, then distort".
6. [The sprint status page](README.md), `ROADMAP.md`, `docs/architecture.md` and `README.md`.

## Why this sprint

The review's central risk is that the game's loop ends at its first milestone: once it is reached, the player asks "what am I doing now?" Sprint 5 moves that milestone to the arrival of the first tool-using species and gives the player one tool and one reward. That is a handoff, not yet a game. Sprint 6 proves the review's chain on one people:

> terrain and climate → food → the people grow, struggle or move → an indirect intervention through the weather → a visible change in their lives → the next problem

The loop must repeat without being the same each time, and watching without acting must stay a valid way to play: the people live on their own, and the player's part is to notice and nudge.

## The test for this sprint

Start Part 2 on a committed default world and play for 30 minutes at the society-era speeds, as a player who has not read the design notes.

- Within the first few minutes, a lean season is signalled before it lands. The player can see where, read the physical cause (a dry year, a flood, a cold spell, a people outgrowing its land), and see what they could do about it.
- If the player acts, the people's lives visibly change for the better, or for the worse if the act was a poor one. If the player does nothing, the cost is visible on the land and in the people, and the game goes on.
- At least two more problems come in those 30 minutes, not all of the same kind or in the same place.
- At any moment, the player can say what to watch next.

## Scope

In priority order. Items 1 to 4 are the sprint; 5 to 7 are smaller and must also land; 8 is how you close it.

### 1. A people that lives on the land (top priority)

- **The model lives in `sim/core`.** Groups of the species (bands, then villages if your model reaches farming) sit at cells in the discovered region. Each has a population, food stores, and the land it works.
- **Food comes from the world.** Each season's food follows the land's biome, temperature and rainfall, its water, and the year's weather. Groups grow when fed, shrink when hungry, and split or move when their land can't feed them or better land lies near. Moving and splitting widens the discovered region, and sprint 5's close-up terrain follows.
- **Water needs rivers.** The simulation has no rivers today: the climate layer has rainfall, but no drainage. Add a rules-based drainage layer (rain runs downhill and gathers into rivers and lakes; floodplains follow), as geographers' rules of thumb describe it, not real hydrology. Rivers feed farming and flood in wet years. Sprint 7 will let the player move a river, so build the layer so a river's course can be changed later.
- **Weather that varies.** Today's climate is a seasonal average. Add seeded year-to-year and season-to-season variation around it (dry years, wet years, cold snaps) whose odds and size follow the local climate, so droughts and floods come from the world, not a script.
- **Facts first, then distort.** Start from real numbers (how many people a square kilometre of a biome feeds by foraging or early farming, how fast early populations grew, how often droughts strike a semi-arid region), then bend them so the loop reads in minutes of play, and log each distortion with the real value.
- **What a people is made of.** This is an open question in the design notes. Answer only what this loop needs, keep the model small enough to explain, and write it into the design notes as a proposal marked for Connie's review. Don't add culture, ideology, technology or individuals this sprint.

### 2. Problems that come with warning

- Trouble builds from the simulation: a dry year withers a harvest, a wet one floods a river plain, a cold spell shortens the growing season, a growing people outgrows its land.
- **Warning signs start subtle and grow clear** (design notes, "Readable warning signs"): soil and fields changing colour in the close-up view, a river running low or high, a people starting to move, then a clear alert. Signs show on the land first and in panels second.
- **Crises hit harder the later they're caught** (design notes, "Crises reward attention"). Acting early is cheap; acting late costs more mana and saves less.
- A crisis that the player ignores plays out: hunger, a smaller people, a group that leaves. It is never game over; a people can shrink but this sprint doesn't let it die out.

### 3. A small weather toolbelt

- **Keep sprint 5's localized precipitation,** and add one counterpart: **holding back the rain** (clear skies over a region for a while), to spare a flooding river plain or dry a harvest.
- Both tools preview their target, radius, duration, mana cost and expected effect before the player commits, and both work through the weather: the simulation carries the change on (rain that falls runs into the rivers; too much floods). No tool changes the people directly.
- Give the tools real tradeoffs where the facts allow, beyond their mana cost: for example, too much rain floods, and clear skies at the wrong time parch the fields. Log any rule you add for play, such as rain drawn here leaving less upwind.
- Terrain tools wait for sprint 7. Planet-scale settings stay locked, as sprint 5 left them.

### 4. Time that knows what matters

- Society-era speeds, from about a season per second to a few decades per second (yours to choose and log), with pause and fast-forward to the next event.
- **The game slows or pauses on consequential change:** a warning becoming a crisis, a famine, a group moving, mana awarded. The player chooses how much interruption they want, for example: pause on crises only, pause on every warning, or never pause. Choose a sensible default and log it.
- This answers review risk 3: fast time lets the player choose how closely to attend, and the game calls them back when something needs them.

### 5. What changed and why

- A persistent record of each intervention and each crisis: what happened, where and when, its cause, its effect on the people, and the next thing it leads to (review risk 4, "I did this here → it changed this system → that affected these people → now I have a new problem or opportunity").
- Each entry has a before-and-after view and flies the camera to its place on a click. Build it into sprint 5's timeline and history rather than beside it.
- Write entries in plain words a new player can follow. No numbers they would need the design notes to understand.

### 6. Mana from history

- A handful of earned triggers beyond sprint 5's first one, each tied to a meaningful moment in the people's history: for example, a people that lives through a famine, the first group to settle a new region, the people reaching a population mark. Each explains itself once, when it fires.
- Tune mana so the player can't fix every problem: choosing which crisis to answer is part of the loop. This is not the full reward economy, and no reward yet bends the geography pillar (no genius minds).

### 7. The people's scoreboard

- Now that people exist, show the three dials from the design notes: **population, prosperity of the poorest and happiness**, each with a line saying what it measures in this model (for example, prosperity of the poorest as food per person in the worst-fed group, and happiness as how secure food has been over recent years). The definitions are yours to choose and log, and go in the review list.
- Planetary conditions keep names that say what they measure. Never call habitability or climate stability population, prosperity or happiness (review risk 6, and sprint 5's rule).

### 8. A retention hypothesis and a playtest

- Write the chapter's retention hypothesis in the report, as the review suggests: the recurring question, the player's interventions, what can go wrong, what the player learns, and what makes them choose to continue.
- Walk the sprint's test through by hand. Ask a few people who haven't read the design notes to play it if any are available, and record when they pause, speed up, act, or say they don't know what to do. If nobody else is available, say so. Separate what players did from your reading of it.

## Out of scope

These are planned, but not this sprint:

- A second people, contact between peoples, trade and conflict (sprint 7).
- Living chronicles, people's voices and myths (sprint 7). Short plain lines in the record are fine.
- Terrain tools, including moving a river (sprint 7), and every other power from the later toolbelt.
- Technology, culture, ideology, politics, cities and city-scale zoom.
- Detectors that automate what the player has mastered, and rewards that bend the geography pillar.
- Tectonics, clouds that feed back on the climate, and changes to the locked planet.
- Part 1 balance: presets, runaways and acts. Carry those review items forward (below).

## Decisions this sprint builds on

- **Two parts:** Part 1 is worldbuilding; Part 2 begins with the first tool-using species. Planet-scale settings lock at the commit (sprint 5 brief).
- **Everything happens through geography.** You shape the stage, never the actors: no placing, ordering or moving people.
- **The invisible god.** Nobody learns the player exists. Nothing in this sprint should read as the people noticing a god.
- **Everything on screen comes from the simulation.** Green means life, True colour is the default view, and hexes are never visible outside developer mode.
- **Facts first, then distort.** Model the real mechanism and know the real numbers first; then bend them for play and log each bend with the real value and the reason.
- **Observe, then act** (design notes, "Platform and core loop"): set up, press play, lean back and watch, and step in when something big happens.

## Decisions to record

Pick feasible values, record each in the decision log with its reason, and put the ones Connie should weigh in the report's review list:

- The people model: what a group holds, how food, growth, splitting and moving work, and their numbers.
- The drainage layer's rules and resolution.
- Weather variation: how often and how strongly years vary, by climate.
- Crisis thresholds, how warnings build, and how much worse a late catch is.
- The second tool's behaviour, and both tools' costs, radius and duration.
- The new mana triggers and amounts.
- The society-era speeds and the default interruption setting.
- The scoreboard's definitions.

## Carry-forward work

Don't block on these; carry the unanswered ones into this sprint's review list so they stay in front of Connie:

- Sprint 5's review list (in its report).
- Sprint 4's review list: whether ash and haze cool the climate, the 8 s illustrative pace for events, column height, ash lifetime, steam onset, the brush mapping and the toggle keys ([sprint 4 report](04-visible-planet/REPORT.md)).
- Sprint 3's review list: the illustrative day and year, runaway thresholds and stages, act sizes, the best-bay weight, and whether new planets start with a moon.
- Sprint 2's review list: presets and difficulty, distortions, templates, True colour, habitability and climate tuning.

## Hard constraints

- **Branch and pull request:**
  - Work only on a branch, never on `main`. If you were started on `main`, create `t3/sprint-6-first-society-loop` first.
  - Commit small and often with clear messages, and push at the end of each phase. Don't rewrite history.
  - When the work is done, use the `full-stop` skill to take it to a pull request into `main` that is ready to merge: description written, checks passing, review feedback addressed. **Don't merge it.** Connie merges. Put the pull request link at the top of the report.
- **Architecture:**
  - `sim/core` is pure C++17 with no Godot includes. The people, drainage and weather-variation models live there, with native tests.
  - `sim/bindings` is thin: it converts types and forwards calls.
  - Per-cell data lives in flat arrays indexed by dense cell id.
  - Godot reads immutable snapshots and sends commands.
  - No simulation logic in GDScript. Presentation may animate in shaders and GDScript, but what it shows comes from the snapshot.
- **Determinism:** the same seed and the same recorded commands give identical state. Only the simulation's own seeded randomness is allowed, never global randomness. Weather variation and group decisions draw from it.
- **Build and run** (PowerShell, from the repository root):
  - `tools/build.ps1 -Tests` builds the extension and runs the native tests.
  - `tools/smoke-test.ps1` runs the headless Godot check.
  - `tools/run-demo.ps1` builds if needed and opens the game.
  - `tools/benchmark.ps1` runs the frame-rate benchmark.
  - `tools/screenshots.ps1` regenerates the screenshots.
  - `tools/common.ps1` finds Godot and SCons. Never hard-code the Godot path, and never write into the Godot install folder.
- **Platform:** Windows, MinGW-w64 g++, SCons through Python. Don't install system software. Python packages through pip are fine for tool scripts.
- **Never lose the user's work:** don't delete files you didn't create, don't run destructive git commands, and keep tool runs saving in `user://tool_saves/`, never in the player's save folder.
- **Dependencies and assets:** prefer no new dependencies. Binary assets go through Git LFS. Prefer generating things in code over adding binary files.
- **Performance:** 60 fps at the 1% low at 2560 × 1440 at every society-era speed, with the people, rivers and close-up terrain on screen, and a 30 Hz sim tick inside its 33 ms budget on the reference machine.
- **Backwards compatibility is not a priority.** Breaking changes are fine. Bump the save version when the format changes, and refuse an old save with a clear message rather than crash or load it wrong. See "Development principles" in [docs/README.md](../README.md).

## Working method

- **Phases:** write a plan in `docs/sprints/06-first-society-loop-plan.md` with a phase table, riskiest first. The people model and the drainage layer are the riskiest; prove them in tests before building interface on them. Each phase ends with tests passing, the build green, a commit, a push and an updated phase table.
- **Tests:** write them with the code. For each change, state the observable behaviour and the regression risk, and test both. For example: a dry year lowers the harvest of a dry-land group more than a river group's; a group that runs out of food moves toward better land; rain called upstream raises the river downstream; the same seed and commands give the same history.
- **Look at it:** take screenshots in True colour of a crisis building, being answered, and being ignored, and get an independent review of whether a new player could read them.
- **Decision log:** whenever you decide something the documents leave open, add a dated line to the decision log in `docs/technical-design.md` with the reason, and update the relevant section.
- **If stuck:** after a few honest attempts, record the problem in the report, put in the simplest workable stand-in, and move on. A thin working loop beats a stuck perfect one.
- **Measure, don't guess:** report performance as numbers, with the machine they came from. Don't claim a result you didn't run.
- **Skills:** use the planning, verification, debugging and review skills available to you. Finish with an adversarial review of your own diff and fix what it finds.
- **Questions for Connie:** anything that truly needs Connie goes in the report's review list. Pick a reasonable default and continue.
- **Docs:** update `README.md`, `docs/architecture.md`, `docs/technical-design.md`, `ROADMAP.md` and [the sprint status page](README.md). Remove from the roadmap what this sprint completed. Design decisions go in `docs/design-notes.md`; work plans stay in this folder.

## Definition of done

- `scons`, `scons tests` and the smoke test pass from a clean checkout.
- The test for this sprint can be walked through by hand, and the report says which steps were checked by a person and which only by script.
- A people grows, struggles and moves on the land the player built, and its food follows the biome, the rivers and the year's weather.
- At least three kinds of problem arise from the simulation, each with warning signs that start subtle, and each costs more when caught late.
- Both weather tools preview their effect and cost, work through the weather, and show their result in the people's lives.
- Time slows or pauses on consequential change, with a player setting for how much.
- The record explains each intervention and crisis as a chain from cause to consequence, with before and after.
- Mana comes from a few explained moments in the people's history, and the people's scoreboard shows the three dials with honest definitions.
- The benchmark holds 60 fps at the 1% low at every society-era speed, or the report says by how much it misses and why.
- The report is `docs/sprints/06-first-society-loop/REPORT.md`, in the same honest style as the earlier reports, with the retention hypothesis, the playtest record, a review list for Connie (including the carried-forward items) and a "For Connie to try" list.
- A pull request into `main` is ready to merge and is not merged.
