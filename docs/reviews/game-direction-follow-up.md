# Societas: follow-up on world memory and peoples

This discussion builds on the [December 5 direction review](game-direction-review-2026-12-05.md). It records design guidance and candidate tests for later sprints, not commitments to a particular sprint or implementation. The [Sprint 8 brief](../sprints/08-world-remembers.md) is the build assignment: one event, one adaptation, one visible trace.

## What lasts

- Let the consequences of an event determine what lingers. One dry summer may fade quickly; repeated smaller events can add up and change what people do. Don't pick a universal severity scale before testing useful examples.
- The story people tell, the habit they keep, and the trace they leave can fade at different rates. Let the map keep evidence longer than the game keeps the story on screen. Artifacts are optional clues, not collectibles. An old artifact may survive with only part of its story; show what is known and leave the rest uncertain.
- People carry learned habits when they move; places keep physical evidence. Newcomers can learn from a place without automatically inheriting the earlier people's habits.
- Prototype homeland attachment as one effect on where people resettle. A people that lived in a valley for generations might want to return while still avoiding the ground that flooded. Visits, rituals and other reasons to return can wait.

## How peoples come apart or together

- Distance alone should not split a people. A split should follow sustained loss of contact and habits that are learned locally and begin to diverge. Compare a long, connected river corridor with a much shorter mountain crossing where contact fades. The player should be able to see why the second split and the first did not; the chronicle can confirm what the map shows.
- Reunification is possible but harder than separation. Trade or contact can resume without shared identity. Test whether sustained exchange and shared practices can eventually bring peoples together; make that distinct from simply reopening a route.
- On build `276cb25`, Connie found the settlement halos useful for identifying individual settlements but slow for reading where one people's lands end and another's begin. Before building live war presentation, prototype readable regional outlines for land settlements actually use. Keep halos for individual settlements. Leave empty areas unclaimed and mixed areas visibly mixed. Test whether the player understands the map without opening a panel.

## Raids, war and population

- A raid is an incident; a war is an ongoing conflict the player can recognize while it is happening. Test whether the map makes it clear who is involved and what is changing, and whether the player wants to keep watching to see the outcome. Aftereffects matter, but should not be the first sign there was a war. The player still acts through physical conditions, not direct military orders.
- Let the population curve emerge from food and usable land: growth can slow when a place fills up, or people can spread to new land. It doesn't take a calamity to stop growth.
- Distinguish deaths from departures. Famine, raids, war, natural disasters and disease can affect population in different ways. A flood might empty a village mostly through displacement; disease might reduce population without taking away the farmland people need to recover. Start by making consequences readable, not by adding all these mechanics together.

## Visual detail and performance

On build `276cb25`, Connie found the graphics too basic for the finished game she wants. The goal is more visible detail, especially when inspecting a place up close, not necessarily more expensive rendering. Prototype detail by zoom: keep the regional view readable and try reusable silhouettes, textures and small variations at close range. Measure frame times rather than assuming the extra detail is free. For Sprint 8, make the one historical trace recognizable in its surroundings; a general art overhaul is out of scope.
