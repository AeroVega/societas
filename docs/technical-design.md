# Societas technical design

This is a short map of the current implementation and its durable boundaries. The code is the source of truth for behavior, formulas, limits and tuning. Product direction lives in [design notes](design-notes.md); repository structure is in [architecture](architecture.md); sprint reports preserve implementation history and measured results.

## System boundaries

- `sim/core` is the Godot-independent C++ simulation. `sim/bindings` exposes it through GDExtension. `game/` owns presentation, input and interface. See [architecture](architecture.md).
- `SimRunner` owns the simulation thread. The game sends commands and reads published snapshots; it does not mutate live simulation state. See `sim/core/include/societas/sim/sim_runner.h` and `sim/bindings/`.
- The planet uses a cached icosahedral hex-sphere. Grid geometry and neighbor rules live in `sim/core/include/societas/grid/hex_grid.h`; do not assume six neighbors or rectangular indexing.
- Simulation state and transitions live in `sim/core/include/societas/sim/` and the corresponding `sim/core/src/` files. Saves are versioned and validated by the core. Inspect the current save code before changing compatibility behavior.

## Durable design constraints

- The player changes physical conditions through geography. Once they choose a starting place at commit, they do not place or command people. Acumen is the one rare channel of direct influence: a Great Person born into a community, a rite or an envoy, each checked by the core when it is spent. Societies, contact and conflict emerge from simulation state.
- Part 1 edits the planet before commit. Commit locks planet-defining state and starts the eon history; Part 2 acts through local, paid interventions. The core enforces the transition.
- Part 1's tectonic plates are an editable map whose boundaries can rework terrain. They do not drift, and they freeze at commit. Part 2 events use a deterministic schedule rather than a stress simulation. See `sim/core/include/societas/tectonics/tectonics.h`, `sim/core/include/societas/sim/upheaval.h`, and [Restless Ground](sprints/restless-ground.md).
- The simulation is deterministic for a given seed and command history where the core promises replayability. Keep iteration order and random draws explicit; see `sim/core/include/societas/util/rng.h` and the native tests.
- Visible events and signals must follow simulation state. The product principles and current play direction are in [design notes](design-notes.md).
- Evaluate performance by its effect on play, using the reference setup when measurement is useful. Frame rates and 1% lows are diagnostic evidence, not pass/fail targets; `tools/benchmark.ps1` can measure them. Follow the bounded workflow in [shared sprint direction](sprints/README.md#shared-direction-for-future-sprints).

## Where to look

| System | Current source |
| --- | --- |
| Planet, presets, orbit and atmosphere | `sim/core/include/societas/planet/`, `orbit/`, `atmosphere/` |
| Climate and weather | `sim/core/include/societas/climate/` |
| Terrain, tectonics and hydrology | `sim/core/include/societas/terrain/`, `tectonics/`, `hydrology/` |
| Eons, start assessment and hardships | `sim/core/include/societas/sim/eon.h`, `start.h`, `hardships.h`; [The World's Hardships](sprints/the-worlds-hardships.md); [Where the Story Begins](sprints/where-the-story-begins.md) |
| People, economy, culture and records | `sim/core/include/societas/sim/`; sprint reports in [docs/sprints](sprints/README.md) |
| Geology and minerals | `sim/core/src/sim/geology.cpp`, the goods in `economy.h`; [Reading the Rock](sprints/reading-the-rock.md) |
| Promises, Carry the Flame, Acumen and Great People | `society.h` (`Promises`, `Flame`, `GreatPerson`), `sim/core/src/sim/flame.cpp`, `acumen.cpp`; [creative review](creative-direction.md) |
| Binding and rendering | `sim/bindings/`, `game/scripts/`, `game/assets/shaders/` |

## Decision records

This section retains stable links used by project documents. It is not a chronological log. Current behavior and exact values belong beside their implementation; reports explain why a feature was built and what was measured.

### The World's Hardships

`sim/core/include/societas/sim/hardships.h` and `sim/core/src/sim/hardships.cpp` define the survey. Start survival and placement rules are in `start.h` and `start.cpp`. The [sprint report](sprints/the-worlds-hardships.md) records the feature's design and verification.

### Where the Story Begins

The player chooses the starting place; the core checks its food and water floor and records the choice at commit. See `sim/core/include/societas/sim/start.h` and the [sprint report](sprints/where-the-story-begins.md).

### Restless Ground

Plates do not drift, freeze at commit, and Part 2 ground events use deterministic intervals. Exact values and rules are in the tectonics and upheaval headers; the [sprint report](sprints/restless-ground.md) records the rationale and measured checks.

### The Whole Planet

Groups have no cap and may settle any land they can reach and live on. The known land is the opening's disc round the homeland (up to 1,500 km) plus the land within 150 km of every lived-in place, and it only grows. Seafaring peoples with crowded ports send voyages to other shores. The close-up view still covers only the homeland's disc. See `people.h` and the [sprint report](sprints/the-whole-planet.md).
