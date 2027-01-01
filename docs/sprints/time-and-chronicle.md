# Time and the Chronicle

*January 1, 2027. A first implementation of time pacing and of reading history in the watched world, and the plan for what is left. [The vision](../vision.md) decides the direction.*

## What changed

**Time stops; the picture need not.** With time stopped in the watched world, water, clouds, people and animals go on moving. Options has "While time is stopped" to turn this off, and reduced motion turns it off too. Only the drawing moves: the year, the record, the people and the saved history do not.

The rule for anything drawn: what is read from history stands still (the season, the hour, where a storm is, what a village holds), and motion within that moment may go on (water running, a person walking a street, smoke rising). `main.motion_running()` is the one test for it. Animation never steps the simulation.

![Time stopped](time-and-chronicle/paused.jpg)

**Every speed, up to 30 years a second.** The watched world now has all ten speeds, from a second a second to 30 years a second (it stopped at a year a second). The speed in the bar opens a list of them, with Stop time and Resume. When the machine cannot keep up, the bar reads "30 years · now 6.2" in amber: what was chosen, and what is reached. Sandbox keeps its year a second.

![Running](time-and-chronicle/running.jpg)

![Speeds and the strip](time-and-chronicle/speeds.jpg)

**The Chronicle.** In the watched world the news strip is now the Chronicle: at most four events of what has mattered since time was last set running (at least ten years back), and a line that opens the record. It changes at most once every four seconds, never flashes and asks for nothing. Below a quarter of a year a second it admits smaller events too.

**The record.** It opens on "What mattered", with "Everything" and "Followed" beside it, 25 events a page. Events are ranked by their kind, by how much they changed the number of people, by whether they touch a followed people or place, and by being the first of their kind. Repeats are gathered only where something real ties them: one problem, one stated cause, or the same kind of thing at the same place or to the same people within ten years. "+14 alike" says how many. No event is written that the simulation did not write.

Choosing an event flies to where it was and shows what it grew from and what grew from it. It says how long ago that was and that the map shows the world as it is now. Reading never turns time back.

![Reading an old event](time-and-chronicle/revisit.jpg)

## What is kept, and for how long

| | Holds | Saved | Read by the rules |
| --- | --- | --- | --- |
| News (the strip in the managed game) | 60 items | yes | as before |
| The record | 240 entries | yes | yes |
| The archive, recent | 20,480 entries | yes (save version 72) | no |
| The archive, turning points | 8,192 entries | yes (save version 72) | no |

The record is unchanged: the rules and the map read it, and what it lets go now moves to the archive in place of being lost. When the archive's recent pages are full, the oldest page is let go. Its turning points (the arrival, naming, new peoples, first meetings, wars, upheavals, beasts, rivers and ground changed, what the person did, and places reaching a rank or a role) move to the second store; the rest is gone, and the record panel says how many.

![The record, before and after](time-and-chronicle/record.jpg)

Limits of this first version:

- Everyday entries from long ago are lost in a large world. See the measurement below.
- Only entries written after a world is first loaded by this build are archived. An older save starts with the 240 it has.
- The archive is held in memory and written whole into every save.
- A followed village's everyday entries are let go like any other's.
- The news feed is not archived.

A durable archive would differ in four ways: entries stored compactly (names and repeated sentences as references, most likely several times smaller), old pages written once beside the save in place of inside every save, an index by place, people and cause so that a story is not found by reading everything, and causes recorded by the rules for more kinds of event. The last needs changes to society rules, which this sprint did not touch.

## Measured

Seed 7, Level 8, from year 400, on the development PC (Laconia). Other work was running on it at times, so treat times and frame rates as rough.

**Nothing is dropped by speed, and the camera changes nothing.**

- Native test: the same 60 years at a season, a year and 30 years a second give byte-identical societies, and stepping while paused changes nothing.
- In the game: 200 years from one save with the camera still, and again with it moving six times between street and orbit, gave the same history (hash of the record, the chronicle's moments and every village's people and place).
- Saving and loading after 390 years gave the same hash, 13,474 entries kept and the followed place kept.
- Time stopped for 6 s at a village street: 6.25% of pixels changed (people walking) and the history hash did not. With the option off, 0.01%. Before this change, 0.04%.

**Volume.**

| | 150 years from year 400 | 700 years from year 400 |
| --- | --- | --- |
| Record entries written | 917 (6 a year) | 45,155 (65 a year) |
| News items | 323 | 4,052 |
| Events after gathering repeats | 419 | 10,083 |
| Of those, weighty enough for the strip and "What mattered" | 16 at most | 651 (0.9 a year) |
| Entries in the archive | 917 (0.37 MB) | 20,891 (8.9 MB) |
| Forgotten | 0 | 24,264 everyday entries, no turning points |

Trade and survival notes are most of it. The 240-entry record covers about 40 years of the smaller world and under 4 of the larger. The turning points' store held about 400 of its 8,192 after 700 years. The 150-year count of weighty events was taken before village mergers were weighted down, so it is an upper bound.

**What reaches the screen.** In 30 s of running, the Chronicle changed once at a week a second, 3 times at a year a second and 5 times at 30 years a second (at most 7 are possible). The news feed still stopped time 1, 1 and 3 times in those runs; before the change it stopped it once at each of the two speeds then available.

**Pace and cost.**

- 30 years a second is a ceiling, not a promise: 12 a second on average from year 430 to year 790, and 5 to 6 a second at the end with 1.8 million people.
- A year a second was kept at that size of world (29.9 years in 30 s).
- Frame rate at the region view stayed between 200 and 300 frames a second, unbenchmarked.
- Gathering and ranking the chronicle took 0.4 ms at 900 entries and 6 to 29 ms at 21,000. It runs on the main thread at most every four seconds while the strip or the record is showing, so in an old world it can cost a frame or two. Moving it off the main thread is the fix if that is felt.
- The archive adds about 430 bytes an entry to a save. Save and load time were not measured.

## One mode

Chronicles is to be the only way on from the age of life. This sprint did not remove the choice, because choosing Sandbox is the only way a new world reaches the environmental tools (rain, drought, rivers, ranges, what the land holds), the vision keeps Sandbox for now, and what a person may change is not decided. Removing the choice today would remove those tools.

Done:

1. Chronicles is listed first and already chosen.
2. Its description says what the speeds now are.

To do, in order:

1. **Decide** what a person may change after the age of life (Connie).
2. **Give the tools a place inside Chronicles**, as an experiment that is plainly marked as one: the record already says what the person did.
3. **Remove the choice.** Naming a people leads straight to watching: `name_dialog.gd` calls `choose_mode(CHRONICLES)` and the "The first tool users" save loses its purpose as the other way to play.
4. **Keep old saves as they are.** The mode is stored in the save. A Sandbox world stays a Sandbox world with its tools and its speed; a Chronicles world needs nothing. No save change and no rule change.
5. **Move the tools that use Sandbox for its speed** (`benchmark.gd`, `planet_tour.gd`) to the playtest switches.

## Next steps

1. Play-test the speeds and the strip, and set what "mattered" means from what people wanted to hear.
2. Make the news feed in the watched world stop slowing or stopping time, or make that a choice. It still does, as before.
3. Record causes for more kinds of event, so that fewer things look unconnected.
4. Durable archive, as above.
5. Chronology: a timeline of a place or a people over the archive.
6. One mode, as above.

## Conflicts to expect

- Save version 72. Another branch that also takes 72 must renumber. Builds before this one cannot open saves made by it.
- Shared shell files touched: the time bar in `hud.gd`, `news_feed.gd`, `history_panel.gd`, `main.gd` (`motion_running`, `visit_moment`).
