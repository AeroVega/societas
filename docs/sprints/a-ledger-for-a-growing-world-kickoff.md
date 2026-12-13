# Kickoff: A Ledger for a Growing World

Part of [the next level](the-next-level.md), Information track, assignment 8. Playtest finding 5.

## Vision

When the society covers a continent, the player can still answer the questions a god would ask: where do most people live, who is hungry, which peoples trade and which fight, which cities are growing, where has a new capability reached, and what has changed since I last looked? Part 2 has its own map views and a ledger built for those questions, while the map stays the centre of the game.

## When to start

After [Towns and Cities](towns-and-cities-kickoff.md) has landed, so the ledger can list settlements. If that sprint is slow, start on groups and adopt settlements when they land. News That Scales builds on this sprint.

## Start from the current game

- `globe.gd`, `Globe.OVERLAYS`: Part 2's map views are Part 1's physical layers (true colour, temperature, rainfall, biomes, winds, ice, currents, hardships, plates). The design notes keep Part 1's mini-map drawer out of Part 2.
- `part2_hud.gd`: a chip per people, a pinned card, alert counts, mana, the tool dock, the layer badge and the pointer's tip.
- `history_panel.gd` (the record), `chronicles_panel.gd` (the voices), `society_trend.gd` (annual population and food), `weather_history.gd`.
- The snapshot: `get_state` builds a dictionary per group on Godot's main thread every snapshot (19 to 32 ms at 2,200 groups, see [the whole-planet report](the-whole-planet.md)); `SimCore.territory_wash`, `get_trade_view`.
- The design notes on data overlays ("80% painterly, 20% data-forward", "in the spirit of Civilization and Cities: Skylines") and the parked Observer, Strategist and Historical lenses.

## Build

- **Society views.** A view bar for Part 2 with its own map views: population density, peoples and borders, settlement rank, trade flows, food security and hunger, capabilities (or practices, until Capabilities You Can See lands), beliefs, speech and conflict. Each has a legend and reads well at globe and regional zoom. Part 1's physical layers stay available under a Planet group.
- **A ledger.** A full-screen book (or panel) with tabs: peoples (a sortable table: population, settlements, way of life, rule, beliefs, contacts), settlements (rank, population, growth, food, trouble), trade (the busiest routes and what moves), knowledge (who knows what and since when) and a timeline. Every row takes the camera to its place.
- **An outliner.** A short pinned list of places and peoples the player chooses to follow, with each one's state at a glance. News That Scales will use it to decide what always reports.
- **Data that scales.** Feed the views and the ledger from compact data built off the main thread or in the core, not from per-group dictionaries. Do not make `get_state` slower; make it faster if you can.

## Left to you

- The views' design: colours, legends, how each reads at each zoom, and how a view combines with the painted world (overlay, wash, or replacing it). Follow the existing palette and `ui_theme.gd`, or propose a change.
- Which tabs and columns the ledger needs; start small and useful.
- Where the ledger lives in the interface and how it opens.
- Whether to build the Historian, an unreliable in-world scholar accepted on Dec 9, as the ledger's voice or a later step.
- Whether the Observer, Strategist and Historical lenses become modes now.
- Charts: where a trend over time helps more than a table.

## Scope and boundaries

Views and reading tools. Do not change the simulation's rules. Keep the map the centre; the ledger supports it.

## Prove it

- Captures of every new view on the planetwide save at year 1301 and on an early save, at globe and regional zoom.
- A task test with someone new: find the largest city, the hungriest place, the busiest route and the people that most recently took up a practice, timed, with and without the new tools.
- Main-thread cost per snapshot on the planetwide save, before and after.

## Handoff

The views and their legends, the ledger's tabs, the outliner, the data path and its costs, the task test, captures, and what News That Scales should use.
