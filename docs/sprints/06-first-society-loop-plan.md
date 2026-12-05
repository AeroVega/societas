# Sprint 6 plan: the first society loop

This is the working plan for sprint 6, from the brief in [06-first-society-loop.md](06-first-society-loop.md). Sprint 5 built the handoff to Part 2: the commit, the eon film, the named species in its homeland, one paid power (rain) and one reward (the first harvest). Sprint 6 turns that handoff into a loop that repeats: the land feeds a people, the weather tests them, the player sees trouble coming and answers through the weather, and the people's lives show the difference.

The choices below are **Proposed**: the building agent's decisions, made without the owner. Each is logged in the decision log of `docs/technical-design.md` and listed for review in the report.

## The outcome

When the sprint is done, a player who commits the default world can:

1. Watch a people live on the land: bands of foragers at first, villages once the first harvest teaches them to sow. Their numbers follow the food the land gives, which follows the biome, the warmth, the rain, the rivers and the year's weather. Crowded groups send some of their people to found new places, and hungry ones leave for better land; the known land and its close-up terrain grow with them.
2. See rivers on the known land, running low in dry years and high in wet ones, flooding their plains.
3. See trouble coming before it lands: fields paling, a river running low or high, a people starting to move, then a clear warning with the cause and what could be done, then the crisis itself. Four kinds: a dry year, a flood, a cold year, and a people outgrowing its land.
4. Answer through the weather: call rain, or hold back the rain (clear skies). Both preview the place, the reach, how long, the cost and the expected effect on each group before the player commits. Both work through the weather: rain runs into the rivers, too much floods, clear skies can parch fields, and the moisture moved has an effect downwind. Early answers are cheap; late ones cost more and save less.
5. Choose how often the game stops them: on crises (the default), on every warning, or never. Speeds run from a season a second to 30 years a second, with a key to fast-forward to the next event.
6. Read a record of each crisis and intervention as a chain: what happened, where, why, what it did to the people and what it leads to, with before and after, and fly the camera to it.
7. Earn mana from moments in the people's history, never enough to fix everything.
8. Watch the three dials of the scoreboard: population, prosperity of the poorest and happiness, each with a line saying what it measures.

## Phases

Riskiest first: the people model and the drainage layer are proven in native tests before any interface is built on them.

| Phase | What | Status |
| --- | --- | --- |
| 0 | Baseline: branch, build, native tests | Done |
| 1 | Core: climate normals at the commit, the drainage layer (rivers, lakes, floodplains, diversions), weather variation, tests | Done |
| 2 | Core: the people (groups, food, growth, hunger, splitting, moving, discovery), the first harvest as the way into farming, tests | Done |
| 3 | Core: problems and their warnings, the two weather tools and their previews, the record, mana triggers, the scoreboard, attention and Part 2's speeds, save version 7, tests | Done |
| 4 | Bindings: state, commands, texture G, river and settlement geometry | Done |
| 5 | View: rivers, settlements and fields, soil colour, problem markers, the tools with previews, the Part 2 panel (people, scoreboard, what to watch), the record in the history panel, the time bar and attention setting, alerts | Done |
| 6 | Flow test, screenshots (a crisis building, answered, ignored), the scripted 30-minute run, benchmark with Part 2 segments, independent review of the screenshots | Done (tuning from the scripted runs: see the report) |
| 7 | Docs, adversarial review of the diff, report, pull request | Done |

## Key technical choices

### Where things live

- **Core (`sim/core`, native tests):** `sim/drainage.h` (rivers), `sim/weather.h` (year-to-year weather), `sim/people.h` (groups and food), `sim/society.h` (Part 2's state: the people, the player's weather, problems, the record, mana, the scoreboard, attention). All pure C++17, all per-cell data in flat arrays by cell id, all randomness from the planet's seed.
- **Bindings:** convert the new state, forward the new commands, hand over texture G and the river and settlement geometry the core builds.
- **View:** draws what the snapshot says. No rule about food, rivers or crises in GDScript.

