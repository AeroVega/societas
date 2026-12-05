# Sprint 5 report: from worldbuilding to intelligent life

Pull request: https://github.com/AeroVega/societas/pull/13

The brief is [05-worldbuilding-to-intelligent-life.md](../05-worldbuilding-to-intelligent-life.md). The working plan and phase table are in [05-worldbuilding-to-intelligent-life-plan.md](../05-worldbuilding-to-intelligent-life-plan.md). Every decision below is also in the decision log of [technical-design.md](../../technical-design.md).

## Summary

The sprint prototypes the handoff between the game's two parts.

1. **The commit.** In Part 1 a new **Begin the age of life…** button opens the complete list of what will lock (continents and seas, planet size, the star, the orbit, the day, the tilt, the moon, total water and the air's makeup) and five conditions the world hands the story, each with its physical cause. Confirming saves **Before the age of life**, then locks the planet. The core refuses parameter changes, brushes, acts, undo and redo from then on, and the interface hides those controls. The pause menu can load the saved world to begin again.
2. **The eon film.** About a minute long, in five beats: the world as built, first life, oxygen filling the air, life coming ashore, and the first tool users. Each beat shows an age, a place and a cause. The camera glides to each place and drifts. Life spreads on screen as the history says it did: the sea turns teal in the shallows as oxygen builds, then green spreads from the coast where life came ashore. A timeline sits at the bottom with **Pause/Continue** (Space), **Skip** (Esc), **Replay** and **Meet them**. The film ends by gliding down into an oblique view of the species' homeland.
3. **The species.** The player names them. A panel shows why they arose here and what they inherit: rich land, forest beside open land, the coast, hard winters from *your tilt*, mountains, the plain, and a steady or wandering climate from *your moon*, or its absence. Each line gives its numbers. Lines that name the player's own choices are tagged **(your choice)**; land the player sculpted and volcanic ages they started near the homeland get lines of their own.
4. **The homeland, close up.** An oblique camera near the ground (G toggles it) over a detailed patch of the land the species knows, 350 km around its origin. Elsewhere the planet stays at globe detail under a haze. The patch's detail is seeded by position, so it is the same on every visit and after a load.
5. **Watching or rain.** Part 2 starts paused at a month a second, with 10 mana. Watching is a full way to play: each year the plain beside the homeland gives a harvest only when it gets enough rain, and a wet year comes about one year in twelve. **Rain (R)** costs 10 mana. Before the player clicks, it shows the ring, the cost, the length and how much rain the plain would get. A year of rain then falls over a 250 km disc: dark clouds, falling streaks in the close view, wet, greening ground that fades after.
6. **One reward.** The society's first harvest earns 20 mana, once, with a line saying why: it is the first thing the people will remember and retell.
7. **The history.** The milestones and the society's years since the arrival stay in a history panel (Y). Each milestone can turn the view to its place, and the film can be replayed from there.

The roughest parts:

- **Nobody has played it.** No person has played this build at the keyboard, and no independent players were available. Everything below was checked by native tests, the scripted flow test, and screenshots I looked at myself. See "Playtest record".
- **The close-up terrain is a first pass.** It reads as land, sea, coast, forest and snow, but its relief is gentle and its colours blend smoothly across the globe's 28 km cells. The detail adds about 60 m of rolling ground and more in mountains.
- **The planet's climate does not change across the eons.** Only oxygen is added to the air. The film's visible changes are life's spread and the air's pressure, not a changing climate.

## Screenshots

The commit: the complete lock list and what the world hands the story.

![The commit dialog](commit_panel.png)

The film's first beat, the world as built, with its caption and timeline.

![The world you built](film_world.png)

Oxygen fills the air: sea life tints the sunlit shallows teal.

![Oxygen fills the air](film_oxygen.png)

Life comes ashore and spreads: three frames about three seconds apart in the film, about 140 million years apart in the history.

![Life ashore, spreading](film_ashore_spread.png)

The end of the film: the camera has come down to the homeland.

![The homeland at the end of the film](film_end_homeland.png)

Naming the species, with the circumstances the world handed them. The player's own choices come first.

![Naming](naming.png)

Part 2 in the homeland view, with the species panel.

![The homeland and the Part 2 panel](homeland_part2.png)

A paid rain over the plain: dark cloud and falling rain in the close view.

![Rain over the plain](rain_homeland.png)

After the first harvest: mana 20, and the plain's record (892 mm, 499 mm of it the player's, against 550 mm needed).

