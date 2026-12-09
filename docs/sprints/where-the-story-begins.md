# Where the Story Begins

At the commit the player picks where the first people begin: any land that passes a floor for water and food. The picker shows how hard the place is and why, what the people start with, and the nearest place that passes when the chosen one fails. A harder start pays more mana and a larger opening store, is named on the record, and earns a founding story if its first generation comes through a lean time. The start locks with the rest of the lock list; the player never chooses again.

## Source and build

- Source commit: `efa9bc2` (`main`, "Let the chronicles return to a place (#41)"), branch `t3/where-story-begins-kickoff`.
- Windows debug extension built with `scons`, Godot 4.7.2, AMD Ryzen 7 7800X3D, AMD Radeon RX 9070 XT, 2560 x 1440 for the benchmark.
- Seeds: native tests use seed 1 with presets (grid level 6 and climate level 4 unless a test says otherwise); the five-start comparison and the captures use seed 1 on the default world.
- Save format is version 17. Version 16 and older saves are listed but cannot be opened. `sim/tests/data/near_life_level4.societas` was rewritten for it.

## The picker

The lock list's way on is **Choose where they begin**. The picker opens on the place the eons would have chosen, moved to the nearest place that passes. The globe turns as usual and shows the floor's map as a new hardship layer (green land passes, grey land fails). Clicking land reads it:

- Whether it passes water and food, with each part's number.
- The place's kind (for example "polar coast"), region and difficulty, with the causes of its hardest readings.
- What the people start with: people and bands, food in hand, water, food in a bad year, warmth, shelter, salt, neighbours.
- The mana the choice pays (the multiple on milestones and the opening store).
- For a failing place, the failing part with its margin, and the nearest passing place with its distance and bearing.

Confirming sends the choice and the commit together. The commit panel's own `_confirm` still commits directly for scripted drivers; the core then moves the eons' pick to the nearest passing place, so existing tests and tools keep working.

## The floor

| Part | Threshold | Why |
| --- | --- | --- |
| Fresh water | A river, a fresh lake, or snow and ice a hearth can melt (annual mean at or below 0 °C) within 30 km | A day's walk for a band with children. The opening band carries no water and digs no wells. |
| Wild food | In a bad year (about one in twenty: the survey's ±1.645 sigma tail through Part 2's gather and need functions), wild food feeds at least 85% of the opening band's need | 85% is the ration at which nobody dies (`people::kRationMargin`). |

The floor reads the fine grid through the same land model Part 2 uses. The offered and suggested places must clear it by a further 0.04 of the food share (`start::kFoodMargin`), because the eons change the climate a little.

### The picker reads the climate the commit will leave

The commit adds oxygen to the air and steps the climate six times of 10,000 years. A first version of the picker read the climate as it stood before that, and in a native check about 17% of passing places no longer passed afterwards. The picker now reads a copy of the climate stepped the same way (`Simulation::settled_land_normals`). That cut the share to about 8% at grid level 6 and 5% at level 7 (756 sampled passing places, 695 still pass at level 6; 2,024 sampled, 1,930 still pass at level 7), but not to zero; the remaining difference is not explained.

When the real world fails a chosen place, the commit moves the people to the nearest place that passes, and the arrival says so: it names the place the player chose, why they do not begin there, the distance and the place they begin. The reward is then read at the place they begin. The flow test accepts either outcome and checks the record says why when the place moved.

## Where the homeland assumption was removed

The people's "homeland" is now whatever the player chose; the eons' pick is a fallback only. The places that read it:

- The known land's 1,500 km reach is measured from the chosen start (`SocietyWorld::home()` follows `species.origin`), so `past_known_edge`, `out_of_reach` and the weather tools' reach follow it. Legacy groups' rules are unchanged.
- The opening bands (`opening_bands`): the origin cell and the best gathering land near it, with stores scaled by winter cold for a chosen start.
- The calendar: the homeland's spring (`homeland_spring`) comes from the origin's hemisphere.
- The eons: the species' origin, where life has reached the people's land, and the circumstances (the chosen place and what it asks of the people replace the "rich land, forest beside open land" lines).
- The arrival and the record: the cause says plainly that the player chose the place, the hard-start mark and the founding story name it.
- The hardship survey's bad-year food and the start floor share one function, `opening_band_food`.