### Climate normals

At the commit the core keeps the fine grid's annual temperature and rainfall as **normals** (the locked planet's climate, what "a normal year" means), stored as half floats and saved. The drainage and the land's food are worked out from the normals, so they are a function of saved state and a loaded game continues exactly.

### The drainage layer

- Rules of thumb, not hydrology: water runs to the lowest neighbour; pits are filled to their spill level (priority flood), so every land cell drains to the sea through its lakes.
- Runoff per cell from the Budyko curve (Fu's form): rain minus what evaporates, with potential evaporation from temperature. Flow accumulates downstream in topological order.
- Rivers where the normal flow passes a threshold. Lakes in filled pits; a lake loses water to evaporation, so a dry basin's lake ends its river.
- Floodplains: a share of a river cell, growing with the river's size.
- **A course that can change:** the flow direction of a cell can be overridden by a saved list of diversions, and the flow is recomputed from the receivers. Sprint 7's river tool sets a diversion; a test proves the hook.
- Computed at the commit and on load, over the fine grid (level 8 for Earth).

### Weather variation

- Each year gets a smooth seeded anomaly field on a coarse weather grid (level 3, about 900 km apart), with some persistence from year to year, interpolated to any place.
- Rain: a lognormal factor whose spread follows the local climate (the drier, the more variable: CV about 0.4 at 200 mm, 0.25 at 600 mm, 0.15 at 1,500 mm). Seasons vary around the year.
- Warmth: a year's anomaly (larger toward the poles) and an occasional cold year (a volcanic-winter-like summer).
- A river's year follows its whole catchment's rain, amplified by runoff's elasticity, so floods and low water come from upstream.

### The people

- **A group** is the people of one fine cell (about 28 km across): a population, food stores, and the land it works. Bands forage; once the first harvest teaches cultivation, groups on farmable land farm.
- **Food from the land:** foraging from potential plant growth (Lieth's Miami model, as sprint 5) plus fish and game by rivers and coasts; rain-fed fields from warmth and rain; floodplain fields from the river.
- **The year:** three growing seasons, a harvest, then a lean season on stores. The calendar starts at the homeland's spring.
- **Growth** when the last harvest fed everyone with some to spare; **hunger** when stores run out, with deaths above a ration's margin and some people leaving.
- **Splitting** when a group nears what its land can feed and free land lies within reach; **moving** when hunger lasts and better land lies near. The known land grows with them.
- A people can shrink but never dies out this sprint.

### Problems and the weather tools

- Each growing season the core forecasts each group's harvest from the rain and river so far plus normal weather for the rest. Warnings follow the forecast; a crisis begins when hunger does. Causes: a dry year, a flood, a cold year, or a people outgrowing its land. Problems near each other of the same kind are one problem.
- **Rain** (sprint 5's power, kept) and **clear skies** (new): each costs mana, has a reach and a length, and changes the water the land gets: fields, then rivers downstream. Moving moisture has a cost downwind. The core computes each tool's expected effect for the preview.
- **Later is dearer:** rain counts only in the growing season left, so a late answer needs more rain to save less.

### Time

Part 2 gets its own speeds (a season, 1, 3, 10 and 30 years a second). The core pauses or slows itself on events, by the player's attention setting, so a pause lands on the tick the event happens. "Next event" runs at the top speed until something happens.

### Saves

Version 7 adds the normals, the people, the player's weather, problems, the record, the triggers and the attention setting. Older saves are refused with a message.

## Risks

- **Scope.** Four new systems and a lot of interface. Mitigation: prove the core first; keep the interface to panels and a few drawn layers; cut polish before loop.
- **A loop that is dull or chaotic.** Mitigation: a scripted 30-minute run (no interventions) that lists every problem, and tuning against it before building the interface.
- **Frame time.** A texture rebuilt each season and more geometry. Mitigation: measure in the benchmark; rebuild only on change; cap the rate at high speed.
- **No independent players.** The report will say so if nobody is available.
