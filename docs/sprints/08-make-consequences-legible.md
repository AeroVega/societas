# Sprint 8 proposal: Make consequences legible

Build on [Sprint 7](07-peoples-apart/REPORT.md). This is a draft handoff for Connie to refine before starting implementation. It does not change the [roadmap](../../ROADMAP.md) or decide open design questions.

## Playtest record

After Sprint 7's report was written, Connie reported at least an hour of hands-on play in the latest build. She got a sense of the current gameplay and how far she could progress. The exact build SHA, path through the game, and specific observations were not recorded in this conversation. That is owner playtest evidence, separate from the report's scripted checks and from a first-time player's uncoached experience.

## Goal

Make the existing Part 2 loop easier to read before adding more of it. The design rule is that the player shapes the physical world and people adapt; the player never directs their actions or beliefs. The world-memory direction adds a second rule: later consequences should leave evidence players can connect to their causes.

Use one chain to test both: move a river, see who gains or loses access to water or farmland, then investigate a later consequence through the terrain, a chronicle, or the existing event record. Use the behavior already in the build. Do not invent a new mechanic to make the test work.

## Assignment

1. Reproduce a known chain on the current Windows build. Record the source commit, seed, starting point, steps, and how long it takes to reach a meaningful consequence. Use an internal save or a known seed if it shortens the test, but do not pre-explain the cause to the player.
2. Observe where the chain becomes hard to follow. Ask: “What changed? What do you think caused it? What on screen made you think that?” Make the smallest improvement that fixes the observed break, preferably by clarifying or connecting signals already on screen. If no break is demonstrated, report the evidence rather than inventing a feature.
3. Check the same path after the change and check a hands-off run. The player should see what changed, point to evidence of its cause, and understand why intervention is optional. Check that warnings do not become more disruptive. Verify save/reopen preserves any evidence the change relies on; do not claim human validation from a script or screenshot.

## Stop line

No new powers, economic goods, cultural systems, presentation modes, or history UI. Do not redesign Part 1. Leave the long quiet stretch and similar-looking peoples as separate questions unless either demonstrably blocks this specific test. Keep one source of truth for the event and its cause.

In the sprint report, separate automated results, owner observations, and any independent player feedback. If no first-time player is available, say so and include a short uncoached playtest route. Hand back the evidence and any decisions Connie needs to make before opening up scope again.
