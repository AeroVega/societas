## What Societas is

- `docs/vision.md` decides the product's direction (Connie, January 1, 2027): an explorable alternate-history simulator. Shape a planet, let its peoples evolve, then go and see what emerged and why. Where another document disagrees with it, that document is history.
- Retired as product requirements: Mana, Acumen, goals, promises, challenges, quests, reward loops and society-management powers. Build nothing new on them. They still run behind **Options > Management layer (retired)**; `docs/sprints/simulation-first.md` says what goes when, and what to keep from each.
- What a person may change after the age of life is not decided. Watching is the default. Do not delete useful environmental controls, and do not add new ones to Chronicles.
- Where the camera stands must never change what happens in the world.
- Branch from `main` and open pull requests against it for simulation-first development. Preserve `archive/game-era` as the historical game snapshot; do not develop on it.

## Work with the user

- Treat the user's stated goal as direction. Make reasonable assumptions and continue with authorized, reversible work instead of waiting for routine confirmation.
- Keep the user unblocked unless the user explicitly chooses to gate the work, a decision requires their input, or an action needs approval, credentials, or authority.
- State material assumptions and let the user correct them.

## Writing

- Write clearly, directly, and factually. Prefer ordinary words, active voice, and specific statements.
- Avoid filler, generic conclusions, praise openers, and chatbot closers.
- Preserve the author's meaning, voice, evidence, and qualifications.
- Use consistent names for the same thing. Use the project's actual names for files, commands, flags, and concepts.

## Engineering

- Follow `docs/development-guide.md` for player-focused development and proportionate verification.
- `docs/architecture.md` has the code layout and the build, test and CI commands.
- Read the matching section of `docs/working-notes.md` before building, testing, comparing builds or changing saves, simulation rules or drawing. Add what surprised you there, so that every agent sees it.
- Read the applicable project instructions and relevant code, contracts, and workflows before changing behavior. Understand current behavior before replacing it.
- Prefer the smallest complete change. Keep one source of truth, reduce needless layers and state, and preserve useful boundaries and external contracts.
- Validate untrusted data at system boundaries. Design state-changing operations to recover safely from retries and partial completion.
- Optimize for people who use and maintain the result.
- When a correction reveals a recurring failure, prefer a structural safeguard such as a check, type, or script over another broad instruction.

## Project roadmap

- Use `ROADMAP.md` for long-term ideas and milestones that serve `docs/vision.md`, ordered by a loose sense of priority without deadlines or step-by-step implementation plans.
- Keep achieved goals and milestones out of `ROADMAP.md`; remove them when complete. Retain ongoing practices and directions there.

## Fast feedback

- In a new git worktree, run `tools/setup-worktree.ps1` before the first build. It copies the compiled `godot-cpp` from the main checkout in seconds; compiling it again takes about 9 minutes. T3 Code runs it when it creates a worktree, and running it twice is harmless.
- While iterating on the simulation, build the tests and run only the affected ones from the repository root: `build/sim_tests.exe -tc="<name pattern>"`. For the whole suite use `tools/native-tests.ps1`, which runs it in parallel parts, not `build/sim_tests.exe` alone.
- Run the Godot stage that covers the change: `tools/smoke-test.ps1 -Only smoke`, `opening` (title, new game, formation film) or `flow` (the play scene: time, undo, saves). Add `-NoBuild` only when the extension is current.
- When a test stage prints `SLOW`, it took over 1.5 times its usual time (`tools/stage-times.json`). Rerun it with nothing else running; if it is still slow, fix or report the cause, and do not just raise the number.
- Run work that may take more than a few minutes in the background and wait for its completion notice instead of sleeping. A loop that polls a log must also stop when the process exits or reports failure.
- While tuning a picture, capture only the view being changed (`tools/settlement-shots.ps1 -Only <name prefix>`); capture the wider set once the change settles. A launch with a loaded save costs far more than an extra view (about 18 s against 2 s), so put every view you need from a save in one run. Keep the `TIMING` lines in capture output: they show where the time went.
- Local builds automatically share a persistent `SCONS_CACHE` across worktrees (`%LOCALAPPDATA%\societas\scons_cache`), scale down `-j` and `native-tests.ps1 -Workers` when another build, test or Godot run is active, and serialize windowed captures and benchmarks on a local GPU lock (`Local\SocietasGpuLock`). Let queued runs wait rather than bypassing the lock for measurements.
- Keep thread context compact and warm: split long sprints at natural boundaries (implementation, visual polish, review) into a fresh thread instead of carrying 200k+ tokens past 300 turns, and avoid leaving a heavy thread idle across a 5-minute prompt-cache TTL while waiting on full captures or benchmarks.
- Match model tier to the work and spread concurrent load across providers: reserve heavy reasoning models for planning, simulation design and final review, and use lighter models for mechanical edit/test/capture loops so parallel threads do not hit one provider's usage limit together.

## Verification and handoff

- For significant changes, define the observable outcome and likely regression risks before implementation.
- Choose checks that can show whether the changed behavior works. Inspect the complete diff before handoff.
- Treat failed, noisy, unavailable or inconclusive checks as evidence to report, not a mandate to keep trying until they pass. Investigate with a bounded, relevant check; stop when further attempts lack a distinct hypothesis or exceed the task's agreed limits. Preserve failures and conditions in the handoff, including failed attempts before a passing retry.
- Do not weaken tests, reduce game quality, delete data, alter the machine or stop unrelated processes to obtain a passing result. Protect existing work and player data. Ask before an action that would discard another person's work or change their environment.
- Performance targets guide decisions; an inherited miss or an untrustworthy measurement does not authorize harmful changes. Follow the retry and optimization limits in `docs/sprints/README.md`, including across agent handoffs.
- Report what changed and why, checks actually run and their results, known limits, and remaining work.
