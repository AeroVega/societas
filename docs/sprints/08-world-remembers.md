# Sprint 8: a world that remembers

You are building Sprint 8 of **Societas**, a real-time god game about shaping a planet and guiding, indirectly, the societies that emerge on it. This brief is self-contained: read it, then read the files under **Read first**, and start. Make sound decisions, write them down, and keep going; don't stop for routine clarification. Work in phases, verify as you go, and leave the repository building, passing its tests and launching.

**Branch:** `t3/sprint-8-world-remembers`. **Plan:** `docs/sprints/08-world-remembers-plan.md`. **Report:** `docs/sprints/08-world-remembers/REPORT.md`.

Sprint 6 made Part 2 a repeating loop: the land feeds a people, weather tests them, the game warns of trouble, the player answers through weather, and a record traces cause and consequence. Sprint 7 added distinct peoples, contact, chronicles, river moves and a myth rule that can change where people settle. Sprint 8 makes one such story readable in the world itself: people remember an event, adapt without player orders, and leave a lasting mark on a place.

**Start only after Sprint 7 is complete.** Read its final report and plan first. When either differs from its kickoff brief, the report wins. Carry forward its known issues and review questions; do not assume planned features landed as written. Before extending anything, reproduce one existing Sprint 7 chain on a known seed. Check how far its myth, settlement and presentation rules already take you. If the chain is hard to follow, fix the smallest gap that blocks it; don't turn this into a general Part 2 polish sprint.

