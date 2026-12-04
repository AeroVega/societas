# Where the docs live

| What | Where | What goes in it |
| --- | --- | --- |
| Design notes | [design-notes.md](design-notes.md) | The game's design: pitch, pillars, decided design and open design questions. No sprint work plans. |
| Roadmap | [../ROADMAP.md](../ROADMAP.md) | What is still to build, by milestone, with sprint work in progress and parked ideas. Finished work is removed. |
| Technical design | [technical-design.md](technical-design.md) | The binding technical specification and the decision log. |
| Architecture | [architecture.md](architecture.md) | Repository layout and conventions. |
| Sprint status and handoff | [sprints/README.md](sprints/README.md) | Current status, completed work, major open work, immediate next steps and links to sprint artifacts. Check this before starting sprint work. |
| Sprint prompts | `sprints/NN-name.md` | The brief for a sprint. Check the sprint status page to see whether a prompt is ready, a draft or historical. |
| Sprint plans | `sprints/NN-name-plan.md` | The building agent's working plan and phase table. |
| Sprint reports | `sprints/NN-name/REPORT.md` | What the sprint built, how to run it, measurements, known issues and a review list for Connie. |

## Development principles

- **Backwards compatibility is not a priority** (Connie, Dec 4, 2026). The game is being built at an ambitious pace, and breaking changes are fine while it iterates: save formats, settings files, the simulation's interfaces and anything else may change without keeping old versions working. Don't spend effort on migrations, version fallbacks or compatibility shims for old builds, and remove them when they get in the way. Choose the best design for the game over staying compatible.

## Sprints

See the [sprint status and handoff](sprints/README.md) for what is done, what remains and the next steps. Detailed prompts, plans, reports and supporting materials are kept in `docs/sprints/`.
