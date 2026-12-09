# Kickoff: Reading the World

## Vision

Make reading the world a skill with a visible payoff, and give a returning player a reason to press play. Three connected ideas from the [engagement and retention ideas](engagement-and-retention-ideas.md): **instruments that improve with use** (idea 3, the owner's favourite), **"Call it"** wagers on forecasts (idea 2), which are how instruments are earned, and a **recap when you return** (idea 1).

All three keep the pillar. A wager changes nothing about the world; an instrument reads real quantities earlier or more clearly and never invents a warning; a recap reads the saved record and shows nothing that did not happen.

## Start from the current game

Start from the then-current `main`; record the source commit, Windows build, seeds and saves. Read the forecast and warning flow (`society.h`, `part2_hud.gd`), the record (`history_panel.gd`, the record in `society.h`), the chronicles (`chronicles.h`, `chronicles_panel.gd`), mana from history (`society.h`; the technical design's "mana from history"), the save and load flow, and the design notes' "Mastery becomes automation" principle. If [Where the Story Begins](where-the-story-begins-kickoff.md) has landed, wire its hook for earlier instruments in hard starts.

## Build

- **Call it.** The player may mark a forecast ("this valley will go hungry within three years", "this will pass") once per trouble, final, with no stake and no effect on the people. When the outcome is known the record shows whether the call was right. A correct call on a hard case (several voices wrong, or a trouble the weather could not fix) earns a small reward. Reward only calls that beat the forecast's own odds, so marking everything "will pass" gains less than reading the causes.
- **Instruments.** A small set of readings that sharpen with experience, each narrow and tied to a place and a kind of trouble: a river gauge that shows a flood at least a season earlier, a dry-year signal that names the valley most at risk, a salt-stores reading for isolated bands. Each is earned by reading that kind of trouble correctly, and each shows the same cause text as the ordinary forecast. They are read-only: instruments never act on the land.
- **A recap on return.** On loading a save, offer a short, skippable recap built from the record: the warnings that became hunger, the town that doubled, the practice that crossed the river, the people that split. Each line links to a place and opens the causal record. A quiet stretch says so plainly. Let the player turn it off.
- **Currency.** The owner parked a second currency (see the design notes). Reward wagers and instruments in mana at first, record how much mana inflates, and report whether an "insight" currency, earned by reading well and spent only on instruments and a clearer record, would solve a real problem. Do not build it unless the evidence is clear and the owner agrees.

## Scope and boundaries

No stakes that affect people, no event-count rewards, no instruments that act on the world, no recap that contains an invented event. Instruments must not remove the need to look at the map. Do not change the forecast model; instruments read it. Keep the player-facing text short and let places and icons carry the story.

## Prove it

- Native tests for call resolution, the once-per-trouble rule and the beats-the-odds reward; confirm the always-"will pass" strategy loses to reading causes.
- Instruments: the same flood forecast arrives at least a season earlier with the gauge, with the same cause text, and never fires without real state.
- Recap: save a world, advance a century in a separate run, load the earlier save with the recap on, and check every line against a record entry; a quiet century says so. Check a very long and a very short history.
- Save and reopen with calls pending and instruments earned; determinism.
- A small playtest with someone new: do they use calls and instruments, and do they find the recap useful rather than noisy? Record observations separately from the checks.

## Handoff

Report the source commit, Windows build, seeds, saves and hardware; the calls, instruments and recap as built; the reward numbers and the mana-inflation reading; what the playtest showed; checks; and a recommendation on the second currency.
