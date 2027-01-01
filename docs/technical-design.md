# Societas technical design

This is a short map of the current implementation and its durable boundaries. The code is the source of truth for behavior, formulas, limits and tuning. Product direction lives in [design notes](design-notes.md); repository structure is in [architecture](architecture.md).

## System boundaries

- `sim/core` is the Godot-independent C++ simulation. `sim/bindings` exposes it through GDExtension. `game/` owns presentation, input and interface. See [architecture](architecture.md).
- `SimRunner` owns the simulation thread. The game sends commands and reads published snapshots; it does not mutate live simulation state. See `sim/core/include/societas/sim/sim_runner.h` and `sim/bindings/`.
- The planet uses a cached icosahedral hex-sphere. Grid geometry and neighbor rules live in `sim/core/include/societas/grid/hex_grid.h`; do not assume six neighbors or rectangular indexing.
- Simulation state and transitions live in `sim/core/include/societas/sim/` and the corresponding `sim/core/src/` files. Saves are versioned and validated by the core (`Simulation::kSaveVersion`); saves from `Simulation::kOldestSaveVersion` on are read, older ones are rejected with an explicit version error.

## Durable design constraints

- The player changes physical conditions through geography. Once they choose a starting place at commit, they do not place or command people. Acumen is the one rare channel of direct influence: a Great Person born into a community, a rite or an envoy, each checked by the core when it is spent. Societies, contact and conflict emerge from simulation state.
- Part 1 edits the planet before commit. Commit locks planet-defining state and starts the age of life, which moves by whole chapters as one film (the core still allows only the tools `ages::tool_rule` names, though the game no longer offers them there); Part 2 acts through local, paid interventions. The core enforces all three.
- Part 1's tectonic plates are an editable map whose boundaries can rework terrain. They do not drift on their own (only via explicit Drift plates steps), and they freeze at commit. Part 2 events use a deterministic schedule rather than a stress simulation. See `sim/core/include/societas/tectonics/tectonics.h` and `sim/core/include/societas/sim/upheaval.h`.
- The simulation is deterministic for a given seed and command history where the core promises replayability. Keep iteration order and random draws explicit; see `sim/core/include/societas/util/rng.h` and the native tests.
- Visible events and signals must follow simulation state. The product principles and current play direction are in [design notes](design-notes.md).
- Evaluate performance by its effect on play, using the reference setup when measurement is useful. Frame rates and 1% lows are diagnostic evidence, not pass/fail targets; `tools/benchmark.ps1` can measure them. Follow the bounded workflow in [shared sprint direction](sprints/README.md#shared-direction-for-future-sprints).

## Where to look

| System | Current source |
| --- | --- |
| Planet, presets, orbit and atmosphere | `sim/core/include/societas/planet/`, `orbit/`, `atmosphere/` |
| Climate and weather | `sim/core/include/societas/climate/` |
| Part 1's shaping, volcanoes, craters, endowments | `sim/core/include/societas/sim/craft.h`, `landforms.h`, `fine_relief.h`, `planet_water.h`, `sim/core/src/sim/shaping.cpp`, `sim/bindings/sim_shaping.cpp`, `game/scripts/world_hand.gd`, `game/scripts/ui/toolbox.gd` |
| Terrain, tectonics and hydrology | `sim/core/include/societas/terrain/`, `tectonics/`, `hydrology/` |
| Eons, start assessment and hardships | `sim/core/include/societas/sim/eon.h`, `start.h`, `hardships.h` |
| The age of life, chapter by chapter | `sim/core/include/societas/sim/ages.h`, `game/scripts/life/`; [the age of life](age-of-life.md) |
| Legendary beasts | `sim/core/include/societas/sim/legends.h`, `sim/bindings/sim_legends.cpp`, `game/scripts/legends/`; [legendary beasts](legendary-beasts.md) |
| People, economy, culture and records | `sim/core/include/societas/sim/` |
| Where places are founded, ranks, hamlets | `sim/core/include/societas/sim/settlements.h` (`founding`, `towns`, `outlying`), `sim/core/src/sim/settlements.cpp` |
| Sites, streets and plots | `sim/bindings/settlement_sites.*` (a site from the drawn land), `sim/core/include/societas/sim/town_plan.h` (the plan), `sim/bindings/place_plans.*` (plans kept for the view), `game/scripts/town_dresser.gd` (what stands on them) |
| Geology and minerals | `sim/core/src/sim/geology.cpp`, the goods in `economy.h` |
| Promises, Carry the Flame, Acumen and Great People | `society.h` (`Promises`, `Flame`, `GreatPerson`), `sim/core/src/sim/flame.cpp`, `acumen.cpp`; [creative review](creative-direction.md) |
| Binding and rendering | `sim/bindings/`, `game/scripts/`, `game/assets/shaders/` |

## Decision records

This section retains stable links used by project documents. It is not a chronological log. Current behavior and exact values belong beside their implementation.

### The World's Hardships

`sim/core/include/societas/sim/hardships.h` and `sim/core/src/sim/hardships.cpp` define the survey. Start survival and placement rules are in `start.h` and `start.cpp`.

### Where the Story Begins

The player chooses the starting place; the core checks its food and water floor and records the choice at commit. See `sim/core/include/societas/sim/start.h`.

### Restless Ground

Plates freeze at commit, and Part 2 ground events use deterministic intervals. Exact values and rules are in `tectonics.h` and `upheaval.h`.

### Shaping a Living Planet

Part 1's tools are orders to the core (`SimCore.shape` and `shape_path`, commands 45 to 55), which validates each one, clamps it and keeps the undo step. The view holds no terrain of its own.

- **One height.** Cells are about 28 km wide. An edit is one function of position: cells take its mean, and `FineRelief` keeps the rest on a 2.4 km cube-sphere lattice where the ground was shaped. `DrawnLand` joins the two with the rivers and coasts of the drawn land, and the mesh, picking, sampling and placement in both parts read the result, so an edit means the same at every zoom.
- **Water is a survey, not state.** `survey_water` works out Part 1's rivers and lakes from a published snapshot on its own thread with the same drainage Part 2 uses. A sketch drawn while it is behind is labelled as catching up.
- **The sea is solved from its coasts** (`climate/ocean.h`): a steady, one-layer, wind-driven flow written as a stream function with one value for each landmass. It is solved when a stroke ends and as geology moves the coast, not on each dab. Tidally locked planets have no solved currents. The solution is saved.
- **Rules are versioned with the world.** `Climate::circulation` and `Craft::rules` are saved. A world from before save version 53 keeps its old currents and its volcanoes as points until its player chooses the new ones on the Climate page (`kRenewClimate`, which can be undone).
- **Great acts are undone by keeping the world.** Impacts, volcanoes, moons, volcanic ages, renewals and changes to the water or air restore the whole world from before, its age included; other edits undo what they changed. Eight worlds are kept among the 50 steps.
- **The safe point is saved by the core** (`SimRunner::watch_fate`) at the tick that shows the first warning sign. At a million years a second the interface hears of it too late to save the right planet. `load_slot` queues the pause directly behind the load for the same reason.
- **Endowments are the resource editor's edits.** `endowment_edits` hands Part 1's placements to the same code that serves the sandbox's resource tools, so there is one path into the age of life.

### The Age of Life

Between the commit and the first people the world is in an era of its own (`Era::Ages`, save version 54), whose clock stands at the last completed chapter.

- **Chapters are worked out from a base, not from each other.** The base is the planet at the commit, or at the end of the last chapter the player shaped. However a journey is watched, skipped, saved or loaded, an unedited one ends in the same world byte for byte.
- **Going on is a request that names the chapter it leaves** (`kAdvanceAge`), so a repeated request moves the world once.
- **An edit keeps the past.** Completed chapters are carried over as they were and only the ones ahead are planned again. A land no people could begin on is refused, in words, and the world stays where it was.
- **The whole world is kept before a chapter's first edit,** so it can be had back in one step, after a load as well.
- **The view directs and never decides.** It waits for the chapter the simulation stands at, and shows no age later than that.

### Settlement Formation

A group is the people of one district (a cell, some 780 km²). Where in the district they live is presentation, worked out from the land: `Group::site_rule` and `Group::toward` record the rule and the market their founders followed, `Group::peak` the most people it held, and `Mark` keeps the same for a place that ended, so both a town and its ruin stay where they stood. Rule 0 is the one used before save version 52 and must keep giving the same ground; a changed rule needs a new number. Plans are derived, never saved: they depend on the seed, the place and the land, and a plan of N homes is always the start of a plan of more.

### The Whole Planet

Groups have no cap and may settle any land they can reach and live on. The known land is the opening's disc round the homeland (up to 1,500 km) plus the land within 150 km of every lived-in place, and it only grows. Seafaring peoples with crowded ports send voyages to other shores. Streamed quadtree tiles (`region.h`, `region_view.gd`) cover close-up detail across all known land. See `people.h`.
