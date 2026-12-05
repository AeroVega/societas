# Sprint 7: peoples that geography sets apart

You are building sprint 7 of **Societas**, a real-time god game about shaping a planet and guiding, indirectly, the societies that emerge on it. This file is your brief, and it is self-contained: read it, then read the files under **Read first**, and start. Make sound decisions, write them down, and keep going; don't stop for routine clarification. This is a long autonomous run: work in phases, verify as you go, and leave the repository building, passing its tests and launching.

**Branch:** `t3/sprint-7-peoples-apart`. **Plan:** `docs/sprints/07-peoples-apart-plan.md`. **Report:** `docs/sprints/07-peoples-apart/REPORT.md`.

Sprint 5 built the handoff into Part 2 ([brief](05-worldbuilding-to-intelligent-life.md)). Sprint 6 built the first loop that repeats: one people living off the land, weather that tests them with warning, two weather tools, time that slows for what matters, a record of cause and consequence, mana from history and the people's scoreboard ([brief](06-first-society-loop.md)). Sprint 7 widens that loop the way the pillar promises: geography splits the species into peoples, sets them apart, and decides whether they trade or fight when they meet. The people's own voices become the game's hint system, the player gets the first power over the land of this era, and the player's acts start to live on as stories.

**Sprint 5 is already merged. This brief is for use after sprint 6 is complete.** Read the sprint 5 and sprint 6 reports before planning. Where a report differs from its brief, the report wins: build on what exists, and log how you adapted. If sprint 6's playtest found that its loop doesn't hold a player's interest, fix that first, and say in the plan what you put ahead of this brief's scope.

## Read first, in this order

1. `AGENTS.md`: the always-on working rules for this repository. Follow them.
2. `docs/sprints/06-first-society-loop/REPORT.md` and its plan, especially the retention hypothesis, the playtest record and the review list.
3. `docs/sprints/05-worldbuilding-to-intelligent-life/REPORT.md`.
4. [The game-direction review](../reviews/game-direction-review-2026-12-04.md), especially risks 4, 5 and 7, and its closing test: players reach a social crisis, predict what it will do, intervene through geography, and want to see how the society responds.
5. [The world-history and long-term direction review](../reviews/game-direction-review-2026-12-05.md). Use it as the long-term north star for emergent storytelling, persistent world memory and civilization legacy—not as additional Sprint 7 scope. In particular, understand why myths, river consequences and chronicles are foundations for a world that remembers.
6. `docs/technical-design.md`: the binding specification and the decision log.
7. `docs/design-notes.md`, especially "Core pillar: everything happens through geography", "Living chronicles", "Platform and core loop", "Powers scale with the timescale" and "Scoring, rewards and consequences", and the people model sprint 6 proposed there.
8. [The sprint status page](README.md), `ROADMAP.md`, `docs/architecture.md` and `README.md`.

## Why this sprint

The pitch is *Guns, Germs, and Steel*: geography decides how a society forms and which one leads. With one people, geography can only make life harder or easier. With two or more, it decides who has what, who can reach whom, and what happens when they meet. This is the second half of the review's chain: "food or resource access → migration/trade or conflict".

The design notes name the living chronicles as the game's hint system: people grumbling about their own lives, to nobody in particular, pointing at the next nudge, sometimes wrongly. Sprint 6's warnings and record tell the player what happened. The chronicles should make them want to find out why, and let them read it in people's lives rather than in dials.

The review warns that the full vision could grow into many parallel systems that don't give the player's decisions a strong shape. Keep every addition here tied to the loop: each new system must produce a problem or opportunity the player can see, read and answer through geography.

The Dec 5 world-history review clarifies the longer-term purpose of this work: Societas should become a world whose history is visible, consequential and worth following. Sprint 7 is an early foundation for that direction, not the implementation of the whole vision. Its myths are a deliberately small first example of collective memory: a consequential event is remembered and changes one behavior. Build the event-to-myth-to-behavior link with a clear cause and provenance so later work can extend it into longer-lived cultural memory and visible changes to places. Do not add a general history archive, historical viewing mode, legacy scoring, broad architectural adaptation or new visual systems to this sprint.

