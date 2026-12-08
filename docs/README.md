# Documentation

Read these as the project's current sources of truth:

- [Design notes](design-notes.md): product direction, confirmed principles and open design questions.
- [Roadmap](../ROADMAP.md): long-term goals that remain to be explored or built.
- [Technical design](technical-design.md): simulation specification and technical decisions.
- [Architecture](architecture.md): repository structure and code conventions.
- [Graphics pipeline](graphics-pipeline.md): rendering constraints and asset workflow.
- [Current direction review](reviews/game-direction-review-2026-12-05.md) and [follow-up](reviews/game-direction-follow-up.md): confirmed direction and proposals for future work.

The recent sprint reports and the shared direction for future sprints are in [sprints/README.md](sprints/README.md). Older sprint prompts, plans, reports and captured evidence have been removed; lasting decisions belong in the design and technical documents above. The next ideas, a visual pass and seasonal river fairs, are in [sprints/visual-pass-and-river-fairs.md](sprints/visual-pass-and-river-fairs.md); [engagement and retention ideas](sprints/engagement-and-retention-ideas.md) are in the same folder; the kickoff prompts for the next sprints, in two tracks, are listed in the same index.

When a kickoff becomes a sprint, use its name rather than a sequence number in the brief, plan and report paths: `sprints/sprint-name.md` and `sprints/sprint-name-plan.md`, with captures in `sprints/sprint-name/`.

## Development principle

Backwards compatibility is not a priority while the game iterates. Prefer the best current design over migrations or compatibility shims for old builds. Refuse an unreadable save with a clear message rather than loading it incorrectly.
