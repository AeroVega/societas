# Sprint 7 report: peoples that geography sets apart

Pull request: [#16](https://github.com/AeroVega/societas/pull/16)

The brief says Connie merges. Connie's instruction for this work was to take it through to a merged pull request (as for sprint 6), so the building agent merged it once its checks passed; every decision below is still open for review.

The brief is [07-peoples-apart.md](../07-peoples-apart.md). The working plan and phase table are in [07-peoples-apart-plan.md](../07-peoples-apart-plan.md). Every decision below is also in the decision log of [technical-design.md](../../technical-design.md), and the proposal for what peoples are made of is in [design-notes.md](../../design-notes.md) ("Peoples that geography sets apart").

**The build's commit is on the title screen.** Connie asked for it: the bottom-left corner of the main menu now reads "Build <commit> · <date>" (and "with uncommitted changes" when the build had any). SConstruct stamps it into the simulation library on every build, so a rebuilt playtest (`tools/export-playtest.ps1`, which builds first) always names its own commit.

## Summary

Sprint 6 had one people on the land. Now geography splits it into peoples, and decides what happens when they meet.

1. **Peoples set apart by geography.** Every cell of land takes days to cross: more in mountains, desert and cold, less along rivers; a shore is a short paddle and open sea a crossing few dared. Once a year the game finds the routes between neighbouring groups. A people stays one while short routes link its groups and they live within about 20 days of its homeland; a cluster cut off by mountains, desert, a strait or plain distance for a century becomes a people of its own, with a name in the world's own sound (the player can rename it), and the record says what set it apart. On the default world the first split comes at about year 100 to 120 (herders on the dry plain, set apart by distance) or around year 455 (in the capture run, whose first harvest came later; see "The sprint's test"), and five to eight peoples follow within the next two centuries, most of them across the mountains.
2. **Ways of life from the land.** Herding is new (dry grassland), fishing food no longer fails in a dry year, and rain-fed fields have a dry limit. Each group lives by what its land gives most; each people is named for what most of its people do: river farmers, farmers, herders, fishers, or hunters and gatherers.
3. **Contact: trade or raids.** Peoples meet when their routes come within about 24 days. Salt (from coasts and salt lakes in dry country) keeps stores twice as long, and travels along every peaceful route to peoples without it. Food goes from plenty to hunger along easy routes and is eaten on long ones. Hunger beside full stores on an open route is warned of two seasons in and raided a season later: stores taken, people killed, the place burned and sometimes abandoned, trade stopped for a generation. Rain on the hungry before the raid, or food from the neighbour, ends it. It all shows on the land: each people's halo and name, pale, amber (with traffic) or red routes, burned and abandoned places.
4. **Living chronicles.** Each season up to two voices from the people's lives, from templates the simulation fills: the trouble each place faces as it sees it, raids feared and suffered, food from neighbours, a way cut by a flood, salt they lack, a moved river, stories, an elder's memory in calm times. Many voices mark a real trouble; about one in ten misreads it or wants what would harm them, and the panel says what was really going on once the trouble is over. Voices show close up on the land and in a panel (L), and a warning's banner carries one.
5. **Moving a river.** The first power over the land (W, 40 mana): point at land beside a river, read the preview (the new course in blue, the bed that dries in orange, what each village's land would feed), and pay. The river breaks out, takes the new channel and follows the slope; the old bed dries. Trouble on the old bed or the new course within 300 years names the move in its cause and links to it.
6. **Myths.** A rain that kept hunger away, a river that came or left, or a deadly flood nobody stopped can become a story a people tells: about the rain, the river or the valley, never about anyone. A story changes where they settle (blessed land draws them, cursed land keeps them away), and the record says when it changed a choice. New peoples take their parents' stories.

The roughest parts:

- **Nobody has played it.** No person has played this build at the keyboard, and no independent players were available. See "Playtest record".
- **The frame rate misses at the fastest speeds close up.** On the default world with 192 places, Part 2's 1% lows are 55 to 72 fps: the top speed close up misses 60 by 5 fps, three other segments by up to 1 fps. See "Performance".
- **After about year 450 the map stops growing.** At 192 places the people stop founding new ones; peoples still part, meet, trade, raid and tell stories, but the land they hold is fixed.

## Screenshots

All taken by `--peoples-shots` (`game/scripts/peoples_shots.gd`), windowed at 2560 × 1417, on the game's default start: the world committed at once, the first harvest called with rain, then centuries at the top speed. Peoples parted at year 455 to 461 in this run.

Three peoples and the land between them, year 463: the Hearthfolk's villages on yellow halos, the Dadeim's on cyan (set apart by the mountains on the way to the Hearthfolk's beginnings), the Vidada's pink to the south-west (by distance). The panel names each people's way of life, salt and dials, what passes between them, and a legend for the land. Two Dadeim farmers speak of a dry sowing.

![Three peoples and the land between them](peoples_apart.png)

The same land with the interface hidden.

![The land between them](peoples_apart_land.png)

A trade route between the Hearthfolk and the Dadeim: amber, with goods moving along it.

![A trade route](route.png)

The chronicles close up, and in their panel (L), gathered by place, with what each place speaks of.

![Voices close up](chronicles_close.png)

![The chronicles panel](chronicles_panel.png)

A river before it is moved, the preview (the new course in blue, the bed that dries in orange dashes; the panel says what each village's land would feed), and just after: the river runs its new way and its old bed shows dry in sand-coloured dashes. The people who farmed the old bed now tell "The river that left the river valley…".

![A river before it is moved](river_before.png)

![The river tool's preview](river_preview.png)

![The river just after](river_after.png)

Sixty years later.

![Sixty years later](river_later.png)

A raid's aftermath at year 1645: the burned village (the dark patch), a red route, and the record's entry for the raid (the Dadeim, short of food after the river failed upstream, raid the Hearthfolk's full stores a day away; trade stops for a generation).

![A raid's aftermath](raid_aftermath.png)

![The raid in the record](record_raid.png)

The peoples from orbit, year 1646.

![The peoples from orbit](peoples_from_orbit.png)

## How it was checked

| What | How | Result |
| --- | --- | --- |
| Native tests | `build/sim_tests`: 204 cases and 19 skipped diagnostics; 21 new (peoples, contact, trade, raids, salt, names, the river tool and its consequences, myths, the chronicles, determinism and saves with peoples, the drainage fix) | All pass (758,897 assertions), run alone on the final build |
| Play-scene flow test | `tools/smoke-test.ps1`: the build's commit on the title screen; the first people carries the species' name; renaming; voices heard; the chronicles panel; the river tool finds land beside a river and previews it | Passes |
| Visuals | `--peoples-shots=<dir>`, windowed at 2560 × 1417 | I looked at every capture after each change; five rounds of fixes followed (below) |
| An independent read | A separate agent, told to read no project documents, judged twelve captures as a new player | See "Playtest record" |
| The sprint's test, scripted | Native diagnostic (`-tc="an hour of play*" --no-skip`): the default world from the start of Part 2, 1,500 years, once answering every warning and raid warning through the weather and moving one river, once only watching | See "The sprint's test" |
| A timeline of 2,000 years | Native diagnostic (`-tc="peoples timeline*" --no-skip`) on the default world | See "Tuning from the scripted runs" |
| Frame rate | `tools/benchmark.ps1` and its Part 2 segments alone (`--part2-only`), 2560 × 1440, fullscreen, vsync off, with `--profile` | See "Performance" |
| A person at the keyboard | Not done | No one has played this build |

New native tests:

- **Peoples:** travel follows the land (mountains, desert and open sea slow, rivers quick); groups behind a mountain range become a people of their own named for the mountains, while groups across open plain stay one; peoples differ because their land differs (herders on dry grass, farmers on wet land, fishers' food steady in a dry year); peoples' names come from the seed.
- **Contact:** food goes from plenty to hunger along an easy way, and not across a wide desert; hunger beside full stores on an open way is warned of, then raided (the place burned, the raid in the record with its cause); salt from the coast reaches an inland people by trade.
- **The river tool:** the preview says what moving will do, the old bed dries and the new course carries the water, it costs more than three rains and is refused without the mana; it can't go into the sea, far from its bed or over a ridge; consequences come due (a village on the old bed goes hungry, and the record traces it to the move); on a real world the channel is taken although the land beside the river drains back into it (this test fails without the drainage fix).
- **Myths:** a moved river becomes a story the people it came to tell, linked to the move, earning mana once, naming no one; a story changes where a people settles (a blessed place draws them, a cursed one keeps them away, and the record says so).
- **The chronicles:** voices speak of real troubles, many about each, a few wrong and explained afterwards, at most a few a season; nobody speaks to the player (no "you", no god, no prayer); the same seed and commands give the same voices.
- **Determinism and saves:** the default world (level 7) splits into peoples who meet, the same every time, and a save at year 300 continues exactly to year 600.

Fixed after looking at the captures:

- **The peoples' land discs were drawn hundreds of kilometres tall** (their height wasn't scaled), hiding everything.
- **Names and voices were 3D labels** that overlapped, stayed huge and lingered from orbit. They are now laid out on the screen from their places: hidden on the globe's far side, names first, voices never over a name or each other, never under the bars, only close up.
- **The river tool's preview didn't show** until a new snapshot arrived; it now follows the armed tool every frame, in brighter colours.
- **A moved river never moved** (see "Adversarial review of the diff"): its story was told, but the drainage had refused the new channel.
- **The independent read's points** (see "Playtest record").

## Adversarial review of the diff

The adversarial review agent stopped early on a usage limit before reporting, so I reviewed the diff myself, by reading the riskiest code: references kept across `push_back`, state used across a save that isn't saved, saved lists that can grow past what a load accepts, the river tool's plan agreeing with the drainage, threads, and texts that could address the player. What it found, all fixed:

| Finding | Fix | Checked by |
| --- | --- | --- |
| **A moved river never moved.** The drainage checked each diversion for a circle on its own, before the rest of the chain was in place. The land beside a river drains back into it, so a new channel's first link always looked like a circle and was dropped: the river stayed in its bed, while the plan, the record and the story said it had moved. Sprint 6's hook had been tested only on a flat world, and so had this sprint's first river test. | The whole set of diversions is applied, then any that closes a loop is undone, newest first. | A new test on a real world fails without the fix (4 failed checks) and passes with it; the captures show the river in its new bed |
| Moved rivers were kept in the save forever (each move appends one), though nothing reads one after 300 years. | Dropped after 300 years; the view keys its redraw on a count that never falls. | Reading the code |
| A trouble traced to the player's own act was told only if it touched 2% of everyone; a moved river's village of 2,000 showed only as signs on the land. | Troubles traced to an act are always told. | The scripted hour: 17 troubles traced to a moved river, against 0 before |
| Herders rationed their stores toward a harvest that never comes, hungry every season with full stores. | Herders eat season to season, like foragers. | The ways-of-life test; the timeline's hunger on the dry plain disappeared |
| The new mana triggers were never added to the trigger table, so a people of their own, the first trade and the first story earned nothing. | Added, in bit order. | The myth test checks the award |
| A voice line said "you" ("You can walk across the river…"), which breaks the rule that nobody is addressed. | Reworded. | The chronicles test scans every voice |

Nothing threatens determinism (all randomness comes from the world's seed through `key_of`; the yearly route search and the travel costs are derived from saved state and rebuilt on load; contacts, marks, voices, myths and moved rivers are saved) or thread safety (the view reads immutable snapshots; the river plan is made on the simulation thread like the weather preview).

## The sprint's test

The test: from the start of Part 2 on the committed default world, play for about an hour, as a player who has not read the design notes. **No person has done this.** Here is what the scripted hour shows (1,500 years; times are minutes at a year a second, before stops); none of it is a person's judgment.

| Step | Checked by | What the scripts show |
| --- | --- | --- |
| The species spreads into two or more regions that geography sets apart, and the player can say how the peoples differ and why | Script (the scripted hour, the captures) | The first people parted at year 101 (1.7 min): herders on the dry plain, set apart by distance. Around years 458 to 486 (7.6 to 8.1 min) four more: two or three across the mountains, one or two by distance. The record names the barrier and the days' travel; the panel names each people's way of life, its food and its salt. On the default world most peoples farm, so "how they differ" is often "the same, but apart", plus herders and fishers at the edges. |
| The peoples meet; whether they trade, raid or keep apart follows from what each has and lacks and the route between them | Script | Every pair of neighbouring peoples met. Food went both ways along easy routes in bad years (4 to 6 contacts with food carried); salt went to the peoples without it. Raid warnings: 10 to 13 in 1,500 years; raids 5 when nobody answered, 2 when the answering player rained on the hungry. Every raid's record names the hunger's cause, the full stores and the open route. |
| Reading the chronicles, the player finds a real bottleneck and answers it through geography, and meets a misleading voice | Script (counts) | About 5 voices a year on the default world; a real trouble is told by several places; 6 to 10 of the 120 kept voices were wrong (about one in ten at any time), each explained once its trouble was over. Whether a player reads them as hints is unproven. |
| The player moves a river and sees its consequences, good and bad, over the following decades | Script | Moved at year 358: a new plain that could feed 19,400 people; 15,800 people in two places lost their floodplain. Within 4 years its new plain flooded ("This plain is the river's new course: it was moved here 4 years ago, and in a wet year it floods"); 23 years on, the old bed's village went hungry in a dry year ("Their floodplain fields dried up when the river was moved away 23 years ago"); 17 troubles over 300 years traced to the move, each linking to it. |
| An act becomes a story that changes what a people does, and nobody learns the player exists | Script | The moved river became "The river that came to…"; two years later "Drawn by a story: the people settle…". In other runs: "The river that left…" (then "Drawn by a story" 80 years on), and "The valley where the river rose" after floods nobody answered (2 to 7 stories in 1,500 years). No voice or story names anyone (tested). |

## Retention hypothesis

Sprint 6's hypothesis, updated with what this sprint added. What players did is unknown: nobody has played it.

- **The recurring question:** where will the next lean year hit, *and who will it set against whom?* A thin year now has two costs: hunger, and hungry neighbours on an open route.
- **The player's interventions:** watch; rain or clear skies (where, when, whether); now also rain on a hungry people before they raid, and moving a river (where water goes, for good); listening to the chronicles to find the trouble; choosing how often the game stops.
- **What can go wrong:** sprint 6's list, plus raids that burn villages and stop trade for a generation, peoples that don't trade because the route is too long, and the player's own river: a new plain that floods, an old bed that starves.
- **What the player learns:** their own geography, now in terms of peoples: mountains and deserts make peoples; rivers make routes; salt comes from coasts and dry lakes; a river moved is a promise and a debt.
- **Why they continue:** peoples with names they can change, their stories (some about the player's own acts, which the people never know were acts), and the consequences of a moved river coming due decades later.

What would show it wrong: players who can't tell the peoples apart or say why they differ; who don't read the voices at all (or read only the wrong ones); who never move a river, or move one and can't see what it did; who find raid warnings one interruption too many. Only players can show any of these.

What this sprint learned by script (not from players): the first split comes early (year 101 on the default world), then nothing for three and a half centuries, then four peoples in thirty years. The middle stretch sprint 6 worried about is still there, now with trade and the first people's herders in it.

## Playtest record

- **Independent players: none.** No one outside the project was available.
- **A person at the keyboard: none.** The play scene was driven by scripts: the headless flow test, the capture run (`peoples_shots.gd`) and the scripted hour.
- **What an independent agent read in the screenshots.** A separate agent, told to read no project documents, judged twelve captures as a new player. Its observations, summarised:
  - It could tell the peoples apart by halo colour and name, but not why they differed: the first three were all "farmers, salt of their own", and the mountains named as their barrier weren't visible.
  - The panel's top title "The Hearthfolk" sat over the totals of all peoples; "set apart by distance" sat beside "1 day apart"; "fishers" were said to fish the shore while buying salt; food was listed as going both ways; "hungry raiders" had 9 months of food.
  - A voice said "since the sowing" during the sowing; voice cards overlapped, ghosted and slid under the bars; the panels were see-through; nothing explained the halos, lines, rings and patches.
  - The river's preview read well; after the move, the old bed looked unchanged, and nothing tied later trouble to the move on screen.
  - Nothing suggested the people know a god exists.
  - Its top changes: separate the species from its peoples; a legend and a label for every people; show the river's effect; fix the rendering; make the text consistent.
- **What I changed after it:** the totals are "All N peoples together"; a legend for the land in the panel; "the homeland" labelled on the land; the barrier said as "on the way to where the X began" or "they live far from where the X began"; fishers "live on fish and fowl from the water"; food both ways shown as such; raiders "short of food" with the reason; voices fit the season; voice cards never overlap, ghost or hide under the bars; opaque panels; the five biggest peoples in full and the rest in a line; the moved river's dry old bed drawn for 50 years. Its point that most peoples look alike on the default world stands (decision 3).
- **My interpretation, not observation:**
  - The chain the review asked for (terrain → food → migration and trade or conflict → an answer through geography → a visible change) now runs end to end in the scripts, and each link is in the record with its cause.
  - The peoples' differences are weaker than the brief hopes on the default world: mostly farmers. The land decides, and this land is mostly good farmland.
  - Raids arrive in runs between the same two peoples, which may read as a feud rather than a series of separate decisions.

## Tuning from the scripted runs

Each change was measured by rerunning the 2,000-year timeline on the default world (the native diagnostic) or the scripted hour.

| Change | Why | Result |
| --- | --- | --- |
| First rules (each cell a group, chain of routes only) | | 192 groups by year 380 in a compact homeland; no people ever parted |
| One free cell between villages; pioneers when the near land is full | The cap filled before the people reached any barrier | One people of herders parted at year 120; pioneers crossed the mountains, but infill reconnected them |
| A people also drifts apart beyond 20 days of its homeland | Chain links reconnected every far group | Five peoples by year 580: across the mountains, by distance, and herders on a northern coast |
| Raid warnings after one hungry season | | 364 warnings and 199 raids: a cycle that never ended, trade gone |
| Two hungry seasons before the warning; a raid needs a warning | Stops for passing dips | 7 warnings, no raid |
| Once warned, being short of food carries the threat through; a raid gap of 0.25 instead of 0.4 | Raids never landed | 50 warnings, 199 raids again (no damper) |
| 12 years' rest after a raid, for both sides | A raid cycle | 42 warnings, about 30 raids, most in one conflict, then centuries of trade |
| Voices: up to four a season, signs repeated every two years | | 13 voices a year, 44% wrong (a chronic "trouble" on the dry plain spoke every year) |
| Two a season; signs once in six years; one wrong voice a trouble in four years | | About 5 voices a year, 4% wrong overall (11% on the level-7 world), troubles told by several places |
| Herders eat season to season | Herders went hungry with full stores (a bug) | The dry plain's chronic trouble disappeared |

## Performance

`tools/benchmark.ps1` at 2560 × 1440, fullscreen, vsync off, on the reference machine (Ryzen 7 7800X3D, Radeon RX 9070 XT). The full results are in [benchmark_full_first_run.json](benchmark_full_first_run.json) and [benchmark_part2.json](benchmark_part2.json).

Part 1, from the first full run (sprint 6's numbers in brackets, measured on a different day, so compare loosely):

| Segment | Average fps | 1% low fps | Worst frame | Sim tick |
| --- | --- | --- | --- | --- |
| 1 day/s | 415 (413) | 103 (88) | 12.9 ms | 16.6 ms |
| 1 month/s | 454 (441) | 106 (92) | 11.4 ms | 17.6 ms |
| 1 year/s | 446 (437) | 99 (90) | 12.6 ms | 18.6 ms |
| 10 years/s | 454 (450) | 107 (103) | 11.8 ms | 20.7 ms |
| 1,000 years/s | 457 (440) | 117 (101) | 10.9 ms | 20.3 ms |
| 1 million years/s | 449 (443) | 97 (95) | 12.8 ms | 24.9 ms |
| 1 month/s, sculpting | 437 (433) | 85 (87) | 16.8 ms | 39.0 ms |
| 1 month/s, sculpting with undo | 436 (441) | 88 (94) | 13.6 ms | 39.3 ms |
| 100,000 years/s, a volcanic age | 455 (479) | 104 (118) | 11.1 ms | 21.5 ms |
| 1 million years/s, volcanic ages | 446 (457) | 90 (104) | 15.3 ms | 29.4 ms |
| 1 month/s, comets | 452 (452) | 102 (101) | 11.5 ms | 21.7 ms |

Part 2, final build, the Part 2 segments alone (`--part2-only`): the default world committed at once and run until three peoples have parted (here 794,000 people in 192 places, three peoples, at the first segment; 1.06 million at the last). Sprint 6 measured these segments with up to 128 places on a known land about 600 km wide; this world's is 1,037 km.

| Segment | Average fps | 1% low fps | Worst frame | Sim tick |
| --- | --- | --- | --- | --- |
| Part 2, a season a second, homeland | 191 (268) | 72 (86) | 18.4 ms | 16.9 ms |
| Part 2, a year a second, homeland | 185 (294) | 66 (86) | 23.9 ms | 17.9 ms |
| Part 2, 3 years a second, homeland | 186 (271) | 64 (85) | 36.5 ms | 15.3 ms |
| Part 2, 10 years a second, homeland | 184 (230) | 60 (76) | 23.6 ms | 19.0 ms |
| Part 2, 30 years a second, homeland | 179 (192) | **55** (69) | 24.4 ms | 21.2 ms |
| Part 2, 30 years a second, planet view | 199 (213) | 60 (71) | 20.6 ms | 21.0 ms |
| Part 2, a year a second, rain armed | 170 (189) | 60 (72) | 22.6 ms | 16.9 ms |
| Part 2, a year a second, river tool armed (new) | 171 | 59 | 27.1 ms | 17.0 ms |

- **Part 2 misses 60 fps at the 1% low at 30 years a second close up, by 5 fps** (55), and by up to 1 fps with a tool armed (59 to 60) and at 10 years a second (59.8). The main thread's profile (`--profile`) puts the remaining long frames on the texture uploads (about 7 ms a snapshot, sprint 6's known cost) and the panel's rebuilds (up to 10 to 12 ms) landing in the same frames, on a world with 50% more places and a known land 70% wider than sprint 6 measured.
- **The first Part 2 measurement was far worse** (1% lows of 25 to 37 fps at 30 years a second and with a tool armed, frames of 60 ms). The view placed every settlement again, re-read every voice and rebuilt routes on every snapshot, recreated the peoples' name labels, and showed a new voice card every second at the top speeds, whose first draw cost 50 to 65 ms. Settlements are now placed at most four times a second, names only change with the peoples, voices are read at most once a second and shown only up to 3 years a second, routes rebuild only when contacts change, and rivers recolour every 0.4 to 3 s by speed (the decision log has the detail).
- **The first full benchmark run's Part 2 world was small** (6 places): the full run enters Part 2 after Part 1's geological segments on a different planet. Its Part 2 numbers (in the first run's file) are not comparable; the table above is the default world.
- **One Part 2 run hung** before reaching Part 2 (no output for minutes); rerun, it completed. I didn't find why.
- **The native tick-budget tests pass,** run alone on the final build: Part 1 at a million years a second, 22.1 ms a tick plus half of a 19.9 ms snapshot (32.0 ms against 33); Part 2 at 30 years a second with 481,000 people in 145 places, 19.1 ms plus half of a 24.6 ms snapshot with the society's view and a tool's preview (31.4 ms). The society itself costs about 1.6 to 2.1 ms a year at 192 places. The snapshot grew by about 2 ms with the peoples, voices and routes it carries; the margin is thin.

## Decisions for your review

Each is in the decision log with its reasoning and, where one exists, the real value.

1. **What makes a barrier, and when a group becomes a people.** Travel cost per cell (days on easy ground: height, desert, cold, sea; rivers quicken). One people while routes of at most 10 days link its groups and they live within 20 days of its homeland; a cluster apart for **a century** (and 100 people or more) becomes a people, at most 12. **Bend:** dialects become separate languages over 500 to 1,000 years apart. **Is a century right, and should plain distance count as a barrier?** On the default world about half the splits name distance, the rest the mountains.
2. **Spreading.** One free cell between villages (a group is the people of a district), 192 groups at most (128 in sprint 6), and pioneers that go up to 18 days along routes when the near land is full. **At the cap the map stops growing (about year 450 on the default world). Should the cap rise, or should groups stand for more land as a people fills it?** The society costs about 11 µs a group a year; the Part 2 tick budget is the limit (see "Performance").
3. **Ways of life.** Herding (3 people a km² on the best grass, a herder's animals feed 1.4, stores half a year); a dry limit for rain-fed fields (none below 250 mm, full from 450); fishing food that doesn't fail with the rain. **On the default world most peoples still farm:** herders and fishers are small peoples at the dry and wet edges. Should the land's differences show more strongly?
4. **The goods.** Food and salt only. Salt halves spoilage and travels along any peaceful route. **Is one good enough for now?** Stone or flint was left out: no clear effect worth the complexity.
5. **Trade and raids.** Contact within 24 days; food trade of a quarter of the surplus a season, a share `cost / 30` eaten on the way; raids need an open route (12 days), two seasons of hunger beside full stores, then a warning, then a raid a season later if still short; 35% of stores taken, 3% killed, the place burned; 12 years' rest after a raid, no trade for 20. **Raids came in long runs between the same two peoples** (a flood-prone valley beside a well-stocked hill people), not spread out. Is that the shape you want?
6. **The chronicles.** Two new voices a season at most; a place repeats a warning once a year and mere signs once in six; a trouble already told truly may get one wrong voice in four years (about one voice in ten is wrong); the truth shows once the trouble ends. **Should a wrong voice ever be explained sooner, or never?** Voices close up show only up to 3 years a second (at speed they can't be read).
7. **The river tool.** 40 mana; three cells (about 85 km) at most; through a rise of 150 m at most; rivers of 4 km³ a year or more; trouble on either course traced for 300 years. **Is it priced right?** By year 450 on the default world the player has 200 mana or more.
8. **The myth rule.** An answered warning that fed 50 people or more (and a fifth of those it reached) without hunger; a river that brought (or took) food for 100 people; a flood that killed 20 and nobody answered. The one behaviour: where they settle (1.6 times within 250 km of a blessed place, a quarter within 120 km of a cursed one). Stories travel with a new people. **Is "where they settle" the right first behaviour?**
9. **Mana.** Three new once-only triggers: a people of their own (15), the first trade (10), a story told (10). Sprint 6's numbers unchanged.
10. **Names.** Each world has its own sound; the first people keeps the species' name until renamed.
11. **What the view draws.** Halos, names, route colours and traffic, burned and abandoned places, voice cards, the preview's colours, the dry old bed for 50 years: all presentation, logged.
12. **The build's commit on the title screen** (your request), stamped by SConstruct.

Carried forward from sprint 6 (not changed this sprint unless noted):

13. What a people is made of (now extended by item 1): is a group per cell the right grain, and should the first harvest stay the one door into farming?
14. The people's numbers: growth at history's best rate, all the time, with famine (and now raids) the only checks. Is that the right bend for play?
15. The drainage (Budyko runoff, rivers from 1.5 km³ a year, lakes, floodplains); 52% of the rain on land runs off on the test planet (Earth: 35%).
16. The weather: are cold years too rare or too common for a cool homeland?
17. Warnings: at 2% of everyone at risk, time stops about every 80 s late in the game. A call or an interruption? (Raid warnings now stop time too.)
18. The tools: is rain's downwind cost worth the confusion it can cause?
19. Mana: a thorough player could answer most warnings twice. Too plentiful?
20. Speeds and attention (unchanged).
21. The scoreboard's definitions. **New this sprint:** each people has its own three dials; the panel's totals are now labelled "All N peoples together".
22. The record's wording and places (unchanged, plus links between an entry and the act it traces back to).
23. What the view draws (sprint 6's list).
24. The group cap (now 192, item 2).
25. Part 2 begins at the homeland's spring.
26. Crowding: still out of reach where land is fixed; a moved river that dries a village's fields can now bring it back (the consequence test shows it).

Still open from sprints 2 to 5 (not changed this sprint):

27. Sprint 5: the milestone set; the eons' timing; where the tool users appear; life's spread; the first-harvest reward; starting mana; the plain's need; the homeland's starting radius; close-up terrain's generation; the film's and the homeland's presentation; oxygen at the commit; one "Before the age of life" slot.
28. Sprint 4: the illustrative pace for events, whether ash and haze should cool the climate, the columns' drawn height, ash's lifetime, steam's onset, the brush mapping and the toggle keys.
29. Sprint 3: the illustrative day and year, the runaway thresholds and stages, the acts' sizes, the best-bay weight, and whether new planets should start with a moon.
30. Sprint 2: presets and difficulty, the logged distortions, the templates, True colour, the habitability bar and the climate tuning.

## Known issues and limits

- **No one has played it,** and no independent players tried it.
- **The frame rate at the fastest speeds close up** (see "Performance").
- **The map stops growing at 192 places** (about year 450 on the default world); peoples part and meet, but the land they hold is fixed after that.
- **Peoples never merge,** and a people can't die out; a people of one small place stays a people.
- **Most peoples are farmers on the default world.** Herders and fishers appear, but as small peoples at the dry and wet edges; how different peoples look depends on the world.
- **Raids come in runs.** Over 2,000 years most raids fell in one long conflict between the same two peoples; elsewhere peoples trade or keep apart for centuries.
- **Voices are templates.** About 70 lines; a place doesn't repeat its last words, but the same lines recur across places and decades.
- **The same name twice.** The first people carries the species' name, so "the Hearthfolk" is both the species and its first people until one is renamed. The panel calls the totals "All N peoples together" to keep them apart.
- **Moving a river rebuilds the drainage on the simulation thread** (a few hundred milliseconds at the default size); time stalls briefly while the view keeps drawing.
- **A moved river's channel is cut cell to cell** (about 28 km a cell) and drawn over the relief, not carved into it, as rivers have been since sprint 6.
- **Stories change only where a people settles.** No story changes trade, raids or the way they live.
- **The record keeps 240 entries;** in a long game with many peoples, old entries go first (the arrival stays).
- **Saves from sprint 6 and earlier don't load** (save version 8). The near-life test fixture was rewritten.
- **The native tests' REQUIRE stops the whole run** on failure (unchanged).

## For Connie to try

1. Check the title screen: its bottom-left corner names the build's commit. It should match `git log -1 --format=%h` of what you built.
2. Build a world (or take the default), press **Begin the age of life…**, watch or skip the film, name the people, and call rain over the dry plain (R) so they learn to sow.
3. Let time run at 3 to 10 years a second. Watch the panel: "The peoples" appears when the first group becomes a people of its own. Read why they parted (the record, Y) and how they live. Press **Show** beside a people.
4. Close up (G), read the voices on the land, then open the chronicles (L). Find a place where several voices speak of the same thing, and one that says something else. When that trouble is over, see whether the panel says the odd voice was wrong.
5. When "Between peoples" shows two peoples trading, look at the route on the land (amber, with traffic). When a raid warning stops time ("Raiders may come"), call rain over the hungry people before the next season, and see whether they stay home.
6. Move a river (W): point at land beside a river in a people's land, read the preview (blue: the new course; orange: the bed that dries; what each village's land would feed), and click. Watch the record over the next decades for trouble traced back to it, and the stories for "The river that came" or "The river that left".
7. Rename a people (Rename in the panel) and see the name follow on the land and in the record.
8. Try a hard question: move a river away from a big village, or let a flood run unanswered, and see what the people do and say.
