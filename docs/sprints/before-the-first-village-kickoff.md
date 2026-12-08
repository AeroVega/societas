# Kickoff: Before the First Village

## Vision

After the eons film, the player meets a small band learning how to live in the world, not a medieval town in miniature. The early game should be a substantial survival and settlement story. Groups weigh whether to keep moving or stay: seasonal food, hazards, shelter, fire and stored supplies change the cost of each choice. A first hearth should feel like an event; a permanent village should feel earned by the conditions that make it viable.

Geography should shape the strategies groups can sustain. A fertile valley may support reliable surplus and storage sooner. A tundra band may remain mobile longer while building skill around insulated shelter, seasonal caches and preserving food. The system should allow several plausible ways of life, not assign a single biome bonus or march every group through the same ladder.

## Start from the current game

Start from the then-current `main`. Record its source commit, Windows build, seeds and saves in the report. Do not duplicate Sprint 14's graphics cleanup, placement, scale, overlay or CI work from PR 28.

Read the eon handoff, society and group simulation, food and weather rules, migration and settlement behavior, records, memory, and current settlement presentation before designing new mechanics. Reuse the current food, seasons, migration and settlement systems wherever they can carry the new loop. Identify which existing jumps make the first society feel too advanced or too settled and establish the observable early-game changes the sprint is meant to create.

## Build a real early survival loop

Create a connected progression from mobile band to durable village. Include the capabilities and pressures needed to make mobility versus settlement a meaningful decision:

- temporary shelter and protection from local conditions;
- gathering and other viable ways to find food before reliable cultivation;
- controlled fire where it changes warmth, safety, preparation or preservation;
- food storage and seasonal caches that help groups survive lean periods;
- migration and return decisions shaped by food, weather, hazards, shelter and stored supplies;
- a transition to permanent settlement when a group's circumstances support staying, with durable homes and food stores that make the change visible.

These are coupled parts of a survival system, not a checklist of unlocked buildings. Define the conditions and tradeoffs that make each useful. A strategy should create strengths and vulnerabilities: mobility can avoid a local shortage but limits what can be built and stored; staying can secure a harvest and storage but exposes a group to local hazards and bad seasons. Use additional livelihoods, such as fishing, hunting, herding or cultivation, where they create real alternatives shaped by land and season.

Make practices and milestones legible through the world: people returning with food, a hearth in use, supplies entering a cache, shelters weathering a season, or a camp becoming permanent homes. Records can explain exact causes, but the player should see the change and understand its likely reason without a research popup. Pace transitions so there is time to watch people live between them; do not create engagement by merely slowing the clock.

The player remains an indirect force. People learn from the outcomes of their own experience and from the conditions they encounter. Do not add research buttons, direct orders to migrate or settle, or a mandatory path through every livelihood. Geography and the player's physical changes to it shape opportunities; they do not grant blanket biome multipliers.

## Make the opening varied and testable

Use reproducible starts that contrast a fertile valley and tundra over the same elapsed time, with checkpoints through the mobile, transitional and settled phases. Add controlled reruns that change one meaningful environmental constraint, so the outcomes can respond to conditions rather than being assigned by the biome label. Include enough variation to show more than one viable strategy, and record when and why each group changes course.

Check that the simulation explains the cause of migration, seasonal survival, storage and settlement in its records. Keep the visual states tied to those facts. A group must not appear to gather, preserve, build or settle unless the simulation says it did.

## Scope and boundaries

Build a broad, playable opening loop with multiple sustainable strategies and a clear movement from mobile life to permanent settlement. Treat this as a full early-society system whose survival capabilities work together, not a short introductory vignette. Keep its focus on survival and settlement before villages; later cultural progression belongs to the following sprint.

Do not force one route through all livelihoods, turn survival into a research menu, or use a single global countdown to trigger milestones. Reuse existing systems where possible, and document any new state, transition rules and effects on later systems.

## Prove the opening

Compare the valley and tundra starts at matched elapsed times and checkpoints. Include a rerun with one environmental constraint changed. Ask an unfamiliar viewer to distinguish a mobile camp from a permanent village and explain one visible reason for the timing or strategy difference, without a research popup. Record the viewer's interpretation separately from scripted checks.

Verify save/reopen across the transition, deterministic outcomes from the same seed, viable alternate livelihoods, and that later society and trade systems still work when their prerequisites are reached. Check that no group is forced into a village solely to satisfy a timer and that changes in food, shelter or hazards produce understandable consequences.

Use quick focused checks during iteration and matched performance runs for sign-off. Hold save, camera, speed, preset and hardware constant; retain the existing 2 fps 1% low non-regression bar. Report inherited stutter separately from new cost. A fixed-step clip proves visual readability, not smooth live play.

## Handoff

Report the source commit, Windows build, seeds, saves and hardware; the survival rules and tradeoffs; the scenarios and checkpoint outcomes; the visible states and their simulation facts; player observations; checks, benchmark comparison, inherited issues and remaining limits. List which later capabilities can build on this loop and which decisions remain open, without treating the later cultural sprint as a prerequisite.