![After the first harvest](first_harvest.png)

The history panel.

![The history](history.png)

## How it was checked

| What | How | Result |
| --- | --- | --- |
| Native tests | `build/sim_tests`: 170 cases, 13 skipped diagnostics; 25 new (eon, society, region) | All pass (see Performance for the tick-budget test) |
| Play-scene flow test | `tools/smoke-test.ps1`, with 31 new checks for this sprint (listed below) | Passes |
| Visuals | Screenshots at 2560 × 1417 (the run asked for 1920 × 1080; the window took the screen's usable size), by `--part2-shots=<dir>` (`game/scripts/part2_shots.gd`): the commit, each film beat, three frames of life spreading, the end of the film, naming, the homeland, a rain, the first harvest, the history | I looked at every capture after each change. Three rounds of fixes followed (listed below) |
| Frame time | The same run, vsync off, 3 s each | Eon film 2.2 ms mean, 3.0 ms worst; homeland view 2.6 ms mean, 4.0 ms worst; homeland view with rain falling and time running 4.3 ms mean, 12.8 ms worst |
| Benchmark | `tools/benchmark.ps1` (Part 1 segments, as in sprint 4), against the untouched sprint 4 build | Holds 60 fps at the 1% low in every segment (lowest 86 fps); see Performance |
| A person at the keyboard | Not done | No one has played this build |

New native tests:

- **The commit and the locks:**
  - The lock list covers every planet parameter, plus the terrain, the moon, the water, the air and the star: each parameter bit maps to a lock that is in the list.
  - Each story seed has a title and a cause. A moon turns the steadiness seed from a pressure into an advantage.
  - After the commit the core ignores parameter changes, brush strokes, comets, volcanic ages and undo, even in developer mode. A second commit changes nothing. The speed stops at 10 years a second.
  - A world with no sea cannot commit, and says why.
- **The eons:**
  - Five milestones in order, each with a title, place and cause. Billions of years pass between first life and the tool users. The clock stands at the arrival, paused, at a month a second.
  - Oxygen enters the air at 0.27 times the nitrogen, and the pressure rises by exactly that.
  - Life ashore starts at the landing site and spreads outward: its land neighbours are reached after it, and every land region within a few hundred million years.
  - Sea life fills the seas between the commit and the oxygen milestone.
  - Wide shallow seas bring oxygen sooner, by exactly the logged rule.
  - The same world and seed give the same history and state hash. A different seed differs.
- **The species:** it arises on land that life reached long before, with real plant growth. It has at least four circumstances, at least one of them the player's own choice. The plain lies within reach and is short of the grain's need in a normal year.
- **Saves:** the era, the history, the species and its name, mana, rains and harvests survive a save. A loaded planet stays locked, and the commit replays from the command log.
- **Rain and harvests:**
  - Rain falls off smoothly from 500 mm at its centre to nothing at 250 km. Its clouds last its year, and the wet ground fades over half a year after.
  - Seeded weather: every factor lies between 0.8 and 1.7, and about one year in twelve is wet (8.6% of 2,400 years).
  - Rain costs 10 mana. It is refused before the commit and without enough mana.
  - Rain over the plain brings the first harvest the next year, which earns 20 mana once. Later good harvests earn nothing more.
  - Rain far from the plain doesn't water it.
  - Watching alone, a wet year brings the first harvest (after 6 years on the test planet). Normal years never do.
  - Rain, harvests and mana survive a save, and both copies reach the same first harvest.
- **Close-up terrain:**
  - Cell weights give a cell its own value at its centre.
  - A patch is identical on every build and after a load, because its height is a function of position and seed.
  - It covers the disc it was asked for. Its detail stays within bounds and vanishes at the edge, where it meets the globe.
  - Different planets get different detail.

New flow-test checks (the whole path, headless):

- Part 1 offers the way in. The commit dialog pauses time, and closing it ("Keep building") lets time run again with nothing locked.
- The commit lists what will lock, the list is complete, and the world hands the story its seeds.
- The world is committed, and the world before the commit is saved.
- The film plays without the instruments, and the planet's controls give way to Part 2's.
- Locked settings and terrain stay as committed, even when the commands are sent directly.
- The film pauses and continues, moves the age the globe shows, and captions each milestone.
- Skipping goes to the homeland, with close-up terrain over the known land, the same on every visit.
- The film ends with naming. The species takes its name and its circumstances.
- Part 2 starts with mana for one rain, and the rain is previewed before it is paid for.
- Rain costs mana and shows on the ground while it falls. It brings the first harvest, which earns mana once.
- Part 2 runs no faster than 10 years a second.
- The history lists the eons and the society's years.
- The film can be replayed.
- The world before the commit loads back into Part 1.

Fixed after looking at the captures:

- **The homeland view was a dark grey murk.** The cloud shell, drawn for orbit, covered the land as soft blobs, and the homeland was on the night side. Close up, the clouds now thin to 30% outside a paid rain and gain fine detail. The homeland is lit by a held mid-morning sun from the south-west, a presentation choice. The planet view keeps the real day and night.
- **Thin black slivers along the patch's edge** at grazing angles, where neither surface drew. The globe now gives way slightly inside the patch's edge, so the two overlap.
- **Rain streaks lay flat**, oriented to the world's axis. They now fall along the local vertical.
- **Life was too faint from orbit.** Grassland now reads green, and sea life a clearer teal.
- **The first-life marker and banner fired at the commit**, as if life had just appeared during play. Life that comes with the commit now belongs to the film.
- **The species arose on cold, snowy upland** (8 °C, 4,332 mm of rain), and the text claimed a mild climate. The homeland now needs an annual mean of at least 10 °C. Mildness weighs more. Each claim in the text is now checked: "a climate neither too hot nor too cold" appears only when it is true, and "rich land" states its percentile.
- **The plain's wording disagreed with its rain.** The plain is now the driest low land in its climate cell, by the fine grid's own rain. It is called dry only when it is.
- **The Part 2 clock showed the year 4,380,612,821.** It now counts the species' own years.

## Playtest record

- **Independent players: none.** No one outside the project was available, so the brief's questions (do players understand what will lock, what they notice in the film, why the species appears where it does, what they want to do next) are unanswered. Automated tests show that the transition works. They cannot show that the two-part split is engaging.
- **Developer walkthrough: scripted, not hands-on.** I could not drive the mouse and keyboard myself. The walkthrough ran through the real game in two ways:
  - Headless, the flow test played the whole path: commit, film controls, naming, rain, harvest, history, replay and return.
  - Windowed at full resolution, `part2_shots.gd` committed the default planet, stepped through the film, entered the homeland, paid for a rain and ran time to the first harvest.
- **What I observed** (the default planet, seed 1, Earth-like presets, after 3 million years of geological time):
  - The commit took 292 ms to reach the film.
  - First life at 93 million years, at a warm shallow coast (9°S, 101°E).
  - Oxygen at 1.76 billion years. 4.8% of the sea is shelf, so it took 1.7 billion years.
  - Life ashore at 3.88 billion years, at a warm, wet coast (5°N, 159°E: 2,184 mm, 28 °C).
  - The first tool users at 4.38 billion years, at 36°S, 42°E (1,822 mm, 10 °C; more plant growth than 88% of the land).
  - The plain: 190 km to the north, 448 mm in a normal year against 550 mm needed.
  - A paid rain brought the first harvest at the end of year 1 (892 mm, 499 of it paid).
- **My interpretation, not observation:**
  - The film reads as a sequence of causes. The most legible beat is life spreading ashore.
  - The oxygen beat is the weakest: its change is a teal tint in the shallows.
  - The homeland view gives a sense of place, but its terrain is too smooth to invite exploring.

## Performance

Measured on the reference machine (AMD Ryzen 7 7800X3D, Radeon RX 9070 XT).

- **The commit** takes 292 ms on the default planet at level 8. It works out the plan, then steps the climate through six whole-year steps under the new air.
- **The eon film and the homeland view** draw in 2 to 5 ms a frame. The worst frame, 12.8 ms, came while a paid rain fell with time running: texture F then uploads with every snapshot.
- **Texture F** is rebuilt only when its key changes: once per planet in Part 1, and in Part 2 with the terrain, once a simulated year, and every snapshot while a paid rain shows. An earlier version rebuilt it on every snapshot and cost about 10 ms a snapshot. A lent buffer that already holds the key is now kept.
- **The native tick-budget test** (`a 1 million year per second tick fits the 33 ms budget`) failed once during this sprint's work, at 37.2 ms. The untouched sprint 4 build failed it by the same margin under the same conditions: its snapshot took 26 ms then, against 18.7 ms when sprint 4 measured it. The final run, alone on the machine, passes (below).

`tools/benchmark.ps1` at 2560 × 1440, fullscreen, vsync off, Part 1's segments as in sprint 4. The untouched sprint 4 build was measured on the same machine on the same evening (in brackets).

| Segment | Average fps | 1% low fps | Worst frame | Sim tick |
| --- | --- | --- | --- | --- |
| 1 day/s | 450 (469) | 102 (105) | 12.5 ms (11.3) | 16.8 ms |
| 1 month/s | 497 (509) | 101 (102) | 13.2 ms (11.6) | 18.1 ms |
| 1 year/s | 495 (508) | 99 (101) | 11.9 ms (11.2) | 18.6 ms |
| 10 years/s | 492 (508) | 95 (100) | 11.7 ms (11.9) | 19.3 ms |
| 1,000 years/s | 498 (510) | 108 (109) | 10.0 ms (11.6) | 20.6 ms |
| 1 million years/s | 497 (508) | 96 (98) | 11.8 ms (10.9) | 25.7 ms |
| 1 month/s, sculpting | 484 (494) | 87 (89) | 12.9 ms (16.4) | 39.4 ms |
| 1 month/s, sculpting with undo | 483 (493) | 86 (89) | 13.0 ms (13.4) | 40.0 ms |
| 100,000 years/s, a volcanic age | 500 (511) | 108 (106) | 11.1 ms (12.2) | 21.5 ms |
| 1 million years/s, volcanic ages | 497 (504) | 95 (93) | 13.4 ms (17.5) | 29.4 ms |
| 1 month/s, comets | 491 (499) | 99 (96) | 11.7 ms (14.8) | 22.4 ms |
| Overall | 489 (501) | 94 (96) | | |

- Every segment holds 60 fps at the 1% low (lowest 86 fps), and no frame took longer than 13.4 ms.
- The average is about 2% lower than sprint 4's.
- The first full run after the shader changes measured 72 to 95 fps at the 1% low. A warm rerun showed two causes:
  - **Shader compilation.** Pipelines were compiled during that first run.
  - **A real cost while sculpting.** Part 1 rebuilt and re-uploaded texture F on every brush stroke, though Part 1 never shows it. Texture F is now built once per planet in Part 1, which brought sculpting's 1% low from 81 back to 86 to 87.
- **The native tick-budget test** passes when run alone on the final build: 22.2 ms a tick plus half of an 18.6 ms snapshot (sprint 4: 18.7 ms).
- **Native tests:** 170 cases, 13 skipped diagnostics, all pass (552,256 assertions). 25 cases are new (eon 11, society 10, region 4); the full habitability sweep was not rerun, since Part 1's climate is unchanged.

Fixed after reviewing the whole diff:

- **A rain spanning two harvest years** could be dropped from the list before the second harvest counted it, at 10 years a second: a tick of a third of a year passed both the rain's end and the harvest. Harvests are now gathered before ended rains are removed, and a rain stays until every year it fell in is gathered. A new native test covers it.
- **Closing the commit dialog left the game paused.** "Keep building" now restores the pause state from before the dialog opened.

## Decisions for your review

Each is in the decision log with its reasoning and, where one exists, the real value.

1. **The milestone set:** the world as built, first life, oxygen (planet scale), life ashore (local), the first tool users. Complex multicellular life and mass extinctions are left out: the first has no visible change the simulation can draw yet, and the second has no cause in it.
2. **The eons' timing:** Earth's intervals, bent by the world.
   - First life to oxygen: 1.4 billion years × √(Earth's 7.5% shelf ÷ this sea's shelf), held within 0.6 to 1.6 times Earth's.
   - Oxygen to life ashore: 1.9 billion years, up to 20% longer without a steadying moon.
   - Life ashore to the tool users: 470 million years.
   - Each interval varies by up to 10% with the planet's seed.
   - The clock jumps over billions of years at once. **Is the moon's effect too small, or the shelf's too large?**
3. **Where the tool users appear:** the land cell with the best product of food (Lieth's Miami model), a mosaic of forest and open land within 450 km, a coast within reach, a mild annual mean (best at 19 °C), a dry plain nearby, and a seeded spread of up to 10%. The cell must have had life for at least 150 million years and an annual mean of at least 10 °C. The species never appears where the player puts it.
4. **Life's spread:**
   - Over land at 15 to 115 km per million years (faster where plants grow well), over ice at 8, across the sea at 30. Sea life spreads at 100.
   - A continent greens in tens of millions of years (Earth: about 80 million).
5. **The mana reward:** the society's first harvest, once, 20 mana.
6. **Starting mana:** 10, enough for one rain, so the player can try the power at once.
7. **Rain:** 10 mana, a 250 km radius, one year, up to 500 mm more at the centre, falling as (1 − (d/250 km)²)² to the edge.
   - It is extra water: the climate's own fields are untouched, and the rain is not taken from anywhere else. A logged distortion.
   - **Is the radius right for a homeland of 350 km?**
8. **The plain's need:**
   - Wild grain's need is Earth's 550 mm a year, moved into the band between the plain's best normal year and its least wet year (1.2 to 1.45 times its normal rain). So watching alone always brings a harvest in a wet year and never in a normal one.
   - A logged distortion: on a very dry plain the "need" falls below what real wild cereals need.
   - **Should it stay Earth's 550 mm, at the cost of plains where watching never brings a harvest?**
9. **Seeded weather:** most years are 0.80 to 1.15 times the normal rain, and one in twelve is 1.45 to 1.70 times.
10. **Part 2's speeds** stop at 10 years a second, and it starts paused at a month a second.
11. **The homeland is a fixed 350 km disc.** It does not grow as the people explore; discovery is the next step.
12. **Close-up terrain** (procedural generation):
    - Six octaves of seeded gradient noise from 45 km down to about 1.4 km, 60 m of relief plus 40% of the cells' local relief (at most 1,200 m), ridged where the cells are mountainous, fading to nothing at the edge.
    - Drawn at 12 times relief, against the globe's 30.
    - Painterly patches in the colour.
13. **What the film and the homeland show that the simulation does not:**
    - The camera path and timing.
    - The side-lit sun during the film and the held mid-morning sun close up.
    - The thinned clouds close up.
    - The rain streaks.
    - The vegetation and sea-life colours.
14. **Oxygen joins the air at the commit,** at Earth's ratio to nitrogen. The added pressure warms the planet by about a degree, through the pressure broadening every gas adds.
15. **"Before the age of life" is one slot:** a second commit overwrites it.

Still open from sprints 2 to 4 (not changed this sprint, as the brief asked):

16. Sprint 4: the illustrative pace for events, whether ash and haze should cool the climate, the columns' drawn height, steam's onset, the brush mapping.
17. Sprint 3: the illustrative day and year, the runaway thresholds and stages, the acts' sizes, the best-bay weight, and whether new planets should start with a moon. This sprint makes the moon matter more: it steadies the story seed and brings life ashore sooner.
18. Sprint 2: presets and difficulty, the logged distortions, the templates, True colour, the habitability bar and the climate tuning.

## Known issues and limits

- **No one has played it,** and no independent players tried it.
- **The climate stays as committed** through the eons, apart from oxygen's extra pressure. The film shows life changing, not the climate changing.
- **The homeland's terrain is smooth.** Its colours blend across 28 km cells, and the relief detail is gentle. Lakes and rivers aren't modelled.
- **The homeland doesn't grow.** Discovery is a fixed disc. The close-up patch exists only for the species' starting region.
- **One harvest place.** The society is one number a year on one plain. No population, migration or settlements are modelled, and nothing is drawn of the people themselves.
- **Rain on the plain only matters at harvest time.** Its rain counts by the share of the rain's year that falls in the harvest year.
- **Developer mode** in Part 2 shows the raw cells but opens no ranges: the planet stays locked.
- **The coastline still steps along the globe's triangles** close to the planet, an older issue. The homeland patch's own coast is finer.
- **Saves from sprint 4 and earlier don't load** (save version 6), per the owner's decision on backwards compatibility.

## For Connie to try

1. Build a world in Part 1 as usual, then press **Begin the age of life…**. Read the lock list and the five conditions.
2. Watch the film. Try Space and Esc, click a milestone on the timeline, and replay it.
3. Name the species. Read "How your world shaped them": do you recognise a choice you made?
4. Look around the homeland: drag to turn, middle-drag to move, scroll to come closer, and G for the planet.
5. Let time run without acting and watch the plain's harvest line. Then press R, point at the plain, read the preview, and click.
6. Open the history (Y) and replay the eons.
7. From the menu, go **Back to before the age of life**, change something (a moon, the tilt, a coast near the old homeland), and commit again.