## Reward curve

Difficulty is the hardship survey's reading of the start's 1,500 km reach (0 to 1).

- Mana from milestones: `1 + (d - 0.20) / (0.75 - 0.20)`, clamped to 1 to 2. It applies only to a start the player chose, and only to milestones reached, so a hard start earns nothing by itself and re-choosing before the commit cannot farm (only the last choice counts and it locks).
- Opening store of mana: `10 + 15 t^2`, where `t` is the same ratio clamped to 0 to 1 (10 at easy starts, 25 at the hardest).
- From difficulty 0.45 the start is "hard": it is named on the record and, if the first generation (25 years) comes through a lean time, the people tell a founding story that draws new settlements toward the place (Myths). The unchosen opening is unchanged.
- Winters past the point where shelter alone holds give the opening bands extra food in hand (up to 0.2 of a year), for chosen starts only.

The 0.20 and 0.75 ends are the range the preset worlds' areas reach; the curve is untuned beyond that.

## Five starts over the first 50 years

Seed 1, presets, default grid; the diagnostic `five contrasting starts, the same world, the first fifty years` (skipped by default; run with `--no-skip`). The places are the first of each kind the sampler found, so the "river valley" is a cold one at 58°N.

| Start | Difficulty | Mana scale, opening store | People y0 to y50 | Stores per person | First village | Moves | Range | Troubles | Mana at y50 | Last hunger |
| --- | ---: | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Cold river valley, 58°N 144°W | 68% | x1.87, 21.4 | 297 to 521 | 0.24 to 0.92 | y3 | 1 | 168 km | 4 | 115.0 | y46.8 |
| Hot-desert coast, 21°S 32°E | 34% | x1.26, 11.0 | 227 to 400 | 0.15 to 0.90 | y3 | 6 | 234 km | 2 | 61.4 | y48.8 |
| Polar coast, 66°N 142°E | 76% | x2.00, 25.0 | 276 to 340 | 0.26 to 0.42 | y4 | 0 | 99 km | 1 | 45.0 | y46.0 |
| Boreal forest, 46°N 144°W | 52% | x1.57, 14.9 | 300 to 604 | 0.20 to 0.99 | y2 | 2 | 326 km | 3 | 70.0 | y37.8 |
| Mountain valley, 0°N 162°E | 19% | x1.00, 10.0 | 300 to 917 | 0.15 to 1.20 | y2 | 0 | 30 km | 0 | 40.0 | none |
| Mountain tundra, 37°N 35°E | 62% | x1.76, 18.6 | 284 to 346 | 0.27 to 0.45 | y4 | 0 | 78 km | 1 | 36.2 | y50 |

The easiest start grows fastest and never goes hungry, and also earns the least mana. The hardest starts earn more mana and stay small. Mana at year 50 does not rise with difficulty alone: the mountain tundra (difficulty 62%) ends below the hot-desert coast (34%) because it reached fewer milestones. Whether an easy start is always the best play is open (see below).

## Checks

- Native suite, run alone after the final core change: 320 test cases passed, 45 skipped, 842,279 assertions. New tests in `sim/tests/sim/start_test.cpp` cover the floor (water, food and ice cases), the sea and the nearest passing place, the known land centred on the chosen start, refusing a failing start, reward scaling and no farming, the hard start's record and founding story, extreme starts over 50 years, save/reopen at the picker, after the commit and mid-opening with replay determinism and refusing an old save, and that no trouble in several starts sits beyond the weather tools' reach (80 years each; 0 of 255 trouble checks out of reach across a river valley, a temperate desert and a polar coast).
- Godot smoke and flow tests pass. The flow test goes through the picker: the way on from the lock list, a suggested place that passes, a failing place refused with the nearest offered and the commit refused, the chosen place, the record's arrival and the mana.
- A first full CI run showed three flow-test failures; the cause was the picker reading the pre-commit climate (above). The test now allows a moved place when the record says why.
- The benchmark has a `-StartAt <lat,lon | polar>` option; `polar` begins at the most poleward place that passes (a polar coast at 63°N, 146°W, difficulty 74%).

