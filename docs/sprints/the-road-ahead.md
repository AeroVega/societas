# The road ahead

> **Not an active plan.** It was written for the earlier game. The direction since January 1, 2027 is in [the vision](../vision.md) and the next work in [Simulation First](simulation-first.md). Kept as evidence.

These are directions to revisit, not an implementation order. The five sprints that came before them (Far-View Scenery, A Richer Landscape, Peoples You Can Tell Apart, Ruins That Remain and Reading the Rock) have landed; their reports are in the [sprint index](README.md). The [December 13 playtest](../reviews/playtest-2026-12-13.md) proposes newer themes that these ideas can fit into. Write a full kickoff only when current play shows the next system is needed.

Build on existing beliefs, warnings, myths and chronicles where useful. Refine each idea against current play before writing a kickoff.

## 6. Many faiths

Beliefs today are four fixed kinds in `culture.h` (`kRiverGives`, `kLeanYears`, `kGuestRight`, `kWarDead`) that grow from what a people lives through. Replace that with a religion made of several axes, so that peoples end up with different faiths and not merely different amounts of the same four beliefs. Examples of axes, to be chosen and tested in the sprint:

- how the people see nature (fickle or ordered);
- how many powers they recognise (one, many, none);
- how they relate to their dead;
- whether the sacred is a place, a person or a law;
- whether they expect justice or luck;
- **how far they believe in a hidden hand.** This is the "your god is noticed" idea, reshaped by Connie: it is one axis among many, not a difficulty setting. A people whose experience repeatedly shows an unseen cause leans toward a hidden hand; a people with plain natural explanations leans away. Careless, repeated interventions push the axis. At one end, a people may look for the cause.

Axes move from what befell a people and whom it met, with no player control over what a people believes. Aim for at least five or six axes, so faiths combine into many distinct shapes. Faiths borrow through contact and drift with time apart, as speech does. Peoples You Can Tell Apart leaves a slot for visible faith markers; fill it here. Open: how much the faith changes what a people does, as opposed to what it says.

## 7. Fingerprints that stay

Connie's favourite engagement idea. The people's myths and customs are made from what the player actually did: a river moved becomes "the Year the River Walked." The player should recognise their own hand in the story, so the telling is in the world's voice (a myth, a custom, a place name), never a narrator message. This respects the existing rule that Part 2 does not tell the player what they changed. A myth should crystallise only after a few generations, so the payoff is slow. It reads from the faith axes and the existing myth and record systems (`myths.h`). Open: how a myth drifts with each retelling, and how two peoples remember the same event differently.

## 8. Miracles with memory

An intervention costs more the more it contradicts a people's beliefs. A flood in a flood-myth culture is cheap; a flood in a sun-worshipping desert culture costs more and may start a new belief. This turns intervening into a design problem instead of a button. It reads the faith axes and the fingerprints already left behind. Open: what "cost" is (mana, time, a lasting change in belief) and how it shows without a new currency.

## 9. Rare disasters, three answers

Disasters are special, rare moments, not a recurring threat. Dial them conservatively: about one per people per several centuries, with a hard minimum gap and a longer warning for strained peoples. Use the existing warning flow, which should become more informative as the player investigates. The player chooses a stance:

- **Shield:** spend mana and history to soften it, so the people may credit the hand that helped.
- **Worsen:** make it harder, with real consequences in myth and faith.
- **Stay passive:** do nothing. This is a valid choice and is recorded as one.

The event itself cannot be undone; the player's stance shapes what it means, which feeds the myth and faith systems. Open: whether a disaster can strike a people that is doing well, and how to keep one rare enough to feel special while still being fair.

## 10. Great People (first version built)

Acumen now brings a rare, mortal Great Person into a community. Each has a calling (a practice such as a river engineer's canals or a fish curer's drying racks, the art of council or the rites of the river). A teacher of a practice works at home at 16, among their people at 32 and within 600 km of their birthplace at 52; a council speaker or river oracle reaches their whole people at 16 and renews that work at 32. The design and its first tests are in the [creative review](../creative-direction.md). Still to refine: why the simulation needs named individuals beyond these callings, how their stories differ from the recurring voices and collective memory, and how many more callings the wider capabilities would need (see the playtest's Theme D).

## 11. Sky and light

A set of presentation ideas, parked last because they are cheap to slot in anywhere and good for morale between heavier sprints:

- **Skies that reflect the world.** Axial tilt, star type and magnetic field produce visibly different skies and auroras, so a red-dwarf world looks alien.
- **City lights from orbit.** As civilization spreads, night-side lights appear on the globe. The "lights coming on" shot becomes a visual climax.
- **Illuminated-manuscript chronicles.** The chronicles are drawn as a hand-illustrated codex: marginalia, woodcut-style scenes and map sketches that fill in as a people explores.

## Not pursued

Recorded so they are not proposed again without new reason.

- **Betting on prophecies.** No gambling mechanic.
- **A new "zoom film."** The need is to keep detail visible farther out, which is Far-View Scenery.
- **Social and sharing features** (world cards, community picks, shared presets). Too early; the engagement notes already park world cards.
- **Other brainstorm ideas Connie did not pick:** dynasty meta-progression, daily seeds, a documentary export, "while you were away" reports, a mentor-voice tutorial, rival gods, challenge modes, cross-world contact, counterfactual rewind, an evidence board and causal threads, eras of silence and the several endings.

## Later

Audio (adaptive music by era and mood; each people's language heard in its names) is a category to revisit much later in development.

## Already tracked elsewhere

- Local history playback and player-led aspirations: [engagement-and-retention-ideas.md](engagement-and-retention-ideas.md).
