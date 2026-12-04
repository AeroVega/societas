# Sprint 4 (DRAFT, not ready to send)

> **Status: draft for Connie's review.** Sprint 3 is merged and built every item of its direction, but nobody has played it yet. Before sending this to an agent:
>
> 1. Play the sprint 3 build, and answer its review list where you can, so "Follow-ups from sprint 3" can carry your answers.
> 2. Pick the scope from "Candidates", and delete the rest.
> 3. Answer the questions under "Decide before sending", or move them to the report's review list.
> 4. Rename this file to `04-<short-name>.md`, remove this box and the DRAFT in the title, and fill in the branch name.
>
> Everything below comes from decisions already in [design-notes.md](../design-notes.md) and [ROADMAP.md](../../ROADMAP.md). Nothing here is a new feature or a new number.

You are building sprint 4 of **Societas**, a real-time god game on a planetary scale. This file is your brief, and it is self-contained: read it, then read the files listed under "Read first", and start. The project owner, Connie, has settled every design question this sprint needs. Don't stop to ask. Make sound decisions, write them down, and keep going. This is a long autonomous run: work through it in phases, verify as you go, and leave the repository building, passing its tests and launching.

Sprint 3 made the planet feel alive and gave the player a bigger hand ([prompt](03-living-planet.md), [report](03-living-planet/REPORT.md)). Sprint 4 follows up on it and takes the next steps on milestones 1, 2, 3 and 7 of the roadmap.

## Follow-ups from sprint 3

Sprint 3 built all six items of its direction, so nothing carries over unbuilt. What follows from it:

- **Connie's answers to the sprint 3 review list,** once given: the illustrative day and year, the runaway thresholds and stages, the acts' sizes, the best-bay weight, and whether new planets start with a moon ([sprint 3 report](03-living-planet/REPORT.md), "Decisions and distortions for your review").
- **Balancing the acts and the runaways from play:** how hard a planet must be pushed before it tips, and how a hard preset should feel. Sprint 3 left every preset combination starting calm; the direction allows hard presets that need saving. (Roadmap, milestone 3; design notes, "Losing: runaway Venus and Mars".)
- **The moon's longer reach:** its pull slowly lengthening the day, which sprint 3 did not model. (Design notes, "Shaping the young planet"; roadmap, milestone 3.)

## Candidates

Each is a decided design item that sprint 3 was not asked to build.

1. **The scoreboard before a society exists.** The three dials are live from the barren rock and read for the era: population is how much of the planet can support life, prosperity of the poorest is how livable the harshest regions are, and happiness is climate stability. Each dial keeps its name, with a line saying what it measures right now. (Design notes, "Scoring, rewards and consequences".)
2. **Fast-forward to the next milestone.** Time rushes until something interesting happens, starting with first life. (Design notes, "Timeline and chapters" and "Platform and core loop".)
3. **The end of the design phase.** When first life appears, many of the planetary settings lock in as the game moves into the next chapter. (Design notes, "Timeline and chapters". Which settings lock is an open question below.)
4. **The rest of the sprint 2 review list,** if Connie has answered it by then: the presets, the distortions, the templates and True colour's tones ([sprint 2 report](02-planet-you-can-shape/REPORT.md), "Review list for Connie").
5. **Tectonics, the start of milestone 2,** if the follow-ups are small. This is the largest candidate: tectonics feeding the land, moving continents over geological time, and a tectonics overlay. (Roadmap, milestone 2.)
6. **Clouds that feed back on the climate,** where today they are only a picture of where the air is wet and rising. (Roadmap, milestone 2.)

## Decide before sending

These are open in the design notes. Answer the ones the chosen scope needs.

- Which planetary settings lock in when first life appears, and which stay open in later chapters?
- Does "acts instead of sliders" cover every slider, including the orbit nudge?
- The first-life questions: the timescale, a little luck, vents on frozen planets, what the cells do after first life, and the green ring.

## Decisions this sprint builds on

- **Facts first, then distort.** Model the real mechanism and know the real numbers first. Then bend them as far as play needs, and log every distortion with the real value and the reason. See "Science: facts first, then distort" in the design notes.
- **Everything happens through geography.** Every power works through the physical world: you shape the stage, never the actors.
- **Everything on screen comes from the simulation.** Green means life, True colour is the default view, and hexes are never visible outside developer mode.
- **The early eon is a design phase,** and the opening is a habitability puzzle with live odds.
- **Steering toward a living planet:** presets choose the difficulty; nudge, don't block. Since sprint 3, hard presets may produce planets that need saving.

## Read first, in this order

