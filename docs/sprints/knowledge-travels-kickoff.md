# Kickoff: Knowledge Travels

## Vision

Make culture a living system that shapes how societies work, understand the world and organize themselves. Peoples should develop distinct identities from their histories and geography, exchange ideas through sustained contact, and adapt what they encounter to local needs. Conflict should redirect effort and resources, and can change institutions and shared beliefs as well as leave physical damage.

Build a connected cultural model spanning four dimensions: practical practices and technologies, language, belief and political organization. These dimensions should influence and respond to one another over generations. The result is not a mandatory march toward a single modern endpoint. Societies can diverge, borrow, adapt, resist, retain knowledge after contact ends, change under pressure, and disappear while leaving influence behind.

## Start from the current game

Start from the then-current `main`. Record its source commit, Windows build, seeds and saves in the report. Do not duplicate Sprint 14's graphics cleanup, placement, scale, overlay or CI work from PR 28.

Read the current group and people models, route and trade systems, chronicles and myths, persistent world memory, conflict, settlement records and visual presentation before designing the cultural layer. Separate established facts from proposals: language, technology and ideology are explicitly open in the design notes; this sprint is where their relationship and a first durable model should be worked out and built. Preserve the confirmed direction that people learn from experience and contact, while the player shapes physical conditions rather than directly teaching or commanding them.

## Build connected cultural progression

Create a model in which culture is more than a label or a technology score. Represent practices and useful knowledge, language and communication, shared beliefs, and political organization as related but distinct parts of a people's identity. Define how groups carry these across migration, how internal variation is handled, and what causes a people to change, divide or incorporate outside influence.

Make geography, history, trade and conflict real causes:

- **Independent development:** societies facing different resources, hazards and opportunities develop different practices and forms of organization. Do not give a whole biome a fixed cultural bonus or assign identity from a name alone.
- **Knowledge through contact:** sustained contact can carry techniques, words and ideas along actual routes. Exposure is not adoption. A society adopts or adapts an idea when its conditions, resources, existing practices and needs make sense of it. Several practices should be supported, not just one hard-coded transfer.
- **Language:** languages can remain distinct, change locally over time and influence how readily ideas travel. Contact can create borrowing or shared understanding without instantly merging identities. Keep this grounded in people and routes rather than a generic progress meter.
- **Belief and memory:** shared interpretations can grow from consequential experience and local stories, and can shape behavior. Beliefs should not be arbitrary modifiers or a way to reveal the player's existence; people never learn that the player is a god.
- **Political organization:** ways of coordinating can emerge from settlement, resource sharing, trade, collective works and conflict. They should affect what groups can organize and what obligations or tensions they face, rather than being a cosmetic title.
- **Conflict and change:** conflict consumes real effort and resources that would otherwise support civilian work. It can strengthen, weaken or transform forms of coordination and identity on all sides. Victory must not award technology automatically; losing societies can adapt, and costly conflict can leave long-term consequences.
- **Retention and loss:** closing a route stops new exchange but does not erase knowledge already used. Practices may persist, adapt or fade for understandable reasons. Migration carries some identity; newcomers and neighboring peoples can influence a place without automatically inheriting everything.

Tie the dimensions together through causal chains the game can explain. For example, a river settlement may develop storage and shared flood practices; those practices shape its language and stories; sustained trade carries some ideas to a neighbor, which adopts what fits its own materials; conflict later changes who coordinates shared works and which practices survive. Treat this as a kind of relationship to support, not a scripted scenario or required history.

The world should carry the evidence. Give adopted practices, communication and political organization visible consequences in work, settlement form, architecture, shared projects, or other established visual signals. Use chronicles and inspection to explain subtle changes and their causes, but do not make players read a tech-unlock banner to understand that societies differ or changed.

## Scope and boundaries

This is an ambitious foundation for culture as a connected, evolving system across the four dimensions. Build enough depth to show independent development, exchange, adaptation, persistence and conflict-driven change in more than one society and more than one type of practice. Favor reusable rules and data that can support further cultural history over bespoke scripted events.

The sprint does not need to populate every possible language family, belief, institution or technology across all eras. Do not create a complete catalog or a single linear technology tree, universal research currency, direct player teaching, or a victory technology reward. Do not turn culture into a collection of unrelated modifiers. Keep every state change explainable from the societies' conditions, experiences and contact.

## Prove cultural causality

Use reproducible societies and scenarios that cover:

- distinct practices and organization emerging under different geography or history;
- sustained peaceful contact carrying multiple kinds of knowledge, with receiving societies adopting only what fits;
- reduced or interrupted contact limiting new exchange while already-used knowledge persists or changes at its own pace;
- language and belief changing through internal history and contact without instant identity collapse;
- conflict redirecting effort and resources from civilian work and producing visible institutional or cultural effects for more than the victor;
- migration or political change carrying some traits while leaving others place-bound or contested.

Keep reasons traceable in simulation records. Use labels-off views to check that visible differences in work and settlement are recognizable. Ask unfamiliar viewers what distinguishes the societies, what they think was learned, and how conflict changed their lives. Record observations separately from automated checks.

Verify determinism, save/reopen, route interruption, retention and adaptation, and compatibility with existing trade, chronicles, myths, migration and world-memory behavior. Track simulation and rendering cost across the scenarios. Use a quick focused check during iteration and a matched performance run for sign-off, holding save, camera, speed, preset and hardware constant. Retain the existing 2 fps 1% low non-regression bar. Report inherited stutter separately from new cost; fixed-step clips establish readability, not smooth live play.

## Handoff

Report the source commit, Windows build, seeds, saves and hardware; the cultural dimensions and how they relate; what state is carried by groups, peoples and places; the causal rules for development, contact, adoption, conflict and retention; scenario and labels-off results; checks and performance comparison; inherited issues, new costs and limits. List the open design questions that should shape later culture and civilization work without making this sprint depend on an unbuilt technology catalog.