## Performance of the opening

`tools/benchmark.ps1 -NoBuild -Part2Only`, 2560 x 1440, each build run twice, with the same debug DLL build settings (`scons`) from the base commit and from this branch. The 1% lows are noisy: base and new default differ by up to 3 fps between repeats.

| Run | Overall avg fps | Overall 1% low | 30 years/s tick | World at year 200 |
| --- | ---: | ---: | ---: | --- |
| Base `efa9bc2`, run 1 / 2 | 148.1 / 146.7 | 67.5 / 65.3 | 8.2 / 8.6 ms | 944,050 people, 192 groups |
| This branch, default start, run 1 / 2 | 150.1 / 147.1 | 65.3 / 68.4 | 7.3 / 7.8 ms | 994,506 / 943,466 people, 192 groups |
| This branch, polar coast, run 1 / 2 | 151.4 / 150.4 | 43.3 / 43.5 | 8.7 / 8.7 ms | 19,483 / 19,535 people, 131 groups |

The default start matches the base. From the polar-coast start the overall 1% low is 43 fps, and the worst segments read 24 to 31 fps at 10 and 30 years a second at the homeland and 35 to 36 fps in the close-up, against 56 to 71 and 74 to 80 at the default start. The 2 fps 1% low bar holds with a wide margin. I did not find why the polar world's lows are lower: it differs in the world (131 groups over a known land of 1,500 km against 1,061 km), and I did not profile it. The cost of opening the picker (building the settled climate once) was not measured separately.

## Labels-off views and an unfamiliar viewer

Captures: `start_shots.gd` (`--start-shots=<dir> --start-at=<polar | lat,lon>`) opens the picker and then the opening on a start with the interface hidden, at the beginning and three years in. Three starts were taken: a polar coast, a shrubland at 22°N 28°E (difficulty 49%) and a mountain valley at 41°N 7°W (difficulty 63%). In-world markers (a trouble badge, the river gauge's tooltip) are still drawn; only the interface, the voice labels and the text card were off.

A proxy viewer (a subagent given only the opening and year-3 close-up images of each start, with no explanation) is not a human unfamiliar-viewer check, and I did not run one with a person. It read the three starts as clearly different (white and teal, tan, green and white), ordered them as hard, moderate and easy, and found the people as small clusters of huts with fields beside the river in the shrubland and valley. It could not tell what the people were doing or what the main trouble was, found the opening views of the polar and desert starts did not show where the people are until the close-up, and read the river gauge, the red sun badge and a pale ring as unexplained markers.

## Known limits and open questions

- About 5 to 8% of places that pass at the picker no longer pass once the commit's climate settles. The commit then moves the people to the nearest passing place and says so, but the player sees a different place and a reward read there. Making the picker's reading exact needs the eons' climate shift explained, or the picker reading the committed climate.
- Extreme-place start: a polar coast passes the floor (fish, snow melted over a fire, extra stores for winter), but the first village comes slowly, no band moves in 50 years and the people stay under 400. Whether to allow places that pass only narrowly, or to lift the floor for them, is for the owner to decide after play.
- Keeping an easy start from always being best: the mountain valley's 917 people and no hunger against the polar coast's 340 show that an easy start grows fastest, and it earns the least mana. The reward curve's top and bottom are untuned; real play should say whether x2 is enough.
- The opening views do not show the people or their trouble before the close-up, and the in-world markers stayed visible in the captures.
- The picker's floor map is a 224 by 112 texture read from a sparse sample; narrow valleys can read grey at the globe's scale.
- The timing-sensitive native tests passed in the final full-suite run, made with nothing else running; they are known to drift with load and with the day.
