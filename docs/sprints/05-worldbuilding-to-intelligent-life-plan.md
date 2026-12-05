# Sprint 5 plan: from worldbuilding to intelligent life

This is the working plan for sprint 5, from the brief in [05-worldbuilding-to-intelligent-life.md](05-worldbuilding-to-intelligent-life.md). The sprint prototypes the handoff between the two parts of the game: the player commits the world they built, watches a film of the billions of years between, names the first tool-using species, and starts Part 2 with one indirect power, localized rain paid for with mana.

The choices below are **Proposed**: the building agent's decisions, made without the owner. Each is logged in the decision log of `docs/technical-design.md` and listed for review in the report.

## The outcome

When the sprint is done, a player can:

1. Press **Begin the age of life**, read the complete list of what will lock and a few conditions their world hands the story, and confirm. A save named "Before the age of life" keeps the world as it was, so they can load it and commit again.
2. See every Part 1 control disappear or lock once committed; the core refuses those commands too.
3. Watch a film of the eons: the world as built, first life in its cradle, oxygen filling the air while life spreads through the seas, life coming ashore and greening the continents, and the first tool users. Each milestone has an age, a place and a cause. The camera tours each place. The film can be paused, continued, skipped and replayed.
4. Name the species and see its homeland from an oblique 3D camera close to the ground, with terrain detail only in the land the species knows, the same every time they return.
5. Read why the species arose here and what it inherits, with at least one line that names a choice the player made (their tilt, their moon, or land they sculpted).
6. Watch without acting, or spend mana on rain over a dry plain. The rain shows as clouds, wet ground and a green flush, and can make the plain's wild grain yield a harvest. The first harvest awards mana once, with a reason.
7. Open the planet's history after the film and replay it.

## Phases

| Phase | What | Status |
| --- | --- | --- |
| 0 | Baseline: build, native tests, flow test | Done |
| 1 | Core: the commit, the locks, story seeds, the eon history (milestones, life's spread, the species' homeland), save version 6, tests | Planned |
| 2 | Core: Part 2: the species' name, mana, rain, the harvest and its award, the discovered region, the close-up terrain patch, tests | Planned |
| 3 | Bindings: commands, state, texture F, the region patch | Planned |
| 4 | View: commit dialog, locked interface, the eon film (camera, captions, timeline, pause, continue, skip, replay), life in True colour | Planned |
| 5 | View: naming, the homeland camera and patch, the Part 2 panel, the rain tool with preview, harvest and mana, the history panel | Planned |
| 6 | Flow test, screenshots, scripted walkthrough, frame rate | Planned |
| 7 | Docs, review of the diff, report, pull request | Planned |

## Key technical choices

### Simulation and presentation

- **Simulated** (core, native tests): what locks and the refusal of locked commands; the story seeds; when and where each milestone happens; the life-arrival time of every region; the oxygen in the air; where the species arises and why; the dry plain, the rain, each year's harvest and the mana.
- **Authored presentation** (Godot): the film's timing, camera path, captions' wording around the core's numbers, the colour of vegetation and sea life, the oblique camera, the terrain detail's look.

### The commit (Part 1 to Part 2)

- A new era flag in the core. `Commit` applies once: it refuses while the planet is in alarm or lost, or when life cannot start (no liquid sea).
- **The lock list** (one source in the core, a test checks it covers every planet parameter): continents and seas (terrain), planet size, the star, the orbit (distance, eccentricity, year), the day, the tilt, the moon, total water and the air's composition.
- After the commit the core ignores parameter changes, brushes, acts, undo and redo, and developer mode no longer opens the engine's ranges. Time speeds stop at 10 years per second.
- The view saves "Before the age of life" just before sending the commit (the runner writes saves before it applies commands).

### Story seeds

A few conditions with a physical cause, computed from the built world: climate steadiness (the moon and the tilt), fertile land (potential plant growth from rain and warmth), barriers (separate landmasses, high mountains), shallow seas (the sunlit shelf, which sets the oxygen's pace) and the cradle of life.

### The eon history

- **Milestones:** the world as built, first life, oxygen, life ashore, the first tool users. Intervals start from Earth's (first life to oxygen about 1.4 billion years, oxygen to life ashore about 1.9 billion, life ashore to tool users about 470 million) and bend with the world: wide shallow seas bring oxygen sooner, a steady moon brings complex life sooner, plus a seeded spread of up to 10%.
- **First life:** the existing rule: if life has not appeared, its time follows the current pace and its place the best cradle.
- **Oxygen:** oxygen enters the air (about 0.27 times the nitrogen, Earth's ratio), which adds pressure. Sea life spreads from the cradle across connected seas.
- **Life ashore:** at the warmest, wettest coast; from there it spreads over the coarse grid by the shortest path, fast over fertile land, slowly over desert and ice, and slowly across the sea. Each region keeps the time life reached it.
- **Tool users:** the land region with the best mix of food (potential plant growth, Lieth's Miami model), a mosaic of forest and open land, moderate seasons and a nearby coast, where life has been long established; a seeded jitter of up to 10% breaks ties.
- **The clock** jumps to the species' arrival; the climate re-settles. A logged compression.

### Part 2

- **Mana:** starts at 10, enough for one rain; the first harvest awards 20, once.
- **Rain:** costs 10 mana; a 250 km radius; it lasts one year; it adds up to 500 mm over the year at the centre, falling smoothly to nothing at the edge. Previewed before it is cast: the ring, cost, duration and the rain the plain would get.
- **The dry plain:** land 120 to 450 km from the homeland whose rain falls short of what wild grain needs (550 mm a year), the closest to enough. Each year's rain varies with seeded weather; about one year in twelve is wet. A year with enough rain gives a harvest; the first one is the society's first harvest.
- **The discovered region:** a disc of 350 km around the homeland. Close-up terrain is built only over it, from the elevation plus seeded detail noise that depends only on position, so it is the same on every visit and after a load.

### Rendering

- **Texture F** (8 bits a channel): when life reached each cell (two channels), its potential vegetation or sea life, and the rain falling now. Uploaded only when it changes.
- **True colour** shows vegetation where life has arrived, by the climate's warmth and rain, and sea life in productive waters once oxygen is in the air. Before the commit nothing changes: green still means life.
- **The film** drives a shader uniform for the time shown, so replaying it needs no rebuild.
- **The homeland view:** a patch mesh with the globe's data textures, a lower relief exaggeration, and the globe cut away beneath it. Undiscovered land beyond it stays at globe detail, dimmed.

### Saves

Version 6 stores the era, the history, the species, mana, rain and harvests. Older saves are refused, per the owner's decision on backwards compatibility.

## Risks

- **Scope.** Five systems in one sprint. Mitigation: one narrow path, the homeland only, and a small society model.
- **Readability of the film.** Mitigation: captions with numbers from the core, a timeline, and a check by eye from captures.
- **Close-up rendering.** Precision and z-fighting near the surface. Mitigation: a lower exaggeration in the close view, the globe cut away under the patch, a closer near plane.
- **No independent players.** The report will say so.
