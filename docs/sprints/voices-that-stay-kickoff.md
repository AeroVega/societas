# Kickoff: Voices That Stay

## Vision

The living chronicles give a few voices a season, and each is said once and gone. A player has no one to become attached to. Let some voices recur: the ferryman at one landing, the miller below the rapids, as long as the place and its role last. They are not individuals the simulation tracks. They are the voices the chronicle already produces, keyed to a place and a role, so they stay put and change as the place changes. This is idea 6 in the [engagement and retention ideas](engagement-and-retention-ideas.md), which the owner likes: it makes players want to see what happens to a place without per-person simulation.

## When to start

This is the next independent handoff. While A Believable Landscape is underway, keep the first slice in the existing chronicle. Do not change warning behavior, the shared HUD, or the save format. Coordinate first if the work requires a change to shared code or state.

## Start from the current game

Start from the then-current `main`; record the source commit, Windows build, seeds and saves. Read `chronicles.h` (how voices are chosen each season and how wrong ones are explained), `chronicles_panel.gd`, the voices drawn on the map (`society_view.gd`), the record, `myths.h` and the places and roles that exist now in `economy.h` and `places_view.gd` (landings, harbours, granaries, mills if any, the works and halls of `culture.h`). Choose roles that already exist in the simulation; do not add roles only to have voices.

## Build

- **A role-and-place key.** A recurring voice belongs to a place and a role that the simulation already has. It exists while the role exists, and speaks about what that role would see: a landing's ferryman about the river's level and the boats; a granary keeper about stores.
- **They change with the place.** When a landing silts up, a trade route moves, a river is diverted or a practice replaces another, the voice changes what it says or ends, and the record says why. No voice outlives its role.
- **Same honesty as the chronicles.** Recurring voices follow the existing rules: many voices about one thing mark a real trouble, now and then one misreads it, and the record explains why afterward. A recurring voice can be wrong, too.
- **Visible and findable.** A recurring voice shows on the map at its place, with a quiet marker, and the player can follow one through the years: its earlier words, what changed. Provide a way to watch a place's voice without selecting people; there are no names of individuals.
- **No individuals.** Do not give a voice an age, a family, a death or a name implying a life. A role may carry a place-and-role label such as "the ferry at the Tarvo landing".

## Scope and boundaries

No per-person simulation, no named people, no control or teaching of the people by the player, no extra text volume that drowns the chronicles' existing hint role. Recurring voices must not make the chronicle louder; they replace some of the voices it already produces. Do not add roles that the simulation does not have.

## Prove it

- Follow one landing over two centuries in a scripted history and confirm that the voice changes only when the place's role does, with the record explaining each change.
- Silt a landing, divert a river and replace a practice; confirm the matching voice changes or ends and none lingers.
- Native tests for the key, the lifetime of a voice, determinism and save/reopen with recurring voices present.
- A labels-off review of the markers, and a small playtest: can a new player tell which voices recur and care what happens to one? Record observations separately.
- Check the text volume per season against the existing chronicle, and the added cost to the simulation and the interface.

## Handoff

Report the source commit, Windows build, seeds, saves and hardware; the roles used and why; how a voice's life is tied to the place; the two-century check; the playtest; checks and costs; and open questions, such as whether recurring voices should carry the player's attention toward a place that needs it.