1. `AGENTS.md`: the always-on working rules for this repository. Follow them.
2. `docs/sprints/03-living-planet/REPORT.md`: what sprint 3 built, how to run it, its measured costs and its known issues.
3. `docs/technical-design.md`: the binding specification. Entries marked **Decided** are fixed. Entries marked **Proposed** are the working plan. The decision log at the end records everything decided while building.
4. `docs/design-notes.md`.
5. `docs/architecture.md`, `ROADMAP.md` and `README.md`.

## Hard constraints

These carry over from sprint 2's brief, except that old saves no longer have to load (Connie, Dec 4, 2026).

- **Branch and pull request:**
  - Work only on a branch, never on `main`. If you were started on `main`, create `t3/sprint-4-<short-name>` first.
  - Commit small and often with clear messages, and push at the end of each phase.
  - Don't rewrite history.
  - When the work is done, use the `full-stop` skill to take it to a pull request into `main` that is ready to merge: description written, checks passing, review feedback addressed. **Don't merge it.** Connie merges. Put the pull request link at the top of the report.
- **Architecture:**
  - `sim/core` is pure C++17 with no Godot includes.
  - `sim/bindings` is thin: it converts types and forwards calls.
  - Per-cell data lives in flat arrays indexed by dense cell id.
  - Godot reads immutable snapshots and sends commands.
  - No simulation logic in GDScript. See sections 2 to 4 of the technical design.
- **Determinism:** the same seed and the same recorded commands give identical state. Only the simulation's own seeded randomness is allowed, never global randomness.
- **Build and run** (PowerShell, from the repository root):
  - `tools/build.ps1 -Tests` builds the extension and runs the native tests.
  - `tools/smoke-test.ps1` runs the headless Godot check.
  - `tools/run-demo.ps1` builds if needed and opens the game.
  - `tools/benchmark.ps1` runs the frame-rate benchmark.
  - `tools/screenshots.ps1` regenerates the screenshots.
  - `tools/common.ps1` finds Godot and SCons. Never hard-code the Godot path, and never write into the Godot install folder.
- **Platform:** Windows, MinGW-w64 g++, SCons through Python. Don't install system software. Python packages through pip are fine for tool scripts.
- **Never lose the user's work:** don't delete files you didn't create, and don't run destructive git commands.
- **Dependencies and assets:** prefer no new dependencies. Binary assets go through Git LFS. Prefer generating things in code over adding binary files.
- **The 60 fps floor holds at every time speed,** including 1 million years per second. A 30 Hz sim tick stays inside its 33 ms budget on the reference machine.
- **Backwards compatibility is not a priority.** Breaking changes are fine: save formats, settings files and interfaces may change, and old saves don't need to load. Don't write migrations or version fallbacks for old builds. Bump the save version when the format changes, and refuse an old save with a clear message rather than crash or load it wrong. See "Development principles" in [docs/README.md](../README.md).

## Working method

- **Phases:** write a plan in `docs/sprints/04-<short-name>-plan.md` with a phase table, riskiest first. Finish and verify each phase before starting the next. Each phase ends with tests passing, the build green, a commit, a push and an updated phase table.
- **Tests:** write them with the code, not after. For each change, state the observable behaviour and the regression risk, and test both.
- **Decision log:** whenever you decide something the documents leave open, add a dated line to the decision log in `docs/technical-design.md` with the reason. Update the relevant section too.
- **If stuck:** after a few honest attempts, record the problem in the report, put in the simplest workable stand-in, and move on. A thin working feature beats a stuck perfect one.
- **Measure, don't guess:** report performance as numbers, with the machine they came from. Don't claim a result you didn't run.
- **Skills:** use the planning, verification, debugging and review skills available to you. Finish with an adversarial review of your own diff and fix what it finds.
- **Questions for Connie:** anything that truly needs Connie goes in the report's review list. Pick a reasonable default and continue.
- **Docs:** update `README.md`, `docs/architecture.md`, `docs/technical-design.md` and `ROADMAP.md`. Remove from the roadmap what this sprint completed. Keep sprint plans out of `docs/design-notes.md`: design decisions go there, work plans go in this folder.

## Definition of done

- `scons`, `scons tests` and the smoke test pass from a clean checkout.
- The outcome can be walked through by hand, and the report says which steps were checked by a person and which only by script.
- The benchmark holds 60 fps at the 1% low at 2560 × 1440 at every speed, or the report says by how much it misses and why.
- Every author decision above is honoured. Every new technical decision is in the decision log.
- The report is `docs/sprints/04-<short-name>/REPORT.md`, written in the same honest style as the earlier reports.
- A pull request into `main` is ready to merge and is not merged.
