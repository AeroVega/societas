# Kickoff: Where the Story Begins

## Vision

The player chooses, where the first peoples begin. Any land can be inspected, but only a site that meets the food and fresh water floor can be confirmed. The choice has a large effect on the early game. A desert start, a river-valley start and a polar start are different games, because the people begin with that place's food, water, warmth, shelter, salt and neighbours, and their first practices, beliefs and routes grow from it.

This is the one accepted exception to the geography pillar (the player places the first people, once, at the commit). Read "The player chooses where the first peoples begin" and the paragraphs after it in the [design notes](../design-notes.md#owner-decisions-dec-7-2026). It builds on [The World's Hardships](the-worlds-hardships-kickoff.md), whose area-scoring function reads how hard a chosen place is; do this sprint after it.

## Start from the current game

Start from the then-current `main`; record the source commit, Windows build, seeds and saves. Read how the homeland is chosen today (`eon.h`: the species' homeland, `homeland_forest` and the biome rule; the technical design's "where the first tool users appear" entry), the lock list and commit panel (`commit_panel.gd`), the eons' history and the arrival in `eon.h`, how Part 2 starts (the people's first groups and their `Survival` home stage, `people.h`, `survival.cpp`), the known land and its reach (`kMaxKnownKm`, `kHomelandRadiusKm`, `past_known_edge`), the region view for the homeland (`region_view.gd`) and the mana awards in `society.h`. Find everything that assumes the homeland is chosen by the simulation, including the arrival text, the compass and the first mana moments.

## Build the choice

- **A start picker at the commit.** The player points at any land on the globe. The picker shows, for that place, how hard it is and why (the start's own difficulty from the hardships sprint's area scoring, with its causes), and what the people will start with. It sits in the commit flow and is part of the lock list: the start is chosen once and locked at the commit.
- **A floor for food and water.** A start must pass a baseline so the people do not die off at the opening. The proposed test: fresh water within a short walk (a river, a lake or a spring), and wild food that in a bad year of the place's own climate (about one in twenty, from the weather's local swing) still feeds the opening band for the year. Use the same food and water models Part 2 uses. The map greys out failing places, says which part failed and by how much, and offers the nearest place that passes. A polar coast with fish and sea mammals can pass; an inland ice cap cannot, and the player can edit the planet until their choice does. Set the thresholds from the models and record them with their reasons.
- **The known land is centred on the choice.** Measure the 1,500 km reach (`kMaxKnownKm`) from the chosen start instead of the simulation's homeland, so every trouble the people meet is one the player's weather can still answer. Check each place that uses the homeland as an origin.
- **The people begin there.** The first groups, their way of life and their opening survival state follow from the chosen place: a desert band is not a forest band. Cover the extremes, including a polar coast, a high desert and a rainforest, and make sure none starts in a state the opening loop cannot run.
- **Higher risk, higher reward.** Scale mana from milestones by the start's difficulty, from the base amount at the easiest start up to about double at the hardest (tune the curve in play). Only milestones reached count; choosing a hard start earns nothing by itself and cannot be farmed. Add a larger opening store of mana for hard starts, a mark on the world's record naming the hard start and how it went, and a founding story the first people tell about the place, only when they come through a lean first generation. Keep any hard-start instrument integration out of this sprint. The first [Reading the World](reading-the-world-kickoff.md) slice works independently.
- **Say why they are there.** The arrival and the record state the choice plainly ("you chose the high desert; here is what it asks of them"), so the exception is visible and the pillar's cost is honest.

## Scope and boundaries

Do not change the film beyond what the arrival needs; [The Hard World's Film](the-hard-worlds-film-kickoff.md) owns it. Do not add a second currency. The player never chooses what the people do, and never chooses a start again after the commit. Do not let a start place people the simulation cannot sustain; the floor is the guard. Keep Legacy groups' rules unchanged.

## Prove it

- Native tests for the floor (a place that passes, fails on water, fails on food, and the nearest-valid search), the reach measured from the start, the reward scaling and the no-farming rule.
- Start the same world from five contrasting places (river valley, desert, polar coast, forest, mountain valley), run Part 2's opening for each, and compare the first fifty years: where the band moves, what it stores, when it settles, what troubles come. Report that they differ for reasons the record can trace.
- Check that no start leaves a trouble that the weather tools cannot reach inside the known land.
- Save and reopen at the picker, after the commit and mid-opening; determinism; refuse an old save clearly.
- Labels-off views of two or three starts at the opening, and a short unfamiliar-viewer check of whether they can say what each place asks of its people.
- A matched performance run of the opening from a hard start; keep the 2 fps 1% low bar.

## Handoff

Report the source commit, Windows build, seeds, saves and hardware; the picker and its flow; the floor's test and thresholds; every place the homeland assumption was removed; the reward curve and the other rewards built; the five-start comparison; checks and performance; and open questions, including a start in an extreme place and how to keep an easy start from always being the best choice.
