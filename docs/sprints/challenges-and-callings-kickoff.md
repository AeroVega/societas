# Kickoff: Challenges and Callings

Part of [the next level](the-next-level.md), Agency track, assignment 12. Playtest findings 11 and 12.

## Vision

There is always a challenge worth taking and something worth buying with what it earns. The world offers a few challenges at a time, drawn from what is happening in it: keep this valley fed through the coming drought, see these two peoples through a generation of peace, be there when the first ship reaches the far continent. Kept challenges pay mana and Acumen. Acumen buys a growing catalogue: Great People for every craft, festivals and rites, missions, monuments that outlast their builders, and instruments that sharpen the player's own sight.

## When to start

After [Powers That Grow](powers-that-grow-kickoff.md) has landed, so challenges pay into the new mana curve. Coordinate with [Capabilities You Can See](capabilities-you-can-see-kickoff.md) on new callings.

## Start from the current game

- `society.h`: `Promises` (three promises, "Bread for all", "Put down roots", "Many fires", each once per world, 10 mana each), `Flame` (Carry the Flame, the Third Path, the Spare Bowl), `GreatPerson`, and how Acumen is earned (2 for a kept promise or a fed generation, 1 for beating both Third Path forecasts).
- `acumen.cpp`: ten things Acumen buys: callings for granaries, canals, the plough, drying racks, the art of council and the rites of the river; two rites (lean years, guest right); two envoy missions (interpreters, reconciliation).
- `ui/promises.gd`, `flame_panel.gd`, `two_futures.gd`, `spare_bowl.gd`, `acumen.gd`.
- The [creative review](../creative-direction.md): the player's question "Who pays for the world I want?", and how each challenge was tested.
- The [engagement ideas](engagement-and-retention-ideas.md), which asked for player-led aspirations without rewards. The playtest replaces that: challenges should pay.
- The road ahead's monuments and faith ideas, and the accepted instrument idea ("mastery becomes automation" in the design notes).

## Build

- **A challenge generator.** Challenges built from templates, a place or people, and a span of time, chosen from the world's state so they are always relevant and achievable. Two or three on offer at a time; the player accepts, ignores or lets them expire. Each is judged by the simulation season by season, as the promises are, and recorded.
- **Template families** that grow with the world: stewardship (feed a valley, keep a route open, see a town to its hundredth year), peace and contact (a generation of peace, first contact, a grudge cleared), discovery (a mineral found, a sea crossed, a continent reached), restraint (a century without intervention), witness (be close by when something happens), and families that open with towns, cities and empires.
- **Rewards that scale** with difficulty, length and the size of the world, in mana or Acumen.
- **A larger Acumen catalogue:**
  - callings for more crafts, one for each capability that exists;
  - festivals and rites (harvest feasts, rites for the dead, pilgrimages that become routes, sacred groves that keep forests);
  - missions (marriage alliances, trade fairs, refuge for the displaced, a peace council that can end a war);
  - monuments a people raises at a sacred place, which stand as landmarks and later as ruins;
  - instruments for the player: a census, a trade lens, a seismograph, longer forecasts. Tie these to the views from [A Ledger for a Growing World](a-ledger-for-a-growing-world-kickoff.md) where they exist.
- **Data-driven catalogues**, so a later agent can add templates and rewards without touching the engine.
- **The existing challenges stay** and become entries in the library.

## Left to you

- The template set and how the generator picks, scores and words challenges. Make sure a challenge never pays for watching people suffer.
- The reward formula and the Acumen prices, tuned with Powers That Grow's mana curve over a full game.
- Which catalogue items to build first, and how each one's effect works in the simulation. Each must be checked by the core and fit the pillar: Acumen is rare, direct influence; people take up only what fits them.
- Whether the player can write a challenge of their own from the same parts.
- How challenges are offered without cluttering the map: a panel, a voice, a sign on the place.

## Decisions for Connie

- Whether a peace council may end a war. Today no mission does; assume it may, at a high price and only when both sides are weary.

## Scope and boundaries

Earning (challenges) and spending Acumen. Mana powers are Powers That Grow's. Keep challenges optional; the world runs the same if the player ignores them.

## Prove it

- On early, middle and planetwide saves, the challenges the generator offers across a century: how many, how varied, how many are achievable. No dead ends.
- Three challenges played to a verdict on each save, with the rewards paid and the record entries.
- Each new Acumen item used once, with its effect traced.
- Native tests for the generator's determinism, judging, rewards, the catalogue and save.
- A playtest: does the player always want something on offer?

## Handoff

The templates, the generator, the reward rules, the catalogue and each item's effect, how to add more, the long-game curve with Powers That Grow, captures, and items considered and dropped.
