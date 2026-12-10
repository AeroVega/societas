# The road ahead

The sprints after the five open kickoffs, in the order Connie chose on Dec 9, 2026. Each is a direction, not a plan. Write a full kickoff when the sprint before it lands, because what is built first will change the details. The first five are in the [kickoff index](README.md#kickoffs): Far-View Scenery, A Richer Landscape, Peoples You Can Tell Apart, Ruins That Remain and Reading the Rock.

The order follows what each sprint needs from the earlier ones. Faiths come before Omens and Fingerprints because the myths and costs read from them; Disasters come after Omens (so there is warning) and Miracles with Memory (so the player's stance has weight); Great People and the Historian come last among the systems because they build on memory, belief and the chronicles.

## 6. Many faiths

Beliefs today are four fixed kinds in `culture.h` (`kRiverGives`, `kLeanYears`, `kGuestRight`, `kWarDead`) that grow from what a people lives through. Replace that with a religion made of several axes, so that peoples end up with different faiths and not merely different amounts of the same four beliefs. Examples of axes, to be chosen and tested in the sprint:

- how the people see nature (fickle or ordered);
- how many powers they recognise (one, many, none);
- how they relate to their dead;
- whether the sacred is a place, a person or a law;
- whether they expect justice or luck;
- **how far they believe in a hidden hand.** This is the "your god is noticed" idea, reshaped by Connie: it is one axis among many, not a difficulty setting. A people whose experience repeatedly shows an unseen cause leans toward a hidden hand; a people with plain natural explanations leans away. Careless, repeated interventions push the axis. At one end, a people may look for the cause.

Axes move from what befell a people and whom it met, with no player control over what a people believes. Aim for at least five or six axes, so faiths combine into many distinct shapes. Faiths borrow through contact and drift with time apart, as speech does. Peoples You Can Tell Apart leaves a slot for visible faith markers; fill it here. Open: how much the faith changes what a people does, as opposed to what it says.

## 7. Omens

A weak ability to foresee. The warnings today are confident forecasts. An Omen is a rumour that sharpens: a region produces a vague omen ("the river is restless"), and sustained attention (zooming in, instruments like the river gauge, time spent watching) firms it into something specific. Three tiers are a good start: stirring, gathering, imminent. Omens give no exact dates. Build on [Reading the World](reading-the-world.md): they should feel like the same family of instruments. They matter most for Disasters, which need a long lead time. Open: how Omens differ from the existing warning flow, and whether they replace some of it.

## 8. Fingerprints that stay

Connie's favourite engagement idea. The people's myths and customs are made from what the player actually did: a river moved becomes "the Year the River Walked." The player should recognise their own hand in the story, so the telling is in the world's voice (a myth, a custom, a place name), never a narrator message. This respects the existing rule that Part 2 does not tell the player what they changed. A myth should crystallise only after a few generations, so the payoff is slow. It reads from the faith axes and the existing myth and record systems (`myths.h`). Open: how a myth drifts with each retelling, and how two peoples remember the same event differently.

## 9. Miracles with memory

An intervention costs more the more it contradicts a people's beliefs. A flood in a flood-myth culture is cheap; a flood in a sun-worshipping desert culture costs more and may start a new belief. This turns intervening into a design problem instead of a button. It reads the faith axes and the fingerprints already left behind. Open: what "cost" is (mana, time, a lasting change in belief) and how it shows without a new currency.

## 10. Rare disasters, three answers

Disasters are special, rare moments, not a recurring threat. Dial them conservatively: about one per people per several centuries, with a hard minimum gap and a longer warning for strained peoples. An Omen gives a long lead. The player chooses a stance:

- **Shield:** spend mana and history to soften it, so the people may credit the hand that helped.
- **Worsen:** make it harder, with real consequences in myth and faith.
- **Stay passive:** do nothing. This is a valid choice and is recorded as one.

The event itself cannot be undone; the player's stance shapes what it means, which feeds the myth and faith systems. Open: whether a disaster can strike a people that is doing well, and how to keep one rare enough to feel special while still being fair.

## 11. Great People, remembered

Semi-persistent, mortal characters. A person emerges from real conditions (a lawgiver in a long dispute, a navigator at a good harbour) and has a normal lifespan and their own chronicle voice. No immortals. When they die they become a memory that drifts with each retelling: a navigator might become a sea-god, a lawgiver a trickster, a heretic a forgotten name with a surviving custom. What lasts is the society's memory and its lasting influence on the people, such as a taboo or an inherited skill, which fades without reinforcement over centuries or millennia. Two peoples may remember the same person differently. Great People are rare. They depend on the faith axes and on the memory and myth systems. This is the only place the game keeps named individuals, so it needs a careful look at the rule in [Voices That Stay](reports/voices-that-stay.md) that voices are not individuals.

## 12. The Historian

An in-world scholar for a people: a name, a voice, and a habit of recording and sometimes misinterpreting. Their mistakes are corrected over time by evidence the player can see. Start with the chronicle panel; connect them to Omens later, so a Historian may misread an omen. The humour is part of the point: an unreliable narrator who is sometimes right for the wrong reasons.

## 13. Sky and light

A set of presentation ideas, parked last because they are cheap to slot in anywhere and good for morale between heavier sprints:

- **Skies that reflect the world.** Axial tilt, star type and magnetic field produce visibly different skies and auroras, so a red-dwarf world looks alien.
- **City lights from orbit.** As civilization spreads, night-side lights appear on the globe. The "lights coming on" shot becomes a visual climax.
- **Illuminated-manuscript chronicles.** The chronicles are drawn as a hand-illustrated codex: marginalia, woodcut-style scenes and map sketches that fill in as a people explores.

## Not pursued

Recorded so they are not proposed again without new reason.

- **Betting on prophecies.** No gambling mechanic. Omens replace it.
- **A new "zoom film."** The need is to keep detail visible farther out, which is Far-View Scenery.
- **Social and sharing features** (world cards, community picks, shared presets). Too early; the engagement notes already park world cards.
- **Other brainstorm ideas Connie did not pick:** dynasty meta-progression, daily seeds, a documentary export, "while you were away" reports, a mentor-voice tutorial, rival gods, challenge modes, cross-world contact, counterfactual rewind, an evidence board and causal threads, eras of silence and the several endings.

## Later

Audio (adaptive music by era and mood; each people's language heard in its names) is a category to revisit much later in development.

## Already tracked elsewhere

- Seasonal river fairs: [visual-pass-and-river-fairs.md](visual-pass-and-river-fairs.md).
- Local history playback and player-led aspirations: [engagement-and-retention-ideas.md](engagement-and-retention-ideas.md).
