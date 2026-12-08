# Next ideas: engagement and retention

Mechanic and feature proposals aimed at one question: what makes a player start another session, and what makes them start another world? They are ideas to sharpen against the then-current code and `main`, not assignments, and none is a commitment. They were drafted by Claude (Sonnet 5.5) on Dec 8, 2026 from the design notes, the roadmap and the four merged sprints, and are for Connie to accept, reshape or drop. The [visual pass and river fairs](visual-pass-and-river-fairs.md) ideas are separate and more concrete.

Ideas 1, 2 and 3 are now the [Reading the World](reading-the-world-kickoff.md) kickoff and idea 6 is the [Voices That Stay](voices-that-stay-kickoff.md) kickoff; the others stay ideas.

## What each idea is tested against

Every idea must pass the same tests as any other feature.

- **Geography pillar.** The player changes physical conditions and never places or commands people. No idea here lets the player grant, teach, name a winner or steer a person.
- **World shows it.** A mechanic that matters has a visible consequence, and anything that moves follows real simulation state (see the [shared direction](README.md#shared-direction-for-future-sprints)).
- **No fixed ending.** There is no single win condition. Rewards recognise depth and variety of history, not speed or raw counts (see World legacy in the [design notes](../design-notes.md)).
- **No event spam.** A reward that counts events invites farming them. Each idea below says what keeps it honest.

## What the game already offers

A game stays engaging through a loop: notice something, understand it, act, see the result years later. Societas already has most of the pieces:

- **Notice:** forecasts, warnings and living chronicles.
- **Understand:** the causal record that traces a flood to a moved river.
- **Act:** local weather, a river's course, terrain, salt, paid for with mana.
- **See the result later:** remembered floods, abandoned sites, stories that change where a people settles.

The gaps are around the loop rather than inside it: what happens when the player comes back after a break, what the player wants across a whole world, how Part 1 pays off in Part 2, and what a player carries from one world to the next. The ideas follow those gaps.

## Ideas, in loose priority order

### 1. "Since you were last here": a return recap

A player who closes the game at year 3,100 and returns a week later should not face a blank map. On load, offer a short recap built from the saved record: the warnings that became hunger, the town that doubled, the practice that crossed the river, the people that split. Each line links to a place and opens the existing causal record. Skippable, and off after the first time if the player prefers.

- **Why it retains:** it answers "what was I doing?" and gives a reason to press play, the biggest drop-off risk in a long-running simulation.
- **Real state:** the recap only reads the chronicle and record that already exist. It adds no events and shows nothing that did not happen.
- **Check:** save a world, advance a century in a separate run, load the earlier save with the recap on, and confirm that each line matches a record entry and that a quiet century says so plainly.

### 2. Reading the forecast as a wager: "Call it"

Make attention a skill with a quiet payoff. When a forecast appears, the player may mark it: "this valley will go hungry within three years", "this will pass". No stake, no effect on the people. When the outcome is known, the record shows whether the player called it, and a correct call on a hard case (several voices wrong, a trouble the weather could not fix) earns a little extra mana or a sharper reading instrument (idea 3).

- **Why it retains:** it turns watching into a small, repeatable prediction game with a clear result, and rewards the detective play the design notes call for.
- **Real state:** the outcome comes from the simulation, as the forecast does. The wager changes nothing about the world, so the pillar holds.
- **Risk:** reward farming by marking every forecast both ways. Allow one call per trouble, make it final, and give a reward only for calls that beat the forecast's own odds.
- **Check:** play a world with calls enabled and confirm that marking every trouble "will pass" gains less than reading the causes first.

### 3. Instruments that improve with use

The design notes already say mastery becomes automation: catch tremors by hand and earn a detector. Extend that to Part 2 with a small set of readings that sharpen with experience, such as a river gauge that shows a flood a season earlier, a dry-year signal that names the valley most at risk, and a salt-stores reading for isolated bands. Each is earned by having read that kind of trouble correctly (idea 2), so the player's own skill becomes a visible upgrade.

- **Why it retains:** a steady, legible sense of getting better, without a skill tree and without making the player stronger over the people.
- **Real state:** an instrument reads real quantities earlier or more clearly. It never invents a warning.
- **Risk:** instruments that remove the need to look. Keep each one narrow and tied to a place and a kind of trouble.
- **Check:** a player who has earned the river gauge sees the same flood forecast at least one season earlier, with the same cause text.

This idea is the owner's favourite of the set (Dec 8, 2026).

### 4. Aspirations chosen at the start of Part 2

The design notes say the player picks their own aspirations. Make that a short, optional pick at the start of Part 2, in the player's words: keep a dry-grassland people fed through three droughts; let two valleys meet only by river; see a coastal people reach a second sea; grow a world where no town depends on one harvest. An aspiration is tracked against real state, shown as a quiet line in the legacy view, can be changed or dropped at any time and ends with a plain note of how it went, not a pass or fail screen.

- **Why it retains:** a goal gives a reason to keep one world going for hours, and the choice of goal is itself a decision that replays differently.
- **Real state:** every aspiration is a condition over data the simulation already has. A third party can read why it was met or missed from the record.
- **Risk:** a list of canned quests drifts toward a scripted game. Offer a small set of composable conditions, not a quest list.
- **Check:** pick an aspiration, play it out two ways, and confirm that the record explains the difference.

### 5. Part 1 pays off in Part 2: "What you planted"

The design notes call early shaping "planting the story" and rate it the stronger of two ideas, but it only pays off in later chapters. Make the payoff visible. When Part 2 reaches a consequence of a Part 1 choice (the river the player let carve a delta, the strait that kept two peoples apart, the salt lake they left), the record can say so: "This valley floods because of the basin you left open." A short chapter at the end of an era, or on request, lists the Part 1 choices that mattered most to this history.

- **Why it retains:** it ties the long opening to the story that follows and gives a reason to start over with different choices, since the world is a result of the first hours of play.
- **Real state:** the link comes from which terrain and climate features the events trace to, not from authored scripts. If nothing traces back, the list is empty.
- **Check:** build two worlds that differ in one Part 1 choice, play both to a village era, and confirm that the lists differ and each item is traceable.

### 6. Recurring voices in a place

The living chronicles give a few voices a season, and a voice is spoken once and gone. Without per-person simulation, a player has no one to become attached to. Instead, let a voice recur: the ferryman at one landing, the miller below the rapids, as long as the place and its trade last. They are not individuals the simulation tracks. They are the voices the chronicle already produces, keyed to a place and its role so they stay put and change as the place changes.

- **Why it retains:** attachment to a place and its voice is what makes a player want to see what happens to it, and it is a gentle way into a long game without per-person simulation.
- **Real state:** a recurring voice exists while its place's role exists. When the landing silts up or the trade moves, the voice changes or ends, and the record says why.
- **Risk:** implying a person who lives and dies. Keep the voices tied to roles and places, never to a named individual.
- **Check:** follow one landing over two centuries and confirm that the voice changes only when the place does.

### 7. A world to compare: shareable seeds and legacy cards

Because worlds are generated from a seed and shaped by the player, worlds can be compared. Offer a short card for a finished or paused world: its seed, Part 1 choices in a line each, its peoples, and a few of its most consequential records, with a small map. Players can trade seeds and Part 1 setups and compare how they went, with no leaderboard and no single score.

- **Why it retains:** it gives players something to talk about and a reason to try a friend's world. It makes the world-legacy idea concrete without requiring a settled formula.
- **Real state:** the card is built only from saved data. It ranks nothing.
- **Risk:** a shared seed only reproduces if the simulation is deterministic across builds. Check that before promising it; a shared card that cannot be reopened is worse than none.
- **Check:** export a card, load its seed and Part 1 setup on a clean install, and compare the early record with the original.

### 8. A historical lens with a scrubber

The design notes park a Historical lens. A first piece is a read-only time scrubber over saved history: drag back through the autosaves or a chronicle timeline and the map shows what each era looked like (towns, routes, river courses). It does not alter the live simulation.

- **Why it retains:** it lets the player show the world's history to themselves and to others, and rewards a long game with something to look back on. It also supports the "world with memory" direction.
- **Cost:** storing enough history to scrub is a real memory and save-size cost. Start from the checkpoints and records already kept, and measure the cost before committing.
- **Check:** scrub between two autosaves and confirm that the map matches each save; confirm that returning to the present loses nothing.

## Open question: a second currency

Mana is the only currency, and most ideas here and the hard-start rewards would pay in it. If wagers (idea 2) and instruments (idea 3) pay in mana, mana inflates and understanding competes with acting for the same budget. A second currency, "insight", earned by reading trouble correctly and spent only on instruments and a clearer record, would keep the two apart. The owner (Dec 8, 2026) feels one currency is wrong but sees no concrete need yet, so this is parked until ideas 2 and 3 are designed. See the [design notes](../design-notes.md#owner-decisions-dec-7-2026).

## Ideas considered and set aside for now

- **Daily or weekly challenge seeds.** They give a reason to return, but they pull toward a scoreboard and a fixed goal. Revisit after aspirations and legacy cards exist.
- **Achievements that count events.** They invite farming, which the design notes warn against. If added, base them on traced, consequential history only.
- **Naming and following individuals.** It is the strongest attachment tool, but it needs per-person simulation and risks the "command the actors" line. Recurring place voices (idea 6) test the appetite first.
- **Multiple dominant species and multiplanetary play.** They stay roadmap directions. They add scope without fixing the gaps above.

## Suggested order

If one sprint is spent on this, the smallest set that closes the loop is ideas 1, 2 and 3: a recap on return, a wager on the forecast, and instruments earned by reading well. They reuse the chronicle, the record and mana, add no new simulation, and can be tried with a small group of players. Ideas 4 and 5 need a decision on how aspirations are expressed and how events trace to Part 1 choices, so they deserve a design pass first. Ideas 6 to 8 depend on the answers to those.
