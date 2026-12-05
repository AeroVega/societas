# Sprint 7 plan: peoples that geography sets apart

This is the working plan for sprint 7, from the brief in [07-peoples-apart.md](07-peoples-apart.md). Sprint 6 built one people living off the land, with weather that tests them, warnings, two weather tools, a record, mana from history and the scoreboard. Sprint 7 lets geography split that people into peoples, decides whether they trade or fight when they meet, gives the people voices, adds the first power over the land (moving a river) and lets the player's acts live on as myths.

The choices below are **Proposed**: the building agent's decisions, made without the owner. Each is logged in the decision log of `docs/technical-design.md` and listed for review in the report.

## What comes first

Sprint 6's playtest has not happened: nobody has played the sprint 6 build, so there is no finding that its loop fails to hold a player. Connie's instruction for this sprint is that the sprint 6 build is ready to build on. Nothing from sprint 6 is put ahead of this brief's scope, except one thing Connie asked for directly: **the build's commit is shown at the bottom left of the title screen**, so a playtest can be matched to its build.

## The outcome

From the start of Part 2 on the committed default world, a player can:

1. Watch the people spread past the homeland, and see groups that settle behind mountains, desert or sea become peoples of their own after a century apart, each with a name (which they may change), a way of life that follows from its land (river farmers, farmers of rain-fed fields, herders of dry grassland, fishers of a coast, hunters and gatherers), and its own dials.
2. See peoples meet, and trade (food for the hungry, salt for those who lack it) or raid (when one is hungry and the other's stores are within easy reach), with the route on the land, traffic on it, burned and abandoned places after a raid, and each meeting, trade and raid in the record with its cause. A raid is warned of, so rain on the hungry before they raid can stop it.
3. Read the people's own voices, near their land when close up and gathered in a panel: many voices about the same thing mark the real trouble; some voices are wrong, and the record shows later why.
4. Move a river: point at the land beside a river, read the preview (the new course, the old course that would dry, the land watered and dried, each group's food before and after, and the cost), and pay. The consequences, good and bad, play out over decades and show in the record, traced back to the move.
5. See an act of theirs become a myth told by a people (a rain that ended a famine, a river that came, a flood nobody stopped), which changes where that people settles. Nobody learns the player exists.

## Phases

Riskiest first: peoples diverging and contact are proven in native tests and on the default world before the chronicles and myths are built on them.

| Phase | What | Status |
| --- | --- | --- |
| 0 | Baseline: branch, build, native tests; the build's commit on the title screen | Done |
| 1 | Core: travel cost, the route graph between groups, peoples apart (clusters, a century apart, names), ways of life from the land (herding and fishing added), pioneers that cross barriers, per-people dials, tests, a timeline on the default world | Done |
| 2 | Core: contact (meeting, trade in food and salt, raids with warning), routes, burned and abandoned places, record entries, new mana triggers, save version 8, tests | Done |
| 3 | Core: the chronicles (voices from templates, chosen by the simulation; misleading voices explained afterwards), tests | Done |
| 4 | Core: the river tool (plan, preview, cost, limits, apply), consequences traced in the record, tests | Done |
| 5 | Core: myths (the rule, the one behaviour, inheritance), tests | Done |
| 6 | Bindings and view: peoples on the land and their names, routes and traffic, burned and abandoned places, voices on the map and the chronicles panel, the river tool and its preview, the peoples in the panel, myths in the record | Done |
| 7 | Flow test, screenshots, scripted hour on the default world, benchmark, independent review of the screenshots | Done |
| 8 | Docs, adversarial review of the diff, report, pull request | Done |

## Key technical choices

### Where things live

- **Core (`sim/core`, native tests):** `sim/peoples.h` (travel cost, the route graph, peoples, ways of life, contact, trade, raids, marks on the land), `sim/chronicles.h` (voices), `sim/river_tool.h` (moving a river), `sim/myths.h` (myths). They work on sprint 6's `Society` through a small internal header shared with `society.cpp`. All pure C++17, all per-cell data in flat arrays by cell id, all randomness from the planet's seed.
- **Bindings:** convert the new state, forward the new commands (rename a people, move a river, the river preview).
- **View:** draws what the snapshot says. No rule about peoples, trade, voices or myths in GDScript.

### Travel cost and the route graph

- Each cell of land has a travel cost, in days on foot across an easy cell (about 28 km): more for height and rough ground, desert and cold, less along rivers; coastal water is a short paddle, open sea a dangerous crossing. Facts first: walkers cover 20 to 30 km a day on easy ground, a third of that in mountains; canoes along a shore 30 to 50 km a day; open-water crossings beyond sight of land were rare before seafaring.
- Once a year, one multi-source search over the known land from every group finds each group's neighbours and the cheapest route to each (the boundaries between the groups' nearest-cell regions). This gives the clusters of each people, the routes between peoples, and the paths drawn on the land.

### Peoples

- A people's groups stay one people while a chain of routes no longer than about ten easy days links them. A cluster cut off from the rest of its people for a century becomes a people of its own: named from the seed, with its way of life from its land, and with the barrier that set it apart in words (the mountains, the desert, the sea, or distance).
- Groups still found new places near them; when the near land is full, pioneers go farther along routes, which is how a people crosses a barrier.
- Ways of life follow the land: floodplain farming, rain-fed farming, herding on dry grassland (new), fishing (the coast's food, now steady in a dry year), hunting and gathering. A people's way is the one most of its people live by.

### Contact

- Peoples whose routes come within a longer reach have met. Salt (from coasts and dry lakes) keeps stores from spoiling, so a people with salt trades it to one without; a people with a good harvest carries food to a hungry neighbour along an easy route, losing some on the way the longer the route.
- A hungry people within easy reach of a neighbour's full stores is warned of, and raids if still hungry a season later: stores taken, people killed, the place burned, sometimes abandoned.

### Chronicles

- Each season the core picks a few voices from the people's lives: the trouble each group faces, its cause, trade, raids, myths, a river moved, good times. Templates filled from the simulation's state, chosen by the seed: deterministic and fast.
- A real problem is told by several voices from different places; about one voice in five about a problem misreads its cause or wants something that would harm them. Its truth is kept and shown once the trouble is over.

### The river tool

- Point at land within three cells (about 85 km) of a river of at least 4 km³ a year; the river breaks out at its nearest point, runs through the pointed land, then down the land's own slope. It can cut through a rise of up to 150 m, not a range. The old course below the break dries until the new one rejoins it.
- Costs 40 mana (rain costs 10). The preview shows both courses and each group's food before and after. Moving rebuilds the drainage from sprint 6's diversions.
- The record ties later trouble on the old or new course back to the move.

### Myths

- A rain or clear skies that answered a warning and kept hunger away, a river moved that waters or dries a people's land, or a flood with deaths that nobody answered, may become a myth told by the people it touched. A blessed place draws their new settlements; a cursed one keeps them away. Myths travel with a people that splits off. Myths speak of the rain, the river and the valley, never of anyone who caused them.

### Saves

Version 8 adds the peoples, contacts, marks, voices, myths and river moves. Older saves are refused with a message.

## Risks

- **The default world may not split.** Mitigation: a timeline diagnostic on the default world from the start of phase 1, tuned until two peoples form within the first half hour of play.
- **Frame time and the tick budget.** Mitigation: the route graph runs once a year over the known land; voices and contact run on a few groups; measured in the Part 2 budget test and the benchmark.
- **Too much text.** Mitigation: a few voices a season, a cap on screen, the panel for the rest.
- **No independent players.** The report will say so if nobody is available.
