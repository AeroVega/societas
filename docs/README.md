# Documentation

Read these as the project's current sources of truth:

- [What Societas is](vision.md): **the product's direction**, set January 1, 2027. It overrides every document below where they disagree.
- [Simulation First](sprints/simulation-first.md): the audit behind the new direction, what stays, retires and is rebuilt, and the next pull requests.
- [Design notes](design-notes.md): how the world, its life and its peoples were designed, and why. The parts about Mana, Acumen, promises and powers are history.
- [Roadmap](../ROADMAP.md): long-term goals that remain to be explored or built.
- [Technical design](technical-design.md): a short map of current code and durable technical boundaries.
- [Architecture](architecture.md): repository structure and code conventions.
- [The age of life](age-of-life.md): the journey from the first world to its first people, how the one continuous film plays, and how the simulation and the game share the work.
- [Legendary beasts](legendary-beasts.md): the nine giants, two or three of which each habitable planet has, how one comes to be, and what people make of it. **It gives the secret away.**
- [Legendary biomes](legendary-biomes.md): the nine extraordinary countries a planet may have, why each exists, its own animals, and the rules that place them. Two are built. **It gives the secret away.**
- [Street life](street-life.md): how a village close up shows what its people are living through, what each sign rests on and how to add one.
- [The technology web](technology-web.md): how knowledge arises, spreads, is refused and is lost: Connie's decisions, what phase 1 put in the game, the phases to come, a [scenario catalogue](technology-web/scenarios.md) and a wider draft of the web as data.
- [Research station](research-station.md): experiments run on a second machine: the work-unit protocol, the queue, campaigns and what they measure, the worker, how Tachi is protected and how to commission it.
- [Development guide](development-guide.md): player-focused development, verification and documentation practices, plus a benchmark-tool follow-up.
- [Working notes](working-notes.md): traps in editing, building, testing, comparing builds, drawing and Blender that have cost time before.
- [Graphics pipeline](graphics-pipeline.md): rendering constraints and asset workflow.
- [Ground kind](ground-kind.md): the decoration-only ground field the terrain and scenery read.
- [Creative review](creative-direction.md), retired: the earlier question of who pays for the world you want, and the promises, Carry the Flame, the Third Path, the Spare Bowl and Acumen, with how to rebuild their playtests.
- [December 13 playtest](reviews/playtest-2026-12-13.md): playtest findings and next themes.
- [December 24 playtest](reviews/playtest-2026-12-24.md): an earlier playtest report and the [plan that answered it](sprints/december-24-playtest-plan.md).
- [Direction review](reviews/game-direction-review-2026-12-05.md) and [follow-up](reviews/game-direction-follow-up.md): direction confirmed in early December and proposals from then.

Active forward-looking plans, ideas, and the shared direction for future sprints are in [sprints/README.md](sprints/README.md). Current behavior belongs in code and product direction belongs in [vision.md](vision.md).

When a kickoff becomes a sprint, use its name rather than a sequence number in the brief, plan and report paths: `sprints/sprint-name.md` and `sprints/sprint-name-plan.md`, with captures in `sprints/sprint-name/`.

## Development principle

Backwards compatibility is not a priority while the game iterates. Prefer the best current design over migrations or compatibility shims for old builds. Refuse an unreadable save with a clear message rather than loading it incorrectly.
