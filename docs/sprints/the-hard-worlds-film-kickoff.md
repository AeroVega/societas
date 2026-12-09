# Kickoff: The Hard World's Film

## Vision

The eon film tells the story of the world the player built. A kind world gets a film like Earth's: an unhurried story of first life, oxygen, life coming ashore and spreading, and the first tool users. A hard world gets a different film that dwells on the features that will make the game hard: the long ice age, the thin and dry interior, the strait or desert that will keep peoples apart, the volcanic belt. The player should leave the film knowing, in the world's own images, what their choices cost and where their people will start.

Read "The eon movie" in the design notes and the decision in [Owner decisions](../design-notes.md#owner-decisions-dec-7-2026). It depends on [The World's Hardships](the-worlds-hardships-kickoff.md) (the readings and Time) and on [Where the Story Begins](where-the-story-begins-kickoff.md) (the chosen place); start this sprint only after both have landed on `main`.

## Start from the current game

Start from the then-current `main`; record the source commit, Windows build, seeds and saves. Read `eon.h` (milestones, life's spread, the species and what it inherits), `eon_film.gd` (camera, shown age, captions, timeline), `event_view.gd`, the technical design's film entry (five beats of 8 to 14 s, the camera, the shown age) and the arrival flow into Part 2. Note which milestones the film shows now and which simulation times and places they come from. The times and places come from the simulation; the camera, timing and wording are authored. Keep that split.

## Build the film that tells difficulty

- **Beats follow the hardships.** From the world's readings, choose which beats the film spends time on. A kind world keeps the Earth-like arc. A hard world adds or lengthens beats for its dominant hardships, each tied to a real cause and place in the simulation: an ice age that actually occurs, a basin that actually stays dry, a barrier that actually isolates. If no hardship is dominant, the film does not invent one.
- **The film's span follows Time.** The shown age and the film's total length reflect the world's time to first intelligence (the capped quadratic curve). The player must always see how much longer a hard world took, and the skip control stays available.
- **Say where and why.** The last beats go to the chosen start: why the first tool users arose there, what the place asks of them, which of the player's Part 1 choices shaped it. Show one concrete result of a Part 1 choice in the film, where the simulation supports the connection. Use the landscape to lead, and narration only where it helps. Once Part 2 begins, do not repeat the explanation as a gameplay callout.
- **Closing hand-off.** Each film ends with the same plain summary the Part 1 dials gave (Ease, Steadiness, Time and the start's difficulty), now with the film's story behind each, then into Part 2's arrival.
- **Authored but true.** Camera moves, durations and wording are authored. Which beats appear, and the ages and places they show, come from the simulation. A caption never states what the simulation did not produce.

## After the handoff

Part 2 should not expose the planetary History sidebar or its eons replay entry. That timeline belongs to the worldbuilding handoff. Keep Chronicles and the record of what happens to people in Part 2. Do not delete simulation history or change save data to hide the panel.

Check the transition by finishing or skipping the film. Once Part 2 opens, the sidebar should offer only history and information about the societies, not the planet’s timeline. Check that Chronicles and its keyboard shortcut still work, and that a shortcut cannot reopen the planetary panel.

## Scope and boundaries

Do not add new hardship measurements, a picker or reward changes; use the other sprints' outputs. Do not make the film longer without a cap: it must respect `T_max`, and a skip must always work. Do not require reading to follow it; text explains, the world shows. Keep the existing replay.

## Prove it

- Generate films for contrasting worlds (Earth-like, a long-winter world, an arid isolated world, a volcanic world, a tidally locked world) and check that each dwells on what makes it hard, with every dwelt-on feature traceable to a simulation cause.
- Check that two worlds that differ in one hardship produce films that differ in the matching beat, and that two Earth-like worlds produce nearly the same film.
- Confirm the film's length is bounded and that skip, pause, replay and save/reopen during the film still work.
- A labels-off review with someone who has not read the design notes: after the film, can they say why the world is hard?
- Frame-time check of the film at the usual preset; 2 fps 1% low bar.

## Handoff

Report the source commit, Windows build, seeds, saves and hardware; the beats and what chooses them; how Time sets the span; the contrasting-world films and what they showed; checks and frame times; and what the next film work should address (more milestones such as complex life, an ice age or a mass extinction, as the design notes' open question asks).
