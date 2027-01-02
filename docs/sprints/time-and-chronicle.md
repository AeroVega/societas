# Time and the Chronicle

*January 1, 2027. A first implementation of time pacing and of reading history in the watched world, and the plan for what is left. [The vision](../vision.md) decides the direction.*

## What changed

**A pause is a true pause.** Stopped time holds history and everything drawn of the world: water, clouds, smoke, people, boats, animals and marks. The camera and the interface go on. `main.motion_running()` is the one test for anything that animates. Two things are not held: the films of the age of life's chapters, which play while their years are not counted, and a strike the worldbuilder makes while paused, which still shows itself landing.

**To watch a living scene, use the slowest speed.** At a second a second, people walk and water runs while history advances by a second for each second. The speed list calls it "linger".

![Time stopped](time-and-chronicle/paused.jpg)

**Every speed, up to 30 years a second.** The watched world now has all ten speeds, from a second a second to 30 years a second (it stopped at a year a second). The speed in the bar opens a list of them, with Stop time and Resume. When the machine cannot keep up, the bar reads "30 years · now 6.2" in amber: what was chosen, and what is reached. Sandbox worlds from before keep their year a second.

![The speed list, with the choice of what stops time](time-and-chronicle/speeds.jpg)

**Nothing stops time unless you ask.** By default no event stops or slows time in a world that is not managed. Options has "Events stop time" (Never, Turning points, Crises and warnings), and the speed list has the same choice. With it on, the per-kind list can refine it. The management layer keeps its own setting and behaviour.

**The Chronicle.** In the watched world the news strip is now the Chronicle: at most four events of what has mattered since time was last set running (at least ten years back), and a line, "Since year X · N entries · Read them", that opens the record on exactly those years. It changes at most once every four seconds, never flashes and asks for nothing.

**Catching up.** The record offers the last three stretches that time ran ("While time ran"), each to be read by itself. They are remembered until the world is closed; a run shorter than a year joins the next.

**The record.** It opens on "What mattered", with "Everything" and "Followed" beside it, 25 events a page. Events are ranked by their kind, by how much they changed the number of people, by whether they touch a followed people or place, and by being the first of their kind. Repeats are gathered only where something real ties them: one problem, one stated cause, or the same kind of thing at the same place or to the same people within ten years. "+14 alike" says how many. No event is written that the simulation did not write.

**Missing is not the same as none.** An opened event says whether no cause was recorded, or a cause was recorded and is no longer kept. Where nothing kept grew from it but entries have been let go, it says there may have been some. A world saved before version 72 says how many earlier entries it let go with no archive to take them.

Choosing an event flies to where it was and shows what it grew from and what grew from it. It says how long ago that was and that the map shows the world as it is now. Reading never turns time back.

![Reading an old event](time-and-chronicle/revisit.jpg)

## What is kept, and for how long

| | Holds | Saved | Read by the rules |
| --- | --- | --- | --- |
| News (the strip in the managed game) | 60 items | yes | as before |
| The record | 240 entries | yes | yes |
| The archive, recent | 20,480 entries | yes (save version 72) | no |
| The archive, turning points | 8,192 entries | yes (save version 72) | no |

The record is unchanged: the rules and the map read it, and what it lets go now moves to the archive in place of being lost. When the archive's recent pages are full, the oldest page is let go. Its turning points (the arrival, naming, new peoples, first meetings, first harvests, wars, upheavals, beasts, rivers and ground changed, what the person did, and places reaching a rank or a role), the first of each kind still held, and any entry that a kept one names as its cause move to the second store. The rest is gone, and the record panel says how many. The second store is bounded too (8,192), and its oldest page goes when it is full.

![The record after 645 years](time-and-chronicle/record.jpg)

Limits of this first version:

- Everyday entries from long ago are lost in a large world. See the measurement below.
- Keeping a cause does not keep everything that grew from it: effects of an event can be let go while the event stays.
- Only entries written after a world is first loaded by this build are archived. An older save starts with the 240 it has.
- The archive is held in memory and written whole into every save.
- A followed village's everyday entries are let go like any other's.
- The news feed is not archived.
- The list of stretches that time ran is not saved. Nor is the Experiments switch.

A durable archive would differ in four ways: entries stored compactly (names and repeated sentences as references, most likely several times smaller), old pages written once beside the save in place of inside every save, an index by place, people and cause so that a story is not found by reading everything, and causes recorded by the rules for more kinds of event. The last needs changes to society rules, which this sprint did not touch.

## Measured

On the development PC (Laconia). Other work was running on it at times, so treat times and frame rates as rough.

**Pause and the slowest speed**, in a real window at a village's land in a new world:

- Paused, two pictures 3 s apart differed in 0.000% of pixels.
- At a second a second, two pictures 3 s apart differed in 16% of pixels, the scene's clock ran 4.9 s and history advanced 1.5e-7 years (about 5 seconds).
- Each of the ten speeds was run for 2 s with stops off. None stopped time. Up to 10 years a second each was within 4% of what was asked; 30 years a second reached 27.6.

