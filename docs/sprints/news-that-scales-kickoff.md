# Kickoff: News That Scales

Part of [the next level](the-next-level.md), Information track, assignment 9. Playtest finding 6.

## Vision

When the people are a few hundred, a hungry camp is news. When they are millions, the player hears about the famine across a province, the war between peoples, the first city on a new continent and the places they chose to follow, and not about every village's lean season. Nothing important is missed: what does not interrupt is gathered into short summaries and kept in the record.

## When to start

After [A Ledger for a Growing World](a-ledger-for-a-growing-world-kickoff.md) has landed, because the outliner defines the places the player follows.

## Start from the current game

- `society.h`: `InterruptKind` (warnings, crises, moves, mana, settling, harvests, new peoples, contact, myths, raids, war and peace, culture, upheaval, stirrings), `Attention` (never, crises, problems, everything, or a mask of kinds), `Interrupt`, `ClockRequest` (pause or slow).
- The problems and their stages (`ProblemKind`, `ProblemStage`), the town badges and the warning flow; the design notes' "Town badges show trouble" and "Do not force a slowdown or a camera move because something happened elsewhere".
- `hud.gd` and `part2_hud.gd`: the bell beside the time controls, the alert counts and badges; `run_to_event` (the `F` key).
- The record (`RecordKind`, `history_panel.gd`) and the chronicles (`chronicles.h`, `chronicles_panel.gd`).
- The accepted "Omens" idea: a weak foresight ability for alerts with a confidence level.

## Build

- **A weight for every event.** Score each event by the share of the world's people it touches, whether it is the first of its kind (for the world, a people or a continent), whether it touches a followed place or one the player has acted on, its severity and its rarity.
- **A bar that rises with the world.** What interrupts depends on the weight against a threshold that grows with the society, so a one-village warning stops time early in the game and not when the world is global. Followed places and places the player has just acted on always report. The player's existing per-kind settings become overrides.
- **Three tiers.** Headlines can pause or slow time; a feed lists the rest as it happens; the record keeps everything. The feed gathers many small events into summaries ("twelve villages took up granaries this decade", "a dry decade in the eastern hills: 40 villages short of food").
- **Badges that scale.** On the map, gather many small troubles into one regional sign at a distance and separate them as the camera comes closer.
- **Omens, if they fit.** Optionally, a coming event shown with how sure the signs are.

## Left to you

- The weighting formula and the threshold curve, tuned on an early save, a middle save and the planetwide save.
- How summaries are grouped (by people, by region, by kind, by decade) and worded.
- What the feed looks like and where it sits.
- How region signs merge and split with zoom.
- Whether Omens belongs here or in a later sprint.

## Scope and boundaries

How events are chosen, gathered and shown. Do not change what happens in the simulation, and keep it deterministic: the same history must give the same interruptions. Keep the rule that the game never moves the camera on its own.

## Prove it

- Counts of interruptions per simulated century on an early save, a middle save and the planetwide save, before and after, at the default settings. The planetwide count should be small enough to play through.
- A list of what still interrupts on the planetwide save across a century, reviewed for anything that should not, and the record checked for anything missing.
- A followed village's trouble reports on the planetwide save.
- Native tests for the weights, the threshold and the summaries.

## Handoff

The formula and thresholds, the tiers, the summaries, the map signs, the counts before and after, what the player's settings now mean, and what was left for Omens.