**Owner playtest:** Connie reports at least an hour of hands-on play on Windows build [`276cb25`](https://github.com/AeroVega/societas/commit/276cb258a66e1229e6713cdb585e75ad5bd3f83c). The specific route and observations have not yet been logged. Treat this as owner exploration, separate from Sprint 7's scripted runs and from an uncoached first-time player test.

## Read first, in this order

1. `AGENTS.md` and the current instructions for this repository.
2. `docs/sprints/07-peoples-apart/REPORT.md` and `docs/sprints/07-peoples-apart-plan.md`.
3. `docs/sprints/06-first-society-loop/REPORT.md` and `docs/sprints/06-first-society-loop-plan.md`.
4. [The Dec 5 game-direction review](../reviews/game-direction-review-2026-12-05.md), especially world memory, the Great Flood example, historical traces, and its guardrails.
5. `docs/technical-design.md` and `docs/design-notes.md`, especially the geography pillar, living chronicles, the invisible god, world legacy, and the Part 2 loop.
6. `ROADMAP.md`, [the sprint status page](../README.md), `docs/architecture.md`, and `README.md`.

## Why this sprint

Sprint 7 is intended to make society more than one people: geography separates peoples, contact follows from their needs and routes, and their chronicles and myths give the player clues and stories. Sprint 8 should make a story survive its first telling. A record can say that a flood happened; a remembered flood should also change how later generations use the valley, and the place should still show that change long after the original witnesses are gone.

The Dec 5 review sets the long-term direction: Societas is a world-history generator disguised as a planetary sandbox. The world should carry visible evidence of its past. Sprint 8 is the first playable proof of that direction. The flood is a model, not a list of required features: one intervention might save a harvest now while making a settlement more vulnerable later. Show the resulting adaptation on the map first; use the record or chronicles to explain what the player can already see. The point is to give the player a reason to watch what happens next, not to reward disaster or require them to save a particular people. Keep this sprint to one coherent, playable chain with an observable result. Do not build a general history archive, historical viewing mode, legacy score, or several parallel memory systems.

## Direction decisions from the owner review

- Let consequences determine what lingers. A single dry summer can fade quickly; repeated smaller events can build up and change behavior, even if no one event would do so alone. Carry that principle forward; Sprint 8 does not need to add or tune a general accumulation system.
- A physical trace can outlast the story's prominence. For Sprint 8, leave one trace visible on the map after the immediate event has passed. Make that trace selectable as an artifact and surface a short, optional clue through the existing record or chronicles. The clue should help the player understand the place, not count toward a collection. Do not keep story text on screen or add a new history interface to prove memory.

### Carry forward after Sprint 8

- People carry learned habits when they move; places keep physical evidence. Newcomers can learn from the place without automatically inheriting its former inhabitants' habits.
- When testing attachment to a homeland, start with one effect: a people that lived there a long time can be more inclined to resettle there if conditions allow. Attachment can pull them back while experience still teaches them to avoid hazardous ground. Defer visits, rituals and other reasons to return without settling.
- A split should follow sustained loss of contact and locally transmitted habits diverging, not distance alone. Make the cause visible: contrast a long but active river corridor with a shorter mountain crossing where contact fades and behavior diverges. The map should give the player evidence; the chronicle can confirm it.
- Reunification is possible but harder than separation. Contact and trade can resume without shared identity. Test whether sustained exchange and shared practice can eventually bring groups together, and whether players can distinguish renewed contact from reunification. Do not add either mechanic in Sprint 8.
- Fight as history, not a tally: a raid is an incident, while a war is an ongoing conflict the player can recognize and follow live. Test one visibly unfolding contest with an uncertain outcome before widening combat scope. Later traces should enrich the story, not be the only way to learn that war happened. Preserve indirect control.
- Owner playtest on `276cb25`: settlement halos distinguish individual settlements but make it slow to read where one people's lands end and another's begin. Prototype map boundaries before tackling live war presentation. Show well-established areas clearly and avoid inventing hard borders in unsettled or mixed areas. Test whether a player can tell at a glance which places belong with which people. Do not add territorial simulation in Sprint 8.
- As artifacts age, the available account can become incomplete or uncertain while the physical evidence remains. Show what is known without inventing missing details. Defer general rules for fading or partial records until after Sprint 8; provide a clear causal clue for the sprint's one trace.

## The test for this sprint

Starting from a committed default world and a known seed, play through a consequential local event and follow the place for generations. A player unfamiliar with the design notes should be able to:

- See an event emerge from the interaction of geography, weather or society, and (where relevant) a player intervention.
- Find the event's cause and consequences in the existing record and chronicles.
- See later inhabitants adapt from experience without the player directly instructing them.
- Recognize a persistent, simulation-caused change to the affected place, and explain why it is there.
- See one later consequence that makes the adaptation matter, such as less exposure to the next flood.

Use the Sprint 7 system that offers the clearest working foundation. Start with a flood and the existing settlement response. If a different existing event gives a smaller, reliable chain, explain the choice in the plan. Use a known seed or a prepared test save to make the walkthrough repeatable; do not script the outcome into normal play.

## Scope

In priority order. Items 1 and 2 are the sprint's core; item 3 makes the result playable and reviewable; item 4 closes it.

### 1. One complete memory-to-world chain

- Choose one consequential event already supported by the simulation, ideally a flood made worse or better by the player's river or weather intervention.
- Trace it from cause to immediate effect using the existing event, record and chronicle systems. Reuse those systems where possible; do not create a parallel event framework.
- Reuse Sprint 7's myth state and settlement behavior if they can express the change. Extend them only where the chain needs it. Do not add a second memory store.
- Show one practical adaptation that outlasts the original witnesses, preferably a change in settlement placement. Document when the effect ends. Do not add migration, succession or social systems to prove persistence. Inhabitants adapt on their own; the player changes conditions, never orders behavior.

### 2. A visible historical trace with consequences

- Show a lasting change at the affected place that comes from the event and the resulting behavior: for example, an abandoned settlement footprint, a settlement moved to higher ground, raised foundations, changed land use, or a route that shifts.
- The trace must be backed by simulation state, deterministic for the same seed and commands, saved and loaded correctly, and readable at the zoom where the player encounters it.
- Let the trace matter later: it should protect against one risk, expose the people to another, change access to a resource or route, or leave an opportunity that later inhabitants can use.
- Keep the visual language legible and restrained. Prefer extending existing settlement, terrain and history presentation over adding a new mode or asset system.
- If full architecture or terrain changes are too large for a trustworthy first slice, use the smallest visible proxy already supported by the game and record the limitation. Do not substitute random decoration or a text-only history entry for a world change.

### 3. Make the story understandable in play

- Connect the immediate event, the remembered experience, the behavioral adaptation and the visible trace in the existing record or chronicles. A player should be able to inspect the trace and find what caused it.
- Make the trace readable in one existing map view. Use the existing record or chronicles to explain the connection, not a new panel or a long explanation.
- Keep the ordinary Part 2 loop playable. New memory behavior must create an understandable trade-off or new possibility, not just more events or more warnings.
- Try the route in the Windows build if available. Give an uncoached tester the starting point, not the explanation. Ask: “What changed? What caused it? What made you think that?” Record observations separately from interpretation. If no human playtest was possible, say so and provide the exact steps for Connie.

### 4. Learn and hand off

- Update the Sprint 7 retention hypothesis with what this chain adds: does seeing the world remember make the player more attached and curious about what happens next?
- Record the chain's observable outcome with screenshots or a short capture, and include the starting seed, commands and time span needed to reproduce it.
- Carry forward unresolved decisions from Sprints 5, 6 and 7, plus the open review items from earlier sprints. Defer questions that do not affect this work, with a reason.

## Out of scope

- A complete civilization lifecycle, full cultural or technological simulation, or many kinds of collective memory.
- A general-purpose world-history database, historical timeline mode, or new presentation lens.
- A world-legacy formula, score, rewards or balancing pass. Legacy dimensions in the review and design notes are candidate directions, not approved scoring rules.
- A complete procedural architecture or biome asset pipeline. Reusable, simulation-driven visual families can follow after the memory chain is proven.
- Rewarding collapse, conflict, catastrophe, raw counts or event spam. A peaceful, thriving society must be able to create meaningful history too.
- Direct player orders to inhabitants, placing cultures or ideologies, or making anyone aware of the god.
- Tectonics, changes to the locked planet in Part 2, solar-system expansion, or unrelated Part 1 balance work.

## Decisions to record

Choose the smallest workable values and record each decision, its reason, and any deliberate distortion in `docs/technical-design.md`. Put decisions Connie should review in the report:

- Which event starts the chain and what makes it consequential enough to remember.
- What experience is retained, by whom, and how it persists through generations or movement.
- Which behavior changes, what evidence drives that change, and its limits or decay.
- Which world trace represents the adaptation, how it is stored and rendered, and what later consequence it has.
- How the player can trace the final state back to the initiating event.
- Any necessary save format change and how older saves are clearly refused.
- The performance and visual-detail trade-offs of retaining historical state.

## Hard constraints

- **Branch and pull request:** work on `t3/sprint-8-world-remembers`, never `main`. Commit small, clear changes and push at the end of each phase. Do not rewrite history. Finish with a pull request into `main` that is ready to merge and not merged; put its link at the top of the report.
- **Architecture:** `sim/core` remains pure C++17 with no Godot includes; simulation decisions and history state belong there with native tests. `sim/bindings` converts types and forwards calls. Godot draws immutable simulation snapshots and sends commands; do not put simulation logic in GDScript.
- **Determinism:** the same seed and recorded commands produce the same memory, adaptations and traces. Use only the simulation's seeded randomness.
- **Build and run:** use `tools/build.ps1 -Tests`, `tools/smoke-test.ps1`, `tools/run-demo.ps1`, `tools/benchmark.ps1` and `tools/screenshots.ps1` from PowerShell at the repository root as appropriate. Use `tools/common.ps1` to locate Godot and SCons; never hard-code the Godot path or write into its install folder.
- **Platform:** Windows, MinGW-w64 g++, SCons through Python. Do not install system software. Python packages through pip are fine for tool scripts.
- **Protect user work:** do not delete files you did not create or run destructive git commands. Tool runs save only under `user://tool_saves/`, never the player's save folder.
- **Dependencies and assets:** prefer no new dependencies. Binary assets go through Git LFS. Prefer code-generated or reusable assets over new one-off binaries.
- **Performance:** preserve 60 fps at the 1% low at 2560 × 1440 and keep a 30 Hz simulation tick within 33 ms on the reference machine. Measure the historical-state path at a representative late-game population and report any regression honestly.
- Backwards compatibility is not a priority. If the save format changes, bump its version and refuse an old save with a clear message rather than crash or load it incorrectly.

## Working method

- Begin with a plan in `docs/sprints/08-world-remembers-plan.md`, with a phase table ordered by risk. Prove the event-to-memory-to-adaptation rules in core tests before building their presentation.
- For each change, state the observable behavior and likely regression risk, then check both. Cover deterministic replay, save/load continuity, a trace appearing only when its cause occurs, an adaptation that changes behavior, and the later consequence. Include at least one counterexample where the event or evidence is insufficient to trigger memory.
- Capture the same place before the event, after its immediate effect, after inhabitants adapt, and generations later. Review whether a new player can tell what changed and why.
- Keep `docs/technical-design.md` and `docs/design-notes.md` current when the implementation resolves open questions. Add dated decision-log entries for decisions left open by the documents.
- Measure performance at the representative late-game state. Report machine, build, settings and actual results; do not claim an unrun benchmark.
- If the chain cannot be completed within this scope, report exactly which link is missing and the smallest follow-up. Do not buy a complete-looking demo with scripted outcomes or decorative traces.
- Finish with an adversarial review of the diff and fix the issues it finds.
- Questions that truly need Connie go in the report's review list. Choose a reasonable default and continue.
- Update only documentation that the delivered behavior makes inaccurate. Remove only roadmap items this sprint actually completes.

## Definition of done

- `scons`, `scons tests` and the smoke test pass from a clean checkout.
- A deterministic scenario demonstrates a consequential event, collective memory, a changed behavior and a persistent, visible world trace with a later consequence.
- Save/load preserves the memory and trace, and old saves fail clearly if the format changed.
- A counterexample proves the behavior and trace do not appear without sufficient cause or accumulated experience.
- The player's intervention changes conditions, never directly commands inhabitants.
- The same run can be inspected in the record or chronicles and on the map, from the initial event through the later trace.
- The benchmark reports representative late-game 1% lows and simulation tick time, with any regression and cause stated.
- The report is `docs/sprints/08-world-remembers/REPORT.md`, in the style of earlier reports, with the playtest record, updated retention hypothesis, open decisions, carried-forward review items, and a **For Connie to try** list.
- A pull request into `main` is ready to merge and is not merged.
