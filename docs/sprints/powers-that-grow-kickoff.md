# Kickoff: Powers That Grow

Part of [the next level](the-next-level.md), Agency track, assignment 10. Playtest finding 4.

## Vision

Mana always has somewhere meaningful to go. With a few bands, a season's rain over a valley is a big decision. With millions of people, the player can still change a civilization's fortunes: a wet decade over a breadbasket, a pass opened through the mountains, a harbour silted up, a plague that spares one city and strikes its rival. Every power still works only through the physical world, and every one has a cost someone else pays.

## When to start

Now. Living Resources and Challenges and Callings build on it.

## Start from the current game

- `society.h`: `WeatherTool` (rain, clear skies, early thaw, sea mist, monsoon), `PlayerTool` (rain, clear skies, move a river, shape the land, lay bare salt, ease the ground), `ToolReach`, the previews and the wind turn (`kTurnCost`).
- Costs: rain 10, a wind turn 2, salt 15 (`land_tools.h`), easing a fault 16 or a volcano 24 (`upheaval.h`), a river move 40 (`river_tool.h`); monsoon 22, thaw 7, mist 6 (see the README); `main.gd`'s `tool_cost`.
- Earning: `mana_triggers()` in `society.cpp` (eleven one-time milestones, the last at 200,000 people), `kHardTimesAgainMana` and `kPlentyMana` (5 each), the start's difficulty scale (`start.h`), and the promises' and flame's mana.
- The design notes' "Powers scale with the timescale" table and civilization-era ideas (resources, fertile land and trade, disease, climate events), and the road ahead's "Miracles with memory" and "Rare disasters, three answers".
- The planetwide save at year 1301 holds 7.5 million people; check what the player can do there today.

## Build

- **Earning that grows.** Replace the milestone list's ceiling with earning that continues through the whole game: milestones that scale (each order of magnitude of people, first towns and cities, new continents reached), and steady income tied to how well the world is doing by the scoreboard (population, the poorest's food, happiness), not to how much it suffers.
- **Costs that scale with the target.** A power over a city or a province costs more than over a camp, by the people and land it touches, so mana stays scarce without losing its meaning.
- **Civilization-scale powers**, each physical, previewed (who gains, who loses) and traced in the record:
  - weather over years: a wet or dry decade, a warm or cold run of summers, a calm or stormy sailing season;
  - geography: open or close a mountain pass, raise or drown a land bridge or a ford, silt or deepen a harbour, raise a spring, bring a fertile flood to a plain;
  - disease and blight on one place, with real effects on its people and their neighbours.
- **The tool dock grows.** Group the powers so the dock stays readable as it grows, and use the hotbar from [Standard Controls](standard-controls-kickoff.md).

## Left to you

- The earning curve and the cost formula, tuned so a full game neither starves nor floods the player. Measure mana earned and spent across a long game on two seeds.
- Which new powers to build first; three to five done well beat ten done thinly. Each needs a real simulation effect and a preview.
- How disease works in the simulation, if you build it: its spread along routes, its effect on population (deaths, not lost farmland), and how it stays rare.
- Whether powers unlock as the world grows (the design notes' timescale table) or are always there with costs that rise.
- How Miracles with memory (costs that depend on a people's beliefs) could later plug in.

## Decisions for Connie

- Whether disease is a power the player may use. The design notes list it; confirm before building.

## Scope and boundaries

Mana, its earning and its powers. Acumen and challenges are [Challenges and Callings](challenges-and-callings-kickoff.md); wild crops and animals are [Living Resources](living-resources-kickoff.md). Every power changes physical conditions; none commands people.

## Prove it

- Mana earned and spent per century across a long game on seeds 1 and 22, before and after, with a player script that spends when it can.
- On the planetwide save, each new power used once, with its preview and its traced result in the record.
- Native tests for each power's effect, its cost and its save.
- A playtest: does the player always have something worth spending on?

## Handoff

The earning and cost rules, each power and its effects, the curves measured, the dock's layout, the save change, and what Living Resources and Challenges and Callings should build on.