## The test for this sprint

From the start of Part 2 on a committed default world (or a save from sprint 6's test), play for about an hour, as a player who has not read the design notes.

- The species has spread into at least two regions that geography sets apart (a mountain range, a desert, a strait). The player can say how the peoples in them differ and why, naming a physical cause.
- The peoples meet. Whether they trade, raid or keep apart follows from what each has and lacks and the route between them, and the player can explain it.
- Reading the chronicles, the player finds at least one real bottleneck and answers it through geography, and meets at least one misleading voice they learn to discount.
- The player moves a river, and sees its consequences, good and bad, play out over the following decades.
- At least one of the player's acts is later remembered by a people as a story that changes what they do, and nobody learns that the player exists.

## Scope

In priority order. Items 1 to 3 are the sprint; 4 and 5 must also land; 6 is how you close it.

### 1. Peoples set apart by geography (top priority)

- Groups that split off and settle land the others rarely reach become a **distinct people** once a barrier (mountains, desert, sea, distance) has kept them apart long enough. How long, and what counts as a barrier, is yours to choose from the facts and log.
- **Peoples differ because their land differs.** What they eat and make, and how they live (for example by farming a river plain, herding dry grassland or fishing a coast), follows from their region's biome, water and terrain. These traits are derived, never placed or chosen by the player.
- Each people has a name, generated deterministically from the seed, which the player may rename, as they named the species in sprint 5.
- The people's scoreboard covers every people, and the player can see each one's dials.

### 2. Contact: trade or conflict

- When peoples' ranges meet, what follows comes from geography: what each has in surplus or lacks, how hard the route between them is (rivers and coasts easy, mountains and deserts hard), and how crowded their shared land is.
- **Trade** moves goods along routes, so a people with a good harvest can carry a neighbour through a bad one. **Conflict** comes when land runs short and the route is open: raids, abandoned settlements, a people pushed back.
- Keep the goods few: food, plus at most one or two goods with a physical source in the world (salt from coasts and dry lakes, stone or flint from hills, or similar). Choose from the facts and log.
- Show it on the land: routes worn into the terrain, traffic along them, burned or abandoned places after a raid. Each contact event gets an entry in sprint 6's record, with its cause.
- Contact must give the player something to answer through geography, such as rain on a starving people before they raid, or opening or closing a route. The player never orders a trade or a battle.

### 3. Living chronicles

- **Voices of individual people,** read region by region: a farmer whose fields flood every spring, a trader whose route is blocked by a swollen river, an elder who remembers a better harvest. Build them from the simulation's state, so every voice has a cause the player can find on the land.
- **Many voices about the same thing mark the true bottleneck.** One voice may be wrong.
- **Some voices mislead:** people misread the cause of their trouble, or want something that would harm them (red herrings, design notes). A misleading voice must be explainable after the fact.
- **They speak to nobody in particular.** No prayers, no addressing a god.
- Show the chronicles where the player looks: on the map near their region at close zoom, and gathered in a panel the player can open. Let them replace some of sprint 6's alerts where a voice says it better. Keep the number on screen readable; a player who wants to just watch should not be buried in text.
- Write the voices from templates filled by the simulation, not from a language model at run time. They must be deterministic, fast and testable.

### 4. The first power over the land: a river's course

- Following "Powers scale with the timescale" (early intelligence: a river's course, a single volcano, regional climate), add one terrain tool: **nudge a river into a new channel.**
- Build it on sprint 6's drainage layer. The old channel dries, the new one carries the water, and a new floodplain becomes farmland. A route can open or close with it.
- Preview the new course, the land it would water and dry, and the mana cost before the player commits. Make it costlier than the weather tools, and log its cost and limits (how far a river can be moved).
- **Consequences come due.** A moved river can flood its new plain in a wet year, or leave a people who depended on the old channel short of water, years or decades later. At least one such chain shows in the record, traced from the act to the consequence.

### 5. Myths: the invisible god's fingerprints

- When a player's act visibly turns a people's fortunes (a rain that ends a famine, a river that moves, a flood the player didn't stop), that people may remember it as a story: a myth, told in their chronicles, with the place and the event it grew from.
- A myth changes one thing the people do, in a way the player can trace: for example, they settle near the river they think blessed, or avoid a valley they think cursed.
- Treat this as the first narrow slice of the longer-term world-memory direction: preserve a clear causal link from the player's act and the resulting event to the myth and its behavioral effect. Keep the implementation simple and explainable; do not turn this into a general-purpose history or cultural-memory system in Sprint 7.
- **Nobody learns the god exists and nobody worships it** (design notes, the pitch). A myth is about the river, the rain or the valley, never about the player. Keep the rule simple and explainable, and log it.

### 6. Playtest the Part 2 opening

- This is the review's closing experiment. Walk the sprint's test through by hand, then ask a few people who haven't read the design notes to play from the start of Part 2 if any are available.
- Watch whether they reach a crisis between peoples, predict what it will do, answer it through geography, and want to see what happens next. Record when they pause, speed up, act, read the chronicles, or say they don't know what to do. If nobody else is available, say so.
- Update the retention hypothesis from sprint 6's report with what this sprint learned. Separate what players did from your reading of it.

## Out of scope

These are planned, but not this sprint:

- Technology and ideas spreading, culture and ideology beyond the one myth rule, politics, and states.
- Cities and city-scale zoom, and the block-by-block question.
- More terrain powers (a single volcano, regional climate) beyond the river.
- Detectors that automate what the player has mastered, and rewards that bend the geography pillar (a genius mind).
- Disease, and the rest of the civilization-era powers.
- Balancing the full reward economy and the scoreboard across a playthrough.
- More than one intelligent species.
- Tectonics, clouds that feed back on the climate, changes to the locked planet, and the cinematic mode.
- Part 1 balance: presets, runaways and acts. Carry those review items forward.

## Decisions this sprint builds on

- **Everything happens through geography.** You shape the stage, never the actors. Peoples, trade, raids and myths emerge from the land and the player's acts on it.
- **No placing ideologies or cultures.** A people's way of life comes from its land.
- **The invisible god.** The player's acts leave fingerprints on culture, but nobody learns the god exists or worships it.
- **Living chronicles** are the hint system, and some voices mislead (design notes).
- **Powers scale with the timescale.** The river is the first power of the early-intelligence era; continents and planet-scale settings stay locked.
- **Everything on screen comes from the simulation,** and **facts first, then distort**: model the real mechanism, then bend it for play and log each bend with the real value and the reason.

## Decisions to record

Pick feasible values, record each in the decision log with its reason, and put the ones Connie should weigh in the report's review list:

- When a group becomes a distinct people, and what counts as a barrier.
- The ways of life and how they derive from the land.
- The goods, their sources, route costs, and when contact turns to trade or to conflict.
- How voices are chosen, how many show at once, and how often a voice misleads.
- The river tool's cost, reach and limits.
- The myth rule: what an act must do to become a myth, and the one behaviour it changes.
- Any new mana triggers, and changes to sprint 6's numbers.

## Carry-forward work

Don't block on these; carry the unanswered ones into this sprint's review list so they stay in front of Connie:

- Sprint 6's review list, including the people model proposed in the design notes and the scoreboard's definitions.
- Sprint 5's review list.
- The still-open items from sprints 2, 3 and 4, as sprint 6's report carries them.

## Hard constraints

- **Branch and pull request:**
  - Work only on a branch, never on `main`. If you were started on `main`, create `t3/sprint-7-peoples-apart` first.
  - Commit small and often with clear messages, and push at the end of each phase. Don't rewrite history.
  - When the work is done, use the `full-stop` skill to take it to a pull request into `main` that is ready to merge: description written, checks passing, review feedback addressed. **Don't merge it.** Connie merges. Put the pull request link at the top of the report.
- **Architecture:**
  - `sim/core` is pure C++17 with no Godot includes. Peoples, contact, the chronicles' selection, the river tool and myths live there, with native tests. Godot only draws and lays out text the core chose.
  - `sim/bindings` is thin: it converts types and forwards calls.
  - Per-cell data lives in flat arrays indexed by dense cell id.
  - Godot reads immutable snapshots and sends commands.
  - No simulation logic in GDScript.
- **Determinism:** the same seed and the same recorded commands give identical state, including which voices speak and which myths form. Only the simulation's own seeded randomness is allowed, never global randomness.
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
- **Performance:** 60 fps at the 1% low at 2560 × 1440 at every society-era speed, with several peoples, routes, rivers and chronicles on screen, and a 30 Hz sim tick inside its 33 ms budget on the reference machine.
- **Backwards compatibility is not a priority.** Breaking changes are fine. Bump the save version when the format changes, and refuse an old save with a clear message rather than crash or load it wrong. See "Development principles" in [docs/README.md](../README.md).

## Working method

- **Phases:** write a plan in `docs/sprints/07-peoples-apart-plan.md` with a phase table, riskiest first. Peoples diverging and contact are the riskiest; prove them in tests before building the chronicles and myths on them. Each phase ends with tests passing, the build green, a commit, a push and an updated phase table.
- **Tests:** write them with the code. For each change, state the observable behaviour and the regression risk, and test both. For example: two groups behind a mountain range become two peoples and one across open plain doesn't; a people with surplus trades with a hungry neighbour along an easy route and not across a desert; a moved river dries its old channel; the same seed and commands give the same voices and myths.
- **Look at it:** take screenshots in True colour of two peoples and the land between them, a route, a raid's aftermath, the chronicles at close zoom and a river before and after it moves, and get an independent review of whether a new player could read them.
- **Decision log:** whenever you decide something the documents leave open, add a dated line to the decision log in `docs/technical-design.md` with the reason, and update the relevant section.
- **If stuck:** after a few honest attempts, record the problem in the report, put in the simplest workable stand-in, and move on.
- **Measure, don't guess:** report performance as numbers, with the machine they came from. Don't claim a result you didn't run.
- **Skills:** use the planning, verification, debugging and review skills available to you. Finish with an adversarial review of your own diff and fix what it finds.
- **Questions for Connie:** anything that truly needs Connie goes in the report's review list. Pick a reasonable default and continue.
- **Docs:** update `README.md`, `docs/architecture.md`, `docs/technical-design.md`, `ROADMAP.md` and [the sprint status page](README.md). Remove from the roadmap what this sprint completed. Design decisions go in `docs/design-notes.md`; work plans stay in this folder.

## Definition of done

- `scons`, `scons tests` and the smoke test pass from a clean checkout.
- The test for this sprint can be walked through by hand, and the report says which steps were checked by a person and which only by script.
- Geography splits the species into distinct peoples whose ways of life follow from their land.
- Peoples that meet trade or fight for reasons the player can trace to geography, and it shows on the land and in the record.
- The chronicles give voices with causes on the land, many voices mark the real bottleneck, and some voices mislead in ways that can be explained afterwards.
- The player can move a river with a preview, and its consequences, including at least one that comes due later, play out and show in the record.
- At least one of the player's acts becomes a myth that changes what a people does, and nobody learns the god exists.
- The benchmark holds 60 fps at the 1% low at every society-era speed, or the report says by how much it misses and why.
- The report is `docs/sprints/07-peoples-apart/REPORT.md`, in the same honest style as the earlier reports, with the playtest record, the updated retention hypothesis, a review list for Connie (including the carried-forward items) and a "For Connie to try" list.
- A pull request into `main` is ready to merge and is not merged.
