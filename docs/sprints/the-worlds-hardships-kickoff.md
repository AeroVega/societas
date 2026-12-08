# Kickoff: The World's Hardships

## Vision

Part 1 stops asking "will life start?" and starts asking "how hard will life be for the people who arise here?". The planet is always habitable. What the player shapes is how easily it is habitable, how long the first tool users take to appear, and in what ways their life will be difficult. Every edit to the planet should move a reading the player can see, understand and act on.

The decision is recorded in the [design notes](../design-notes.md#owner-decisions-dec-7-2026) under "Part 1 is rethought around how hard the society's life will be". Read it before anything else. This sprint builds its measurement half: the hardships, the dials and the readouts. Where the first peoples start, and the film that tells the difficulty, are separate kickoffs ([Where the Story Begins](where-the-story-begins-kickoff.md) and [The Hard World's Film](the-hard-worlds-film-kickoff.md)).

## Start from the current game

Start from the then-current `main`; record its source commit, Windows build, seeds and saves in the report. Read the current Part 1 interface and what it measures: `life.h` (the low coasts, `LifeOdds` and its five factors, the prebiotic chemistry), `assess_habitability`, the fate dials (`fate_dial.gd`), the habitable-zone bar, the ripple (`ripple.gd`), the mini-map column (`minimap_panel.gd`) and its first-life layer, `presets.h` (the preset tables and the difficulty summary), and the commit panel. Note which of these the eon history in `eon.h` still depends on for where and when life appears. The decision is to remove the cradles view and the habitability odds from the opening, not to keep them as scaffolding; separate what the player sees from what the simulation needs internally, and record anything internal that must stay.

## Build the measurement

- **Nine hardships, each scored 0 to 1 with a named cause.** Scarce fertile land, harsh or swinging climate, isolation, poor soil, scarce salt or metal, floods, droughts, volcanic and seismic risk, and few good first homes. Each comes from real simulation quantities the game already has (plant growth and food per person in a bad year, the weather's local swing, drainage and floodplains, salt hollows, the land's travel cost, the volcanic provinces) and carries the place or feature behind its score. Reuse the Part 2 food, water and travel models rather than writing parallel ones, so Part 1's reading predicts what Part 2 will feel.
- **Two families.** The five "means" hardships (fertile land, poor soil, salt and metal, few good first homes, isolation) feed **Ease**; the four "swings" (climate, floods, droughts, volcanic and seismic risk) feed **Steadiness**. Each family reads its worse hardships more heavily than a plain average, such as a weighted power mean, so one severe flaw is not hidden by many mild virtues.
- **The stage, not the start.** The planet-wide dials score the land the first people could ever reach, weighting the best places most, because the player chooses the start. A separate start-difficulty reading over an area around a chosen place belongs to [Where the Story Begins](where-the-story-begins-kickoff.md), but build the area-scoring function here so that sprint can call it, and test it on a few sample places.
- **Time to first intelligence.** `time = T_min + (T_max − T_min) × D²`, where `D` is overall difficulty (Ease and Steadiness combined by the same worst-weighted rule) from 0 for the kindest allowed world to 1 for the hardest. `T_max` is a hard cap, so no world makes the player wait without limit. Set `T_min` and `T_max` from Earth's own history, with the Earth-like preset near the low end, and record both with their reasons in the decision log.
- **Readouts.** The main readout shows only Ease and Steadiness, with Time beside them (and a slot for the start's difficulty). A detail view opens the nine hardships, their causes, and a small map for each in place of the first-life layer. After each edit, show which hardships moved and by how much, with the previous value as a ghost marker and a short note naming the edit's effect. Each preset's overall difficulty sits as a tick on the dials, so the player sees where the world falls between Earth-like and the hardest preset.
- **Tuning is yours.** The owner delegated the exact scores, weights and thresholds. Tune them against contrasting worlds and every preset until the dials rank worlds the way a player would expect, and write the numbers and reasons into the technical design's decision log.

## Scope and boundaries

Do not build the start picker, the food and water floor, the reward changes or the film changes; leave clear seams for them. Do not add a second currency. Do not make hardship scores a hidden number: every reading must name its cause on the planet. Keep the pillar: the readouts describe the world the player shapes, they never reward placing or commanding people. Presets stay as the difficulty choice and keep their six axes.

## Prove it

- Rank a set of contrasting worlds (Earth-like, a high-tilt world, a tidally locked world, a small dry world, a very wet world) and check that Ease, Steadiness and Time order them as a reader of the map would.
- Make one edit at a time (open a strait, raise a range, add an inland sea) and confirm that the ripple names the hardships that moved and that the globe shows why.
- Confirm Time is monotone in `D`, quadratic in shape, and never above `T_max`.
- Native tests for each hardship's score, the family combination, the curve and the cap; a determinism check; save and reopen with the new state.
- Labels-off, then labels-on, views of the per-hardship maps; ask someone who has not read the design notes what makes a given world hard.
- A matched performance run of Part 1 shaping at the usual preset, since scoring the whole planet on every edit has a cost; keep the existing 2 fps 1% low non-regression bar.

## Handoff

Report the source commit, Windows build, seeds, saves and hardware; the nine hardships and what each reads; the weights, thresholds, `T_min`, `T_max` and why; what was removed and what stays internal in `life.h` and `eon.h`; the contrasting-world rankings; checks and performance comparison; and the open questions that the start and film sprints inherit.
