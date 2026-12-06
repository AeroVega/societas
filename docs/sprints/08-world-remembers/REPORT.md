# Sprint 8 report: a world that remembers

Pull request: [#18](https://github.com/AeroVega/societas/pull/18)

The brief is [08-world-remembers.md](../08-world-remembers.md). The working plan and phase table are in [08-world-remembers-plan.md](../08-world-remembers-plan.md). Every decision below is also in the decision log of [technical-design.md](../../technical-design.md), and the design notes have a short account of the chain ("The first remembered place" in [design-notes.md](../../design-notes.md)). The pull request is ready to merge and is not merged: Connie merges.

## Summary

Sprint 7 could already turn a deadly flood into a story. Sprint 8 makes that story change the place, and makes the place keep the change.

**A flood the player's river made kills people. The people who suffered it tell a story about that valley. Their villages on its flood ground move their houses and granaries above the flood line, on their own, and the old village sites stay on the riverbank. Generations later the next flood finds their granaries dry, and a player who clicks an old site can trace it back, through the record, to the flood and the river the player moved.**

1. **The event.** Sprint 7's rule, unchanged: a flood that kills 20 or more people of hunger and that nobody answered becomes a story. On the default world the walkthrough's flood comes on a moved river's new plain, so the player's act is in its cause.
2. **The memory.** Sprint 7's flood story (no second memory store), now named for its valley ("The year the river rose at the river valley 460 km north-east of the homeland"), about the hardest-hit village, and told once per flood. It doesn't fade; a people that splits off takes it along.
3. **The adaptation.** The story's one effect is now "they will not live on that flood ground." The villages the flood reached move their houses and granaries above the flood line, toward their higher side, and keep farming the flood ground. New villages of theirs pass the flood ground by, or build above the flood line from the start. Nobody orders it; another people builds where it likes.
4. **The trace.** Each village that moved leaves an old village site: a mark that never fades, drawn close up as pale stone footings on grown-over ground, a path up to the village, and a label. It carries its own clue, written when it was made, so it still reads after the record has let old entries go.
5. **The later consequence.** In a flood, granaries above the flood line stay dry; the flood's record says how much food stayed dry and since which year. The cost: their new villages pass by the richest land.
6. **Tracing it back.** Click the site: the inspector shows its clue; "Trace it in the record" opens the record at the chain, from the move above the flood line, to the story, to the flood, to the river moved decades before.

The roughest parts:

- **Nobody has played it.** No person has played this build at the keyboard; see "Playtest record". The steps for Connie are at the end.
- **The trace is small.** It reads close up (G); from orbit it is a grey-green spot. A village moves about 8 km, inside its own 28 km district: the simulation's grain.
- **One kind of event.** Floods only, and only deadly ones. A flood made by the player's rain isn't linked to the rain yet (only a moved river is).
- **The planet view at 30 years a second lost 3 to 4 fps at the 1% low** (56 to 57 against 60 to 61, in two runs each) for a reason I didn't find; see "Performance".

## The chain, captured

All captures by `tools/world-remembers.ps1 -Shots <dir>` (`game/scripts/memory_shots.gd`), windowed at 2560 × 1417: the walkthrough's save (the default world, seed 1, year 351), the river moved through the open land 190 km north-east of the homeland, then nothing but time. The place is the river valley 460 km north-east of the homeland.

**Before, year 351.** The valley the river will come to, seen from the planet view (the close-up wasn't ready when this was taken): dry land with no river and no village yet. The yellow halos are the first people's villages; the Dadeim (cyan) trade with them along the amber route.

![Before](memory_1_before.png)

**The move, previewed.** The new course in bright blue from the open land 190 km north-east of the homeland to the sea; the old bed that would dry in orange dashes. "Its new plain could feed about 19,400 people … 14,700 people in 2 places farm the old bed: their water goes."

![The move previewed](memory_2_move_preview.png)

**Year 406: a village on the new river's flood ground.** About 2,000 people, settled on the plain the moved river made, drawn by their story "The river that came to …".

![On the flood ground](memory_3_on_the_flood_ground.png)

**Year 413: the flood.** The river runs at 309% of its usual flow; a red ring marks hunger; the village is red. The panel's warning traces the flood to the move ("This plain is the river's new course: it was moved here 62 years ago"). 266 people died of hunger.

![The flood](memory_4_the_flood.png)

**Year 415: above the flood line.** The people tell "The year the river rose at the river valley 460 km north-east of the homeland" (the panel lists it under "Stories they tell"). Both villages the flood reached have moved up the valley side; their old sites stay on the riverbank: pale footings on grown-over ground, a path up to the village, and "old village · left in year 415".

![Above the flood line](memory_5_above_the_flood_line.png)

**Year 621, two centuries later.** Nobody who saw the flood is alive. The villages still stand above the flood line; the two old sites are still there, and a third (year 471, from a later flood on the same flood ground). The same view with the interface hidden:

![Generations later](memory_6_generations_later.png)

![Generations later, the land](memory_6_generations_later_land.png)

**The old site, clicked.** The inspector shows its clue: "The old village of the river valley 460 km north-east of the homeland, on the river's flood ground. In year 413 the river rose here: 266 people died of hunger after it. The river ran here because it was moved in year 351. Its people rebuilt above the flood line, on the valley side. They tell of The year the river rose at …".

![The old site](memory_7_old_site.png)

**Traced back.** "Trace it in the record" opens the record at the chain: the move above the flood line (year 415), the story (415), the flood (413), and the river moved (351).

![Traced back](memory_8_traced_back.png)

The record after the move (the capture run's printout): the next flood there, year 468, "44 people died of hunger. Granaries stood above the flood line, where the people have built since year 415 …: food for 3,640 people for a year stayed dry that the river would have soaked"; year 528 at the other village, "Averted … food for 103 people … stayed dry"; year 584, 180 died, food for 4,480 kept dry.

## How it was checked

| What | How | Result |
| --- | --- | --- |
| Native tests | `build/sim_tests`, run alone on the final build: 210 cases and 24 skipped diagnostics; 7 new in `sim/tests/sim/memory_test.cpp` | All pass (759,042 assertions) |
| The chain on made-up land | A village on a river's flood ground, a great rain over the river's hills, no answer | The flood becomes a place-named story; the villages it reached move above the flood line toward their higher side; each leaves an old site whose clue names the dead; the move, the story and the flood link up in the record; no text addresses anyone |
| The counterexample | The same flood on a village half as crowded with half a year's stores | The river floods and 4 die (fewer than 20): no story, no move, no site |
| The later consequence | The same second flood with and without the memory (the story and the villages' state taken away) | Lowest stores 0.20 years of food above the flood line, 0.13 on the flood ground; the record says what stayed dry and since when |
| Saves and replay | Save and load the society after the move; the same commands twice; both copies run on 60 years | Byte-identical; the old site's clue survives; it outlasts burned places' 40 years |
| The record keeps the chain | 480 more entries into a record that keeps 240 | The move above the flood line, the story and the flood are still there |
| The default world | Native test: seed 1, Sprint 7's scripted hour to year 350, the river moved, then watching to year 620 | The flood on the new course traces to the move; the story grows from it; the villages rise and their old sites name the move; the sites are all still there 200 years on; a later flood's record says granaries stayed dry |
| The same history at any speed | Native diagnostic: the walkthrough's save, the move, then 120 years at 3 or 30 years a second | Byte-identical society |
| The game | `tools/world-remembers.ps1 -Shots`: the save opened in the game, the river moved, time run | The game's history matches the native one (the flood in year 413, 266 dead, the move in 415); I looked at every capture and redrew the trace three times (see "Playtest record") |
| Play-scene flow test | `tools/smoke-test.ps1` | Passes, after the near-life fixture was rewritten at save version 9 (until then six first-life checks failed: the fixture was refused) |
| Frame rate | `tools/benchmark.ps1 -Part2Only`, twice for this build and twice for `main` (`7b6d1c6`, a scratch worktree), alternating; and `-Part2Save` on the walkthrough at year 620 | See "Performance" |
| A person at the keyboard | Not done | No one has played this build |

## The sprint's test

The test: from a committed default world and a known seed, play through a consequential local event and follow the place for generations, as a player who hasn't read the design notes. **No person has done this.** What the scripts show (the walkthrough from its save, checked natively and reproduced exactly in the game by the capture run):

| The brief asks that a player can | Checked by | What the scripts show |
| --- | --- | --- |
| See an event emerge from geography, weather or society, and a player intervention | Native scenario test; captures 2 to 4 | The river moved in year 351 makes a new plain; villages settle it, drawn by "The river that came to …"; in a wet year (year 413) it runs at 309% of its usual flow and the village on it goes hungry. |
| Find its cause and consequences in the record and chronicles | Native tests; captures 7 and 8 | The flood's entry links back to the move ("Because of: The river moved …"); the story links to the flood; the move above the flood line links to the story; each says why. An elder tells the story on the land now and then. |
| See later inhabitants adapt from experience, without being told | Native tests; captures 5 and 6 | The villages the flood reached move above the flood line two years later; two centuries on they are still there. Nothing the player can do orders it; another people doesn't do it (by the rule; no test exercises that). |
| Recognise a persistent, simulation-caused change to the place, and explain why it is there | Captures 5 to 7 | The old village sites stay on the riverbank (three by year 621), labelled with the year they were left; clicked, each says what happened there and why. Whether a player who hasn't read this report reads footings as an old village is unproven. |
| See one later consequence that makes the adaptation matter | Native tests (the same flood with and without the memory); the walkthrough's record | On the made-up test land, a village's stores in the same flood fell to 0.20 years of food above the flood line and 0.13 on the flood ground. On the default world, the next flood at the same place killed 44 (the first, 266) with food for 3,640 people kept dry; the one after, nobody. |

## Performance

`tools/benchmark.ps1` at 2560 × 1440, fullscreen, vsync off, on the reference machine (Ryzen 7 7800X3D, Radeon RX 9070 XT), Part 2's segments only. The JSON files are beside this report.

**The standard Part 2 world** (the default world committed at once and run until three peoples part: 794,000 people in 192 places), this build against `main` (`7b6d1c6`), two runs each, alternating. 1% lows in fps:

| Segment | `main` | This build |
| --- | --- | --- |
| a season a second, homeland | 65.0, 64.6 | 69.2, 61.9 |
| a year a second, homeland | 61.7, 64.4 | 64.2, 61.1 |
| 3 years a second, homeland | 64.2, 64.5 | 65.9, 61.8 |
| 10 years a second, homeland | 57.0, 55.7 | 53.7, 55.7 |
| 30 years a second, homeland | 55.5, 53.7 | 52.1, 54.2 |
| 30 years a second, planet view | 61.1, 59.5 | 57.4, 56.0 |
| a year a second, rain armed | 60.2, 57.8 | 59.5, 60.6 |
| a year a second, river tool armed | 61.0, 57.0 | 54.7, 59.1 |

Averages are 166 to 198 fps for both; the simulation's tick is unchanged (15 to 21 ms on average in every segment, for both).

- **Two runs of the same build differ by up to 4 fps at the 1% low**, so most segments can't be told apart.
- **The planet view at 30 years a second was 3 to 4 fps lower in both runs** (56 to 57 against 60 to 61). I didn't find why: this world has no old village sites, and the new per-snapshot work (placing villages, filtering marks, an empty old-site pass) is small. One candidate is the panel's legend, two sentences longer and laid out again whenever the panel rebuilds (sprint 7 measured those rebuilds at up to 10 to 12 ms). Not profiled.
- **Part 2 still misses 60 fps at the 1% low at 10 and 30 years a second close up** in both builds, as it did in sprint 7 (55 then).

**The historical-state path: the late game with old village sites** (`-Part2Save build/world_remembers_y620.societas`: the walkthrough at year 621, 1.1 million people in 192 places, five peoples, four old village sites, close up at the first). 1% lows of 71, 65, 64.5, 67 and 64 fps at a season, a year, 3, 10 and 30 years a second close up; 60 in the planet view; 69 with either tool armed. Averages 178 to 211 fps. It is a different world from the standard one, so it is not a before-and-after comparison; `main` can't load it (save version 9).

**The native tick-budget tests pass** on the final build, run alone: Part 1 at a million years a second, 22.4 ms a tick plus half of a 19.6 ms snapshot; Part 2 at 30 years a second with 481,000 people in 145 places, 19.5 ms plus half of a 24.3 ms snapshot (31.6 ms against 33; sprint 7: 31.4). The memory adds a flag check per group per season, a pass over a flood's villages when it ends, and, when the record is full, at most six links walked per old site.

## Adversarial review of the diff

I reviewed the diff myself, reading for: references kept across `push_back`, state used across a save that isn't saved, texts that claim more than the simulation knows, saved lists that can grow without bound, determinism, and the view's caches. What it found, all fixed:

| Finding | Fix | Checked by |
| --- | --- | --- |
| **A clue could say something false.** The first version moved every village of the people within 120 km of the flood's middle, and a village on another river was told "the river rose here" and "the river ran here because it was moved", neither true. | Only the villages the flood reached move; the moved river is named only where it watered that village's land; the story is centred on the hardest-hit village. | The scenario test checks the clue; the walkthrough's clues read against its record |
| **One flood, two identical stories.** A flood that came back and ended twice was told twice by the same people. | One flood, one story; a later flood on the same flood ground moves the villages it reached under the old story. | The walkthrough diagnostic: one story per flood |
| **A deadly flood with no beginning in the record.** A flood too small to be warned of left its story pointing at nothing ("It grew from what happened there"). | Written into the record when it ends, if it killed enough to be remembered. | The default-world diagnostic |
| **The record contradicted the chain.** "A wet year … 70% of its usual rain"; "no one went hungry" after deaths. | Reworded (see decision 7). | The walkthrough's printout |
| **The walkthrough's save ran on when opened.** It was written while time ran, so the game played eight years before the player could act, and the history diverged. | The save is written paused; the game pauses on opening it. | The capture reproduces the native history exactly (266 dead in year 413) |
| **The old site read as a burned village** (a dark patch: the legend's meaning for a burned place), and its footings went black on the shaded side. | Grown-over grey-green ground, unshaded pale footings, a solid path; a line in the legend. | Captures, before and after |
| **The site's path wasn't redrawn if its village moved** (after a raid). | The path's cache key includes the villages above the flood line. | Reading the code |
| Pointers into the myths and marks were kept across later `push_back`s in a test (it failed). | Ids, not pointers. In the core, `flood_story` copies the myth before adding marks and entries. | The test; reading the code |

Determinism: nothing random is added; the uphill side is the highest land neighbour; the order villages are listed in is by population with a stable sort. Saves: every new field is saved and range-checked on load; old sites never fade but are bounded by the cells (one per village that moved); the record's protection walks at most six links per old site and falls back to its old rule. Thread safety: the view reads snapshots only. Nothing addresses the player in the people's words (tested); the record's own entries for the player's acts keep "you", as before.

## Retention hypothesis

Sprint 7's hypothesis, with what this chain adds. What players did is unknown: nobody has played it.

- **The recurring question:** where will the next lean year hit, and who will it set against whom; now also, *what will this place remember of what happened here?*
- **The player's interventions:** unchanged (watch, rain, clear skies, move a river, read the chronicles). A moved river's floods can now become a lasting change in how its people live.
- **What can go wrong:** Sprint 7's list, plus a flood the player caused that its people never forget: they leave the flood ground's villages for the valley side and stop settling the richest land.
- **What the player learns:** a place keeps its history; the people learn from what happened to them, not from the player; an act's cost can be paid generations later, and the land shows it.
- **Why they continue:** to see whether the next flood finds them ready; to find old sites and read where they came from; because the world now carries marks of the player's own past acts, which the people never know were acts.

Does seeing the world remember make a player more attached and curious? Only players can say. What would show it wrong: players who never zoom in close enough to see an old site; who see footings and don't wonder what they are; who click one and find the chain dull; who feel the flood was a punishment, not a story.

## Playtest record

- **A person at the keyboard: none.** The play scene was driven by scripts: the headless flow test and the capture run (`memory_shots.gd`). Nobody has played this build, and no uncoached tester was available, so the brief's three questions ("What changed? What caused it? What made you think that?") have no answers yet. The walkthrough for Connie, or a tester given only its first two steps, is in "For Connie to try".
- **An independent read of the captures: not done.** Sprint 7 had a separate agent, told to read no project documents, judge its captures as a new player; this sprint didn't. The judgements below are mine, made knowing the design.
- **Connie's playtest of `276cb25`** (an hour on Windows, route not recorded): the visuals too basic for the intended finish, and the settlement halos slow to read. This sprint applied it only to the one trace: the old site was redrawn three times after looking at the captures (a dark patch that read as a burned village became grown-over ground with pale footings; specks became footings a kilometre across; a faint dashed path became a solid one; lit footings that went black on the shaded side became unshaded). The halos and the general art are unchanged.
- **What I saw in the captures (observation):** close up, at the default distance, the old site, its label, the path and the village above it are all visible together; the two sites of the 415 move sit on the river, their villages up the valley side. The trade route between the people and the Dadeim crosses one of the sites and partly hides its path. From orbit the trace is not readable.
- **My interpretation, not observation:** the chain reads in the record better than on the land. The "Traced back" panel tells the whole story in five entries; on the land, a player has to know that footings mean an old village (the legend says so) and has to be close up.

## Decisions for your review

Each is in the decision log with its reasoning.

1. **Which event starts the chain.** A flood that killed 20 or more of hunger and that nobody answered (Sprint 7's rule). Deaths are what make it consequential enough to remember. **Should damage without deaths, or floods that recur, be remembered too?** A flood the player answered with clear skies is not remembered as a flood (it can become a blessed story instead, as in Sprint 7).
2. **What is retained, by whom, for how long.** The flood story of the hardest-hit village's people; inherited by peoples that split off; it never fades. **Should stories fade, or change in the retelling once nobody who saw the flood is alive?** The brief asked for no fading system, so none was built.
3. **Which behaviour changes.** The villages the flood reached, of the people who tell it, on its flood ground (within 120 km of the hardest-hit village), move above the flood line and keep farming below. New villages of theirs there take flood ground at a quarter of its worth; any that settle it build above the flood line. **This replaces Sprint 7's cursed-valley rule** (no new villages within 120 km of a deadly flood at all). Is "not on the flood ground" the right reading of that story?
4. **Which villages move.** Only the villages the flood reached. Their other villages on that flood ground keep living on it until they move (a raid) or are founded anew. A first version moved every village of the people within 120 km, and a village on another river had a clue saying "the river rose here" when it hadn't.
5. **The trace and its consequence.** The old village site, kept for good, with a clue; granaries above the flood line stay dry in a flood. Crops still drown, so the protection is partial: in the walkthrough the next flood at the same place (year 468) killed 44 against 266 the first time, with food for 3,640 people for a year kept dry; the one after (year 553) killed nobody; a great flood in year 741 still killed 719, with food for 1,340 kept dry. **Should living above the flood line also cost something** (a longer walk to the fields), or is passing by the richest land enough of a trade-off?
6. **How the player traces it back.** Clicking the old site close up: its clue in the inspector, and the record opened at the chain ("Traced back"). The record keeps the entries an old site traces back to; the clue itself never changes.
7. **The record's words.** Three Sprint 6 and 7 texts contradicted the chain and were fixed (a flood that read as "a wet year" at 70% of the usual rain; a trouble that came back read "no one went hungry" after people died in it; the flood story named no place). A deadly flood too small to have been warned of is now written into the record when it ends.
8. **Save version 9.** Older saves are refused with "saved by an older version of Societas". The near-life test fixture was rewritten.
9. **What the view draws.** The village 30% of the way to its higher neighbour (about 8 km); the old site close up as nine pale footings in a ring on grey-green ground 10 km across, a solid sand-coloured path to the village, and "old village · left in year N"; from orbit the ground alone. All presentation.
10. **The walkthrough.** A generated save (not committed): Sprint 7's scripted hour to year 351, every warning answered, then handed to the player paused. The river move is the player's to make.

Carried forward from Sprint 7 (not changed this sprint unless noted):

11. What makes a barrier and when a group becomes a people (a century apart; distance counts).
12. Spreading: one free cell between villages, 192 places at most; the map stops growing about year 450.
13. Ways of life: most peoples on the default world farm.
14. The goods: food and salt only.
15. Trade and raids: raids come in runs between the same two peoples.
16. The chronicles: two new voices a season; about one in ten wrong.
17. The river tool: 40 mana, three cells, a rise of 150 m.
18. The myth rule. **Changed this sprint for floods** (item 3); rain and river stories unchanged.
19. Mana: Sprint 7's three once-only triggers.
20. Names; 21. what the view draws (Sprint 7's list); 22. the build's commit on the title screen.

Carried forward from Sprint 6: what a people is made of (a group per cell; the first harvest as the one door into farming); growth at history's best rate with famine and raids the only checks; the drainage (52% of the rain on land runs off); cold years' frequency; warnings at 2% of everyone at risk (time stops about every 80 s late in the game); rain's downwind cost; mana's plenty; speeds and attention; the scoreboard; the record's wording (partly changed, item 7); the group cap; Part 2 beginning at the homeland's spring; crowding.

Still open from Sprints 2 to 5 (deferred: none affects this chain): Sprint 5's milestones, eons' timing, where the tool users appear, life's spread, the first-harvest reward, starting mana, the plain's need, the homeland's radius, close-up terrain, the film's presentation, oxygen at the commit, one "Before the age of life" slot; Sprint 4's event pace, whether ash cools the climate, column heights, ash's lifetime, steam's onset, the brush mapping and toggle keys; Sprint 3's illustrative day and year, runaway thresholds, act sizes, the best-bay weight, moons for new planets; Sprint 2's presets and difficulty, logged distortions, templates, True colour, the habitability bar, climate tuning.

From the Dec 5 follow-up (recorded, not built): regional outlines for where a people's lands end (Connie found the halos slow to read), peoples that come apart by lost contact rather than distance, reunification, wars as ongoing conflicts, growth that slows as land fills, deaths told apart from departures by cause, detail by zoom. This sprint used one of them: the old site's clue tells the dead (of hunger) apart from those who left for new land.

## Known issues and limits

- **No one has played it.** See "Playtest record".
- **The trace reads close up only.** From orbit, the old site is a small grey-green spot and the village's move (8 km) doesn't show.
- **Villages are 28 km districts.** "Above the flood line" is a state of the village, drawn as a short move; the drainage, routes and travel don't change, and nothing else about the village's look changes (no raised houses, no new architecture).
- **Floods only, and only deadly ones.** Drought, raids and moved rivers leave no lasting trace of their own (raids' burned and abandoned places still fade after 40 years).
- **A flood made by the player's rain isn't traced to the rain.** The rain's record says it "swelled a river into flood downstream", but the flood's record doesn't link back. A moved river is linked.
- **A flood's cause text follows the villages hit each season,** so the "moved here" sentence can drop out of the flood's record late in a flood; its "because of" link to the move stays (Sprint 7 behaviour, left as is).
- **Stories never fade,** and the old sites never go; nothing yet decides when either should.
- **No new villages after year 450 on the default world** (the 192-place cap), so "built above the flood line from the start" is rare there: 0 in the scripted runs.
- **The people rule is tested only indirectly.** No native test exercises "another people's village beside them doesn't move"; three attempts on the made-up test land couldn't place a village of another people where the flood's story reaches. The rule is one explicit condition in `move_above_flood`.
- **The walkthrough's save is generated, not committed,** by `tools/world-remembers.ps1` (it needs the native tests built). Saves from that run go to the tool runs' folder, not the player's.
- **Saves from Sprint 7 and earlier don't load** (version 9).

## For Connie to try

The walkthrough is repeatable: the same act from the same save gives the same history at any speed (checked natively), so you will see what the captures show.

1. From PowerShell at the repository root: `tools/world-remembers.ps1`. It builds, writes the walkthrough's save (the default world, seed 1, year 351, every warning answered until then, as Sprint 7's scripted hour played it) and opens it paused, close up at the open land 190 km north-east of the homeland. (A tool run: its saves and settings are kept apart from yours.)
2. Press **W** (move a river) and point at the land the view is centred on. The preview should say "The river (16 km³ a year) would leave its bed at the river valley 180 km north of the homeland and run through the open land 190 km north-east of the homeland … Its new plain could feed about 19,400 people". Click to pay the 40 mana.
3. Let time run (any speed; 10 years a second is comfortable). Don't answer anything if you want the captured story; answer if you want your own. Watch the river valley 460 km north-east of the homeland, where the new river runs: villages settle its plain ("The river that came to…").
4. Around year 413 the river floods there and the village goes hungry (a red ring, a warning that stops time). Leave it (the captures did), or answer it with clear skies over the river's upper reaches and see whether it is remembered (a flood that was answered isn't, by the rule).
5. Around year 415: a story, "The year the river rose at the river valley 460 km north-east of the homeland", and "Above the flood line: the people rebuild…". Close up (G), the village has moved up the valley side; its old site shows as stone footings, a path and "old village · left in year 415".
6. Click the old site. Read its clue, then **Trace it in the record**: the move above the flood line, the story, the flood, the river you moved.
7. Run on to year 470 or later. When the river floods there again, read the flood's entry in the record (Y): "Granaries stood above the flood line … food for … stayed dry".
8. Then the questions from the brief, for you or a player you give only step 1 and 2 to: what changed at that place? What caused it? What made you think so?
