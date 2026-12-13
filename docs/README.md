# Documentation

Read these as the project's current sources of truth:

- [Design notes](design-notes.md): product direction, confirmed principles and open design questions.
- [Roadmap](../ROADMAP.md): long-term goals that remain to be explored or built.
- [Technical design](technical-design.md): a short map of current code and durable technical boundaries.
- [Architecture](architecture.md): repository structure and code conventions.
- [Development guide](development-guide.md): player-focused development, verification and documentation practices, plus a benchmark-tool follow-up.
- [Graphics pipeline](graphics-pipeline.md): rendering constraints and asset workflow.
- [Ground kind](ground-kind.md): the decoration-only ground field the terrain and scenery read.
- [Creative review](creative-direction.md): the player's question, and the promises, Carry the Flame, the Third Path, the Spare Bowl and Acumen, with how to rebuild their playtests.
- [December 13 playtest](reviews/playtest-2026-12-13.md): the latest findings and a brainstorm of the next themes; [the next level](sprints/the-next-level.md) turns them into thirteen sprint assignments.
- [Direction review](reviews/game-direction-review-2026-12-05.md) and [follow-up](reviews/game-direction-follow-up.md): direction confirmed in early December and proposals from then.

The recent sprint reports and the shared direction for future sprints are in [sprints/README.md](sprints/README.md). Sprint reports preserve implementation history; current behavior belongs in code and product direction belongs in the design notes. [Engagement and retention ideas](sprints/engagement-and-retention-ideas.md) and open kickoff prompts are listed in the sprint index.

When a kickoff becomes a sprint, use its name rather than a sequence number in the brief, plan and report paths: `sprints/sprint-name.md` and `sprints/sprint-name-plan.md`, with captures in `sprints/sprint-name/`.

## Development principle

Backwards compatibility is not a priority while the game iterates. Prefer the best current design over migrations or compatibility shims for old builds. Refuse an unreadable save with a clear message rather than loading it incorrectly.
