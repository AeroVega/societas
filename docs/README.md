# Documentation

Read these as the project's current sources of truth:

- [Design notes](design-notes.md): product direction, confirmed principles and open design questions.
- [Roadmap](../ROADMAP.md): long-term goals that remain to be explored or built.
- [Technical design](technical-design.md): simulation specification and technical decisions.
- [Architecture](architecture.md): repository structure and code conventions.
- [Graphics pipeline](graphics-pipeline.md): rendering constraints and asset workflow.
- [Current direction review](reviews/game-direction-review-2026-12-05.md) and [follow-up](reviews/game-direction-follow-up.md): confirmed direction and proposals for future work.

Active future sprint proposals are grouped in [next-four-sprints.md](sprints/next-four-sprints.md). Completed sprint prompts, plans, reports and captured evidence have been removed; lasting decisions belong in the design and technical documents above.

When a kickoff becomes a sprint, use its name rather than a sequence number in the brief, plan and report paths: `sprints/sprint-name.md`, `sprints/sprint-name-plan.md`, and `sprints/sprint-name/REPORT.md`.

## Development principle

Backwards compatibility is not a priority while the game iterates. Prefer the best current design over migrations or compatibility shims for old builds. Refuse an unreadable save with a clear message rather than loading it incorrectly.