**Again with `main` merged in** (the flat thematic map and true-scale terrain): paused frames differed in 0.000% of pixels on the land and on the flat map; all ten speeds ran with no stops, 30 years a second reaching 29.0; opening a record event from a thematic layer stayed on the flat map at the event; 60 years with a still and a moving camera gave the same history. At 1 second a second the clock of the day shows, so a village may be in night.

**Nothing is dropped by speed, and the camera changes nothing.**

- Native tests: the same 60 years at a season, a year and 30 years a second give byte-identical societies, stepping while paused changes nothing, and the slowest speed advances history.
- In the game: 60 years from one save at year 645 with the camera still, and again with it moving between street and orbit, gave the same history (hash of the record and every village's people and place).
- Before the retention rules below changed: saving and loading after 390 years gave the same hash, 13,474 entries kept and the followed place kept.

**Volume.**

Measured on seed 7 from year 400, before cited causes and first harvests were also kept, so the turning points' store now holds somewhat more than this.

| | 150 years from year 400 | 700 years from year 400 |
| --- | --- | --- |
| Record entries written | 917 (6 a year) | 45,155 (65 a year) |
| News items | 323 | 4,052 |
| Events after gathering repeats | 419 | 10,083 |
| Of those, weighty enough for the strip and "What mattered" | 16 at most | 651 (0.9 a year) |
| Entries in the archive | 917 (0.37 MB) | 20,891 (8.9 MB) |
| Forgotten | 0 | 24,264 everyday entries, no turning points |

Trade and survival notes are most of it. The 240-entry record covers about 40 years of the smaller world and under 4 of the larger. The turning points' store held about 400 of its 8,192 after 700 years. The 150-year count of weighty events was taken before village mergers were weighted down, so it is an upper bound.

**What reaches the screen.** In 30 s of running, the Chronicle changed once at a week a second, 3 times at a year a second and 5 times at 30 years a second (at most 7 are possible).

**Pace and cost.**

- 30 years a second is a ceiling, not a promise: 12 a second on average from year 430 to year 790, and 5 to 6 a second at the end with 1.8 million people.
- A year a second was kept at that size of world (29.9 years in 30 s).
- Frame rate at the region view stayed between 200 and 300 frames a second, unbenchmarked.
- Gathering and ranking the chronicle took 0.4 ms at 900 entries and 6 to 29 ms at 21,000. It runs on the main thread at most every four seconds while the strip or the record is showing, so in an old world it can cost a frame or two. Moving it off the main thread is the fix if that is felt.
- The archive adds about 430 bytes an entry to a save. Save and load time were not measured.

## One way in

A new world asks for a name and goes on as Chronicles. There is no Chronicles or Sandbox choice.

The environmental tools (rain, clear skies, rivers, ranges, salt, what the land holds and the other powers Sandbox offered) are on the World page under **Experiments**, last and closed. Opening them makes them free and reaches the whole planet; the bar then reads "Chronicles · experimenting". What is done with them changes the world and is written in the record. How they belong in watching is still not decided. No Mana, Acumen, goals or challenges come back.

The switch is not saved and is not part of the world's state: a loaded world has the tools put away.

![The experimental tools open](time-and-chronicle/experiments.jpg)

**Old saves.** A Sandbox world stays a Sandbox world, with its tools and its year a second. A Chronicles world stays as it was. An unnamed save from an older build ("The first tool users") now asks for a name and goes on as Chronicles, where it used to offer both. The retired management layer still offers both.

Still to do: decide how the experiments belong, and move `benchmark.gd` and `planet_tour.gd`, which use Sandbox for its speed, to the playtest switches.

## Try it

Build a folder to play with `tools/export-playtest.ps1 -NewGameOnly`, then run `build/new-game/Societas.exe`. It keeps its saves and settings apart from your own. About five minutes:

1. **New game.** Give the world a name. It goes on as Chronicles; no mode is asked.
2. **Pause** and drag the camera. Nothing in the world moves.
3. In the speed list, choose **1 second/s**. Water runs and people walk; the date hardly moves.
4. Choose **30 years/s** for about fifteen seconds, then pause. Nothing stopped you. Under the Chronicle, read "Since year X · N entries · Read them".
5. Open an event: why it happened, what followed, and the flight to where it was.
6. **World > Experiments** opens the environmental tools. Put them away again.
7. At the foot of the speed list, **Events stop time > Turning points**, and let time run.

## Next steps

1. Play-test the speeds, the strip and the catch-up, and set what "mattered" means from what people wanted to hear. The first of each kind gets a bonus, so on the strip an old first can outrank a newer event such as a fourth people arising.
2. Decide how the experimental tools belong in watching.
3. Record causes for more kinds of event, so that fewer things look unconnected.
4. Durable archive, as above.
5. Chronology: a timeline of a place or a people over the archive.

## Conflicts to expect

- Save version 72. Another branch that also takes 72 must renumber. Builds before this one cannot open saves made by it.
- Shared shell files touched: the time bar in `hud.gd`, `news_feed.gd`, `history_panel.gd`, `main.gd` (`motion_running`, `visit_moment`).
