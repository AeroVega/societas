# Sprint 8 plan: a world that remembers

This is the working plan for sprint 8, from the brief in [08-world-remembers.md](08-world-remembers.md). Sprint 7 made peoples, contact, chronicles, river moves and myths. Sprint 8 makes one story outlast its first telling: a people remembers a flood, rebuilds above the flood line without being told to, and leaves an old village site on the riverbank that the player can still find and trace back centuries later.

The choices below are **Proposed**: the building agent's decisions, made without the owner. Each is logged in the decision log of `docs/technical-design.md` and listed for review in the report.

## Starting point: the Sprint 7 chain, reproduced

Sprint 7's report and plan agree with its brief on the parts this sprint uses: the flood problem, the flood myth, the moved river's traced consequences, marks on the land and the record's `cause_record` links. Before changing anything I ran Sprint 7's scripted hour (`-tc="an hour of play*" --no-skip`) on build `7b6d1c6`, seed 1:

- The answering run moves a river at year 358. Its new plain, "the river valley 480 km north-east of the homeland", floods at years 362, 412, 448, 463, 544 and 584, and each flood's record traces the trouble to the move ("This plain is the river's new course: it was moved here 4 years ago, and in a wet year it floods").
- At year 588 a flood nobody answered has killed enough people to become a story: "A story the people tell: The valley where the river rose". Its effect is Sprint 7's one behaviour: the people found no new villages within 120 km.
- At year 656 the same plain floods again. Nothing about the village has changed: it lives where it lived, its granaries soak as before.

How far Sprint 7 takes the chain: event, cause and memory are there. Missing: an adaptation by the people who already live there, any trace on the land, and a later consequence. One gap blocks following it: the flood story's title names no place, so three "The valley where the river rose" stories in one run can't be told apart. That gets fixed; nothing else in Part 2 is polished.

## The chain

**A flood the player's river made, that nobody answered, kills people → the people who suffered it tell a story about the place → their villages on that flood ground move their houses and granaries above the flood line, leaving the old village site on the riverbank → generations later, the next flood finds their granaries dry.**

1. **Event.** A flood problem that ended with at least 20 people dead of hunger and that nobody answered (Sprint 7's rule, unchanged). On the default world it comes on a moved river's new course, so the player's intervention is in its cause. A flood with fewer deaths, or one the player answered, leaves no story, no adaptation and no trace (the counterexample).
2. **Memory.** The existing flood myth (Sprint 7's `Myth`, no second store), now named for its place: "The year the river rose at …". Told by the people of the hardest-hit village; inherited by any people that splits from them. It does not fade.
3. **Adaptation.** Sprint 7's flood myth kept a people from founding villages within 120 km. It now says one thing: **they will not live on that flood ground.** Their villages already on flood ground within reach move their houses and granaries above the flood line, on the valley side; they keep farming the flood ground. New villages of theirs avoid the flood ground there (a quarter of the pull, as Sprint 7's cursed places), and any that settle it anyway build above the flood line from the start. Nobody tells them to; another people settling the same plain builds on the flood ground.
4. **Trace.** The old village site stays on the riverbank: a mark that never fades, saved, with a short clue that names the flood, its dead and its displaced, and the story. The village stands on the valley side above it, joined by a worn path. Close up, the site is drawn as old footings and labelled; clicking it shows the clue, and the record panel opens at the chain from the move to the flood to the river.
5. **Later consequence.** In a flood, granaries above the flood line stay dry: no stores lost to the water. The next flood's record says how much food stayed dry and since when. The trade-off: their new villages pass by the richest land (flood ground feeds over three times as many people as rain-fed fields).

## Phases

Riskiest first: the rules are proven in native tests before the view, and the default world is checked for the chain before the walkthrough is built on it.

| Phase | What | Status |
| --- | --- | --- |
| 0 | Baseline: branch, build, native tests; reproduce the Sprint 7 flood chain on seed 1 | Done |
| 1 | Core: the flood story names its place; "not on the flood ground": villages move above the flood line, new villages avoid it or build above it; old village marks that never fade, with their clue; dry granaries in the next flood and the record's account; record entries the trace needs are kept; save version 9; native tests (chain, counterexample, save/load, determinism, later consequence) | Done |
| 2 | Core: the scenario on the default world (seed 1): a fixed command list from the commit, checked as a native test; a generator for the walkthrough's starting save | Done |
| 3 | Bindings and view: the village above the flood line, the old site's footings, path and label close up; clicking the site; the record panel's traced chain | Done |
| 4 | Captures (before, after the flood, after the move, generations later), flow test, smoke test, benchmark at a late-game state, an independent read of the captures (not done: see the report) | Done |
| 5 | Docs (technical design and decision log, design notes, architecture, README, roadmap, sprint index), adversarial review of the diff, report, pull request | Done |

## Where things live

- **Core (`sim/core`):** `myths.cpp` (the story, the move above the flood line, the old site's mark and clue), `society.cpp` (dry granaries, avoidance at founding, the record's account of the next flood, keeping the trace's record entries), `peoples.h` (the mark kind), `people.h` (the group's state above the flood line). Native tests in `sim/tests/sim/memory_test.cpp`.
- **Bindings:** convert the new group and mark fields.
- **View:** `society_view.gd` draws the moved village, the footings, the path and the label; `main.gd` and `hud.gd` select the site and show its clue; `history_panel.gd` shows the traced chain. No rule about memory in GDScript.

## Determinism and saves

Everything new is derived from saved state and the seed: the village's uphill side is the cell's highest land neighbour; nothing random is added. Save version 9 adds the group's flood-line fields, the mark's clue fields and a problem's dry-granary total. Saves from version 8 and earlier are refused with a message.

## Risks

- **The chain may not happen on the default world in a reasonable span.** Checked first in phase 2, before the view work. If it doesn't, the scenario uses a different seed or place and the report says why.
- **The record keeps 240 entries.** A trace's chain could lose its entries centuries later. Entries reached from an old village site are kept; the clue itself is stored with the mark, so it reads even if they go.
- **Cell grain.** A group is one 28 km cell. "Above the flood line" is a state of the group within its own district, drawn as a short move toward the higher side; the drainage, routes and travel don't change.
- **Performance.** The per-season cost is one flag check a group and a few distance checks at founding; measured with the late-game benchmark.
